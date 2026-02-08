#include <Common.h>
#include <GLM/gtx/quaternion.hpp>
#include "imgui/imgui.h"
#include "imgui/imgui_impl_glut.h"
#include "imgui/imgui_impl_opengl3.h"

#define MENU_TIMER_START 1
#define MENU_TIMER_STOP 2
#define MENU_EXIT 3
#define SHADOW_MAP_SIZE 1024

int WINDOW_WIDTH = 1000;
int WINDOW_HEIGHT = 600;

GLubyte timer_cnt = 0;
bool timer_enabled = true;
unsigned int timer_speed = 16;

using namespace glm;
using namespace std;

mat4 modelMatrix(1.0f), projMatrix, viewMatrix;
mat4 trice_modelMatrix = scale(translate(modelMatrix, vec3(2.05, 0.628725, -1.9)),vec3(0.001f));


// Redner control
vec3 dirLightPosition(-2.845, 2.028, -1.293);
vec3 dirLightCenter(0.542, -0.141, -0.422);
int deferredMode = 0;
bool useNormalMap = false;
bool useSSAO = false;
bool usePointLight = false;
bool useDirShadow = false;
bool useBloomEffect = false;
bool usePointLightShadow = false;
bool useAreaLight = false;
bool useVolLight = false;
vec3 pointLightPosition(1.87659, 0.4625, 0.103928);
bool useSSR = false;
bool useNPR = false;
bool useFXAA = false;
vec3 areaLightPosition(1.0, 0.5, -0.5);
vec3 volLightPosition(-2.845 * 5, 2.028 * 2.5, -1.293 * 5);

// Redner control location
GLint uUseNormalMap;
GLint uUseSSAO;
GLint uUseDirShadow;
GLint uUsePointLight;
GLint uUseBloomEffect;
GLint uUsePointLightShadow;
GLint uUseSSR;
GLint uUseNPR;
GLint uUseFXAA;

// Camera
vec3 cameraPosition(4.0f, 1.0f, -1.5f);
vec3 cameraTarget(3.0f, 1.0f, -1.5f);
vec3 cameraUpVector(0.0f, 1.0f, 0.0f);

float cameraSensitivity = 0.001f;
int cameraLastX;
int cameraLastY;
bool mouse_down;
bool mouse_pressed;

float movementSpeed = 0.1f;
vec3 moveForwardVector;
vec3 moveLeftVector;
vec3 moveRightVector;

// FBO for accumulate post-processing
GLuint accumulationFBO;
GLuint accumulationMap;

// G-buffer
struct Gbuffer
{
	GLuint fbo;
	GLuint position_map;
	GLuint normal_map;
	GLuint diffuse_map;
	GLuint ambient_map;
	GLuint specular_map;
    GLuint paramter_map;
    GLuint area_light_map;
    GLuint black_scene_map;
	GLuint depth_map;
	GLuint vao;
} gbuffer;

// Render
GLuint renderProgram;
GLuint um4m, um4v, um4p, us2dtex;
GLuint umaterial[8], ubooltex;
GLuint uRenderLightPosition;
GLuint uIsTrice;

// Normal mapping
GLuint renderTriceProgram, us2dNMtex , uboolNMtex;
GLuint Tum4p, Tum4mv, Tus2dtex;
GLuint Tumaterial[8], Tubooltex;

// Defered shading
GLuint lightProgram;
GLuint uCameraPos;
GLuint uDirLightPosition;
GLuint uDirLightCenter;

struct Deferred
{
	GLint position_map;
	GLint normal_map;
	GLint diffuse_map;
	GLint ambient_map;
	GLint specular_map;
    GLint paramter_map;
    GLint area_light_map;
    GLint is_area_light_map;
    GLint black_scene_map;
} deferred;

GLuint uDeferedMode;
typedef enum {
	NONE = 0,
	DIFFUSE_MAP = 1,
	POSITION_MAP = 2,
	NORMAL_MAP = 3,
	AMBIENT_MAP = 4,
	SPECULAR_MAP = 5,
};

// Shadow mapping
GLuint depthProg;
GLuint ulight_mvp;
GLuint shadow_tex;
GLuint shadow_matrix;
struct
{
    GLuint fbo;
	GLuint depthMap;
} shadowBuffer;

// Point light & Bloom effect
GLuint pointLightProgram;
GLuint gaussianBlurProgram;
GLuint bloomProgram;

GLuint uPointLightPos;
GLuint uPointLightPositionMap;
GLuint uPointLightNormalMap;
GLuint uPointLightAmbientMap;
GLuint uPointLightDiffuseMap;
GLuint uPointLightSpecularMap;
GLuint uPointLightShadowFactorMap;
GLuint uPointLightAreaLightMap;
GLuint uPointLightBlackSceneMap;
GLuint uPointLightCameraPos;
GLuint blurProgramImageLoc;
GLuint blurProgramHorizontalLoc;
GLuint bloomProgramSceneTexLoc;
GLuint bloomProgramBlurTexLoc;

GLuint hdrFBO;
GLuint hdrColorBuffer[2];

GLuint pingpongFBO[2];
GLuint pingpongBuffer[2];

// SSR
GLuint ssrProgram;
struct SSR
{
	GLint position_map;
	GLint normal_map;
	GLint diffuse_map;
} ssr;

// Model data
struct Shape {
	GLuint vao;
	GLuint vbo_position;
	GLuint vbo_normal;
	GLuint vbo_texcoord;
    GLuint vbo_tangent;
	GLuint ibo;
	int drawCount;
	int materialID;
	bool drawlines; // For line object
};

struct Material {
	vec3 ka; // ambient
	vec3 kd; // diffuse
	vec3 ks; // specular
	float n; // shininess

	vec3 ke; // emissive
	float ior; // index of refraction
	float alpha; // opacity

	GLuint diffuse_tex; // diffuse texture
    GLuint NM_tex;	// normal_mapping
};

// Area Light
#include "other/LTC_Matrix.h" // contains float arrays LTC1 and LTC2
struct LTC_matrices {
	GLuint mat1;
	GLuint mat2;
};

LTC_matrices mLTC;

struct VertexAL {
	glm::vec3 position;
	glm::vec3 normal;
	glm::vec2 texcoord;
};

// Area light
VertexAL areaLightVertices[6] = {
	/*{{-8.0f, 2.4f, -1.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f}}, // 0 1 5 4
	{ {-8.0f, 2.4f,  1.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f} },
	{ {-8.0f, 0.4f,  1.0f}, {1.0f, 0.0f, 0.0f}, {1.0f, 1.0f} },
	{ {-8.0f, 2.4f, -1.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f} },
	{ {-8.0f, 0.4f,  1.0f}, {1.0f, 0.0f, 0.0f}, {1.0f, 1.0f} },
	{ {-8.0f, 0.4f, -1.0f}, {1.0f, 0.0f, 0.0f}, {1.0f, 0.0f} }*/
		{{-0.5f, 0.5f, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f}}, // 0 1 5 4
		{ {0.5f, 0.5f,  0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f} },
		{ {0.5f, -0.5f, 0.0f}, {1.0f, 0.0f, 0.0f}, {1.0f, 1.0f} },
		{ {-0.5f, 0.5f, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f} },
		{ {0.5f, -0.5f, 0.0f}, {1.0f, 0.0f, 0.0f}, {1.0f, 1.0f} },
		{ {-0.5f, -0.5f,0.0f}, {1.0f, 0.0f, 0.0f}, {1.0f, 0.0f} }
};

GLuint areaLightVBO, areaLightVAO;
vec3 areaLightColor = vec3(0.8, 0.6, 0.0);
float areaLightRot = 0.0;
GLuint areaLightProgram;
GLuint alum4m, alum4v, alum4p, alcolor;
GLuint al_point[4], al_col, al_int, al_vp, al_mod, al_LTC1, al_LTC2, uIsAreaLightFrag;

mat4 areaLightModelMatrix(1.0f);

GLuint uboolAreaLight;
GLuint uboolVolLight;

std::vector<Shape> shapes, trice_shapes;
std::vector<Material> materials, trice_materials;
Shape pointLightSphere;

// vol light
GLuint volLightFBO;
GLuint volLightRBO;
GLuint volLightTex[2];
GLuint volLightFBProgram;
GLuint volLightRenderProgram;

GLuint volLightFBProgramMV;
GLuint volLightFBProgramP;
GLuint volLightFBProgramUseTex;
GLuint volLightFBProgramTexColor;
GLuint volLightFBProgramTexLoc;
//GLuint umaterial[8];

GLuint volLightBlackSceneTexLoc;
GLuint volLightOrdinarySceneTexLoc;
GLuint volLightPosOnScreen;
const vec3 backGroundColor = vec3(0.19, 0.19, 0.19);
const vec3 blackColor = vec3(0, 0, 0);
const vec3 whiteColor = vec3(1.0, 1.0, 1.0);

// point light shadow
GLuint depthCubeMap;
GLuint depthMapFBO;
GLuint depthCubeMapProgram;
// uniform
GLuint uDepthModel;
GLuint uDepthShadowMatrices[6];
GLuint uDepthPointLightPos;
GLuint uDepthFarPlane;
// parameters
const float POINT_SHADOW_NEAR = 0.22;
const float POINT_SHADOW_FAR = 10.0;

GLuint uWorldSpacePointLightPos;
GLuint uViewSpacePointLightPos;
GLuint uRenderFarPlane;
GLuint renderProgramDepthCubeMapLoc;

char** loadShaderSource(const char* file)
{
    FILE* fp = fopen(file, "rb");
    fseek(fp, 0, SEEK_END);
    long sz = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    char *src = new char[sz + 1];
    fread(src, sizeof(char), sz, fp);
    src[sz] = '\0';
    char **srcp = new char*[1];
    srcp[0] = src;
    return srcp;
}

void freeShaderSource(char** srcp)
{
    delete[] srcp[0];
    delete[] srcp;
}

