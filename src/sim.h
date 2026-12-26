// Soft-body vehicle: a lattice of point masses joined by elastic-plastic beams, stepped at 2 kHz.
// The visible body is embedded in the lattice cells, so whatever the lattice does the bodywork does.
#pragma once
#include "world.h"
#include "cars_gen.h"
#include <atomic>
#include <thread>

constexpr float DT = 1.f / 2000;
constexpr int ST = 13, COL = 5, LAY = 3, ROOF0 = 4, ROOFN = 7; // stations, columns, lower layers, cabin stations
constexpr int NBODY = ST * COL * LAY + ROOFN * COL, PANEL0 = NBODY + 4; // then four wheel hubs, then hung panels
// Panels are thin soft sheets of their own, held to the shell by hinges and latches that can let go.
enum PanelId { PHood, PDoorFL, PDoorFR, PDoorRL, PDoorRR, PBoot, PBumpF, PBumpR, NPANEL };
struct PanelDef { int nu, nv; float mass, hinge, latch, strap, yield; }; // nodes across/along (two layers thick), kg, N, N, m, N
inline const PanelDef PDEF[NPANEL] = {{3, 4, 17, 9000, 6800, 1.05f, 1500}, {3, 3, 24, 13000, 7500, 0.85f, 2300}, {3, 3, 24, 13000, 7500, 0.85f, 2300}, {3, 3, 20, 13000, 7500, 0.6f, 2300}, {3, 3, 20, 13000, 7500, 0.6f, 2300}, {3, 3, 14, 8000, 4300, 0.6f, 1500}, {5, 2, 8, 0, 1900, 0, 1100}, {5, 2, 8, 0, 1900, 0, 1100}};
constexpr int NPNODE = 24 + 4 * 18 + 18 + 2 * 20, NNODE = PANEL0 + NPNODE;
constexpr float LIDGAP = 0.055f;

// ---- body shape: tables exported from the Blender models, so lattice and bodywork always agree ----
inline float tab(const Shape& s, const float* t, float z) { float x = clampf((z - s.nose) / (s.tail - s.nose), 0, 0.99999f) * (NCURVE - 1); int i = (int)x; return mixf(t[i], t[i + 1], x - i); }
inline float beltY(const Shape& s, float z) { return tab(s, s.belt, z); }
inline float halfW(const Shape& s, float z) { return tab(s, s.half, z); }
inline float topY(const Shape& s, float z) { return std::max(tab(s, s.top, z), beltY(s, z) + 0.02f); }
// Bumpers curve in plan: pull the corners of nose and tail toward the cabin.
inline V3 plan(const Shape& s, V3 p) { float e = p.z < 0 ? smooth(s.nose + 0.8f, s.nose, p.z) : smooth(s.tail - 0.7f, s.tail, p.z), x = fabsf(p.x); p.z -= (p.z < 0 ? -s.bowF : s.bowR) * e * x * x * sqrtf(x); return p; }

inline int panelOf(int node) { int n = PANEL0; for (int i = 0; i < NPANEL; i++) { n += PDEF[i].nu * PDEF[i].nv * 2; if (node < n) return i; } return NPANEL - 1; }
struct Beam { uint16_t a, b; float L0, Lo, k, d, yield, brk; };
struct Probe { uint16_t n[4]; float w[4]; int8_t side = -1; }; // side: which outer face of the car, for the scratch map
struct Face { uint16_t n[4]; uint8_t axis, sign; };               // quad, ordered (0,0)(1,0)(0,1)(1,1)
struct Cell { uint16_t n[8]; Face face[6]; bool ext[6]; };        // corner i = u + 2v + 4w

struct Tie { uint16_t n; uint16_t c[8]; float w[8]; uint8_t panel, axis; float sign; bool hinge, ok; };
struct Fold { uint16_t a, m, b; float L, sign; uint8_t axis; }; // three nodes in line: the middle one kicks sideways when squeezed
// ---- parts inside the car. Each sits at a real place in the lattice and suffers whatever happens there ----
enum PartId { CEngine, CRadiator, CBattery, CGearbox, CSteer, CTank, CSusFL, CSusFR, CSusRL, CSusRR, CLampFL, CLampFR, CLampRL, CLampRR, CExhaust, NPART };
inline const char* const PARTS[NPART] = {"Engine", "Radiator", "Battery", "Gearbox", "Steering", "Fuel tank", "Suspension FL", "Suspension FR", "Suspension RL", "Suspension RR", "Headlamp L", "Headlamp R", "Tail lamp L", "Tail lamp R", "Exhaust"};
// how much local crumple (metres) starts to hurt, how much kills, and the shock in g it shrugs off
struct PartDef { float soft, dead, g; }; inline const PartDef PARTDEF[NPART] = {{0.16f, 0.95f, 75}, {0.05f, 0.42f, 45}, {0.10f, 0.60f, 50}, {0.14f, 0.90f, 85}, {0.10f, 0.80f, 70}, {0.12f, 0.75f, 80}, {0.09f, 0.70f, 60}, {0.09f, 0.70f, 60}, {0.09f, 0.70f, 60}, {0.09f, 0.70f, 60}, {0.04f, 0.20f, 40}, {0.04f, 0.20f, 40}, {0.04f, 0.20f, 70}, {0.04f, 0.20f, 70}, {0.12f, 0.7f, 90}};
// ---- every contact is logged, down to a brush of a mirror ----
enum HitKind { HBrush, HScrape, HDent, HCrush, HBreak }; inline const char* const HITS[] = {"brush", "scrape", "dent", "crush", "torn"};
struct Hit { float t; float force, joules; V3 at; int kind; };
// Fine damage map: 256 x 256 texels, red = dent depth, green = scratched paint. Rows: left, right, top, then front | rear.
constexpr int DMN = 256; constexpr float DMY = 1.9f, DMX = 1.1f; enum Side { SLeft, SRight, STop, SFront, SRear };
inline void damageUV(const Shape& s, int side, V3 p, float& u, float& v) { float z = clampf((p.z - s.nose) / (s.tail - s.nose), 0, 1), y = clampf(p.y / DMY, 0, 1), x = clampf(p.x / (2 * DMX) + 0.5f, 0, 1), k = 0.25f, m = 0.008f; if (side <= SRight) { u = mixf(m, 1 - m, z); v = k * side + mixf(m, k - m, y); } else if (side == STop) { u = mixf(m, 1 - m, z); v = 2 * k + mixf(m, k - m, x); } else { u = (side == SRear ? 0.5f : 0) + mixf(m, 0.5f - m, x); v = 3 * k + mixf(m, k - m, y); } }
struct Controls { float throttle = 0, brake = 0, steer = 0, hand = 0; bool reverse = false; };

struct Car {
  int shape = 0, paint = 0; const Shape* S = &SHAPES[0]; bool assists = true, asleep = false; float still = 0;
  V3 p[NNODE], v[NNODE], f[NNODE], rest[NNODE]; float m[NNODE], im[NNODE], dmg[NNODE];
  std::vector<Beam> beams; std::vector<Probe> probes; std::vector<Cell> cells, pcells[NPANEL]; std::vector<Tie> ties; std::vector<Fold> folds; int bodyProbes = 0; bool latched[NPANEL], hung[NPANEL]; V3 pc[NPANEL];
  struct Spring { int hub, top; float L0, Ld, k, d; bool ok; } spr[8];
  struct Wheel { int hub, af, ar; int beam[2]; float spin = 0, angle = 0, slip = 0, load = 0, mu = 1; bool on = true, steer, flat = false; V3 fwd, axle, up, contact; } wh[4];
  Controls in; int gear = 1; float rpm = 900, shiftT = 0, engine = 1, boost = 0, temp = 88, coolant = 1, fuel = 1, part[NPART], sag = 0; uint16_t partN[NPART][8]; float partW[NPART][8]; V3 partV[NPART]; int lostGear = 0; std::vector<uint8_t> scuff; bool scuffed = false; std::vector<Hit> hits; float clock = 0, hitF = 0, hitJ = 0, rubJ = 0; V3 hitAt; int hitBreaks = 0, hitCount = 0; float rubNow = 0, crushNow = 0; float totalDmg = 0, impact = 0, peakG = 0, topSpeed = 0; int broken = 0; V3 lastVel{}; float gNow = 0;
  std::vector<int> nearObs; V3 lo, hi;

