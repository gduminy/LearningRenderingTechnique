#include <glad.h>
#include <glfw3.h>

#include <glm.hpp>
#include <gtc/matrix_transform.hpp>
#include <gtc/type_ptr.hpp>

#include <imgui.h>
#include "../Includes/imgui/imgui_impl_opengl3.h"
#include "../Includes/imgui/imgui_impl_glfw.h"

#include <iostream>
#include <filesystem>
#include "Shader.h"
#include "stb_image.h"
#include "Camera.h"
#include "Model.h"
#include <random>
#include "Meshlets.h"
#include "Vulkan.h"

// Shader ourShader("E:\\LearningRenderingTechnique\\shaders\\3.3.shader.vs", "E:\\LearningRenderingTechnique\\shaders\\3.3.shader.fs"); // you can name your shader files however you like
// unsigned char* data = stbi_load("E:\\LearningRenderingTechnique\\Images\\container.jpg", &width, &height, &nrChannels, 0);
// unsigned char* data2 = stbi_load("E:\\LearningRenderingTechnique\\Images\\awesomeface.png", &width, &height, &nrChannels, 0);


//TODO : 

// 🟢 Approachable
// 
// 1. Parallax Occlusion Mapping(POM) — Height - map - driven per - pixel surface depth.Big visual payoff, entirely in the fragment shader.Fits naturally into your existing PBR G - buffer pass.
// 2. FXAA / SMAA — Non - temporal AA.SMAA in particular is a great learning exercise(edge detection + blending weights).Good replacement for your disabled TAA.
// 3. Depth of Field(Bokeh DoF) — Physically - motivated circle - of - confusion blur in post.No reprojection needed.
// 
// 🟡 Intermediate
// 
// 4. PCSS(Percentage Closer Soft Shadows) — Realistic penumbra size proportional to blocker distance.Natural upgrade to your current PCF in CSM.
// 5. Volumetric Fog / God Rays — Raymarching through a shadow map in the lighting pass to accumulate light scattering.Dramatic in Sponza with the directional light.
// 6. Deferred Decals — Render decals by reprojecting into G - buffer space.Classic technique for deferred renderers.
// 7. Screen - Space Subsurface Scattering(SSSSS) — Blur the diffuse lighting in screen space, weighted by skin profile.Great for learning separable convolution and material IDs.
// 
// 🔴 Advanced
// 
// 8. Voxel Cone Tracing(VXGI) — Voxelize the scene, then cone - trace for diffuse GI and specular.Much more robust than SSGI since it's not limited to on-screen data.
// 9. Stochastic Transparency / OIT — Weighted blended or per - pixel linked - list transparency.Your current setup has no transparency handling.
// 10. Clustered / Tiled Deferred Shading — Partition the frustum into 3D clusters and bin lights per cluster.Necessary if you want to scale to many point lights.

static constexpr uint64_t FRAME_COUNT = 2;

#define USE_MESHLETS 0;

struct ligthMatrix
{
	glm::mat4 proj;
	glm::mat4 view;
};

void framebuffer_size_callback(GLFWwindow* window, int width, int height);
void mouse_callback(GLFWwindow* window, double xpos, double ypos);
void scroll_callback(GLFWwindow* window, double xoffset, double yoffset);
void processInput(GLFWwindow* window);
unsigned int loadTexture(const char* path);
unsigned int loadIBLHDRtexture(char const* path);
void renderSponzaScene(Shader& modelLoadShader, Model ourModel, const glm::mat4 projection, const glm::mat4 view);
void renderSponzaScenePointShadow(Shader& modelLoadShader, Model ourModel, const glm::mat4 projection);
void renderBackPack(Shader& modelLoadShader, Model ourModel, const glm::mat4 projection, const glm::mat4 view);
void renderBackPackPointShadow(Shader& modelLoadShader, Model ourModel, const glm::mat4 projection);
void renderQuad();
void renderScene(const Shader& shader);
void renderCube();
std::vector<glm::vec4> getFrustumCornersWorldSpace(const glm::mat4& proj, const glm::mat4& view);
const ligthMatrix getLightViewProjMatrix(const float nearPlane, const float farPlane);
std::vector<ligthMatrix> getLightSpaceMatrices();

// settings
const unsigned int SCR_WIDTH = 1600;
const unsigned int SCR_HEIGHT = 900;

// camera
Camera camera(glm::vec3(45.0f, 15.0f, -4.0f), glm::vec3(0.0f, 1.0f, 0.0f), -180.0f);
float lastX = SCR_WIDTH / 2.0f;
float lastY = SCR_HEIGHT / 2.0f;
bool firstMouse = true;
bool uiMode = false; // Tab toggles between camera and ImGui interaction

// timing
float deltaTime = 0.0f;	// time between current frame and last frame
float lastFrame = 0.0f;
float cameraNearPlane = 0.1f;
float cameraFarPlane = 500.0f;

//Rendering
uint64_t frameIndex = 0;
uint64_t jitterIndex = 0;
glm::mat4 prevViewProjMatrix;
bool firstFrame = true;

// lighting info
// -------------
glm::vec3 lightPosShadowMap(-2.0f, 80.0f, -1.0f);

float exposure = 0.8f;
bool hdr = true;
bool bloom = true;
bool irradianceEnable = true;
bool enableTAA = false;
bool dofEnable = false;
float iblIntensity = 0.3f;
float ssaoRadius = 2.5f;
float ssaoBias = 0.025f;
bool enableSsao = true;
bool enableFog = true;
bool enableFogCSM = true;
bool enableSsgi = true;
bool enableSsr  = true;
float ssgiIntensity = 0.5f;
bool PBR = true;
bool drawMeshletBackPack = true;
unsigned int planeVAO;

std::vector<float> shadowCascadeLevels{ cameraFarPlane / 10.0f, cameraFarPlane / 3.0f };

float lerpImpl(float a, float b, float f)
{
	return a + f * (b - a);
}

static float Halton( int index, int base)
{
	float f = 1.0f;
	float r = 0.0f;

	while ( index > 0 )
	{
		f /= base;
		r += f * (index % base);
		index /= base;
	}

	return r;
}

static bool useVulkan = false;

int main()
{

	if ( useVulkan )
	{
		VulkanMain();
		return 0;
	}


	// glfw: initialize and configure
	// ------------------------------
	glfwInit();
	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

#ifdef __APPLE__
	glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

	// glfw window creation
	// --------------------
	GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "LearnOpenGL", NULL, NULL);
	if (window == NULL)
	{
		std::cout << "Failed to create GLFW window" << std::endl;
		glfwTerminate();
		return -1;
	}
	glfwMakeContextCurrent(window);
	glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
	glfwSetCursorPosCallback(window, mouse_callback);
	glfwSetScrollCallback(window, scroll_callback);

	// tell GLFW to capture our mouse
	glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

	// glad: load all OpenGL function pointers
	// ---------------------------------------
	if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
	{
		std::cout << "Failed to initialize GLAD" << std::endl;
		return -1;
	}

	// print all extensions to find what's available
	GLint numExtensions;
	glGetIntegerv(GL_NUM_EXTENSIONS, &numExtensions);
	for (GLint i = 0; i < numExtensions; i++) {
		std::string ext = (const char*)glGetStringi(GL_EXTENSIONS, i);
		if (ext.find("mesh") != std::string::npos || ext.find("MESH") != std::string::npos)
			std::cout << "Found: " << ext << std::endl;
	}

	if (!GL_NV_mesh_shader) {
		std::cout << "GL_NV_mesh_shader not supported!" << std::endl;
	}

	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGuiIO& io = ImGui::GetIO();
	io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;     // Enable Keyboard Controls
	io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;      // Enable Gamepad Controls
	io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;         // IF using Docking Branch

	
	ImGui_ImplGlfw_InitForOpenGL(window, true);          // Second param install_callback=true will install GLFW callbacks and chain to existing ones.
	ImGui_ImplOpenGL3_Init();

	//stbi_set_flip_vertically_on_load(true);

	// configure global opengl state
	// -----------------------------
	glEnable(GL_DEPTH_TEST);
	glDepthFunc(GL_LEQUAL); // set depth function to less than AND equal for skybox depth trick.
	glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);

	// build and compile our shader program
	// ------------------------------------
	Shader lightingShader("E:\\LearningRenderingTechnique\\shaders\\3.3.shader.vs", "E:\\LearningRenderingTechnique\\shaders\\3.3.shader.fs");
	Shader lightCubeShader("E:\\LearningRenderingTechnique\\shaders\\lightShader.vs", "E:\\LearningRenderingTechnique\\shaders\\lightShader.fs");
	Shader modelLoadShader("E:\\LearningRenderingTechnique\\shaders\\loadModel.vs", "E:\\LearningRenderingTechnique\\shaders\\loadModel.fs");
	Shader shadowMapShader("E:\\LearningRenderingTechnique\\shaders\\shadowMap.vs", "E:\\LearningRenderingTechnique\\shaders\\shadowMap.fs");
	Shader pointShadowMapShader("E:\\LearningRenderingTechnique\\shaders\\pointShadowMap.vs", "E:\\LearningRenderingTechnique\\shaders\\pointShadowMap.fs", "E:\\LearningRenderingTechnique\\shaders\\pointShadowMap.gs");
	Shader debugDepthShader("E:\\LearningRenderingTechnique\\shaders\\debugDepthQuad.vs", "E:\\LearningRenderingTechnique\\shaders\\debugDepthQuad.fs");
	Shader hdrShader("E:\\LearningRenderingTechnique\\shaders\\hdr.vs", "E:\\LearningRenderingTechnique\\shaders\\hdr.fs");
	Shader GaussianBLurShader("E:\\LearningRenderingTechnique\\shaders\\GaussianBlur.vs", "E:\\LearningRenderingTechnique\\shaders\\GaussianBlur.fs");
	Shader gBufferShader("E:\\LearningRenderingTechnique\\shaders\\gbuffer.vs", "E:\\LearningRenderingTechnique\\shaders\\gbuffer.fs");
	Shader shadowLightPassShader("E:\\LearningRenderingTechnique\\shaders\\shadowLightPass.vs", "E:\\LearningRenderingTechnique\\shaders\\shadowLightPass.fs");
	Shader shadowLightPassShaderPBR("E:\\LearningRenderingTechnique\\shaders\\shadowLightPass.vs", "E:\\LearningRenderingTechnique\\shaders\\shadowLightPassPBR.fs");
	Shader ssaoPassShader("E:\\LearningRenderingTechnique\\shaders\\ssao.vs", "E:\\LearningRenderingTechnique\\shaders\\ssao.fs");
	Shader ssaoBlurShader("E:\\LearningRenderingTechnique\\shaders\\ssao.vs", "E:\\LearningRenderingTechnique\\shaders\\ssaoBlur.fs");
	Shader equirectangularToCubemapShader("E:\\LearningRenderingTechnique\\shaders\\equirectangular_to_cubemap.vs", "E:\\LearningRenderingTechnique\\shaders\\equirectangular_to_cubemap.fs");
	Shader skybox("E:\\LearningRenderingTechnique\\shaders\\skybox.vs", "E:\\LearningRenderingTechnique\\shaders\\skybox.fs");
	Shader irradiance("E:\\LearningRenderingTechnique\\shaders\\equirectangular_to_cubemap.vs", "E:\\LearningRenderingTechnique\\shaders\\irradiance.fs");
	Shader prefilter("E:\\LearningRenderingTechnique\\shaders\\equirectangular_to_cubemap.vs", "E:\\LearningRenderingTechnique\\shaders\\prefilter.fs");
	Shader brdf("E:\\LearningRenderingTechnique\\shaders\\brdf.vs", "E:\\LearningRenderingTechnique\\shaders\\brdf.fs");
	Shader ssr("E:\\LearningRenderingTechnique\\shaders\\ssr.vs", "E:\\LearningRenderingTechnique\\shaders\\ssr.fs");
	Shader ssgi("E:\\LearningRenderingTechnique\\shaders\\ssgi.vs", "E:\\LearningRenderingTechnique\\shaders\\ssgi.fs");
	Shader ssgiBlur("E:\\LearningRenderingTechnique\\shaders\\ssgi.vs", "E:\\LearningRenderingTechnique\\shaders\\ssgiBlur.fs");
	Shader blit("E:\\LearningRenderingTechnique\\shaders\\ssao.vs", "E:\\LearningRenderingTechnique\\shaders\\blit.fs");
	Shader taa("E:\\LearningRenderingTechnique\\shaders\\taa.vs", "E:\\LearningRenderingTechnique\\shaders\\taa.fs");
	Shader dofCoC("E:\\LearningRenderingTechnique\\shaders\\ssao.vs", "E:\\LearningRenderingTechnique\\shaders\\dof_coc.fs");
	Shader dofBohek("E:\\LearningRenderingTechnique\\shaders\\ssao.vs", "E:\\LearningRenderingTechnique\\shaders\\dof_bohek.fs");
	Shader VolumetricFog("E:\\LearningRenderingTechnique\\shaders\\VolumetricFog.vs", "E:\\LearningRenderingTechnique\\shaders\\VolumetricFog.fs");
