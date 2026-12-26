// Pusa Cursor 2.1 - developed by P. DANQUE (@krukkrukimamorz)
// A small native Windows app. One process, no browser inside.
// It reads the pointer position, its shape and the mouse buttons. It never reads the keyboard outside its own windows.
#ifndef UNICODE
#define UNICODE
#define _UNICODE
#endif
#define _WIN32_WINNT 0x0A00
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <mmsystem.h>
#include <algorithm>
using std::min; using std::max;
#include <gdiplus.h>
#include "cat.h"

// ---------- state
static HINSTANCE inst; static Cat cat; static bool sounds = false, showCat = true, seenClose = false, seenRest = false, fullscreen = false, placing = false, onBattery = false;
static int toy = 0; static float restX = -1, restY = -1; static HWND host; static UINT WM_TASKBAR, WM_OPEN;
static Mode lastFollow = POLITE; static wchar_t iniPath[MAX_PATH], dirPath[MAX_PATH];
enum { T_CAT = 1, T_FADE, T_STAGE, T_TIP, T_SLOW };
static HWND makeMenu(); static HWND makeApp(); static void openApp(int page = -1); static void setMode(Mode m, bool here = false); static void wakeTimer(); static void quitApp(); static void showTip(const wchar_t*, int, int, int); static void refreshApp(); static void stackApp(bool); static void drawCat(); static void saveAll(); static void setShow(bool);

// ---------- fonts and text
static PrivateFontCollection* fonts; enum F { TEXT, BOLD, HEAD };
static const Font* font(F f, float size) {
  struct E { F f; float s; Font* p; }; static std::vector<E> cache;
  for (auto& e : cache) if (e.f == f && e.s == size) return e.p;
  if (cache.size() > 60) { for (auto& e : cache) delete e.p; cache.clear(); }
  static const wchar_t* names[] = { L"PusaText", L"PusaBold", L"PusaHead" }; FontFamily fam(names[f], fonts);
  Font* p = fam.IsAvailable() ? new Font(&fam, size, FontStyleRegular, UnitPixel) : new Font(L"Segoe UI", size, f == TEXT ? FontStyleRegular : FontStyleBold, UnitPixel);
  cache.push_back({ f, size, p }); return p;
}
static const StringFormat* fmt(int align, bool middle) {
  static StringFormat* c[6]; int i = align + (middle ? 3 : 0);
  if (!c[i]) { c[i] = new StringFormat(StringFormat::GenericTypographic()); c[i]->SetFormatFlags(StringFormatFlagsNoClip); c[i]->SetAlignment((StringAlignment)align); c[i]->SetLineAlignment(middle ? StringAlignmentCenter : StringAlignmentNear); c[i]->SetTrimming(StringTrimmingNone); }
  return c[i];
}
static void text(Graphics& g, const wchar_t* s, F f, float size, u32 c, float x, float y, float w, float h, int align = 0, bool middle = false) { SolidBrush b(col(c)); g.DrawString(s, -1, font(f, size), RectF(x, y, w, h), fmt(align, middle), &b); }
void drawWord(Graphics& g, const wchar_t* s, float size, u32 c, int a, float x, float y, u32 halo) {
  size = std::round(size); SolidBrush b(col(c, a)); RectF r(x - 40, y - 15, 80, 30);
  if (halo) { SolidBrush h(col(halo, a)); for (int i = 0; i < 4; i++) { RectF q = r; q.X += (i & 1) * 2 - 1.f; q.Y += (i & 2) - 1.f; g.DrawString(s, -1, font(BOLD, size), q, fmt(1, true), &h); } }
  g.DrawString(s, -1, font(BOLD, size), r, fmt(1, true), &b);
}

// ---------- a window we draw ourselves, with soft edges
struct Layer {
  HWND h = 0; int w = 0, ht = 0; HDC dc = 0; HBITMAP bmp = 0; HGDIOBJ old = 0; void* bits = 0;
  void size(int W, int H) {
    if (W == w && H == ht && bmp) return; freeBits(); w = W; ht = H; dc = CreateCompatibleDC(0);
    BITMAPINFO bi = {}; bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER); bi.bmiHeader.biWidth = W; bi.bmiHeader.biHeight = -H; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    bmp = CreateDIBSection(0, &bi, DIB_RGB_COLORS, &bits, 0, 0); old = SelectObject(dc, bmp);
  }
  void freeBits() { if (dc) { SelectObject(dc, old); DeleteObject(bmp); DeleteDC(dc); } dc = 0; bmp = 0; bits = 0; }
  template <class D> void paint(D draw) { memset(bits, 0, (size_t)w * ht * 4); { Bitmap b(w, ht, w * 4, PixelFormat32bppPARGB, (BYTE*)bits); Graphics g(&b); setup(g); draw(g); } GdiFlush(); }
  void show(int x, int y, float a = 1) { POINT p = { x, y }, z = {}; SIZE s = { w, ht }; BLENDFUNCTION f = { AC_SRC_OVER, 0, (BYTE)(a * 255 + .5f), AC_SRC_ALPHA }; UpdateLayeredWindow(h, 0, &p, &s, dc, &z, 0, &f, ULW_ALPHA); }
};
static float dpiOf(HMONITOR m) {
  typedef HRESULT(WINAPI * Fn)(HMONITOR, int, UINT*, UINT*); static Fn fn = (Fn)(void*)GetProcAddress(LoadLibraryW(L"shcore.dll"), "GetDpiForMonitor");
  UINT x = 96, y = 96; if (fn) fn(m, 0, &x, &y); return x / 96.f;
}
static void shadow(Graphics& g, float x, float y, float w, float h, float r) { for (int i = 14; i > 0; i--) box(g, 0x1a1a2a, x - i, y - i + 5, w + i * 2.f, h + i * 2.f, r + i, 3 + (14 - i) / 3); }

// ---------- pointer toys
static bool toyOn = false;
static void restorePointer() { if (toyOn) { SystemParametersInfoW(SPI_SETCURSORS, 0, 0, 0); toyOn = false; } }
static void applyPointer() {
  if (!toy || !showCat) { restorePointer(); return; }
  HCURSOR c = (HCURSOR)LoadImageW(inst, MAKEINTRESOURCEW(100 + toy), IMAGE_CURSOR, GetSystemMetrics(SM_CXCURSOR), GetSystemMetrics(SM_CYCURSOR), 0);
  if (c && SetSystemCursor(c, 32512)) toyOn = true; // the normal arrow only, never saved to Windows
}
static LONG WINAPI onCrash(EXCEPTION_POINTERS*) { restorePointer(); return EXCEPTION_CONTINUE_SEARCH; }

