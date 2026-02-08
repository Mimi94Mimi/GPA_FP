#version 410

layout (location = 0) in vec3 iv3vertex;
layout (location = 1) in vec3 iv3normal;
layout (location = 2) in vec2 iv2tex_coord;

uniform mat4 um4m;
uniform mat4 um4v;
uniform mat4 um4p;



void main()
{
    gl_Position = um4p * um4v * um4m * vec4(iv3vertex, 1.0);
    
}