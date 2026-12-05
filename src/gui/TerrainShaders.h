/**
 * @file TerrainShaders.h
 * @brief GLSL 3.3 sources for the sky, terrain and water passes.
 *
 * The terrain heightmap is also bound as a float texture (uHeight) so the
 * fragment shaders can ray-march sun shadows, estimate ambient occlusion and
 * measure water depth per pixel.
 */

#ifndef TERRAINSHADERS_H
#define TERRAINSHADERS_H

namespace shaders {

/// Helpers shared by the terrain and water fragment shaders.
#define TERRAIN_SHADER_COMMON R"(
uniform sampler2D uHeight;  // world-space Z per grid cell
uniform vec2 uHalf;         // half extent of the grid in world units
uniform vec2 uGrid;         // grid size in cells
uniform vec3 uSunDir;
uniform vec3 uCamPos;
uniform vec3 uFogColor;
uniform vec3 uZenithColor;

vec2 toUv(vec2 p) {
    vec2 t = vec2((p.x + uHalf.x) / (2.0 * uHalf.x), (uHalf.y - p.y) / (2.0 * uHalf.y));
    return (t * (uGrid - 1.0) + 0.5) / uGrid;  // grid points sit on texel centres
}

float heightAt(vec2 p) { return texture(uHeight, toUv(p)).r; }

float hash(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float valueNoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), u.x),
               mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), u.x), u.y);
}

float fbm(vec2 p) {
    float sum = 0.0, amp = 0.5;
    for (int i = 0; i < 5; ++i) {
        sum += amp * valueNoise(p);
        p = mat2(1.6, 1.2, -1.2, 1.6) * p;
        amp *= 0.5;
    }
    return sum;
}

// Soft shadow: march toward the sun over the heightmap
float sunShadow(vec3 p) {
    float cell = 2.0 * uHalf.x / uGrid.x;
    float t = cell * 1.5, res = 1.0;
    for (int i = 0; i < 72; ++i) {
        vec3 q = p + uSunDir * t;
        if (abs(q.x) > uHalf.x || abs(q.y) > uHalf.y) break;
        float h = heightAt(q.xy);
        res = min(res, 10.0 * (q.z - h) / t);
        if (res < 0.0) break;
        t += cell * (1.0 + 0.06 * float(i));
    }
    return clamp(res, 0.0, 1.0);
}

// Cheap ambient occlusion from how far the point sits below its surroundings
float ambientOcclusion(vec3 p) {
    float cell = 2.0 * uHalf.x / uGrid.x;
    float occ = 0.0;
    for (int ring = 1; ring <= 3; ++ring) {
        float r = cell * 4.0 * float(ring);
        float mean = 0.25 * (heightAt(p.xy + vec2(r, 0)) + heightAt(p.xy - vec2(r, 0)) +
                             heightAt(p.xy + vec2(0, r)) + heightAt(p.xy - vec2(0, r)));
        occ += max(mean - p.z, 0.0) / r;
    }
    return clamp(1.0 - 0.35 * occ, 0.35, 1.0);
}

vec3 applyFog(vec3 color, vec3 world) {
    float dist = length(world - uCamPos);
    float fog = 1.0 - exp(-0.012 * dist * dist);
    return mix(color, uFogColor, clamp(fog, 0.0, 1.0));
}

// Filmic tone map + gamma
vec3 finish(vec3 c) {
    c = (c * (2.51 * c + 0.03)) / (c * (2.43 * c + 0.59) + 0.14);
    return pow(clamp(c, 0.0, 1.0), vec3(1.0 / 2.2));
}
)"

constexpr const char* kSkyVertex = R"(
#version 330 core
out vec2 vNdc;
void main() {
    // Full-screen triangle without vertex buffers
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2) * 2.0 - 1.0;
    vNdc = p;
    gl_Position = vec4(p, 1.0, 1.0);
}
)";