void loadScene()
{
	const aiScene* scene = aiImportFile("../assets/obj/Grey_White_Room.obj", aiProcessPreset_TargetRealtime_MaxQuality);

	 // Load materials (22 materials)
	for (unsigned int i = 0; i < scene->mNumMaterials; i++) {
		aiMaterial* material = scene->mMaterials[i];
		Material m;

		aiColor3D colorValue;
		float floatValue;
		// Shininess
		material->Get(AI_MATKEY_SHININESS, floatValue);
		m.n = floatValue;
		// Ka, Kd, Ks
		material->Get(AI_MATKEY_COLOR_AMBIENT, colorValue);
		m.ka = vec3(colorValue.r, colorValue.g, colorValue.b);
		material->Get(AI_MATKEY_COLOR_DIFFUSE, colorValue);
		m.kd = vec3(colorValue.r, colorValue.g, colorValue.b);
		material->Get(AI_MATKEY_COLOR_SPECULAR, colorValue);
		m.ks = vec3(colorValue.r, colorValue.g, colorValue.b);
		// Ke, Refraction, Opacity, Illumination Model
		material->Get(AI_MATKEY_COLOR_EMISSIVE, colorValue);
		m.ke = vec3(colorValue.r, colorValue.g, colorValue.b);
		material->Get(AI_MATKEY_REFRACTI, floatValue);
		m.ior = floatValue;
		material->Get(AI_MATKEY_OPACITY, floatValue);
		m.alpha = floatValue;
		
		// Texture
		aiString texPath;
		if (AI_SUCCESS == material->GetTexture(aiTextureType_DIFFUSE, 0, &texPath)) {

			std::string fullTexPath = "../assets/obj/" + std::string(texPath.C_Str());
			texture_data tdata = loadImg(fullTexPath.c_str());

			glGenTextures(1, &m.diffuse_tex);
			glBindTexture(GL_TEXTURE_2D, m.diffuse_tex);
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, tdata.width, tdata.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, tdata.data);
			glGenerateMipmap(GL_TEXTURE_2D);
			
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		}
		else {
			m.diffuse_tex = 0;
		}

		materials.push_back(m);
	}

	// Load meshes (67 meshes)
	for (unsigned int m = 0; m < scene->mNumMeshes; m++) {
		aiMesh* mesh = scene->mMeshes[m];
		Shape shape;

		shape.materialID = mesh->mMaterialIndex;

		// Traverse each vertex
		std::vector<float> positions;
		std::vector<float> normals;
		std::vector<float> texcoords;
        std::vector<float> tangents;
		for (unsigned int v = 0; v < mesh->mNumVertices; v++) {
			positions.push_back(mesh->mVertices[v].x);
			positions.push_back(mesh->mVertices[v].y);
			positions.push_back(mesh->mVertices[v].z);
			normals.push_back(mesh->mNormals[v].x);
			normals.push_back(mesh->mNormals[v].y);
			normals.push_back(mesh->mNormals[v].z);
			if (mesh->mTextureCoords[0]) {
				texcoords.push_back(mesh->mTextureCoords[0][v].x);
				texcoords.push_back(mesh->mTextureCoords[0][v].y);
			}
			else {
				texcoords.push_back(0.0f);
				texcoords.push_back(0.0f);
			}
            tangents.push_back(0);
			tangents.push_back(0);
			tangents.push_back(0);
		}

		// VAO
		glGenVertexArrays(1, &shape.vao);
		glBindVertexArray(shape.vao);

		// VBO for vertex positions
		glGenBuffers(1, &shape.vbo_position);
		glBindBuffer(GL_ARRAY_BUFFER, shape.vbo_position);
		glBufferData(GL_ARRAY_BUFFER, positions.size() * sizeof(GLfloat), &positions[0], GL_STATIC_DRAW);
		glEnableVertexAttribArray(0);
		glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, 0);

		// VBO for vertex normals
		glGenBuffers(1, &shape.vbo_normal);
		glBindBuffer(GL_ARRAY_BUFFER, shape.vbo_normal);
		glBufferData(GL_ARRAY_BUFFER, normals.size() * sizeof(GLfloat), &normals[0], GL_STATIC_DRAW);
		glEnableVertexAttribArray(1);
		glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 0, 0);

		// VBO for vertex texture coordinates
		glGenBuffers(1, &shape.vbo_texcoord);
		glBindBuffer(GL_ARRAY_BUFFER, shape.vbo_texcoord);
		glBufferData(GL_ARRAY_BUFFER, texcoords.size() * sizeof(GLfloat), &texcoords[0], GL_STATIC_DRAW);
		glEnableVertexAttribArray(2);
		glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 0, 0);

        // VBO for vertex texture coordinates
		glGenBuffers(1, &shape.vbo_tangent);
		glBindBuffer(GL_ARRAY_BUFFER, shape.vbo_tangent);
		glBufferData(GL_ARRAY_BUFFER, tangents.size() * sizeof(GLfloat), &tangents[0], GL_STATIC_DRAW);
		glEnableVertexAttribArray(3);
		glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, 0, 0);

		// IBO
		std::vector<GLuint> indices;
		shape.drawlines = false;
		for (unsigned int f = 0; f < mesh->mNumFaces; f++) {
			aiFace face = mesh->mFaces[f];
			if (face.mNumIndices == 2) shape.drawlines = true;  // for line object
			for (unsigned int j = 0; j < face.mNumIndices; j++) {
				indices.push_back(face.mIndices[j]);
			}
		}
		shape.drawCount = indices.size();

		glGenBuffers(1, &shape.ibo);
		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, shape.ibo);
		glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), &indices[0], GL_STATIC_DRAW);

		glBindVertexArray(0);

		shapes.push_back(shape);
	}

	aiReleaseImport(scene);
}

void loadTrice()
{
    const aiScene* trice = aiImportFile("../assets/obj/trice.obj", aiProcessPreset_TargetRealtime_MaxQuality);

	// Load materials (22 materials)
	for (unsigned int i = 0; i < trice->mNumMaterials; i++) {
		aiMaterial* material = trice->mMaterials[i];
		Material m;

		aiColor3D colorValue;
		float floatValue;
		// Shininess
		material->Get(AI_MATKEY_SHININESS, floatValue);
		m.n = floatValue;
		// Ka, Kd, Ks
		material->Get(AI_MATKEY_COLOR_AMBIENT, colorValue);
		m.ka = vec3(colorValue.r, colorValue.g, colorValue.b);
		material->Get(AI_MATKEY_COLOR_DIFFUSE, colorValue);
		m.kd = vec3(colorValue.r, colorValue.g, colorValue.b);
		material->Get(AI_MATKEY_COLOR_SPECULAR, colorValue);
		m.ks = vec3(colorValue.r, colorValue.g, colorValue.b);
		// Ke, Refraction, Opacity, Illumination Model
		material->Get(AI_MATKEY_COLOR_EMISSIVE, colorValue);
		m.ke = vec3(colorValue.r, colorValue.g, colorValue.b);
		material->Get(AI_MATKEY_REFRACTI, floatValue);
		m.ior = floatValue;
		material->Get(AI_MATKEY_OPACITY, floatValue);
		m.alpha = floatValue;

		// Texture
		aiString texPath;
		if (AI_SUCCESS == material->GetTexture(aiTextureType_DIFFUSE, 0, &texPath)) {

			std::string fullTexPath = "../assets/obj/" + std::string(texPath.C_Str());
			texture_data tdata = loadImg(fullTexPath.c_str());

			glGenTextures(1, &m.diffuse_tex);
			glBindTexture(GL_TEXTURE_2D, m.diffuse_tex);
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, tdata.width, tdata.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, tdata.data);
			glGenerateMipmap(GL_TEXTURE_2D);

			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		}
		else {
			m.diffuse_tex = 0;
		}
		if (AI_SUCCESS == material->GetTexture(aiTextureType_HEIGHT, 0, &texPath)) {
			//cout << "3333333333" << endl;
			std::string fullTexPath = "../assets/obj/" + std::string(texPath.C_Str());
			texture_data tdata = loadImg(fullTexPath.c_str());

			glActiveTexture(GL_TEXTURE3);
			glGenTextures(1, &m.NM_tex);
			glBindTexture(GL_TEXTURE_2D, m.NM_tex);
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, tdata.width, tdata.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, tdata.data);
			glGenerateMipmap(GL_TEXTURE_2D);

			/*glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);*/

		}
		else {
			m.NM_tex = 0;
		}

		trice_materials.push_back(m);
	}

	// Load meshes (67 meshes)
	for (unsigned int m = 0; m < trice->mNumMeshes; m++) {
		aiMesh* mesh = trice->mMeshes[m];
		Shape shape;

		shape.drawCount = mesh->mNumFaces * 3;
		shape.materialID = mesh->mMaterialIndex;

		// Traverse each vertex
		std::vector<float> positions;
		std::vector<float> normals;
		std::vector<float> texcoords;
		std::vector<float> tangents;
		for (unsigned int v = 0; v < mesh->mNumVertices; v++) {
			positions.push_back(mesh->mVertices[v].x);
			positions.push_back(mesh->mVertices[v].y);
			positions.push_back(mesh->mVertices[v].z);
			normals.push_back(mesh->mNormals[v].x);
			normals.push_back(mesh->mNormals[v].y);
			normals.push_back(mesh->mNormals[v].z);
			if (mesh->mTextureCoords[0]) {
				texcoords.push_back(mesh->mTextureCoords[0][v].x);
				texcoords.push_back(mesh->mTextureCoords[0][v].y);
			}
			else {
				texcoords.push_back(0.0f);
				texcoords.push_back(0.0f);
			}
			tangents.push_back(mesh->mTangents[v].x);
			tangents.push_back(mesh->mTangents[v].y);
			tangents.push_back(mesh->mTangents[v].z);
			/*if (mesh->HasTangentsAndBitangents()) {
				cout <<"YYYYYYYYY" << endl;
			}*/
			
		}

		// VAO
		glGenVertexArrays(1, &shape.vao);
		glBindVertexArray(shape.vao);

		// VBO for vertex positions
		glGenBuffers(1, &shape.vbo_position);
		glBindBuffer(GL_ARRAY_BUFFER, shape.vbo_position);
		glBufferData(GL_ARRAY_BUFFER, positions.size() * sizeof(GLfloat), &positions[0], GL_STATIC_DRAW);
		glEnableVertexAttribArray(0);
		glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, 0);

		// VBO for vertex normals
		glGenBuffers(1, &shape.vbo_normal);
		glBindBuffer(GL_ARRAY_BUFFER, shape.vbo_normal);
		glBufferData(GL_ARRAY_BUFFER, normals.size() * sizeof(GLfloat), &normals[0], GL_STATIC_DRAW);
		glEnableVertexAttribArray(1);
		glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 0, 0);

		// VBO for vertex texture coordinates
		glGenBuffers(1, &shape.vbo_texcoord);
		glBindBuffer(GL_ARRAY_BUFFER, shape.vbo_texcoord);
		glBufferData(GL_ARRAY_BUFFER, texcoords.size() * sizeof(GLfloat), &texcoords[0], GL_STATIC_DRAW);
		glEnableVertexAttribArray(2);
		glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 0, 0);

		// VBO for tangent
		glGenBuffers(1, &shape.vbo_tangent);
		glBindBuffer(GL_ARRAY_BUFFER, shape.vbo_tangent);
		glBufferData(GL_ARRAY_BUFFER, tangents.size() * sizeof(GLfloat), &tangents[0], GL_STATIC_DRAW);
		glEnableVertexAttribArray(3);
		glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, 0, 0);

		// IBO
		std::vector<GLuint> indices;
		for (unsigned int f = 0; f < mesh->mNumFaces; f++) {
			aiFace face = mesh->mFaces[f];
			for (unsigned int j = 0; j < face.mNumIndices; j++) {
				indices.push_back(face.mIndices[j]);
			}
		}

		glGenBuffers(1, &shape.ibo);
		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, shape.ibo);
		glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), &indices[0], GL_STATIC_DRAW);

		glBindVertexArray(0);

		trice_shapes.push_back(shape);
	}
    aiReleaseImport(trice);
}