  static int id(int i, int j, int k) { return k < LAY ? (k * ST + i) * COL + j : ST * COL * LAY + (i - ROOF0) * COL + j; }
  static bool roofSt(int i) { return i >= ROOF0 && i < ROOF0 + ROOFN; }
  static float stZ(const Shape& s, int i) { float c3 = std::min(s.axf + 0.16f, s.cowl - 0.14f); switch (i) { case 0: return s.nose; case 1: return mixf(s.nose, s.axf, 0.42f); case 2: return c3 - 0.32f; case 3: return c3; case 10: return s.axr + 0.16f; case 11: return mixf(s.axr + 0.16f, s.tail, 0.5f); case 12: return s.tail; } return mixf(s.cowl, s.axr - 0.16f, (i - 4) / 5.f); }
  static V3 restNode(const Shape& s, int i, int j, int k) {
    float z = stZ(s, i), c = (j - 2) * 0.5f, w = halfW(s, z), b = beltY(s, z) + 0.02f;
    if (k == 0) return plan(s, {c * w * 0.93f, s.floorY, z});
    if (k == 1) return plan(s, {c * w, mixf(s.floorY, b, 0.46f), z});
    if (k == 2) return plan(s, {c * w * 0.97f, b, z});
    float t = (float)(i - ROOF0) / (ROOFN - 1), q = mixf(s.roofFront, s.roofRear, t); return {c * s.roofHalf, topY(s, q), q}; }

  static void faces(Cell& c) { static const int F[6][4] = {{0,2,4,6},{1,3,5,7},{0,1,4,5},{2,3,6,7},{0,1,2,3},{4,5,6,7}}; for (int q = 0; q < 6; q++) { for (int e = 0; e < 4; e++) c.face[q].n[e] = c.n[F[q][e]]; c.face[q].axis = (uint8_t)(q / 2); c.face[q].sign = q & 1; c.ext[q] = true; } }
  // Trilinear map of a cell and its Jacobian columns, in the undeformed car.
  V3 eval(const Cell& c, V3 u, V3 J[3]) const { V3 x; J[0] = J[1] = J[2] = {}; for (int i = 0; i < 8; i++) { float a = i & 1 ? u.x : 1 - u.x, b = i & 2 ? u.y : 1 - u.y, d = i & 4 ? u.z : 1 - u.z; V3 q = rest[c.n[i]]; x += q * (a * b * d); J[0] += q * ((i & 1 ? 1 : -1) * b * d); J[1] += q * ((i & 2 ? 1 : -1) * a * d); J[2] += q * ((i & 4 ? 1 : -1) * a * b); } return x; }
  // Finds the cell (and coordinates in it) that best contains p. Returns false when nothing is near.
  bool locate(const std::vector<Cell>& cs, V3 p, float g, const Cell*& bc, V3& bu, V3 bJ[3]) const { float best = 1e9f; for (auto& c : cs) { V3 lo{9, 9, 9}, hi{-9, -9, -9}; for (int n : c.n) { V3 q = rest[n]; lo = {std::min(lo.x, q.x), std::min(lo.y, q.y), std::min(lo.z, q.z)}; hi = {std::max(hi.x, q.x), std::max(hi.y, q.y), std::max(hi.z, q.z)}; }
      if (p.x < lo.x - g || p.x > hi.x + g || p.y < lo.y - g || p.y > hi.y + g || p.z < lo.z - g || p.z > hi.z + g) continue; V3 u{0.5f, 0.5f, 0.5f}, J[3];
      for (int it = 0; it < 7; it++) { V3 d = p - eval(c, u, J), a = cross(J[1], J[2]), b = cross(J[2], J[0]), e = cross(J[0], J[1]); float det = dot(J[0], a); if (fabsf(det) < 1e-9f) break; u += V3{dot(d, a) / det, dot(d, b) / det, dot(d, e) / det}; u = {clampf(u.x, -5, 6), clampf(u.y, -5, 6), clampf(u.z, -5, 6)}; }
      auto ex = [](float t) { return std::max(0.f, fabsf(t - 0.5f) - 0.5f); }; V3 x = eval(c, u, J); float err = ex(u.x) + ex(u.y) + ex(u.z) + len(x - p) * 50; if (err < best) { best = err; bc = &c; bu = u; memcpy(bJ, J, sizeof J); } } return best < 1e8f; }
  // Point on panel i's sheet; a across, b along, l = 0 inner layer, 1 outer.
  static V3 panelPoint(const Shape& s, int i, float a, float b, int l) {
    float o = l ? 0.012f : -0.055f; if (i == PHood || i == PBoot) { float z0 = i == PHood ? s.nose + 0.165f : s.lid0, z1 = i == PHood ? s.cowl - 0.03f : s.lid1, z = mixf(z0, z1, b), c = a * 2 - 1; V3 q = plan(s, {c * (edgeX(s, z) - LIDGAP), topY(s, z) - s.crown * powf(fabsf(c), 2.6f) * 0.8f, z}); q.y += o; return q; }
    if (i == PBumpF || i == PBumpR) { float z = i == PBumpF ? s.nose : s.tail, sg = i == PBumpF ? -1.f : 1.f, c = a * 2 - 1; V3 q = plan(s, {c * halfW(s, z), mixf(s.floorY + 0.025f, s.bumpY + 0.01f, b), z}); q.z += sg * (l ? 0.05f : -0.10f); return q; }
    bool right = i == PDoorFR || i == PDoorRR, rear = i >= PDoorRL; float end = s.doors == 2 ? s.door1 + 0.35f : s.door2, z = rear ? mixf(s.door1, end, a) : mixf(s.door0, s.door1, a), by = beltY(s, z), h = b < 0.75f ? 0 : std::max(0.12f, edgeH(s, z)), y = b < 0.25f ? s.doorY : by + h, x = b < 0.25f ? halfW(s, z) : mixf(halfW(s, z) * 0.97f, s.roofHalf, std::min(1.f, h / roofRise(s))); return {(right ? 1 : -1) * (x + o), y, z}; }
  static float roofRise(const Shape& s) { float z = mixf(s.roofFront, s.roofRear, 0.4f); return std::max(0.2f, edgeH(s, z)); }
  static float edgeH(const Shape& s, float z) { return std::max(0.f, topY(s, z) - beltY(s, z) - s.crown); }
  static float edgeX(const Shape& s, float z) { return mixf(halfW(s, z) * 0.985f - 0.03f, s.roofHalf, std::min(1.f, edgeH(s, z) / roofRise(s))); }

