#version 410
out vec4 fragColor;




vec3 areaLightColor=vec3(0.8, 0.6, 0.0);

void main()
{
    //fragColor = vec4(areaLightColor , 1.0);
    fragColor = vec4(0.0,1.0,0.0 , 1.0);
    //if (color.a < 0.5) discard;
}