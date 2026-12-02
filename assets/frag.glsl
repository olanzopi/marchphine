#version 330 core

uniform float uFov;
uniform vec3  uPos;
uniform vec2  uRot;
uniform float uTime;
uniform vec2  uRes;

uniform vec3 uSunDir;
uniform float uSunStrength;
uniform float uShadowBlur;

out vec4 o;

#define MAX_STEPS 100
#define MAX_DIST  100000.0
#define SURF_DIST .01

#define MAT_SPHERE 1
#define MAT_FRAME  2
#define MAT_PLANE  3

struct Hit {
    float d;
    int   id; // primary material
    int   id2; // secondary material
    float m; // mix factor. 0 = all id, 1 = all id2
};

Hit mkHit(float d, int id) { return Hit(d, id, id, 0.0); }

float sdBoxFrame( vec3 p, vec3 b, float e )
{
    p = abs(p)-b;
    p = p.x<p.y && p.x<p.z ? p.xyz :
        p.y<p.z            ? p.yzx :
                            p.zxy;
    vec3 q = abs(p+e)-e;
    return length(max(vec3(p.x,q.y,q.z),0.0))+min(max(p.x,max(q.y,q.z)),0.0);
}

float sdBox( vec3 p, vec3 b )
{
    vec3 q = abs(p) - b;
    return length(max(q,0.0)) + min(max(q.x,max(q.y,q.z)),0.0);
}

float sdOctahedron( vec3 p, float s )
{
    p = abs(p);
    float m = p.x+p.y+p.z-s;
    vec3 q;
        if( 3.0*p.x < m ) q = p.xyz;
    else if( 3.0*p.y < m ) q = p.yzx;
    else if( 3.0*p.z < m ) q = p.zxy;
    else return m*0.57735027;
        
    float k = clamp(0.5*(q.z-q.y+s),0.0,s); 
    return length(vec3(q.x,q.y-s+k,q.z-k)); 
}

Hit opUnion(Hit a, Hit b) { return a.d < b.d ? a : b; }

Hit opSmoothUnion(Hit a, Hit b, float k) {
    float h = clamp(0.5 + 0.5 * (b.d - a.d) / k, 0.0, 1.0);
    float d = mix(b.d, a.d, h) - k * h * (1.0 - h);
    return Hit(d, a.id, b.id, 1.0 - h);
}

Hit Objects(vec3 p) {
    Hit sphere = mkHit(length(p - vec3(0.0, 1.0, 6.0)) - 1.0, MAT_SPHERE);
    Hit boxframe = mkHit(sdOctahedron(p - vec3(0.0, 1.0, 6.0 + sin(uTime) * 2.5), 0.5), MAT_FRAME);
    return opSmoothUnion(sphere, boxframe, 0.4);
}

Hit GetDist(vec3 p) {
    Hit plane = mkHit(p.y, MAT_PLANE);
    return opUnion(plane, Objects(p));
}

Hit RayMarch(vec3 ro, vec3 rd) {
    float dO = 0.0;
    Hit h = mkHit(0.0, 0);

    for (int i = 0; i < MAX_STEPS; i++) {
        h = GetDist(ro + rd * dO);
        dO += h.d;
        if (dO > MAX_DIST || h.d < SURF_DIST) break;
    }

    h.d = dO;
    return h;
}

vec3 GetNormal(vec3 p) {
    float d = GetDist(p).d;
    vec2 e = vec2(0.001, 0.0);

    return normalize(d - vec3(
        GetDist(p - e.xyy).d,
        GetDist(p - e.yxy).d,
        GetDist(p - e.yyx).d
    ));
}

vec3 GetColor(int id, vec3 p) {
    if (id == MAT_SPHERE) return vec3(0.0, 0.0, 0.0);
    if (id == MAT_FRAME)  return vec3(0.0, 0.29, 0.6);

    float checker = mod(floor(p.x) + floor(p.z), 2.0);
    return mix(vec3(0.2), vec3(0.8), checker);
}

float GetLight(vec3 p) {
    vec3 lightPos = vec3(0, 5, 6);
    lightPos.xz += vec2(sin(uTime));
    vec3 l = normalize(lightPos-p);
    vec3 n = GetNormal(p);

    float dif = dot(n, l);
    return dif;
}

mat3 rotY(float a) {
    float c = cos(a), s = sin(a);
    return mat3( c, 0.0, -s,
                 0.0, 1.0, 0.0,
                 s, 0.0,  c);
}

