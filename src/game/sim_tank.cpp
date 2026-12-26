#include "../shared/gamedata.h"


TankArmorProfile EvaluateTankArmor(const Tank& target, Vector3 shellDirection, float hitHeight)
{
    TankArmorProfile profile;
    const TankSpec& spec = GetTankSpec(target.specIndex);

    // Height above ground decides hull vs turret. The hull top sits at roughly
    // 1.1m; anything higher is turret.
    profile.turretHit = hitHeight > 1.05f;

    // Pick the frame: turret hits compare against turret facing.
    float faceYaw = profile.turretHit ? target.turretYaw : target.hullYaw;
    float cs = cosf(faceYaw);
    float sn = sinf(faceYaw);
    Vector3 dir = SafeNormalize(shellDirection);
    float localX = dir.x*cs - dir.z*sn;   // positive: shell travelling toward the right side
    float localZ = dir.x*sn + dir.z*cs;   // positive: shell travelling toward the rear

    // Face selection: the dominant axis of the impact direction.
    profile.sideHit = fabsf(localX) > fabsf(localZ);
    float armor = 0.0f;
    if (profile.turretHit)
    {
        if (profile.sideHit) armor = spec.armor.turretSide;
        else if (localZ > 0.0f) { armor = spec.armor.turretRear; profile.rearHit = true; }
        else { armor = spec.armor.turretFront; profile.frontHit = true; }
    }
    else
    {
        if (profile.sideHit) armor = spec.armor.hullSide;
        else if (localZ > 0.0f) { armor = spec.armor.hullRear; profile.rearHit = true; }
        else { armor = spec.armor.hullFront; profile.frontHit = true; }
    }

    // Very low side hits strike the running gear.
    profile.trackZone = profile.sideHit && hitHeight < 0.45f;

    // Lower glacis weak spot: the bottom strip of the frontal hull is thinner
    // on most of these vehicles — how much thinner is a per-tank trait.
    if (profile.frontHit && !profile.turretHit && hitHeight < 0.72f) armor *= spec.weakGlacis;
    // Lower mantlet: shot traps and thin turret rings. The Panther's curved
    // mantlet bounced shells down into the hull roof — its killer weakness.
    if (profile.frontHit && profile.turretHit && hitHeight < 1.5f) armor *= spec.weakMantlet;

    // Roof and belly are thin on every tank ever built — a shell plunging
    // down through the deck or turret roof faces a fraction of the plate.
    if (dir.y < -0.35f && profile.turretHit) armor = std::min(armor, 26.0f);
    if (dir.y < -0.35f && !profile.turretHit && hitHeight > 0.7f) armor = std::min(armor, 24.0f);

    // Deliberately dramatic face asymmetry: frontal plating on heavily armoured
    // machines is a wall, while sides and rears are soft. This is tuned past
    // the historical truth on purpose — heavy front should feel hopeless.
    if (profile.frontHit && armor >= 75.0f) armor *= 2.1f;
    if (profile.sideHit) armor *= 0.55f;
    if (profile.rearHit) armor *= 0.6f;

    // Thunder-metal armour upgrade: better steel, appliqué plates, spare track
    // links welded everywhere — +20% per level, and it is exactly what lets a
    // maxed machine laugh at stock guns of its own class.
    if (target.upArmor > 0) armor *= 1.0f + 0.20f*target.upArmor;

    // Battle damage is permanent: a face already holed by a penetration offers
    // a fraction of its protection — even a machine gun can finish the job
    // through the breach.
    int faceBit = profile.turretHit ? 8 : (profile.frontHit ? 1 : (profile.sideHit ? 2 : 4));
    if ((target.breachMask & faceBit) != 0) armor *= 0.22f;

    // Obliquity: a glancing impact faces more effective armour. The cosine is
    // the angle between the shell path and the face normal.
    float normalAxis = profile.sideHit ? fabsf(localX) : fabsf(localZ);
    float cosine = std::clamp(normalAxis/std::max(Vector3Length(dir), 0.001f), 0.45f, 1.0f);
    profile.effectiveArmor = armor/cosine;
    return profile;
}



TankPenResult ResolveTankHit(Tank& target, Vector3 shellDirection, Vector3 hitPosition, float penetration, float damage,
                             float hitDistance, EffectSystem& effects, bool& outKilled, TankShellType shellType, int shooterTier)
{
    outKilled = false;
    float hitHeight = hitPosition.y - target.position.y;
    TankArmorProfile profile = EvaluateTankArmor(target, shellDirection, hitHeight);

    // Very low side hits strike the running gear: the track breaks, the hull is
    // unharmed, and the tank is immobilised while the crew repairs.
    if (profile.trackZone)
    {
        target.trackDamage = std::max(target.trackDamage, RandomFloat(8.0f, 14.0f));
        effects.SpawnSpark(hitPosition, {-shellDirection.x*12.0f, 5.0f, -shellDirection.z*12.0f});
        effects.SpawnDebris(hitPosition, {-shellDirection.x*8.0f, 6.0f, -shellDirection.z*8.0f}, {0.5f, 0.2f, 1.2f}, {60, 55, 50, 255}, true);
        return TankPenResult::TrackHit;
    }

    bool mantletHit = profile.turretHit && !profile.sideHit && !profile.rearHit;
    float penAtRange = PenetrationAtRange(penetration, hitDistance);
    penAtRange *= RandomFloat(0.92f, 1.08f);

    if (penAtRange < profile.effectiveArmor)
    {
        // A solid shot cracking off the mantlet can still wreck the gun mount.
        if (mantletHit && target.gunDamage < 1.0f && RandomFloat(0.0f, 1.0f) < 0.14f)
            target.gunDamage = std::min(1.0f, target.gunDamage + RandomFloat(0.3f, 0.5f));
        if (shellType == TankShellType::HE)
        {
            // HE bursts on the plate even when it cannot punch through: the
            // blast spalls fragments and rattles the crew for partial damage,
            // and can set the outside of the tank alight.
            if (target.remoteControlled) LanQueueTankHit(target.netId, 0, damage*0.3f, hitPosition); else target.hitpoints -= damage*0.3f;
            effects.SpawnFire(hitPosition, {0.0f, 5.0f, 0.0f}, 1.6f, 0.7f);
            effects.SpawnSmoke(hitPosition, {0.0f, 4.0f, 0.0f}, 1.4f, 2.0f, {60, 55, 50, 200});
            effects.SpawnDebris(hitPosition, {RandomFloat(-5.0f, 5.0f), 7.0f, RandomFloat(-5.0f, 5.0f)}, {0.2f, 0.2f, 0.2f}, {120, 70, 40, 255}, true);
            if (RandomFloat(0.0f, 1.0f) < 0.18f)
                target.burning = std::max(target.burning, RandomFloat(0.3f, 0.6f));
            if (target.hitpoints <= 0.0f)
            {
                if (!target.remoteControlled) { target.wreck = true; outKilled = true; }
            }
            return TankPenResult::Penetration;
        }
        Vector3 bounce = shellDirection;
        bounce.y = fabsf(bounce.y) + 0.45f;
        bounce.x *= -0.4f;
        bounce.z *= -0.4f;
        effects.SpawnSpark(hitPosition, bounce*38.0f);
        effects.SpawnSpark(hitPosition + Vector3{0.0f, 0.3f, 0.0f}, {RandomFloat(-8.0f, 8.0f), 12.0f, RandomFloat(-8.0f, 8.0f)});
        return TankPenResult::Ricochet;
    }

    // Penetration. Rear hits reach the engine, side and turret hits can reach
    // the ammunition stowage. HE shells burst violently and light fires far
    // more readily.
    float fireChance = shellType == TankShellType::HE ? 0.7f : 0.4f;
    if (profile.rearHit && !profile.turretHit && RandomFloat(0.0f, 1.0f) < fireChance)
    {
        target.burning = std::max(target.burning, RandomFloat(0.5f, 1.0f));
    }
    if (shellType == TankShellType::HE && RandomFloat(0.0f, 1.0f) < 0.25f)
    {
        target.burning = std::max(target.burning, RandomFloat(0.3f, 0.7f));
    }
    bool ammoRack = false;
    float rackChance = shellType == TankShellType::HE ? 0.38f : 0.16f;
    if ((profile.sideHit || profile.turretHit) && target.hitpoints > 0.0f && RandomFloat(0.0f, 1.0f) < rackChance)
    {
        ammoRack = true;
    }

    if (mantletHit && target.gunDamage < 1.0f && RandomFloat(0.0f, 1.0f) < 0.42f)
        target.gunDamage = std::min(1.0f, target.gunDamage + RandomFloat(0.4f, 0.6f));

    // War Thunder lethality: a shell loose inside the fighting compartment is
    // a catastrophe, not a hitpoint tax — crew, ammunition, hydraulics. Most
    // solid penetrations end the fight right here in one hit.
    // The hole does not close: this face is breached for the rest of the fight.
    target.breachMask |= profile.turretHit ? 8 : (profile.frontHit ? 1 : (profile.sideHit ? 2 : 4));

    // Crew casualties: a shell loose inside sprays fragments through the
    // fighting compartment. One man always goes down; HE and big shells often
    // take two; a catastrophic hit can empty half the machine. Under three
    // crew the machine cannot be fought — the survivors bail or bleed out.
    bool crewKilled = false;
    {
        int loss = 1;
        if (shellType == TankShellType::HE || RandomFloat(0.0f, 1.0f) < 0.45f) loss += 1;
        if (damage > 200.0f && RandomFloat(0.0f, 1.0f) < 0.5f) loss += 1;
        target.crew = std::max(0, target.crew - loss);
        if (target.crew < 3)
        {
            target.hitpoints = -1.0f;
            crewKilled = true;
        }
    }

    bool catastrophic = RandomFloat(0.0f, 1.0f) < (shellType == TankShellType::HE ? 0.8f : 0.7f);
    if (catastrophic) target.hitpoints = -1.0f;

    // Overmatch: a gun two classes up punching through ends the fight every
    // single time — a King Tiger's long 88 does not give a T-34 a second
    // chance, and a heavy shell in a light machine is a catastrophe by size
    // alone. Deliberately tuned past strict history for drama.
    if (shooterTier >= 0 && shooterTier >= GetTankSpec(target.specIndex).tier + 2)
        target.hitpoints = -1.0f;

    // Rounds that wreck: crews abandon or lose their machine after a fixed
    // count of penetrating hits — a Panzer I is finished by the first shell
    // through the plate, a Tiger keeps fighting through several. One lucky
    // hit can still end anything instantly through the ammo rack above.
    ++target.penHits;
    if (target.penHits >= GetTankSpec(target.specIndex).rrw)
        target.hitpoints = -1.0f;

    g_killAnalysis.penetration = penAtRange;
    g_killAnalysis.armor = profile.effectiveArmor;
    g_killAnalysis.faceBit = profile.turretHit ? 8 : (profile.frontHit ? 1 : (profile.sideHit ? 2 : 4));
    g_killAnalysis.shellType = static_cast<int>(shellType);
    g_killAnalysis.impact = hitPosition;
    if (ammoRack) g_killAnalysis.cause = "AMMUNITION DETONATED";
    else if (crewKilled) g_killAnalysis.cause = "CREW KILLED";
    else if (shooterTier >= 0 && shooterTier >= GetTankSpec(target.specIndex).tier + 2) g_killAnalysis.cause = "OVERMATCHED";
    else if (catastrophic) g_killAnalysis.cause = "CREW COMPARTMENT DESTROYED";
    else g_killAnalysis.cause = "SHOT THROUGH";

    if (target.remoteControlled) LanQueueTankHit(target.netId, 0, damage, hitPosition); else target.hitpoints -= damage;
    effects.SpawnSpark(hitPosition, {-shellDirection.x*10.0f, 6.0f, -shellDirection.z*10.0f});
    effects.SpawnDebris(hitPosition, {RandomFloat(-6.0f, 6.0f), 8.0f, RandomFloat(-6.0f, 6.0f)}, {0.3f, 0.3f, 0.3f}, {140, 60, 30, 255}, true);
    effects.SpawnFire(hitPosition, {0.0f, 4.0f, 0.0f}, 0.9f, 0.5f);

    if (ammoRack)
    {
        // The ammunition cooks off: catastrophic, no saving it.
        target.hitpoints = -1.0f;
    }

    if (target.hitpoints <= 0.0f)
    {
        target.wreck = true;
        outKilled = true;
    }
    return ammoRack ? TankPenResult::AmmoRack : TankPenResult::Penetration;
}



