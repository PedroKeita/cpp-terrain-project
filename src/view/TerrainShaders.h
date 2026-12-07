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
#define TERRAIN_SHADER_COMMON                                                                                          \
    R"(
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
    return clamp(1.0 - 0.5 * occ, 0.3, 1.0);
}

vec3 applyFog(vec3 color, vec3 world) {
    float dist = length(world - uCamPos);
    float fog = 1.0 - exp(-0.012 * dist * dist);
    return mix(color, uFogColor, clamp(fog, 0.0, 1.0));
}

// Filmic tone map + gamma
vec3 finish(vec3 c) {
    c = (c * (2.51 * c + 0.03)) / (c * (2.43 * c + 0.59) + 0.14);
    c = mix(vec3(dot(c, vec3(0.2126, 0.7152, 0.0722))), c, 1.12);  // ACES desaturates: give a little back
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
uniform vec3 uBrush;  // sculpt brush: centre xy, radius in world units (0 = hidden)
uniform sampler2D uMatA;  // sand, water, lava, ice thickness (height units)
uniform sampler2D uMatB;  // glass, ash thickness; fire intensity; steam amount
uniform float uHasMaterials;
uniform float uTime;
out vec4 fragColor;

// Thin bright ring with a faint fill: shows where the sculpt brush will act
vec3 brushOverlay(vec3 color, vec2 p) {
    if (uBrush.z <= 0.0) return color;
    float d = length(p - uBrush.xy);
    float width = uBrush.z * 0.06;
    float ring = 1.0 - smoothstep(0.0, width, abs(d - uBrush.z));
    float fill = (1.0 - smoothstep(uBrush.z - width, uBrush.z, d)) * 0.12;
    return mix(color, vec3(1.0, 0.95, 0.80), max(ring * 0.85, fill));
}

// Per-pixel normal from the heightmap: crisper relief than interpolated vertex normals
vec3 surfaceNormal(vec2 p) {
    float cell = 2.0 * uHalf.x / uGrid.x;
    float hx = heightAt(p + vec2(cell, 0.0)) - heightAt(p - vec2(cell, 0.0));
    float hy = heightAt(p + vec2(0.0, cell)) - heightAt(p - vec2(0.0, cell));
    return normalize(vec3(-hx, -hy, 2.0 * cell));
}

void main() {
    vec2 p = vWorld.xy;
    float above = vWorld.z - uSeaZ;  // world units above the water line
    float t = clamp(above / max(uMaxZ - uSeaZ, 1e-4), 0.0, 1.0);
    float n1 = fbm(p * 7.0);         // large patches
    float n2 = fbm(p * 35.0);        // medium variation
    float n3 = fbm(p * 160.0);       // fine grain

    vec3 n = surfaceNormal(p);
    float rockiness = smoothstep(0.12, 0.35, 1.0 - n.z) * smoothstep(0.003, 0.012, above);  // banks are soil
    float e = 0.0015;
    vec2 grad = vec2(fbm((p + vec2(e, 0)) * 110.0) - fbm((p - vec2(e, 0)) * 110.0),
                     fbm((p + vec2(0, e)) * 110.0) - fbm((p - vec2(0, e)) * 110.0)) / (2.0 * e);
    n = normalize(n - vec3(grad * mix(0.0008, 0.004, rockiness), 0.0));

    // Close-up detail: only near the camera, where it is big enough not to alias
    float camDist = length(uCamPos - vWorld);
    float near = 1.0 - smoothstep(0.15, 0.9, camDist);
    float n4 = 0.5;
    if (near > 0.0) {
        float d = 0.0004;
        n4 = fbm(p * 700.0);
        vec2 g = vec2(fbm((p + vec2(d, 0)) * 700.0) - n4, fbm((p + vec2(0, d)) * 700.0) - n4) / d;
        n = normalize(n - vec3(g * 0.00035 * near, 0.0));
    }
    float slope = 1.0 - n.z;

    // Linear-space albedos (real terrain is darker than it looks)
    vec3 sand   = vec3(0.52, 0.44, 0.30);
    vec3 wet    = vec3(0.24, 0.21, 0.15);
    vec3 seabed = vec3(0.26, 0.28, 0.20);
    vec3 grass  = mix(vec3(0.06, 0.16, 0.03), vec3(0.15, 0.24, 0.05), n1);
    grass = mix(grass, vec3(0.30, 0.28, 0.10), smoothstep(0.55, 0.80, n2) * 0.45);  // dry patches
    vec3 forest = mix(vec3(0.03, 0.09, 0.03), vec3(0.06, 0.14, 0.04), n2);
    vec3 rock   = mix(vec3(0.19, 0.17, 0.15), vec3(0.34, 0.31, 0.27), n1);
    float strata = 0.5 + 0.5 * sin(vWorld.z * 160.0 + n1 * 7.0);
    rock *= mix(0.75, 1.1, strata) * mix(0.85, 1.1, n3);
    vec3 snow = vec3(0.90, 0.93, 0.98);

    float jitter = (n1 - 0.5) * 0.15;
    float beach = 1.0 - smoothstep(0.002, 0.007, above + (n2 - 0.5) * 0.004);
    float forestMask = smoothstep(0.10, 0.25, t + jitter) * (1.0 - smoothstep(0.42, 0.55, t + jitter)) *
                       smoothstep(0.45, 0.60, n1 + 0.15);
    vec3 albedo = mix(grass, forest, forestMask);
    albedo = mix(albedo, rock, smoothstep(0.45, 0.65, t + jitter));
    albedo = mix(albedo, rock, rockiness);
    albedo = mix(albedo, sand, beach);
    albedo = mix(albedo, wet, smoothstep(0.0015, -0.0005, above));
    albedo = mix(albedo, seabed, smoothstep(0.0, -0.01, above));
    float snowLine = 0.68 + (n1 - 0.5) * 0.12;
    float snowCover = smoothstep(snowLine, snowLine + 0.06, t) * (1.0 - smoothstep(0.30, 0.50, slope));
    albedo = mix(albedo, snow, snowCover);

    // Simulated materials on top of the terrain
    vec4 matA = uHasMaterials > 0.5 ? texture(uMatA, toUv(p)) : vec4(0.0);
    vec4 matB = uHasMaterials > 0.5 ? texture(uMatB, toUv(p)) : vec4(0.0);
    vec3 mats = matA.rgb;
    float sandCover = smoothstep(0.02, 0.4, mats.r);
    float lavaCover = smoothstep(0.02, 0.25, mats.b);
    float waterCover = smoothstep(0.01, 0.12, mats.g);
    float iceCover = smoothstep(0.02, 0.3, matA.a);
    float glassCover = smoothstep(0.02, 0.2, matB.r);
    float ashCover = smoothstep(0.01, 0.15, matB.g);
    float fire = matB.b;
    albedo = mix(albedo, mix(vec3(0.60, 0.47, 0.27), vec3(0.74, 0.62, 0.40), n3), sandCover * (1.0 - snowCover));
    albedo = mix(albedo, mix(vec3(0.13, 0.12, 0.11), vec3(0.22, 0.21, 0.20), n2), ashCover);
    albedo = mix(albedo, vec3(0.015, 0.014, 0.02), glassCover);  // obsidian
    albedo = mix(albedo, mix(vec3(0.70, 0.82, 0.90), vec3(0.92, 0.96, 1.0), n3), iceCover);
    albedo = mix(albedo, vec3(0.04, 0.03, 0.025), lavaCover);  // dark crust between glowing cracks
    albedo *= 1.0 - 0.7 * smoothstep(0.0, 0.6, fire);         // scorched while burning
    albedo *= mix(0.85, 1.1, n3) * mix(1.0, mix(0.7, 1.2, n4), near);

    float shadow = sunShadow(vWorld + vec3(0.0, 0.0, 0.002));
    float ao = ambientOcclusion(vWorld);
    float diffuse = max(dot(n, uSunDir), 0.0) * shadow;
    vec3 viewDir = normalize(uCamPos - vWorld);
    float spec = pow(max(dot(reflect(-uSunDir, n), viewDir), 0.0), 60.0) * snowCover * shadow;

    vec3 sunColor = vec3(1.0, 0.90, 0.75) * 2.6;
    vec3 sky = uZenithColor * (0.45 + 0.55 * n.z) * 0.55;
    vec3 bounce = vec3(0.30, 0.26, 0.18) * (1.0 - n.z) * 0.2;
    vec3 color = albedo * (diffuse * sunColor + (sky + bounce) * ao) + spec * 0.5;

    if (lavaCover > 0.0) {
        float cracks = smoothstep(0.45, 0.80, fbm(p * 140.0 + n2 * 4.0));
        vec3 glow = mix(vec3(0.9, 0.08, 0.01), vec3(3.2, 0.75, 0.08), cracks);
        color += glow * lavaCover * mix(0.4, 1.0, smoothstep(0.05, 1.0, mats.b));
    }
    float glassSpec = pow(max(dot(reflect(-uSunDir, n), viewDir), 0.0), 90.0) * shadow;
    color += vec3(1.0, 0.95, 0.9) * glassSpec * 1.5 * glassCover;
    color += sunColor * 0.25 * pow(max(dot(reflect(-uSunDir, n), viewDir), 0.0), 30.0) * iceCover * shadow;
    if (fire > 0.01) {
        float flicker = fbm(p * 220.0 + vec2(0.0, -uTime * 3.0));
        float flames = smoothstep(0.35, 0.8, flicker + fire * 0.35);
        color += mix(vec3(1.1, 0.16, 0.02), vec3(2.6, 0.85, 0.10), flames) * fire * (0.35 + 0.65 * flames);
    }
    if (waterCover > 0.0) {
        float deep = 1.0 - exp(-mats.g * 0.4);
        vec3 body = mix(vec3(0.04, 0.26, 0.27), vec3(0.004, 0.035, 0.08), deep);
        vec3 wn = normalize(vec3(n.xy * 0.15, 1.0));  // water lies nearly flat
        float wSpec = pow(max(dot(reflect(-uSunDir, wn), viewDir), 0.0), 120.0) * shadow;
        vec3 waterColor = body * (uZenithColor * 0.9 + sunColor * 0.25 * diffuse) + wSpec * sunColor * 0.6;
        color = mix(color, waterColor, waterCover * mix(0.75, 0.95, deep));
    }
    float steam = smoothstep(0.0, 0.6, matB.a) * (0.75 + 0.25 * fbm(p * 60.0 + uTime * 0.3));
    color = mix(color, vec3(0.9, 0.92, 0.95) * 1.4, steam * 0.85);
    color = brushOverlay(color, vWorld.xy);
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

vec2 rippleSlope(vec2 p, float freq) {
    float e = 0.002;
    return vec2(fbm((p + vec2(e, 0)) * freq) - fbm((p - vec2(e, 0)) * freq),
                fbm((p + vec2(0, e)) * freq) - fbm((p - vec2(0, e)) * freq)) / (2.0 * e);
}

void main() {
    vec2 p = vWorld.xy;
    float depth = max(vWorld.z - heightAt(p), 0.0);
    float depthT = 1.0 - exp(-depth * 60.0);

    vec2 grad = rippleSlope(p, 45.0) * 0.0025 + rippleSlope(p * 1.7 + 3.1, 140.0) * 0.0008;
    vec3 n = normalize(vec3(-grad, 1.0));

    vec3 viewDir = normalize(uCamPos - vWorld);
    float fresnel = 0.02 + 0.98 * pow(1.0 - max(dot(viewDir, n), 0.0), 5.0);
    vec3 shallow = vec3(0.04, 0.26, 0.27);
    vec3 deep = vec3(0.004, 0.035, 0.08);
    vec3 body = mix(shallow, deep, depthT);
    vec3 skyReflection = mix(uFogColor * 0.9, uZenithColor, 0.6);
    vec3 color = mix(body, skyReflection, fresnel * 0.8);

    float shadow = sunShadow(vWorld + vec3(0.0, 0.0, 0.002));
    float spec = pow(max(dot(reflect(-uSunDir, n), viewDir), 0.0), 400.0);
    color += vec3(1.0, 0.92, 0.78) * spec * 4.0 * shadow;

    // Thin foam line where the water meets the shore
    float foam = (1.0 - smoothstep(0.0, 0.0025, depth)) * (0.5 + 0.5 * fbm(p * 260.0));
    color = mix(color, vec3(0.85), foam * 0.7);

    float alpha = clamp(mix(0.55, 0.97, depthT) + fresnel * 0.2 + foam * 0.5, 0.0, 1.0);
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

/// Side walls of the terrain block: soil and rock strata, water seen through the glass.
constexpr const char* kSkirtFragment = "#version 330 core\n" TERRAIN_SHADER_COMMON R"(
in vec3 vWorld;
in vec3 vNormal;
out vec4 fragColor;
void main() {
    vec3 n = normalize(vNormal);
    float below = heightAt(vWorld.xy) - vWorld.z;  // depth under the ground surface
    float light = max(dot(n, uSunDir), 0.0);
    vec3 color;
    if (below < 0.0) {
        // Above the ground but under the water line: show the water body from the side
        color = vec3(0.01, 0.10, 0.14) * (light * 1.5 + 0.6);
    } else {
        float noise = fbm(vec2(vWorld.x + vWorld.y, vWorld.z) * 90.0);
        float strata = 0.5 + 0.5 * sin(vWorld.z * 220.0 + noise * 5.0);
        vec3 soil = vec3(0.20, 0.13, 0.08);
        vec3 rock = vec3(0.17, 0.16, 0.15);
        vec3 albedo = mix(soil, rock, smoothstep(0.01, 0.04, below));
        albedo *= mix(0.6, 1.2, strata) * mix(0.8, 1.15, noise);
        albedo = mix(vec3(0.07, 0.16, 0.04), albedo, smoothstep(0.0008, 0.003, below));  // grass lip
        color = albedo * (light * vec3(1.0, 0.9, 0.75) * 2.2 + uZenithColor * 1.1 + vec3(0.12, 0.09, 0.06));
        color *= mix(1.0, 0.55, smoothstep(0.02, 0.12, below));  // darker towards the base
    }
    fragColor = vec4(finish(applyFog(color, vWorld)), 1.0);
}
)";

#undef TERRAIN_SHADER_COMMON

} // namespace shaders

#endif // TERRAINSHADERS_H
