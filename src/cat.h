// Pusa: the cat. Drawing, movement and tricks. No Windows code in here except GDI+.
#pragma once
#include <cmath>
#include <vector>
#include <string>
#include <cstdlib>
#include <algorithm>
using namespace Gdiplus;
typedef unsigned int u32;
inline Color col(u32 rgb, int a = 255) { return Color((BYTE)a, (BYTE)(rgb >> 16), (BYTE)(rgb >> 8), (BYTE)rgb); }
inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
inline float rnd() { return rand() / (float)RAND_MAX; }

struct Coat { const wchar_t* id; const wchar_t* name; u32 fur, dark, belly, line, ear, eye; int stripes; u32 patch; int points; u32 seed; };
static const Coat COATS[6] = {
  { L"ginger", L"Ginger", 0xf2994a, 0xc96a1e, 0xfff1de, 0x6b3410, 0xffb9a8, 0x3f7d3a, 1, 0, 0, 0xf2994a },
  { L"tuxedo", L"Tuxedo", 0x33353f, 0x33353f, 0xffffff, 0x8d92a3, 0xe79aa9, 0xf2c230, 0, 0, 0, 0x5d6bb0 },
  { L"gray", L"Gray", 0x97a3b3, 0x6c7889, 0xe9eef4, 0x3d4653, 0xf3b3bd, 0xd98a1f, 1, 0, 0, 0x7391b8 },
  { L"cream", L"Cream", 0xfbe6c4, 0xe9c48f, 0xfffaf0, 0x7a5a38, 0xffb7b0, 0x3b82b8, 0, 0, 0, 0xe8b75a },
  { L"calico", L"Calico", 0xfffaf3, 0xec9443, 0xffffff, 0x5a4334, 0xffb7b0, 0x4d8a45, 0, 0x4a3f3d, 0, 0xec7a5a },
  { L"siamese", L"Siamese", 0xeadcc8, 0x6b4f41, 0xf8f0e4, 0x46332a, 0x8a6655, 0x2f8fd6, 0, 0, 1, 0xa9745a } };

