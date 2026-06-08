# Copilot Instructions

## Build, test, and lint

- **Build (Debug x64):**
  `& "C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe" "E:\LearningRenderingTechnique\LearningRenderingTechnique.sln" /t:Build /p:Configuration=Debug /p:Platform=x64 /m /nologo`
- **Run the built app:**
  `& "E:\LearningRenderingTechnique\x64\Debug\LearningRenderingTechnique.exe"`
- **Runtime dependency:** `assimp-vc143-mtd.dll` must be present next to `x64\Debug\LearningRenderingTechnique.exe`. The project links `assimp-vc143-mtd.lib`, but there is no post-build copy step in `LearningRenderingTechnique.vcxproj`.
- **Tests:** no automated test targets or test files are present in this repository.
- **Run a single test:** not applicable; there is no test harness configured.
- **Lint/format:** no lint or formatting command is configured in this repository.

## High-level architecture

- This is a single Visual Studio C++ OpenGL application. `src\main.cpp` owns almost all application flow: window creation, GLAD/GLFW setup, ImGui setup, shader/model loading, framebuffer creation, and the frame loop.
- The active render path is the `const bool deferRendering = true;` branch in `main.cpp`. The per-frame pipeline is:
  1. directional shadow map pass into `depthMapFBO`
  2. geometry pass into the G-buffer (`gPosition`, `gNormal`, `gColorSpec`)
  3. lighting pass over a fullscreen quad with `shadowLightPassShader`
  4. optional ping-pong Gaussian blur for bloom
  5. HDR tone mapping to the default framebuffer
- The `else` branch in the render loop is an older forward-style path that also uses point-light cubemap shadows and HDR/bloom, but it is not the active path unless `deferRendering` is changed.
- Rendering helpers are split by concern:
  - `src\Shader.h` + `src\Shader.cpp`: shader file loading, compilation, linking, and uniform setters
  - `src\Model.h`: Assimp-based model import and texture loading
  - `src\Mesh.h`: VAO/VBO/EBO setup and the material-texture binding contract used by model shaders
  - `src\Camera.h`: free-fly camera movement and view/projection helpers
- Scene content is currently hardcoded to two imported models loaded in `main.cpp`: `Models\backpack\backpack.obj` and `Models\Sponza\sponza.obj`. Placement and scale live in `renderBackPack*` and `renderSponzaScene*`.

## Key conventions

- Asset and shader paths are hardcoded as absolute Windows paths rooted at `E:\LearningRenderingTechnique` in `src\main.cpp`. `src\Model.h` also assumes Windows-style backslashes when deriving model directories. If assets are moved or new ones are added, update paths consistently or convert the codebase to relative paths in one coordinated change.
- Texture flipping is a global STB setting and is toggled immediately before model construction: the backpack is loaded with `stbi_set_flip_vertically_on_load(true)`, then Sponza is loaded after switching it back to `false`. Keep that sequencing in mind when adding models.
- `Mesh::Draw()` expects shader samplers to follow LearnOpenGL-style material names: `material.texture_diffuseN`, `material.texture_specularN`, `material.texture_normalN`, and `material.texture_heightN`. If shader naming changes, update `src\Mesh.h` too.
- `Model` imports always use `aiProcess_Triangulate | aiProcess_GenSmoothNormals | aiProcess_FlipUVs | aiProcess_CalcTangentSpace`, and loaded textures are deduplicated across meshes via `textures_loaded`.
- ImGui is initialized with `ImGui_ImplGlfw_InitForOpenGL(window, true)` after custom GLFW callbacks are registered. Input/callback changes should preserve that chaining behavior.
- The project currently builds successfully with MSBuild, but it emits a `<filesystem>` warning because the `.vcxproj` does not set a C++ language standard explicitly. If you lean further on `<filesystem>`, update project settings deliberately instead of assuming C++17 is already configured.
