#version 450

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inUV;

layout(location = 0) out vec3 fragWorldPos;
layout(location = 1) out vec3 fragWorldNormal;
layout(location = 2) out vec2 fragUV;

layout(set = 0, binding = 0) uniform GlobalUbo {
    mat4 view;
    mat4 projection;
    vec4 ambientLightColor;       // rgb, intensity in a
    vec3 directionalLightDir;
    float pad0;
    vec4 directionalLightColor;   // rgb, intensity in a
    vec3 pointLightPosition;
    float pad1;
    vec4 pointLightColor;         // rgb, intensity in a
} ubo;

layout(push_constant) uniform Push {
    mat4 modelMatrix;
    mat4 normalMatrix;
} push;

void main() {
    vec4 worldPos = push.modelMatrix * vec4(inPosition, 1.0);
    gl_Position = ubo.projection * ubo.view * worldPos;

    fragWorldPos = worldPos.xyz;
    fragWorldNormal = normalize(mat3(push.normalMatrix) * inNormal);
    fragUV = inUV;
}
