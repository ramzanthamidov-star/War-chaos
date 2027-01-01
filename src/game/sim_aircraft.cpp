#include "../shared/gamedata.h"


Basis GetBasis(const Aircraft& aircraft)
{
    return {
        Vector3RotateByQuaternion({1.0f, 0.0f, 0.0f}, aircraft.orientation),
        Vector3RotateByQuaternion({0.0f, 1.0f, 0.0f}, aircraft.orientation),
        Vector3RotateByQuaternion({0.0f, 0.0f, -1.0f}, aircraft.orientation)
    };
}



DamagePart* GetDamagePart(DamageState& damage, int part)
{
    switch (part)
    {
        case 0: return &damage.fuselage;
        case 1: return &damage.leftWing;
        case 2: return &damage.rightWing;
        case 3: return &damage.tail;
        case 4: return &damage.engine;
        default: return &damage.fuselage;
    }
}



const DamagePart* GetDamagePart(const DamageState& damage, int part)
{
    switch (part)
    {
        case 0: return &damage.fuselage;
        case 1: return &damage.leftWing;
        case 2: return &damage.rightWing;
        case 3: return &damage.tail;
        case 4: return &damage.engine;
        default: return &damage.fuselage;
    }
}



void CheckCriticalDamage(Aircraft& aircraft)
{
    bool eitherWingGone = aircraft.damage.leftWing.detached || aircraft.damage.rightWing.detached;
    bool tailGone = aircraft.damage.tail.detached;
    if (aircraft.damage.fuselage.integrity <= 0.0f || eitherWingGone || tailGone)
    {
        aircraft.wreck = true;
    }
}



void DetachPart(Aircraft& aircraft, int part, EffectSystem& effects)
{
    DamagePart* damagePart = GetDamagePart(aircraft.damage, part);
    if (damagePart->detached) return;

    damagePart->integrity = 0.0f;
    damagePart->detached = true;

    Vector3 local = {0.0f, 0.0f, 0.0f};
    Vector3 size = {1.0f, 0.15f, 1.0f};
    if (part == 1) local = {-2.5f, 0.0f, 0.0f};
    if (part == 2) local = {2.5f, 0.0f, 0.0f};
    if (part == 3)
    {
        local = {0.0f, 0.35f, 3.5f};
        size = {2.4f, 0.8f, 1.1f};
    }
    if (part == 4)
    {
        local = {0.0f, 0.0f, -3.0f};
        size = {1.0f, 0.8f, 1.4f};
    }

    Vector3 world = LocalToWorld(aircraft, local);
    effects.SpawnDebris(world, aircraft.velocity, size, aircraft.player ? DARKGREEN : DARKGRAY, true);
    effects.SpawnExplosion(world, aircraft.velocity*0.4f, 0.35f);

    CheckCriticalDamage(aircraft);
}



float eraSpeedScaleGround(const AircraftSpec& spec)
{
    return std::clamp(spec.speedFactor, 1.0f, 1.8f);
}



// Levitating station decks count as ground for anything flying at their
// level: within the deck rectangle and close to deck height, the deck is the
// floor. Flying beneath the station must not snap the aircraft up to it, so
// the deck only exists for aircraft already near its altitude.
float StationDeckHeightAt(float x, float z, float y)
{
    if (gAirfields == nullptr) return -1000.0f;
    for (const Airfield& field : *gAirfields)
    {
        if (field.position.y < 100.0f) continue; // ground strip, not a station
        float dx = std::fabs(x - field.position.x);
        float dz = std::fabs(z - field.position.z);
        if (dx < kStationDeckWidth*0.5f && dz < kStationDeckLength*0.5f &&
            y > field.position.y - 14.0f)
        {
            return field.position.y;
        }
    }
    return -1000.0f;
}

// Swept axis-aligned box intersection. Projectiles move several metres per
// frame at combat speed, and the station deck is only five metres thick, so a
// point sample can skip straight through it; the slab test cannot.
static bool SegmentIntersectsAabb(Vector3 start, Vector3 end, Vector3 minBounds, Vector3 maxBounds, float& hitT)
{
    float s[3] = {start.x, start.y, start.z};
    float e[3] = {end.x, end.y, end.z};
    float mn[3] = {minBounds.x, minBounds.y, minBounds.z};
    float mx[3] = {maxBounds.x, maxBounds.y, maxBounds.z};
    float tNear = 0.0f;
    float tFar = 1.0f;
    for (int axis = 0; axis < 3; ++axis)
    {
        float delta = e[axis] - s[axis];
        if (std::fabs(delta) < 1e-6f)
        {
            if (s[axis] < mn[axis] || s[axis] > mx[axis]) return false;
            continue;
        }
        float t0 = (mn[axis] - s[axis])/delta;
        float t1 = (mx[axis] - s[axis])/delta;
        if (t0 > t1) std::swap(t0, t1);
        tNear = std::max(tNear, t0);
        tFar = std::min(tFar, t1);
        if (tNear > tFar) return false;
    }
    hitT = tNear;
    return true;
}

// First contact with the physical part of any levitating station: the thin
// flight-deck slab or the pressure hull beneath it. Returns the nearest hit
// along the segment so bullets, bombs, rockets and missiles all stop on the
// station instead of falling for a hundred kilometres through it.
static bool SegmentHitsStation(Vector3 start, Vector3 end, Vector3& hitPoint)
{
    if (gAirfields == nullptr) return false;
    bool found = false;
    float bestT = 2.0f;
    for (const Airfield& field : *gAirfields)
    {
        if (field.position.y < 100.0f) continue;
        float halfW = kStationDeckWidth*0.5f + 0.8f;
        float halfL = kStationDeckLength*0.5f + 0.8f;
        Vector3 deckMin = {field.position.x - halfW, field.position.y - 5.2f, field.position.z - halfL};
        Vector3 deckMax = {field.position.x + halfW, field.position.y + 0.8f, field.position.z + halfL};

        float hullY = field.position.y - 14.0f;
        float hullR = 11.5f;
        float hullHalfL = kStationDeckLength*0.47f;
        Vector3 hullMin = {field.position.x - hullR, hullY - hullR, field.position.z - hullHalfL};
        Vector3 hullMax = {field.position.x + hullR, hullY + hullR, field.position.z + hullHalfL};

        for (int box = 0; box < 2; ++box)
        {
            float t = 0.0f;
            Vector3 mn = box == 0 ? deckMin : hullMin;
            Vector3 mx = box == 0 ? deckMax : hullMax;
            if (SegmentIntersectsAabb(start, end, mn, mx, t) && t < bestT)
            {
                bestT = t;
                hitPoint = start + (end - start)*t;
                found = true;
            }
        }
    }
    return found;
}

// Outside distance to an axis-aligned box: zero inside, otherwise the true
// gap to the nearest face, edge or corner. Used for missile proximity fuses;
// measuring to the station centre instead would detonate warheads scores of
// metres above the flight deck where their blast cannot reach it.
static float DistancePointAabb(Vector3 point, Vector3 minBounds, Vector3 maxBounds)
{
    float p[3] = {point.x, point.y, point.z};
    float mn[3] = {minBounds.x, minBounds.y, minBounds.z};
    float mx[3] = {maxBounds.x, maxBounds.y, maxBounds.z};
    float squared = 0.0f;
    for (int axis = 0; axis < 3; ++axis)
    {
        float gap = 0.0f;
        if (p[axis] < mn[axis]) gap = mn[axis] - p[axis];
        else if (p[axis] > mx[axis]) gap = p[axis] - mx[axis];
        squared += gap*gap;
    }
    return sqrtf(squared);
}

void UpdateAircraftFlight(Aircraft& aircraft, float dt)
{
    // Gear transit: the legs swing over a second and a half — the state
    // boolean flips instantly but the mechanism takes its time, and the
    // landing logic honours only a gear that has actually finished going down.
    float gearTarget = aircraft.gearDown ? 1.0f : 0.0f;
    if (aircraft.gearTransition < gearTarget) aircraft.gearTransition = std::min(gearTarget, aircraft.gearTransition + dt/1.4f);
    else if (aircraft.gearTransition > gearTarget) aircraft.gearTransition = std::max(gearTarget, aircraft.gearTransition - dt/1.4f);

    if (!aircraft.active) return;

    const AircraftSpec& spec = GetAircraftSpec(aircraft.specIndex);
    Basis basis = GetBasis(aircraft);
    float speed = Vector3Length(aircraft.velocity);
    float forwardSpeed = Vector3DotProduct(aircraft.velocity, basis.forward);

    // ---- Fighter upgrades (player-owned aircraft only) ----
    // Line 0: Engine / Compressor Tuning → speed & climb
    // Line 1: Airframe & Wing Reinforcements → turn rate & HP
    // Line 2: Weapons & Cannon Cooling → fire rate, overheat, shell velocity
    // Line 3: Countermeasures / Avionics → flares, missile lock-on
    float engineMult = 1.0f;      // thrust multiplier
    float agilityMult = 1.0f;     // turn rate multiplier
    if (aircraft.player && !DeveloperUnlockAll())
    {
        int lvl0 = g_fighterUpgrades[AircraftUnlockBit(aircraft.specIndex)][0];
        int lvl1 = g_fighterUpgrades[AircraftUnlockBit(aircraft.specIndex)][1];
        engineMult = 1.0f + 0.10f*static_cast<float>(lvl0);
        agilityMult = 1.0f + 0.08f*static_cast<float>(lvl1);
        // Fire-rate multiplier is computed inside FireWeapon.
    }

    if (aircraft.wreck)
    {
        aircraft.controls.pitch = 0.0f;
        aircraft.controls.yaw = 0.0f;
        aircraft.controls.roll = 0.0f;
        aircraft.controls.throttle = 0.0f;
        aircraft.controls.firing = false;
    }

    float throttleBlend = 1.0f - expf(-2.6f*dt);
    aircraft.throttle += (aircraft.controls.throttle - aircraft.throttle)*throttleBlend;
    aircraft.throttle = std::clamp(aircraft.throttle, 0.0f, 1.0f);

    // Fuel burns with throttle setting; an empty tank means a dead engine.
    if (!aircraft.wreck && aircraft.fuel > 0.0f)
    {
        aircraft.fuel = std::max(0.0f, aircraft.fuel - dt*(0.2f + 0.8f*aircraft.throttle));
    }

    if (aircraft.grounded)
    {
        // Ground roll: the aircraft trundles along the runway, steers with the
        // rudder, and rotates into the air once fast enough. Orientation is
        // rebuilt level every frame so ground handling stays docile.
        float groundSpeed = Vector3Length(aircraft.velocity);
        Vector3 flatForward = SafeNormalize({GetBasis(aircraft).forward.x, 0.0f, GetBasis(aircraft).forward.z}, {0.0f, 0.0f, -1.0f});
        if (groundSpeed < 0.5f) flatForward = SafeNormalize({-sinf(0.0f), 0.0f, -cosf(0.0f)}, {0.0f, 0.0f, -1.0f});

        float steerAuthority = std::clamp(groundSpeed/25.0f, 0.0f, 1.0f);
        float yawRate = (aircraft.controls.yaw*0.55f + aircraft.controls.roll*0.3f)*steerAuthority;
        float yawStep = yawRate*dt;
        if (std::fabs(yawStep) > 0.00001f)
        {
            Quaternion groundYaw = QuaternionFromAxisAngle({0.0f, 1.0f, 0.0f}, yawStep);
            aircraft.orientation = QuaternionNormalize(QuaternionMultiply(groundYaw, aircraft.orientation));
            aircraft.velocity = Vector3RotateByQuaternion(aircraft.velocity, groundYaw);
        }

        // Level the aircraft onto its gear, keeping only the heading.
        Vector3 fwd = GetBasis(aircraft).forward;
        Vector3 levelForward = SafeNormalize({fwd.x, 0.0f, fwd.z}, {0.0f, 0.0f, -1.0f});
        float heading = atan2f(-levelForward.x, -levelForward.z);
        float rotationSpeed = 22.0f*eraSpeedScaleGround(spec);
        float pitchAngle = 0.0f;
        if (groundSpeed > rotationSpeed && aircraft.controls.pitch > 0.25f)
        {
            pitchAngle = 0.2f*std::clamp((aircraft.controls.pitch - 0.25f)/0.5f, 0.0f, 1.0f);
        }
        aircraft.orientation = QuaternionFromAxisAngle({0.0f, 1.0f, 0.0f}, heading);
        if (pitchAngle > 0.001f)
        {
            aircraft.orientation = QuaternionNormalize(QuaternionMultiply(
                aircraft.orientation, QuaternionFromAxisAngle({1.0f, 0.0f, 0.0f}, pitchAngle)));
        }

        float engineOut = aircraft.damage.engine.detached || aircraft.damage.engine.integrity <= 0.0f || aircraft.fuel <= 0.0f ? 0.0f : 1.0f;
        float thrust = 11.5f*spec.speedFactor*spec.speedFactor*aircraft.throttle*engineOut*engineMult;
        float rollingDrag = 1.3f + 0.0009f*groundSpeed*groundSpeed;
        float acceleration = (thrust - rollingDrag)*dt;
        float signedSpeed = Vector3DotProduct(aircraft.velocity, levelForward);
        signedSpeed = std::max(0.0f, signedSpeed + acceleration);
        aircraft.velocity = levelForward*signedSpeed;
        aircraft.position += aircraft.velocity*dt;
        float rollDeck = StationDeckHeightAt(aircraft.position.x, aircraft.position.z, aircraft.position.y + 4.0f);
        float rollGround = TerrainHeight(aircraft.position.x, aircraft.position.z);
        if (rollDeck > rollGround) rollGround = rollDeck;
        aircraft.position.y = rollGround + 1.15f;

        // Rotation: once past rotation speed with the nose up, lift takes over.
        if (pitchAngle > 0.06f && signedSpeed > rotationSpeed*1.05f)
        {
            aircraft.grounded = false;
            aircraft.position.y = rollGround + 1.6f;
            aircraft.velocity += Vector3{0.0f, 4.5f, 0.0f};
        }
        aircraft.angularRates = {0.0f, 0.0f, 0.0f};
        aircraft.propellerAngle += (5.0f + aircraft.throttle*engineOut*78.0f)*dt;
        return;
    }

    float leftWingFactor = std::clamp(aircraft.damage.leftWing.integrity/100.0f, 0.0f, 1.0f);
    float rightWingFactor = std::clamp(aircraft.damage.rightWing.integrity/100.0f, 0.0f, 1.0f);
    float tailFactor = std::clamp(aircraft.damage.tail.integrity/100.0f, 0.0f, 1.0f);
    float engineFactor = std::clamp(aircraft.damage.engine.integrity/100.0f, 0.0f, 1.0f);
    float wingLiftFactor = std::clamp((leftWingFactor + rightWingFactor)*0.5f, 0.02f, 1.0f);

    if (aircraft.damage.leftWing.detached) leftWingFactor = 0.0f;
    if (aircraft.damage.rightWing.detached) rightWingFactor = 0.0f;
    if (aircraft.damage.tail.detached) tailFactor = 0.0f;
    if (aircraft.damage.engine.detached || aircraft.damage.engine.integrity <= 0.0f) engineFactor = 0.0f;

    float eraSpeedScale = std::clamp(spec.speedFactor, 1.0f, 1.8f);
    float stallFactor = std::clamp((forwardSpeed - 5.0f)/(22.0f*eraSpeedScale), 0.55f, 1.0f);
    float controlSpeedFactor = std::clamp(speed/45.0f, 0.42f, 1.15f);
    float pitchAuthority = controlSpeedFactor*(0.25f + 0.75f*tailFactor);
    float yawAuthority = controlSpeedFactor*(0.2f + 0.8f*tailFactor);
    float rollAuthority = controlSpeedFactor*(0.35f + 0.65f*wingLiftFactor);

    float targetPitchRate = aircraft.controls.pitch*0.95f*pitchAuthority*spec.agilityFactor*agilityMult;
    float targetYawRate = aircraft.controls.yaw*0.58f*yawAuthority*spec.agilityFactor*agilityMult;
    float targetRollRate = aircraft.controls.roll*2.35f*rollAuthority*spec.agilityFactor*agilityMult;

    float currentBank = -asinf(std::clamp(basis.right.y, -1.0f, 1.0f));
    if (aircraft.bankCommand)
    {
        float desiredBank = aircraft.controls.roll*0.95f;
        float bankRateCommand = std::clamp((desiredBank - currentBank)*3.0f - aircraft.angularRates.z*0.32f, -2.2f, 2.2f);
        targetRollRate = bankRateCommand*rollAuthority*spec.agilityFactor;
    }

    float bankAmount = std::clamp(std::fabs(basis.right.y), 0.0f, 0.9f);
    targetPitchRate += bankAmount*0.42f*pitchAuthority;
    if (aircraft.bankCommand) targetPitchRate -= basis.forward.y*0.38f*pitchAuthority;
    targetPitchRate -= (1.0f - stallFactor)*0.28f;

    // Forgiving low-speed stall recovery: if speed drops to about 100 km/h or less
    // and the nose is below the horizon, automatically pitch up so the aircraft
    // doesn't just fall out of the sky and hit the ground.
    const float kLowSpeedFloor = 27.5f*eraSpeedScale; // ~100 km/h for WW2 fighters, higher for jets
    if (speed < kLowSpeedFloor && basis.forward.y < 0.0f)
    {
        float recover = std::clamp((kLowSpeedFloor - speed)/kLowSpeedFloor, 0.0f, 1.0f);
        targetPitchRate += recover*1.5f;
    }

    float wingImbalance = (aircraft.damage.leftWing.integrity - aircraft.damage.rightWing.integrity)/100.0f;
    targetRollRate += wingImbalance*0.9f;

    // A torn-off wing is a death sentence: the aircraft snaps into a spiral
    // no amount of opposite stick will save.
    bool oneWingGone = aircraft.damage.leftWing.detached != aircraft.damage.rightWing.detached;
    if (oneWingGone)
    {
        float deadSide = aircraft.damage.leftWing.detached ? 1.0f : -1.0f;
        targetRollRate += deadSide*2.6f;
        targetPitchRate -= 0.35f;
    }

    if (aircraft.damage.tail.detached)
    {
        targetYawRate += sinf(static_cast<float>(GetTime())*4.0f + static_cast<float>(aircraft.id))*0.45f;
        targetRollRate += wingImbalance*0.55f;
    }

    if (aircraft.wreck)
    {
        targetPitchRate += 0.18f;
        targetYawRate += 0.5f;
        targetRollRate += aircraft.player ? -1.0f : 1.25f;
    }

    float rateBlend = 1.0f - expf(-6.0f*dt);
    aircraft.angularRates.x += (targetPitchRate - aircraft.angularRates.x)*rateBlend;
    aircraft.angularRates.y += (targetYawRate - aircraft.angularRates.y)*rateBlend;
    aircraft.angularRates.z += (targetRollRate - aircraft.angularRates.z)*rateBlend;

    Quaternion localRotation = QuaternionFromEuler(
        aircraft.angularRates.x*dt,
        -aircraft.angularRates.y*dt,
        -aircraft.angularRates.z*dt
    );
    aircraft.orientation = QuaternionNormalize(QuaternionMultiply(aircraft.orientation, localRotation));

    basis = GetBasis(aircraft);
    speed = Vector3Length(aircraft.velocity);
    Vector3 velocityDirection = SafeNormalize(aircraft.velocity, basis.forward);

    float lowSpeedAssist = std::clamp((31.0f*eraSpeedScale - forwardSpeed)/(13.0f*eraSpeedScale), 0.0f, 1.0f);
    float assistedThrottle = aircraft.throttle;
    if (aircraft.bankCommand) assistedThrottle = std::max(assistedThrottle, lowSpeedAssist*0.9f);

    float thrustAcceleration = 11.5f*spec.speedFactor*spec.speedFactor*assistedThrottle*engineFactor*engineMult;
    if (aircraft.wreck || aircraft.fuel <= 0.0f) thrustAcceleration = 0.0f;

    float dragCoefficient = 0.00068f + (1.0f - wingLiftFactor)*0.00035f;
    if (aircraft.damage.tail.detached) dragCoefficient += 0.0001f;
    if (aircraft.wreck) dragCoefficient += 0.00038f;

    float gravityAcceleration = kGravity*(1.0f - lowSpeedAssist*0.5f);
    Vector3 acceleration = {0.0f, -gravityAcceleration, 0.0f};
    acceleration += basis.forward*thrustAcceleration;
    acceleration -= velocityDirection*(dragCoefficient*speed*speed);

    forwardSpeed = Vector3DotProduct(aircraft.velocity, basis.forward);
    float upwardFlowComponent = Vector3DotProduct(aircraft.velocity, basis.up);
    float angleOfAttack = atan2f(-upwardFlowComponent, std::max(8.0f, forwardSpeed));
    float limitedAngleOfAttack = std::clamp(angleOfAttack, -0.32f, 0.32f);
    float stallDropoff = 1.0f;
    float excessAngle = std::fabs(angleOfAttack) - 0.23f;
    if (excessAngle > 0.0f) stallDropoff = std::clamp(1.0f - excessAngle/0.20f, 0.3f, 1.0f);

    float liftSlope = 0.027f*wingLiftFactor*stallFactor;
    float trimLiftCoefficient = 0.001f*wingLiftFactor*stallFactor/(spec.speedFactor*spec.speedFactor);
    if (aircraft.wreck)
    {
        liftSlope *= 0.32f;
        trimLiftCoefficient *= 0.32f;
    }
    float positiveForwardSpeed = std::max(0.0f, forwardSpeed);
    float lift = positiveForwardSpeed*positiveForwardSpeed*
                 (limitedAngleOfAttack*liftSlope*stallDropoff + trimLiftCoefficient);
    acceleration += basis.up*lift;

    aircraft.velocity += acceleration*dt;

    float forwardComponent = Vector3DotProduct(aircraft.velocity, basis.forward);
    float rightComponent = Vector3DotProduct(aircraft.velocity, basis.right);
    float upComponent = Vector3DotProduct(aircraft.velocity, basis.up);

    float lateralDamping = expf(-(2.4f + speed*0.018f)*dt);
    float verticalDamping = expf(-(0.25f + speed*0.002f)*dt);
    rightComponent *= lateralDamping;
    upComponent *= verticalDamping;

    aircraft.velocity = basis.forward*forwardComponent + basis.right*rightComponent + basis.up*upComponent;
    aircraft.position += aircraft.velocity*dt;

    // The aerial battlefield is a 50 km square ringed by a force field. The
    // outer 1.8 km is a soft containment zone: outward velocity is met by an
    // increasing inward shove, and the hard skin reflects whatever remains.
    // This is deliberately a push rather than a teleporting wall, so pilots
    // feel the field fighting them before it throws them back into the war.
    constexpr float worldHalfExtent = kWorldSize*0.5f;
    constexpr float fieldSoftStart = worldHalfExtent - kBattlefieldForceFieldMargin;
    auto containAxis = [&](float& position, float& velocity)
    {
        float sign = position < 0.0f ? -1.0f : 1.0f;
        float distanceOut = std::fabs(position);
        if (distanceOut <= fieldSoftStart) return;

        float pressure = std::clamp((distanceOut - fieldSoftStart)/kBattlefieldForceFieldMargin, 0.0f, 1.0f);
        // The field pushes inward even after the outward run stops; otherwise
        // a pilot could park nose-out at the invisible pressure point instead
        // of being returned to the fight. Strength ramps through the margin so
        // ordinary aircraft are turned around before the hard skin, while very
        // fast machines can still reach it and be reflected.
        float push = (8.0f + 42.0f*pressure)*dt;
        velocity -= sign*push;

        if (distanceOut > worldHalfExtent)
        {
            position = sign*worldHalfExtent;
            float outwardVelocity = velocity*sign;
            if (outwardVelocity > 0.0f) velocity = -velocity*0.38f;
        }
    };
    containAxis(aircraft.position.x, aircraft.velocity.x);
    containAxis(aircraft.position.z, aircraft.velocity.z);
    float propellerDrive = aircraft.throttle*engineFactor;
    float windmilling = std::clamp(speed/240.0f, 0.0f, 0.28f);
    aircraft.propellerAngle += (5.0f + std::max(propellerDrive, windmilling)*78.0f)*dt;
}



