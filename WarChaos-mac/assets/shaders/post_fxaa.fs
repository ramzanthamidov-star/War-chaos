#version 330

// Compact FXAA (quality-leaning console variant). Runs on the final LDR
// composite — cheap enough to be free at native resolution, and it cleans up
// the thin geometry shimmer (canopy struts, wires, HUD lines drawn in 3D)
// that MSAA used to catch before the scene moved offscreen.

in vec2 fragTexCoord;
in vec4 fragColor;
uniform sampler2D texture0;
uniform vec2 texelSize;

out vec4 finalColor;

float LumOf(vec3 c)
{
    return dot(c, vec3(0.299, 0.587, 0.114));
}

void main()
{
    vec3 rgbNW = texture(texture0, fragTexCoord + vec2(-1.0, -1.0)*texelSize).rgb;
    vec3 rgbNE = texture(texture0, fragTexCoord + vec2( 1.0, -1.0)*texelSize).rgb;
    vec3 rgbSW = texture(texture0, fragTexCoord + vec2(-1.0,  1.0)*texelSize).rgb;
    vec3 rgbSE = texture(texture0, fragTexCoord + vec2( 1.0,  1.0)*texelSize).rgb;
    vec3 rgbM  = texture(texture0, fragTexCoord).rgb;

    float lumaNW = LumOf(rgbNW);
    float lumaNE = LumOf(rgbNE);
    float lumaSW = LumOf(rgbSW);
    float lumaSE = LumOf(rgbSE);
    float lumaM  = LumOf(rgbM);

    float lumaMin = min(lumaM, min(min(lumaNW, lumaNE), min(lumaSW, lumaSE)));
    float lumaMax = max(lumaM, max(max(lumaNW, lumaNE), max(lumaSW, lumaSE)));

    vec2 dir;
    dir.x = -((lumaNW + lumaNE) - (lumaSW + lumaSE));
    dir.y =  ((lumaNW + lumaSW) - (lumaNE + lumaSE));

    float dirReduce = max((lumaNW + lumaNE + lumaSW + lumaSE)*0.03125, 1.0/128.0);
    float rcpDirMin = 1.0/(min(abs(dir.x), abs(dir.y)) + dirReduce);
    dir = clamp(dir*rcpDirMin, -8.0, 8.0)*texelSize;

    vec3 rgbA = 0.5*(
        texture(texture0, fragTexCoord + dir*(1.0/3.0 - 0.5)).rgb +
        texture(texture0, fragTexCoord + dir*(2.0/3.0 - 0.5)).rgb);
    vec3 rgbB = rgbA*0.5 + 0.25*(
        texture(texture0, fragTexCoord + dir*-0.5).rgb +
        texture(texture0, fragTexCoord + dir* 0.5).rgb);

    float lumaB = LumOf(rgbB);
    finalColor = vec4((lumaB < lumaMin || lumaB > lumaMax) ? rgbA : rgbB, 1.0);
}
