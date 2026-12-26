#pragma once

#include "OpenGL.h"
#include "SceneMath.h"

#include <filesystem>
#include <vector>

namespace lab14
{
enum class LightingModel : int { Toon, Phong, Minnaert };

struct Camera
{
    float yaw = 21.0f;
    float pitch = 28.0f;
    float distance = 10.4f;
};

struct DirectionalLight
{
    float yaw = -36.0f;
    float pitch = 55.0f;
    float intensity = 1.0f;
    bool enabled = true;
};

struct PointLight
{
    Vec3 position{1.5f, 0.8f, 0.1f};
    float intensity = 1.0f;
    bool enabled = true;
};

struct Spotlight
{
    Vec3 position{-2.6f, 3.2f, 2.5f};
    // Direction from the source toward the lit area: starts aimed at the pouch (-1.08, 0.20, 0.93).
    float yaw = 135.93f;
    float pitch = -53.93f;
    float intensity = 1.0f;
    float coneAngle = 32.0f; // Full cone angle in degrees.
    bool enabled = true;
};

class Renderer
{
public:
    Renderer() = default;
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;
    ~Renderer();

    void load(const std::filesystem::path& directory);
    void draw(int width, int height, const Camera& camera, const DirectionalLight& light,
              const PointLight& point, const Spotlight& spot) const;

private:
    struct Mesh
    {
        GLuint vao = 0;
        GLuint vbo = 0;
        GLuint texture = 0;
        GLsizei vertexCount = 0;
    };

    struct Uniforms
    {
        GLint model, normal, viewProjection, cameraPosition, directionalDirection, directionalIntensity;
        GLint pointPosition, pointIntensity, spotPosition, spotDirection, spotIntensity, spotConeAngle;
        GLint materialModel, toonDiffuseMix, albedo;
    };

    OpenGL gl_;
    GLuint program_ = 0;
    Uniforms uniforms_{};
    std::vector<Mesh> meshes_;
};
}