  void buildPanels(const Shape& s) {
    int n0 = PANEL0; for (int i = 0; i < NPANEL; i++) { const PanelDef& d = PDEF[i]; int cnt = d.nu * d.nv * 2; auto nid = [&](int a, int b, int l) { return n0 + (l * d.nv + b) * d.nu + a; };
      bool door = i >= PDoorFL && i <= PDoorRR, bump = i >= PBumpF; int first = (int)beams.size(); (void)first;
      for (int l = 0; l < 2; l++) for (int b = 0; b < d.nv; b++) for (int a = 0; a < d.nu; a++) { int n = nid(a, b, l); rest[n] = panelPoint(s, i, a / (d.nu - 1.f), b / (d.nv - 1.f), l); m[n] = d.mass / cnt; }
      for (int b = 0; b + 1 < d.nv; b++) for (int a = 0; a + 1 < d.nu; a++) { Cell c; for (int q = 0; q < 8; q++) c.n[q] = (uint16_t)nid(a + (q & 1), b + ((q >> 1) & 1), q >> 2); V3 J[3]; eval(c, {0.5f, 0.5f, 0.5f}, J); if (dot(J[0], cross(J[1], J[2])) < 0) for (int q = 0; q < 8; q += 2) std::swap(c.n[q], c.n[q + 1]); faces(c); pcells[i].push_back(c); }
      // hinge edge: bonnet at the cowl, boot at its front, doors at their front; bumpers only have clips
      for (int b = 0; b < d.nv; b++) for (int a = 0; a < d.nu; a++) { Tie t{}; t.n = (uint16_t)nid(a, b, 0); t.panel = (uint8_t)i; t.axis = door ? 0 : bump ? 2 : 1; t.sign = i == PDoorFL || i == PDoorRL || i == PBumpF ? -1.f : 1.f; t.hinge = i == PHood ? b == d.nv - 1 : i == PBoot ? b == 0 : door ? a == 0 && b < 2 : false; t.ok = true;
        if (s.doors == 2 && (i == PDoorRL || i == PDoorRR)) t.hinge = true; const Cell* c = nullptr; V3 u, J[3]; if (!locate(cells, rest[t.n], 0.3f, c, u, J)) continue; for (int q = 0; q < 8; q++) { t.c[q] = c->n[q]; t.w[q] = (q & 1 ? u.x : 1 - u.x) * (q & 2 ? u.y : 1 - u.y) * (q & 4 ? u.z : 1 - u.z); } ties.push_back(t); }
      n0 += cnt; } }

