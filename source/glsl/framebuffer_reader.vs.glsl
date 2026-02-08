#version 410 core
out vec2 texcoord;

void main()
{
    const vec4 verts[4] = vec4[4](
        vec4(-1.0, -1.0, 0.5, 1.0),
        vec4( 1.0, -1.0, 0.5, 1.0),
        vec4(-1.0,  1.0, 0.5, 1.0),
        vec4( 1.0,  1.0, 0.5, 1.0));

    const vec2 texs[4] = vec2[4](
        vec2(0.0f, 0.0f),
        vec2(1.0f, 0.0f),
        vec2(0.0f, 1.0f),
        vec2(1.0f, 1.0f));
    
    gl_Position = verts[gl_VertexID];
    texcoord = texs[gl_VertexID];
}