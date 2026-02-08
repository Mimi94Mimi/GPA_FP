#version 410 core
layout(location = 0) in vec3 iv3vertex;
layout(location = 1) in vec3 iv3normal;
layout(location = 2) in vec2 iv2tex_coord;

uniform mat4 model;

void main()
{
    gl_Position = model * vec4(iv3vertex, 1.0);
}