  void build(int sh) {
    shape = sh; S = &SHAPES[sh]; const Shape& s = *S; const float heavy = s.mass / 1380, WHEEL_R = s.wheelR, AXF = s.axf, AXR = s.axr, TRACK = s.track; beams.clear(); cells.clear(); probes.clear(); ties.clear(); folds.clear(); for (auto& c : pcells) c.clear(); float pm = 0; for (auto& d : PDEF) pm += d.mass;
    for (int k = 0; k <= LAY; k++) for (int i = 0; i < ST; i++) if (k < LAY || roofSt(i)) for (int j = 0; j < COL; j++) {
      int n = id(i, j, k); rest[n] = restNode(s, i, j, k);
      m[n] = k == 3 ? 0.55f : (s.mid ? i >= 8 && i <= 10 && k < 2 : i >= 1 && i <= 3 && k < 2) ? 2.3f : k == 0 ? 1.25f : 0.85f; } // engine bay is heavy, roof is light
    float sum = 0; const float hubM = 24; for (int n = 0; n < NBODY; n++) sum += m[n];
    for (int n = 0; n < NBODY; n++) m[n] *= (s.mass - 4 * hubM - pm) / sum;
    for (int n = 0; n < 4; n++) { rest[NBODY + n] = {(n & 1 ? 1 : -1) * TRACK, WHEEL_R, n < 2 ? AXF : AXR}; m[NBODY + n] = hubM; }
    // cells
    auto addCell = [&](int i, int j, int k) { Cell c; for (int q = 0; q < 8; q++) c.n[q] = (uint16_t)id(i + (q >> 2), j + (q & 1), k + ((q >> 1) & 1));
      faces(c); cells.push_back(c); };
    for (int k = 0; k < LAY; k++) for (int i = 0; i < ST - 1; i++) if (k < LAY - 1 || (roofSt(i) && roofSt(i + 1))) for (int j = 0; j < COL - 1; j++) addCell(i, j, k);
    buildPanels(s); for (int n = 0; n < NNODE; n++) im[n] = 1 / m[n];
    auto key = [](const Face& q) { int a[4] = {q.n[0], q.n[1], q.n[2], q.n[3]}; std::sort(a, a + 4); return (uint64_t)a[0] | (uint64_t)a[1] << 16 | (uint64_t)a[2] << 32 | (uint64_t)a[3] << 48; };
    std::vector<std::pair<uint64_t, bool*>> fs; for (auto& c : cells) for (int q = 0; q < 6; q++) fs.push_back({key(c.face[q]), &c.ext[q]});
    std::sort(fs.begin(), fs.end(), [](auto& a, auto& b) { return a.first < b.first; });
    for (size_t i = 1; i < fs.size(); i++) if (fs[i].first == fs[i - 1].first) *fs[i].second = *fs[i - 1].second = false;
    for (auto& c : cells) for (int q = 0; q < 6; q++) if (c.ext[q]) for (int a = 0; a < 2; a++) for (int b = 0; b < 2; b++) {
      float x = a ? 0.98f : 0.5f, y = b ? 0.98f : 0.5f; Probe r; memcpy(r.n, c.face[q].n, sizeof r.n); r.w[0] = (1 - x) * (1 - y); r.w[1] = x * (1 - y); r.w[2] = (1 - x) * y; r.w[3] = x * y; r.side = (int8_t)(q == 0 ? SLeft : q == 1 ? SRight : q == 3 ? STop : q == 4 ? SFront : q == 5 ? SRear : -1); if (r.side >= SFront) { float z = at(r, rest).z; if (z > s.cowl - 0.2f && z < s.roofRear + 0.1f) r.side = STop; } probes.push_back(r); }
    bodyProbes = (int)probes.size(); for (auto& pcs : pcells) for (auto& c : pcs) for (int q = 4; q < 6; q++) for (int e = 0; e < 4; e++) { Probe r; memcpy(r.n, c.face[q].n, sizeof r.n); for (int g = 0; g < 4; g++) r.w[g] = g == e ? 0.7f : 0.1f; int pn = (int)(&pcs - pcells); r.side = (int8_t)(pn == PHood || pn == PBoot ? STop : pn == PBumpF ? SFront : pn == PBumpR ? SRear : (pn == PDoorFL || pn == PDoorRL) ? SLeft : SRight); probes.push_back(r); }
    // beams: every pair of nodes that shares a cell
    std::vector<uint8_t> seen(NNODE * NNODE, 0);
    for (auto& c : cells) for (int a = 0; a < 8; a++) for (int b = a + 1; b < 8; b++) { int x = std::min(c.n[a], c.n[b]), y = std::max(c.n[a], c.n[b]); if (seen[x * NNODE + y]) continue; seen[x * NNODE + y] = 1;
      float z = (rest[x].z + rest[y].z) / 2, h = (rest[x].y + rest[y].y) / 2, L = len(rest[x] - rest[y]), mm = std::min(m[x], m[y]);
      float cab = smooth(s.cowl - 0.36f, s.cowl + 0.12f, z) * smooth(s.axr + 0.27f, s.axr - 0.28f, z);                       // stiff passenger cell, soft ends
      float yl = mixf(7000, 34000, cab) * heavy; if (z < s.nose + 0.27f || z > s.tail - 0.20f) yl *= fabsf(rest[x].z - rest[y].z) < 0.2f ? 0.34f : 0.50f; // cross members fold round a post if (h > beltY(s, z) + 0.12f) yl *= 0.45f;
      beams.push_back({(uint16_t)x, (uint16_t)y, L, L, 2.1e5f * mm, 26 * mm, yl, mixf(1.75f, 2.2f, cab)}); }
    for (int i = 0; i < NPANEL; i++) for (auto& c : pcells[i]) for (int a = 0; a < 8; a++) for (int b = a + 1; b < 8; b++) { int x = std::min(c.n[a], c.n[b]), y = std::max(c.n[a], c.n[b]); if (seen[x * NNODE + y]) continue; seen[x * NNODE + y] = 1; float L = len(rest[x] - rest[y]), mm = std::min(m[x], m[y]); beams.push_back({(uint16_t)x, (uint16_t)y, L, L, 2.4e5f * mm, 22 * mm, PDEF[i].yield, 2.4f}); }
    // fold lines: neighbouring stations kick opposite ways, so crushed ends concertina instead of just shrinking
    for (int i : {1, 2, 3, 10, 11}) for (int j = 0; j < COL; j++) for (int k = 0; k < 3; k++) { bool side = (j == 0 || j == COL - 1) && k > 0, top = k == 2 && !side; if (!side && !top && k) continue; int a = id(i - 1, j, k), q = id(i, j, k), b = id(i + 1, j, k); folds.push_back({(uint16_t)a, (uint16_t)q, (uint16_t)b, len(rest[a] - rest[b]), (i & 1 ? 1.f : -0.8f) * (side && j == 0 ? -1.f : 1.f), (uint8_t)(side ? 0 : 1)}); }
    // suspension: two arms to the centre tunnel, two coilovers to the inner wing
    for (int w = 0; w < 4; w++) { Wheel& q = wh[w]; q = Wheel(); q.hub = NBODY + w; q.steer = w < 2; int a = w < 2 ? 1 : 8, b = w < 2 ? 4 : 11; q.af = id(a, 2, 0); q.ar = id(b, 2, 0); int e = 0;
      for (int n : {q.af, q.ar}) { float L = len(rest[q.hub] - rest[n]); q.beam[e++] = (int)beams.size(); beams.push_back({(uint16_t)q.hub, (uint16_t)n, L, L, 1.6e6f, 300, 62000, 1.35f}); }
      int t0 = w < 2 ? 2 : 9; for (int e2 = 0; e2 < 2; e2++) { Spring& sp = spr[w * 2 + e2]; int top = id(t0 + e2, w & 1 ? 3 : 1, 2); V3 d = rest[top] - rest[q.hub]; float L = len(d);
        float front = 0, kS = 15500 * heavy * (s.style == 3 ? 1.5f : 1.f); { float a = 0, b = 0; for (int n = 0; n < NNODE; n++) { a += m[n] * rest[n].z; b += m[n]; } front = clampf((s.axr - a / b) / (s.axr - s.axf), 0.3f, 0.7f); if (w >= 2) front = 1 - front; } float load = s.mass * 9.81f * front / 2 - hubM * 9.81f; sp = {q.hub, top, L + load / (2 * kS * (d.y / L) * (d.y / L)) , L, kS, 1250 * heavy * (s.style == 3 ? 1.35f : 1.f), true}; } }
    // where the parts live
    const float bz = s.mid ? s.axr - 0.34f : s.axf - 0.03f, y0 = s.floorY + 0.28f, fw = s.track - 0.12f; const V3 at_[NPART] = {{0, y0, bz}, {0, y0, s.nose + 0.30f}, {-0.52f, y0 + 0.2f, s.mid ? s.axr + 0.3f : s.axf + 0.16f}, {0, y0 - 0.1f, s.mid ? s.axr + 0.1f : s.cowl + 0.1f}, {0, y0, s.axf + 0.1f}, {0.15f, y0 - 0.1f, s.mid ? s.cowl + 0.5f : s.axr - 0.2f}, {-fw, y0, s.axf}, {fw, y0, s.axf}, {-fw, y0, s.axr}, {fw, y0, s.axr}, {-0.66f, s.bumpY + 0.06f, s.nose + 0.14f}, {0.66f, s.bumpY + 0.06f, s.nose + 0.14f}, {-0.68f, s.bumpY + 0.18f, s.tail - 0.10f}, {0.68f, s.bumpY + 0.18f, s.tail - 0.10f}, {0.3f, s.floorY + 0.06f, s.axr + 0.5f}};
    for (int i = 0; i < NPART; i++) { const Cell* c = &cells[0]; V3 u{}, J[3]; locate(cells, at_[i], 0.4f, c, u, J); u = {clampf(u.x, 0, 1), clampf(u.y, 0, 1), clampf(u.z, 0, 1)}; for (int q = 0; q < 8; q++) { partN[i][q] = c->n[q]; partW[i][q] = (q & 1 ? u.x : 1 - u.x) * (q & 2 ? u.y : 1 - u.y) * (q & 4 ? u.z : 1 - u.z); } }
    reset(yawFrame(0, {}));
  }
  void reset(const Frame& at, float speed = 0) {
    for (int n = 0; n < NNODE; n++) { p[n] = at.pt(rest[n]); v[n] = at.dir({0, 0, -speed}); dmg[n] = 0; }
    for (auto& b : beams) { b.L0 = b.Lo; b.k = fabsf(b.k); }
    for (auto& s : spr) s.ok = true; for (auto& t : ties) t.ok = true; for (int i = 0; i < NPANEL; i++) latched[i] = hung[i] = true;
    for (auto& w : wh) { w.on = true; w.flat = false; w.spin = speed / S->wheelR; w.angle = w.slip = w.load = 0; }
    gear = 1; rpm = 900; shiftT = 0; engine = 1; totalDmg = impact = peakG = topSpeed = gNow = 0; boost = 0; temp = 88; coolant = fuel = 1; lostGear = 0; sag = 0; for (float& h : part) h = 1; for (V3& q : partV) q = at.dir({0, 0, -speed}); scuff.assign(DMN * DMN * 2, 0); scuffed = true; hits.clear(); clock = hitF = hitJ = rubJ = 0; hitBreaks = hitCount = 0; broken = 0; asleep = false; still = 0; in = {}; lastVel = at.dir({0, 0, -speed}); while (speed > gearTop() && gear < 6) gear++; bounds(); }
  float shiftUp(float thr) const { return mixf(0.44f, 0.94f, smooth(0.1f, 0.95f, thr)) * S->redline; } // light foot shifts early, full throttle holds the gear
  float gearTop() const { return shiftUp(1) / 9.549f / ratio() * S->wheelR; }
  float ratio(int g) const { return (g < 0 ? -S->gears[0] * 0.95f : g == 0 ? 0 : S->gears[g - 1]) * S->final; }
  float ratio() const { return ratio(gear); }
  Frame frame() const { // rigid fit to the passenger cell; the driver's seat hangs off this
    V3 l, r, a, b; for (int i = 5; i <= 8; i++) for (int k = 0; k < 2; k++) { l += p[id(i, 0, k)]; r += p[id(i, 4, k)]; } for (int j = 0; j < COL; j++) for (int k = 0; k < 2; k++) { a += p[id(4, j, k)]; b += p[id(9, j, k)]; }
    Frame f; f.b = norm(b - a); f.r = norm(r - l); f.u = norm(cross(f.b, f.r)); f.r = cross(f.u, f.b); V3 rc, pc; int c = 0; for (int i = 5; i <= 8; i++) for (int j = 0; j < COL; j++) { rc += rest[id(i, j, 0)]; pc += p[id(i, j, 0)]; c++; } f.o = pc * (1.f / c) - f.dir(rc * (1.f / c)); return f; }
  V3 vel() const { V3 s; for (int i = 5; i <= 8; i++) for (int j = 0; j < COL; j++) s += v[id(i, j, 0)]; return s * (1.f / (4 * COL)); }
  float forwardSpeed() const { return -dot(vel(), frame().b); }
  void bounds() { lo = {1e9f, 1e9f, 1e9f}; hi = {-1e9f, -1e9f, -1e9f}; for (int n = 0; n < NBODY; n++) { lo = {std::min(lo.x, p[n].x), std::min(lo.y, p[n].y), std::min(lo.z, p[n].z)}; hi = {std::max(hi.x, p[n].x), std::max(hi.y, p[n].y), std::max(hi.z, p[n].z)}; } }

