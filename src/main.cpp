#include "glad/glad.h"

#include "ui.h"
#include "structs.h"
#include "vendor/stb_image.h"

#include <array>
#include <fstream>
#include <iostream>
#include <optional>
#include <unordered_map>
#include <vector>
#include <string>
#include <cstddef>
#include <cmath>
#include <algorithm>
#include <limits>
#include <cstdlib>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <assimp/material.h>

/*
 * Constants.
 */
constexpr auto clear_color = glm::vec4(0.45f, 0.55f, 0.60f, 0.90f);

/*
 * Globals. For convenience.
 */
static std::unordered_map<std::string, int> g_uniform_locations;
static unsigned int g_program = 0;
static glm::mat4 g_model = glm::mat4(
    1.0f, 0.0f, 0.0f, 0.0f,
    0.0f, 1.0f, 0.0f, 0.0f,
    0.0f, 0.0f, 1.0f, 0.0f,
    0.0f, 0.0f, 0.0f, 1.0f
);

static glm::vec3 g_light_pos = glm::vec3(1.0f, 1.0f, 2.0f);
static glm::vec3 g_light_color = glm::vec3(1.0f); /* White light */

/* Data for the imported joltik model. */
struct ModelMesh
{
    unsigned int vao = 0;
    unsigned int vbo = 0;
    unsigned int ebo = 0;
    unsigned int texture = 0;
    unsigned int index_count = 0;
};

static std::vector<ModelMesh> g_joltik_meshes;
static glm::mat4 g_initial_model = glm::mat4(1.0f);

static bool g_jumping = false;
static bool g_rolling = false;
static double g_jump_start = 0.0;
static double g_roll_start = 0.0;
static constexpr float jump_duration = 0.7f;
static constexpr float roll_duration = 0.6f;
static constexpr float jump_height = 0.8f;
static unsigned int g_white_texture = 0;
static unsigned int g_background_program = 0;
static unsigned int g_background_vao = 0;
static unsigned int g_background_vbo = 0;
static unsigned int g_background_texture = 0;

/*
 * Forward declarations.
 */
static void set_model(unsigned int);
static void set_view(unsigned int);
static void set_projection(unsigned int);
static void set_light_pos(unsigned int);
static void set_light_color(unsigned int);

/*
 * Checks for OpenGL errors.
 */
static unsigned int gl_print_error(void)
{
    unsigned int error = glGetError();
    if (error == 0)
        std::cout << "No GL errors." << std::endl;
    else
        std::cerr << "GL Error: " << error << std::endl;
    return error;
}

/*
 * Window error event callback.
 */
static void glfw_error_callback(int error, const char* description)
{
    std::cerr << "GLFW Error: " << error << " " << description << std::endl;
}

/*
 * Window keypress event callback.
 */
