#version 410 core

layout(location = 0) out vec4 fragColor;

uniform sampler2D image;
uniform bool horizontal;

float weight[5] = float[] (0.227027, 0.1945946, 0.1216216, 0.054054, 0.016216);

void main()
{
    vec3 result = texelFetch(image, ivec2(gl_FragCoord.xy), 0).rgb * weight[0];

    if(horizontal)
    {
        for(int i = 1; i < 5; ++i)
        {
            result += texelFetch(image, ivec2(gl_FragCoord.xy) + ivec2(i, 0), 0).rgb * weight[i];
            result += texelFetch(image, ivec2(gl_FragCoord.xy) - ivec2(i, 0), 0).rgb * weight[i];
        }
    }
    else
    {
        for(int i = 1; i < 5; ++i)
        {
            result += texelFetch(image, ivec2(gl_FragCoord.xy) + ivec2(0, i), 0).rgb * weight[i];
            result += texelFetch(image, ivec2(gl_FragCoord.xy) - ivec2(0, i), 0).rgb * weight[i];
        }
    }

    fragColor = vec4(result, 1.0);
}