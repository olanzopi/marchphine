#pragma once

inline const char* vertexShaderSource = R"(
#version 330 core
layout (location = 0) in vec3 aPos;

void main()
{
    gl_Position = vec4(aPos.xy, 0.0, 1.0);
}
)";

inline const char* fragmentShaderSource = R"(
#version 330 core

uniform float uFov;
uniform vec3  uPos;
uniform vec2  uRot;
uniform float iTime;
uniform vec2  iRes;

out vec4 o;

// ---------------- camera ----------------
vec2 rot(vec2 p, float a) {
    float c = cos(a), s = sin(a);
    return vec2(p.x * c - p.y * s, p.x * s + p.y * c);
}

vec3 getRay(vec2 fragCoord) {
    vec2 uv = ((fragCoord / iRes) * 2.0 - 1.0) * vec2(iRes.x / iRes.y, 1.0);
    float focal = 1.0 / tan(radians(uFov) * 0.5);
    vec3 dir = normalize(vec3(uv, focal));
    dir.yz = rot(dir.yz, -radians(uRot.y));
    dir.xz = rot(dir.xz, -radians(uRot.x));
    return normalize(dir);
}

// ---------------- lattice of forking paths (Matthew Arcus) ----------------
const float maxdist = 50.0;
const int maxiterations = 100;
const int MOVE_STEPS = 256;   // max cube faces crossed while walking to uPos
const int AA = 2;             // 1 = off, 2 = 4 samples per pixel

bool alert = false;
void assert(bool b) {
    if (!b) alert = true;
}

float stepsize(vec3 p, vec3 r) {
    float k = 1e8;
    if (r.x > 0.0) k = min(k, (1.0 - p.x) / r.x);
    else if (r.x < 0.0) k = min(k, -p.x / r.x);
    if (r.y > 0.0) k = min(k, (1.0 - p.y) / r.y);
    else if (r.y < 0.0) k = min(k, -p.y / r.y);
    if (r.z > 0.0) k = min(k, (1.0 - p.z) / r.z);
    else if (r.z < 0.0) k = min(k, -p.z / r.z);
    return k;
}

int gethitface(vec3 p) {
    if (p.x > 1.0) return 0;
    if (p.x < 0.0) return 1;
    if (p.y > 1.0) return 2;
    if (p.y < 0.0) return 3;
    if (p.z > 1.0) return 4;
    if (p.z < 0.0) return 5;
    return -1;
}

void nextpos(int hitface, inout vec3 p) {
    if (hitface == 0) p.x -= 5.6;
    if (hitface == 1) p.x += 6.2;
    if (hitface == 2) p.y -= 4.1;
    if (hitface == 3) p.y += 2.7;
    if (hitface == 4) p.z -= 3.4;
    if (hitface == 5) p.z += 1.5;
}

uint ihash(uint x) {
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

uvec2 update(uvec2 type, int hitface) {
    uint k = uint((hitface >> 1) + 1);
    uint n0 = type[0];
    uint n1 = type[1];
    if ((hitface & 1) == 0) {
        n0 ^= ihash(n1 ^ k);
        n1 ^= ihash(n0 ^ k);
    } else {
        n1 ^= ihash(n0 ^ k);
        n0 ^= ihash(n1 ^ k);
    }
    return uvec2(n0, n1);
}

bool traceray(inout vec3 p, inout vec3 r, out int hitface, inout uvec2 type, out float totaldist) {
    totaldist = 0.0;
    hitface = -1;
    for (int i = 0; i < maxiterations; i++) {
        assert(i + 1 < maxiterations);
        float eps = 1e-3;
        float k = stepsize(p, r) + eps;
        p += k * r;
        totaldist += k;
        if (totaldist > maxdist) return false;
        hitface = gethitface(p);
        type = update(type, hitface);
        vec3 border = min(p, 1.0 - p);
        float framewidth = 0.05;
        if (hitface / 2 == 0 && min(border.y, border.z) < framewidth) return true;
        if (hitface / 2 == 1 && min(border.z, border.x) < framewidth) return true;
        if (hitface / 2 == 2 && min(border.x, border.y) < framewidth) return true;
        nextpos(hitface, p);
    }
    assert(false);
    return false;
}

void moveforward(inout vec3 p, vec3 dir, float t, inout uvec2 type) {
    for (int i = 0; i < MOVE_STEPS; i++) {
        assert(i < MOVE_STEPS - 1);
        float k = stepsize(p, dir);
        float eps = 1e-3;
        if (t <= k) {
            p += t * dir;
            return;
        }
        k += eps;
        p += k * dir;
        t -= k;
        int hitface = gethitface(p);
        type = update(type, hitface);
        nextpos(hitface, p);
    }
    assert(false);
}

const vec3 bgcol = vec3(1, 0.5, 1);

const vec3 colors[6] = vec3[6](
    vec3(1, 0, 0),
    vec3(0, 1, 0),
    vec3(0, 0, 1),
    vec3(1, 1, 0),
    vec3(1, 0, 1),
    vec3(0, 1, 1)
);

vec3 getcolor(uint type) {
    type = ihash(type);
    return colors[type % 6u];
}

vec3 normal(int hitface) {
    vec3 n = vec3(0);
    n[hitface >> 1] = 1.0;
    return n;
}

vec3 raycolor(vec3 p, vec3 r, uvec2 type) {
    float totaldist;
    int hitface;
    if (!traceray(p, r, hitface, type, totaldist)) return bgcol;
    vec3 color = 0.8 * getcolor(type[0] ^ type[1]);
    vec3 light = normalize(vec3(0, 1, -0.5));
    vec3 n = normal(hitface);
    if (dot(n, r) > 0.0) n = -n;
    color *= 0.4 + 0.4 * clamp(dot(light, n), 0.0, 1.0);
    color = mix(color, bgcol, totaldist / maxdist);
    return color;
}

void main() {
    // start in the middle of the start cube, then walk a straight line to uPos
    vec3 p0 = vec3(0.5);
    uvec2 type0 = uvec2(0x12345678U, 0x87654321U);
    float dist = length(uPos);
    if (dist > 1e-4) moveforward(p0, uPos / dist, dist, type0);

    vec3 col = vec3(0);
    for (int i = 0; i < AA; i++) {
        for (int j = 0; j < AA; j++) {
            vec2 fc = gl_FragCoord.xy + vec2(float(i), float(j)) / float(AA);
            col += raycolor(p0, getRay(fc), type0);
        }
    }
    col /= float(AA * AA);

    col = pow(col, vec3(0.4545));
    if (alert) col = vec3(1, 0, 0);
    o = vec4(col, 1.0);
}
)";