void FireWeapon(Aircraft& aircraft, std::vector<Bullet>& bullets, EffectSystem& effects, bool audible, Sound gunSound)
{
    if (!aircraft.active || aircraft.wreck || !aircraft.controls.firing) return;

    const AircraftSpec& spec = GetAircraftSpec(aircraft.specIndex);
    const ArmamentSpec& armament = spec.armament;
    Basis basis = GetBasis(aircraft);
    ShellType shell = aircraft.shellType;
    bool fired = false;
    bool firedCannon = false;

    auto gunLocalPosition = [](int index, int count, bool noseMounted, bool cannon)
    {
        if (noseMounted)
        {
            if (count == 1) return Vector3{0.0f, 0.08f, cannon ? -3.25f : -2.95f};
            float side = (index%2 == 0) ? -1.0f : 1.0f;
            float row = static_cast<float>(index/2);
            return Vector3{side*(0.26f + row*0.18f), 0.12f + row*0.04f, cannon ? -3.05f : -2.8f};
        }

        float side = (index%2 == 0) ? -1.0f : 1.0f;
        float pair = static_cast<float>(index/2);
        float x = side*(1.28f + pair*(cannon ? 0.82f : 0.62f));
        return Vector3{x, -0.02f, cannon ? -1.18f : -0.82f};
    };

    auto fireVolley = [&](int count, bool noseMounted, bool cannon, float baseDamage, float rpm, float muzzleSpeed)
    {
        if (count <= 0 || rpm <= 0.0f) return;
        float& cooldown = cannon ? aircraft.cannonCooldown : aircraft.machineGunCooldown;
        if (cooldown > 0.0f) return;
        // Weapons & Cannon Cooling upgrade (fighter_upgrades line 2) increases fire rate.
        float lvl2 = aircraft.player ? static_cast<float>(g_fighterUpgrades[AircraftUnlockBit(aircraft.specIndex)][2]) : 0.0f;
        cooldown = 60.0f/(rpm*(1.0f + 0.12f*lvl2));
        fired = true;
        firedCannon = firedCannon || cannon;

        for (int gun = 0; gun < count; ++gun)
        {
            Vector3 muzzle = LocalToWorld(aircraft, gunLocalPosition(gun, count, noseMounted, cannon));
            float spread = cannon ? 0.0045f : 0.0035f;
            Vector3 direction = SafeNormalize(
                basis.forward + basis.right*RandomFloat(-spread, spread) + basis.up*RandomFloat(-spread*0.7f, spread*0.7f),
                basis.forward
            );

            Bullet bullet;
            bullet.position = muzzle;
            bullet.previous = muzzle;
            // Weapons upgrade also increases muzzle velocity.
            float velMult = aircraft.player ? (1.0f + 0.08f*lvl2) : 1.0f;
            bullet.velocity = direction*(muzzleSpeed*velMult) + aircraft.velocity;
            bullet.ownerId = aircraft.id;
            bullet.faction = aircraft.faction;
            bullet.shellType = shell;
            bullet.isHeavy = cannon;
            bullet.life = cannon ? 2.0f : 1.45f;
            bullet.damage = baseDamage*(shell == ShellType::AP ? 1.18f : 1.0f);
            bullet.tracer = cannon || GetRandomValue(0, 2) == 0;
            // Rifle-calibre bullets carry no meaningful explosive filler even
            // in an HE belt — the blast is the cannon shell's privilege.
            bullet.explosive = (shell == ShellType::HE) && cannon;
            bullet.explosionRadius = cannon ? kHEExplosionRadius : 0.0f;
            bullet.pierceRemaining = (shell == ShellType::AP) ? (cannon ? 2 : 1) : 0;
            bullets.push_back(bullet);

            int flashCount = cannon ? 2 : 1;
            float flashSize = cannon ? 1.05f : 0.52f;
            for (int i = 0; i < flashCount; ++i)
            {
                effects.SpawnFire(muzzle, aircraft.velocity*0.3f + direction*(cannon ? 15.0f : 11.0f), flashSize, 0.075f);
            }
        }
    };

    // Machine guns hit weakly but fast; cannons are the real punch. The
    // contrast is deliberate: rifle-calibre guns pepper, cannons cripple.
    fireVolley(armament.machineGunCount, armament.machineGunsNoseMounted, false,
               armament.machineGunDamage*0.82f, armament.machineGunRpm, armament.machineGunSpeed);
    fireVolley(armament.cannonCount, armament.cannonsNoseMounted, true,
               armament.cannonDamage*1.4f, armament.cannonRpm, armament.cannonSpeed);

    if (fired && audible)
    {
        SetSoundPitch(gunSound, firedCannon ? RandomFloat(0.72f, 0.92f) : RandomFloat(0.98f, 1.22f));
        PlaySound(gunSound);
    }
}



bool TestAircraftHit(const Aircraft& aircraft, Vector3 start, Vector3 end, int& hitPart, float& bestT)
{
    bool hit = false;
    bestT = 2.0f;

    for (const HitZone& zone : kHitZones)
    {
        const DamagePart* part = GetDamagePart(aircraft.damage, zone.part);
        if (part->detached) continue;

        Vector3 center = LocalToWorld(aircraft, zone.localCenter);
        float t = 0.0f;
        if (SegmentSphere(start, end, center, zone.radius, t) && t < bestT)
        {
            bestT = t;
            hitPart = zone.part;
            hit = true;
        }
    }

    return hit;
}



float ApplyEnergyShieldAbsorption(Aircraft& aircraft, float baseDamage, AircraftDamageSource source, Vector3 hitPosition, EffectSystem& effects)
{
    if (source == AircraftDamageSource::Generic || !HasEnergyShield(GetAircraftSpec(aircraft.specIndex)) || aircraft.shield <= 0.0f)
        return baseDamage;

    float shieldDamage = source == AircraftDamageSource::Missile ? 30.0f : 1.0f;
    float absorbed = std::min(aircraft.shield, shieldDamage);
    aircraft.shield = std::max(0.0f, aircraft.shield - absorbed);
    aircraft.shieldRegenDelay = kEnergyShieldRegenDelay;
    aircraft.shieldHitTimer = 0.45f;
    aircraft.shieldHitLocal = SafeNormalize(hitPosition - aircraft.position, {0.0f, 1.0f, 0.0f});

    for (int i = 0; i < 4; ++i)
    {
        effects.SpawnParticle(hitPosition,
                              {RandomFloat(-9.0f, 9.0f), RandomFloat(-4.0f, 9.0f), RandomFloat(-9.0f, 9.0f)},
                              {60, 170, 255, 190}, 0.28f, 0.16f, -0.15f, 0.96f, 0.0f, true);
    }

    // Floating feedback when the shooter is chewing through a hostile bubble:
    // the airframe is untouched until the shield collapses, and without the
    // label players cannot tell their hits are registering at all.
    if (!aircraft.player)
        AddCombatText(hitPosition, "SHIELD HIT", {95, 205, 255, 255});

    float overflowFraction = (shieldDamage - absorbed)/shieldDamage;
    return baseDamage*overflowFraction;
}



void ApplyDamage(Aircraft& aircraft, int part, Vector3 hitPosition, EffectSystem& effects, float baseDamage, AircraftDamageSource source)
{
    const AircraftSpec& spec = GetAircraftSpec(aircraft.specIndex);
    DamagePart* damagePart = GetDamagePart(aircraft.damage, part);
    baseDamage = ApplyEnergyShieldAbsorption(aircraft, baseDamage, source, hitPosition, effects);
    if (baseDamage <= 0.0f) return;
    float amount = baseDamage*RandomFloat(0.8f, 1.2f)/spec.toughnessFactor;
    float integrityBefore = damagePart->integrity;
    damagePart->integrity = std::max(0.0f, damagePart->integrity - amount);

    // Critical-structure feedback: the first hit that breaks a part below the
    // critical threshold (or shears it off entirely) announces itself, so the
    // shooter knows the target is coming apart rather than just smoking.
    if (!aircraft.player && integrityBefore > 20.0f && damagePart->integrity <= 20.0f)
        AddCombatText(hitPosition, "CRIT", {255, 150, 60, 255});

    for (int i = 0; i < 5; ++i) effects.SpawnSpark(hitPosition, aircraft.velocity*0.25f);

    if ((part == 1 || part == 2) && GetRandomValue(0, 100) < 15) aircraft.damage.fuelLeak = true;
    if (part == 4 && GetRandomValue(0, 100) < 24) aircraft.damage.fireIntensity = std::max(aircraft.damage.fireIntensity, 0.7f);
    if (part == 0 && GetRandomValue(0, 100) < 10) aircraft.damage.fireIntensity = std::max(aircraft.damage.fireIntensity, 0.45f);

    if (damagePart->integrity <= 0.0f && !damagePart->detached &&
        (part == 1 || part == 2 || part == 3))
    {
        DetachPart(aircraft, part, effects);
    }

    if (part == 0 && damagePart->integrity <= 0.0f) aircraft.wreck = true;
    CheckCriticalDamage(aircraft);
}



// HE blast: damages everything near the impact point, falloff with distance.
void ApplyRadialDamage(Vector3 center, float radius, float maxDamage, std::vector<Aircraft>& aircraft, int ownerFaction, EffectSystem& effects, AircraftDamageSource source, const Aircraft* skipTarget)
{
    for (Aircraft& target : aircraft)
    {
        if (!target.active || target.faction == ownerFaction || &target == skipTarget) continue;
        float dist = Vector3Distance(target.position, center);
        if (dist > radius) continue;
        float factor = 1.0f - dist/radius;
        float weaponDamage = ApplyEnergyShieldAbsorption(target, maxDamage*factor*0.55f, source, center, effects);
        float damage = weaponDamage/GetAircraftSpec(target.specIndex).toughnessFactor;
        int part = GetRandomValue(0, 4);
        DamagePart* dp = GetDamagePart(target.damage, part);
        dp->integrity = std::max(0.0f, dp->integrity - damage);
        effects.SpawnSpark(center, target.velocity*0.25f);
        if ((part == 1 || part == 2 || part == 3) && dp->integrity <= 0.0f && !dp->detached)
        {
            DetachPart(target, part, effects);
        }
        if (part == 0 && dp->integrity <= 0.0f) target.wreck = true;
        CheckCriticalDamage(target);
    }
}



void UpdateDamageAndFire(Aircraft& aircraft, float dt)
{
    aircraft.hitFlashTimer = std::max(0.0f, aircraft.hitFlashTimer - dt);
    aircraft.shieldHitTimer = std::max(0.0f, aircraft.shieldHitTimer - dt);
    if (!aircraft.active) return;

    if (!aircraft.wreck && HasEnergyShield(GetAircraftSpec(aircraft.specIndex)))
    {
        aircraft.shieldRegenDelay = std::max(0.0f, aircraft.shieldRegenDelay - dt);
        if (aircraft.shieldRegenDelay <= 0.0f)
        {
            float shieldCap = aircraft.shieldMax > 0.0f ? aircraft.shieldMax : kEnergyShieldMax;
            // Upgraded emitters also recharge faster: +20% per countermeasures level.
            float regenRate = kEnergyShieldRegenRate;
            if (aircraft.player) regenRate *= 1.0f + 0.20f*static_cast<float>(g_fighterUpgrades[AircraftUnlockBit(aircraft.specIndex)][3]);
            aircraft.shield = std::min(shieldCap, aircraft.shield + regenRate*dt);
        }
    }

    if (aircraft.damage.fireIntensity > 0.0f)
    {
        aircraft.damage.fireIntensity = std::min(3.0f, aircraft.damage.fireIntensity + dt*(aircraft.damage.fuelLeak ? 0.09f : 0.035f));
        aircraft.damage.engine.integrity = std::max(0.0f, aircraft.damage.engine.integrity - aircraft.damage.fireIntensity*1.4f*dt);
        aircraft.damage.fuselage.integrity = std::max(0.0f, aircraft.damage.fuselage.integrity - aircraft.damage.fireIntensity*0.75f*dt);

        if (aircraft.damage.fuselage.integrity <= 0.0f) aircraft.wreck = true;
    }

    CheckCriticalDamage(aircraft);
}



void UpdateAircraftEffects(Aircraft& aircraft, EffectSystem& effects, float dt)
{
    if (!aircraft.active) return;

    Basis basis = GetBasis(aircraft);
    float speed = Vector3Length(aircraft.velocity);
    float damageSmoke = 0.0f;

    if (aircraft.damage.engine.integrity < 72.0f) damageSmoke += (72.0f - aircraft.damage.engine.integrity)/72.0f;
    if (aircraft.damage.fuselage.integrity < 60.0f) damageSmoke += 0.35f;
    if (aircraft.wreck) damageSmoke += 0.8f;

    if (damageSmoke > 0.0f)
    {
        aircraft.smokeAccumulator += dt*(7.0f + 18.0f*damageSmoke);
        while (aircraft.smokeAccumulator >= 1.0f)
        {
            aircraft.smokeAccumulator -= 1.0f;
            Vector3 emitter = LocalToWorld(aircraft, {0.0f, 0.0f, -2.3f});
            Color smokeColor = aircraft.damage.fireIntensity > 0.1f ? Color{18, 18, 18, 105} : Color{60, 60, 60, 75};
            effects.SpawnSmoke(emitter, aircraft.velocity*0.45f, RandomFloat(1.0f, 2.1f), RandomFloat(1.8f, 3.4f), smokeColor);
        }
    }

    // Damaged wings stream smoke and burn at the wing itself, not the cowling.
    for (int wingSide = -1; wingSide <= 1; wingSide += 2)
    {
        const DamagePart& wing = wingSide < 0 ? aircraft.damage.leftWing : aircraft.damage.rightWing;
        if (wing.detached || wing.integrity >= 62.0f) continue;
        float severity = (62.0f - wing.integrity)/62.0f;
        if (GetRandomValue(0, 100) < static_cast<int>(severity*42.0f))
        {
            Vector3 emitter = LocalToWorld(aircraft, {wingSide*RandomFloat(1.4f, 2.6f), 0.05f, RandomFloat(-0.5f, 0.3f)});
            Color wingSmoke = wing.integrity < 30.0f ? Color{20, 20, 20, 100} : Color{70, 70, 70, 65};
            effects.SpawnSmoke(emitter, aircraft.velocity*0.45f, RandomFloat(0.7f, 1.4f), RandomFloat(1.1f, 2.4f), wingSmoke);
        }
        if (wing.integrity < 30.0f && GetRandomValue(0, 100) < 38)
        {
            Vector3 emitter = LocalToWorld(aircraft, {wingSide*RandomFloat(1.3f, 2.3f), 0.06f, RandomFloat(-0.55f, 0.15f)});
            effects.SpawnFire(emitter, aircraft.velocity*0.35f - basis.forward*4.0f,
                              RandomFloat(0.5f, 1.2f), RandomFloat(0.18f, 0.42f));
        }
    }

    if (aircraft.damage.fireIntensity > 0.0f)
    {
        aircraft.fireEffectAccumulator += dt*(16.0f + aircraft.damage.fireIntensity*9.0f);
        while (aircraft.fireEffectAccumulator >= 1.0f)
        {
            aircraft.fireEffectAccumulator -= 1.0f;
            Vector3 emitter = LocalToWorld(aircraft, {RandomFloat(-0.35f, 0.35f), 0.0f, RandomFloat(-3.0f, -1.2f)});
            effects.SpawnFire(emitter, aircraft.velocity*0.35f - basis.forward*5.0f,
                              RandomFloat(0.7f, 1.7f), RandomFloat(0.22f, 0.55f));
        }
    }

    if (aircraft.damage.fuelLeak)
    {
        aircraft.vaporAccumulator += dt*16.0f;
        while (aircraft.vaporAccumulator >= 1.0f)
        {
            aircraft.vaporAccumulator -= 1.0f;
            float side = aircraft.damage.leftWing.integrity < aircraft.damage.rightWing.integrity ? -1.0f : 1.0f;
            Vector3 emitter = LocalToWorld(aircraft, {side*2.4f, 0.0f, 0.2f});
            Color vaporColor = {210, 220, 225, 42};
            effects.SpawnSmoke(emitter, aircraft.velocity*0.35f, RandomFloat(0.35f, 0.8f), 1.0f, vaporColor);
        }
    }

    const AircraftSpec& effectSpec = GetAircraftSpec(aircraft.specIndex);
    if (effectSpec.propulsion == PropulsionType::Jet && !aircraft.wreck && aircraft.throttle > 0.45f)
    {
        aircraft.exhaustAccumulator += dt*(aircraft.throttle > 0.82f ? 24.0f : 8.0f);
        while (aircraft.exhaustAccumulator >= 1.0f)
        {
            aircraft.exhaustAccumulator -= 1.0f;
            Vector3 emitter = LocalToWorld(aircraft, {RandomFloat(-0.08f, 0.08f), RandomFloat(-0.08f, 0.08f), 3.7f});
            effects.SpawnFire(emitter, aircraft.velocity - basis.forward*24.0f,
                              aircraft.throttle > 0.82f ? RandomFloat(0.45f, 0.85f) : RandomFloat(0.24f, 0.42f),
                              RandomFloat(0.08f, 0.16f));
        }
    }

    // Wingtip condensation: continuous ribbons while the airframe is pulling
    // hard, dense enough to read as crisp white streamers against the sky.
    // Vortex strength scales with the square of the pull, like the real thing.
    float maneuvering = std::fabs(aircraft.angularRates.x) + std::fabs(aircraft.angularRates.z)*0.45f;
    if (!aircraft.wreck && speed > 52.0f && maneuvering > 0.8f)
    {
        aircraft.vortexAccumulator += dt*std::min(34.0f, 14.0f + maneuvering*13.0f);
        while (aircraft.vortexAccumulator >= 1.0f)
        {
            aircraft.vortexAccumulator -= 1.0f;
            for (float side : {-1.0f, 1.0f})
            {
                Vector3 tip = LocalToWorld(aircraft, {side*4.35f, 0.0f, 0.0f});
                float density = std::min(1.0f, (maneuvering - 0.7f)*1.6f);
                Color vaporColor = {238, 243, 248, static_cast<unsigned char>(30 + density*52)};
                effects.SpawnSmoke(tip, aircraft.velocity*0.06f, RandomFloat(0.8f, 1.6f), 0.55f, vaporColor);
            }
        }
    }
    else aircraft.vortexAccumulator = 0.0f;
}



