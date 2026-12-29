#version 330

// Depth-only transform for the sun shadow pass. The fragment stage writes
// nothing of interest — the depth attachment does all the work.
in vec3 vertexPosition;

uniform mat4 mvp;
uniform mat4 matModel;

void main()
{
    gl_Position = mvp*vec4(vertexPosition, 1.0);
}
