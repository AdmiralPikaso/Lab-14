#version 330 core

layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec2 aTexcoord;
layout(location = 2) in vec3 aNormal;

uniform mat4 uModel;
uniform mat3 uNormalMatrix;
uniform mat4 uViewProjection;

out VertexData
{
    vec2 uv;
    vec3 worldPosition;
    vec3 worldNormal;
} vertex;

void main()
{
    vec4 worldPosition = uModel * vec4(aPosition, 1.0);
    vertex.uv = aTexcoord;
    vertex.worldPosition = worldPosition.xyz;
    vertex.worldNormal = uNormalMatrix * aNormal;
    gl_Position = uViewProjection * worldPosition;
}