static void key_callback(GLFWwindow* window,
    int key,
    int scancode,
    int action,
    int mode)
{
    if (action != GLFW_PRESS)
        return;

    switch (key)
    {
    case GLFW_KEY_ESCAPE:
        glfwSetWindowShouldClose(window, true);
        break;

    case GLFW_KEY_Q:
        g_model = glm::rotate(g_model, glm::radians(-5.0f),
            glm::vec3(0.0f, 1.0f, 0.0f));
        set_model(g_program);
        break;

    case GLFW_KEY_E:
        g_model = glm::rotate(g_model, glm::radians(5.0f),
            glm::vec3(0.0f, 1.0f, 0.0f));
        set_model(g_program);
        break;

    case GLFW_KEY_A:
        g_model = glm::translate(glm::mat4(1.0f),
            glm::vec3(-0.1f, 0.0f, 0.0f)) * g_model;
        set_model(g_program);
        break;

    case GLFW_KEY_D:
        g_model = glm::translate(glm::mat4(1.0f),
            glm::vec3(0.1f, 0.0f, 0.0f)) * g_model;
        set_model(g_program);
        break;

    case GLFW_KEY_W:
        g_model = glm::translate(glm::mat4(1.0f),
            glm::vec3(0.0f, 0.1f, 0.0f)) * g_model;
        set_model(g_program);
        break;

    case GLFW_KEY_S:
        g_model = glm::translate(glm::mat4(1.0f),
            glm::vec3(0.0f, -0.1f, 0.0f)) * g_model;
        set_model(g_program);
        break;

    case GLFW_KEY_SPACE:
        if (!g_jumping)
        {
            g_jumping = true;
            g_jump_start = glfwGetTime();
        }
        break;

    case GLFW_KEY_LEFT_SHIFT:
    case GLFW_KEY_RIGHT_SHIFT:
        if (!g_rolling)
        {
            g_rolling = true;
            g_roll_start = glfwGetTime();
        }
        break;
     
	case GLFW_KEY_R:
		g_model = g_initial_model;
		set_model(g_program);
		break;

    case GLFW_KEY_Z:
		g_model = glm::scale(g_model, glm::vec3(1.1f));
		set_model(g_program);
		break;

	case GLFW_KEY_X:
		g_model = glm::scale(g_model, glm::vec3(0.9f));
		set_model(g_program);
		break;

    default:
        break;
    }
}

/*
 * Window resize event callback.
 */
static void size_callback(GLFWwindow* window, int width, int height)
{
    if (width == 0 || height == 0)
        return;

    glViewport(0, 0, width, height);
    cg::perspective.aspect = static_cast<float>(width) / height;
    set_projection(g_program);
};

/*
 * Create window.
 */
GLFWwindow* init_window(void)
{
    glfwSetErrorCallback(glfw_error_callback);

    if (glfwInit() == GLFW_FALSE)
        return nullptr;

    /*
     * Required for Apple.
     */
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, cg::version.gl_major);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, cg::version.gl_minor);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);

    /*
     * Multisampling.
     */
    glfwWindowHint(GLFW_SAMPLES, 4);

    /*
     * Create the graphics context and make it current.
     */
    GLFWwindow* const window = glfwCreateWindow(cg::window.window_width,
        cg::window.window_height,
        cg::window.window_title,
        nullptr,
        nullptr);

    if (window == nullptr)
        return nullptr;

    glfwMakeContextCurrent(window);

    /*
     * Enable VSync.
     */
    glfwSwapInterval(1);

    /*
     * Set event callbacks.
     */
    glfwSetKeyCallback(window, key_callback);
    glfwSetWindowSizeCallback(window, size_callback);

    /*
     * Load OpenGL with GLAD.
     * Crashes if GL functions are called without this.
     */
    gladLoadGL();

    return window;
}

/*
 * Clear color and depth buffers.
 */
static void clear(void)
{
    glClearColor(clear_color.x * clear_color.w,
        clear_color.y * clear_color.w,
        clear_color.z * clear_color.w,
        clear_color.w);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

/*
 * Destroy window.
 */
static void cleanup_window(GLFWwindow* window)
{
    glfwDestroyWindow(window);
    glfwTerminate();
}

/*
 * Read shader from file.
 */
static std::optional<std::string> read_shader(const std::string& path)
{
    std::string result;

    std::ifstream in(path, std::ios::in | std::ios::binary);
    if (in.good() == false)
        return std::nullopt;

    in.seekg(0, std::ios::end);
    size_t size = in.tellg();

    if (size == -1)
        return std::nullopt;

    result.resize(size);
    in.seekg(0, std::ios::beg);
    in.read(&result[0], size);

    /*
     * Changing version to 410 for Mac here.
     * TODO Temp fix, probably not the best solution.
     */
#ifdef __APPLE__
    if (result.starts_with("#version") == false)
        return std::nullopt;

    const auto nl = result.find("\n");
    result.replace(
        0,
        nl,
        cg::version.glsl_version
    );
#endif // APPLE

    return result;
}

/*
 * Compile shader.
 * Copy the shader source string here just in case.
 * c_str will point to garbage if a string reference goes out of scope.
 */
static unsigned int compile_shader(const std::string shader_source,
    unsigned int type)
{
    unsigned int shader = glCreateShader(type);

    const char* c_str = shader_source.c_str();
    glShaderSource(shader, 1, &c_str, nullptr);

    glCompileShader(shader);

    /*
     * Compile error checking.
     */
    int is_compiled = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &is_compiled);
    if (is_compiled == 0)
    {
        std::string log;
        int length = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
        log.resize(length);
        glGetShaderInfoLog(shader, length, nullptr, &log[0]);

        std::string type_s = type == GL_VERTEX_SHADER ? "vertex" : "fragment";
        std::cerr << "Failed to compile " << type_s << " shader." << std::endl;
        std::cerr << log << std::endl;

        glDeleteShader(shader);
        return 0;
    }

    return shader;
}