void loadPointLightSphere()
{
	const aiScene* scene = aiImportFile("../assets/obj/sphere.obj", aiProcessPreset_TargetRealtime_MaxQuality);
	aiMesh* mesh = scene->mMeshes[0];
	Shape shape;
	glGenVertexArrays(1, &shape.vao);
	glBindVertexArray(shape.vao);

	glGenBuffers(1, &shape.vbo_position);
	glBindBuffer(GL_ARRAY_BUFFER, shape.vbo_position);
	glBufferData(GL_ARRAY_BUFFER, mesh->mNumVertices * 3 * sizeof(GL_FLOAT), &mesh->mVertices[0][0], GL_STATIC_DRAW);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, 0);

	glGenBuffers(1, &shape.vbo_normal);
	glBindBuffer(GL_ARRAY_BUFFER, shape.vbo_normal);
	glBufferData(GL_ARRAY_BUFFER, mesh->mNumVertices * 3 * sizeof(GL_FLOAT), &mesh->mNormals[0][0], GL_STATIC_DRAW);
	glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 0, 0);

	glGenBuffers(1, &shape.vbo_texcoord);
	glBindBuffer(GL_ARRAY_BUFFER, shape.vbo_texcoord);
	glBufferData(GL_ARRAY_BUFFER, mesh->mNumVertices * 2 * sizeof(GL_FLOAT), NULL, GL_STATIC_DRAW);
	for (unsigned int v = 0; v < mesh->mNumVertices; ++v) {
		glBufferSubData(GL_ARRAY_BUFFER, v * 2 * sizeof(GL_FLOAT), sizeof(GL_FLOAT), &mesh->mTextureCoords[0][v][0]);
		glBufferSubData(GL_ARRAY_BUFFER, v * 2 * sizeof(GL_FLOAT) + sizeof(GL_FLOAT), sizeof(GL_FLOAT), &mesh->mTextureCoords[0][v][1]);
	}
	glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 0, 0);

    glGenBuffers(1, &shape.vbo_tangent);
	glBindBuffer(GL_ARRAY_BUFFER, shape.vbo_tangent);
	glBufferData(GL_ARRAY_BUFFER, mesh->mNumVertices * 3 * sizeof(GL_FLOAT), &mesh->mVertices[0][0], GL_STATIC_DRAW);
	glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, 0, 0);

	glEnableVertexAttribArray(0);
	glEnableVertexAttribArray(1);
	glEnableVertexAttribArray(2);
    glEnableVertexAttribArray(3);

	glGenBuffers(1, &shape.ibo);
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, shape.ibo);
	glBufferData(GL_ELEMENT_ARRAY_BUFFER, mesh->mNumFaces * 3 * sizeof(GL_UNSIGNED_INT), NULL, GL_STATIC_DRAW);
	for (unsigned int f = 0; f < mesh->mNumFaces; ++f) {
		glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, f * 3 * sizeof(GL_UNSIGNED_INT), sizeof(GL_UNSIGNED_INT), &mesh->mFaces[f].mIndices[0]);
		glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, f * 3 * sizeof(GL_UNSIGNED_INT) + sizeof(GL_UNSIGNED_INT), sizeof(GL_UNSIGNED_INT), &mesh->mFaces[f].mIndices[1]);
		glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, f * 3 * sizeof(GL_UNSIGNED_INT) + sizeof(GL_UNSIGNED_INT) * 2, sizeof(GL_UNSIGNED_INT), &mesh->mFaces[f].mIndices[2]);
	}

	shape.materialID = mesh->mMaterialIndex;
	shape.drawCount = mesh->mNumFaces * 3;
	pointLightSphere = shape;

	aiReleaseImport(scene);
}

// Area Light
GLuint loadMTexture(const float* matrixTable) {
	GLuint texture;
	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_2D, texture);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 64, 64, 0, GL_RGBA, GL_FLOAT, matrixTable);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glBindTexture(GL_TEXTURE_2D, 0);
	return texture;
}

GLuint texture;

