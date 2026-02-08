#version 410

in float pointLightDistance;

layout(location = 0) out vec4 frag_position;
layout(location = 1) out vec4 frag_normal;
layout(location = 2) out vec4 frag_diffuse;
layout(location = 3) out vec4 frag_ambient;
layout(location = 4) out vec4 frag_specular;
layout(location = 5) out vec4 frag_parameter;  // shadow mapping
layout(location = 6) out vec4 frag_area_light;
layout(location = 7) out vec4 frag_black_scene;

in VertexData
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

struct Material {
    vec3 ka; // ambient
    vec3 kd; // diffuse
    vec3 ks; // specular

    float n; // shininess
    vec3 ke; // emissive
    float ior; // index of refraction   

    float alpha; // opacity
};

uniform Material material;
uniform sampler2D tex;
uniform bool useTexture;

// shadow mapping begin
uniform sampler2DShadow shadow_tex;
uniform bool full_shading = true;
// shadow mapping end

// trice begin
uniform bool useNMTexture;
uniform sampler2D NMtex;
uniform bool isTrice;
// trice end

// area light begin
uniform bool useAreaLight;
struct AreaLight
{
    float intensity;
    vec3 color;
    vec3 points[4];
    bool twoSided;
};
uniform AreaLight areaLight;
uniform mat4 alModel;

uniform vec3 viewPosition;
uniform sampler2D LTC1; // for inverse M
uniform sampler2D LTC2; // GGX norm, fresnel, 0(unused), sphere
uniform bool isAreaLightFrag;

const float LUT_SIZE  = 64.0; // ltc_texture size
const float LUT_SCALE = (LUT_SIZE - 1.0)/LUT_SIZE;
const float LUT_BIAS  = 0.5/LUT_SIZE;
// area light end

// vol light begin
uniform vec3 volTexColor;
const vec3 blackColor = vec3(0,0,0);
// vol light end

// point light shadow begin
uniform samplerCube depthMap;
uniform vec3 worldPointLightPos;
uniform float far_plane;
uniform bool usePointLightShadow;
// point light shadow end

vec3 ambient_albedo = vec3(0.1);
vec3 diffuse_albedo = vec3(0.7);
vec3 specular_albedo = vec3(0.2); 

// area light begin
vec3 IntegrateEdgeVec(vec3 v1, vec3 v2)
{
    // Using built-in acos() function will result flaws
    // Using fitting result for calculating acos()
    float x = dot(v1, v2);
    float y = abs(x);

    float a = 0.8543985 + (0.4965155 + 0.0145206*y)*y;
    float b = 3.4175940 + (4.1616724 + y)*y;
    float v = a / b;

    float theta_sintheta = (x > 0.0) ? v : 0.5*inversesqrt(max(1.0 - x*x, 1e-7)) - v;

    return cross(v1, v2)*theta_sintheta;
}

float IntegrateEdge(vec3 v1, vec3 v2)
{
    return IntegrateEdgeVec(v1, v2).z;
}

// P is fragPos in world space (LTC distribution)
vec3 LTC_Evaluate(vec3 N, vec3 V, vec3 P, mat3 Minv, vec3 points[4], bool twoSided)
{
    // construct orthonormal basis around N
    vec3 T1, T2;
    T1 = normalize(V - N * dot(V, N));
    T2 = cross(N, T1);

    // rotate area light in (T1, T2, N) basis
    Minv = Minv * transpose(mat3(T1, T2, N));

    // polygon (allocate 4 vertices for clipping)
    vec3 L[4];
    // transform polygon from LTC back to origin Do (cosine weighted)
    L[0] = Minv * (points[0] - P);
    L[1] = Minv * (points[1] - P);
    L[2] = Minv * (points[2] - P);
    L[3] = Minv * (points[3] - P);

    // use tabulated horizon-clipped sphere
    // check if the shading point is behind the light
    vec3 dir = points[0] - P; // LTC space
    vec3 lightNormal = cross(points[1] - points[0], points[3] - points[0]);
    bool behind = (dot(dir, lightNormal) < 0.0);

    // cos weighted space
    L[0] = normalize(L[0]);
    L[1] = normalize(L[1]);
    L[2] = normalize(L[2]);
    L[3] = normalize(L[3]);

    // integrate
    vec3 vsum = vec3(0.0);
    vsum += IntegrateEdgeVec(L[0], L[1]);
    vsum += IntegrateEdgeVec(L[1], L[2]);
    vsum += IntegrateEdgeVec(L[2], L[3]);
    vsum += IntegrateEdgeVec(L[3], L[0]);

    // form factor of the polygon in direction vsum
    float len = length(vsum);

    float z = vsum.z/len;
    if (behind)
        z = -z;

    vec2 uv = vec2(z*0.5f + 0.5f, len); // range [0, 1]
    uv = uv*LUT_SCALE + LUT_BIAS;

    // Fetch the form factor for horizon clipping
    float scale = texture(LTC2, uv).w;

    float sum = len*scale;
    if (!behind && !twoSided)
        sum = 0.0;

    // Outgoing radiance (solid angle) for the entire polygon
    vec3 Lo_i = vec3(sum, sum, sum);
    return Lo_i;
}

// PBR-maps for roughness (and metallic) are usually stored in non-linear
// color space (sRGB), so we use these functions to convert into linear RGB.
vec3 PowVec3(vec3 v, float p)
{
    return vec3(pow(v.x, p), pow(v.y, p), pow(v.z, p));
}