// ---------- sounds, made on the fly
static void playSound(Snd k) {
  if (!sounds || !showCat) return;
  static std::vector<BYTE> cache[5]; auto& v = cache[k]; const int R = 22050;
  if (v.empty()) {
    float len = k == S_MEOW ? .66f : k == S_CHIRP ? .3f : k == S_SWAT ? .12f : k == S_YAWN ? .9f : 2.3f; int n = (int)(len * R);
    v.resize(44 + n * 2); BYTE* h = v.data(); DWORD d; WORD w;
    memcpy(h, "RIFF", 4); d = 36 + n * 2; memcpy(h + 4, &d, 4); memcpy(h + 8, "WAVEfmt ", 8); d = 16; memcpy(h + 16, &d, 4); w = 1; memcpy(h + 20, &w, 2); memcpy(h + 22, &w, 2); d = R; memcpy(h + 24, &d, 4); d = R * 2; memcpy(h + 28, &d, 4); w = 2; memcpy(h + 32, &w, 2); w = 16; memcpy(h + 34, &w, 2); memcpy(h + 36, "data", 4); d = n * 2; memcpy(h + 40, &d, 4);
    float ph = 0, lo = 0, bp = 0; short* o = (short*)(h + 44);
    auto mix = [](float a, float b, float t) { return a + (b - a) * clampf(t, 0, 1); };
    for (int i = 0; i < n; i++) {
      float t = i / (float)R, u = t / len, f = 400, c = 900, q = .5f, amp = std::sin(3.1416f * std::min(1.f, u * 1.02f));
      if (k == S_MEOW) { f = t < .18f ? mix(480, 760, t / .18f) : mix(760, 430, (t - .18f) / .44f); c = t < .22f ? mix(700, 1900, t / .22f) : mix(1900, 800, (t - .22f) / .4f); q = .4f; }
      if (k == S_CHIRP) { f = mix(520, 980, u); c = 1500; } if (k == S_YAWN) { f = t < .25f ? mix(420, 600, t * 4) : mix(600, 240, (t - .25f) / .6f); amp *= .5f; }
      if (k == S_PURR) { f = 27; c = 240; amp *= .6f + .4f * std::sin(t * 9); q = 1; }
      ph += f / R; ph -= std::floor(ph); float in = k == S_SWAT ? rnd() * 2 - 1 : ph * 2 - 1; if (k == S_SWAT) { c = mix(1800, 500, u); amp = (1 - u) * .5f; }
      float w0 = 2 * std::sin(3.1416f * c / R); lo += w0 * bp; float hi = in - lo - q * bp; bp += w0 * hi;
      o[i] = (short)(clampf((k == S_PURR ? lo : bp) * amp * .28f, -1, 1) * 32000);
    }
  }
  PlaySoundW((LPCWSTR)v.data(), 0, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}

// ---------- settings
static const wchar_t RUN[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static bool loginOn() { return RegGetValueW(HKEY_CURRENT_USER, RUN, L"Pusa Cursor", RRF_RT_REG_SZ, 0, 0, 0) == ERROR_SUCCESS; }
static void setLogin(bool on) {
  HKEY k; if (RegCreateKeyExW(HKEY_CURRENT_USER, RUN, 0, 0, 0, KEY_SET_VALUE, 0, &k, 0)) return;
  if (on) { wchar_t p[MAX_PATH], q[MAX_PATH + 20]; GetModuleFileNameW(0, p, MAX_PATH); wsprintfW(q, L"\"%s\" --hidden", p); RegSetValueExW(k, L"Pusa Cursor", 0, REG_SZ, (BYTE*)q, (lstrlenW(q) + 1) * 2); } else RegDeleteValueW(k, L"Pusa Cursor");
  RegCloseKey(k);
}
static void put(const wchar_t* k, int v) { wchar_t b[20]; wsprintfW(b, L"%d", v); WritePrivateProfileStringW(L"pusa", k, b, iniPath); }
static int get(const wchar_t* k, int d) { return (int)GetPrivateProfileIntW(L"pusa", k, d, iniPath); }
static void saveAll() { put(L"coat", cat.coat); put(L"toy", toy); put(L"mode", cat.mode); put(L"follow", lastFollow); put(L"size", (int)(cat.size * 100 + .5f)); put(L"sounds", sounds); put(L"show", showCat); put(L"restX", (int)restX); put(L"restY", (int)restY); put(L"seenClose", seenClose); put(L"seenRest", seenRest); }
static bool loadAll() {
  SHGetFolderPathW(0, CSIDL_APPDATA, 0, 0, dirPath); lstrcatW(dirPath, L"\\Pusa Cursor"); CreateDirectoryW(dirPath, 0); lstrcpyW(iniPath, dirPath); lstrcatW(iniPath, L"\\pusa.ini");
  bool first = GetFileAttributesW(iniPath) == INVALID_FILE_ATTRIBUTES;
  if (first) { // bring over what was picked in version 1
    wchar_t p[MAX_PATH]; lstrcpyW(p, dirPath); lstrcatW(p, L"\\settings.json"); HANDLE f = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    if (f != INVALID_HANDLE_VALUE) {
      char b[1024] = {}; DWORD n = 0; ReadFile(f, b, 1000, &n, 0); CloseHandle(f); std::string j(b, n);
      auto has = [&](const std::string& k, const wchar_t* v) { std::string s = "\"" + k + "\":\""; for (; *v; v++) s += (char)*v; return j.find(s + "\"") != std::string::npos; };
      for (int i = 0; i < 6; i++) { if (has("coat", COATS[i].id)) cat.coat = i; if (has("toy", TOYS[i].id)) toy = i; }
      if (has("mode", L"bottom")) cat.mode = lastFollow = BOTTOM; if (has("mode", L"close")) cat.mode = lastFollow = CLOSE_BY;
      sounds = j.find("\"sound\":true") != std::string::npos; size_t z = j.find("\"size\":"); if (z != std::string::npos) cat.size = clampf(strtof(j.c_str() + z + 7, 0), .6f, 2);
    }
    if (RegGetValueW(HKEY_CURRENT_USER, RUN, L"electron.app.Pusa Cursor", RRF_RT_REG_SZ, 0, 0, 0) == ERROR_SUCCESS) { RegDeleteKeyValueW(HKEY_CURRENT_USER, RUN, L"electron.app.Pusa Cursor"); setLogin(true); }
    saveAll(); return true;
  }
  cat.coat = get(L"coat", 0) % 6; toy = get(L"toy", 0) % 6; cat.mode = (Mode)(get(L"mode", 0) % 4); lastFollow = (Mode)(get(L"follow", 0) % 4); if (lastFollow == REST) lastFollow = POLITE; cat.size = clampf(get(L"size", 100) / 100.f, .6f, 2);
  sounds = get(L"sounds", 0); showCat = get(L"show", 1); restX = (float)get(L"restX", -1); restY = (float)get(L"restY", -1); seenClose = get(L"seenClose", 0); seenRest = get(L"seenRest", 0); return false;
}

// ---------- the cat on the desktop
static Layer cw; static HWND walkH, restH; static HMONITOR mon; static RECT monR; static int timerMs = -1; static LARGE_INTEGER freq, lastQ; static float slow = 9; static float sinceDraw = 9;
static bool aw_active(); static bool resting() { return cat.mode == REST; }
static void setTimer(int ms) { if (ms == timerMs) return; timerMs = ms; if (ms) SetTimer(cw.h, T_CAT, ms, 0); else KillTimer(cw.h, T_CAT); }
static void useMonitor(HMONITOR m) { MONITORINFO mi = { sizeof mi }; GetMonitorInfoW(m, &mi); mon = m; monR = mi.rcMonitor; cat.dpi = dpiOf(m); cat.bar = (float)(mi.rcMonitor.bottom - mi.rcWork.bottom); }
static void drawCat() {
  float s = cat.scale; int w = (int)std::ceil(200 * s), h = (int)std::ceil(134 * s); cw.size(w, h);
  cw.paint([&](Graphics& g) { g.TranslateTransform(100 * s, 120 * s); cat.draw(g); });
  cw.show((int)std::round(cat.x - 100 * s), (int)std::round(cat.y - 120 * s), cat.alpha); sinceDraw = 0;
}
static Kind pointerKind() {
  static HCURSOR beam = LoadCursorW(0, IDC_IBEAM), hand = LoadCursorW(0, IDC_HAND), ns = LoadCursorW(0, IDC_SIZENS), wait = LoadCursorW(0, IDC_WAIT); CURSORINFO c = { sizeof c };
  if (!GetCursorInfo(&c)) return K_NONE; if (!(c.flags & CURSOR_SHOWING) || c.hCursor == beam) return K_TEXT; if (c.hCursor == hand) return K_LINK; if (c.hCursor == ns || c.hCursor == wait) return K_NONE;
  // Some apps draw their own text pointer. A tall, thin shape with no color is one.
  static HCURSOR seen; static Kind seenKind; if (c.hCursor == seen) return seenKind; seen = c.hCursor; seenKind = K_NONE;
  ICONINFO ii; if (GetIconInfo(c.hCursor, &ii)) {
    BITMAP b = {}; GetObjectW(ii.hbmColor ? ii.hbmColor : ii.hbmMask, sizeof b, &b); int W = b.bmWidth, H = ii.hbmColor ? b.bmHeight : b.bmHeight / 2;
    if (W > 0 && W <= 256 && H > 0 && H <= 256) {
      // Read the picture as 32-bit rows. Without color, the top half is the mask and the bottom half the lines.
      int full = b.bmHeight; std::vector<u32> d(W * full), k(W * full); BITMAPINFO bi = {}; bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER); bi.bmiHeader.biWidth = W; bi.bmiHeader.biHeight = -full; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
      HDC dc = GetDC(0); GetDIBits(dc, ii.hbmColor ? ii.hbmColor : ii.hbmMask, 0, full, d.data(), &bi, DIB_RGB_COLORS); if (ii.hbmColor) GetDIBits(dc, ii.hbmMask, 0, full, k.data(), &bi, DIB_RGB_COLORS); ReleaseDC(0, dc);
      bool hasA = false; if (ii.hbmColor) for (u32 v : d) if (v >> 24) hasA = true;
      int l = 999, r = -1, t = 999, m = -1;
      for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { u32 v = d[y * W + x]; bool on = ii.hbmColor ? (hasA ? v >> 24 > 60 : !(k[y * W + x] & 0xffffff)) : !(v & 0xffffff) || (d[(y + H) * W + x] & 0xffffff); if (on) { l = min(l, x); r = max(r, x); t = min(t, y); m = max(m, y); } }
      if (r >= l && (m - t + 1) >= 1.7f * (r - l + 1) && (m - t) > 8 && std::abs((int)ii.xHotspot - (l + r) / 2) < 3) seenKind = K_TEXT;
    }
    DeleteObject(ii.hbmMask); if (ii.hbmColor) DeleteObject(ii.hbmColor);
  }
  return seenKind;
}
static void clampRest() {
  POINT p = { (LONG)restX, (LONG)restY }; HMONITOR m = restX < 0 && restY < 0 ? MonitorFromPoint({ 0, 0 }, MONITOR_DEFAULTTOPRIMARY) : MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST);
  bool fresh = restX == -1 && restY == -1; useMonitor(m); MONITORINFO mi = { sizeof mi }; GetMonitorInfoW(m, &mi); float s = cat.scale = cat.size * cat.dpi;
  if (fresh) { restX = mi.rcWork.right - 90 * s; restY = mi.rcWork.bottom - 2; }
  restX = clampf(restX, monR.left + 45 * s, monR.right - 45 * s); restY = clampf(restY, monR.top + 66 * s, monR.bottom - 4); cat.x = restX; cat.y = restY;
}
static void setMode(Mode m, bool here) {
  if (m != REST) lastFollow = m; bool was = resting(); cat.mode = m; cat.hasAct = false; cat.moving = false; cat.alpha = 1; cat.release(); placing = false;
  HWND use = m == REST ? restH : walkH; // a resting cat can be clicked, a walking one never blocks a click
  if (use != cw.h) { if (cw.h) { KillTimer(cw.h, T_CAT); ShowWindow(cw.h, SW_HIDE); } cw.h = use; timerMs = -1; }
  if (m == REST) {
    if (here) { restX = cat.x; restY = cat.y; } clampRest(); cat.dir = cat.x > (monR.left + monR.right) / 2 ? -1 : 1; cat.state = NAP;
    if (!was) { cat.play(S_PURR); if (showCat) { if (!seenRest) { showTip(L"Right-click me to wake me up, open the app, get help or turn me off.", (int)cat.x, (int)(cat.y - 74 * cat.scale), 9000); seenRest = true; } } }
  } else { cat.still = 0; slow = 9; }
  saveAll(); setShow(showCat); if (aw_active()) stackApp(true);
}
static void setShow(bool on) {
  bool ch = on != showCat; showCat = on; applyPointer(); if (ch) saveAll();
  if (on && !fullscreen) { SetWindowPos(cw.h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); drawCat(); ShowWindow(cw.h, SW_SHOWNOACTIVATE); wakeTimer(); }
  else { ShowWindow(cw.h, SW_HIDE); setTimer(0); }
  refreshApp();
}
static void wakeTimer() { QueryPerformanceCounter(&lastQ); if (showCat && !fullscreen) setTimer(resting() && !placing ? 1000 : 16); }
// Runs every 3 seconds: hides the cat during full-screen video, games and presentations.
static void slowCheck() {
  QUERY_USER_NOTIFICATION_STATE q = QUNS_ACCEPTS_NOTIFICATIONS; SHQueryUserNotificationState(&q);
  bool f = q == QUNS_BUSY || q == QUNS_RUNNING_D3D_FULL_SCREEN || q == QUNS_PRESENTATION_MODE;
  if (f != fullscreen) { fullscreen = f; setShow(showCat); }
  SYSTEM_POWER_STATUS ps; onBattery = GetSystemPowerStatus(&ps) && ps.ACLineStatus == 0;
}
static void tick() {
  LARGE_INTEGER q; QueryPerformanceCounter(&q); float dt = (q.QuadPart - lastQ.QuadPart) / (float)freq.QuadPart; lastQ = q; sinceDraw += dt;
  if (resting() && !placing) { cat.t += 1; cat.state = NAP; if (cat.meow > 0) cat.meow = 0; drawCat(); return; } // one small update a second, and no pointer checks at all
  POINT p; GetCursorPos(&p);
  if (placing) { cat.t += dt; cat.px = (float)p.x + 30 * cat.scale; cat.py = p.y - 60 * cat.scale; useMonitor(MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST)); cat.scale = cat.size * cat.dpi; cat.x = (float)p.x; cat.y = p.y + 25 * cat.scale; cat.dir = 1; cat.state = DRAG; drawCat(); setTimer(16); return; }
  HMONITOR m = MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST); slow += dt; if (m != mon || slow > 2) { slow = 0; useMonitor(m); if (cat.mode == BOTTOM) SetWindowPos(cw.h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); }
  cat.kind = pointerKind(); cat.toy = toy != 0;
  bool d = GetAsyncKeyState(VK_LBUTTON) || GetAsyncKeyState(VK_RBUTTON); if (d != cat.down) { cat.px = (float)p.x; cat.py = (float)p.y; d ? cat.press() : cat.release(); }
  float a0 = cat.alpha; Pose s0 = cat.state; cat.update(dt, (float)p.x, (float)p.y, (float)monR.left, (float)monR.top, (float)monR.right, (float)monR.bottom);
  // Draw only as often as the cat really needs.
  bool quick = cat.moving || cat.dragging || cat.swat > 0 || cat.meow > 0 || cat.alpha != a0; int need, draw; int fast = onBattery ? 33 : 16;
  if (quick) need = draw = fast; else if (cat.hasAct || cat.state == STALK) need = draw = 33; else if (cat.state == NAP) { need = 100; draw = 300; } else if (cat.still < 1.8f) { need = 33; draw = 80; } else { need = 45; draw = 125; }
  if (cat.alpha <= 0) { if (a0 > 0) cw.show(-4000, -4000, 0); need = 50; } else if (sinceDraw * 1000 >= draw - 6 || cat.state != s0) drawCat();
  setTimer(need);
}

