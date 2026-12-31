#version 330

in vec2 fragTexCoord;
in vec3 fragNormal;
in vec4 fragColor;
in vec3 fragWorldPos;
in vec3 fragObjPos;
in vec3 fragObjNormal;

uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform vec3 viewPos;
uniform vec3 sunDir;        // direction TOWARD the sun
uniform vec3 sunColor;
uniform vec3 skyAmbient;
uniform vec3 groundAmbient;
uniform vec3 fogColor;
uniform float fogDensity;
uniform float specStrength;
uniform float detailAmount;   // 1 on armour — zimmerit grain, cast texture
uniform float uvOffL;         // tread UV scroll, left track — odometer driven
uniform float uvOffR;         // tread UV scroll, right track
uniform float treadActive;    // 1 while drawing a tank — gates the tread branch
uniform float groundAdjust;   // 1 on open terrain — asphalt and concrete skip the pasture toning
uniform float rimBoost;       // per-draw control: vehicles flash bright rims, terrain keeps a whisper

// Sun shadow mapping: orthographic depth pass centred on the camera. The
// world position is reprojected into light space and compared against the
// depth texture with a small PCF kernel.
uniform sampler2D shadowMap;
uniform mat4 lightVP;
uniform float shadowActive;   // 1 once a valid depth pass exists this frame
uniform vec2 shadowTexel;     // 1/resolution

// Dynamic point lights — explosions, fires, muzzle flashes, afterburners.
// Registered per frame from live game state: rgb colour, radius in alpha.
uniform int dynLightCount;
uniform vec3 dynLightPos[10];
uniform vec4 dynLightColor[10];

// Procedural armour paint (scan tanks). Every machine gets its own palette and
// pattern style from the client; the pattern is evaluated in object space so it
// stays welded to the hull and never swims with movement.
uniform float tankCamo;       // 1 while drawing a scan-tank hull/turret
uniform vec4 camoParams;      // x style, y pattern scale, z seed, w road-dust amount
uniform vec3 camoColorA;      // base coat
uniform vec3 camoColorB;      // disruptive colour 1
uniform vec3 camoColorC;      // disruptive colour 2 / wear highlight
uniform vec4 camoFrame;       // primitive tanks: world anchor xyz + hull yaw (tankCamo == 2)

out vec4 finalColor;

// Cheap value noise — breaks up flat albedo so nothing looks like plastic.
float hash(vec3 p)
{
    p = fract(p*0.3183099 + vec3(0.1, 0.2, 0.3));
    p *= 17.0;
    return fract(p.x*p.y*p.z*(p.x + p.y + p.z));
}

float hash2(vec2 p)
{
    // sin()-based hashes fall apart at large input coordinates — floating
    // point precision turns them into huge structured mosaic bands. This
    // fract-only hash (David Hoskins) is precision-stable at any scale.
    vec3 p3 = fract(vec3(p.xyx)*0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y)*p3.z);
}

