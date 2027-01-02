#include "../shared/gamedata.h"


// ---------------------------------------------------------------------------
// Post-processing pipeline. The 3D scene renders into an offscreen target at
// full framebuffer resolution (native retina pixels when the OS scales the
// window), a bright-pass extracts emissive highlights into a half-res chain
// that ping-pong blurs, a composite pass adds bloom, compresses highlights,
// grades colour and grain, and a final FXAA pass anti-aliases the result.
// HUD and menus draw on top afterwards, crisp and unaffected.
// ---------------------------------------------------------------------------

struct PostPipelineState
{
    RenderTexture2D scene = {};
    RenderTexture2D bloomA = {};
    RenderTexture2D bloomB = {};
    RenderTexture2D comp = {};
    Shader bright = {};
    Shader blur = {};
    Shader composite = {};
    Shader fxaa = {};
    int locBlurDirection = -1;
    int locBloomStrength = -1;
    int locCompTime = -1;
    int locCompResolution = -1;
    int locCompGrade = -1;
    int locCompTexture1 = -1;
    int locFxaaTexel = -1;
    int width = 0;
    int height = 0;
    bool ready = false;
};

static PostPipelineState g_post;

static void UnloadPostTargets()
{
    if (g_post.scene.id > 0) UnloadRenderTexture(g_post.scene);
    if (g_post.bloomA.id > 0) UnloadRenderTexture(g_post.bloomA);
    if (g_post.bloomB.id > 0) UnloadRenderTexture(g_post.bloomB);
    if (g_post.comp.id > 0) UnloadRenderTexture(g_post.comp);
    g_post.scene.id = g_post.bloomA.id = g_post.bloomB.id = g_post.comp.id = 0;
}

static void EnsurePostTargets(int width, int height)
{
    if (width == g_post.width && height == g_post.height && g_post.scene.id > 0) return;
    UnloadPostTargets();
    g_post.width = width;
    g_post.height = height;
    g_post.scene = LoadRenderTexture(width, height);
    g_post.comp = LoadRenderTexture(width, height);
    int bw = std::max(1, width/2), bh = std::max(1, height/2);
    g_post.bloomA = LoadRenderTexture(bw, bh);
    g_post.bloomB = LoadRenderTexture(bw, bh);
    SetTextureFilter(g_post.scene.texture, TEXTURE_FILTER_BILINEAR);
    SetTextureFilter(g_post.comp.texture, TEXTURE_FILTER_BILINEAR);
    SetTextureFilter(g_post.bloomA.texture, TEXTURE_FILTER_BILINEAR);
    SetTextureFilter(g_post.bloomB.texture, TEXTURE_FILTER_BILINEAR);
}

void InitPostPipeline()
{
    if (g_post.ready) return;
    g_post.bright = LoadShader(nullptr, AppRelativePath("assets/shaders/post_bright.fs").c_str());
    g_post.blur = LoadShader(nullptr, AppRelativePath("assets/shaders/post_blur.fs").c_str());
    g_post.composite = LoadShader(nullptr, AppRelativePath("assets/shaders/post_composite.fs").c_str());
    g_post.fxaa = LoadShader(nullptr, AppRelativePath("assets/shaders/post_fxaa.fs").c_str());
    g_post.locBlurDirection = GetShaderLocation(g_post.blur, "direction");
    g_post.locBloomStrength = GetShaderLocation(g_post.composite, "bloomStrength");
    g_post.locCompTime = GetShaderLocation(g_post.composite, "time");
    g_post.locCompResolution = GetShaderLocation(g_post.composite, "resolution");
    g_post.locCompGrade = GetShaderLocation(g_post.composite, "grade");
    g_post.locCompTexture1 = GetShaderLocation(g_post.composite, "texture1");
    g_post.locFxaaTexel = GetShaderLocation(g_post.fxaa, "texelSize");
    g_post.ready = g_post.bright.id > 0 && g_post.blur.id > 0 && g_post.composite.id > 0 && g_post.fxaa.id > 0;
    if (!g_post.ready) TraceLog(LOG_WARNING, "POSTFX: a shader failed to compile — post-processing disabled");
}

bool PostPipelineReady()
{
    return g_post.ready;
}

// Begins the offscreen scene pass. Everything 3D goes between this and
// PostSceneEnd. The targets are supersampled 2x past the logical window
// size: geometry renders at double resolution and the composite downsamples
// back to the screen, which is true SSAA on every platform — crisp edges,
// no shimmer on thin detail, finer bloom — for the cost of a fragment load
// this simple scene easily affords.
constexpr float kPostSupersample = 2.0f;

void PostSceneBegin()
{
    EnsurePostTargets(std::max(2, static_cast<int>(GetRenderWidth()*kPostSupersample)),
                      std::max(2, static_cast<int>(GetRenderHeight()*kPostSupersample)));
    BeginTextureMode(g_post.scene);
}

// Closes the scene pass and runs the bloom chain into the composite target.
// No screen drawing happens here — present with PostPresentScreen inside the
// normal BeginDrawing block.
void PostSceneEnd()
{
    EndTextureMode();

    // Bright-pass + downsample into bloomA.
    BeginTextureMode(g_post.bloomA);
    ClearBackground({0, 0, 0, 255});
    BeginShaderMode(g_post.bright);
    DrawTexturePro(g_post.scene.texture,
                   {0.0f, 0.0f, static_cast<float>(g_post.width), static_cast<float>(-g_post.height)},
                   {0.0f, 0.0f, static_cast<float>(g_post.bloomA.texture.width), static_cast<float>(g_post.bloomA.texture.height)},
                   {0.0f, 0.0f}, 0.0f, WHITE);
    EndShaderMode();
    EndTextureMode();

    // Separable blur ping-pong: horizontal A→B then vertical B→A is one
    // iteration, so the freshest result always lands back in bloomA. Two
    // iterations read as one fat atmospheric halo.
    float texelX = 1.0f/static_cast<float>(g_post.bloomA.texture.width);
    float texelY = 1.0f/static_cast<float>(g_post.bloomA.texture.height);
    auto blurPass = [&](RenderTexture2D& src, RenderTexture2D& dst, bool horizontal) {
        BeginTextureMode(dst);
        ClearBackground({0, 0, 0, 255});
        BeginShaderMode(g_post.blur);
        float direction[2] = {horizontal ? texelX : 0.0f, horizontal ? 0.0f : texelY};
        SetShaderValue(g_post.blur, g_post.locBlurDirection, direction, SHADER_UNIFORM_VEC2);
        DrawTexturePro(src.texture,
                       {0.0f, 0.0f, static_cast<float>(src.texture.width), static_cast<float>(-src.texture.height)},
                       {0.0f, 0.0f, static_cast<float>(dst.texture.width), static_cast<float>(dst.texture.height)},
                       {0.0f, 0.0f}, 0.0f, WHITE);
        EndShaderMode();
        EndTextureMode();
    };
    for (int pass = 0; pass < 2; ++pass)
    {
        blurPass(g_post.bloomA, g_post.bloomB, true);
        blurPass(g_post.bloomB, g_post.bloomA, false);
    }
    RenderTexture2D& bloomFinal = g_post.bloomA;

    // Composite scene + bloom into comp with grading.
    BeginTextureMode(g_post.comp);
    ClearBackground({0, 0, 0, 255});
    BeginShaderMode(g_post.composite);
    float strength = 0.65f;
    float t = static_cast<float>(GetTime());
    float resolution[2] = {static_cast<float>(g_post.width), static_cast<float>(g_post.height)};
    float grade = 1.0f;
    SetShaderValue(g_post.composite, g_post.locBloomStrength, &strength, SHADER_UNIFORM_FLOAT);
    SetShaderValue(g_post.composite, g_post.locCompTime, &t, SHADER_UNIFORM_FLOAT);
    SetShaderValue(g_post.composite, g_post.locCompResolution, resolution, SHADER_UNIFORM_VEC2);
    SetShaderValue(g_post.composite, g_post.locCompGrade, &grade, SHADER_UNIFORM_FLOAT);
    SetShaderValueTexture(g_post.composite, g_post.locCompTexture1, bloomFinal.texture);
    DrawTexturePro(g_post.scene.texture,
                   {0.0f, 0.0f, static_cast<float>(g_post.width), static_cast<float>(-g_post.height)},
                   {0.0f, 0.0f, static_cast<float>(g_post.width), static_cast<float>(g_post.height)},
                   {0.0f, 0.0f}, 0.0f, WHITE);
    EndShaderMode();
    EndTextureMode();
}

// Fullscreen present of the composite through FXAA. Must be called inside
// the frame's BeginDrawing block, before any HUD.
void PostPresentScreen(int screenWidth, int screenHeight)
{
    BeginShaderMode(g_post.fxaa);
    float texel[2] = {1.0f/static_cast<float>(g_post.width), 1.0f/static_cast<float>(g_post.height)};
    SetShaderValue(g_post.fxaa, g_post.locFxaaTexel, texel, SHADER_UNIFORM_VEC2);
    DrawTexturePro(g_post.comp.texture,
                   {0.0f, 0.0f, static_cast<float>(g_post.width), static_cast<float>(-g_post.height)},
                   {0.0f, 0.0f, static_cast<float>(screenWidth), static_cast<float>(screenHeight)},
                   {0.0f, 0.0f}, 0.0f, WHITE);
    EndShaderMode();
}

// ---------------------------------------------------------------------------
// Dynamic point lights. Every frame the live game state is scanned for light
// sources — explosion fireballs, burning airfields, gun muzzle flashes — and
// the brightest few are uploaded to the world shader's uniform arrays. One
// scan, one upload, everything in the scene lights up consistently.
// ---------------------------------------------------------------------------
namespace
{
constexpr int kMaxSceneLights = 10;

struct SceneLight
{
    Vector3 pos;
    float r, g, b;
    float radius;
    float score;
};

SceneLight gSceneLights[kMaxSceneLights];
int gSceneLightCount = 0;

void OfferSceneLight(Vector3 pos, float r, float g, float b, float radius, float score, float mergeDist)
{
    // Merge with a brighter nearby light — an explosion is twenty fire
    // particles in one spot, not twenty lights.
    for (int i = 0; i < gSceneLightCount; ++i)
    {
        float dx = gSceneLights[i].pos.x - pos.x;
        float dy = gSceneLights[i].pos.y - pos.y;
        float dz = gSceneLights[i].pos.z - pos.z;
        if (dx*dx + dy*dy + dz*dz < mergeDist*mergeDist)
        {
            if (score > gSceneLights[i].score)
            {
                gSceneLights[i].pos = pos;
                gSceneLights[i].r = r; gSceneLights[i].g = g; gSceneLights[i].b = b;
                gSceneLights[i].radius = radius;
                gSceneLights[i].score = score;
            }
            return;
        }
    }
    if (gSceneLightCount < kMaxSceneLights)
    {
        gSceneLights[gSceneLightCount++] = {pos, r, g, b, radius, score};
        return;
    }
    // Replace the dimmest if this one is brighter.
    int dimmest = 0;
    for (int i = 1; i < kMaxSceneLights; ++i)
        if (gSceneLights[i].score < gSceneLights[dimmest].score) dimmest = i;
    if (score > gSceneLights[dimmest].score)
        gSceneLights[dimmest] = {pos, r, g, b, radius, score};
}

float LightFlicker(float time, float seed)
{
    return 0.78f + 0.22f*sinf(time*11.0f + seed*17.0f)*sinf(time*4.7f + seed*9.0f);
}
} // namespace

void CollectSceneLights(const EffectSystem& effects, const std::vector<Aircraft>& aircraft,
                        const std::vector<Tank>* tanks, float time)
{
    gSceneLightCount = 0;

    // Explosion fireballs: bright additive fire particles, clustered.
    for (const Particle& particle : effects.particles)
    {
        if (!particle.additive) continue;
        if (particle.size < 1.4f) continue;   // sparks and tracers are too small to matter
        float lifeFrac = std::clamp(particle.life/particle.maxLife, 0.0f, 1.0f);
        float heat = lifeFrac < 0.45f ? 0.5f : 1.0f;   // cooling embers dim
        float score = particle.size*lifeFrac*heat;
        float radius = particle.size*14.0f;
        OfferSceneLight(particle.position, 1.0f*heat, 0.48f*heat, 0.16f*heat, radius, score, 22.0f);
    }

    // Fresh shockwaves: the white-hot first instant of a big blast, before
    // the fireball particles take over.
    for (const EffectSystem::Shockwave& wave : effects.shockwaves)
    {
        float age = 1.0f - wave.life/wave.maxLife;
        if (age > 0.4f) continue;
        float flash = 1.0f - age/0.4f;
        OfferSceneLight(wave.position, 1.0f, 0.72f, 0.42f, wave.maxRadius*2.2f, 6.0f*flash, 22.0f);
    }

    // Gun muzzle flashes: flickering hot white-orange at the nose of any
    // aircraft currently shooting.
    for (const Aircraft& craft : aircraft)
    {
        if (!craft.active || craft.wreck) continue;
        if (!craft.controls.firing) continue;
        Vector3 fwd = Vector3Normalize(craft.velocity);
        if (Vector3Length(craft.velocity) < 1.0f) fwd = {0.0f, 0.0f, -1.0f};
        Vector3 muzzle = Vector3Add(craft.position, Vector3Scale(fwd, 6.5f));
        float flicker = LightFlicker(time*2.3f, static_cast<float>(craft.id));
        OfferSceneLight(muzzle, 1.0f*flicker, 0.75f*flicker, 0.38f*flicker, 26.0f, 2.2f*flicker, 8.0f);
    }

    // Burning tanks: engine and ammunition fires light the battlefield.
    if (tanks)
    {
        for (const Tank& tank : *tanks)
        {
            if (!tank.active || tank.burning < 0.05f) continue;
            float flicker = LightFlicker(time, static_cast<float>(tank.netId) + tank.position.x*0.02f);
            float heat = std::clamp(tank.burning, 0.0f, 1.0f)*flicker;
            OfferSceneLight({tank.position.x, tank.position.y + 2.2f, tank.position.z},
                            1.0f*heat, 0.45f*heat, 0.13f*heat, 34.0f, 3.4f*heat, 10.0f);
        }
    }

    // Burning airfields: fire intensity scales with damage suffered.
    if (gAirfields)
    {
        for (const Airfield& field : *gAirfields)
        {
            float damageFrac = 1.0f - field.hp/field.maxHp;
            if (damageFrac < 0.25f) continue;
            float flicker = LightFlicker(time, field.position.x*0.01f);
            float heat = (field.destroyed ? 1.0f : damageFrac)*flicker;
            OfferSceneLight({field.position.x, field.position.y + 3.0f, field.position.z},
                            1.0f*heat, 0.42f*heat, 0.12f*heat, 60.0f + 50.0f*damageFrac, 4.0f*heat, 30.0f);
        }
    }
}

void ApplySceneLights(Shader shader)
{
    int locCount = GetShaderLocation(shader, "dynLightCount");
    SetShaderValue(shader, locCount, &gSceneLightCount, SHADER_UNIFORM_INT);
    for (int i = 0; i < gSceneLightCount; ++i)
    {
        char name[40];
        snprintf(name, sizeof(name), "dynLightPos[%d]", i);
        SetShaderValue(shader, GetShaderLocation(shader, name), &gSceneLights[i].pos, SHADER_UNIFORM_VEC3);
        snprintf(name, sizeof(name), "dynLightColor[%d]", i);
        float packed[4] = {gSceneLights[i].r, gSceneLights[i].g, gSceneLights[i].b, gSceneLights[i].radius};
        SetShaderValue(shader, GetShaderLocation(shader, name), packed, SHADER_UNIFORM_VEC4);
    }
}



void DrawDoubleTriangle3D(Vector3 a, Vector3 b, Vector3 c, Color color)
{
    DrawTriangle3D(a, b, c, color);
    DrawTriangle3D(c, b, a, color);
}



void DrawQuad3D(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color color)
{
    DrawDoubleTriangle3D(a, b, c, color);
    DrawDoubleTriangle3D(a, c, d, color);
}



void DrawWingPanel(float side, float innerX, float outerX,
                   float innerLeadingZ, float innerTrailingZ,
                   float outerLeadingZ, float outerTrailingZ,
                   float thickness, Color color, float dihedral)
{
    float halfThickness = thickness*0.5f;
    // Dihedral: lift the wing panel toward the tip for a recognizable silhouette.
    float midX = (innerX + outerX)*0.5f;
    float yOffset = tanf(dihedral)*std::fabs(midX);

    Vector3 innerLeadingTop = {side*innerX, halfThickness + yOffset, innerLeadingZ};
    Vector3 outerLeadingTop = {side*outerX, halfThickness + yOffset, outerLeadingZ};
    Vector3 outerTrailingTop = {side*outerX, halfThickness + yOffset, outerTrailingZ};
    Vector3 innerTrailingTop = {side*innerX, halfThickness + yOffset, innerTrailingZ};
    Vector3 innerLeadingBottom = {side*innerX, -halfThickness + yOffset, innerLeadingZ};
    Vector3 outerLeadingBottom = {side*outerX, -halfThickness + yOffset, outerLeadingZ};
    Vector3 outerTrailingBottom = {side*outerX, -halfThickness + yOffset, outerTrailingZ};
    Vector3 innerTrailingBottom = {side*innerX, -halfThickness + yOffset, innerTrailingZ};

    DrawQuad3D(innerLeadingTop, outerLeadingTop, outerTrailingTop, innerTrailingTop, color);
    DrawQuad3D(innerLeadingBottom, innerTrailingBottom, outerTrailingBottom, outerLeadingBottom, color);
    DrawQuad3D(innerLeadingTop, innerLeadingBottom, outerLeadingBottom, outerLeadingTop, color);
    DrawQuad3D(outerLeadingTop, outerLeadingBottom, outerTrailingBottom, outerTrailingTop, color);
    DrawQuad3D(outerTrailingTop, outerTrailingBottom, innerTrailingBottom, innerTrailingTop, color);
}



void DrawMainWingHalf(float side, WingPlanform planform, Color color, float dihedral, float integrity, bool forwardSwept)
{
    // Progressive battle damage: the wing blackens, holes open in the skin and
    // the outermost panels tear away well before the whole wing comes off.
    bool tipTorn = integrity < 40.0f;
    bool midTorn = integrity < 18.0f;
    if (integrity < 65.0f)
    {
        float burn = std::clamp((65.0f - integrity)/65.0f + 0.25f, 0.0f, 0.75f);
        color = {
            static_cast<unsigned char>(color.r*(1.0f - burn) + 24.0f*burn),
            static_cast<unsigned char>(color.g*(1.0f - burn) + 22.0f*burn),
            static_cast<unsigned char>(color.b*(1.0f - burn) + 20.0f*burn),
            color.a};
    }

    if (planform == WingPlanform::Swept)
    {
        // Leading edge sweeps backward toward the tip; the trailing edge is straighter.
        DrawWingPanel(side, 0.38f, 1.85f, -1.3f, 0.95f, -0.48f, 0.66f, 0.15f, color, dihedral*0.45f);
        if (!midTorn) DrawWingPanel(side, 1.85f, 4.05f, -0.48f, 0.66f, 0.32f, 0.42f, 0.11f, color, dihedral*0.45f);
    }
    else if (planform == WingPlanform::Delta)
    {
        if (forwardSwept)
        {
            // 2040s concept wing: a blended root whose leading edge reaches
            // forward toward the tip — recognisably forward-swept rather than
            // another ordinary delta.
            DrawWingPanel(side, 0.30f, 1.65f, -0.72f, 1.48f, -1.18f, 1.02f, 0.13f, color, dihedral*0.22f);
            if (!midTorn) DrawWingPanel(side, 1.65f, 4.15f, -1.18f, 1.02f, -1.88f, 0.34f, 0.085f, color, dihedral*0.22f);
        }
        else
        {
            // Broad delta chord at the root tapering to a sharp tip.
            DrawWingPanel(side, 0.34f, 1.8f, -1.55f, 1.35f, -0.38f, 1.05f, 0.14f, color, dihedral*0.3f);
            if (!midTorn) DrawWingPanel(side, 1.8f, 4.35f, -0.38f, 1.05f, 0.82f, 0.9f, 0.09f, color, dihedral*0.3f);
        }
    }
    else if (planform == WingPlanform::Elliptical)
    {
        DrawWingPanel(side, 0.38f, 1.2f, -1.1f, 0.95f, -1.08f, 0.93f, 0.13f, color, dihedral);
        if (!midTorn) DrawWingPanel(side, 1.2f, 2.4f, -1.08f, 0.93f, -0.93f, 0.8f, 0.12f, color, dihedral);
        if (!tipTorn) DrawWingPanel(side, 2.4f, 3.6f, -0.93f, 0.8f, -0.55f, 0.5f, 0.1f, color, dihedral);
        if (!tipTorn) DrawWingPanel(side, 3.6f, 4.55f, -0.55f, 0.5f, -0.05f, 0.18f, 0.08f, color, dihedral);
    }
    else if (planform == WingPlanform::Broad)
    {
        // Broad, thick chord like a heavy radial-engine fighter.
        DrawWingPanel(side, 0.42f, 2.1f, -1.18f, 1.05f, -0.88f, 0.88f, 0.17f, color, dihedral);
        if (!midTorn) DrawWingPanel(side, 2.1f, 4.25f, -0.88f, 0.88f, -0.34f, 0.54f, 0.13f, color, dihedral);
    }
    else if (planform == WingPlanform::Short)
    {
        // Short, stubby low-span wing for interwar/light fighters.
        DrawWingPanel(side, 0.38f, 1.9f, -1.15f, 1.0f, -0.86f, 0.84f, 0.15f, color, dihedral*0.6f);
        if (!midTorn) DrawWingPanel(side, 1.9f, 3.55f, -0.86f, 0.84f, -0.35f, 0.5f, 0.12f, color, dihedral*0.6f);
    }
    else
    {
        DrawWingPanel(side, 0.38f, 2.15f, -1.02f, 0.86f, -0.76f, 0.72f, 0.14f, color, dihedral);
        if (!midTorn) DrawWingPanel(side, 2.15f, 4.42f, -0.76f, 0.72f, -0.26f, 0.44f, 0.11f, color, dihedral);
    }

    if (integrity < 65.0f)
    {
        // Ragged hole cavities in the wing skin: sunken black volumes sitting
        // in the wing surface, more and bigger as integrity drops.
        Color holeColor = {12, 11, 10, 255};
        Color holeRim = {45, 38, 30, 255};
        int holes = integrity < 25.0f ? 3 : 2;
        for (int h = 0; h < holes; ++h)
        {
            float hx = side*(1.15f + h*0.62f);
            float hz = -0.55f + h*0.42f;
            float hy = 0.02f + hx*side*dihedral*0.05f;
            float holeSize = 0.34f + (65.0f - integrity)/65.0f*0.35f - h*0.06f;
            DrawCubeV({hx, hy - 0.02f, hz}, {holeSize, 0.09f, holeSize*0.8f}, holeRim);
            DrawCubeV({hx, hy + 0.01f, hz}, {holeSize*0.72f, 0.1f, holeSize*0.58f}, holeColor);
        }
    }
}



void DrawTailplaneHalf(float side, WingPlanform planform, Color color, float dihedral)
{
    if (planform == WingPlanform::Swept || planform == WingPlanform::Delta)
    {
        DrawWingPanel(side, 0.12f, 1.65f, 3.05f, 4.05f, 3.55f, 3.95f, 0.08f, color, dihedral*0.4f);
    }
    else if (planform == WingPlanform::Elliptical)
    {
        DrawWingPanel(side, 0.12f, 0.95f, 3.15f, 4.05f, 3.28f, 4.0f, 0.09f, color, dihedral);
        DrawWingPanel(side, 0.95f, 1.65f, 3.28f, 4.0f, 3.48f, 3.92f, 0.07f, color, dihedral);
    }
    else
    {
        DrawWingPanel(side, 0.12f, 1.68f, 3.18f, 4.05f, 3.42f, 3.95f, 0.08f, color, dihedral);
    }
}



void DrawVerticalTail(bool elliptical, Color color)
{
    float halfThickness = 0.055f;
    float topY = elliptical ? 1.48f : 1.58f;
    float topZ = elliptical ? 3.7f : 3.55f;

    for (float side : {-1.0f, 1.0f})
    {
        float x = side*halfThickness;
        DrawDoubleTriangle3D(
            {x, 0.15f, 3.15f},
            {x, topY, topZ},
            {x, 0.15f, 4.24f},
            color
        );
    }

    DrawDoubleTriangle3D(
        {-halfThickness, topY, topZ},
        {halfThickness, topY, topZ},
        {halfThickness, 0.15f, 4.24f},
        color
    );
}



void DrawNationWingMarking(Nation nation, float side)
{
    if (nation == Nation::Britain)
    {
        DrawCylinder({side*2.9f, 0.07f, 0.05f}, 0.40f, 0.40f, 0.022f, 14, {35, 55, 105, 255});
        DrawCylinder({side*2.9f, 0.085f, 0.05f}, 0.27f, 0.27f, 0.022f, 14, {220, 220, 210, 255});
        DrawCylinder({side*2.9f, 0.10f, 0.05f}, 0.13f, 0.13f, 0.022f, 14, {135, 35, 32, 255});
    }
    else if (nation == Nation::UnitedStates)
    {
        DrawCylinder({side*2.9f, 0.07f, 0.05f}, 0.39f, 0.39f, 0.022f, 14, {35, 55, 105, 255});
        DrawCylinder({side*2.9f, 0.09f, 0.05f}, 0.18f, 0.18f, 0.022f, 10, {235, 235, 225, 255});
    }
    else if (nation == Nation::SovietUnion)
    {
        DrawCylinder({side*2.9f, 0.07f, 0.05f}, 0.38f, 0.38f, 0.022f, 14, {165, 28, 25, 255});
        DrawCylinder({side*2.9f, 0.09f, 0.05f}, 0.15f, 0.15f, 0.022f, 10, {220, 65, 45, 255});
    }
    else
    {
        // Balkenkreuz: black cross with the white flank outline it always
        // carried — without the white it vanishes into grey camouflage.
        DrawCubeV({side*2.9f, 0.075f, 0.05f}, {1.1f, 0.022f, 0.26f}, {228, 228, 220, 255});
        DrawCubeV({side*2.9f, 0.075f, 0.05f}, {0.26f, 0.022f, 1.1f}, {228, 228, 220, 255});
        DrawCubeV({side*2.9f, 0.085f, 0.05f}, {1.0f, 0.025f, 0.16f}, {18, 18, 18, 255});
        DrawCubeV({side*2.9f, 0.085f, 0.05f}, {0.16f, 0.025f, 1.0f}, {18, 18, 18, 255});
    }
}



// ---------------------------------------------------------------------------
// Aircraft detail kit. Everything below exists so the airframes stop reading
// as primitive assemblies: real twisted propeller blades, a cockpit you can
// see into, exhaust hardware, ordnance on the wings, lights and wires.
// ---------------------------------------------------------------------------

// One twisted propeller blade, drawn along +Y from the hub radius outward.
// The chord peaks mid-span and the pitch washes out toward the tip, exactly
// like a real constant-speed blade — close up it reads as a sculpted airfoil
// instead of a plank.
void DrawPropellerBlade(float hubRadius, float tipRadius, Color color)
{
    constexpr int segments = 5;
    float span = tipRadius - hubRadius;
    for (int seg = 0; seg < segments; ++seg)
    {
        float t0 = static_cast<float>(seg)/segments;
        float t1 = static_cast<float>(seg + 1)/segments;
        float y0 = hubRadius + span*t0;
        float y1 = hubRadius + span*t1;
        // Chord distribution: narrow at the root cutout, broad at 60% span,
        // tapering to a rounded tip.
        auto chordAt = [&](float t) {
            float body = sinf(PI*std::clamp(t*1.15f, 0.0f, 1.0f));
            return (0.10f + 0.13f*body)*(tipRadius*0.5f);
        };
        // Geometric pitch twist: steep near the hub, shallow at the tip.
        auto pitchAt = [&](float t) {
            return 0.62f - 0.34f*t;
        };
        float c0 = chordAt(t0)*0.5f, c1 = chordAt(t1)*0.5f;
        float p0 = pitchAt(t0), p1 = pitchAt(t1);
        float th = tipRadius*0.012f;
        // Four corners of the blade face at each station: chordwise offset u
        // maps to (u*cos(pitch), ±thickness/2, u*sin(pitch)) so the face is
        // cambered around the local pitch angle.
        Vector3 le0 = {c0*cosf(p0), y0 - th, c0*sinf(p0)};
        Vector3 te0 = {-c0*cosf(p0), y0 - th, -c0*sinf(p0)};
        Vector3 le1 = {c1*cosf(p1), y1 - th, c1*sinf(p1)};
        Vector3 te1 = {-c1*cosf(p1), y1 - th, -c1*sinf(p1)};
        Vector3 le0t = {le0.x, y0 + th, le0.z};
        Vector3 te0t = {te0.x, y0 + th, te0.z};
        Vector3 le1t = {le1.x, y1 + th, le1.z};
        Vector3 te1t = {te1.x, y1 + th, te1.z};
        DrawQuad3D(le0, le1, te1, te0, color);            // pressure face
        DrawQuad3D(le0t, te0t, te1t, le1t, color);        // suction face
    }
    // Rounded tip cap.
    DrawSphere({0.0f, tipRadius, 0.0f}, tipRadius*0.02f + 0.028f, color);
}



// Full propeller assembly: hub backplate, pointed spinner shell, twisted
// blades at the live rotation angle, and a two-ring blur disc when the engine
// is turning fast. Piston fighters live or die by this silhouette.
void DrawPropellerAssembly(float propZ, float radius, int bladeCount, float angleRadians,
                           bool spinning, Color spinnerColor, Color bladeColor)
{
    // Hub backplate and shaft.
    DrawCylinderEx({0.0f, 0.0f, propZ + 0.10f}, {0.0f, 0.0f, propZ + 0.26f}, radius*0.16f, radius*0.13f, 12, bladeColor);

    // Spin blur: two nested translucent discs, denser toward the rim where
    // the blade tips sweep fastest. Drawn before the blades so the blades
    // ghost inside the disc rather than sitting on top of it.
    if (spinning)
    {
        rlDisableDepthMask();
        DrawCylinderEx({0.0f, 0.0f, propZ - 0.10f}, {0.0f, 0.0f, propZ - 0.02f},
                       radius, radius, 28, Color{28, 28, 30, 26});
        DrawCylinderEx({0.0f, 0.0f, propZ - 0.09f}, {0.0f, 0.0f, propZ - 0.03f},
                       radius*0.55f, radius*0.55f, 22, Color{30, 30, 32, 15});
        rlEnableDepthMask();
    }

    rlPushMatrix();
    rlTranslatef(0.0f, 0.0f, propZ);
    rlRotatef(angleRadians*RAD2DEG, 0.0f, 0.0f, 1.0f);
    float bladeStep = 360.0f/static_cast<float>(bladeCount);
    for (int blade = 0; blade < bladeCount; ++blade)
    {
        rlPushMatrix();
        rlRotatef(blade*bladeStep, 0.0f, 0.0f, 1.0f);
        DrawPropellerBlade(radius*0.14f, radius*0.97f, bladeColor);
        rlPopMatrix();
    }
    rlPopMatrix();

    // Spinner: smooth two-ring cone with a sharp tip. When the prop turns,
    // the spinner is the one part that never blurs — same as photographs.
    DrawCylinderEx({0.0f, 0.0f, propZ - 0.52f}, {0.0f, 0.0f, propZ - 0.10f}, 0.02f, radius*0.10f, 14, spinnerColor);
    DrawCylinderEx({0.0f, 0.0f, propZ - 0.10f}, {0.0f, 0.0f, propZ + 0.14f}, radius*0.10f, radius*0.155f, 14, spinnerColor);
}



// Cockpit interior, drawn before the canopy glass so everything sits inside:
// floor tub, seat with armour headrest, a pilot with helmet and goggles
// hunched over the stick, and the instrument panel with a reflector gunsight.
// Fighter cockpits are tiny; the pilot's shoulders and helmet are what the
// eye actually searches for in a fight.
void DrawCockpitInterior(Color suitColor, bool jetPowered)
{
    // Tub floor and rear bulkhead.
    DrawCubeV({0.0f, 0.10f, -0.30f}, {0.52f, 0.08f, 1.15f}, {22, 24, 22, 255});
    // Seat: pan, back, headrest.
    DrawCubeV({0.0f, 0.16f, 0.12f}, {0.30f, 0.07f, 0.30f}, {52, 44, 34, 255});
    DrawCubeV({0.0f, 0.34f, 0.28f}, {0.30f, 0.34f, 0.07f}, {52, 44, 34, 255});
    DrawCubeV({0.0f, 0.55f, 0.30f}, {0.16f, 0.12f, 0.06f}, {60, 58, 52, 255});

    // Pilot: torso leaning slightly forward, arms toward the stick, helmet
    // with a darker goggles band. Kept low-poly but human-proportioned — the
    // silhouette is what sells it through the glass.
    rlPushMatrix();
    rlTranslatef(0.0f, 0.30f, 0.02f);
    rlRotatef(-8.0f, 1.0f, 0.0f, 0.0f);
    rlPushMatrix();
    rlScalef(0.30f, 0.34f, 0.22f);
    DrawSphere({0.0f, 0.10f, 0.0f}, 0.5f, suitColor);     // torso
    rlPopMatrix();
    for (float side : {-1.0f, 1.0f})
    {
        DrawCylinderEx({side*0.13f, 0.12f, -0.02f}, {side*0.10f, -0.05f, -0.22f}, 0.045f, 0.038f, 6, suitColor);
    }
    // Helmet + goggles + oxygen mask hint.
    DrawSphere({0.0f, 0.36f, 0.02f}, 0.095f, {72, 60, 42, 255});
    rlPushMatrix();
    rlTranslatef(0.0f, 0.355f, -0.055f);
    rlScalef(1.0f, 0.55f, 0.55f);
    DrawSphere({0.0f, 0.0f, 0.0f}, 0.075f, {28, 30, 30, 255});
    rlPopMatrix();
    rlPopMatrix();

    // Instrument panel: black slab with a scatter of pale gauge faces.
    rlPushMatrix();
    rlTranslatef(0.0f, 0.30f, -0.62f);
    rlRotatef(-18.0f, 1.0f, 0.0f, 0.0f);
    DrawCubeV({0.0f, 0.0f, 0.0f}, {0.44f, 0.30f, 0.05f}, {14, 16, 16, 255});
    for (int gauge = 0; gauge < 8; ++gauge)
    {
        float gx = -0.13f + (gauge%4)*0.087f;
        float gy = 0.06f - (gauge/4)*0.11f;
        DrawCylinder({gx, gy, -0.035f}, 0.028f, 0.028f, 0.012f, 8, {190, 195, 180, 255});
    }
    rlPopMatrix();

    // Reflector gunsight: little pedestal and the glass plate.
    if (!jetPowered)
    {
        DrawCubeV({0.0f, 0.52f, -0.72f}, {0.05f, 0.10f, 0.08f}, {20, 22, 22, 255});
        DrawCubeV({0.0f, 0.64f, -0.72f}, {0.10f, 0.10f, 0.012f}, {120, 160, 150, 110});
    }
    // Control stick.
    DrawCylinderEx({0.0f, 0.12f, -0.18f}, {0.0f, 0.30f, -0.16f}, 0.016f, 0.020f, 6, {18, 18, 18, 255});
}