void My_Init()
{
    glClearColor(0.3f, 0.3f, 0.3f, 1.0f);
	glEnable(GL_DEPTH_TEST);
	glDepthFunc(GL_LEQUAL);
    ////////////////////////////////////
	// Create shadow buffer
	////////////////////////////////////
    glGenFramebuffers(1, &shadowBuffer.fbo);
	glBindFramebuffer(GL_FRAMEBUFFER, shadowBuffer.fbo);

	glGenTextures(1, &shadowBuffer.depthMap);
	glBindTexture(GL_TEXTURE_2D, shadowBuffer.depthMap);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT32, SHADOW_MAP_SIZE, SHADOW_MAP_SIZE, 0,  GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);

	glFramebufferTexture(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, shadowBuffer.depthMap, 0);

	//glEnableVertexAttribArray(2);

	////////////////////////////////////
	// Create FBO for accumulating post-processing effect results
	////////////////////////////////////
	glGenFramebuffers(1, &accumulationFBO);
	glBindFramebuffer(GL_FRAMEBUFFER, accumulationFBO);

	glGenTextures(1, &accumulationMap);
	glBindTexture(GL_TEXTURE_2D, accumulationMap);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, WINDOW_WIDTH, WINDOW_HEIGHT, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

	glFramebufferTexture(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, accumulationMap, 0);

	////////////////////////////////////
	// Create G-buffer
	////////////////////////////////////
	glGenFramebuffers(1, &gbuffer.fbo);
	glBindFramebuffer(GL_FRAMEBUFFER, gbuffer.fbo);

	glGenTextures(1, &gbuffer.position_map);
	glBindTexture(GL_TEXTURE_2D, gbuffer.position_map);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, WINDOW_WIDTH, WINDOW_HEIGHT, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

	glGenTextures(1, &gbuffer.normal_map);
	glBindTexture(GL_TEXTURE_2D, gbuffer.normal_map);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, WINDOW_WIDTH, WINDOW_HEIGHT, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

	glGenTextures(1, &gbuffer.diffuse_map);
	glBindTexture(GL_TEXTURE_2D, gbuffer.diffuse_map);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, WINDOW_WIDTH, WINDOW_HEIGHT, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

	glGenTextures(1, &gbuffer.ambient_map);
	glBindTexture(GL_TEXTURE_2D, gbuffer.ambient_map);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, WINDOW_WIDTH, WINDOW_HEIGHT, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

	glGenTextures(1, &gbuffer.specular_map);
	glBindTexture(GL_TEXTURE_2D, gbuffer.specular_map);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, WINDOW_WIDTH, WINDOW_HEIGHT, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    glGenTextures(1, &gbuffer.paramter_map);
	glBindTexture(GL_TEXTURE_2D, gbuffer.paramter_map);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, WINDOW_WIDTH, WINDOW_HEIGHT, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    glGenTextures(1, &gbuffer.area_light_map);
	glBindTexture(GL_TEXTURE_2D, gbuffer.area_light_map);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, WINDOW_WIDTH, WINDOW_HEIGHT, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    glGenTextures(1, &gbuffer.black_scene_map);
	glBindTexture(GL_TEXTURE_2D, gbuffer.black_scene_map);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, WINDOW_WIDTH, WINDOW_HEIGHT, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

	glGenTextures(1, &gbuffer.depth_map);
	glBindTexture(GL_TEXTURE_2D, gbuffer.depth_map);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT32, WINDOW_WIDTH, WINDOW_HEIGHT, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

	glFramebufferTexture(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, gbuffer.position_map, 0);
	glFramebufferTexture(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, gbuffer.normal_map, 0);
	glFramebufferTexture(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT2, gbuffer.diffuse_map, 0);
	glFramebufferTexture(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT3, gbuffer.ambient_map, 0);
	glFramebufferTexture(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT4, gbuffer.specular_map, 0);
    glFramebufferTexture(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT5, gbuffer.paramter_map, 0);
    glFramebufferTexture(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT6, gbuffer.area_light_map, 0);
    glFramebufferTexture(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT7, gbuffer.black_scene_map, 0);
	glFramebufferTexture(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, gbuffer.depth_map, 0);

	glGenVertexArrays(1, &gbuffer.vao);
	glBindVertexArray(gbuffer.vao);

	////////////////////////////////////
	// Load models
	////////////////////////////////////
	loadScene();
    loadTrice();
	loadPointLightSphere();

    ////////////////////////////////////
	// Shadow program
	////////////////////////////////////
    GLuint shadow_vs;
    GLuint shadow_fs;
    char** shadowVSSource = loadShaderSource("glsl/shadow.vs.glsl");
	char** shadowFSSource = loadShaderSource("glsl/shadow.fs.glsl");

	shadow_vs = glCreateShader(GL_VERTEX_SHADER);
	glShaderSource(shadow_vs, 1, shadowVSSource, 0);
	glCompileShader(shadow_vs);
	shaderLog(shadow_vs);

    shadow_fs = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(shadow_fs, 1, shadowFSSource, 0);
    glCompileShader(shadow_fs);
    shaderLog(shadow_fs);

	depthProg = glCreateProgram();
	glAttachShader(depthProg, shadow_vs);
    glAttachShader(depthProg, shadow_fs);
	glLinkProgram(depthProg);
	ulight_mvp = glGetUniformLocation(depthProg, "mvp");

	////////////////////////////////////
	// Render program
	////////////////////////////////////
	renderProgram = glCreateProgram();
	GLuint vertexShader = glCreateShader(GL_VERTEX_SHADER);
	GLuint fragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
	char** vertexShaderSource = loadShaderSource("glsl/render.vs.glsl");
	char** fragmentShaderSource = loadShaderSource("glsl/render.fs.glsl");
	glShaderSource(vertexShader, 1, vertexShaderSource, NULL);
	glShaderSource(fragmentShader, 1, fragmentShaderSource, NULL);
	freeShaderSource(vertexShaderSource);
	freeShaderSource(fragmentShaderSource);
	glCompileShader(vertexShader);
	glCompileShader(fragmentShader);
	shaderLog(vertexShader);
	shaderLog(fragmentShader);
	glAttachShader(renderProgram, vertexShader);
	glAttachShader(renderProgram, fragmentShader);
	glDeleteShader(vertexShader);
	glDeleteShader(fragmentShader);

	glLinkProgram(renderProgram);
	um4p = glGetUniformLocation(renderProgram, "um4p");
	um4v = glGetUniformLocation(renderProgram, "um4v");
	um4m = glGetUniformLocation(renderProgram, "um4m");
	us2dtex = glGetUniformLocation(renderProgram, "tex");
	umaterial[0] = glGetUniformLocation(renderProgram, "material.ka");
	umaterial[1] = glGetUniformLocation(renderProgram, "material.kd");
	umaterial[2] = glGetUniformLocation(renderProgram, "material.ks");
	umaterial[3] = glGetUniformLocation(renderProgram, "material.ke");
	umaterial[4] = glGetUniformLocation(renderProgram, "material.n");
	umaterial[5] = glGetUniformLocation(renderProgram, "material.ior");
	umaterial[6] = glGetUniformLocation(renderProgram, "material.alpha");
	ubooltex = glGetUniformLocation(renderProgram, "useTexture");
    shadow_matrix = glGetUniformLocation(renderProgram, "shadow_matrix");  //shadow mapping
    shadow_tex = glGetUniformLocation(renderProgram, "shadow_tex");  //shadow mapping
    //trice
    uRenderLightPosition = glGetUniformLocation(renderProgram, "light_pos");  
    uIsTrice = glGetUniformLocation(renderProgram, "isTrice");
	uboolNMtex = glGetUniformLocation(renderProgram, "useNMTexture");
    us2dNMtex = glGetUniformLocation(renderProgram, "NMtex");
    //area
	uboolAreaLight = glGetUniformLocation(renderProgram, "useAreaLight");
	al_point[0] = glGetUniformLocation(renderProgram, "areaLight.points[0]");
	al_point[1] = glGetUniformLocation(renderProgram, "areaLight.points[1]");
	al_point[2] = glGetUniformLocation(renderProgram, "areaLight.points[2]");
	al_point[3] = glGetUniformLocation(renderProgram, "areaLight.points[3]");
	al_col = glGetUniformLocation(renderProgram, "areaLight.color");
	al_int = glGetUniformLocation(renderProgram, "areaLight.intensity");
	al_vp = glGetUniformLocation(renderProgram, "viewPosition");
	al_mod = glGetUniformLocation(renderProgram, "alModel");
	al_LTC1 = glGetUniformLocation(renderProgram, "LTC1");
	al_LTC2 = glGetUniformLocation(renderProgram, "LTC2");
    uIsAreaLightFrag = glGetUniformLocation(renderProgram, "isAreaLightFrag");

    // vol light
    volLightFBProgramTexColor = glGetUniformLocation(renderProgram, "volTexColor");

    // point light shader
    //uUsePointLightShadow = glGetUniformLocation(renderProgram, "usePointLightShadow");
	uWorldSpacePointLightPos = glGetUniformLocation(renderProgram, "worldPointLightPos");
	uViewSpacePointLightPos = glGetUniformLocation(renderProgram, "viewPointLightPos");
	uRenderFarPlane = glGetUniformLocation(renderProgram, "far_plane");
	renderProgramDepthCubeMapLoc = glGetUniformLocation(renderProgram, "depthMap");


    ////////////////////////////////////
	// Area Light  program
	////////////////////////////////////
    // Area Light

	mLTC.mat1 = loadMTexture(LTC1);
	mLTC.mat2 = loadMTexture(LTC2);
	glGenVertexArrays(1, &areaLightVAO);
	glBindVertexArray(areaLightVAO);

	glGenBuffers(1, &areaLightVBO);
	glBindBuffer(GL_ARRAY_BUFFER, areaLightVBO);
	glBufferData(GL_ARRAY_BUFFER, sizeof(areaLightVertices), areaLightVertices, GL_STATIC_DRAW);

	// position
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(GLfloat),(GLvoid*)0);
	glEnableVertexAttribArray(0);

	// normal
	glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(GLfloat),(GLvoid*)(3 * sizeof(GLfloat)));
	glEnableVertexAttribArray(1);

	// texcoord
	glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(GLfloat),(GLvoid*)(6 * sizeof(GLfloat)));
	GLuint areaLightVertexShader;
	GLuint areaLightFragmentShader;
	char** areaLightVertexShaderSource = loadShaderSource("glsl/areaLight.vs.glsl");
	char** areaLightFragmentShaderSource = loadShaderSource("glsl/areaLight.fs.glsl");
	areaLightVertexShader = glCreateShader(GL_VERTEX_SHADER);
	glShaderSource(areaLightVertexShader, 1, areaLightVertexShaderSource, 0);
	glCompileShader(areaLightVertexShader);
	shaderLog(areaLightVertexShader);
	areaLightFragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
	glShaderSource(areaLightFragmentShader, 1, areaLightFragmentShaderSource, 0);
	glCompileShader(areaLightFragmentShader);
	shaderLog(areaLightFragmentShader);

	areaLightProgram = glCreateProgram();
	glAttachShader(areaLightProgram, areaLightVertexShader);
	glAttachShader(areaLightProgram, areaLightFragmentShader);
	glLinkProgram(areaLightProgram);
	alum4m = glGetUniformLocation(areaLightProgram, "um4m");
	alum4v = glGetUniformLocation(areaLightProgram, "um4v");
	alum4p = glGetUniformLocation(areaLightProgram, "um4p");
	alcolor = glGetUniformLocation(areaLightProgram, "areaLightColor");

    ////////////////////////////////////
	// Point Light Shadow program
	////////////////////////////////////
    depthCubeMapProgram = glCreateProgram();
	GLuint vertexShader0 = glCreateShader(GL_VERTEX_SHADER);
	GLuint geometryShader0 = glCreateShader(GL_GEOMETRY_SHADER);
	GLuint fragmentShader0 = glCreateShader(GL_FRAGMENT_SHADER);
	char** vertexShaderSource0 = loadShaderSource("glsl/depth_vertex.vs.glsl");
	char** geometryShaderSource0 = loadShaderSource("glsl/depth_geometry.gs.glsl");
	char** fragmentShaderSource0 = loadShaderSource("glsl/depth_fragment.fs.glsl");
	glShaderSource(vertexShader0, 1, vertexShaderSource0, NULL);
	glShaderSource(geometryShader0, 1, geometryShaderSource0, NULL);
	glShaderSource(fragmentShader0, 1, fragmentShaderSource0, NULL);
	freeShaderSource(vertexShaderSource0);
	freeShaderSource(geometryShaderSource0);
	freeShaderSource(fragmentShaderSource0);
	glCompileShader(vertexShader0);
	glCompileShader(geometryShader0);
	glCompileShader(fragmentShader0);
	shaderLog(vertexShader0);
	shaderLog(geometryShader0);
	shaderLog(fragmentShader0);
	glAttachShader(depthCubeMapProgram, vertexShader0);
	glAttachShader(depthCubeMapProgram, geometryShader0);
	glAttachShader(depthCubeMapProgram, fragmentShader0);
	glDeleteShader(vertexShader0);
	glDeleteShader(geometryShader0);
	glDeleteShader(fragmentShader0);

	glLinkProgram(depthCubeMapProgram);
	uDepthModel = glGetUniformLocation(depthCubeMapProgram, "model");
	uDepthShadowMatrices[0] = glGetUniformLocation(depthCubeMapProgram, "shadowMatrices[0]");
	uDepthShadowMatrices[1] = glGetUniformLocation(depthCubeMapProgram, "shadowMatrices[1]");
	uDepthShadowMatrices[2] = glGetUniformLocation(depthCubeMapProgram, "shadowMatrices[2]");
	uDepthShadowMatrices[3] = glGetUniformLocation(depthCubeMapProgram, "shadowMatrices[3]");
	uDepthShadowMatrices[4] = glGetUniformLocation(depthCubeMapProgram, "shadowMatrices[4]");
	uDepthShadowMatrices[5] = glGetUniformLocation(depthCubeMapProgram, "shadowMatrices[5]");
	uDepthPointLightPos = glGetUniformLocation(depthCubeMapProgram, "lightPos");
	uDepthFarPlane = glGetUniformLocation(depthCubeMapProgram, "far_plane");

    // Point Light Shadow
    glGenFramebuffers(1, &depthMapFBO);
	glBindFramebuffer(GL_FRAMEBUFFER, depthMapFBO);
	glGenTextures(1, &depthCubeMap);
	glBindTexture(GL_TEXTURE_CUBE_MAP, depthCubeMap);
	for (unsigned int i = 0; i < 6; ++i)
		glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, GL_DEPTH_COMPONENT,
			SHADOW_MAP_SIZE, SHADOW_MAP_SIZE, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
	glFramebufferTexture(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, depthCubeMap, 0);
	// glDrawBuffer(GL_NONE);
	// glReadBuffer(GL_NONE);
	// glBindFramebuffer(GL_FRAMEBUFFER, 0);


    ////////////////////////////////////
	// Render Trice program
	////////////////////////////////////
    // renderTriceProgram = glCreateProgram();
	// GLuint vertexShaderNM = glCreateShader(GL_VERTEX_SHADER);
	// GLuint fragmentShaderNM = glCreateShader(GL_FRAGMENT_SHADER);
	// char** vertexShaderSourceNM = loadShaderSource("NMvertex.vs.glsl");
	// char** fragmentShaderSourceNM = loadShaderSource("NMfragment.fs.glsl");
	// glShaderSource(vertexShaderNM, 1, vertexShaderSourceNM, NULL);
	// glShaderSource(fragmentShaderNM, 1, fragmentShaderSourceNM, NULL);
	// freeShaderSource(vertexShaderSourceNM);
	// freeShaderSource(fragmentShaderSourceNM);
	// glCompileShader(vertexShaderNM);
	// glCompileShader(fragmentShaderNM);
	// shaderLog(vertexShaderNM);
	// shaderLog(fragmentShaderNM);
	// glAttachShader(renderTriceProgram, vertexShaderNM);
	// glAttachShader(renderTriceProgram, fragmentShaderNM);
	// glDeleteShader(vertexShaderNM);
	// glDeleteShader(fragmentShaderNM);

	// glLinkProgram(renderTriceProgram);
	// Tum4p = glGetUniformLocation(renderTriceProgram, "um4p");
	// Tum4mv = glGetUniformLocation(renderTriceProgram, "um4mv");
	// Tus2dtex = glGetUniformLocation(renderTriceProgram, "tex");
	// //us2dNMtex = glGetUniformLocation(renderTriceProgram, "NMtex");
	// Tumaterial[0] = glGetUniformLocation(renderTriceProgram, "material.ka");
	// Tumaterial[1] = glGetUniformLocation(renderTriceProgram, "material.kd");
	// Tumaterial[2] = glGetUniformLocation(renderTriceProgram, "material.ks");
	// Tumaterial[3] = glGetUniformLocation(renderTriceProgram, "material.ke");
	// Tumaterial[4] = glGetUniformLocation(renderTriceProgram, "material.n");
	// Tumaterial[5] = glGetUniformLocation(renderTriceProgram, "material.ior");
	// Tumaterial[6] = glGetUniformLocation(renderTriceProgram, "material.alpha");
	// Tumaterial[7] = glGetUniformLocation(renderTriceProgram, "material.ilModel");

	////////////////////////////////////
	// Defered shading (& Blinn-Phong shading) program
	////////////////////////////////////
	GLuint deferredVertexShader;
	GLuint deferredFragmentShader;
	char** deferredVertexShaderSource = loadShaderSource("glsl/framebuffer_reader.vs.glsl");
	char** deferredFragmentShaderSource = loadShaderSource("glsl/deferred.fs.glsl");
	deferredVertexShader = glCreateShader(GL_VERTEX_SHADER);
	glShaderSource(deferredVertexShader, 1, deferredVertexShaderSource, 0);
	glCompileShader(deferredVertexShader);
	shaderLog(deferredVertexShader);
	deferredFragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
	glShaderSource(deferredFragmentShader, 1, deferredFragmentShaderSource, 0);
	glCompileShader(deferredFragmentShader);
	shaderLog(deferredFragmentShader);

	lightProgram = glCreateProgram();
	glAttachShader(lightProgram, deferredVertexShader);
	glAttachShader(lightProgram, deferredFragmentShader);
	glLinkProgram(lightProgram);
	deferred.diffuse_map = glGetUniformLocation(lightProgram, "diffuse_map");
	deferred.normal_map = glGetUniformLocation(lightProgram, "normal_map");
	deferred.position_map = glGetUniformLocation(lightProgram, "position_map");
	deferred.ambient_map = glGetUniformLocation(lightProgram, "ambient_map");
	deferred.specular_map = glGetUniformLocation(lightProgram, "specular_map");
    deferred.paramter_map = glGetUniformLocation(lightProgram, "parameter_map");
    deferred.area_light_map = glGetUniformLocation(lightProgram, "area_light_map");
    deferred.black_scene_map = glGetUniformLocation(lightProgram, "black_scene_map");
	uDeferedMode = glGetUniformLocation(lightProgram, "mode");
	uCameraPos = glGetUniformLocation(lightProgram, "cameraPos");
    uDirLightPosition = glGetUniformLocation(lightProgram, "lightPosition");
    uDirLightCenter = glGetUniformLocation(lightProgram, "lightCenter");
    uPointLightPos = glGetUniformLocation(lightProgram, "pointLightPos"); // Light position (moved !!!)
    uUsePointLight = glGetUniformLocation(lightProgram, "usePointLight");
    uUsePointLightShadow = glGetUniformLocation(lightProgram, "usePointLightShadow");
    uUseDirShadow = glGetUniformLocation(lightProgram, "useDirShadow");
    volLightPosOnScreen = glGetUniformLocation(lightProgram, "lightPositionOnScreen");
    uboolVolLight = glGetUniformLocation(lightProgram, "useVolLight");

	////////////////////////////////////
	// Bloom effect program
	////////////////////////////////////
	// Point light
	GLuint pointLightVertexShader;
	GLuint pointLightFragmentShader;
	char** pointLightVertexShaderSource = loadShaderSource("glsl/framebuffer_reader.vs.glsl");
	char** pointLightFragmentShaderSource = loadShaderSource("glsl/point_light.fs.glsl");
	pointLightVertexShader = glCreateShader(GL_VERTEX_SHADER);
	glShaderSource(pointLightVertexShader, 1, pointLightVertexShaderSource, 0);
	glCompileShader(pointLightVertexShader);
	shaderLog(pointLightVertexShader);
	pointLightFragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
	glShaderSource(pointLightFragmentShader, 1, pointLightFragmentShaderSource, 0);
	glCompileShader(pointLightFragmentShader);
	shaderLog(pointLightFragmentShader);

	pointLightProgram = glCreateProgram();
	glAttachShader(pointLightProgram, pointLightVertexShader);
	glAttachShader(pointLightProgram, pointLightFragmentShader);
	glLinkProgram(pointLightProgram);
	uPointLightPositionMap = glGetUniformLocation(pointLightProgram, "positionMap"); // G-buffer of position
	uPointLightNormalMap = glGetUniformLocation(pointLightProgram, "normalMap");
	uPointLightAmbientMap = glGetUniformLocation(pointLightProgram, "ambientMap");
	uPointLightDiffuseMap = glGetUniformLocation(pointLightProgram, "diffuseMap");
	uPointLightSpecularMap = glGetUniformLocation(pointLightProgram, "specularMap");
    uPointLightShadowFactorMap = glGetUniformLocation(pointLightProgram, "shadowFactorMap");
    uPointLightAreaLightMap = glGetUniformLocation(pointLightProgram, "areaLightMap");
	uPointLightCameraPos = glGetUniformLocation(pointLightProgram, "cameraPos");
	
	// Gaussian blur
	GLuint vertexShader1 = glCreateShader(GL_VERTEX_SHADER);
	GLuint fragmentShader1 = glCreateShader(GL_FRAGMENT_SHADER);
	char** vertexShaderSource1 = loadShaderSource("glsl/framebuffer_reader.vs.glsl");
	char** fragmentShaderSource1 = loadShaderSource("glsl/gaussian_blur.fs.glsl");
	glShaderSource(vertexShader1, 1, vertexShaderSource1, NULL);
	glShaderSource(fragmentShader1, 1, fragmentShaderSource1, NULL);
	freeShaderSource(vertexShaderSource1);
	freeShaderSource(fragmentShaderSource1);
	glCompileShader(vertexShader1);
	glCompileShader(fragmentShader1);
	shaderLog(vertexShader1);
	shaderLog(fragmentShader1);

	gaussianBlurProgram = glCreateProgram();
	glAttachShader(gaussianBlurProgram, vertexShader1);
	glAttachShader(gaussianBlurProgram, fragmentShader1);
	glDeleteShader(vertexShader1);
	glDeleteShader(fragmentShader1);

	glLinkProgram(gaussianBlurProgram);
	blurProgramImageLoc = glGetUniformLocation(gaussianBlurProgram, "image");
	blurProgramHorizontalLoc = glGetUniformLocation(gaussianBlurProgram, "horizontal");

	// Bloom
	bloomProgram = glCreateProgram();
	GLuint vertexShader2 = glCreateShader(GL_VERTEX_SHADER);
	GLuint fragmentShader2 = glCreateShader(GL_FRAGMENT_SHADER);
	char** vertexShaderSource2 = loadShaderSource("glsl/framebuffer_reader.vs.glsl");
	char** fragmentShaderSource2 = loadShaderSource("glsl/bloom.fs.glsl");
	glShaderSource(vertexShader2, 1, vertexShaderSource2, NULL);
	glShaderSource(fragmentShader2, 1, fragmentShaderSource2, NULL);
	freeShaderSource(vertexShaderSource2);
	freeShaderSource(fragmentShaderSource2);
	glCompileShader(vertexShader2);
	glCompileShader(fragmentShader2);
	shaderLog(vertexShader2);
	shaderLog(fragmentShader2);
	glAttachShader(bloomProgram, vertexShader2);
	glAttachShader(bloomProgram, fragmentShader2);
	glDeleteShader(vertexShader2);
	glDeleteShader(fragmentShader2);

	glLinkProgram(bloomProgram);
	bloomProgramSceneTexLoc = glGetUniformLocation(bloomProgram, "scene");
	bloomProgramBlurTexLoc = glGetUniformLocation(bloomProgram, "bloomBlur");

	// create FBO for HDR
	glGenFramebuffers(1, &hdrFBO);
	glBindFramebuffer(GL_FRAMEBUFFER, hdrFBO);
	glGenTextures(2, hdrColorBuffer);
	for (unsigned int i = 0; i < 2; i++)
	{
		glBindTexture(GL_TEXTURE_2D, hdrColorBuffer[i]);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, WINDOW_WIDTH, WINDOW_HEIGHT, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + i, GL_TEXTURE_2D, hdrColorBuffer[i], 0);
	}
	
	// create ping pong FBO for gaussian blur
	glGenFramebuffers(2, pingpongFBO);
	glGenTextures(2, pingpongBuffer);
	for (unsigned int i = 0; i < 2; i++)
	{   
		glBindFramebuffer(GL_FRAMEBUFFER, pingpongFBO[i]);
		glBindTexture(GL_TEXTURE_2D, pingpongBuffer[i]);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, WINDOW_WIDTH, WINDOW_HEIGHT, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, pingpongBuffer[i], 0);
	}
    

}