void UpdateTankPhysics(Tank& tank, float dt)
{
    if (!tank.active || tank.wreck) return;
    const TankSpec& spec = GetTankSpec(tank.specIndex);
    if (tank.trackDamage > 0.0f)
    {
        // Immobilised: the crew hammers the track back on.
        tank.trackDamage = std::max(0.0f, tank.trackDamage - dt);
        tank.speed *= 1.0f - std::min(dt*4.0f, 1.0f);
    }
    Vector3 forward = TankHullForward(tank.hullYaw);
    tank.position += forward*(tank.speed*dt);
    tank.trackScroll += tank.speed*dt;
    // Per-side odometers: pivot steering counter-rotates the belts, so each
    // side scrolls by its own speed plus/minus the yaw contribution.
    float yawRate = (tank.hullYaw - tank.prevHullYaw)/std::max(dt, 1e-4f);
    tank.prevHullYaw = tank.hullYaw;
    tank.trackScrollL += (tank.speed + yawRate*1.55f)*dt;
    tank.trackScrollR += (tank.speed - yawRate*1.55f)*dt;
    // Soft world bounds.
    tank.position.x = std::clamp(tank.position.x, -1800.0f, 1800.0f);
    tank.position.z = std::clamp(tank.position.z, -1800.0f, 1800.0f);
    tank.position.y = 0.0f;
    (void)spec;
}



void UpdateTankBurning(Tank& tank, EffectSystem& effects, float dt)
{
    if (!tank.active) return;
    if (tank.wreck)
    {
        // Wrecks keep smouldering.
        tank.smokeAccumulator += dt*6.0f;
        if (tank.smokeAccumulator >= 1.0f)
        {
            tank.smokeAccumulator -= 1.0f;
            effects.SpawnSmoke(tank.position + Vector3{RandomFloat(-1.0f, 1.0f), 1.6f, RandomFloat(-1.0f, 1.0f)},
                               {RandomFloat(-0.5f, 0.5f), 4.5f, RandomFloat(-0.5f, 0.5f)}, 1.6f, 3.2f, {35, 33, 31, 200});
            if (RandomFloat(0.0f, 1.0f) < 0.5f)
                effects.SpawnFire(tank.position + Vector3{0.0f, 1.3f, 0.0f}, {0.0f, 3.0f, 0.0f}, 1.2f, 0.7f);
        }
        return;
    }
    if (tank.burning > 0.0f)
    {
        tank.hitpoints -= tank.burning*7.0f*dt;
        tank.smokeAccumulator += dt*14.0f;
        while (tank.smokeAccumulator >= 1.0f)
        {
            tank.smokeAccumulator -= 1.0f;
            Vector3 rear = tank.position - TankHullForward(tank.hullYaw)*2.0f + Vector3{0.0f, 1.4f, 0.0f};
            effects.SpawnFire(rear, {RandomFloat(-1.0f, 1.0f), 4.0f, RandomFloat(-1.0f, 1.0f)}, 1.0f, 0.5f);
            effects.SpawnSmoke(rear, {0.0f, 5.0f, 0.0f}, 1.3f, 2.6f, {40, 38, 36, 210});
        }
        // Crews do put fires out sometimes - unless it reaches zero hitpoints first.
        tank.burning = std::max(0.0f, tank.burning - dt*0.045f);
        if (tank.hitpoints <= 0.0f) tank.wreck = true;
    }
}



bool TankPointInObstacle(const TankObstacle& obstacle, float x, float y, float z)
{
    if (y > obstacle.h) return false;
    return fabsf(x - obstacle.x) < obstacle.w*0.5f && fabsf(z - obstacle.z) < obstacle.d*0.5f;
}



// Push a tank (treated as a circle) out of every solid obstacle.
void ResolveTankObstacleCollision(Tank& tank, const std::vector<TankObstacle>& obstacles)
{
    float radius = 2.3f;
    for (const TankObstacle& obstacle : obstacles)
    {
        if (obstacle.kind == 2 || obstacle.kind == 6) continue;  // trees and haystacks are soft — tanks crash straight through
        float nearestX = std::clamp(tank.position.x, obstacle.x - obstacle.w*0.5f, obstacle.x + obstacle.w*0.5f);
        float nearestZ = std::clamp(tank.position.z, obstacle.z - obstacle.d*0.5f, obstacle.z + obstacle.d*0.5f);
        float dx = tank.position.x - nearestX;
        float dz = tank.position.z - nearestZ;
        float distanceSquared = dx*dx + dz*dz;
        if (distanceSquared >= radius*radius) continue;
        if (distanceSquared < 0.0001f)
        {
            // Centre inside the box: push out along the shallowest axis.
            float pushX = obstacle.w*0.5f - fabsf(tank.position.x - obstacle.x);
            float pushZ = obstacle.d*0.5f - fabsf(tank.position.z - obstacle.z);
            if (pushX < pushZ) tank.position.x += (tank.position.x < obstacle.x ? -(pushX + radius) : (pushX + radius));
            else tank.position.z += (tank.position.z < obstacle.z ? -(pushZ + radius) : (pushZ + radius));
        }
        else
        {
            float distance = sqrtf(distanceSquared);
            float push = (radius - distance)/distance;
            tank.position.x += dx*push;
            tank.position.z += dz*push;
        }
        tank.speed *= 0.55f;  // crunching into masonry bleeds speed
    }
}



// Cheap line-of-sight check at shell heights against buildings and walls.
bool TankLineOfSightBlocked(const std::vector<TankObstacle>& obstacles, Vector3 from, Vector3 to, bool includeGroves)
{
    Vector3 delta = to - from;
    float distance = Vector3Length(delta);
    int steps = static_cast<int>(distance/8.0f) + 1;
    for (int step = 1; step < steps; ++step)
    {
        float fraction = static_cast<float>(step)/steps;
        Vector3 sample = from + delta*fraction;
        for (const TankObstacle& obstacle : obstacles)
        {
            if (obstacle.kind == 2 && !includeGroves) continue;
            if (TankPointInObstacle(obstacle, sample.x, sample.y, sample.z)) return true;
        }
    }
    return false;
}



// Spotting: a tank is visible if it is close enough and the line to it crosses
// neither masonry nor woodland. Trees stop shells poorly but hide tanks well —
// a forest is concealment, not cover.
bool TankCanSpot(const std::vector<TankObstacle>& obstacles, Vector3 observer, Vector3 target, float maxRange)
{
    float distance = Vector3Distance(observer, target);
    if (distance > maxRange) return false;
    Vector3 eye = observer + Vector3{0.0f, 2.3f, 0.0f};
    Vector3 aim = target + Vector3{0.0f, 1.4f, 0.0f};
    return !TankLineOfSightBlocked(obstacles, eye, aim, true);
}