  void beamForces() {
    for (auto& b : beams) { if (b.k < 0) continue; V3 d = p[b.b] - p[b.a]; float L = len(d) + 1e-6f, il = 1 / L; float F = b.k * (L - b.L0);
      float c = L / b.Lo, set = fabsf(b.L0 / b.Lo - 1), y = b.yield * (1 + std::min(0.55f, set * 1.5f)) * (F < 0 ? 0.90f : 1.12f); if (c < 0.5f) y *= 1 + 14 * (0.5f - c); // steel hardens as it bends, buckles sooner than it tears, and packs solid when crushed
      if (F > y || F < -y) { float n = F > 0 ? L - y / b.k : L + y / b.k, dl = fabsf(n - b.L0); b.L0 = n; F = F > 0 ? y : -y; dmg[b.a] += dl; dmg[b.b] += dl; totalDmg += dl; impact += dl; hitJ += y * dl;
        if (c > b.brk) { b.k = -b.k; broken++; hitBreaks++; continue; } }
      float vr = dot(v[b.b] - v[b.a], d) * il; F += clampf(b.d * vr, -y, y); V3 q = d * (F * il); f[b.a] += q; f[b.b] -= q; } }

  // Panels: tied to the shell while latched, swinging on hinges once popped, free when those fail too.
  void panelForces() {
    int left[NPANEL] = {}, hinges[NPANEL] = {};
    for (auto& t : ties) { V3 a, va, e; for (int q = 0; q < 8; q++) { a += p[t.c[q]] * t.w[q]; va += v[t.c[q]] * t.w[q]; } int bit = 1 << t.axis; for (int q = 0; q < 8; q++) if (q & bit) e += p[t.c[q]] - p[t.c[q ^ bit]]; e = norm(e) * t.sign;
      const PanelDef& d = PDEF[t.panel]; float k = 1.7e5f * m[t.n], c = 160 * m[t.n]; V3 dx = p[t.n] - a, dv = v[t.n] - va, F; float L2 = dot(dx, dx);
      if (t.ok) { F = dx * -k - dv * c; float lim = t.hinge ? d.hinge : d.latch; if (S->doors == 2 && (t.panel == PDoorRL || t.panel == PDoorRR)) lim = 1e9f; if (dot(F, F) > lim * lim) { t.ok = false; broken++; hitBreaks++; if (!t.hinge && d.hinge > 0) { latched[t.panel] = false; } continue; } left[t.panel]++; hinges[t.panel] += t.hinge; }
      else { float h = dot(dx, e); if (h < 0 && h > -0.3f && L2 - h * h < 0.05f) F = e * (-h * k * 0.6f - dot(dv, e) * c * 0.5f); // still rests on the shell
        else if (hung[t.panel] && !t.hinge && d.strap > 0 && L2 > d.strap * d.strap) { float L = sqrtf(L2); F = dx * (-(L - d.strap) / L * k * 0.15f) - dv * (c * 0.12f); } }
      f[t.n] += F; for (int q = 0; q < 8; q++) f[t.c[q]] -= F * t.w[q]; }
    for (auto& t : ties) if (t.ok && !t.hinge && !latched[t.panel]) t.ok = false; // one latch gone, the lid is loose
    for (int i = 0; i < NPANEL; i++) hung[i] = PDEF[i].hinge > 0 ? hinges[i] > 0 : left[i] > 0;
    for (auto& g : folds) { V3 d = p[g.b] - p[g.a]; float L = len(d), st = 1 - L / g.L; if (st < 0.03f) continue; V3 r = p[id(6, 4, 0)] - p[id(6, 0, 0)]; V3 n = g.axis ? norm(cross(d, r)) : norm(r); if (g.axis && dot(n, p[id(6, 2, 2)] - p[id(6, 2, 0)]) < 0) n = -n; float a = dot((p[g.a] + p[g.b]) * 0.5f - p[g.m], n) * -g.sign; if (a > 0.16f) continue;
      V3 F = n * (g.sign * 5200 * std::min(1.f, st * 7)); f[g.m] += F; f[g.a] -= F * 0.5f; f[g.b] -= F * 0.5f; } }

  bool driven(int i) const { return S->drive == 2 || (S->drive == 1 ? i < 2 : i >= 2); }
  void drivetrain(float) {
    const float R = S->wheelR, red = S->redline; float vf = forwardSpeed(); topSpeed = std::max(topSpeed, fabsf(vf)); if (in.reverse) gear = -1; else if (gear < 1) gear = 1;
    float w = 0; int c = 0; for (int i = 0; i < 4; i++) if (driven(i) && wh[i].on) { w += wh[i].spin; c++; } if (c) w /= c; float wheelRpm = fabsf(w * ratio()) * 9.549f;
    float launch = 900 + in.throttle * 0.36f * red, target = std::max(wheelRpm, c && shiftT <= 0 ? launch : 900 + in.throttle * 0.8f * red); if (shiftT > 0) target = std::max(900.f, wheelRpm); if (engine < 0.03f || fuel <= 0) target = c ? wheelRpm * 0.5f : 0; rpm += (std::min(target, red * 1.02f) - rpm) * 0.004f;
    // The box follows road speed, not wheel speed, so spinning tyres cannot make it hunt between gears.
    if (shiftT > 0) shiftT -= DT; else if (gear > 0) { float road = fabsf(vf) / R * 9.549f, now = road * ratio(gear), up = shiftUp(in.throttle); if (now > up && gear < 6 && part[CGearbox] > 0.15f) { gear++; if (gear == lostGear && gear < 6) gear++; shiftT = 0.18f; } else if (gear > 1 && road * ratio(gear - 1) < up * 0.80f) { gear--; if (gear == lostGear && gear > 1) gear--; shiftT = 0.12f; } }
    float tq = 0; boost += ((rpm > 1800 ? in.throttle * smooth(1500, 3200, rpm) : 0) - boost) * (DT / 0.35f);
    if (shiftT <= 0 && fuel > 0) { float r = clampf(rpm, 900, red * 1.03f), pk = S->peakRpm, x = r < pk ? (pk - r) / pk : (r - pk) / (red - pk); tq = S->torque * (r < pk ? 1 - 0.55f * x * x : 1 - 0.24f * x * x) * (1 - S->turbo * 0.45f * (1 - boost)) * in.throttle * engine; if (rpm > red) tq = 0; if (temp > 118) tq *= mixf(1, 0.45f, smooth(118, 140, temp)); if (engine < 0.55f && vnoise(clock * 13, 3) < 0.55f - engine) tq = 0; // misfire
      tq -= in.throttle < 0.05f ? 0.10f * S->torque * smooth(1000, 2500, wheelRpm) : 0; tq *= ratio() * smooth(0.05f, 0.35f, part[CGearbox]); }
    float sgn = w < 0 ? -1.f : 1.f; if (tq * ratio() < 0) tq = fabsf(tq) * -sgn;
    for (int i = 0; i < 4; i++) { Wheel& q = wh[i]; float t = driven(i) && c ? tq / c : 0; if (!q.on) t = 0; if (assists && t * q.spin > 0 && q.slip > 0.14f) t *= clampf(1 - (q.slip - 0.14f) * 9, 0.12f, 1);
      float br = in.brake * (i < 2 ? 2100 : 1100) * S->brake * S->mass / 1380 * (0.25f + 0.75f * part[CSusFL + i]); if (assists && q.slip > 0.17f && fabsf(vf) > 3) br *= 0.1f; if (i >= 2) br = std::max(br, in.hand * 2600 * S->mass / 1380); if (part[CSusFL + i] < 0.35f) br += 160; // a bent corner drags
      const float I = 1.3f; q.spin += t / I * DT; float ds = br / I * DT; q.spin = fabsf(q.spin) <= ds ? 0 : q.spin - (q.spin > 0 ? ds : -ds); } }

