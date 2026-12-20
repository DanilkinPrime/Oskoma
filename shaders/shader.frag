#version 450

layout(location = 0) in vec3 fragWorldPos;
layout(location = 1) in vec3 fragWorldNormal;
layout(location = 2) in vec2 fragUV;

layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 0) uniform GlobalUbo {
    mat4 view;
    mat4 projection;
    vec4 ambientLightColor;
    vec3 directionalLightDir;
    float pad0;
    vec4 directionalLightColor;
    vec3 pointLightPosition;
    float pad1;
    vec4 pointLightColor;
} ubo;

layout(set = 1, binding = 0) uniform sampler2D texSampler;

void main() {
    vec4 texColor = texture(texSampler, fragUV);

    vec3 normal = normalize(fragWorldNormal);

    // Ambient term.
    vec3 ambient = ubo.ambientLightColor.rgb * ubo.ambientLightColor.a;

    // Directional light (sun-like, parallel rays).
    vec3 dirToLight = normalize(-ubo.directionalLightDir);
    float dirDiffuse = max(dot(normal, dirToLight), 0.0);
    vec3 directional = ubo.directionalLightColor.rgb * ubo.directionalLightColor.a * dirDiffuse;

    // Point light with inverse-square falloff.
    vec3 toPoint = ubo.pointLightPosition - fragWorldPos;
    float distSquared = dot(toPoint, toPoint);
    vec3 dirToPoint = normalize(toPoint);
    float pointDiffuse = max(dot(normal, dirToPoint), 0.0);
    float attenuation = 1.0 / max(distSquared, 0.01);
    vec3 point = ubo.pointLightColor.rgb * ubo.pointLightColor.a * pointDiffuse * attenuation;

    vec3 lighting = ambient + directional + point;
    outColor = vec4(lighting * texColor.rgb, texColor.a);
}
