// Firmware frames for chapter 1, rendered on the host: the shipped art (ui/coop_art.h) drawn from
// states of the shipped rules (core/coop SplitRun), both boards side by side (NOVA left, ECHO
// right, 3x). Text lines repeat what ui/coop_screen.cpp draws for the same state; the screen code
// itself (Arduino_GFX) is not compiled here.
//   frames OUTDIR      (needs zlib; see docs/16)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <functional>
#include <string>
#include <vector>
#include <zlib.h>
#include <font/glcdfont.h>
#include "../../firmware/StarRelayS3/src/ui/coop_art.h"
using namespace coop;
namespace art = ui::relayart;

struct Img {
    int w, h;
    std::vector<uint16_t> p;
    Img(int W, int H, uint16_t c = 0) : w(W), h(H), p(W * H, c) {}
    void drawPixel(int x, int y, uint16_t c) { if (x >= 0 && x < w && y >= 0 && y < h) p[y * w + x] = c; }
    void fillScreen(uint16_t c) { for (auto &v : p) v = c; }
    void fillRect(int x, int y, int W, int H, uint16_t c) { for (int j = 0; j < H; ++j) for (int i = 0; i < W; ++i) drawPixel(x + i, y + j, c); }
    void drawFastHLine(int x, int y, int W, uint16_t c) { fillRect(x, y, W, 1, c); }
    void drawFastVLine(int x, int y, int H, uint16_t c) { fillRect(x, y, 1, H, c); }
    void drawLine(int x, int y, int xx, int yy, uint16_t c) {
        int dx = abs(xx - x), sx = x < xx ? 1 : -1, dy = -abs(yy - y), sy = y < yy ? 1 : -1, e = dx + dy;
        for (;;) { drawPixel(x, y, c); if (x == xx && y == yy) break; int z = 2 * e; if (z >= dy) e += dy, x += sx; if (z <= dx) e += dx, y += sy; }
    }
    void fillCircle(int x, int y, int r, uint16_t c) { for (int j = -r; j <= r; ++j) for (int i = -r; i <= r; ++i) if (i * i + j * j <= r * r) drawPixel(x + i, y + j, c); }
    void drawRect(int x, int y, int W, int H, uint16_t c) { drawFastHLine(x, y, W, c); drawFastHLine(x, y + H - 1, W, c); drawFastVLine(x, y, H, c); drawFastVLine(x + W - 1, y, H, c); }
    void text(const char *s, int x, int y, uint16_t c, int k = 1) {
        for (; *s; ++s, x += 6 * k) for (int i = 0; i < 5; ++i) for (int j = 0; j < 7; ++j) if (font[(uint8_t)*s * 5 + i] >> j & 1) fillRect(x + i * k, y + j * k, k, k, c);
    }
    void center(const char *s, int y, uint16_t c, int k = 1) { text(s, (w - 6 * k * (int)strlen(s)) / 2, y, c, k); }
    void blit(const Img &o, int x0, int y0, int k) { for (int y = 0; y < o.h * k; ++y) for (int x = 0; x < o.w * k; ++x) drawPixel(x0 + x, y0 + y, o.p[(y / k) * o.w + x / k]); }
    void png(const std::string &name) const {
        std::vector<uint8_t> raw;
        for (int y = 0; y < h; ++y) { raw.push_back(0); for (int x = 0; x < w; ++x) { uint16_t v = p[y * w + x]; uint8_t r = v >> 11 & 31, g = v >> 5 & 63, b = v & 31; raw.push_back(r << 3 | r >> 2); raw.push_back(g << 2 | g >> 4); raw.push_back(b << 3 | b >> 2); } }
        uLongf n = compressBound(raw.size()); std::vector<uint8_t> z(n); compress2(z.data(), &n, raw.data(), raw.size(), 9); z.resize(n);
        FILE *f = fopen(name.c_str(), "wb"); if (!f) { perror(name.c_str()); exit(1); }
        auto be = [](uint32_t v, uint8_t *o) { o[0] = v >> 24; o[1] = v >> 16; o[2] = v >> 8; o[3] = v; };
        auto chunk = [&](const char *t, const std::vector<uint8_t> &d) { uint8_t b[4]; be(d.size(), b); fwrite(b, 1, 4, f); std::vector<uint8_t> q(t, t + 4); q.insert(q.end(), d.begin(), d.end()); fwrite(q.data(), 1, q.size(), f); be(crc32(0, q.data(), q.size()), b); fwrite(b, 1, 4, f); };
        fwrite("\x89PNG\r\n\x1a\n", 1, 8, f); std::vector<uint8_t> ih(13); be(w, &ih[0]); be(h, &ih[4]); ih[8] = 8; ih[9] = 2;
        chunk("IHDR", ih); chunk("IDAT", z); chunk("IEND", {}); fclose(f);
    }
};

constexpr uint16_t kBad = 0xFB4B, kMuted = 0x9D17;