  // Once per frame: parts suffer from crumpling around them and from the shock they feel, and then misbehave accordingly.
  void parts(float dt) {
    clock += dt; for (int i = 0; i < NPART; i++) { float cr = 0; V3 vn; for (int q = 0; q < 8; q++) { cr += dmg[partN[i][q]] * partW[i][q]; vn += v[partN[i][q]] * partW[i][q]; } float g = len(vn - partV[i]) / dt / 9.81f; partV[i] = vn; const PartDef& d = PARTDEF[i]; part[i] = std::min(part[i], 1 - smooth(d.soft, d.dead, cr)); if (g > d.g) part[i] = std::max(0.f, part[i] - (g - d.g) / d.g * 0.30f); }
    if (part[CRadiator] < 0.8f) coolant = std::max(0.f, coolant - (0.8f - part[CRadiator]) * dt * 0.10f); float heat = 0.25f + in.throttle * rpm / S->redline, cool = coolant * (0.6f + 0.02f * std::min(40.f, len(vel()))); float eq = 20 + 68 * clampf(heat / std::max(0.05f, cool) , 0.98f, 3.2f); if (engine > 0.03f) temp += (std::min(eq, 210.f) - temp) * dt * (eq > temp ? 0.030f : 0.05f); else temp += (25 - temp) * dt * 0.01f;
    if (temp > 128) part[CEngine] = std::max(0.f, part[CEngine] - (temp - 128) * dt * 0.0016f); engine = part[CEngine]; if (part[CTank] < 0.6f) fuel = std::max(0.f, fuel - (0.6f - part[CTank]) * dt * 0.02f); if (in.throttle > 0) fuel = std::max(0.f, fuel - in.throttle * dt * 0.00012f);
    if (part[CGearbox] < 0.55f && !lostGear) lostGear = 2 + (int)(rnd((int)(totalDmg * 100), broken) * 3);
    rubNow = rubJ / dt; crushNow = hitJ / dt;
    // close a contact once nothing has touched for a moment
    if (hitF > 0 || hitJ > 0 || rubJ > 0) { bool quiet = clock - hitT > 0.25f; if (quiet && !hits.empty() && hits.back().t < 0) hits.back().t = -hits.back().t; if (hits.empty() || hits.back().t > 0) { if (hits.size() >= 24) hits.erase(hits.begin()); hits.push_back({-clock, 0, 0, hitAt, 0}); hitCount++; hitB0 = 0; } Hit& h = hits.back(); if (hitF > h.force) { h.force = hitF; h.at = hitAt; } h.joules += hitJ + rubJ; hitP += hitJ; hitB0 += hitBreaks; int k = hitB0 ? HBreak : h.joules > 2500 && hitP > 1200 ? HCrush : hitP > 4 || h.force > 1500 ? HDent : rubSum + rubJ > 2 ? HScrape : HBrush; rubSum += rubJ; h.kind = std::max(h.kind, k); hitT = clock; hitF = hitJ = rubJ = 0; hitBreaks = 0; }
    else if (!hits.empty() && hits.back().t < 0 && clock - hitT > 0.25f) { hits.back().t = -hits.back().t; hitP = rubSum = 0; } }
  float hitT = -1, hitP = 0, rubSum = 0; int hitB0 = 0;
  // A contact force N (newtons) sliding at s m/s leaves its mark in the fine map: hairline scratches from a brush, dimples from a knock.
  void mark(int side, V3 r, float N, float s) {
    if (side < 0 || N < 25) return; if (N > hitF) { hitF = N; hitAt = r; } rubJ += 0.35f * N * s * DT; float u, w; damageUV(*S, side, r, u, w); const float dent = 255 * smooth(350, 15000, N), scr = 255 * std::min(1.f, N * s * DT * 0.018f); if (dent < 1 && scr < 0.02f) return; int cx = (int)(u * DMN), cy = (int)(w * DMN); const int R = 3;
    for (int y = -R; y <= R; y++) for (int x = -R; x <= R; x++) { int X = cx + x, Y = cy + y; if (X < 0 || Y < 0 || X >= DMN || Y >= DMN || (Y >> 6) != (cy >> 6)) continue; float k = 1 - (x * x + y * y * 2.2f) / 14.f; if (k <= 0) continue; uint8_t* p = &scuff[(Y * DMN + X) * 2]; float n = 0.55f + 0.9f * rnd(X * 7 + 1, Y), a = dent * k * n, b = scr * k * (rnd(Y, X >> 2) > 0.45f ? 1.5f : 0.25f); if (a > p[0]) { p[0] = (uint8_t)std::min(255.f, a); scuffed = true; } if (b >= 1 || rnd((int)(clock * 2000) + X, Y) < b) { int q = p[1] + std::max(1, (int)b); p[1] = (uint8_t)std::min(255, q); scuffed = true; } } }