// The village layout: a loose labyrinth mid-field between the two start lines,
// shifted well east of the airfield runway. Deterministic so both sides always
// fight over the same ground.
std::vector<TankObstacle> BuildTankVillage()
{
    std::vector<TankObstacle> obstacles;
    auto house = [&](float x, float z, float w, float d, float h) { obstacles.push_back({x, z, w, d, h, 0}); };
    auto wall = [&](float x, float z, float w, float d) { obstacles.push_back({x, z, w, d, 1.3f, 1}); };
    auto ruin = [&](float x, float z, float w, float d) { obstacles.push_back({x, z, w, d, 2.2f, 3}); };
    auto grove = [&](float x, float z, float w, float d) { obstacles.push_back({x, z, w, d, 7.0f, 2}); };

    float cx = 430.0f;   // village centre, east of the runway

    // Central cluster around the crossroads.
    house(cx - 30.0f, -30.0f, 14.0f, 10.0f, 5.5f);
    house(cx + 26.0f, -34.0f, 11.0f, 12.0f, 6.5f);
    house(cx - 4.0f, -8.0f, 16.0f, 9.0f, 5.0f);
    house(cx + 34.0f, 4.0f, 10.0f, 9.0f, 5.5f);
    house(cx - 36.0f, 16.0f, 12.0f, 11.0f, 6.0f);
    house(cx + 2.0f, 34.0f, 14.0f, 10.0f, 5.5f);
    house(cx - 14.0f, 52.0f, 10.0f, 8.0f, 4.5f);
    house(cx + 40.0f, 44.0f, 12.0f, 9.0f, 5.0f);
    house(cx + 58.0f, -12.0f, 11.0f, 10.0f, 6.0f);
    house(cx - 62.0f, -6.0f, 12.0f, 9.0f, 5.0f);
    house(cx + 14.0f, -58.0f, 13.0f, 9.0f, 5.5f);
    house(cx - 52.0f, -48.0f, 10.0f, 10.0f, 5.0f);
    house(cx + 64.0f, 24.0f, 9.0f, 8.0f, 4.5f);

    // Ruined shells of buildings — low cover you can shoot over but not through.
    ruin(cx - 20.0f, -52.0f, 9.0f, 7.0f);
    ruin(cx + 46.0f, -46.0f, 8.0f, 8.0f);
    ruin(cx - 44.0f, 38.0f, 8.0f, 7.0f);

    // Field walls stitching the lanes together.
    wall(cx - 12.0f, -34.0f, 22.0f, 0.8f);
    wall(cx + 10.0f, 18.0f, 0.8f, 26.0f);
    wall(cx - 30.0f, 34.0f, 18.0f, 0.8f);
    wall(cx + 52.0f, 10.0f, 0.8f, 20.0f);
    wall(cx - 58.0f, -28.0f, 16.0f, 0.8f);
    wall(cx + 36.0f, -20.0f, 14.0f, 0.8f);
    wall(cx - 6.0f, 58.0f, 20.0f, 0.8f);

    // Tree groves breaking up the open fields around the village.
    grove(cx - 90.0f, 10.0f, 22.0f, 30.0f);
    grove(cx + 92.0f, -30.0f, 26.0f, 24.0f);
    grove(cx - 20.0f, 90.0f, 30.0f, 20.0f);
    grove(cx + 30.0f, -92.0f, 28.0f, 22.0f);
    grove(cx - 96.0f, -70.0f, 20.0f, 18.0f);
    grove(cx + 88.0f, 66.0f, 22.0f, 20.0f);
    grove(cx - 110.0f, 60.0f, 18.0f, 16.0f);
    grove(cx + 100.0f, 90.0f, 20.0f, 18.0f);

    // ---- The wider battlefield: a big map is empty without texture, so the
    // fields all around carry hamlets, orchards, walls and woodland. Tanks
    // crossing the open now pass through concealment — with spotting limited
    // by vegetation, the approach is a hunt rather than a parade.
    // Northern hamlet: the enemy's jumping-off position.
    house(cx - 40.0f, -185.0f, 13.0f, 10.0f, 5.5f);
    house(cx + 8.0f, -192.0f, 11.0f, 9.0f, 5.0f);
    house(cx + 52.0f, -180.0f, 10.0f, 9.0f, 4.5f);
    ruin(cx - 8.0f, -165.0f, 8.0f, 7.0f);
    wall(cx - 20.0f, -175.0f, 24.0f, 0.8f);
    wall(cx + 30.0f, -196.0f, 18.0f, 0.8f);

    // Southern farmstead: a defensive anchor on the player's western flank —
    // deliberately off the central axis so the open field decides the battle.
    house(cx - 150.0f, 195.0f, 14.0f, 10.0f, 5.5f);
    house(cx - 98.0f, 205.0f, 11.0f, 9.0f, 5.0f);
    ruin(cx - 62.0f, 188.0f, 9.0f, 8.0f);
    wall(cx - 122.0f, 188.0f, 26.0f, 0.8f);
    wall(cx - 76.0f, 210.0f, 16.0f, 0.8f);

    // Woodland scattered across the flanking routes east and west.
    grove(cx - 160.0f, -120.0f, 30.0f, 26.0f);
    grove(cx - 185.0f, 20.0f, 26.0f, 30.0f);
    grove(cx - 150.0f, 130.0f, 28.0f, 22.0f);
    grove(cx + 165.0f, -140.0f, 28.0f, 24.0f);
    grove(cx + 190.0f, 10.0f, 24.0f, 28.0f);
    grove(cx + 155.0f, 150.0f, 26.0f, 22.0f);
    grove(cx - 60.0f, -130.0f, 20.0f, 18.0f);
    grove(cx + 70.0f, 130.0f, 22.0f, 18.0f);
    grove(cx - 100.0f, -220.0f, 26.0f, 20.0f);
    grove(cx + 110.0f, 230.0f, 24.0f, 20.0f);
    grove(cx - 220.0f, -60.0f, 24.0f, 22.0f);
    grove(cx + 225.0f, 80.0f, 22.0f, 20.0f);

    // Field walls parceling the open ground into fire pockets.
    wall(cx - 120.0f, -60.0f, 30.0f, 0.8f);
    wall(cx + 130.0f, 40.0f, 28.0f, 0.8f);
    wall(cx - 80.0f, 150.0f, 0.8f, 24.0f);
    wall(cx + 90.0f, -160.0f, 0.8f, 22.0f);
    wall(cx - 160.0f, 60.0f, 22.0f, 0.8f);
    wall(cx + 170.0f, -70.0f, 20.0f, 0.8f);

    // ---- The wider war: the battlefield now stretches far beyond the village —
    // outlying farms, hedgehog anti-tank lines, burnt-out wrecks from the last
    // offensive, haystacks in the fields, orchards and woodland in every
    // direction. Nothing here is decorative: houses and wrecks are hard cover,
    // groves conceal, hedgehogs funnel the attack.
    auto hedgehog = [&](float x, float z) { obstacles.push_back({x, z, 1.7f, 1.7f, 1.25f, 4}); };
    auto wreck = [&](float x, float z, float yaw) { obstacles.push_back({x, z, 3.4f, 7.0f, 2.1f, 5}); (void)yaw; };
    auto haystack = [&](float x, float z) { obstacles.push_back({x, z, 4.2f, 4.2f, 3.6f, 6}); };

    // Northern village — the enemy's assembly area, a second built-up knot.
    house(cx - 60.0f, -330.0f, 14.0f, 10.0f, 5.5f);
    house(cx - 20.0f, -345.0f, 11.0f, 9.0f, 5.0f);
    house(cx + 24.0f, -336.0f, 12.0f, 10.0f, 6.0f);
    house(cx + 68.0f, -328.0f, 10.0f, 9.0f, 4.5f);
    house(cx - 8.0f, -310.0f, 13.0f, 9.0f, 5.5f);
    ruin(cx + 40.0f, -308.0f, 9.0f, 8.0f);
    ruin(cx - 44.0f, -302.0f, 8.0f, 7.0f);
    wall(cx - 34.0f, -322.0f, 22.0f, 0.8f);
    wall(cx + 20.0f, -348.0f, 18.0f, 0.8f);
    wall(cx + 56.0f, -318.0f, 0.8f, 20.0f);

    // Hedgehog lines guarding the northern approach — steel crosses in loose
    // rows that funnel the assault into kill lanes.
    for (int row = 0; row < 3; ++row)
    {
        float zRow = -262.0f - row*14.0f;
        for (int i = 0; i < 9; ++i)
        {
            float x = cx - 120.0f + i*32.0f + (row%2)*15.0f;
            hedgehog(x, zRow + sinf(i*1.7f)*4.0f);
        }
    }
    // A second scattered line on the western flank.
    for (int i = 0; i < 6; ++i)
        hedgehog(cx - 210.0f + i*22.0f, -120.0f + sinf(i*2.3f)*18.0f);

    // Burnt-out wrecks scattered along the old axis of advance — hard cover
    // with a story.
    wreck(cx - 40.0f, -230.0f, 0.3f);
    wreck(cx + 18.0f, -218.0f, -0.5f);
    wreck(cx - 96.0f, -160.0f, 1.2f);
    wreck(cx + 74.0f, -146.0f, 0.8f);
    wreck(cx - 150.0f, -60.0f, -0.4f);
    wreck(cx + 130.0f, -80.0f, 2.1f);
    wreck(cx - 60.0f, 130.0f, 1.7f);
    wreck(cx + 90.0f, 150.0f, -1.1f);
    wreck(cx - 190.0f, 90.0f, 0.6f);
    wreck(cx + 200.0f, -40.0f, 2.8f);

    // Haystacks in the southern and western fields — soft, low cover.
    haystack(cx - 90.0f, 100.0f);
    haystack(cx - 130.0f, 60.0f);
    haystack(cx - 60.0f, 170.0f);
    haystack(cx + 110.0f, 90.0f);
    haystack(cx + 150.0f, 140.0f);
    haystack(cx + 60.0f, 200.0f);
    haystack(cx - 180.0f, -20.0f);
    haystack(cx + 190.0f, 60.0f);

    // Outlying farms anchoring the east and west extremities.
    house(cx - 260.0f, 140.0f, 13.0f, 10.0f, 5.5f);
    house(cx - 236.0f, 158.0f, 10.0f, 8.0f, 4.5f);
    ruin(cx - 282.0f, 120.0f, 8.0f, 7.0f);
    wall(cx - 250.0f, 132.0f, 20.0f, 0.8f);
    house(cx + 264.0f, -180.0f, 12.0f, 9.0f, 5.0f);
    house(cx + 238.0f, -160.0f, 10.0f, 8.0f, 4.5f);
    wall(cx + 250.0f, -172.0f, 0.8f, 22.0f);

    // Deep woodland filling the flanks — the wide flanking moves the big map
    // exists for now pass through real forest.
    grove(cx - 240.0f, -200.0f, 34.0f, 30.0f);
    grove(cx - 280.0f, -60.0f, 30.0f, 34.0f);
    grove(cx - 250.0f, 220.0f, 32.0f, 28.0f);
    grove(cx + 250.0f, -240.0f, 32.0f, 30.0f);
    grove(cx + 285.0f, 20.0f, 30.0f, 32.0f);
    grove(cx + 240.0f, 220.0f, 34.0f, 28.0f);
    grove(cx - 130.0f, -300.0f, 28.0f, 24.0f);
    grove(cx + 140.0f, -290.0f, 26.0f, 26.0f);
    grove(cx - 120.0f, 300.0f, 30.0f, 26.0f);
    grove(cx + 130.0f, 310.0f, 28.0f, 24.0f);
    grove(cx - 40.0f, -380.0f, 26.0f, 22.0f);
    grove(cx + 60.0f, 370.0f, 28.0f, 24.0f);

    // Scattered orchards and single fields in the in-between spaces.
    grove(cx - 70.0f, -90.0f, 16.0f, 14.0f);
    grove(cx + 90.0f, -120.0f, 14.0f, 16.0f);
    grove(cx - 200.0f, 180.0f, 18.0f, 14.0f);
    grove(cx + 200.0f, 180.0f, 16.0f, 16.0f);

    return obstacles;
}