/*
 * Compile and link shader program.
 */
static unsigned int create_shader(const std::string& vertex_source,
    const std::string& fragment_source)
{
    unsigned int program = glCreateProgram();
    unsigned int vertex_shader = compile_shader(vertex_source, GL_VERTEX_SHADER);
    if (vertex_shader == 0)
        return 0;
    unsigned int fragment_shader = compile_shader(fragment_source, GL_FRAGMENT_SHADER);
    if (fragment_shader == 0)
        return 0;

    glAttachShader(program, vertex_shader);
    glAttachShader(program, fragment_shader);
    glLinkProgram(program);
    glValidateProgram(program);

    glDeleteShader(vertex_shader);
    glDeleteShader(fragment_shader);

    glDetachShader(program, vertex_shader);
    glDetachShader(program, fragment_shader);

    return program;
}

int get_uniform_location(unsigned int program, const std::string& location)
{
    if (g_uniform_locations.find(location) != g_uniform_locations.end())
        return g_uniform_locations[location];

    int uniform = glGetUniformLocation(program, location.c_str());
    if (uniform == -1)
        std::cout << "Warning: Uniform " << location <<
        " does not exist. This uniform will not be set." << std::endl;

    g_uniform_locations[location] = uniform;
    return uniform;
}

static void set_vec3(unsigned int program,
    const glm::vec3& vector,
    const std::string& location)
{
    int uniform = get_uniform_location(program, location);
    if (uniform == -1)
        return;
    glUniform3fv(uniform, 1, glm::value_ptr(vector));
}

static void set_matrix(unsigned int program,
    const glm::mat4& matrix,
    const std::string& location)
{
    int uniform = get_uniform_location(program, location);
    if (uniform == -1)
        return;
    glUniformMatrix4fv(uniform, 1, false, glm::value_ptr(matrix));
}

/*
 * Set model matrix uniform.
 */
static void set_model(unsigned int program)
{
    set_matrix(program, g_model, "u_model");
}

/*
 * Set view matrix uniform.
 */
static void set_view(unsigned int program)
{
    glm::mat4 view = glm::lookAt(cg::camera.eye,
        cg::camera.center,
        cg::camera.up);

    set_matrix(program, view, "u_view");
    set_vec3(program, cg::camera.eye, "u_view_pos");
}

/*
 * Set projection matrix uniform.
 */
static void set_projection(unsigned int program)
{
    glm::mat4 projection = glm::perspective(cg::perspective.fov,
        cg::perspective.aspect,
        cg::perspective.z_near,
        cg::perspective.z_far);

    set_matrix(program, projection, "u_projection");
}

/*
 * Set light position.
 */
static void set_light_pos(unsigned int program)
{
    set_vec3(program, g_light_pos, "u_light_pos");
}

/*
 * Set light color.
 */
static void set_light_color(unsigned int program)
{
    set_vec3(program, g_light_color, "u_light_color");
}

/*
 * Vertex buffer object.
 * Uploads draw data to GPU memory.
 */
