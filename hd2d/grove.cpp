// The clearing of the Master Sword. It is one single place, so its heights come from its drawing and a few
// measures: level ground, a stone platform with stairs and the pedestal. The leaves drawn around it are low
// undergrowth, behind them stand the trees: a trunk and a round crown put together from tufts of the drawing. Every pixel of the drawing gets its own height; row = depth - height.
#include <algorithm>
#include <cmath>

#include "hd2d/terrain.h"

static inline float Hypot(float x, float y) { return std::sqrt(x * x + y * y); }  // the library's own is ten times slower in a browser

namespace hd2d {
namespace {

float random(int a, int b) { uint32_t v = a * 374761393u + b * 668265263u; v = (v ^ (v >> 13)) * 1274126177u; return ((v ^ (v >> 16)) & 0xffff) / 65536.0f; }
constexpr float kMiddle = 42;  // height of a crown

constexpr int kCell = 8, kFar = 48;           // distances to the edge of the leaves are known up to here
constexpr float kPlatform = 6, kLeaves = 1.6f;  // heights

// Height of the stones at a corner of the pixels of the area.
float StoneAt(float x, float y) {
  if (x > 119.5f) x = 240 - x;  // both halves are the same; the middle is at 120
  // The outline: an octagon, below it the front of the platform.
  const float south = x < 80 ? 185 + (x - 48) : 217, north = x < 80 ? 128 - (x - 48) : 96;
  if (x < 48.5f || y < north + 0.5f || y > 221) return 0;
  float h = 0;
  if (x > 80 && x < 88 && y > 199) {  // the post beside the stairs: three knobs, each lower than the one behind it
    const float r = y - 199, own = r - 8 * std::min(std::floor(r / 8), 2.0f), top = 12 - 4 * std::min(std::floor(r / 8), 2.0f);
    return std::max(top - std::max(own - 3, 0.0f), 0.0f);
  }
  if (y >= south) return 0;
  if (x >= 88 && y > 201) {  // four stairs
    const float r = (217 - y) / 4, step = std::floor(r);
    h = std::min((step + std::min((r - step) * 4 / 1.5f, 1.0f)) * 1.5f, kPlatform);
  } else {
    h = std::min(kPlatform, south - y);
  }
  // The pedestal: at its back two steps lead up between its arms.
  if (x > 104 && y >= 136 && y < 168) {
    const float cut = x < 110 ? 162 + (x - 104) : 168;
    float top = std::min({ 11.0f, (x - 104) * 4, std::max(cut - y, 0.0f) });
    if (x > 112 && y < 146) top = y < 139 ? 0 : y < 142.5f ? 5 : 8;
    h += top;
  }
  return h;
}

}  // namespace

void Terrain::BuildGrove(const Hd2dScene &s) {
  const int n = w_ * h_, line = w_ * kCell, wide = line + 1, tall = h_ * kCell + 1, ox = kHd2dMargin * kCell, oy = ox;
  attr_.assign(s.attr, s.attr + n), from_.assign(n, -1), kind_.assign(n, kFlat), plains_.assign(n, 0);
  ground_.assign((w_ + 1) * (h_ + 1), 0), sea_ = ground_;
  deck_.assign(n, -1), stage_.assign(n, -1), ladder_.assign(n, -1), bank_.assign(n, -1);
  afloat_.assign(n, 0), sky_.assign(n, 0), raised_.assign(n, 0), stone_.assign(n, 0);
  spare_.clear(), banks_.clear(), forest_.assign(n, 0), crowns_.clear(), trees_.clear(), logs_.clear();
  abyss_ = yard_ = tower_ = -1;
  Paint(s);

  // What one can reach from the middle over grass and shadow is ground, up to the outlines of the leaves.
  auto colour = [&](int p) { return s.full_colours[paint_[p]] & 0x7fff; };
  auto rgb = [](int r, int g, int b) { return r | g << 5 | b << 10; };
  const int lawn = rgb(9, 19, 9), shade = rgb(6, 14, 6), tones[3] = { rgb(5, 19, 12), rgb(5, 16, 9), rgb(4, 13, 6) };
  std::vector<uint8_t> open(line * h_ * kCell, 0);
  std::vector<int> next{ (oy + 235) * line + ox + 128 };
  open[next[0]] = 1;
  for (size_t k = 0; k < next.size(); k++) {
    const int p = next[k], x = p % line - ox, y = p / line - oy;
    const int beside[4] = { x > 0 ? p - 1 : p, x < 255 ? p + 1 : p, y > 0 ? p - line : p, y < 511 ? p + line : p };
    for (int c : beside)
      if (!open[c] && (!paint_[c] || colour(c) == lawn || colour(c) == shade)) open[c] = 1, next.push_back(c);
  }
  // Beyond the drawing the woods go on in its three greens.
  int tone[3] = { -1, -1, -1 };
  for (int y = oy; y < oy + 512; y++)
    for (int x = ox; x < ox + 256; x++)
      for (int k = 0; k < 3; k++)
        if (tone[k] < 0 && paint_[y * line + x] && colour(y * line + x) == tones[k]) tone[k] = y * line + x;
  // In the flash of the sword all colours are gone. Then it stays as it was.
  static std::vector<uint8_t> known;
  static int known_tone[3];
  if (tone[0] >= 0 && tone[1] >= 0 && tone[2] >= 0 && next.size() > 20000) known = open, std::copy(tone, tone + 3, known_tone);
  else if (known.size() == open.size()) open = known, std::copy(known_tone, known_tone + 3, tone);
  // Everything enclosed by it belongs to it: the platform, the path, flowers. The leaves are what hangs together with the woods.
  std::vector<uint8_t> leaves(open.size(), 0);
  next.clear();
  for (int y = 0; y < h_ * kCell; y++)
    for (int x = 0; x < line; x++)
      if (x < ox || x >= ox + 256 || y < oy || y >= oy + 512) leaves[y * line + x] = 1;
      else if ((x == ox || x == ox + 255 || y == oy) && !open[y * line + x]) leaves[y * line + x] = 1, next.push_back(y * line + x);
  auto in_log = [&](int x, int y) { return x >= ox + 112 && x < ox + 160 && y >= oy + 478; };
  for (size_t k = 0; k < next.size(); k++) {
    const int p = next[k], x = p % line;
    for (int c : { p - 1, p + 1, p - line, p + line })
      if (!leaves[c] && !open[c] && c / line < oy + 512 && !in_log(c % line, c / line)) leaves[c] = 1, next.push_back(c);
    (void)x;
  }
  // How far each corner is from the edge: first along the columns, then over the rows.
  std::vector<uint8_t> up(wide * tall, 0);
  auto inside = [&](int x, int y) {
    for (int k = 0; k < 4; k++)
      if (!leaves[std::min(std::max(y - (k >> 1), 0), tall - 2) * line + std::min(std::max(x - (k & 1), 0), line - 1)]) return false;
    return true;
  };
  for (int x = 0; x < wide; x++) {
    int d = kFar;
    for (int y = 0; y < tall; y++) d = inside(x, y) ? std::min(d + 1, kFar) : 0, up[y * wide + x] = (uint8_t)d;
    d = kFar;
    for (int y = tall - 1; y >= 0; y--) d = up[y * wide + x] ? std::min(d + 1, kFar) : 0, up[y * wide + x] = (uint8_t)std::min<int>(d, up[y * wide + x]);
  }
  const int lo_x = kHd2dMargin - 12, hi_x = kHd2dMargin + 32 + 12, lo_y = kHd2dMargin - 16, hi_y = kHd2dMargin + 64 + 14;
  std::vector<float> away(wide * tall, (float)kFar), high(wide * tall, 0);
  for (int y = lo_y * kCell; y <= hi_y * kCell; y++) {
    for (int x = lo_x * kCell; x <= hi_x * kCell; x++) {
      int best = kFar * kFar;
      for (int k = -kFar; k <= kFar; k++) {
        const int d = up[y * wide + std::min(std::max(x + k, 0), wide - 1)];
        best = std::min(best, k * k + d * d);
      }
      const float d = std::sqrt((float)best);
      away[y * wide + x] = d;
      float h = std::min(0.4f * d, kLeaves);
      const float ax = (float)(x - ox), ay = (float)(y - oy);
      if (best == 0) h = StoneAt(ax, ay);
      high[y * wide + x] = h;
    }
  }
  // One can walk on all of it except the woods, but there nobody gets to.
  for (int y = lo_y; y < hi_y; y++)
    for (int x = lo_x; x < hi_x; x++) {
      std::array<float, 81> drop;
      bool any = false;
      for (int k = 0; k < 81; k++) drop[k] = -high[(y * kCell + k / 9) * wide + x * kCell + k % 9], any |= drop[k] != 0;
      if (any) bank_[I(x, y)] = (int)banks_.size(), banks_.push_back(drop);
    }

  const int dark_ground = std::max(tone[2], 0);
  int under = std::max(tone[2], 0);  // shadow on the lawn, for below the stump
  for (int y = oy + 440; y < oy + 480; y++)
    if (!paint_[y * line + ox + 136]) under = y * line + ox + 136;

  verts_.clear(), fires_.clear();
  row_start_[0].assign(2, 0);
  row_start_[1].assign(1, 0);
  for (int cy = 0; cy < h_; cy++) {
    for (int cx = lo_x; cx < hi_x && cy >= lo_y && cy < hi_y; cx++) {
      const int px = cx * kCell, py = cy * kCell;
      const bool drawn = cx >= kHd2dMargin && cx < kHd2dMargin + 32 && cy >= kHd2dMargin && cy < kHd2dMargin + 64;
      auto h = [&](int x, int y) { return high[std::min(std::max(y, 0), tall - 1) * wide + std::min(std::max(x, 0), wide - 1)]; };
      bool flat = true;
      float near = kFar;
      for (int k = 0; k < 81; k++) flat &= h(px + k % 9, py + k / 9) == h(px, py), near = std::min(near, away[(py + k / 9) * wide + px + k % 9]);
      const int step = flat ? 8 : drawn && near < 14 ? 1 : 2;
      for (int y = py; y < py + kCell; y += step) {
        for (int x = px; x < px + kCell; x += step) {
          Vertex q[4];
          const int l = x - step, r = x + 2 * step, t = y - step, b = y + 2 * step;
          const float dx = flat ? 0 : (h(r, y) + h(r, y + step) - h(l, y) - h(l, y + step)) / (2.0f * (r - l));
          const float dy = flat ? 0 : (h(x, b) + h(x + step, b) - h(x, t) - h(x + step, t)) / (2.0f * (b - t));
          const float ny = std::max(1 + dy, 0.1f), len = std::sqrt(dx * dx * ny * ny + ny * ny + dy * dy);
          int from = -1;
          bool bare = !drawn;  // the ground below the trees
          for (int k = 0; k < 9 && !bare && away[y * wide + x] > 4; k++) {
            const int p = (y + k / 3 - 1) * line + x + k % 3 - 1, c = colour(p);
            if (!paint_[p] || (c != tones[0] && c != tones[1] && c != tones[2])) break;
            bare = k == 8;
          }
          if (in_log(x, y) && !open[y * line + x]) {  // it stands there itself, see below
            from = under;
          } else if (bare || away[y * wide + x] > 3) {
            from = dark_ground;
          }
          for (int k = 0; k < 4; k++) {
            const int vx = x + (k > 1 ? step : 0), vy = y + (k == 1 || k == 2 ? step : 0);
            Vertex &v = q[k];
            v = Vertex{};
            v.y = h(vx, vy), v.x = (float)(x0_ + vx), v.z = y0_ + vy + v.y;
            v.u = (float)vx, v.v = (float)vy, v.u1 = (float)line, v.v1 = (float)(h_ * kCell);
            if (from >= 0) v.u = from % line + 0.5f, v.v = from / line + 0.5f;
            v.nx = -dx * ny / len, v.ny = ny / len, v.nz = -dy / len;
            v.material = kMatGround;
          }
          if (step > 1)  // a little larger, or gaps show next to cells of smaller faces
            for (int k = 0; k < 4; k++) q[k].x += k < 2 ? -0.04f : 0.04f, q[k].z += k == 0 || k == 3 ? -0.04f : 0.04f;
          Quad(q[0], q[1], q[2], q[3]);
        }
      }
    }
    row_start_[1].push_back((int)verts_.size());
  }
  // The trees stand as close to the clearing as their crowns allow: these hide no more than its edge.
  struct Tree { float x, z, size; };
  std::vector<Tree> trees;
  struct Place { float d; int x, y; };
  std::vector<Place> places;
  for (int y = oy - 84; y < oy + 560; y += 4)
    for (int x = ox - 84; x <= ox + 340; x += 4) places.push_back({ away[y * wide + x], x, y });
  std::stable_sort(places.begin(), places.end(), [](const Place &a, const Place &b) { return a.d < b.d; });
  for (const Place &p : places) {
    if (p.d < 7) continue;
    const float size = 25 + 7 * random(p.x, p.y);
    bool fits = true;
    for (const Tree &o : trees) fits &= Hypot(o.x - p.x, (o.z - p.y) * 1.25f) > 0.72f * (o.size + size);
    const float over = p.y - kMiddle * 1.07f;  // the ground it is seen in front of
    for (int k = 0; k < 24 && fits; k++) {
      const float turn = k * 0.2618f;
      for (float far : { 0.45f, 0.8f }) {
        const int gx = (int)(p.x + far * size * std::cos(turn)), gy = (int)(over + far * size * 1.3f * std::sin(turn));
        if (gx >= ox && gx < ox + 256 && gy >= oy && gy < oy + 512) fits &= leaves[gy * line + gx] || in_log(gx, gy);
      }
    }
    // Nothing in front of the way out.
    if (fits && p.y > oy + 470) fits = std::fabs(p.x - (ox + 136)) > size + 22;
    if (fits) trees.push_back({ (float)p.x, (float)p.y, size });
  }
  int dark = std::max(tone[2], 0);
  for (int y = oy + 30; y < oy + 47; y++)
    for (int x = ox + 86; x < ox + 106; x++)
      if (leaves[y * line + x] && colour(y * line + x) == rgb(5, 8, 5)) dark = y * line + x;
  auto style = [&](float x, float h, float z, float u, float v, float sway, float nx, float ny, float nz) {
    Vertex q{};
    q.x = x0_ + x, q.y = h, q.z = y0_ + z, q.u = u, q.v = v, q.u1 = (float)line, q.v1 = (float)(h_ * kCell);
    q.nx = nx, q.ny = ny, q.nz = nz, q.material = sway > 0 ? -sway : kMatGround;
    return q;
  };
  CrownArt &art = crown_art_;
  art.bark_u = ox + 112, art.bark_v = oy + 488;
  int bright = std::max(tone[0], 0);
  for (int y = oy + 60; y < oy + 440 && colour(bright) != lawn; y++)
    for (int x = ox + 40; x < ox + 216; x++)
      if (open[y * line + x] && paint_[y * line + x] && colour(y * line + x) == lawn) { bright = y * line + x; break; }
  static uint8_t greens[5];  // stays while the flash of the sword takes all colours away
  if (colour(dark) == rgb(5, 8, 5)) {
    const int from[5] = { dark, std::max(tone[2], 0), std::max(tone[1], 0), std::max(tone[0], 0), bright };
    for (int k = 0; k < 5; k++) greens[k] = paint_[from[k]];
  }
  PaintLeaves(greens);
  // Bushes stand close together along the edge of the lawn, instead of the leaves that are drawn there.
  std::vector<Tree> bushes;
  for (const Place &p : places) {
    if (p.d < 4 || in_log(p.x, p.y) || (p.y > oy + 450 && std::fabs(p.x - (ox + 136.0f)) < 34)) continue;
    const float size = 11 + 3.9f * random(p.x + 3, p.y);
    bool fits = true;
    for (const Tree &o : bushes) fits &= Hypot(o.x - p.x, (o.z - p.y) * 1.6f) > 0.52f * (o.size + size);
    // Not those that a crown in front of them hides completely.
    for (const Tree &o : trees) fits &= o.z < p.y || Hypot(o.x - p.x, o.z - kMiddle * 1.07f - (p.y - 6)) > 0.95f * o.size - size;
    if (fits) bushes.push_back({ (float)p.x, (float)p.y, size });
  }
  trees.insert(trees.end(), bushes.begin(), bushes.end());
  std::sort(trees.begin(), trees.end(), [](const Tree &a, const Tree &b) { return a.z < b.z; });
  row_start_[2].clear();
  size_t next_tree = 0;
  for (int cy = 0; cy < h_; cy++) {
    row_start_[2].push_back((int)verts_.size());
    if (cy == kHd2dMargin + 62) {
      // The hollow stump one comes and goes through, built of whole pixels: a level oval rim, and around and inside
      // of it the drawn bark, upright.
      constexpr int kHigh = 12, kLeft = 112, kTop = 486, kWide = 48, kDeep = 26;
      const float dark[2] = { 136, 488 }, bright[2] = { 136, 492 }, light[2] = { 136, 484 }, bark[2] = { 136, 500 };
      auto part = [&](int x, int z) {  // 0 outside, 1 rim, 2 hole
        const float a = x + 0.5f - kWide / 2, b = z + 0.5f - kDeep / 2;
        return a * a / (17.6f * 17.6f) + b * b / (8.2f * 8.2f) < 1 ? 2 : a * a / (23.7f * 23.7f) + b * b / (13.1f * 13.1f) < 1 ? 1 : 0;
      };
      // One pixel, from corner a over b to c, in the colour the drawing has at (u, v).
      struct Vec3 { float x, y, z; };
      auto dot = [&](Vec3 a, Vec3 b, Vec3 c, float u, float v, float nx, float ny, float nz) {
        auto at = [&](const Vec3 &p) { return style(ox + kLeft + p.x, p.y, oy + kTop + p.z, ox + u + 0.5f, oy + v + 0.5f, 0, nx, ny, nz); };
        Quad(at(a), at(b), at(c), at({ a.x + c.x - b.x, a.y + c.y - b.y, a.z + c.z - b.z }));
      };
      for (int z = 0; z < kDeep; z++)
        for (int x = 0; x < kWide; x++) {
          const int here = part(x, z);
          if (!here) continue;
          const float X = (float)x, Z = (float)z, h = here == 1 ? kHigh : 0.2f;
          const float *c = dark;
          if (here == 1) {
            const float a = std::atan2((z + 0.5f - kDeep / 2) * 1.75f, x + 0.5f - kWide / 2), seam = a / 0.7854f + 0.5f;
            const bool rim = !part(x - 1, z) || !part(x + 1, z) || !part(x, z - 1) || !part(x, z + 1);
            const bool hole = part(x - 1, z) == 2 || part(x + 1, z) == 2 || part(x, z - 1) == 2 || part(x, z + 1) == 2;
            c = rim || std::fabs(seam - std::round(seam)) < 0.045f ? dark : hole ? bark : z > kDeep / 2 ? bright : light;
            // its rings
            const float p = (x + 0.5f - kWide / 2) / 23.7f, q = (z + 0.5f - kDeep / 2) / 13.1f, ring = p * p + q * q;
            if (c != dark && ring > 0.70f && ring < 0.79f && random(x / 5, z / 3) < 0.75f) c = bark;
          }
          dot({ X, h, Z }, { X, h, Z + 1 }, { X + 1, h, Z + 1 }, c[0], c[1], 0, 1, 0);
          if (here == 2) continue;
          // The drawing has leaves in front of the sides of the bark, so there it is repeated.
          int column = x + kLeft;
          if (column > 151) column = 271 - column;
          if (column < 120) column = 239 - column;
          for (int y = 0; y < kHigh; y++) {
            const float top = (float)(kHigh - y), low = top - 1;
            const float in_u = y < 6 ? X + kLeft : dark[0], in_v = y < 6 ? 482.0f + y : dark[1];
            const float *side = y < 5 ? bark : dark;
            const int s = part(x, z + 1), l = part(x - 1, z), r = part(x + 1, z);
            if (s == 0) dot({ X, top, Z + 1 }, { X, low, Z + 1 }, { X + 1, low, Z + 1 }, column, 495.0f + y, 0, 0.45f, 1);
            if (s == 2) dot({ X, top, Z + 1 }, { X, low, Z + 1 }, { X + 1, low, Z + 1 }, in_u, in_v, 0, 0.45f, 1);
            if (l == 0) dot({ X, top, Z }, { X, low, Z }, { X, low, Z + 1 }, column, 495.0f + y, 0, 0.45f, 1);
            if (r == 0) dot({ X + 1, top, Z + 1 }, { X + 1, low, Z + 1 }, { X + 1, low, Z }, column, 495.0f + y, 0, 0.45f, 1);
            if (l == 2) dot({ X, top, Z }, { X, low, Z }, { X, low, Z + 1 }, side[0], side[1], 0, 0.45f, 1);
            if (r == 2) dot({ X + 1, top, Z + 1 }, { X + 1, low, Z + 1 }, { X + 1, low, Z }, side[0], side[1], 0, 0.45f, 1);
          }
        }
    }
    for (; next_tree < trees.size() && trees[next_tree].z < (cy + 1) * kCell; next_tree++) {
      const Tree &tree = trees[next_tree];
      EmitCrown({ tree.x, tree.z, tree.size, 0 }, art);
    }
  }
  row_start_[2].push_back((int)verts_.size());
}

// The cushions of leaves that crowns and bushes are made of, painted pixel by pixel into spare cells of the map's
// texture: light on the back, dark below, with a ragged edge of single leaves. Twelve large ones, then twelve small.
void Terrain::PaintLeaves(const uint8_t (&greens)[5]) {
  CrownArt &art = crown_art_;
  const int first = (int)spare_.size() / w_, line = w_ * kCell, big = w_ / 6, small = w_ / 3;
  const int big_rows = (12 + big - 1) / big * 5, rows = big_rows + (12 + small - 1) / small * 3 + 1;
  std::vector<uint8_t> out(rows * kCell * line, 0);
  for (int n = 0; n < 24; n++) {
    const bool large = n < 12;
    const float a = large ? 14.0f + n / 3 * 3 : 7.0f + (n - 12) / 4 * 2, b = a * (large ? 0.62f : 0.72f);
    const int seed = n * 37 + 11, wide = (int)a, top = -(int)std::ceil(b * 1.15f), low = (int)std::ceil(b * 0.8f) + 6;
    const int u = (large ? n % big * 6 : (n - 12) % small * 3) * kCell + 1, v = (large ? n / big * 5 : big_rows + (n - 12) / small * 3) * kCell + 1;
    art.cushions[n] = { u, (h_ + first) * kCell + v, wide, top, low };
    const int across = 2 * wide, deep = low - top;
    std::vector<int8_t> art_of(across * deep, -1);
    auto put = [&](int x, int y, int c) { if (x >= -wide && x < wide && y >= top && y < low) art_of[(y - top) * across + x + wide] = (int8_t)c; };
    auto has = [&](int x, int y) { return x >= -wide && x < wide && y >= top && y < low && art_of[(y - top) * across + x + wide] >= 0; };
    for (int y = top; y < low; y++)  // the shade inside, all of it behind leaves
      for (int x = -wide; x < wide; x++) {
        const float p = (x + 0.5f) / (a - 3), q = (y + 0.5f) / (y < 0 ? b - 2 : 0.75f * b);
        if (p * p + q * q < 1) put(x, y, y > 0 ? 0 : 1);
      }
    // Tufts of leaves without any order, from the back to the front, each in front of the ones above it.
    struct Tuft { float x, y; int own; };
    std::vector<Tuft> tufts;
    for (int k = 0; k < 900; k++) {
      const float x = (2 * random(k, seed) - 1) * (a - 3), y = -b + random(k, seed + 1) * b * 1.85f;
      const float p = x / (a - 2.5f), q = y / (y < 0 ? b : 0.85f * b);
      if (p * p + q * q > 1) continue;
      bool free = true;
      for (const Tuft &o : tufts) free &= std::fabs(o.x - x) * 0.72f + std::fabs(o.y - y) > 2.7f;
      if (free) tufts.push_back({ x, y, k });
    }
    std::sort(tufts.begin(), tufts.end(), [](const Tuft &l, const Tuft &r) { return l.y < r.y; });
    static const char *const kTuft[5][6] = {
      { "..XXX...", ".XXXXXX.", "XXXXXXXX", "XX.XXXX.", "X...XX..", "....X..." },
      { "...XX...", ".XXXXX..", "XXXXXXX.", ".XXXX.XX", ".XX....X", ".X......" },
      { "..XX....", ".XXXXX..", "XXXXXXX.", "XXX.XX..", ".X......", "........" },
      { "...XXX..", "..XXXXX.", ".XXXXXXX", "..XX.XXX", "..X...X.", "........" },
      { "........", "..XXXX..", ".XXXXXX.", "XXXXXXXX", ".X.XX.X.", "...X...." } };
    for (const Tuft &tuft : tufts) {
      const char *const *look = kTuft[(int)(random(tuft.own, seed + 2) * 5) % 5];
      const bool mirrored = random(tuft.own, seed + 3) < 0.5f;
      const float p = tuft.x / a, q = tuft.y / b;
      const float light = 2.75f - 2.1f * q - 0.6f * p - 0.6f * p * p + 1.1f * (random(tuft.own, seed + 4) - 0.5f);
      const int base = std::min(std::max((int)std::floor(light), 1), 3);
      const int x0 = (int)std::lround(tuft.x) - 4, y0 = (int)std::lround(tuft.y) - 2;
      auto part = [&](int x, int y) { return x >= 0 && x < 8 && y >= 0 && y < 6 && look[y][mirrored ? 7 - x : x] == 'X'; };
      for (int y = 0; y < 7; y++)
        for (int x = 0; x < 8; x++) {
          if (part(x, y)) {
            const bool upper = !part(x, y - 1), lower = !part(x, y + 1);
            put(x0 + x, y0 + y, std::min(std::max(base + (upper && base > 1 ? 1 : 0) - (lower ? 1 : 0), 0), 4));
          } else if (part(x, y - 1) && has(x0 + x, y0 + y)) {
            put(x0 + x, y0 + y, std::max(base - 2, 0));  // its shadow on the leaves below
          }
        }
    }
    for (int y = 0; y < deep; y++)
      for (int x = 0; x < across; x++) {
        int c = art_of[y * across + x];
        if (c < 0) continue;
        if (y + top > 0 && (y + 1 == deep || art_of[(y + 1) * across + x] < 0)) c = 0;
        out[(v + y) * line + u + x] = greens[c];
      }
  }
  for (int k = 0; k < 5; k++) {  // and a cell of each green
    art.tone[k][0] = k * kCell + 3, art.tone[k][1] = (h_ + first + rows - 1) * kCell + 3;
    for (int p = 0; p < 64; p++) out[((rows - 1) * kCell + p / 8) * line + k * kCell + p % 8] = greens[k];
  }
  painted_.clear();
  spare_.resize((first + rows) * w_, SpareCell{ 0, 0, SpareCell::kEmpty });
  for (int y = 0; y < rows; y++)
    for (int x = 0; x < w_; x++) {
      std::array<uint8_t, 64> cell;
      for (int p = 0; p < 64; p++) cell[p] = out[(y * kCell + p / 8) * line + x * kCell + p % 8];
      if (std::all_of(cell.begin(), cell.end(), [](uint8_t c) { return !c; })) continue;
      painted_.push_back(cell);
      spare_[(first + y) * w_ + x] = { (uint16_t)painted_.size(), 0, SpareCell::kPainted };
    }
  art.high = h_ + first + rows;
}

void Terrain::EmitCrown(const Crown &tree, const CrownArt &art) {
  // Directions of the picture, in a world where heights are 1.22 times as large.
  const float kSin = std::sin(leaf_pitch_), kCos = std::cos(leaf_pitch_), kTall = 1.22f;
  leaves_ = true;
  auto style = [&](float x, float h, float z, float u, float v, float sway, float nx, float ny, float nz) {
    Vertex q{};
    q.x = x0_ + x, q.y = h + tree.lift, q.z = y0_ + z + tree.lift, q.u = u, q.v = v, q.u1 = (float)(w_ * kCell), q.v1 = (float)(art.high * kCell);
    q.nx = nx, q.ny = ny, q.nz = nz, q.material = sway > 0 ? -sway : kMatGround;
    return q;
  };
  // Its trunk, with the bark of the hollow log: thick, on spreading roots, and a little crooked.
  const float lean = tree.size < 15 ? 0 : 14 * (random((int)tree.x, (int)tree.z + 5) - 0.5f);
  auto trunk = [&] {
    static const float kUp[4] = { 0, 6, 17, 36 }, kThick[4] = { 13, 8.5f, 7, 7.5f }, kBark[4] = { 23, 17, 9, 17 };
    for (int k = 0; k < 10; k++) {
      const float a = k * 0.62832f, b = a + 0.62832f, u = art.bark_u + 6 + (k < 5 ? k : 9 - k) * 3.0f;
      auto at = [&](int step, float turn, float tu) {
        const float r = kThick[step] * (step ? 1 : 0.82f + 0.30f * (k & 1)), off = lean * std::pow(kUp[step] / 36, 1.5f);
        return style(tree.x + off + r * std::sin(turn), kUp[step], tree.z + r * std::cos(turn), tu, art.bark_v + kBark[step], 0, std::sin(turn), 0.4f, std::cos(turn));
      };
      for (int part = 0; part < 3; part++) Quad(at(part + 1, a, u), at(part, a, u), at(part, b, u + 3), at(part + 1, b, u + 3));
    }
  };
  // sx to the right, sy down, in the picture; the side of the ball towards the camera.
  auto ball = [&](float sx, float sy, float size, float *n) {
    const float to_us = std::sqrt(std::max(1 - sx * sx - sy * sy, 0.0f));
    n[0] = sx, n[1] = -sy * kCos + to_us * kSin, n[2] = sy * kSin + to_us * kCos;
    return std::array<float, 3>{ tree.x + lean + size * n[0], kMiddle + size * 0.85f * n[1] / kTall, tree.z + size * n[2] };
  };
  // One of the painted cushions as a single surface that faces the camera and hangs over the ones below it.
  auto cushion = [&](const std::array<float, 3> &p, float a, int seed, float sway) {
    const bool small = a < 12.5f;
    const int size = small ? std::min(std::max((int)std::lround((a - 7) / 2), 0), 2) : std::min(std::max((int)std::lround((a - 14) / 3), 0), 3);
    const Cushion &c = art.cushions[small ? 12 + size * 4 + (seed & 3) : size * 3 + (unsigned)seed % 3];
    const bool mirrored = seed & 8;
    Vertex q[4];
    for (int k = 0; k < 4; k++) {
      const bool right = k > 1, under = k == 1 || k == 2;
      const float dx = (float)(right ? c.wide : -c.wide), dy = (float)(under ? c.low : c.top), ahead = 4 + 0.62f * dy;
      const float nx = 0.45f * dx / c.wide, ny = under ? 0.8f : 1, nz = under ? 0.6f : 0, len = std::sqrt(nx * nx + ny * ny + nz * nz);
      q[k] = style(p[0] + dx, p[1] + (ahead * kSin - dy * kCos) / kTall, p[2] + ahead * kCos + dy * kSin, (float)c.u + (right != mirrored ? 2 * c.wide : 0), (float)c.v + (under ? c.low - c.top : 0), 0, nx / len, ny / len, nz / len);
      q[k].material = -5 - sway;
      q[k].u0 = (float)c.u, q[k].v0 = (float)c.v, q[k].u1 = (float)(c.u + 2 * c.wide), q[k].v1 = (float)(c.v + c.low - c.top);
    }
    Quad(q[0], q[1], q[2], q[3]);
  };
  const int seed = (int)(tree.x * 7 + tree.z * 13);
  if (tree.size < 15) {  // a bush: three small cushions close to the ground
    for (int k = 0; k < 3; k++) {
      const float side = (k == 0 ? 0 : k == 1 ? -0.62f : 0.62f) * tree.size + 2 * random(seed, k);
      cushion({ tree.x + side, k ? 5.0f : 9.0f, tree.z + (k ? 2.5f : -1.5f) }, tree.size * (k ? 0.62f : 0.78f), seed + k * 5, 0.5f);
    }
    return;
  }
  trunk();
  for (int ring = 0; ring < 6; ring++)  // the dark inside of the crown
    for (int k = 0; k < 18; k++) {
      Vertex q[4];
      for (int c = 0; c < 4; c++) {
        const float far = std::sin((ring + (c == 1 || c == 2)) * 0.2618f), turn = (k + (c > 1)) * 0.34907f;
        float n[3];
        const auto p = ball(far * std::cos(turn), far * std::sin(turn), tree.size * 0.66f, n);
        q[c] = style(p[0], p[1], p[2], art.tone[0][0] + 0.5f, art.tone[0][1] + 0.5f, 1.3f, n[0], n[1], n[2]);
      }
      Quad(q[0], q[1], q[2], q[3]);
    }
  static const float kAt[8][3] = { { 0.04f, -0.74f, 0.60f }, { -0.60f, -0.36f, 0.56f }, { 0.62f, -0.30f, 0.56f }, { 0.02f, -0.06f, 0.66f },
                                   { -0.70f, 0.22f, 0.50f }, { 0.70f, 0.28f, 0.50f }, { -0.26f, 0.58f, 0.56f }, { 0.36f, 0.66f, 0.46f } };
  for (int k = 7; k >= 0; k--) {  // the front ones first
    const float sx = (seed & 1 ? -1 : 1) * kAt[k][0] + 0.12f * (random(seed, k) - 0.5f), sy = kAt[k][1] + 0.12f * (random(seed + 1, k) - 0.5f);
    float n[3];
    const auto p = ball(sx * 0.95f, sy * 0.95f, tree.size, n);
    cushion(p, tree.size * (kAt[k][2] + 0.08f * random(seed + 2, k)), seed + k * 11, 1.3f);
  }
}

// The woods at Zora's waterfall: the same trees as around the clearing, on ground with low leaves. They cover
// nothing but their own ground.
void Terrain::FindForest(const Hd2dScene &s) {
  crowns_.clear(), painted_.clear();
  if (!s.falls) return;
  // Their drawing is only on the map of the clearing, but its tiles are here as well.
  static const uint16_t kLeaf[3][4] = { { 0xbd2f, 0xbd19, 0xfd19, 0xfd2f }, { 0xbd1f, 0xbd09, 0xfd09, 0xfd1f }, { 0xbd0e, 0xbd0f, 0xfd0f, 0xfd0e } };
  static const uint16_t kBark[3][6] = { { 0x3176, 0x3177, 0x316c, 0x716c, 0x7177, 0x7176 }, { 0x3d63, 0x3170, 0x317c, 0x717c, 0x7161, 0x7d63 }, { 0x3d73, 0xb170, 0xb17f, 0xf17f, 0x7171, 0x7d73 } };
  const int line = w_ * kCell, tall = h_ * kCell, first = (int)spare_.size() / w_;
  spare_.resize((first + 3) * w_, SpareCell{ 0, 0, SpareCell::kEmpty });
  auto pixel = [&](uint16_t word, int x, int y) {
    const uint16_t *tile = s.vram + s.bg_tile_addr + (word & 0x3ff) * 16;
    const int k = word & 0x4000 ? x : 7 - x, row = word & 0x8000 ? 7 - y : y;
    return (tile[row] >> k & 1) | (tile[row] >> (k + 8) & 1) << 1 | (tile[row + 8] >> k & 1) << 2 | (tile[row + 8] >> (k + 8) & 1) << 3 | (word >> 10 & 7) << 4;
  };
  auto grass = [&](int c) {  // lawn, with or without a shadow
    const int rgb = s.full_colours[c] & 0x7fff;
    return !(c & 15) || rgb == (9 | 19 << 5 | 9 << 10) || rgb == (6 | 14 << 5 | 6 << 10);
  };
  for (int y = 0; y < 3; y++) {
    for (int x = 0; x < 4; x++) spare_[(first + y) * w_ + x] = { kLeaf[y][x], 0, SpareCell::kWhole };
    for (int x = 0; x < 6; x++) spare_[(first + y) * w_ + 4 + x] = { kBark[y][x], 0, SpareCell::kWhole };
  }
  CrownArt &art = crown_art_;
  art = {};
  art.bark_u = 4 * kCell, art.bark_v = (h_ + first) * kCell;
  static const int kGreens[5] = { 5 | 8 << 5 | 5 << 10, 4 | 13 << 5 | 6 << 10, 5 | 16 << 5 | 9 << 10, 5 | 19 << 5 | 12 << 10, 9 | 19 << 5 | 9 << 10 };
  uint8_t greens[5] = {};
  for (int y = 0; y < 3 * kCell; y++)
    for (int x = 0; x < 4 * kCell; x++) {
      const int c = pixel(kLeaf[y / 8][x / 8], x % 8, y % 8);
      for (int k = 0; k < 5; k++)
        if ((c & 15) && (s.full_colours[c] & 0x7fff) == kGreens[k]) greens[k] = (uint8_t)c;
    }
  for (int k = 0; k < 4; k++)
    if (!greens[k + 1]) greens[k + 1] = greens[k];
  PaintLeaves(greens);
  // How far it is to the next open pixel, first along the columns.
  constexpr int kFar = 40, kBeyond = 110;
  const int lo = kHd2dMargin * kCell - kBeyond, hi_x = (w_ - kHd2dMargin) * kCell + kBeyond, hi_y = (h_ - kHd2dMargin) * kCell + kBeyond;
  const int edge = (h_ - kHd2dMargin) * kCell;
  std::vector<uint8_t> up(line * tall, 0);
  for (int x = lo - kFar; x < hi_x + kFar; x++) {
    auto leaf = [&](int y) { return forest_[I(x / kCell, y / kCell)] && (y >= edge || !grass(paint_[y * line + x])); };
    int d = kFar;
    for (int y = 0; y < tall; y++) d = leaf(y) ? std::min(d + 1, kFar) : 0, up[y * line + x] = (uint8_t)d;
    d = kFar;
    for (int y = tall - 1; y >= 0; y--) d = up[y * line + x] ? std::min(d + 1, kFar) : 0, up[y * line + x] = (uint8_t)std::min<int>(d, up[y * line + x]);
  }
  struct Place { float d; int x, y; };
  std::vector<Place> places;
  for (int y = lo; y < hi_y; y += 4)
    for (int x = lo; x < hi_x; x += 4) {
      if (!up[y * line + x]) continue;
      int best = kFar * kFar;
      for (int k = -kFar; k <= kFar; k++) best = std::min(best, k * k + up[y * line + x + k] * up[y * line + x + k]);
      if (best >= 20) places.push_back({ std::sqrt((float)best), x, y });
    }
  std::stable_sort(places.begin(), places.end(), [](const Place &a, const Place &b) { return a.d < b.d; });
  for (const Place &p : places) {
    const float size = 25 + 7 * random(p.x, p.y), over = p.y - kMiddle * 1.07f;
    bool fits = p.d >= 7;
    for (const Crown &o : crowns_) fits &= Hypot(o.x - p.x, (o.z - p.y) * 1.25f) > 0.72f * (o.size + size);
    for (int k = 0; k < 24 && fits; k++)
      for (float far : { 0.45f, 0.8f }) {
        const int gx = (int)(p.x + far * size * std::cos(k * 0.2618f)), gy = (int)(over + far * size * 1.3f * std::sin(k * 0.2618f));
        if (gy >= kHd2dMargin * kCell) fits &= up[gy * line + gx] > 0;
      }
    if (fits) crowns_.push_back({ (float)p.x, (float)p.y, size, ground_[V(p.x / kCell, std::min(p.y, edge - 1) / kCell)] });
  }
  std::vector<Crown> bushes;
  for (const Place &p : places) {
    if (p.d > 36 || p.y >= edge) continue;
    const float size = 11 + 3.9f * random(p.x + 3, p.y);
    bool fits = true;
    for (const Crown &o : bushes) fits &= Hypot(o.x - p.x, (o.z - p.y) * 1.6f) > 0.52f * (o.size + size);
    if (fits) bushes.push_back({ (float)p.x, (float)p.y, size, ground_[V(p.x / kCell, std::min(p.y, edge - 1) / kCell)] });
  }
  crowns_.insert(crowns_.end(), bushes.begin(), bushes.end());
  std::sort(crowns_.begin(), crowns_.end(), [](const Crown &a, const Crown &b) { return a.z < b.z; });
}

}  // namespace hd2d