// Piston-engine exhaust hardware: inline engines carry two rows of stubs
// along the cowling flanks, radials a collector ring with a single fat pipe.
// Includes the scorched staining strip every wartime fighter wears aft of
// the pipes.
void DrawPistonExhausts(float noseZ, float cowlingRadius, bool radialEngine, Color stainColor)
{
    Color stubColor = {52, 40, 32, 255};
    if (radialEngine)
    {
        // Collector ring peeking past the cowling lip plus one heavy pipe.
        DrawCylinderEx({0.0f, 0.0f, noseZ + 1.05f}, {0.0f, 0.0f, noseZ + 1.16f}, cowlingRadius*0.86f, cowlingRadius*0.86f, 16, {38, 32, 28, 255});
        for (float side : {-1.0f, 1.0f})
            DrawCylinderEx({side*cowlingRadius*0.72f, -0.10f, noseZ + 1.25f}, {side*cowlingRadius*0.86f, -0.16f, noseZ + 1.65f}, 0.075f, 0.09f, 8, stubColor);
    }
    else
    {
        for (float side : {-1.0f, 1.0f})
        {
            for (int stub = 0; stub < 6; ++stub)
            {
                float z = noseZ + 0.72f + stub*0.115f;
                Vector3 root = {side*cowlingRadius*0.88f, 0.06f, z};
                Vector3 tip = {side*cowlingRadius*1.06f, 0.02f, z + 0.10f};
                DrawCylinderEx(root, tip, 0.035f, 0.042f, 6, stubColor);
            }
            // Scorch staining sweeping aft — flat translucent strip.
            DrawCubeV({side*(cowlingRadius*0.97f), 0.02f, noseZ + 1.85f}, {0.03f, 0.16f, 1.35f}, stainColor);
        }
    }
}



// Hung ordnance under the wings: bombs on centreline racks, rockets on
// outboard rails. What you bought is what you carry — the loadout is visible
// on the airframe until the moment it leaves.
void DrawWingOrdnance(int bombsCarried, int rocketsCarried)
{
    // Bombs: olive body, blunt nose, box tail fins. Up to two per side on
    // inboard racks, matching the carried count symmetrically.
    int perWing = (bombsCarried + 1)/2;
    for (float side : {-1.0f, 1.0f})
    {
        for (int i = 0; i < perWing && i < 2; ++i)
        {
            float x = side*(0.85f + i*0.65f);
            // Pylon.
            DrawCubeV({x, -0.34f, -0.55f}, {0.08f, 0.16f, 0.34f}, {40, 44, 40, 255});
            // Body + nose + tail fins.
            DrawCylinderEx({x, -0.52f, -1.05f}, {x, -0.52f, -0.10f}, 0.02f, 0.11f, 10, {68, 74, 48, 255});
            DrawCylinderEx({x, -0.52f, -0.10f}, {x, -0.52f, 0.28f}, 0.11f, 0.10f, 10, {68, 74, 48, 255});
            DrawCubeV({x, -0.52f, 0.30f}, {0.26f, 0.03f, 0.20f}, {54, 58, 40, 255});
            DrawCubeV({x, -0.52f, 0.30f}, {0.03f, 0.26f, 0.20f}, {54, 58, 40, 255});
        }
    }
    // Rockets: slim pointed bodies on outboard rails, three per side max.
    int rocketsPerWing = (rocketsCarried + 1)/2;
    for (float side : {-1.0f, 1.0f})
    {
        for (int i = 0; i < rocketsPerWing && i < 3; ++i)
        {
            float x = side*(1.9f + i*0.42f);
            DrawCubeV({x, -0.16f, -0.75f}, {0.05f, 0.10f, 0.75f}, {38, 40, 38, 255});
            DrawCylinderEx({x, -0.30f, -1.35f}, {x, -0.30f, -0.95f}, 0.012f, 0.052f, 8, {90, 94, 86, 255});
            DrawCylinderEx({x, -0.30f, -0.95f}, {x, -0.30f, -0.05f}, 0.052f, 0.052f, 8, {90, 94, 86, 255});
            DrawCubeV({x, -0.30f, -0.04f}, {0.20f, 0.025f, 0.14f}, {70, 74, 66, 255});
            DrawCubeV({x, -0.30f, -0.04f}, {0.025f, 0.20f, 0.14f}, {70, 74, 66, 255});
        }
    }
}



// 2040-era concept airframes carry the detail their generation implies:
// faceted sensor apertures, recessed panel lines, a ventral weapon bay,
// outward-canted twin tails and a faceted vectoring nozzle whose throat
// glows with the same cyan as the shield projectors. Everything is additive
// surface hardware — the base airframe silhouette stays untouched.
void DrawConceptDetailing(Color mainColor, Color darkColor, const Aircraft& aircraft)
{
    const Color panelLine = {16, 20, 25, 255};
    const Color sensorGlass = {10, 28, 38, 255};
    const Color apertureGlint = {60, 200, 235, 110};

    // Panel lines: recessed darker seams running the spine and the wing
    // gloves — the "printed" surface detailing of a prototype airframe.
    DrawCubeV({0.0f, 0.44f, 1.15f}, {0.05f, 0.03f, 3.6f}, panelLine);
    for (float side : {-1.0f, 1.0f})
    {
        DrawCubeV({side*0.52f, 0.13f, -0.35f}, {0.04f, 0.02f, 1.5f}, panelLine);
        // Sawtooth wing-glove joint: two angled seam strips per wing.
        DrawCubeV({side*1.35f, 0.16f, -0.42f}, {0.035f, 0.02f, 0.9f}, panelLine);
        DrawCubeV({side*2.5f, 0.24f, -0.7f}, {0.035f, 0.02f, 0.7f}, panelLine);
    }

    // Sensor apertures: faceted dark-glass blisters — the EOTS-style chin
    // window under the nose and cheek arrays either side of the cockpit,
    // each with a faint cyan glint catching the light.
    rlPushMatrix();
    rlTranslatef(0.0f, -0.30f, -2.85f);
    rlScalef(0.30f, 0.16f, 0.44f);
    DrawSphere({0.0f, 0.0f, 0.0f}, 0.5f, sensorGlass);
    rlPopMatrix();
    rlPushMatrix();
    rlTranslatef(0.0f, -0.335f, -2.92f);
    rlScalef(0.17f, 0.08f, 0.26f);
    DrawSphere({0.0f, 0.0f, 0.0f}, 0.5f, apertureGlint);
    rlPopMatrix();
    for (float side : {-1.0f, 1.0f})
    {
        DrawCubeV({side*0.36f, 0.18f, -1.72f}, {0.05f, 0.13f, 0.30f}, sensorGlass);
        // Micro-echelon antenna blisters along the spine aft of the canopy.
        DrawCubeV({side*0.14f, 0.47f, 1.45f}, {0.10f, 0.05f, 0.34f}, darkColor);
    }

    // Ventral weapon bay: a recessed dark cavity with pale door-edge seams
    // amidships — readable even in a fast pass underneath.
    DrawCubeV({0.0f, -0.44f, 0.35f}, {0.52f, 0.07f, 1.9f}, panelLine);
    DrawCubeV({0.0f, -0.47f, 0.35f}, {0.42f, 0.05f, 1.7f}, {8, 10, 13, 255});
    DrawCubeV({0.0f, -0.485f, 0.35f}, {0.03f, 0.02f, 1.66f}, {52, 60, 70, 255});

    // Canted twin tails: outward-tilted stabilisers — the loudest silhouette
    // cue of the generation. They sit astride the tail cone, angled outboard
    // like every concept render of the era.
    if (!aircraft.damage.tail.detached)
    {
        for (float side : {-1.0f, 1.0f})
        {
            rlPushMatrix();
            rlTranslatef(side*0.42f, 0.32f, 2.6f);
            rlRotatef(side*32.0f, 0.0f, 0.0f, 1.0f);
            rlRotatef(-14.0f, 1.0f, 0.0f, 0.0f);
            // Fin slab: tapered cube stack reads as a canted trapezoid fin.
            DrawCubeV({0.0f, 0.34f, 0.0f}, {0.07f, 0.72f, 0.78f}, mainColor);
            DrawCubeV({0.0f, 0.76f, 0.1f}, {0.06f, 0.34f, 0.5f}, mainColor);
            // Dielectric tip cap and a slim cyan edge strip.
            DrawCubeV({0.0f, 0.95f, 0.16f}, {0.065f, 0.10f, 0.30f}, darkColor);
            DrawCubeV({side*0.045f, 0.55f, -0.28f}, {0.02f, 0.62f, 0.05f}, {45, 210, 245, 150});
            rlPopMatrix();
        }
        // Ventral strakes under the tail cone.
        for (float side : {-1.0f, 1.0f})
            DrawCubeV({side*0.22f, -0.30f, 2.9f}, {0.05f, 0.34f, 0.85f}, darkColor);
    }

    // Vectoring nozzle: nested faceted rings at the tail with a hot throat.
    // The throat ember pulses gently — the shield generator never really
    // sleeps — and brightens sharply while the throttle is open.
    float throttleGlow = std::clamp(aircraft.controls.throttle, 0.0f, 1.0f);
    float idle = 0.28f + 0.10f*sinf(static_cast<float>(GetTime())*2.1f);
    float heat = idle + throttleGlow*0.65f;
    unsigned char heatR = static_cast<unsigned char>(40 + 180*heat);
    unsigned char heatG = static_cast<unsigned char>(90 + 150*heat);
    unsigned char heatB = static_cast<unsigned char>(140 + 110*heat);
    if (!aircraft.damage.tail.detached)
    {
        DrawCylinderEx({0.0f, 0.0f, 3.28f}, {0.0f, 0.0f, 3.62f}, 0.20f, 0.26f, 8, darkColor);
        DrawCylinderEx({0.0f, 0.0f, 3.60f}, {0.0f, 0.0f, 3.74f}, 0.24f, 0.20f, 8, panelLine);
        rlDisableDepthMask();
        DrawCylinderEx({0.0f, 0.0f, 3.70f}, {0.0f, 0.0f, 3.76f}, 0.16f, 0.15f, 8, {heatR, heatG, heatB, 190});
        rlEnableDepthMask();
    }

    // Formation/position lighting: cyan wingtip strips.
    for (float side : {-1.0f, 1.0f})
    {
        bool wingAttached = side < 0.0f ? !aircraft.damage.leftWing.detached : !aircraft.damage.rightWing.detached;
        if (!wingAttached) continue;
        DrawCubeV({side*4.0f, 0.30f, -0.85f}, {0.06f, 0.03f, 0.34f}, {70, 225, 255, 200});
    }
}

void DrawAircraft(const Aircraft& aircraft)
{
    if (!aircraft.active) return;

    Vector3 rotationAxis = {0.0f, 1.0f, 0.0f};
    float rotationAngle = 0.0f;
    QuaternionToAxisAngle(aircraft.orientation, &rotationAxis, &rotationAngle);

    const AircraftSpec& spec = GetAircraftSpec(aircraft.specIndex);
    const AirframeFeatures& airframe = spec.airframe;
    AircraftPaint paint = GetAircraftPaint(spec.nation);
    bool elliptical = spec.planform == WingPlanform::Elliptical;
    bool jetPowered = spec.propulsion == PropulsionType::Jet;
    Color mainColor = paint.main;
    Color wingColor = paint.wing;
    Color undersideColor = paint.underside;
    Color darkColor = {30, 33, 32, 255};
    Color canopyColor = {30, 68, 84, 185};
    Color spinnerColor = paint.spinner;
    auto tintColor = [](Color color, float red, float green, float blue) {
        color.r = static_cast<unsigned char>(std::clamp(color.r*red, 0.0f, 255.0f));
        color.g = static_cast<unsigned char>(std::clamp(color.g*green, 0.0f, 255.0f));
        color.b = static_cast<unsigned char>(std::clamp(color.b*blue, 0.0f, 255.0f));
        return color;
    };
    static constexpr float variantTints[5][3] = {
        {1.00f, 1.00f, 1.00f},
        {0.92f, 1.04f, 0.90f},
        {1.08f, 1.02f, 0.86f},
        {0.90f, 0.96f, 1.08f},
        {1.04f, 0.92f, 0.86f},
    };
    int variantRow = aircraft.specIndex%kAircraftsPerNation;
    const float* variantTint = variantTints[variantRow%5];
    mainColor = tintColor(mainColor, variantTint[0], variantTint[1], variantTint[2]);
    wingColor = tintColor(wingColor, variantTint[0], variantTint[1], variantTint[2]);
    undersideColor = tintColor(undersideColor, variantTint[0], variantTint[1], variantTint[2]);
    bool sciFi = HasEnergyShield(spec);
    if (sciFi)
    {
        // Keep a whisper of national camouflage, but push the concept fighters
        // toward dark radar-absorbent metallic grey with cyan/violet energetics.
        auto stealthMix = [](Color color) {
            return Color{
                static_cast<unsigned char>(color.r*0.28f + 34.0f*0.72f),
                static_cast<unsigned char>(color.g*0.28f + 42.0f*0.72f),
                static_cast<unsigned char>(color.b*0.28f + 50.0f*0.72f),
                255};
        };
        mainColor = stealthMix(mainColor);
        wingColor = stealthMix(wingColor);
        undersideColor = {24, 29, 36, 255};
        canopyColor = {35, 205, 255, 215};
        spinnerColor = {150, 92, 255, 255};
        float stealthShade = 0.92f + 0.06f*static_cast<float>(variantRow%3);
        mainColor = tintColor(mainColor, stealthShade, stealthShade, stealthShade);
        wingColor = tintColor(wingColor, stealthShade, stealthShade, stealthShade);
    }

    // Wings angled up for a classic WW2 fighter silhouette.
    const float dihedral = 0.18f;

    rlPushMatrix();
    rlTranslatef(aircraft.position.x, aircraft.position.y, aircraft.position.z);
    rlRotatef(rotationAngle*RAD2DEG, rotationAxis.x, rotationAxis.y, rotationAxis.z);

    bool radialEngine = !jetPowered && (spec.planform == WingPlanform::Broad || spec.planform == WingPlanform::Short);
    float cowlingRadius = radialEngine ? 0.76f : (jetPowered ? 0.55f : 0.62f);
    float noseZ = spec.planform == WingPlanform::Short ? -4.05f : (jetPowered ? -4.75f : (elliptical ? -4.35f : -4.5f));

    if (jetPowered)
    {
        if (airframe.noseIntake)
        {
            // MiG/Sabre-style circular nose intake with a center shock cone.
            DrawCylinderEx({0.0f, 0.0f, noseZ}, {0.0f, 0.0f, noseZ + 1.35f}, 0.5f, cowlingRadius, 14, mainColor);
            DrawCylinderEx({0.0f, 0.0f, noseZ - 0.04f}, {0.0f, 0.0f, noseZ + 0.06f}, 0.37f, 0.37f, 14, darkColor);
            DrawCylinderEx({0.0f, 0.0f, noseZ - 0.52f}, {0.0f, 0.0f, noseZ + 0.18f}, 0.015f, 0.13f, 10, spinnerColor);
        }
        else if (airframe.twinBoom)
        {
            // Vampire-style rounded pod nose with a small central intake.
            DrawCylinderEx({0.0f, 0.0f, noseZ + 0.3f}, {0.0f, 0.0f, noseZ + 1.35f}, 0.42f, cowlingRadius, 14, mainColor);
            DrawCylinderEx({0.0f, 0.0f, noseZ + 0.24f}, {0.0f, 0.0f, noseZ + 0.34f}, 0.3f, 0.3f, 12, darkColor);
        }
        else
        {
            // Pointed jet nose and side intakes rather than a spinner/propeller.
            DrawCylinderEx({0.0f, 0.0f, noseZ}, {0.0f, 0.0f, noseZ + 0.9f}, 0.06f, 0.42f, 14, mainColor);
            DrawCylinderEx({0.0f, 0.0f, noseZ + 0.9f}, {0.0f, 0.0f, noseZ + 1.35f}, 0.42f, cowlingRadius, 14, mainColor);
            DrawCubeV({-0.58f, -0.02f, -2.35f}, {0.34f, 0.34f, 1.05f}, darkColor);
            DrawCubeV({0.58f, -0.02f, -2.35f}, {0.34f, 0.34f, 1.05f}, darkColor);
        }
    }
    else if (!airframe.twinBoom)
    {
        // Spinner and nose cone.
        DrawCylinderEx({0.0f, 0.0f, noseZ}, {0.0f, 0.0f, noseZ + 0.55f}, 0.30f, 0.16f, 14, spinnerColor);
        DrawCylinderEx({0.0f, 0.0f, noseZ + 0.55f}, {0.0f, 0.0f, noseZ + 1.1f}, 0.16f, cowlingRadius, 20, mainColor);
    }
    else
    {
        // P-38-style rounded armament nose: no central propeller.
        DrawCylinderEx({0.0f, 0.0f, noseZ + 0.25f}, {0.0f, 0.0f, noseZ + 1.1f}, 0.10f, cowlingRadius*0.82f, 14, mainColor);
    }

    // Tapered fuselage: cowling -> cockpit -> tail cone. Twin-boom aircraft end
    // the central pod behind the cockpit and carry the tail on the booms.
    DrawCylinderEx({0.0f, 0.0f, noseZ + 1.1f}, {0.0f, 0.0f, 0.55f}, cowlingRadius, radialEngine ? 0.58f : 0.50f, 20, mainColor);
    if (radialEngine) DrawCylinderEx({0.0f, 0.0f, noseZ + 1.02f}, {0.0f, 0.0f, noseZ + 1.18f}, cowlingRadius*0.92f, cowlingRadius*0.92f, 14, darkColor);
    if (!airframe.twinBoom)
    {
        DrawCylinderEx({0.0f, 0.0f, 0.55f}, {0.0f, 0.0f, 1.9f}, 0.50f, 0.34f, 18, mainColor);
        DrawCylinderEx({0.0f, 0.0f, 1.9f}, {0.0f, 0.0f, 3.3f}, 0.34f, 0.18f, 18, mainColor);
    }
    else
    {
        DrawCylinderEx({0.0f, 0.0f, 0.55f}, {0.0f, 0.0f, 1.75f}, 0.50f, 0.22f, 12, mainColor);
    }

    // Cockpit interior and crew, drawn ahead of the glass so the canopy
    // tints everything inside it. Wrecks keep their dead pilot slumped in
    // place — war is like that — but the interior never burns visually.
    if (!sciFi && !getenv("WC_NOINTERIOR")) DrawCockpitInterior({96, 66, 40, 255}, jetPowered);
    else if (sciFi) DrawCockpitInterior({48, 54, 62, 255}, jetPowered);

    // Elongated bubble canopy. Alpha dropped from the original solid tint:
    // the pilot and panel inside are the whole point of the glass.
    Color glassColor = sciFi ? canopyColor : Color{150, 190, 205, 52};
    rlDisableDepthMask();
    rlPushMatrix();
    rlTranslatef(0.0f, 0.40f, -0.32f);
    rlScalef(0.50f, 0.32f, 1.18f);
    if (!getenv("WC_NOGLASS")) DrawSphereEx({0.0f, 0.0f, 0.0f}, 0.5f, 24, 24, glassColor);
    rlPopMatrix();
    rlEnableDepthMask();
    // Canopy frame: windscreen arch, centre spine and rear hoop. Thin dark
    // strips on the glass — the piece that makes a bubble read as a canopy.
    for (float side : {-1.0f, 1.0f})
    {
        DrawCylinderEx({side*0.20f, 0.46f, -0.98f}, {side*0.24f, 0.72f, -0.62f}, 0.018f, 0.018f, 5, darkColor);
        DrawCylinderEx({side*0.24f, 0.72f, -0.62f}, {side*0.24f, 0.62f, 0.14f}, 0.016f, 0.014f, 5, darkColor);
    }
    if (sciFi)
    {
        // A second transparent shell reads as canopy glow rather than painted glass.
        rlPushMatrix();
        rlTranslatef(0.0f, 0.42f, -0.3f);
        rlScalef(0.62f, 0.48f, 1.12f);
        DrawSphere({0.0f, 0.0f, 0.0f}, 0.5f, {70, 220, 255, 52});
        rlPopMatrix();
    }

    // Piston exhaust hardware: stub rows or a radial collector, with scorch
    // staining aft. One of those details every warbird photograph has.
    if (!jetPowered && !airframe.twinBoom)
        DrawPistonExhausts(noseZ, cowlingRadius, radialEngine, {42, 34, 26, 160});

    // Antenna mast behind the canopy with the aerial wire running to the
    // tail — a silhouette detail every WW2 fighter carries.
    if (!jetPowered && !aircraft.damage.tail.detached)
    {
        DrawCylinderEx({0.0f, 0.52f, 0.55f}, {0.0f, 0.88f, 0.62f}, 0.018f, 0.010f, 6, darkColor);
        DrawLine3D({0.0f, 0.88f, 0.62f}, {0.0f, 1.28f, 3.85f}, {25, 25, 25, 200});
    }
    // Pitot tube spearing ahead of the port wing.
    if (!aircraft.damage.leftWing.detached && !airframe.biplane)
        DrawCylinderEx({-2.6f, 0.02f, -1.85f}, {-2.6f, 0.02f, -2.45f}, 0.012f, 0.008f, 5, {90, 92, 88, 255});

    if (!aircraft.damage.engine.detached)
    {
        const ArmamentSpec& noseGuns = spec.armament;
        int noseBarrels = 0;
        if (noseGuns.machineGunsNoseMounted) noseBarrels += std::min(2, noseGuns.machineGunCount);
        if (noseGuns.cannonsNoseMounted) noseBarrels += std::min(2, noseGuns.cannonCount);
        noseBarrels = std::min(4, noseBarrels);
        for (int barrel = 0; barrel < noseBarrels; ++barrel)
        {
            float side = (barrel & 1) ? 1.0f : -1.0f;
            int row = barrel/2;
            bool cannonBarrel = barrel >= std::min(2, noseGuns.machineGunsNoseMounted ? noseGuns.machineGunCount : 0);
            float bx = side*(0.17f + row*0.13f);
            float by = jetPowered ? (-0.10f + row*0.11f) : (0.24f + row*0.08f);
            float bz = noseZ + (jetPowered ? 0.88f : 0.98f);
            float radius = cannonBarrel ? 0.030f : 0.019f;
            float length = jetPowered ? 0.16f : 0.32f;
            DrawCylinderEx({bx, by, bz}, {bx, by, bz - length}, radius, radius*0.82f, 7, {22, 23, 22, 255});
        }
    }

    for (float side : {-1.0f, 1.0f})
    {
        bool wingAttached = side < 0.0f ? !aircraft.damage.leftWing.detached : !aircraft.damage.rightWing.detached;
        if (!wingAttached) continue;
        DrawCubeV({side*2.45f, 0.105f, 0.22f}, {2.65f, 0.018f, 0.028f}, {22, 25, 24, 210});
        DrawCubeV({side*1.05f, 0.09f, -0.18f}, {0.028f, 0.018f, 1.15f}, {22, 25, 24, 150});
        if (jetPowered && (spec.planform == WingPlanform::Swept || spec.planform == WingPlanform::Delta) && spec.year >= 1949)
        {
            DrawCubeV({side*2.35f, 0.22f, -0.18f}, {0.045f, 0.22f, 0.72f}, darkColor);
            if (!sciFi) DrawCubeV({side*3.0f, 0.24f, -0.02f}, {0.04f, 0.16f, 0.48f}, darkColor);
        }
    }
    if (jetPowered && !sciFi)
    {
        DrawCubeV({0.0f, 0.56f, 1.15f}, {0.045f, 0.34f, 0.16f}, darkColor);
        DrawCylinderEx({0.0f, -0.35f, 0.85f}, {0.0f, -0.58f, 0.92f}, 0.012f, 0.006f, 5, {70, 72, 70, 255});
    }

    // Wing root fairing.
    DrawCubeV({0.0f, -0.1f, -0.35f}, {1.0f, 0.18f, 0.9f}, darkColor);

    if (!aircraft.damage.leftWing.detached)
    {
        DrawMainWingHalf(-1.0f, spec.planform, wingColor, dihedral, aircraft.damage.leftWing.integrity, sciFi);
        DrawCylinderEx({-2.4f, 0.0f, -0.9f}, {-2.4f, 0.0f, -1.3f}, 0.045f, 0.035f, 6, darkColor);
    }
    if (!aircraft.damage.rightWing.detached)
    {
        DrawMainWingHalf(1.0f, spec.planform, wingColor, dihedral, aircraft.damage.rightWing.integrity, sciFi);
        DrawCylinderEx({2.4f, 0.0f, -0.9f}, {2.4f, 0.0f, -1.3f}, 0.045f, 0.035f, 6, darkColor);
    }

    if (sciFi)
    {
        // Long angular chines blend nose into wing root, while thin cyan and
        // violet leading-edge strips give the silhouette its 2040s energy trim.
        for (float side : {-1.0f, 1.0f})
        {
            DrawWingPanel(side, 0.12f, 0.78f, -3.35f, -0.55f, -2.55f, -0.30f, 0.075f, {31, 38, 46, 255}, 0.035f);
            DrawCylinderEx({side*0.55f, 0.13f, -0.76f}, {side*4.02f, 0.32f, -1.86f}, 0.034f, 0.018f, 6, {45, 220, 255, 185});
            DrawCylinderEx({side*0.72f, 0.08f, 1.18f}, {side*3.85f, 0.25f, 0.30f}, 0.024f, 0.014f, 6, {145, 82, 255, 145});
        }
        DrawConceptDetailing(mainColor, darkColor, aircraft);
    }

    // Biplane upper wing with interplane and cabane struts (Gladiator era).
    if (airframe.biplane)
    {
        rlPushMatrix();
        rlTranslatef(0.0f, 1.12f, 0.28f);
        rlScalef(0.94f, 1.0f, 0.82f);
        DrawMainWingHalf(-1.0f, spec.planform, wingColor, 0.0f, aircraft.damage.leftWing.integrity);
        DrawMainWingHalf(1.0f, spec.planform, wingColor, 0.0f, aircraft.damage.rightWing.integrity);
        rlPopMatrix();

        for (float side : {-1.0f, 1.0f})
        {
            DrawCylinderEx({side*1.55f, 0.06f, -0.62f}, {side*1.62f, 1.1f, -0.28f}, 0.03f, 0.03f, 5, darkColor);
            DrawCylinderEx({side*1.55f, 0.06f, 0.35f}, {side*1.62f, 1.1f, 0.62f}, 0.03f, 0.03f, 5, darkColor);
            DrawCylinderEx({side*0.42f, 0.45f, -0.55f}, {side*0.5f, 1.12f, -0.3f}, 0.028f, 0.028f, 5, darkColor);
            DrawCylinderEx({side*0.42f, 0.45f, 0.15f}, {side*0.5f, 1.12f, 0.45f}, 0.028f, 0.028f, 5, darkColor);
        }
    }

    // Underwing jet nacelles (Me 262, Meteor) hung beneath each wing.
    if (airframe.wingEngines && jetPowered)
    {
        for (float side : {-1.0f, 1.0f})
        {
            bool wingAttached = side < 0.0f ? !aircraft.damage.leftWing.detached : !aircraft.damage.rightWing.detached;
            if (!wingAttached) continue;
            DrawCylinderEx({side*1.55f, -0.34f, -2.2f}, {side*1.55f, -0.34f, 0.3f}, 0.24f, 0.19f, 10, mainColor);
            DrawCylinderEx({side*1.55f, -0.34f, -2.26f}, {side*1.55f, -0.34f, -2.16f}, 0.19f, 0.19f, 10, darkColor);
            DrawCylinderEx({side*1.55f, -0.34f, 0.3f}, {side*1.55f, -0.34f, 0.58f}, 0.19f, 0.13f, 10, darkColor);
        }
    }

    // Cockpit detail / wing guns.
    for (float side : {-1.0f, 1.0f})
    {
        bool wingAttached = side < 0.0f ? !aircraft.damage.leftWing.detached : !aircraft.damage.rightWing.detached;
        if (!wingAttached) continue;

        DrawNationWingMarking(spec.nation, side);

        // Gun barrels: the armament spec decides how many tubes each wing
        // carries — machine guns inboard, cannon outboard, muzzle-dark tips.
        const ArmamentSpec& guns = spec.armament;
        int wingGuns = (guns.machineGunCount + guns.cannonCount)/2;
        if (!guns.machineGunsNoseMounted || !guns.cannonsNoseMounted)
        {
            for (int g = 0; g < wingGuns && g < 4; ++g)
            {
                float gx = side*(1.35f + g*0.42f);
                bool cannon = g >= guns.machineGunCount/2 && guns.cannonCount > 0;
                float barrelR = cannon ? 0.030f : 0.020f;
                float barrelLen = cannon ? 0.55f : 0.38f;
                DrawCylinderEx({gx, -0.02f, -1.55f}, {gx, -0.02f, -1.55f - barrelLen}, barrelR, barrelR*0.8f, 6, {26, 27, 25, 255});
            }
        }

        // Navigation lights: port red, starboard green, bright enough to pick
        // up in bloom at dusk but subtle in daylight.
        Color navColor = side < 0.0f ? Color{255, 55, 45, 255} : Color{60, 255, 90, 255};
        DrawSphere({side*4.28f, 0.10f, -0.6f}, 0.045f, navColor);
    }
    // Tail light.
    if (!aircraft.damage.tail.detached)
        DrawSphere({0.0f, 0.25f, airframe.twinBoom ? 3.85f : 4.28f}, 0.035f, {255, 240, 210, 255});

    // Hung ordnance: the loadout rides visibly on the wings until release.
    if (!aircraft.wreck && (aircraft.bombsCarried > 0 || aircraft.rocketsCarried > 0))
        DrawWingOrdnance(aircraft.bombsCarried, aircraft.rocketsCarried);

    // Underside / belly.
    DrawCubeV({0.0f, -0.2f, -0.2f}, {0.65f, 0.14f, 1.5f}, undersideColor);
    if (!radialEngine) DrawCubeV({0.0f, -0.42f, -1.0f}, {0.55f, 0.24f, 0.8f}, undersideColor);

    // Landing gear: only drawn while deployed — retracting the gear cleans
    // the underside completely, which is half the point of retracting it.
    // Oleo struts plus real wheels, dark rubber with a hub flash.
    float gearT = aircraft.gearTransition;
    if (gearT > 0.02f)
    {
        // Deployment swing: the gear pivots down out of the wing — the strut
        // bottom sweeps a quarter-arc from tucked to locked. Rotating the
        // extension direction reads instantly as a mechanism in motion.
        float swing = (1.0f - gearT)*1.35f;   // radians short of fully down
        float arcCos = cosf(swing);
        float arcSin = sinf(swing);
        Color rubber = {26, 26, 28, 255};
        Color hub = {120, 118, 112, 255};
        bool taildragger = spec.propulsion == PropulsionType::Piston;
        for (float side : {-1.0f, 1.0f})
        {
            bool wingGone = side < 0.0f ? aircraft.damage.leftWing.detached : aircraft.damage.rightWing.detached;
            if (wingGone) continue;
            // oleo strut angles slightly outward, wheel at the bottom — the
            // strut pivot swings forward as it retracts
            float strutBottomY = -0.85f*arcCos + 0.05f*(1.0f - gearT);
            float strutBottomZ = -0.25f + 0.6f*arcSin;
            float strutBottomX = side*(1.9f - 0.2f*(1.0f - gearT));
            DrawCylinderEx({side*1.7f, -0.12f, -0.3f}, {strutBottomX, strutBottomY, strutBottomZ}, 0.045f, 0.038f, 6, darkColor);
            rlPushMatrix();
            rlTranslatef(strutBottomX, strutBottomY - 0.10f*gearT, strutBottomZ);
            rlRotatef(90.0f, 0.0f, 0.0f, 1.0f);
            float wheelScale = 0.4f + 0.6f*gearT;
            DrawCylinder({0.0f, 0.0f, 0.0f}, 0.30f*wheelScale, 0.30f*wheelScale, 0.16f, 10, rubber);
            DrawCylinder({0.0f, 0.0f, 0.0f}, 0.12f*wheelScale, 0.12f*wheelScale, 0.18f, 8, hub);
            rlPopMatrix();
        }
        if (!aircraft.damage.engine.detached)
        {
            float noseZ = taildragger ? -3.2f : 2.6f;
            float noseDrop = (taildragger ? 0.55f : 0.8f)*arcCos;
            float noseSwingZ = noseZ + 0.45f*arcSin;
            DrawCylinderEx({0.0f, -0.12f, noseZ}, {0.0f, -noseDrop, noseSwingZ}, 0.035f, 0.03f, 6, darkColor);
            rlPushMatrix();
            rlTranslatef(0.0f, -noseDrop - 0.12f*gearT, noseSwingZ);
            rlRotatef(90.0f, 0.0f, 0.0f, 1.0f);
            float nw = (taildragger ? 0.18f : 0.24f)*(0.4f + 0.6f*gearT);
            DrawCylinder({0.0f, 0.0f, 0.0f}, nw, nw, 0.13f, 8, rubber);
            rlPopMatrix();
        }
    }

    // Tail section details.
    if (!airframe.twinBoom)
    {
        for (float side : {-1.0f, 1.0f})
        {
            DrawCubeV({side*0.52f, 0.05f, -2.9f}, {0.11f, 0.11f, 0.4f}, darkColor);
            DrawCubeV({side*0.52f, 0.05f, -2.55f}, {0.11f, 0.11f, 0.4f}, darkColor);
        }
    }

    if (!aircraft.damage.tail.detached)
    {
        if (!airframe.twinBoom)
        {
            // Phantom-style drooped stabilizers where historical.
            float tailDihedral = airframe.tailplaneAnhedral ? -0.42f : dihedral;
            DrawTailplaneHalf(-1.0f, spec.planform, wingColor, tailDihedral);
            DrawTailplaneHalf(1.0f, spec.planform, wingColor, tailDihedral);
            if (airframe.twinTail)
            {
                // F-14/MiG-29-style outward vertical tails on the tailplane ends.
                for (float side : {-1.0f, 1.0f})
                {
                    rlPushMatrix();
                    rlTranslatef(side*1.05f, 0.0f, 0.05f);
                    if (sciFi) rlRotatef(side*-17.0f, 0.0f, 0.0f, 1.0f);
                    rlScalef(1.0f, 0.86f, 0.9f);
                    DrawVerticalTail(false, mainColor);
                    rlPopMatrix();
                }
            }
            else
            {
                DrawVerticalTail(elliptical, mainColor);
            }
            // Elevator hint.
            DrawCubeV({0.0f, 0.1f, 4.0f}, {1.6f, 0.05f, 0.3f}, darkColor);
        }
        else
        {
            // Twin-boom tail: a single broad stabilizer bridging the booms with
            // small fins at the boom ends, like the P-38 and Vampire.
            DrawCubeV({0.0f, 0.12f, 3.55f}, {3.6f, 0.09f, 0.95f}, wingColor);
            for (float side : {-1.0f, 1.0f})
            {
                rlPushMatrix();
                rlTranslatef(side*1.32f, 0.0f, 0.1f);
                rlScalef(1.0f, 0.72f, 0.82f);
                DrawVerticalTail(false, mainColor);
                rlPopMatrix();
            }
        }
    }

    // Twin booms themselves: tapered cylinders running back from the wings.
    if (airframe.twinBoom)
    {
        for (float side : {-1.0f, 1.0f})
        {
            float boomX = side*1.32f;
            DrawCylinderEx({boomX, 0.05f, -0.7f}, {boomX, 0.08f, 1.6f}, 0.30f, 0.24f, 10, mainColor);
            DrawCylinderEx({boomX, 0.08f, 1.6f}, {boomX, 0.12f, 3.6f}, 0.24f, 0.10f, 10, mainColor);
        }
    }

    if (jetPowered && !aircraft.damage.engine.detached)
    {
        float exhaustZ = airframe.twinBoom ? 1.7f : 3.15f;
        float exhaustEnd = airframe.twinBoom ? 2.3f : 3.72f;
        if (sciFi)
        {
            for (float side : {-1.0f, 1.0f})
            {
                float x = side*0.31f;
                DrawCylinderEx({x, 0.0f, exhaustZ}, {x, 0.0f, exhaustEnd}, 0.22f, 0.16f, 12, darkColor);
                DrawCylinderEx({x, 0.0f, exhaustEnd - 0.02f}, {x, 0.0f, exhaustEnd + 0.03f}, 0.14f, 0.14f, 12,
                               side < 0.0f ? Color{45, 220, 255, 210} : Color{150, 88, 255, 205});
                if (!aircraft.wreck)
                {
                    float throttleGlow = std::clamp(aircraft.throttle, 0.25f, 1.0f);
                    // Live plasma: the cone breathes and crackles at a few
                    // incommensurate rates so it never reads as a static mesh.
                    float t = static_cast<float>(GetTime());
                    float flicker = 1.0f + 0.10f*sinf(t*31.0f + side*2.1f) + 0.06f*sinf(t*57.0f + aircraft.position.x);
                    float flameLength = (0.38f + throttleGlow*1.15f)*flicker;
                    Color plasma = side < 0.0f ? Color{45, 220, 255, 120} : Color{150, 88, 255, 115};
                    // Wide translucent halo, saturated mid cone, white-hot core.
                    DrawCylinderEx({x, 0.0f, exhaustEnd}, {x, 0.0f, exhaustEnd + flameLength*1.15f}, 0.20f*throttleGlow, 0.012f, 12,
                                   side < 0.0f ? Color{45, 200, 255, 44} : Color{140, 78, 255, 42});
                    DrawCylinderEx({x, 0.0f, exhaustEnd}, {x, 0.0f, exhaustEnd + flameLength}, 0.13f*throttleGlow, 0.018f, 12, plasma);
                    DrawCylinderEx({x, 0.0f, exhaustEnd}, {x, 0.0f, exhaustEnd + flameLength*0.58f}, 0.065f*throttleGlow, 0.01f, 10,
                                   {230, 250, 255, 135});
                }
            }
        }
        else
        {
            DrawCylinderEx({0.0f, 0.0f, exhaustZ}, {0.0f, 0.0f, exhaustEnd}, 0.3f, 0.22f, 14, darkColor);
            if (!aircraft.wreck && aircraft.throttle > 0.15f)
            {
                // Turbojet flame: present whenever the engine is lit, growing
                // into a long afterburner spear at full military power. The
                // two-rate flicker keeps it alive; blue core inside orange.
                float t = static_cast<float>(GetTime());
                float power = std::clamp((aircraft.throttle - 0.15f)/0.85f, 0.0f, 1.0f);
                float flicker = 1.0f + 0.13f*sinf(t*37.0f) + 0.07f*sinf(t*61.0f + 1.7f);
                bool burner = aircraft.throttle > 0.9f;
                float flameLength = (0.22f + power*(burner ? 1.5f : 0.7f))*flicker;
                unsigned char haloA = static_cast<unsigned char>(26 + power*40);
                DrawCylinderEx({0.0f, 0.0f, exhaustEnd - 0.04f}, {0.0f, 0.0f, exhaustEnd - 0.04f + flameLength*1.1f},
                               0.24f, 0.02f, 12, Color{255, 120, 30, haloA});
                DrawCylinderEx({0.0f, 0.0f, exhaustEnd - 0.04f}, {0.0f, 0.0f, exhaustEnd - 0.04f + flameLength},
                               0.17f, 0.025f, 12, burner ? Color{255, 126, 30, 150} : Color{255, 170, 58, 100});
                DrawCylinderEx({0.0f, 0.0f, exhaustEnd - 0.04f}, {0.0f, 0.0f, exhaustEnd - 0.04f + flameLength*0.55f},
                               0.08f, 0.012f, 10, Color{160, 200, 255, 120});
            }
        }
    }

    // Propellers. Most fighters carry one at the nose; twin-boom piston
    // aircraft (the P-38) carry one at the front of each boom instead.
    if (!jetPowered && !aircraft.damage.engine.detached)
    {
        float propellerRadius = spec.planform == WingPlanform::Short ? 1.45f : (elliptical ? 1.7f : 1.6f);

        auto drawPropellerAt = [&](float propX, float propZ, float radius)
        {
            rlPushMatrix();
            rlTranslatef(propX, 0.0f, 0.0f);
            int bladeCount = spec.tier >= 5 ? 4 : 3;
            bool spinning = aircraft.throttle > 0.2f && !aircraft.wreck;
            DrawPropellerAssembly(propZ, radius, bladeCount, aircraft.propellerAngle, spinning, spinnerColor, {34, 32, 30, 255});
            rlPopMatrix();
        };

        if (!airframe.twinBoom)
        {
            drawPropellerAt(0.0f, noseZ, propellerRadius);
        }
        else
        {
            for (float side : {-1.0f, 1.0f})
            {
                float boomX = side*1.32f;
                // Engine nacelle extending ahead of the boom with its own spinner.
                DrawCylinderEx({boomX, 0.05f, -2.35f}, {boomX, 0.05f, -0.7f}, 0.22f, 0.30f, 10, mainColor);
                drawPropellerAt(boomX, -2.45f, propellerRadius*0.82f);
            }
        }
    }

    rlPopMatrix();

    // The shield is completely absent visually until an impact. On a hit it
    // appears as a faceted blue hex-bubble, brightest at the instant of impact
    // and fading back to nothing over 0.45 seconds, with a white-cyan flare
    // localized at the impact point. While regenerating, the lattice breathes
    // with a soft periodic shimmer — barely there, but alive.
    if (HasEnergyShield(spec))
    {
        float envelope = std::clamp(aircraft.shieldHitTimer/0.45f, 0.0f, 1.0f);
        float shieldCapFx = aircraft.shieldMax > 0.0f ? aircraft.shieldMax : kEnergyShieldMax;
        bool recharging = !aircraft.wreck && aircraft.shield < shieldCapFx - 0.5f && aircraft.shieldRegenDelay <= 0.0f && aircraft.shield > 0.0f;
        if (envelope > 0.0f)
        {
            float t = static_cast<float>(GetTime());
            unsigned char fillAlpha = static_cast<unsigned char>(10.0f + 58.0f*envelope);
            unsigned char wireAlpha = static_cast<unsigned char>(28.0f + 150.0f*envelope);
            rlDisableDepthMask();
            DrawSphereEx(aircraft.position, 6.1f, 7, 14, {60, 170, 255, fillAlpha});
            // Two counter-rotating lattice shells read as a shifting hex field
            // rather than a static cage.
            rlPushMatrix();
            rlTranslatef(aircraft.position.x, aircraft.position.y, aircraft.position.z);
            rlRotatef(t*22.0f, 0.0f, 1.0f, 0.0f);
            DrawSphereWires({0.0f, 0.0f, 0.0f}, 6.12f, 7, 14, {95, 205, 255, wireAlpha});
            rlPopMatrix();
            rlPushMatrix();
            rlTranslatef(aircraft.position.x, aircraft.position.y, aircraft.position.z);
            rlRotatef(-t*15.0f, 0.3f, 1.0f, 0.0f);
            DrawSphereWires({0.0f, 0.0f, 0.0f}, 6.16f, 5, 10, {120, 220, 255, static_cast<unsigned char>(wireAlpha*0.55f)});
            rlPopMatrix();
            // Impact flare: a hot white-cyan knot on the bubble surface where
            // the blow landed, intense at the flash and gone with it.
            Vector3 flarePos = aircraft.position + aircraft.shieldHitLocal*6.1f;
            float flareScale = 0.9f + 1.6f*envelope;
            DrawSphere(flarePos, 0.55f*flareScale, {150, 235, 255, static_cast<unsigned char>(120.0f*envelope)});
            DrawSphere(flarePos, 0.28f*flareScale, {240, 255, 255, static_cast<unsigned char>(220.0f*envelope)});
            rlEnableDepthMask();
        }
        else if (recharging)
        {
            float pulse = 0.5f + 0.5f*sinf(static_cast<float>(GetTime())*5.2f);
            unsigned char wireAlpha = static_cast<unsigned char>(14.0f + 26.0f*pulse);
            rlDisableDepthMask();
            DrawSphereWires(aircraft.position, 6.12f, 7, 14, {95, 205, 255, wireAlpha});
            rlEnableDepthMask();
        }
    }
}