#if USE_MESHLETS
	Shader meshletsShader("E:\\LearningRenderingTechnique\\shaders\\meshlets.mesh", "E:\\LearningRenderingTechnique\\shaders\\meshlets.fs", true);

	stbi_set_flip_vertically_on_load(true);
	Model backPackModel("E:\\LearningRenderingTechnique\\Models\\backpack\\backpack.obj", true);

	std::vector<Vertex> allVertices;
	std::vector<uint32_t> allIndices;

	for (auto& mesh : backPackModel.meshes)
	{
		uint32_t vertexOffset = allVertices.size(); // offset for this mesh's indices

		// append vertices
		allVertices.insert(allVertices.end(), mesh.vertices.begin(), mesh.vertices.end());

		// append indices with offset applied
		for (uint32_t idx : mesh.indices)
		{
			allIndices.push_back(idx + vertexOffset);
		}
	}

	auto meshlets = buildMeshlet(allVertices, allIndices);
	std::vector<MeshletGPU> Descriptors;
	std::vector<uint32_t> outVertices;
	std::vector<uint32_t> outTriangles;
	buildMeshletGPU(meshlets, Descriptors, outVertices, outTriangles);
	MeshletDescription backPack = {};
	backPack.setup(allVertices, Descriptors, outVertices, outTriangles);
	stbi_set_flip_vertically_on_load(false);
#endif
	Model sponzaPBR("E:\\LearningRenderingTechnique\\Models\\Sponza\\glTF\\sponza.glTF", true);


	float planeVertices[] = {
		// positions            // normals         // texcoords    // tangent          // bitangent
		 25.0f, -0.5f,  25.0f,  0.0f, 1.0f, 0.0f,  25.0f,  0.0f,  1.0f, 0.0f, 0.0f,  0.0f, 0.0f, 1.0f,
		-25.0f, -0.5f,  25.0f,  0.0f, 1.0f, 0.0f,   0.0f,  0.0f,  1.0f, 0.0f, 0.0f,  0.0f, 0.0f, 1.0f,
		-25.0f, -0.5f, -25.0f,  0.0f, 1.0f, 0.0f,   0.0f, 25.0f,  1.0f, 0.0f, 0.0f,  0.0f, 0.0f, 1.0f,

		 25.0f, -0.5f,  25.0f,  0.0f, 1.0f, 0.0f,  25.0f,  0.0f,  1.0f, 0.0f, 0.0f,  0.0f, 0.0f, 1.0f,
		-25.0f, -0.5f, -25.0f,  0.0f, 1.0f, 0.0f,   0.0f, 25.0f,  1.0f, 0.0f, 0.0f,  0.0f, 0.0f, 1.0f,
		 25.0f, -0.5f, -25.0f,  0.0f, 1.0f, 0.0f,  25.0f, 25.0f,  1.0f, 0.0f, 0.0f,  0.0f, 0.0f, 1.0f
	};
	// plane VAO
	unsigned int planeVBO;
	glGenVertexArrays(1, &planeVAO);
	glGenBuffers(1, &planeVBO);
	glBindVertexArray(planeVAO);
	glBindBuffer(GL_ARRAY_BUFFER, planeVBO);
	glBufferData(GL_ARRAY_BUFFER, sizeof(planeVertices), planeVertices, GL_STATIC_DRAW);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 14 * sizeof(float), (void*)0);
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 14 * sizeof(float), (void*)(3 * sizeof(float)));
	glEnableVertexAttribArray(2);
	glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 14 * sizeof(float), (void*)(6 * sizeof(float)));
	glEnableVertexAttribArray(3);
	glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, 14 * sizeof(float), (void*)(8 * sizeof(float)));
	glEnableVertexAttribArray(4);
	glVertexAttribPointer(4, 3, GL_FLOAT, GL_FALSE, 14 * sizeof(float), (void*)(11 * sizeof(float)));
	glBindVertexArray(0);

	// 1x1 default textures for the reflective plane
	unsigned int planeDiffuseTex, planeNormalTex, planeMetallicTex;

	unsigned char whitePx[]      = { 200, 200, 200, 255 };
	unsigned char flatNormalPx[] = { 128, 128, 255, 255 }; // (0,0,1) in tangent space
	unsigned char metallicPx[]   = {   0,   0, 255, 255 }; // B=metallic=1.0, G=roughness=0

	glGenTextures(1, &planeDiffuseTex);
	glBindTexture(GL_TEXTURE_2D, planeDiffuseTex);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, whitePx);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

	glGenTextures(1, &planeNormalTex);
	glBindTexture(GL_TEXTURE_2D, planeNormalTex);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, flatNormalPx);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

	glGenTextures(1, &planeMetallicTex);
	glBindTexture(GL_TEXTURE_2D, planeMetallicTex);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, metallicPx);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

	// set up vertex data (and buffer(s)) and configure vertex attributes
	// ------------------------------------------------------------------
	float vertices[] = {
		// positions          // normals           // texture coords
		-0.5f, -0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  0.0f, 0.0f,
		 0.5f, -0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  1.0f, 0.0f,
		 0.5f,  0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  1.0f, 1.0f,
		 0.5f,  0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  1.0f, 1.0f,
		-0.5f,  0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  0.0f, 1.0f,
		-0.5f, -0.5f, -0.5f,  0.0f,  0.0f, -1.0f,  0.0f, 0.0f,

		-0.5f, -0.5f,  0.5f,  0.0f,  0.0f, 1.0f,   0.0f, 0.0f,
		 0.5f, -0.5f,  0.5f,  0.0f,  0.0f, 1.0f,   1.0f, 0.0f,
		 0.5f,  0.5f,  0.5f,  0.0f,  0.0f, 1.0f,   1.0f, 1.0f,
		 0.5f,  0.5f,  0.5f,  0.0f,  0.0f, 1.0f,   1.0f, 1.0f,
		-0.5f,  0.5f,  0.5f,  0.0f,  0.0f, 1.0f,   0.0f, 1.0f,
		-0.5f, -0.5f,  0.5f,  0.0f,  0.0f, 1.0f,   0.0f, 0.0f,

		-0.5f,  0.5f,  0.5f, -1.0f,  0.0f,  0.0f,  1.0f, 0.0f,
		-0.5f,  0.5f, -0.5f, -1.0f,  0.0f,  0.0f,  1.0f, 1.0f,
		-0.5f, -0.5f, -0.5f, -1.0f,  0.0f,  0.0f,  0.0f, 1.0f,
		-0.5f, -0.5f, -0.5f, -1.0f,  0.0f,  0.0f,  0.0f, 1.0f,
		-0.5f, -0.5f,  0.5f, -1.0f,  0.0f,  0.0f,  0.0f, 0.0f,
		-0.5f,  0.5f,  0.5f, -1.0f,  0.0f,  0.0f,  1.0f, 0.0f,

		 0.5f,  0.5f,  0.5f,  1.0f,  0.0f,  0.0f,  1.0f, 0.0f,
		 0.5f,  0.5f, -0.5f,  1.0f,  0.0f,  0.0f,  1.0f, 1.0f,
		 0.5f, -0.5f, -0.5f,  1.0f,  0.0f,  0.0f,  0.0f, 1.0f,
		 0.5f, -0.5f, -0.5f,  1.0f,  0.0f,  0.0f,  0.0f, 1.0f,
		 0.5f, -0.5f,  0.5f,  1.0f,  0.0f,  0.0f,  0.0f, 0.0f,
		 0.5f,  0.5f,  0.5f,  1.0f,  0.0f,  0.0f,  1.0f, 0.0f,

		-0.5f, -0.5f, -0.5f,  0.0f, -1.0f,  0.0f,  0.0f, 1.0f,
		 0.5f, -0.5f, -0.5f,  0.0f, -1.0f,  0.0f,  1.0f, 1.0f,
		 0.5f, -0.5f,  0.5f,  0.0f, -1.0f,  0.0f,  1.0f, 0.0f,
		 0.5f, -0.5f,  0.5f,  0.0f, -1.0f,  0.0f,  1.0f, 0.0f,
		-0.5f, -0.5f,  0.5f,  0.0f, -1.0f,  0.0f,  0.0f, 0.0f,
		-0.5f, -0.5f, -0.5f,  0.0f, -1.0f,  0.0f,  0.0f, 1.0f,

		-0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  0.0f,  0.0f, 1.0f,
		 0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  0.0f,  1.0f, 1.0f,
		 0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,  1.0f, 0.0f,
		 0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,  1.0f, 0.0f,
		-0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,  0.0f, 0.0f,
		-0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  0.0f,  0.0f, 1.0f
	};
	//unsigned int diffuseMap = loadTexture("E:\\LearningRenderingTechnique\\Images\\container2.png");
	// world space positions of our cubes
	glm::vec3 cubePositions[] = {
		glm::vec3(0.0f,  0.0f,  0.0f),
		glm::vec3(2.0f,  5.0f, -15.0f),
		glm::vec3(-1.5f, -2.2f, -2.5f),
		glm::vec3(-3.8f, -2.0f, -12.3f),
		glm::vec3(2.4f, -0.4f, -3.5f),
		glm::vec3(-1.7f,  3.0f, -7.5f),
		glm::vec3(1.3f, -2.0f, -2.5f),
		glm::vec3(1.5f,  2.0f, -2.5f),
		glm::vec3(1.5f,  0.2f, -1.5f),
		glm::vec3(-1.3f,  1.0f, -1.5f)
	};

	glm::vec3 pointLightPositions[] = {
	glm::vec3(0.7f,  0.2f,  2.0f),
	glm::vec3(2.3f, -3.3f, -4.0f),
	glm::vec3(-4.0f,  2.0f, -12.0f),
	glm::vec3(0.0f,  0.0f, -3.0f)
	};

	// first, configure the cube's VAO (and VBO)
	unsigned int VBO, cubeVAO;
	glGenVertexArrays(1, &cubeVAO);
	glGenBuffers(1, &VBO);

	glBindBuffer(GL_ARRAY_BUFFER, VBO);
	glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

	glBindVertexArray(cubeVAO);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float)));
	glEnableVertexAttribArray(2);

	// second, configure the light's VAO (VBO stays the same; the vertices are the same for the light object which is also a 3D cube)
	unsigned int lightCubeVAO;
	glGenVertexArrays(1, &lightCubeVAO);
	glBindVertexArray(lightCubeVAO);

	glBindBuffer(GL_ARRAY_BUFFER, VBO);
	// note that we update the lamp's position attribute's stride to reflect the updated buffer data
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
	glEnableVertexAttribArray(0);

	// Directional Shadowmap
	unsigned int depthMapFBO;
	glGenFramebuffers(1, &depthMapFBO);

	const unsigned int SHADOW_WIDTH = 4096, SHADOW_HEIGHT = 4096;

	unsigned int depthMap;
	glGenTextures(1, &depthMap);
	glBindTexture(GL_TEXTURE_2D, depthMap);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT,
		SHADOW_WIDTH, SHADOW_HEIGHT, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
	float borderColor[] = { 1.0f, 1.0f, 1.0f, 1.0f };
	glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);

	glBindFramebuffer(GL_FRAMEBUFFER, depthMapFBO);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthMap, 0);
	glDrawBuffer(GL_NONE);
	glReadBuffer(GL_NONE);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);

	//cascade shadowmap
	unsigned int cascadeDepthMapFBO;
	glGenFramebuffers(1, &cascadeDepthMapFBO);

	unsigned int cascadeDepthMap;
	glGenTextures(1, &cascadeDepthMap);
	glBindTexture(GL_TEXTURE_2D_ARRAY, cascadeDepthMap);
	glTexImage3D(
		GL_TEXTURE_2D_ARRAY, 0, GL_DEPTH_COMPONENT32F, SHADOW_WIDTH, SHADOW_HEIGHT, int(shadowCascadeLevels.size()) + 1,
		0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);

	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);

	constexpr float bordercolor[] = { 1.0f, 1.0f, 1.0f, 1.0f };
	glTexParameterfv(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_BORDER_COLOR, bordercolor);

	glBindFramebuffer(GL_FRAMEBUFFER, cascadeDepthMapFBO);
	glFramebufferTexture(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, cascadeDepthMap, 0);
	glDrawBuffer(GL_NONE);
	glReadBuffer(GL_NONE);

	int status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
	if (status != GL_FRAMEBUFFER_COMPLETE)
	{
		std::cout << "ERROR::FRAMEBUFFER:: Framebuffer is not complete!";
		throw 0;
	}

	glBindFramebuffer(GL_FRAMEBUFFER, 0);

	// configure UBO