// Critical damage is what actually decides the fight: a torn-off wing or tail,
// a dead engine, or a serious fire. Used for kill-vs-assist credit.
bool IsAircraftCriticallyDamaged(const Aircraft& aircraft)
{
    // Direct destruction obviously counts, and so does dooming damage: any part
    // beaten down to the edge of failure, anything torn off, a dead engine or
    // a serious fire. A missile up the tailpipe is decisive even when the wing
    // does not literally come off in the explosion.
    if (aircraft.wreck || aircraft.damage.fuselage.integrity <= 0.0f) return true;
    if (aircraft.damage.leftWing.detached || aircraft.damage.rightWing.detached || aircraft.damage.tail.detached) return true;
    if (aircraft.damage.leftWing.integrity <= 20.0f || aircraft.damage.rightWing.integrity <= 20.0f) return true;
    if (aircraft.damage.tail.integrity <= 20.0f || aircraft.damage.fuselage.integrity <= 20.0f) return true;
    if (aircraft.damage.engine.detached || aircraft.damage.engine.integrity <= 0.0f) return true;
    if (aircraft.damage.fireIntensity >= 0.5f) return true;
    return false;
}



void UpdateBullets(std::vector<Bullet>& bullets, std::vector<Aircraft>& aircraft, EffectSystem& effects, float dt, float& hitMarkerTimer, float& playerHitTimer, int& playerHitCount)
{
    for (Bullet& bullet : bullets)
    {
        if (!bullet.active) continue;

        bullet.previous = bullet.position;
        bullet.position += bullet.velocity*dt;
        bullet.velocity.y -= kGravity*0.18f*dt;
        bullet.life -= dt;

        for (Aircraft& target : aircraft)
        {
            if (bullet.visualOnly) break;
            if (!target.active || target.faction == bullet.faction || target.id == bullet.ownerId) continue;

            int hitPart = 0;
            float hitT = 0.0f;
            if (TestAircraftHit(target, bullet.previous, bullet.position, hitPart, hitT))
            {
                Vector3 hitPosition = bullet.previous + (bullet.position - bullet.previous)*hitT;
                bool criticalBefore = IsAircraftCriticallyDamaged(target);

                if (bullet.explosive)
                {
                    // HE shell: explosive blast damages the hit part and everything nearby.
                    effects.SpawnExplosion(hitPosition, {0.0f, 0.0f, 0.0f}, 0.9f);
                    ApplyDamage(target, hitPart, hitPosition, effects, bullet.damage, AircraftDamageSource::Bullet);
                    ApplyRadialDamage(hitPosition, bullet.explosionRadius, bullet.damage, aircraft, bullet.faction, effects, AircraftDamageSource::Bullet, &target);
                    if (gLanSession != nullptr) LanReportHit(*gLanSession, target, hitPart, bullet.damage, hitPosition, AircraftDamageSource::Bullet);
                    if (bullet.ownerId == 0 && !target.player)
                    {
                        hitMarkerTimer = 0.22f;
                        target.damagedByPlayer = true;
                        target.hitFlashTimer = 0.5f;
                        if (!criticalBefore && IsAircraftCriticallyDamaged(target)) target.criticallyDamagedByPlayer = true;
                        ++playerHitCount;
                    }
                    if (target.player) playerHitTimer = 0.28f;
                    bullet.active = false;
                    break;
                }

                ApplyDamage(target, hitPart, hitPosition, effects, bullet.damage, AircraftDamageSource::Bullet);
                if (gLanSession != nullptr) LanReportHit(*gLanSession, target, hitPart, bullet.damage, hitPosition, AircraftDamageSource::Bullet);
                if (bullet.ownerId == 0 && !target.player)
                {
                    hitMarkerTimer = 0.22f;
                    target.damagedByPlayer = true;
                    target.hitFlashTimer = 0.5f;
                    if (!criticalBefore && IsAircraftCriticallyDamaged(target)) target.criticallyDamagedByPlayer = true;
                    ++playerHitCount;
                }
                if (target.player) playerHitTimer = 0.28f;

                // AP shell: punches through and can keep going to hit another target.
                if (bullet.pierceRemaining > 0)
                {
                    bullet.pierceRemaining--;
                }
                else
                {
                    bullet.active = false;
                }
                break;
            }
        }

        // Environment collision runs after aircraft intersection so a bandit
        // skimming just above the deck still eats the burst instead of the
        // station swallowing every round first. Bullet segments are only about
        // ten metres long, so the ordering difference inside one step is tiny;
        // the important part is that the deck remains a physical backstop.
        if (bullet.active)
        {
            Vector3 stationHit = {0.0f, 0.0f, 0.0f};
            bool hitStation = SegmentHitsStation(bullet.previous, bullet.position, stationHit);
            bool hitTerrain = bullet.position.y < TerrainHeight(bullet.position.x, bullet.position.z);
            if (bullet.life <= 0.0f || hitStation || hitTerrain)
            {
                bullet.active = false;
                if (hitStation)
                {
                    bullet.position = stationHit;
                    for (int spark = 0; spark < 3; ++spark) effects.SpawnSpark(stationHit, bullet.velocity*0.08f);
                    // Strafing a station chips the pressure hull and deck plating.
                    // The bullet must physically strike the station now — firing
                    // through the sky in its general direction no longer counts.
                    if (!bullet.visualOnly && bullet.ownerId == 0)
                        DamageAirfieldsAt(stationHit, 2.0f, bullet.explosive ? 3.0f : 1.2f);
                }
                else if (hitTerrain)
                {
                    Color dirtColor = {90, 68, 45, 70};
                    effects.SpawnSmoke(bullet.position, {0.0f, 4.0f, 0.0f}, 0.8f, 0.9f, dirtColor);
                    // Strafing an airfield chips the structures: rifle-calibre
                    // damage is real but faint next to any explosive payload.
                    if (!bullet.visualOnly && bullet.ownerId == 0)
                        DamageAirfieldsAt(bullet.position, 2.0f, bullet.explosive ? 3.0f : 1.2f);
                }
            }
        }
    }

    bullets.erase(std::remove_if(bullets.begin(), bullets.end(), [](const Bullet& bullet) {
        return !bullet.active;
    }), bullets.end());
}



// Long-range missiles fly further and hit harder but cannot turn with a
// maneuvering target, and they need a radar contact to lock at all.
float GetLongMissileRange(const AircraftSpec& spec)
{
    return spec.armament.missileRange*1.9f;
}



int FindMissileTarget(const Aircraft& shooter, const std::vector<Aircraft>& aircraft, bool longRange)
{
    const AircraftSpec& spec = GetAircraftSpec(shooter.specIndex);
    if (spec.armament.missileCount <= 0 || spec.armament.missileRange <= 0.0f) return -1;

    float lockRange = longRange ? GetLongMissileRange(spec) : spec.armament.missileRange;
    float radarRange = GetRadarRange(spec);
    if (longRange && radarRange <= 0.0f) return -1;

    Basis basis = GetBasis(shooter);
    int bestTarget = -1;
    float bestScore = 0.0f;

    for (const Aircraft& target : aircraft)
    {
        if (!target.active || target.wreck || target.faction == shooter.faction || target.id == shooter.id) continue;
        Vector3 toTarget = target.position - shooter.position;
        float distance = Vector3Length(toTarget);
        // Radar missiles are useless point blank: they cannot turn hard enough.
        float minDistance = longRange ? 380.0f : 80.0f;
        if (distance < minDistance || distance > lockRange) continue;

        if (longRange)
        {
            // No radar contact, no lock: stealth aircraft fade at long range.
            const AircraftSpec& targetSpec = GetAircraftSpec(target.specIndex);
            if (distance > GetRadarDetectionRange(radarRange, targetSpec)) continue;
        }

        Vector3 direction = toTarget/distance;
        float alignment = Vector3DotProduct(basis.forward, direction);
        // Radar missiles only need the target in a generous forward cone.
        if (alignment < (longRange ? 0.35f : 0.76f)) continue;

        // Early short-range missiles are rear-aspect weapons. Tier 8+ weapons
        // and every radar missile are treated as all-aspect.
        bool allAspect = longRange || spec.tier >= 8;
        if (!allAspect)
        {
            Basis targetBasis = GetBasis(target);
            Vector3 targetToShooter = SafeNormalize(shooter.position - target.position);
            if (Vector3DotProduct(targetBasis.forward, targetToShooter) > -0.2f) continue;
        }

        // Prefer a well-aligned target, with a smaller bias toward closer targets.
        float score = alignment*2.0f + (1.0f - distance/lockRange)*0.45f;
        if (score > bestScore)
        {
            bestScore = score;
            bestTarget = target.id;
        }
    }

    return bestTarget;
}



const Aircraft* FindAircraftById(const std::vector<Aircraft>& aircraft, int id)
{
    for (const Aircraft& target : aircraft)
    {
        if (target.id == id) return &target;
    }
    return nullptr;
}



void TryFireMissile(Aircraft& shooter, const std::vector<Aircraft>& aircraft, std::vector<Missile>& missiles, EffectSystem& effects)
{
    if (!shooter.active || shooter.wreck) return;
    bool wantLong = shooter.controls.missileLaunchLong && shooter.missilesLong > 0;
    bool wantShort = shooter.controls.missileLaunch && shooter.missilesShort > 0;
    // Fall back to the other type when the requested one is expended.
    if (!wantLong && !wantShort)
    {
        if (shooter.controls.missileLaunchLong && shooter.missilesShort > 0) wantShort = true;
        else if (shooter.controls.missileLaunch && shooter.missilesLong > 0) wantLong = true;
    }
    if (!wantLong && !wantShort) return;
    if (shooter.missileCooldown > 0.0f) return;

    const AircraftSpec& spec = GetAircraftSpec(shooter.specIndex);
    const ArmamentSpec& armament = spec.armament;
    if (armament.missileCount <= 0) return;

    int activeMissiles = 0;
    for (const Missile& missile : missiles)
    {
        if (missile.active && missile.ownerId == shooter.id) ++activeMissiles;
    }
    // Ripple-fire: up to three live missiles per player aircraft — enough to
    // salvo a target or split shots across a furball. AI stays at two so a
    // single bandit can't delete you with one lock.
    if (activeMissiles >= (shooter.player ? 3 : 2)) return;

    int targetId = FindMissileTarget(shooter, aircraft, wantLong);
    bool stationTarget = false;
    Vector3 stationAim = {};
    if (targetId < 0 && wantLong)
    {
        // No radar shot available: fall back to a heat seeker if one was also requested.
        if (wantShort) { wantLong = false; targetId = FindMissileTarget(shooter, aircraft, false); }
    }
    if (targetId < 0 && wantLong && gAirfields != nullptr)
    {
        // Anti-radiation-style lock: radar missiles can home on the hostile
        // airfield or levitating station when it sits inside the forward cone.
        Basis shooterBasis = GetBasis(shooter);
        float bestDistance = 1e9f;
        for (const Airfield& field : *gAirfields)
        {
            if (field.faction == shooter.faction || field.destroyed) continue;
            Vector3 toField = field.position - shooter.position;
            float distance = Vector3Length(toField);
            if (distance < 500.0f || distance > GetLongMissileRange(spec)*1.5f) continue;
            float alignment = Vector3DotProduct(shooterBasis.forward, toField/distance);
            if (alignment < 0.3f) continue;
            if (distance < bestDistance)
            {
                bestDistance = distance;
                stationTarget = true;
                stationAim = field.position;
            }
        }
        if (!stationTarget) return;
    }
    else if (targetId < 0) return;

    Basis basis = GetBasis(shooter);
    int totalRemaining = shooter.missilesShort + shooter.missilesLong;
    float side = (totalRemaining%2 == 0) ? -1.0f : 1.0f;
    Vector3 launchPosition = shooter.position + basis.forward*4.0f + basis.right*side*1.3f - basis.up*0.4f;

    Missile missile;
    missile.position = launchPosition;
    missile.previous = launchPosition;
    missile.velocity = shooter.velocity + basis.forward*95.0f;
    missile.maxSpeed = armament.missileSpeed;
    missile.turnRate = armament.missileTurnRate;
    missile.damage = armament.missileDamage;
    missile.targetIsStation = stationTarget;
    missile.stationAimPoint = stationAim;
    if (stationTarget) targetId = -1;
    missile.targetId = targetId;
    missile.ownerId = shooter.id;
    // Warn the human: a seeker inbound on the player screams on the HUD.
    const Aircraft* warnedTarget = FindAircraftById(aircraft, targetId);
    if (warnedTarget != nullptr && warnedTarget->player) g_missileInboundTimer = std::max(g_missileInboundTimer, 3.5f);
    missile.faction = shooter.faction;
    missile.guidance = shooter.player ? 1.0f : 0.55f;
    missile.turnRate *= 1.45f;
    missile.longRange = wantLong;
    if (wantLong)
    {
        // Radar missile: faster and harder hitting, but a much clumsier turn.
        missile.maxSpeed *= 1.12f;
        missile.turnRate *= 0.5f;
        missile.damage *= 1.25f;
        missile.life = 7.0f + GetLongMissileRange(spec)/std::max(missile.maxSpeed, 1.0f);
    }
    else
    {
        missile.life = 7.0f + armament.missileRange/std::max(armament.missileSpeed, 1.0f);
    }
    missile.flareVulnerability = RandomFloat(0.0f, 1.0f);
    // Radar-guided weapons home on the radar return, not heat: flares rarely fool them.
    if (wantLong && missile.flareVulnerability < 0.8f) missile.flareVulnerability += 0.55f;
    missiles.push_back(missile);

    if (wantLong) --shooter.missilesLong;
    else --shooter.missilesShort;
    shooter.missileCooldown = shooter.player ? 0.85f : 14.0f;
    effects.SpawnFire(launchPosition, basis.forward*30.0f, 0.8f, 0.35f);
}



void ExplodeMissile(Missile& missile, std::vector<Aircraft>& aircraft, EffectSystem& effects, Sound explosionSound,
                    float& hitMarkerTimer, float& playerHitTimer, Aircraft* directTarget, int hitPart, int& playerHitCount)
{
    missile.active = false;
    effects.SpawnExplosion(missile.position, missile.velocity*0.15f, 1.35f);
    SetSoundPitch(explosionSound, RandomFloat(0.86f, 1.08f));
    PlaySound(explosionSound);

    if (directTarget != nullptr)
    {
        if (gLanSession != nullptr) LanReportHit(*gLanSession, *directTarget, hitPart, missile.damage, missile.position, AircraftDamageSource::Missile);
        ApplyDamage(*directTarget, hitPart, missile.position, effects, missile.damage, AircraftDamageSource::Missile);
        if (missile.ownerId == 0 && !directTarget->player)
        {
            hitMarkerTimer = 0.28f;
            directTarget->damagedByPlayer = true;
            directTarget->hitFlashTimer = 0.5f;
            if (IsAircraftCriticallyDamaged(*directTarget)) directTarget->criticallyDamagedByPlayer = true;
            ++playerHitCount;
        }
        if (directTarget->player) playerHitTimer = 0.34f;
    }
    ApplyRadialDamage(missile.position, 8.0f, missile.damage, aircraft, missile.faction, effects, AircraftDamageSource::Missile, directTarget);
}



void FireFlares(Aircraft& aircraft, std::vector<Flare>& flares, EffectSystem& effects, std::vector<Missile>* missiles)
{
    if (!aircraft.active || aircraft.wreck || aircraft.flaresRemaining <= 0 || aircraft.flareCooldown > 0.0f) return;
    aircraft.flareCooldown = 1.2f;
    --aircraft.flaresRemaining;
    // Countermeasure roll: each missile currently homing on this aircraft has
    // a flat 50% chance to lose the lock entirely and continue ballistic.
    // Geometry-based seduction still applies to the survivors.
    if (missiles != nullptr)
    {
        for (Missile& missile : *missiles)
        {
            if (!missile.active || missile.targetIsStation || missile.targetId != aircraft.id) continue;
            if (Vector3Distance(missile.position, aircraft.position) > 2200.0f) continue;
            if (RandomFloat(0.0f, 1.0f) < 0.5f)
            {
                missile.targetId = -1;
                missile.guidance = 0.0f;
            }
        }
    }
    Basis basis = GetBasis(aircraft);
    for (int i = 0; i < 3; ++i)
    {
        Flare flare;
        flare.position = aircraft.position - basis.forward*3.0f + Vector3{RandomFloat(-0.6f, 0.6f), RandomFloat(-0.8f, -0.2f), RandomFloat(-0.6f, 0.6f)};
        flare.velocity = aircraft.velocity*0.55f - basis.forward*14.0f + Vector3{RandomFloat(-3.0f, 3.0f), RandomFloat(-2.0f, 0.5f), RandomFloat(-3.0f, 3.0f)};
        flare.life = RandomFloat(2.4f, 3.3f);
        flare.faction = aircraft.faction;
        flare.active = true;
        flares.push_back(flare);
    }
    effects.SpawnFire(aircraft.position - basis.forward*3.2f, aircraft.velocity*0.4f, 0.8f, 0.14f);
}



void UpdateFlares(std::vector<Flare>& flares, EffectSystem& effects, float dt)
{
    for (Flare& flare : flares)
    {
        if (!flare.active) continue;
        flare.life -= dt;
        if (flare.life <= 0.0f || flare.position.y < TerrainHeight(flare.position.x, flare.position.z))
        {
            flare.active = false;
            continue;
        }
        flare.velocity.y -= 6.5f*dt;
        flare.velocity = flare.velocity*(1.0f - 0.9f*dt);
        flare.position += flare.velocity*dt;
        // Intensely bright burning: the whole point is to look hotter than a jet pipe.
        effects.SpawnFire(flare.position, flare.velocity*0.1f, 0.55f, 0.09f);
        if (GetRandomValue(0, 100) < 60) effects.SpawnFire(flare.position, flare.velocity*0.05f, 0.3f, 0.12f);
    }
}