mat3 rotX(float a) {
    float c = cos(a), s = sin(a);
    return mat3(1.0, 0.0, 0.0,
                0.0,  c,  -s,
                0.0,  s,   c);
}

//noise functions
float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); } //generates a random hash
float noise(vec2 p) { // returns a noise value based on the hash and pos
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i),               hash(i + vec2(1, 0)), f.x),
               mix(hash(i + vec2(0, 1)),  hash(i + vec2(1, 1)), f.x), f.y);
} 
float fbm(vec2 p) { // layers noise (makes the clouds look much more realistic)
    float a = 0.5, s = 0.0;
    for (int i = 0; i < 5; i++) { s += a * noise(p); p *= 2.02; a *= 0.5; }
    return s;
}

vec3 Sky(vec3 rd) {
    vec3 sd = normalize(uSunDir);
    float y = clamp(rd.y, 0.0, 1.0);

    vec3 horizon = vec3(1.0, 0.50, 0.25);
    vec3 zenith  = vec3(0.10, 0.15, 0.38);
    vec3 col = mix(horizon, zenith, pow(y, 0.35));

    float s = max(dot(rd, sd), 0.0);
    col += vec3(1.0, 0.40, 0.15) * pow(s, 4.0)  * 0.5; // <----| glow around sun
    col += vec3(1.0, 0.75, 0.45) * pow(s, 48.0) * 0.6; // <----|
    col += vec3(1.0, 0.90, 0.70) * smoothstep(0.9995, 0.9998, s) * 8.0; //actual sun

    // clouds, lit from below by the sun color
    if (rd.y > 0.0) {
        vec2 cp = rd.xz / (rd.y + 0.15) * 1.5 + uTime * 0.02;
        float c = smoothstep(0.45, 0.8, fbm(cp));
        vec3 cloudCol = mix(vec3(0.35, 0.2, 0.3), vec3(1.0, 0.6, 0.4), pow(s, 2.0));
        col = mix(col, cloudCol, c * smoothstep(0.0, 0.25, rd.y) * 0.8);
    }
    return col;
}

float SoftShadow(vec3 ro, vec3 rd, float k) {
    float res = 1.0;
    float t = 0.02;
    for (int i = 0; i < 48; i++) {
        float h = Objects(ro + rd * t).d;
        res = min(res, k * h / t);
        t += clamp(h, 0.01, 0.5);
        if (res < 0.001 || t > 20.0) break;
    }
    return clamp(res, 0.0, 1.0);
}


vec3 Shade(vec3 p, vec3 rd, Hit hit) {
    vec3 n = GetNormal(p);
    vec3 albedo = mix(GetColor(hit.id, p), GetColor(hit.id2, p), hit.m);

    float sunDif = clamp(dot(n, uSunDir), 0.0, 1.0) * uSunStrength;
    float sunShadow = SoftShadow(p + n * 0.01, uSunDir, uShadowBlur);
    float skyDif = sqrt(clamp(0.5 + 0.5 * n.y, 0.0, 1.0));

    vec3 lin = vec3(0.0);
    lin += sunDif * sunShadow * vec3(1.7, 1.4, 1.1); // warm sun
    lin += skyDif * vec3(0.30, 0.45, 0.70); // coolish sky

    vec3 col = albedo * lin;

    // specular + fresnal ring thing
    vec3 h = normalize(uSunDir - rd);
    float spe = pow(clamp(dot(n, h), 0.0, 1.0), 32.0) * sunDif * sunShadow;
    col += spe * vec3(1.0, 0.9, 0.7) * 0.5;

    return col;
}

void main()
{
    vec2 uv = (gl_FragCoord.xy - .5*uRes.xy) / uRes.y;

    vec3 ro = uPos;

    float focal = 0.5 / tan(uFov * 0.5);
    vec3 rd = normalize(vec3(uv, focal));

    rd = rotY(uRot.x) * rotX(uRot.y) * rd;

    Hit hit = RayMarch(ro, rd);
    vec3 col = Sky(rd);
    vec3 p = ro + rd * hit.d;
    
    if (hit.d < MAX_DIST) {
        vec3 p = ro + rd * hit.d;
        col = Shade(p, rd, hit);
        col = mix(col, Sky(rd), 1.0 - exp(-0.02 * hit.d));
    }

    col = clamp((col * (2.51 * col + 0.03)) / (col * (2.43 * col + 0.59) + 0.14), 0.0, 1.0);
    col = pow(col, vec3(1.0 / 1.25)); //corrects brightness

    o = vec4(col, 1.0);
}