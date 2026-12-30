#pragma once
// Two more looks for the same world (Hd2dPrefs.look). Each is a variant of the usual shaders, made with "#define STYLE n" the
// first time it is asked for, so the other looks cost nothing more.
//   1 toy world: moulded and smooth, a small model below a lens.
//   2 fine pixels: every pixel of the game keeps its place, but has a slope and takes light.
// What only changes with the drawings of the land is made once for every changed tile, see Renderer::PrepareLand.
namespace hd2d {

// Clean shapes out of pixels: each of the pixels around votes for its colour, the closer the more. The colour with the most
// votes wins, and the limit between two winners is a smooth curve. like: how much alike two colours must be to become one,
// measured against how bright it is here, or the patterns of dark rooms would vanish. line: below 0 thin dark lines give way.
#define HD2D_SOFT_GLSL R"(
vec4 softPick(sampler2D t, vec2 p, vec4 lim, float wide, float like, float line, float crisp) {
  ivec2 b = ivec2(floor(p)), lo = ivec2(lim.xy), hi = ivec2(lim.zw) - 1; vec2 f = p - vec2(b) - 0.5;
  vec4 c[9]; float score[9], w[9], bright = 0.0; bool plain = true;
  for (int k = 0; k < 9; k++) {
    ivec2 o = ivec2(k % 3, k / 3) - 1; vec4 q = texelFetch(t, clamp(b + o, lo, hi), 0);
    vec2 d = vec2(o) - f; float u = max(1.0 - dot(d, d) / 2.25, 0.0);  // nothing is left of a vote where the next pixel takes its place
    c[k] = q.a < 0.5 ? vec4(0) : vec4(q.rgb, 1); w[k] = u * u * mix(u, 1.0, wide), score[k] = w[k]; plain = plain && c[k] == c[0];
    bright = max(bright, max(c[k].r, max(c[k].g, c[k].b)));
  }
  if (plain) return c[0];
  float near = like * 0.5 / clamp(bright * bright * 1.7, 0.02, 1.0);
  for (int i = 0; i < 8; i++) for (int j = i + 1; j < 9; j++) {
    vec4 d = c[i] - c[j]; float a = max(1.0 - dot(d, d) * near, 0.0); a *= a; score[i] += w[j] * a, score[j] += w[i] * a;
  }
  float most = 0.0, all = 0.0; vec4 sum = vec4(0);
  for (int i = 0; i < 9; i++) {
    if (c[i].a > 0.5) score[i] *= 1.0 + line * clamp(1.0 - 2.5 * dot(c[i].rgb, vec3(0.3, 0.59, 0.11)), 0.0, 1.0);
    most = max(most, score[i]);
  }
  for (int i = 0; i < 9; i++) { float k = w[i] * pow(score[i] / most, crisp); sum += c[i] * k; all += k; }
  return sum / all;
}
)"

// Draws pieces of one texture into another that is uTimes as large. aPos: the corners, in pixels of the first one.
static const char kPieceVs[] = R"(#version 330 core
layout(location=0) in vec2 aPos; uniform vec2 uSize;
void main() { gl_Position = vec4(aPos / uSize * 2.0 - 1.0, 0, 1); }
)";
// The drawings of the land with smooth limits.
static const char kSoftLandFs[] = R"(#version 330 core
out vec4 o; uniform sampler2D uTex; uniform float uTimes, uLine;
)" HD2D_SOFT_GLSL R"(
void main() { o = softPick(uTex, gl_FragCoord.xy / uTimes, vec4(0, 0, textureSize(uTex, 0)), 0.7, 11.0, uLine, 10.0); }
)";
// For each pixel of the land: how it slopes (what is lighter than its neighbours stands out), and how close dry land is.
static const char kSlopeFs[] = R"(#version 330 core
out vec4 o; uniform sampler2D uTex; uniform vec3 uGrass;
vec4 at(ivec2 p) { return texelFetch(uTex, clamp(p, ivec2(0), textureSize(uTex, 0) - 1), 0); }
float light(ivec2 p) { vec4 c = at(p); return dot(c.a < 0.5 ? uGrass : c.rgb, vec3(0.3, 0.59, 0.11)); }
void main() {
  ivec2 p = ivec2(gl_FragCoord.xy);
  vec2 slope = vec2(light(p - ivec2(1, 0)) - light(p + ivec2(1, 0)), light(p - ivec2(0, 1)) - light(p + ivec2(0, 1)));
  float dry = 0.0;
  for (int k = 0; k < 12; k++) {
    float a = float(k) * 2.39996, r = 1.5 + float(k) * 0.55; vec4 c = at(p + ivec2(round(vec2(cos(a), sin(a)) * r)));
    if (!(c.b > c.r + 0.10 && c.b > c.g - 0.02)) dry += 1.0;
  }
  o = vec4(slope * 0.5 + 0.5, dry / 12.0, 1);
}
)";