TankVisuals GetTankVisuals(int specIndex)
{
    switch (specIndex)
    {
        // Britain.
        case 0: return {0.55f, 0.07f, false, false, false, false, -0.05f, 0.0f};   // Cruiser Mk IV
        case 1: return {0.50f, 0.07f, false, false, false, true,  0.0f,  0.0f};    // Matilda II — small gun, solid hull
        case 2: return {0.60f, 0.07f, false, false, false, true,  0.0f,  0.0f};    // Valentine
        case 3: return {0.50f, 0.08f, false, false, false, true,  0.05f, 0.0f};    // Churchill
        case 4: return {0.60f, 0.08f, false, false, false, false, 0.0f,  0.3f};    // Cromwell
        case 5: return {0.78f, 0.08f, true,  false, false, false, -0.05f, 0.3f};   // Firefly — very long 17pdr
        case 6: return {0.70f, 0.08f, false, false, true,  false, 0.0f,  0.3f};    // Comet
        // USA.
        case 7: return {0.50f, 0.06f, false, false, false, false, 0.0f,  0.0f};    // M3 Stuart
        case 8: return {0.58f, 0.07f, false, false, false, false, 0.0f,  0.0f};    // M24 Chaffee
        case 9: return {0.45f, 0.08f, false, false, false, true,  0.1f,  0.0f};    // M3 Lee
        case 10: return {0.55f, 0.08f, false, false, true,  false, -0.05f, 0.0f};  // M4 Sherman
        case 11: return {0.65f, 0.08f, false, false, true,  false, -0.05f, 0.0f};  // M4A3E8
        case 12: return {0.75f, 0.07f, false, false, false, false, -0.08f, 0.0f};  // M18 Hellcat — long gun, low hull
        case 13: return {0.70f, 0.09f, false, false, true, false, -0.05f, 0.0f};   // Pershing
        // USSR.
        case 14: return {0.55f, 0.06f, false, false, true, false, 0.05f, 0.0f};    // BT-7
        case 15: return {0.52f, 0.07f, false, false, true, false, 0.05f, 0.0f};    // T-70
        case 16: return {0.62f, 0.08f, false, false, true, false, 0.05f, 0.0f};    // T-34/76
        case 17: return {0.55f, 0.08f, false, false, false, true, 0.0f,  0.0f};    // KV-1
        case 18: return {0.68f, 0.09f, false, false, true, false, 0.0f,  0.0f};    // T-34/85
        case 19: return {0.40f, 0.14f, true,  false, false, true, 0.08f, 0.0f};    // KV-2 — the huge box turret, short fat howitzer
        case 20: return {0.75f, 0.11f, true,  false, true, true,  0.05f, 0.0f};    // IS-2 — fat 122 with brake
        // Axis.
        case 21: return {0.35f, 0.05f, false, false, false, false, 0.0f, 0.3f};    // Panzer I — tiny machine, tiny gun
        case 22: return {0.45f, 0.05f, false, false, false, false, 0.0f, 0.3f};    // Panzer II
        case 23: return {0.55f, 0.07f, false, false, false, false, 0.0f, 0.4f};    // Panzer III
        case 24: return {0.68f, 0.08f, false, true,  false, false, 0.0f, 0.4f};    // Panzer IV H — skirts
        case 25: return {0.80f, 0.10f, true,  false, false, true,  0.0f,  0.4f};   // Tiger I — long 88
        case 26: return {0.82f, 0.08f, false, true,  true,  false, 0.0f,  0.5f};   // Panther — very long 75
        case 27: return {0.85f, 0.10f, true,  true,  true,  true,  0.0f,  0.4f};   // Tiger II
        default: return {0.6f, 0.08f, false, false, false, false, 0.0f, 0.0f};
    }
}



// ---------------------------------------------------------------------------
// Authentic repainting. The scans carry whatever paint the museum piece wore
// on the day it was photographed — often wrong, faded or patched. Instead the
// machines wear their documented wartime colours: measured against reference
// photography (Tiger 131's weathered dunkelgelb reads rgb 107/101/81 in
// shadow, consistent with RAL 7028 in weathered service). Paint is applied
// per-vertex with camo blobs, dust and wear so no two panels match exactly —
// real armour is never one flat colour.
// ---------------------------------------------------------------------------
struct TankPaintScheme
{
    Color base;        // wartime base coat
    Color camo1;       // disruptive blob colour
    Color camo2;       // second blob colour (set a=0 for single-colour camo)
    float camoScale;   // blob frequency — smaller is bigger blobs
    float coverage;    // 0..1 fraction of surface carrying disruption
    Color dust;        // lower-hull dust and mud
};

static float PaintNoise3(float x, float y, float z, unsigned seed)
{
    // Cheap integer-lattice value noise, trilinear-smoothed.
    auto lattice = [](int ix, int iy, int iz, unsigned s) {
        unsigned h = static_cast<unsigned>(ix*374761393 + iy*668265263 + iz*1274126177) ^ s;
        h = (h ^ (h >> 13))*1103515245u;
        return static_cast<float>((h >> 8) & 0xFFFF)/65535.0f;
    };
    int ix = static_cast<int>(floorf(x)), iy = static_cast<int>(floorf(y)), iz = static_cast<int>(floorf(z));
    float fx = x - ix, fy = y - iy, fz = z - iz;
    fx = fx*fx*(3.0f - 2.0f*fx); fy = fy*fy*(3.0f - 2.0f*fy); fz = fz*fz*(3.0f - 2.0f*fz);
    float c000 = lattice(ix, iy, iz, seed),     c100 = lattice(ix + 1, iy, iz, seed);
    float c010 = lattice(ix, iy + 1, iz, seed), c110 = lattice(ix + 1, iy + 1, iz, seed);
    float c001 = lattice(ix, iy, iz + 1, seed), c101 = lattice(ix + 1, iy, iz + 1, seed);
    float c011 = lattice(ix, iy + 1, iz + 1, seed), c111 = lattice(ix + 1, iy + 1, iz + 1, seed);
    float x00 = c000 + (c100 - c000)*fx, x10 = c010 + (c110 - c010)*fx;
    float x01 = c001 + (c101 - c001)*fx, x11 = c011 + (c111 - c011)*fx;
    float y0 = x00 + (x10 - x00)*fy, y1 = x01 + (x11 - x01)*fy;
    return y0 + (y1 - y0)*fz;
}

static TankPaintScheme GetPaintScheme(const std::string& name)
{
    // Colours mixed against the reference photography and documented RAL
    // values — weathered service tone rather than factory-fresh chips.
    if (name == "tiger")
        return {{0x9E, 0x8B, 0x63, 255}, {0x4B, 0x53, 0x3B, 255}, {0x6B, 0x3E, 0x2E, 255}, 0.9f, 0.45f, {128, 106, 74, 255}};   // RAL7028 dunkelgelb + olive/red-brown ambush, exact hex
    if (name == "panzer")
        return {{0x9E, 0x8B, 0x63, 255}, {0x4B, 0x53, 0x3B, 255}, {0x6B, 0x3E, 0x2E, 255}, 1.1f, 0.5f, {118, 98, 70, 255}};
    if (name == "sherman")
        return {{88, 96, 62, 255}, {70, 78, 50, 255}, {0, 0, 0, 0}, 0.8f, 0.18f, {112, 96, 68, 255}};            // olive drab, mostly plain
    if (name == "kv1" || name == "kv2" || name == "is2")
        return {{92, 100, 58, 255}, {78, 86, 50, 255}, {0, 0, 0, 0}, 0.8f, 0.15f, {108, 92, 64, 255}};          // 4BO russian green
    // cruiser and anything else: british SCC15 olive drab
    return {{104, 106, 74, 255}, {90, 92, 62, 255}, {0, 0, 0, 0}, 0.8f, 0.15f, {116, 98, 70, 255}};
}