void UpdateMissiles(std::vector<Missile>& missiles, std::vector<Aircraft>& aircraft, std::vector<Flare>& flares, EffectSystem& effects, float dt,
                    Sound explosionSound, float& hitMarkerTimer, float& playerHitTimer, int& playerHitCount)
{
    for (Missile& missile : missiles)
    {
        if (!missile.active) continue;

        missile.previous = missile.position;
        const Aircraft* target = FindAircraftById(aircraft, missile.targetId);
        float speed = Vector3Length(missile.velocity);
        Vector3 direction = SafeNormalize(missile.velocity);

        // Flare seduction: a burning flare close to the missile's flight path is
        // hotter than the target's engine and drags the seeker onto it.
        const Flare* seducingFlare = nullptr;
        float targetDistance = (target != nullptr) ? Vector3Distance(target->position, missile.position) : 1e9f;
        float bestFlareDistance = missile.flareVulnerability < 0.55f ? std::min(95.0f, targetDistance) : 0.0f;
        for (const Flare& flare : flares)
        {
            if (!flare.active) continue;
            float flareDistance = Vector3Distance(flare.position, missile.position);
            if (flareDistance < bestFlareDistance)
            {
                bestFlareDistance = flareDistance;
                seducingFlare = &flare;
            }
        }

        if (seducingFlare != nullptr)
        {
            Vector3 desiredDirection = SafeNormalize(seducingFlare->position - missile.position, direction);
            float cosine = std::clamp(Vector3DotProduct(direction, desiredDirection), -1.0f, 1.0f);
            float angle = acosf(cosine);
            float maxTurn = missile.turnRate*missile.guidance*dt;
            float steer = angle > 0.0001f ? std::min(1.0f, maxTurn/angle) : 0.0f;
            direction = SafeNormalize(direction*(1.0f - steer) + desiredDirection*steer, desiredDirection);
            if (bestFlareDistance < 7.0f)
            {
                // The missile wastes itself on the flare.
                ExplodeMissile(missile, aircraft, effects, explosionSound, hitMarkerTimer, playerHitTimer, nullptr, 0, playerHitCount);
                continue;
            }
        }
        else if (missile.targetIsStation)
        {
            // Fixed-point homing: the station does not move, so plain pursuit.
            Vector3 desiredDirection = SafeNormalize(missile.stationAimPoint - missile.position, direction);
            float cosine = std::clamp(Vector3DotProduct(direction, desiredDirection), -1.0f, 1.0f);
            float angle = acosf(cosine);
            float maxTurn = missile.turnRate*missile.guidance*dt;
            float steer = angle > 0.0001f ? std::min(1.0f, maxTurn/angle) : 0.0f;
            direction = SafeNormalize(direction*(1.0f - steer) + desiredDirection*steer, desiredDirection);
        }
        else if (target != nullptr && target->active && !target->wreck)
        {
            // Proportional-navigation-inspired simplified lead pursuit.
            Vector3 toTarget = target->position - missile.position;
            float distance = Vector3Length(toTarget);
            float interceptTime = distance/std::max(speed, 1.0f);
            Vector3 aimPoint = target->position + target->velocity*interceptTime*0.65f*missile.guidance;
            Vector3 desiredDirection = SafeNormalize(aimPoint - missile.position, direction);
            float cosine = std::clamp(Vector3DotProduct(direction, desiredDirection), -1.0f, 1.0f);
            float angle = acosf(cosine);
            float maxTurn = missile.turnRate*missile.guidance*dt;
            float steer = angle > 0.0001f ? std::min(1.0f, maxTurn/angle) : 0.0f;
            direction = SafeNormalize(direction*(1.0f - steer) + desiredDirection*steer, desiredDirection);
        }

        speed = std::min(missile.maxSpeed, speed + 210.0f*dt);
        missile.velocity = direction*speed;
        missile.position += missile.velocity*dt;
        missile.life -= dt;

        // Thick corkscrewing missile ribbon: dense long-lived puffs emitted
        // slightly off-axis in a rotating pattern, so the trail reads as a
        // spiralling column rather than a ruler-straight dotted line.
        missile.smokeAccumulator += dt*38.0f;
        while (missile.smokeAccumulator >= 1.0f)
        {
            missile.smokeAccumulator -= 1.0f;
            missile.spiralPhase += 1.9f;
            Vector3 spiralUp = SafeNormalize(Vector3CrossProduct(direction, {0.0f, 1.0f, 0.0f}), {0.0f, 1.0f, 0.0f});
            Vector3 spiralSide = SafeNormalize(Vector3CrossProduct(direction, spiralUp), {1.0f, 0.0f, 0.0f});
            Vector3 spiral = spiralUp*cosf(missile.spiralPhase) + spiralSide*sinf(missile.spiralPhase);
            Color smokeColor = {228, 228, 220, 62};
            effects.SpawnSmoke(missile.position - direction*2.0f + spiral*0.35f, missile.velocity*0.08f, 0.8f, 1.6f, smokeColor);
        }
        if (GetRandomValue(0, 100) < 35)
        {
            effects.SpawnFire(missile.position - direction*1.2f, missile.velocity*0.18f, 0.34f, 0.12f);
        }

        bool exploded = false;
        for (Aircraft& targetAircraft : aircraft)
        {
            if (!targetAircraft.active || targetAircraft.faction == missile.faction || targetAircraft.id == missile.ownerId) continue;

            int hitPart = 0;
            float hitT = 0.0f;
            float proximity = Vector3Distance(targetAircraft.position, missile.position);
            if (TestAircraftHit(targetAircraft, missile.previous, missile.position, hitPart, hitT))
            {
                missile.position = missile.previous + (missile.position - missile.previous)*hitT;
                ExplodeMissile(missile, aircraft, effects, explosionSound, hitMarkerTimer, playerHitTimer, &targetAircraft, hitPart, playerHitCount);
                exploded = true;
                break;
            }
            if (proximity < (missile.guidance > 0.9f ? 10.0f : 6.5f))
            {
                ExplodeMissile(missile, aircraft, effects, explosionSound, hitMarkerTimer, playerHitTimer, &targetAircraft, 0, playerHitCount);
                exploded = true;
                break;
            }
        }
        if (!exploded && missile.targetIsStation && gAirfields != nullptr)
        {
            Vector3 stationHit = {0.0f, 0.0f, 0.0f};
            if (SegmentHitsStation(missile.previous, missile.position, stationHit))
            {
                missile.position = stationHit;
                DamageAirfieldsAt(stationHit, 30.0f, missile.damage*2.2f);
                effects.SpawnExplosion(stationHit, missile.velocity*0.1f, 2.2f);
                missile.active = false;
                exploded = true;
            }
            else
            {
                for (Airfield& field : *gAirfields)
                {
                    if (field.faction == missile.faction || field.destroyed) continue;
                    if (field.position.y < 100.0f) continue;
                    float halfW = kStationDeckWidth*0.5f + 0.8f;
                    float halfL = kStationDeckLength*0.5f + 0.8f;
                    Vector3 deckMin = {field.position.x - halfW, field.position.y - 5.2f, field.position.z - halfL};
                    Vector3 deckMax = {field.position.x + halfW, field.position.y + 0.8f, field.position.z + halfL};
                    float hullY = field.position.y - 14.0f;
                    float hullR = 11.5f;
                    float hullHalfL = kStationDeckLength*0.47f;
                    Vector3 hullMin = {field.position.x - hullR, hullY - hullR, field.position.z - hullHalfL};
                    Vector3 hullMax = {field.position.x + hullR, hullY + hullR, field.position.z + hullHalfL};
                    float proximity = std::min(DistancePointAabb(missile.position, deckMin, deckMax),
                                               DistancePointAabb(missile.position, hullMin, hullMax));
                    if (proximity < 14.0f)
                    {
                        DamageAirfieldsAt(missile.position, 30.0f, missile.damage*2.2f);
                        effects.SpawnExplosion(missile.position, missile.velocity*0.1f, 2.2f);
                        missile.active = false;
                        exploded = true;
                        break;
                    }
                }
            }
        }
        if (exploded) continue;

        if (missile.position.y < TerrainHeight(missile.position.x, missile.position.z) || missile.life <= 0.0f)
        {
            if (missile.position.y < TerrainHeight(missile.position.x, missile.position.z))
            {
                ExplodeMissile(missile, aircraft, effects, explosionSound, hitMarkerTimer, playerHitTimer, nullptr, 0, playerHitCount);
            }
            else
            {
                missile.active = false;
            }
        }
    }

    missiles.erase(std::remove_if(missiles.begin(), missiles.end(), [](const Missile& missile) {
        return !missile.active;
    }), missiles.end());
}



// ---- Air-to-ground ordnance: bombs and rockets ----

// The shared airfield damage rule: explosions and strafing converge here so a
// bomb crater, a rocket impact and a bullet burst all mean the same thing to
// the structure. Returns the structural damage actually dealt.
float DamageAirfieldsAt(Vector3 point, float blastRadius, float maxDamage)
{
    if (gAirfields == nullptr) return 0.0f;
    float dealt = 0.0f;
    for (Airfield& field : *gAirfields)
    {
        if (field.destroyed) continue;
        float dx = point.x - field.position.x;
        float dz = point.z - field.position.z;
        float horizontal = sqrtf(dx*dx + dz*dz);
        float effective = field.radius + blastRadius;
        if (horizontal > effective) continue;
        bool station = field.position.y > 100.0f;
        float vertical = std::fabs(point.y - field.position.y);
        float verticalReach = (station ? 42.0f : 70.0f) + blastRadius;
        if (vertical > verticalReach) continue;
        // Full structural damage inside the core, fading to nothing at the
        // blast edge — a bomb on the runway centre wrecks buildings, one
        // dropping in the outfield grass barely scorches them. Height matters
        // too: a blast on the ground cannot hurt a station one hundred
        // kilometres above it, and a space blast cannot crater a ground strip.
        float falloff = 1.0f - horizontal/effective;
        falloff *= 1.0f - vertical/verticalReach;
        float damage = maxDamage*falloff;
        field.hp = std::max(0.0f, field.hp - damage);
        dealt = std::max(dealt, damage);
        // Heavy structural hits announce themselves; rifle-calibre chip damage
        // stays quiet so strafing does not spam the label every round.
        if (damage >= 4.0f)
        {
            Vector3 labelPos = {field.position.x, field.position.y + 14.0f, field.position.z};
            bool station = field.position.y > 100.0f;
            if (field.hp <= 0.0f)
                AddCombatText(labelPos, station ? "STATION DESTROYED" : "AIRFIELD DESTROYED", {255, 200, 70, 255});
            else
                AddCombatText(labelPos, station ? "STATION HIT" : "AIRFIELD HIT", {255, 220, 110, 255});
        }
        if (field.hp <= 0.0f) field.destroyed = true;
    }
    return dealt;
}



void DropBomb(Aircraft& aircraft, std::vector<Ordnance>& ordnance)
{
    if (!aircraft.active || aircraft.wreck || aircraft.bombsCarried <= 0) return;
    --aircraft.bombsCarried;
    // The account stockpile is drawn down at the moment of release — the one
    // point where the weapon is truly and irrevocably spent. Training
    // munitions are free issue: the tutorial never touches the account.
    if (aircraft.player && !g_tutorial.active) g_ordnanceBombs = std::max(0, g_ordnanceBombs - 1);
    Basis basis = GetBasis(aircraft);
    Ordnance bomb;
    bomb.position = aircraft.position - basis.up*1.6f;
    bomb.previous = bomb.position;
    // A bomb leaves the rack with exactly the carrier's velocity — the
    // ballistic arc the player aims is the aircraft's own flight path.
    bomb.velocity = aircraft.velocity;
    bomb.rocket = false;
    bomb.damage = 210.0f;
    bomb.blastRadius = 34.0f;
    bomb.airfieldDamage = 170.0f;
    bomb.ownerId = aircraft.id;
    bomb.faction = aircraft.faction;
    ordnance.push_back(bomb);
}



void FireRocket(Aircraft& aircraft, std::vector<Ordnance>& ordnance)
{
    if (!aircraft.active || aircraft.wreck || aircraft.rocketsCarried <= 0) return;
    --aircraft.rocketsCarried;
    if (aircraft.player && !g_tutorial.active) g_ordnanceRockets = std::max(0, g_ordnanceRockets - 1);
    Basis basis = GetBasis(aircraft);
    Ordnance rocket;
    rocket.position = aircraft.position + basis.forward*4.0f - basis.up*1.2f;
    rocket.previous = rocket.position;
    rocket.velocity = aircraft.velocity + basis.forward*150.0f;
    rocket.rocket = true;
    rocket.damage = 95.0f;
    rocket.blastRadius = 15.0f;
    rocket.airfieldDamage = 62.0f;
    rocket.life = 12.0f;
    rocket.ownerId = aircraft.id;
    rocket.faction = aircraft.faction;
    ordnance.push_back(rocket);
}



void UpdateOrdnance(std::vector<Ordnance>& ordnance, std::vector<Aircraft>& aircraft, EffectSystem& effects, float dt,
                    Sound explosionSound, float& hitMarkerTimer, int& playerHitCount)
{
    for (Ordnance& round : ordnance)
    {
        if (!round.active) continue;

        round.previous = round.position;
        if (round.rocket)
        {
            // Rocket motor: strong early thrust along the current velocity
            // vector, then a coasting ballistic finish.
            float speed = Vector3Length(round.velocity);
            if (speed > 1.0f && round.life > 10.0f)
            {
                Vector3 thrust = (round.velocity/speed)*55.0f;
                round.velocity += thrust*dt;
            }
            round.velocity.y -= kGravity*0.35f*dt;
            if (GetRandomValue(0, 100) < 55)
                effects.SpawnSmoke(round.position, round.velocity*0.05f, 0.5f, 0.35f, Color{200, 200, 195, 90});
        }
        else
        {
            // Free-fall bomb: gravity in full, a whisper of drag.
            round.velocity.y -= kGravity*dt;
            round.velocity = round.velocity*(1.0f - 0.02f*dt);
        }
        round.position += round.velocity*dt;
        round.life -= dt;

        if (round.life <= 0.0f)
        {
            round.active = false;
            continue;
        }

        // Rockets proximity-detonate against aircraft: they are direct-fire
        // weapons, so a near miss still bursts. Bombs only ever hit the ground.
        bool detonate = false;
        Vector3 detonation = round.position;
        if (round.rocket)
        {
            for (Aircraft& target : aircraft)
            {
                if (!target.active || target.faction == round.faction || target.id == round.ownerId) continue;
                if (Vector3Distance(target.position, round.position) < 9.0f)
                {
                    detonate = true;
                    detonation = round.position;
                    break;
                }
            }
        }
        if (!detonate)
        {
            Vector3 stationHit = {0.0f, 0.0f, 0.0f};
            if (SegmentHitsStation(round.previous, round.position, stationHit))
            {
                detonate = true;
                detonation = stationHit;
            }
        }
        if (!detonate && round.position.y <= TerrainHeight(round.position.x, round.position.z))
        {
            detonate = true;
            detonation = {round.position.x, 0.0f, round.position.z};
        }
        if (!detonate) continue;

        round.active = false;
        effects.SpawnExplosion(detonation, {0.0f, 0.0f, 0.0f}, round.rocket ? 1.2f : 2.6f);
        if (round.ownerId == 0 && explosionSound.frameCount > 0) PlaySound(explosionSound);
        // Ground bursts throw a dirt column; the scale sells the payload.
        if (detonation.y < 1.0f)
        {
            Color dirtColor = {96, 74, 48, 130};
            for (int i = 0; i < (round.rocket ? 3 : 9); ++i)
                effects.SpawnSmoke(detonation, {RandomFloat(-6.0f, 6.0f), RandomFloat(9.0f, 22.0f), RandomFloat(-6.0f, 6.0f)},
                                   1.6f, round.rocket ? 1.4f : 3.2f, dirtColor);
        }

        // Single damage application through the shared radial rule (shield
        // absorption, toughness scaling, part loss), with the player-credit
        // bookkeeping snapshotted around it.
        std::vector<bool> criticalBefore(aircraft.size(), false);
        for (size_t i = 0; i < aircraft.size(); ++i) criticalBefore[i] = IsAircraftCriticallyDamaged(aircraft[i]);
        ApplyRadialDamage(detonation, round.blastRadius, round.damage, aircraft, round.faction, effects, AircraftDamageSource::Missile, nullptr);
        bool criticalCredit = false;
        if (round.ownerId == 0)
        {
            for (size_t i = 0; i < aircraft.size(); ++i)
            {
                Aircraft& target = aircraft[i];
                if (!target.active || target.player || target.faction == round.faction) continue;
                if (Vector3Distance(target.position, detonation) > round.blastRadius) continue;
                target.damagedByPlayer = true;
                target.hitFlashTimer = 0.5f;
                if (!criticalBefore[i] && IsAircraftCriticallyDamaged(target)) target.criticallyDamagedByPlayer = true;
                ++playerHitCount;
                criticalCredit = true;
            }
        }

        float structural = DamageAirfieldsAt(detonation, round.blastRadius, round.airfieldDamage);
        if (round.ownerId == 0 && (criticalCredit || structural > 0.0f)) hitMarkerTimer = 0.25f;
    }

    ordnance.erase(std::remove_if(ordnance.begin(), ordnance.end(), [](const Ordnance& round) {
        return !round.active;
    }), ordnance.end());
}