// The figures of this moment, each put together from its pieces in a cell of 64 x 64, larger and with smooth limits.
// Second picture: which way the surface of it faces if one takes the outline for the outline of something round.
static const char kFigureFs[] = R"(#version 330 core
layout(location=0) out vec4 color; layout(location=1) out vec4 relief;
uniform sampler2D uSprites; uniform vec2 uFrom; uniform float uTimes;
)" HD2D_SOFT_GLSL R"(
void main() {
  vec2 p = gl_FragCoord.xy / uTimes; vec4 cell = vec4(floor(p / 64.0) * 64.0, 0, 0); cell.zw = cell.xy + 64.0; cell += uFrom.xyxy; p += uFrom;
  ivec2 b = ivec2(floor(p)), lo = ivec2(cell.xy), hi = ivec2(cell.zw) - 1; vec2 f = p - vec2(b) - 0.5;
  float a = 0.0, all = 0.0, la = 0.0, ca = 0.0; vec2 slope = vec2(0), detail = vec2(0); vec3 around = vec3(0);
  for (int y = -3; y <= 3; y++) for (int x = -3; x <= 3; x++) {
    vec4 q = texelFetch(uSprites, clamp(b + ivec2(x, y), lo, hi), 0); vec2 d = vec2(x, y) - f;
    float r = dot(d, d), w = max(exp(-r / 5.0) - 0.086, 0.0), wd = max(exp(-r / 1.7) - 0.03, 0.0), on = step(0.5, q.a), lum = dot(q.rgb, vec3(0.3, 0.59, 0.11)) * on;
    all += w, a += on * w, slope += on * w * d, la += wd, detail += (lum - 0.35) * on * wd * d;
    float lively = w * smoothstep(0.16, 0.34, lum); around += q.rgb * lively, ca += lively;
  }
  if (a <= 0.001) { color = relief = vec4(0); return; }
  color = softPick(uSprites, p, cell, 0.3, 40.0, 0.0, 14.0);
  // The black lines take on some of the colour they surround, like the shade in a fold.
  if (ca > 0.02 && color.a > 0.0) {
    vec3 own = color.rgb / color.a; float black = 1.0 - smoothstep(0.10, 0.26, dot(own, vec3(0.3, 0.59, 0.11)));
    color.rgb = mix(own, around / ca * vec3(0.40, 0.33, 0.36), black * 0.75) * color.a;
  }
  slope /= all, detail /= la;
  vec2 g = slope * 1.25 + detail * 0.8; g.y = -g.y;  // towards the inside is uphill
  relief = vec4(normalize(vec3(-g, 0.55)) * 0.5 + 0.5, a / all);
}
)";

// What the variants of the scene need before the usual code.
#define HD2D_STYLE_HEAD_GLSL R"(
#ifdef STYLE
uniform sampler2D uLand;     // 1: the land with smooth limits, uFiner times as large
uniform sampler2D uSlope;    // of each pixel of the land, and in b how close dry land is
uniform sampler2D uPattern;  // repeats: r a net of cells, g and b clouds, fine and coarse
uniform sampler2D uFigure, uRelief; uniform vec4 uCells;  // where the cells of the figures begin in uSprites, and their size
bool merged() { return mat > 2.005 && mat < 2.015; }
#if STYLE == 1
)" HD2D_SOFT_GLSL R"(
vec4 whole(vec4 c) { return c.a > 0.85 ? c / c.a : c; }  // almost covered would mean a mark
vec4 softLand(vec2 p, vec4 lim) {
  vec4 own = texelFetch(uMap, clamp(ivec2(floor(p)), ivec2(lim.xy), ivec2(lim.zw) - 1), 0);
  if (own.a > 0.9 && own.a < 0.998) return own;  // a mark, no drawing
  vec2 cell = floor(p / 8.0) * 8.0; p = clamp(p, cell + 0.2, cell + 7.8);  // the next cell of the picture may lie elsewhere in the world
  if (mat > 1.2 && mat < 1.3) return own.a < 0.5 ? vec4(0) : own;  // a blade has one colour
  if (all(greaterThanEqual(p, lim.xy + 1.13)) && all(lessThanEqual(p, lim.zw - 1.13))) return whole(texture(uLand, p / vec2(textureSize(uMap, 0))));
  return whole(softPick(uMap, p, lim, 0.7, 11.0, 0.0, 10.0));  // next to it lies the drawing of something else
}
#endif
#endif
)"