static unsigned int init_vbo(void)
{
    /*
     * Cube.
     */
    std::array<float, 288> vertices =
    {
        /* Position            Normal                Texture Coords */
        /* Front face */
        -0.5f, -0.5f,  0.5f,   0.0f,  0.0f,  1.0f,   0.0f, 0.0f,
         0.5f, -0.5f,  0.5f,   0.0f,  0.0f,  1.0f,   1.0f, 0.0f,
         0.5f,  0.5f,  0.5f,   0.0f,  0.0f,  1.0f,   1.0f, 1.0f,

         0.5f,  0.5f,  0.5f,   0.0f,  0.0f,  1.0f,   1.0f, 1.0f,
        -0.5f,  0.5f,  0.5f,   0.0f,  0.0f,  1.0f,   0.0f, 1.0f,
        -0.5f, -0.5f,  0.5f,   0.0f,  0.0f,  1.0f,   0.0f, 0.0f,

        /* Back face */
        -0.5f, -0.5f, -0.5f,   0.0f,  0.0f, -1.0f,   0.0f, 0.0f,
         0.5f, -0.5f, -0.5f,   0.0f,  0.0f, -1.0f,   1.0f, 0.0f,
         0.5f,  0.5f, -0.5f,   0.0f,  0.0f, -1.0f,   1.0f, 1.0f,

         0.5f,  0.5f, -0.5f,   0.0f,  0.0f, -1.0f,   1.0f, 1.0f,
        -0.5f,  0.5f, -0.5f,   0.0f,  0.0f, -1.0f,   0.0f, 1.0f,
        -0.5f, -0.5f, -0.5f,   0.0f,  0.0f, -1.0f,   0.0f, 0.0f,

        /* Left face */
        -0.5f, -0.5f, -0.5f,  -1.0f,  0.0f,  0.0f,   0.0f, 0.0f,
        -0.5f,  0.5f, -0.5f,  -1.0f,  0.0f,  0.0f,   1.0f, 0.0f,
        -0.5f,  0.5f,  0.5f,  -1.0f,  0.0f,  0.0f,   1.0f, 1.0f,

        -0.5f,  0.5f,  0.5f,  -1.0f,  0.0f,  0.0f,   1.0f, 1.0f,
        -0.5f, -0.5f,  0.5f,  -1.0f,  0.0f,  0.0f,   0.0f, 1.0f,
        -0.5f, -0.5f, -0.5f,  -1.0f,  0.0f,  0.0f,   0.0f, 0.0f,

        /* Right face */
         0.5f, -0.5f, -0.5f,   1.0f,  0.0f,  0.0f,   0.0f, 0.0f,
         0.5f,  0.5f, -0.5f,   1.0f,  0.0f,  0.0f,   1.0f, 0.0f,
         0.5f,  0.5f,  0.5f,   1.0f,  0.0f,  0.0f,   1.0f, 1.0f,

         0.5f,  0.5f,  0.5f,   1.0f,  0.0f,  0.0f,   1.0f, 1.0f,
         0.5f, -0.5f,  0.5f,   1.0f,  0.0f,  0.0f,   0.0f, 1.0f,
         0.5f, -0.5f, -0.5f,   1.0f,  0.0f,  0.0f,   0.0f, 0.0f,

         /* Top face */
         -0.5f,  0.5f, -0.5f,   0.0f,  1.0f,  0.0f,   0.0f, 0.0f,
          0.5f,  0.5f, -0.5f,   0.0f,  1.0f,  0.0f,   1.0f, 0.0f,
          0.5f,  0.5f,  0.5f,   0.0f,  1.0f,  0.0f,   1.0f, 1.0f,

          0.5f,  0.5f,  0.5f,   0.0f,  1.0f,  0.0f,   1.0f, 1.0f,
         -0.5f,  0.5f,  0.5f,   0.0f,  1.0f,  0.0f,   0.0f, 1.0f,
         -0.5f,  0.5f, -0.5f,   0.0f,  1.0f,  0.0f,   0.0f, 0.0f,

         /* Bottom face */
         -0.5f, -0.5f, -0.5f,   0.0f, -1.0f,  0.0f,   0.0f, 0.0f,
          0.5f, -0.5f, -0.5f,   0.0f, -1.0f,  0.0f,   1.0f, 0.0f,
          0.5f, -0.5f,  0.5f,   0.0f, -1.0f,  0.0f,   1.0f, 1.0f,

          0.5f, -0.5f,  0.5f,   0.0f, -1.0f,  0.0f,   1.0f, 1.0f,
         -0.5f, -0.5f,  0.5f,   0.0f, -1.0f,  0.0f,   0.0f, 1.0f,
         -0.5f, -0.5f, -0.5f,   0.0f, -1.0f,  0.0f,   0.0f, 0.0f
    };

    unsigned int vbo = 0;
    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), &vertices[0], GL_STATIC_DRAW);

    return vbo;
}