void HandleAircraftCollisions(std::vector<Aircraft>& aircraft, EffectSystem& effects, Sound explosionSound, float dt)
{
    struct CollisionZone
    {
        int part;
        Vector3 localCenter;
        float radius;
    };

    // Multiple smaller spheres approximate the aircraft much better than one large
    // bounding sphere: wingtips can clip another aircraft while distant empty space
    // around the fuselage does not count as a collision.
    constexpr CollisionZone zones[] = {
        {4, {0.0f, 0.0f, -2.85f}, 0.95f},
        {0, {0.0f, 0.0f, -0.1f}, 1.25f},
        {1, {-1.55f, 0.0f, -0.05f}, 1.05f},
        {1, {-3.35f, 0.0f, 0.0f}, 1.0f},
        {2, {1.55f, 0.0f, -0.05f}, 1.05f},
        {2, {3.35f, 0.0f, 0.0f}, 1.0f},
        {3, {0.0f, 0.3f, 3.25f}, 0.95f}
    };

    struct ContactCandidate
    {
        bool found = false;
        float time = 1.0f;
        float endOverlap = 0.0f;
        int partA = 0;
        int partB = 0;
        Vector3 startA = {0.0f, 0.0f, 0.0f};
        Vector3 endA = {0.0f, 0.0f, 0.0f};
        Vector3 startB = {0.0f, 0.0f, 0.0f};
        Vector3 endB = {0.0f, 0.0f, 0.0f};
    };

    dt = std::max(dt, 0.0001f);

    for (size_t first = 0; first < aircraft.size(); ++first)
    {
        Aircraft& a = aircraft[first];
        if (!a.active) continue;

        for (size_t second = first + 1; second < aircraft.size(); ++second)
        {
            Aircraft& b = aircraft[second];
            if (!b.active) continue;

            Vector3 relativeVelocity = a.velocity - b.velocity;
            float relativeSpeed = Vector3Length(relativeVelocity);
            float broadphaseDistance = 8.5f + relativeSpeed*dt;
            if (Vector3Distance(a.position, b.position) > broadphaseDistance) continue;

            ContactCandidate swept;
            ContactCandidate overlapping;

            for (const CollisionZone& zoneA : zones)
            {
                if (GetDamagePart(a.damage, zoneA.part)->detached) continue;
                Vector3 endA = LocalToWorld(a, zoneA.localCenter);
                Vector3 startA = endA - a.velocity*dt;

                for (const CollisionZone& zoneB : zones)
                {
                    if (GetDamagePart(b.damage, zoneB.part)->detached) continue;
                    Vector3 endB = LocalToWorld(b, zoneB.localCenter);
                    Vector3 startB = endB - b.velocity*dt;
                    float radiusSum = zoneA.radius + zoneB.radius;

                    Vector3 endDelta = endA - endB;
                    float endDistance = Vector3Length(endDelta);
                    float endOverlap = radiusSum - endDistance;
                    if (endOverlap > overlapping.endOverlap)
                    {
                        overlapping.found = true;
                        overlapping.time = 1.0f;
                        overlapping.endOverlap = endOverlap;
                        overlapping.partA = zoneA.part;
                        overlapping.partB = zoneB.part;
                        overlapping.startA = startA;
                        overlapping.endA = endA;
                        overlapping.startB = startB;
                        overlapping.endB = endB;
                    }

                    // Sweep the smaller relative segment over this frame. This prevents
                    // a 200 m/s head-on pass from jumping straight through the other
                    // aircraft between two rendered frames.
                    Vector3 relativeStart = startA - startB;
                    Vector3 relativeEnd = endA - endB;
                    float hitTime = 0.0f;
                    if (SegmentSphere(relativeStart, relativeEnd, {0.0f, 0.0f, 0.0f}, radiusSum, hitTime) &&
                        hitTime < swept.time)
                    {
                        swept.found = true;
                        swept.time = hitTime;
                        swept.endOverlap = endOverlap;
                        swept.partA = zoneA.part;
                        swept.partB = zoneB.part;
                        swept.startA = startA;
                        swept.endA = endA;
                        swept.startB = startB;
                        swept.endB = endB;
                    }
                }
            }

            ContactCandidate contact = swept.found ? swept : overlapping;
            if (!contact.found) continue;

            Vector3 contactA = contact.startA + (contact.endA - contact.startA)*contact.time;
            Vector3 contactB = contact.startB + (contact.endB - contact.startB)*contact.time;
            Vector3 separationNormal = SafeNormalize(contact.endB - contact.endA, {0.0f, 0.0f, -1.0f});

            // Resolve current penetration, but do not teleport aircraft backwards after
            // a swept pass-through whose end positions are already separated.
            if (contact.endOverlap > 0.0f)
            {
                float separation = contact.endOverlap*0.54f;
                a.position -= separationNormal*separation;
                b.position += separationNormal*separation;
            }

            if (a.collisionCooldown > 0.0f || b.collisionCooldown > 0.0f) continue;

            Vector3 impactNormal = SafeNormalize(contactB - contactA, separationNormal);
            float normalClosingSpeed = Vector3DotProduct(relativeVelocity, impactNormal);
            if (normalClosingSpeed < 0.0f)
            {
                impactNormal = impactNormal*(-1.0f);
                normalClosingSpeed = -normalClosingSpeed;
            }

            Vector3 tangentialVelocity = relativeVelocity - impactNormal*normalClosingSpeed;
            float tangentialSpeed = Vector3Length(tangentialVelocity);
            float impactSpeed = normalClosingSpeed + tangentialSpeed*0.35f;
            if (impactSpeed < 4.0f) continue;

            Vector3 impactPoint = contactA + (contactB - contactA)*0.5f;
            float impactSeverity = std::clamp(impactSpeed/95.0f, 0.15f, 1.55f);
            float impactDamage = impactSpeed*(impactSpeed > 80.0f ? 0.75f : (impactSpeed > 35.0f ? 0.45f : 0.28f));

            ApplyDamage(a, contact.partA, impactPoint, effects, impactDamage);
            ApplyDamage(b, contact.partB, impactPoint, effects, impactDamage);

            // High-energy impacts transmit structural loads beyond the first contact
            // surface. Nose/fuselage impacts transfer more energy than a wingtip scrape.
            bool structuralImpact = contact.partA == 0 || contact.partA == 4 ||
                                    contact.partB == 0 || contact.partB == 4;
            float transmittedDamage = impactDamage*(structuralImpact ? 0.32f : 0.14f);
            if (impactSpeed > 30.0f)
            {
                ApplyDamage(a, 0, impactPoint, effects, transmittedDamage);
                ApplyDamage(b, 0, impactPoint, effects, transmittedDamage);
            }

            for (int i = 0; i < 10; ++i) effects.SpawnSpark(impactPoint, (a.velocity + b.velocity)*0.25f);
            effects.SpawnDebris(impactPoint, (a.velocity + b.velocity)*0.35f,
                                {0.35f, 0.08f, 0.7f}, DARKGRAY, impactSpeed > 35.0f);
            if (impactSpeed > 55.0f)
            {
                effects.SpawnExplosion(impactPoint, (a.velocity + b.velocity)*0.25f, 0.45f + impactSeverity*0.35f);
                SetSoundPitch(explosionSound, RandomFloat(0.72f, 0.94f));
                PlaySound(explosionSound);
            }

            // Exchange only part of the closing momentum. This is still arcade physics,
            // but it produces visible energy loss, deflection, and post-impact tumbling
            // instead of the aircraft passing through one another.
            float impulse = normalClosingSpeed*0.5f;
            a.velocity -= impactNormal*impulse;
            b.velocity += impactNormal*impulse;
            a.velocity += RandomVector(impactSpeed*0.018f);
            b.velocity += RandomVector(impactSpeed*0.018f);

            float spinImpulse = impactSpeed*0.012f;
            a.angularRates.x += RandomFloat(-spinImpulse, spinImpulse);
            a.angularRates.y += RandomFloat(-spinImpulse, spinImpulse);
            a.angularRates.z += RandomFloat(-spinImpulse, spinImpulse);
            b.angularRates.x += RandomFloat(-spinImpulse, spinImpulse);
            b.angularRates.y += RandomFloat(-spinImpulse, spinImpulse);
            b.angularRates.z += RandomFloat(-spinImpulse, spinImpulse);

            a.collisionCooldown = 0.45f;
            b.collisionCooldown = 0.45f;
        }
    }
}



const Aircraft* PickAITarget(Aircraft& bot, std::vector<Aircraft>& aircraft, float dt)
{
    bot.aiRetargetTimer -= dt;
    const Aircraft* current = FindAircraftById(aircraft, bot.aiTargetId);
    if (current != nullptr && current->active && !current->wreck && current->faction != bot.faction
        && bot.aiRetargetTimer > 0.0f)
    {
        return current;
    }

    // Nearest hostile aircraft becomes the target; allies really do help.
    const Aircraft* best = nullptr;
    float bestDistance = 1e9f;
    for (const Aircraft& candidate : aircraft)
    {
        if (!candidate.active || candidate.wreck) continue;
        if (candidate.faction == bot.faction || candidate.id == bot.id) continue;
        float distance = Vector3Distance(candidate.position, bot.position);
        if (distance < bestDistance)
        {
            bestDistance = distance;
            best = &candidate;
        }
    }
    bot.aiTargetId = (best != nullptr) ? best->id : -1;
    bot.aiRetargetTimer = RandomFloat(3.0f, 6.0f);
    return best;
}



void UpdateEnemyAI(Aircraft& enemy, const Aircraft* target, float dt)
{
    if (!enemy.active || enemy.wreck) return;

    // Ground roll: runway start. Full throttle, wings level, rotate once fast
    // enough, then hand over to normal airborne behaviour.
    if (enemy.grounded)
    {
        enemy.controls.firing = false;
        enemy.controls.missileLaunch = false;
        enemy.controls.missileLaunchLong = false;
        enemy.controls.roll = 0.0f;
        enemy.controls.yaw = 0.0f;
        enemy.controls.throttle = 1.0f;
        float rotateAt = 22.0f*eraSpeedScaleGround(GetAircraftSpec(enemy.specIndex));
        enemy.controls.pitch = Vector3Length(enemy.velocity) > rotateAt ? 0.85f : 0.0f;
        return;
    }

    // Low-altitude climb-out: right after rotation the aircraft is slow and
    // fragile, so it climbs gently wings-level instead of chasing the target
    // into the ground. Also rescues combat aircraft that end up low and slow.
    if (enemy.position.y < 130.0f)
    {
        float climbSpeed = Vector3Length(enemy.velocity);
        float rotateAt = 22.0f*eraSpeedScaleGround(GetAircraftSpec(enemy.specIndex));
        float margin = climbSpeed/std::max(rotateAt, 1.0f);
        enemy.controls.firing = false;
        enemy.controls.missileLaunch = false;
        enemy.controls.missileLaunchLong = false;
        enemy.controls.throttle = 1.0f;
        enemy.controls.roll = 0.0f;
        enemy.controls.yaw = 0.0f;
        enemy.controls.pitch = margin > 1.3f ? 0.3f : 0.1f;
        return;
    }

    enemy.aiPhase += dt;

    // Containment discipline: bots do not waste the sortie chasing the edge
    // of the world. Before normal pursuit, any aircraft in the force-field
    // margin is ordered back toward the part of the battlefield its target
    // actually occupies. The physical field pushes too, but this steering is
    // what stops a determined AI nose-down run at the wall.
    constexpr float containmentStart = kWorldSize*0.5f - kBattlefieldForceFieldMargin;
    constexpr float innerBattlefield = kWorldSize*0.5f - kBattlefieldForceFieldMargin - 1400.0f;
    if (std::fabs(enemy.position.x) > containmentStart || std::fabs(enemy.position.z) > containmentStart)
    {
        Vector3 rally = {0.0f, enemy.position.y, 0.0f};
        if (target != nullptr)
        {
            rally.x = std::clamp(target->position.x, -innerBattlefield, innerBattlefield);
            rally.y = target->position.y;
            rally.z = std::clamp(target->position.z, -innerBattlefield, innerBattlefield);
        }
        Vector3 returnDirection = SafeNormalize(rally - enemy.position, {0.0f, 0.0f, 1.0f});
        Quaternion inverseOrientation = QuaternionInvert(enemy.orientation);
        Vector3 localReturn = Vector3RotateByQuaternion(returnDirection, inverseOrientation);
        enemy.controls.pitch = std::clamp(localReturn.y*3.0f, -0.7f, 0.7f);
        enemy.controls.yaw = std::clamp(localReturn.x*2.8f, -1.0f, 1.0f);
        enemy.controls.roll = std::clamp(localReturn.x*2.2f, -1.0f, 1.0f);
        enemy.controls.firing = false;
        enemy.controls.missileLaunch = false;
        enemy.controls.missileLaunchLong = false;
        enemy.controls.throttle = 1.0f;
        return;
    }

    if (target == nullptr || !target->active)
    {
        enemy.controls.pitch = 0.0f;
        enemy.controls.yaw = 0.0f;
        enemy.controls.roll = 0.0f;
        enemy.controls.firing = false;
        enemy.controls.throttle = 1.0f;
        return;
    }

    Basis enemyBasis = GetBasis(enemy);
    float enemySpeed = Vector3Length(enemy.velocity);
    float skill = std::clamp(enemy.aiSkill, 0.4f, 1.0f);

    Vector3 toPlayer = target->position - enemy.position;
    float distance = Vector3Length(toPlayer);
    Vector3 desiredDirection = SafeNormalize(toPlayer);
    Quaternion inverseOrientation = QuaternionInvert(enemy.orientation);
    // Long-range transit: fly toward the fight at a sane cruise altitude instead
    // of chasing a distant target up into the sky or down into the dirt.
    if (distance > 1200.0f)
    {
        Vector3 cruisePoint = {target->position.x, 420.0f, target->position.z};
        desiredDirection = SafeNormalize(cruisePoint - enemy.position, desiredDirection);
    }
    Vector3 localDirection = Vector3RotateByQuaternion(desiredDirection, inverseOrientation);

    // Lead pursuit: aim where the player will be when bullets arrive, making
    // gunnery much more lethal. Higher skill = more lead.
    float timeToTarget = distance/kBulletSpeed;
    Vector3 leadPosition = target->position + target->velocity*timeToTarget;
    Vector3 toLead = leadPosition - enemy.position;
    Vector3 desiredLeadDirection = SafeNormalize(toLead);
    Vector3 localLead = Vector3RotateByQuaternion(desiredLeadDirection, inverseOrientation);

    float leadBlend = skill*0.7f;
    Vector3 localAim = localDirection*(1.0f - leadBlend) + localLead*leadBlend;
    if (distance > 1200.0f) localAim = localDirection;
    localAim = SafeNormalize(localAim, {0.0f, 0.0f, -1.0f});

    // Aim is imperfect and wanders with skill. Without this the prototype's exact
    // lead calculation makes head-on jet passes instantly lethal at unrealistic ranges.
    float aimError = 0.006f + (1.02f - skill)*0.032f;
    localAim.x += sinf(enemy.aiPhase*2.7f + static_cast<float>(enemy.id)*1.31f)*aimError;
    localAim.y += cosf(enemy.aiPhase*2.2f + static_cast<float>(enemy.id)*0.73f)*aimError*0.75f;
    localAim = SafeNormalize(localAim, {0.0f, 0.0f, -1.0f});

    float pitchCommand = std::clamp(localAim.y*3.0f, -1.0f, 1.0f);
    float yawCommand = std::clamp(localAim.x*2.6f, -1.0f, 1.0f);
    float rollCommand = std::clamp(localAim.x*2.0f, -1.0f, 1.0f);

    // Defensive break: if the player is behind us, roll hard and nose up
    // to force them to overshoot.
    if (localDirection.z > 0.15f)
    {
        rollCommand = localDirection.x >= 0.0f ? 1.0f : -1.0f;
        pitchCommand = 0.65f;
        yawCommand *= 0.3f;
    }

    // Energy management: climb to regain energy when slow, dive to attack
    // when fast and the player is below.
    float altitudeDiff = target->position.y - enemy.position.y;
    if (enemySpeed < 38.0f)
    {
        // Slow: nose down to rebuild energy when there is altitude to spare;
        // only mush along in a shallow climb when the ground is the real threat.
        if (enemy.position.y > 260.0f) pitchCommand = std::min(pitchCommand, -0.12f);
        else pitchCommand = std::max(pitchCommand, 0.25f);
        rollCommand *= 0.5f;
        enemy.controls.throttle = 1.0f;
    }
    else if (enemySpeed > 55.0f && distance > 300.0f && altitudeDiff < -40.0f)
    {
        pitchCommand = std::min(pitchCommand, -0.15f);
    }

    // Avoid flying into the ground.
    if ((enemy.position.y < 120.0f) || (enemy.position.y < 220.0f && enemyBasis.forward.y < -0.25f))
    {
        pitchCommand = 1.0f;
        rollCommand *= 0.3f;
        enemy.controls.throttle = 1.0f;
    }

    enemy.controls.pitch = pitchCommand;
    enemy.controls.yaw = yawCommand;
    enemy.controls.roll = rollCommand;

    // Throttle: full when far, climbing, slow, or low; cruise in close combat.
    if (enemy.position.y < 150.0f || distance > 400.0f || enemySpeed < 45.0f)
        enemy.controls.throttle = 1.0f;
    else
        enemy.controls.throttle = 0.8f;

    // Fishing: use lead aim for accuracy, skill affects burst timing and alignment.
    bool roughlyAligned = localAim.z < -0.82f;
    float gunRangeScale = std::clamp(GetAircraftSpec(enemy.specIndex).speedFactor, 1.0f, 1.8f);
    bool inRange = distance > 60.0f*gunRangeScale && distance < 500.0f*gunRangeScale;
    float burstCycle = fmodf(enemy.aiPhase, 1.7f - skill*0.35f);
    enemy.controls.firing = roughlyAligned && inRange && burstCycle < 0.42f + skill*0.22f;

    // Fire discipline: hold the burst if a friendly aircraft sits inside the
    // line of fire in front of the target. This is what stops wingmen hosing
    // bursts through the player while chasing a bandit.
    if (enemy.controls.firing && enemy.currentTargetList != nullptr)
    {
        Basis fireBasis = GetBasis(enemy);
        for (const Aircraft& friendly : *enemy.currentTargetList)
        {
            if (friendly.faction != enemy.faction || friendly.id == enemy.id) continue;
            if (!friendly.active) continue;
            Vector3 toFriendly = friendly.position - enemy.position;
            float friendlyDistance = Vector3Length(toFriendly);
            if (friendlyDistance > distance) continue;
            Vector3 friendlyDirection = SafeNormalize(toFriendly, fireBasis.forward);
            float alignment = Vector3DotProduct(fireBasis.forward, friendlyDirection);
            if (alignment > 0.995f)
            {
                enemy.controls.firing = false;
                break;
            }
        }
    }

    const ArmamentSpec& armament = GetAircraftSpec(enemy.specIndex).armament;
    bool missileAligned = localAim.z < -0.72f;
    bool missileInRange = distance > 240.0f && distance < armament.missileRange*0.82f;
    enemy.controls.missileLaunch = false;
    enemy.controls.missileLaunchLong = false;
    if (missileAligned)
    {
        bool shortShot = enemy.missilesShort > 0 && missileInRange;
        bool longShot = enemy.missilesLong > 0 && distance > 900.0f && distance < GetLongMissileRange(GetAircraftSpec(enemy.specIndex))*0.7f;
        enemy.controls.missileLaunch = shortShot;
        enemy.controls.missileLaunchLong = longShot && !shortShot;
    }
}



void CrashAircraft(Aircraft& aircraft, EffectSystem& effects, Sound explosionSound)
{
    if (!aircraft.active) return;
    effects.SpawnExplosion({aircraft.position.x, TerrainHeight(aircraft.position.x, aircraft.position.z) + 1.5f, aircraft.position.z}, aircraft.velocity*0.25f, 1.8f);
    SetSoundPitch(explosionSound, RandomFloat(0.82f, 1.05f));
    PlaySound(explosionSound);
    aircraft.active = false;
    aircraft.crashed = true;
}



void HandleGroundCollision(Aircraft& aircraft, EffectSystem& effects, Sound explosionSound)
{
    if (!aircraft.active) return;
    float groundHeight = TerrainHeight(aircraft.position.x, aircraft.position.z);
    float deckHeight = StationDeckHeightAt(aircraft.position.x, aircraft.position.z, aircraft.position.y);
    bool onDeck = deckHeight > groundHeight;
    if (onDeck) groundHeight = deckHeight;
    if (aircraft.grounded)
    {
        // Rolling off the deck edge: the deck stops holding the aircraft up
        // and it drops back into flight rather than floating on thin air.
        bool wasOnDeck = aircraft.position.y > 100.0f;
        if (wasOnDeck && !onDeck)
        {
            aircraft.grounded = false;
            return;
        }
        aircraft.position.y = std::max(aircraft.position.y, groundHeight + 1.15f);
        return;
    }
    if (aircraft.position.y < groundHeight + 1.2f)
    {
        // Landing evaluation: a gentle, wings-level, controlled touchdown is a
        // landing rather than a crash. Anything fast, steep, or broken is not.
        Basis basis = GetBasis(aircraft);
        float sinkRate = -aircraft.velocity.y;
        float speed = Vector3Length(aircraft.velocity);
        float bankAmount = std::fabs(basis.right.y);
        bool wrecked = aircraft.wreck || aircraft.damage.leftWing.detached || aircraft.damage.rightWing.detached;
        bool gentle = sinkRate > -0.5f && sinkRate < 5.5f && speed < 140.0f && bankAmount < 0.4f && basis.forward.y > -0.35f;
        // Belly landings: gear up turns a marginal touchdown into a gamble —
        // a very gentle arrival can still skid to a halt intact, anything
        // else tears the airframe apart.
        if (gentle && !wrecked && !(aircraft.gearDown && aircraft.gearTransition > 0.7f))
        {
            gentle = sinkRate < 2.2f && speed < 75.0f;
        }
        // Terrain decides survival away from the prepared strips: a slope
        // steeper than a hillside pasture tears the gear off even a perfect
        // arrival — the difference between a meadow landing and a mountainside.
        if (gentle)
        {
            float hC = TerrainHeight(aircraft.position.x, aircraft.position.z);
            float hX = TerrainHeight(aircraft.position.x + 4.0f, aircraft.position.z);
            float hZ = TerrainHeight(aircraft.position.x, aircraft.position.z + 4.0f);
            float slope = Vector2Length({(hX - hC)/4.0f, (hZ - hC)/4.0f});
            if (slope > 0.42f && !onDeck) gentle = false;
        }
        if (gentle && !wrecked)
        {
            aircraft.grounded = true;
            aircraft.position.y = groundHeight + 1.15f;
            aircraft.velocity.y = 0.0f;
            aircraft.angularRates = {0.0f, 0.0f, 0.0f};
            // Only the player (and remote humans) ever land intentionally. An AI
            // aircraft descending onto the terrain has been forced down - count it
            // as out of the fight rather than letting it taxi around unkillable.
            if (!aircraft.player && !aircraft.remoteControlled)
            {
                aircraft.wreck = true;
                aircraft.controls.firing = false;
                aircraft.controls.missileLaunch = false;
                aircraft.controls.missileLaunchLong = false;
            }
        }
        else
        {
            // Realistic crashes: impact energy decides the outcome. A steep
            // fast arrival is a fireball; a shallow too-fast or gear-up arrival
            // is a breakup-and-skid — the airframe is a writeoff either way,
            // but the skid leaves a rolling wreck instead of an explosion
            // and the pilot walks away from it.
            float impactEnergy = sinkRate*sinkRate*1.6f + std::max(0.0f, speed - 90.0f)*0.5f;
            bool fireball = sinkRate > 11.0f || speed > 210.0f || basis.forward.y < -0.55f || wrecked || !(aircraft.gearDown && aircraft.gearTransition > 0.7f);
            if (fireball || impactEnergy > 120.0f)
            {
                CrashAircraft(aircraft, effects, explosionSound);
            }
            else
            {
                aircraft.grounded = true;
                aircraft.wreck = true;
                aircraft.position.y = groundHeight + 1.15f;
                aircraft.velocity.y = 0.0f;
                aircraft.angularRates = {0.0f, 0.0f, 0.0f};
                aircraft.controls.firing = false;
                aircraft.controls.missileLaunch = false;
                aircraft.controls.missileLaunchLong = false;
                effects.SpawnExplosion({aircraft.position.x, groundHeight + 1.0f, aircraft.position.z}, aircraft.velocity*0.15f, 0.45f);
                aircraft.damage.fireIntensity = std::max(aircraft.damage.fireIntensity, 0.4f);
            }
        }
    }
}



