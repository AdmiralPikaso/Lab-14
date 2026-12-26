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

struct SpotLight
{
    vec3 position;
    vec3 direction; // Unit vector from the source toward the lit area.
    float intensity;
    float coneAngle; // Full cone angle in radians.
};

struct LightSample
{
    vec3 toLight;
    vec3 radiance;
};

uniform sampler2D uAlbedo;
uniform DirectionalLight uDirectional;
uniform PointLight uPoint;
uniform SpotLight uSpot;
uniform vec3 uCameraPosition;
uniform int uMaterialModel;
uniform float uToonDiffuseMix;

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

LightSample sampleSpot()
{
    vec3 offset = uSpot.position - vertex.worldPosition;
    float d = length(offset);
    vec3 toLight = offset / max(d, 0.0001);

    // The ray travels from the spotlight to the fragment, so it is -toLight.
    vec3 fromLight = -toLight;
    float cosTheta = dot(fromLight, normalize(uSpot.direction));
    float halfAngle = 0.5 * uSpot.coneAngle;
    float outerCos = cos(halfAngle);
    float innerCos = cos(0.8 * halfAngle);
    float coneMask = smoothstep(outerCos, innerCos, cosTheta);

    float attenuation = 1.0 / (1.0 + 0.22 * d + 0.20 * d * d);
    vec3 color = vec3(1.0, 0.95, 0.84);
    return LightSample(toLight, color * uSpot.intensity * attenuation * coneMask);
}

vec3 shadeToon(vec3 albedo, vec3 normal, LightSample light)
{
    float diffuse = max(dot(normal, light.toLight), 0.0);
    // Narrow transitions keep the flat bands and soften jumps on planar faces.
    const float transition = 0.06;
    const vec3 thresholds = vec3(0.10, 0.40, 0.72);
    vec3 bands = smoothstep(thresholds - vec3(transition), thresholds + vec3(transition), vec3(diffuse));
    float band = dot(vec3(0.19, 0.26, 0.43), bands);
    float brightness = mix(band, diffuse, uToonDiffuseMix);
    return albedo * light.radiance * brightness;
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

vec3 shadeMinnaert(vec3 albedo, vec3 normal, LightSample light)
{
    // Lecture 20, slides 37-39: d1 = max(N.L, 0)^(1+k), d2 = (1 + N.V)^(1-k).
    // The lecture shader uses the view ray from the eye to the surface, so
    // 1 - dot(N, viewRay) is written with the vector toward the viewer as 1 + dot(N, viewDir).
    const float k = 0.8;
    float diffuse = max(dot(normal, light.toLight), 0.0);
    if (diffuse == 0.0)
        return vec3(0.0);

    vec3 viewDir = normalize(uCameraPosition - vertex.worldPosition);
    float d1 = pow(diffuse, 1.0 + k);
    float d2 = pow(clamp(1.0 + dot(normal, viewDir), 0.0, 2.0), 1.0 - k);
    return light.radiance * albedo * d1 * d2;
}

vec3 shadeMaterial(int model, vec3 albedo, vec3 normal, LightSample light)
{
    switch (model)
    {
    case PHONG:
        return shadePhong(albedo, normal, light);
    case MINNAERT:
        return shadeMinnaert(albedo, normal, light);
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
    direct += shadeMaterial(uMaterialModel, albedo, normal, sampleSpot());
    outColor = vec4(linearToSrgb(ambient + direct), 1.0);
}