constexpr const char* kSkyFragment = R"(
#version 330 core
in vec2 vNdc;
uniform mat4 uInvViewProj;
uniform vec3 uSunDir;
uniform vec3 uFogColor;
uniform vec3 uZenithColor;
out vec4 fragColor;
void main() {
    vec4 a = uInvViewProj * vec4(vNdc, -1.0, 1.0);
    vec4 b = uInvViewProj * vec4(vNdc, 1.0, 1.0);
    vec3 dir = normalize(b.xyz / b.w - a.xyz / a.w);
    float up = clamp(dir.z, 0.0, 1.0);
    vec3 color = mix(uFogColor, uZenithColor, pow(up, 0.5));
    float sun = max(dot(dir, uSunDir), 0.0);
    color += vec3(1.0, 0.85, 0.6) * (pow(sun, 8.0) * 0.25 + pow(sun, 600.0) * 4.0);
    fragColor = vec4(pow(color, vec3(1.0 / 2.2)), 1.0);
}
)";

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

constexpr const char* kTerrainFragment = "#version 330 core\n" TERRAIN_SHADER_COMMON R"(
in vec3 vWorld;
in vec3 vNormal;
uniform float uSeaZ;
uniform float uMaxZ;
out vec4 fragColor;

void main() {
    vec2 p = vWorld.xy;
    float t = clamp((vWorld.z - uSeaZ) / max(uMaxZ - uSeaZ, 1e-4), 0.0, 1.0);
    float n1 = fbm(p * 18.0);          // large patches (meadows, scree fields)
    float n2 = fbm(p * 140.0);         // fine grain

    // Micro relief: perturb the normal with noise, stronger on steep rock
    vec3 n = normalize(vNormal);
    float slope0 = 1.0 - n.z;
    float e = 0.002;
    vec2 grad = vec2(fbm((p + vec2(e, 0)) * 90.0) - fbm((p - vec2(e, 0)) * 90.0),
                     fbm((p + vec2(0, e)) * 90.0) - fbm((p - vec2(0, e)) * 90.0)) / (2.0 * e);
    n = normalize(n - vec3(grad * mix(0.0006, 0.0025, smoothstep(0.1, 0.4, slope0)), 0.0));
    float slope = 1.0 - n.z;

    vec3 sand    = vec3(0.76, 0.70, 0.52);
    vec3 wetSand = vec3(0.46, 0.42, 0.33);
    vec3 grass   = mix(vec3(0.20, 0.40, 0.13), vec3(0.36, 0.48, 0.18), n1);
    vec3 forest  = mix(vec3(0.09, 0.24, 0.10), vec3(0.15, 0.30, 0.12), n2);
    vec3 rock    = mix(vec3(0.33, 0.30, 0.27), vec3(0.50, 0.46, 0.41), n1);
    // Sedimentary strata on cliffs, wobbling with the noise
    float strata = 0.5 + 0.5 * sin(vWorld.z * 140.0 + n1 * 6.0);
    rock *= mix(0.82, 1.08, strata);
    vec3 snow = vec3(0.95, 0.96, 1.0);

    float jitter = (n1 - 0.5) * 0.12;
    vec3 albedo = mix(wetSand, sand, smoothstep(0.0, 0.012, t));
    albedo = mix(albedo, grass, smoothstep(0.02, 0.06, t + jitter * 0.3));
    albedo = mix(albedo, forest, smoothstep(0.14, 0.36, t + jitter) * (1.0 - smoothstep(0.5, 0.62, t)));
    albedo = mix(albedo, rock, smoothstep(0.48, 0.70, t + jitter));
    albedo = mix(albedo, rock, smoothstep(0.16, 0.32, slope + jitter * 0.5));
    float snowCover = smoothstep(0.60, 0.74, t + jitter) * (1.0 - smoothstep(0.22, 0.42, slope));
    albedo = mix(albedo, snow, snowCover);
    albedo *= mix(0.88, 1.08, n2);

    float shadow = sunShadow(vWorld + vec3(0.0, 0.0, 0.002));
    float ao = ambientOcclusion(vWorld);
    float diffuse = max(dot(n, uSunDir), 0.0) * shadow;
    vec3 viewDir = normalize(uCamPos - vWorld);
    float spec = pow(max(dot(reflect(-uSunDir, n), viewDir), 0.0), 40.0) * snowCover * shadow;

    vec3 sunColor = vec3(1.0, 0.93, 0.80) * 1.9;
    vec3 skyColor = uZenithColor * (0.55 + 0.45 * n.z);
    vec3 bounce = vec3(0.35, 0.30, 0.22) * (1.0 - n.z) * 0.25;
    vec3 color = albedo * (diffuse * sunColor + (skyColor * 0.75 + bounce) * ao) + spec * 0.4;

    fragColor = vec4(finish(applyFog(color, vWorld)), 1.0);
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

constexpr const char* kWaterFragment = "#version 330 core\n" TERRAIN_SHADER_COMMON R"(
in vec3 vWorld;
out vec4 fragColor;

void main() {
    vec2 p = vWorld.xy;
    float depth = max(vWorld.z - heightAt(p), 0.0);
    float depthT = 1.0 - exp(-depth * 40.0);

    // Ripples from noise slopes
    float e = 0.003;
    vec2 grad = vec2(fbm((p + vec2(e, 0)) * 60.0) - fbm((p - vec2(e, 0)) * 60.0),
                     fbm((p + vec2(0, e)) * 60.0) - fbm((p - vec2(0, e)) * 60.0)) / (2.0 * e);
    vec3 n = normalize(vec3(-grad * 0.004, 1.0));

    vec3 viewDir = normalize(uCamPos - vWorld);
    float fresnel = 0.02 + 0.98 * pow(1.0 - max(dot(viewDir, n), 0.0), 5.0);
    vec3 shallow = vec3(0.10, 0.45, 0.48);
    vec3 deep = vec3(0.01, 0.07, 0.17);
    vec3 body = mix(shallow, deep, depthT);
    vec3 reflected = mix(uFogColor, uZenithColor, 0.5);
    vec3 color = mix(body, reflected, fresnel);

    float shadow = sunShadow(vWorld + vec3(0.0, 0.0, 0.002));
    float spec = pow(max(dot(reflect(-uSunDir, n), viewDir), 0.0), 250.0);
    color += vec3(1.0, 0.92, 0.78) * spec * 3.0 * shadow;

    // Foam where the water meets the shore
    float foam = (1.0 - smoothstep(0.0, 0.006, depth)) * (0.6 + 0.4 * fbm(p * 200.0));
    color = mix(color, vec3(0.92), foam * 0.8);

    float alpha = clamp(mix(0.35, 0.96, depthT) + fresnel * 0.3 + foam, 0.0, 1.0);
    fragColor = vec4(finish(applyFog(color, vWorld)), alpha);
}
)";