AircraftPaint GetAircraftPaint(Nation nation)
{
    switch (nation)
    {
        case Nation::Britain:
            return {{69, 96, 61, 255}, {82, 110, 70, 255}, {120, 135, 112, 255}, {200, 45, 45, 255}};
        case Nation::UnitedStates:
            return {{78, 86, 55, 255}, {93, 101, 65, 255}, {140, 145, 133, 255}, {220, 178, 54, 255}};
        case Nation::SovietUnion:
            return {{54, 86, 58, 255}, {67, 103, 68, 255}, {92, 134, 154, 255}, {190, 34, 30, 255}};
        case Nation::Axis:
            return {{72, 76, 81, 255}, {90, 91, 86, 255}, {105, 108, 104, 255}, {210, 165, 45, 255}};
        default:
            return {{80, 80, 80, 255}, {90, 90, 90, 255}, {110, 110, 110, 255}, RED};
    }
}



Image LoadTerrainImage(const char* relativePath)
{
    std::string path = relativePath;
    if (!FileExists(path.c_str()))
    {
        path = std::string("../") + relativePath;
        if (!FileExists(path.c_str())) return {};
    }
    return LoadImage(path.c_str());
}



// ---------------------------------------------------------------------------
// Ground-detail geometry. Texture alone cannot survive the grazing angles a
// tanker actually sees — mip filtering washes even 4K photography into mush
// within metres. What reads as "real ground" at eye level is granularity:
// individual blades, pebbles and clods. So we bake thousands of them as real
// triangles into a handful of randomised 40m chunk variations, then tile
// those chunks around the camera at short range. Geometry does not blur.
// ---------------------------------------------------------------------------
static unsigned ClutterRand(unsigned& state)
{
    state = state*1664525u + 1013904223u;
    return state;
}

static float ClutterFloat(unsigned& state, float lo, float hi)
{
    return lo + (hi - lo)*(static_cast<float>(ClutterRand(state)%10000)/10000.0f);
}

struct ClutterBuilder
{
    std::vector<float> vertices;
    std::vector<float> normals;
    std::vector<float> texcoords;
    std::vector<unsigned char> colors;
    std::vector<unsigned short> indices;

    void quad(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Vector3 n, Color ca, Color cb)
    {
        unsigned short base = static_cast<unsigned short>(vertices.size()/3);
        Vector3 pts[4] = {a, b, c, d};
        Color cols[4] = {ca, ca, cb, cb};
        for (int i = 0; i < 4; ++i)
        {
            vertices.push_back(pts[i].x); vertices.push_back(pts[i].y); vertices.push_back(pts[i].z);
            normals.push_back(n.x); normals.push_back(n.y); normals.push_back(n.z);
            texcoords.push_back(0.0f); texcoords.push_back(0.0f);
            colors.push_back(cols[i].r); colors.push_back(cols[i].g); colors.push_back(cols[i].b); colors.push_back(cols[i].a);
        }
        indices.push_back(base); indices.push_back(base + 1); indices.push_back(base + 2);
        indices.push_back(base); indices.push_back(base + 2); indices.push_back(base + 3);
    }
};

static Model CreateClutterChunk(float halfSize, unsigned seed)
{
    ClutterBuilder b;
    unsigned rng = seed;

    // Grass blades: small leaning quads, olive-green with strong per-blade
    // variation — the variance IS the realism. Dense enough that the eye
    // reads continuous turf, sparse enough to draw in bulk.
    int bladeCount = 7000;
    for (int i = 0; i < bladeCount; ++i)
    {
        float x = ClutterFloat(rng, -halfSize, halfSize);
        float z = ClutterFloat(rng, -halfSize, halfSize);
        float h = ClutterFloat(rng, 0.05f, 0.16f);
        float w = ClutterFloat(rng, 0.018f, 0.042f);
        float lean = ClutterFloat(rng, 0.0f, 0.35f);
        float leanDir = ClutterFloat(rng, 0.0f, 6.28f);
        float rot = ClutterFloat(rng, 0.0f, 3.14159f);
        float ldx = cosf(leanDir)*lean*h, ldz = sinf(leanDir)*lean*h;
        float crx = cosf(rot)*w, crz = sinf(rot)*w;

        // Matched to the graded scan's olive pasture tone — bright enough to
        // read as turf rather than debris, with strong per-blade variance.
        unsigned char gbase = static_cast<unsigned char>(ClutterFloat(rng, 112, 148));
        unsigned char rbase = static_cast<unsigned char>(ClutterFloat(rng, 102, 138));
        bool dry = ClutterRand(rng)%100 < 16;
        Color root = dry ? Color{158, 134, 68, 255} : Color{static_cast<unsigned char>(rbase*0.72f), static_cast<unsigned char>(gbase*0.72f), 38, 255};
        Color tip = dry ? Color{192, 166, 96, 255} : Color{rbase, gbase, 52, 255};

        Vector3 n = {0.0f, 1.0f, 0.0f};
        b.quad({x - crx, 0.0f, z - crz},
               {x + crx, 0.0f, z + crz},
               {x + crx + ldx, h, z + crz + ldz},
               {x - crx + ldx, h, z - crz + ldz},
               n, root, tip);
    }

    // Pebbles and small stones: flattened irregular cubes in greys and browns.
    for (int i = 0; i < 90; ++i)
    {
        float x = ClutterFloat(rng, -halfSize, halfSize);
        float z = ClutterFloat(rng, -halfSize, halfSize);
        float s = ClutterFloat(rng, 0.02f, 0.06f);
        float h = s*ClutterFloat(rng, 0.4f, 0.8f);
        float grey = ClutterFloat(rng, 96, 148);
        bool brown = ClutterRand(rng)%100 < 40;
        Color c = brown ? Color{static_cast<unsigned char>(grey), static_cast<unsigned char>(grey*0.72f), static_cast<unsigned char>(grey*0.48f), 255}
                        : Color{static_cast<unsigned char>(grey), static_cast<unsigned char>(grey*0.98f), static_cast<unsigned char>(grey*0.94f), 255};
        float rot = ClutterFloat(rng, 0.0f, 3.14159f);
        float cx = cosf(rot), sx = sinf(rot);
        auto local = [&](float dx, float dz) { return Vector3{x + dx*cx - dz*sx, 0.0f, z + dx*sx + dz*cx}; };
        Vector3 p1 = local(-s, -s), p2 = local(s, -s), p3 = local(s, s), p4 = local(-s, s);
        Vector3 up = {0.0f, 1.0f, 0.0f};
        Color dark = {static_cast<unsigned char>(c.r*0.7f), static_cast<unsigned char>(c.g*0.7f), static_cast<unsigned char>(c.b*0.7f), 255};
        // top face
        b.quad({p1.x, h, p1.z}, {p2.x, h, p2.z}, {p3.x, h, p3.z}, {p4.x, h, p4.z}, up, c, c);
        // two visible sides for silhouette
        b.quad({p1.x, 0.0f, p1.z}, {p2.x, 0.0f, p2.z}, {p2.x, h, p2.z}, {p1.x, h, p1.z}, {sx, 0.3f, -cx}, dark, c);
        b.quad({p2.x, 0.0f, p2.z}, {p3.x, 0.0f, p3.z}, {p3.x, h, p3.z}, {p2.x, h, p2.z}, {cx, 0.3f, sx}, dark, c);
    }

    // Bare dirt clods — small brown flattened mounds that break the green.
    for (int i = 0; i < 42; ++i)
    {
        float x = ClutterFloat(rng, -halfSize, halfSize);
        float z = ClutterFloat(rng, -halfSize, halfSize);
        float s = ClutterFloat(rng, 0.03f, 0.09f);
        float h = s*0.5f;
        unsigned char rr = static_cast<unsigned char>(ClutterFloat(rng, 68, 96));
        Color c = {rr, static_cast<unsigned char>(rr*0.74f), static_cast<unsigned char>(rr*0.52f), 255};
        Color dark = {static_cast<unsigned char>(rr*0.7f), static_cast<unsigned char>(rr*0.52f), static_cast<unsigned char>(rr*0.36f), 255};
        float rot = ClutterFloat(rng, 0.0f, 3.14159f);
        float cx = cosf(rot), sx = sinf(rot);
        auto local = [&](float dx, float dz) { return Vector3{x + dx*cx - dz*sx, 0.0f, z + dx*sx + dz*cx}; };
        Vector3 p1 = local(-s, -s), p2 = local(s, -s), p3 = local(s, s), p4 = local(-s, s);
        Vector3 up = {0.0f, 1.0f, 0.0f};
        // domed top: inset ring raised to h
        Vector3 t1 = {x + (p1.x - x)*0.4f, h, z + (p1.z - z)*0.4f};
        Vector3 t2 = {x + (p2.x - x)*0.4f, h, z + (p2.z - z)*0.4f};
        Vector3 t3 = {x + (p3.x - x)*0.4f, h, z + (p3.z - z)*0.4f};
        Vector3 t4 = {x + (p4.x - x)*0.4f, h, z + (p4.z - z)*0.4f};
        b.quad(t1, t2, t3, t4, up, c, c);
        b.quad({p1.x, 0.0f, p1.z}, {p2.x, 0.0f, p2.z}, t2, t1, {sx, 0.4f, -cx}, dark, c);
        b.quad({p2.x, 0.0f, p2.z}, {p3.x, 0.0f, p3.z}, t3, t2, {cx, 0.4f, sx}, dark, c);
        b.quad({p3.x, 0.0f, p3.z}, {p4.x, 0.0f, p4.z}, t4, t3, {-sx, 0.4f, cx}, dark, c);
        b.quad({p4.x, 0.0f, p4.z}, {p1.x, 0.0f, p1.z}, t1, t4, {-cx, 0.4f, -sx}, dark, c);
    }

    Mesh mesh = {};
    mesh.vertexCount = static_cast<int>(b.vertices.size()/3);
    mesh.triangleCount = static_cast<int>(b.indices.size()/3);
    mesh.vertices = static_cast<float*>(MemAlloc(b.vertices.size()*sizeof(float)));
    mesh.normals = static_cast<float*>(MemAlloc(b.normals.size()*sizeof(float)));
    mesh.texcoords = static_cast<float*>(MemAlloc(b.texcoords.size()*sizeof(float)));
    mesh.colors = static_cast<unsigned char*>(MemAlloc(b.colors.size()));
    mesh.indices = static_cast<unsigned short*>(MemAlloc(b.indices.size()*sizeof(unsigned short)));
    memcpy(mesh.vertices, b.vertices.data(), b.vertices.size()*sizeof(float));
    memcpy(mesh.normals, b.normals.data(), b.normals.size()*sizeof(float));
    memcpy(mesh.texcoords, b.texcoords.data(), b.texcoords.size()*sizeof(float));
    memcpy(mesh.colors, b.colors.data(), b.colors.size());
    memcpy(mesh.indices, b.indices.data(), b.indices.size()*sizeof(unsigned short));
    UploadMesh(&mesh, false);
    return LoadModelFromMesh(mesh);
}


// A cultivation patch that follows the same analytic heightfield as the
// physical ground. Flat field planes were acceptable before the rolling
// terrain existed; on hills they either floated or vanished into the soil.
// This mesh is authored in patch-local space, but every vertex height is
// sampled at the rotated world position, so crop boundaries drape naturally
// over the pasture exactly the way aerial photographs of 1940s farmland show.
static Model CreateConformingFieldModel(float width, float length, float centerX, float centerZ,
                                        float rotation, Texture2D texture, int seed)
{
    // Same irregular rounded outline as the original field system, but every
    // rim and centre vertex is height-sampled after rotation. That preserves
    // the organic hand-plotted field shapes while letting them drape over the
    // rolling terrain instead of slicing through it.
    constexpr int segments = 18;
    constexpr int vertexCount = segments*3;
    Mesh mesh = {};
    mesh.vertexCount = vertexCount;
    mesh.triangleCount = segments;
    mesh.vertices = static_cast<float*>(MemAlloc(vertexCount*3*sizeof(float)));
    mesh.normals = static_cast<float*>(MemAlloc(vertexCount*3*sizeof(float)));
    mesh.texcoords = static_cast<float*>(MemAlloc(vertexCount*2*sizeof(float)));
    mesh.indices = static_cast<unsigned short*>(MemAlloc(segments*3*sizeof(unsigned short)));

    float radians = rotation*DEG2RAD;
    float cr = cosf(radians);
    float sr = sinf(radians);
    auto radiusAt = [&](float angle)
    {
        float c = cosf(angle);
        float sn = sinf(angle);
        float rectangularScale = std::min(1.0f/std::max(0.08f, std::fabs(c)),
                                          1.0f/std::max(0.08f, std::fabs(sn)));
        float irregularity = 0.90f + 0.07f*sinf(angle*3.0f + static_cast<float>(seed)*0.71f) +
                             0.035f*sinf(angle*7.0f + static_cast<float>(seed)*1.19f);
        return rectangularScale*irregularity;
    };

    int vertex = 0;
    auto writeVertex = [&](float x, float z)
    {
        float wx = centerX + cr*x + sr*z;
        float wz = centerZ - sr*x + cr*z;
        mesh.vertices[vertex*3] = x;
        mesh.vertices[vertex*3 + 1] = TerrainHeight(wx, wz) + 0.035f;
        mesh.vertices[vertex*3 + 2] = z;
        mesh.normals[vertex*3] = 0.0f;
        mesh.normals[vertex*3 + 1] = 1.0f;
        mesh.normals[vertex*3 + 2] = 0.0f;
        mesh.texcoords[vertex*2] = x/width + 0.5f;
        mesh.texcoords[vertex*2 + 1] = z/length + 0.5f;
        mesh.indices[vertex] = static_cast<unsigned short>(vertex);
        ++vertex;
    };

    for (int segment = 0; segment < segments; ++segment)
    {
        float angle0 = static_cast<float>(segment)/segments*2.0f*PI;
        float angle1 = static_cast<float>(segment + 1)/segments*2.0f*PI;
        float radius0 = radiusAt(angle0);
        float radius1 = radiusAt(angle1);
        float x0 = cosf(angle0)*width*0.5f*radius0;
        float z0 = sinf(angle0)*length*0.5f*radius0;
        float x1 = cosf(angle1)*width*0.5f*radius1;
        float z1 = sinf(angle1)*length*0.5f*radius1;

        writeVertex(0.0f, 0.0f);
        writeVertex(x1, z1);
        writeVertex(x0, z0);
    }

    UploadMesh(&mesh, false);
    Model model = LoadModelFromMesh(mesh);
    SetMaterialTexture(&model.materials[0], MATERIAL_MAP_DIFFUSE, texture);
    return model;
}