static void RepaintMesh(Mesh& mesh, const TankPaintScheme& scheme, float minY, float maxY)
{
    if (mesh.colors == nullptr && mesh.vertexCount > 0 && mesh.vertexCount < 65536)
    {
        mesh.colors = static_cast<unsigned char*>(MemAlloc(mesh.vertexCount*4));
        for (int v = 0; v < mesh.vertexCount*4; ++v) mesh.colors[v] = 255;
    }
    if (mesh.colors == nullptr) return;
    float span = std::max(0.01f, maxY - minY);
    for (int v = 0; v < mesh.vertexCount; ++v)
    {
        float x = mesh.vertices[v*3 + 0];
        float y = mesh.vertices[v*3 + 1];
        float z = mesh.vertices[v*3 + 2];

        // Base coat with per-panel brightness variance — paint never lies flat.
        float panelNoise = PaintNoise3(x*2.3f, y*2.3f, z*2.3f, 777u);
        float bright = 0.90f + panelNoise*0.18f;
        float r = scheme.base.r*bright, g = scheme.base.g*bright, b = scheme.base.b*bright;

        // Disruptive camo: two independent noise fields carve blob patches.
        float cn1 = PaintNoise3(x*scheme.camoScale, y*scheme.camoScale, z*scheme.camoScale, 4242u);
        float cn2 = PaintNoise3(x*scheme.camoScale*1.13f + 7.7f, y*scheme.camoScale*1.13f, z*scheme.camoScale*1.13f + 3.1f, 9191u);
        float threshold = 1.0f - scheme.coverage;
        Color camo = scheme.base;
        bool camoHit = false;
        if (cn1 > threshold) { camo = scheme.camo1; camoHit = true; }
        if (scheme.camo2.a > 0 && cn2 > threshold + 0.08f) { camo = scheme.camo2; camoHit = true; }
        if (camoHit)
        {
            // Soft edge: blend rather than hard cut so patches feel sprayed.
            float blend = std::clamp((std::max(cn1, cn2) - threshold)*6.0f, 0.0f, 1.0f);
            r = r + (camo.r*bright - r)*blend;
            g = g + (camo.g*bright - g)*blend;
            b = b + (camo.b*bright - b)*blend;
        }

        // Dust and mud climbing the lower hull — heavy near the ground line.
        float lowNess = 1.0f - std::clamp((y - minY)/(span*0.55f), 0.0f, 1.0f);
        float dustNoise = PaintNoise3(x*3.1f, y*3.1f, z*3.1f, 5150u);
        float dustAmt = lowNess*lowNess*(0.25f + dustNoise*0.45f);
        r = r + (scheme.dust.r - r)*dustAmt;
        g = g + (scheme.dust.g - g)*dustAmt;
        b = b + (scheme.dust.b - b)*dustAmt;

        // Wear: high-frequency darkened flecks — chipped paint and grime.
        float wear = PaintNoise3(x*6.7f, y*6.7f, z*6.7f, 3131u);
        if (wear > 0.78f)
        {
            float chip = (wear - 0.78f)*1.6f;
            r *= 1.0f - chip*0.5f; g *= 1.0f - chip*0.5f; b *= 1.0f - chip*0.45f;
        }

        mesh.colors[v*4 + 0] = static_cast<unsigned char>(std::clamp(r, 0.0f, 255.0f));
        mesh.colors[v*4 + 1] = static_cast<unsigned char>(std::clamp(g, 0.0f, 255.0f));
        mesh.colors[v*4 + 2] = static_cast<unsigned char>(std::clamp(b, 0.0f, 255.0f));
        mesh.colors[v*4 + 3] = 255;
    }
}


// ---------------------------------------------------------------------------
// Net-aware hit authority: shells are simulated on the shooter's machine, but
// only the victim's owner may apply damage. Remote victims report instead.
// ---------------------------------------------------------------------------
static void ApplyTankDamageNetAware(Tank& target, float damage, uint8_t shooterNet, Vector3 hitPosition)
{
    if (target.remoteControlled)
    {
        LanQueueTankHit(target.netId, shooterNet, damage, hitPosition);
        return;
    }
    target.hitpoints -= damage;
}

// ---------------------------------------------------------------------------
// Track stripping: the scan models carry their own baked-in track and wheel
// geometry — static, often noisy, always wrong once the machine moves. The
// animated running gear replaces it wholesale, so the originals have to GO:
// any triangle in the lower-outer zone of the hull (where tracks and wheels
// physically live) is cut from the mesh. Vertices are left orphaned in the
// buffer — rebuilding only the index list keeps this fast and simple.
// ---------------------------------------------------------------------------
static void StripTracksFromHull(Model& hull, const BoundingBox& box)
{
    float minY = box.min.y, maxY = box.max.y;
    float halfW = std::max(fabsf(box.min.x), fabsf(box.max.x));
    if (halfW < 0.01f) return;
    float yCut = minY + (maxY - minY)*0.46f;    // below this height...
    float xCut = halfW*0.55f;                   // ...and outside this width: track territory

    for (int m = 0; m < hull.meshCount; ++m)
    {
        Mesh& mesh = hull.meshes[m];
        if (mesh.indices == nullptr || mesh.triangleCount == 0) continue;
        int kept = 0;
        for (int t = 0; t < mesh.triangleCount; ++t)
        {
            unsigned short i0 = mesh.indices[t*3 + 0];
            unsigned short i1 = mesh.indices[t*3 + 1];
            unsigned short i2 = mesh.indices[t*3 + 2];
            float cx = (mesh.vertices[i0*3] + mesh.vertices[i1*3] + mesh.vertices[i2*3])/3.0f;
            float cy = (mesh.vertices[i0*3 + 1] + mesh.vertices[i1*3 + 1] + mesh.vertices[i2*3 + 1])/3.0f;
            bool trackZone = cy < yCut && fabsf(cx) > xCut;
            if (!trackZone)
            {
                mesh.indices[kept*3 + 0] = i0;
                mesh.indices[kept*3 + 1] = i1;
                mesh.indices[kept*3 + 2] = i2;
                ++kept;
            }
        }
        mesh.triangleCount = kept;
    }
}

TankModelAsset& GetTankModelAsset(const char* name)
{
    static std::unordered_map<std::string, TankModelAsset> cache;
    TankModelAsset& asset = cache[name];
    if (asset.attempted) return asset;
    asset.attempted = true;

    std::filesystem::path base = std::filesystem::path(GetApplicationDirectory()) / "assets/models";
    std::string hullPath = (base / (std::string(name) + "_hull.glb")).string();
    std::string turretPath = (base / (std::string(name) + "_turret.glb")).string();
    if (!FileExists(hullPath.c_str()) || !FileExists(turretPath.c_str())) return asset;

    Model hull = LoadModel(hullPath.c_str());
    Model turret = LoadModel(turretPath.c_str());
    if (hull.meshCount == 0 || turret.meshCount == 0) return asset;

    // Measure the hull so the model can be normalised onto the spec's real length.
    BoundingBox box = GetMeshBoundingBox(hull.meshes[0]);
    for (int i = 1; i < hull.meshCount; ++i)
    {
        BoundingBox other = GetMeshBoundingBox(hull.meshes[i]);
        box.min = Vector3Min(box.min, other.min);
        box.max = Vector3Max(box.max, other.max);
    }
    asset.modelLength = std::max(0.01f, box.max.z - box.min.z);
    asset.groundClearance = -box.min.y;   // lift so the tracks rest on the dirt

    // Track stripping happens offline in the asset pipeline now — the GLBs
    // arrive already clean, canonicalised, hole-filled and winding-fixed.


    // The turret pivot comes from the offline pipeline's sidecar json — parse
    // the three floats with a minimum of ceremony.
    asset.pivot = {0.0f, 1.2f, 0.0f};
    std::ifstream meta(base / (std::string(name) + ".json"));
    if (meta.good())
    {
        std::string text((std::istreambuf_iterator<char>(meta)), std::istreambuf_iterator<char>());
        auto readArray = [&](const char* key, float* out3) {
            size_t at = text.find(key);
            if (at == std::string::npos) return;
            at = text.find('[', at);
            if (at == std::string::npos) return;
            if (sscanf(text.c_str() + at + 1, "%f,%f,%f", out3, out3 + 1, out3 + 2) == 3) {}
        };
        float pivot[3] = {};
        readArray("pivot", pivot);
        asset.pivot = {pivot[0], pivot[1], pivot[2]};
        float dims[3] = {};
        readArray("hullWidth", dims);
        if (dims[0] > 0.01f) asset.hullWidth = dims[0];
        float pitch[3] = {};
        size_t at = text.find("padPitch");
        if (at != std::string::npos)
        {
            at = text.find(':', at);
            if (at != std::string::npos) asset.padPitch = static_cast<float>(atof(text.c_str() + at + 1));
        }
    }

    // The tread atlas: neutral white everywhere except the rolled strip —
    // non-track UVs sit on white so the camo repaint is untouched, while the
    // scan's own track geometry unwraps onto the scrolling tread steel.
    static Texture2D treadAtlas = {};
    static bool treadTried = false;
    if (!treadTried)
    {
        treadTried = true;
        if (FileExists(AppRelativePath("assets/textures/tread_atlas.png").c_str()))
        {
            treadAtlas = LoadTexture(AppRelativePath("assets/textures/tread_atlas.png").c_str());
            SetTextureFilter(treadAtlas, TEXTURE_FILTER_ANISOTROPIC_16X);
            SetTextureWrap(treadAtlas, TEXTURE_WRAP_REPEAT);
        }
    }
    for (int i = 0; i < hull.materialCount; ++i)
    {
        hull.materials[i].maps[MATERIAL_MAP_DIFFUSE].color = WHITE;
        if (treadAtlas.id > 0) hull.materials[i].maps[MATERIAL_MAP_DIFFUSE].texture = treadAtlas;
    }
    for (int i = 0; i < turret.materialCount; ++i)
    {
        turret.materials[i].maps[MATERIAL_MAP_DIFFUSE].color = WHITE;
        if (treadAtlas.id > 0) turret.materials[i].maps[MATERIAL_MAP_DIFFUSE].texture = treadAtlas;
    }

    // Authentic wartime repaint — applied BEFORE the track strip's re-upload
    // so one upload carries everything.
    // Authentic camo is baked into COLOR_0 by the offline pipeline — the mesh
    // loads correct straight from disk, no runtime re-upload uncertainty.

    // Measure the scan's own track geometry straight from the hull vertices:
    // the lower-side band of the mesh IS the running gear, so its lateral
    // centre, outer face, length and height tell the animated track overlay
    // exactly where the model's tracks live — no spec-sheet guesswork.
    {
        float minY = box.min.y, maxY = box.max.y;
        float halfW = std::max(fabsf(box.min.x), fabsf(box.max.x));
        float lowCut = minY + (maxY - minY)*0.52f;   // running gear lives below the hull midline
        float sumX[2] = {}, sumOuter[2] = {};
        int cntX[2] = {}, cntOuter[2] = {};
        float zMin[2] = {1e9f, 1e9f}, zMax[2] = {-1e9f, -1e9f};
        float yMin[2] = {1e9f, 1e9f}, yMax[2] = {-1e9f, -1e9f};
        for (int m = 0; m < hull.meshCount; ++m)
        {
            const Mesh& mesh = hull.meshes[m];
            for (int v = 0; v < mesh.vertexCount; ++v)
            {
                float x = mesh.vertices[v*3 + 0];
                float y = mesh.vertices[v*3 + 1];
                float z = mesh.vertices[v*3 + 2];
                if (y > lowCut) continue;
                int side = x < 0.0f ? 0 : 1;
                float ax = fabsf(x);
                if (ax < halfW*0.45f) continue;   // skip the belly — tracks are the wide lower mass
                sumX[side] += ax; cntX[side]++;
                zMin[side] = std::min(zMin[side], z); zMax[side] = std::max(zMax[side], z);
                yMin[side] = std::min(yMin[side], y); yMax[side] = std::max(yMax[side], y);
                if (ax > halfW*0.82f) { sumOuter[side] += ax; cntOuter[side]++; }
            }
        }
        int side = (cntX[0] >= cntX[1]) ? 0 : 1;   // symmetric anyway — use the denser side
        if (cntX[side] > 24)
        {
            asset.trackCenterX = sumX[side]/cntX[side];
            asset.trackOuterX = cntOuter[side] > 8 ? sumOuter[side]/cntOuter[side] : asset.trackCenterX*1.1f;
            asset.trackZHalf = (zMax[side] - zMin[side])*0.5f;
            asset.trackYBottom = yMin[side];
            asset.trackYTop = yMax[side];
            asset.trackMeasured = true;
        }
    }

    asset.hull = hull;
    asset.turret = turret;
    asset.loaded = true;
    return asset;
}