void renderGUI() {
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	
	ImGui_ImplOpenGL3_NewFrame();
	ImGui_ImplGLUT_NewFrame();
	ImGui::NewFrame();
	ImGui::SetNextWindowCollapsed(true, ImGuiCond_Once);
	ImGui::SetNextWindowPos(ImVec2(WINDOW_WIDTH - 300, 0), ImGuiCond_Once);
	ImGui::SetNextWindowSize(ImVec2(300, WINDOW_HEIGHT), ImGuiCond_Once);
	ImGui::Begin("Control");

	// Directional shadow mapping
	ImGui::Text("Directional shadow");
    ImGui::Checkbox("Enable Directional light shadow", &useDirShadow);
	ImGui::SliderFloat("X Pos (DSM)", &dirLightPosition.x, -10.0f, 10.0f);
	ImGui::SliderFloat("Y Pos (DSM)", &dirLightPosition.y, -10.0f, 10.0f);
	ImGui::SliderFloat("Z Pos (DSM)", &dirLightPosition.z, -10.0f, 10.0f);
	ImGui::Separator();

	// Deferred Shading
	ImGui::Text("Deferred Shading");
	ImGui::RadioButton("None", &deferredMode, 0);
	ImGui::RadioButton("World space vertex", &deferredMode, 2);
	ImGui::RadioButton("World space normal", &deferredMode, 3);
	ImGui::RadioButton("Ambient", &deferredMode, 4);
	ImGui::RadioButton("Diffuse", &deferredMode, 1);
	ImGui::RadioButton("Specular", &deferredMode, 5);
	ImGui::Separator();

	// Normal mapping
	ImGui::Text("Normal mapping");
	ImGui::Checkbox("Enable Normal mapping", &useNormalMap);
	ImGui::Separator();

	// SSAO
	ImGui::Text("SSAO");
	ImGui::Checkbox("Enable SSAO", &useSSAO);
	ImGui::Separator();

	// Point light shadow
	ImGui::Text("Point light shadow");
	ImGui::Checkbox("Enable Point light", &usePointLight);
	ImGui::Checkbox("Enable Bloom effect", &useBloomEffect);
	ImGui::Checkbox("Enable Point light shadow", &usePointLightShadow);
	ImGui::SliderFloat("X Pos (PL)", &pointLightPosition.x, -3.0f, 3.0f);
	ImGui::SliderFloat("Y Pos (PL)", &pointLightPosition.y, -3.0f, 3.0f);
	ImGui::SliderFloat("Z Pos (PL)", &pointLightPosition.z, -3.0f, 3.0f);
	ImGui::Separator();

	// Screen space reflection (SSR)
	ImGui::Text("SSR");
	ImGui::Checkbox("Enable SSR", &useSSR);
	ImGui::Separator();

	// Non-photorealistic rendering (NPR)
	ImGui::Text("NPR");
	ImGui::Checkbox("Enable NPR", &useNPR);
	ImGui::Separator();

	// Fast Approximate Anti-Aliasing (FXAA)
	ImGui::Text("FXAA");
	ImGui::Checkbox("Enable FXAA", &useFXAA);
	ImGui::Separator();
	
	// Area light
	ImGui::Text("Area light");
    ImGui::Checkbox("Enable Area light", &useAreaLight);
	ImGui::SliderFloat("X Pos (AL)", &areaLightPosition.x, -10.0f, 10.0f);
	ImGui::SliderFloat("Y Pos (AL)", &areaLightPosition.y, -10.0f, 10.0f);
	ImGui::SliderFloat("Z Pos (AL)", &areaLightPosition.z, -10.0f, 10.0f);
    ImGui::SliderFloat("R Rot (AL)", &areaLightRot, 0.0f, 360.0f);
	ImGui::Separator();

	// Volumetric light
	ImGui::Text("Volumetric light");
    ImGui::Checkbox("Enable Volumetic light", &useVolLight);

	// Redner UI
	ImGui::End();
	ImGui::Render();
	ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

void My_Display()
{
    ////////////////////////////////////
	// Generate shadow map
	////////////////////////////////////
    glm::mat4 scale_bias_matrix(
    0.5, 0.0, 0.0, 0.0,
    0.0, 0.5, 0.0, 0.0,
    0.0, 0.0, 0.5, 0.0,
    0.5, 0.5, 0.5, 1.0
    );
    const float shadow_range = 5.0f;
    const float shadow_near = 0.1;
    const float shadow_far = 10;
    mat4 light_proj_matrix = ortho<float>(-shadow_range, shadow_range, -shadow_range, shadow_range, shadow_near, shadow_far);
    mat4 light_view_matrix = lookAt(dirLightPosition, dirLightCenter, vec3(0.0f, 1.0f, 0.0f));
    mat4 light_vp_matrix = light_proj_matrix * light_view_matrix;
    mat4 shadow_sbpv_matrix = scale_bias_matrix * light_vp_matrix;
    glUseProgram(depthProg);
    glViewport(0, 0, SHADOW_MAP_SIZE, SHADOW_MAP_SIZE);
	glBindFramebuffer(GL_FRAMEBUFFER, shadowBuffer.fbo);
    //glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);  // important !!!
	glDepthFunc(GL_LEQUAL);

    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(4.0f, 4.0f);
    glUniformMatrix4fv(ulight_mvp, 1, GL_FALSE, value_ptr(light_vp_matrix * modelMatrix));
    for (const Shape& shape : shapes) {
        glBindVertexArray(shape.vao);
        if(shape.drawlines) glDrawElements(GL_LINES, shape.drawCount, GL_UNSIGNED_INT, 0);  // for line object
	    else glDrawElements(GL_TRIANGLES, shape.drawCount, GL_UNSIGNED_INT, 0);
    }
    glUniformMatrix4fv(ulight_mvp, 1, GL_FALSE, value_ptr(light_vp_matrix * trice_modelMatrix));
    for (const Shape& shape : trice_shapes) {
        glBindVertexArray(shape.vao);
	    glDrawElements(GL_TRIANGLES, shape.drawCount, GL_UNSIGNED_INT, 0);
    }
    glDisable(GL_POLYGON_OFFSET_FILL);

    ////////////////////////////////////
	// Generate point light shadow map
	////////////////////////////////////
    glEnable(GL_DEPTH_TEST);

	glBindFramebuffer(GL_FRAMEBUFFER, depthMapFBO);
    //glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glViewport(0, 0, SHADOW_MAP_SIZE, SHADOW_MAP_SIZE);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	//glEnable(GL_POLYGON_OFFSET_FILL);
	//glPolygonOffset(4.0f, 4.0f);
	glUseProgram(depthCubeMapProgram);
	// ... send uniforms to shader (including light's far_plane value)
	glUniformMatrix4fv(uDepthModel, 1, GL_FALSE, value_ptr(modelMatrix));
	float aspect = (float)SHADOW_MAP_SIZE / (float)SHADOW_MAP_SIZE;
	mat4 shadowProj = perspective(radians(90.0f), aspect, POINT_SHADOW_NEAR, POINT_SHADOW_FAR);
	mat4 shadowTransforms[6];
	shadowTransforms[0] = (shadowProj *
		lookAt(pointLightPosition, pointLightPosition + vec3(1.0, 0.0, 0.0), vec3(0.0, -1.0, 0.0)));
	shadowTransforms[1] = (shadowProj *
		lookAt(pointLightPosition, pointLightPosition + vec3(-1.0, 0.0, 0.0), vec3(0.0, -1.0, 0.0)));
	shadowTransforms[2] = (shadowProj *
		lookAt(pointLightPosition, pointLightPosition + vec3(0.0, 1.0, 0.0), vec3(0.0, 0.0, 1.0)));
	shadowTransforms[3] = (shadowProj *
		lookAt(pointLightPosition, pointLightPosition + vec3(0.0, -1.0, 0.0), vec3(0.0, 0.0, -1.0)));
	shadowTransforms[4] = (shadowProj *
		lookAt(pointLightPosition, pointLightPosition + vec3(0.0, 0.0, 1.0), vec3(0.0, -1.0, 0.0)));
	shadowTransforms[5] = (shadowProj *
		lookAt(pointLightPosition, pointLightPosition + vec3(0.0, 0.0, -1.0), vec3(0.0, -1.0, 0.0)));
	glUniformMatrix4fv(uDepthShadowMatrices[0], 1, GL_FALSE, value_ptr(shadowTransforms[0]));
	glUniformMatrix4fv(uDepthShadowMatrices[1], 1, GL_FALSE, value_ptr(shadowTransforms[1]));
	glUniformMatrix4fv(uDepthShadowMatrices[2], 1, GL_FALSE, value_ptr(shadowTransforms[2]));
	glUniformMatrix4fv(uDepthShadowMatrices[3], 1, GL_FALSE, value_ptr(shadowTransforms[3]));
	glUniformMatrix4fv(uDepthShadowMatrices[4], 1, GL_FALSE, value_ptr(shadowTransforms[4]));
	glUniformMatrix4fv(uDepthShadowMatrices[5], 1, GL_FALSE, value_ptr(shadowTransforms[5]));
	//viewMatrix = lookAt(cameraPosition, cameraTarget, cameraUpVector);
	//vec3 viewSpacePointLightPosition = (viewMatrix * vec4(pointLightPosition, 1.0)).xyz;
	glUniform3fv(uDepthPointLightPos, 1, &pointLightPosition[0]);
	glUniform1f(uDepthFarPlane, POINT_SHADOW_FAR);
	//
	// glActiveTexture(GL_TEXTURE0);
	// glBindTexture(GL_TEXTURE_CUBE_MAP, depthCubeMap);
	// ... bind other textures
	for (const Shape& shape : shapes) {
		glBindVertexArray(shape.vao);
		glDrawElements(GL_TRIANGLES, shape.drawCount, GL_UNSIGNED_INT, 0);
	}
    for (const Shape& shape : trice_shapes) {
        glBindVertexArray(shape.vao);
	    glDrawElements(GL_TRIANGLES, shape.drawCount, GL_UNSIGNED_INT, 0);
    }

	////////////////////////////////////
	// Generate G-Buffers
	////////////////////////////////////
    glViewport(0, 0, WINDOW_WIDTH, WINDOW_HEIGHT);
	glBindFramebuffer(GL_FRAMEBUFFER, gbuffer.fbo);
	const GLenum draw_buffers[] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2, 
    GL_COLOR_ATTACHMENT3, GL_COLOR_ATTACHMENT4, GL_COLOR_ATTACHMENT5,  GL_COLOR_ATTACHMENT6, GL_COLOR_ATTACHMENT7};
	glDrawBuffers(8, draw_buffers);

	// Clear G-buffer
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    static const float vol_bg[] = { 0.19, 0.19, 0.19, 1 };
    glClearBufferfv(GL_COLOR, 7, vol_bg);
	glEnable(GL_DEPTH_TEST);
	glDepthFunc(GL_LEQUAL);

	// Update view matrix
	viewMatrix = lookAt(cameraPosition, cameraTarget, cameraUpVector);

	glUseProgram(renderProgram);

	// Render room
	glUniformMatrix4fv(um4m, 1, GL_FALSE, value_ptr(modelMatrix));
	glUniformMatrix4fv(um4v, 1, GL_FALSE, value_ptr(viewMatrix));
	glUniformMatrix4fv(um4p, 1, GL_FALSE, value_ptr(projMatrix));
    glUniform3fv(uRenderLightPosition, 1, &dirLightPosition[0]);
    glUniform1i(uIsTrice, false);
    glUniform1i(uboolNMtex, false);


    // shadow mapping begin
    glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, shadowBuffer.depthMap);
    glUniform1i(shadow_tex, 1);
    mat4 shadow_mat = shadow_sbpv_matrix * modelMatrix;
    glUniformMatrix4fv(shadow_matrix, 1, GL_FALSE, value_ptr(shadow_mat));

	glActiveTexture(GL_TEXTURE5);
    glUniform1i(renderProgramDepthCubeMapLoc, 5);
	glBindTexture(GL_TEXTURE_CUBE_MAP, depthCubeMap);
    glUniform1f(uRenderFarPlane, POINT_SHADOW_FAR);
	glUniform3fv(uWorldSpacePointLightPos, 1, &pointLightPosition[0]);
	vec3 viewSpacePointLightPosition = (viewMatrix * vec4(pointLightPosition,1.0)).xyz;
	glUniform3fv(uViewSpacePointLightPos, 1, &viewSpacePointLightPosition[0]);
    // shadow mapping end

    glUniform1i(uboolAreaLight, useAreaLight);  // area
    glUniform1i(uIsAreaLightFrag, 0);
    glUniform3fv(volLightFBProgramTexColor, 1, &backGroundColor[0]); //vol light

	for (const Shape& shape : shapes) {
		glBindVertexArray(shape.vao);
        glUniform3fv(volLightFBProgramTexColor, 1, &blackColor[0]); //vol light

		int materialID = shape.materialID;
		if (materials[materialID].diffuse_tex != 0) {
			glUniform1i(us2dtex, 0);
			glActiveTexture(GL_TEXTURE0);
			glBindTexture(GL_TEXTURE_2D, materials[materialID].diffuse_tex);
			glUniform1i(ubooltex, 1);
		}
		else {
			glUniform1i(ubooltex, 0);
		}

		glUniform3fv(umaterial[0], 1, value_ptr(materials[materialID].ka));
		glUniform3fv(umaterial[1], 1, value_ptr(materials[materialID].kd));
		glUniform3fv(umaterial[2], 1, value_ptr(materials[materialID].ks));
		glUniform3fv(umaterial[3], 1, value_ptr(materials[materialID].ke));
		glUniform1f(umaterial[4], materials[materialID].n);
		glUniform1f(umaterial[5], materials[materialID].ior);
		glUniform1f(umaterial[6], materials[materialID].alpha);
        
        // area light begin
        if (useAreaLight) {
			//cout << "!";
			glUniform3fv(al_point[0], 1, value_ptr(areaLightVertices[0].position));
			glUniform3fv(al_point[1], 1, value_ptr(areaLightVertices[1].position));
			glUniform3fv(al_point[2], 1, value_ptr(areaLightVertices[4].position));
			glUniform3fv(al_point[3], 1, value_ptr(areaLightVertices[5].position));
			glUniform3fv(al_col, 1, value_ptr(areaLightColor));
			glUniform1f(al_int, 2.0);
			glUniform3fv(al_vp, 1, value_ptr(cameraPosition));

			mat4 mod(1.0f);
			areaLightModelMatrix = rotate(translate(mod, areaLightPosition),radians(areaLightRot),vec3(0.0,1.0,0.0));
			glUniformMatrix4fv(al_mod, 1, GL_FALSE, value_ptr(areaLightModelMatrix));

			glUniform1i(al_LTC1, 3);
			glActiveTexture(GL_TEXTURE3);
			glBindTexture(GL_TEXTURE_2D, mLTC.mat1);

			glUniform1i(al_LTC2, 4);
			glActiveTexture(GL_TEXTURE4);
			glBindTexture(GL_TEXTURE_2D, mLTC.mat2);
		}
        // area light end

		if (shape.drawlines) glDrawElements(GL_LINES, shape.drawCount, GL_UNSIGNED_INT, 0);  // for line object
		else glDrawElements(GL_TRIANGLES, shape.drawCount, GL_UNSIGNED_INT, 0);
	}

    if (useAreaLight) {
		//cout << "?";
		glBindVertexArray(areaLightVAO);
		mat4 mod(1.0f);
		areaLightModelMatrix = rotate(translate(mod, areaLightPosition), radians(areaLightRot), vec3(0.0, 1.0, 0.0));

		glUniformMatrix4fv(um4m, 1, GL_FALSE, value_ptr(areaLightModelMatrix));
		glUniformMatrix4fv(um4v, 1, GL_FALSE, value_ptr(viewMatrix));
		glUniformMatrix4fv(um4p, 1, GL_FALSE, value_ptr(projMatrix));
		//glUniform3fv(alcolor, 1, &areaLightColor[0]);
        glUniform3fv(umaterial[0], 1, &areaLightColor[0]);
	    glUniform3fv(umaterial[1], 1, &areaLightColor[0]);
        glUniform1i(uIsAreaLightFrag, 1);

		glDrawArrays(GL_TRIANGLES, 0, 6);
        glUniform1i(uIsAreaLightFrag, 0);

	}

    //glUseProgram(renderProgram);
	// Render sphere
	mat4 sphereModelMatrix = translate(modelMatrix, pointLightPosition) * scale(mat4(1.0f), vec3(0.22/2));
	glUniformMatrix4fv(um4m, 1, GL_FALSE, value_ptr(sphereModelMatrix));
	glUniformMatrix4fv(um4v, 1, GL_FALSE, value_ptr(viewMatrix));
	glUniformMatrix4fv(um4p, 1, GL_FALSE, value_ptr(projMatrix));
	glUniform1i(ubooltex, 0);
    //glUniform3fv(volLightFBProgramTexColor, 1, &whiteColor[0]);
	vec3 white = vec3(255, 255, 255);
	glUniform3fv(umaterial[0], 1, &white[0]);
	glUniform3fv(umaterial[1], 1, &white[0]);
	glBindVertexArray(pointLightSphere.vao);
	glDrawElements(GL_TRIANGLES, pointLightSphere.drawCount, GL_UNSIGNED_INT, 0);

    // shadow mapping begin
    glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, shadowBuffer.depthMap);
    glUniform1i(shadow_tex, 1);
    shadow_mat = shadow_sbpv_matrix * trice_modelMatrix;
    glUniformMatrix4fv(shadow_matrix, 1, GL_FALSE, value_ptr(shadow_mat));

    glActiveTexture(GL_TEXTURE5);
    glUniform1i(renderProgramDepthCubeMapLoc, 5);
	glBindTexture(GL_TEXTURE_CUBE_MAP, depthCubeMap);
    glUniform1f(uRenderFarPlane, POINT_SHADOW_FAR);
	glUniform3fv(uWorldSpacePointLightPos, 1, &pointLightPosition[0]);
	viewSpacePointLightPosition = (viewMatrix * vec4(pointLightPosition,1.0)).xyz;
	glUniform3fv(uViewSpacePointLightPos, 1, &viewSpacePointLightPosition[0]);
    // shadow mapping end

    // Render trice
	glUniformMatrix4fv(um4m, 1, GL_FALSE, value_ptr(trice_modelMatrix));
    glUniformMatrix4fv(um4v, 1, GL_FALSE, value_ptr(viewMatrix));
	glUniformMatrix4fv(um4p, 1, GL_FALSE, value_ptr(projMatrix));
    glUniform3fv(volLightFBProgramTexColor, 1, &blackColor[0]);
    glUniform1i(uIsTrice, true);
    glUniform1i(uboolNMtex, useNormalMap);

	for (const Shape& shape : trice_shapes) {
		glBindVertexArray(shape.vao);

		int materialID = shape.materialID;
	
		if (trice_materials[materialID].NM_tex != 0) {
			glActiveTexture(GL_TEXTURE3);
			glBindTexture(GL_TEXTURE_2D, trice_materials[materialID].NM_tex);
			glUniform1i(us2dNMtex, 3);
		}
		else {
			glUniform1i(us2dNMtex, 0);
		}
		
		glUniform3fv(umaterial[0], 1, value_ptr(trice_materials[materialID].ka));
		glUniform3fv(umaterial[1], 1, value_ptr(trice_materials[materialID].kd));
		glUniform3fv(umaterial[2], 1, value_ptr(trice_materials[materialID].ks));
		glUniform3fv(umaterial[3], 1, value_ptr(trice_materials[materialID].ke));
		glUniform1f(umaterial[4], trice_materials[materialID].n);
		glUniform1f(umaterial[5], trice_materials[materialID].ior);
		glUniform1f(umaterial[6], trice_materials[materialID].alpha);

		glDrawElements(GL_TRIANGLES, shape.drawCount, GL_UNSIGNED_INT, 0);
    }

	////////////////////////////////////
	// Defered shading (& Blinn-Phong shading)
	////////////////////////////////////
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glDrawBuffer(GL_BACK);
	glUseProgram(lightProgram);
	glUniform1i(uDeferedMode, deferredMode);
	glUniform3fv(uCameraPos, 1, &cameraPosition[0]);
    glUniform3fv(uDirLightPosition, 1, &dirLightPosition[0]);
    glUniform3fv(uDirLightCenter, 1, &dirLightCenter[0]);
	glUniform3fv(uPointLightPos, 1, &pointLightPosition[0]);  // moved !!!
    glUniform1i(uUsePointLight, usePointLight);
    glUniform1i(uUseDirShadow, useDirShadow);
	glUniform1i(uUsePointLightShadow, usePointLightShadow);
	glUniform3fv(uPointLightCameraPos, 1, &cameraPosition[0]);

    // vol light begin
    GLdouble model[16] = { 0.0 };
	GLdouble proj[16] = { 0.0 };
    mat4 volLightModelMatrix = translate(modelMatrix, vec3(dirLightPosition.x * 5, dirLightPosition.y * 2.5, dirLightPosition.z * 5));
	for (int i = 0; i < 16; ++i) {
		viewMatrix = lookAt(cameraPosition, cameraTarget, cameraUpVector);
		const float* mSource = (const float*)value_ptr(viewMatrix*volLightModelMatrix);
		const float* pSource = (const float*)value_ptr(projMatrix);
		model[i] = mSource[i];
		proj[i] = pSource[i];
	}
	//int view[4] = { 0,0,WINDOW_WIDTH,WINDOW_HEIGHT };
	int view[4] = { 0,0,1,1 };
	double winx, winy, winz;
	gluProject(0,0,0, model, proj, view, &winx, &winy, &winz);
	vec2 volLightOnScreen = vec2(winx, winy);
	//cout << volLightOnScreen[0] << "  " << volLightOnScreen[1] << "  " << winz << '\n';
	glUniform2fv(volLightPosOnScreen, 1, &volLightOnScreen[0]);
    glUniform1i(uboolVolLight, useVolLight);
    // vol light end

	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, gbuffer.position_map);
	glUniform1i(deferred.position_map, 0);
	glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, gbuffer.normal_map);
	glUniform1i(deferred.normal_map, 1);
	glActiveTexture(GL_TEXTURE2);
	glBindTexture(GL_TEXTURE_2D, gbuffer.diffuse_map);
	glUniform1i(deferred.diffuse_map, 2);
	glActiveTexture(GL_TEXTURE3);
	glBindTexture(GL_TEXTURE_2D, gbuffer.ambient_map);
	glUniform1i(deferred.ambient_map, 3);
	glActiveTexture(GL_TEXTURE4);
	glBindTexture(GL_TEXTURE_2D, gbuffer.specular_map);
	glUniform1i(deferred.specular_map, 4);
    glActiveTexture(GL_TEXTURE5);
	glBindTexture(GL_TEXTURE_2D, gbuffer.paramter_map);
	glUniform1i(deferred.paramter_map, 5);
    glActiveTexture(GL_TEXTURE6);
	glBindTexture(GL_TEXTURE_2D, gbuffer.area_light_map);
	glUniform1i(deferred.area_light_map, 6);
    glActiveTexture(GL_TEXTURE7);
	glBindTexture(GL_TEXTURE_2D, gbuffer.black_scene_map);
	glUniform1i(deferred.black_scene_map, 7);

	glDisable(GL_DEPTH_TEST);
    glBindVertexArray(gbuffer.vao);
	glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
	glBindVertexArray(0);

	// If using deferred shading, end here.
	if (deferredMode != 0) {
		renderGUI();
		glutSwapBuffers();
		return;
	}

	// Accumulate the output results of render programs.
	glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
	glBindFramebuffer(GL_DRAW_FRAMEBUFFER, accumulationFBO);
	glBlitFramebuffer(0, 0, WINDOW_WIDTH, WINDOW_HEIGHT, 0, 0, WINDOW_WIDTH, WINDOW_HEIGHT, GL_COLOR_BUFFER_BIT, GL_LINEAR);
	
	////////////////////////////////////
	// Point light
	////////////////////////////////////
	glBindFramebuffer(GL_FRAMEBUFFER, hdrFBO);
	const GLenum pointLightAttachments[] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
	glDrawBuffers(2, pointLightAttachments);

	glUseProgram(pointLightProgram);

	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, gbuffer.position_map);
	glUniform1i(uPointLightPositionMap, 0);

	glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, gbuffer.normal_map);
	glUniform1i(uPointLightNormalMap, 1);

	glActiveTexture(GL_TEXTURE2);
	glBindTexture(GL_TEXTURE_2D, gbuffer.ambient_map);
	glUniform1i(uPointLightAmbientMap, 2);

	glActiveTexture(GL_TEXTURE3);
	glBindTexture(GL_TEXTURE_2D, gbuffer.diffuse_map);
	glUniform1i(uPointLightDiffuseMap, 3);

	glActiveTexture(GL_TEXTURE4);
	glBindTexture(GL_TEXTURE_2D, gbuffer.specular_map);
	glUniform1i(uPointLightSpecularMap, 4);

    glActiveTexture(GL_TEXTURE5);
	glBindTexture(GL_TEXTURE_2D, gbuffer.paramter_map);
	glUniform1i(uPointLightShadowFactorMap, 5);

    glActiveTexture(GL_TEXTURE6);
	glBindTexture(GL_TEXTURE_2D, gbuffer.area_light_map);
	glUniform1i(uPointLightAreaLightMap, 6);

    glActiveTexture(GL_TEXTURE7);
	glBindTexture(GL_TEXTURE_2D, gbuffer.black_scene_map);
	glUniform1i(uPointLightBlackSceneMap, 7);
	
	glDisable(GL_DEPTH_TEST);
	glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

	// if (usePointLight) {
	// 	glBindFramebuffer(GL_READ_FRAMEBUFFER, hdrColorBuffer[0]);
	// 	glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
	// 	glBlitFramebuffer(0, 0, WINDOW_WIDTH, WINDOW_HEIGHT, 0, 0, WINDOW_WIDTH, WINDOW_HEIGHT, GL_COLOR_BUFFER_BIT, GL_LINEAR);
	// }

	// // Accumulate the output results of render programs.
	glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
	glBindFramebuffer(GL_DRAW_FRAMEBUFFER, accumulationFBO);
	glBlitFramebuffer(0, 0, WINDOW_WIDTH, WINDOW_HEIGHT, 0, 0, WINDOW_WIDTH, WINDOW_HEIGHT, GL_COLOR_BUFFER_BIT, GL_LINEAR);

	////////////////////////////////////
	// Bloom effect
	////////////////////////////////////
	if (useBloomEffect) {
		// Gaussian blur
		glUseProgram(gaussianBlurProgram);
		bool horizontal = true, first_iteration = true;
		int amount = 3;
		for (unsigned int i = 0; i < amount; i++)
		{
			glBindFramebuffer(GL_FRAMEBUFFER, pingpongFBO[horizontal]);
			glDrawBuffer(GL_COLOR_ATTACHMENT0);
			glUniform1i(blurProgramHorizontalLoc, horizontal);

			glActiveTexture(GL_TEXTURE0);
			glBindTexture(GL_TEXTURE_2D, first_iteration ? hdrColorBuffer[1] : pingpongBuffer[!horizontal]);
			glUniform1i(blurProgramImageLoc, 0);

			glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

			horizontal = !horizontal;
			if (first_iteration) first_iteration = false;
		}

		// Blend
		glBindFramebuffer(GL_FRAMEBUFFER, 0);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

		glUseProgram(bloomProgram);

		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, accumulationFBO);
		glUniform1i(bloomProgramSceneTexLoc, 0);

		glActiveTexture(GL_TEXTURE1);
		glBindTexture(GL_TEXTURE_2D, pingpongBuffer[1]);
		glUniform1i(bloomProgramBlurTexLoc, 1);

		glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

		// Accumulate the output results of render programs.
		glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
		glBindFramebuffer(GL_DRAW_FRAMEBUFFER, accumulationFBO);
		glBlitFramebuffer(0, 0, WINDOW_WIDTH, WINDOW_HEIGHT, 0, 0, WINDOW_WIDTH, WINDOW_HEIGHT, GL_COLOR_BUFFER_BIT, GL_LINEAR);
	}

	// Render ImGui
	renderGUI();
	glutSwapBuffers();
}