// ---------- small drawing helpers
inline void setup(Graphics& g) { g.SetSmoothingMode(SmoothingModeAntiAlias); g.SetPixelOffsetMode(PixelOffsetModeHalf); g.SetTextRenderingHint(TextRenderingHintAntiAlias); }
struct RoundPen : Pen { RoundPen(Color c, float w) : Pen(c, w) { SetLineCap(LineCapRound, LineCapRound, DashCapRound); SetLineJoin(LineJoinRound); } };
inline void ell(Graphics& g, u32 fill, float cx, float cy, float rx, float ry, float rot = 0, int a = 255) {
  SolidBrush b(col(fill, a));
  if (!rot) { g.FillEllipse(&b, cx - rx, cy - ry, rx * 2, ry * 2); return; }
  GraphicsState s = g.Save(); g.TranslateTransform(cx, cy); g.RotateTransform(rot * 57.2958f); g.FillEllipse(&b, -rx, -ry, rx * 2, ry * 2); g.Restore(s);
}
inline void ring(Graphics& g, u32 line, float w, float cx, float cy, float rx, float ry, float rot = 0) {
  RoundPen p(col(line), w); GraphicsState s = g.Save(); g.TranslateTransform(cx, cy); g.RotateTransform(rot * 57.2958f); g.DrawEllipse(&p, -rx, -ry, rx * 2, ry * 2); g.Restore(s);
}
inline void lineTo(Graphics& g, u32 c, float w, float x1, float y1, float x2, float y2, int a = 255) { RoundPen p(col(c, a), w); g.DrawLine(&p, x1, y1, x2, y2); }
// Reads the usual SVG path letters: M L H V C Q Z, big and small.
inline void svg(GraphicsPath& P, const char* d) {
  float x = 0, y = 0, sx = 0, sy = 0; char c = 0; bool open = false;
  auto num = [&]() { while (*d == ' ' || *d == ',') d++; char* e; float v = strtof(d, &e); d = e; return v; };
  while (*d) {
    while (*d == ' ' || *d == ',') d++;
    if (!*d) break;
    if (isalpha(*d)) c = *d++;
    bool r = c >= 'a'; char C = r ? c - 32 : c; float ox = r ? x : 0, oy = r ? y : 0;
    if (C == 'Z') { P.CloseFigure(); x = sx; y = sy; c = 0; continue; }
    if (C == 'M') { x = ox + num(); y = oy + num(); sx = x; sy = y; P.StartFigure(); c = r ? 'l' : 'L'; }
    else if (C == 'L') { float a = ox + num(), b = oy + num(); P.AddLine(x, y, a, b); x = a; y = b; }
    else if (C == 'H') { float a = ox + num(); P.AddLine(x, y, a, y); x = a; }
    else if (C == 'V') { float b = oy + num(); P.AddLine(x, y, x, b); y = b; }
    else if (C == 'C') { float a = ox + num(), b = oy + num(), e = ox + num(), f = oy + num(), h = ox + num(), i = oy + num(); P.AddBezier(x, y, a, b, e, f, h, i); x = h; y = i; }
    else if (C == 'Q') { float a = ox + num(), b = oy + num(), h = ox + num(), i = oy + num(); P.AddBezier(x, y, x + (a - x) * 2 / 3, y + (b - y) * 2 / 3, h + (a - h) * 2 / 3, i + (b - i) * 2 / 3, h, i); x = h; y = i; }
    else break;
  }
}
inline void shapeP(Graphics& g, const char* d, long long fill, long long line, float w) {
  GraphicsPath P; svg(P, d);
  if (fill >= 0) { SolidBrush b(col((u32)fill)); g.FillPath(&b, &P); }
  if (line >= 0) { RoundPen p(col((u32)line), w); g.DrawPath(&p, &P); }
}
inline void roundRect(GraphicsPath& P, float x, float y, float w, float h, float r) {
  r = std::min(r, std::min(w, h) / 2); float d = r * 2;
  P.AddArc(x, y, d, d, 180, 90); P.AddArc(x + w - d, y, d, d, 270, 90); P.AddArc(x + w - d, y + h - d, d, d, 0, 90); P.AddArc(x, y + h - d, d, d, 90, 90); P.CloseFigure();
}
inline void box(Graphics& g, u32 fill, float x, float y, float w, float h, float r, int a = 255) { SolidBrush b(col(fill, a)); if (r < .5f) { g.FillRectangle(&b, x, y, w, h); return; } GraphicsPath P; roundRect(P, x, y, w, h, r); g.FillPath(&b, &P); }
inline void boxLine(Graphics& g, u32 line, float lw, float x, float y, float w, float h, float r) { GraphicsPath P; roundRect(P, x, y, w, h, r); RoundPen p(col(line), lw); g.DrawPath(&p, &P); }

enum Pose { STAND, WALK, SWAT, SIT, NAP, STALK, DRAG, GROOM, YAWN, STRETCH, SCRATCH, KNEAD, PLAY, ROLL, MEOW, FLY };
enum Mode { POLITE, REST, BOTTOM, CLOSE_BY };
enum Kind { K_NONE, K_TEXT, K_LINK };
enum Snd { S_MEOW, S_CHIRP, S_SWAT, S_PURR, S_YAWN };
inline float trickLen(Pose p) { switch (p) { case GROOM: case KNEAD: return 3; case STRETCH: return 2; case SCRATCH: return 1.8f; case YAWN: return 1.5f; case ROLL: return 1.6f; case FLY: return 2.2f; default: return 1.4f; } }
struct HeadOpt { float tilt = 0, yawn = 0, lick = 0; bool sleep = false, happy = false, big = false; };
struct SitOpt : HeadOpt { float hx = 0, hy = 0, pawX = 0, pawY = 0; bool paw = false; };
extern void drawWord(Graphics& g, const wchar_t* s, float size, u32 c, int a, float x, float y, u32 halo);

struct Cat {
  float x = 200, y = 200, t = 0, walk = 0, still = 0, swat = 0, meow = 0, nextAct = 4, px = 200, py = 200, alpha = 1, scale = 1, size = 1, bar = 0, hover = 0, dx0 = 0, dy0 = 0;
  float actT = 0, actLen = 0; Pose act = STAND, last = STAND, state = STAND; bool hasAct = false, asked = false;
  int dir = 1, side = 1, coat = 0; bool moving = false, fast = false, flying = false; float tilt = 0; bool down = false, dragging = false, toy = false;
  Mode mode = POLITE; Kind kind = K_NONE; float dpi = 1; std::vector<float> clicks; void (*sound)(Snd) = nullptr;
  void play(Snd s) { if (sound) sound(s); }

