#version 330 core

in vec3 vWorldPosition;
in vec3 vNormal;
in vec2 vTexCoord;
flat in int vMaterial;

out vec4 fragColor;

const int MAX_LIGHTS = 12;
uniform int uLightCount;
uniform vec3 uLightPositions[MAX_LIGHTS];
uniform vec3 uLightColors[MAX_LIGHTS];
uniform vec3 uViewPosition;
uniform vec3 uFogColor;
uniform float uTime;

float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float valueNoise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash21(i);
    float b = hash21(i + vec2(1.0, 0.0));
    float c = hash21(i + vec2(0.0, 1.0));
    float d = hash21(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

vec3 materialColor(int material, vec2 uv, vec3 world) {
    if (material == 0) {
        // Damp, worn carpet. Every mark is generated from coordinates.
        float weave = sin(uv.x * 36.0) * sin(uv.y * 31.0) * 0.035;
        float squares = step(0.94, fract(uv.x * 0.52)) * 0.035
                      + step(0.94, fract(uv.y * 0.52)) * 0.035;
        float grime = valueNoise(world.xz * 0.24) * 0.16;
        return vec3(0.30, 0.285, 0.19) + weave - squares - grime * vec3(0.35, 0.30, 0.18);
    }

    if (material == 1) {
        // Yellow wallpaper with repeating seams, fibres and irregular damp stains.
        float stripe = 0.5 + 0.5 * sin(uv.x * 10.5);
        float seam = smoothstep(0.93, 1.0, fract(uv.x * 0.48));
        float fibres = (hash21(floor(uv * vec2(24.0, 60.0))) - 0.5) * 0.045;
        float damp = smoothstep(0.56, 0.86, valueNoise(world.xz * 0.11 + world.y * 0.07));
        vec3 paper = mix(vec3(0.57, 0.52, 0.25), vec3(0.68, 0.62, 0.30), stripe * 0.35);
        paper -= seam * vec3(0.12, 0.11, 0.06);
        paper += fibres;
        return mix(paper, vec3(0.17, 0.16, 0.10), damp * 0.62);
    }

    if (material == 2) {
        // Acoustic ceiling tiles and dark grout lines.
        vec2 tile = fract(uv * 0.72);
        float grout = step(0.94, tile.x) + step(0.94, tile.y);
        float speckle = (hash21(floor(uv * 18.0)) - 0.5) * 0.08;
        return vec3(0.59, 0.58, 0.46) + speckle - min(grout, 1.0) * vec3(0.23);
    }

    if (material == 3) {
        // Visible fluorescent panel. The variation is slow and low-amplitude.
        float gentlePulse = 0.96 + 0.04 * sin(uTime * 1.7 + world.x * 0.13);
        float edge = smoothstep(0.0, 0.15, min(min(vTexCoord.x, 1.0 - vTexCoord.x),
                                               min(vTexCoord.y, 1.0 - vTexCoord.y)));
        return mix(vec3(0.35, 0.34, 0.25), vec3(1.0, 0.94, 0.70) * gentlePulse, edge);
    }

    if (material == 4) {
        // False exit: an unsettling, barely luminous dark-red door.
        float panel = smoothstep(0.04, 0.08, abs(fract(uv.y * 3.0) - 0.5));
        return mix(vec3(0.09, 0.012, 0.008), vec3(0.28, 0.025, 0.014), panel);
    }

    return vec3(0.5);
}

void main() {
    vec3 normal = normalize(vNormal);
    vec3 base = materialColor(vMaterial, vTexCoord, vWorldPosition);

    if (vMaterial == 3) {
        fragColor = vec4(base, 1.0);
        return;
    }

    vec3 color = base * vec3(0.105, 0.098, 0.072);
    vec3 viewDirection = normalize(uViewPosition - vWorldPosition);

    for (int i = 0; i < MAX_LIGHTS; ++i) {
        if (i >= uLightCount) {
            break;
        }
        vec3 toLight = uLightPositions[i] - vWorldPosition;
        float distanceToLight = length(toLight);
        vec3 lightDirection = toLight / max(distanceToLight, 0.001);
        float diffuse = max(dot(normal, lightDirection), 0.0);
        vec3 halfVector = normalize(lightDirection + viewDirection);
        float specular = pow(max(dot(normal, halfVector), 0.0), 20.0) * 0.14;
        float attenuation = 1.0 / (1.0 + 0.12 * distanceToLight
                                   + 0.055 * distanceToLight * distanceToLight);
        float gentlePulse = 0.965 + 0.035 * sin(uTime * (1.1 + float(i) * 0.07)
                                               + float(i) * 2.31);
        color += (base * diffuse + vec3(specular)) * uLightColors[i]
                 * attenuation * gentlePulse * 2.25;
    }

    if (vMaterial == 4) {
        color += vec3(0.13, 0.008, 0.004);
    }

    float distanceFromCamera = length(vWorldPosition - uViewPosition);
    float fogFactor = exp(-pow(distanceFromCamera * 0.037, 2.0));
    fogFactor = clamp(fogFactor, 0.0, 1.0);
    vec3 fogged = mix(uFogColor, color, fogFactor);
    fragColor = vec4(fogged, 1.0);
}