constexpr const char* kDecorVertex = R"(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec3 aColor;
layout(location = 3) in float aTint;
layout(location = 4) in vec4 iPosYaw;      // per instance: x, y, z, yaw
layout(location = 5) in vec4 iScaleColor;  // per instance: scale, r, g, b
uniform mat4 uViewProj;
out vec3 vWorld;
out vec3 vNormal;
out vec3 vColor;
void main() {
    float c = cos(iPosYaw.w), s = sin(iPosYaw.w);
    mat2 rot = mat2(c, s, -s, c);
    vec3 p = aPos * iScaleColor.x;
    p.xy = rot * p.xy;
    vec3 n = aNormal;
    n.xy = rot * n.xy;
    vWorld = p + iPosYaw.xyz - vec3(0.0, 0.0, 0.0008);  // sink slightly so slopes don't show gaps
    vNormal = n;
    vColor = mix(aColor, iScaleColor.yzw, aTint);
    gl_Position = uViewProj * vec4(vWorld, 1.0);
}
)";

constexpr const char* kDecorFragment = "#version 330 core\n" TERRAIN_SHADER_COMMON R"(
in vec3 vWorld;
in vec3 vNormal;
in vec3 vColor;
out vec4 fragColor;
void main() {
    vec3 n = normalize(vNormal);
    float shadow = sunShadow(vWorld + vec3(0.0, 0.0, 0.003));
    float diffuse = max(dot(n, uSunDir), 0.0) * shadow;
    vec3 sky = uZenithColor * (0.6 + 0.4 * n.z);
    vec3 color = vColor * (diffuse * vec3(1.0, 0.93, 0.80) * 1.9 + sky * 0.8);
    fragColor = vec4(finish(applyFog(color, vWorld)), 1.0);
}
)";

#undef TERRAIN_SHADER_COMMON

} // namespace shaders

#endif // TERRAINSHADERS_H