  void perform(Pose p, bool byUser = false) {
    if (p == MEOW) { meow = .7f; still = std::min(still, 3.f); play(S_MEOW); return; }
    act = p; actT = 0; actLen = trickLen(p); hasAct = true; asked = byUser; if (byUser) still = 2.5f;
    if (p == ROLL) play(S_CHIRP); if (p == KNEAD) play(S_PURR); if (p == YAWN) play(S_YAWN);
  }
  void press() {
    down = true; dx0 = px; dy0 = py; still = 0; hasAct = false;
    clicks.erase(std::remove_if(clicks.begin(), clicks.end(), [&](float c) { return t - c >= 1.6f; }), clicks.end()); clicks.push_back(t);
    if (clicks.size() >= 5) { clicks.clear(); perform(ROLL); return; }
    swat = .32f; play(S_SWAT);
  }
  void release() { down = dragging = false; }

  void update(float dt, float mx, float my, float L, float T, float R, float B) {
    dt = std::min(dt, .1f); t += dt;
    if (std::hypot(mx - px, my - py) > 2) { px = mx; py = my; still = 0; nextAct = 3.5f + rnd() * 2; } else still += dt;
    if (down && !dragging && std::hypot(mx - dx0, my - dy0) > 12 * dpi) dragging = true;
    swat = std::max(0.f, swat - dt); meow = std::max(0.f, meow - dt); hover = kind == K_LINK ? hover + dt : 0;
    bool low = mode == BOTTOM, drag = dragging && !low;
    float base = size * dpi, s = scale = low && bar > 30 ? std::min(base, bar / 70) : base;
    float gap = (drag ? 36 : mode == POLITE ? 78 : 50) * s;
    // The cat changes sides only once the pointer is clearly past it, so it never flips back and forth.
    if (side > 0 ? x > mx + 22 * s : x < mx - 22 * s) side = -side;
    if (mx - gap < L + 38 * s) side = -1; else if (mx + gap > R - 38 * s) side = 1;
    float tx = clampf(mx - side * gap, L + 38 * s, R - 38 * s), ty = low ? B - 4 : clampf(my + 36 * s, T + 68 * s, B - 6);
    float dx = tx - x, dy = ty - y, d = std::hypot(dx, dy);
    float want = 1;
    if (mode == POLITE) want = kind == K_TEXT ? 0 : kind == K_LINK ? .4f : state == NAP ? .55f : 1;
    else if (low && std::fabs(mx - x) < 70 * s + 20 && my > y - 80 * s - 20) want = .25f;
    if (meow > 0 || (hasAct && asked)) want = std::max(want, .9f);
    alpha += (want - alpha) * std::min(1.f, dt * (want < alpha ? 14 : 5)); if (std::fabs(want - alpha) < .01f) alpha = want;
    bool busy = hasAct && asked;
    if (!moving && d > (drag ? 1 : 24 * s)) { moving = true; if (!busy) hasAct = false; }
    if (moving && !busy) {
      // A very fast mouse leaves the cat far behind, so it takes off. It lands once it has nearly caught up.
      if (drag || low) flying = false; else if (d > 430 * dpi) flying = true; else if (d < 90 * s) flying = false;
      float step = std::min(d, clampf(d * (drag ? 14 : flying ? 6.5f : 5), (flying ? 520 : 90) * dpi, (flying ? 4200 : 2600) * dpi) * dt);
      float aim = flying ? clampf(std::atan2(dy, std::fabs(dx) + 1), -.6f, .6f) : 0; tilt += (aim - tilt) * std::min(1.f, dt * 10);
      if (d > .01f) { x += dx / d * step; y += dy / d * step; }
      walk += std::min(step / s, 9.f) * .16f; fast = dt > 0 && step / dt > 420 * dpi;
      if (d - step < 1.5f) { moving = flying = false; dir = side; } else if (std::fabs(dx) > 6) dir = dx > 0 ? 1 : -1;
      if (drag) dir = side;
      state = drag ? DRAG : flying ? FLY : WALK; return;
    }
    dir = side;
    if (hasAct && (actT += dt) > actLen) hasAct = false;
    if (!hasAct && !drag && still > nextAct && still < 17) {
      Pose list[] = { GROOM, YAWN, STRETCH, SCRATCH, KNEAD, ROLL, PLAY }, p; int n = toy && !low ? 7 : 6;
      do p = list[rand() % n]; while (p == last);
      last = p; perform(p); nextAct = still + actLen + 2 + rnd() * 2.5f;
    }
    Pose was = state;
    state = drag ? DRAG : hasAct ? act : swat > 0 ? SWAT : hover > .35f && still < 9 ? STALK : still > 20 ? NAP : still > 1.8f ? SIT : STAND;
    if (state == NAP && was != NAP) play(S_PURR);
  }