// One board, as CoopScreen::drawSplit draws it while playing (Countdown: the title band too).
static Img board(const SplitState &st, int seg, int me, bool hold, bool countdown, uint32_t now) {
    const SplitCfg &c = config().split;
    Img g(128, 128);
    art::Flip<Img> f{&g, me == 1};
    art::stars(&f);
    char buf[28];
    if (seg == 0) {
        art::splitCorridor(&f, st, me, 0);
    } else {
        art::splitWorld(&f, c.sec[seg], c, st, me, now);
        art::splitTop(&g, art::splitProgress(c, seg, st, 0), art::splitProgress(c, seg, st, 1));
        const char *need = countdown ? "" : art::splitNeed(st, c.sec[seg], me, buf, sizeof(buf));
        if (*need) {
            const int n = 6 * (int)strlen(need);
            g.fillRect(64 - n / 2 - 2, 14, n + 3, 11, art::dark);
            g.center(need, 16, st.r[me].stop == SS_FALLEN ? kBad : art::white);
        }
    }
    art::splitKeyBar(&g, me, hold);
    const char *hint = art::splitHint(st, me, seg, buf, sizeof(buf));
    if (*hint) {
        const int n = 6 * (int)strlen(hint);
        if (n > 96) g.fillRect(0, 116, 128, 12, art::dark);
        else g.fillRect(64 - n / 2 - 2, 117, n + 3, 10, art::dark);
        g.center(hint, 119, hold ? art::heroColor(art::heroForSlot(me)) : art::white);
    }
    if (countdown) {
        static const char *const kTitle[kSegments] = {"CHAPTER 1", "1  HOLD", "2  LET GO"};
        static const char *const kSub[kSegments] = {"THE SPLIT", "my A key helps you", "hold - or let go?"};
        g.fillRect(0, 30, 128, 50, art::dark);
        g.drawFastHLine(0, 30, 128, art::steel);
        g.drawFastHLine(0, 79, 128, art::steel);
        g.center(kTitle[seg], 35, art::white);
        g.center(kSub[seg], 47, art::mint);
        g.center("3", 62, art::white, 2);
    }
    return g;
}

static Img tear(int me, uint32_t ms) {
    Img g(128, 128);
    art::Flip<Img> f{&g, me == 1};
    art::stars(&f);
    art::splitTear(&f, me, ms);
    if (ms >= 600) {
        g.fillRect(0, 114, 128, 14, art::dark);
        g.center(me ? "NOVA?!" : "ECHO?!", 118, art::white);
    }
    return g;
}

static Img endScene(int me) {
    Img g(128, 128);
    art::stars(&g);
    art::platform(&g, 2, 94, 54);
    art::platform(&g, 72, 94, 54);
    for (int y = 52; y < 92; y += 6) g.fillRect(63, y, 2, 3, art::mint);
    art::astronaut(&g, 46, 94, art::Hero::Nova);
    art::Flip<Img> f{&g, true};
    art::astronaut(&f, 46, 94, art::Hero::Echo);
    g.center("PART 1 CLEAR", 8, art::white);
    g.center("SECTIONS 3-5 SOON", 21, art::mint);
    char line[24];
    snprintf(line, sizeof(line), "0:42  YOU: %s", art::heroName(art::heroForSlot(me)));
    g.center(line, 34, art::heroColor(art::heroForSlot(me)));
    g.fillRect(0, 117, 128, 11, 0x18C8);
    g.center("A REPLAY  B HOME", 119, kMuted);
    return g;
}

static void pair(const Img &a, const Img &b, const std::string &file) {
    const int k = 3, m = 14, gap = 20;
    Img o(128 * k * 2 + m * 2 + gap, 128 * k + m * 2, 0x2104);
    for (int i = 0; i < 2; ++i) o.fillRect(m - 6 + i * (128 * k + gap), m - 6, 128 * k + 12, 128 * k + 12, 0x0000);
    o.blit(a, m, m, k);
    o.blit(b, m + 128 * k + gap, m, k);
    o.png(file);
    printf("%s\n", file.c_str());
}