/*
 * Vertex array object.
 * Specifies the format of the draw data.
 */
static unsigned int init_vao(void)
{
    unsigned int vao = 0;
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);

    /*
     * Position attribute.
     */
    glVertexAttribPointer(0, 3, GL_FLOAT, false, 8 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    /*
     * Normal attribute.
     */
    glVertexAttribPointer(1, 3, GL_FLOAT, false, 8 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    /*
     * Texture coordinate attribute.
     */
    glVertexAttribPointer(2, 2, GL_FLOAT, false, 8 * sizeof(float), (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(2);

    return vao;
}

/*
 * Load and bind texture image.
 */
static unsigned int init_texture(const std::string& path)
{
    int texture_width = 0;
    int texture_height = 0;
    int texture_bpp = 0;

    stbi_set_flip_vertically_on_load(1);

    unsigned char* texture_data = stbi_load(path.c_str(),
        &texture_width,
        &texture_height,
        &texture_bpp,
        4);

    if (texture_data == nullptr)
    {
        std::cerr << "Failed to load texture." << std::endl;
        return 0;
    }

    unsigned int texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);

    /*
     * Texture wrapping and filtering.
     * Required.
     */
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    glTexImage2D(GL_TEXTURE_2D,
        0,
        GL_RGBA8,
        texture_width,
        texture_height,
        0,
        GL_RGBA,
        GL_UNSIGNED_BYTE,
        texture_data);

    glGenerateMipmap(GL_TEXTURE_2D);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);

    stbi_image_free(texture_data);
    return texture;
}

/*
 * Create a white fallback texture for meshes without an image.
 */
static unsigned int create_white_texture(void)
{
    const unsigned char pixel[4] = { 255, 255, 255, 255 };
    unsigned int texture = 0;

    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0,
        GL_RGBA, GL_UNSIGNED_BYTE, pixel);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    return texture;
}

/*
 * Create a fullscreen background quad and load its image.
 */
static bool init_background(void)
{
    const auto vertex_source = read_shader(
        "resources/shaders/background_v.glsl");
    const auto fragment_source = read_shader(
        "resources/shaders/background_f.glsl");

    if (!vertex_source.has_value() || !fragment_source.has_value())
    {
        std::cerr << "Failed to read background shaders." << std::endl;
        return false;
    }

    g_background_program = create_shader(
        vertex_source.value(), fragment_source.value());

    if (g_background_program == 0)
        return false;

    const float vertices[] =
    {
        // Position       // Texture coordinates
        -1.0f, -1.0f,     0.0f, 0.0f,
         1.0f, -1.0f,     1.0f, 0.0f,
         1.0f,  1.0f,     1.0f, 1.0f,

        -1.0f, -1.0f,     0.0f, 0.0f,
         1.0f,  1.0f,     1.0f, 1.0f,
        -1.0f,  1.0f,     0.0f, 1.0f
    };

    glGenVertexArrays(1, &g_background_vao);
    glGenBuffers(1, &g_background_vbo);

    glBindVertexArray(g_background_vao);
    glBindBuffer(GL_ARRAY_BUFFER, g_background_vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices,
        GL_STATIC_DRAW);

    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE,
        4 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE,
        4 * sizeof(float), (void*)(2 * sizeof(float)));
    glEnableVertexAttribArray(1);

    g_background_texture = init_texture(
        "resources/textures/background_forest.jpg");

    glBindVertexArray(0);

    return g_background_texture != 0;
}

