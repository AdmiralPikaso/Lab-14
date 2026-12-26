#version 330 core

in VertexData
{
    vec2 uv;
    vec3 worldPosition;
    vec3 worldNormal;
} vertex;

layout(location = 0) out vec4 outColor;

struct DirectionalLight
{
    vec3 direction;
    float intensity;
};

struct LightSample
{
    vec3 toLight;
    vec3 radiance;
};

uniform sampler2D uAlbedo;
uniform DirectionalLight uDirectional;
uniform vec3 uCameraPosition;
uniform int uMaterialModel;

const int TOON = 0;
const int PHONG = 1;
const int MINNAERT = 2;

LightSample sampleDirectional()
{
    // direction points along the rays, while the models use a vector toward the source.
    vec3 daylight = vec3(1.0, 0.91, 0.76);
    return LightSample(normalize(-uDirectional.direction), daylight * uDirectional.intensity);
}

vec3 shadeToon(vec3 albedo, vec3 normal, LightSample light)
{
    float diffuse = max(dot(normal, light.toLight), 0.0);
    float band = 0.19 * step(0.10, diffuse)
               + 0.26 * step(0.40, diffuse)
               + 0.43 * step(0.72, diffuse);
    return albedo * light.radiance * band;
}

vec3 shadeMaterial(int model, vec3 albedo, vec3 normal, LightSample light)
{
    // Part 1 previews all props in Toon until the other material functions are connected.
    switch (model)
    {
    case PHONG:
    case MINNAERT:
    case TOON:
    default:
        return shadeToon(albedo, normal, light);
    }
}

vec3 linearToSrgb(vec3 color)
{
    vec3 clamped = clamp(color, vec3(0.0), vec3(1.0));
    return mix(1.055 * pow(clamped, vec3(1.0 / 2.4)) - 0.055,
               clamped * 12.92, lessThanEqual(clamped, vec3(0.0031308)));
}

void main()
{
    vec3 albedo = texture(uAlbedo, vertex.uv).rgb;
    vec3 normal = normalize(vertex.worldNormal);
    vec3 ambient = albedo * vec3(0.12, 0.15, 0.19);
    vec3 direct = shadeMaterial(uMaterialModel, albedo, normal, sampleDirectional());
    outColor = vec4(linearToSrgb(ambient + direct), 1.0);
}