const float gamma = 2.2;
vec3 ToLinear(vec3 v) { return PowVec3(v, gamma); }
vec3 ToSRGB(vec3 v)   { return PowVec3(v, 1.0/gamma); }
// area light end

float ShadowCalculation(vec3 fragPos)
{
    // get vector between fragment position and light position
    vec3 fragToLight = fragPos - worldPointLightPos;
    // use the light to fragment vector to sample from the depth map    
    float closestDepth = texture(depthMap, fragToLight).r;
    // it is currently in linear range between [0,1]. Re-transform back to original value
    closestDepth *= far_plane;
    // now get current linear depth as the length between the fragment and light position
    float currentDepth = length(fragToLight);
    // now test for shadows
    float bias = 0.05;
    float shadow = currentDepth -  bias > closestDepth ? 1.0 : 0.0;
    return shadow;
}

void main()
{
    // trice
    vec3 V = normalize(vertexData.V);
    vec3 L = normalize(vertexData.L);
    vec3 N = vec3(0.0);
    if(isTrice && useNMTexture) N = normalize(texture(NMtex, vertexData.texcoord).rgb * 2.0 - vec3(1.0));
    vec3 R = reflect(-L, N); 
    vec3 H = normalize(vertexData.V + vertexData.L);
    vec4 color = vec4(0);

    if(!isTrice){
        color = useTexture ? texture(tex, vertexData.texcoord) : vec4(material.kd, 1.0);
        if (color.a < 0.5) discard;
    } 
    else{
        color = vec4(material.kd, 1.0);
        if(useNMTexture){
            vec3 ambient = ambient_albedo * material.ka;
            vec3 diffuse = max(dot(N, L), 0.0) * material.kd;
            vec3 specular = max(pow(dot(N, H), material.n),  0.0) * material.ks;
            color = vec4(ambient + diffuse + specular , 1.0);
        }
    }

    // vol light begin
    // frag_black_scene = vec4(1);
    if(useTexture){
        frag_black_scene = vec4(blackColor, 1.0);
    }
    else{
        frag_black_scene = vec4(volTexColor, 1.0);
    }
    // vol light end

    // shadow mapping begin
    float shadow_factor = textureProj(shadow_tex, vertexData.shadow_coord);
    // shadow mapping end

    // point light shadow mapping begin
    float point_shadow_factor = ShadowCalculation(vertexData.position);
    // point light shadow mapping end


    
    frag_position = vec4(vertexData.position, 1.0);
    frag_normal = vec4(vertexData.normal, 0.0);
    if(isTrice){
        frag_normal.w = 1.0;
        if(useNMTexture) frag_normal.xyz = N;
    }
    frag_ambient = vec4(material.ka, 1.0);
    frag_diffuse = color;
    frag_specular = vec4(material.ks, 1.0);
    frag_parameter = vec4(shadow_factor, 0, point_shadow_factor, 1.0);
    frag_area_light = vec4(0);
    //frag_black_scene = vec4(1);
    if(useAreaLight){
        vec3 t_specular = ToLinear(material.ks);

        vec3 result = vec3(0.0f);

        vec3 N = normalize(vertexData.normal);
        vec3 V = normalize(viewPosition - vertexData.position);
        vec3 P = vertexData.position;
        float dotNV = clamp(dot(N, V), 0.0f, 1.0f);

        // roughness = 0.5
        vec2 uv = vec2(0.5, sqrt(1.0f - dotNV));
        uv = uv*LUT_SCALE + LUT_BIAS;

        // get 4 parameters for inverse_M
        vec4 t1 = texture(LTC1, uv);

        // Get 2 parameters for Fresnel calculation
        vec4 t2 = texture(LTC2, uv);

        mat3 Minv = mat3(
            vec3(t1.x, 0, t1.y),
            vec3(  0,  1,    0),
            vec3(t1.z, 0, t1.w)
        );

        vec3 translatedPoints[4];
        translatedPoints[0] = (alModel*vec4(areaLight.points[0] ,1.0)).xyz;
        translatedPoints[1] = (alModel*vec4(areaLight.points[1] ,1.0)).xyz;
        translatedPoints[2] = (alModel*vec4(areaLight.points[2] ,1.0)).xyz;
        translatedPoints[3] = (alModel*vec4(areaLight.points[3] ,1.0)).xyz;

        // Evaluate LTC shading
        vec3 LTCdiffuse = LTC_Evaluate(N, V, P, mat3(1), translatedPoints, areaLight.twoSided);
        vec3 LTCspecular = LTC_Evaluate(N, V, P, Minv, translatedPoints, areaLight.twoSided);

        // GGX BRDF shadowing and Fresnel
        // t2.x: shadowedF90 (F90 normally it should be 1.0)
        // t2.y: Smith function for Geometric Attenuation Term, it is dot(V or L, H).
        LTCspecular *= t_specular*t2.x + (1.0f - t_specular) * t2.y;

        result = areaLight.color * areaLight.intensity * (LTCspecular + color.xyz * LTCdiffuse);

        frag_area_light = vec4(ToSRGB(result), 1.0);
        if (isAreaLightFrag) frag_parameter.y = 1.0;
        //frag_diffuse = vec4(0.8, 0.6, 0.0, 1.0f);

    }
}