/*
 * Draw the background before drawing the 3D model.
 */
static void render_background(void)
{
    if (g_background_program == 0 || g_background_texture == 0)
        return;

    glDisable(GL_DEPTH_TEST);

    glUseProgram(g_background_program);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, g_background_texture);

    const int texture_location =
        glGetUniformLocation(g_background_program, "tex");
    if (texture_location != -1)
        glUniform1i(texture_location, 0);

    glBindVertexArray(g_background_vao);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);

    glEnable(GL_DEPTH_TEST);
}

/*
 * Decode an embedded, compressed image from the GLB file.
 */
static unsigned int load_embedded_texture(const aiTexture* image)
{
    if (image == nullptr || image->mHeight != 0)
        return 0;

    int width = 0;
    int height = 0;
    int channels = 0;

    stbi_set_flip_vertically_on_load(1);
    unsigned char* pixels = stbi_load_from_memory(
        reinterpret_cast<const stbi_uc*>(image->pcData),
        static_cast<int>(image->mWidth),
        &width,
        &height,
        &channels,
        4);

    if (pixels == nullptr)
    {
        std::cerr << "Texture decode failed: "
            << stbi_failure_reason() << std::endl;
        return 0;
    }

    unsigned int texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0,
        GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    glGenerateMipmap(GL_TEXTURE_2D);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
        GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    stbi_image_free(pixels);
    return texture;
}

/*
 * Import the GLB file and upload all meshes to OpenGL.
 */