Texture2D LoadTerrainTexture(const char* relativePath)
{
    std::string path = relativePath;
    if (!FileExists(path.c_str()))
    {
        path = std::string("../") + relativePath;
        if (!FileExists(path.c_str())) return {};
    }

    Texture2D texture = LoadTexture(path.c_str());
    if (texture.id == 0) return texture;

    SetTextureWrap(texture, TEXTURE_WRAP_REPEAT);
    GenTextureMipmaps(&texture);
    SetTextureFilter(texture, TEXTURE_FILTER_TRILINEAR);
    return texture;
}



// Rolling-terrain heightfield tile: a grid displaced by the shared analytic
// TerrainHeight() ground truth, with per-vertex normals derived from the
// height gradient so slopes light correctly. raylib mesh indices are 16-bit,
// so the world is assembled from tiles — each stays far under the 65535
// vertex ceiling while the assembled field reaches ~70 m resolution. The
// render mesh and every gameplay height query sample the same field: the
// visual ground IS the physical ground.
Model CreateTerrainHeightfield(float originX, float originZ, float tileSize, int segments,
                               float uvWorldScale, Texture2D texture)
{
    int vertsPerSide = segments + 1;
    int vertexCount = vertsPerSide*vertsPerSide;
    int triangleCount = segments*segments*2;

    Mesh mesh = {};
    mesh.vertexCount = vertexCount;
    mesh.triangleCount = triangleCount;
    mesh.vertices = static_cast<float*>(MemAlloc(vertexCount*3*sizeof(float)));
    mesh.normals = static_cast<float*>(MemAlloc(vertexCount*3*sizeof(float)));
    mesh.texcoords = static_cast<float*>(MemAlloc(vertexCount*2*sizeof(float)));
    mesh.indices = static_cast<unsigned short*>(MemAlloc(triangleCount*3*sizeof(unsigned short)));

    float step = tileSize/segments;
    for (int gz = 0; gz < vertsPerSide; ++gz)
    {
        for (int gx = 0; gx < vertsPerSide; ++gx)
        {
            int vi = gz*vertsPerSide + gx;
            float wx = originX + gx*step;
            float wz = originZ + gz*step;
            float h = TerrainHeight(wx, wz);
            // Vertices are authored in tile-local space so the model matrix
            // carries the tile's world position — keeps float precision tight
            // at the far edges of the 50 km map.
            mesh.vertices[vi*3] = gx*step;
            mesh.vertices[vi*3 + 1] = h;
            mesh.vertices[vi*3 + 2] = gz*step;

            // Normal from the analytic gradient — central differences at a
            // scale slightly wider than the grid so micro-noise doesn't
            // sparkle but every swell shades.
            constexpr float eps = 30.0f;
            float hx = TerrainHeight(wx + eps, wz) - TerrainHeight(wx - eps, wz);
            float hz = TerrainHeight(wx, wz + eps) - TerrainHeight(wx, wz - eps);
            Vector3 n = {-hx/(2.0f*eps), 1.0f, -hz/(2.0f*eps)};
            n = Vector3Normalize(n);
            mesh.normals[vi*3] = n.x;
            mesh.normals[vi*3 + 1] = n.y;
            mesh.normals[vi*3 + 2] = n.z;

            mesh.texcoords[vi*2] = wx/uvWorldScale;
            mesh.texcoords[vi*2 + 1] = wz/uvWorldScale;
        }
    }
    int ti = 0;
    for (int gz = 0; gz < segments; ++gz)
    {
        for (int gx = 0; gx < segments; ++gx)
        {
            int i00 = gz*vertsPerSide + gx;
            int i10 = i00 + 1;
            int i01 = i00 + vertsPerSide;
            int i11 = i01 + 1;
            mesh.indices[ti++] = static_cast<unsigned short>(i00);
            mesh.indices[ti++] = static_cast<unsigned short>(i01);
            mesh.indices[ti++] = static_cast<unsigned short>(i10);
            mesh.indices[ti++] = static_cast<unsigned short>(i10);
            mesh.indices[ti++] = static_cast<unsigned short>(i01);
            mesh.indices[ti++] = static_cast<unsigned short>(i11);
        }
    }

    UploadMesh(&mesh, false);
    Model model = LoadModelFromMesh(mesh);
    SetMaterialTexture(&model.materials[0], MATERIAL_MAP_DIFFUSE, texture);
    return model;
}

Model CreateTexturedPlane(float width, float length, float repeatX, float repeatZ, Texture2D texture)
{
    Mesh mesh = GenMeshPlane(width, length, 1, 1);
    for (int vertex = 0; vertex < mesh.vertexCount; ++vertex)
    {
        mesh.texcoords[vertex*2] *= repeatX;
        mesh.texcoords[vertex*2 + 1] *= repeatZ;
    }

    Model model = LoadModelFromMesh(mesh);
    SetMaterialTexture(&model.materials[0], MATERIAL_MAP_DIFFUSE, texture);
    return model;
}