TerrainVisuals CreateTerrainVisuals()
{
    TerrainVisuals terrain;
    // The genuine article: a CC0 4K photographic grass scan, seamless by
    // construction, loaded directly. The generated mega-texture pipeline
    // (rotation-tiling, luminance flattening) turned out to destroy the very
    // detail it was meant to preserve — real film beats processing.
    terrain.grassTexture = LoadTerrainTexture(AppRelativePath("assets/textures/grass_4k.png").c_str());
    if (terrain.grassTexture.id != 0) SetTextureFilter(terrain.grassTexture, TEXTURE_FILTER_ANISOTROPIC_16X);
    if (terrain.grassTexture.id == 0)
        terrain.grassTexture = LoadTerrainTexture(AppRelativePath("assets/textures/grass_ground_diff_1k.png").c_str());
    terrain.soilTexture = LoadTerrainTexture(AppRelativePath("assets/textures/farm_soil_diff_1k.png").c_str());
    terrain.runwayTexture = LoadTerrainTexture(AppRelativePath("assets/textures/asphalt_02_diff_1k.png").c_str());

    if (terrain.grassTexture.id == 0 || terrain.soilTexture.id == 0 || terrain.runwayTexture.id == 0) return terrain;

    // Grass004 physically covers about 2x2 metres of real turf: tiling every
    // ~5m keeps blades near true scale (slightly enlarged reads fine at
    // combat distance). The shader adds aperiodic large-scale variation so
    // the repeat never reads as a lattice.
    // Rolling hills: a 6x6 lattice of heightfield tiles. 9000 m tiles at 128
    // segments resolve the pasture swells at ~70 m while every tile stays
    // under the 16-bit index ceiling.
    terrain.grassTileCount = 6;
    terrain.grassTileSize = kWorldSize/terrain.grassTileCount;
    for (int tz = 0; tz < terrain.grassTileCount; ++tz)
    {
        for (int tx = 0; tx < terrain.grassTileCount; ++tx)
        {
            float ox = -kWorldSize*0.5f + tx*terrain.grassTileSize;
            float oz = -kWorldSize*0.5f + tz*terrain.grassTileSize;
            terrain.grassTiles.push_back(CreateTerrainHeightfield(ox, oz, terrain.grassTileSize, 128, 4.0f, terrain.grassTexture));
        }
    }

    // Five chunk variations — tiled with per-tile rotations the repetition is
    // invisible amongst noise-like clutter.
    for (int v = 0; v < 5; ++v)
    {
        terrain.clutterChunks.push_back(CreateClutterChunk(terrain.clutterChunkSize*0.5f, 1237u + v*991u));
    }
    terrain.runwayModel = CreateTexturedPlane(31.0f, 1100.0f, 2.0f, 16.0f, terrain.runwayTexture);
    terrain.hedgeModel = LoadModelFromMesh(GenMeshCube(1.0f, 1.0f, 1.0f));

    // Original CC0 low-poly infrastructure generated by tools/generate_buildings.py.
    const char* buildingFiles[BuildingModelCount] = {
        "hangar.glb", "radar_tower.glb", "bunker.glb", "city_block.glb", "factory.glb"
    };
    for (int i = 0; i < BuildingModelCount; ++i)
    {
        std::string relative = std::string("assets/models/buildings/") + buildingFiles[i];
        std::string path = AppRelativePath(relative.c_str());
        if (FileExists(path.c_str())) terrain.buildingModels[i] = LoadModel(path.c_str());
    }

    // Deterministic settlement and target layout across the enlarged 50 km map.
    // Positions are generated once at startup; gameplay collisions for the tank
    // battlefield use matching explicit obstacle boxes in BuildTankVillage().
    unsigned layoutRng = 20400327u;
    auto nextRandom = [&]() {
        layoutRng = layoutRng*1664525u + 1013904223u;
        return static_cast<float>((layoutRng >> 8) & 0xFFFF)/65535.0f;
    };
    auto randomRange = [&](float lo, float hi) { return lo + (hi - lo)*nextRandom(); };
    auto addBuilding = [&](int type, float x, float z, float yaw, float w, float h, float d, Color tint) {
        // Sink foundations 0.4 m into the local slope so sills never float on
        // a hillside edge.
        terrain.buildings.push_back({{x, TerrainHeight(x, z) - 0.4f, z}, yaw, {w, h, d}, type, tint});
    };

    // Central airfield: the same buildings tanks can collide with around the home strip.
    addBuilding(BuildingHangar, 96.0f, 390.0f, 0.0f, 32.0f, 12.0f, 24.0f, {235, 240, 230, 255});
    addBuilding(BuildingHangar, 94.0f, 470.0f, 0.0f, 29.0f, 11.0f, 22.0f, {225, 232, 224, 255});
    addBuilding(BuildingHangar, 98.0f, 550.0f, 0.0f, 34.0f, 12.0f, 25.0f, {220, 228, 218, 255});
    addBuilding(BuildingRadarTower, 128.0f, 432.0f, 15.0f, 12.0f, 26.0f, 12.0f, WHITE);
    addBuilding(BuildingBunker, 58.0f, 350.0f, 0.0f, 16.0f, 6.0f, 13.0f, WHITE);
    addBuilding(BuildingBunker, 64.0f, 590.0f, 0.0f, 15.0f, 5.5f, 12.0f, WHITE);

    // Remote airfield target complexes.
    struct AirfieldSite { float x, z, yaw; };
    constexpr AirfieldSite airfields[] = {
        {-6800.0f, -5200.0f, 28.0f}, {7200.0f, 6400.0f, -42.0f}, {300.0f, 11200.0f, 8.0f},
    };
    for (const AirfieldSite& site : airfields)
    {
        float radians = site.yaw*DEG2RAD;
        float c = cosf(radians), sn = sinf(radians);
        auto local = [&](float lx, float lz) {
            return Vector3{site.x + c*lx + sn*lz, 0.0f, site.z - sn*lx + c*lz};
        };
        for (int hangar = 0; hangar < 3; ++hangar)
        {
            Vector3 pos = local(70.0f + hangar*38.0f, -70.0f + (hangar%2)*34.0f);
            addBuilding(BuildingHangar, pos.x, pos.z, site.yaw + 90.0f, 32.0f, 12.0f, 24.0f, {225, 232, 220, 255});
        }
        Vector3 radarPos = local(132.0f, 20.0f);
        addBuilding(BuildingRadarTower, radarPos.x, radarPos.z, site.yaw, 13.0f, 28.0f, 13.0f, WHITE);
        for (int bunker = 0; bunker < 3; ++bunker)
        {
            Vector3 pos = local(-70.0f + bunker*72.0f, 96.0f + (bunker%2)*24.0f);
            addBuilding(BuildingBunker, pos.x, pos.z, site.yaw + bunker*35.0f, 17.0f, 6.0f, 14.0f, WHITE);
        }
    }

    // Towns: dense low-poly city blocks laid out in rough grids with varied heights.
    struct TownSite { float x, z, yaw; int blocks; };
    constexpr TownSite towns[] = {
        {-4200.0f, -3600.0f, 12.0f, 15}, {4800.0f, -6800.0f, -18.0f, 14},
        {-7600.0f, 5200.0f, 33.0f, 16}, {8100.0f, 3200.0f, -8.0f, 13},
        {-1600.0f, 9400.0f, 21.0f, 14}, {2400.0f, -10800.0f, -30.0f, 15},
        {-14500.0f, -8200.0f, 16.0f, 13}, {13600.0f, 11800.0f, -24.0f, 14},
    };
    for (const TownSite& town : towns)
    {
        float radians = town.yaw*DEG2RAD;
        float c = cosf(radians), sn = sinf(radians);
        for (int i = 0; i < town.blocks; ++i)
        {
            int gx = i%4;
            int gz = i/4;
            float lx = (gx - 1.5f)*58.0f + randomRange(-13.0f, 13.0f);
            float lz = (gz - 1.5f)*62.0f + randomRange(-13.0f, 13.0f);
            float x = town.x + c*lx + sn*lz;
            float z = town.z - sn*lx + c*lz;
            float w = randomRange(19.0f, 34.0f);
            float d = randomRange(18.0f, 32.0f);
            float h = randomRange(12.0f, 34.0f);
            float yaw = town.yaw + (nextRandom() < 0.5f ? 0.0f : 90.0f) + randomRange(-5.0f, 5.0f);
            unsigned char tone = static_cast<unsigned char>(randomRange(218.0f, 255.0f));
            addBuilding(BuildingCityBlock, x, z, yaw, w, h, d, {tone, tone, static_cast<unsigned char>(tone*0.94f), 255});
        }
        addBuilding(BuildingBunker, town.x + 150.0f, town.z - 120.0f, town.yaw, 18.0f, 6.0f, 15.0f, WHITE);
    }

    // Industrial targets: factories, radar stations and defensive bunkers.
    struct IndustrySite { float x, z, yaw; };
    constexpr IndustrySite industry[] = {
        {-9800.0f, -1600.0f, 18.0f}, {9700.0f, -1200.0f, -22.0f},
        {-5200.0f, 10800.0f, 41.0f}, {10400.0f, 8600.0f, -14.0f},
        {-15000.0f, 2400.0f, 28.0f}, {14500.0f, -9600.0f, -36.0f},
    };
    for (const IndustrySite& site : industry)
    {
        for (int factory = 0; factory < 4; ++factory)
        {
            float lx = (factory%2)*86.0f - 43.0f + randomRange(-10.0f, 10.0f);
            float lz = (factory/2)*74.0f - 37.0f + randomRange(-10.0f, 10.0f);
            float radians = site.yaw*DEG2RAD;
            float c = cosf(radians), sn = sinf(radians);
            float x = site.x + c*lx + sn*lz;
            float z = site.z - sn*lx + c*lz;
            addBuilding(BuildingFactory, x, z, site.yaw + randomRange(-7.0f, 7.0f),
                        randomRange(42.0f, 62.0f), randomRange(16.0f, 24.0f), randomRange(34.0f, 52.0f),
                        {235, 228, 214, 255});
        }
        addBuilding(BuildingRadarTower, site.x + 108.0f, site.z + 82.0f, site.yaw, 14.0f, 30.0f, 14.0f, WHITE);
        addBuilding(BuildingBunker, site.x - 112.0f, site.z + 70.0f, site.yaw + 25.0f, 18.0f, 6.5f, 15.0f, WHITE);
        addBuilding(BuildingBunker, site.x + 20.0f, site.z - 116.0f, site.yaw - 20.0f, 16.0f, 6.0f, 14.0f, WHITE);
    }

    // Scattered rural settlement: the organised towns and complexes cluster in
    // a handful of places, but real countryside is never empty — farmsteads,
    // lone barns, isolated mills and the occasional radar mast everywhere. A
    // jittered grid with less-than-half occupancy keeps it organic rather than
    // checkerboard, and exclusion zones keep the runways, lakes and towns
    // from doubling up.
    auto clearOf = [&](float x, float z) {
        // Home strip and the three dispersal fields.
        if (std::fabs(x) < 260.0f && z > -460.0f && z > -460.0f && z < 960.0f) return false;
        for (const AirfieldSite& site : airfields)
        {
            float dx = x - site.x, dz = z - site.z;
            if (dx*dx + dz*dz < 430.0f*430.0f) return false;
        }
        for (const TownSite& town : towns)
        {
            float dx = x - town.x, dz = z - town.z;
            if (dx*dx + dz*dz < 340.0f*340.0f) return false;
        }
        for (const IndustrySite& site : industry)
        {
            float dx = x - site.x, dz = z - site.z;
            if (dx*dx + dz*dz < 320.0f*320.0f) return false;
        }
        for (int li = 0; li < GetLakeCount(); ++li)
        {
            const LakeInfo* lake = GetLake(li);
            if (!lake) continue;
            float dx = x - lake->x, dz = z - lake->z;
            float rim = lake->radius + 90.0f;
            if (dx*dx + dz*dz < rim*rim) return false;
        }
        return true;
    };

    constexpr float scatterCell = 1150.0f;
    for (int cx = -15; cx <= 15; ++cx)
    {
        for (int cz = -15; cz <= 15; ++cz)
        {
            if (nextRandom() < 0.62f) continue;    // most cells stay open fields
            float x = cx*scatterCell + randomRange(-330.0f, 330.0f);
            float z = cz*scatterCell + randomRange(-330.0f, 330.0f);
            if (!clearOf(x, z)) continue;

            float clusterRoll = nextRandom();
            if (clusterRoll < 0.55f)
            {
                // Farmstead: two or three small blocks huddled together — a
                // barn, a house, sometimes a silo-bunker — random orientations.
                int count = 2 + static_cast<int>(nextRandom()*2.0f);
                for (int b = 0; b < count; ++b)
                {
                    float bx = x + randomRange(-42.0f, 42.0f);
                    float bz = z + randomRange(-42.0f, 42.0f);
                    if (!clearOf(bx, bz)) continue;
                    unsigned char tone = static_cast<unsigned char>(randomRange(200.0f, 244.0f));
                    addBuilding(BuildingCityBlock, bx, bz, randomRange(0.0f, 180.0f),
                                randomRange(11.0f, 19.0f), randomRange(6.0f, 10.0f), randomRange(9.0f, 15.0f),
                                {tone, static_cast<unsigned char>(tone*0.92f), static_cast<unsigned char>(tone*0.78f), 255});
                }
            }
            else if (clusterRoll < 0.80f)
            {
                // Lone big barn or storage hangar out in the fields.
                if (!clearOf(x, z)) continue;
                unsigned char tone = static_cast<unsigned char>(randomRange(210.0f, 240.0f));
                addBuilding(BuildingHangar, x, z, randomRange(0.0f, 180.0f),
                            randomRange(20.0f, 30.0f), randomRange(8.0f, 12.0f), randomRange(15.0f, 22.0f),
                            {tone, tone, static_cast<unsigned char>(tone*0.9f), 255});
            }
            else if (clusterRoll < 0.93f)
            {
                // Isolated small works: one factory shed with a bunker office.
                addBuilding(BuildingFactory, x, z, randomRange(0.0f, 180.0f),
                            randomRange(30.0f, 44.0f), randomRange(12.0f, 18.0f), randomRange(24.0f, 36.0f),
                            {228, 220, 206, 255});
                addBuilding(BuildingBunker, x + randomRange(30.0f, 46.0f), z + randomRange(-30.0f, 30.0f),
                            randomRange(0.0f, 180.0f), 13.0f, 5.0f, 11.0f, WHITE);
            }
            else
            {
                // Lone radar or relay mast watching the sky over the hills.
                addBuilding(BuildingRadarTower, x, z, randomRange(0.0f, 180.0f),
                            randomRange(9.0f, 13.0f), randomRange(20.0f, 30.0f), randomRange(9.0f, 13.0f), WHITE);
            }
        }
    }

    terrain.patches.reserve(180);
    terrain.hedgerows.reserve(340);

    Image grassImage = LoadTerrainImage(AppRelativePath("assets/textures/grass_ground_diff_1k.png").c_str());
    Image soilImage = LoadTerrainImage(AppRelativePath("assets/textures/farm_soil_diff_1k.png").c_str());
    if (grassImage.data == nullptr || soilImage.data == nullptr)
    {
        if (grassImage.data != nullptr) UnloadImage(grassImage);
        if (soilImage.data != nullptr) UnloadImage(soilImage);
        return terrain;
    }

    int patchIndex = 0;
    for (int gridX = -8; gridX <= 8; ++gridX)
    {
        for (int gridZ = -8; gridZ <= 8; ++gridZ)
        {
            if (GetRandomValue(0, 100) < 42) continue;

            constexpr float cellSize = 2200.0f;
            float width = cellSize*RandomFloat(0.34f, 0.55f);
            float length = cellSize*RandomFloat(0.30f, 0.52f);
            int style = GetRandomValue(0, 2);

            GroundPatch patch;
            Image sourceImage = style == 0 ? grassImage : soilImage;
            Color tint = style == 0 ? Color{170, 225, 142, 255} :
                         style == 1 ? Color{242, 219, 182, 255} : Color{255, 235, 171, 255};
            patch.texture = CreateFieldTexture(sourceImage, tint, patchIndex*7 + 11);
            if (patch.texture.id == 0) continue;

            // Field textures have soft transparent borders, so their UVs cover the
            // whole patch instead of repeating the fade in a visible grid pattern.
            bool conforming = !terrain.grassTiles.empty();
            patch.position = {
                gridX*cellSize + RandomFloat(-135.0f, 135.0f),
                conforming ? 0.0f : -0.055f,
                gridZ*cellSize + RandomFloat(-135.0f, 135.0f)
            };
            patch.rotation = RandomFloat(-8.0f, 8.0f);
            if (GetRandomValue(0, 100) < 22) patch.rotation += 90.0f;
            patch.model = conforming
                ? CreateConformingFieldModel(width, length, patch.position.x, patch.position.z, patch.rotation, patch.texture, patchIndex*13 + 5)
                : CreateTexturedFieldModel(width, length, patch.texture, patchIndex*13 + 5);
            patch.tint = WHITE;
            if (patch.model.meshCount > 0) terrain.patches.push_back(patch);
            else UnloadTexture(patch.texture);

            // Broken hedgerows make the field boundaries legible from the air and
            // disguise the transition between the textured field and grass.
            if (GetRandomValue(0, 100) < 78)
            {
                float radians = patch.rotation*DEG2RAD;
                float c = cosf(radians);
                float sn = sinf(radians);
                for (float side : {-1.0f, 1.0f})
                {
                    if (GetRandomValue(0, 100) < 28) continue;
                    float localX = side*width*RandomFloat(0.39f, 0.45f);
                    float localZ = RandomFloat(-length*0.12f, length*0.12f);
                    Vector3 offset = {c*localX + sn*localZ, 0.0f, -sn*localX + c*localZ};
                    terrain.hedgerows.push_back({
                        patch.position + offset,
                        patch.rotation + RandomFloat(-3.0f, 3.0f),
                        length*RandomFloat(0.38f, 0.68f)
                    });
                }
            }
            ++patchIndex;
        }
    }

    UnloadImage(grassImage);
    UnloadImage(soilImage);

    // raylib draws models with their own material shader, so BeginShaderMode
    // never reaches DrawModel content — the terrain must carry the world
    // shader in its materials explicitly. Without this the ground renders
    // with the flat default shader: no sun/ambient grading, no fog response,
    // and none of the earthy tone correction the shader applies to upward
    // faces. Primitives (cubes, cylinders) already used the mode shader,
    // which is why buildings and tanks graded differently from the grass.
    if (g_worldShader.id != 0)
    {
        auto assignShader = [](Model& model)
        {
            for (int m = 0; m < model.materialCount; ++m) model.materials[m].shader = g_worldShader;
        };
        assignShader(terrain.grassModel);
        for (Model& tile : terrain.grassTiles) assignShader(tile);
        assignShader(terrain.runwayModel);
        assignShader(terrain.hedgeModel);
        for (Model& chunk : terrain.clutterChunks) assignShader(chunk);
        for (GroundPatch& patch : terrain.patches) assignShader(patch.model);
        for (Model& building : terrain.buildingModels)
        {
            if (building.meshCount > 0) assignShader(building);
        }
    }

    terrain.loaded = true;
    return terrain;
}



Image CreateLogoImage()
{
    Image image = GenImageColor(kLogoWidth, kLogoHeight, BLANK);
    for (int y = 0; y < kLogoHeight; ++y)
    {
        for (int x = 0; x < kLogoWidth; ++x)
        {
            Color color = BLANK;
            switch (kLogoPixelRows[y][x])
            {
                case 'B': color = {18, 62, 190, 255}; break;
                case 'L': color = {125, 185, 255, 255}; break;
                case 'b': color = {10, 30, 90, 255}; break;
                case 'O': color = {255, 120, 12, 255}; break;
                case 'o': color = {255, 84, 0, 255}; break;
                case 'R': color = {215, 42, 18, 255}; break;
                case 'Y': color = {255, 215, 110, 255}; break;
                default: break;
            }
            if (color.a > 0) ImageDrawPixel(&image, x, y, color);
        }
    }
    return image;
}



float RenderMusicSample(long long sampleIndex)
{
    constexpr float barLength = kMusicBeatLength*4.0f;
    constexpr float loopLength = barLength*kMusicBarCount;
    float t = static_cast<float>(sampleIndex)/kMusicSampleRate;
    float loopTime = fmodf(t, loopLength);
    int bar = static_cast<int>(loopTime/barLength);
    float barTime = loopTime - static_cast<float>(bar)*barLength;
    float beat = barTime/kMusicBeatLength;

    float mix = 0.0f;

    // Pad: soft sustained triad swelling with each bar.
    float padAttack = std::clamp(barTime/0.5f, 0.0f, 1.0f);
    float padRelease = std::clamp((barLength - barTime)/0.55f, 0.0f, 1.0f);
    float padEnv = padAttack*padRelease;
    for (int tone = 0; tone < 3; ++tone)
    {
        float freq = MusicMidiToFreq(kMusicChords[bar][tone + 1]);
        float phase = 2.0f*PI*freq*t;
        float osc = sinf(phase)*0.7f + sinf(phase*2.0f)*0.2f;
        mix += osc*padEnv*0.042f;
    }

    // Bass: plucked eighth-note pulse on the chord root.
    float eighthLength = kMusicBeatLength*0.5f;
    float eighthTime = fmodf(barTime, eighthLength);
    float bassFreq = MusicMidiToFreq(kMusicChords[bar][0] + 12);
    float bassEnv = std::min(eighthTime/0.006f, 1.0f)*expf(-eighthTime*7.5f);
    float bassPhase = 2.0f*PI*bassFreq*eighthTime;
    mix += (sinf(bassPhase)*0.75f + sinf(bassPhase*2.0f)*0.25f)*bassEnv*0.24f;

    // Melody: bright trumpet-ish lead with vibrato.
    for (const MusicNote& note : kMusicMelody)
    {
        if (note.bar != bar) continue;
        if (beat < note.beat || beat >= note.beat + note.length) continue;
        float noteTime = (beat - note.beat)*kMusicBeatLength;
        float noteLength = note.length*kMusicBeatLength;
        float attack = std::clamp(noteTime/0.03f, 0.0f, 1.0f);
        float release = std::clamp((noteLength - noteTime)/0.09f, 0.0f, 1.0f);
        float sustain = noteTime < 0.12f ? 0.8f + noteTime*1.6f : 1.0f;
        float vibrato = 1.0f + 0.007f*sinf(2.0f*PI*5.5f*noteTime);
        float freq = MusicMidiToFreq(note.midi)*vibrato;
        float phase = 2.0f*PI*freq*noteTime;
        float osc = sinf(phase)*0.62f + sinf(phase*2.0f)*0.26f + sinf(phase*3.0f)*0.12f;
        mix += osc*attack*release*sustain*0.115f;
    }

    // Percussion: marching bass drum on beats 1/3, snare noise on 2/4.
    float beatTime = fmodf(barTime, kMusicBeatLength);
    int beatIndex = static_cast<int>(beat);
    if ((beatIndex == 0 || beatIndex == 2) && beatTime < 0.16f)
    {
        float kickFreq = 46.0f + 62.0f*expf(-beatTime*34.0f);
        mix += sinf(2.0f*PI*kickFreq*beatTime)*expf(-beatTime*24.0f)*0.42f;
    }
    if ((beatIndex == 1 || beatIndex == 3) && beatTime < 0.12f)
    {
        float noiseEnv = expf(-beatTime*34.0f);
        mix += MusicNoise(static_cast<unsigned long long>(sampleIndex))*noiseEnv*0.14f;
        mix += sinf(2.0f*PI*190.0f*beatTime)*noiseEnv*0.08f;
    }

    // Soft clip so layered parts never harshly distort.
    return tanhf(mix*1.6f)*0.85f;
}



Camera3D MakeCockpitCamera(const Aircraft& player, float shake)
{
    Basis basis = GetBasis(player);
    Camera3D camera = {};
    camera.position = player.position + basis.up*0.72f + basis.forward*0.45f;
    camera.target = camera.position + basis.forward*20.0f;
    camera.up = basis.up;
    camera.fovy = 67.0f;
    camera.projection = CAMERA_PERSPECTIVE;

    if (shake > 0.0f)
    {
        camera.target += basis.right*RandomFloat(-shake, shake) + basis.up*RandomFloat(-shake, shake);
    }

    return camera;
}



