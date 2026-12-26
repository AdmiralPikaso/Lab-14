#pragma once

#include <array>
#include <cmath>

namespace lab14
{
using Vec3 = std::array<float, 3>;
using Mat3 = std::array<float, 9>;
using Mat4 = std::array<float, 16>;

inline constexpr float radians(float degrees)
{
    return degrees * (3.14159265359f / 180.0f);
}

inline Vec3 operator+(const Vec3& a, const Vec3& b)
{
    return {a[0] + b[0], a[1] + b[1], a[2] + b[2]};
}

inline Vec3 operator-(const Vec3& a, const Vec3& b)
{
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}

inline Vec3 operator*(const Vec3& v, float scale)
{
    return {v[0] * scale, v[1] * scale, v[2] * scale};
}

inline float dot(const Vec3& a, const Vec3& b)
{
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

inline Vec3 cross(const Vec3& a, const Vec3& b)
{
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}

inline Vec3 unit(const Vec3& v)
{
    return v * (1.0f / std::sqrt(dot(v, v)));
}

inline Vec3 sphericalDirection(float yaw, float pitch)
{
    const float azimuth = radians(yaw);
    const float elevation = radians(pitch);
    return {std::cos(elevation) * std::sin(azimuth), std::sin(elevation),
            std::cos(elevation) * std::cos(azimuth)};
}

// Matrices are stored by column, as expected by OpenGL.
inline Mat4 multiply(const Mat4& left, const Mat4& right)
{
    Mat4 result{};
    for (int column = 0; column < 4; ++column)
        for (int row = 0; row < 4; ++row)
            for (int k = 0; k < 4; ++k)
                result[column * 4 + row] += left[k * 4 + row] * right[column * 4 + k];
    return result;
}

inline Mat4 perspective(float verticalFov, float aspect, float nearPlane, float farPlane)
{
    const float f = 1.0f / std::tan(radians(verticalFov) * 0.5f);
    const float depth = nearPlane - farPlane;
    return {f / aspect, 0, 0, 0, 0, f, 0, 0, 0, 0, (farPlane + nearPlane) / depth, -1,
            0, 0, 2 * farPlane * nearPlane / depth, 0};
}

inline Mat4 lookAt(const Vec3& eye, const Vec3& target)
{
    const Vec3 forward = unit(target - eye);
    const Vec3 right = unit(cross(forward, {0, 1, 0}));
    const Vec3 up = cross(right, forward);
    return {right[0], up[0], -forward[0], 0, right[1], up[1], -forward[1], 0,
            right[2], up[2], -forward[2], 0, -dot(right, eye), -dot(up, eye), dot(forward, eye), 1};
}

inline Mat4 modelMatrix(const Vec3& translation, float yaw)
{
    const float c = std::cos(radians(yaw));
    const float s = std::sin(radians(yaw));
    return {c, 0, -s, 0, 0, 1, 0, 0, s, 0, c, 0, translation[0], translation[1], translation[2], 1};
}

// Scene transforms use rotation and translation, so the rotation is its own inverse transpose.
inline Mat3 normalMatrix(const Mat4& model)
{
    return {model[0], model[1], model[2], model[4], model[5], model[6], model[8], model[9], model[10]};
}
}