// Simple driving input applied per-frame.
void DriveTank(Tank& tank, float throttleInput, float steerInput, float dt)
{
    if (!tank.active || tank.wreck || tank.trackDamage > 0.0f) return;
    const TankSpec& spec = GetTankSpec(tank.specIndex);

    float target = 0.0f;
    if (throttleInput > 0.0f) target = spec.maxSpeed*throttleInput;
    else if (throttleInput < 0.0f) target = spec.reverseSpeed*throttleInput;  // throttleInput negative -> reverse

    float accel = (fabsf(target) > fabsf(tank.speed)) ? 6.5f : 9.5f;
    if (tank.speed < target) tank.speed = std::min(target, tank.speed + accel*dt);
    else tank.speed = std::max(target, tank.speed - accel*dt);

    // Tracked vehicles can neutral-steer in place; turning bleeds a little speed.
    float traverse = spec.hullTraverse*(fabsf(tank.speed) > 1.0f ? 0.85f : 1.1f);
    tank.hullYaw += steerInput*traverse*dt;
    tank.speed *= 1.0f - fabsf(steerInput)*0.25f*dt;
}



// Coaxial machine gun: rifle-calibre streams with real spread. Useless against
// plate — but a face already holed by a shell is soft, tracks are soft, and
// every burst hoses the target with tracers.
void FireTankMachineGun(Tank& tank, std::vector<TankShell>& shells, EffectSystem& effects, float dt)
{
    if (!tank.active || tank.wreck) return;
    tank.mgTimer -= dt;
    if (tank.mgTimer > 0.0f) return;
    tank.mgTimer = 0.075f;   // ~800rpm cyclic

    float spread = 0.012f;
    float yaw = tank.turretYaw + RandomFloat(-spread, spread);
    float elev = tank.gunElevation + RandomFloat(-spread, spread);
    Vector3 forward = {sinf(yaw)*cosf(elev), sinf(elev), cosf(yaw)*cosf(elev)};
    const TankSpec& spec = GetTankSpec(tank.specIndex);

    TankShell bullet;
    bullet.shellType = static_cast<int>(TankShellType::AP);
    bullet.position = tank.position + Vector3{0.0f, 1.7f, 0.0f} + forward*1.6f;
    bullet.origin = bullet.position;
    bullet.velocity = forward*840.0f;
    bullet.penetration = 13.0f;   // rifle calibre — holes and tracks only
    bullet.damage = 2.5f;
    bullet.ownerId = tank.id;
    bullet.faction = tank.faction;
    bullet.life = 1.6f;
    shells.push_back(bullet);
    effects.SpawnSpark(bullet.position, forward*30.0f);
}



void FireTankGun(Tank& tank, std::vector<TankShell>& shells, EffectSystem& effects, bool audible, Sound gunSound)
{
    if (!tank.active || tank.wreck || tank.reloadTimer > 0.0f || tank.gunDamage >= 1.0f) return;
    const TankSpec& spec = GetTankSpec(tank.specIndex);

    Vector3 turretForward = {sinf(tank.turretYaw)*cosf(tank.gunElevation), sinf(tank.gunElevation), cosf(tank.turretYaw)*cosf(tank.gunElevation)};
    Vector3 muzzle = tank.position + Vector3{0.0f, 1.66f, 0.0f} + turretForward*(spec.length*0.72f);

    float shellPen = 0.0f;
    float shellDamage = 0.0f;
    float shellVelocity = 0.0f;
    GetShellStats(spec.gun, static_cast<TankShellType>(tank.shellType), shellPen, shellDamage, shellVelocity);

    TankShell shell;
    shell.shellType = tank.shellType;
    shell.position = muzzle;
    shell.origin = muzzle;
    shell.velocity = turretForward*shellVelocity;
    // Thunder-metal shells: harder penetrators, better caps, more filler —
    // +15% penetration and +10% damage per level. This is what lets a maxed
    // machine punch straight through stock plates of its own class.
    shell.penetration = shellPen*(1.0f + 0.15f*tank.upShells);
    shell.damage = shellDamage*(1.0f + 0.10f*tank.upShells);
    shell.ownerId = tank.id;
    shell.faction = tank.faction;
    shell.life = 5.0f;

    // A battered gun throws its shells wide and the crew fights the damaged
    // breech — reloads take longer. (Applied before the copy lands in the
    // vector — the scatter used to vanish into a dead local.)
    if (tank.gunDamage > 0.0f)
    {
        float scatter = tank.gunDamage*0.03f;
        shell.velocity.x += RandomFloat(-scatter, scatter)*shellVelocity;
        shell.velocity.y += RandomFloat(-scatter, scatter)*shellVelocity*0.5f;
        shell.velocity.z += RandomFloat(-scatter, scatter)*shellVelocity;
    }
    shells.push_back(shell);
    ++g_dbgTankShotsFired;
    if (tank.faction == 0) ++g_dbgAllyShots; else ++g_dbgEnemyShots;

    // Reload: thunder-metal crew training speeds the drill 12% a level; a
    // machine down to three men loads slow and desperate.
    float crewFactor = (1.0f - 0.12f*tank.upCrew)*(tank.crew <= 3 ? 1.35f : 1.0f);
    tank.reloadTimer = spec.gun.reloadTime*(1.0f + tank.gunDamage*0.7f)*crewFactor;
    effects.SpawnFire(muzzle, turretForward*18.0f, 1.5f, 0.18f);
    effects.SpawnSmoke(muzzle, {turretForward.x*10.0f, 3.5f, turretForward.z*10.0f}, 1.8f, 1.6f, {150, 145, 135, 170});
    if (audible) PlaySound(gunSound);
}



