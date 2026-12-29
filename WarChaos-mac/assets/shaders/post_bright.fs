#version 330

// Bright-pass prefilter: soft-knee threshold extraction feeding the bloom
// chain. Written as a half-resolution downsample at the same time — the blur
// chain works on small textures, which is both fast and naturally diffuse.

in vec2 fragTexCoord;
in vec4 fragColor;
uniform sampler2D texture0;

out vec4 finalColor;

void main()
{
    vec3 c = texture(texture0, fragTexCoord).rgb;
    float lum = dot(c, vec3(0.2126, 0.7152, 0.0722));
    // Soft knee: nothing below 0.62 blooms at all, full weight by 1.0.
    // The horizon haze sits just under the knee, so the sky glows faintly
    // at the rim — atmospheric, not washed out — while fire, tracers,
    // afterburners and the sun disc all slam well past it.
    float w = smoothstep(0.74, 1.0, lum);
    finalColor = vec4(c*w, 1.0);
}