// ---------- pop-up menu and tips
enum Act { A_NONE, A_TAB, A_MODE, A_COAT, A_TOY, A_TRICK, A_SIZE, A_SOUND, A_LOGIN, A_SHOW, A_OFF, A_CLOSE, A_MIN, A_TOPIC, A_WAKE, A_MOVE, A_OPEN, A_HELP, A_RESTNOW };
static void act(int a, int arg);
struct Item { const wchar_t* s; int a, arg; };
static Layer mw, tw; static std::vector<Item> items; static int mHover = -1; static float mD = 1; static int mX, mY; static wchar_t tip[200]; static const float MW = 268, MR = 44;
struct Theme { u32 bg, card, sel, prim, onPrim, ink, soft, white; };
static u32 mix(u32 a, u32 b, float t) { u32 r = 0; for (int s = 0; s < 24; s += 8) r |= (u32)(((a >> s & 255) * (1 - t) + (b >> s & 255) * t) + .5f) << s; return r; }
static Theme theme() {
  DWORD v = 1, n = 4; RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme", RRF_RT_REG_DWORD, 0, &v, &n); u32 s = COATS[cat.coat].seed;
  if (v) return { mix(0xffffff, s, .10f), mix(0xffffff, s, .24f), mix(0xffffff, s, .36f), mix(0x33200f, s, .36f), 0xffffff, 0x2b211b, 0x5b4c42, 0xffffff };
  return { mix(0x17130f, s, .08f), mix(0x1d1814, s, .18f), mix(0x1d1814, s, .36f), mix(0xffffff, s, .55f), 0x2a1a10, 0xf5ece4, 0xcfc0b4, mix(0x17130f, s, .02f) };
}
static const u32 RED = 0xa3261f;
static void power(Graphics& g, float x, float y, float s, u32 c) { GraphicsState q = g.Save(); g.TranslateTransform(x, y); g.ScaleTransform(s / 24, s / 24); RoundPen p(col(c), 2.8f); g.DrawLine(&p, 12, 3, 12, 11); g.DrawArc(&p, 4.f, 4.2f, 16.f, 16.f, -45.f, 270.f); g.Restore(q); }
static void drawMenu() {
  Theme t = theme(); int n = (int)items.size();
  mw.paint([&](Graphics& g) {
    g.ScaleTransform(mD, mD); g.TranslateTransform(18, 14); float H = n * (MR + 2) + 18; shadow(g, 0, 0, MW, H, 22); box(g, t.bg, 0, 0, MW, H, 22);
    for (int i = 0; i < n; i++) {
      float y = 10 + i * (MR + 2); bool off = items[i].a == A_OFF, hv = i == mHover;
      if (off) box(g, hv ? 0x7f1a15 : RED, 10, y, MW - 20, MR, 16); else if (hv) box(g, t.sel, 10, y, MW - 20, MR, 16);
      if (off) power(g, 24, y + 12, 20, 0xffffff);
      text(g, items[i].s, BOLD, 16, off ? 0xffffff : t.ink, off ? 54 : 26, y, MW - 40, MR, 0, true);
    } });
  mw.show(mX, mY);
}
static void hideMenu() { if (mw.h) { HWND h = mw.h; mw.h = 0; ShowWindow(h, SW_HIDE); mw.freeBits(); PostMessageW(h, WM_APP + 2, 0, 0); } }
static void openMenu(int x, int y, std::vector<Item> v, bool keys = false) {
  ShowWindow(tw.h, SW_HIDE); hideMenu(); mw.h = makeMenu(); items = v; mHover = keys ? 0 : -1; HMONITOR m = MonitorFromPoint({ x, y }, MONITOR_DEFAULTTONEAREST); mD = dpiOf(m); MONITORINFO mi = { sizeof mi }; GetMonitorInfoW(m, &mi);
  int W = (int)((MW + 36) * mD), H = (int)((items.size() * (MR + 2) + 18 + 36) * mD); mw.size(W, H);
  mX = min(x, (int)mi.rcMonitor.right - W); if (mX < mi.rcMonitor.left) mX = mi.rcMonitor.left; mY = y - H > mi.rcMonitor.top ? y - H + (int)(14 * mD) : y;
  drawMenu(); SetWindowPos(mw.h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW); SetForegroundWindow(mw.h); SetFocus(mw.h);
}
static void catMenu(int x, int y, bool keys = false) { openMenu(x, y, { { L"Wake up and follow me", A_WAKE, 0 }, { L"Open Pusa Cursor", A_OPEN, 0 }, { L"Move to another spot", A_MOVE, 0 }, { L"Help", A_HELP, 0 }, { L"Turn off", A_OFF, 0 } }, keys); }
static void trayMenu(int x, int y) { openMenu(x, y, { { L"Open Pusa Cursor", A_OPEN, 0 }, resting() ? Item{ L"Wake up and follow me", A_WAKE, 0 } : Item{ L"Rest in one spot", A_MODE, REST }, { showCat ? L"Hide the cat" : L"Show the cat", A_SHOW, 0 }, { L"Help", A_HELP, 0 }, { L"Turn off", A_OFF, 0 } }); }
static void showTip(const wchar_t* s, int x, int y, int ms) { // (x, y) is where the bubble points
  lstrcpynW(tip, s, 200); HMONITOR m = MonitorFromPoint({ x, y }, MONITOR_DEFAULTTONEAREST); float d = dpiOf(m); MONITORINFO mi = { sizeof mi }; GetMonitorInfoW(m, &mi);
  const float W = 290, H = 74; tw.size((int)((W + 36) * d), (int)((H + 50) * d)); int X = min(max(x - tw.w / 2, (int)mi.rcMonitor.left), (int)mi.rcMonitor.right - tw.w), Y = y - tw.ht + (int)(16 * d); Theme t = theme();
  tw.paint([&](Graphics& g) { g.ScaleTransform(d, d); g.TranslateTransform(18, 16); shadow(g, 0, 0, W, H, 20); box(g, t.bg, 0, 0, W, H, 20); float px = clampf((x - X) / d - 18, 24, W - 24); PointF q[3] = { { px - 10, H - 1 }, { px + 10, H - 1 }, { px, H + 11 } }; SolidBrush b(col(t.bg)); g.FillPolygon(&b, q, 3); text(g, tip, BOLD, 15.5f, t.ink, 18, 0, W - 36, H, 0, true); });
  tw.show(X, Y); SetWindowPos(tw.h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW); SetTimer(tw.h, T_TIP, ms, 0);
}