// Shell flight with gravity, terrain impact and armour resolution. Returns a
// score increment and player hit feedback through the reference parameters.
void UpdateTankShells(std::vector<TankShell>& shells, std::vector<Tank>& tanks, EffectSystem& effects, float dt,
                      Sound explosionSound, float& hitMarkerTimer, float& playerHitTimer, int& playerHitCount,
                      int& score, int& playerScore, int& thunderMetal, int& sortieMetal, float& ricochetTimer)
{
    for (TankShell& shell : shells)
    {
        if (!shell.active) continue;
        shell.velocity.y -= 9.8f*dt;
        shell.life -= dt;
        if (shell.life <= 0.0f) { shell.active = false; continue; }

        // Substepped movement: a shell covers many metres per frame and would
        // otherwise tunnel straight through a tank without ever overlapping it.
        float frameTravel = Vector3Length(shell.velocity)*dt;
        int steps = std::max(1, static_cast<int>(frameTravel/2.0f) + 1);
        Vector3 stepMove = shell.velocity*(dt/steps);
        Tank* hitTarget = nullptr;
        Vector3 hitPosition = shell.position;
        bool groundImpact = false;

        for (int step = 0; step < steps && hitTarget == nullptr && !groundImpact; ++step)
        {
            shell.position += stepMove;

            if (shell.position.y <= 0.0f)
            {
                groundImpact = true;
                break;
            }

            // Buildings and walls stop shells: a masonry impact ends the shot.
            if (gTankObstacles != nullptr)
            {
                for (const TankObstacle& obstacle : *gTankObstacles)
                {
                    if (obstacle.kind == 2) continue;  // tree groves don't stop shells
                    if (TankPointInObstacle(obstacle, shell.position.x, shell.position.y, shell.position.z))
                    {
                        groundImpact = true;
                        break;
                    }
                }
                if (groundImpact) break;
            }

            for (Tank& target : tanks)
            {
                if (!target.active || target.wreck || target.faction == shell.faction || target.id == shell.ownerId) continue;
                Vector3 relative = shell.position - target.position;
                float closestSoFar = Vector3Length(relative);
                if (closestSoFar < shell.debugClosest) shell.debugClosest = closestSoFar;
                const TankSpec& targetSpec = GetTankSpec(target.specIndex);
                float hitX = 0.0f;
                float hitZ = 0.0f;
                TankWorldToHull(target, relative, hitX, hitZ);
                // Oriented-box proximity test in the hull frame.
                if (fabsf(hitX) > targetSpec.width*0.55f || fabsf(hitZ) > targetSpec.length*0.5f) continue;
                if (relative.y < 0.0f || relative.y > 2.3f) continue;

                hitTarget = &target;
                hitPosition = shell.position;
                break;
            }
        }

        if (groundImpact)
        {
            shell.active = false;

            Vector3 dirt = shell.position;
            dirt.y = 0.2f;
            effects.SpawnSmoke(dirt, {0.0f, 5.0f, 0.0f}, 1.5f, 1.2f, {120, 100, 75, 190});
            effects.SpawnDebris(dirt, {RandomFloat(-3.0f, 3.0f), 7.0f, RandomFloat(-3.0f, 3.0f)}, {0.2f, 0.2f, 0.2f}, {110, 95, 70, 255}, false);
            continue;
        }

        if (hitTarget != nullptr)
        {
            shell.active = false;
            ++g_dbgTankHits;
            Tank& target = *hitTarget;
            bool killed = false;
            float travelDistance = Vector3Distance(hitPosition, shell.origin);
            Vector3 shellDir = SafeNormalize(shell.velocity);
            int shooterTier = -1;
            for (const Tank& shooter : tanks)
            {
                if (shooter.id == shell.ownerId) { shooterTier = GetTankSpec(shooter.specIndex).tier; break; }
            }
            TankPenResult result = ResolveTankHit(target, shellDir, hitPosition, shell.penetration, shell.damage,
                                                  travelDistance, effects, killed, static_cast<TankShellType>(shell.shellType), shooterTier);
            if (result == TankPenResult::Penetration || result == TankPenResult::AmmoRack)
            {
                ++g_dbgTankPens;
                if (shell.faction == 0) ++g_dbgAllyPens; else ++g_dbgEnemyPens;
            }
            else if (result == TankPenResult::Ricochet)
            {
                ++g_dbgTankRicochets;
                if (shell.faction == 0) ++g_dbgAllyRicos; else ++g_dbgEnemyRicos;
            }
            else ++g_dbgTankTracks;
            if (shell.faction == 0) ++g_dbgAllyHits; else ++g_dbgEnemyHits;
            bool byPlayer = shell.ownerId == 0;
            if (byPlayer)
            {
                playerHitTimer = std::max(playerHitTimer, 0.5f);
                if (result == TankPenResult::Penetration || result == TankPenResult::AmmoRack || result == TankPenResult::TrackHit)
                {
                    hitMarkerTimer = std::max(hitMarkerTimer, 0.32f);
                    ++playerHitCount;
                }
                else if (result == TankPenResult::Ricochet)
                {
                    ricochetTimer = 1.1f;
                }
            }
            if (killed)
            {
                // The brew-up: a massive fireball, a shower of burning debris,
                // and the smoke column that marks the kill across the field.
                float blast = result == TankPenResult::AmmoRack ? 3.4f : 2.4f;
                Vector3 blastCentre = target.position + Vector3{0.0f, 1.2f, 0.0f};
                effects.SpawnExplosion(blastCentre, {0.0f, 2.0f, 0.0f}, blast);
                effects.SpawnFire(blastCentre, {0.0f, 6.0f, 0.0f}, 3.2f, 0.9f);
                effects.SpawnFire(blastCentre, {0.0f, 3.5f, 0.0f}, 2.4f, 1.3f);
                for (int frag = 0; frag < 14; ++frag)
                {
                    effects.SpawnDebris(blastCentre,
                                        {RandomFloat(-14.0f, 14.0f), RandomFloat(8.0f, 22.0f), RandomFloat(-14.0f, 14.0f)},
                                        {RandomFloat(0.15f, 0.5f), RandomFloat(0.15f, 0.5f), RandomFloat(0.15f, 0.5f)},
                                        {60, 50, 42, 255}, true);
                }
                effects.SpawnSmoke(blastCentre, {0.0f, 7.0f, 0.0f}, 3.0f, 6.5f, {30, 28, 26, 220});
                PlaySound(explosionSound);
                if (byPlayer)
                {
                    ++score;
                    ++playerScore;
                    thunderMetal += 100;
                    sortieMetal += 100;
                    g_killAnalysis.timer = 4.2f;
                    snprintf(g_killAnalysis.targetName, sizeof(g_killAnalysis.targetName), "%s", GetTankSpec(target.specIndex).name);
                    g_killAnalysis.muzzle = shell.origin;
                }
            }
        }
    }

    shells.erase(std::remove_if(shells.begin(), shells.end(), [](const TankShell& shell) {
        return !shell.active;
    }), shells.end());
}



// Tank AI: close to a comfortable engagement range, keep the thick front toward
// the enemy like any sane crew, lay the gun with ballistic compensation, and
// fire when the solution is good.
void UpdateTankAI(Tank& tank, std::vector<Tank>& tanks, std::vector<TankShell>& shells, EffectSystem& effects, float dt, Sound gunSound)
{
    if (!tank.active || tank.wreck || tank.player) return;
    const TankSpec& spec = GetTankSpec(tank.specIndex);
    tank.reloadTimer = std::max(0.0f, tank.reloadTimer - 0.0f);  // timer decremented centrally

    // Nearest living hostile.
    Tank* target = nullptr;
    float bestDistance = 1e9f;
    for (Tank& other : tanks)
    {
        if (!other.active || other.wreck || other.faction == tank.faction) continue;
        float distance = Vector3Distance(other.position, tank.position);
        if (distance < bestDistance)
        {
            bestDistance = distance;
            target = &other;
        }
    }
    if (target == nullptr)
    {
        DriveTank(tank, 0.0f, 0.0f, dt);
        return;
    }

    // Target stickiness: a gunner tracking a target does not abandon it because
    // another hostile edges a metre closer — switching constantly would never
    // let the lay settle. The current target is kept unless a different hostile
    // is decisively closer or it dies or vanishes.
    if (tank.acquireTargetId >= 0)
    {
        for (Tank& other : tanks)
        {
            if (other.id != tank.acquireTargetId || !other.active || other.wreck || other.faction == tank.faction) continue;
            float currentDistance = Vector3Distance(other.position, tank.position);
            if (currentDistance < bestDistance*1.3f)
            {
                target = &other;
                bestDistance = currentDistance;
            }
            break;
        }
    }

    // Lead the target: shell flight time at this range times its ground speed.
    float flightTime = bestDistance/spec.gun.muzzleVelocity;
    Vector3 targetVelocity = TankHullForward(target->hullYaw)*target->speed;
    Vector3 leadPosition = target->position + targetVelocity*flightTime;
    Vector3 toTarget = leadPosition - tank.position;
    float desiredYaw = atan2f(toTarget.x, toTarget.z);

    // The village lanes are a maze no reactive steering can thread — tanks
    // whose target lies in or beyond the village swing wide around the
    // outskirts instead, splitting east and west so attacks develop as
    // pincers. The village itself becomes a strongpoint to fight for rather
    // than a trap that swallows the attack.
    {
        float villageX = 430.0f;
        bool tankNorth = tank.position.z < -80.0f;
        bool targetBeyond = target->position.z > 60.0f;
        bool targetInside = fabsf(target->position.x - villageX) < 85.0f && fabsf(target->position.z) < 80.0f;
        if (tank.flankSide == 0 && tankNorth && (targetBeyond || targetInside))
            tank.flankSide = tank.position.x < villageX ? -1 : 1;
        if (tank.flankSide != 0)
        {
            if (tank.position.z > 95.0f || bestDistance < 130.0f) tank.flankSide = 0;
            else
            {
                float waypointX = villageX + tank.flankSide*115.0f;
                float waypointZ = 95.0f;
                desiredYaw = atan2f(waypointX - tank.position.x, waypointZ - tank.position.z);
            }
        }
    }

    // Hull straight at the target: present the front armour while closing.
    // Frontal armour at long range defeats most guns of the era, so the only
    // winning move is to close — inside a hundred metres penetration is near
    // certain, weak spots are hittable, and the melee produces side shots as
    // the lines pass through each other.
    float hullError = desiredYaw - tank.hullYaw;
    while (hullError > PI) hullError -= 2.0f*PI;
    while (hullError < -PI) hullError += 2.0f*PI;
    float steer = std::clamp(hullError*1.6f, -1.0f, 1.0f);

    // Close decisively; only a point-blank target is worth backing off from.
    float throttle = 0.0f;
    if (bestDistance > 220.0f) throttle = 0.95f;
    else if (bestDistance > 90.0f) throttle = 0.6f;
    else if (bestDistance < 40.0f) throttle = -0.35f;
    else throttle = 0.15f;

    // Obstacle avoidance: probe ahead of the hull and steer around masonry
    // rather than grinding against it. The chosen side is committed to for a
    // while — re-deciding every frame oscillates the steering and wedges the
    // tank against the wall it is trying to avoid.
    tank.avoidHold = std::max(0.0f, tank.avoidHold - dt);
    if (gTankObstacles != nullptr && fabsf(throttle) > 0.05f)
    {
        Vector3 hullForward = TankHullForward(tank.hullYaw);
        for (float probe = 6.0f; probe <= 14.0f; probe += 4.0f)
        {
            float probeX = tank.position.x + hullForward.x*probe;
            float probeZ = tank.position.z + hullForward.z*probe;
            for (const TankObstacle& obstacle : *gTankObstacles)
            {
                if (obstacle.kind == 2) continue;
                float margin = 3.0f;
                if (fabsf(probeX - obstacle.x) < obstacle.w*0.5f + margin && fabsf(probeZ - obstacle.z) < obstacle.d*0.5f + margin)
                {
                    if (tank.avoidHold <= 0.0f)
                    {
                        // Steer toward whichever side of the building is nearer.
                        float sideSign = (probeX - obstacle.x)*hullForward.z - (probeZ - obstacle.z)*hullForward.x;
                        tank.avoidDir = sideSign > 0.0f ? -1.0f : 1.0f;
                        tank.avoidHold = 1.3f;
                    }
                    steer = tank.avoidDir*0.6f;
                    probe = 99.0f;
                    break;
                }
            }
        }
    }

    // Unstick: if the tank wants to move but barely does — wedged into a lane
    // dead-end or bellied on a wall — back out with a hard turn for a moment.
    if (tank.reverseTimer > 0.0f)
    {
        tank.reverseTimer -= dt;
        throttle = -0.75f;
        steer = tank.avoidDir*0.7f;
    }
    else if (fabsf(throttle) > 0.3f && fabsf(tank.speed) < 0.7f && tank.trackDamage <= 0.0f)
    {
        tank.stuckTimer += dt;
        if (tank.stuckTimer > 2.5f)
        {
            tank.stuckTimer = 0.0f;
            tank.reverseTimer = 1.6f;
            tank.avoidDir = (tank.id % 2 == 0) ? 1.0f : -1.0f;
        }
    }
    else tank.stuckTimer = std::max(0.0f, tank.stuckTimer - dt*2.0f);

    // Wingmen fight as a unit with the player rather than charging alone into
    // the enemy line: they hold position until the player advances or the
    // enemy closes in.
    if (tank.faction == 0 && !tank.player)
    {
        const Tank* playerTank = nullptr;
        for (const Tank& other : tanks)
        {
            if (other.player) { playerTank = &other; break; }
        }
        if (playerTank != nullptr)
        {
            float playerDistance = Vector3Distance(playerTank->position, tank.position);
            bool enemyClose = bestDistance < 260.0f;
            if (!enemyClose)
            {
                if (playerDistance < 90.0f) throttle = std::min(throttle, 0.0f);
                else
                {
                    // Fall back toward the player instead of the enemy.
                    Vector3 toPlayer = playerTank->position - tank.position;
                    float playerYaw = atan2f(toPlayer.x, toPlayer.z);
                    float playerErr = playerYaw - tank.hullYaw;
                    while (playerErr > PI) playerErr -= 2.0f*PI;
                    while (playerErr < -PI) playerErr += 2.0f*PI;
                    steer = std::clamp(playerErr*1.6f, -1.0f, 1.0f);
                    throttle = 0.8f;
                }
            }
        }
    }
    // Wandering a touch while closing makes them harder to hit.
    float wander = sinf(static_cast<float>(GetTime())*0.7f + tank.aiWobble)*0.22f;
    DriveTank(tank, throttle, std::clamp(steer + wander*throttle, -1.0f, 1.0f), dt);

    // Turret lays precisely onto the target.
    float turretError = desiredYaw - tank.turretYaw;
    while (turretError > PI) turretError -= 2.0f*PI;
    while (turretError < -PI) turretError += 2.0f*PI;
    float turretStep = spec.turretTraverse*dt;
    tank.turretYaw += std::clamp(turretError, -turretStep, turretStep);

    // Ballistic firing solution: at range d the shell is in the air for t = d/v
    // and gravity pulls it down g*t^2/2 — the gun must be elevated to compensate,
    // plus the small height difference between the muzzle and the aim point on
    // the target hull. Computed exactly and applied directly: the gunner knows
    // his ballistics.
    float flightTimeForDrop = bestDistance/spec.gun.muzzleVelocity;
    float drop = 4.9f*flightTimeForDrop*flightTimeForDrop;
    float targetHeightDifference = (target->position.y + 0.62f) - (tank.position.y + 1.66f);
    float elevation = atan2f(targetHeightDifference + drop, bestDistance);
    tank.gunElevation += (elevation - tank.gunElevation)*std::min(dt*4.0f, 1.0f);

    // Fire when the gun is on and the target is worth a shell. The elevation
    // tolerance must be far tighter than the correction itself, which is only
    // a few milliradians at typical engagement ranges.
    tank.aiFireTimer -= dt;
    bool laidOn = fabsf(turretError) < 0.03f && fabsf(elevation - tank.gunElevation) < 0.0025f;
    bool blocked = false;
    if (laidOn && gTankObstacles != nullptr)
    {
        Vector3 muzzleHeight = tank.position + Vector3{0.0f, 1.66f, 0.0f};
        Vector3 aimHeight = target->position + Vector3{0.0f, 0.9f, 0.0f};
        blocked = TankLineOfSightBlocked(*gTankObstacles, muzzleHeight, aimHeight);
    }
    // Vision-limited acquisition: woodland and masonry conceal the target, and
    // the crew needs a moment of tracking before the first round goes out.
    bool targetVisible = gTankObstacles == nullptr
        || TankCanSpot(*gTankObstacles, tank.position, target->position, 780.0f);
    if (!targetVisible)
    {
        // Losing sight does not erase the track — a target ducking behind a
        // treeline for a moment is still being watched. Only a long-vanished
        // or switched target resets the lay.
        tank.acquireTime = std::max(0.0f, tank.acquireTime - dt*0.5f);
        if (tank.acquireTime <= 0.0f) tank.acquireTargetId = -1;
    }
    else
    {
        if (tank.acquireTargetId != target->id)
        {
            tank.acquireTargetId = target->id;
            tank.acquireTime = 0.0f;
            // Close targets are acquired fast — a tank a hundred metres away
            // in the open is impossible to miss; a distant shape in the treeline
            // takes the crew a moment to be sure of.
            tank.acquireNeed = RandomFloat(1.2f, 2.8f)*std::clamp(bestDistance/420.0f, 0.22f, 1.0f);
            if (target != nullptr) tank.acquireNeed *= 1.0f + 0.30f*target->upCamo;
        }
        tank.acquireTime += dt;
    }
    bool acquired = tank.acquireTime >= tank.acquireNeed && tank.acquireTargetId == target->id;
    if (laidOn && !blocked && acquired && bestDistance < 850.0f && tank.aiFireTimer <= 0.0f && tank.reloadTimer <= 0.0f)
    {
        // WW2 gunnery was not laser precise: a touch of dispersion grows with range.
        float dispersion = bestDistance/850.0f*0.011f;
        float yawBefore = tank.turretYaw;
        tank.turretYaw = yawBefore + RandomFloat(-dispersion, dispersion);
        tank.gunElevation += RandomFloat(-dispersion*0.4f, dispersion*0.4f);
        FireTankGun(tank, shells, effects, false, gunSound);
        tank.turretYaw = yawBefore;
        tank.aiFireTimer = RandomFloat(0.4f, 1.6f);
    }
}



