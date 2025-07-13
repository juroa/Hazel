#version 450
layout(location = 0) in vec3 position;
layout(location = 1) in vec3 color;
layout(push_constant) uniform Transform { mat4 clipFromLocal; };
layout(location = 0) out vec3 vertexColor;

void main()
{
    gl_Position = clipFromLocal * vec4(position, 1.0);
    // Perspective clip w is camera distance along the view axis. The flat triangle has w = 1.
    float distanceFade = smoothstep(4.0, 9.0, gl_Position.w);
    vertexColor = color * (1.0 - 0.36 * distanceFade);
}