static bool load_joltik(const std::string& path)
{
    Assimp::Importer importer;
    const aiScene* scene = importer.ReadFile(path,
        aiProcess_Triangulate |
        aiProcess_GenSmoothNormals |
        aiProcess_JoinIdenticalVertices |
        aiProcess_PreTransformVertices);

    if (scene == nullptr || scene->mRootNode == nullptr)
    {
        std::cerr << "Assimp error: " << importer.GetErrorString()
            << std::endl;
        return false;
    }

    if (scene->mNumMeshes == 0)
    {
        std::cerr << "The model contains no meshes." << std::endl;
        return false;
    }

    glm::vec3 bounds_min(std::numeric_limits<float>::max());
    glm::vec3 bounds_max(std::numeric_limits<float>::lowest());

    for (unsigned int m = 0; m < scene->mNumMeshes; ++m)
    {
        const aiMesh* mesh = scene->mMeshes[m];
        std::vector<float> vertices;
        std::vector<unsigned int> indices;
        vertices.reserve(mesh->mNumVertices * 8);

        for (unsigned int i = 0; i < mesh->mNumVertices; ++i)
        {
            const aiVector3D& position = mesh->mVertices[i];
            aiVector3D normal(0.0f, 1.0f, 0.0f);
            aiVector3D tex_coord(0.0f, 0.0f, 0.0f);

            bounds_min.x = std::min(bounds_min.x, position.x);
            bounds_min.y = std::min(bounds_min.y, position.y);
            bounds_min.z = std::min(bounds_min.z, position.z);
            bounds_max.x = std::max(bounds_max.x, position.x);
            bounds_max.y = std::max(bounds_max.y, position.y);
            bounds_max.z = std::max(bounds_max.z, position.z);

            if (mesh->HasNormals())
                normal = mesh->mNormals[i];
            if (mesh->HasTextureCoords(0))
                tex_coord = mesh->mTextureCoords[0][i];

            vertices.insert(vertices.end(), {
                position.x, position.y, position.z,
                normal.x, normal.y, normal.z,
                tex_coord.x, tex_coord.y
                });
        }

        for (unsigned int f = 0; f < mesh->mNumFaces; ++f)
        {
            const aiFace& face = mesh->mFaces[f];
            for (unsigned int j = 0; j < face.mNumIndices; ++j)
                indices.push_back(face.mIndices[j]);
        }

        ModelMesh gpu_mesh;
        glGenVertexArrays(1, &gpu_mesh.vao);
        glGenBuffers(1, &gpu_mesh.vbo);
        glGenBuffers(1, &gpu_mesh.ebo);
        glBindVertexArray(gpu_mesh.vao);

        glBindBuffer(GL_ARRAY_BUFFER, gpu_mesh.vbo);
        glBufferData(GL_ARRAY_BUFFER,
            static_cast<GLsizeiptr>(vertices.size() * sizeof(float)),
            vertices.data(), GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gpu_mesh.ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER,
            static_cast<GLsizeiptr>(indices.size() * sizeof(unsigned int)),
            indices.data(), GL_STATIC_DRAW);

        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE,
            8 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE,
            8 * sizeof(float), (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE,
            8 * sizeof(float), (void*)(6 * sizeof(float)));
        glEnableVertexAttribArray(2);

        gpu_mesh.index_count = static_cast<unsigned int>(indices.size());
        gpu_mesh.texture = 0;

        if (mesh->mMaterialIndex < scene->mNumMaterials)
        {
            const aiMaterial* material =
                scene->mMaterials[mesh->mMaterialIndex];
            aiString texture_path;

            aiReturn result = material->GetTexture(
                aiTextureType_BASE_COLOR, 0, &texture_path);
            if (result != AI_SUCCESS)
            {
                result = material->GetTexture(
                    aiTextureType_DIFFUSE, 0, &texture_path);
            }

            if (result == AI_SUCCESS)
            {
                const std::string texture_name = texture_path.C_Str();
                if (!texture_name.empty() && texture_name[0] == '*')
                {
                    const unsigned int texture_index =
                        static_cast<unsigned int>(std::stoi(texture_name.substr(1)));
                    if (texture_index < scene->mNumTextures)
                    {
                        gpu_mesh.texture = load_embedded_texture(
                            scene->mTextures[texture_index]);
                    }
                }
            }
        }

        if (gpu_mesh.texture == 0)
            gpu_mesh.texture = g_white_texture;

        g_joltik_meshes.push_back(gpu_mesh);
    }

    const glm::vec3 center = (bounds_min + bounds_max) * 0.5f;
    const glm::vec3 dimensions = bounds_max - bounds_min;
    const float largest = std::max(dimensions.x,
        std::max(dimensions.y, dimensions.z));
    const float scale = largest > 0.0001f ? 2.0f / largest : 1.0f;

    g_model = glm::translate(glm::mat4(1.0f),
        glm::vec3(0.0f, -1.1f, 0.0f)) *
        glm::scale(glm::mat4(1.0f), glm::vec3(scale * 0.75f)) *
        glm::translate(glm::mat4(1.0f), -center);

    // Save the initial normalized transform for the R key.
    g_initial_model = g_model;

    glBindVertexArray(0);

    std::cout << "joltik loaded. Meshes: "
        << g_joltik_meshes.size() << std::endl;
    return !g_joltik_meshes.empty();
}

/*
 * Shader setup.
 */
static unsigned int init_program(const std::string& vertex_path,
    const std::string& fragment_path)
{
    const auto vertex_source = read_shader(vertex_path);
    const auto fragment_source = read_shader(fragment_path);
    if (vertex_source.has_value() == false ||
        fragment_source.has_value() == false)
    {
        std::cerr << "Failed to read shaders." << std::endl;
        return 0;
    }

    unsigned int program = create_shader(vertex_source.value(),
        fragment_source.value());

    return program;
}