  // ---------- drawing. (0,0) is between the cat's feet.
  float ease() const { return hasAct ? clampf(std::min(actT * 5, (actLen - actT) * 5), 0, 1) : 1; }
  u32 legCol(const Coat& c) const { return c.points ? c.dark : c.fur; }
  u32 tailCol(const Coat& c) const { return c.points || c.patch ? c.dark : c.fur; }
  void oval(Graphics& g, const Coat& c, float cx, float cy, float rx, float ry, float rot = 0) { ell(g, c.fur, cx, cy, rx, ry, rot); ring(g, c.line, 2.4f, cx, cy, rx, ry, rot); }
  void limb(Graphics& g, const Coat& c, float x1, float y1, float x2, float y2) {
    lineTo(g, c.line, 11.4f, x1, y1, x2, y2); lineTo(g, legCol(c), 7, x1, y1, x2, y2); lineTo(g, c.belly, 7, x2 + (x1 - x2) * .12f, y2 + (y1 - y2) * .12f, x2, y2);
  }
  void tail(Graphics& g, const Coat& c, float X, float Y, float a, float b, float ex, float ey) {
    for (int i = 0; i < 2; i++) { RoundPen p(col(i ? tailCol(c) : c.line), i ? 6.6f : 11); g.DrawBezier(&p, X, Y, X - 14, Y + a, X - 24, Y + b, X + ex, Y + ey); }
  }
  void marks(Graphics& g, const Coat& c, float cx, float cy, float rx, float ry) {
    GraphicsState s = g.Save(); GraphicsPath P; P.AddEllipse(cx - rx + .6f, cy - ry + .6f, rx * 2 - 1.2f, ry * 2 - 1.2f); g.SetClip(&P, CombineModeIntersect);
    ell(g, c.belly, cx + 4, cy + ry, rx * .8f, ry * .62f);
    if (c.stripes) for (int o = -13; o < 6; o += 9) lineTo(g, c.dark, 4, cx + o, cy - ry - 2, cx + o - 2, cy - ry * .25f);
    if (c.patch) { ell(g, c.dark, cx - 12, cy - 9, 12, 10); ell(g, c.patch, cx + 8, cy - 12, 8, 7); }
    g.Restore(s); ring(g, c.line, 2.4f, cx, cy, rx, ry);
  }
  void head(Graphics& g, const Coat& c, float X, float Y, const HeadOpt& o) {
    GraphicsState s0 = g.Save(); g.TranslateTransform(X, Y); g.RotateTransform(o.tilt * 57.2958f);
    float tw = std::sin(t * 1.7f) > .97f ? 2 : 0;
    for (int k = -1; k < 2; k += 2) {
      u32 f = c.points || (c.patch && k > 0) ? c.dark : c.patch && k < 0 ? c.patch : c.fur;
      PointF e[3] = { { k * 16.f, -5 }, { k * 15.f + tw, -24 }, { k * 3.f, -14 } }; SolidBrush b(col(f)); g.FillPolygon(&b, e, 3); RoundPen p(col(c.line), 2.4f); g.DrawPolygon(&p, e, 3);
      PointF i[3] = { { k * 13.f, -10 }, { k * 13.f + tw, -19 }, { k * 7.f, -14 } }; SolidBrush q(col(c.ear)); g.FillPolygon(&q, i, 3);
    }
    ell(g, c.fur, 0, 0, 18.5f, 15.5f);
    GraphicsState s1 = g.Save(); GraphicsPath P; P.AddEllipse(-17.8f, -14.8f, 35.6f, 29.6f); g.SetClip(&P, CombineModeIntersect);
    if (c.stripes) for (int k = -5; k < 6; k += 5) lineTo(g, c.dark, 3, (float)k, -16, k * .8f, -9);
    if (c.patch) { ell(g, c.dark, 13, -9, 11, 10); ell(g, c.patch, -14, -10, 9, 8); }
    ell(g, c.points ? c.dark : c.belly, 2, 9, 11, 8.5f); g.Restore(s1); ring(g, c.line, 2.4f, 0, 0, 18.5f, 15.5f);
    bool blink = o.sleep || o.happy || std::fmod(t, 4.3f) < .13f;
    float lx = (px - x) * dir / scale - X, ly = (py - y) / scale - Y, l = std::max(12.f, std::hypot(lx, ly)); lx = lx / l * 1.6f; ly = ly / l * 1.6f;
    for (int k = -1; k < 2; k += 2) {
      float ex = 2 + k * 7.5f;
      if (blink) { RoundPen p(col(c.fur == 0x33353f ? 0xe6e8ef : c.line), 2); float ey = o.happy ? 1.f : -2.f; g.DrawArc(&p, ex - 3.4f, ey - 3.4f, 6.8f, 6.8f, o.happy ? 180.f : 0.f, 180.f); continue; }
      ell(g, c.eye, ex, -1.5f, 4.3f, 5); ell(g, 0x17131a, ex + lx, -1.5f + ly, o.big || state == SWAT ? 3.5f : 2.5f, 3.8f); ell(g, 0xffffff, ex + lx + 1, -3 + ly, 1.2f, 1.2f);
    }
    PointF n[3] = { { 0, 4 }, { 4, 4 }, { 2, 6.3f } }; SolidBrush nb(col(c.points ? 0xc98d86 : 0xe8788a)); g.FillPolygon(&nb, n, 3);
    if (o.yawn > 0) { ell(g, 0xa8364a, 2, 9.5f, 4, 6 * o.yawn); ell(g, 0xf08fa0, 2, 9.5f + 3 * o.yawn, 2.6f, 2.4f * o.yawn); }
    else if (meow > 0) ell(g, 0xa8364a, 2, 9.5f, 3, 1.5f + 2.5f * std::sin(meow / .7f * 3.1416f));
    else shapeP(g, "M-1.5 7.6Q.8 9.4 2 6.6Q3.2 9.4 5.5 7.6", -1, c.points ? 0xf1e4d6 : 0x5a3a3a, 1.3f);
    if (o.lick > 0) ell(g, 0xf08fa0, 5, 10.5f, 2.4f, 3.4f * o.lick, -.4f);
    for (int k = -1; k < 2; k += 2) for (int v = 0; v < 4; v += 3) lineTo(g, c.line, 1, 2 + k * 11.f, 5 + v * .7f, 2 + k * 21.f, 3 + v * 1.8f);
    g.Restore(s0);
    if (meow > 0) { GraphicsState s = g.Save(); g.TranslateTransform(X + 16, Y - 26); g.ScaleTransform((float)dir, 1); box(g, 0xffffff, -24, -13, 48, 19, 9); boxLine(g, 0x4a4350, 1.6f, -24, -13, 48, 19, 9); drawWord(g, L"meow!", 12.5f, 0x4a4350, 255, 0, -3.6f, 0); g.Restore(s); }
  }
  void body(Graphics& g, const Coat& c, bool wk, float sw) {
    float w = walk, amp = wk ? (fast ? 13 : 8) : 0, bob = wk ? std::fabs(std::sin(w)) * (fast ? 5 : 2) : std::sin(t * 2.4f) * .7f;
    auto leg = [&](float X, float ph) { limb(g, c, X, -20 - bob, X + std::sin(w + ph) * amp, -4 - (wk ? std::max(0.f, std::cos(w + ph)) * 5 : 0)); };
    tail(g, c, -22, -28 - bob, 2, -34, -16 + std::sin(t * 3) * 6, -30); leg(-12, 3.1416f); leg(18, 0);
    GraphicsState s = g.Save(); g.TranslateTransform(0, -25 - bob); g.RotateTransform((-.05f - sw * .12f) * 57.2958f); ell(g, c.fur, 0, 0, 27, 14); marks(g, c, 0, 0, 27, 14); g.Restore(s);
    leg(-19, 0); if (sw > 0) limb(g, c, 14, -22, 20 + 24 * sw, -14 - 26 * sw); else leg(12, 3.1416f);
    HeadOpt o; o.tilt = wk ? .04f : sw * -.12f; head(g, c, 24 + sw * 3, -40 - bob - sw * 3, o);
  }
  void sit(Graphics& g, const Coat& c, const SitOpt& o) {
    float b = std::sin(t * 2.2f) * .8f; tail(g, c, -12, -9, 12, 6, -26, -10 + std::sin(t * 2.5f) * 7);
    GraphicsPath P; P.AddBezier(-20.f, -4.f, -24.f, -24.f, -8.f, -44 - b, 6.f, -40 - b); P.AddBezier(6.f, -40 - b, 18.f, -36.f, 18.f, -14.f, 18.f, -4.f); P.AddBezier(18.f, -4.f, 5.3f, -.7f, -7.f, -.7f, -20.f, -4.f); P.CloseFigure();
    SolidBrush f(col(c.fur)); g.FillPath(&f, &P);
    GraphicsState s = g.Save(); g.SetClip(&P, CombineModeIntersect); ell(g, c.belly, 9, -20, 7, 12);
    if (c.stripes) for (int k = 0; k < 3; k++) lineTo(g, c.dark, 3.6f, -19 + k * 4.f, -13 - k * 8.f, -9 + k * 4.f, -12 - k * 8.f);
    if (c.patch) ell(g, c.dark, -9, -15, 8, 9);
    g.Restore(s); RoundPen p(col(c.line), 2.4f); g.DrawPath(&p, &P);
    limb(g, c, 7, -16, 7, -4); if (!o.paw) limb(g, c, 15, -16, 15, -4);
    HeadOpt h = o; if (!h.tilt) h.tilt = std::sin(t * .9f) * .05f; head(g, c, 10 + o.hx, -48 - b + o.hy, h);
    if (o.paw) limb(g, c, 14, -24, o.pawX, o.pawY);
  }
  void draw(Graphics& g) {
    const Coat& c = COATS[coat]; float e = ease(); GraphicsState s0 = g.Save(); g.ScaleTransform(dir * scale, scale);
    if (state != ROLL && state != FLY) ell(g, 0, 0, 1, 30, 4.5f, 0, 36);
    switch (state) {
    case WALK: body(g, c, true, 0); break;
    case SWAT: body(g, c, false, std::sin((.32f - swat) / .32f * 3.1416f)); break;
    case SIT: sit(g, c, SitOpt()); break;
    case GROOM: { float l = std::sin(t * 9); SitOpt o; o.sleep = true; o.lick = .7f + l * .3f; o.hx = 1; o.hy = 4 * e + l; o.tilt = .16f * e; o.paw = true; o.pawX = 22 - l * 1.5f; o.pawY = -34 - e * 4 + l * 3; sit(g, c, o); break; }
    case YAWN: { SitOpt o; o.sleep = true; o.yawn = std::max(.15f, e); o.hy = -3 * e; o.tilt = -.22f * e; sit(g, c, o); break; }
    case PLAY: { float k = std::fabs(std::sin(t * 9)); SitOpt o; o.big = true; o.hx = 2; o.tilt = -.06f; o.paw = true; o.pawX = 24 + k * 13; o.pawY = -26 - k * 16; sit(g, c, o); break; }
    case SCRATCH: { float k = std::sin(t * 34) * 3; SitOpt o; o.happy = true; o.tilt = -.3f * e + k * .01f; o.hx = -2 * e; o.hy = 5 * e; sit(g, c, o); limb(g, c, -13, -12, -20 * e - 4 + k, -14 - 26 * e + k); break; }
    case STRETCH: {
      tail(g, c, -20, -31 - 6 * e, -4, -26, -6 + std::sin(t * 5) * 4, -34); limb(g, c, -12, -24, -10, -4); limb(g, c, 14, -12, 24 + 16 * e, -4);
      GraphicsState s = g.Save(); g.TranslateTransform(0, -23); g.RotateTransform(.32f * e * 57.3f); ell(g, c.fur, 0, 0, 27 + 2 * e, 13); marks(g, c, 0, 0, 27 + 2 * e, 13); g.Restore(s);
      limb(g, c, -19, -24, -19, -4); limb(g, c, 10, -10, 18 + 16 * e, -4); HeadOpt o; o.happy = true; o.tilt = -.1f * e; head(g, c, 25 + 3 * e, -40 + 15 * e, o); break; }
    case KNEAD: {
      float k = std::sin(t * 7); auto leg = [&](float X, float l) { limb(g, c, X, -20, X + 2, -4 - l * 6); };
      tail(g, c, -22, -28, 2, -34, -16 + std::sin(t * 2) * 5, -30); leg(-12, 0); leg(20, std::max(0.f, k)); ell(g, c.fur, 0, -25, 27, 14); marks(g, c, 0, -25, 27, 14);
      leg(-19, 0); leg(12, std::max(0.f, -k)); HeadOpt o; o.happy = true; o.tilt = k * .05f; head(g, c, 24, -39 + std::fabs(k), o); break; }
    case STALK: {
      float w = std::sin(t * 11) * 2.2f; tail(g, c, -24 + w, -20, 4, -4, -24, -8 + std::sin(t * 6) * 7); limb(g, c, -10, -14, -8, -4); limb(g, c, 18, -12, 25, -4);
      GraphicsState s = g.Save(); g.TranslateTransform(-2 + w, -17); g.RotateTransform(6.9f); ell(g, c.fur, 0, 0, 28, 12.5f); marks(g, c, 0, 0, 28, 12.5f); g.Restore(s);
      limb(g, c, -20 + w, -14, -17, -4); limb(g, c, 12, -10, 18, -4); HeadOpt o; o.big = true; head(g, c, 25, -23, o); break; }
    case DRAG: {
      float hx = clampf((px - x) * dir / scale, 16, 40), hy = clampf((py - y) / scale, -62, -28), w = std::sin(t * 14) * 2;
      tail(g, c, -17, -14, 6, -8, -28, -20 + w * 3); limb(g, c, -8, -14, -14 - w, -4); limb(g, c, 14, -34, hx + 3, hy + 5);
      GraphicsState s = g.Save(); g.TranslateTransform(0, -25); g.RotateTransform(-43); ell(g, c.fur, 0, 0, 25, 12.5f); marks(g, c, 0, 0, 25, 12.5f); g.Restore(s);
      limb(g, c, -12, -12, -5 + w, -4); HeadOpt o; o.big = true; o.tilt = -.12f + w * .02f; head(g, c, 12, -47, o); limb(g, c, 10, -30, hx - 3, hy + 7); break; }
    case FLY: { // cape on, paws out
      float w = std::sin(t * 16), v = std::sin(t * 16 - 1.4f), up = hasAct ? std::sin(t * 3) * 3 : 0;
      g.TranslateTransform(4, -46 + up); g.RotateTransform((hasAct ? -.12f : tilt) * 57.3f);
      for (int i = 0; i < 3; i++) { float p = std::fmod(t * 3 + i * .37f, 1.f); lineTo(g, 0x9fb4d8, 2.6f, -62 - p * 14, -16 + i * 15.f, -80 - p * 14, -16 + i * 15.f, (int)(230 * (1 - p))); }
      tail(g, c, -22, 2, 2, 12, -32, 6 + w * 4); limb(g, c, -14, 5, -38, 11 + v * 2); limb(g, c, 14, 2, 45, -5 + w);
      ell(g, c.fur, 0, 0, 27, 12.5f); marks(g, c, 0, 0, 27, 12.5f); limb(g, c, -17, 7, -36, 18 - v * 2);
      GraphicsPath P; P.AddBezier(17.f, -9.f, 0.f, -22.f, -26.f, -20 + w * 5, -54.f, -21 + v * 6); P.AddLine(-54.f, -21 + v * 6, -49.f, -1 + w * 5); P.AddBezier(-49.f, -1 + w * 5, -28.f, -6 + v * 4, -6.f, -3.f, 13.f, 1.f); P.CloseFigure();
      SolidBrush red(col(0xe0413a)); g.FillPath(&red, &P); RoundPen rp(col(0x7a1b17), 2.4f); g.DrawPath(&rp, &P);
      HeadOpt o; o.big = true; o.tilt = -.08f; head(g, c, 23, -9, o); limb(g, c, 12, 8, 43, 7 - w); break; }
    case NAP: {
      float b = std::sin(t * 1.6f) * 1.2f; ell(g, c.fur, -3, -15 - b / 2, 29, 15 + b / 2); marks(g, c, -3, -15 - b / 2, 29, 15 + b / 2);
      HeadOpt o; o.sleep = true; o.tilt = .16f; head(g, c, 17, -14 - b * .3f, o);
      for (int i = 0; i < 2; i++) { RoundPen p(col(i ? tailCol(c) : c.line), i ? 6.6f : 11); g.DrawBezier(&p, -28.f, -10.f, -32.f, 2.f, -8.f, -1.f, 6.f, -3.f); }
      GraphicsState s = g.Save(); g.ScaleTransform((float)dir, 1);
      for (int i = 0; i < 3; i++) { float p = std::fmod(t * .35f + i / 3.f, 1.f); drawWord(g, L"z", 12 + p * 9, 0x6d78d8, (int)(255 * std::sin(p * 3.1416f)), dir * (30 + p * 14), -36 - p * 34, 0xffffff); }
      g.Restore(s); break; }
    case ROLL: {
      float k = hasAct ? actT : .8f, w = std::sin(k * 13) * 5; g.RotateTransform(std::sin(k * 6.5f) * 5.7f); g.TranslateTransform(0, (1 - e) * -6);
      tail(g, c, -24, -12, 4, 8, -28, -4 + w); oval(g, c, -2, -14, 28, 14); ell(g, c.belly, -2, -19, 20, 7.5f);
      float X[] = { -18, -9, 6, 14 }; int q[] = { 1, -1, 1, -1 }; for (int i = 0; i < 4; i++) limb(g, c, X[i], -19, X[i] + w * q[i] * .7f, -19 - 17 * e);
      HeadOpt o; o.happy = true; o.tilt = .5f + w * .02f; head(g, c, 27, -14, o); break; }
    default: body(g, c, false, 0);
    }
    g.Restore(s0);
  }
};