// --------------------
	unsigned int matricesUBO;
	glGenBuffers(1, &matricesUBO);
	glBindBuffer(GL_UNIFORM_BUFFER, matricesUBO);
	glBufferData(GL_UNIFORM_BUFFER, sizeof(glm::mat4x4) * 16, nullptr, GL_STATIC_DRAW);
	glBindBufferBase(GL_UNIFORM_BUFFER, 0, matricesUBO);
	glBindBuffer(GL_UNIFORM_BUFFER, 0);


	//Point light shadow map
	unsigned int depthCubemap;
	glGenTextures(1, &depthCubemap);

	unsigned int depthCubeMapFBO;
	glGenFramebuffers(1, &depthCubeMapFBO);

	glBindTexture(GL_TEXTURE_CUBE_MAP, depthCubemap);
	for (unsigned int i = 0; i < 6; ++i)
	{
		glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, GL_DEPTH_COMPONENT, SHADOW_WIDTH, SHADOW_HEIGHT, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
	}
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);

	glBindFramebuffer(GL_FRAMEBUFFER, depthCubeMapFBO);
	glFramebufferTexture(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, depthCubemap, 0);
	glDrawBuffer(GL_NONE);
	glReadBuffer(GL_NONE);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);

	//Setup Gbuffer
	unsigned int gBuffer;
	glGenFramebuffers(1, &gBuffer);
	glBindFramebuffer(GL_FRAMEBUFFER, gBuffer);
	unsigned int gPosition, gNormal, gColorSpec, gMetallicRoughness, gGeomNormal;

	// - position color buffer
	glGenTextures(1, &gPosition);
	glBindTexture(GL_TEXTURE_2D, gPosition);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, SCR_WIDTH, SCR_HEIGHT, 0, GL_RGBA, GL_FLOAT, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, gPosition, 0);

	// - normal color buffer
	glGenTextures(1, &gNormal);
	glBindTexture(GL_TEXTURE_2D, gNormal);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, SCR_WIDTH, SCR_HEIGHT, 0, GL_RGBA, GL_FLOAT, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, gNormal, 0);

	// - color + specular color buffer
	glGenTextures(1, &gColorSpec);
	glBindTexture(GL_TEXTURE_2D, gColorSpec);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, SCR_WIDTH, SCR_HEIGHT, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT2, GL_TEXTURE_2D, gColorSpec, 0);

	// - metallic, roughness and AO
	glGenTextures(1, &gMetallicRoughness);
	glBindTexture(GL_TEXTURE_2D, gMetallicRoughness);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, SCR_WIDTH, SCR_HEIGHT, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT3, GL_TEXTURE_2D, gMetallicRoughness, 0);

	// - metallic, roughness and AO
	glGenTextures(1, &gGeomNormal);
	glBindTexture(GL_TEXTURE_2D, gGeomNormal);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, SCR_WIDTH, SCR_HEIGHT, 0, GL_RGBA, GL_FLOAT, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT4, GL_TEXTURE_2D, gGeomNormal, 0);

	// - depth buffer (renderbuffer)
	unsigned int gBufferDepth;
	glGenRenderbuffers(1, &gBufferDepth);
	glBindRenderbuffer(GL_RENDERBUFFER, gBufferDepth);
	glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT, SCR_WIDTH, SCR_HEIGHT);
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, gBufferDepth);

	// - tell OpenGL which color attachments we'll use (of this framebuffer) for rendering 
	unsigned int attachmentsGbuffer[5] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2, GL_COLOR_ATTACHMENT3, GL_COLOR_ATTACHMENT4 };
	glDrawBuffers(5, attachmentsGbuffer);

	// also create framebuffer to hold SSAO processing stage 
	// -----------------------------------------------------
	unsigned int ssaoFBO ,ssaoBlurFBO;
	glGenFramebuffers(1, &ssaoFBO);
	glGenFramebuffers(1, &ssaoBlurFBO);
	glBindFramebuffer(GL_FRAMEBUFFER, ssaoFBO);
	unsigned int ssaoColorBuffer, ssaoColorBufferBlur;
	// SSAO color buffer
	glGenTextures(1, &ssaoColorBuffer);
	glBindTexture(GL_TEXTURE_2D, ssaoColorBuffer);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, SCR_WIDTH, SCR_HEIGHT, 0, GL_RED, GL_FLOAT, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, ssaoColorBuffer, 0);
	if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
		std::cout << "SSAO Framebuffer not complete!" << std::endl;

	glBindFramebuffer(GL_FRAMEBUFFER, ssaoBlurFBO);
	glGenTextures(1, &ssaoColorBufferBlur);
	glBindTexture(GL_TEXTURE_2D, ssaoColorBufferBlur);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, SCR_WIDTH, SCR_HEIGHT, 0, GL_RED, GL_FLOAT, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, ssaoColorBufferBlur, 0);
	if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
		std::cout << "SSAO Blur Framebuffer not complete!" << std::endl;

	glBindFramebuffer(GL_FRAMEBUFFER, 0);

	unsigned int ssrFBO;
	glGenFramebuffers(1, &ssrFBO);
	glBindFramebuffer(GL_FRAMEBUFFER, ssrFBO);
	unsigned int ssrBuffer;
	// SSR color buffer
	glGenTextures(1, &ssrBuffer);
	glBindTexture(GL_TEXTURE_2D, ssrBuffer);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, SCR_WIDTH, SCR_HEIGHT, 0, GL_RGBA, GL_FLOAT, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, ssrBuffer, 0);
	if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
		std::cout << "SSR Framebuffer not complete!" << std::endl;

	glBindFramebuffer(GL_FRAMEBUFFER, 0);

	unsigned int fogFBO;
	glGenFramebuffers(1, &fogFBO);
	glBindFramebuffer(GL_FRAMEBUFFER, fogFBO);
	unsigned int fogBuffer;
	// Volumetrics Fog buffer
	glGenTextures(1, &fogBuffer);
	glBindTexture(GL_TEXTURE_2D, fogBuffer);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, SCR_WIDTH, SCR_HEIGHT, 0, GL_RGBA, GL_FLOAT, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, fogBuffer, 0);
	if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
		std::cout << "Volumetric Fog Framebuffer not complete!" << std::endl;

	glBindFramebuffer(GL_FRAMEBUFFER, 0);

	unsigned int ssgiFBO;
	glGenFramebuffers(1, &ssgiFBO);
	glBindFramebuffer(GL_FRAMEBUFFER, ssgiFBO);
	unsigned int ssgiBuffer;
	// SSGI color buffer
	glGenTextures(1, &ssgiBuffer);
	glBindTexture(GL_TEXTURE_2D, ssgiBuffer);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, SCR_WIDTH, SCR_HEIGHT, 0, GL_RGBA, GL_FLOAT, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, ssgiBuffer, 0);
	if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
		std::cout << "SSGI Framebuffer not complete!" << std::endl;

	glBindFramebuffer(GL_FRAMEBUFFER, 0);

	unsigned int ssgiBlurFBO;
	glGenFramebuffers(1, &ssgiBlurFBO);
	glBindFramebuffer(GL_FRAMEBUFFER, ssgiBlurFBO);
	unsigned int ssgiBlurBuffer;
	glGenTextures(1, &ssgiBlurBuffer);
	glBindTexture(GL_TEXTURE_2D, ssgiBlurBuffer);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, SCR_WIDTH, SCR_HEIGHT, 0, GL_RGBA, GL_FLOAT, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, ssgiBlurBuffer, 0);
	if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
		std::cout << "SSGI Blur Framebuffer not complete!" << std::endl;

	glBindFramebuffer(GL_FRAMEBUFFER, 0);

	unsigned int taaFBO;
	glGenFramebuffers(1, &taaFBO);
	glBindFramebuffer(GL_FRAMEBUFFER, taaFBO);
	unsigned int taaBuffer;
	// SSGI color buffer
	glGenTextures(1, &taaBuffer);
	glBindTexture(GL_TEXTURE_2D, taaBuffer);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, SCR_WIDTH, SCR_HEIGHT, 0, GL_RGBA, GL_FLOAT, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, taaBuffer, 0);
	if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
		std::cout << "taa Framebuffer not complete!" << std::endl;

	glBindFramebuffer(GL_FRAMEBUFFER, 0);

	unsigned int dofCoCFBO;
	glGenFramebuffers(1, &dofCoCFBO);
	glBindFramebuffer(GL_FRAMEBUFFER, dofCoCFBO);
	unsigned int dofCoCBuffer;
	// DOF CoC buffer
	glGenTextures(1, &dofCoCBuffer);
	glBindTexture(GL_TEXTURE_2D, dofCoCBuffer);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, SCR_WIDTH, SCR_HEIGHT, 0, GL_RGBA, GL_FLOAT, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, dofCoCBuffer, 0);
	if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
		std::cout << "dof CoC Framebuffer not complete!" << std::endl;

	glBindFramebuffer(GL_FRAMEBUFFER, 0);

	unsigned int dofFBO;
	glGenFramebuffers(1, &dofFBO);
	glBindFramebuffer(GL_FRAMEBUFFER, dofFBO);
	unsigned int dofBuffer;
	// DOF buffer
	glGenTextures(1, &dofBuffer);
	glBindTexture(GL_TEXTURE_2D, dofBuffer);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, SCR_WIDTH, SCR_HEIGHT, 0, GL_RGBA, GL_FLOAT, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, dofBuffer, 0);
	if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
		std::cout << "dof Framebuffer not complete!" << std::endl;

	glBindFramebuffer(GL_FRAMEBUFFER, 0);


	// Generate SSAO sample kernel
	std::uniform_real_distribution<float> randomFloats(0.0, 1.0); // random floats between [0.0, 1.0]
	std::default_random_engine generator;
	std::vector<glm::vec3> ssaoKernel;
	for (unsigned int i = 0; i < 64; ++i)
	{
		glm::vec3 sample(
			randomFloats(generator) * 2.0 - 1.0,
			randomFloats(generator) * 2.0 - 1.0,
			randomFloats(generator)
		);
		sample = glm::normalize(sample);
		sample *= randomFloats(generator);
	
		float scale = (float)i / 64.0;
		scale = lerpImpl(0.1f, 1.0f, scale * scale);
		sample *= scale;
		ssaoKernel.push_back(sample);
	}

	std::vector<glm::vec3> ssgiKernel;
	for (unsigned int i = 0; i < 64; ++i)
	{
		glm::vec3 sample(
			randomFloats(generator) * 2.0 - 1.0,
			randomFloats(generator) * 2.0 - 1.0,
			sqrt(randomFloats(generator))
		);
		sample = glm::normalize(sample);
		sample *= randomFloats(generator);

		ssgiKernel.push_back(sample);
	}

	// generate noise texture SSAO
	std::vector<glm::vec3> ssaoNoise;
	for (unsigned int i = 0; i < 16; i++)
	{
		glm::vec3 noise(
			randomFloats(generator) * 2.0 - 1.0,
			randomFloats(generator) * 2.0 - 1.0,
			0.0f);
		ssaoNoise.push_back(noise);
	}

	unsigned int noiseTexture;
	glGenTextures(1, &noiseTexture);
	glBindTexture(GL_TEXTURE_2D, noiseTexture);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, 4, 4, 0, GL_RGB, GL_FLOAT, &ssaoNoise[0]);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);



	// shader configuration
	// --------------------
	modelLoadShader.use();
	modelLoadShader.setInt("reverse_normals", 0);
	modelLoadShader.setInt("shadowMap", 4);
	modelLoadShader.setInt("depthMap", 5);

	shadowLightPassShader.use();
	shadowLightPassShader.setInt("gPosition", 0);
	shadowLightPassShader.setInt("gNormal", 1);
	shadowLightPassShader.setInt("gAlbedoSpec", 2);
	shadowLightPassShader.setInt("gMetallicRoughness", 3);
	shadowLightPassShader.setInt("shadowMap", 4);
	shadowLightPassShader.setInt("depthMap", 5);
	shadowLightPassShader.setInt("ssao", 6);

	shadowLightPassShaderPBR.use();
	shadowLightPassShaderPBR.setInt("gPosition", 0);
	shadowLightPassShaderPBR.setInt("gNormal", 1);
	shadowLightPassShaderPBR.setInt("gAlbedoSpec", 2);
	shadowLightPassShaderPBR.setInt("gMetallicRoughness", 3);
	shadowLightPassShaderPBR.setInt("shadowMap", 4);
	shadowLightPassShaderPBR.setInt("depthMap", 5);
	shadowLightPassShaderPBR.setInt("ssao", 6);
	shadowLightPassShaderPBR.setInt("irradianceMap", 7);
	shadowLightPassShaderPBR.setInt("gGeomNormal", 8);
	shadowLightPassShaderPBR.setInt("prefilterMap", 9);
	shadowLightPassShaderPBR.setInt("brdfLUT", 10);
	shadowLightPassShaderPBR.setInt("cascadeShadowMap", 11);
	if (irradianceEnable)
	{
		shadowLightPassShaderPBR.setInt("irradianceEnable", 1);
	}
	shadowLightPassShaderPBR.setInt("cascadeCount", (int)shadowCascadeLevels.size());

	ssaoPassShader.use();
	ssaoPassShader.setInt("gPosition", 0);
	ssaoPassShader.setInt("gNormal", 1);
	ssaoPassShader.setInt("texNoise", 2);

	ssr.use();
	ssr.setInt("gPosition", 0);
	ssr.setInt("gNormal", 1);
	ssr.setInt("gSceneColor", 2);
	ssr.setInt("gMetallicRoughness", 3);

	VolumetricFog.use();
	VolumetricFog.setInt("gPosition", 0);
	VolumetricFog.setInt("gSceneColor", 1);
	VolumetricFog.setInt("cascadeShadowMap", 2);
	VolumetricFog.setInt("cascadeCount", (int)shadowCascadeLevels.size());

	ssgi.use();
	ssgi.setInt("gPosition", 0);
	ssgi.setInt("gNormal", 1);
	ssgi.setInt("texNoise", 2);
	ssgi.setInt("gSceneColor", 3);

	ssaoBlurShader.use();
	ssaoBlurShader.setInt("ssaoInput", 0);

	ssgiBlur.use();
	ssgiBlur.setInt("ssgiInput", 0);
	ssgiBlur.setInt("gPosition", 1);

	taa.use();
	taa.setInt("gPosition", 0);
	taa.setInt("gNormal", 1);
	taa.setInt("gSceneColor", 2);
	taa.setInt("gTAARead", 3);

	dofCoC.use();
	dofCoC.setInt("gPosition", 0);

	dofBohek.use();
	dofBohek.setInt("dofCoC", 0);
	dofBohek.setInt("gSceneColor", 1);

	GaussianBLurShader.use();
	GaussianBLurShader.setInt("image", 0);

	hdrShader.use();
	hdrShader.setInt("hdrBuffer", 0);
	if (bloom)
	{
		hdrShader.setInt("bloomBuffer", 1);
	}

	skybox.use();
	skybox.setInt("environmentMap", 0);

	// load textures (we now use a utility function to keep the code more organized)
	// -----------------------------------------------------------------------------
	unsigned int diffuseMap = loadTexture("E:\\LearningRenderingTechnique\\Images\\container2.png");
	unsigned int specularMap = loadTexture("E:\\LearningRenderingTechnique\\Images\\container2_specular.png");
	unsigned int woodTexture = loadTexture("E:\\LearningRenderingTechnique\\Images\\wood.png");

	unsigned int hdrFBO;
	glGenFramebuffers(1, &hdrFBO);
	glBindFramebuffer(GL_FRAMEBUFFER, hdrFBO);
	unsigned int colorBuffer[2];
	glGenTextures(2, colorBuffer);
	for (int i = 0; i < 2; i++)
	{
		glBindTexture(GL_TEXTURE_2D, colorBuffer[i]);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, SCR_WIDTH, SCR_HEIGHT, 0, GL_RGBA, GL_FLOAT, NULL);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);  // we clamp to the edge as the blur filter would otherwise sample repeated texture values!
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + i, GL_TEXTURE_2D, colorBuffer[i], 0);
	}

	// create depth buffer (renderbuffer)
	unsigned int rboDepth;
	glGenRenderbuffers(1, &rboDepth);
	glBindRenderbuffer(GL_RENDERBUFFER, rboDepth);
	glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT, SCR_WIDTH, SCR_HEIGHT);
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rboDepth);

	// tell OpenGL which color attachments we'll use (of this framebuffer) for rendering 
	unsigned int attachments[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
	glDrawBuffers(2, attachments);
	// finally check if framebuffer is complete
	if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
	{
		std::cout << "Framebuffer not complete!" << std::endl;
	}
	glBindFramebuffer(GL_FRAMEBUFFER, 0);


	unsigned int pingpongBloomFBO[2];
	unsigned int pingpongBloomBuffer[2];
	if ( bloom )
	{
		glGenFramebuffers(2, pingpongBloomFBO);
		glGenTextures(2, pingpongBloomBuffer);
		for (unsigned int i = 0; i < 2; i++)
		{
			glBindFramebuffer(GL_FRAMEBUFFER, pingpongBloomFBO[i]);
			glBindTexture(GL_TEXTURE_2D, pingpongBloomBuffer[i]);
			glTexImage2D(
				GL_TEXTURE_2D, 0, GL_RGBA16F, SCR_WIDTH, SCR_HEIGHT, 0, GL_RGBA, GL_FLOAT, NULL
			);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
			glFramebufferTexture2D(
				GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, pingpongBloomBuffer[i], 0
			);
		}
	}

	unsigned int pingpongTAAFBO[2];
	unsigned int pingpongTAABuffer[2];
		glGenFramebuffers(2, pingpongTAAFBO);
		glGenTextures(2, pingpongTAABuffer);
		for (unsigned int i = 0; i < 2; i++)
		{
			glBindFramebuffer(GL_FRAMEBUFFER, pingpongTAAFBO[i]);
			glBindTexture(GL_TEXTURE_2D, pingpongTAABuffer[i]);
			glTexImage2D(
				GL_TEXTURE_2D, 0, GL_RGBA16F, SCR_WIDTH, SCR_HEIGHT, 0, GL_RGBA, GL_FLOAT, NULL
			);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
			glFramebufferTexture2D(
				GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, pingpongTAABuffer[i], 0
			);
		}

	// pbr: setup framebuffer
 // ----------------------
	unsigned int captureFBO;
	unsigned int captureRBO;
	glGenFramebuffers(1, &captureFBO);
	glGenRenderbuffers(1, &captureRBO);

	glBindFramebuffer(GL_FRAMEBUFFER, captureFBO);
	glBindRenderbuffer(GL_RENDERBUFFER, captureRBO);
	glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, 512, 512);
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, captureRBO);

	// pbr: setup cubemap to render to and attach to framebuffer
