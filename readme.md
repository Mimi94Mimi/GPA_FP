# Indoor rendering
## Introduction
This OpenGL project renders an indoor scene properly and implements several rendereing techniques using shaders written in `source/glsl`

## Showcase
### World space normal
![image](doc/world_space_normal.png)
### Diffuse color map
![image](doc/diffuse_color_map.png)
### Normal mapping on trice
![image](doc/normal_map.gif)
### Blinn-Phong shading + Deffered shading
![image](doc/deferred.gif)
### Directional light shadow
![image](doc/direct_shadow.gif)
### Directional light shadow + Volumetric light
![image](doc/direct_shadow+vol_light.gif)
### Point light shadow
![image](doc/point_light.gif)
### Area light
![image](doc/area_light.gif)
### Area light + Point light shadow
![image](doc/area_light+point_light.png)

## How to run
1. Attach these two folders at the link to the topmost directory: [Link](https://drive.google.com/drive/folders/1ekGyvzycxBspv9RQIQBIkF4xFQJtKiQS?hl=zh-tw)
2. Open `indoor_render.slnx` in Visual Studio 2026
3. Press F5 to build and execute the program.