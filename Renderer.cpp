#include "Renderer.h"
#include "ModelAssets.h"

#include <fstream>
#include <iterator>
#include <limits>

namespace lab14
{
namespace
{
struct Prop
{
    const char* name;
    Vec3 position;
    float yaw;
    LightingModel material;
    float toonDiffuseMix = 0.0f;
};

constexpr Prop props[] = {
    {"bench",   { 0.00f, 0.0f,  0.00f},   0.0f, LightingModel::Toon},
    {"case",    {-2.15f, 0.0f, -0.83f},   9.0f, LightingModel::Toon, 0.70f},
    {"thermos", {-0.33f, 0.0f, -0.91f},  12.0f, LightingModel::Phong},
    {"lantern", { 1.67f, 0.0f, -0.95f}, -18.0f, LightingModel::Toon},
    {"pouch",   {-1.08f, 0.0f,  0.93f}, -17.0f, LightingModel::Minnaert},
    {"mug",     { 0.85f, 0.0f,  0.92f},  12.0f, LightingModel::Phong},
};

GLuint compile(const OpenGL& gl, GLenum stage, const std::filesystem::path& path)
{
    std::ifstream input(path, std::ios::binary);
    if (!input)
        throw std::runtime_error("Cannot open shader " + path.filename().string());
    const std::string source(std::istreambuf_iterator<char>{input}, {});
    const char* text = source.c_str();
    const GLuint shader = gl.CreateShader(stage);
    gl.ShaderSource(shader, 1, &text, nullptr);
    gl.CompileShader(shader);

    GLint success = GL_FALSE;
    gl.GetShaderiv(shader, compileStatus, &success);
    if (!success)
    {
        GLint length = 0;
        gl.GetShaderiv(shader, infoLogLength, &length);
        std::string log(length > 0 ? length : 1, '\0');
        gl.GetShaderInfoLog(shader, static_cast<GLsizei>(log.size()), nullptr, log.data());
        gl.DeleteShader(shader);
        throw std::runtime_error(path.filename().string() + ": " + log);
    }
    return shader;
}

GLuint makeProgram(const OpenGL& gl, const std::filesystem::path& shaders)
{
    const GLuint vertex = compile(gl, vertexShader, shaders / "scene.vert");
    GLuint fragment = 0;
    try
    {
        fragment = compile(gl, fragmentShader, shaders / "scene.frag");
    }
    catch (...)
    {
        gl.DeleteShader(vertex);
        throw;
    }

    const GLuint program = gl.CreateProgram();
    gl.AttachShader(program, vertex);
    gl.AttachShader(program, fragment);
    gl.LinkProgram(program);
    gl.DeleteShader(vertex);
    gl.DeleteShader(fragment);

    GLint success = GL_FALSE;
    gl.GetProgramiv(program, linkStatus, &success);
    if (!success)
    {
        GLint length = 0;
        gl.GetProgramiv(program, infoLogLength, &length);
        std::string log(length > 0 ? length : 1, '\0');
        gl.GetProgramInfoLog(program, static_cast<GLsizei>(log.size()), nullptr, log.data());
        gl.DeleteProgram(program);
        throw std::runtime_error("Cannot link scene shaders: " + log);
    }
    return program;
}
}

Renderer::~Renderer()
{
    for (const Mesh& mesh : meshes_)
    {
        gl_.DeleteVertexArrays(1, &mesh.vao);
        gl_.DeleteBuffers(1, &mesh.vbo);
        glDeleteTextures(1, &mesh.texture);
    }
    if (program_)
        gl_.DeleteProgram(program_);
}

void Renderer::load(const std::filesystem::path& directory)
{
    program_ = makeProgram(gl_, directory / "shaders");
    const auto uniform = [this](const char* name) { return gl_.GetUniformLocation(program_, name); };
    uniforms_ = {
        uniform("uModel"), uniform("uNormalMatrix"), uniform("uViewProjection"), uniform("uCameraPosition"),
        uniform("uDirectional.direction"), uniform("uDirectional.intensity"),
        uniform("uPoint.position"), uniform("uPoint.intensity"),
        uniform("uSpot.position"), uniform("uSpot.direction"), uniform("uSpot.intensity"), uniform("uSpot.coneAngle"),
        uniform("uMaterialModel"), uniform("uToonDiffuseMix"), uniform("uAlbedo")
    };
    gl_.UseProgram(program_);
    gl_.Uniform1i(uniforms_.albedo, 0);

    const auto assets = directory / "assets";
    meshes_.resize(std::size(props));
    for (std::size_t i = 0; i < meshes_.size(); ++i)
    {
        const std::string name = props[i].name;
        const ModelAsset asset = loadModel(assets / (name + ".obj"), assets / (name + ".png"));
        Mesh& mesh = meshes_[i];
        if (asset.vertices.size() > static_cast<std::size_t>(std::numeric_limits<GLsizei>::max()))
            throw std::runtime_error("Model has too many vertices: " + name);
        mesh.vertexCount = static_cast<GLsizei>(asset.vertices.size());

        gl_.GenVertexArrays(1, &mesh.vao);
        gl_.BindVertexArray(mesh.vao);
        gl_.GenBuffers(1, &mesh.vbo);
        gl_.BindBuffer(arrayBuffer, mesh.vbo);
        gl_.BufferData(arrayBuffer, static_cast<std::ptrdiff_t>(asset.vertices.size() * sizeof(Vertex)),
                       asset.vertices.data(), staticDraw);

        const auto attribute = [this](GLuint location, GLint components, std::size_t offset)
        {
            gl_.EnableVertexAttribArray(location);
            gl_.VertexAttribPointer(location, components, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                                    reinterpret_cast<const void*>(offset));
        };
        attribute(0, 3, offsetof(Vertex, position));
        attribute(1, 2, offsetof(Vertex, uv));
        attribute(2, 3, offsetof(Vertex, normal));

        glGenTextures(1, &mesh.texture);
        glBindTexture(GL_TEXTURE_2D, mesh.texture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexImage2D(GL_TEXTURE_2D, 0, srgb8Alpha8, static_cast<GLsizei>(asset.texture.width),
                     static_cast<GLsizei>(asset.texture.height), 0, GL_RGBA, GL_UNSIGNED_BYTE,
                     asset.texture.pixels.data());
        gl_.GenerateMipmap(GL_TEXTURE_2D);

        if (glGetError() != GL_NO_ERROR)
            throw std::runtime_error("OpenGL could not upload " + name);
    }
    gl_.BindVertexArray(0);
    glEnable(GL_DEPTH_TEST);
    glClearColor(0.102f, 0.135f, 0.163f, 1.0f);
}

void Renderer::draw(int width, int height, const Camera& camera, const DirectionalLight& light,
                    const PointLight& point, const Spotlight& spot) const
{
    if (width <= 0 || height <= 0)
        return;

    glViewport(0, 0, width, height);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    gl_.UseProgram(program_);

    constexpr Vec3 target{0, 0.42f, 0};
    const Vec3 eye = target + sphericalDirection(camera.yaw, camera.pitch) * camera.distance;
    const auto viewProjection = multiply(perspective(36.0f, static_cast<float>(width) / height, 0.1f, 60.0f),
                                         lookAt(eye, target));
    gl_.UniformMatrix4fv(uniforms_.viewProjection, 1, GL_FALSE, viewProjection.data());
    gl_.Uniform3fv(uniforms_.cameraPosition, 1, eye.data());

    const Vec3 lightDirection = sphericalDirection(light.yaw, light.pitch) * -1.0f;
    gl_.Uniform3fv(uniforms_.directionalDirection, 1, lightDirection.data());
    gl_.Uniform1f(uniforms_.directionalIntensity, light.enabled ? light.intensity : 0.0f);
    gl_.Uniform3fv(uniforms_.pointPosition, 1, point.position.data());
    gl_.Uniform1f(uniforms_.pointIntensity, point.enabled ? point.intensity : 0.0f);
    const Vec3 spotDirection = sphericalDirection(spot.yaw, spot.pitch);
    gl_.Uniform3fv(uniforms_.spotPosition, 1, spot.position.data());
    gl_.Uniform3fv(uniforms_.spotDirection, 1, spotDirection.data());
    gl_.Uniform1f(uniforms_.spotIntensity, spot.enabled ? spot.intensity : 0.0f);
    gl_.Uniform1f(uniforms_.spotConeAngle, radians(spot.coneAngle));

    for (std::size_t i = 0; i < meshes_.size(); ++i)
    {
        const Prop& prop = props[i];
        const Mesh& mesh = meshes_[i];
        const Mat4 model = modelMatrix(prop.position, prop.yaw);
        const Mat3 normal = normalMatrix(model);
        gl_.UniformMatrix4fv(uniforms_.model, 1, GL_FALSE, model.data());
        gl_.UniformMatrix3fv(uniforms_.normal, 1, GL_FALSE, normal.data());
        gl_.Uniform1i(uniforms_.materialModel, static_cast<int>(prop.material));
        gl_.Uniform1f(uniforms_.toonDiffuseMix, prop.toonDiffuseMix);
        glBindTexture(GL_TEXTURE_2D, mesh.texture);
        gl_.BindVertexArray(mesh.vao);
        glDrawArrays(GL_TRIANGLES, 0, mesh.vertexCount);
    }
}
}