// ---------------------------------------------------------
	unsigned int hdrIBLtexture = loadIBLHDRtexture("E:\\LearningRenderingTechnique\\Images\\kloofendal_48d_partly_cloudy_puresky_4k.hdr");

	unsigned int envCubemap;
	glGenTextures(1, &envCubemap);
	glBindTexture(GL_TEXTURE_CUBE_MAP, envCubemap);
	for (unsigned int i = 0; i < 6; ++i)
	{
		glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, GL_RGB32F, 512, 512, 0, GL_RGB, GL_FLOAT, nullptr);
	}
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

	// pbr: set up projection and view matrices for capturing data onto the 6 cubemap face directions
	// ----------------------------------------------------------------------------------------------
	glm::mat4 captureProjection = glm::perspective(glm::radians(90.0f), 1.0f, 0.1f, 10.0f);
	glm::mat4 captureViews[] =
	{
		glm::lookAt(glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(1.0f,  0.0f,  0.0f), glm::vec3(0.0f, -1.0f,  0.0f)),
		glm::lookAt(glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(-1.0f,  0.0f,  0.0f), glm::vec3(0.0f, -1.0f,  0.0f)),
		glm::lookAt(glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(0.0f,  1.0f,  0.0f), glm::vec3(0.0f,  0.0f,  1.0f)),
		glm::lookAt(glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(0.0f, -1.0f,  0.0f), glm::vec3(0.0f,  0.0f, -1.0f)),
		glm::lookAt(glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(0.0f,  0.0f,  1.0f), glm::vec3(0.0f, -1.0f,  0.0f)),
		glm::lookAt(glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(0.0f,  0.0f, -1.0f), glm::vec3(0.0f, -1.0f,  0.0f))
	};

	// convert HDR equirectangular environment map to cubemap equivalent
	equirectangularToCubemapShader.use();
	equirectangularToCubemapShader.setInt("equirectangularMap", 0);
	equirectangularToCubemapShader.setMat4("projection", captureProjection);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, hdrIBLtexture);

	glViewport(0, 0, 512, 512); // don't forget to configure the viewport to the capture dimensions.
	glBindFramebuffer(GL_FRAMEBUFFER, captureFBO);
	for (unsigned int i = 0; i < 6; ++i)
	{
		equirectangularToCubemapShader.setMat4("view", captureViews[i]);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
			GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, envCubemap, 0);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

		renderCube(); // renders a 1x1 cube
	}
	glBindFramebuffer(GL_FRAMEBUFFER, 0);

	unsigned int irradianceMap;
	glGenTextures(1, &irradianceMap);
	glBindTexture(GL_TEXTURE_CUBE_MAP, irradianceMap);
	for (unsigned int i = 0; i < 6; ++i)
	{
		glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, GL_RGB32F, 32, 32, 0,
			GL_RGB, GL_FLOAT, nullptr);
	}
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

	glBindFramebuffer(GL_FRAMEBUFFER, captureFBO);
	glBindRenderbuffer(GL_RENDERBUFFER, captureRBO);
	glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, 32, 32);

	irradiance.use();
	irradiance.setInt("environmentMap", 0);
	irradiance.setMat4("projection", captureProjection);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_CUBE_MAP, envCubemap);

	glViewport(0, 0, 32, 32); // don't forget to configure the viewport to the capture dimensions.
	glBindFramebuffer(GL_FRAMEBUFFER, captureFBO);
	for (unsigned int i = 0; i < 6; ++i)
	{
		irradiance.setMat4("view", captureViews[i]);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
			GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, irradianceMap, 0);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

		renderCube();
	}
	glBindFramebuffer(GL_FRAMEBUFFER, 0);

	//Specular IBL
	unsigned int prefilterMap;
	glGenTextures(1, &prefilterMap);
	glBindTexture(GL_TEXTURE_CUBE_MAP, prefilterMap);
	for (unsigned int i = 0; i < 6; ++i)
	{
		glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, GL_RGB16F, 128, 128, 0, GL_RGB, GL_FLOAT, nullptr);
	}
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

	glGenerateMipmap(GL_TEXTURE_CUBE_MAP);

	prefilter.use();
	prefilter.setInt("environmentMap", 0);
	prefilter.setMat4("projection", captureProjection);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_CUBE_MAP, envCubemap);

	glBindFramebuffer(GL_FRAMEBUFFER, captureFBO);
	unsigned int maxMipLevels = 5;
	for (unsigned int mip = 0; mip < maxMipLevels; ++mip)
	{
		// reisze framebuffer according to mip-level size.
		unsigned int mipWidth = 128 * std::pow(0.5, mip);
		unsigned int mipHeight = 128 * std::pow(0.5, mip);
		glBindRenderbuffer(GL_RENDERBUFFER, captureRBO);
		glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, mipWidth, mipHeight);
		glViewport(0, 0, mipWidth, mipHeight);

		float roughness = (float)mip / (float)(maxMipLevels - 1);
		prefilter.setFloat("roughness", roughness);
		for (unsigned int i = 0; i < 6; ++i)
		{
			prefilter.setMat4("view", captureViews[i]);
			glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
				GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, prefilterMap, mip);

			glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
			renderCube();
		}
	}
	glBindFramebuffer(GL_FRAMEBUFFER, 0);

	unsigned int brdfLUTTexture;
	glGenTextures(1, &brdfLUTTexture);

	// pre-allocate enough memory for the LUT texture.
	glBindTexture(GL_TEXTURE_2D, brdfLUTTexture);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RG16F, 512, 512, 0, GL_RG, GL_FLOAT, 0);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

	glBindFramebuffer(GL_FRAMEBUFFER, captureFBO);
	glBindRenderbuffer(GL_RENDERBUFFER, captureRBO);
	glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, 512, 512);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, brdfLUTTexture, 0);

	glViewport(0, 0, 512, 512);
	brdf.use();
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	renderQuad();

	glBindFramebuffer(GL_FRAMEBUFFER, 0);


	// shader configuration
	// --------------------
	lightingShader.use();
	lightingShader.setInt("material.diffuse", 0);
	lightingShader.setInt("material.specular", 1);

	glm::vec3 lightPos(0.0f, 8.0f, 11.0f);

	// render loop
	// -----------
	while (!glfwWindowShouldClose(window))
	{

		ImGui_ImplOpenGL3_NewFrame();
		ImGui_ImplGlfw_NewFrame();
		ImGui::NewFrame();

		// per-frame time logic
		// --------------------
		float currentFrame = static_cast<float>(glfwGetTime());
		deltaTime = currentFrame - lastFrame;
		lastFrame = currentFrame;

		// input
		// -----
		processInput(window);

		// render
		// ------
		glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

		const bool deferRendering = true;
		if (deferRendering)
		{
			// 1. render depth of scene to texture (from light's perspective)
			// --------------------------------------------------------------
			glm::mat4 lightProjection, lightView;
			glm::mat4 lightSpaceMatrix;
			float near_plane = 1.0f;
			lightProjection = glm::ortho(-100.0f, 100.0f, -100.0f, 100.0f, near_plane, 200.5f);
			lightView = glm::lookAt(lightPosShadowMap, glm::vec3(0.0f), glm::vec3(0.0, 1.0, 0.0));
			lightSpaceMatrix = lightProjection * lightView;
			// render scene from light's point of view
			shadowMapShader.use();
			shadowMapShader.setMat4("lightSpaceMatrix", lightSpaceMatrix);

			glViewport(0, 0, SHADOW_WIDTH, SHADOW_HEIGHT);
			glBindFramebuffer(GL_FRAMEBUFFER, depthMapFBO);
			glClear(GL_DEPTH_BUFFER_BIT);
			glCullFace(GL_FRONT);
			renderSponzaScene(shadowMapShader, sponzaPBR, lightProjection, lightView);
			glCullFace(GL_BACK); // don't forget to reset original culling face
			glBindFramebuffer(GL_FRAMEBUFFER, 0);

			glViewport(0, 0, SCR_WIDTH, SCR_HEIGHT);
			glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

			// Cascade Shadow Map depth
			// -----------------------------------------------------------------
 			const auto lightMatrices = getLightSpaceMatrices();
			shadowMapShader.use();
			glViewport(0, 0, SHADOW_WIDTH, SHADOW_HEIGHT);
			glBindFramebuffer(GL_FRAMEBUFFER, cascadeDepthMapFBO);
			for ( int i = 0; i < lightMatrices.size(); i++ )
			{
				glm::mat4 lightViewProj = lightMatrices[i].proj * lightMatrices[i].view;
				shadowMapShader.setMat4("lightSpaceMatrix", lightViewProj);
				glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, cascadeDepthMap, 0, i);
				glClear(GL_DEPTH_BUFFER_BIT);
				glCullFace(GL_FRONT);
				renderSponzaScene(shadowMapShader, sponzaPBR, lightMatrices[i].proj, lightMatrices[i].view);
				glCullFace(GL_BACK); // don't forget to reset original culling face
			}
			glBindFramebuffer(GL_FRAMEBUFFER, 0);

			glViewport(0, 0, SCR_WIDTH, SCR_HEIGHT);
			glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
// 			glBindBuffer(GL_UNIFORM_BUFFER, matricesUBO);
// 			for (size_t i = 0; i < lightMatrices.size(); ++i)
// 			{
// 				glBufferSubData(GL_UNIFORM_BUFFER, i * sizeof(glm::mat4x4), sizeof(glm::mat4x4), &lightMatrices[i]);
// 			}
// 			glBindBuffer(GL_UNIFORM_BUFFER, 0);

			// 2. geometry pass: render scene's geometry/color data into gbuffer
			// -----------------------------------------------------------------

			glBindFramebuffer(GL_FRAMEBUFFER, gBuffer);
			glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
			//camera = Camera(glm::vec3(45.0f, 15.0f, -4.0f), glm::vec3(0.0f, 1.0f, 0.0f), -180.0f);
			glm::mat4 projection = glm::perspective(glm::radians(camera.Zoom), (float)SCR_WIDTH / (float)SCR_HEIGHT, cameraNearPlane, cameraFarPlane);
			glm::mat4 view = camera.GetViewMatrix();
			glm::mat4 projectionForFrame = projection;

			if (enableTAA)
			{
				glm::vec2 jitter(Halton((jitterIndex & 8) + 1, 2) - 0.5f, Halton((jitterIndex & 8) + 1, 3) - 0.5f);
				jitter.x *= 2.0f / SCR_WIDTH;
				jitter.y *= 2.0f / SCR_HEIGHT;
				projectionForFrame[2][0] += jitter.x;
				projectionForFrame[2][1] += jitter.y;
			}

			gBufferShader.use();
			renderSponzaScene(gBufferShader, sponzaPBR, projectionForFrame, view);

			// Draw reflective plane
			glm::mat4 planeModel = glm::mat4(1.0f);
			planeModel = glm::translate(planeModel, glm::vec3(0.0f, 5.0f, -2.0f)); // translate it down so it's at the center of the scene
			planeModel = glm::scale(planeModel, glm::vec3(0.2f, 0.2f, 0.2f));	// it's a bit too big for our scene, so scale it down
			gBufferShader.setMat4("model", planeModel);
			gBufferShader.setFloat("material.shininess", 32.0f);
			glActiveTexture(GL_TEXTURE0);
			glBindTexture(GL_TEXTURE_2D, planeDiffuseTex);
			gBufferShader.setInt("material.texture_diffuse1", 0);
			glActiveTexture(GL_TEXTURE1);
			glBindTexture(GL_TEXTURE_2D, planeNormalTex);
			gBufferShader.setInt("material.texture_normal1", 1);
			glActiveTexture(GL_TEXTURE2);
			glBindTexture(GL_TEXTURE_2D, planeMetallicTex);
			gBufferShader.setInt("material.texture_metallic1", 2);
			gBufferShader.setInt("material.texture_specular1", 0);
			gBufferShader.setInt("material.texture_height1", 0);
			gBufferShader.setInt("material.texture_emissive1", 0);
			glBindVertexArray(planeVAO);
			glDrawArrays(GL_TRIANGLES, 0, 6);
			glBindVertexArray(0);

			glBindFramebuffer(GL_FRAMEBUFFER, 0);

			// 3. generate SSAO texture
			glBindFramebuffer(GL_FRAMEBUFFER, ssaoFBO);
			glClear(GL_COLOR_BUFFER_BIT);
			ssaoPassShader.use();
			// Send kernel + rotation 
			for (unsigned int i = 0; i < 64; ++i)
			{
				ssaoPassShader.setVec3("samples[" + std::to_string(i) + "]", ssaoKernel[i]);
			}
			ssaoPassShader.setMat4("projection", projectionForFrame);
			ssaoPassShader.setMat4("view", view);
			ssaoPassShader.setFloat("radius", ssaoRadius);
			ssaoPassShader.setFloat("bias", ssaoBias);
			ssaoPassShader.setBool("enable", enableSsao);
			glActiveTexture(GL_TEXTURE0);
			glBindTexture(GL_TEXTURE_2D, gPosition);
			glActiveTexture(GL_TEXTURE1);
			glBindTexture(GL_TEXTURE_2D, gNormal);
			glActiveTexture(GL_TEXTURE2);
			glBindTexture(GL_TEXTURE_2D, noiseTexture);
			renderQuad();
			glBindFramebuffer(GL_FRAMEBUFFER, 0);

			//4.blur SSAO texture to remove noise
			glBindFramebuffer(GL_FRAMEBUFFER, ssaoBlurFBO);
			glClear(GL_COLOR_BUFFER_BIT);
			ssaoBlurShader.use();
			glActiveTexture(GL_TEXTURE0);
			glBindTexture(GL_TEXTURE_2D, ssaoColorBuffer);
			renderQuad();
			glBindFramebuffer(GL_FRAMEBUFFER, 0);

			// end SSAO



			// 5. lighting pass: calculate lighting by iterating over a screen filled quad pixel-by-pixel using the gbuffer's content.
			// -----------------------------------------------------------------------------------------------------------------------

			glBindFramebuffer(GL_FRAMEBUFFER, hdrFBO);
			glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
			glActiveTexture(GL_TEXTURE0);
			glBindTexture(GL_TEXTURE_2D, gPosition);
			glActiveTexture(GL_TEXTURE1);
			glBindTexture(GL_TEXTURE_2D, gNormal);
			glActiveTexture(GL_TEXTURE2);
			glBindTexture(GL_TEXTURE_2D, gColorSpec);
			glActiveTexture(GL_TEXTURE3);
			glBindTexture(GL_TEXTURE_2D, gMetallicRoughness);
			glActiveTexture(GL_TEXTURE4);
			glBindTexture(GL_TEXTURE_2D, depthMap);
			glActiveTexture(GL_TEXTURE5);
			glBindTexture(GL_TEXTURE_CUBE_MAP, depthCubemap);
			glActiveTexture(GL_TEXTURE6);
			glBindTexture(GL_TEXTURE_2D, ssaoColorBufferBlur);
			glActiveTexture(GL_TEXTURE7);
			glBindTexture(GL_TEXTURE_CUBE_MAP, irradianceMap);
			glActiveTexture(GL_TEXTURE8);
			glBindTexture(GL_TEXTURE_2D, gGeomNormal);
			glActiveTexture(GL_TEXTURE9);
			glBindTexture(GL_TEXTURE_CUBE_MAP, prefilterMap);
			glActiveTexture(GL_TEXTURE10);
			glBindTexture(GL_TEXTURE_2D, brdfLUTTexture);
			glActiveTexture(GL_TEXTURE11);
			glBindTexture(GL_TEXTURE_2D_ARRAY, cascadeDepthMap);
			float farplane = 100.0f;

			if ( PBR )
			{
				shadowLightPassShaderPBR.use();
				shadowLightPassShaderPBR.setMat4("lightSpaceMatrix", lightSpaceMatrix);
				shadowLightPassShaderPBR.setFloat("far_plane", farplane);
				shadowLightPassShaderPBR.setVec3("viewPos", camera.Position);

				//modelLoadShader.setVec3("dirLight.direction", -0.2f, -1.0f, -0.3f);
				shadowLightPassShaderPBR.setVec3("dirLight.position", lightPosShadowMap);
				shadowLightPassShaderPBR.setVec3("dirLight.ambient", 0.1f, 0.1f, 0.1f);
				shadowLightPassShaderPBR.setVec3("dirLight.diffuse", 3.0f, 3.0f, 3.0f);
				shadowLightPassShaderPBR.setVec3("dirLight.specular", 0.6f, 0.6f, 0.6f);
				// point light 1
				shadowLightPassShaderPBR.setVec3("pointLights[0].position", lightPos);
				shadowLightPassShaderPBR.setVec3("pointLights[0].ambient", 0.3f, 0.3f, 0.3f);
				shadowLightPassShaderPBR.setVec3("pointLights[0].diffuse", 0.3f, 0.3f, 0.3f);
				shadowLightPassShaderPBR.setVec3("pointLights[0].specular", 0.2f, 0.2f, 0.2f);
				shadowLightPassShaderPBR.setFloat("pointLights[0].constant", 1.0f);
				shadowLightPassShaderPBR.setFloat("pointLights[0].linear", 0.12f);
				shadowLightPassShaderPBR.setFloat("pointLights[0].quadratic", 0.08f);
				shadowLightPassShaderPBR.setBool("irradianceEnable", irradianceEnable);
				shadowLightPassShaderPBR.setFloat("iblIntensity", iblIntensity);

				for (int i = 0; i < lightMatrices.size(); i++)
				{
					glm::mat4 lightViewProj = lightMatrices[i].proj * lightMatrices[i].view;
					shadowLightPassShaderPBR.setMat4("lightSpaceMatrices[" + std::to_string(i) + "]", lightViewProj);
				}

				for (int i = 0; i < shadowCascadeLevels.size(); i++)
				{
					shadowLightPassShaderPBR.setFloat("cascadePlaneDistances[" + std::to_string(i) + "]", shadowCascadeLevels[i]);
				}

				shadowLightPassShaderPBR.setMat4("view", view);
			}
			else
			{
				shadowLightPassShader.use();
				shadowLightPassShader.setMat4("lightSpaceMatrix", lightSpaceMatrix);
				shadowLightPassShader.setFloat("far_plane", farplane);
				shadowLightPassShader.setVec3("viewPos", camera.Position);

				shadowLightPassShader.setFloat("material.shininess", 64.0f);

				//modelLoadShader.setVec3("dirLight.direction", -0.2f, -1.0f, -0.3f);
				shadowLightPassShader.setVec3("dirLight.position", lightPosShadowMap);
				shadowLightPassShader.setVec3("dirLight.ambient", 0.1f, 0.1f, 0.1f);
				shadowLightPassShader.setVec3("dirLight.diffuse", 2.8f, 2.8f, 2.8f);
				shadowLightPassShader.setVec3("dirLight.specular", 0.6f, 0.6f, 0.6f);
				// point light 1
				shadowLightPassShader.setVec3("pointLights[0].position", lightPos);
				shadowLightPassShader.setVec3("pointLights[0].ambient", 0.3f, 0.3f, 0.3f);
				shadowLightPassShader.setVec3("pointLights[0].diffuse", 0.3f, 0.3f, 0.3f);
				shadowLightPassShader.setVec3("pointLights[0].specular", 0.2f, 0.2f, 0.2f);
				shadowLightPassShader.setFloat("pointLights[0].constant", 1.0f);
				shadowLightPassShader.setFloat("pointLights[0].linear", 0.12f);
				shadowLightPassShader.setFloat("pointLights[0].quadratic", 0.08f);
			}

			renderQuad();

			//End lighting pass

			// SSGI pass
			glBindFramebuffer(GL_FRAMEBUFFER, ssgiFBO);
			glClear(GL_COLOR_BUFFER_BIT);
			ssgi.use();
			ssgi.setBool("enable", enableSsgi);
			ssgi.setFloat("ssgiIntensity", ssgiIntensity);
			ssgi.setMat4("projection", projectionForFrame);
			ssgi.setMat4("view", view);
			for (unsigned int i = 0; i < 64; ++i)
			{
				ssgi.setVec3("samples[" + std::to_string(i) + "]", ssgiKernel[i]);
			}
			glActiveTexture(GL_TEXTURE0);
			glBindTexture(GL_TEXTURE_2D, gPosition);
			glActiveTexture(GL_TEXTURE1);
			glBindTexture(GL_TEXTURE_2D, gNormal);
			glActiveTexture(GL_TEXTURE2);
			glBindTexture(GL_TEXTURE_2D, noiseTexture);
			glActiveTexture(GL_TEXTURE3);
			glBindTexture(GL_TEXTURE_2D, colorBuffer[0]);
			renderQuad();

			glBindFramebuffer(GL_FRAMEBUFFER, ssgiBlurFBO);
			glClear(GL_COLOR_BUFFER_BIT);
			ssgiBlur.use();
			ssgiBlur.setMat4("view", view);
			glActiveTexture(GL_TEXTURE0);
			glBindTexture(GL_TEXTURE_2D, ssgiBuffer);
			glActiveTexture(GL_TEXTURE1);
			glBindTexture(GL_TEXTURE_2D, gPosition);
			renderQuad();
			

			glBindFramebuffer(GL_FRAMEBUFFER, hdrFBO);
			glDrawBuffer(GL_COLOR_ATTACHMENT0);
			glEnable(GL_BLEND);
			glBlendFunc(GL_ONE, GL_ONE);          // additive � indirect adds on top of direct
			blit.use();
			glActiveTexture(GL_TEXTURE0);
			glBindTexture(GL_TEXTURE_2D, ssgiBlurBuffer);
			renderQuad();
			glDisable(GL_BLEND);

			// end SSGI pass

			// SSR pass
			glBindFramebuffer(GL_FRAMEBUFFER, ssrFBO);
			glClear(GL_COLOR_BUFFER_BIT);
			ssr.use();
			ssr.setBool("enable", enableSsr);
			ssr.setMat4("projection", projectionForFrame);
			ssr.setMat4("view", view);
			glActiveTexture(GL_TEXTURE0);
			glBindTexture(GL_TEXTURE_2D, gPosition);
			glActiveTexture(GL_TEXTURE1);
			glBindTexture(GL_TEXTURE_2D, gNormal);
			glActiveTexture(GL_TEXTURE2);
			glBindTexture(GL_TEXTURE_2D, colorBuffer[0]);
			glActiveTexture(GL_TEXTURE3);
			glBindTexture(GL_TEXTURE_2D, gMetallicRoughness);
			renderQuad();


			glBindFramebuffer(GL_FRAMEBUFFER, hdrFBO);
			glDrawBuffer(GL_COLOR_ATTACHMENT0);
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			blit.use();
			glActiveTexture(GL_TEXTURE0);
			glBindTexture(GL_TEXTURE_2D, ssrBuffer);
			renderQuad();
			glDisable(GL_BLEND);

			// end SSR Pass

			// Volumetric Fog Pass
			glBindFramebuffer(GL_FRAMEBUFFER, fogFBO);
			glClear(GL_COLOR_BUFFER_BIT);
			VolumetricFog.use();
			VolumetricFog.setVec3("viewPos", camera.Position);
			VolumetricFog.setBool("enable", enableFog);
			VolumetricFog.setBool("enableCSM", enableFogCSM);
			for (int i = 0; i < lightMatrices.size(); i++)
			{
				glm::mat4 lightViewProj = lightMatrices[i].proj * lightMatrices[i].view;
				VolumetricFog.setMat4("lightSpaceMatrices[" + std::to_string(i) + "]", lightViewProj);
			}

			for (int i = 0; i < shadowCascadeLevels.size(); i++)
			{
				VolumetricFog.setFloat("cascadePlaneDistances[" + std::to_string(i) + "]", shadowCascadeLevels[i]);
			}

			VolumetricFog.setMat4("view", view);
			glActiveTexture(GL_TEXTURE0);
			glBindTexture(GL_TEXTURE_2D, gPosition);
			glActiveTexture(GL_TEXTURE1);
			glBindTexture(GL_TEXTURE_2D, colorBuffer[0]);
			glActiveTexture(GL_TEXTURE2);
			glBindTexture(GL_TEXTURE_2D_ARRAY, cascadeDepthMap);
			renderQuad();


			glBindFramebuffer(GL_FRAMEBUFFER, hdrFBO);
			glDrawBuffer(GL_COLOR_ATTACHMENT0);
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			blit.use();
			glActiveTexture(GL_TEXTURE0);
			glBindTexture(GL_TEXTURE_2D, fogBuffer);
			renderQuad();
			glDisable(GL_BLEND);


			// End Volumetrics Fog Pass

			glBindFramebuffer(GL_FRAMEBUFFER, dofCoCFBO);
			glClear(GL_COLOR_BUFFER_BIT);
			dofCoC.use();
			dofCoC.setFloat("aperture", 0.5f);
			dofCoC.setFloat("focusDistance", 47.0f);
			dofCoC.setVec3("viewPos", camera.Position);
			glActiveTexture(GL_TEXTURE0);
			glBindTexture(GL_TEXTURE_2D, gPosition);
			renderQuad();

			static bool taaWasEnabled = enableTAA;
			if (enableTAA && !taaWasEnabled)
			{
				firstFrame = true;
			}
			taaWasEnabled = enableTAA;

			const unsigned int taaWriteIndex = static_cast<unsigned int>(frameIndex);
			const unsigned int taaReadIndex = static_cast<unsigned int>((frameIndex + 1) % FRAME_COUNT);
			const unsigned int resolvedColorTexture = enableTAA ? pingpongTAABuffer[taaWriteIndex] : colorBuffer[0];

			if (enableTAA)
			{
				glBindFramebuffer(GL_FRAMEBUFFER, pingpongTAAFBO[taaWriteIndex]);
				glClear(GL_COLOR_BUFFER_BIT);
				taa.use();
				taa.setMat4("prevViewProjJitter", prevViewProjMatrix);
				taa.setBool("firstFrame", firstFrame);
				glActiveTexture(GL_TEXTURE0);
				glBindTexture(GL_TEXTURE_2D, gPosition);
				glActiveTexture(GL_TEXTURE1);
				glBindTexture(GL_TEXTURE_2D, gNormal);
				glActiveTexture(GL_TEXTURE2);
				glBindTexture(GL_TEXTURE_2D, colorBuffer[0]);
				glActiveTexture(GL_TEXTURE3);
				glBindTexture(GL_TEXTURE_2D, pingpongTAABuffer[taaReadIndex]);
				renderQuad();
			}

			if ( dofEnable )
			{
				glBindFramebuffer(GL_FRAMEBUFFER, dofFBO);
				glClear(GL_COLOR_BUFFER_BIT);
				dofBohek.use();
				glActiveTexture(GL_TEXTURE0);
				glBindTexture(GL_TEXTURE_2D, dofCoCBuffer);
				glActiveTexture(GL_TEXTURE1);
				glBindTexture(GL_TEXTURE_2D, resolvedColorTexture);
				renderQuad();
			}

			// 4. bloom pass (if enabled)
			// -------------------------

			bool horizontal = true;
			if (bloom)
			{
				bool firstIteration = true;
				int amount = 10;
				GaussianBLurShader.use();
				for (int i = 0; i < amount; i++)
				{
					glBindFramebuffer(GL_FRAMEBUFFER, pingpongBloomFBO[horizontal]);
					GaussianBLurShader.setBool("horizontal", horizontal);
					glActiveTexture(GL_TEXTURE0);
					glBindTexture(GL_TEXTURE_2D, firstIteration ? colorBuffer[1] : pingpongBloomBuffer[!horizontal]);
					renderQuad();
					firstIteration = false;
					horizontal = !horizontal;
				}
			}

			// 5. tone mapping pass: convert HDR to LDR and output to backbuffer
			// ----------------------------------------------------------------
			glBindFramebuffer(GL_FRAMEBUFFER, 0);
			glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

			hdrShader.use();
			glActiveTexture(GL_TEXTURE0);
			glBindTexture(GL_TEXTURE_2D, dofEnable ? dofBuffer : resolvedColorTexture);

			if (bloom)
			{
				glActiveTexture(GL_TEXTURE1);
				glBindTexture(GL_TEXTURE_2D, pingpongBloomBuffer[!horizontal]);
			}

			hdrShader.setFloat("exposure", exposure);
			hdrShader.setBool("hdr", hdr);
			hdrShader.setBool("bloom", bloom);
			renderQuad();

			glBindFramebuffer(GL_READ_FRAMEBUFFER, gBuffer);
			glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0); // write to default framebuffer
			// blit to default framebuffer. Note that this may or may not work as the internal formats of both the FBO and default framebuffer have to match.
			// the internal formats are implementation defined. This works on all of my systems, but if it doesn't on yours you'll likely have to write to the 		
			// depth buffer in another shader stage (or somehow see to match the default framebuffer's internal format with the FBO's internal format).
			glBlitFramebuffer(0, 0, SCR_WIDTH, SCR_HEIGHT, 0, 0, SCR_WIDTH, SCR_HEIGHT, GL_DEPTH_BUFFER_BIT, GL_NEAREST);
			glBindFramebuffer(GL_FRAMEBUFFER, 0);

			// render skybox (render as last to prevent overdraw)
			skybox.use();
			skybox.setMat4("view", view);
			skybox.setMat4("projection", projection);
			glActiveTexture(GL_TEXTURE0);
			glBindTexture(GL_TEXTURE_CUBE_MAP, envCubemap);
			renderCube();

			prevViewProjMatrix = projectionForFrame * view;
			frameIndex = (frameIndex + 1) % FRAME_COUNT;
			jitterIndex++;
