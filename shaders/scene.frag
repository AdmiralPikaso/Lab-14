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

struct PointLight
{
    vec3 position;
    float intensity;
};

struct LightSample
{
    vec3 toLight;
    vec3 radiance;
};

uniform sampler2D uAlbedo;
uniform DirectionalLight uDirectional;
uniform PointLight uPoint;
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

LightSample samplePoint()
{
    vec3 offset = uPoint.position - vertex.worldPosition;
    float d = length(offset);
    float attenuation = 1.0 / (1.0 + 0.22 * d + 0.20 * d * d);
    vec3 color = vec3(1.0, 0.70, 0.40);
    return LightSample(offset / max(d, 0.0001), color * uPoint.intensity * attenuation);
}

vec3 shadeToon(vec3 albedo, vec3 normal, LightSample light)
{
    float diffuse = max(dot(normal, light.toLight), 0.0);
    float band = 0.19 * step(0.10, diffuse)
               + 0.26 * step(0.40, diffuse)
               + 0.43 * step(0.72, diffuse);
    return albedo * light.radiance * band;
}

vec3 shadePhong(vec3 albedo, vec3 normal, LightSample light)
{
    float diffuse = max(dot(normal, light.toLight), 0.0);
    if (diffuse == 0.0)
        return vec3(0.0);

    vec3 viewDir = normalize(uCameraPosition - vertex.worldPosition);
    vec3 reflected = reflect(-light.toLight, normal);
    const float shininess = 32.0;
    float specular = pow(max(dot(reflected, viewDir), 0.0), shininess);
    return light.radiance * (albedo * diffuse + 0.65 * specular);
}

vec3 shadeMaterial(int model, vec3 albedo, vec3 normal, LightSample light)
{
    switch (model)
    {
    case PHONG:
        return shadePhong(albedo, normal, light);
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
    direct += shadeMaterial(uMaterialModel, albedo, normal, samplePoint());
    outColor = vec4(linearToSrgb(ambient + direct), 1.0);
}