  void wheels(const World& W) {
    for (int i = 0; i < 4; i++) { Wheel& q = wh[i]; int h = q.hub; const float WHEEL_R = S->wheelR, heavy = S->mass / 1380, R = q.flat ? WHEEL_R - 0.055f : WHEEL_R, bent = 1 - part[CSusFL + i];
      if (q.on && (beams[q.beam[0]].k < 0 || beams[q.beam[1]].k < 0)) { q.on = false; spr[i * 2].ok = spr[i * 2 + 1].ok = false; for (int e : q.beam) beams[e].k = -fabsf(beams[e].k); }
      if (q.on) { V3 fw = norm(p[q.af] - p[q.ar]), mid = mix(p[q.af], p[q.ar], (rest[h].z - rest[q.af].z) / (rest[q.ar].z - rest[q.af].z)); V3 rt = norm((p[h] - mid) * (i & 1 ? 1.f : -1.f)); V3 up = norm(cross(rt, fw)); rt = cross(fw, up);
        { float a = (i & 1 ? 1.f : -1.f) * bent * 0.13f * (i < 2 ? 1 : 0.6f); if (q.steer) a += in.steer * 0.56f * (0.45f + 0.55f * part[CSteer]) + (1 - part[CSteer]) * 0.10f; fw = fw * cosf(a) + rt * sinf(a); rt = cross(fw, up); } q.fwd = fw; q.axle = rt; q.up = up; }
      q.load = 0; q.slip *= 0.995f; q.angle = fmodf(q.angle + q.spin * DT, 2 * PI);
      Contact cs[4]; int nc = 0; float gy = W.height(p[h].x, p[h].z); if (p[h].y - gy < WHEEL_R + 0.06f && W.grip(p[h].x, p[h].z) < 0.7f) gy += 0.045f * vnoise(p[h].x * 1.9f, p[h].z * 1.9f) - 0.02f; if (p[h].y - gy < WHEEL_R + 0.02f) { V3 n = W.normal(p[h].x, p[h].z); float pen = R - (p[h].y - gy) * n.y; if (pen > 0) cs[nc++] = {n, pen, W.grip(p[h].x, p[h].z)}; }
      for (int o : nearObs) if (nc < 4 && W.obs[o].hit(p[h], R - 0.01f, cs[nc])) { float a = dot(cs[nc].n, q.axle); cs[nc].pen -= R - sqrtf(0.0121f * a * a + R * R * std::max(0.f, 1 - a * a)); if (cs[nc].pen <= 0) continue; cs[nc].mu = 0.95f; nc++; } // a tyre is a disc, not a ball
      for (int c = 0; c < nc; c++) { V3 n = cs[c].n; float vn = dot(v[h], n), N = 230000 * std::min(cs[c].pen, 0.2f) - 1500 * vn; if (N <= 0) continue; if (N > 47000) q.flat = true; f[h] += n * N; // a hit this hard bursts the tyre
        V3 vt = v[h] - n * vn; q.contact = p[h] - n * (WHEEL_R - cs[c].pen);
        if (!q.on || fabsf(dot(n, q.axle)) > 0.7f) { float s = len(vt); if (s > 1e-3f) f[h] -= vt * (std::min(0.7f * N, s * m[h] * 0.3f / DT) / s); continue; }
        V3 lf = norm(q.fwd - n * dot(q.fwd, n)), ls = cross(lf, n); float vl = dot(vt, lf), vs = dot(vt, ls), sx = q.spin * WHEEL_R - vl, sy = -vs, s = sqrtf(sx * sx + sy * sy); if (s < 1e-5f) { q.load += N; continue; }
        float sr = s / std::max(fabsf(vl), 2.5f), mu = cs[c].mu * S->grip * (1 - 0.35f * bent) * (1.18f - 0.00002f * N / heavy) * sinf(1.45f * atanf(11 * sr)); // peaked slip curve, load sensitive
        float F = mu * N * (q.flat ? 0.55f : 1.f); const float I = 1.3f; F = std::min(F, s * 0.45f / DT / (1 / m[h] + WHEEL_R * WHEEL_R / I)); V3 dir = lf * (sx / s) + ls * (sy / s); f[h] += dir * F; q.spin -= F * sx / s * WHEEL_R / I * DT;
        q.slip = std::max(q.slip * 0.98f, sr * std::min(1.f, s / 1.5f)); q.load += N; q.mu = cs[c].mu; } }
    float comp[4] = {}; for (int i = 0; i < 8; i++) { Spring& s = spr[i]; if (!s.ok) continue; V3 d = p[s.top] - p[s.hub]; float L = len(d) + 1e-6f; comp[i / 2] += (s.Ld - L) / 2; float F = s.k * (s.L0 - L); float c = s.Ld - L; if (c > 0.08f) F += 190000 * (c - 0.08f); if (c < -0.10f) F += 190000 * (c + 0.10f);
      F -= s.d * dot(v[s.top] - v[s.hub], d) / L; F = clampf(F, -30000, 45000); V3 q = d * (F / L); f[s.top] += q; f[s.hub] -= q; if (L > s.Ld * 1.7f) s.ok = false; }
    for (int a = 0; a < 2; a++) if (wh[a * 2].on && wh[a * 2 + 1].on) { float F = 11000 * S->mass / 1380 * (comp[a * 2] - comp[a * 2 + 1]); for (int e = 0; e < 2; e++) { V3 q = wh[a * 2 + e].up * (e ? -F : F); f[wh[a * 2 + e].hub] -= q; f[spr[(a * 2 + e) * 2].top] += q; } } }

  void touch(const Probe& r, V3 vp, const Contact& c) { float vn = dot(vp, c.n), N = 260000 * std::min(c.pen, 0.12f) - 420 * vn; if (N <= 0) return; V3 vt = vp - c.n * vn; float s = len(vt); mark(r.side, at(r, rest), N, s); V3 F = c.n * N; if (s > 1e-3f) F -= vt * (std::min(c.mu * N, s * 900) / s); for (int e = 0; e < 4; e++) f[r.n[e]] += F * r.w[e]; }
  V3 at(const Probe& r, const V3* a) const { return a[r.n[0]] * r.w[0] + a[r.n[1]] * r.w[1] + a[r.n[2]] * r.w[2] + a[r.n[3]] * r.w[3]; }
  void collidePanels(const World& W) { // panels can land well away from the car, so they test on their own
    for (size_t pi = bodyProbes; pi < probes.size(); pi++) { const Probe& r = probes[pi]; V3 q = at(r, p); Contact k; float h = W.height(q.x, q.z); if (q.y < h) { V3 n = W.normal(q.x, q.z); light(r, at(r, v), {n, (h - q.y) * n.y, 0.5f}); } for (int o : nearObs) if (W.obs[o].hit(q, 0, k)) light(r, at(r, v), k); } }
  float soft(const Probe& r, float vn) const { return 0.35f * m[r.n[0]] * (std::max(0.f, -vn) + 1) / DT; } // light sheets stop dead instead of being catapulted
  void light(const Probe& r, V3 vp, const Contact& c) { float vn = dot(vp, c.n), N = std::min(45000 * std::min(c.pen, 0.1f) - 70 * vn, soft(r, vn)); if (N <= 0) return; V3 vt = vp - c.n * vn; float s = len(vt); mark(r.side, at(r, rest), N, s); V3 F = c.n * N; if (s > 1e-3f) F -= vt * (std::min(c.mu * N, s * 90) / s); for (int e = 0; e < 4; e++) f[r.n[e]] += F * r.w[e]; }
  void collideWorld(const World& W) {
    float top = lo.y + 0.12f; V3 c = (lo + hi) * 0.5f; float g = -1e9f; for (int e = 0; e < 5; e++) g = std::max(g, W.height(e == 4 ? c.x : (e & 1 ? hi.x : lo.x), e == 4 ? c.z : (e & 2 ? hi.z : lo.z))); bool ground = top < g + 0.35f; if (!ground && nearObs.empty()) return;
    for (int pi = 0; pi < bodyProbes; pi++) { const Probe& r = probes[pi]; V3 q = at(r, p); Contact k; if (ground && q.y < g + 0.3f) { float h = W.height(q.x, q.z); if (q.y < h) { V3 n = W.normal(q.x, q.z); touch(r, at(r, v), {n, (h - q.y) * n.y, 0.55f}); } }
      for (int o : nearObs) if (W.obs[o].hit(q, 0, k)) touch(r, at(r, v), k); } }

  void begin(const World& W, float span) { bounds(); W.near_((lo + hi) * 0.5f, len(hi - lo) * 0.5f + len(vel()) * span + 0.6f, nearObs); }
  bool world_ok() const { V3 c = p[id(6, 2, 0)]; return std::isfinite(c.x + c.y + c.z) && c.y > -200 && len(vel()) < 250; }
  void clear() { for (int n = 0; n < NNODE; n++) f[n] = {0, -9.81f * m[n], 0}; }
  void integrate() { V3 a = vel(); float s = len(a); if (s > 1) { V3 dr = a * (-(S->style == 2 ? 0.62f : 0.40f) * s / NBODY); if (S->style == 3) dr.y -= 1.1f * s * s / NBODY; for (int n = 0; n < NBODY; n++) f[n] += dr; // drag, and downforce for the winged one
      if (!latched[PHood] && hung[PHood]) for (int n = PANEL0; n < PANEL0 + 12; n++) f[n].y += std::min(0.05f * s * s, 60.f); } // air gets under a loose bonnet
    for (int n = 0; n < NNODE; n++) { v[n] += f[n] * (im[n] * DT); p[n] += v[n] * DT; } }
};