// Light and material of the variants. Called with the colour of the drawing after all moods, day and night.
#define HD2D_STYLE_LIGHT_GLSL R"(
#ifdef STYLE
vec3 saturate3(vec3 c, float much) { return max(mix(vec3(dot(c, vec3(0.2126, 0.7152, 0.0722))), c, much), vec3(0)); }
#if STYLE == 2
// Which way a pixel of a figure faces, from how far its outline is away. z: 1 at the edge.
vec3 roundness() {
  ivec2 p = ivec2(floor(uv)); vec2 g = vec2(0); float edge = 0.0;
  for (int r = 1; r < 4; r++) {
    vec4 a = step(0.5, vec4(texelFetch(uSprites, p - ivec2(r, 0), 0).a, texelFetch(uSprites, p + ivec2(r, 0), 0).a, texelFetch(uSprites, p - ivec2(0, r), 0).a, texelFetch(uSprites, p + ivec2(0, r), 0).a));
    g += vec2(a.x - a.y, a.w - a.z); if (r == 1) edge = 1.0 - min(min(a.x, a.y), min(a.z, a.w));
  }
  return vec3(-g, edge);
}
#endif
vec3 styled(vec3 albedo, vec3 n, vec3 glow, vec3 ambient, bool pool, bool lamplit, bool shines, vec4 relief) {
  bool figure = mat > 1.5 && mat < 2.1, sky = mat > 0.1 && mat < 0.4;
  vec3 v = normalize(uEye - world), l = uSunDir, h = normalize(v + l), c;
  float s = sky || shines || lamplit ? 1.0 : mix(0.72, STYLE == 2 ? hardShadow() : shadow(), uSunPower);
  float leafy = smoothstep(1.7, 2.7, albedo.g / max(max(albedo.r, albedo.b), 0.002));  // grass and leaves, not green stone
  if (pool) {
    vec2 q = STYLE == 2 ? floor(world.xz) + 0.5 : world.xz;
    float blue = smoothstep(0.0, 0.10, (albedo.b - albedo.g) / max(albedo.b, 0.01));  // green pools stay green, and what is foul stays dark
    float level = smoothstep(0.8, 0.95, n.y), edge = 0.0, lit = clamp(dot(albedo, vec3(0.3, 0.59, 0.11)) * 9.0, 0.0, 1.0);  // it goes out with the picture
    // Two copies of the clouds run against each other: that never repeats before the eyes, and nothing slides along as a whole.
    vec3 one = texture(uPattern, q / 256.0 + vec2(uTime * 0.007, -uTime * 0.004)).rgb, two = texture(uPattern, q / 181.0 - vec2(uTime * 0.006, uTime * 0.0035) + 0.37).rgb;
#if STYLE == 1
    if (mat > 2.5) edge = texture(uSlope, uv / vec2(textureSize(uSlope, 0))).b * level * blue;
    vec3 deep = mix(albedo, vec3(dot(albedo, vec3(0.33))) * vec3(0.35, 1.0, 1.7), 0.35 * blue);
    float glint = texture(uPattern, q / vec2(230.0, 80.0) + vec2(uTime * 0.010, one.b * 0.04)).g * texture(uPattern, q / vec2(170.0, 66.0) - vec2(uTime * 0.008, 0.3)).g;
    vec3 r = normalize(vec3(one.g - 0.5, 2.2, two.g - 0.5));
    c = mix(deep * vec3(0.75, 1.15, 1.10), deep * mix(vec3(1.7), vec3(1.0, 2.4, 1.85), blue) + lit * blue * vec3(0.0, 0.02, 0.02), smoothstep(0.0, 0.55, edge) * 0.80 + 0.45 * (one.b + two.b - 0.72));
    c = c * (0.60 + 0.65 * s) + lit * level * (smoothstep(0.40, 0.50, glint) * 0.22 * vec3(0.85, 1.0, 1.0) + pow(max(dot(r, h), 0.0), 220.0) * s * 1.6 + smoothstep(0.48, 0.62, edge + 0.10 * sin(uTime * 1.2 + (q.x + q.y) * 0.05)) * 0.26);
#else
    if (mat > 2.5) edge = texelFetch(uSlope, ivec2(floor(uv)), 0).b * level * blue;
    vec3 deep = mix(albedo, vec3(dot(albedo, vec3(0.33))) * vec3(0.35, 1.0, 1.7), 0.35 * blue);
    float shade = 0.45 + 0.75 * s, band = floor((one.b + two.b) * 5.0) / 5.0, web = one.r + two.r;
    c = mix(deep * (0.66 + 0.46 * band), deep * vec3(0.8, 1.7, 1.45), 0.7 * floor(edge * 4.0) / 4.0) * shade;
    c += lit * level * (step(web, 0.42) * 0.075 * vec3(0.6, 0.9, 1.0) + step(0.60, edge + 0.06 * sin(uTime * 1.4 + (q.x + q.y) * 0.07)) * 0.20 + step(1.40, one.g + two.g) * s * vec3(0.62, 0.66, 0.62));
#endif
    return c * ambient + glow;
  }
#if STYLE == 1
  // Moulded: colours without grain, light that wraps around, a little gloss, bounce from below, a pale rim.
  if (merged()) { vec3 r = relief.xyz * 2.0 - 1.0; n = normalize(vec3(r.x, r.y * 0.86 + r.z * 0.42, r.z * 0.86 - r.y * 0.42)); }
  else if (figure) n = normalize(vec3(0, 0.55, 0.8));
  float ndl = dot(n, l), ndv = max(dot(n, v), 0.0), ndh = max(dot(n, h), 0.0), level = smoothstep(0.7, 0.95, n.y);
  albedo = mix(saturate3(albedo, 0.93) * 1.06, saturate3(albedo, 0.90) * mix(vec3(1.20, 0.92, 0.88), vec3(1.30, 0.90, 0.85), level), leafy);
  if (!figure && mat < 0.5) albedo *= 0.88 + 0.24 * texture(uPattern, world.xz / 900.0).b;
  if (lamplit) {  // only the shape is shown by the light, how bright it is the lamp decides
    c = albedo * (figure ? 1.05 + 0.35 * ndl : 1.25);
  } else {
    float wrap = clamp((ndl + 0.45) / 1.45, 0.0, 1.0);
    vec3 light = vec3(1.40, 1.27, 1.06) * wrap * s + mix(vec3(0.42, 0.34, 0.27), vec3(0.42, 0.52, 0.66), n.y * 0.5 + 0.5);
    c = albedo * light + (pow(ndh, figure ? 14.0 : 16.0) * (figure ? 0.10 : 0.11 - 0.06 * leafy) * s + pow(1.0 - ndv, 3.0) * (figure ? 0.22 : 0.10)) * vec3(1.0, 0.95, 0.85) * clamp(dot(albedo, vec3(3.0)), 0.0, 1.0);
  }
  if (merged()) c *= mix(0.80, 1.0, smoothstep(0.30, 0.75, relief.a));
#else
  // Each pixel keeps its place and gets a slope, light comes in steps.
  float level = n.y;
  if (figure) {
    if (lamplit || shines) return albedo * 1.12 * ambient + glow;
    vec3 r = merged() ? roundness() : vec3(0);
    float lit = clamp(0.62 + dot(r.xy, vec2(-0.10, 0.12)), 0.30, 1.0);
    c = albedo * (vec3(1.30, 1.08, 0.80) * floor(lit * 6.0 + 0.5) / 6.0 * (0.35 + 0.65 * s) + vec3(0.34, 0.40, 0.54));
    if (r.z > 0.5 && dot(r.xy, vec2(-0.6, 0.8)) > 0.5) c += s * uSunPower * vec3(0.85, 0.60, 0.26) * clamp(dot(albedo, vec3(5.0)), 0.16, 1.0);  // the sun draws its edge
    return c * ambient + glow;
  }
  if (lamplit) return albedo * 1.12 * ambient + glow;
  if (mat < 2.5 && !(mat > 1.2 && mat < 1.3)) {
    vec2 at = floor(uv), b = (mat < 1.5 ? texelFetch(uSlope, ivec2(at), 0).rg - 0.502 : vec2(0)) * 3.4 * step(limit.xy + 1.0, at) * step(at, limit.zw - 2.0);  // not towards another drawing
    n = normalize(n + (abs(n.x) > 0.7 ? vec3(0, 0, 1) : vec3(1, 0, 0)) * b.x + (n.y > 0.7 ? vec3(0, 0, 1) : vec3(0, -1, 0)) * b.y);
  }
  float ndl = clamp(dot(n, l), 0.0, 1.0), step_ = floor(ndl * 7.0 + 0.5) / 7.0;
  albedo *= mix(vec3(1), mix(vec3(0.92, 0.98, 0.70), vec3(1.10, 0.98, 0.66), ndl), leafy);
  c = albedo * (vec3(1.60, 1.34, 1.00) * step_ * s + mix(vec3(0.30, 0.28, 0.38), vec3(0.26, 0.38, 0.62), n.y * 0.5 + 0.5));
  if (leafy > 0.5 && level > 0.9) {  // the wind runs over the lawn in waves
    vec2 q = floor(world.xz) + 0.5; float wave = texture(uPattern, q / vec2(1500.0, 900.0) - vec2(uTime * 0.016, uTime * 0.005)).b;
    c += c * vec3(1.0, 0.75, 0.25) * (floor(smoothstep(0.50, 0.72, wave) * 4.0) / 4.0 * step(0.5, texture(uPattern, floor(q / vec2(1.0, 2.0)) * 0.3819).g) * 0.32 * s);
  }
#endif
  return c * ambient + glow * (STYLE == 1 ? 1.15 : 1.25);
}
#endif
)"