// Plays a section with the shipped rules and splitWant() callers (`delay` ticks late, edges lead
// ticks after), stopping when `when` holds; `force` may override a player's key.
using Cond = std::function<bool(const SplitState &)>;
using Force = std::function<int(const SplitState &, int)>;  // -1: follow the caller, else 0/1
static bool play(int seg, const Cond &when, SplitState *out, bool held[2], int delay = 40, const Force &force = nullptr) {
    const SplitCfg &c = config().split;
    SplitRun r;
    r.reset(seg, 0);
    std::vector<uint8_t> want[2];
    held[0] = held[1] = false;
    uint32_t last[2] = {0, 0};
    for (uint32_t t = 0; t < 20000; ++t) {
        for (int p = 0; p < 2; ++p) {
            want[p].push_back(splitWant(seg, r.cur(), p ^ 1));
            bool w = (int)want[p].size() > delay ? want[p][want[p].size() - 1 - delay] : false;
            if (force) { const int v = force(r.cur(), p); if (v >= 0) w = v; }
            if (w != held[p]) {
                uint32_t e = t + c.lead_ticks;
                if (last[p] && e <= last[p]) e = last[p] + 1;
                r.addEdge(e, (uint8_t)p, w);
                last[p] = e;
                held[p] = w;
            }
        }
        r.advanceTo(t + 1);
        if (when(r.cur())) {
            *out = r.cur();
            return true;
        }
    }
    return false;
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    const std::string d = argv[1];
    SplitState st;
    bool h[2];
    auto px = [](const SplitState &s, int p) { return s.r[p].x / 100; };
    auto need = [&](bool ok, const char *what) { if (!ok) { fprintf(stderr, "state not reached: %s\n", what); exit(1); } };
    // Prologue: walking in, then NOVA has lit ECHO's lamp and ECHO is still to press.
    need(play(0, [&](const SplitState &s) { return s.tick == 60; }, &st, h), "prologue start");
    pair(board(st, 0, 0, h[0], false, 0), board(st, 0, 1, h[1], false, 0), d + "/f01-prologue.png");
    need(play(0, [&](const SplitState &s) { return s.r[1].lamp && s.r[0].stop == SS_LAMP; }, &st, h, 40,
              [](const SplitState &, int p) { return p == 1 ? 0 : -1; }), "prologue lamp");
    pair(board(st, 0, 0, h[0], false, 0), board(st, 0, 1, h[1], false, 0), d + "/f02-lamp.png");
    pair(tear(0, 300), tear(1, 300), d + "/f03-quake.png");
    pair(tear(0, 900), tear(1, 900), d + "/f04-tear.png");
    // Section 1: the title, NOVA waiting at its first gap, ECHO's key building it, the door for both.
    need(play(1, [&](const SplitState &s) { return s.tick == 1; }, &st, h), "section 1 start");
    pair(board(st, 1, 0, h[0], true, 0), board(st, 1, 1, h[1], true, 0), d + "/f05-title-hold.png");
    need(play(1, [&](const SplitState &s) { return s.r[0].stop == SS_EDGE && s.tick > 200; }, &st, h, 40,
              [](const SplitState &, int p) { return p == 1 ? 0 : -1; }), "section 1 edge");
    pair(board(st, 1, 0, h[0], false, 0), board(st, 1, 1, h[1], false, 0), d + "/f06-ask-hold.png");
    need(play(1, [&](const SplitState &s) { return px(s, 0) >= 84 && px(s, 0) < 86; }, &st, h), "section 1 bridge");
    pair(board(st, 1, 0, h[0], false, 0), board(st, 1, 1, h[1], false, 0), d + "/f07-bridge.png");
    need(play(1, [&](const SplitState &s) { return s.r[0].stop == SS_SYNC; }, &st, h, 40,
              [](const SplitState &, int p) { return p == 0 ? 0 : -1; }), "section 1 door");
    pair(board(st, 1, 0, h[0], false, 0), board(st, 1, 1, h[1], false, 0), d + "/f08-door.png");
    // Section 2: both keep holding as section 1 taught: NOVA stuck at a wall, ECHO safe on a bridge.
    need(play(2, [&](const SplitState &s) { return s.r[0].stop == SS_WALL && px(s, 1) >= 86 && px(s, 1) < 88; }, &st, h, 40,
              [](const SplitState &, int) { return 1; }), "section 2 wall");
    pair(board(st, 2, 0, h[0], false, 0), board(st, 2, 1, h[1], false, 0), d + "/f09-let-go.png");
    // ECHO lets go too early on its bridge: it fades, then ECHO falls back to its flag.
    need(play(2, [&](const SplitState &s) { return s.r[1].stop == SS_WALK && !s.r[1].lit && splitBridge(s.r[1]) && px(s, 1) > 80 && px(s, 1) < 100; }, &st, h, 40,
              [&](const SplitState &s, int p) { return p == 0 && px(s, 1) > 78 && px(s, 1) < 110 ? 0 : -1; }), "section 2 fading");
    pair(board(st, 2, 0, h[0], false, 120), board(st, 2, 1, h[1], false, 120), d + "/f10-fading.png");
    need(play(2, [&](const SplitState &s) { return s.r[1].stop == SS_FALLEN && s.r[1].t == 120; }, &st, h, 40,
              [&](const SplitState &s, int p) { return p == 0 && px(s, 1) > 78 && px(s, 1) < 110 ? 0 : -1; }), "section 2 fall");
    pair(board(st, 2, 0, h[0], false, 0), board(st, 2, 1, h[1], false, 0), d + "/f11-fell.png");
    pair(endScene(0), endScene(1), d + "/f12-end.png");
    return 0;
}