void My_Reshape(int width, int height)
{
	glViewport(0, 0, width, height);
	WINDOW_WIDTH = width;
	WINDOW_HEIGHT = height;

	// Update projection matrix
	float viewportAspect = (float)width / (float)height;
	projMatrix = perspective(radians(60.0f), viewportAspect, 0.1f, 1000.0f);

	// ImGUI reshape
	ImGui_ImplGLUT_ReshapeFunc(width, height);

	// Accumulation map reshape
	glBindTexture(GL_TEXTURE_2D, accumulationMap);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);

	// G-buffers reshape
	glBindTexture(GL_TEXTURE_2D, gbuffer.position_map);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, width, height, 0, GL_RGBA, GL_FLOAT, NULL);
	glBindTexture(GL_TEXTURE_2D, gbuffer.normal_map);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, width, height, 0, GL_RGBA, GL_FLOAT, NULL);
	glBindTexture(GL_TEXTURE_2D, gbuffer.diffuse_map);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, width, height, 0, GL_RGBA, GL_FLOAT, NULL);
	glBindTexture(GL_TEXTURE_2D, gbuffer.ambient_map);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, width, height, 0, GL_RGBA, GL_FLOAT, NULL);
	glBindTexture(GL_TEXTURE_2D, gbuffer.specular_map);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	glBindTexture(GL_TEXTURE_2D, gbuffer.paramter_map);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_FLOAT, NULL);
    glBindTexture(GL_TEXTURE_2D, gbuffer.area_light_map);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_FLOAT, NULL);
    glBindTexture(GL_TEXTURE_2D, gbuffer.black_scene_map);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_FLOAT, NULL);
	glBindTexture(GL_TEXTURE_2D, gbuffer.depth_map);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT32, width, height, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);

	// Point light & Bloom effect reshape
	glBindTexture(GL_TEXTURE_2D, hdrColorBuffer[0]);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, width, height, 0, GL_RGBA, GL_FLOAT, NULL);
	glBindTexture(GL_TEXTURE_2D, hdrColorBuffer[1]);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, width, height, 0, GL_RGBA, GL_FLOAT, NULL);
	glBindTexture(GL_TEXTURE_2D, pingpongBuffer[0]);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, width, height, 0, GL_RGBA, GL_FLOAT, NULL);
	glBindTexture(GL_TEXTURE_2D, pingpongBuffer[1]);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, width, height, 0, GL_RGBA, GL_FLOAT, NULL);
}