/*
 * Init scene.
 */
static void init(void)
{
    /*
     * Enable z-buffer and multisampling.
     */
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_MULTISAMPLE);

    /*
     * Blending. For transparency.
     */
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_BLEND);

    g_white_texture = create_white_texture();

    std::cout << "Data init check:" << std::endl;
    if (gl_print_error() != 0)
        return;

    unsigned int program = init_program("resources/shaders/tex_v.glsl",
        "resources/shaders/tex_f.glsl");

    if (program == 0)
    {
        std::cerr << "Failed to compile shaders." << std::endl;
        return;
    }

    glUseProgram(program);
    g_program = program;

    /*
     * Set PVM matrix.
     */
    set_model(program);
    set_view(program);
    set_projection(program);

    /*
     * Set light parameters.
     */
    set_light_pos(program);
    set_light_color(program);

    /* The sampler name is "tex" in resources/shaders/tex_f.glsl. */
    const int texture_location = get_uniform_location(program, "tex");
    if (texture_location != -1)
        glUniform1i(texture_location, 0);

    if (!init_background())
        std::cerr << "Could not initialize the forest background." << std::endl;

    if (!load_joltik("resources/models/joltik.glb"))
    {
        std::cerr << "Could not load resources/models/joltik.glb"
            << std::endl;
    }
}

static glm::mat4 get_animated_model(void)
{
    glm::mat4 animated_model = g_model;
    const double now = glfwGetTime();

    if (g_jumping)
    {
        const float progress = static_cast<float>(
            (now - g_jump_start) / jump_duration);

        if (progress >= 1.0f)
        {
            g_jumping = false;
        }
        else
        {
            const float height = jump_height *
                std::sin(glm::pi<float>() * progress);
            animated_model = glm::translate(glm::mat4(1.0f),
                glm::vec3(0.0f, height, 0.0f)) * animated_model;
        }
    }

    if (g_rolling)
    {
        const float progress = static_cast<float>(
            (now - g_roll_start) / roll_duration);

        if (progress >= 1.0f)
        {
            g_rolling = false;
        }
        else
        {
            const float angle = glm::two_pi<float>() * progress;
            const glm::vec3 pivot = glm::vec3(g_model[3]);
            animated_model =
                glm::translate(glm::mat4(1.0f), pivot) *
                glm::rotate(glm::mat4(1.0f), angle,
                    glm::vec3(1.0f, 0.0f, 0.0f)) *
                glm::translate(glm::mat4(1.0f), -pivot) *
                animated_model;
        }
    }

    return animated_model;
}

/*
 * Draw function.
 */
static void render(void)
{
    if (g_program == 0)
        return;

    render_background();

    glUseProgram(g_program);
    set_matrix(g_program, get_animated_model(), "u_model");
    glActiveTexture(GL_TEXTURE0);

    for (const ModelMesh& mesh : g_joltik_meshes)
    {
        glBindVertexArray(mesh.vao);
        glBindTexture(GL_TEXTURE_2D, mesh.texture);
        glDrawElements(GL_TRIANGLES,
            static_cast<GLsizei>(mesh.index_count),
            GL_UNSIGNED_INT, nullptr);
    }

    glBindVertexArray(0);
}

/*
 * Create window and begin drawing.
 */
static void run(void)
{
    GLFWwindow* window = init_window();
    if (window == nullptr)
        std::exit(1);

    cg::init_ImGui(window);
    init();

    /*
     * Main loop.
     * Runs every frame.
     */
    while (glfwWindowShouldClose(window) == 0)
    {
        glfwPollEvents();

        cg::render_ImGui();

        clear();

        render();

        cg::display_ImGui();

        glfwSwapBuffers(window);
    }

    /*
     * Cleanup.
     */
    cg::cleanup_ImGui();
    cleanup_window(window);
}

int main(void)
{
    /*
     * Keep main function brief.
     */
    run();
}