// ---------- the main window
static Layer aw; static int tab = 0, topic = 0; static float aD = 1; static int aX, aY; static float fade = 1; static Cat stage; static bool ringOn = false, sizing = false;
static const float AW = 920, AH = 640, PAD = 18, CX = 246, CWD = 642; static bool hotToggle = false, hotRest = false;
struct Hit { RectF r; int a, arg; }; static std::vector<Hit> hits; static int hov = -1, foc = -1;
static bool same(int i, int a, int arg) { return i >= 0 && i < (int)hits.size() && hits[i].a == a && hits[i].arg == arg; }
static int hotA = 0, hotArg = 0, focA = 0, focArg = 0; // what is hovered and focused, kept across redraws
struct UI {
  Graphics& g; Theme t;
  int hit(float x, float y, float w, float h, int a, int arg) { hits.push_back({ RectF(x, y, w, h), a, arg }); if (ringOn && focA == a && focArg == arg) boxLine(g, t.ink, 2.6f, x - 4, y - 4, w + 8, h + 8, 24); return hotA == a && hotArg == arg ? 1 : 0; }
  void card(float x, float y, float w, float h, int a, int arg, bool on, float r = 22) { bool hv = hit(x, y, w, h, a, arg); box(g, on ? t.sel : hv ? mix(t.white, t.sel, .5f) : t.white, x, y, w, h, r); if (on) boxLine(g, t.prim, 3, x + 1.5f, y + 1.5f, w - 3, h - 3, r - 1.5f); }
  void button(float x, float y, float w, float h, const wchar_t* s, int a, int arg, u32 bg, u32 fg, float r = 24, float size = 16.5f) { bool hv = hit(x, y, w, h, a, arg); box(g, hv ? mix(bg, 0, .16f) : bg, x, y, w, h, r); text(g, s, BOLD, size, fg, x, y, w, h, 1, true); }
  void toggle(float x, float y, bool on, int a) { hit(x, y, 56, 32, a, 0); box(g, on ? t.prim : t.white, x, y, 56, 32, 16); if (!on) boxLine(g, t.soft, 2, x + 1, y + 1, 54, 30, 15); ell(g, on ? t.onPrim : t.soft, x + (on ? 40 : 16), y + 16, on ? 12.f : 8.f, on ? 12.f : 8.f); }
  void row(float y, const wchar_t* s, bool on, int a) { box(g, t.card, CX, y, CWD, 60, 22); text(g, s, BOLD, 17, t.ink, CX + 22, y, 400, 60, 0, true); toggle(CX + CWD - 78, y + 14, on, a); }
};
static void miniCat(Graphics& g, float x, float y, float s, Pose p, int dir = 1, float t = 1.3f) { Cat c; c.coat = cat.coat; c.scale = s; c.dir = dir; c.state = p; c.t = t; c.px = x + 90 * dir; c.py = y - 40; c.x = x; c.y = y; GraphicsState q = g.Save(); g.TranslateTransform(x, y); c.draw(g); g.Restore(q); }
static void toyAt(Graphics& g, int k, float x, float y, float s) { GraphicsState q = g.Save(); g.TranslateTransform(x, y); g.ScaleTransform(s / 32, s / 32); drawToy(g, k); g.Restore(q); }
static void screenPic(Graphics& g, float x, float y, float w, float h, int lines = 3) { box(g, 0xeef1f6, x, y, w, h, 14); float L[] = { .5f, .38f, .46f, .3f }; for (int i = 0; i < lines; i++) lineTo(g, 0xb4bccb, 5, x + 14, y + 16 + i * 11, x + 14 + w * L[i], y + 16 + i * 11); }
static void clipBox(Graphics& g, float x, float y, float w, float h, float r) { GraphicsPath P; roundRect(P, x, y, w, h, r); g.SetClip(&P, CombineModeIntersect); }
static void modePic(Graphics& g, int m, float x, float y) {
  screenPic(g, x, y, 100, 68); GraphicsState q = g.Save(); clipBox(g, x, y, 100, 68, 14);
  if (m == POLITE) { lineTo(g, 0x1d1b20, 2.4f, x + 60, y + 9, x + 60, y + 31); lineTo(g, 0x1d1b20, 2.4f, x + 56, y + 8, x + 64, y + 8); lineTo(g, 0x1d1b20, 2.4f, x + 56, y + 32, x + 64, y + 32); miniCat(g, x + 74, y + 63, .5f, STAND); box(g, 0xeef1f6, x + 46, y + 34, 60, 40, 0, 170); }
  if (m == REST) miniCat(g, x + 62, y + 64, .72f, NAP);
  if (m == BOTTOM) { toyAt(g, 0, x + 60, y + 14, 26); box(g, 0x39415a, x, y + 52, 100, 18, 0); for (int i = 0; i < 3; i++) box(g, 0x8fa0d8, x + 9 + i * 12, y + 57, 7, 7, 2); miniCat(g, x + 74, y + 66, .34f, WALK); }
  if (m == CLOSE_BY) { toyAt(g, 0, x + 66, y + 14, 28); miniCat(g, x + 44, y + 63, .56f, STAND); }
  g.Restore(q);
}
static void drawStage(Graphics& g) {
  const float x = CX, y = 68, w = CWD, h = 188; GraphicsState q = g.Save(); GraphicsPath P; roundRect(P, x, y, w, h, 28); SolidBrush floor(col(0xd79a63)), wall(col(0xa9d6d0)); g.FillPath(&floor, &P); g.SetClip(RectF(x, y, w, 124), CombineModeIntersect); g.FillPath(&wall, &P); g.Restore(q); q = g.Save();
  box(g, 0xf6fbf8, x, y + 122, w, 10, 0); ell(g, 0xe4584f, x + w / 2, y + 162, 150, 22);
  box(g, 0xffffff, x + 60, y + 24, 104, 76, 8); box(g, 0xfde9b8, x + 67, y + 31, 90, 62, 3); ell(g, 0xf7b733, x + 132, y + 52, 11, 11); lineTo(g, 0xffffff, 5, x + 112, y + 31, x + 112, y + 93);
  box(g, 0xf4efe6, x + w - 118, y + 112, 44, 36, 6); for (int i = -1; i < 2; i++) ell(g, 0x2f7d5b, x + w - 96 + i * 17, y + 78 + std::abs(i) * 8, 9, 36, i * .35f);
  g.Restore(q); q = g.Save(); g.TranslateTransform(x + w / 2 - 8, y + 168); stage.coat = cat.coat; stage.scale = 1.5f * clampf(.75f + cat.size * .25f, .9f, 1.22f); stage.x = 0; stage.y = 0; stage.px = 300; stage.py = -60; stage.draw(g); g.Restore(q);
}
static void keycap(Graphics& g, const wchar_t* s, float x, float y, float w) { box(g, 0xb9c2d2, x, y + 4, w, 34, 9); box(g, 0xffffff, x, y, w, 34, 9); text(g, s, BOLD, 14, 0x2b211b, x, y, w, 34, 1, true); }
static void helpPic(Graphics& g, int top, int i, float x, float y, float w, float h, Theme& t) {
  GraphicsState q = g.Save(); GraphicsPath P; roundRect(P, x, y, w, h, 18); SolidBrush b(col(0x8cc0cf)); g.FillPath(&b, &P); g.SetClip(&P, CombineModeIntersect); float cx = x + w / 2;
  auto offBtn = [&](float X, float Y, float W) { box(g, RED, X, Y, W, 34, 14); power(g, X + 12, Y + 8, 18, 0xffffff); text(g, L"Turn off", BOLD, 14, 0xffffff, X + 36, Y, W, 34, 0, true); };
  int k = top * 10 + i;
  if (k == 0) { box(g, 0xfff3ea, x + 18, y + 26, w - 36, h, 14); box(g, 0xffdcc2, x + 32, y + 46, w - 64, 62, 14); boxLine(g, 0x85522a, 2.6f, x + 32, y + 46, w - 64, 62, 14); miniCat(g, x + 66, y + 98, .62f, NAP); text(g, L"Stay in\none spot", BOLD, 13.5f, 0x2b211b, x + 102, y + 46, 80, 62, 0, true); toyAt(g, 0, x + w - 50, y + 88, 34); }
  if (k == 1) { miniCat(g, cx - 40, y + 118, .8f, NAP); lineTo(g, 0x16393a, 4, cx + 2, y + 100, cx + 28, y + 100); lineTo(g, 0x16393a, 4, cx + 28, y + 100, cx + 19, y + 92); lineTo(g, 0x16393a, 4, cx + 28, y + 100, cx + 19, y + 108); boxLine(g, 0xffffff, 2.4f, cx + 38, y + 78, 44, 40, 12); toyAt(g, 0, cx - 38, y + 92, 34); }
  if (k == 2) { miniCat(g, x + 44, y + 124, .72f, NAP); box(g, 0xfff3ea, x + 86, y + 14, w - 98, 112, 14); const wchar_t* m[] = { L"Wake up", L"Open", L"Help" }; for (int j = 0; j < 3; j++) text(g, m[j], BOLD, 13, 0x2b211b, x + 100, y + 18 + j * 24, 90, 24, 0, true); box(g, RED, x + 92, y + 92, w - 110, 28, 10); text(g, L"Turn off", BOLD, 13, 0xffffff, x + 100, y + 92, 90, 28, 0, true); }
  if (k == 10) { box(g, 0xffffff, x + 20, y + 18, w - 40, h, 12); for (int j = 0; j < 5; j++) lineTo(g, 0xb4bccb, 5, x + 36, y + 38 + j * 16, x + w - (j % 2 ? 70 : 44), y + 38 + j * 16); lineTo(g, 0x1d1b20, 3, cx - 10, y + 52, cx - 10, y + 82); lineTo(g, 0x1d1b20, 3, cx - 15, y + 51, cx - 5, y + 51); lineTo(g, 0x1d1b20, 3, cx - 15, y + 83, cx - 5, y + 83); miniCat(g, cx + 34, y + 130, .62f, STAND); box(g, 0xffffff, cx - 2, y + 74, w / 2 - 18, 70, 0, 165); }
  if (k == 11) { box(g, 0xffffff, x + 20, y + 18, w - 40, 74, 12); for (int j = 0; j < 3; j++) lineTo(g, 0xb4bccb, 5, x + 36, y + 38 + j * 16, x + w - (j % 2 ? 70 : 44), y + 38 + j * 16); box(g, 0x26304a, x, y + 104, w, 40, 0); for (int j = 0; j < 3; j++) box(g, 0x8fa0d8, x + 16 + j * 20, y + 113, 13, 13, 3); miniCat(g, x + w - 50, y + 134, .5f, WALK); }
  if (k == 12) { keycap(g, L"Ctrl", cx - 84, y + 30, 50); keycap(g, L"Alt", cx - 26, y + 30, 50); keycap(g, L"P", cx + 32, y + 30, 50); miniCat(g, cx - 6, y + 128, .6f, SIT); }
  if (k == 20) { miniCat(g, cx - 34, y + 122, 1, PLAY); toyAt(g, 1, cx + 28, y + 28, 46); }
  if (k == 21) miniCat(g, cx - 4, y + 118, 1.15f, ROLL);
  if (k == 22) { miniCat(g, cx - 28, y + 126, 1.05f, DRAG); toyAt(g, 0, cx + 10, y + 52, 40); }
  if (k == 30) { box(g, 0xfff3ea, x + 18, y + 20, w - 36, h, 14); box(g, 0xffe4d1, x + 18, y + 20, 74, h, 14); for (int j = 0; j < 3; j++) box(g, 0xd9b797, x + 28, y + 36 + j * 18, 46, 9, 4); offBtn(x + 30, y + 92, 108); toyAt(g, 0, x + 122, y + 104, 32); }
  if (k == 31) { box(g, 0x26304a, x, y + 98, w, 50, 0); box(g, 0x4a5a86, cx - 6, y + 104, 32, 32, 8); { GraphicsState s = g.Save(); g.TranslateTransform(cx + 9, y + 124); g.ScaleTransform(.62f, .62f); Cat c; c.t = 1; c.x = c.y = 0; c.px = 100; c.py = 0; c.head(g, COATS[cat.coat], 0, 0, HeadOpt()); g.Restore(s); } text(g, L"12:47", BOLD, 13, 0xffffff, cx + 36, y + 104, 50, 32, 0, true); offBtn(cx - 54, y + 44, 116); }
  if (k == 32) { toyAt(g, 1, cx - 76, y + 48, 54); lineTo(g, 0x16393a, 4, cx - 14, y + 74, cx + 16, y + 74); lineTo(g, 0x16393a, 4, cx + 16, y + 74, cx + 7, y + 66); lineTo(g, 0x16393a, 4, cx + 16, y + 74, cx + 7, y + 82); toyAt(g, 0, cx + 34, y + 48, 52); }
  g.Restore(q); boxLine(g, t.white, 2, x - 1, y - 1, w + 2, h + 2, 19);
}
static const wchar_t* TOPICS[4] = { L"Rest the cat", L"Cat in the way", L"Play", L"Turn off" };
static const wchar_t* HELP[4][3] = {
  { L"Open the app, choose Cat, then click Stay in one spot.", L"Drag the sleeping cat anywhere you like.", L"Right-click it to wake it up, open the app, get help or turn it off." },
  { L"Choose Polite. The cat fades away when you point at text.", L"Choose Bottom only. It shrinks and walks on your taskbar.", L"Press Ctrl + Alt + P to hide the cat or bring it back." },
  { L"Click and the cat swats. Pick a toy in Pointer for more play.", L"Click 5 times fast and it rolls over.", L"Hold and drag. The cat grabs on and gets pulled along." },
  { L"Click Turn off here in the app. Your settings are saved.", L"Or right-click the cat icon by the clock, then Turn off.", L"Turning off brings your normal pointer back. If it's stuck, restart Windows." } };