void My_Timer(int val)
{
	glutPostRedisplay();
	glutTimerFunc(timer_speed, My_Timer, val);
}

void My_Mouse(int button, int state, int x, int y)
{
	if (button == GLUT_LEFT_BUTTON && state == GLUT_DOWN)
	{
		mouse_down = true;
		mouse_pressed = true;
	}
	else if (button == GLUT_LEFT_BUTTON && state == GLUT_UP)
	{
		mouse_pressed = false;
	}
	ImGui_ImplGLUT_MouseFunc(button, state, x, y);
}

void My_MouseWheel(int wheel, int direction, int x, int y) {
	ImGui_ImplGLUT_MouseWheelFunc(wheel, direction, x, y);
}
void My_Motion(int x, int y)
{
	if (mouse_pressed) {
		// ImGui
		ImGuiIO& io = ImGui::GetIO();
		if (io.WantCaptureMouse) {
			ImGui_ImplGLUT_MotionFunc(x, y);
		}
		// Camera rotation
		else {
			if (mouse_down) {
				cameraLastX = x;
				cameraLastY = y;
				mouse_down = false;
			}

			float xoffset = x - cameraLastX;
			float yoffset = y - cameraLastY;
			cameraLastX = x;
			cameraLastY = y;

			float xRad = xoffset * cameraSensitivity;
			float yRad = yoffset * cameraSensitivity;

			// Set cameraTarget
			mat4 vmt = transpose(viewMatrix);
			vec3 rightAxis(vmt[0].x, vmt[0].y, vmt[0].z);
			vec3 upAxis(vmt[1].x, vmt[1].y, vmt[1].z);
			vec3 frontAxis(vmt[2].x, vmt[2].y, vmt[2].z);

			quat qX = angleAxis(xRad, upAxis);
			quat qY = angleAxis(yRad, rightAxis);
			quat q = qX * qY;
			mat4 rotMat = toMat4(q);

			vec3 p = cameraTarget - cameraPosition;
			vec4 resP = rotMat * vec4(p.x, p.y, p.z, 1.0);

			cameraTarget = vec3(resP.x + cameraPosition.x, resP.y + cameraPosition.y, resP.z + cameraPosition.z);
		}
	}
}