// Tank battle spawn: opposing lines across an open field, allies beside the
// player. The player is always index 0 with id 0, matching the aircraft rules.
void ResetTankScenario(std::vector<Tank>& tanks, int playerSpecIndex, Nation playerNation)
{
    tanks.clear();
    int base = GetTankNationBase(playerNation);
    int count = GetTankNationCount(playerNation);

    if (g_ffaMode)
    {
        // Free-for-all: no teams, no allies — every machine is its own faction
        // and everyone is a valid target for everyone. The field is a mixed bag
        // of nations and tiers around the player's.
        Tank player;
        ResetTank(player, {430.0f, 0.0f, 290.0f}, PI, true, 0, 1, playerSpecIndex);
        tanks.push_back(player);
        for (int i = 0; i < 12; ++i)
        {
            Tank enemy;
            int spec = GetRandomValue(0, kTankSpecCount - 1);
            if (GetRandomValue(0, 1) == 0)
                spec = std::clamp(playerSpecIndex + GetRandomValue(-8, 8), 0, kTankSpecCount - 1);
            float angle = static_cast<float>(i)/12.0f*2.0f*PI;
            ResetTank(enemy, {player.position.x + sinf(angle)*220.0f, 0.0f, player.position.z - 160.0f + cosf(angle)*220.0f},
                      angle + PI, false, 10 + i, 2 + i, spec);
            tanks.push_back(enemy);
        }
        return;
    }

    Tank playerTank;
    ResetTank(playerTank, {430.0f, 0.0f, 290.0f}, PI, true, 0, 0, playerSpecIndex);
    tanks.push_back(playerTank);

    // Five allied wingmen in the line, rolling machines matched around the
    // player's tier with the same spread the enemy team rolls.
    for (int wingman = 0; wingman < 5; ++wingman)
    {
        Tank ally;
        int row = std::clamp((playerSpecIndex - base) + GetRandomValue(-1, 1), 0, count - 1);
        ResetTank(ally, {404.0f - wingman*24.0f, 0.0f, 302.0f + wingman*13.0f}, PI, false, 1 + wingman, 0, base + row);
        tanks.push_back(ally);
    }

    // The enemy assault: eight machines from the chosen opposition matchup.
    for (int enemyIndex = 0; enemyIndex < 8; ++enemyIndex)
    {
        Tank enemy;
        int spec = PickEnemySpec(playerSpecIndex, playerNation, GetRandomValue(-1, 1)*std::min(1, std::max(0, g_enemyTierOffset + 1)));
        ResetTank(enemy, {240.0f + enemyIndex*55.0f, 0.0f, -330.0f - (enemyIndex%2)*40.0f}, 0.0f, false, 10 + enemyIndex, 1, spec);
        tanks.push_back(enemy);
    }}

// Consume one command: this is THE ONLY way a tank is driven — player input
// gathering produces the command, and in network play it arrives from the
// server. Aim deltas accumulate into the aim point; the turret slews toward it
// at the machine's real traverse rate. The hull obeys throttle/steer. Fire
// orders respect the reload and the cyclic rate.
void ApplyTankCommand(Tank& tank, const TankCommand& cmd, std::vector<TankShell>& shells, EffectSystem& effects,
                      float dt, bool audible, Sound fireSound, Sound mgSound)
{
    if (tank.wreck || !tank.active) return;

    DriveTank(tank, cmd.throttle, cmd.steer, dt);

    tank.aimYaw += cmd.aimYawDelta;
    tank.aimElevation = std::clamp(tank.aimElevation + cmd.aimElevationDelta, -0.10f, 0.42f);
    {
        const TankSpec& spec = GetTankSpec(tank.specIndex);
        float yawErr = tank.aimYaw - tank.turretYaw;
        while (yawErr > PI) yawErr -= 2.0f*PI;
        while (yawErr < -PI) yawErr += 2.0f*PI;
        float traverse = spec.turretTraverse*(1.0f + 0.20f*tank.upCrew)*(tank.crew <= 3 ? 0.7f : 1.0f);
        float step = traverse*dt;
        tank.turretYaw += std::clamp(yawErr, -step, step);
        float elevErr = tank.aimElevation - tank.gunElevation;
        tank.gunElevation += std::clamp(elevErr, -0.35f*dt, 0.35f*dt);
    }

    if (cmd.shellType >= 0) tank.shellType = cmd.shellType;
    if (cmd.fireMain && tank.reloadTimer <= 0.0f)
        FireTankGun(tank, shells, effects, audible, fireSound);
    if (cmd.fireMg)
        FireTankMachineGun(tank, shells, effects, dt);
    (void)mgSound;  // MG cadence audio lives in the client — sound is client-side dressing
}