// Probe-versus-cell contact between two deforming cars; equal and opposite, so momentum is conserved.
// Called with the same car twice it keeps torn-off panels from passing through their own shell.
inline void collideCars(Car& A, Car& B) {
  const bool self = &A == &B; bool off[NPANEL], any = false; for (int i = 0; i < NPANEL; i++) { off[i] = !A.hung[i]; any |= off[i]; } if (self && !any) return;
  V3 lo{std::max(A.lo.x, B.lo.x) - 0.05f, std::max(A.lo.y, B.lo.y) - 0.05f, std::max(A.lo.z, B.lo.z) - 0.05f}, hi{std::min(A.hi.x, B.hi.x) + 0.05f, std::min(A.hi.y, B.hi.y) + 0.05f, std::min(A.hi.z, B.hi.z) + 0.05f};
  if (lo.x > hi.x || lo.y > hi.y || lo.z > hi.z) return;
  struct Hot { const Cell* c; V3 o, a[3]; float det; V3 bl, bh; }; Hot hot[128]; int nh = 0;
  for (auto& c : B.cells) { V3 l{1e9f, 1e9f, 1e9f}, h{-1e9f, -1e9f, -1e9f}; V3 q[8]; for (int i = 0; i < 8; i++) { q[i] = B.p[c.n[i]]; l = {std::min(l.x, q[i].x), std::min(l.y, q[i].y), std::min(l.z, q[i].z)}; h = {std::max(h.x, q[i].x), std::max(h.y, q[i].y), std::max(h.z, q[i].z)}; }
    if (l.x > hi.x || h.x < lo.x || l.y > hi.y || h.y < lo.y || l.z > hi.z || h.z < lo.z) continue; Hot& t = hot[nh++]; t.c = &c; t.bl = l; t.bh = h;
    t.o = {}; for (auto& e : q) t.o += e * 0.125f; t.a[0] = (q[1] + q[3] + q[5] + q[7] - q[0] - q[2] - q[4] - q[6]) * 0.25f; t.a[1] = (q[2] + q[3] + q[6] + q[7] - q[0] - q[1] - q[4] - q[5]) * 0.25f; t.a[2] = (q[4] + q[5] + q[6] + q[7] - q[0] - q[1] - q[2] - q[3]) * 0.25f; t.det = dot(t.a[0], cross(t.a[1], t.a[2])); }
  if (nh) for (size_t pi = 0; pi < A.probes.size(); pi++) { const Probe& r = A.probes[pi]; bool lite = (int)pi >= A.bodyProbes; if (self && (!lite || !off[panelOf(r.n[0])])) continue; V3 q = A.at(r, A.p); if (q.x < lo.x || q.x > hi.x || q.y < lo.y || q.y > hi.y || q.z < lo.z || q.z > hi.z) continue;
    for (int i = 0; i < nh; i++) { Hot& t = hot[i]; if (fabsf(t.det) < 1e-5f || q.x < t.bl.x || q.x > t.bh.x || q.y < t.bl.y || q.y > t.bh.y || q.z < t.bl.z || q.z > t.bh.z) continue;
      V3 d = q - t.o, n[3] = {cross(t.a[1], t.a[2]), cross(t.a[2], t.a[0]), cross(t.a[0], t.a[1])}; float s = 1 / t.det, u[3]; bool in = true; for (int e = 0; e < 3; e++) { u[e] = dot(d, n[e]) * s + 0.5f; if (u[e] < 0 || u[e] > 1) { in = false; break; } } if (!in) continue;
      V3 va = A.at(r, A.v), vb; for (int e = 0; e < 8; e++) vb += B.v[t.c->n[e]] * 0.125f; V3 vr = va - vb; int bf = -1; float bd = 1e9f; V3 bn;
      for (int e = 0; e < 6; e++) if (t.c->ext[e]) { int ax = e / 2; float ln = len(n[ax]); if (ln < 1e-8f) continue; float dep = (e & 1 ? 1 - u[ax] : u[ax]) * fabsf(t.det) / ln; V3 nn = n[ax] * ((e & 1 ? 1.f : -1.f) * (s > 0 ? 1.f : -1.f) / ln); if (dot(vr, nn) > 0.5f) dep += 0.25f; if (dep < bd) { bd = dep; bf = e; bn = nn; } }
      if (bf < 0) continue; if (bd > 0.2f) bd = fmodf(bd, 0.25f); float vn = dot(vr, bn), N = 230000 * std::min(bd, 0.12f) - 420 * vn; if (N <= 0) continue; if (lite) N = std::min(N * 0.17f, A.soft(r, vn)); V3 vt = vr - bn * vn; float sp = len(vt); if (!self) { A.mark(r.side, A.at(r, A.rest), N, sp); V3 q0; for (int e = 0; e < 8; e++) q0 += B.rest[t.c->n[e]] * ((e & 1 ? u[0] : 1 - u[0]) * (e & 2 ? u[1] : 1 - u[1]) * (e & 4 ? u[2] : 1 - u[2])); B.mark(bf == 0 ? SLeft : bf == 1 ? SRight : bf == 3 ? STop : bf == 4 ? SFront : bf == 5 ? SRear : -1, q0, N, sp); } V3 F = bn * N; if (sp > 1e-3f) F -= vt * (std::min(0.45f * N, sp * (lite ? 90 : 700)) / sp);
      const Face& fc = t.c->face[bf]; int ax = bf / 2; float x = ax == 0 ? u[1] : u[0], y = ax == 2 ? u[1] : u[2]; float w[4] = {(1 - x) * (1 - y), x * (1 - y), (1 - x) * y, x * y}; for (int e = 0; e < 4; e++) { A.f[r.n[e]] += F * r.w[e]; B.f[fc.n[e]] -= F * w[e]; } break; } } }

struct Sim {
  World world; std::vector<Car> cars; float carry = 0; int threads = 3;
  // Advance by dt of game time. All cars share substeps so contacts are exact pairs.
  int step(float dt) {
    carry = std::min(carry + dt, 0.05f); int n = (int)(carry / DT); carry -= n * DT; if (!n) return 0; float span = n * DT;
    for (auto& c : cars) c.begin(world, span);
    for (size_t i = 0; i < cars.size(); i++) if (cars[i].asleep) for (size_t j = 0; j < cars.size(); j++) if (i != j && !cars[j].asleep && len((cars[i].lo + cars[i].hi) * 0.5f - (cars[j].lo + cars[j].hi) * 0.5f) < 7 + len(cars[j].vel()) * span) cars[i].asleep = false;
    std::vector<Car*> live; for (auto& c : cars) if (!c.asleep) live.push_back(&c);
    // shortcut: helpers are started per frame (~0.1 ms), keep them parked if profiling shows it matters
    int parts = std::max(1, std::min<int>(threads, (int)live.size())); std::atomic<int> gate{0}, turn{0};
    auto meet = [&] { int t = turn.load(); if (gate.fetch_add(1) + 1 == parts) { gate = 0; turn = t + 1; } else for (int k = 0; turn.load() == t; k++) if (k > 400) std::this_thread::yield(); };
    auto work = [&](int w) { for (int s = 0; s < n; s++) {
      for (size_t i = w; i < live.size(); i += parts) { Car& c = *live[i]; c.clear(); c.beamForces(); c.panelForces(); c.drivetrain(DT); c.wheels(world); if (s % 8 == 0) c.bounds(); c.collideWorld(world); c.collidePanels(world); }
      meet(); if (w == 0) for (size_t i = 0; i < cars.size(); i++) for (size_t j = 0; j < cars.size(); j++) if (!(cars[i].asleep && cars[j].asleep)) collideCars(cars[i], cars[j]);
      meet(); for (size_t i = w; i < live.size(); i += parts) live[i]->integrate(); } };
    { std::vector<std::thread> help; for (int w = 1; w < parts; w++) help.emplace_back(work, w); work(0); for (auto& t : help) t.join(); }
    for (auto& c : cars) if (!c.asleep) { V3 v = c.vel(); c.gNow = len(v - c.lastVel) / span / 9.81f; c.peakG = std::max(c.peakG, c.gNow); c.lastVel = v; c.still = &c != &cars[0] && len(v) < 0.06f && c.gNow < 0.4f ? c.still + span : 0; if (c.still > 2) { c.asleep = true; for (auto& q : c.v) q = {}; } c.parts(span);
      if (!c.world_ok()) c.reset(yawFrame(0, {0, 0.02f, 0})); }
    return n; }
};