#if USE_MESHLETS
			if ( drawMeshletBackPack )
			{
				meshletsShader.use();
				glm::mat4 model = glm::mat4(1.0f);
				model = glm::translate(model, glm::vec3(0.0f, 2.0f, 11.0f)); // translate it down so it's at the center of the scene
				model = glm::scale(model, glm::vec3(0.8f, 0.8f, 0.8f));	// it's a bit too big for our scene, so scale it down
				meshletsShader.setMat4("model", model);
				meshletsShader.setMat4("view", view);
				meshletsShader.setMat4("projection", projection);
			
				// rebind SSBOs (in case other draw calls unbound them)
				glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, backPack.verticesSSBO);
				glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, backPack.MeshletGPUSSBO);
				glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, backPack.verticesIndicesSSBO);
				glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 3, backPack.triangleIndicesSSBO);

				glDrawMeshTasksNV(0, meshlets.size());
			}
#endif
			ImGui::Begin("SSAO");
			ImGui::SliderFloat("Radius", &ssaoRadius, 0.1f, 20.0f);
			ImGui::SliderFloat("Bias", &ssaoBias, 0.0f, 0.5f);
			ImGui::Checkbox("SSAO", &enableSsao);
			ImGui::Checkbox("Fog", &enableFog);
			ImGui::Checkbox("FogCSM", &enableFogCSM);
			ImGui::Checkbox("SSGI", &enableSsgi);
			ImGui::Checkbox("TAA", &enableTAA);
			ImGui::Checkbox("DOF", &dofEnable);
			ImGui::Checkbox("Bloom", &bloom);
			ImGui::SliderFloat("SSGI Intensity", &ssgiIntensity, 0.0f, 2.0f);
			ImGui::Checkbox("SSR", &enableSsr);
			ImGui::Checkbox("PBR", &PBR);
			ImGui::Checkbox("irradiance", &irradianceEnable);
			ImGui::SliderFloat("IBL Intensity", &iblIntensity, 0.0f, 2.0f);
