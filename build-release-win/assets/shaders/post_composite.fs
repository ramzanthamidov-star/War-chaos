#version 330

// Final composite: scene + bloom, soft-shoulder highlight compression that
// leaves authored mid-tones untouched (the palette is designed for direct
// display), gentle saturation/contrast grade, vignette and animated grain.

in vec2 fragTexCoord;
in vec4 fragColor;
uniform sampler2D texture0;      // scene
uniform sampler2D texture1;      // bloom accumulation
uniform float bloomStrength;
uniform float time;
uniform vec2 resolution;
uniform float grade;             // 0 disables grading (menu-like contexts)

out vec4 finalColor;

// Linear through the authored range with an exponential shoulder above the
// knee: bloom-heavy highlights (fireballs, the sun disc, massed tracers)
// compress smoothly toward white instead of clipping into flat blotches,
// while everything below the knee renders exactly as authored.
vec3 SoftShoulder(vec3 x)
{
    const float knee = 0.82f;
    const float headroom = 0.42f;   // how much compressed range lives above the knee
    vec3 low = min(x, vec3(knee));
    vec3 over = max(x - vec3(knee), vec3(0.0f));
    vec3 shoulder = (1.0f - exp(-over/headroom))*(1.0f - knee);
    return low + shoulder;
}

float grainHash(vec2 p)
{
    vec3 p3 = fract(vec3(p.xyx)*0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y)*p3.z);
}

void main()
{
    vec3 scene = texture(texture0, fragTexCoord).rgb;
    vec3 bloom = texture(texture1, fragTexCoord).rgb;
    vec3 hdr = scene + bloom*bloomStrength;

    vec3 graded = clamp(SoftShoulder(hdr), 0.0, 1.0);

    // Saturation lift — compression desaturates brights, so hand some back.
    float lum = dot(graded, vec3(0.299, 0.587, 0.114));
    graded = mix(vec3(lum), graded, 1.10);

    // Gentle S-curve contrast, pivoting around mid grey.
    graded = clamp(graded*graded*(3.0 - 2.0*graded)*0.28 + graded*0.72, 0.0, 1.0);

    graded = mix(scene, graded, grade);

    // Vignette: soft radial falloff, stronger in the corners.
    vec2 vc = fragTexCoord - vec2(0.5);
    vc.x *= resolution.x/max(resolution.y, 1.0);
    float vig = 1.0 - dot(vc, vc)*0.40;
    graded *= clamp(vig, 0.60, 1.0);

    // Animated film grain — barely visible in stills, alive in motion.
    float g = grainHash(fragTexCoord*resolution + vec2(fract(time*13.7)*289.0, fract(time*7.3)*289.0));
    graded += (g - 0.5)*0.013;

    finalColor = vec4(clamp(graded, 0.0, 1.0), 1.0);
}