// After the scene. uSharp is the scene, uAux its depth, uTex the scene blurred for depth of field.
#define HD2D_STYLE_FINAL_GLSL R"(
#ifdef STYLE
uniform sampler2D uAux, uPattern; uniform vec3 uWindow;  // where one sees through what hides Link: its rim is no edge
uniform float uTime, uSun, uShine, uInside, uAcross;  // uAcross: how far the land has moved, the shafts stand still above it

vec3 at(vec2 q) { return texture(uSharp, q).rgb; }
float luma(vec3 c) { return sqrt(clamp(dot(c, vec3(0.3, 0.59, 0.11)), 0.0, 4.0)); }
#if STYLE == 1
// Steps along slanting edges are blended away.
vec3 smoothed(vec2 q) {
  vec2 px = 1.0 / vec2(textureSize(uSharp, 0)); vec3 m = at(q);
  float a = luma(at(q + px * vec2(-1, -1))), b = luma(at(q + px * vec2(1, -1))), c = luma(at(q + px * vec2(-1, 1))), d = luma(at(q + px)), e = luma(m);
  float lo = min(e, min(min(a, b), min(c, d))), hi = max(e, max(max(a, b), max(c, d)));
  if (hi - lo < 0.04) return m;
  vec2 way = vec2(-((a + b) - (c + d)), (a + c) - (b + d));
  way = clamp(way / (min(abs(way.x), abs(way.y)) + max((a + b + c + d) * 0.03125, 0.0078)), vec2(-8), vec2(8)) * px;
  vec3 one = 0.5 * (at(q - way / 6.0) + at(q + way / 6.0)), two = one * 0.5 + 0.25 * (at(q - way * 0.5) + at(q + way * 0.5));
  float l = luma(two); return l < lo || l > hi ? one : two;
}
// How the depth bends, outwards above 0. On a flat surface 1 / depth runs evenly over the screen.
float bends(vec2 q, float wide) {
  ivec2 size = textureSize(uAux, 0), i = ivec2(q * vec2(size)), top = size - 1; int w = max(int(wide + 0.5), 1);
  float m = 1.0 / texelFetch(uAux, clamp(i, ivec2(0), top), 0).r, sum = 0.0;
  for (int k = 0; k < 2; k++) {
    ivec2 o = k == 0 ? ivec2(w, 0) : ivec2(0, w);
    sum += clamp((2.0 * m - 1.0 / texelFetch(uAux, clamp(i + o, ivec2(0), top), 0).r - 1.0 / texelFetch(uAux, clamp(i - o, ivec2(0), top), 0).r) / m, -0.02, 0.02);
  }
  sum *= 0.5; return sign(sum) * max(abs(sum) - 0.0006, 0.0);
}
#endif
vec3 filmic(vec3 x) { return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0); }
vec3 shown(vec3 c, float keep) {  // mostly the brightness is bent, the hue stays
  float b = max(dot(c, vec3(0.30, 0.59, 0.11)), 1e-4); return mix(filmic(c), min(c * filmic(vec3(b)).r / b, vec3(1)), keep);
}
vec3 look(vec2 q) {
  vec3 c, shine = vec3(0); vec2 mid = q - 0.5;
  if (uShine > 0.5) shine = texture(uBloom, q).rgb, shine /= 1.0 + 0.8 * max(shine.r, max(shine.g, shine.b));
#if STYLE == 1
  vec4 soft = texture(uTex, q); float ao = texture(uAo, q).r, out_ = smoothstep(0.03, 0.22, soft.a);
  c = out_ < 1.0 ? smoothed(q) * (1.0 + clamp(bends(q, 2.5 * uSize.y / 900.0) * 45.0 * smoothstep(1.02, 1.10, distance(q * vec2(textureSize(uSharp, 0)), uWindow.xy) / max(uWindow.z, 0.01)), -0.18, 0.40)) : vec3(0);  // edges are rounded: they catch the light, and corners are filled
  c = mix(c * mix(vec3(ao * sqrt(ao)), vec3(1.0, 0.92, 0.9), 0.06 + 0.12 * ao), soft.rgb, out_);
  c = shown(c * 0.92 / (1.0 + (uInside > 0.5 ? 0.85 : 0.30) * dot(c, vec3(0.30, 0.59, 0.11))), 0.6); c += shine * 0.55 * (1.0 - 0.75 * c); c = pow(c, vec3(1.0 / 2.2)); c = mix(c, c * c * (3.0 - 2.0 * c), 0.10 * smoothstep(0.10, 0.45, luma(c)));
  c *= 1.0 + 0.45 * (1.0 - smoothstep(0.02, 0.30, dot(c, vec3(0.30, 0.59, 0.11))));  // what is dark stays readable
  c *= mix(vec3(0.98, 0.99, 1.05), vec3(1.03, 1.01, 0.95), smoothstep(0.1, 0.8, dot(c, vec3(0.33)))) * (1.0 - 0.30 * smoothstep(0.40, 0.90, length(mid)));
#else
  c = at(q) * 0.92; float b = dot(c, vec3(0.30, 0.59, 0.11));
  c *= (1.0 + 0.30 * b) / (0.94 + 0.62 * b);  // the brightest pixels come down, the rest stays
  if (uSun > 0.0) {  // light falls in from the upper left in shafts, in the steps of a game pixel
    float across = floor((q.x * uAspect + q.y * 0.62 + uAcross) * 190.0) / 190.0;
    c += uSun * smoothstep(0.50, 0.74, texture(uPattern, vec2(across * 0.16 + uTime * 0.0012, 0.31)).b) * smoothstep(0.10, 1.10, q.y + 0.25 - 0.25 * q.x) * vec3(0.105, 0.080, 0.040);
  }
  c += shine * 0.8 * (1.0 - 0.7 * min(c, vec3(1))); c = pow(clamp(c, 0.0, 1.0), vec3(1.0 / 2.2));
  c *= mix(vec3(0.93, 0.98, 1.10), vec3(1.05, 1.01, 0.93), clamp(b * 2.6, 0.0, 1.0)); c *= 1.0 - 0.55 * dot(mid, mid) * dot(mid, mid) * 2.0;
#endif
  return clamp(c, 0.0, 1.0);
}
#endif
)"
}  // namespace hd2d