Camera3D MakeChaseCamera(const Aircraft& player)
{
    Basis basis = GetBasis(player);
    Camera3D camera = {};
    camera.position = player.position - basis.forward*18.0f + basis.up*6.0f;
    camera.target = player.position + basis.forward*14.0f;
    camera.up = {0.0f, 1.0f, 0.0f};
    camera.fovy = 62.0f;
    camera.projection = CAMERA_PERSPECTIVE;
    return camera;
}



int PickOpponentSpec(int playerSpecIndex, int slot)
{
    const AircraftSpec& playerSpec = GetAircraftSpec(playerSpecIndex);
    // The array index stopped meaning progression depth when the tree became a
    // DAG: starters and customs live outside the nation blocks. Tree rank is
    // the honest era measure — scale it onto the classic 20-row progression.
    int playerRank = kAircraftTreeRank[std::clamp(playerSpecIndex, 0, kAircraftSpecCount - 1)];
    if (playerRank < 0) playerRank = 4;   // premium customs fight mid-war machines
    int playerRow = std::clamp(playerRank*(kAircraftsPerNation - 1)/7, 0, kAircraftsPerNation - 1);
    int opponentRow = std::clamp(playerRow + GetRandomValue(0, 2) - 1, 0, kAircraftsPerNation - 1);

    if (playerSpec.nation == Nation::Axis)
    {
        // Allied opposition samples Britain, the USA, and the USSR in the same era.
        int nationOffset = std::clamp(slot, 0, 2)*kAircraftsPerNation;
        return nationOffset + opponentRow;
    }

    // Allied players face the Axis tree. Late tiers therefore become alternate-history
    // jet combat rather than anachronistic Bf 109s fighting 1980s aircraft.
    return static_cast<int>(Nation::Axis)*kAircraftsPerNation + opponentRow;
}



void ResetScenario(std::vector<Aircraft>& aircraft, int playerSpecIndex, bool groundStart)
{
    aircraft.clear();
    aircraft.reserve(1 + kAllyCount + kEnemyCount);

    // 2040-era projected-wing concepts never touch concrete: the sortie
    // starts in near-space darkness twelve kilometres up, already at speed,
    // and the whole mission is one long falling engagement.
    bool futureEra = GetAircraftSpec(playerSpecIndex).year >= 2030;
    bool spaceStart = futureEra;

    Aircraft player;
    if (spaceStart && groundStart)
    {
        // Parked on the friendly station deck, nose down the strip.
        ResetAircraft(player, {60.0f, kStationDeckY + 1.15f, 3400.0f + 120.0f}, 0.0f, true, 0, 0, playerSpecIndex);
        player.grounded = true;
        player.velocity = {0.0f, 0.0f, 0.0f};
        player.throttle = 0.0f;
        player.controls.throttle = 0.0f;
    }
    else if (spaceStart)
    {
        ResetAircraft(player, {0.0f, kStationDeckY + 9000.0f, 2600.0f}, 0.0f, true, 0, 0, playerSpecIndex);
        const AircraftSpec& dropSpec = GetAircraftSpec(playerSpecIndex);
        float entrySpeed = 210.0f*dropSpec.speedFactor;
        player.velocity = {0.0f, -entrySpeed*0.22f, -entrySpeed*0.94f};
        player.throttle = 0.85f;
        player.controls.throttle = 0.85f;
    }
    else if (groundStart)
    {
        // On the runway numbers, pointing down the strip, engine idling.
        ResetAircraft(player, {0.0f, 1.15f, 750.0f}, 0.0f, true, 0, 0, playerSpecIndex);
        player.grounded = true;
        player.velocity = {0.0f, 0.0f, 0.0f};
        player.throttle = 0.0f;
        player.controls.throttle = 0.0f;
    }
    else
    {
        ResetAircraft(player, {0.0f, 1000.0f, 620.0f}, 0.0f, true, 0, 0, playerSpecIndex);
    }
    aircraft.push_back(player);

    // Allied wingmen: same side of the front, drawn from the player's own nation pool.
    // Free-for-all sorties have no allies at all: every machine out there is hostile.
    int nationBase = static_cast<int>(GetAircraftSpec(playerSpecIndex).nation)*kAircraftsPerNation;
    for (int i = 0; i < (g_ffaMode ? 0 : kAllyCount); ++i)
    {
        Aircraft ally;
        int allyRank = kAircraftTreeRank[std::clamp(playerSpecIndex, 0, kAircraftSpecCount - 1)];
        if (allyRank < 0) allyRank = 4;
        int allyRow = allyRank*(kAircraftsPerNation - 1)/7;
        int allySpec = nationBase + std::clamp(allyRow - 1 + i, 0, kAircraftsPerNation - 1);
        float side = (i == 0) ? -1.0f : 1.0f;
        if (spaceStart)
        {
            ResetAircraft(ally, {side*160.0f, kStationDeckY + 9030.0f + i*40.0f, 2750.0f + i*90.0f}, 0.0f, false, 10 + i, 0, allySpec);
            float entrySpeed = 205.0f*GetAircraftSpec(allySpec).speedFactor;
            ally.velocity = {0.0f, -entrySpeed*0.22f, -entrySpeed*0.94f};
            ally.controls.throttle = 0.85f;
        }
        else if (groundStart)
        {
            // Parked on the ramp beside the player, engines idling.
            ResetAircraft(ally, {side*(38.0f + i*14.0f), 1.15f, 800.0f + i*46.0f}, 0.0f, false, 10 + i, 0, allySpec);
            ally.grounded = true;
            ally.velocity = {0.0f, 0.0f, 0.0f};
            ally.throttle = 0.0f;
            ally.controls.throttle = 0.0f;
        }
        else
        {
            ResetAircraft(ally, {side*120.0f, 1010.0f + i*20.0f, 700.0f + i*60.0f}, 0.0f, false, 10 + i, 0, allySpec);
            ally.controls.throttle = 0.92f;
        }
        ally.shellType = ShellType::HE;
        aircraft.push_back(ally);
    }

    for (int i = 0; i < kEnemyCount; ++i)
    {
        Aircraft enemy;
        int enemySpecIndex = PickOpponentSpec(playerSpecIndex, i);
        bool enemyFuture = GetAircraftSpec(enemySpecIndex).year >= 2030;
        if (spaceStart || enemyFuture)
        {
            // Hostile concepts drop in from altitude over their own complex.
            float x = -6400.0f + static_cast<float>(i)*170.0f;
            float y = kStationDeckY + 6000.0f + static_cast<float>(i)*280.0f;
            float z = -4800.0f - static_cast<float>(i)*120.0f;
            ResetAircraft(enemy, {x, y, z}, PI, false, 20 + i, 1, enemySpecIndex);
            float entrySpeed = 200.0f*GetAircraftSpec(enemySpecIndex).speedFactor;
            enemy.velocity = {0.0f, -entrySpeed*0.20f, entrySpeed*0.92f};
            enemy.controls.throttle = 0.9f;
        }
        else if (groundStart)
        {
            // The enemy force scrambles off the hostile dispersal strip — the
            // same complex the player is briefed to strike, so the opening of
            // every sortie is a genuine parallel scramble.
            float stripYaw = 28.0f*DEG2RAD;
            ResetAircraft(enemy, {-6800.0f + i*42.0f, 1.15f, -5200.0f - i*55.0f}, PI - stripYaw, false, 20 + i, 1, enemySpecIndex);
            enemy.grounded = true;
            enemy.velocity = {0.0f, 0.0f, 0.0f};
            enemy.throttle = 0.0f;
            enemy.controls.throttle = 0.0f;
        }
        else
        {
            // Air starts still marshal above the enemy complex rather than
            // materialising in the middle of nowhere.
            float engagementScale = std::clamp(GetAircraftSpec(playerSpecIndex).speedFactor, 1.0f, 2.25f);
            float x = -6800.0f + static_cast<float>(i)*180.0f;
            float y = 960.0f + static_cast<float>(i)*35.0f;
            float z = -5200.0f + 700.0f*engagementScale - static_cast<float>(i)*130.0f;
            ResetAircraft(enemy, {x, y, z}, PI, false, 20 + i, 1, enemySpecIndex);
            enemy.controls.throttle = 0.95f;
        }
        enemy.shellType = ShellType::AP;
        if (g_ffaMode)
        {
            // Free-for-all: every machine fights for itself, scattered wide
            // across the map so the opening minute is a hunt, not a furball.
            enemy.faction = 20 + i;
            float angle = (static_cast<float>(i)/kEnemyCount)*2.0f*PI + RandomFloat(-0.4f, 0.4f);
            float radius = RandomFloat(6500.0f, 11000.0f);
            float baseAltitude = spaceStart ? kStationDeckY + RandomFloat(3000.0f, 7000.0f) : RandomFloat(900.0f, 2400.0f);
            ResetAircraft(enemy, {cosf(angle)*radius, baseAltitude, sinf(angle)*radius},
                          angle + PI*0.5f, false, 20 + i, enemy.faction, enemySpecIndex);
            enemy.velocity = {0.0f, 0.0f, 0.0f};
            enemy.grounded = false;
            enemy.controls.throttle = 0.9f;
            enemy.shellType = ShellType::AP;
        }
        aircraft.push_back(enemy);
    }

    // In free-for-all the player keeps faction 0 (so the home guns stay
    // friendly) while every bot carries its own faction and hunts whatever
    // is nearest — including each other.
}



// Remote aircraft entries live in the same vector as local ones; they carry a
// network id above zero and are marked so physics/AI leave them alone.
Aircraft* FindNetworkAircraft(std::vector<Aircraft>& aircraft, uint8_t netId)
{
    for (Aircraft& craft : aircraft)
    {
        if (craft.remoteControlled && craft.netId == netId) return &craft;
    }
    return nullptr;
}



void FillStatePacket(LanStatePacket& packet, const Aircraft& aircraft, uint8_t netId)
{
    packet.netId = netId;
    packet.specIndex = aircraft.specIndex;
    packet.faction = aircraft.faction;
    packet.px = aircraft.position.x; packet.py = aircraft.position.y; packet.pz = aircraft.position.z;
    packet.qx = aircraft.orientation.x; packet.qy = aircraft.orientation.y;
    packet.qz = aircraft.orientation.z; packet.qw = aircraft.orientation.w;
    packet.vx = aircraft.velocity.x; packet.vy = aircraft.velocity.y; packet.vz = aircraft.velocity.z;
    packet.throttle = aircraft.throttle;
    packet.fuel = aircraft.fuel;
    for (int part = 0; part < 5; ++part) packet.hull[part] = GetDamagePart(aircraft.damage, part)->integrity;
    packet.detached = 0;
    for (int part = 0; part < 5; ++part)
    {
        if (GetDamagePart(aircraft.damage, part)->detached) packet.detached |= (1 << part);
    }
    packet.wreck = aircraft.wreck ? 1 : 0;
    packet.activeFlag = aircraft.active ? 1 : 0;
    packet.firing = aircraft.controls.firing ? 1 : 0;
    packet.firingCannon = aircraft.controls.firing ? 1 : 0;
    packet.grounded = aircraft.grounded ? 1 : 0;
    packet.propellerAngle = aircraft.propellerAngle;
    packet.shield = aircraft.shield;
}



void ApplyStatePacket(Aircraft& aircraft, const LanStatePacket& packet)
{
    aircraft.specIndex = packet.specIndex;
    aircraft.faction = packet.faction;
    aircraft.netTargetPosition = {packet.px, packet.py, packet.pz};
    aircraft.orientation = {packet.qx, packet.qy, packet.qz, packet.qw};
    aircraft.velocity = {packet.vx, packet.vy, packet.vz};
    aircraft.throttle = packet.throttle;
    aircraft.fuel = packet.fuel;
    for (int part = 0; part < 5; ++part)
    {
        DamagePart* damagePart = GetDamagePart(aircraft.damage, part);
        damagePart->integrity = packet.hull[part];
        damagePart->detached = (packet.detached & (1 << part)) != 0;
    }
    aircraft.wreck = packet.wreck != 0;
    aircraft.active = packet.activeFlag != 0;
    aircraft.controls.firing = packet.firing != 0;
    aircraft.grounded = packet.grounded != 0;
    aircraft.propellerAngle = packet.propellerAngle;
    aircraft.shield = packet.shield;
}



std::string GetSaveFilePath()
{
    // The save lives beside the executable so a packaged client is fully
    // portable and never touches a hardcoded /Users/... location.
    return (std::filesystem::path(GetApplicationDirectory()) / ".war-chaos-save").string();
}



const char* GetNationSubtitle(int nation)
{
    switch (static_cast<Nation>(nation))
    {
        case Nation::Britain: return "Royal Air Force";
        case Nation::UnitedStates: return "US Army Air Forces / USAF";
        case Nation::SovietUnion: return "Soviet Air Forces";
        case Nation::Axis: return "Luftwaffe / alternate history";
    }
    return "";
}



int ResolveEnemyNation(Nation playerNation)
{
    if (g_enemyNationPick >= 0) return g_enemyNationPick;
    // Historical opponents: the western allies and the Soviets both faced the Axis.
    if (playerNation == Nation::Axis) return static_cast<int>(Nation::SovietUnion);
    return static_cast<int>(Nation::Axis);
}



// Pick an enemy spec: same row as the player's machine shifted by the chosen
// strength offset, inside the enemy nation's own tree.
int PickEnemySpec(int playerSpecIndex, Nation playerNation, int noise)
{
    // Tree rank is the honest measure of a machine's progression depth now —
    // array indices stopped meaning anything when the tree became a DAG.
    int playerRank = kTankTreeRank[std::clamp(playerSpecIndex, 0, kTankSpecCount - 1)];
    if (playerRank < 0) playerRank = 4;   // premiums fight mid-war machines
    int enemyNation = ResolveEnemyNation(playerNation);
    int enemyTree[kNationTankTreeSize];
    GetNationTankTreeIndices(static_cast<Nation>(enemyNation), enemyTree);
    // Rank-depth position inside the enemy tree: non-starters run slots 0..18.
    int depth = std::clamp(playerRank*19/7 + g_enemyTierOffset + noise, 0, 18);
    return enemyTree[depth];
}



Rectangle GetStartButtonRect(int screenWidth, int screenHeight)
{
    Rectangle sidebar = GetTechSidebarRect(screenWidth, screenHeight);
    return {sidebar.x + 18.0f, screenHeight - 118.0f, sidebar.width - 36.0f, 46.0f};
}



Rectangle GetResearchButtonRect(int screenWidth, int screenHeight)
{
    Rectangle start = GetStartButtonRect(screenWidth, screenHeight);
    return {start.x, start.y - 52.0f, start.width, 36.0f};
}



Rectangle GetTechBackButtonRect()
{
    return {22.0f, 18.0f, 168.0f, 42.0f};
}



Rectangle GetHqButtonRect(int screenWidth, int screenHeight)
{
    float width = std::min(300.0f, screenWidth*0.24f);
    return {screenWidth*0.5f - width - 14.0f, screenHeight*0.72f, width, 48.0f};
}



Rectangle GetRetryButtonRect(int screenWidth, int screenHeight)
{
    float width = std::min(300.0f, screenWidth*0.24f);
    return {screenWidth*0.5f + 14.0f, screenHeight*0.72f, width, 48.0f};
}



// ---------------------------------------------------------------------------
// Airfield flak batteries. Three guns per strip, ringing the apron. They are
// deliberately moderate: visible tracer bursts with real spread, a slowish
// shell you can out-fly, and an engagement bubble small enough that the
// correct answer is simply not loitering over a hostile field. But they do
// shoot — and a straight-and-level bombing run through the bubble costs you.
// ---------------------------------------------------------------------------

std::vector<AirfieldGun>* gAirfieldGuns = nullptr;

void ResetAirfieldGuns()
{
    if (gAirfieldGuns == nullptr || gAirfields == nullptr) return;
    gAirfieldGuns->clear();
    static constexpr float offsets[3][2] = {{-110.0f, -80.0f}, {130.0f, 40.0f}, {-30.0f, 130.0f}};
    for (int f = 0; f < static_cast<int>(gAirfields->size()); ++f)
    {
        const Airfield& field = (*gAirfields)[f];
        bool station = field.position.y > 100.0f;
        for (const auto& off : offsets)
        {
            AirfieldGun gun;
            gun.position = {field.position.x + off[0], 0.0f, field.position.z + off[1]};
            if (station)
            {
                // Aboard a station the battery clamps to the deck rim: lengthwise
                // spacing along the strip edges, never floating over the abyss.
                float rimX = (off[0] > 0.0f ? 1.0f : -1.0f)*(kStationDeckWidth*0.5f - 5.0f);
                float rimZ = std::clamp(off[1], -kStationDeckLength*0.5f + 16.0f, kStationDeckLength*0.5f - 16.0f);
                gun.position = {field.position.x + rimX, field.position.y, field.position.z + rimZ};
            }
            else
            {
                gun.position.y = TerrainHeight(gun.position.x, gun.position.z);
            }
            gun.airfieldIndex = f;
            gun.faction = field.faction;
            gun.cooldown = RandomFloat(0.0f, 1.6f);
            gAirfieldGuns->push_back(gun);
        }
    }
}

void UpdateAirfieldGuns(float dt, std::vector<Aircraft>& aircraft, std::vector<Bullet>& bullets, EffectSystem& effects)
{
    if (gAirfieldGuns == nullptr || gAirfields == nullptr) return;
    for (AirfieldGun& gun : *gAirfieldGuns)
    {
        if (!gun.active) continue;
        const Airfield& field = (*gAirfields)[gun.airfieldIndex];
        if (field.destroyed) { gun.firing = false; continue; }

        // Acquire the nearest hostile aircraft inside the engagement bubble.
        float bestDist = 2200.0f;
        const Aircraft* target = nullptr;
        for (const Aircraft& candidate : aircraft)
        {
            if (!candidate.active || candidate.wreck) continue;
            if (candidate.faction == gun.faction) continue;
            if (candidate.grounded) continue;      // parked aircraft are not a flak problem
            float dist = Vector3Distance(candidate.position, gun.position);
            if (dist < bestDist) { bestDist = dist; target = &candidate; }
        }

        gun.cooldown -= dt;
        if (target == nullptr)
        {
            gun.firing = false;
            gun.burstLeft = 0.0f;
            continue;
        }

        // Lead the target by shell time-of-flight; flak shells fly at 320 m/s.
        constexpr float shellSpeed = 320.0f;
        float tof = bestDist/shellSpeed;
        gun.aimPoint = target->position + target->velocity*tof*0.82f;

        if (gun.cooldown <= 0.0f && gun.burstLeft <= 0.0f)
        {
            gun.burstLeft = 5.0f;     // five-round burst, then a long breath
            gun.burstTimer = 0.0f;
            gun.cooldown = 2.6f;
        }

        if (gun.burstLeft > 0.0f)
        {
            gun.firing = true;
            gun.burstTimer -= dt;
            if (gun.burstTimer <= 0.0f)
            {
                gun.burstTimer = 0.14f;
                gun.burstLeft -= 1.0f;
                Vector3 muzzle = gun.position + Vector3{0.0f, 2.4f, 0.0f};
                Vector3 dir = SafeNormalize(gun.aimPoint - muzzle, {0.0f, 1.0f, 0.0f});
                // Honest spread: roughly a 40-60 m circle at the edges of the
                // bubble — enough to threaten a straight run, not a jinking one.
                dir.x += RandomFloat(-0.028f, 0.028f);
                dir.y += RandomFloat(-0.020f, 0.020f);
                dir.z += RandomFloat(-0.028f, 0.028f);
                dir = Vector3Normalize(dir);

                Bullet shell;
                shell.position = muzzle;
                shell.previous = muzzle;
                shell.velocity = dir*shellSpeed;
                shell.life = 3.2f;
                shell.ownerId = -1000 - gun.airfieldIndex;   // flak owns no pilot
                shell.faction = gun.faction;
                shell.damage = 7.0f;          // moderate — a burst that connects hurts, one shell does not end you
                shell.tracer = true;
                shell.explosive = true;
                shell.explosionRadius = 4.0f;
                shell.isHeavy = true;
                bullets.push_back(shell);
                effects.SpawnFire(muzzle, dir*6.0f, 0.55f, 0.12f);
            }
        }
        else
        {
            gun.firing = false;
        }
    }
}
