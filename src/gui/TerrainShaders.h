/**
 * @file TerrainShaders.h
 * @brief GLSL 3.3 sources for the terrain and water passes.
 */

#ifndef TERRAINSHADERS_H
#define TERRAINSHADERS_H

namespace shaders {

constexpr const char* kTerrainVertex = R"(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
uniform mat4 uViewProj;
out vec3 vWorld;
out vec3 vNormal;
void main() {
    vWorld = aPos;
    vNormal = aNormal;
    gl_Position = uViewProj * vec4(aPos, 1.0);
}
)";

constexpr const char* kTerrainFragment = R"(
#version 330 core
in vec3 vWorld;
in vec3 vNormal;
uniform vec3 uSunDir;
uniform vec3 uCamPos;
uniform vec3 uFogColor;
uniform float uSeaZ;
uniform float uMaxZ;
out vec4 fragColor;

void main() {
    vec3 n = normalize(vNormal);
    float slope = 1.0 - n.z;                                     // 0 = flat
    float t = clamp((vWorld.z - uSeaZ) / max(uMaxZ - uSeaZ, 1e-4), 0.0, 1.0);

    vec3 sand   = vec3(0.78, 0.72, 0.52);
    vec3 grass  = vec3(0.24, 0.45, 0.17);
    vec3 forest = vec3(0.13, 0.30, 0.12);
    vec3 rock   = vec3(0.40, 0.36, 0.32);
    vec3 snow   = vec3(0.94, 0.95, 0.98);

    vec3 albedo = mix(sand, grass, smoothstep(0.01, 0.05, t));
    albedo = mix(albedo, forest, smoothstep(0.15, 0.40, t));
    albedo = mix(albedo, rock, smoothstep(0.45, 0.70, t));
    albedo = mix(albedo, rock, smoothstep(0.18, 0.35, slope));   // cliffs are bare rock
    float snowCover = smoothstep(0.62, 0.78, t) * (1.0 - smoothstep(0.25, 0.45, slope));
    albedo = mix(albedo, snow, snowCover);

    float diffuse = max(dot(n, uSunDir), 0.0);
    float skyLight = 0.5 + 0.5 * n.z;
    vec3 color = albedo * (0.95 * diffuse * vec3(1.0, 0.96, 0.88) + 0.32 * skyLight * vec3(0.65, 0.75, 0.95));

    float dist = length(vWorld - uCamPos);
    float fog = 1.0 - exp(-0.035 * dist * dist);
    color = mix(color, uFogColor, clamp(fog, 0.0, 1.0));
    fragColor = vec4(pow(color, vec3(1.0 / 2.2)), 1.0);
}
)";

constexpr const char* kWaterVertex = R"(
#version 330 core
layout(location = 0) in vec3 aPos;
uniform mat4 uViewProj;
out vec3 vWorld;
void main() {
    vWorld = aPos;
    gl_Position = uViewProj * vec4(aPos, 1.0);
}
)";

constexpr const char* kWaterFragment = R"(
#version 330 core
in vec3 vWorld;
uniform vec3 uSunDir;
uniform vec3 uCamPos;
uniform vec3 uFogColor;
out vec4 fragColor;

void main() {
    vec3 n = vec3(0.0, 0.0, 1.0);
    vec3 viewDir = normalize(uCamPos - vWorld);
    float fresnel = pow(1.0 - max(dot(viewDir, n), 0.0), 3.0);
    vec3 deep = vec3(0.03, 0.15, 0.30);
    vec3 sky = vec3(0.55, 0.70, 0.90);
    vec3 color = mix(deep, sky, fresnel);
    float spec = pow(max(dot(reflect(-uSunDir, n), viewDir), 0.0), 120.0);
    color += vec3(1.0, 0.95, 0.85) * spec;

    float dist = length(vWorld - uCamPos);
    color = mix(color, uFogColor, clamp(1.0 - exp(-0.035 * dist * dist), 0.0, 1.0));
    fragColor = vec4(pow(color, vec3(1.0 / 2.2)), mix(0.78, 0.95, fresnel));
}
)";

} // namespace shaders

#endif // TERRAINSHADERS_H