static void drawApp() {
  hits.clear();
  aw.paint([&](Graphics& g) {
    g.ScaleTransform(aD, aD); g.TranslateTransform(PAD, PAD); UI u{ g, theme() }; Theme& t = u.t;
    shadow(g, 0, 0, AW, AH, 26); box(g, t.bg, 0, 0, AW, AH, 26); { GraphicsState q = g.Save(); g.SetClip(RectF(0, 0, 214, AH)); box(g, t.card, 0, 0, 260, AH, 26); g.Restore(q); }
    text(g, L"Pusa Cursor", HEAD, 27, t.ink, 28, 16, 180, 38); text(g, L"by P. DANQUE", BOLD, 13.5f, t.soft, 29, 48, 170, 20);
    const wchar_t* tabs[] = { L"Cat", L"Coat", L"Pointer", L"Tricks", L"More" };
    const char* ic[] = { "M4 21v-9l-1 -9 6 4h6l6 -4 -1 9q1 9 -8 9t0 0q-8 0 -8 -9", "M8 4l-6 4 3 5 2 -1v9h10v-9l2 1 3 -5 -6 -4q-4 4 -8 0z", "M5 3v16l5 -4 3 7 3 -1 -3 -7h6z", "M12 3l2.6 6 6.4 .6 -4.8 4.3 1.4 6.3 -5.600 -3.300 -5.600 3.300 1.400 -6.300 -4.800 -4.300 6.400 -.6z", "M4 8h16M4 16h16" };
    auto side = [&](const wchar_t* s, const char* icon, float y, int id) {
      bool on = tab == id, hv = u.hit(14, y, 186, 48, A_TAB, id); if (on) box(g, t.prim, 14, y, 186, 48, 24); else if (hv) box(g, t.sel, 14, y, 186, 48, 24); u32 c = on ? t.onPrim : t.ink;
      GraphicsState q = g.Save(); g.TranslateTransform(30, y + 13); g.ScaleTransform(.92f, .92f);
      if (id == 5) { ring(g, c, 2.2f, 12, 12, 10, 10); shapeP(g, "M9 9.500q.3 -3 3 -3t3 3", -1, -1, 1); text(g, L"?", BOLD, 16, c, 0, 0, 24, 25, 1, true); }
      else if (id == 0) { shapeP(g, "M4 13l-.5 -10 5.500 4h6l5.500 -4 -.5 10q0 8 -8 8q-8 0 -8 -8z", -1, c, 2.2f); ell(g, c, 9, 13, 1.4f, 1.4f); ell(g, c, 15, 13, 1.4f, 1.4f); }
      else { shapeP(g, icon, -1, c, 2.2f); if (id == 4) { ell(g, on ? t.prim : t.card, 15, 8, 3, 3); ring(g, c, 2.2f, 15, 8, 3, 3); ell(g, on ? t.prim : t.card, 8, 16, 3, 3); ring(g, c, 2.2f, 8, 16, 3, 3); } }
      g.Restore(q); text(g, s, BOLD, 17, c, 64, y, 130, 48, 0, true); };
    for (int i = 0; i < 5; i++) side(tabs[i], ic[i], 78 + i * 53.f, i);
    side(L"Help", "", 504, 5); u.button(14, 566, 186, 54, L"     Turn off", A_OFF, 0, RED, 0xffffff, 27, 17); power(g, 56, 582, 22, 0xffffff);
    // window buttons
    if (u.hit(AW - 98, 14, 40, 36, A_MIN, 0)) box(g, t.sel, AW - 98, 14, 40, 36, 14); lineTo(g, t.ink, 2.2f, AW - 85, 33, AW - 71, 33);
    if (u.hit(AW - 54, 14, 40, 36, A_CLOSE, 0)) box(g, t.sel, AW - 54, 14, 40, 36, 14); lineTo(g, t.ink, 2.2f, AW - 40, 26, AW - 28, 38); lineTo(g, t.ink, 2.2f, AW - 28, 26, AW - 40, 38);
    const wchar_t* title[] = { L"Where should the cat be?", L"Pick a coat", L"Pick a pointer", L"Ask for a trick", L"Size, sounds and startup", L"How to use Pusa Cursor" };
    text(g, title[tab], HEAD, 25, t.ink, CX, 20, 500, 36);
    if (tab != 5) drawStage(g);
    float y0 = 274;
    if (tab == 0) {
      const wchar_t* n[] = { L"Polite", L"Stay in one spot", L"Bottom only", L"Close" }; const wchar_t* d[] = { L"Fades away over text", L"Sleeps and saves power", L"Walks on your taskbar", L"Right beside the pointer" };
      for (int i = 0; i < 4; i++) { float x = CX + (i % 2) * 327, y = y0 + (i / 2) * 104; u.card(x, y, 315, 92, A_MODE, i, cat.mode == i); modePic(g, i, x + 12, y + 12); text(g, n[i], BOLD, 18, t.ink, x + 126, y + 21, 185, 26); text(g, d[i], TEXT, 14.5f, t.soft, x + 126, y + 46, 185, 24); }
      u.row(y0 + 212, L"Show the cat", showCat, A_SHOW);
      text(g, resting() ? L"Drag the sleeping cat to move it. Right-click it for more." : hotToggle ? L"Ctrl + Alt + P hides or shows the cat from anywhere." : L"The cat hides by itself during full-screen videos.", TEXT, 15, t.soft, CX + 4, y0 + 288, CWD, 24);
    }
    if (tab == 1 || tab == 2) for (int i = 0; i < 6; i++) {
      float x = CX + (i % 3) * 218, y = y0 + (i / 3) * 138; u.card(x, y, 206, 126, tab == 1 ? A_COAT : A_TOY, i, i == (tab == 1 ? cat.coat : toy));
      if (tab == 1) { GraphicsState q = g.Save(); g.TranslateTransform(x + 101, y + 56); g.ScaleTransform(1.65f, 1.65f); Cat c; c.t = 1; c.x = c.y = 0; c.px = 100; c.py = 0; c.head(g, COATS[i], 0, 0, HeadOpt()); g.Restore(q); } else toyAt(g, i, x + 73, y + 18, 60);
      text(g, tab == 1 ? COATS[i].name : TOYS[i].name, BOLD, 16.5f, t.ink, x, y + 90, 206, 26, 1);
    }
    if (tab == 2) text(g, L"Your text and link pointers stay normal, so typing and clicking stay easy.", TEXT, 15, t.soft, CX + 4, y0 + 288, CWD, 24);
    if (tab == 3) {
      const wchar_t* n[] = { L"Meow", L"Fly", L"Wash up", L"Yawn", L"Stretch", L"Scratch", L"Make biscuits", L"Roll over", L"Bat a toy" }; Pose p[] = { MEOW, FLY, GROOM, YAWN, STRETCH, SCRATCH, KNEAD, ROLL, PLAY };
      for (int i = 0; i < 9; i++) u.button(CX + (i % 3) * 218.f, y0 + (i / 3) * 66.f, 206, 56, n[i], A_TRICK, p[i], t.prim, t.onPrim, 26, 16);
      text(g, L"The cat does most of these by itself. Move your mouse really fast to see it fly.", TEXT, 15, t.soft, CX + 4, y0 + 212, CWD, 24);
    }
    if (tab == 4) {
      box(g, t.card, CX, y0, CWD, 60, 22); text(g, L"Size", BOLD, 17, t.ink, CX + 22, y0, 100, 60, 0, true); float x = CX + 110, w = CWD - 220, v = (cat.size - .6f) / 1.4f;
      u.hit(x - 14, y0 + 8, w + 28, 44, A_SIZE, 0); box(g, t.sel, x, y0 + 26, w, 8, 4); box(g, t.prim, x, y0 + 26, max(8.f, w * v), 8, 4); ell(g, t.prim, x + w * v, y0 + 30, 12, 12);
      wchar_t b[12]; wsprintfW(b, L"%d%%", (int)(cat.size * 100 + .5f)); text(g, b, BOLD, 17, t.ink, CX + CWD - 90, y0, 68, 60, 2, true);
      u.row(y0 + 72, L"Sounds", sounds, A_SOUND); u.row(y0 + 144, L"Start when I sign in", loginOn(), A_LOGIN);
      text(g, L"Closing this window keeps the cat running. Turn off closes the app fully.", TEXT, 15, t.soft, CX + 4, y0 + 220, CWD, 24); box(g, t.card, CX, y0 + 256, CWD, 72, 22); miniCat(g, CX + 60, y0 + 318, .56f, FLY); text(g, L"Pusa Cursor 2.1", BOLD, 16.5f, t.ink, CX + 108, y0 + 268, 400, 24); text(g, L"Developed by P. DANQUE (@krukkrukimamorz)", TEXT, 15.5f, t.soft, CX + 108, y0 + 292, 500, 24);
    }
    if (tab == 5) {
      for (int i = 0; i < 4; i++) { bool on = topic == i; u.button(CX + i * 163.f, 72, 153, 48, TOPICS[i], A_TOPIC, i, on ? t.prim : t.card, on ? t.onPrim : t.ink, 24, 15.5f); }
      for (int i = 0; i < 3; i++) { float x = CX + i * 218; box(g, t.white, x, 140, 206, 336, 24); helpPic(g, topic, i, x + 10, 150, 186, 142, t); ell(g, t.prim, x + 30, 322, 15, 15); wchar_t n[2] = { (wchar_t)(L'1' + i), 0 }; text(g, n, BOLD, 16, t.onPrim, x + 15, 307, 30, 30, 1, true); text(g, HELP[topic][i], BOLD, 15.5f, t.ink, x + 16, 346, 176, 124); }
      if (topic == 0) u.button(CX, 496, 250, 54, resting() ? L"Wake the cat up" : L"Rest the cat now", resting() ? A_WAKE : A_RESTNOW, 0, t.prim, t.onPrim, 27, 17);
      if (topic == 2) { box(g, t.card, CX, 490, CWD, 72, 24); miniCat(g, CX + 62, 552, .58f, FLY); text(g, L"Move your mouse really fast and the cat puts on a cape and flies.", BOLD, 16, t.ink, CX + 112, 490, 510, 72, 0, true); }
      if (topic == 0 && hotRest) text(g, L"Shortcut: Ctrl + Alt + R rests or wakes the cat.", TEXT, 15, t.soft, CX + 268, 496, 380, 54, 0, true);
    } });
  aw.show(aX, aY, fade);
}
static bool aw_active() { return aw.h && GetForegroundWindow() == aw.h; }
static void stackApp(bool active) { if (aw.h) SetWindowPos(aw.h, active && resting() ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); }
static void refreshApp() { if (aw.h && IsWindowVisible(aw.h) && !IsIconic(aw.h)) drawApp(); }
static void openApp(int page) {
  if (page >= 0) { tab = page; if (page == 5) topic = 0; } ringOn = false;
  if (!aw.h) aw.h = makeApp();
  if (IsIconic(aw.h)) ShowWindow(aw.h, SW_RESTORE);
  if (!IsWindowVisible(aw.h)) {
    POINT p; GetCursorPos(&p); HMONITOR m = MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST); MONITORINFO mi = { sizeof mi }; GetMonitorInfoW(m, &mi); int w = mi.rcWork.right - mi.rcWork.left, h = mi.rcWork.bottom - mi.rcWork.top;
    aD = min(dpiOf(m), min(w / (AW + PAD * 2), h / (AH + PAD * 2))); aw.size((int)((AW + PAD * 2) * aD), (int)((AH + PAD * 2) * aD)); aX = mi.rcWork.left + (w - aw.w) / 2; aY = mi.rcWork.top + (h - aw.ht) / 2;
    BOOL anim = TRUE; SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &anim, 0); fade = anim ? .1f : 1; stage = Cat(); stage.t = 1.3f; stage.state = resting() ? NAP : SIT; drawApp(); ShowWindow(aw.h, SW_SHOW); if (anim) SetTimer(aw.h, T_FADE, 16, 0);
  } else drawApp();
  SetForegroundWindow(aw.h); SetFocus(aw.h); stackApp(true);
}
static void closeApp() { HWND h = aw.h; aw.h = 0; ShowWindow(h, SW_HIDE); PostMessageW(h, WM_APP + 2, 0, 0); aw.freeBits(); hotA = 0; sizing = false; if (!seenClose) { seenClose = true; saveAll(); RECT r; SystemParametersInfoW(SPI_GETWORKAREA, 0, &r, 0); showTip(L"The cat is still here. Click my icon by the clock to open me again.", r.right - 90, r.bottom - 4, 7000); } }
static void quitApp() { restorePointer(); NOTIFYICONDATAW n = { sizeof n }; n.hWnd = host; n.uID = 1; Shell_NotifyIconW(NIM_DELETE, &n); PlaySoundW(0, 0, 0); PostQuitMessage(0); }
static void act(int a, int arg) {
  switch (a) {
  case A_TAB: tab = arg; if (arg == 5) topic = 0; break;
  case A_MODE: stage.hasAct = false; stage.state = arg == REST ? NAP : SIT; if (!showCat) setShow(true); setMode((Mode)arg); return;
  case A_RESTNOW: stage.state = NAP; if (!showCat) setShow(true); setMode(REST); return;
  case A_WAKE: stage.state = SIT; if (!showCat) setShow(true); setMode(lastFollow); return;
  case A_COAT: cat.coat = arg; saveAll(); if (showCat) drawCat(); break;
  case A_TOY: toy = arg; saveAll(); applyPointer(); break;
  case A_TRICK: if (!aw.h) return; stage.perform((Pose)arg, true); stage.state = arg == MEOW ? SIT : (Pose)arg; SetTimer(aw.h, T_STAGE, 33, 0); if (arg == MEOW) playSound(S_MEOW); if (arg == ROLL) playSound(S_CHIRP); if (arg == KNEAD) playSound(S_PURR); if (arg == YAWN) playSound(S_YAWN); break;
  case A_SOUND: sounds = !sounds; saveAll(); if (sounds) playSound(S_MEOW); break;
  case A_LOGIN: setLogin(!loginOn()); break;
  case A_SHOW: setShow(!showCat); return;
  case A_TOPIC: topic = arg; break;
  case A_MIN: ShowWindow(aw.h, SW_MINIMIZE); return;
  case A_CLOSE: closeApp(); return;
  case A_OPEN: openApp(resting() ? 0 : tab == 5 ? 0 : -1); return;
  case A_HELP: openApp(5); return;
  case A_MOVE: placing = true; SetCapture(cw.h); QueryPerformanceCounter(&lastQ); setTimer(16); return;
  case A_OFF: quitApp(); return;
  }
  refreshApp();
}
static int hitAt(LPARAM l) { float x = GET_X_LPARAM(l) / aD - PAD, y = GET_Y_LPARAM(l) / aD - PAD; for (int i = (int)hits.size() - 1; i >= 0; i--) if (hits[i].r.Contains(x, y)) return i; return -1; }
static void sizeAt(LPARAM l) { float x = GET_X_LPARAM(l) / aD - PAD; cat.size = std::round((.6f + clampf((x - CX - 110) / (CWD - 220), 0, 1) * 1.4f) * 20) / 20; if (resting()) clampRest(); if (showCat) drawCat(); refreshApp(); }