// Smooth interpolated value noise over world XZ — the aperiodic large-scale
// ground variation. Never tiles, never repeats, because it is a function of
// world position rather than texture UV.
float vnoise(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f*f*(3.0 - 2.0*f);
    float a = hash2(i);
    float b = hash2(i + vec2(1.0, 0.0));
    float c = hash2(i + vec2(0.0, 1.0));
    float d = hash2(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float fbm2(vec2 p)
{
    return vnoise(p)*0.55 + vnoise(p*2.7)*0.30 + vnoise(p*7.1)*0.15;
}

// Triplanar, domain-warped camouflage field in object space. The warp makes
// patch borders curl like hand-applied paint instead of smooth blobs.
float camoTriField(vec3 op, vec3 weights, float scale, float seed)
{
    vec2 pX = op.zy*scale + vec2(seed*3.17, seed*1.71);
    vec2 pY = op.xz*scale + vec2(seed*5.31, seed*2.43);
    vec2 pZ = op.xy*scale + vec2(seed*7.13, seed*4.67);
    vec2 wX = vec2(vnoise(pX*0.55 + 11.3), vnoise(pX*0.55 + 27.9)) - 0.5;
    vec2 wY = vec2(vnoise(pY*0.55 + 11.3), vnoise(pY*0.55 + 27.9)) - 0.5;
    vec2 wZ = vec2(vnoise(pZ*0.55 + 11.3), vnoise(pZ*0.55 + 27.9)) - 0.5;
    float nX = fbm2(pX + wX*1.05);
    float nY = fbm2(pY + wY*1.05);
    float nZ = fbm2(pZ + wZ*1.05);
    return clamp(nX*weights.x + nY*weights.y + nZ*weights.z, 0.0, 1.0);
}

void main()
{
    vec4 texel;
    bool isTread = treadActive > 0.5 && fragTexCoord.y < 0.5;
    if (isTread)
    {
        // The scan's own built-in track, animated by UV scrolling: odometer
        // offsets per side, so the tread visibly streams when driving,
        // reversing or pivot-turning. Colour comes from the tread texture
        // alone — gunmetal and rust, no camo tint bleeding through.
        float off = fragObjPos.x < 0.0 ? uvOffL : uvOffR;
        texel = texture(texture0, vec2(fract(fragTexCoord.x + off), fragTexCoord.y));
    }
    else
    {
        texel = texture(texture0, fragTexCoord);
    }
    vec4 albedo = texel*fragColor*colDiffuse;
    if (isTread) albedo = texel*colDiffuse;

    // Anti-directional second tap: the grass scan has visible directional rows
    // that moire into ugly stripes at grazing angles. A rotated, rescaled copy
    // of the same texture cancels the alignment — the repetition stops reading
    // as furrows while close-up detail survives untouched. Ground surfaces
    // only: vehicles sample tiny or white textures where this is a no-op.
    float upnessPre = clamp(fragNormal.y, 0.0, 1.0);
    if (upnessPre > 0.55 && treadActive < 0.5 && groundAdjust > 0.5 && fragWorldPos.y < 1000.0)
    {
        float csT = 0.8192, snT = 0.5736;   // rotate UVs ~35 degrees
        vec2 ruv = vec2(fragTexCoord.x*csT - fragTexCoord.y*snT,
                        fragTexCoord.x*snT + fragTexCoord.y*csT)*1.73;
        vec4 texel2 = texture(texture0, ruv);
        float blendNoise = fract(sin(dot(floor(fragWorldPos.xz*0.5), vec2(12.9898, 78.233)))*43758.5453);
        albedo.rgb = mix(albedo.rgb, texel2.rgb*fragColor.rgb*colDiffuse.rgb, 0.42 + 0.18f*blendNoise);
    }

    float dist0 = length(viewPos - fragWorldPos);

    // Surface detail noise — subtle brightness variation at two scales.
    // Point-sampled cell noise aliases into long radial streaks at grazing
    // angles once a cell shrinks below a pixel, so the modulation fades out
    // with distance instead of smearing across the midfield.
    float n = hash(floor(fragWorldPos*14.0));
    float n2 = hash(floor(fragWorldPos*2.3));
    float grainFade = clamp(1.0 - dist0/230.0, 0.0, 1.0);
    float grain = 0.94f + 0.09f*n + 0.05f*n2;
    albedo.rgb *= mix(1.0, grain, grainFade);

    // Armour surface — object-space procedural zimmerit and cast grain.
    // Computed in object space so the texture is welded to the steel: it
    // never swims as the machine moves, and being procedural it is crisp at
    // every magnification — no photo stretching, no UV seams, infinite res.
    if (detailAmount > 0.01)
    {
        if (tankCamo > 0.5)
        {
            // Pattern space: object space for scan meshes (welded to the
            // hull), hull space for primitive tanks (derived from world pos
            // minus the hull anchor so one field spans every box of the tank).
            vec3 cmPos = fragObjPos;
            vec3 cmNrm = fragObjNormal;
            if (tankCamo > 1.5)
            {
                vec3 d = fragWorldPos - camoFrame.xyz;
                float cy = cos(camoFrame.w), sy = sin(camoFrame.w);
                cmPos = vec3(d.x*cy - d.z*sy, d.y, d.x*sy + d.z*cy);
                vec3 wn = fragNormal;
                cmNrm = vec3(wn.x*cy - wn.z*sy, wn.y, wn.x*sy + wn.z*cy);
            }
            // Triplanar weights, sharpened so each face favours its own plane.
            vec3 aw = abs(cmNrm);
            aw = aw*aw; aw = aw*aw;
            aw = aw/max(aw.x + aw.y + aw.z, 0.001);
            float cScale = max(camoParams.y, 0.05);
            float cSeed = camoParams.z;
            float cStyle = camoParams.x;
            float f1 = camoTriField(cmPos, aw, cScale, cSeed);
            float f2 = camoTriField(cmPos, aw, cScale*1.27 + 0.13, cSeed + 17.0);
            float fine = camoTriField(cmPos, aw, cScale*4.9 + 0.7, cSeed + 41.0);
            vec3 paint = camoColorA;
            if (cStyle < 1.5)
            {
                // Two-tone blotches with feathered, noise-curled borders.
                float m = smoothstep(0.50, 0.56, f1);
                paint = mix(camoColorA, camoColorB, m);
            }
            else if (cStyle < 2.5)
            {
                // Three-tone disruptive: two overlapping fields.
                float m1 = smoothstep(0.49, 0.55, f1);
                float m2 = smoothstep(0.53, 0.59, f2);
                paint = mix(camoColorA, camoColorB, m1);
                paint = mix(paint, camoColorC, m2*(1.0 - 0.30*m1));
            }
            else if (cStyle < 3.5)
            {
                // Disruptive bands / stripes (Caunter, striped winter schemes).
                float bandCoord = dot(cmPos, vec3(0.63, 0.18, 0.76))*cScale*0.60
                                + (f1 - 0.5)*2.8 + cSeed*0.37;
                float band = 0.5 + 0.5*sin(bandCoord*6.28318);
                float m = smoothstep(0.52, 0.61, band);
                float band2 = 0.5 + 0.5*sin((bandCoord*0.53 + 0.37 + (f2 - 0.5)*1.4)*6.28318);
                float m2 = smoothstep(0.60, 0.68, band2);
                paint = mix(camoColorA, camoColorB, m);
                paint = mix(paint, camoColorC, m2*0.85);
            }
            else if (cStyle < 4.5)
            {
                // Worn winter whitewash: base paint shows through chips.
                float cover = smoothstep(0.39, 0.56, f1 + 0.28*(f2 - 0.5));
                float chip = smoothstep(0.60, 0.72, fine + 0.18*(f2 - 0.5));
                cover *= 1.0 - chip*0.78;
                paint = mix(camoColorA, camoColorB, cover);
                paint = mix(paint, camoColorC, smoothstep(0.68, 0.78, f2)*0.30);
            }
            else
            {
                // Ambush scheme: large patches with contrasting dots.
                float patch = smoothstep(0.47, 0.54, f1);
                paint = mix(camoColorA, camoColorB, patch);
                float dots = smoothstep(0.68, 0.76, f2)*smoothstep(0.30, 0.45, patch)
                           + smoothstep(0.74, 0.82, fine)*0.55;
                paint = mix(paint, camoColorC, clamp(dots, 0.0, 1.0)*0.85);
            }
            // Albedo gain: the palettes are authored as mid-tone paint chips,
            // and the scene's lighting sums to under 1.0, so lift the finished
            // coat to read as sunlit colour rather than near-black green.
            paint *= 1.72;
            // Old scan vertex colours carried a baked paint job; ignore it
            // (it double-printed a second pattern) and shade with a
            // continuous procedural grime/panel field instead.
            float grime = fbm2(cmPos.xz*2.3 + cmPos.y*1.9 + cSeed*3.3);
            float panel = fbm2(vec2(cmPos.z*0.9 + cSeed*2.7, cmPos.y*1.5 + 5.0));
            paint *= (0.80 + 0.26*grime)*(0.92 + 0.16*panel);
            // Exposed steel on chipped paint.
            float chipMask = smoothstep(0.79, 0.86, fine);
            paint = mix(paint, vec3(0.34, 0.32, 0.28), chipMask*0.30);
            // Road dust climbs the lower hull and fades toward the roof.
            float dustAmt = clamp(camoParams.w, 0.0, 1.0);
            float low = 1.0 - smoothstep(-0.1, 1.35, cmPos.y);
            float dustN = fbm2(cmPos.xz*3.3 + vec2(cSeed*2.0, 9.0));
            float dust = clamp((low*0.75 + dustN*0.45)*dustAmt, 0.0, 0.85);
            paint = mix(paint, vec3(0.56, 0.48, 0.34), dust);
            // Vertex colour carried the scan's old baked camo; its luminance
            // already shaded `paint` above, so only the draw tint (wreck and
            // burn darkening) still multiplies here.
            albedo.rgb = paint*colDiffuse.rgb;
        }
        float fade = detailAmount*clamp(1.0 - dist0/110.0, 0.0, 1.0);
        vec3 op = fragObjPos;
        vec3 an = abs(fragObjNormal);
        an = an/max(an.x + an.y + an.z, 0.001);
        // Zimmerit comb ridges: the anti-magnetic paste was towelled into a
        // waffle — modelled as crossed rectified sine ridges per projection,
        // triplanar-blended by the object-space normal so corners stay clean.
        float freq = 75.0;
        float rx = abs(sin(op.y*freq))*abs(sin(op.z*freq));
        float ry = abs(sin(op.x*freq))*abs(sin(op.z*freq));
        float rz = abs(sin(op.x*freq))*abs(sin(op.y*freq));
        float zim = rx*an.x + ry*an.y + rz*an.z;
        albedo.rgb *= 1.0 + (zim - 0.62)*0.13*fade;
        // Cast-armour grain: fine pitted noise at a scale just under the
        // zimmerit pitch, plus sparse darker flecks — chipped paint wear.
        float gr = hash(floor(op*vec3(191.0, 193.0, 197.0)));
        albedo.rgb *= 1.0 + (gr - 0.5)*0.11*fade;
        float chip = step(0.976, hash(floor(op*vec3(41.0, 43.0, 37.0)) + vec3(0.0, 0.0, 7.0)));
        albedo.rgb *= 1.0 - chip*0.20*fade;
    }

    // Large-scale ground patchiness, computed in world space so it can never
    // tile: dry straw-yellow meadows and bare brown dirt drift across the
    // battlefield in smooth aperiodic blotches. Upward-facing surfaces only —
    // armour plates keep their proper paint.
    float upness = clamp(fragNormal.y, 0.0, 1.0);
    if (upness > 0.55 && groundAdjust > 0.5 && fragWorldPos.y < 1000.0)
    {
        // Rotate the noise domain ~32 degrees and skew it — axis-aligned
        // value noise otherwise reads as square patches on the ground.
        float csR = 0.848, snR = 0.530;
        vec2 rp = vec2(fragWorldPos.x*csR - fragWorldPos.z*snR,
                       fragWorldPos.x*snR*1.7 + fragWorldPos.z*csR);
        // Continuous non-saturating modulation: thresholded noise collapses
        // into binary flat plateaus (half the map uniformly yellow, half
        // uniformly green). Keep everything proportional instead — smooth
        // brightness undulation plus a gentle dry-meadow hue drift.
        // The raw scan is nursery-poster saturated; real pasture is olive.
        // Partial desaturation plus a slight darken, ground surfaces only.
        float lum = dot(albedo.rgb, vec3(0.299, 0.587, 0.114));
        albedo.rgb = mix(albedo.rgb, vec3(lum), 0.52*upness);
        // Pull the surviving green toward olive-khaki pasture: blue bleeds off
        // fastest, red is preserved, and the whole ground plane darkens into
        // the earthy range instead of the raw scan's vivid green.
        albedo.rgb *= mix(vec3(1.0), vec3(0.99, 0.93, 0.80), upness);
        albedo.rgb *= 1.0 - 0.22*upness;
        float patch = fbm2(rp*0.023);
        float patch2 = fbm2(rp*0.061 + vec2(97.0, 43.0));
        float toneShift = (patch - 0.5)*0.9 + (patch2 - 0.5)*0.5;
        float dryAmt = clamp(toneShift, 0.0, 1.0)*0.38*upness;
        albedo.rgb = mix(albedo.rgb, albedo.rgb*vec3(1.11, 1.03, 0.74), dryAmt);
        albedo.rgb *= 1.0 + toneShift*0.20*upness;
        // Continental climate drift: kilometre-scale moisture noise slides the
        // pasture between lush green lowlands and dry golden savanna, so long
        // flights cross visibly different country rather than one endless
        // pasture. Two octaves — one for the broad provinces, one for the
        // transition raggedness — tinted gently so nothing ever looks false.
        float moisture = fbm2(fragWorldPos.xz*0.00021 + vec2(311.0, 727.0));
        float moisture2 = fbm2(fragWorldPos.xz*0.00083 + vec2(97.0, 511.0));
        float climate = clamp(moisture*0.72 + moisture2*0.28, 0.0, 1.0);
        vec3 lushTint = vec3(0.83, 1.03, 0.76);
        vec3 dryTint = vec3(1.15, 1.06, 0.72);
        albedo.rgb *= mix(dryTint, lushTint, climate)*upness + (1.0 - upness);
        albedo.rgb *= 1.0 + (climate - 0.5)*0.10*upness;
        // Dirt stays rare and small-scarred rather than dominating regions.
        float dirtN = fbm2(rp*0.041 + vec2(511.0, 173.0));
        float dirt = clamp((dirtN - 0.68)*3.5, 0.0, 1.0)*upness;
        albedo.rgb = mix(albedo.rgb, vec3(0.42, 0.31, 0.20)*(albedo.r + albedo.g + albedo.b)*1.05, dirt*0.35);
    }

    // Zero-length normals (lines, point sprites, degenerate geometry) would
    // normalize to NaN and paint everything black — fall back to sky-lit.
    float nl = length(fragNormal);
    vec3 N = nl > 0.001 ? fragNormal/nl : vec3(0.0, 1.0, 0.0);
    vec3 L = normalize(sunDir);
    float ndl = max(dot(N, L), 0.0);

    // Hemisphere ambient: sky light from above, ground bounce from below.
    vec3 ambient = mix(groundAmbient, skyAmbient, N.y*0.5 + 0.5);

    // Blinn specular — sun glints on metal plates. Tighter lobe than before:
    // a crisp highlight sells hard steel and ceramic armour far better than a
    // broad sheen.
    vec3 V = normalize(viewPos - fragWorldPos);
    vec3 H = normalize(L + V);
    float spec = pow(max(dot(N, H), 0.0), 64.0)*specStrength*ndl*1.6;

    // Sun shadows: reproject into the light's orthographic frame and compare
    // against the depth pass. A 3x3 PCF kernel softens texel edges; the
    // influence fades toward the volume border so the box never shows a seam.
    float sunShadow = 1.0;
    if (shadowActive > 0.5 && ndl > 0.0)
    {
        vec4 lp = lightVP*vec4(fragWorldPos, 1.0);
        vec3 sp = lp.xyz/lp.w*0.5 + 0.5;
        if (sp.x > 0.0 && sp.x < 1.0 && sp.y > 0.0 && sp.y < 1.0 && sp.z < 1.0)
        {
            // Slope-scaled bias: grazing angles need more depth margin or the
            // surface acne-stripes against itself.
            float bias = clamp(0.0016*(1.0 - ndl) + 0.00042, 0.00042, 0.004);
            float occluded = 0.0;
            for (int sx = -1; sx <= 1; ++sx)
            {
                for (int sy = -1; sy <= 1; ++sy)
                {
                    float texelDepth = texture(shadowMap, sp.xy + vec2(float(sx), float(sy))*shadowTexel).r;
                    occluded += step(sp.z - bias, texelDepth);
                }
            }
            sunShadow = occluded/9.0;
            // Gentle penumbra floor: shadows keep a whisper of scattered sun.
            sunShadow = 0.08 + sunShadow*0.92;
            float edgeFade = smoothstep(0.0, 0.10, sp.x)*smoothstep(0.0, 0.10, 1.0 - sp.x)
                           *smoothstep(0.0, 0.10, sp.y)*smoothstep(0.0, 0.10, 1.0 - sp.y);
            sunShadow = mix(1.0, sunShadow, edgeFade);
        }
    }

    vec3 lit = albedo.rgb*(ambient*1.02 + sunColor*ndl*sunShadow*1.12) + sunColor*spec*sunShadow;

    // Dynamic point lights: inverse-linear falloff inside a hard radius so
    // distant terrain never pays for a distant explosion. Diffuse response
    // plus a loose specular kick — night fires licking across steel.
    for (int li = 0; li < 10; ++li)
    {
        if (li >= dynLightCount) break;
        vec3 toLight = dynLightPos[li] - fragWorldPos;
        float ld = length(toLight);
        float lr = dynLightColor[li].a;
        if (ld >= lr || lr <= 0.0) continue;
        vec3 Lp = toLight/max(ld, 0.001);
        float atten = 1.0 - ld/lr;
        atten *= atten;
        float ndlp = max(dot(N, Lp), 0.0);
        lit += albedo.rgb*dynLightColor[li].rgb*ndlp*atten*2.4;
        vec3 Hp = normalize(Lp + V);
        lit += dynLightColor[li].rgb*pow(max(dot(N, Hp), 0.0), 32.0)*atten*specStrength*2.0;
    }

    // Fresnel environment rim: at grazing angles every surface picks up the
    // sky around it. The reflection colour follows a cheap sky gradient —
    // horizon haze low, deep blue high — so polished metal mirrors the world,
    // edges of wings and hulls bloom with atmospheric light, and even open
    // ground gains a faint aerial-perspective sheen. Strength scales with the
    // same uniform as specular, so flat matte surfaces barely react.
    float fres = pow(1.0 - max(dot(N, V), 0.0), 2.6);
    vec3 R = reflect(-V, N);
    vec3 envLow = fogColor*1.06;
    vec3 envHigh = vec3(0.17, 0.38, 0.70);
    vec3 envCol = mix(envLow, envHigh, clamp(R.y*1.4, 0.0, 1.0));
    lit += envCol*fres*specStrength*2.6*rimBoost;
    // Sun-side rim boost: edges facing away from the viewer but toward the
    // sun catch a warm halo — cheap back-scatter that makes silhouettes pop.
    float sunBehind = clamp(dot(N, L)*0.5 + 0.5, 0.0, 1.0);
    lit += sunColor*fres*fres*sunBehind*specStrength*1.1*rimBoost;

    // Gentle saturation lift — directional light plus flat ambient washes
    // colours toward pastel; pulling away from luminance restores the rich
    // dunkelgelb-and-camo depth of the real machines.
    {
        float litLum = dot(lit, vec3(0.299, 0.587, 0.114));
        float satAmt = mix(1.16, 1.0, clamp(fragNormal.y, 0.0, 1.0));
        lit = mix(vec3(litLum), lit, satAmt);
    }

    // Distance fog — aerial perspective melts the horizon.
    float dist = length(viewPos - fragWorldPos);
    float fog = 1.0 - exp(-fogDensity*fogDensity*dist*dist);
    lit = mix(lit, fogColor, clamp(fog, 0.0, 1.0));

    finalColor = vec4(lit, albedo.a);
}
