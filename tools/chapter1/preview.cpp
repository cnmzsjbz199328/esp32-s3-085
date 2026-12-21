// Pixel sketches for docs/15: both 128x128 screens side by side (NOVA left, ECHO right), drawn with
// the shipped art helpers from states reached by playing level.h, plus one map per section.
//   preview OUTDIR      (needs zlib)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <functional>
#include <string>
#include <vector>
#include <zlib.h>
#include <font/glcdfont.h>
#include "../../firmware/StarRelayS3/src/ui/coop_art.h"
#include "level.h"
using namespace ch1;
namespace art = ui::relayart;
constexpr uint16_t kBad = 0xFB4B;

struct Img {
    int w, h; std::vector<uint16_t> p; bool mirror = false;
    Img(int W, int H, uint16_t c = 0) : w(W), h(H), p(W * H, c) {}
    void drawPixel(int x, int y, uint16_t c) { if (mirror) x = w - 1 - x; if (x >= 0 && x < w && y >= 0 && y < h) p[y * w + x] = c; }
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
    void text(const char *s, int x, int y, uint16_t c) {
        const bool m = mirror; mirror = false;
        for (; *s; ++s, x += 6) for (int i = 0; i < 5; ++i) for (int j = 0; j < 7; ++j) if (font[(uint8_t)*s * 5 + i] >> j & 1) drawPixel(x + i, y + j, c);
        mirror = m;
    }
    void center(const char *s, int y, uint16_t c) { text(s, (w - 6 * (int)strlen(s)) / 2, y, c); }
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

constexpr int kGround = 92, kRunnerX = 34;
static art::Hero hero(int s) { return art::heroForSlot(s); }

static void floorAt(Img &g, int x, int w) {
    g.fillRect(x, kGround, w, 10, art::steel);
    g.drawFastHLine(x, kGround, w, art::edge);
    g.drawFastHLine(x, kGround + 1, w, art::white);
    g.fillRect(x, kGround + 10, w, 4, art::dark);
}

// Everything of side p with world x `cam` at screen x 0. The light is the PARTNER's colour.
static void drawWorld(Img &g, const World &w, int p, int cam, int width) {
    const auto &side = w.s->side[p];
    const uint16_t light = art::heroColor(hero(p ^ 1));
    floorAt(g, 0, width);
    for (const Obj &o : side) if (o.k == GAP) {
        g.fillRect(o.x - cam, kGround, o.w, 14, art::sky);
        g.drawFastVLine(o.x - cam - 1, kGround, 12, art::white);
        g.drawFastVLine(o.x + o.w - cam, kGround, 12, art::white);
    }
    int np = 0;
    for (const Obj &o : side) {
        const int x = o.x - cam;
        switch (o.k) {
            case GAP:
                if (w.r[p].lit) g.fillRect(x, kGround, o.w, 4, light), g.drawFastHLine(x, kGround + 1, o.w, art::white);
                else if (w.bridge(p)) for (int i = 0; i < o.w; i += 6) g.fillRect(x + i, kGround, 3, 3, light);
                else for (int i = 1; i < o.w; i += 4) g.drawPixel(x + i, kGround + 1, light);
                break;
            case WALL:
                if (w.r[p].lit) g.fillRect(x, kGround - 34, 4, 34, light), g.drawFastVLine(x + 1, kGround - 34, 34, art::white);
                else for (int i = 2; i < 34; i += 4) g.drawPixel(x + 1, kGround - i, light);
                g.fillRect(x - 1, kGround - 38, 6, 3, art::edge);
                break;
            case JET: {
                const int t = w.jetAt(p, o);
                g.fillRect(x + 2, kGround - 2, o.w - 4, 3, art::edge);
                if (t < kJetOn) {
                    for (int i = 0; i < 9; ++i) {
                        const int r = 3 + i % 3, y = kGround - 5 - i * 6;
                        g.fillCircle(x + o.w / 2 + ((i * 5 + t / 8) % 7) - 3, y, r, i % 2 ? art::white : art::edge);
                    }
                    const int left = 1 + (kJetOn - t) / 40;  // 3-2-1 until it stops
                    for (int i = 0; i < 3; ++i) g.fillRect(x + 1 + i * 5, kGround + 5, 3, 3, i < left ? kBad : art::dark);
                } else {
                    for (int i = 0; i < 3; ++i) g.fillRect(x + 1 + i * 5, kGround + 5, 3, 3, art::mint);
                }
                break;
            }
            case PLATE: {
                const bool on = w.pressed(p, np++);
                g.fillRect(x, kGround - (on ? 1 : 3), o.w, on ? 2 : 4, on ? art::mint : art::amber);
                g.drawFastHLine(x, kGround + 6, o.w, on ? art::mint : art::edge);
                break;
            }
            case STEEL: {
                const bool open = w.pressed(p ^ 1, o.a) || w.r[p].px() + kBody > o.x;
                const int h = open ? 8 : 42;
                g.fillRect(x - 1, kGround - 42, 9, h, art::edge);
                g.drawRect(x - 1, kGround - 42, 9, h, art::white);
                if (!open) for (int i = 0; i < 4; ++i) g.drawFastHLine(x + 1, kGround - 34 + i * 8, 5, art::dark);
                g.fillRect(x + 1, kGround - 49, 5, 5, open ? art::mint : kBad);
                break;
            }
            case FLAG: {
                const bool hit = w.r[p].flag >= o.x;
                g.drawFastVLine(x, kGround - 12, 12, art::edge);
                g.fillRect(x + 1, kGround - 12, 5, 4, hit ? art::heroColor(hero(p)) : art::steel);
                break;
            }
            case SYNC: art::airlock(&g, x + 7, kGround, w.r[0].px() > o.x - 8 && w.r[1].px() > o.x - 8, 9); break;
        }
    }
    const Runner &q = w.r[p];
    const bool moving = q.stop == WALKING;
    if (q.stop != FALLEN) art::astronaut(&g, q.px() - cam, kGround, hero(p), moving ? q.px() / 4 : 0);
    else art::astronaut(&g, q.px() - cam, kGround + 10 + (kRespawn - q.t) / 4, hero(p), 0, true);
}

static void face(Img &g, int x, int y, int slot) {  // 7x6 helmet
    const uint16_t c = art::heroColor(hero(slot));
    g.fillRect(x, y, 7, 6, c); g.fillRect(x + 1, y + 1, 5, 3, art::dark); g.drawFastHLine(x + 2, y + 1, 3, art::white);
    if (slot == 0) g.drawFastVLine(x + 2, y - 2, 2, c);
}

// Top: both heads walk towards the seam, the same picture on both boards. Bottom: what MY key does.
static void hud(Img &g, int me, bool hold, int sec, const World &w, const char *hint) {
    g.mirror = false;
    g.fillRect(0, 0, 128, 12, art::dark);
    g.drawFastHLine(4, 7, 120, art::steel); g.drawFastVLine(63, 3, 8, art::mint); g.drawFastVLine(64, 3, 8, art::mint);
    for (int s = 0; s < 2; ++s) {
        const int done = (sec * 1000 + w.r[s].px() * 1000 / w.s->length) * 52 / 5000;
        face(g, s ? 117 - done : 4 + done, 4, s);
    }
    g.fillRect(0, 114, 128, 14, art::dark);
    const uint16_t mine = art::heroColor(hero(me));
    if (hold) g.fillRect(0, 114, 128, 2, mine);
    g.drawRect(4, 118, 9, 9, hold ? mine : art::edge);
    if (hold) g.fillRect(6, 120, 5, 5, mine);
    if (hold) g.drawFastHLine(14, 122, 98, mine); else for (int i = 14; i < 112; i += 6) g.drawPixel(i, 122, art::edge);
    face(g, 116, 120, me ^ 1);
    if (hint) { const int n = 6 * (int)strlen(hint); g.fillRect(64 - n / 2 - 2, 117, n + 3, 10, art::dark); g.center(hint, 119, hold ? mine : art::white); }
}

static Img screen(const World &w, int me, bool hold, int sec, const char *hint, const char *say) {
    Img g(128, 128);
    art::stars(&g);
    g.mirror = me == 1;  // ECHO walks the other way: both walk towards the seam between the boards
    const int cam = w.r[me].px() - kRunnerX;
    drawWorld(g, w, me, cam, 128);
    hud(g, me, hold, sec, w, hint);
    if (say) g.center(say, 18, art::white);
    return g;
}

static void pair(const Img &a, const Img &b, const std::string &file) {
    const int k = 3, m = 14, gap = 20;
    Img o(128 * k * 2 + m * 2 + gap, 128 * k + m * 2, 0x2104);
    for (int i = 0; i < 2; ++i) o.fillRect(m - 6 + i * (128 * k + gap), m - 6, 128 * k + 12, 128 * k + 12, 0x0000);
    o.blit(a, m, m, k); o.blit(b, m + 128 * k + gap, m, k);
    o.png(file);
}

// Plays a section with the two callers (no delay) until `when`, then draws both screens.
using Cond = std::function<bool(const World &, const bool *)>;
static void shot(const std::vector<Section> &ch, int sec, const Cond &when, const std::string &file,
                 const char *h0 = nullptr, const char *h1 = nullptr, const char *s0 = nullptr, const char *s1 = nullptr, bool always = false) {
    World w; w.begin(ch[sec]); Caller c[2]; bool hold[2] = {}; int rel[2] = {};
    for (int i = 0; i < 6000; ++i) {
        for (int p = 0; p < 2; ++p) {
            const bool want = c[p ^ 1].want(w, p ^ 1);
            if (c[p ^ 1].blink) rel[p] = 15;
            hold[p] = always || (rel[p] > 0 ? (--rel[p], false) : want);
        }
        w.step(hold);
        if (when(w, hold)) { pair(screen(w, 0, hold[0], sec, h0, s0), screen(w, 1, hold[1], sec, h1, s1), file); return; }
    }
    fprintf(stderr, "state for %s never reached\n", file.c_str()); exit(1);
}

static void corridor(Img &g, int lamp, uint16_t c) {
    floorAt(g, 0, 128); g.fillRect(0, 22, 128, 6, art::steel); g.drawFastHLine(0, 28, 128, art::edge);
    for (int i = 0; i < 4; ++i) { const int x = 14 + i * 33; g.drawFastVLine(x - 12, 28, 64, art::far); g.fillRect(x, 29, 8, 3, i == lamp ? c : art::edge); if (i == lamp) for (int j = 0; j < 22; ++j) if (j % 2) g.drawFastHLine(x - j / 3, 33 + j * 2, 8 + 2 * (j / 3), art::dark); }
}

static void story(const std::string &dir) {
    World w; static Section none{"", 1, {}}; none.side[0] = none.side[1] = {}; w.begin(none);
    for (int k = 0; k < 3; ++k) {
        Img s[2] = {Img(128, 128), Img(128, 128)};
        for (int me = 0; me < 2; ++me) {
            Img &g = s[me]; art::stars(&g);
            g.mirror = me == 1;
            if (k == 0) {  // one corridor across both screens; my key lights the partner's lamp
                corridor(g, me == 1 ? 2 : -1, art::heroColor(hero(me ^ 1)));
                art::astronaut(&g, 84, kGround, hero(me), 1);
                g.mirror = false; g.fillRect(0, 114, 128, 14, art::dark);
                g.center(me ? "HOLD A" : "YOU LIT ECHO'S LAMP", 118, me ? art::white : art::heroColor(hero(0)));
            } else if (k == 1) {  // the tear: the seam side of each screen breaks off
                corridor(g, -1, 0);
                for (int x = 78; x < 128; ++x) { const int j = (x * 7) % 5; g.fillRect(x, 22 - 2 + j, 1, 106, art::sky); }
                for (int i = 0; i < 9; ++i) g.fillRect(80 + (i * 11) % 44, 34 + (i * 23) % 70, 3 + i % 3, 3, i % 2 ? art::steel : art::edge);
                g.drawLine(78, 92, 88, 110, kBad); g.drawLine(78, 24, 86, 40, kBad);
                art::astronaut(&g, 50, kGround, hero(me), 0, true);
                g.mirror = false; g.fillRect(0, 114, 128, 14, art::dark); g.center(me ? "NOVA?!" : "ECHO?!", 118, art::white);
            } else {  // the meeting: a window at the seam side of both screens
                floorAt(g, 0, 128); g.fillRect(0, 22, 128, 6, art::steel);
                g.fillRect(118, 28, 10, 64, art::dark); g.drawFastVLine(117, 28, 64, art::mint); g.fillRect(124, 28, 4, 64, art::edge);
                g.drawLine(120, 40, 126, 34, art::white); g.drawLine(120, 60, 126, 54, art::white);
                art::astronaut(&g, 106, kGround, hero(me), 0); g.drawLine(109, 85, 116, 80, art::heroColor(hero(me)));
                g.fillRect(116, 78, 2, 4, art::white);
                g.mirror = false; g.fillRect(0, 114, 128, 14, art::dark); g.center("HOLD A TOGETHER", 118, art::mint);
            }
        }
        pair(s[0], s[1], dir + "/" + (k == 0 ? "01-corridor" : k == 1 ? "02-split" : "09-window") + ".png");
    }
}

static void maps(const std::vector<Section> &ch, const std::string &dir) {
    for (size_t i = 0; i < ch.size(); ++i) {
        World w; w.begin(ch[i]); w.r[0].lit = w.r[1].lit = true; w.r[0].dark = w.r[1].dark = 0; w.tick = 60;
        const int L = ch[i].length + 20;
        Img out(L * 2, 2 * 2 * 66, art::sky);
        for (int p = 0; p < 2; ++p) {
            Img g(L, 128, art::sky); drawWorld(g, w, p, -10, L);
            g.text(p ? "ECHO" : "NOVA", 12, 43, art::heroColor(hero(p)));
            Img cut(L, 66); for (int y = 0; y < 66; ++y) for (int x = 0; x < L; ++x) cut.p[y * L + x] = g.p[(y + 40) * L + x];
            out.blit(cut, 0, p * 132, 2);
        }
        out.png(dir + "/map-" + std::to_string(i + 1) + ".png");
    }
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    const std::string d = argv[1]; const auto ch = chapter();
    auto in = [](const World &w, int p, int a, int b) { return w.r[p].px() >= a && w.r[p].px() <= b; };
    story(d);
    shot(ch, 0, [&](const World &w, const bool *) { return in(w, 0, 84, 84); }, d + "/03-hold.png", "HOLD A FOR ECHO", "HOLD A FOR NOVA");
    // Both keep holding, as section 1 taught: ECHO is safe, NOVA is stuck.
    shot(ch, 1, [&](const World &w, const bool *) { return w.r[0].stop == AT_WALL && in(w, 1, 88, 88); }, d + "/04-let-go.png",
         nullptr, nullptr, nullptr, nullptr, true);
    shot(ch, 2, [&](const World &w, const bool *) { return w.r[0].stop == AT_WALL && w.jetAt(0, w.s->side[0][2]) == 70; }, d + "/05-wait-for-it.png");
    shot(ch, 3, [&](const World &w, const bool *) { return in(w, 1, 138, 138); }, d + "/06-you-first.png");
    shot(ch, 3, [&](const World &w, const bool *) { return w.pressed(1, 0) && in(w, 0, 109, 114); }, d + "/07-hand-over.png");
    shot(ch, 4, [&](const World &w, const bool *) { return w.r[0].px() > 300 && w.r[0].stop == AT_WALL && w.r[1].stop == AT_WALL; }, d + "/08-together.png");
    maps(ch, d);
    return 0;
}