static LRESULT CALLBACK appProc(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == WM_APP + 2) { DestroyWindow(h); return 0; }
  if (h != aw.h) return DefWindowProcW(h, m, w, l);
  switch (m) {
  case WM_NCHITTEST: return HTCLIENT;
  case WM_TIMER:
    if (w == T_FADE) { fade += .15f; if (fade >= 1) { fade = 1; KillTimer(h, T_FADE); } aw.show(aX, aY, fade); }
    if (w == T_STAGE) { stage.t += .033f; if (stage.hasAct && (stage.actT += .033f) > stage.actLen) stage.hasAct = false; stage.meow = max(0.f, stage.meow - .033f); if (!stage.hasAct && stage.meow <= 0) { stage.state = resting() ? NAP : SIT; KillTimer(h, T_STAGE); } if (tab != 5 && !IsIconic(h)) drawApp(); }
    return 0;
  case WM_MOUSEMOVE: {
    if (sizing) { sizeAt(l); return 0; } int i = hitAt(l); int a = i < 0 ? 0 : hits[i].a, b = i < 0 ? 0 : hits[i].arg; SetCursor(LoadCursorW(0, i < 0 ? IDC_ARROW : IDC_HAND));
    if (a != hotA || b != hotArg) { hotA = a; hotArg = b; drawApp(); TRACKMOUSEEVENT e = { sizeof e, TME_LEAVE, h, 0 }; TrackMouseEvent(&e); } return 0; }
  case WM_MOUSELEAVE: if (hotA) { hotA = 0; refreshApp(); } return 0;
  case WM_SETCURSOR: if (LOWORD(l) == HTCLIENT) return TRUE; break;
  case WM_LBUTTONDOWN: { ringOn = false; int i = hitAt(l); if (i < 0) { ReleaseCapture(); SendMessageW(h, WM_NCLBUTTONDOWN, HTCAPTION, 0); return 0; } focA = hits[i].a; focArg = hits[i].arg; if (hits[i].a == A_SIZE) { sizing = true; SetCapture(h); sizeAt(l); } return 0; }
  case WM_LBUTTONUP: if (sizing) { sizing = false; ReleaseCapture(); saveAll(); return 0; } { int i = hitAt(l); if (i >= 0 && hits[i].a == focA && hits[i].arg == focArg) act(focA, focArg); } return 0;
  case WM_MOVE: { RECT r; GetWindowRect(h, &r); if (!IsIconic(h)) { aX = r.left; aY = r.top; } return 0; }
  case WM_SYSCOMMAND: { LRESULT r = DefWindowProcW(h, m, w, l); if ((w & 0xfff0) == SC_RESTORE) drawApp(); return r; }
  case WM_KEYDOWN: {
    int i = -1, n = (int)hits.size(); for (int k = 0; k < n; k++) if (same(k, focA, focArg)) i = k;
    if (w == VK_ESCAPE) { closeApp(); return 0; } if (w == VK_F1) { act(A_HELP, 0); return 0; }
    if (focA == A_SIZE && i >= 0 && (w == VK_LEFT || w == VK_RIGHT)) { cat.size = clampf(cat.size + (w == VK_LEFT ? -.05f : .05f), .6f, 2); if (resting()) clampRest(); if (showCat) drawCat(); saveAll(); refreshApp(); return 0; }
    int step = w == VK_TAB ? (GetKeyState(VK_SHIFT) < 0 ? -1 : 1) : w == VK_RIGHT || w == VK_DOWN ? 1 : w == VK_LEFT || w == VK_UP ? -1 : 0;
    if (step && n) { i = i < 0 ? (step > 0 ? 0 : n - 1) : (i + step + n) % n; focA = hits[i].a; focArg = hits[i].arg; ringOn = true; drawApp(); }
    if ((w == VK_RETURN || w == VK_SPACE) && i >= 0 && ringOn && focA != A_SIZE) act(focA, focArg); return 0; }
  case WM_ACTIVATE: stackApp(LOWORD(w) != WA_INACTIVE); return 0;
  case WM_CLOSE: closeApp(); return 0;
  }
  return DefWindowProcW(h, m, w, l);
}
static LRESULT CALLBACK catProc(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == WM_NCHITTEST) return h == walkH ? HTTRANSPARENT : HTCLIENT;
  static POINT grab; static bool held = false, moved = false; static float gx, gy;
  switch (m) {
  case WM_TIMER: tick(); return 0;
  case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
  case WM_SETCURSOR: SetCursor(LoadCursorW(0, IDC_HAND)); return TRUE;
  case WM_LBUTTONDOWN: ShowWindow(tw.h, SW_HIDE); if (placing) { POINT p; GetCursorPos(&p); placing = false; ReleaseCapture(); restX = cat.x; restY = cat.y; clampRest(); cat.state = NAP; saveAll(); drawCat(); setTimer(1000); return 0; } GetCursorPos(&grab); gx = cat.x; gy = cat.y; held = true; moved = false; SetCapture(h); return 0;
  case WM_MOUSEMOVE: if (held) { POINT p; GetCursorPos(&p); if (!moved && std::abs(p.x - grab.x) + std::abs(p.y - grab.y) > 6) moved = true; if (moved) { cat.x = gx + p.x - grab.x; cat.y = gy + p.y - grab.y; cw.show((int)(cat.x - 100 * cat.scale), (int)(cat.y - 120 * cat.scale)); } } return 0;
  case WM_LBUTTONUP: if (held) { held = false; ReleaseCapture(); if (moved) { restX = cat.x; restY = cat.y; clampRest(); saveAll(); drawCat(); } } return 0;
  case WM_CAPTURECHANGED: held = false; if (placing && (HWND)l != h) { placing = false; restX = cat.x; restY = cat.y; clampRest(); saveAll(); drawCat(); setTimer(1000); } return 0;
  case WM_LBUTTONDBLCLK: if (resting()) openApp(0); return 0;
  case WM_RBUTTONUP: if (placing) return 0; if (resting()) { POINT p; GetCursorPos(&p); catMenu(p.x, p.y); } return 0;
  }
  return DefWindowProcW(h, m, w, l);
}
static LRESULT CALLBACK popProc(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == WM_NCHITTEST) return HTCLIENT;
  auto at = [&] { POINT p; GetCursorPos(&p); float x = (p.x - mX) / mD - 18, y = (p.y - mY) / mD - 24; int i = (int)std::floor(y / (MR + 2)); return x < 10 || x > MW - 10 || y < 0 || i >= (int)items.size() ? -1 : i; };
  auto run = [&](int i) { if (i < 0 || i >= (int)items.size()) return; Item it = items[i]; hideMenu(); act(it.a, it.arg); };
  if (h == tw.h) { if (m == WM_TIMER || m == WM_LBUTTONDOWN) { KillTimer(h, T_TIP); ShowWindow(h, SW_HIDE); tw.freeBits(); return 0; } return DefWindowProcW(h, m, w, l); }
  if (m == WM_APP + 2) { DestroyWindow(h); return 0; }
  if (h != mw.h) return DefWindowProcW(h, m, w, l);
  switch (m) {
  case WM_ACTIVATE: if (LOWORD(w) == WA_INACTIVE) hideMenu(); return 0;
  case WM_SETCURSOR: SetCursor(LoadCursorW(0, IDC_HAND)); return TRUE;
  case WM_MOUSEMOVE: { int i = at(); if (i != mHover) { mHover = i; drawMenu(); } return 0; }
  case WM_LBUTTONUP: run(at()); return 0;
  case WM_KEYDOWN: { int n = (int)items.size(); if (w == VK_ESCAPE) hideMenu(); if (w == VK_DOWN || w == VK_TAB) { mHover = (mHover + 1) % n; drawMenu(); } if (w == VK_UP) { mHover = (mHover <= 0 ? n : mHover) - 1; drawMenu(); } if (w == VK_RETURN || w == VK_SPACE) run(mHover); return 0; }
  }
  return DefWindowProcW(h, m, w, l);
}
static void addTray() { NOTIFYICONDATAW n = { sizeof n }; n.hWnd = host; n.uID = 1; n.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP; n.uCallbackMessage = WM_APP + 1; n.hIcon = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0); lstrcpyW(n.szTip, L"Pusa Cursor"); Shell_NotifyIconW(NIM_ADD, &n); }
static LRESULT CALLBACK hostProc(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == WM_TASKBAR && m) { addTray(); return 0; }
  if (m == WM_OPEN && m) { openApp(); return 0; }
  switch (m) {
  case WM_APP + 1: if (l == WM_LBUTTONUP) openApp(); if (l == WM_RBUTTONUP) { POINT p; GetCursorPos(&p); trayMenu(p.x, p.y); } return 0;
  case WM_HOTKEY: if (w == 1) setShow(!showCat); if (w == 2) { if (resting()) act(A_WAKE, 0); else { if (!showCat) setShow(true); setMode(REST, true); } } return 0;
  case WM_TIMER: slowCheck(); return 0;
  case WM_DISPLAYCHANGE: case WM_SETTINGCHANGE: if (w == SPI_SETCURSORS) return 0; mon = 0; slow = 9; if (resting() && cw.h) { clampRest(); if (showCat && !fullscreen) drawCat(); } if (m == WM_DISPLAYCHANGE) applyPointer(); refreshApp(); return 0;
  case WM_ENDSESSION: if (w) restorePointer(); return 0;
  }
  return DefWindowProcW(h, m, w, l);
}
static HWND make(const wchar_t* cls, WNDPROC p, DWORD ex, DWORD st, const wchar_t* title, UINT cs = 0) {
  WNDCLASSW c = {}; c.lpfnWndProc = p; c.hInstance = inst; c.lpszClassName = cls; c.style = cs; c.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1)); c.hCursor = LoadCursorW(0, IDC_ARROW); RegisterClassW(&c);
  return CreateWindowExW(ex, cls, title, st, 0, 0, 10, 10, 0, 0, inst, 0);
}
static HWND makeMenu() { return make(L"PusaMenu", popProc, WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW, WS_POPUP, L"Pusa menu"); }
static HWND makeApp() { return make(L"PusaApp", appProc, WS_EX_LAYERED | WS_EX_APPWINDOW, WS_POPUP | WS_SYSMENU | WS_MINIMIZEBOX, L"Pusa Cursor"); }
int WINAPI wWinMain(HINSTANCE hi, HINSTANCE, LPWSTR cmd, int) {
  inst = hi; WM_OPEN = RegisterWindowMessageW(L"PusaCursorOpen"); CreateMutexW(0, FALSE, L"PusaCursorNative");
  if (GetLastError() == ERROR_ALREADY_EXISTS) { HWND o = FindWindowW(L"PusaHost", 0); if (o) { DWORD pid; GetWindowThreadProcessId(o, &pid); AllowSetForegroundWindow(pid); PostMessageW(o, WM_OPEN, 0, 0); } return 0; }
  GdiplusStartupInput si; ULONG_PTR tok; GdiplusStartup(&tok, &si, 0); fonts = new PrivateFontCollection();
  for (int i = 201; i < 204; i++) { HRSRC r = FindResourceW(inst, MAKEINTRESOURCEW(i), RT_RCDATA); fonts->AddMemoryFont(LockResource(LoadResource(inst, r)), SizeofResource(inst, r)); }
  SetUnhandledExceptionFilter(onCrash); QueryPerformanceFrequency(&freq); srand(GetTickCount()); bool first = loadAll(); cat.sound = playSound; WM_TASKBAR = RegisterWindowMessageW(L"TaskbarCreated");
  host = make(L"PusaHost", hostProc, WS_EX_TOOLWINDOW, WS_POPUP, L"Pusa Cursor host"); const DWORD top = WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW;
  walkH = make(L"PusaCat", catProc, top | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT, WS_POPUP, L"Pusa", CS_DBLCLKS); restH = make(L"PusaRest", catProc, top | WS_EX_NOACTIVATE, WS_POPUP, L"Pusa resting", CS_DBLCLKS); cw.h = walkH; tw.h = make(L"PusaTip", popProc, top | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT, WS_POPUP, L"Pusa tip"); 
  hotToggle = RegisterHotKey(host, 1, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'P'); hotRest = RegisterHotKey(host, 2, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'R'); addTray(); SetTimer(host, T_SLOW, 3000, 0);
  POINT p; GetCursorPos(&p); useMonitor(MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST)); cat.scale = cat.size * cat.dpi; cat.x = p.x - 80 * cat.scale; cat.y = p.y + 36 * cat.scale; setMode(cat.mode);
  if (first || !wcsstr(cmd, L"--hidden")) openApp(0);
  MSG m; while (GetMessageW(&m, 0, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); }
  restorePointer(); WritePrivateProfileStringW(0, 0, 0, iniPath); TerminateProcess(GetCurrentProcess(), 0); return 0; // everything is saved, so end at once
}