#if USE_MESHLETS
			ImGui::Checkbox("Draw Meshlet BackPack", &drawMeshletBackPack);
#endif
			ImGui::End();

			firstFrame = false;

		}
// 		else
// 		{
// 			1. render depth of scene to texture (from light's perspective)
// 			// --------------------------------------------------------------
// 			glm::mat4 lightProjection, lightView;
// 			glm::mat4 lightSpaceMatrix;
// 			float near_plane = 1.0f;
// 			lightProjection = glm::ortho(-100.0f, 100.0f, -100.0f, 100.0f, near_plane, 200.5f);
// 			lightView = glm::lookAt(lightPosShadowMap, glm::vec3(0.0f), glm::vec3(0.0, 1.0, 0.0));
// 			lightSpaceMatrix = lightProjection * lightView;
// 			// render scene from light's point of view
// 			shadowMapShader.use();
// 			shadowMapShader.setMat4("lightSpaceMatrix", lightSpaceMatrix);
// 
// 			glViewport(0, 0, SHADOW_WIDTH, SHADOW_HEIGHT);
// 			glBindFramebuffer(GL_FRAMEBUFFER, depthMapFBO);
// 			glClear(GL_DEPTH_BUFFER_BIT);
// 			// 		glActiveTexture(GL_TEXTURE0);
// 			// 		glBindTexture(GL_TEXTURE_2D, woodTexture);
// 			glCullFace(GL_FRONT);
// 			renderSponzaScene(shadowMapShader, sponzaPBR, lightProjection, lightView);
// 			glCullFace(GL_BACK); // don't forget to reset original culling face
// 			glBindFramebuffer(GL_FRAMEBUFFER, 0);
// 
// 			// reset viewport
// 			glViewport(0, 0, SCR_WIDTH, SCR_HEIGHT);
// 			glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
// 
// 			// 2. render depth of scene to texture from point light's prespective
// 			float aspect = (float)SHADOW_WIDTH / (float)SHADOW_HEIGHT;
// 			float near = 1.0f;
// 			float farplane = 100.0f;
// 			glm::mat4 shadowProj = glm::perspective(glm::radians(90.0f), aspect, near, farplane);
// 
// 			std::vector<glm::mat4> shadowTransforms;
// 			shadowTransforms.push_back(shadowProj *
// 				glm::lookAt(lightPos, lightPos + glm::vec3(1.0, 0.0, 0.0), glm::vec3(0.0, -1.0, 0.0)));
// 			shadowTransforms.push_back(shadowProj *
// 				glm::lookAt(lightPos, lightPos + glm::vec3(-1.0, 0.0, 0.0), glm::vec3(0.0, -1.0, 0.0)));
// 			shadowTransforms.push_back(shadowProj *
// 				glm::lookAt(lightPos, lightPos + glm::vec3(0.0, 1.0, 0.0), glm::vec3(0.0, 0.0, 1.0)));
// 			shadowTransforms.push_back(shadowProj *
// 				glm::lookAt(lightPos, lightPos + glm::vec3(0.0, -1.0, 0.0), glm::vec3(0.0, 0.0, -1.0)));
// 			shadowTransforms.push_back(shadowProj *
// 				glm::lookAt(lightPos, lightPos + glm::vec3(0.0, 0.0, 1.0), glm::vec3(0.0, -1.0, 0.0)));
// 			shadowTransforms.push_back(shadowProj *
// 				glm::lookAt(lightPos, lightPos + glm::vec3(0.0, 0.0, -1.0), glm::vec3(0.0, -1.0, 0.0)));
// 
// 			glViewport(0, 0, SHADOW_WIDTH, SHADOW_HEIGHT);
// 			glBindFramebuffer(GL_FRAMEBUFFER, depthCubeMapFBO);
// 			glClear(GL_DEPTH_BUFFER_BIT);
// 
// 			pointShadowMapShader.use();
// 			for (unsigned int i = 0; i < 6; ++i)
// 			{
// 				pointShadowMapShader.setMat4("shadowMatrices[" + std::to_string(i) + "]", shadowTransforms[i]);
// 
// 			}
// 			pointShadowMapShader.setFloat("far_plane", farplane);
// 			pointShadowMapShader.setVec3("lightPos", lightPos);
// 			glCullFace(GL_FRONT);
// 			renderSponzaScenePointShadow(pointShadowMapShader, sponzaPBR, shadowProj);
// 			renderBackPackPointShadow(pointShadowMapShader, backPackModel, shadowProj);
// 			glCullFace(GL_BACK);
// 			glBindFramebuffer(GL_FRAMEBUFFER, 0);
// 
// 			// reset viewport
// 			glViewport(0, 0, SCR_WIDTH, SCR_HEIGHT);
// 			glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
// 
// 
// 			// 3. render scene as normal using the generated depth/shadow map  
// 	// --------------------------------------------------------------
// 
// 			glBindFramebuffer(GL_FRAMEBUFFER, hdrFBO);
// 			glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
// 			// 		// view/projection transformations
// 			glm::mat4 projection = glm::perspective(glm::radians(camera.Zoom), (float)SCR_WIDTH / (float)SCR_HEIGHT, 0.1f, 300.0f);
// 			glm::mat4 view = camera.GetViewMatrix();
// 
// 			// world transformation
// 			glm::mat4 model = glm::mat4(1.0f);
// 
// 			// also draw the lamp object(s)
// 			lightCubeShader.use();
// 			lightCubeShader.setMat4("projection", projection);
// 			lightCubeShader.setMat4("view", view);
// 
// 			// we now draw as many light bulbs as we have point lights.
// 			glBindVertexArray(lightCubeVAO);
// 			for (unsigned int i = 0; i < 1; i++)
// 			{
// 				model = glm::mat4(1.0f);
// 				//model = glm::translate(model, pointLightPositions[i]);
// 				model = glm::translate(model, lightPos);
// 				model = glm::scale(model, glm::vec3(0.2f)); // Make it a smaller cube
// 				lightCubeShader.setMat4("model", model);
// 				glDrawArrays(GL_TRIANGLES, 0, 36);
// 			}
// 
// 			modelLoadShader.use();
// 			modelLoadShader.setMat4("lightSpaceMatrix", lightSpaceMatrix);
// 			modelLoadShader.setFloat("far_plane", farplane);
// 			modelLoadShader.setVec3("viewPos", camera.Position);
// 
// 			modelLoadShader.setFloat("material.shininess", 64.0f);
// 
// 			//modelLoadShader.setVec3("dirLight.direction", -0.2f, -1.0f, -0.3f);
// 			modelLoadShader.setVec3("dirLight.position", lightPosShadowMap);
// 			modelLoadShader.setVec3("dirLight.ambient", 0.1f, 0.1f, 0.1f);
// 			modelLoadShader.setVec3("dirLight.diffuse", 2.8f, 2.8f, 2.8f);
// 			modelLoadShader.setVec3("dirLight.specular", 0.6f, 0.6f, 0.6f);
// 			// point light 1
// 			modelLoadShader.setVec3("pointLights[0].position", lightPos);
// 			modelLoadShader.setVec3("pointLights[0].ambient", 0.3f, 0.3f, 0.3f);
// 			modelLoadShader.setVec3("pointLights[0].diffuse", 0.3f, 0.3f, 0.3f);
// 			modelLoadShader.setVec3("pointLights[0].specular", 0.2f, 0.2f, 0.2f);
// 			modelLoadShader.setFloat("pointLights[0].constant", 1.0f);
// 			modelLoadShader.setFloat("pointLights[0].linear", 0.12f);
// 			modelLoadShader.setFloat("pointLights[0].quadratic", 0.08f);
// 
// 			// 		// spotLight
// 			// 		modelLoadShader.setVec3("spotLight.position", camera.Position);
// 			// 		modelLoadShader.setVec3("spotLight.direction", camera.Front);
// 			// 		modelLoadShader.setVec3("spotLight.ambient", 0.0f, 0.0f, 0.0f);
// 			// 		modelLoadShader.setVec3("spotLight.diffuse", 1.0f, 1.0f, 1.0f);
// 			// 		modelLoadShader.setVec3("spotLight.specular", 1.0f, 1.0f, 1.0f);
// 			// 		modelLoadShader.setFloat("spotLight.constant", 1.0f);
// 			// 		modelLoadShader.setFloat("spotLight.linear", 0.09f);
// 			// 		modelLoadShader.setFloat("spotLight.quadratic", 0.032f);
// 			// 		modelLoadShader.setFloat("spotLight.cutOff", glm::cos(glm::radians(12.5f)));
// 			// 		modelLoadShader.setFloat("spotLight.outerCutOff", glm::cos(glm::radians(15.0f)));
// 
// 			glActiveTexture(GL_TEXTURE4);
// 			glBindTexture(GL_TEXTURE_2D, depthMap);
// 
// 			glActiveTexture(GL_TEXTURE5);
// 			glBindTexture(GL_TEXTURE_CUBE_MAP, depthCubemap);
// 
// 			renderSponzaScene(modelLoadShader, sponzaPBR, projection, view);
// 			renderBackPack(modelLoadShader, backPackModel, projection, view);
// 
// 			bool horizontal = true;
// 			//For now is apply on all the scene with all the light calculation
// 			//So the bright Dir light on the ground is getting blur out which is bad
// 			//Would need to explude some object or maybe getting thing before light calculation and just getting ambient or something.
// 			if (bloom)
// 			{
// 				glBindFramebuffer(GL_FRAMEBUFFER, 0);
// 				glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
// 
// 				bool firstIteration = true;
// 
// 				int amount = 10;
// 				GaussianBLurShader.use();
// 				for (int i = 0; i < amount; i++)
// 				{
// 					glBindFramebuffer(GL_FRAMEBUFFER, pingpongBloomFBO[horizontal]);
// 					GaussianBLurShader.setBool("horizontal", horizontal);
// 					glActiveTexture(GL_TEXTURE0);
// 					glBindTexture(GL_TEXTURE_2D, firstIteration ? colorBuffer[1] : pingpongBloomBuffer[!horizontal]);
// 					renderQuad();
// 					firstIteration = false;
// 					horizontal = !horizontal;
// 				}
// 			}
// 
// 
// 			glBindFramebuffer(GL_FRAMEBUFFER, 0);
// 			glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
// 
// 			hdrShader.use();
// 			glActiveTexture(GL_TEXTURE0);
// 			glBindTexture(GL_TEXTURE_2D, colorBuffer[0]);
// 
// 			if (bloom)
// 			{
// 				glActiveTexture(GL_TEXTURE1);
// 				glBindTexture(GL_TEXTURE_2D, pingpongBloomBuffer[!horizontal]);
// 			}
// 
// 			hdrShader.setFloat("exposure", exposure);
// 			hdrShader.setBool("hdr", hdr);
// 			hdrShader.setBool("bloom", bloom);
// 			renderQuad();
// 
// 			ImGui::Begin("depthMap");
// 			ImGui::Text("size = %d x %d", SHADOW_WIDTH, SHADOW_WIDTH);
// 			ImGui::Image((ImTextureID)(intptr_t)depthMap, ImVec2(256, 256));
// 			ImGui::End();
// 
// 
// 		}

		ImGui::Render();
		ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

		// glfw: swap buffers and poll IO events (keys pressed/released, mouse moved etc.)
		// -------------------------------------------------------------------------------
		glfwSwapBuffers(window);
		glfwPollEvents();
	}

	// optional: de-allocate all resources once they've outlived their purpose:
	// ------------------------------------------------------------------------
	glDeleteVertexArrays(1, &planeVAO);
	glDeleteBuffers(1, &planeVBO);
	glDeleteVertexArrays(1, &cubeVAO);
	glDeleteVertexArrays(1, &lightCubeVAO);
	glDeleteBuffers(1, &VBO);

	ImGui_ImplOpenGL3_Shutdown();
	ImGui_ImplGlfw_Shutdown();
	ImGui::DestroyContext();
	// glfw: terminate, clearing all previously allocated GLFW resources.
	// ------------------------------------------------------------------
	glfwTerminate();
	return 0;
}

