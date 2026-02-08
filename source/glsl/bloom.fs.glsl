#version 410 core

uniform sampler2D scene;
uniform sampler2D bloomBlur;
float exposure = 1.0;

out vec4 fragColor;

void main()
{
    const float gamma = 2.2;

    vec3 hdrColor = texelFetch(scene, ivec2(gl_FragCoord.xy), 0).rgb;
    vec3 bloomColor = texelFetch(bloomBlur, ivec2(gl_FragCoord.xy), 0).rgb;
    vec3 blend = hdrColor + bloomColor; // additive blending
    
    // tone mapping
    vec3 result = vec3(1.0) - exp(-blend * exposure);

    // also gamma correct while we're at it       
    result = pow(result, vec3(1.0 / gamma));
    
    // fragColor = vec4(result, 1.0);
    fragColor = vec4(blend, 1.0);
}