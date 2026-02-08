#version 410

layout (location = 0) in vec3 iv3vertex;
layout (location = 1) in vec3 iv3normal;
layout (location = 2) in vec2 iv2tex_coord;
layout (location = 3) in vec3 tangent;  // trice

uniform mat4 um4m;
uniform mat4 um4v;
uniform mat4 um4p;
uniform mat4 shadow_matrix;  // shadow mapping

// point light shader
uniform vec3 worldPointLightPos;
uniform vec3 viewPointLightPos;

// trice
uniform vec3 light_pos;

out VertexData
{
    vec3 position;                     	            
    vec3 normal;
    vec2 texcoord;
    vec4 shadow_coord;  // shadow mapping
    vec3 N; // eye space normal
    vec3 L; // eye space light vector
    vec3 H; // eye space halfway vector
    vec3 V; // eye dir
} vertexData;

out float pointLightDistance;

void main()
{
    gl_Position = um4p * um4v * um4m * vec4(iv3vertex, 1.0);

    vertexData.position = (um4m * vec4(iv3vertex, 1.0)).xyz;
    vertexData.normal = normalize(mat3(um4m) * iv3normal);
    vertexData.texcoord = iv2tex_coord;
    vertexData.shadow_coord = shadow_matrix * vec4(iv3vertex, 1.0);  // shadow mapping

    // trice
    mat4 um4mv = um4v * um4m;
    vec4 P = um4mv * vec4(iv3vertex, 1.0); 
    vec3 N = normalize(mat3(um4mv) * iv3normal);  
    vec3 T = normalize(mat3(um4mv) * tangent);    
    vec3 B = cross(N, T);
    mat3 TBN = transpose(mat3(T,B,N));
    vec3 L = light_pos - P.xyz;
    vertexData.L = normalize(TBN * L);
    vec3 V = -P.xyz; 
    vertexData.V = normalize(TBN * V);
    vertexData.N = N;

}