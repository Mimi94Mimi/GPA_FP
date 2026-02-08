#version 410 core

in vec2 texcoord;

layout(location = 0) out vec4 frag_color;

uniform sampler2D position_map;
uniform sampler2D normal_map;
uniform sampler2D diffuse_map;
uniform sampler2D ambient_map;
uniform sampler2D specular_map;
uniform sampler2D parameter_map;
uniform sampler2D area_light_map;
uniform sampler2D black_scene_map;

const float pointLightConstant = 1.0;
const float pointLightLinear = 0.7;
const float pointLightQuadratic = 0.14;

uniform int mode;

uniform vec3 cameraPos;
uniform vec3 lightPosition;
uniform vec3 lightCenter;

// move from point light fs
uniform vec3 pointLightPos;
uniform int usePointLight;

// vol light
uniform bool useVolLight;
uniform vec2 lightPositionOnScreen;
const int num_samples = 100;
const float exposure = 0.2;
const float decay = 0.96815;
const float weight = 0.58767;
const float density = 0.926;

uniform bool usePointLightShadow;
uniform bool useDirShadow;

vec3 Ia = vec3(0.1, 0.1, 0.1);
vec3 Id = vec3(0.7, 0.7, 0.7);
vec3 Is = vec3(0.2, 0.2, 0.2);

int NONE = 0;
int DIFFUSE_MAP = 1;
int POSITION_MAP = 2;
int NORMAL_MAP = 3;
int AMBIENT_MAP = 4;
int SPECULAR_MAP = 5;

vec4 gen_vol_light_color(){
    vec2 deltaTextCoord = texcoord - lightPositionOnScreen;
    vec2 textCoo = texcoord;
    deltaTextCoord *= 1.0 /  float(num_samples) * density;
    float illuminationDecay = 1.0;
	
    vec4 lightColor = texture(black_scene_map, texcoord);
	
    for(int i=0; i < num_samples ; ++i)
    {
        textCoo -= deltaTextCoord;
        vec4 s = texture(black_scene_map, textCoo);
		
        s *= illuminationDecay * weight;

        lightColor += s;

        illuminationDecay *= decay;
    }

    lightColor *= exposure;
    return lightColor;
}

void main(void)
{
    vec3 position = texelFetch(position_map, ivec2(gl_FragCoord.xy), 0).rgb;
    vec3 normal = texelFetch(normal_map, ivec2(gl_FragCoord.xy), 0).rgb;
    vec3 ambient = texelFetch(ambient_map, ivec2(gl_FragCoord.xy), 0).rgb;
    vec3 diffuse = texelFetch(diffuse_map, ivec2(gl_FragCoord.xy), 0).rgb;
    vec3 specular = texelFetch(specular_map, ivec2(gl_FragCoord.xy), 0).rgb;
    float shadow_factor = texelFetch(parameter_map, ivec2(gl_FragCoord.xy), 0).x;  // shadow mapping
    vec3 area_light = texelFetch(area_light_map, ivec2(gl_FragCoord.xy), 0).rgb;
    bool isAreaLightFrag = texelFetch(parameter_map, ivec2(gl_FragCoord.xy), 0).y == 1? true : false;
    float point_shadow_factor = texelFetch(parameter_map, ivec2(gl_FragCoord.xy), 0).z;
    //vec3 black_scene = texelFetch(black_scene_map, ivec2(gl_FragCoord.xy), 0).rgb;

    vec4 result = vec4(0);  // output color when mode == NONE

    vec3 lightDir = normalize(lightPosition - position);
    vec3 viewDir = normalize(cameraPos - position);
    vec3 reflectDir = reflect(-lightDir, normal);
    vec3 halfwayDir = normalize(lightDir + viewDir);
    vec3 ambientColor = ambient * Ia;
    vec3 diffuseColor = diffuse * Id * max(dot(lightDir, normal), 0.0);
    vec3 specularColor = specular * Is * pow(max(dot(normal, halfwayDir), 0.0), 225.0);
    if(useDirShadow) {result += vec4((ambientColor + (diffuseColor + specularColor) * shadow_factor) * diffuse, 1.0f);}
    else {result += vec4((ambientColor + (diffuseColor + specularColor)) * diffuse, 1.0f);}

    if(usePointLightShadow) result -= vec4(vec3((diffuseColor + specularColor) * point_shadow_factor * diffuse), 1.0f);

    result += vec4(area_light, 1.0);

    // point light begin
    if(usePointLight){
        float pointLightDistance = length(pointLightPos - position);
        float attenuation = 1.0 / (pointLightConstant + pointLightLinear * pointLightDistance + pointLightQuadratic * pointLightDistance * pointLightDistance);

        vec3 PLlightDir = normalize(pointLightPos - position);
        vec3 PLviewDir = normalize(cameraPos - position);
        vec3 PLreflectDir = reflect(-PLlightDir, normal);
        vec3 PLhalfwayDir = normalize(PLlightDir + PLviewDir);

        vec3 PLambientColor = ambient * Ia;
        vec3 PLdiffuseColor = diffuse * Id * max(dot(PLlightDir, normal), 0.0);
        vec3 PLspecularColor = specular * Is * pow(max(dot(normal, PLhalfwayDir), 0.0), 225.0);

        PLambientColor *= attenuation;
        PLdiffuseColor *= attenuation;
        PLspecularColor *= attenuation;
        result += vec4(PLambientColor + PLdiffuseColor + PLspecularColor, 0.0);
    }
    // point light end
    if(isAreaLightFrag) result = vec4(0.8, 0.6, 0.0, 1);
    
    vec4 vol_light_color = gen_vol_light_color();
    if(useVolLight) result += vol_light_color;
        
    if (mode == NONE) {
        frag_color = result;
    }
    if (mode == DIFFUSE_MAP) {
        frag_color = vec4(diffuse, 1.0);
    }
    if (mode == POSITION_MAP) {
        frag_color = vec4(normalize(position) * 0.5 + vec3(0.5), 1.0);
    }
    if (mode == NORMAL_MAP) {
        frag_color = vec4(normalize(normal) * 0.3 + 0.7, 1.0);
    }
    if (mode == AMBIENT_MAP) {
        frag_color = vec4(ambient, 1.0);
        //frag_color = vec4(black_scene, 1.0);
    }
    if (mode == SPECULAR_MAP) {
        frag_color = vec4(specular, 1.0);
        //frag_color = vec4(vec3(point_shadow_factor), 1.0);
    }
}
