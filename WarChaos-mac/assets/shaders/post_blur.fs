#version 330

// Separable 9-tap gaussian blur. One pass per axis; ping-ponged twice for a
// wide, soft bloom envelope.

in vec2 fragTexCoord;
in vec4 fragColor;
uniform sampler2D texture0;
uniform vec2 direction;   // (texel.x, 0) horizontal, (0, texel.y) vertical

out vec4 finalColor;

void main()
{
    vec3 acc = texture(texture0, fragTexCoord).rgb*0.2270270270;
    vec2 o1 = direction*1.3846153846;
    vec2 o2 = direction*3.2307692308;
    acc += texture(texture0, fragTexCoord + o1).rgb*0.3162162162;
    acc += texture(texture0, fragTexCoord - o1).rgb*0.3162162162;
    acc += texture(texture0, fragTexCoord + o2).rgb*0.0702702703;
    acc += texture(texture0, fragTexCoord - o2).rgb*0.0702702703;
    finalColor = vec4(acc, 1.0);
}