std::vector<glm::vec4> getFrustumCornersWorldSpace(const glm::mat4& proj, const glm::mat4& view)
{
	const auto inv = glm::inverse(proj * view);

	std::vector<glm::vec4> frustumCorners;
	for (unsigned int x = 0; x < 2; ++x)
	{
		for (unsigned int y = 0; y < 2; ++y)
		{
			for (unsigned int z = 0; z < 2; ++z)
			{
				const glm::vec4 pt =
					inv * glm::vec4(
						2.0f * x - 1.0f,
						2.0f * y - 1.0f,
						2.0f * z - 1.0f,
						1.0f);
				frustumCorners.push_back(pt / pt.w);
			}
		}
	}

	return frustumCorners;
}

const ligthMatrix getLightViewProjMatrix( const float nearPlane, const float farPlane )
{
	const auto proj = glm::perspective( glm::radians(camera.Zoom), (float)SCR_WIDTH / (float)SCR_HEIGHT, nearPlane, farPlane);

	std::vector<glm::vec4> corners = getFrustumCornersWorldSpace(proj, camera.GetViewMatrix());
	glm::vec3 center = glm::vec3(0, 0, 0);
	for (const auto& v : corners)
	{
		center += glm::vec3(v);
	}
	center /= corners.size();

	const auto lightView = glm::lookAt( center + glm::normalize(lightPosShadowMap), center, glm::vec3(0.0f, 1.0f, 0.0f));

	float minX = std::numeric_limits<float>::max();
	float maxX = std::numeric_limits<float>::lowest();
	float minY = std::numeric_limits<float>::max();
	float maxY = std::numeric_limits<float>::lowest();
	float minZ = std::numeric_limits<float>::max();
	float maxZ = std::numeric_limits<float>::lowest();
	for (const auto& v : corners)
	{
		const auto trf = lightView * v;
		minX = std::min(minX, trf.x);
		maxX = std::max(maxX, trf.x);
		minY = std::min(minY, trf.y);
		maxY = std::max(maxY, trf.y);
		minZ = std::min(minZ, trf.z);
		maxZ = std::max(maxZ, trf.z);
	}

	// Tune this parameter according to the scene
	constexpr float zMult = 10.0f;
	if (minZ < 0)
	{
		minZ *= zMult;
	}
	else
	{
		minZ /= zMult;
	}
	if (maxZ < 0)
	{
		maxZ /= zMult;
	}
	else
	{
		maxZ *= zMult;
	}

	const glm::mat4 lightProjection = glm::ortho(minX, maxX, minY, maxY, minZ, maxZ);

	struct ligthMatrix matrix;
	matrix.proj = lightProjection;
	matrix.view = lightView;
	return matrix;

}

std::vector<ligthMatrix> getLightSpaceMatrices()
{
	std::vector<ligthMatrix> ret;
	for (size_t i = 0; i < shadowCascadeLevels.size() + 1; ++i)
	{
		if (i == 0)
		{
			ret.push_back(getLightViewProjMatrix(cameraNearPlane, shadowCascadeLevels[i]));
		}
		else if (i < shadowCascadeLevels.size())
		{
			ret.push_back(getLightViewProjMatrix(shadowCascadeLevels[i - 1], shadowCascadeLevels[i]));
		}
		else
		{
			ret.push_back(getLightViewProjMatrix(shadowCascadeLevels[i - 1], cameraFarPlane));
		}
	}
	return ret;
}

void renderSponzaScene(Shader &modelLoadShader, Model ourModel, const glm::mat4 projection, const glm::mat4 view)
{
	// render the loaded model
	modelLoadShader.setMat4("projection", projection);
	modelLoadShader.setMat4("view", view);

	glm::mat4 model = glm::mat4(1.0f);
	model = glm::translate(model, glm::vec3(0.0f, 0.0f, -6.0f)); // translate it down so it's at the center of the scene
	model = glm::scale(model, glm::vec3(0.05f, 0.05f, 0.05f));	// it's a bit too big for our scene, so scale it down
	modelLoadShader.setMat4("model", model);
	ourModel.Draw(modelLoadShader);
}

void renderBackPack(Shader& modelLoadShader, Model ourModel, const glm::mat4 projection, const glm::mat4 view)
{
	// render the loaded model
	modelLoadShader.setMat4("projection", projection);
	modelLoadShader.setMat4("view", view);

	glm::mat4 model = glm::mat4(1.0f);
	model = glm::translate(model, glm::vec3(0.0f, 2.0f, 11.0f)); // translate it down so it's at the center of the scene
	model = glm::scale(model, glm::vec3(0.8f, 0.8f, 0.8f));	// it's a bit too big for our scene, so scale it down
	modelLoadShader.setMat4("model", model);
	ourModel.Draw(modelLoadShader);
}

void renderSponzaScenePointShadow(Shader& modelLoadShader, Model ourModel, const glm::mat4 projection)
{
	// render the loaded model
	modelLoadShader.setMat4("projection", projection);

	glm::mat4 model = glm::mat4(1.0f);
	model = glm::translate(model, glm::vec3(0.0f, 0.0f, -6.0f)); // translate it down so it's at the center of the scene
	model = glm::scale(model, glm::vec3(0.05f, 0.05f, 0.05f));	// it's a bit too big for our scene, so scale it down
	modelLoadShader.setMat4("model", model);
	ourModel.Draw(modelLoadShader);
}