Texture2D CreateFieldTexture(Image sourceImage, Color tint, int seed)
{
    constexpr int textureSize = 256;
    Image image = ImageCopy(sourceImage);
    ImageResize(&image, textureSize, textureSize);
    ImageFormat(&image, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    unsigned char* pixels = static_cast<unsigned char*>(image.data);

    for (int y = 0; y < textureSize; ++y)
    {
        for (int x = 0; x < textureSize; ++x)
        {
            float u = static_cast<float>(x)/(textureSize - 1);
            float v = static_cast<float>(y)/(textureSize - 1);
            float edge = std::min(std::min(u, 1.0f - u), std::min(v, 1.0f - v));

            // Low-frequency deterministic waves make each field boundary irregular
            // without producing random holes in the middle of the field.
            float wave = sinf(u*17.0f + static_cast<float>(seed)*1.73f)*0.018f +
                         sinf(v*23.0f + static_cast<float>(seed)*0.91f)*0.015f +
                         sinf((u + v)*11.0f + static_cast<float>(seed)*0.37f)*0.01f;
            float feather = 0.105f + 0.018f*sinf(static_cast<float>(seed)*2.13f);
            float shapedEdge = edge + wave;
            float alphaT = std::clamp(shapedEdge/feather, 0.0f, 1.0f);
            alphaT = alphaT*alphaT*(3.0f - 2.0f*alphaT);

            int pixel = (y*textureSize + x)*4;
            pixels[pixel] = static_cast<unsigned char>(pixels[pixel]*tint.r/255);
            pixels[pixel + 1] = static_cast<unsigned char>(pixels[pixel + 1]*tint.g/255);
            pixels[pixel + 2] = static_cast<unsigned char>(pixels[pixel + 2]*tint.b/255);
            pixels[pixel + 3] = static_cast<unsigned char>(alphaT*218.0f);
        }
    }

    Texture2D texture = LoadTextureFromImage(image);
    UnloadImage(image);
    if (texture.id != 0)
    {
        GenTextureMipmaps(&texture);
        SetTextureFilter(texture, TEXTURE_FILTER_TRILINEAR);
    }
    return texture;
}



Model CreateTexturedFieldModel(float width, float length, Texture2D texture, int seed)
{
    constexpr int segments = 18;
    constexpr int vertexCount = segments*3;
    Mesh mesh = {};
    mesh.vertexCount = vertexCount;
    mesh.triangleCount = segments;
    mesh.vertices = static_cast<float*>(MemAlloc(vertexCount*3*sizeof(float)));
    mesh.normals = static_cast<float*>(MemAlloc(vertexCount*3*sizeof(float)));
    mesh.texcoords = static_cast<float*>(MemAlloc(vertexCount*2*sizeof(float)));

    auto radiusAt = [&](float angle)
    {
        float c = cosf(angle);
        float s = sinf(angle);
        float rectangularScale = std::min(1.0f/std::max(0.08f, std::fabs(c)),
                                          1.0f/std::max(0.08f, std::fabs(s)));
        float irregularity = 0.965f + 0.025f*sinf(angle*3.0f + static_cast<float>(seed)*0.71f) +
                             0.012f*sinf(angle*7.0f + static_cast<float>(seed)*1.19f);
        return rectangularScale*irregularity;
    };

    int vertex = 0;
    auto writeVertex = [&](float x, float z)
    {
        mesh.vertices[vertex*3] = x;
        mesh.vertices[vertex*3 + 1] = 0.0f;
        mesh.vertices[vertex*3 + 2] = z;
        mesh.normals[vertex*3] = 0.0f;
        mesh.normals[vertex*3 + 1] = 1.0f;
        mesh.normals[vertex*3 + 2] = 0.0f;
        mesh.texcoords[vertex*2] = x/width + 0.5f;
        mesh.texcoords[vertex*2 + 1] = z/length + 0.5f;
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

        // Reverse winding so the upward-facing triangles are visible from the air.
        writeVertex(0.0f, 0.0f);
        writeVertex(x1, z1);
        writeVertex(x0, z0);
    }

    UploadMesh(&mesh, false);
    Model model = LoadModelFromMesh(mesh);
    SetMaterialTexture(&model.materials[0], MATERIAL_MAP_DIFFUSE, texture);
    return model;
}



void UnloadTerrainVisuals(TerrainVisuals& terrain)
{
    if (!terrain.loaded) return;

    UnloadModel(terrain.grassModel);
    UnloadModel(terrain.runwayModel);
    UnloadModel(terrain.hedgeModel);
    for (int i = 0; i < BuildingModelCount; ++i)
    {
        if (terrain.buildingModels[i].meshCount > 0) UnloadModel(terrain.buildingModels[i]);
        terrain.buildingModels[i] = {};
    }
    for (Model& chunk : terrain.clutterChunks) UnloadModel(chunk);
    terrain.clutterChunks.clear();
    for (GroundPatch& patch : terrain.patches)
    {
        UnloadModel(patch.model);
        UnloadTexture(patch.texture);
    }
    terrain.patches.clear();

    UnloadTexture(terrain.grassTexture);
    UnloadTexture(terrain.soilTexture);
    UnloadTexture(terrain.runwayTexture);
    terrain.loaded = false;
}



// Camera-centred gradient sky dome, drawn in the default shader before the
// lit world pass. Vertex colours carry the whole atmosphere model: deep
// zenith blue melting through mid-day blue into a warm horizon haze, with a
// subtle warm bloom on the sun's side of the sky and a ground-haze band below
// the horizon so terrain fog has something seamless to dissolve into.
// ---------------------------------------------------------------------------
// Sun shadow mapping. A single orthographic depth pass follows the camera in
// light space; the world shader reprojects fragments into it and PCF-filters
// the compare. Caster selection lives in the frame loops: terrain tiles,
// buildings and vehicles repay their cost, scatter geometry does not.
// ---------------------------------------------------------------------------

struct SunShadowState
{
    unsigned int fbo = 0;
    unsigned int depthTexId = 0;
    unsigned int colorTexId = 0;
    int resolution = 2048;
    float extent = 260.0f;      // half-width of the ortho box in metres
    bool ready = false;
    Matrix lightVP = MatrixIdentity();
    Matrix savedProjection = MatrixIdentity();
    Matrix savedModelview = MatrixIdentity();
    Shader depthShader = {};
    int locShadowMap = -1;
    int locLightVP = -1;
    int locShadowActive = -1;
    int locShadowTexel = -1;
    Shader boundWorldShader = {};
};

SunShadowState& GetSunShadows()
{
    static SunShadowState state;
    return state;
}

void InitSunShadows()
{
    SunShadowState& shadows = GetSunShadows();
    if (shadows.ready) return;

    shadows.fbo = rlLoadFramebuffer();
    if (shadows.fbo == 0) return;
    rlEnableFramebuffer(shadows.fbo);

    // Depth attachment: the texture the world shader samples. Nearest-filtered
    // — the PCF kernel in the fragment shader does the softening by hand.
    shadows.depthTexId = rlLoadTextureDepth(shadows.resolution, shadows.resolution, false);
    rlFramebufferAttach(shadows.fbo, shadows.depthTexId, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0);

    // A small colour attachment keeps the framebuffer complete on drivers
    // that dislike depth-only targets; the depth pass writes nothing to it.
    shadows.colorTexId = rlLoadTexture(nullptr, shadows.resolution, shadows.resolution, RL_PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, 1);
    rlFramebufferAttach(shadows.fbo, shadows.colorTexId, RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_TEXTURE2D, 0);

    bool complete = rlFramebufferComplete(shadows.fbo);
    rlDisableFramebuffer();

    shadows.depthShader = LoadShader(AppRelativePath("assets/shaders/shadow_depth.vs").c_str(), AppRelativePath("assets/shaders/shadow_depth.fs").c_str());
    shadows.ready = complete && shadows.depthShader.id > 0;
    if (!shadows.ready) TraceLog(LOG_WARNING, "SUNSHADOW: framebuffer incomplete or shader missing — shadows disabled");
}

// Begin the depth pass. The caller draws every caster between this and
// SunShadowsEnd — anything drawn here exists only in the depth texture.
void SunShadowsBegin(Vector3 cameraPosition, Vector3 sunDirection)
{
    SunShadowState& shadows = GetSunShadows();
    if (!shadows.ready) return;

    // Light frame: eye sits up-sun of the camera focus, looking down-sun.
    // The focus is texel-snapped in light space so the shadow texels do not
    // crawl as the camera moves — the difference between a steady shadow and
    // a shimmering one.
    Matrix view0 = MatrixLookAt(Vector3Add(cameraPosition, Vector3Scale(sunDirection, 420.0f)),
                                cameraPosition, {0.0f, 1.0f, 0.0f});
    // Transform the focus into light view space, snap its xy to texel grid,
    // and lift the snapped point back to world for the final eye placement.
    Vector3 focusLS = Vector3Transform(cameraPosition, view0);
    float texelWorld = (2.0f*shadows.extent)/static_cast<float>(shadows.resolution);
    focusLS.x = floorf(focusLS.x/texelWorld + 0.5f)*texelWorld;
    focusLS.y = floorf(focusLS.y/texelWorld + 0.5f)*texelWorld;
    Matrix invView = MatrixInvert(view0);
    Vector3 focus = Vector3Transform(focusLS, invView);

    Vector3 eye = Vector3Add(focus, Vector3Scale(sunDirection, 420.0f));
    Vector3 up = {0.0f, 1.0f, 0.0f};
    Matrix view = MatrixLookAt(eye, focus, up);
    float nearPlane = 30.0f;
    float farPlane = 900.0f;
    Matrix proj = MatrixOrtho(-shadows.extent, shadows.extent, -shadows.extent, shadows.extent, nearPlane, farPlane);
    // Same composition order rlgl uses for its own mvp — lightVP transforms
    // world positions into the light's clip frame in the fragment shader.
    shadows.lightVP = MatrixMultiply(view, proj);

    rlEnableFramebuffer(shadows.fbo);
    rlViewport(0, 0, shadows.resolution, shadows.resolution);
    rlClearScreenBuffers();

    // Direct matrix set/restore rather than the rlgl matrix stack: the stack
    // is shared with every rlPushMatrix inside the casters themselves, and
    // underflowing it poisons the main pass. Saving and replacing the two
    // matrices outright is immune to anything the casters do.
    shadows.savedProjection = rlGetMatrixProjection();
    shadows.savedModelview = rlGetMatrixModelview();
    rlSetMatrixProjection(proj);
    rlSetMatrixModelview(view);

    rlEnableDepthTest();
    BeginShaderMode(shadows.depthShader);
}

void SunShadowsEnd()
{
    SunShadowState& shadows = GetSunShadows();
    if (!shadows.ready) return;
    EndShaderMode();
    rlSetMatrixProjection(shadows.savedProjection);
    rlSetMatrixModelview(shadows.savedModelview);
    rlDisableFramebuffer();
    rlViewport(0, 0, GetScreenWidth(), GetScreenHeight());
}

// Feed the depth texture and light transform into the world shader. Call once
// per frame before the world render — the fragment shader does the rest.
void SunShadowsApply(Shader worldShader)
{
    SunShadowState& shadows = GetSunShadows();
    if (!shadows.ready) return;
    if (shadows.boundWorldShader.id != worldShader.id)
    {
        shadows.locShadowMap = GetShaderLocation(worldShader, "shadowMap");
        shadows.locLightVP = GetShaderLocation(worldShader, "lightVP");
        shadows.locShadowActive = GetShaderLocation(worldShader, "shadowActive");
        shadows.locShadowTexel = GetShaderLocation(worldShader, "shadowTexel");
        shadows.boundWorldShader = worldShader;
    }
    float active = 1.0f;
    SetShaderValue(worldShader, shadows.locShadowActive, &active, SHADER_UNIFORM_FLOAT);
    SetShaderValueMatrix(worldShader, shadows.locLightVP, shadows.lightVP);
    float texel[2] = {1.0f/static_cast<float>(shadows.resolution), 1.0f/static_cast<float>(shadows.resolution)};
    SetShaderValue(worldShader, shadows.locShadowTexel, texel, SHADER_UNIFORM_VEC2);
    int unit = 4;
    SetShaderValue(worldShader, shadows.locShadowMap, &unit, SHADER_UNIFORM_INT);
}

// Bind the depth texture to its sampler slot. Must run after BeginShaderMode
// of the world pass — rlgl re-binds slot 0 itself, higher slots are ours.
void SunShadowsBindDepthTexture()
{
    SunShadowState& shadows = GetSunShadows();
    if (!shadows.ready) return;
    rlActiveTextureSlot(4);
    rlEnableTexture(shadows.depthTexId);
    rlActiveTextureSlot(0);
}

void SunShadowsClearActive(Shader worldShader)
{
    SunShadowState& shadows = GetSunShadows();
    float zero = 0.0f;
    int loc = GetShaderLocation(worldShader, "shadowActive");
    if (loc >= 0) SetShaderValue(worldShader, loc, &zero, SHADER_UNIFORM_FLOAT);
    (void)shadows;
}

Shader SunShadowDepthShader()
{
    return GetSunShadows().depthShader;
}

bool SunShadowsReady()
{
    return GetSunShadows().ready;
}

// Models draw with their own material shaders, ignoring BeginShaderMode —
// so the depth pass temporarily swaps terrain/building materials onto the
// depth shader and the world pass swaps them back. Immediate-mode geometry
// (cubes, cylinders) needs no help: it follows BeginShaderMode already.
void SetModelsShaderOverride(Model* models, int count, Shader shader)
{
    for (int i = 0; i < count; ++i)
    {
        if (models[i].meshCount <= 0 || !models[i].materials) continue;
        for (int m = 0; m < models[i].materialCount; ++m)
            models[i].materials[m].shader = shader;
    }
}

void SetTerrainDepthShaderOverride(TerrainVisuals& terrain, Shader shader)
{
    for (Model& tile : terrain.grassTiles)
    {
        if (tile.meshCount <= 0 || !tile.materials) continue;
        for (int m = 0; m < tile.materialCount; ++m) tile.materials[m].shader = shader;
    }
    SetModelsShaderOverride(terrain.buildingModels, BuildingModelCount, shader);
}

// Compact caster pass shared by both combat loops: the terrain skin plus
// whatever vehicles the caller lists. Depth-only — no textures, no lights.
void DrawTerrainCasterGeometry(const TerrainVisuals& terrain)
{
    if (!terrain.grassTiles.empty())
    {
        for (int t = 0; t < static_cast<int>(terrain.grassTiles.size()); ++t)
        {
            int tx = t%terrain.grassTileCount;
            int tz = t/terrain.grassTileCount;
            Vector3 tilePos = {
                -kWorldSize*0.5f + tx*terrain.grassTileSize,
                -0.12f,
                -kWorldSize*0.5f + tz*terrain.grassTileSize};
            DrawModel(terrain.grassTiles[t], tilePos, 1.0f, WHITE);
        }
    }
    else if (terrain.grassModel.meshCount > 0)
    {
        DrawModel(terrain.grassModel, {0.0f, -0.12f, 0.0f}, 1.0f, WHITE);
    }
}

// Deep-space dressing: a deterministic starfield that fades in with altitude,
// and the earth rendered as a vast shaded sphere far below — from a hundred
// kilometres up the curvature, the blue marble tones and the razor-thin
// glowing atmosphere limb are the whole vista.
void DrawStarfield(Vector3 cameraPosition, float spaceFade)
{
    if (spaceFade < 0.25f) return;
    float starAlpha = std::clamp((spaceFade - 0.25f)/0.5f, 0.0f, 1.0f);
    constexpr float radius = 19000.0f;
    rlDisableDepthTest();
    rlDisableDepthMask();
    rlDisableBackfaceCulling();
    rlBegin(RL_QUADS);
    unsigned starSeed = 1337u;
    // Deep-space density: fifteen hundred stars across the whole sphere —
    // below the horizon too, because up here there is no ground glow at all.
    for (int i = 0; i < 1500; ++i)
    {
        starSeed = starSeed*1664525u + 1013904223u;
        float u = static_cast<float>((starSeed >> 8)&0xFFFF)/65535.0f;
        starSeed = starSeed*1664525u + 1013904223u;
        float v = static_cast<float>((starSeed >> 8)&0xFFFF)/65535.0f;
        starSeed = starSeed*1664525u + 1013904223u;
        float w = static_cast<float>((starSeed >> 8)&0xFFFF)/65535.0f;
        starSeed = starSeed*1664525u + 1013904223u;
        float tint = static_cast<float>((starSeed >> 8)&0xFFFF)/65535.0f;
        float theta = u*2.0f*PI;
        // uniform sphere distribution
        float zc = v*2.0f - 1.0f;
        float xy = sqrtf(std::max(0.0f, 1.0f - zc*zc));
        Vector3 dir = {cosf(theta)*xy, zc, sinf(theta)*xy};
        Vector3 p = {cameraPosition.x + dir.x*radius, cameraPosition.y + dir.y*radius, cameraPosition.z + dir.z*radius};
        float brightness = 0.40f + w*0.60f;
        float size = (w > 0.94f ? 30.0f : (w > 0.78f ? 19.0f : 11.0f))*(1.0f + brightness*0.5f);
        unsigned char alpha = static_cast<unsigned char>(starAlpha*brightness*255.0f);
        // colour variety: most stars warm-white, some blue, a few amber
        unsigned char cr = 225, cg = 228, cb = 255;
        if (tint < 0.22f) { cr = 180; cg = 205; cb = 255; }        // blue-white
        else if (tint > 0.85f) { cr = 255; cg = 216; cb = 168; }   // amber
        // camera-facing billboard: the star sits on a sphere around the
        // camera, so the quad plane is perpendicular to its own radius
        Vector3 facing = dir;
        Vector3 rightU = SafeNormalize(Vector3CrossProduct(facing, {0.0f, 1.0f, 0.0f}), {1.0f, 0.0f, 0.0f});
        Vector3 upU = Vector3CrossProduct(rightU, facing);
        Vector3 right = {rightU.x*size, rightU.y*size, rightU.z*size};
        Vector3 up = {upU.x*size, upU.y*size, upU.z*size};
        rlColor4ub(cr, cg, cb, alpha);
        rlVertex3f(p.x - right.x - up.x, p.y - right.y - up.y, p.z - right.z - up.z);
        rlVertex3f(p.x + right.x - up.x, p.y + right.y - up.y, p.z + right.z - up.z);
        rlVertex3f(p.x + right.x + up.x, p.y + right.y + up.y, p.z + right.z + up.z);
        rlVertex3f(p.x - right.x + up.x, p.y - right.y + up.y, p.z - right.z + up.z);
    }
    rlEnd();
    rlEnableDepthMask();
    rlEnableDepthTest();
}

void DrawEarthBackdrop(Vector3 cameraPosition, Vector3 sunDirection)
{
    if (cameraPosition.y < 15000.0f) return;
    float visibility = std::clamp((cameraPosition.y - 15000.0f)/30000.0f, 0.0f, 1.0f);
    // The blue marble: a distinct sphere hanging in the blackness, placed in
    // a fixed sky direction like a celestial body rather than glued under the
    // camera — down-north at thirty-five degrees below the horizon, so a
    // pilot scanning the blackness finds it hanging there as a backdrop.
    // Sized to sit wholly inside the 45km far plane.
    Vector3 marbleDir = {0.0f, -0.05f, -0.999f};
    Vector3 earthCenter = {cameraPosition.x + marbleDir.x*36000.0f,
                           cameraPosition.y + marbleDir.y*36000.0f,
                           cameraPosition.z + marbleDir.z*36000.0f};
    float earthRadius = 4500.0f;
    // Drawn as a true depth-tested world object: the marble sits 31-40km out,
    // inside the 45km far plane, so the station, aircraft and terrain all
    // occlude it or fall behind it exactly as geometry dictates.
    rlEnableDepthTest();
    rlEnableDepthMask();
    rlDisableBackfaceCulling();
    int slices = 48;
    int stacks = 24;
    rlBegin(RL_TRIANGLES);
    for (int lat = 0; lat < stacks; ++lat)
    {
        float phi0 = (static_cast<float>(lat)/stacks)*PI;
        float phi1 = (static_cast<float>(lat + 1)/stacks)*PI;
        for (int lon = 0; lon < slices; ++lon)
        {
            float theta0 = (static_cast<float>(lon)/slices)*2.0f*PI;
            float theta1 = (static_cast<float>(lon + 1)/slices)*2.0f*PI;
            auto surf = [&](float phi, float theta) {
                Vector3 normal = {sinf(phi)*cosf(theta), cosf(phi), sinf(phi)*sinf(theta)};
                Vector3 point = {earthCenter.x + normal.x*earthRadius, earthCenter.y + normal.y*earthRadius, earthCenter.z + normal.z*earthRadius};
                return std::pair<Vector3, Vector3>(point, normal);
            };
            auto earthShade = [&](Vector3 normal) {
                // day-night terminator across the marble — blended with a
                // viewer-side fill so the marble never presents a pure black
                // night face to the only audience it has
                Vector3 marblePoint = {earthCenter.x + normal.x*earthRadius,
                                       earthCenter.y + normal.y*earthRadius,
                                       earthCenter.z + normal.z*earthRadius};
                Vector3 toCam = {cameraPosition.x - marblePoint.x,
                                 cameraPosition.y - marblePoint.y,
                                 cameraPosition.z - marblePoint.z};
                toCam = Vector3Normalize(toCam);
                float facing = Vector3DotProduct(normal, toCam);
                float sunAmt = std::clamp(Vector3DotProduct(normal, sunDirection)*1.5f + 0.06f, 0.0f, 1.0f);
                sunAmt = sunAmt*sunAmt*(3.0f - 2.0f*sunAmt);   // soft terminator
                float camFill = std::clamp(facing, 0.0f, 1.0f)*0.72f;
                sunAmt = std::max(sunAmt, camFill);
                // continents: layered trig noise, big shapes plus detail
                float n1 = sinf(normal.x*5.0f + 1.3f)*sinf(normal.z*4.2f + 0.6f)*sinf(normal.y*3.1f + 2.2f);
                float n2 = sinf(normal.x*13.0f)*sinf(normal.z*11.0f + 1.7f)*sinf(normal.y*8.0f + 0.4f);
                float land = n1*0.75f + n2*0.35f;
                Color day;
                if (land > 0.16f) day = {72, 132, 70, 255};         // continents: green-brown
                else if (land > 0.02f) day = {96, 142, 76, 255};    // coastal shelf
                else day = {38, 108, 196, 255};                     // open ocean — bright azure
                // polar ice by latitude
                if (fabsf(normal.y) > 0.86f) day = {228, 236, 242, 255};
                // cloud wisps: independent noise banding, bright white
                float cl = sinf(normal.x*7.5f + 4.0f)*sinf(normal.y*6.0f - normal.z*3.0f + 1.1f)*sinf(normal.z*9.5f + 2.8f);
                if (cl > 0.34f)
                {
                    float wisp = std::min(1.0f, (cl - 0.34f)*3.2f);
                    day.r = static_cast<unsigned char>(day.r + (235 - day.r)*wisp);
                    day.g = static_cast<unsigned char>(day.g + (238 - day.g)*wisp);
                    day.b = static_cast<unsigned char>(day.b + (245 - day.b)*wisp);
                }
                // night side falls to near-black with a whisper of earthshine
                float night = 0.03f;
                float lit = night + (1.0f - night)*sunAmt;
                Color col = {
                    static_cast<unsigned char>(day.r*lit*visibility),
                    static_cast<unsigned char>(day.g*lit*visibility),
                    static_cast<unsigned char>(day.b*lit*visibility), 255};
                // atmosphere limb: the thin blue rim that sells it as a planet
                float limb = std::clamp(1.0f - facing, 0.0f, 1.0f);
                limb = powf(limb, 3.5f)*sunAmt;
                col.r = static_cast<unsigned char>(std::min(255.0f, col.r + 70*limb*visibility));
                col.g = static_cast<unsigned char>(std::min(255.0f, col.g + 150*limb*visibility));
                col.b = static_cast<unsigned char>(std::min(255.0f, col.b + 255*limb*visibility));
                return col;
            };
            auto s00 = surf(phi0, theta0);
            auto s01 = surf(phi0, theta1);
            auto s10 = surf(phi1, theta0);
            auto s11 = surf(phi1, theta1);
            Color c00 = earthShade(s00.second); Color c01 = earthShade(s01.second);
            Color c10 = earthShade(s10.second); Color c11 = earthShade(s11.second);
            rlColor4ub(c00.r, c00.g, c00.b, 255); rlVertex3f(s00.first.x, s00.first.y, s00.first.z);
            rlColor4ub(c10.r, c10.g, c10.b, 255); rlVertex3f(s10.first.x, s10.first.y, s10.first.z);
            rlColor4ub(c11.r, c11.g, c11.b, 255); rlVertex3f(s11.first.x, s11.first.y, s11.first.z);
            rlColor4ub(c00.r, c00.g, c00.b, 255); rlVertex3f(s00.first.x, s00.first.y, s00.first.z);
            rlColor4ub(c11.r, c11.g, c11.b, 255); rlVertex3f(s11.first.x, s11.first.y, s11.first.z);
            rlColor4ub(c01.r, c01.g, c01.b, 255); rlVertex3f(s01.first.x, s01.first.y, s01.first.z);
        }
    }
    rlEnd();
    rlEnableDepthMask();
    rlEnableDepthTest();
}

void DrawSkyDome(Vector3 cameraPosition, Vector3 sunDirection)
{
    constexpr float radius = 20000.0f;
    constexpr int segments = 48;
    // Elevation rings in degrees, horizon at index 2. Denser bands near the
    // horizon where the gradient turns fastest.
    constexpr float bandDegrees[] = {-90.0f, -30.0f, -10.0f, -2.0f, 0.0f, 4.0f, 10.0f, 20.0f, 34.0f, 52.0f, 72.0f, 90.0f};
    constexpr int bandCount = sizeof(bandDegrees)/sizeof(bandDegrees[0]);

    auto lerpColor = [](Color a, Color b, float t) {
        return Color{
            static_cast<unsigned char>(a.r + (b.r - a.r)*t),
            static_cast<unsigned char>(a.g + (b.g - a.g)*t),
            static_cast<unsigned char>(a.b + (b.b - a.b)*t), 255};
    };
    // Key sky tones: pale warm haze at the horizon through summer blue to a
    // deep atmospheric zenith, plus the ground-haze band below the horizon.
    const Color groundHaze = {172, 168, 152, 255};
    const Color horizonHaze = {205, 206, 198, 255};
    const Color lowBlue = {156, 184, 216, 255};
    const Color midBlue = {96, 148, 205, 255};
    const Color zenithBlue = {42, 92, 168, 255};
    const Color sunWarm = {232, 199, 152, 255};

    float sunAzimuth = atan2f(sunDirection.x, sunDirection.z);

    // Orbital thin-air look: between three and eleven kilometres the sky
    // drains toward near-black, zenith first. The horizon keeps a narrow
    // electric-blue atmosphere rim even from the top of the drop — the
    // limb glow every capsule photograph shows.
    float spaceFade = std::clamp((cameraPosition.y - 2600.0f)/8500.0f, 0.0f, 1.0f);
    spaceFade = spaceFade*spaceFade*(3.0f - 2.0f*spaceFade);
    const Color spaceBlack = {4, 6, 12, 255};
    const Color limbGlow = {58, 130, 220, 255};

    auto bandColor = [&](int band, float azimuth) {
        float elev = bandDegrees[band];
        Color base;
        if (elev < 0.0f) base = lerpColor(horizonHaze, groundHaze, std::min(1.0f, -elev/10.0f));
        else if (elev < 10.0f) base = lerpColor(horizonHaze, lowBlue, elev/10.0f);
        else if (elev < 34.0f) base = lerpColor(lowBlue, midBlue, (elev - 10.0f)/24.0f);
        else base = lerpColor(midBlue, zenithBlue, std::min(1.0f, (elev - 34.0f)/48.0f));
        // Warm bloom around the sun's azimuth, strongest at the horizon and
        // gone by the zenith: dawn-or-evening warmth without a painted sun.
        float azDelta = azimuth - sunAzimuth;
        while (azDelta > PI) azDelta -= 2.0f*PI;
        while (azDelta < -PI) azDelta += 2.0f*PI;
        float sunAmt = cosf(azDelta)*0.5f + 0.5f;
        sunAmt = sunAmt*sunAmt;
        float heightFade = std::max(0.0f, 1.0f - std::fabs(elev)/42.0f);
        float warmth = sunAmt*heightFade*0.55f;
        Color sky = lerpColor(base, sunWarm, warmth);
        if (spaceFade > 0.001f)
        {
            // High elevations blacken almost completely; the horizon band
            // collapses into the thin glowing limb of the atmosphere.
            float elevationFade = std::clamp(0.35f + elev/38.0f, 0.0f, 1.0f);
            float blacken = spaceFade*elevationFade;
            sky = lerpColor(sky, spaceBlack, std::min(1.0f, blacken));
            float limbness = std::max(0.0f, 1.0f - std::fabs(elev - 1.0f)/3.2f);
            limbness = limbness*limbness*limbness;
            sky = lerpColor(sky, limbGlow, limbness*spaceFade*0.45f);
            // True space: below the limb there is no airlight at all — the
            // ground-haze bands die completely and only the earth itself
            // (drawn separately) fills the lower hemisphere.
            if (elev < 0.5f)
            {
                float underDeath = spaceFade*std::clamp((0.5f - elev)/4.0f, 0.0f, 1.0f);
                sky = lerpColor(sky, spaceBlack, std::min(1.0f, underDeath*1.35f));
            }
        }
        return sky;
    };

    rlDisableDepthTest();
    rlDisableDepthMask();
    rlDisableBackfaceCulling();
    for (int band = 0; band < bandCount - 1; ++band)
    {
        float elev0 = bandDegrees[band]*DEG2RAD;
        float elev1 = bandDegrees[band + 1]*DEG2RAD;
        float y0 = sinf(elev0)*radius;
        float y1 = sinf(elev1)*radius;
        float r0 = cosf(elev0)*radius;
        float r1 = cosf(elev1)*radius;
        rlBegin(RL_QUADS);
        for (int seg = 0; seg < segments; ++seg)
        {
            float az0 = static_cast<float>(seg)/segments*2.0f*PI;
            float az1 = static_cast<float>(seg + 1)/segments*2.0f*PI;
            Color c00 = bandColor(band, az0);
            Color c01 = bandColor(band, az1);
            Color c10 = bandColor(band + 1, az0);
            Color c11 = bandColor(band + 1, az1);
            Vector3 v00 = {cameraPosition.x + cosf(az0)*r0, cameraPosition.y + y0, cameraPosition.z + sinf(az0)*r0};
            Vector3 v01 = {cameraPosition.x + cosf(az1)*r0, cameraPosition.y + y0, cameraPosition.z + sinf(az1)*r0};
            Vector3 v10 = {cameraPosition.x + cosf(az0)*r1, cameraPosition.y + y1, cameraPosition.z + sinf(az0)*r1};
            Vector3 v11 = {cameraPosition.x + cosf(az1)*r1, cameraPosition.y + y1, cameraPosition.z + sinf(az1)*r1};
            rlColor4ub(c00.r, c00.g, c00.b, 255); rlVertex3f(v00.x, v00.y, v00.z);
            rlColor4ub(c01.r, c01.g, c01.b, 255); rlVertex3f(v01.x, v01.y, v01.z);
            rlColor4ub(c11.r, c11.g, c11.b, 255); rlVertex3f(v11.x, v11.y, v11.z);
            rlColor4ub(c10.r, c10.g, c10.b, 255); rlVertex3f(v10.x, v10.y, v10.z);
        }
        rlEnd();
    }

    // Sun disc: a burning white-gold core inside layered amber halos, drawn
    // as camera-facing fans on the dome shell. The core is pure hot white so
    // the bloom pass picks it up and the sun genuinely glows.
    {
        Vector3 sunPos = {cameraPosition.x + sunDirection.x*radius*0.96f,
                          cameraPosition.y + sunDirection.y*radius*0.96f,
                          cameraPosition.z + sunDirection.z*radius*0.96f};
        // Camera-facing basis: the dome is camera-centred so the direction
        // back toward the camera is simply -sunDirection.
        Vector3 facing = {-sunDirection.x, -sunDirection.y, -sunDirection.z};
        Vector3 side = SafeNormalize(Vector3{facing.z, 0.0f, -facing.x}, {1.0f, 0.0f, 0.0f});
        Vector3 up = Vector3CrossProduct(side, facing);
        up = Vector3Normalize(up);
        rlDisableDepthMask();
        struct SunLayer { float size; unsigned char r, g, b, a; };
        const SunLayer layers[] = {
            {5200.0f, 255, 196, 120, 26},   // vast amber haze
            {2600.0f, 255, 214, 150, 44},   // warm corona
            {1150.0f, 255, 232, 190, 90},   // inner glow
            {480.0f,  255, 248, 228, 230},  // burning core
        };
        rlBegin(RL_QUADS);
        for (const SunLayer& layer : layers)
        {
            float hs = layer.size*0.5f;
            Vector3 c00 = {sunPos.x - side.x*hs - up.x*hs, sunPos.y - side.y*hs - up.y*hs, sunPos.z - side.z*hs - up.z*hs};
            Vector3 c01 = {sunPos.x + side.x*hs - up.x*hs, sunPos.y + side.y*hs - up.y*hs, sunPos.z + side.z*hs - up.z*hs};
            Vector3 c10 = {sunPos.x + side.x*hs + up.x*hs, sunPos.y + side.y*hs + up.y*hs, sunPos.z + side.z*hs + up.z*hs};
            Vector3 c11 = {sunPos.x - side.x*hs + up.x*hs, sunPos.y - side.y*hs + up.y*hs, sunPos.z - side.z*hs + up.z*hs};
            rlColor4ub(layer.r, layer.g, layer.b, layer.a);
            rlVertex3f(c00.x, c00.y, c00.z);
            rlVertex3f(c01.x, c01.y, c01.z);
            rlVertex3f(c10.x, c10.y, c10.z);
            rlVertex3f(c11.x, c11.y, c11.z);
        }
        rlEnd();
        rlEnableDepthMask();
    }
    rlEnableBackfaceCulling();
    rlEnableDepthMask();
    float spaceFadeForStars = std::clamp((cameraPosition.y - 2600.0f)/8500.0f, 0.0f, 1.0f);
    DrawStarfield(cameraPosition, spaceFadeForStars);
    DrawEarthBackdrop(cameraPosition, sunDirection);
    rlEnableDepthTest();
}



// Persistent battle damage for a scarred airfield: scorch rings on the
// apron, flickering fires, and columns of drifting smoke whose density tracks
// structural HP. Positions are deterministic per airfield so the scars stay
// put frame to frame; only the flames and smoke breathe.
void DrawAirfieldDamage(const Airfield& field, float time)
{
    if (field.maxHp <= 0.0f) return;
    float damage = 1.0f - std::clamp(field.hp/field.maxHp, 0.0f, 1.0f);
    if (damage < 0.03f) return;

    auto hash01 = [](int seed) {
        unsigned h = static_cast<unsigned>(seed)*2654435761u;
        h ^= h >> 13;
        h *= 2246822519u;
        return static_cast<float>((h >> 8) & 0xFFFF)/65535.0f;
    };
    int seedBase = static_cast<int>(field.position.x*7 + field.position.z*13) & 0xFFFF;
    bool station = field.position.y > 100.0f;
    float surfaceY = station ? field.position.y : 0.0f;
    auto damagePosition = [&](int seed)
    {
        if (station)
        {
            // Station scars belong on the flight deck, not on the ground one
            // hundred kilometres below. Keep them inside the actual rectangle
            // rather than using the circular ground-airfield radius.
            float x = (hash01(seed) - 0.5f)*kStationDeckWidth*0.78f;
            float z = (hash01(seed + 19) - 0.5f)*kStationDeckLength*0.78f;
            return Vector3{field.position.x + x, surfaceY, field.position.z + z};
        }
        float angle = hash01(seed)*2.0f*PI;
        float dist = hash01(seed + 5)*field.radius*0.55f;
        return Vector3{field.position.x + cosf(angle)*dist, surfaceY, field.position.z + sinf(angle)*dist};
    };

    // Scorch rings: flattened dark cylinders bleeding into the apron.
    int scorchCount = 2 + static_cast<int>(damage*4.0f);
    rlDisableDepthMask();
    for (int i = 0; i < scorchCount; ++i)
    {
        Vector3 scorch = damagePosition(seedBase + i*31);
        scorch.y += 0.10f + i*0.012f;
        float scorchRadius = 9.0f + hash01(seedBase + i*17)*16.0f + damage*12.0f;
        unsigned char alpha = static_cast<unsigned char>(std::min(170.0f, 60.0f + damage*130.0f));
        DrawCylinder(scorch, scorchRadius, scorchRadius*0.82f, 0.10f, 14, Color{22, 19, 16, alpha});
    }

    // Fires: flickering orange cores inside brighter flame envelopes, one per
    // scorch while damage is moderate, more when the field is burning down.
    int fireCount = static_cast<int>(damage*scorchCount + 0.5f);
    for (int i = 0; i < fireCount; ++i)
    {
        Vector3 base = damagePosition(seedBase + i*31);
        float flicker = 0.72f + 0.28f*sinf(time*(9.0f + i*1.7f) + i*2.3f);
        float flame = (1.6f + damage*2.6f)*flicker;
        DrawSphere(base + Vector3{0.0f, flame*0.8f, 0.0f}, flame*1.35f, Color{255, 120, 30, 90});
        DrawSphere(base + Vector3{0.0f, flame*0.6f, 0.0f}, flame*0.72f, Color{255, 190, 60, 150});
        DrawSphere(base + Vector3{0.0f, flame*0.45f, 0.0f}, flame*0.38f, Color{255, 236, 170, 200});
    }

    // Smoke columns: stacked spheres climbing and drifting downwind, born at
    // the fires, thickening as the structure collapses. Drawn after the fires
    // so the plumes read as their exhaust.
    int columnCount = 1 + static_cast<int>(damage*3.0f);
    for (int c = 0; c < columnCount; ++c)
    {
        Vector3 base = damagePosition(seedBase + c*31);
        float plumeHeight = (30.0f + damage*90.0f)*(field.destroyed ? 1.5f : 1.0f);
        int puffs = 9;
        for (int p = 0; p < puffs; ++p)
        {
            float t = static_cast<float>(p)/(puffs - 1);
            // Each puff loops slowly upward: the column breathes rather than
            // sitting as a static stack of balls.
            float cycle = fmodf(time*0.09f + t + c*0.37f, 1.0f);
            float height = cycle*plumeHeight + 4.0f;
            float drift = cycle*cycle*(22.0f + damage*18.0f);
            float spread = 3.0f + cycle*(14.0f + damage*10.0f);
            unsigned char alpha = static_cast<unsigned char>((1.0f - cycle)*(70.0f + damage*90.0f));
            Vector3 puffPos = base + Vector3{drift*0.8f, height, -drift*0.45f};
            Color smokeColor = cycle < 0.25f
                ? Color{70, 60, 52, alpha}
                : Color{52, 50, 48, alpha};
            DrawSphere(puffPos, spread, smokeColor);
        }
    }
    rlEnableDepthMask();
}




// Period Northern-European trees. The old renderer made every plant the same
// cone-on-a-stick pine; the 1940s battlefield reads instead as oak and beech
// hedgerow trees, pale birch, and only occasional managed conifer stands.
// Geometry is level-of-detail aware: nearby trees receive trunks, branches
// and asymmetric multi-blob crowns, while distant trees collapse to a cheap
// silhouette so six hundred trees do not cost thousands of draw calls.
static unsigned TreeDetailHash(unsigned seed)
{
    seed ^= seed >> 16;
    seed *= 0x7feb352du;
    seed ^= seed >> 15;
    seed *= 0x846ca68bu;
    seed ^= seed >> 16;
    return seed;
}

static float TreeJitter(unsigned& state, float lo, float hi)
{
    state = state*1664525u + 1013904223u;
    float r = static_cast<float>((state >> 8)&0xFFFF)/65535.0f;
    return lo + (hi - lo)*r;
}

static Color TreeLeafTone(int species, unsigned& state)
{
    float shade = TreeJitter(state, 0.82f, 1.14f);
    Color base;
    switch (species)
    {
        case 1: base = {49, 92, 39, 255}; break;    // beech: lighter, slightly yellow-green
        case 2: base = {72, 108, 45, 255}; break;   // birch: pale spring green
        case 3: base = {28, 66, 43, 255}; break;    // fir/spruce: blue-dark green
        default: base = {39, 78, 34, 255}; break;   // oak: deep broadleaf green
    }
    base.r = static_cast<unsigned char>(std::min(255.0f, base.r*shade));
    base.g = static_cast<unsigned char>(std::min(255.0f, base.g*shade));
    base.b = static_cast<unsigned char>(std::min(255.0f, base.b*shade));
    return base;
}

static void DrawEuropeanTree(const Tree& tree)
{
    unsigned state = TreeDetailHash(tree.seed != 0 ? tree.seed :
        static_cast<unsigned>(static_cast<int>(tree.position.x*13.0f) ^ static_cast<int>(tree.position.z*71.0f)));
    float dx = tree.position.x - g_cameraPosition.x;
    float dz = tree.position.z - g_cameraPosition.z;
    float dist2 = dx*dx + dz*dz;
    bool detailed = dist2 < 850.0f*850.0f;
    float cullDist = g_cameraPosition.y > 500.0f ? 6500.0f : 2600.0f;
    if (dist2 > cullDist*cullDist) return;

    Vector3 base = tree.position;
    float height = tree.height;
    Color bark = tree.species == 2 ? Color{154, 146, 124, 255} : Color{78, 55, 36, 255};
    Color barkDark = tree.species == 2 ? Color{88, 82, 70, 255} : Color{48, 34, 24, 255};
    Color leaf = TreeLeafTone(tree.species, state);
    Color leafDark = {
        static_cast<unsigned char>(leaf.r*0.72f),
        static_cast<unsigned char>(leaf.g*0.72f),
        static_cast<unsigned char>(leaf.b*0.72f), 255};

    if (tree.species == 3)
    {
        float trunkH = height*0.34f;
        DrawCylinder({base.x, base.y + trunkH*0.5f, base.z}, 0.17f, 0.29f, trunkH, 6, barkDark);
        int layers = detailed ? 4 : 2;
        for (int layer = 0; layer < layers; ++layer)
        {
            float t = static_cast<float>(layer)/std::max(1, layers - 1);
            float centreY = base.y + height*(0.34f + t*0.48f);
            float coneH = height*(detailed ? 0.30f : 0.48f)*(1.0f - t*0.16f);
            float radius = height*(0.23f - t*0.105f)*TreeJitter(state, 0.92f, 1.08f);
            Color tone = (layer%2 == 0) ? leaf : leafDark;
            DrawCylinder({base.x, centreY, base.z}, 0.02f, radius, coneH, detailed ? 8 : 6, tone);
        }
        return;
    }

    float trunkH = height*(tree.species == 2 ? 0.46f : 0.40f);
    float trunkRadius = height*0.018f + 0.12f;
    DrawCylinder({base.x, base.y + trunkH*0.5f, base.z}, trunkRadius*0.72f, trunkRadius, trunkH, detailed ? 7 : 5, bark);

    float crownY = base.y + height*(tree.species == 2 ? 0.67f : 0.64f);
    float crownR = height*(tree.species == 2 ? 0.22f : 0.27f);
    if (!detailed)
    {
        DrawSphere({base.x, crownY, base.z}, crownR*1.15f, leaf);
        return;
    }

    // Branching scaffold: three limbs leaning into the crown. These are cheap
    // cylinders but they break the perfectly vertical toy-tree silhouette.
    for (int branch = 0; branch < 3; ++branch)
    {
        float angle = TreeJitter(state, 0.0f, 2.0f*PI) + branch*2.05f;
        float reach = crownR*TreeJitter(state, 0.28f, 0.52f);
        Vector3 a = {base.x, base.y + trunkH*TreeJitter(state, 0.72f, 0.92f), base.z};
        Vector3 b = {base.x + cosf(angle)*reach, crownY - crownR*0.18f, base.z + sinf(angle)*reach};
        DrawCylinderEx(a, b, trunkRadius*0.30f, trunkRadius*0.18f, 5, barkDark);
    }

    // Broadleaf crowns are not cones: overlapping uneven leaf masses with a
    // high crown centre, shaded underside and small gaps in the silhouette.
    int blobs = tree.species == 0 ? 5 : 4;
    for (int blob = 0; blob < blobs; ++blob)
    {
        float angle = blob*2.399963f + TreeJitter(state, -0.35f, 0.35f);
        float radial = blob == 0 ? 0.0f : crownR*TreeJitter(state, 0.28f, 0.58f);
        float by = crownY + (blob == 0 ? crownR*0.18f : TreeJitter(state, -0.20f, 0.24f)*crownR);
        Vector3 centre = {base.x + cosf(angle)*radial, by, base.z + sinf(angle)*radial};
        float radius = crownR*TreeJitter(state, 0.72f, 1.02f);
        Color tone = blob%3 == 0 ? leafDark : TreeLeafTone(tree.species, state);
        DrawSphere(centre, radius, tone);
    }

    // Birch foliage is lighter and more open; a small upper tuft keeps its
    // narrow silhouette recognisable instead of turning it into another oak.
    if (tree.species == 2)
    {
        DrawSphere({base.x, crownY + crownR*0.42f, base.z}, crownR*0.64f, TreeLeafTone(2, state));
    }
}


// Dirt lanes conforming to the heightfield. They are drawn as short chained
// ribbons rather than flat planes, so wheel tracks climb and fall with the
// pasture instead of slicing through hills. The routes deliberately link
// farms, villages and strips in the loose, slightly crooked network visible
// in period reconnaissance photographs rather than a modern road grid.
static void DrawTerrainRibbon(const std::vector<Vector2>& points, float width, Color color, float lift)
{
    if (points.size() < 2) return;
    auto roadPoint = [&](Vector2 centre, Vector2 normal, float side) {
        float x = centre.x + normal.x*side*width*0.5f;
        float z = centre.y + normal.y*side*width*0.5f;
        return Vector3{x, TerrainHeight(x, z) + lift, z};
    };
    for (size_t i = 0; i + 1 < points.size(); ++i)
    {
        Vector2 a = points[i];
        Vector2 b = points[i + 1];
        float dx = b.x - a.x;
        float dz = b.y - a.y;
        float len = sqrtf(dx*dx + dz*dz);
        if (len < 1.0f) continue;
        Vector2 normal = {dz/len, -dx/len};
        int steps = std::max(1, static_cast<int>(ceilf(len/28.0f)));
        for (int step = 0; step < steps; ++step)
        {
            float t0 = static_cast<float>(step)/steps;
            float t1 = static_cast<float>(step + 1)/steps;
            Vector2 c0 = {a.x + dx*t0, a.y + dz*t0};
            Vector2 c1 = {a.x + dx*t1, a.y + dz*t1};
            Vector3 l0 = roadPoint(c0, normal, -1.0f);
            Vector3 r0 = roadPoint(c0, normal, 1.0f);
            Vector3 l1 = roadPoint(c1, normal, -1.0f);
            Vector3 r1 = roadPoint(c1, normal, 1.0f);
            DrawQuad3D(l0, r0, r1, l1, color);
        }
    }
}

static void DrawCountryLanes()
{
    static const std::vector<std::vector<Vector2>> lanes = {
        {{0.0f, 250.0f}, {-620.0f, -320.0f}, {-1420.0f, -1180.0f}, {-2620.0f, -2460.0f}, {-4200.0f, -3600.0f}},
        {{0.0f, 250.0f}, {880.0f, -680.0f}, {2380.0f, -2260.0f}, {3760.0f, -4480.0f}, {4800.0f, -6800.0f}},
        {{-4200.0f, -3600.0f}, {-5480.0f, -2180.0f}, {-6800.0f, -5200.0f}, {-7600.0f, 5200.0f}},
        {{4800.0f, -6800.0f}, {5940.0f, -3620.0f}, {7200.0f, 6400.0f}, {8100.0f, 3200.0f}},
        {{-1600.0f, 9400.0f}, {-880.0f, 7200.0f}, {300.0f, 11200.0f}, {1420.0f, 7280.0f}, {2400.0f, -10800.0f}},
        {{-14500.0f, -8200.0f}, {-10500.0f, -6000.0f}, {-6800.0f, -5200.0f}},
        {{13600.0f, 11800.0f}, {10800.0f, 9000.0f}, {8100.0f, 3200.0f}},
        {{-7600.0f, 5200.0f}, {-5200.0f, 7600.0f}, {-1600.0f, 9400.0f}},
    };
    Color packedEarth = {104, 82, 56, 232};
    Color wheelRut = {65, 52, 39, 190};
    for (const auto& lane : lanes)
    {
        DrawTerrainRibbon(lane, 5.4f, packedEarth, 0.055f);
        // Paired darker wheel lines make the lane read as used farmland
        // rather than a fresh paved strip. Slightly narrower and higher.
        for (float side : {-1.0f, 1.0f})
        {
            std::vector<Vector2> rut;
            rut.reserve(lane.size());
            for (size_t i = 0; i < lane.size(); ++i)
            {
                Vector2 tangent;
                if (i + 1 < lane.size()) tangent = {lane[i + 1].x - lane[i].x, lane[i + 1].y - lane[i].y};
                else tangent = {lane[i].x - lane[i - 1].x, lane[i].y - lane[i - 1].y};
                float len = sqrtf(tangent.x*tangent.x + tangent.y*tangent.y);
                if (len < 0.01f) { rut.push_back(lane[i]); continue; }
                Vector2 normal = {tangent.y/len, -tangent.x/len};
                rut.push_back({lane[i].x + normal.x*side*1.45f, lane[i].y + normal.y*side*1.45f});
            }
            DrawTerrainRibbon(rut, 0.58f, wheelRut, 0.073f);
        }
    }
}

void DrawTerrain(const std::vector<Tree>& trees, const TerrainVisuals& terrain, bool includeBuildings)
{
    if (terrain.loaded)
    {
        if (!terrain.grassTiles.empty())
        {
            rlDisableBackfaceCulling();
            for (int t = 0; t < static_cast<int>(terrain.grassTiles.size()); ++t)
            {
                int tx = t%terrain.grassTileCount;
                int tz = t/terrain.grassTileCount;
                Vector3 tilePos = {-kWorldSize*0.5f + tx*terrain.grassTileSize, -0.12f,
                                   -kWorldSize*0.5f + tz*terrain.grassTileSize};
                DrawModel(terrain.grassTiles[t], tilePos, 1.0f, Color{232, 226, 208, 255});
            }
            rlEnableBackfaceCulling();
        }
        else
        {
            DrawModel(terrain.grassModel, {0.0f, -0.12f, 0.0f}, 1.0f, Color{232, 226, 208, 255});
        }

        // Field patches are authored for viewing from altitude: seen from
        // ground level they read as giant flat blotches that bury the real
        // grass texture. Fade them out as the camera descends.
        float patchAlpha = 1.0f;
        if (g_cameraPosition.y < 90.0f)
        {
            patchAlpha = std::max(0.0f, (g_cameraPosition.y - 14.0f)/76.0f);
        }
        for (const GroundPatch& patch : terrain.patches)
        {
            Color tint = patch.tint;
            tint.a = (unsigned char)(tint.a*patchAlpha);
            if (tint.a > 3)
            {
                DrawModelEx(patch.model, patch.position, {0.0f, 1.0f, 0.0f}, patch.rotation, {1.0f, 1.0f, 1.0f}, tint);
            }
        }

        for (const HedgeRow& hedge : terrain.hedgerows)
        {
            unsigned hh = static_cast<unsigned>(static_cast<int>(hedge.position.x*17.0f) ^ static_cast<int>(hedge.position.z*31.0f));
            float height = 0.92f + static_cast<float>(hh%37)/36.0f*0.48f;
            float width = 1.05f + static_cast<float>((hh>>6)%23)/22.0f*0.42f;
            float baseY = TerrainHeight(hedge.position.x, hedge.position.z);
            Vector3 hp = {hedge.position.x, baseY + height*0.5f - 0.03f, hedge.position.z};
            // Bocage is not a trimmed garden hedge: a low earth bank carries a
            // thick, uneven green boundary line. The low bank reads at ground
            // level and the darker crown remains visible from the air.
            DrawModelEx(terrain.hedgeModel, {hp.x, baseY + 0.16f, hp.z}, {0.0f, 1.0f, 0.0f},
                        hedge.rotation, {width*1.15f, 0.32f, hedge.length}, {82, 64, 42, 255});
            unsigned char green = static_cast<unsigned char>(58 + (hh>>11)%24);
            DrawModelEx(terrain.hedgeModel, hp, {0.0f, 1.0f, 0.0f},
                        hedge.rotation, {width, height, hedge.length}, {24, green, 28, 255});
        }

        float groundOff = 0.0f;
        float groundOn = 1.0f;
        if (g_locGroundAdjust >= 0) SetShaderValue(g_worldShader, g_locGroundAdjust, &groundOff, SHADER_UNIFORM_FLOAT);
        DrawCountryLanes();
        if (g_locGroundAdjust >= 0) SetShaderValue(g_worldShader, g_locGroundAdjust, &groundOn, SHADER_UNIFORM_FLOAT);
        // 2030+ era: the strips are gone — both sides operate from levitating
        // stations, so the concrete never existed. Everything else stays.
        bool spaceEra = (gAirfields != nullptr) && !gAirfields->empty() && (*gAirfields)[0].position.y > 100.0f;
        if (g_locGroundAdjust >= 0) SetShaderValue(g_worldShader, g_locGroundAdjust, &groundOff, SHADER_UNIFORM_FLOAT);
        if (!spaceEra)
        DrawModel(terrain.runwayModel, {0.0f, -0.025f, 250.0f}, 1.0f, Color{190, 190, 184, 255});
        // Three dispersal strips give the enlarged air war meaningful distant
        // airfield targets instead of one lone runway in an empty plain.
        if (!spaceEra)
        {
        DrawModelEx(terrain.runwayModel, {-6800.0f, -0.025f, -5200.0f}, {0.0f, 1.0f, 0.0f}, 28.0f,
                    {1.0f, 1.0f, 1.0f}, {176, 176, 168, 255});
        DrawModelEx(terrain.runwayModel, {7200.0f, -0.025f, 6400.0f}, {0.0f, 1.0f, 0.0f}, -42.0f,
                    {1.0f, 1.0f, 1.0f}, {176, 176, 168, 255});
        DrawModelEx(terrain.runwayModel, {300.0f, -0.025f, 11200.0f}, {0.0f, 1.0f, 0.0f}, 8.0f,
                    {1.0f, 1.0f, 1.0f}, {176, 176, 168, 255});
        }
        if (g_locGroundAdjust >= 0) SetShaderValue(g_worldShader, g_locGroundAdjust, &groundOn, SHADER_UNIFORM_FLOAT);

        // Lakes: flat water discs sitting partway down their analytic basins.
        // The basin wall pierces the surface all the way round, so the
        // shoreline is exact by construction — the same field the physics
        // uses. Water skips the pasture toning; depth-write stays on so the
        // near-opaque surface occludes correctly, and the world shader's
        // Blinn specular throws real sun glitter across it for free.
        if (g_locGroundAdjust >= 0) SetShaderValue(g_worldShader, g_locGroundAdjust, &groundOff, SHADER_UNIFORM_FLOAT);
        for (int li = 0; li < GetLakeCount(); ++li)
        {
            const LakeInfo* lake = GetLake(li);
            if (!lake) continue;
            float waterY = LakeWaterLevel(li);
            // Ripple-ringed shore water: a broad deep disc plus a slacker
            // bright rim shelf so the edge reads shallow.
            // Deep green-blue water: dark enough that the sun glitter reads as
            // sparkle against depth rather than one uniform pale sheet, and a
            // murkier shallow shelf toward the rim.
            DrawCylinder({lake->x, waterY - 0.15f, lake->z}, lake->radius*1.02f, lake->radius*1.02f, 0.3f, 40, {16, 42, 54, 216});
            // Shallow shelf sits a whisper higher so the coplanar tops never z-fight.
            DrawCylinder({lake->x, waterY - 0.03f, lake->z}, lake->radius*0.72f, lake->radius*0.72f, 0.12f, 36, {24, 58, 68, 186});
        }
        if (g_locGroundAdjust >= 0) SetShaderValue(g_worldShader, g_locGroundAdjust, &groundOn, SHADER_UNIFORM_FLOAT);

        if (includeBuildings)
        {
            for (const BuildingInstance& building : terrain.buildings)
            {
                int type = std::clamp(building.type, 0, BuildingModelCount - 1);
                const Model& model = terrain.buildingModels[type];
                if (model.meshCount > 0)
                {
                    DrawModelEx(model, building.position, {0.0f, 1.0f, 0.0f}, building.yaw,
                                {building.size.x, building.size.y, building.size.z}, building.tint);
                }
                else
                {
                    DrawCubeV(building.position + Vector3{0.0f, building.size.y*0.5f, 0.0f},
                              {building.size.x, building.size.y, building.size.z}, building.tint);
                }
            }
        }

        // Ground-detail clutter: grass blades, pebbles and clods as real
        // geometry, tiled around the camera out to ~110m. Beyond that the
        // texture carries the look; inside that radius the eye gets true
        // granularity that no texture filtering can wash out.
        if (!terrain.clutterChunks.empty() && g_cameraPosition.y < 140.0f)
        {
            float chunk = terrain.clutterChunkSize;
            float radius = 110.0f;
            int cx0 = static_cast<int>(floorf((g_cameraPosition.x - radius)/chunk));
            int cx1 = static_cast<int>(floorf((g_cameraPosition.x + radius)/chunk));
            int cz0 = static_cast<int>(floorf((g_cameraPosition.z - radius)/chunk));
            int cz1 = static_cast<int>(floorf((g_cameraPosition.z + radius)/chunk));
            rlDisableBackfaceCulling();
            for (int cx = cx0; cx <= cx1; ++cx)
            {
                for (int cz = cz0; cz <= cz1; ++cz)
                {
                    float wx = (cx + 0.5f)*chunk;
                    float wz = (cz + 0.5f)*chunk;
                    float dx = wx - g_cameraPosition.x;
                    float dz = wz - g_cameraPosition.z;
                    if (dx*dx + dz*dz > radius*radius) continue;
                    unsigned hash = static_cast<unsigned>(cx*73856093 ^ cz*19349663);
                    int variation = static_cast<int>(hash%static_cast<unsigned>(terrain.clutterChunks.size()));
                    float rot = static_cast<float>((hash>>8)%4)*90.0f;
                    DrawModelEx(terrain.clutterChunks[variation], {wx, TerrainHeight(wx, wz), wz}, {0.0f, 1.0f, 0.0f}, rot,
                                {1.0f, 1.0f, 1.0f}, WHITE);
                }
            }
            rlEnableBackfaceCulling();
        }

        // Runway dressing at every strip: dashed centreline, threshold bars,
        // and taxiway edge lights, all rotated with the strip. The hedge cube
        // mesh doubles as the marking tile so rotation comes free.
        struct StripSite { float x, z, yaw; };
        constexpr StripSite strips[] = {
            {0.0f, 250.0f, 0.0f}, {-6800.0f, -5200.0f, 28.0f},
            {7200.0f, 6400.0f, -42.0f}, {300.0f, 11200.0f, 8.0f},
        };
        for (const StripSite& strip : strips)
        {
            float radians = strip.yaw*DEG2RAD;
            float c = cosf(radians), sn = sinf(radians);
            auto tile = [&](float lx, float lz, float w, float h, float len, Color color) {
                Vector3 pos = {strip.x + c*lx + sn*lz, h*0.5f + 0.015f, strip.z - sn*lx + c*lz};
                DrawModelEx(terrain.hedgeModel, pos, {0.0f, 1.0f, 0.0f}, strip.yaw,
                            {w, h, len}, color);
            };
            // Centreline dashes run the length of the 1100 m strip.
            for (float lz = -520.0f; lz <= 520.0f; lz += 68.0f)
                tile(0.0f, lz, 1.1f, 0.03f, 28.0f, {226, 220, 184, 255});
            // Threshold piano bars at both ends.
            for (float endZ : {-505.0f, 505.0f})
                for (float x : {-10.5f, -7.0f, 7.0f, 10.5f})
                    tile(x, endZ, 1.6f, 0.03f, 30.0f, {222, 217, 190, 255});
            // Taxiway edge lights: small warm lamps hugging both edges of the
            // runway, bright enough to read as lit points from the air.
            for (float lz = -500.0f; lz <= 500.0f; lz += 62.0f)
            {
                tile(-14.8f, lz, 0.9f, 0.9f, 0.9f, {255, 226, 150, 255});
                tile(14.8f, lz + 31.0f, 0.9f, 0.9f, 0.9f, {255, 226, 150, 255});
            }
            // Green threshold/endpoint markers.
            for (float endZ : {-538.0f, 538.0f})
            {
                tile(-14.8f, endZ, 1.1f, 1.1f, 1.1f, {120, 255, 160, 255});
                tile(14.8f, endZ, 1.1f, 1.1f, 1.1f, {120, 255, 160, 255});
            }
        }

        // Small airfield beside the home runway: two hangars, a hut, and a taxi strip.
        DrawCubeV({62.0f, 0.02f, 420.0f}, {72.0f, 0.05f, 8.0f}, {105, 105, 98, 255});
        DrawCubeV({66.0f, 2.0f, 430.0f}, {10.0f, 4.0f, 8.0f}, {103, 87, 64, 255});
    }
    else
    {
        DrawPlane({0.0f, -0.08f, 0.0f}, {kWorldSize, kWorldSize}, {74, 112, 62, 255});
        DrawCubeV({0.0f, 0.02f, 250.0f}, {30.0f, 0.08f, 1100.0f}, {91, 91, 86, 255});
        DrawCubeV({0.0f, 0.04f, 250.0f}, {2.0f, 0.08f, 1100.0f}, {220, 220, 190, 255});
    }

    for (const Tree& tree : trees)
    {
        DrawEuropeanTree(tree);
    }
}



void DrawClouds(const std::vector<Cloud>& clouds, Camera3D camera, Texture2D particleTexture, Vector3 sunDirection)
{
    // Two-tone puff clusters: a shadowed blue-grey base layer underneath, a
    // bright white body, and a warm sun-kissed highlight on the sun-facing
    // shoulder. Cheap billboard layering that reads as volume from any angle.
    Vector3 sunH = SafeNormalize({sunDirection.x, 0.25f, sunDirection.z}, {0.0f, 1.0f, 0.0f});
    sunH = Vector3Normalize(sunH);
    for (const Cloud& cloud : clouds)
    {
        const Color shade = {148, 158, 178, 40};
        const Color body = {252, 252, 252, 52};
        const Color lit = {255, 244, 226, 46};
        // Shadowed belly: slightly lower, slightly wider.
        DrawBillboard(camera, particleTexture, cloud.position - Vector3{0.0f, cloud.size*0.10f, 0.0f}, cloud.size*1.06f, shade);
        // Main body cluster.
        DrawBillboard(camera, particleTexture, cloud.position, cloud.size, body);
        DrawBillboard(camera, particleTexture, cloud.position + Vector3{cloud.size*0.35f, cloud.size*0.08f, 0.0f}, cloud.size*0.72f, body);
        DrawBillboard(camera, particleTexture, cloud.position + Vector3{-cloud.size*0.38f, -cloud.size*0.02f, 0.0f}, cloud.size*0.65f, body);
        // Sunlit shoulder toward the sun.
        Vector3 sunOff = Vector3Scale(sunH, cloud.size*0.30f);
        DrawBillboard(camera, particleTexture, cloud.position + sunOff + Vector3{0.0f, cloud.size*0.09f, 0.0f}, cloud.size*0.66f, lit);
        DrawBillboard(camera, particleTexture, cloud.position + Vector3{cloud.size*0.35f, cloud.size*0.08f, 0.0f} + Vector3Scale(sunH, cloud.size*0.22f), cloud.size*0.45f, lit);
    }
}



void DrawBullets(const std::vector<Bullet>& bullets)
{
    // Tracers as glowing directional streaks: a slim self-lit cylinder core
    // that stays visible at combat range, wrapped in a softer outer glow,
    // with a hot head bead. Colours keep the faction/shell language.
    rlDisableDepthMask();
    for (const Bullet& bullet : bullets)
    {
        if (!bullet.tracer) continue;
        Vector3 direction = SafeNormalize(bullet.velocity);
        float tailLen = bullet.isHeavy ? 11.0f : 7.5f;
        Vector3 tail = bullet.position - direction*tailLen;
        Color color;
        if (bullet.faction == 0)
        {
            color = bullet.shellType == ShellType::HE ? Color{255, 160, 50, 255} : Color{250, 240, 205, 255};
        }
        else
        {
            color = bullet.shellType == ShellType::HE ? Color{255, 70, 45, 255} : Color{215, 120, 95, 255};
        }
        Color glow = {color.r, color.g, color.b, 70};
        float coreRadius = bullet.isHeavy ? 0.075f : 0.045f;
        // Outer halo tube, inner hot core, bright head bead.
        DrawCylinderEx(tail, bullet.position, coreRadius*2.6f, coreRadius*1.5f, 5, glow);
        DrawCylinderEx(tail, bullet.position, coreRadius, coreRadius*0.55f, 5, color);
        DrawSphere(bullet.position, coreRadius*1.7f, {255, 250, 235, 200});
    }
    rlEnableDepthMask();
}



void DrawMissiles(const std::vector<Missile>& missiles)
{
    for (const Missile& missile : missiles)
    {
        if (!missile.active) continue;
        Vector3 direction = SafeNormalize(missile.velocity);
        Vector3 nose = missile.position + direction*0.9f;
        Vector3 tail = missile.position - direction*2.2f;
        DrawCylinderEx(tail, nose, 0.11f, 0.07f, 8, {205, 207, 198, 255});
        DrawSphere(nose, 0.11f, {120, 125, 118, 255});
        // Rocket motor flare: saturated orange envelope around a white core,
        // bright enough to track the weapon across the map.
        DrawSphere(tail, 0.30f, {255, 100, 25, 90});
        DrawSphere(tail, 0.18f, {255, 112, 35, 210});
        DrawSphere(tail, 0.09f, {255, 240, 210, 235});
    }
}



void DrawEffects(const EffectSystem& effects, Camera3D camera, Texture2D particleTexture)
{
    BeginBlendMode(BLEND_ALPHA);
    for (const Particle& particle : effects.particles)
    {
        if (particle.additive) continue;
        float normalizedLife = std::clamp(particle.life/particle.maxLife, 0.0f, 1.0f);
        Color color = particle.color;
        color.a = static_cast<unsigned char>(static_cast<float>(particle.color.a)*normalizedLife);
        DrawBillboard(camera, particleTexture, particle.position, particle.size, color);
    }
    EndBlendMode();

    BeginBlendMode(BLEND_ADDITIVE);
    for (const Particle& particle : effects.particles)
    {
        if (!particle.additive) continue;
        float normalizedLife = std::clamp(particle.life/particle.maxLife, 0.0f, 1.0f);
        Color color = particle.color;
        color.a = static_cast<unsigned char>(210.0f*normalizedLife);
        if (normalizedLife < 0.45f) color = Color{190, 35, 15, color.a};
        DrawBillboard(camera, particleTexture, particle.position, particle.size, color);
    }
    EndBlendMode();

    for (const DebrisPiece& piece : effects.debris)
    {
        rlPushMatrix();
        rlTranslatef(piece.position.x, piece.position.y, piece.position.z);
        rlRotatef(piece.angle, piece.axis.x, piece.axis.y, piece.axis.z);
        DrawCubeV({0.0f, 0.0f, 0.0f}, piece.size, piece.color);
        rlPopMatrix();
    }

    // Shockwave pressure rings: flat expanding annuli with a hot white-orange
    // rim that fades as the ring outruns its energy. Drawn additively so the
    // ring lights whatever it crosses rather than painting over it.
    if (!effects.shockwaves.empty())
    {
        BeginBlendMode(BLEND_ADDITIVE);
        rlDisableDepthMask();
        constexpr int ringSegments = 40;
        for (const EffectSystem::Shockwave& wave : effects.shockwaves)
        {
            float normalizedLife = std::clamp(wave.life/wave.maxLife, 0.0f, 1.0f);
            unsigned char alpha = static_cast<unsigned char>(150.0f*normalizedLife*normalizedLife);
            float inner = wave.radius*0.86f;
            float outer = wave.radius;
            rlBegin(RL_QUADS);
            for (int seg = 0; seg < ringSegments; ++seg)
            {
                float a0 = static_cast<float>(seg)/ringSegments*2.0f*PI;
                float a1 = static_cast<float>(seg + 1)/ringSegments*2.0f*PI;
                Vector3 i0 = {wave.position.x + cosf(a0)*inner, wave.position.y, wave.position.z + sinf(a0)*inner};
                Vector3 i1 = {wave.position.x + cosf(a1)*inner, wave.position.y, wave.position.z + sinf(a1)*inner};
                Vector3 o0 = {wave.position.x + cosf(a0)*outer, wave.position.y, wave.position.z + sinf(a0)*outer};
                Vector3 o1 = {wave.position.x + cosf(a1)*outer, wave.position.y, wave.position.z + sinf(a1)*outer};
                rlColor4ub(255, 220, 170, alpha);
                rlVertex3f(i0.x, i0.y, i0.z);
                rlVertex3f(i1.x, i1.y, i1.z);
                rlVertex3f(o1.x, o1.y, o1.z);
                rlVertex3f(o0.x, o0.y, o0.z);
            }
            rlEnd();
        }
        rlEnableDepthMask();
        EndBlendMode();
    }
}



Texture2D CreateParticleTexture()
{
    constexpr int size = 64;
    Image image = GenImageColor(size, size, BLANK);

    for (int y = 0; y < size; ++y)
    {
        for (int x = 0; x < size; ++x)
        {
            float dx = (static_cast<float>(x) + 0.5f - size*0.5f)/(size*0.5f);
            float dy = (static_cast<float>(y) + 0.5f - size*0.5f)/(size*0.5f);
            float distance = sqrtf(dx*dx + dy*dy);
            float alpha = std::max(0.0f, 1.0f - distance);
            alpha *= alpha;
            ImageDrawPixel(&image, x, y, Color{255, 255, 255, static_cast<unsigned char>(alpha*255.0f)});
        }
    }

    Texture2D texture = LoadTextureFromImage(image);
    UnloadImage(image);
    return texture;
}



void DrawDamageBar(const char* label, float integrity, int x, int y, Color overrideColor)
{
    Color color = overrideColor.a > 0 ? overrideColor : (integrity > 65.0f ? GREEN : (integrity > 30.0f ? ORANGE : RED));
    DrawText(label, x, y, 14, RAYWHITE);
    DrawRectangle(x + 78, y + 3, 70, 10, Color{0, 0, 0, 110});
    DrawRectangle(x + 78, y + 3, static_cast<int>(70.0f*std::clamp(integrity, 0.0f, 100.0f)/100.0f), 10, color);
}



void DrawCockpitOverlay(int screenWidth, int screenHeight, const Aircraft& player, Vector2 mousePosition)
{
    float centerX = screenWidth*0.5f;
    float centerY = screenHeight*0.5f;

    DrawRectangle(0, 0, screenWidth, 42, Color{15, 18, 17, 210});
    DrawRectangle(0, screenHeight - 46, screenWidth, 46, Color{15, 18, 17, 210});
    const AircraftSpec& spec = GetAircraftSpec(player.specIndex);
    std::string planeLabel = std::string(spec.name) + "  |  " + GetNationName(spec.nation);
    DrawLineEx({centerX - 260.0f, 42.0f}, {centerX - 65.0f, centerY - 30.0f}, 7.0f, Color{18, 22, 21, 210});
    DrawLineEx({centerX + 260.0f, 42.0f}, {centerX + 65.0f, centerY - 30.0f}, 7.0f, Color{18, 22, 21, 210});
    DrawLineEx({centerX, 42.0f}, {centerX, centerY - 52.0f}, 5.0f, Color{18, 22, 21, 210});

    DrawCircleLines(static_cast<int>(centerX), static_cast<int>(centerY), 22, Color{180, 255, 210, 180});
    DrawLine(static_cast<int>(centerX) - 34, static_cast<int>(centerY), static_cast<int>(centerX) - 8, static_cast<int>(centerY), Color{180, 255, 210, 190});
    DrawLine(static_cast<int>(centerX) + 8, static_cast<int>(centerY), static_cast<int>(centerX) + 34, static_cast<int>(centerY), Color{180, 255, 210, 190});
    DrawLine(static_cast<int>(centerX), static_cast<int>(centerY) - 34, static_cast<int>(centerX), static_cast<int>(centerY) - 8, Color{180, 255, 210, 190});
    DrawLine(static_cast<int>(centerX), static_cast<int>(centerY) + 8, static_cast<int>(centerX), static_cast<int>(centerY) + 34, Color{180, 255, 210, 190});

    // Vector pitch ladder: horizon line plus 10-degree rungs, rotated by bank
    // and shifted by nose elevation. Bars above the horizon are solid with
    // upward end ticks; below it they are dashed with downward ticks — the
    // classic fighter-HUD language, readable at a glance in any attitude.
    {
        Basis ladderBasis = GetBasis(player);
        // Screen-space orientation of the world vertical. Rolling right drops
        // the right wing (basis.right.y goes negative) and the horizon swings
        // counterclockwise in the cockpit — its right end climbing toward the
        // sky — which is exactly what projecting atan2(right.y, up.y) through
        // the rotation below produces.
        float bankAngle = atan2f(ladderBasis.right.y, ladderBasis.up.y);
        float noseElevation = asinf(std::clamp(ladderBasis.forward.y, -1.0f, 1.0f));
        // Roughly pixels per degree of vertical field: the ladder compresses
        // toward screen edge in a real projection, but near the centre this
        // linear scale is accurate enough to fly by.
        float pxPerDeg = screenHeight/67.0f;
        float horizonDrop = noseElevation*RAD2DEG*pxPerDeg;
        float cs = cosf(bankAngle), sn = sinf(bankAngle);
        Color ladderColor = {180, 255, 210, 150};

        // Rotates a ladder-local offset around the screen centre.
        auto ladderPoint = [&](float lx, float ly) {
            return Vector2{centerX + lx*cs - ly*sn, centerY + lx*sn + ly*cs};
        };
        auto drawRung = [&](float degrees) {
            // Ladder-local Y: positive pitch rungs sit above the horizon line,
            // and the whole ladder slides down as the nose rises.
            float ly = -degrees*pxPerDeg + horizonDrop;
            float halfWidth = std::fabs(degrees) < 0.5f ? 95.0f : 42.0f;
            Vector2 left = ladderPoint(-halfWidth, ly);
            Vector2 right = ladderPoint(halfWidth, ly);
            unsigned char alpha = std::fabs(degrees) < 0.5f ? 170 : 140;
            Color rungColor = {ladderColor.r, ladderColor.g, ladderColor.b, alpha};
            if (degrees < -0.5f)
            {
                // Negative rungs dashed symmetrically about the centreline.
                for (float sign : {-1.0f, 1.0f})
                {
                    for (int dash = 0; dash < 4; ++dash)
                    {
                        float x0 = sign*(8.0f + dash*11.0f);
                        float x1 = sign*(8.0f + dash*11.0f + 7.0f);
                        if (std::fabs(x1) > halfWidth) break;
                        DrawLineEx(ladderPoint(x0, ly), ladderPoint(x1, ly), 1.6f, rungColor);
                    }
                }
            }
            else
            {
                DrawLineEx(left, right, std::fabs(degrees) < 0.5f ? 1.8f : 1.6f, rungColor);
            }
            if (std::fabs(degrees) > 0.5f)
            {
                // End ticks point toward the horizon: up for positive rungs,
                // down for negative — the instant positive/negative cue.
                float tickDir = degrees > 0.0f ? -7.0f : 7.0f;
                DrawLineEx(left, ladderPoint(-halfWidth, ly + tickDir), 1.6f, rungColor);
                DrawLineEx(right, ladderPoint(halfWidth, ly + tickDir), 1.6f, rungColor);
                int label = static_cast<int>(std::fabs(degrees));
                const char* labelText = TextFormat("%d", label);
                // Unrotated numerals at both ends of each rung.
                float offX = halfWidth + 8.0f;
                Vector2 labelPosL = ladderPoint(-offX - 8.0f, ly);
                Vector2 labelPosR = ladderPoint(offX, ly);
                DrawText(labelText, static_cast<int>(labelPosL.x), static_cast<int>(labelPosL.y) - 5, 11, rungColor);
                DrawText(labelText, static_cast<int>(labelPosR.x), static_cast<int>(labelPosR.y) - 5, 11, rungColor);
            }
        };
        drawRung(0.0f);
        for (float degrees = 10.0f; degrees <= 30.01f; degrees += 10.0f)
        {
            drawRung(degrees);
            drawRung(-degrees);
        }
    }


    DrawLine(static_cast<int>(centerX), static_cast<int>(centerY), static_cast<int>(mousePosition.x), static_cast<int>(mousePosition.y), Color{255, 255, 255, 38});
    DrawCircleLines(static_cast<int>(mousePosition.x), static_cast<int>(mousePosition.y), 8, Color{255, 255, 255, 130});

    int speedKmh = static_cast<int>(Vector3Length(player.velocity)*3.6f);
    int altitude = static_cast<int>(player.position.y);
    DrawText(TextFormat("SPD %03d km/h", speedKmh), 20, screenHeight - 35, 18, RAYWHITE);
    DrawText(TextFormat("ALT %04d m", altitude), 180, screenHeight - 35, 18, RAYWHITE);
    DrawText(TextFormat("THR %3d%%", static_cast<int>(player.throttle*100.0f)), 350, screenHeight - 35, 18, RAYWHITE);
    DrawText(TextFormat("SHELL %s", player.shellType == ShellType::HE ? "HE  (explosive)" : "AP  (armor piercing)"), 500, screenHeight - 35, 18,
             player.shellType == ShellType::HE ? Color{255, 160, 50, 255} : Color{240, 235, 200, 255});
    int hudX = 750;
    if (GetAircraftSpec(player.specIndex).armament.missileCount > 0)
    {
        DrawText(TextFormat("SRM %d", player.missilesShort), hudX, screenHeight - 35, 18,
                 player.missilesShort > 0 ? Color{95, 220, 255, 255} : Color{120, 128, 132, 255});
        hudX += 76;
        if (player.missilesLong > 0 || GetAircraftSpec(player.specIndex).tier >= 9)
        {
            DrawText(TextFormat("LRM %d", player.missilesLong), hudX, screenHeight - 35, 18,
                     player.missilesLong > 0 ? Color{170, 130, 255, 255} : Color{120, 128, 132, 255});
            hudX += 76;
        }
    }
    if (GetAircraftSpec(player.specIndex).propulsion == PropulsionType::Jet)
    {
        DrawText(TextFormat("FLR %d", player.flaresRemaining), hudX, screenHeight - 35, 18,
                 player.flaresRemaining > 0 ? Color{255, 190, 90, 255} : Color{120, 128, 132, 255});
        hudX += 76;
    }
    // Ordnance counters: what is on the wings right now, dimmed when empty.
    {
        DrawText(TextFormat("BMB %d", player.bombsCarried), hudX, screenHeight - 35, 18,
                 player.bombsCarried > 0 ? Color{255, 150, 70, 255} : Color{120, 128, 132, 255});
        hudX += 76;
        DrawText(TextFormat("RKT %d", player.rocketsCarried), hudX, screenHeight - 35, 18,
                 player.rocketsCarried > 0 ? Color{255, 220, 110, 255} : Color{120, 128, 132, 255});
    }

    // Fuel as a clock: one hour at full throttle, longer if you cruise.
    int fuelMinutes = static_cast<int>(player.fuel)/60;
    int fuelSeconds = static_cast<int>(player.fuel)%60;
    Color fuelColor = player.fuel < 420.0f ? Color{255, 96, 62, 255} : (player.fuel < 900.0f ? Color{255, 190, 90, 255} : RAYWHITE);
    DrawText(TextFormat("FUEL %d:%02d", fuelMinutes, fuelSeconds), 180, screenHeight - 62, 17, fuelColor);
    if (player.fuel <= 0.0f) DrawText("FLAMEOUT", 320, screenHeight - 62, 17, RED);
    int planeLabelWidth = MeasureText(planeLabel.c_str(), 18);
    DrawText(planeLabel.c_str(), screenWidth - planeLabelWidth - 20, screenHeight - 35, 18, GOLD);

    int damageX = screenWidth - 178;
    bool shielded = HasEnergyShield(spec);
    int damageY = screenHeight - (shielded ? 171 : 150);
    if (shielded)
    {
        float shieldCap = player.shieldMax > 0.0f ? player.shieldMax : kEnergyShieldMax;
        DrawDamageBar("SHIELD", player.shield/shieldCap*100.0f, damageX, damageY, {60, 170, 255, 255});
        damageY += 21;
    }
    DrawDamageBar("ENGINE", player.damage.engine.integrity, damageX, damageY);
    DrawDamageBar("FUSELAGE", player.damage.fuselage.integrity, damageX, damageY + 21);
    DrawDamageBar("L WING", player.damage.leftWing.integrity, damageX, damageY + 42);
    DrawDamageBar("R WING", player.damage.rightWing.integrity, damageX, damageY + 63);
    DrawDamageBar("TAIL", player.damage.tail.integrity, damageX, damageY + 84);

    if (player.damage.fireIntensity > 0.0f)
    {
        DrawText("FIRE", screenWidth/2 - 28, 62, 24, RED);
    }
}



void DrawTargetMarkers(Camera3D camera, const std::vector<Aircraft>& aircraft, int screenWidth, int screenHeight)
{
    Vector3 cameraForward = SafeNormalize(camera.target - camera.position, {0.0f, 0.0f, -1.0f});
    int missileTargetId = -1;
    if (!aircraft.empty())
    {
        missileTargetId = FindMissileTarget(aircraft[0], aircraft, false);
        if (missileTargetId < 0) missileTargetId = FindMissileTarget(aircraft[0], aircraft, true);
    }
    int playerFaction = aircraft.empty() ? 0 : aircraft[0].faction;

    for (const Aircraft& target : aircraft)
    {
        if (target.player || !target.active) continue;

        Vector3 toTarget = target.position - camera.position;
        if (Vector3DotProduct(toTarget, cameraForward) <= 0.0f) continue;

        float distance = Vector3Length(toTarget);
        Vector2 screenPosition = GetWorldToScreen(target.position, camera);
        if (screenPosition.x < -100.0f || screenPosition.x > screenWidth + 100.0f ||
            screenPosition.y < -100.0f || screenPosition.y > screenHeight + 100.0f) continue;

        float halfSize = target.wreck ? 8.0f : 11.0f;
        bool friendly = target.faction == playerFaction;
        Color markerColor = target.wreck ? GRAY : (friendly ? Color{80, 150, 255, 255} : RED);
        // Hits flash the marker bright yellow-white so the shooter sees the
        // connection even when looking at the target rather than the reticle.
        if (target.hitFlashTimer > 0.0f)
        {
            float flash = std::min(1.0f, target.hitFlashTimer*3.0f);
            markerColor = {
                static_cast<unsigned char>(markerColor.r + (255 - markerColor.r)*flash),
                static_cast<unsigned char>(markerColor.g + (235 - markerColor.g)*flash),
                static_cast<unsigned char>(markerColor.b + (90 - markerColor.b)*flash),
                255};
        }
        int mx = static_cast<int>(screenPosition.x);
        int my = static_cast<int>(screenPosition.y);
        if (friendly && !target.wreck)
        {
            // Allies are circles: shape-coded so friend-or-foe never depends on colour alone.
            DrawCircleLines(mx, my, halfSize, markerColor);
            DrawCircleLines(mx, my, halfSize - 2.0f, markerColor);
        }
        else
        {
            DrawLine(mx - halfSize, my, mx, my - halfSize, markerColor);
            DrawLine(mx, my - halfSize, mx + halfSize, my, markerColor);
            DrawLine(mx + halfSize, my, mx, my + halfSize, markerColor);
            DrawLine(mx, my + halfSize, mx - halfSize, my, markerColor);
        }
        if (!friendly && !target.wreck && distance < 1400.0f)
        {
            // Structural integrity bar: the weakest remaining part, so the player
            // can see every hit grinding the target down. Hidden beyond 1.4 km.
            float weakest = 100.0f;
            for (int partIndex = 0; partIndex < 5; ++partIndex)
            {
                const DamagePart* damagePart = GetDamagePart(target.damage, partIndex);
                if (!damagePart->detached) weakest = std::min(weakest, damagePart->integrity);
                else weakest = 0.0f;
            }
            int barWidth = 30;
            int barX = mx - barWidth/2;
            int barY = my + static_cast<int>(halfSize) + 5;
            DrawRectangle(barX - 1, barY - 1, barWidth + 2, 5, {12, 12, 14, 210});
            float fraction = std::clamp(weakest/100.0f, 0.0f, 1.0f);
            Color fill = fraction > 0.6f ? Color{110, 220, 110, 235}
                : (fraction > 0.3f ? Color{235, 200, 70, 235} : Color{235, 80, 60, 235});
            DrawRectangle(barX, barY, static_cast<int>(barWidth*fraction), 3, fill);
        }
        const AircraftSpec& targetSpec = GetAircraftSpec(target.specIndex);
        const char* targetLabel = distance < 900.0f
            ? (friendly ? TextFormat("ALLY  %s  %dm", targetSpec.name, static_cast<int>(distance))
                        : TextFormat("%s  %dm", targetSpec.name, static_cast<int>(distance)))
            : (friendly ? TextFormat("ALLY  %dm", static_cast<int>(distance))
                        : TextFormat("%dm", static_cast<int>(distance)));
        int labelX = static_cast<int>(screenPosition.x) + 12;
        int labelY = static_cast<int>(screenPosition.y) + 8;
        // LAN nametag: remote pilots are identified by their net id above the
        // spec label, with the golden #OWNER badge when the peer is the owner.
        if (target.remoteControlled && target.netId > 0)
        {
            const char* nameText = TextFormat("P%d", target.netId);
            int nameY = labelY - 16;
            DrawText(nameText, labelX, nameY, 12, Color{235, 235, 220, 230});
            bool peerOwner = false;
            if (gLanSession != nullptr)
            {
                for (const LanPeer& peer : gLanSession->peers)
                {
                    if (peer.netId == target.netId && LanPeerIsOwner(peer)) { peerOwner = true; break; }
                }
            }
            if (peerOwner) DrawOwnerBadge(labelX + MeasureText(nameText, 12) + 6, nameY, 11);
        }
        DrawText(targetLabel, labelX, labelY, 12, markerColor);
        if (target.id == missileTargetId)
        {
            // Lock diamond: a slow-spinning cyan square with corner weight and
            // a pulsing inner pip — unmistakably different from the passive
            // target box, so a lock reads even in peripheral vision.
            float mx2 = screenPosition.x;
            float my2 = screenPosition.y;
            float spin = static_cast<float>(GetTime())*1.1f;
            float lockRadius = 21.0f + sinf(static_cast<float>(GetTime())*5.2f)*1.6f;
            Color lockColor = {95, 220, 255, 235};
            Vector2 corners[4];
            for (int c = 0; c < 4; ++c)
            {
                float angle = spin + PI*0.25f + c*PI*0.5f;
                corners[c] = {mx2 + cosf(angle)*lockRadius, my2 + sinf(angle)*lockRadius};
            }
            for (int c = 0; c < 4; ++c)
            {
                Vector2 a = corners[c];
                Vector2 b = corners[(c + 1)%4];
                DrawLineEx(a, b, 1.8f, lockColor);
                // Small extra weight at the corners themselves.
                DrawCircle(static_cast<int>(a.x), static_cast<int>(a.y), 1.6f, lockColor);
            }
            DrawCircleLines(static_cast<int>(mx2), static_cast<int>(my2), 4, lockColor);
            const char* lockText = "LOCK";
            int lockWidth = MeasureText(lockText, 12);
            DrawText(lockText, static_cast<int>(mx2) - lockWidth/2, static_cast<int>(my2) - 38, 12, lockColor);
        }

        if (!target.wreck && !friendly)
        {
            float timeToTarget = distance/kBulletSpeed;
            Vector3 leadPosition = target.position + target.velocity*timeToTarget;
            Vector2 leadScreen = GetWorldToScreen(leadPosition, camera);
            DrawCircleLines(static_cast<int>(leadScreen.x), static_cast<int>(leadScreen.y), 7, Color{255, 225, 80, 170});
        }
    }
}



// Floating combat feedback: world-anchored SHIELD HIT / CRIT / AIRFIELD HIT
// labels projected to screen space, rising and fading over their short life.
// Drawn after the passive markers so the text sits on top of everything 3D.
void DrawCombatTexts(Camera3D camera, int screenWidth, int screenHeight)
{
    Vector3 cameraForward = SafeNormalize(camera.target - camera.position, {0.0f, 0.0f, -1.0f});
    for (const CombatTextEvent& event : GetCombatTexts())
    {
        Vector3 toEvent = event.position - camera.position;
        float distance = Vector3Length(toEvent);
        if (distance < 2.0f || distance > 6500.0f) continue;
        if (Vector3DotProduct(toEvent, cameraForward) <= 0.0f) continue;
        Vector2 screenPosition = GetWorldToScreen(event.position, camera);
        if (screenPosition.x < -60.0f || screenPosition.x > screenWidth + 60.0f ||
            screenPosition.y < -30.0f || screenPosition.y > screenHeight + 30.0f) continue;

        float t = std::clamp(event.life/event.maxLife, 0.0f, 1.0f);
        // Fast pop-in, long fade-out: scale overshoots slightly at birth.
        float age = 1.0f - t;
        float scale = 1.0f + std::max(0.0f, 0.35f - age)*1.1f;
        int fontSize = static_cast<int>(15.0f*scale);
        unsigned char alpha = static_cast<unsigned char>(255.0f*std::min(1.0f, t*2.4f));
        Color color = {event.color.r, event.color.g, event.color.b, alpha};
        int width = MeasureText(event.text, fontSize);
        int tx = static_cast<int>(screenPosition.x) - width/2;
        int ty = static_cast<int>(screenPosition.y);
        DrawText(event.text, tx + 1, ty + 1, fontSize, Color{10, 12, 10, alpha});
        DrawText(event.text, tx, ty, fontSize, color);
    }
}



// Circular radar scope, heading-up, sitting above the damage readout. Contacts
// only appear inside the detection envelope, so stealth aircraft genuinely
// materialise late - and WW2 pilots get nothing at all.
void DrawRadarScope(int screenWidth, int screenHeight, const Aircraft& player, const std::vector<Aircraft>& aircraft)
{
    const AircraftSpec& spec = GetAircraftSpec(player.specIndex);
    float radarRange = GetRadarRange(spec);
    if (radarRange <= 0.0f) return;

    // Auto-range: zoom in on the nearest detected hostile so close contacts are
    // not squashed against ownship on a 32km scope. Contacts beyond the display
    // range clip to the rim and still show direction.
    float nearest = radarRange;
    for (const Aircraft& contact : aircraft)
    {
        if (!contact.active || contact.wreck || contact.id == player.id || contact.faction == player.faction) continue;
        Vector3 relative = contact.position - player.position;
        relative.y = 0.0f;
        float distance = Vector3Length(relative);
        if (distance <= GetRadarDetectionRange(radarRange, GetAircraftSpec(contact.specIndex))) nearest = std::min(nearest, distance);
    }
    constexpr float rangeSteps[] = {2000.0f, 4000.0f, 8000.0f, 16000.0f, 32000.0f, 64000.0f};
    float displayRange = radarRange;
    for (float step : rangeSteps)
    {
        if (step >= nearest*1.15f && step <= radarRange) { displayRange = step; break; }
    }

    constexpr float radius = 72.0f;
    float cx = screenWidth - 100.0f;
    float cy = screenHeight - 258.0f;

    DrawCircle(static_cast<int>(cx), static_cast<int>(cy), radius, Color{6, 26, 18, 185});
    DrawCircleLines(static_cast<int>(cx), static_cast<int>(cy), radius, Color{70, 220, 140, 200});
    DrawCircleLines(static_cast<int>(cx), static_cast<int>(cy), radius*0.66f, Color{50, 160, 100, 110});
    DrawCircleLines(static_cast<int>(cx), static_cast<int>(cy), radius*0.33f, Color{50, 160, 100, 110});
    DrawLine(static_cast<int>(cx - radius), static_cast<int>(cy), static_cast<int>(cx + radius), static_cast<int>(cy), Color{50, 160, 100, 90});
    DrawLine(static_cast<int>(cx), static_cast<int>(cy - radius), static_cast<int>(cx), static_cast<int>(cy + radius), Color{50, 160, 100, 90});

    // Rotating sweep for flavour.
    float sweep = static_cast<float>(GetTime())*1.6f;
    DrawLine(static_cast<int>(cx), static_cast<int>(cy),
             static_cast<int>(cx + cosf(sweep)*radius), static_cast<int>(cy + sinf(sweep)*radius),
             Color{110, 255, 170, 120});

    Basis basis = GetBasis(player);
    Vector3 forward = SafeNormalize({basis.forward.x, 0.0f, basis.forward.z}, {0.0f, 0.0f, -1.0f});
    Vector3 right = SafeNormalize({basis.right.x, 0.0f, basis.right.z}, {1.0f, 0.0f, 0.0f});

    for (const Aircraft& contact : aircraft)
    {
        if (!contact.active || contact.wreck || contact.id == player.id) continue;
        Vector3 relative = contact.position - player.position;
        relative.y = 0.0f;
        float distance = Vector3Length(relative);
        const AircraftSpec& contactSpec = GetAircraftSpec(contact.specIndex);
        if (distance > GetRadarDetectionRange(radarRange, contactSpec)) continue;

        float forwardDistance = Vector3DotProduct(relative, forward);
        float sideDistance = Vector3DotProduct(relative, right);
        float bx = cx + sideDistance/displayRange*radius;
        float by = cy - forwardDistance/displayRange*radius;
        // Clip stragglers to the scope edge.
        float dx = bx - cx;
        float dy = by - cy;
        float offset = sqrtf(dx*dx + dy*dy);
        if (offset > radius - 4.0f)
        {
            bx = cx + dx/offset*(radius - 4.0f);
            by = cy + dy/offset*(radius - 4.0f);
        }

        bool hostile = contact.faction != player.faction;
        Color blip = hostile ? Color{255, 80, 70, 255} : Color{90, 160, 255, 255};
        DrawCircle(static_cast<int>(bx), static_cast<int>(by), hostile ? 3.2f : 2.6f, blip);
    }

    // Ownship marker at the centre.
    DrawTriangle({cx, cy - 5.0f}, {cx - 4.0f, cy + 4.0f}, {cx + 4.0f, cy + 4.0f}, Color{200, 255, 220, 230});
    DrawText(TextFormat("RADAR %.0fkm", displayRange/1000.0f), static_cast<int>(cx - radius + 4), static_cast<int>(cy + radius + 4), 12, Color{120, 230, 160, 190});
}



// Falling bombs and rocket motor streaks. Small geometry, big visibility:
// bombs are dark cylinders with box fins, rockets thin bright darts.
void DrawOrdnance(const std::vector<Ordnance>& ordnance)
{
    for (const Ordnance& round : ordnance)
    {
        if (!round.active) continue;
        float speed = Vector3Length(round.velocity);
        if (speed < 1.0f) continue;
        Vector3 dir = round.velocity/speed;
        if (round.rocket)
        {
            Vector3 nose = round.position + dir*1.4f;
            Vector3 tail = round.position - dir*1.4f;
            DrawCylinderEx(tail, nose, 0.09f, 0.05f, 6, Color{190, 192, 186, 255});
            DrawSphere(round.position - dir*1.5f, 0.16f, Color{255, 200, 90, 220});
        }
        else
        {
            Vector3 nose = round.position + dir*1.1f;
            Vector3 tailPos = round.position - dir*1.1f;
            DrawCylinderEx(tailPos, nose, 0.32f, 0.22f, 8, Color{64, 68, 58, 255});
            // Box fins at the tail, the classic bomb silhouette.
            Vector3 fin = tailPos - dir*0.3f;
            DrawCubeV(fin, {0.9f, 0.08f, 0.5f}, Color{58, 62, 52, 255});
        }
    }
}



// World-anchored airfield markers with structural health bars: the hostile
// complex in strike-red with its remaining HP, home in blue. These are the
// objectives of the air war — always visible, no spotting required.
void DrawAirfieldMarkers(Camera3D camera, const std::vector<Airfield>& airfields, int playerFaction, int screenWidth, int screenHeight)
{
    Vector3 cameraForward = SafeNormalize(camera.target - camera.position, {0.0f, 0.0f, -1.0f});
    for (const Airfield& field : airfields)
    {
        Vector3 toField = field.position - camera.position;
        if (Vector3DotProduct(toField, cameraForward) <= 0.0f) continue;
        float distance = Vector3Length(toField);
        if (distance < 60.0f) continue;   // on top of it — the bar would fill the sky
        Vector2 screenPosition = GetWorldToScreen({field.position.x, field.position.y + 26.0f, field.position.z}, camera);
        if (screenPosition.x < -80.0f || screenPosition.x > screenWidth + 80.0f ||
            screenPosition.y < -80.0f || screenPosition.y > screenHeight + 80.0f) continue;

        bool hostile = field.faction != playerFaction;
        int mx = static_cast<int>(screenPosition.x);
        int my = static_cast<int>(screenPosition.y);
        Color markerColor = field.destroyed ? Color{120, 116, 110, 200} : (hostile ? Color{255, 120, 80, 235} : Color{90, 160, 255, 235});

        // Structure glyph: a flat-topped hangar outline.
        DrawLine(mx - 12, my + 6, mx - 12, my - 2, markerColor);
        DrawLine(mx - 12, my - 2, mx, my - 10, markerColor);
        DrawLine(mx, my - 10, mx + 12, my - 2, markerColor);
        DrawLine(mx + 12, my - 2, mx + 12, my + 6, markerColor);
        DrawLine(mx - 12, my + 6, mx + 12, my + 6, markerColor);

        bool station = field.position.y > 100.0f;
        const char* structureName = station ? "STATION" : "AIRFIELD";
        const char* label = field.destroyed
            ? TextFormat("%s %s DESTROYED", hostile ? "ENEMY" : "HOME", structureName)
            : TextFormat("%s %s  %.1fkm", hostile ? "ENEMY" : "HOME", structureName, distance/1000.0f);
        DrawText(label, mx - MeasureText(label, 13)/2, my + 12, 13, markerColor);

        if (!field.destroyed)
        {
            int barWidth = 56;
            float fraction = std::clamp(field.hp/field.maxHp, 0.0f, 1.0f);
            DrawRectangle(mx - barWidth/2 - 1, my + 27, barWidth + 2, 6, {10, 10, 12, 215});
            Color fill = fraction > 0.6f ? Color{110, 220, 110, 240}
                : (fraction > 0.3f ? Color{235, 200, 70, 240} : Color{235, 80, 60, 240});
            if (hostile) fill = Color{255, 130, 70, 240};
            DrawRectangle(mx - barWidth/2, my + 28, static_cast<int>(barWidth*fraction), 4, fill);
        }
    }
}



// Golden "#OWNER" badge drawn next to the account owner's name in menus,
// lobby rows and 3D nametags. Returns the badge width in pixels so callers
// can continue their layout after it.
int DrawOwnerBadge(int x, int y, int fontSize)
{
    const char* text = "#OWNER";
    int textWidth = MeasureText(text, fontSize);
    int pad = 4;
    int plateHeight = fontSize + 4;
    DrawRectangleRounded({static_cast<float>(x), static_cast<float>(y - 2),
                          static_cast<float>(textWidth + pad*2), static_cast<float>(plateHeight)},
                         0.45f, 6, Color{38, 30, 8, 220});
    DrawRectangleRoundedLines({static_cast<float>(x), static_cast<float>(y - 2),
                               static_cast<float>(textWidth + pad*2), static_cast<float>(plateHeight)},
                              0.45f, 1.0f, Color{255, 215, 0, 255});
    DrawText(text, x + pad, y, fontSize, Color{255, 215, 0, 255});
    return textWidth + pad*2;
}



void DrawHelpText(int screenHeight, bool cockpitView)
{
    const char* cameraText = cockpitView ? "C cockpit" : "C chase";
    DrawText("Mouse steer | LMB/SPACE guns | RMB/M short msl | N long msl | B bomb | G rocket | W/S throttle | A/D rudder", 20, 14, 16, RAYWHITE);
    DrawText(TextFormat("%s | T tech tree | ESC quit", cameraText), 20, 34, 16, RAYWHITE);
    DrawText("Hold the mouse away from centre to turn; bring it back to centre to straighten out.", 20, screenHeight - 76, 14, Color{230, 230, 230, 170});
}



void DrawTankObstacles(const std::vector<TankObstacle>& obstacles, const TerrainVisuals& terrain)
{
    for (const TankObstacle& obstacle : obstacles)
    {
        if (obstacle.kind == 2)
        {
            // Tree cluster: a scattering of cone canopies on trunks inside the block.
            int treeCount = static_cast<int>((obstacle.w*obstacle.d)/40.0f) + 3;
            for (int tree = 0; tree < treeCount; ++tree)
            {
                float seedX = static_cast<float>((tree*41)%17)/17.0f - 0.5f;
                float seedZ = static_cast<float>((tree*67)%13)/13.0f - 0.5f;
                float tx = obstacle.x + seedX*obstacle.w*0.85f;
                float tz = obstacle.z + seedZ*obstacle.d*0.85f;
                DrawCylinder({tx, 1.4f, tz}, 0.22f, 0.3f, 2.8f, 6, {88, 62, 40, 255});
                DrawCylinderEx({tx, 2.4f, tz}, {tx, 6.8f, tz}, 2.0f + seedX*0.4f, 0.05f, 8, {36, 74, 34, 255});
            }
            continue;
        }

        if (obstacle.kind == 4)
        {
            // Czech hedgehog: three steel beams crossed into a jack — the
            // signature anti-tank obstacle of the war.
            Color steel = {58, 56, 54, 255};
            float cxp = obstacle.x, czp = obstacle.z;
            rlPushMatrix();
            rlTranslatef(cxp, 0.62f, czp);
            rlRotatef(45.0f, 0.0f, 1.0f, 0.0f);
            rlPushMatrix();
            rlRotatef(38.0f, 0.0f, 0.0f, 1.0f);
            DrawCube({0.0f, 0.0f, 0.0f}, 2.1f, 0.24f, 0.24f, steel);
            rlPopMatrix();
            rlPushMatrix();
            rlRotatef(-38.0f, 0.0f, 0.0f, 1.0f);
            DrawCube({0.0f, 0.0f, 0.0f}, 2.1f, 0.24f, 0.24f, steel);
            rlPopMatrix();
            rlPushMatrix();
            rlRotatef(38.0f, 1.0f, 0.0f, 0.0f);
            DrawCube({0.0f, 0.0f, 0.0f}, 0.24f, 0.24f, 2.1f, steel);
            rlPopMatrix();
            rlPopMatrix();
            continue;
        }
        if (obstacle.kind == 5)
        {
            // Burnt-out tank hulk: scorched hull slab, a dead turret, debris
            // skirts — hard cover with the last offensive written on it.
            Color charred = {44, 40, 37, 255};
            Color charredDark = {30, 27, 25, 255};
            float cxp = obstacle.x, czp = obstacle.z;
            DrawCube({cxp, 0.75f, czp}, 2.9f, 1.4f, 6.2f, charred);
            DrawCube({cxp - 0.3f, 1.75f, czp + 0.4f}, 1.9f, 0.9f, 2.2f, charredDark);
            DrawCube({cxp - 0.3f, 1.85f, czp + 2.3f}, 0.3f, 0.3f, 2.4f, charredDark);   // dead gun, drooped
            DrawCube({cxp - 1.7f, 0.45f, czp - 1.0f}, 0.6f, 0.7f, 4.4f, charredDark);   // thrown track
            DrawCube({cxp + 1.5f, 0.30f, czp + 1.8f}, 0.9f, 0.4f, 1.4f, charredDark);   // debris
            continue;
        }
        if (obstacle.kind == 6)
        {
            // Haystack: a squat golden cone — collapses visually, blocks nothing
            // serious, but breaks up the fields.
            DrawCylinder({obstacle.x, obstacle.h*0.5f, obstacle.z}, 0.05f, obstacle.w*0.48f, obstacle.h, 9, {172, 148, 84, 255});
            DrawCylinder({obstacle.x, obstacle.h*0.58f, obstacle.z}, 0.05f, obstacle.w*0.30f, obstacle.h*0.45f, 9, {188, 164, 96, 255});
            continue;
        }
        if (obstacle.kind >= 10 && obstacle.kind < 10 + BuildingModelCount)
        {
            int modelType = obstacle.kind - 10;
            const Model& model = terrain.buildingModels[modelType];
            if (model.meshCount > 0)
            {
                DrawModelEx(model, {obstacle.x, 0.0f, obstacle.z}, {0.0f, 1.0f, 0.0f}, 0.0f,
                            {obstacle.w, obstacle.h, obstacle.d}, WHITE);
            }
            else
            {
                DrawCube({obstacle.x, obstacle.h*0.5f, obstacle.z}, obstacle.w, obstacle.h, obstacle.d,
                         modelType == BuildingCityBlock ? Color{112, 88, 70, 255} : Color{86, 92, 82, 255});
            }
            continue;
        }

        bool isRuin = obstacle.kind == 3;
        bool isWall = obstacle.kind == 1;
        Color wallColor = isWall ? Color{110, 100, 88, 255} : (isRuin ? Color{96, 88, 80, 255} : Color{132, 116, 96, 255});
        DrawCube({obstacle.x, obstacle.h*0.5f, obstacle.z}, obstacle.w, obstacle.h, obstacle.d, wallColor);
        if (!isWall && !isRuin)
        {
            // Simple pitched-roof slab and a darker door face.
            DrawCube({obstacle.x, obstacle.h + 0.35f, obstacle.z}, obstacle.w*1.04f, 0.7f, obstacle.d*1.04f, {86, 60, 46, 255});
            DrawCube({obstacle.x, 1.0f, obstacle.z + obstacle.d*0.5f + 0.03f}, 1.2f, 2.0f, 0.06f, {52, 42, 34, 255});
            // Window hints on the long faces.
            int windowCount = static_cast<int>(obstacle.w/4.0f) + 1;
            for (int window = 0; window < windowCount; ++window)
            {
                float wx = obstacle.x - obstacle.w*0.35f + window*(obstacle.w*0.7f/std::max(windowCount - 1, 1));
                DrawCube({wx, 2.4f, obstacle.z + obstacle.d*0.5f + 0.03f}, 0.8f, 0.9f, 0.05f, {40, 50, 58, 255});
            }
        }
    }
}



// Animated track pads: dark tread blocks scrolling along the lower run as the
// tank moves, drawn in the hull frame. Cheap illusion, but the eye reads it
// instantly as moving tracks.
// The running gear, done properly: a continuous loop of tread pads circulating
// the whole track path — bottom run, around the idler, along the top run, round
// the sprocket — plus spoked road wheels whose rotation is genuinely visible.
// Everything is driven by the odometer, so it all moves at true ground speed
// and reverses when the tank reverses.
// Screen-space vignette: a radial gradient texture darkening the corners —
// smooth, cheap, and it works in every scene.
void DrawVignette(int screenWidth, int screenHeight, float strength)
{
    static Texture2D tex = {};
    static bool built = false;
    if (!built)
    {
        built = true;
        constexpr int size = 256;
        Image img = GenImageColor(size, size, {0, 0, 0, 0});
        for (int y = 0; y < size; ++y)
        {
            for (int x = 0; x < size; ++x)
            {
                float dx = (x - size*0.5f)/(size*0.5f);
                float dy = (y - size*0.5f)/(size*0.5f);
                float r = sqrtf(dx*dx*0.82f + dy*dy);
                float a = std::clamp((r - 0.62f)/0.55f, 0.0f, 1.0f);
                ImageDrawPixel(&img, x, y, {5, 6, 8, static_cast<unsigned char>(a*a*150.0f)});
            }
        }
        tex = LoadTextureFromImage(img);
        UnloadImage(img);
    }
    Color tint = {255, 255, 255, static_cast<unsigned char>(255.0f*std::clamp(strength, 0.0f, 1.0f))};
    DrawTexturePro(tex, {0.0f, 0.0f, 256.0f, 256.0f}, {0.0f, 0.0f, static_cast<float>(screenWidth), static_cast<float>(screenHeight)},
                   {0.0f, 0.0f}, 0.0f, tint);
}

// Soft blob shadow: a radial-gradient disc flat on the ground. Cheap, and it
// is what glues the machine to the terrain instead of floating over it.
Model& GetShadowDiscModel()
{
    static Model disc = {};
    static bool built = false;
    if (!built)
    {
        built = true;
        constexpr int size = 128;
        Image img = GenImageColor(size, size, {0, 0, 0, 0});
        for (int y = 0; y < size; ++y)
        {
            for (int x = 0; x < size; ++x)
            {
                float dx = (x - size*0.5f)/(size*0.5f);
                float dy = (y - size*0.5f)/(size*0.5f);
                float r = sqrtf(dx*dx + dy*dy);
                float a = std::clamp(1.0f - r, 0.0f, 1.0f);
                a = a*a*0.62f;  // soft falloff, never fully opaque
                ImageDrawPixel(&img, x, y, {8, 8, 6, static_cast<unsigned char>(a*255.0f)});
            }
        }
        Texture2D tex = LoadTextureFromImage(img);
        UnloadImage(img);
        Mesh mesh = GenMeshPlane(1.0f, 1.0f, 1, 1);
        disc = LoadModelFromMesh(mesh);
        disc.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = tex;
    }
    return disc;
}

void DrawBlobShadow(Vector3 position, float width, float length, float yaw, float alphaScale = 1.0f)
{
    if (g_wcHangarShadowSkip) return;
    Model& disc = GetShadowDiscModel();
    rlDisableBackfaceCulling();
    Color tint = {255, 255, 255, static_cast<unsigned char>(255.0f*alphaScale)};
    DrawModelEx(disc, position + Vector3{0.0f, 0.06f, 0.0f}, {0.0f, 1.0f, 0.0f}, yaw*RAD2DEG,
                {width*1.15f, 1.0f, length*1.08f}, tint);
    rlEnableBackfaceCulling();
}

// DrawMovingTracks — the running gear overlay. Everything is parameterised on
// the scan's own measured track geometry (centerX, width, length, bottom and
// top of the real track run), so the animated loop sits exactly where the
// model's baked-in tracks are and swallows them whole. Wheels wear the hull's
// own paint — real road wheels were hull-coloured with rubber rims — and the
// pads are a dark steel tinted toward the hull paint, so the whole assembly
// reads as part of the machine instead of black sprites glued to its sides.
void DrawMovingTracks(const Tank& tank, float centerX, float padWidth, float trackZHalf, float yBot, float yTop, Color wheelPaint)
{
    float stateDim = tank.wreck ? 0.35f : 1.0f;
    auto dimmed = [stateDim](Color c) {
        return Color{static_cast<unsigned char>(c.r*stateDim), static_cast<unsigned char>(c.g*stateDim),
                     static_cast<unsigned char>(c.b*stateDim), 255};
    };
    // Track steel: dark gunmetal warmed a fifth of the way toward the hull
    // paint — reads as machine, not as black cutouts.
    Color padColor = dimmed({
        static_cast<unsigned char>(0x4A*0.78f + wheelPaint.r*0.22f),
        static_cast<unsigned char>(0x42*0.78f + wheelPaint.g*0.22f),
        static_cast<unsigned char>(0x38*0.78f + wheelPaint.b*0.22f), 255});
    Color padColor2 = dimmed({   // #2B2B2E base, rust warmed, alternating links
        static_cast<unsigned char>(0x2B*0.82f + 30 + wheelPaint.r*0.14f),
        static_cast<unsigned char>(0x2B*0.82f + 12 + wheelPaint.g*0.14f),
        static_cast<unsigned char>(0x2E*0.82f + 4 + wheelPaint.b*0.14f), 255});
    Color wheelBody = dimmed(wheelPaint);

    float cs = cosf(tank.hullYaw);
    float sn = sinf(tank.hullYaw);

    // Loop geometry: end-wheel radius fills the loop height, and the arcs are
    // tucked inside the hull's own length so nothing bulges past the
    // silhouette — the scan's baked-in track geometry ends up completely
    // hidden behind the continuous moving band.
    float loopH = yTop - yBot;
    float R = std::clamp(loopH*0.5f, 0.28f, 0.50f);
    float zHalf = std::max(0.5f, trackZHalf - R);
    float yAxle = yBot + R;
    float yTopRun = yAxle + R;

    float straight = 2.0f*zHalf;
    float arc = 3.14159265f*R;
    float perimeter = 2.0f*straight + 2.0f*arc;

    // Pads overlap heavily — zero gaps, so the band is a solid continuous
    // surface and none of the hull interior can show through.
    float spacing = 0.24f;
    int padCount = static_cast<int>(perimeter/spacing);
    if (padCount > 76) padCount = 76;

    for (float side = -1.0f; side <= 1.0f; side += 2.0f)
    {
        float lx = side*centerX;
        float sideScroll = side < 0.0f ? tank.trackScrollL : tank.trackScrollR;
        // Odometer → loop phase; positive speed moves bottom-run pads rearward,
        // which is what a driving track does relative to the hull.
        float phase = fmodf(fabsf(sideScroll), perimeter);
        if (sideScroll < 0.0f) phase = perimeter - phase;

        // Inner backing plate: fills the void behind the wheels so nothing
        // reads as hollow black. Dark machinery steel warmed toward the hull
        // paint — shadowed but unmistakably part of the machine. Set just
        // inboard of the wheel line.
        {
            Color plateColor = dimmed({
                static_cast<unsigned char>(98*0.55f + wheelPaint.r*0.45f),
                static_cast<unsigned char>(92*0.55f + wheelPaint.g*0.45f),
                static_cast<unsigned char>(80*0.55f + wheelPaint.b*0.45f), 255});
            float plateX = lx - side*0.06f;
            float plateLen = zHalf*2.0f + R*1.2f;
            float plateH = (yTop - yBot)*1.28f;
            float midY = yBot + plateH*0.42f;
            float bx = tank.position.x + plateX*cs + 0.0f*sn;
            float bz = tank.position.z - plateX*sn + 0.0f*cs;
            rlPushMatrix();
            rlTranslatef(bx, tank.position.y + midY, bz);
            rlRotatef(tank.hullYaw*RAD2DEG, 0.0f, 1.0f, 0.0f);
            DrawCube({0.0f, 0.0f, 0.0f}, 0.10f, plateH, plateLen, plateColor);
            rlPopMatrix();

            // Every real running gear is capped by a fender. Besides being the
            // correct silhouette, this thin hull-coloured shelf hides the scan
            // mesh's imperfect lower-side edges without covering the moving pads.
            float fenderX = lx + side*0.03f;
            float fx = tank.position.x + fenderX*cs + 0.0f*sn;
            float fz = tank.position.z - fenderX*sn + 0.0f*cs;
            rlPushMatrix();
            rlTranslatef(fx, tank.position.y + yTop + 0.03f, fz);
            rlRotatef(tank.hullYaw*RAD2DEG, 0.0f, 1.0f, 0.0f);
            DrawCube({0.0f, 0.0f, 0.0f}, padWidth + 0.22f, 0.075f, plateLen, dimmed(wheelPaint));
            rlPopMatrix();
        }

        for (int i = 0; i < padCount; ++i)
        {
            float s = fmodf(i*spacing + phase, perimeter);
            float lz, ly, tilt;
            if (s < straight)
            {
                lz = zHalf - s;
                ly = yBot;
                tilt = 0.0f;
            }
            else if (s < straight + arc)
            {
                float a = (s - straight)/R;  // 0..pi around rear sprocket
                lz = -zHalf - R*sinf(a);
                ly = yAxle - R*cosf(a);
                tilt = a*RAD2DEG;
            }
            else if (s < 2.0f*straight + arc)
            {
                float t = s - straight - arc;
                lz = -zHalf + t;
                ly = yTopRun;
                tilt = 180.0f;
            }
            else
            {
                float a = (s - 2.0f*straight - arc)/R;  // around front idler
                lz = zHalf + R*sinf(a);
                ly = yAxle + R*cosf(a);
                tilt = -a*RAD2DEG;
            }
            Vector3 world = {
                tank.position.x + lx*cs + lz*sn,
                tank.position.y + ly,
                tank.position.z - lx*sn + lz*cs,
            };
            rlPushMatrix();
            rlTranslatef(world.x, world.y, world.z);
            rlRotatef(tank.hullYaw*RAD2DEG, 0.0f, 1.0f, 0.0f);
            rlRotatef(tilt, 1.0f, 0.0f, 0.0f);
            // Alternating pad shading reads as individual links, not a slab.
            DrawCube({0.0f, 0.0f, 0.0f}, padWidth, 0.26f, 0.42f, (i & 1) ? padColor : padColor2);
            // Grouser teeth: the transverse rib every real track link carries —
            // it is most of what the eye recognises as "tank track".
            DrawCube({0.0f, -0.10f, 0.0f}, padWidth*0.92f, 0.09f, 0.10f, padColor2);
            rlPopMatrix();
        }

        // Running gear anatomy done right: the road wheels line the BOTTOM
        // of the loop — rims nearly touching the lower track run like the
        // real suspension — and the two big end wheels (front idler, rear
        // sprocket) fill the arcs. The loop ends up genuinely full of
        // machinery: there is no void left to read as a black hole.
        float loopH2 = yTop - yBot;
        float wheelR = loopH2*0.44f;             // big interleaved road wheels — near-touching, like the real overlapped suspension
        float roadY = yBot + wheelR*0.96f;       // bottoms kiss the lower run
        int wheelCount = std::max(4, static_cast<int>(trackZHalf/0.72f));
        auto drawWheel = [&](float wz, float wy, float wr, bool endWheel) {
            Vector3 world = {
                tank.position.x + lx*cs + wz*sn,
                tank.position.y + wy,
                tank.position.z - lx*sn + wz*cs,
            };
            float sp = sideScroll/wr;   // radians, true rolling contact on this side
            rlPushMatrix();
            rlTranslatef(world.x, world.y, world.z);
            rlRotatef(tank.hullYaw*RAD2DEG, 0.0f, 1.0f, 0.0f);
            rlRotatef(90.0f, 0.0f, 0.0f, 1.0f);
            rlRotatef(sp*RAD2DEG, 0.0f, 1.0f, 0.0f);
            // Rubber rim — dark but never void-black: real rubber in shadow
            // still reads brown-grey.
            DrawCylinder({0.0f, 0.0f, 0.0f}, wr, wr, 0.15f, 12, {86, 80, 72, 255});
            // Hull-painted wheel dish over it, slightly outboard — the steel
            // spans nearly the full face; rubber is only the thin rim band.
            float outX = side > 0.0f ? 0.06f : -0.06f;
            DrawCylinder({outX, 0.0f, 0.0f}, wr*0.90f, wr*0.90f, 0.05f, 12, wheelBody);
            // Bolt ring: a darker inner disc gives the dish its pressed shape.
            DrawCylinder({outX, 0.0f, 0.0f}, wr*0.50f, wr*0.50f, 0.055f, 12, dimmed({
                static_cast<unsigned char>(wheelPaint.r*0.55f + 20),
                static_cast<unsigned char>(wheelPaint.g*0.55f + 20),
                static_cast<unsigned char>(wheelPaint.b*0.55f + 18), 255}));
            // Spokes: crossed hull-painted bars rotating with the wheel.
            float spokeX = side > 0.0f ? 0.10f : -0.10f;
            DrawCube({spokeX, 0.0f, 0.0f}, 0.05f, wr*2.0f*0.84f, 0.09f, wheelBody);
            DrawCube({spokeX, 0.0f, 0.0f}, 0.05f, 0.09f, wr*2.0f*0.84f, wheelBody);
            if (endWheel)
            {
                // Sprocket teeth / idler hub: a second smaller dish outboard.
                float hubX = side > 0.0f ? 0.10f : -0.10f;
                DrawCylinder({hubX, 0.0f, 0.0f}, wr*0.34f, wr*0.34f, 0.06f, 10, wheelBody);
            }
            rlPopMatrix();
        };
        for (int wn = 0; wn < wheelCount; ++wn)
        {
            float wz = -zHalf + (wn + 0.5f)*(2.0f*zHalf/wheelCount);
            drawWheel(wz, roadY, wheelR, false);
        }
        // End wheels at the arc centres — slightly proud, they are the most
        // visible machinery on a real tank.
        drawWheel(-zHalf, yAxle, R*0.92f, true);   // rear sprocket
        drawWheel(+zHalf, yAxle, R*0.92f, true);   // front idler
    }
}


// Procedural armour schemes for scan tanks: each machine wears a finish from
// its nation's wartime palette and a pattern style (0 two-tone, 1 three-tone,
// 2 bands, 3 worn whitewash, 4 ambush). Palette, frequency, seed and road dust
// all vary by variant and tier, so two machines sharing a scan mesh never look
// alike. The pattern itself is evaluated in object space by warchaos.fs.
struct TankCamoScheme
{
    int style = 0;
    float scale = 0.60f;
    float seed = 0.0f;
    float dust = 0.30f;
    Color a{};
    Color b{};
    Color c{};
};

static Color ToneColor(Color c, float k)
{
    return Color{
        static_cast<unsigned char>(std::clamp(c.r*k, 0.0f, 255.0f)),
        static_cast<unsigned char>(std::clamp(c.g*k, 0.0f, 255.0f)),
        static_cast<unsigned char>(std::clamp(c.b*k, 0.0f, 255.0f)), 255};
}

static TankCamoScheme GetTankCamoScheme(const TankSpec& spec, int specIndex)
{
    TankCamoScheme s;
    int v = ((spec.camoVariant%5) + 5)%5;
    int tier = spec.tier;
    s.seed = static_cast<float>((specIndex*13 + 3)%97)*0.37f + v*0.11f;
    s.dust = 0.22f + 0.10f*static_cast<float>((specIndex*5)%4);
    auto setStyle = [&](int style) { s.style = style; };
    switch (spec.nation)
    {
        case Nation::Axis:
        {
            Color grey{48, 51, 54, 255}, dkGrey{34, 37, 40, 255};
            Color dunkel{170, 142, 88, 255}, oliv{76, 88, 52, 255}, rot{102, 66, 44, 255};
            Color white{206, 208, 202, 255};
            if (tier <= 3)
            {
                // Early Panzergrau: two-tone grey, the Blitzkrieg look.
                setStyle(v == 2 ? 2 : 0);
                s.a = grey; s.b = v == 2 ? dkGrey : ToneColor(grey, 0.78f); s.c = dkGrey;
                s.scale = v == 2 ? 1.05f : 0.72f;
            }
            else
            {
                switch (v)
                {
                    case 0: setStyle(1); s.a = dunkel; s.b = oliv; s.c = rot; s.scale = 0.62f; break;
                    case 1: setStyle(tier >= 7 ? 4 : 1); s.a = dunkel; s.b = oliv; s.c = rot; s.scale = 0.66f; break;
                    case 2: setStyle(3); s.a = tier <= 5 ? grey : dunkel; s.b = white; s.c = Color{186, 184, 172, 255}; s.scale = 0.55f; s.dust = 0.42f; break;
                    case 3: setStyle(2); s.a = Color{186, 160, 102, 255}; s.b = oliv; s.c = rot; s.scale = 1.15f; break;
                    default: setStyle(tier >= 8 ? 4 : 1); s.a = dunkel; s.b = oliv; s.c = rot; s.scale = 0.68f; break;
                }
            }
            break;
        }
        case Nation::SovietUnion:
        {
            Color green{56, 76, 38, 255}, dkGreen{36, 52, 26, 255};
            Color khaki{126, 112, 72, 255}, rot{92, 58, 38, 255};
            Color white{204, 206, 198, 255};
            switch (v)
            {
                case 0: setStyle(0); s.a = green; s.b = dkGreen; s.c = khaki; s.scale = 0.70f; break;
                case 1: setStyle(0); s.a = green; s.b = khaki; s.c = dkGreen; s.scale = 0.52f; break;
                case 2: setStyle(3); s.a = green; s.b = white; s.c = Color{184, 188, 178, 255}; s.scale = 0.55f; s.dust = 0.44f; break;
                case 3: setStyle(2); s.a = green; s.b = white; s.c = dkGreen; s.scale = 1.20f; break;
                default: setStyle(1); s.a = green; s.b = khaki; s.c = rot; s.scale = 0.58f; break;
            }
            if (tier >= 14)
            {
                // Cold-War T-54/55 line: deep olive with dark disruptive patches.
                setStyle(v == 2 ? 3 : 0);
                s.a = Color{62, 78, 48, 255};
                s.b = v == 2 ? Color{198, 200, 190, 255} : Color{38, 48, 32, 255};
                s.c = dkGreen; s.scale = 0.66f;
            }
            break;
        }
        case Nation::UnitedStates:
        {
            Color od{74, 82, 48, 255}, dkOd{50, 58, 36, 255};
            Color sand{142, 124, 82, 255}, brown{88, 66, 42, 255};
            Color white{204, 206, 198, 255};
            switch (v)
            {
                case 0: setStyle(0); s.a = od; s.b = dkOd; s.c = brown; s.scale = 0.62f; break;
                case 1: setStyle(1); s.a = od; s.b = dkOd; s.c = sand; s.scale = 0.60f; break;
                case 2: setStyle(0); s.a = sand; s.b = brown; s.c = od; s.scale = 0.56f; break;
                case 3: setStyle(3); s.a = od; s.b = white; s.c = Color{184, 186, 176, 255}; s.scale = 0.55f; s.dust = 0.40f; break;
                default: setStyle(1); s.a = od; s.b = dkOd; s.c = brown; s.scale = 0.64f; break;
            }
            if (tier >= 11)
            {
                // Patton line: olive with sand/earth disruptive patches.
                setStyle(v == 3 ? 4 : 1);
                s.a = od; s.b = dkOd; s.c = sand; s.scale = 0.58f;
            }
            break;
        }
        default: // Britain
        {
            Color bronze{48, 60, 36, 255}, dkB{32, 42, 26, 255};
            Color stone{140, 128, 94, 255}, slate{74, 86, 94, 255};
            Color sand{140, 122, 80, 255}, brown{78, 56, 38, 255};
            Color white{204, 206, 198, 255};
            switch (v)
            {
                case 0: setStyle(2); s.a = stone; s.b = slate; s.c = bronze; s.scale = 1.20f; break;   // Caunter
                case 1: setStyle(0); s.a = bronze; s.b = dkB; s.c = sand; s.scale = 0.66f; break;
                case 2: setStyle(1); s.a = sand; s.b = brown; s.c = bronze; s.scale = 0.58f; break;
                case 3: setStyle(3); s.a = bronze; s.b = white; s.c = Color{184, 186, 176, 255}; s.scale = 0.55f; s.dust = 0.40f; break;
                default: setStyle(1); s.a = bronze; s.b = dkB; s.c = brown; s.scale = 0.62f; break;
            }
            if (tier >= 6 && v == 0)
            {
                // Late-war Firefly/Comet/Centurion: bronze green with a dark overprint.
                setStyle(0); s.a = bronze; s.b = dkB; s.scale = 0.66f;
            }
            break;
        }
    }
    return s;
}


// Procedural fittings bolted onto the scan hulls. Everything is laid out in
// metres in the hull frame (origin on the dirt under the hull centre, +z
// forward) and the turret frame (origin at the turret ring), using deck
// heights measured from the mesh itself. Layout choices are hashed from the
// spec index so every tier sharing a scan carries a different load-out:
// skirts, logs, unditching beams, fuel drums, spare track links, stowage
// boxes, bedrolls, jerry cans, spare wheels, cupola guns and whip antennas.
static void DrawScanTankFittings(const Tank& tank, const TankSpec& spec, const TankVisuals& vis,
                                 const TankModelAsset& modelAsset, float scaleY,
                                 Color body, Color camo, const Vector3& pivotWorld, float turretAngle)
{
    const int specIndex = tank.specIndex;
    unsigned h = static_cast<unsigned>(specIndex)*2654435761u + 0x9e3779b9u;
    auto pick = [&h](int n) -> int {
        h = h*1664525u + 1013904223u;
        return static_cast<int>((h >> 16)%static_cast<unsigned>(std::max(1, n)));
    };
    std::string mid = spec.modelId ? spec.modelId : "";
    bool isAxis = spec.nation == Nation::Axis;
    bool isSoviet = spec.nation == Nation::SovietUnion;
    bool isUS = spec.nation == Nation::UnitedStates;
    bool isUK = spec.nation == Nation::Britain;
    int tier = spec.tier;

    bool skirts = vis.sideSkirts
        || (isAxis && (mid == "panzer" || mid == "tiger") && tier >= 4 && pick(3) != 0)
        || (mid == "sherman" && pick(5) == 0);
    bool logs = isSoviet && pick(3) != 0;
    bool beam = isSoviet && !logs && pick(2) == 0;
    bool drums = isSoviet && (mid == "kv2" || tier >= 4) && pick(3) != 0;
    bool spareTracks = pick(4) != 0;
    bool bedroll = (isUS || isUK) && pick(3) != 0;
    bool jerryCans = (isAxis || isUS || isUK) && pick(3) != 0;
    bool stowageBox = pick(4) != 0;
    bool spareWheel = (mid == "tiger" || mid == "panzer") && pick(2) == 0;
    bool cupolaMG = (isUS || (isUK && tier >= 7)) && pick(2) == 0;
    bool antenna = isAxis || isUK || (isUS && tier >= 7) || pick(4) == 0;
    bool smoke = isAxis && tier >= 8;
    bool bustleBin = (mid == "tiger" || mid == "panzer" || isUK) && pick(3) != 0;
    bool tools = pick(3) != 0;
    int layoutA = pick(7);
    int layoutB = pick(7);

    const float wear = tank.wreck ? 0.36f : 1.0f;
    auto C = [wear](Color c, float k = 1.0f) { return ToneColor(c, k*wear); };
    // Match the camo shader's albedo gain so bolted-on parts and skirts sit
    // in the same paint tone as the hull instead of reading as darker slabs.
    Color paintA = C(body, 1.42f);
    Color paintB = C(camo, 1.38f);
    Color paintDark = C(body, 1.02f);
    Color steel = C({62, 60, 55, 255});
    Color steelDark = C({40, 39, 36, 255});
    Color wood = C({104, 78, 46, 255});
    Color woodDark = C({72, 54, 34, 255});
    Color canvas = C({118, 108, 82, 255});
    Color rust = C({86, 54, 36, 255});
    Color lens = C({214, 206, 164, 255});
    Color jet = C({44, 48, 38, 255});

    float halfW = spec.width*0.5f;
    float hullHalfW = std::max(0.35f, halfW - 0.42f);
    float roofY = std::max(0.75f, (modelAsset.hullRoof + modelAsset.groundClearance)*scaleY);
    float fenderY = std::clamp(roofY*0.70f, 0.50f, roofY - 0.22f);
    float frontZ = spec.length*0.5f;
    float rearZ = -spec.length*0.5f;

    // ---- Hull frame ----
    rlPushMatrix();
    rlTranslatef(tank.position.x, tank.position.y, tank.position.z);
    rlRotatef(tank.hullYaw*RAD2DEG, 0.0f, 1.0f, 0.0f);

    // Side skirts: armoured plates hung over the upper track run.
    if (skirts)
    {
        int panels = 4;
        float span = spec.length*0.74f;
        float panelL = span/panels - 0.06f;
        for (float side : {-1.0f, 1.0f})
        {
            for (int i = 0; i < panels; ++i)
            {
                float z = -span*0.5f + (i + 0.5f)*(span/panels);
                Color pc = ((i + (side > 0 ? 1 : 0) + layoutA) % 3 == 0) ? paintB : paintA;
                rlPushMatrix();
                rlTranslatef(side*(halfW - 0.01f), fenderY + 0.10f, z);
                DrawCube({0, 0, 0}, 0.07f, 0.68f, panelL, pc);
                DrawCube({side*0.035f, 0.335f, 0.0f}, 0.05f, 0.04f, panelL*0.98f, steelDark);
                rlPopMatrix();
            }
        }
    }

    // Fender stowage boxes.
    if (stowageBox)
    {
        for (float side : {-1.0f, 1.0f})
        {
            if ((side < 0.0f ? (layoutA % 3 == 0) : (layoutB % 4 == 0))) continue;
            float z = -spec.length*(0.24f + 0.05f*(side > 0 ? layoutA%3 : layoutB%3));
            float len = 0.50f + 0.10f*(side > 0 ? layoutB%4 : layoutA%4);
            rlPushMatrix();
            rlTranslatef(side*(halfW - 0.27f), fenderY + 0.11f, z);
            DrawCube({0, 0, 0}, 0.34f, 0.22f, len, paintDark);
            DrawCube({0, 0.12f, 0}, 0.35f, 0.03f, len*0.96f, paintA);
            rlPopMatrix();
        }
    }

    // Jerry cans clamped to the fenders.
    if (jerryCans)
    {
        for (int i = 0; i < 2; ++i)
        {
            float side = (i == 0) ? -1.0f : 1.0f;
            float z = -spec.length*0.33f + 0.14f*(layoutA - 3 + i);
            rlPushMatrix();
            rlTranslatef(side*(halfW - 0.25f), fenderY + 0.20f, z);
            DrawCube({0, 0, 0}, 0.16f, 0.34f, 0.26f, jet);
            DrawCube({0, 0.19f, 0}, 0.07f, 0.05f, 0.12f, steelDark);
            DrawCube({0.06f, 0.03f, 0}, 0.04f, 0.30f, 0.15f, ToneColor(jet, 0.75f));
            rlPopMatrix();
        }
    }

    // Soviet log stowage along the upper hull sides.
    if (logs)
    {
        float logLen = spec.length*0.62f;
        for (float side : {-1.0f, 1.0f})
        {
            float zc = -spec.length*0.06f + (side > 0 ? 0.0f : 0.1f);
            float logY = fenderY + 0.26f;
            rlPushMatrix();
            rlTranslatef(side*(hullHalfW + 0.09f), logY, zc - logLen*0.5f);
            rlRotatef(90.0f, 1.0f, 0.0f, 0.0f);
            DrawCylinder({0, 0, 0}, 0.105f, 0.12f, logLen, 7, wood);
            rlPopMatrix();
            // Two steel straps over each log.
            for (float zs : {-logLen*0.28f, logLen*0.20f})
            {
                rlPushMatrix();
                rlTranslatef(side*(hullHalfW + 0.09f), logY, zc + zs);
                DrawCube({0, 0, 0}, 0.25f, 0.27f, 0.05f, steelDark);
                rlPopMatrix();
            }
        }
    }

    // Soviet unditching beam: the classic wooden self-recovery plank.
    if (beam)
    {
        float bl = spec.length*0.72f;
        for (float side : {-1.0f, 1.0f})
        {
            rlPushMatrix();
            rlTranslatef(side*(hullHalfW + 0.09f), roofY - 0.02f, -spec.length*0.02f);
            DrawCube({0, 0, 0}, 0.16f, 0.20f, bl, woodDark);
            DrawCube({0, 0, bl*0.42f}, 0.19f, 0.23f, 0.07f, steelDark);
            DrawCube({0, 0, -bl*0.42f}, 0.19f, 0.23f, 0.07f, steelDark);
            rlPopMatrix();
        }
    }

    // External fuel drums (KV/IS family) carried on the hull flanks.
    if (drums)
    {
        for (float side : {-1.0f, 1.0f})
        {
            float zc = rearZ + 1.05f;
            float r = 0.22f;
            float dl = 0.78f;
            rlPushMatrix();
            rlTranslatef(side*(hullHalfW + 0.06f), roofY*0.80f, zc - dl*0.5f);
            rlRotatef(90.0f, 1.0f, 0.0f, 0.0f);
            DrawCylinder({0, 0, 0}, r, r, dl, 10, paintA);
            DrawCylinder({0, dl*0.30f, 0}, r + 0.015f, r + 0.015f, 0.045f, 10, steelDark);
            DrawCylinder({0, dl*0.64f, 0}, r + 0.015f, r + 0.015f, 0.045f, 10, steelDark);
            rlPopMatrix();
        }
    }

    // Tow cable draped along both hull flanks.
    for (float side : {-1.0f, 1.0f})
    {
        float y = roofY - 0.20f;
        Vector3 a = {side*(hullHalfW + 0.04f), y, rearZ*0.72f};
        Vector3 b = {side*(hullHalfW + 0.04f), y, frontZ*0.55f};
        DrawCylinderEx(a, b, 0.030f, 0.030f, 6, steel);
        DrawSphere({b.x, b.y - 0.05f, b.z}, 0.065f, steel);
        DrawSphere({a.x, a.y - 0.03f, a.z}, 0.055f, steel);
    }

    // Shovel / pry bar strapped to a fender.
    if (tools)
    {
        float toolSide = (layoutA & 1) ? 1.0f : -1.0f;
        float toolLen = 1.0f;
        float z0 = frontZ*0.36f;
        float tx = toolSide*(halfW - 0.25f);
        rlPushMatrix();
        rlTranslatef(tx, fenderY + 0.055f, z0 - toolLen*0.5f);
        rlRotatef(90.0f, 1.0f, 0.0f, 0.0f);
        DrawCylinder({0, 0, 0}, 0.03f, 0.03f, toolLen, 5, wood);
        rlPopMatrix();
        rlPushMatrix();
        rlTranslatef(tx, fenderY + 0.075f, z0 + toolLen*0.5f);
        DrawCube({0, 0, 0}, 0.17f, 0.035f, 0.28f, steel);
        rlPopMatrix();
    }

    // Spare track links laid across the nose plate.
    if (spareTracks)
    {
        float tilt = vis.slopedGlacis ? -38.0f : -18.0f;
        for (int i = 0; i < 2; ++i)
        {
            rlPushMatrix();
            rlTranslatef((i == 0 ? -1.0f : 1.0f)*hullHalfW*0.42f, roofY*0.79f, frontZ*0.86f);
            rlRotatef(tilt, 1.0f, 0.0f, 0.0f);
            DrawCube({0, 0, 0}, 0.50f, 0.10f, 0.34f, steelDark);
            DrawCube({0, 0, 0}, 0.09f, 0.12f, 0.36f, steel);
            rlPopMatrix();
        }
    }

    // Headlights on the front fenders.
    for (float side : {-1.0f, 1.0f})
    {
        rlPushMatrix();
        rlTranslatef(side*(halfW - 0.32f), fenderY + 0.14f, frontZ - 0.32f);
        DrawCube({0, -0.02f, -0.07f}, 0.19f, 0.19f, 0.16f, paintDark);
        DrawSphere({0, 0, 0.03f}, 0.10f, lens);
        rlPopMatrix();
    }

    // Exhaust pipes low on the rear plate.
    if (isAxis || isSoviet || layoutB % 2 == 0)
    {
        for (float side : {-1.0f, 1.0f})
        {
            rlPushMatrix();
            rlTranslatef(side*spec.width*0.22f, fenderY + 0.05f, rearZ + 0.02f);
            rlRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
            DrawCylinder({0, 0, 0}, 0.085f, 0.095f, 0.36f, 8, rust);
            rlPopMatrix();
        }
    }

    // Spare road wheel carried on the engine deck.
    if (spareWheel)
    {
        float wz = rearZ + spec.length*0.23f;
        float wy = roofY + 0.02f;
        DrawCylinder({0.0f, wy, wz}, 0.36f, 0.36f, 0.085f, 14, steelDark);
        DrawCylinder({0.0f, wy - 0.01f, wz}, 0.23f, 0.23f, 0.105f, 12, paintDark);
        DrawCylinder({0.0f, wy - 0.02f, wz}, 0.075f, 0.075f, 0.125f, 8, steel);
    }

    rlPopMatrix();

    // ---- Turret frame ----
    rlPushMatrix();
    rlTranslatef(pivotWorld.x, pivotWorld.y, pivotWorld.z);
    rlRotatef(turretAngle, 0.0f, 1.0f, 0.0f);

    float turretW = spec.width*(vis.bigTurret ? 0.56f : 0.46f);
    float turretRoof = std::clamp(modelAsset.turretTop*scaleY, 0.62f, 1.34f);
    float turretRear = -spec.length*(vis.bigTurret ? 0.24f : 0.20f) - 0.10f;

    // Wartime recognition markings. The scan meshes arrive as bare museum
    // metal, while period photographs are full of Balkan crosses, red stars,
    // Allied white stars and hand-painted turret numbers. These markings are
    // thin geometric decals in the turret frame, so they rotate exactly with
    // the scanned turret and inherit the same weathering dimming as fittings.
    auto drawSideCross = [&](float side, float cy, float cz, float radius) {
        float x = side*(turretW*0.56f + 0.018f);
        float thick = 0.026f;
        DrawCube({x, cy, cz}, thick, radius*0.30f, radius*1.72f, {218, 216, 204, 255});
        DrawCube({x, cy, cz}, thick, radius*1.36f, radius*0.34f, {218, 216, 204, 255});
        DrawCube({x + side*0.006f, cy, cz}, thick, radius*0.20f, radius*1.42f, {22, 23, 22, 255});
        DrawCube({x + side*0.006f, cy, cz}, thick, radius*1.12f, radius*0.22f, {22, 23, 22, 255});
    };
    auto drawSideStar = [&](float side, float cy, float cz, float radius, Color star, bool disk) {
        float x = side*(turretW*0.56f + 0.022f);
        if (disk)
        {
            rlPushMatrix();
            rlTranslatef(x, cy, cz);
            rlRotatef(90.0f, 0.0f, 0.0f, 1.0f);
            DrawCylinder({0, 0, 0}, radius*0.92f, radius*0.92f, 0.025f, 18, {28, 48, 70, 255});
            rlPopMatrix();
        }
        for (int arm = 0; arm < 5; ++arm)
        {
            float angle = (-90.0f + arm*72.0f)*DEG2RAD;
            float dy = cosf(angle)*radius*0.31f;
            float dz = sinf(angle)*radius*0.31f;
            rlPushMatrix();
            rlTranslatef(x + side*0.015f, cy + dy, cz + dz);
            rlRotatef(angle*RAD2DEG, 1.0f, 0.0f, 0.0f);
            DrawCube({0, 0, 0}, 0.028f, radius*0.16f, radius*0.68f, star);
            rlPopMatrix();
        }
    };
    auto drawSideDigit = [&](int digit, float side, float cy, float cz, float scale, Color color) {
        static constexpr unsigned char segments[10] = {
            0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F
        };
        unsigned char mask = segments[std::clamp(digit, 0, 9)];
        float x = side*(turretW*0.56f + 0.034f);
        float h = scale;
        float w = scale*0.62f;
        float bar = scale*0.105f;
        float thick = 0.026f;
        auto horizontal = [&](float yy, float zz) {
            DrawCube({x, cy + yy, cz + zz}, thick, bar, w, color);
        };
        auto vertical = [&](float yy, float zz) {
            DrawCube({x, cy + yy, cz + zz}, thick, h*0.46f, bar, color);
        };
        if (mask & 0x01) horizontal(h*0.50f, 0.0f);
        if (mask & 0x02) vertical(h*0.25f, w*0.46f);
        if (mask & 0x04) vertical(-h*0.25f, w*0.46f);
        if (mask & 0x08) horizontal(-h*0.50f, 0.0f);
        if (mask & 0x10) vertical(-h*0.25f, -w*0.46f);
        if (mask & 0x20) vertical(h*0.25f, -w*0.46f);
        if (mask & 0x40) horizontal(0.0f, 0.0f);
    };
    auto drawTurretNumber = [&](int number, float side, float cy, float cz, float scale, Color color) {
        int hundreds = (number/100)%10;
        int tens = (number/10)%10;
        int ones = number%10;
        float spacing = scale*0.72f;
        drawSideDigit(hundreds, side, cy, cz - spacing, scale, color);
        drawSideDigit(tens, side, cy, cz, scale, color);
        drawSideDigit(ones, side, cy, cz + spacing, scale, color);
    };

    if (bustleBin)
    {
        rlPushMatrix();
        rlTranslatef(0.0f, turretRoof*0.44f, turretRear - 0.18f);
        DrawCube({0, 0, 0}, turretW*0.88f, 0.34f, 0.40f, paintA);
        DrawCube({0, 0.19f, 0}, turretW*0.92f, 0.035f, 0.42f, paintDark);
        DrawCube({0, -0.19f, 0}, turretW*0.90f, 0.035f, 0.40f, steelDark);
        rlPopMatrix();
    }
    if (bedroll)
    {
        rlPushMatrix();
        rlTranslatef(turretW*0.40f, turretRoof*0.36f, turretRear - 0.04f);
        rlRotatef(90.0f, 0.0f, 0.0f, 1.0f);
        DrawCylinder({0, 0, 0}, 0.135f, 0.135f, turretW*0.80f, 9, canvas);
        rlPopMatrix();
        // Two straps around the roll.
        for (float sx : {-turretW*0.22f, turretW*0.20f})
        {
            rlPushMatrix();
            rlTranslatef(sx, turretRoof*0.36f, turretRear - 0.04f);
            DrawCube({0, 0, 0}, 0.045f, 0.29f, 0.29f, steelDark);
            rlPopMatrix();
        }
    }

    // Commander's cupola with vision blocks, plus loader's hatch opposite.
    {
        float cx = (vis.bigTurret ? 1.0f : -1.0f)*turretW*0.25f;
        float cz = vis.bigTurret ? -0.04f : 0.10f;
        rlPushMatrix();
        rlTranslatef(cx, turretRoof - 0.02f, cz);
        DrawCylinder({0, 0, 0}, 0.24f, 0.27f, 0.16f, 10, paintA);
        DrawCylinder({0, 0.16f, 0}, 0.265f, 0.265f, 0.04f, 10, paintDark);
        for (int k = 0; k < 5; ++k)
        {
            float a = static_cast<float>(k)/5.0f*2.0f*PI + 0.3f;
            rlPushMatrix();
            rlTranslatef(cosf(a)*0.255f, 0.095f, sinf(a)*0.255f);
            rlRotatef(-a*RAD2DEG + 90.0f, 0.0f, 1.0f, 0.0f);
            DrawCube({0, 0, 0}, 0.10f, 0.045f, 0.03f, lens);
            rlPopMatrix();
        }
        rlPopMatrix();

        if (cupolaMG)
        {
            // Pintle-mounted heavy machine gun.
            rlPushMatrix();
            rlTranslatef(cx + turretW*0.12f, turretRoof + 0.20f, cz + 0.02f);
            DrawCylinder({0, 0, 0}, 0.035f, 0.045f, 0.24f, 6, steelDark);
            rlRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
            DrawCylinder({0, 0.10f, 0}, 0.028f, 0.032f, 0.72f, 6, steelDark);
            DrawCylinder({0, 0.34f, 0}, 0.085f, 0.075f, 0.14f, 8, jet);
            rlPopMatrix();
        }

        float hx = -cx*1.15f;
        float hz = vis.bigTurret ? 0.08f : -0.02f;
        rlPushMatrix();
        rlTranslatef(hx, turretRoof - 0.01f, hz);
        DrawCylinder({0, 0, 0}, 0.21f, 0.22f, 0.055f, 10, paintDark);
        DrawCube({hx > 0 ? -0.13f : 0.13f, 0.06f, 0.0f}, 0.15f, 0.03f, 0.06f, steelDark);
        rlPopMatrix();
    }

    // Spare track links hung on the turret flanks (Axis late-war practice).
    if (isAxis && layoutA % 2 == 0)
    {
        for (float side : {-1.0f, 1.0f})
        {
            for (int i = 0; i < 2; ++i)
            {
                rlPushMatrix();
                rlTranslatef(side*(turretW*0.52f), turretRoof*0.34f, -0.16f + i*0.36f);
                DrawCube({0, 0, 0}, 0.09f, 0.30f, 0.30f, steelDark);
                DrawCube({0, 0, 0}, 0.11f, 0.08f, 0.32f, steel);
                rlPopMatrix();
            }
        }
    }

    // National recognition markings and three-digit tactical numbers. Their
    // placement mirrors period photographs: crosses and red stars mid-turret,
    // Allied stars slightly higher, and numbers toward the rear cheek.
    if (!tank.wreck)
    {
        int tacticalNumber = 101 + ((specIndex*37 + 41)%700);
        for (float side : {-1.0f, 1.0f})
        {
            float markY = turretRoof*0.42f;
            if (isAxis)
            {
                drawSideCross(side, markY, 0.10f, 0.26f);
                drawTurretNumber(tacticalNumber, side, markY, -0.58f, 0.20f, {226, 218, 188, 255});
            }
            else if (isSoviet)
            {
                drawSideStar(side, markY, 0.10f, 0.27f, {150, 28, 24, 255}, false);
                drawTurretNumber(tacticalNumber, side, markY, -0.56f, 0.19f, {220, 220, 206, 255});
            }
            else
            {
                bool disk = isUS;
                Color starColor = {222, 220, 204, 255};
                drawSideStar(side, markY + 0.03f, 0.08f, 0.25f, starColor, disk);
                if (isUK && spec.tier >= 5)
                    drawTurretNumber(tacticalNumber, side, markY, -0.55f, 0.18f, {218, 210, 178, 255});
            }
        }
    }

    // Smoke grenade launchers clustered on the turret cheeks.
    if (smoke)
    {
        for (float side : {-1.0f, 1.0f})
        {
            for (int i = 0; i < 3; ++i)
            {
                rlPushMatrix();
                rlTranslatef(side*(turretW*0.46f + 0.02f*i), turretRoof*0.55f, 0.10f + i*0.09f);
                rlRotatef(side*22.0f, 0.0f, 0.0f, 1.0f);
                rlRotatef(-28.0f, 1.0f, 0.0f, 0.0f);
                DrawCylinder({0, 0, 0}, 0.045f, 0.045f, 0.22f, 6, steel);
                rlPopMatrix();
            }
        }
    }

    // Whip antenna (and its base insulator) on the turret roof.
    if (antenna)
    {
        float ax = turretW*0.30f*(layoutB & 1 ? 1.0f : -1.0f);
        float az = turretRear + 0.24f;
        float ah = 1.55f + 0.14f*static_cast<float>(layoutA%4);
        rlPushMatrix();
        rlTranslatef(ax, turretRoof - 0.02f, az);
        DrawCylinder({0, 0, 0}, 0.045f, 0.055f, 0.13f, 6, steelDark);
        rlRotatef(5.0f, 1.0f, 0.0f, 0.0f);
        rlRotatef(-4.0f, 0.0f, 0.0f, 1.0f);
        DrawCylinder({0, 0.13f, 0}, 0.010f, 0.018f, ah, 5, steelDark);
        rlPopMatrix();
    }

    rlPopMatrix();
}


void DrawTankVehicle(const Tank& tank)
{
    const TankSpec& spec = GetTankSpec(tank.specIndex);
    const TankVisuals& vis = GetTankVisuals(tank.specIndex);
    TankCamoScheme scheme = GetTankCamoScheme(spec, tank.specIndex);
    Color body = scheme.a;
    Color camo = (scheme.style == 2) ? scheme.c : scheme.b;
    if (tank.wreck) { body = {42, 38, 36, 255}; camo = body; }
    if (tank.burning > 0.0f && !tank.wreck)
    {
        body.r = static_cast<unsigned char>(body.r*0.7f);
        body.g = static_cast<unsigned char>(body.g*0.55f);
        body.b = static_cast<unsigned char>(body.b*0.5f);
    }
    float length = spec.length;
    float width = spec.width;

    // Real scan model: hull wears the hull yaw, the turret spins freely at the
    // ring. Scaled so the model's length matches the machine's real length.
    TankModelAsset& modelAsset = GetTankModelAsset(spec.modelId);
    DrawBlobShadow(tank.position, width, length, tank.hullYaw, tank.wreck ? 0.55f : 1.0f);
    if (modelAsset.loaded)
    {
        float scale = length/modelAsset.modelLength;
        // Scan meshes carry baked vertex shading that multiplies the tint, so
        // the camo is brightened well past the primitive paint to compensate.
        // Scan meshes carry fully baked camo + shading in their vertex colours,
        // so the tint stays white — wreck and burn states still darken through it.
        float state = 1.0f;
        if (tank.wreck) state = 0.28f;
        else if (tank.burning > 0.0f) state = 0.55f;
        // Per-machine paint variation: a stable per-spec shift in warmth and
        // weathering, so two machines sharing a scan never look identical.
        float specJitter = static_cast<float>((tank.specIndex*37)%11 - 5)/5.0f;   // -1..1 stable per spec
        float warm = 1.0f + specJitter*0.07f;
        float fade_ = 1.0f - specJitter*0.05f;
        auto scaledTint = [state, warm, fade_](float k) {
            float base = 255.0f*k*state;
            unsigned char r = static_cast<unsigned char>(std::min(255.0f, base*warm));
            unsigned char g = static_cast<unsigned char>(std::min(255.0f, base*fade_));
            unsigned char b = static_cast<unsigned char>(std::min(255.0f, base*(2.0f - warm)*0.97f));
            return Color{r, g, b, 255};
        };
        // Palette and pattern carry the variant; the tint only darkens wrecks
        // and supplies the faint per-spec warmth shift.
        Color hullTint = scaledTint(1.0f);
        Color turretTint = scaledTint(0.95f);

        float camoOn = 1.0f;
        float camoParams[4] = {
            static_cast<float>(scheme.style), scheme.scale, scheme.seed, scheme.dust};
        float camoA[3] = {scheme.a.r/255.0f, scheme.a.g/255.0f, scheme.a.b/255.0f};
        float camoB[3] = {scheme.b.r/255.0f, scheme.b.g/255.0f, scheme.b.b/255.0f};
        float camoC[3] = {scheme.c.r/255.0f, scheme.c.g/255.0f, scheme.c.b/255.0f};

        // Width scales independently — same-family machines keep their real
        // proportions instead of sharing one silhouette.
        // scaleX maps model width onto the spec's true width directly; clamped
        // so extreme spec/model mismatches can't distort the machine comically.
        float scaleX = scale;
        if (modelAsset.hullWidth > 0.01f)
            scaleX = std::clamp(width/modelAsset.hullWidth, scale*0.80f, scale*1.25f);
        float scaleY = scale*sqrtf(scaleX/scale);  // height follows width partly — bulk reads in silhouette

        // Painted armour is matte, not chrome: the scene's full rim boost
        // (tuned for aircraft silhouettes) turns dark camo into a pale sky
        // mirror at grazing angles. Drop it for the scan hull/turret pass.
        if (g_locRimBoost >= 0)
        {
            rlDrawRenderBatchActive();
            float rimArmour = 0.10f;
            SetShaderValue(g_worldShader, g_locRimBoost, &rimArmour, SHADER_UNIFORM_FLOAT);
        }
        rlDisableBackfaceCulling();
        if (g_locDetailAmount >= 0)
        {
            rlDrawRenderBatchActive();
            float one = 1.0f;
            SetShaderValue(g_worldShader, g_locDetailAmount, &one, SHADER_UNIFORM_FLOAT);
            SetShaderValue(g_worldShader, g_locTreadActive, &one, SHADER_UNIFORM_FLOAT);
            float pitch = modelAsset.padPitch > 0.01f ? modelAsset.padPitch : 0.28f;
            float scanScale = std::max(scale, 0.01f);
            float offL = -tank.trackScrollL/(scanScale*pitch);   // negative: features travel with belt material
            float offR = -tank.trackScrollR/(scanScale*pitch);
            SetShaderValue(g_worldShader, g_locUvOffL, &offL, SHADER_UNIFORM_FLOAT);
            SetShaderValue(g_worldShader, g_locUvOffR, &offR, SHADER_UNIFORM_FLOAT);
            if (g_locTankCamo >= 0) SetShaderValue(g_worldShader, g_locTankCamo, &camoOn, SHADER_UNIFORM_FLOAT);
            if (g_locCamoParams >= 0) SetShaderValue(g_worldShader, g_locCamoParams, camoParams, SHADER_UNIFORM_VEC4);
            if (g_locCamoA >= 0) SetShaderValue(g_worldShader, g_locCamoA, camoA, SHADER_UNIFORM_VEC3);
            if (g_locCamoB >= 0) SetShaderValue(g_worldShader, g_locCamoB, camoB, SHADER_UNIFORM_VEC3);
            if (g_locCamoC >= 0) SetShaderValue(g_worldShader, g_locCamoC, camoC, SHADER_UNIFORM_VEC3);
        }
        Vector3 hullPos = tank.position;
        hullPos.y += modelAsset.groundClearance*scaleY;
        DrawModelEx(modelAsset.hull, hullPos, {0.0f, 1.0f, 0.0f}, tank.hullYaw*RAD2DEG,
                    {scaleX, scaleY, scale}, hullTint);

        // Pivot rotates with the hull; the turret itself faces its own yaw.
        Vector3 pivotLocal = {modelAsset.pivot.x*scaleX, modelAsset.pivot.y*scaleY, modelAsset.pivot.z*scale};
        float cosH = cosf(tank.hullYaw);
        float sinH = sinf(tank.hullYaw);
        Vector3 pivotWorld = {
            tank.position.x + pivotLocal.x*cosH + pivotLocal.z*sinH,
            tank.position.y + pivotLocal.y + modelAsset.groundClearance*scaleY,
            tank.position.z - pivotLocal.x*sinH + pivotLocal.z*cosH,
        };
        float turretAngle = tank.turretYaw*RAD2DEG;
        if (tank.wreck) rlPushMatrix();
        DrawModelEx(modelAsset.turret, pivotWorld, {0.0f, 1.0f, 0.0f}, turretAngle,
                    {scaleX, scaleY, scale}, turretTint);
        rlEnableBackfaceCulling();
        if (tank.wreck) rlPopMatrix();
        // Track layout in world units: the scan is scaled so the spec width
        // IS its widest point, so pads centred just inside width/2 sit flush
        // over the scan's own running gear — and because the band is
        // continuous, the baked-in static track is completely hidden behind
        // moving steel. Wheels wear the machine's own paint.
        // Batch flush: the scan hull drew with its own scroll offsets — then
        // uniforms reset so the mechanical overlay and the rest of the scene
        // are clean.
        if (g_locDetailAmount >= 0)
        {
            rlDrawRenderBatchActive();
            float zero = 0.0f;
            SetShaderValue(g_worldShader, g_locDetailAmount, &zero, SHADER_UNIFORM_FLOAT);
            SetShaderValue(g_worldShader, g_locTreadActive, &zero, SHADER_UNIFORM_FLOAT);
            SetShaderValue(g_worldShader, g_locUvOffL, &zero, SHADER_UNIFORM_FLOAT);
            SetShaderValue(g_worldShader, g_locUvOffR, &zero, SHADER_UNIFORM_FLOAT);
            if (g_locTankCamo >= 0) SetShaderValue(g_worldShader, g_locTankCamo, &zero, SHADER_UNIFORM_FLOAT);
        }

        // Stowage, skirts, drums, logs and antennae bolted onto the bare scan.
        DrawScanTankFittings(tank, spec, vis, modelAsset, scaleY, body, camo, pivotWorld, turretAngle);

        if (g_locRimBoost >= 0)
        {
            // Keep the running gear matte too: its backing plate is a flat
            // surface and full rim boost turned it into a blue sky mirror.
            rlDrawRenderBatchActive();
            float rimGear = 0.25f;
            SetShaderValue(g_worldShader, g_locRimBoost, &rimGear, SHADER_UNIFORM_FLOAT);
        }

        // The scan carries static road wheels baked into the mesh. Overlay the
        // measured running gear with genuinely rotating wheels and circulating
        // pads, using the scan's own dimensions transformed into world units.
        if (modelAsset.trackMeasured)
        {
            float overlayCenterX = modelAsset.trackCenterX*scaleX;
            float overlayWidth = std::max(0.44f, (modelAsset.trackOuterX - modelAsset.trackCenterX)*2.0f*scaleX + 0.18f);
            float overlayZHalf = std::max(0.8f, modelAsset.trackZHalf*scale - 0.10f);
            float overlayYBottom = std::max(0.02f, (modelAsset.trackYBottom + modelAsset.groundClearance)*scaleY);
            float overlayYTop = std::max(overlayYBottom + 0.46f, (modelAsset.trackYTop + modelAsset.groundClearance)*scaleY);
            DrawMovingTracks(tank, overlayCenterX, overlayWidth, overlayZHalf, overlayYBottom, overlayYTop, body);
        }
        if (g_locRimBoost >= 0)
        {
            rlDrawRenderBatchActive();
            float rimOn = 1.0f;
            SetShaderValue(g_worldShader, g_locRimBoost, &rimOn, SHADER_UNIFORM_FLOAT);
        }
        return;
    }

    // Primitive fallback tanks are flat-faced cubes; tame the grazing sky
    // reflection so their paint reads as paint instead of pale chrome.
    if (g_locRimBoost >= 0)
    {
        rlDrawRenderBatchActive();
        float rimFallback = 0.22f;
        SetShaderValue(g_worldShader, g_locRimBoost, &rimFallback, SHADER_UNIFORM_FLOAT);
    }

    // Primitive tanks wear the same procedural camo as the scan models.
    // tankCamo == 2 tells the shader to map world positions back into hull
    // space via camoFrame (anchor xyz + hull yaw), so every box of the hull
    // and turret lies under one continuous single-vehicle paint scheme.
    bool fallbackCamo = !tank.wreck && tank.burning <= 0.0f && g_locTankCamo >= 0 && g_locDetailAmount >= 0;
    if (fallbackCamo)
    {
        rlDrawRenderBatchActive();
        float one = 1.0f, two = 2.0f, zero = 0.0f;
        SetShaderValue(g_worldShader, g_locDetailAmount, &one, SHADER_UNIFORM_FLOAT);
        SetShaderValue(g_worldShader, g_locTreadActive, &zero, SHADER_UNIFORM_FLOAT);
        SetShaderValue(g_worldShader, g_locTankCamo, &two, SHADER_UNIFORM_FLOAT);
        float params[4] = {static_cast<float>(scheme.style), scheme.scale, scheme.seed, scheme.dust};
        float ca[3] = {scheme.a.r/255.0f, scheme.a.g/255.0f, scheme.a.b/255.0f};
        float cb[3] = {scheme.b.r/255.0f, scheme.b.g/255.0f, scheme.b.b/255.0f};
        float cc[3] = {scheme.c.r/255.0f, scheme.c.g/255.0f, scheme.c.b/255.0f};
        float frame[4] = {tank.position.x, tank.position.y, tank.position.z, tank.hullYaw};
        if (g_locCamoParams >= 0) SetShaderValue(g_worldShader, g_locCamoParams, params, SHADER_UNIFORM_VEC4);
        if (g_locCamoA >= 0) SetShaderValue(g_worldShader, g_locCamoA, ca, SHADER_UNIFORM_VEC3);
        if (g_locCamoB >= 0) SetShaderValue(g_worldShader, g_locCamoB, cb, SHADER_UNIFORM_VEC3);
        if (g_locCamoC >= 0) SetShaderValue(g_worldShader, g_locCamoC, cc, SHADER_UNIFORM_VEC3);
        if (g_locCamoFrame >= 0) SetShaderValue(g_worldShader, g_locCamoFrame, frame, SHADER_UNIFORM_VEC4);
    }
    Color fbBody = fallbackCamo ? ToneColor(body, 1.48f) : body;
    Color fbCamo = fallbackCamo ? ToneColor(camo, 1.42f) : camo;

    rlPushMatrix();
    rlTranslatef(tank.position.x, tank.position.y, tank.position.z);
    rlRotatef(tank.hullYaw*RAD2DEG, 0.0f, 1.0f, 0.0f);

    // Hull with nation-specific silhouette.
    rlPushMatrix();
    rlTranslatef(0.0f, 1.0f, 0.0f);
    DrawCube({0.0f, 0.0f, 0.0f}, width*0.82f, 0.75f, length*0.9f, fbBody);
    rlPopMatrix();

    if (vis.slopedGlacis)
    {
        // Steeply sloped wedge nose: the T-34/Panther/IS family look.
        rlPushMatrix();
        rlTranslatef(0.0f, 0.95f, length*0.40f);
        rlRotatef(-52.0f, 1.0f, 0.0f, 0.0f);
        DrawCube({0.0f, 0.0f, 0.0f}, width*0.8f, 0.12f, 1.35f, fbBody);
        rlPopMatrix();
    }
    else
    {
        // Gentle glacis plate.
        rlPushMatrix();
        rlTranslatef(0.0f, 1.05f, length*0.42f);
        rlRotatef(-24.0f, 1.0f, 0.0f, 0.0f);
        DrawCube({0.0f, 0.0f, 0.0f}, width*0.8f, 0.6f, 0.9f, fbBody);
        rlPopMatrix();
    }

    // Side skirts: thin plates over the upper run of the tracks.
    if (vis.sideSkirts)
    {
        Color skirtColor = fbCamo;
        for (float side = -1.0f; side <= 1.0f; side += 2.0f)
        {
            rlPushMatrix();
            rlTranslatef(side*(width*0.5f + 0.02f), 1.05f, 0.0f);
            DrawCube({0.0f, 0.0f, 0.0f}, 0.07f, 0.7f, length*0.88f, skirtColor);
            rlPopMatrix();
        }
    }

    // Disruptive camo blotches over the hull top and sides.
    if (vis.camoAmount > 0.0f && !tank.wreck && !fallbackCamo)
    {
        int blotchCount = static_cast<int>(vis.camoAmount*8.0f) + 2;
        for (int blotch = 0; blotch < blotchCount; ++blotch)
        {
            float seed = static_cast<float>((blotch*37 + spec.camoVariant*17)%11)/11.0f;
            float bx = (seed - 0.5f)*width*0.7f;
            float bz = (static_cast<float>((blotch*53)%13)/13.0f - 0.5f)*length*0.8f;
            rlPushMatrix();
            rlTranslatef(bx, 1.39f, bz);
            DrawCube({0.0f, 0.0f, 0.0f}, 0.5f + seed*0.5f, 0.03f, 0.5f + (1.0f - seed)*0.45f, fbCamo);
            rlPopMatrix();
        }
    }

    // ---- Stowage and fittings: the detail that reads as a real vehicle ----
    Color fittingColor = tank.wreck ? Color{36, 33, 31, 255} : Color{52, 54, 46, 255};
    Color metalColor = tank.wreck ? Color{30, 28, 26, 255} : Color{64, 62, 56, 255};

    // Mudguard fenders running the length of the hull over the tracks.
    for (float side = -1.0f; side <= 1.0f; side += 2.0f)
    {
        rlPushMatrix();
        rlTranslatef(side*(width*0.5f - 0.3f), 0.98f, 0.0f);
        DrawCube({0.0f, 0.0f, 0.0f}, 0.55f, 0.06f, length*0.97f, fbBody);
        rlPopMatrix();
    }

    // Driver and radio-operator hatches on the forward hull roof, periscope
    // boxes on top — the face of the machine.
    for (float side = -1.0f; side <= 1.0f; side += 2.0f)
    {
        rlPushMatrix();
        rlTranslatef(side*width*0.2f, 1.43f, length*0.28f);
        DrawCube({0.0f, 0.0f, 0.0f}, 0.42f, 0.1f, 0.5f, fittingColor);
        rlTranslatef(0.0f, 0.09f, 0.1f);
        DrawCube({0.0f, 0.0f, 0.0f}, 0.16f, 0.09f, 0.2f, metalColor);
        rlPopMatrix();
    }

    // Twin exhaust pipes low on the rear plate.
    for (float side = -1.0f; side <= 1.0f; side += 2.0f)
    {
        rlPushMatrix();
        rlTranslatef(side*width*0.22f, 1.15f, -length*0.5f + 0.05f);
        rlRotatef(90.0f, 1.0f, 0.0f, 0.0f);
        DrawCylinder({0.0f, 0.0f, 0.0f}, 0.09f, 0.09f, 0.5f, 6, metalColor);
        rlPopMatrix();
    }

    // Spare track links pinned to the glacis — field-expedient extra armour,
    // unmistakable in every photograph of the era.
    if (!vis.slopedGlacis)
    {
        rlPushMatrix();
        rlTranslatef(width*0.14f, 1.15f, length*0.47f);
        rlRotatef(-24.0f, 1.0f, 0.0f, 0.0f);
        DrawCube({0.0f, 0.0f, 0.0f}, 0.55f, 0.18f, 0.35f, fittingColor);
        rlPopMatrix();
    }

    // Stowage boxes and a tow cable along the rear fenders.
    rlPushMatrix();
    rlTranslatef(-width*0.5f + 0.3f, 1.14f, -length*0.33f);
    DrawCube({0.0f, 0.0f, 0.0f}, 0.42f, 0.26f, length*0.28f, fittingColor);
    rlPopMatrix();
    rlPushMatrix();
    rlTranslatef(width*0.5f - 0.3f, 1.1f, -length*0.2f);
    rlRotatef(90.0f, 1.0f, 0.0f, 0.0f);
    DrawCylinder({0.0f, 0.0f, 0.0f}, 0.05f, 0.05f, length*0.4f, 5, metalColor);
    rlPopMatrix();

    rlPopMatrix();

    // Turret rotates independently, in the world frame.
    rlPushMatrix();
    rlTranslatef(tank.position.x, tank.position.y + 1.55f, tank.position.z);
    if (tank.wreck) rlRotatef(4.0f, 1.0f, 0.0f, 0.0f);  // sagging gun on a dead tank
    rlRotatef(tank.turretYaw*RAD2DEG, 0.0f, 1.0f, 0.0f);
    rlTranslatef(0.0f, 0.0f, vis.turretForward*length);

    float turretW = width*(vis.bigTurret ? 0.62f : 0.52f);
    float turretH = vis.bigTurret ? 0.78f : 0.62f;
    // Cast turret body: a lower box with a curved/bevelled upper shell and a
    // mantlet collar around the gun root, instead of one bare slab.
    Color turretColor = ToneColor(fbBody, 0.90f);
    float turretL = length*(vis.bigTurret ? 0.42f : 0.34f);
    DrawCube({0.0f, -0.04f, -0.2f}, turretW*0.94f, turretH*0.72f, turretL, turretColor);
    DrawCube({0.0f, turretH*0.30f, -0.26f}, turretW*0.74f, turretH*0.40f, turretL*0.86f, fbBody);
    DrawCube({0.0f, 0.02f, turretL*0.28f}, turretW*0.46f, turretH*0.52f, 0.26f, ToneColor(fbBody, 0.78f));
    // Commander cupola and loader hatch on the turret roof.
    {
        rlPushMatrix();
        rlTranslatef(turretW*0.20f, turretH*0.52f, -0.36f);
        DrawCylinder({0.0f, 0.0f, 0.0f}, 0.16f, 0.18f, 0.16f, 9, fbBody);
        DrawCylinder({0.0f, 0.16f, 0.0f}, 0.185f, 0.185f, 0.03f, 9, ToneColor(fbBody, 0.72f));
        rlPopMatrix();
        rlPushMatrix();
        rlTranslatef(-turretW*0.20f, turretH*0.52f, -0.10f);
        DrawCylinder({0.0f, 0.0f, 0.0f}, 0.15f, 0.16f, 0.045f, 9, ToneColor(fbBody, 0.78f));
        rlPopMatrix();
    }
    // Turret bustle stowage bin and a stowed bedroll on the rear Cheeks.
    rlPushMatrix();
    rlTranslatef(0.0f, 0.02f, -turretL*0.5f - 0.22f);
    DrawCube({0.0f, 0.0f, 0.0f}, turretW*0.62f, turretH*0.42f, 0.34f, ToneColor(fbBody, 0.80f));
    rlPopMatrix();
    // Whip antenna on the turret roof.
    rlPushMatrix();
    rlTranslatef(turretW*0.30f, turretH*0.50f, -turretL*0.30f);
    DrawCylinder({0.0f, 0.0f, 0.0f}, 0.04f, 0.05f, 0.12f, 6, {44, 42, 38, 255});
    DrawCylinder({0.0f, 0.12f, 0.0f}, 0.014f, 0.022f, 1.55f, 5, {40, 40, 38, 255});
    rlPopMatrix();
    // Gun barrel with elevation, per-model length and thickness. Endpoints are
    // explicit in turret space (+z is the face of the turret), so there is no
    // rotation ambiguity.
    float barrelLength = length*vis.barrelLength;
    float elevSin = sinf(tank.gunElevation);
    float elevCos = cosf(tank.gunElevation);
    Color barrelColor = tank.wreck ? Color{35, 32, 30, 255} : Color{62, 60, 54, 255};
    Vector3 barrelStart = {0.0f, 0.1f, length*0.10f};
    Vector3 barrelEnd = {0.0f, 0.1f + elevSin*barrelLength, length*0.10f + elevCos*barrelLength};
    DrawCylinderEx(barrelStart, barrelEnd, vis.barrelRadius*1.5f, vis.barrelRadius*1.3f, 8, barrelColor);
    if (vis.muzzleBrake)
    {
        // Bulbous double-baffle brake at the muzzle.
        Vector3 brakeEnd = {barrelEnd.x, barrelEnd.y + elevSin*0.3f, barrelEnd.z + elevCos*0.3f};
        DrawCylinderEx(barrelEnd, brakeEnd, vis.barrelRadius*1.9f, vis.barrelRadius*1.9f, 8, barrelColor);
    }
    rlPopMatrix();
    if (fallbackCamo)
    {
        rlDrawRenderBatchActive();
        float zero = 0.0f;
        SetShaderValue(g_worldShader, g_locDetailAmount, &zero, SHADER_UNIFORM_FLOAT);
        SetShaderValue(g_worldShader, g_locTankCamo, &zero, SHADER_UNIFORM_FLOAT);
    }
    if (g_locRimBoost >= 0)
    {
        rlDrawRenderBatchActive();
        float rimGear = 0.25f;
        SetShaderValue(g_worldShader, g_locRimBoost, &rimGear, SHADER_UNIFORM_FLOAT);
    }
    DrawMovingTracks(tank, width*0.5f - 0.26f, 0.62f, length*0.5f - 0.42f, 0.04f, 0.94f, fbBody);
    if (g_locRimBoost >= 0)
    {
        rlDrawRenderBatchActive();
        float rimOn = 1.0f;
        SetShaderValue(g_worldShader, g_locRimBoost, &rimOn, SHADER_UNIFORM_FLOAT);
    }
}



void DrawTankShells(const std::vector<TankShell>& shells)
{
    for (const TankShell& shell : shells)
    {
        if (!shell.active) continue;
        Vector3 dir = SafeNormalize(shell.velocity);
        DrawLine3D(shell.position, shell.position - dir*4.0f, {255, 230, 170, 220});
        DrawSphere(shell.position, 0.12f, {255, 240, 200, 255});
    }
}



void DrawMenuStatBar(const char* label, float value, int x, int y, int width, float minimum, float maximum)
{
    float normalized = std::clamp((value - minimum)/(maximum - minimum), 0.0f, 1.0f);
    DrawText(label, x, y, 13, Color{205, 210, 205, 230});
    int labelWidth = std::max(45, MeasureText(label, 13) + 8);
    int barWidth = std::max(20, width - labelWidth);
    DrawRectangle(x + labelWidth, y + 3, barWidth, 8, Color{255, 255, 255, 28});
    DrawRectangle(x + labelWidth, y + 3, static_cast<int>(barWidth*normalized), 8, Color{225, 178, 70, 255});
}



// Localised shimmer of the 50 km battlefield containment field. Drawing four
// permanent walls across fifty kilometres would be needless overdraw, so the
// membrane materialises as a gridded section only around the pilot when they
// approach the boundary; the physics push exists whether it is visible or not.
void DrawBattlefieldForceField(Vector3 focus, float time)
{
    constexpr float halfExtent = kWorldSize*0.5f;
    constexpr float softStart = halfExtent - kBattlefieldForceFieldMargin;
    constexpr float visibleRange = 4300.0f;
    constexpr float panelLength = 5200.0f;

    float height = focus.y > 1000.0f ? 3600.0f : 1150.0f;
    float centreY = focus.y + height*0.05f;
    float y0 = centreY - height*0.5f;
    float y1 = centreY + height*0.5f;

    for (int wall = 0; wall < 4; ++wall)
    {
        bool xWall = wall < 2;
        float coordinate = xWall ? focus.x : focus.z;
        float side = wall%2 == 0 ? 1.0f : -1.0f;
        if (coordinate*side < softStart - visibleRange) continue;

        float proximity = std::clamp((coordinate*side - (softStart - visibleRange))/visibleRange, 0.0f, 1.0f);
        float contact = std::clamp((coordinate*side - softStart)/kBattlefieldForceFieldMargin, 0.0f, 1.0f);
        float pulse = 0.72f + 0.28f*sinf(time*4.8f + static_cast<float>(wall)*1.7f);
        float alphaFloat = (7.0f + 34.0f*proximity + 38.0f*contact)*pulse;
        unsigned char membraneAlpha = static_cast<unsigned char>(std::clamp(alphaFloat, 0.0f, 76.0f));
        unsigned char lineAlpha = static_cast<unsigned char>(std::clamp(alphaFloat*2.1f + 24.0f, 0.0f, 205.0f));
        Color membrane = {48, 205, 255, membraneAlpha};
        Color grid = contact > 0.0f ? Color{255, 180, 82, lineAlpha} : Color{100, 235, 255, lineAlpha};

        float otherCoordinate = xWall ? focus.z : focus.x;
        float maxCentre = halfExtent - panelLength*0.5f - 80.0f;
        otherCoordinate = std::clamp(otherCoordinate, -maxCentre, maxCentre);
        // Double-sided membrane quad. A cube depends on face winding and its
        // thin edge-on cap can vanish exactly when the pilot looks straight at
        // the wall; the containment field must instead be visible from either
        // side, every time.
        float along0 = otherCoordinate - panelLength*0.5f;
        float along1 = otherCoordinate + panelLength*0.5f;
        Vector3 q00 = xWall ? Vector3{side*halfExtent, y0, along0} : Vector3{along0, y0, side*halfExtent};
        Vector3 q10 = xWall ? Vector3{side*halfExtent, y0, along1} : Vector3{along1, y0, side*halfExtent};
        Vector3 q11 = xWall ? Vector3{side*halfExtent, y1, along1} : Vector3{along1, y1, side*halfExtent};
        Vector3 q01 = xWall ? Vector3{side*halfExtent, y1, along0} : Vector3{along0, y1, side*halfExtent};
        DrawQuad3D(q00, q10, q11, q01, membrane);

        // Hex-ish containment lattice: vertical posts and horizontal charge
        // lines. Lines are intentionally sparse enough to read at Mach speed.
        int verticalLines = 13;
        for (int i = 0; i < verticalLines; ++i)
        {
            float along = otherCoordinate - panelLength*0.5f + panelLength*static_cast<float>(i)/(verticalLines - 1);
            Vector3 a = xWall ? Vector3{side*halfExtent, y0, along} : Vector3{along, y0, side*halfExtent};
            Vector3 b = xWall ? Vector3{side*halfExtent, y1, along} : Vector3{along, y1, side*halfExtent};
            DrawLine3D(a, b, grid);
        }
        int horizontalLines = 7;
        for (int i = 0; i < horizontalLines; ++i)
        {
            float y = y0 + height*static_cast<float>(i)/(horizontalLines - 1);
            Vector3 a = xWall ? Vector3{side*halfExtent, y, otherCoordinate - panelLength*0.5f}
                              : Vector3{otherCoordinate - panelLength*0.5f, y, side*halfExtent};
            Vector3 b = xWall ? Vector3{side*halfExtent, y, otherCoordinate + panelLength*0.5f}
                              : Vector3{otherCoordinate + panelLength*0.5f, y, side*halfExtent};
            DrawLine3D(a, b, grid);
        }
    }
}

// Airfield flak battery: squat carriage, blast shield, twin barrels that
// track the gun's current aim point. Reads at distance as "something down
// there is about to shoot at me" — which is exactly the warning it should be.
void DrawAirfieldGuns()
{
    if (gAirfieldGuns == nullptr) return;
    for (const AirfieldGun& gun : *gAirfieldGuns)
    {
        if (!gun.active) continue;
        Vector3 base = gun.position;
        Color steel = {72, 78, 70, 255};
        Color darkSteel = {48, 52, 46, 255};
        // Turntable and outrigger base.
        DrawCylinder({base.x, base.y + 0.35f, base.z}, 1.9f, 2.2f, 0.7f, 8, darkSteel);
        DrawCylinder({base.x, base.y + 0.95f, base.z}, 1.1f, 1.4f, 0.55f, 8, steel);

        // Barrels pivot toward the aim point.
        Vector3 pivot = {base.x, base.y + 1.6f, base.z};
        Vector3 dir = SafeNormalize(gun.aimPoint - pivot, {0.0f, 0.3f, -1.0f});
        float yaw = atan2f(dir.x, dir.z);
        float pitch = asinf(std::clamp(dir.y, -1.0f, 1.0f));

        // Blast shield: a tilted plate facing the target.
        Vector3 shieldPos = pivot + dir*0.55f;
        DrawCubeV(shieldPos, {2.4f, 1.5f, 0.14f}, steel);

        // Twin barrels along the aim direction.
        Vector3 right = {cosf(yaw), 0.0f, -sinf(yaw)};
        float barrelLen = 3.1f;
        for (float side : {-0.28f, 0.28f})
        {
            Vector3 start = pivot + right*side + Vector3{0.0f, 0.1f, 0.0f};
            Vector3 end = start + dir*barrelLen;
            DrawCylinderEx(start, end, 0.09f, 0.11f, 6, darkSteel);
        }
        (void)pitch;
    }
}

// ---------------------------------------------------------------------------
// Levitating space stations (2030+ era): a flat flight deck on a slab hull,
// held up by four glowing graviton emitters. The deck reads as a runway —
// centreline dashes, threshold bars, rim lights — because that is what the
// pilot needs it to be at eight kilometres a minute.
// ---------------------------------------------------------------------------
void DrawSpaceStations()
{
    if (gAirfields == nullptr) return;
    bool anyStation = false;
    for (const Airfield& field : *gAirfields)
    {
        if (field.position.y >= 100.0f) { anyStation = true; break; }
    }
    if (!anyStation) return;

    for (const Airfield& field : *gAirfields)
    {
        if (field.position.y < 100.0f) continue;   // ground strip — not ours
        Vector3 c = field.position;
        float halfL = kStationDeckLength*0.5f;
        float halfW = kStationDeckWidth*0.5f;
        float hpFrac = field.hp/std::max(1.0f, field.maxHp);

        bool hostile = field.faction != 0;
        // Hostile stations are blackened red-brown battlements; friendly ones
        // are deep blue naval steel. Neither uses white paint: the bright
        // information comes from small coloured lights and runway markings,
        // so the structure reads as a dark machine against the black sky.
        Color hullDark = hostile ? Color{38, 29, 30, 255} : Color{34, 42, 54, 255};
        Color hullMid = hostile ? Color{72, 48, 42, 255} : Color{48, 64, 82, 255};
        Color deckPlate = hostile ? Color{44, 38, 39, 255} : Color{39, 47, 58, 255};
        Color panelLine = hostile ? Color{24, 20, 21, 255} : Color{22, 28, 35, 255};
        Color deckMarking = hostile ? Color{255, 132, 64, 255} : Color{86, 210, 255, 255};

        // Main deck slab: a shallow box, deck surface exactly at field.y —
        // darkened so the paintwork and lighting carry the picture, with deck
        // panel lines breaking the slab into plates.
        DrawCubeV({c.x, c.y - 2.5f, c.z}, {kStationDeckWidth, 5.0f, kStationDeckLength}, deckPlate);
        for (float pz = -halfL + 20.0f; pz < halfL - 10.0f; pz += 40.0f)
        {
            DrawCubeV({c.x, c.y + 0.02f, c.z + pz}, {kStationDeckWidth*0.94f, 0.06f, 0.8f}, panelLine);
        }
        for (int side = -1; side <= 1; side += 2)
        {
            DrawCubeV({c.x + side*(halfW - 2.0f), c.y + 0.02f, c.z}, {0.7f, 0.06f, kStationDeckLength*0.92f}, panelLine);
        }

        // ------------------------------------------------------------------
        // The hull proper: a cylindrical pressure vessel running the length
        // of the deck, with a bow dome and a stern engineering section — a
        // ship built for vacuum, not a brick.
        // ------------------------------------------------------------------
        float hullY = c.y - 14.0f;
        float hullR = 11.0f;
        Vector3 hullBow = {c.x, hullY, c.z - halfL*0.92f};
        Vector3 hullStern = {c.x, hullY, c.z + halfL*0.92f};
        DrawCylinderEx(hullBow, hullStern, hullR, hullR, 14, hullMid);
        // hull banding — structural ribs along the pressure vessel
        for (float t = 0.08f; t < 1.0f; t += 0.14f)
        {
            float zBand = hullBow.z + (hullStern.z - hullBow.z)*t;
            Vector3 bandA = {c.x, hullY, zBand - 0.9f};
            Vector3 bandB = {c.x, hullY, zBand + 0.9f};
            DrawCylinderEx(bandA, bandB, hullR*1.06f, hullR*1.06f, 14, hullDark);
        }
        // bow dome and sensor spike
        DrawSphere({c.x, hullY, c.z - halfL*0.98f}, hullR*0.96f, hullMid);
        DrawCylinderEx({c.x, hullY, c.z - halfL*0.99f}, {c.x, hullY, c.z - halfL*0.99f - 26.0f}, 0.5f, 0.12f, 6, hullDark);
        DrawSphere({c.x, hullY, c.z - halfL*0.99f - 26.5f}, 0.9f, {120, 220, 255, 255});

        // window strips: twin rows of warm lit ports along the hull flanks —
        // the single strongest "someone lives here" cue a station can carry
        for (int side = -1; side <= 1; side += 2)
        {
            for (float t = 0.06f; t < 0.95f; t += 0.022f)
            {
                float wz = hullBow.z + (hullStern.z - hullBow.z)*t;
                bool lit = (static_cast<int>(t*500.0f)%7) != 0;
                Color win = lit ? Color{255, 214, 140, 255} : Color{30, 34, 40, 255};
                DrawCubeV({c.x + side*hullR*0.88f, hullY + 2.0f, wz}, {0.5f, 0.8f, 1.6f}, win);
            }
        }

        // ------------------------------------------------------------------
        // Engineering section aft: thicker reactor drum, then the engine
        // cluster — three big thrust bells with glowing throats.
        // ------------------------------------------------------------------
        Vector3 drumA = {c.x, hullY, c.z + halfL*0.80f};
        Vector3 drumB = {c.x, hullY, c.z + halfL*0.97f};
        DrawCylinderEx(drumA, drumB, hullR*1.35f, hullR*1.25f, 14, hullDark);
        for (int ex = -1; ex <= 1; ++ex)
        {
            Vector3 bellA = {c.x + ex*7.0f, hullY, c.z + halfL*0.97f};
            Vector3 bellB = {c.x + ex*7.0f, hullY, c.z + halfL*0.97f + 12.0f};
            DrawCylinderEx(bellA, bellB, 3.0f, 5.2f, 10, {44, 48, 58, 255});
            // exhaust glow — the station keeps station with slow ion burns
            float flicker = 0.75f + 0.25f*sinf(static_cast<float>(GetTime())*7.0f + ex*2.1f);
            DrawSphere({bellB.x, bellB.y, bellB.z + 1.5f}, 3.4f,
                       {static_cast<unsigned char>(90*flicker + 30),
                        static_cast<unsigned char>(160*flicker + 40),
                        static_cast<unsigned char>(255*flicker), 255});
        }

        // ------------------------------------------------------------------
        // Habitat ring: a big rotating torus around the waist, built from
        // cylinder segments so it spins slowly — the classic sci-fi read.
        // ------------------------------------------------------------------
        {
            // Horizontal ring in the XZ plane: it reads as a spinning habitat
            // wheel from above without slicing through the flight deck. The
            // earlier vertical wheel looked dramatic in isolation but became
            // a runway-spanning arch that aircraft had to taxi underneath.
            float ringY = hullY - 4.0f;
            float ringZ = c.z - halfL*0.18f;
            float ringR = 25.0f;
            float spin = static_cast<float>(GetTime())*0.22f;
            int segs = 20;
            for (int i = 0; i < segs; ++i)
            {
                float a0 = spin + i*2.0f*PI/segs;
                float a1 = spin + (i + 1)*2.0f*PI/segs;
                Vector3 p0 = {c.x + cosf(a0)*ringR, ringY, ringZ + sinf(a0)*ringR};
                Vector3 p1 = {c.x + cosf(a1)*ringR, ringY, ringZ + sinf(a1)*ringR};
                DrawCylinderEx(p0, p1, 2.6f, 2.6f, 8, hullMid);
                // ring windows ride the rotation
                if ((i%2) == 0)
                {
                    Vector3 pm = {(p0.x + p1.x)*0.5f, ringY, (p0.z + p1.z)*0.5f};
                    DrawSphere({pm.x, pm.y + 2.8f, pm.z}, 0.7f, {255, 214, 140, 255});
                }
            }
            // spokes connecting ring to hull
            for (int i = 0; i < 4; ++i)
            {
                float a = spin + i*PI*0.5f;
                Vector3 outer = {c.x + cosf(a)*ringR, ringY, ringZ + sinf(a)*ringR};
                Vector3 inner = {c.x + cosf(a)*hullR*0.8f, ringY, ringZ + sinf(a)*hullR*0.8f};
                DrawCylinderEx(inner, outer, 1.1f, 1.4f, 6, hullDark);
            }
        }

        // ------------------------------------------------------------------
        // Radiator wings: vast flat panels on truss arms either side of the
        // engineering section, glowing dull ember-orange along the edges —
        // waste heat is the invisible problem of every real spacecraft.
        // ------------------------------------------------------------------
        for (int side = -1; side <= 1; side += 2)
        {
            float armZ = c.z + halfL*0.62f;
            DrawCylinderEx({c.x, hullY, armZ}, {c.x + side*44.0f, hullY, armZ}, 0.8f, 0.5f, 6, hullDark);
            Color radPanel = {64, 42, 34, 255};
            Color radEdge = {200, 90, 40, 255};
            for (int seg = 0; seg < 3; ++seg)
            {
                float px = c.x + side*(18.0f + seg*11.0f);
                DrawCubeV({px, hullY, armZ}, {9.5f, 0.4f, 26.0f}, radPanel);
                DrawCubeV({px, hullY + 0.25f, armZ - 13.0f}, {9.5f, 0.15f, 0.5f}, radEdge);
                DrawCubeV({px, hullY + 0.25f, armZ + 13.0f}, {9.5f, 0.15f, 0.5f}, radEdge);
            }
        }

        // ------------------------------------------------------------------
        // Antenna farm: thin masts rising from the deck edge aft, with
        // blinking beacon tips — the station breathes radio.
        // ------------------------------------------------------------------
        for (int i = 0; i < 4; ++i)
        {
            float az = c.z + halfL*0.30f + i*14.0f;
            float ax = c.x - halfW*0.42f;
            DrawCylinderEx({ax, c.y, az}, {ax, c.y + 14.0f + i*3.0f, az}, 0.3f, 0.1f, 5, hullDark);
            float blink = fmodf(static_cast<float>(GetTime())*1.4f + i*0.7f, 2.0f);
            if (blink < 1.0f)
            {
                DrawSphere({ax, c.y + 14.5f + i*3.0f, az}, 0.55f, {255, 80, 70, 255});
            }
        }

        // hangar mouth: a dark opening under the forward deck edge with a
        // warm interior glow spilling out — smallcraft live in there
        DrawCubeV({c.x, c.y - 5.5f, c.z - halfL + 2.0f}, {halfW*0.7f, 5.0f, 2.0f}, {12, 13, 16, 255});
        DrawCubeV({c.x, c.y - 5.5f, c.z - halfL + 3.2f}, {halfW*0.6f, 3.6f, 0.5f}, {255, 190, 110, 255});

        // keep the legacy tapered keel far below as shadow mass — it reads
        // as the shadowed understructure from above
        DrawCubeV({c.x, c.y - 26.5f, c.z}, {halfW*0.9f, 5.5f, halfL*0.9f}, hullDark);

        // Centreline dashes and threshold bars — the landing picture.
        for (float dz = -halfL + 24.0f; dz < halfL - 20.0f; dz += 26.0f)
        {
            DrawCubeV({c.x, c.y + 0.08f, c.z + dz}, {1.1f, 0.10f, 9.0f}, deckMarking);
        }
        for (int side = -1; side <= 1; side += 2)
        {
            float threshZ = c.z + static_cast<float>(side)*(halfL - 12.0f);
            for (int bar = -2; bar <= 2; ++bar)
            {
                DrawCubeV({c.x + bar*5.5f, c.y + 0.08f, threshZ}, {2.6f, 0.12f, 8.0f}, deckMarking);
            }
        }

        // Rim lights: alternating cyan/amber beads down both deck edges. Cheap
        // and exactly what a night carrier does.
        for (float dz = -halfL + 6.0f; dz <= halfL - 6.0f; dz += 15.0f)
        {
            bool cyan = (static_cast<int>((dz + halfL)/15.0f) % 2) == 0;
            Color bead = cyan ? Color{90, 220, 255, 255} : Color{255, 190, 90, 255};
            DrawSphere({c.x - halfW + 1.2f, c.y + 0.6f, c.z + dz}, 0.55f, bead);
            DrawSphere({c.x + halfW - 1.2f, c.y + 0.6f, c.z + dz}, 0.55f, bead);
        }

        // Island superstructure starboard-aft: bridge tower with a lit crown.
        float towerZ = c.z + halfL*0.35f;
        DrawCubeV({c.x + halfW*0.55f, c.y + 5.0f, towerZ}, {10.0f, 12.0f, 22.0f}, hullMid);
        DrawCubeV({c.x + halfW*0.55f, c.y + 13.0f, towerZ}, {7.0f, 5.0f, 14.0f}, hullDark);
        DrawCubeV({c.x + halfW*0.55f, c.y + 15.8f, towerZ}, {5.0f, 0.9f, 11.0f}, {110, 220, 255, 255});

        // Graviton emitters: four glow-discs under the hull corners, pulsing
        // with a slow breathing brightness. Damaged stations dim as the lift
        // cells burn out — a readable damage tell from across the map.
        float pulse = 0.75f + 0.25f*sinf(static_cast<float>(GetTime())*2.2f);
        float glow = hpFrac*pulse;
        Color emitter = {
            static_cast<unsigned char>(90*glow + 20),
            static_cast<unsigned char>(200*glow + 30),
            static_cast<unsigned char>(255*glow + 40), 255};
        for (int ex = -1; ex <= 1; ex += 2)
        {
            for (int ez = -1; ez <= 1; ez += 2)
            {
                Vector3 ringPos = {c.x + ex*halfW*0.55f, c.y - 31.5f, c.z + ez*halfL*0.38f};
                DrawCylinder(ringPos, 5.5f, 3.6f, 2.2f, 12, emitter);
                DrawSphere({ringPos.x, ringPos.y - 1.6f, ringPos.z}, 2.8f, emitter);
            }
        }

        // Island detail: radar arrays and a comms whip on the tower crown
        DrawCylinderEx({c.x + halfW*0.55f, c.y + 16.0f, towerZ}, {c.x + halfW*0.55f, c.y + 24.0f, towerZ}, 0.25f, 0.08f, 5, hullDark);
        float sweepBlink = fmodf(static_cast<float>(GetTime())*1.1f, 2.4f);
        if (sweepBlink < 0.9f) DrawSphere({c.x + halfW*0.55f, c.y + 24.4f, towerZ}, 0.5f, {255, 90, 80, 255});
        DrawCubeV({c.x + halfW*0.55f, c.y + 18.5f, towerZ}, {6.5f, 0.5f, 2.2f}, hullDark);
        // bridge windows — a band of warm light across the tower face
        for (int w = -2; w <= 2; ++w)
        {
            DrawCubeV({c.x + halfW*0.55f - 5.05f, c.y + 13.5f, towerZ + w*2.4f}, {0.3f, 0.7f, 1.5f}, {255, 214, 140, 255});
        }
    }

    // Immediate-mode geometry is batched: force the station to rasterise before
    // the aircraft pass raises rimBoost for polished silhouettes. Without this
    // flush the later uniform applies retroactively to the queued station and
    // every dark plate becomes a white mirror.
    rlDrawRenderBatchActive();
}
