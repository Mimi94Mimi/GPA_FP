#version 410

layout(location = 0) out vec4 fragColor;
layout(location = 1) out vec4 brightColor;

uniform sampler2D positionMap;
uniform sampler2D normalMap;
uniform vec3 pointLightPos;

const float pointLightConstant = 1.0;
const float pointLightLinear = 0.7;
const float pointLightQuadratic = 0.14;

uniform sampler2D ambientMap;
uniform sampler2D diffuseMap;
uniform sampler2D specularMap;
uniform sampler2D shadowFactorMap;

uniform int usePointLight;

uniform vec3 cameraPos;
vec3 Ia = vec3(0.1, 0.1, 0.1);
vec3 Id = vec3(0.7, 0.7, 0.7);
vec3 Is = vec3(0.2, 0.2, 0.2);

void main()
{
    vec3 position = texelFetch(positionMap, ivec2(gl_FragCoord.xy), 0).rgb;
    vec3 normal = texelFetch(normalMap, ivec2(gl_FragCoord.xy), 0).rgb;

    float pointLightDistance = length(pointLightPos - position);
    float attenuation = 1.0 / (pointLightConstant + pointLightLinear * pointLightDistance + pointLightQuadratic * pointLightDistance * pointLightDistance);

    // Calculate fragColor
    vec3 ambient = texelFetch(ambientMap, ivec2(gl_FragCoord.xy), 0).rgb;
    vec3 diffuse = texelFetch(diffuseMap, ivec2(gl_FragCoord.xy), 0).rgb;
    vec3 specular = texelFetch(specularMap, ivec2(gl_FragCoord.xy), 0).rgb;
    float shadow_factor = texelFetch(shadowFactorMap, ivec2(gl_FragCoord.xy), 0).r;

    vec3 lightDir = normalize(pointLightPos - position);
    vec3 viewDir = normalize(cameraPos - position);
    vec3 reflectDir = reflect(-lightDir, normal);
    vec3 halfwayDir = normalize(lightDir + viewDir);

    vec3 ambientColor = ambient * Ia;
    vec3 diffuseColor = diffuse * Id * max(dot(lightDir, normal), 0.0);
    vec3 specularColor = specular * Is * pow(max(dot(normal, halfwayDir), 0.0), 225.0);

    if(usePointLight){
        ambientColor *= attenuation;
        diffuseColor *= attenuation;
        specularColor *= attenuation;
    }
    fragColor = vec4(ambientColor + (diffuseColor + specularColor), 1.0);

    // Calculate brightColor
    float brightness = dot(fragColor.rgb, vec3(0.2126, 0.7152, 0.0722));
    if (brightness > 1)
        brightColor = vec4(fragColor.rgb, 1.0);
    else
        brightColor = vec4(0.0, 0.0, 0.0, 1.0);
}