void renderBackPackPointShadow(Shader& modelLoadShader, Model ourModel, const glm::mat4 projection)
{
	// render the loaded model
	modelLoadShader.setMat4("projection", projection);

	glm::mat4 model = glm::mat4(1.0f);
	model = glm::translate(model, glm::vec3(0.0f, 2.0f, 11.0f)); // translate it down so it's at the center of the scene
	model = glm::scale(model, glm::vec3(0.8f, 0.8f, 0.8f));	// it's a bit too big for our scene, so scale it down
	modelLoadShader.setMat4("model", model);
	ourModel.Draw(modelLoadShader);
}

// void renderSponzaSceneForPointLightShadowMap(Shader& modelLoadShader, Model ourModel, const glm::mat4 projection, const glm::mat4 view)
// {
// 	// render the loaded model
// 	modelLoadShader.setMat4("projection", projection);
// 	modelLoadShader.setMat4("view", view);
// 
// 	glm::mat4 model = glm::mat4(1.0f);
// 	model = glm::translate(model, glm::vec3(0.0f, 0.0f, -6.0f)); // translate it down so it's at the center of the scene
// 	model = glm::scale(model, glm::vec3(0.05f, 0.05f, 0.05f));	// it's a bit too big for our scene, so scale it down
// 	modelLoadShader.setMat4("model", model);
// 	ourModel.Draw(modelLoadShader);
// }

void renderScene(const Shader& shader)
{
	// floor
	glm::mat4 model = glm::mat4(1.0f);
	shader.setMat4("model", model);
	glBindVertexArray(planeVAO);
	glDrawArrays(GL_TRIANGLES, 0, 6);
	// cubes
	model = glm::mat4(1.0f);
	model = glm::translate(model, glm::vec3(0.0f, 1.5f, 0.0));
	model = glm::scale(model, glm::vec3(0.5f));
	shader.setMat4("model", model);
	renderCube();
	model = glm::mat4(1.0f);
	model = glm::translate(model, glm::vec3(2.0f, 0.0f, 1.0));
	model = glm::scale(model, glm::vec3(0.5f));
	shader.setMat4("model", model);
	renderCube();
	model = glm::mat4(1.0f);
	model = glm::translate(model, glm::vec3(-1.0f, 0.0f, 2.0));
	model = glm::rotate(model, glm::radians(60.0f), glm::normalize(glm::vec3(1.0, 0.0, 1.0)));
	model = glm::scale(model, glm::vec3(0.25));
	shader.setMat4("model", model);
	renderCube();
}

// renderCube() renders a 1x1 3D cube in NDC.
// -------------------------------------------------
unsigned int cubeVAO = 0;
unsigned int cubeVBO = 0;
void renderCube()
{
	// initialize (if necessary)
	if (cubeVAO == 0)
	{
		float vertices[] = {
			// back face
			-1.0f, -1.0f, -1.0f,  0.0f,  0.0f, -1.0f, 0.0f, 0.0f, // bottom-left
			 1.0f,  1.0f, -1.0f,  0.0f,  0.0f, -1.0f, 1.0f, 1.0f, // top-right
			 1.0f, -1.0f, -1.0f,  0.0f,  0.0f, -1.0f, 1.0f, 0.0f, // bottom-right         
			 1.0f,  1.0f, -1.0f,  0.0f,  0.0f, -1.0f, 1.0f, 1.0f, // top-right
			-1.0f, -1.0f, -1.0f,  0.0f,  0.0f, -1.0f, 0.0f, 0.0f, // bottom-left
			-1.0f,  1.0f, -1.0f,  0.0f,  0.0f, -1.0f, 0.0f, 1.0f, // top-left
			// front face
			-1.0f, -1.0f,  1.0f,  0.0f,  0.0f,  1.0f, 0.0f, 0.0f, // bottom-left
			 1.0f, -1.0f,  1.0f,  0.0f,  0.0f,  1.0f, 1.0f, 0.0f, // bottom-right
			 1.0f,  1.0f,  1.0f,  0.0f,  0.0f,  1.0f, 1.0f, 1.0f, // top-right
			 1.0f,  1.0f,  1.0f,  0.0f,  0.0f,  1.0f, 1.0f, 1.0f, // top-right
			-1.0f,  1.0f,  1.0f,  0.0f,  0.0f,  1.0f, 0.0f, 1.0f, // top-left
			-1.0f, -1.0f,  1.0f,  0.0f,  0.0f,  1.0f, 0.0f, 0.0f, // bottom-left
			// left face
			-1.0f,  1.0f,  1.0f, -1.0f,  0.0f,  0.0f, 1.0f, 0.0f, // top-right
			-1.0f,  1.0f, -1.0f, -1.0f,  0.0f,  0.0f, 1.0f, 1.0f, // top-left
			-1.0f, -1.0f, -1.0f, -1.0f,  0.0f,  0.0f, 0.0f, 1.0f, // bottom-left
			-1.0f, -1.0f, -1.0f, -1.0f,  0.0f,  0.0f, 0.0f, 1.0f, // bottom-left
			-1.0f, -1.0f,  1.0f, -1.0f,  0.0f,  0.0f, 0.0f, 0.0f, // bottom-right
			-1.0f,  1.0f,  1.0f, -1.0f,  0.0f,  0.0f, 1.0f, 0.0f, // top-right
			// right face
			 1.0f,  1.0f,  1.0f,  1.0f,  0.0f,  0.0f, 1.0f, 0.0f, // top-left
			 1.0f, -1.0f, -1.0f,  1.0f,  0.0f,  0.0f, 0.0f, 1.0f, // bottom-right
			 1.0f,  1.0f, -1.0f,  1.0f,  0.0f,  0.0f, 1.0f, 1.0f, // top-right         
			 1.0f, -1.0f, -1.0f,  1.0f,  0.0f,  0.0f, 0.0f, 1.0f, // bottom-right
			 1.0f,  1.0f,  1.0f,  1.0f,  0.0f,  0.0f, 1.0f, 0.0f, // top-left
			 1.0f, -1.0f,  1.0f,  1.0f,  0.0f,  0.0f, 0.0f, 0.0f, // bottom-left     
			 // bottom face
			 -1.0f, -1.0f, -1.0f,  0.0f, -1.0f,  0.0f, 0.0f, 1.0f, // top-right
			  1.0f, -1.0f, -1.0f,  0.0f, -1.0f,  0.0f, 1.0f, 1.0f, // top-left
			  1.0f, -1.0f,  1.0f,  0.0f, -1.0f,  0.0f, 1.0f, 0.0f, // bottom-left
			  1.0f, -1.0f,  1.0f,  0.0f, -1.0f,  0.0f, 1.0f, 0.0f, // bottom-left
			 -1.0f, -1.0f,  1.0f,  0.0f, -1.0f,  0.0f, 0.0f, 0.0f, // bottom-right
			 -1.0f, -1.0f, -1.0f,  0.0f, -1.0f,  0.0f, 0.0f, 1.0f, // top-right
			 // top face
			 -1.0f,  1.0f, -1.0f,  0.0f,  1.0f,  0.0f, 0.0f, 1.0f, // top-left
			  1.0f,  1.0f , 1.0f,  0.0f,  1.0f,  0.0f, 1.0f, 0.0f, // bottom-right
			  1.0f,  1.0f, -1.0f,  0.0f,  1.0f,  0.0f, 1.0f, 1.0f, // top-right     
			  1.0f,  1.0f,  1.0f,  0.0f,  1.0f,  0.0f, 1.0f, 0.0f, // bottom-right
			 -1.0f,  1.0f, -1.0f,  0.0f,  1.0f,  0.0f, 0.0f, 1.0f, // top-left
			 -1.0f,  1.0f,  1.0f,  0.0f,  1.0f,  0.0f, 0.0f, 0.0f  // bottom-left        
		};
		glGenVertexArrays(1, &cubeVAO);
		glGenBuffers(1, &cubeVBO);
		// fill buffer
		glBindBuffer(GL_ARRAY_BUFFER, cubeVBO);
		glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
		// link vertex attributes
		glBindVertexArray(cubeVAO);
		glEnableVertexAttribArray(0);
		glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
		glEnableVertexAttribArray(1);
		glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
		glEnableVertexAttribArray(2);
		glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float)));
		glBindBuffer(GL_ARRAY_BUFFER, 0);
		glBindVertexArray(0);
	}
	// render Cube
	glBindVertexArray(cubeVAO);
	glDrawArrays(GL_TRIANGLES, 0, 36);
	glBindVertexArray(0);
}

// process all input: query GLFW whether relevant keys are pressed/released this frame and react accordingly
// ---------------------------------------------------------------------------------------------------------
void processInput(GLFWwindow* window)
{
	if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
		glfwSetWindowShouldClose(window, true);

	static bool tabWasPressed = false;
	bool tabIsPressed = glfwGetKey(window, GLFW_KEY_TAB) == GLFW_PRESS;
	if (tabIsPressed && !tabWasPressed)
	{
		uiMode = !uiMode;
		if (uiMode)
		{
			glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
		}
		else
		{
			glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
			firstMouse = true; // prevent camera jump on re-entry
		}
	}
	tabWasPressed = tabIsPressed;

	if (!uiMode)
	{
		if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
			camera.ProcessKeyboard(FORWARD, deltaTime);
		if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
			camera.ProcessKeyboard(BACKWARD, deltaTime);
		if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
			camera.ProcessKeyboard(LEFT, deltaTime);
		if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
			camera.ProcessKeyboard(RIGHT, deltaTime);
	}
}

// glfw: whenever the window size changed (by OS or user resize) this callback function executes
// ---------------------------------------------------------------------------------------------
void framebuffer_size_callback(GLFWwindow* window, int width, int height)
{
	// make sure the viewport matches the new window dimensions; note that width and 
	// height will be significantly larger than specified on retina displays.
	glViewport(0, 0, width, height);
}


// glfw: whenever the mouse moves, this callback is called
// -------------------------------------------------------
void mouse_callback(GLFWwindow* window, double xposIn, double yposIn)
{
	if (uiMode) return;

	float xpos = static_cast<float>(xposIn);
	float ypos = static_cast<float>(yposIn);

	if (firstMouse)
	{
		lastX = xpos;
		lastY = ypos;
		firstMouse = false;
	}

	float xoffset = xpos - lastX;
	float yoffset = lastY - ypos; // reversed since y-coordinates go from bottom to top

	lastX = xpos;
	lastY = ypos;

	camera.ProcessMouseMovement(xoffset, yoffset);
}

// glfw: whenever the mouse scroll wheel scrolls, this callback is called
// ----------------------------------------------------------------------
void scroll_callback(GLFWwindow* window, double xoffset, double yoffset)
{
	camera.ProcessMouseScroll(static_cast<float>(yoffset));
}

// utility function for loading a 2D texture from file
// ---------------------------------------------------
unsigned int loadTexture(char const* path)
{
	unsigned int textureID;
	glGenTextures(1, &textureID);

	int width, height, nrComponents;
	unsigned char* data = stbi_load(path, &width, &height, &nrComponents, 0);
	if (data)
	{
		GLenum format;
		if (nrComponents == 1)
			format = GL_RED;
		else if (nrComponents == 3)
			format = GL_RGB;
		else if (nrComponents == 4)
			format = GL_RGBA;

		glBindTexture(GL_TEXTURE_2D, textureID);
		glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);
		glGenerateMipmap(GL_TEXTURE_2D);

		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

		stbi_image_free(data);
	}
	else
	{
		std::cout << "Texture failed to load at path: " << path << std::endl;
		stbi_image_free(data);
	}

	return textureID;
}

// utility function for loading a 2D texture from file
// ---------------------------------------------------
unsigned int loadIBLHDRtexture(char const* path)
{
	stbi_set_flip_vertically_on_load(true);
	int width, height, nrComponents;
	float* data = stbi_loadf(path, &width, &height, &nrComponents, 0);
	unsigned int hdrTexture;
	glGenTextures(1, &hdrTexture);
	if (data)
	{
		glBindTexture(GL_TEXTURE_2D, hdrTexture);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB32F, width, height, 0, GL_RGB, GL_FLOAT, data);

		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

		stbi_image_free(data);
	}
	else
	{
		std::cout << "Texture failed to load at path: " << path << std::endl;
		stbi_image_free(data);
	}

	return hdrTexture;
}

unsigned int quadVAO = 0;
unsigned int quadVBO;
void renderQuad()
{
	if (quadVAO == 0)
	{
		float quadVertices[] = {
			// positions        // texture Coords
			-1.0f,  1.0f, 0.0f, 0.0f, 1.0f,
			-1.0f, -1.0f, 0.0f, 0.0f, 0.0f,
			 1.0f,  1.0f, 0.0f, 1.0f, 1.0f,
			 1.0f, -1.0f, 0.0f, 1.0f, 0.0f,
		};
		// setup plane VAO
		glGenVertexArrays(1, &quadVAO);
		glGenBuffers(1, &quadVBO);
		glBindVertexArray(quadVAO);
		glBindBuffer(GL_ARRAY_BUFFER, quadVBO);
		glBufferData(GL_ARRAY_BUFFER, sizeof(quadVertices), &quadVertices, GL_STATIC_DRAW);
		glEnableVertexAttribArray(0);
		glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
		glEnableVertexAttribArray(1);
		glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));
	}
	glBindVertexArray(quadVAO);
	glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
	glBindVertexArray(0);
}