// ---------- pointer toys, in a 32 x 32 box
struct Toy { const wchar_t* id; const wchar_t* name; };
static const Toy TOYS[6] = { { L"standard", L"Standard" }, { L"yarn", L"Yarn ball" }, { L"laser", L"Laser dot" }, { L"fish", L"Fish" }, { L"mouse", L"Toy mouse" }, { L"feather", L"Feather" } };
inline void drawToy(Graphics& g, int k) {
  auto P = [&](const char* d, long long f, long long l, float w = 1.4f) { shapeP(g, d, f, l, w); };
  if (k == 0) P("M4 2v22l5.5 -5 3.6 8.4 3.8 -1.7 -3.6 -8.1H21z", 0xffffff, 0x1d1b20, 1.8f);
  if (k == 1) { P("M20 29q6 3 10 -1", -1, 0xffffff, 4); P("M20 29q6 3 10 -1", -1, 0x4a5cc4, 1.8f); ring(g, 0xffffff, 3, 19, 19, 10, 10); ell(g, 0x6b7fe8, 19, 19, 10, 10); ring(g, 0x333f8f, 1.3f, 19, 19, 10, 10); P("M10.5 15q8 -5 17 1M9.5 19.5q9 -6 19 1M12 25.5q2 -11 10 -15.5M18 28.5q1 -10 8.5 -15", -1, 0xcfd7ff, 1.3f); }
  if (k == 2) { for (int i = 13; i > 5; i -= 2) ell(g, 0xff1e32, 16, 16, (float)i, (float)i, 0, 34); ell(g, 0xf0142f, 16, 16, 5, 5); ring(g, 0xffffff, 1.2f, 16, 16, 5, 5); ell(g, 0xffd9dd, 16, 16, 1.8f, 1.8f); }
  if (k == 3) { const char* d = "M7 19q8 -11 17 -3l6 -5q-2 7 0 14l-6 -5q-9 8 -17 -1z"; P(d, -1, 0xffffff, 4); P(d, 0x36b5c9, 0x0f5a6b); P("M16 13.5q3 5.5 0 11", -1, 0x0f5a6b, 1.2f); ell(g, 0x0b2b33, 12, 18, 1.4f, 1.4f); }
  if (k == 4) { P("M27 23q5 1 3 6", -1, 0xffffff, 4); P("M27 23q5 1 3 6", -1, 0xd2748a, 1.8f); const char* d = "M6 24q1 -13 13 -13t10 13z"; d = "M6 24Q7 11 19 11Q29 11 29 24z"; P(d, -1, 0xffffff, 4); P(d, 0xaab2bf, 0x3f4753); ell(g, 0xf2a9b8, 15, 14, 4, 4); ring(g, 0x3f4753, 1.2f, 15, 14, 4, 4); ell(g, 0x22262d, 11, 20, 1.3f, 1.3f); ell(g, 0xd2546f, 6.4f, 23, 1.5f, 1.5f); }
  if (k == 5) { const char* d = "M8 9q15 -3 21 19Q9 27 8 9z"; P(d, -1, 0xffffff, 4); P(d, 0xff8a3d, 0x8f3d0c); P("M8 9q11 6 21 19M14 12l0 6M19 16l0 8M16 13.5l6 -1M21 18.5l6 -.5", -1, 0x8f3d0c, 1.1f); }
  if (k != 0 && k != 2) P("M2 2l1.5 10 3 -3.5 5 -1.5z", 0xffffff, 0x1d1b20);
}