void My_Keyboard(unsigned char key, int x, int y)
{
	printf("Key %c is pressed at (%d, %d)\n", key, x, y);
	
	switch (key)
	{
	case 'w':
	case 'W':
		moveForwardVector = glm::normalize(cameraTarget - cameraPosition);
		cameraPosition += moveForwardVector * movementSpeed;
		cameraTarget += moveForwardVector * movementSpeed;
		break;
	case 's':
	case 'S':
		moveForwardVector = glm::normalize(cameraTarget - cameraPosition);
		cameraPosition -= moveForwardVector * movementSpeed;
		cameraTarget -= moveForwardVector * movementSpeed;
		break;
	case 'a':
	case 'A':
		moveForwardVector = glm::normalize(cameraTarget - cameraPosition);
		moveLeftVector = glm::cross(cameraUpVector, moveForwardVector);
		cameraPosition += moveLeftVector * movementSpeed;
		cameraTarget += moveLeftVector * movementSpeed;
		break;
	case 'd':
	case 'D':
		moveForwardVector = glm::normalize(cameraTarget - cameraPosition);
		moveRightVector = glm::cross(moveForwardVector, cameraUpVector);
		cameraPosition += moveRightVector * movementSpeed;
		cameraTarget += moveRightVector * movementSpeed;
		break;
	}
}

void My_SpecialKeys(int key, int x, int y)
{
	switch(key)
	{
	case GLUT_KEY_F1:
		printf("F1 is pressed at (%d, %d)\n", x, y);
		break;
	case GLUT_KEY_PAGE_UP:
		printf("Page up is pressed at (%d, %d)\n", x, y);
		break;
	case GLUT_KEY_LEFT:
		printf("Left arrow is pressed at (%d, %d)\n", x, y);
		break;
	default:
		printf("Other special key is pressed at (%d, %d)\n", x, y);
		break;
	}
}

void My_Menu(int id)
{
	switch(id)
	{
	case MENU_TIMER_START:
		if(!timer_enabled)
		{
			timer_enabled = true;
			glutTimerFunc(timer_speed, My_Timer, 0);
		}
		break;
	case MENU_TIMER_STOP:
		timer_enabled = false;
		break;
	case MENU_EXIT:
		exit(0);
		break;
	default:
		break;
	}
}

int main(int argc, char *argv[])
{
#ifdef __APPLE__
    // Change working directory to source code path
    chdir(__FILEPATH__("/../Assets/"));
#endif
	// Initialize GLUT and GLEW, then create a window.
	////////////////////
	glutInit(&argc, argv);
#ifdef _MSC_VER
	glutInitDisplayMode(GLUT_RGBA | GLUT_DOUBLE | GLUT_DEPTH);
#else
    glutInitDisplayMode(GLUT_3_2_CORE_PROFILE | GLUT_RGBA | GLUT_DOUBLE | GLUT_DEPTH);
#endif
	glutInitWindowPosition(100, 100);
	glutInitWindowSize(WINDOW_WIDTH, WINDOW_HEIGHT);
	glutCreateWindow("Final_indoor");
	// You cannot use OpenGL functions before this line; The OpenGL context must be created first by glutCreateWindow()!
#ifdef _MSC_VER
	glewInit();
#endif
	dumpInfo();
	My_Init();

	// Initiate ImGui
	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGui_ImplGLUT_Init();
	ImGuiIO& io = ImGui::GetIO();
	io.IniFilename = nullptr;
	ImGui_ImplOpenGL3_Init("#version 410");
	ImGui::StyleColorsDark();

	// Create a menu and bind it to mouse right button.
	int menu_main = glutCreateMenu(My_Menu);
	int menu_timer = glutCreateMenu(My_Menu);

	glutSetMenu(menu_main);
	glutAddSubMenu("Timer", menu_timer);
	glutAddMenuEntry("Exit", MENU_EXIT);

	glutSetMenu(menu_timer);
	glutAddMenuEntry("Start", MENU_TIMER_START);
	glutAddMenuEntry("Stop", MENU_TIMER_STOP);

	glutSetMenu(menu_main);
	glutAttachMenu(GLUT_RIGHT_BUTTON);

	// Register GLUT callback functions.
	glutDisplayFunc(My_Display);
	glutReshapeFunc(My_Reshape);
	glutMouseFunc(My_Mouse);
	glutMouseWheelFunc(My_MouseWheel);
    glutMotionFunc(My_Motion);
	glutKeyboardFunc(My_Keyboard);
	glutSpecialFunc(My_SpecialKeys);
	glutTimerFunc(timer_speed, My_Timer, 0); 

	// Enter main event loop.
	glutMainLoop();

	// Release ImGui
	ImGui_ImplOpenGL3_Shutdown();
	ImGui_ImplGLUT_Shutdown();
	ImGui::DestroyContext();

	return 0;
}
