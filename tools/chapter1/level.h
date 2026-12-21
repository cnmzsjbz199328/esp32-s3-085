// Chapter 1 "THE SPLIT": design prototype of the rules and the layout. Host only, not firmware.
// Used by sim.cpp (can it be solved, can it jam) and preview.cpp (pixel sketches), so the
// numbers and the pictures in docs/15 come from one source. See docs/15_CHAPTER1_DESIGN.md.
#pragma once
#include <stdint.h>
#include <vector>

namespace ch1 {

// One tick is 10 ms, as in the shared core. World x runs from the far end towards the seam.
constexpr int kSpeed = 32;        // 1/100 px per tick = 32 px/s
constexpr int kGrace = 35;        // a bridge outlives the release by 350 ms; a wall does not
constexpr int kRespawn = 150;     // fall -> walking again
constexpr int kBody = 5;          // half width of the runner
constexpr int kParkOffset = 12;   // plate start -> its light wall
constexpr int kJetOn = 120, kJetOff = 240;
constexpr int kAssistFalls = 2, kJetOffAssist = 400;  // after two falls from one flag the steam pauses longer
constexpr int kIdleFalls = 3;     // falls without any partner key edge: wait at the flag

enum Kind : uint8_t {
    GAP,    // x, w. Light bridge while the partner holds. a=1: the runner stops at the edge (teaching)
    WALL,   // x.    Light wall while the partner holds
    JET,    // x, w. Steam, kJetOn on / kJetOff off, a = phase in ticks
    PLATE,  // x.    Pressed while the runner stands on it (12 px); a WALL at x+12 parks the runner
    STEEL,  // x.    Opens while the partner stands on the partner's plate number a
    FLAG,   // x.    Respawn point
    SYNC,   // x.    Opens for good when both runners are there (end of a section)
};
struct Obj { Kind k; int x, w = 0, a = 0; };
struct Section { const char *name; int length; std::vector<Obj> side[2]; };  // [0] NOVA, [1] ECHO

inline std::vector<Section> chapter() {
    return {
        {"1 HOLD", 290,
         {{{FLAG, 10}, {GAP, 70, 28, 1}, {FLAG, 110}, {SYNC, 180}, {FLAG, 186}, {GAP, 220, 40, 1}},
          {{FLAG, 10}, {GAP, 130, 28, 1}, {SYNC, 180}, {FLAG, 186}, {GAP, 220, 40, 1}}}},
        {"2 LET GO", 640,
         {{{FLAG, 10}, {WALL, 70}, {GAP, 124, 32}, {FLAG, 164}, {WALL, 186}, {GAP, 240, 40}, {FLAG, 288}, {WALL, 310},
           {GAP, 364, 32}, {FLAG, 403}, {GAP, 420, 24}, {FLAG, 452}, {WALL, 474}, {GAP, 528, 32}, {FLAG, 568}, {WALL, 590}},
          {{FLAG, 10}, {GAP, 70, 32}, {FLAG, 110}, {WALL, 132}, {GAP, 186, 32}, {FLAG, 226}, {WALL, 248},
           {GAP, 302, 40}, {FLAG, 349}, {GAP, 366, 24}, {FLAG, 398}, {WALL, 420}, {GAP, 474, 32}, {FLAG, 514},
           {WALL, 536}, {GAP, 590, 32}}}},
        {"3 WAIT FOR IT", 520,
         {{{FLAG, 10}, {WALL, 80}, {JET, 88, 16, 0}, {FLAG, 112}, {GAP, 148, 32}, {FLAG, 190}, {WALL, 240},
           {JET, 248, 16, 90}, {FLAG, 272}, {GAP, 308, 32}, {FLAG, 350}, {WALL, 400}, {JET, 408, 16, 200}, {FLAG, 432}},
          {{FLAG, 10}, {GAP, 70, 32}, {FLAG, 112}, {WALL, 160}, {JET, 168, 16, 180}, {FLAG, 192}, {GAP, 228, 32},
           {FLAG, 270}, {WALL, 320}, {JET, 328, 16, 60}, {FLAG, 352}, {GAP, 388, 32}, {FLAG, 430}}}},
        {"4 YOU FIRST", 450,
         {{{FLAG, 10}, {PLATE, 60, 12}, {WALL, 72}, {STEEL, 110, 0, 0}, {FLAG, 118}, {GAP, 154, 32}, {FLAG, 196},
           {PLATE, 240, 12}, {WALL, 252}, {STEEL, 290, 0, 1}, {FLAG, 298}, {GAP, 334, 32}, {FLAG, 376}},
          {{FLAG, 10}, {STEEL, 80, 0, 0}, {FLAG, 88}, {GAP, 124, 32}, {FLAG, 166}, {PLATE, 210, 12}, {WALL, 222},
           {STEEL, 260, 0, 1}, {FLAG, 268}, {GAP, 304, 32}, {FLAG, 346}, {PLATE, 386, 12}, {WALL, 398}}}},
        {"5 TOGETHER", 450,
         {{{FLAG, 10}, {GAP, 60, 64}, {WALL, 94}, {FLAG, 134}, {SYNC, 230}, {FLAG, 236}, {GAP, 280, 110},
           {WALL, 318}, {WALL, 356}, {FLAG, 400}},
          {{FLAG, 10}, {GAP, 140, 64}, {WALL, 174}, {FLAG, 212}, {SYNC, 230}, {FLAG, 236}, {GAP, 280, 110},
           {WALL, 318}, {WALL, 366}, {FLAG, 400}}}},
    };
}

enum Stop : uint8_t { WALKING, AT_EDGE, AT_WALL, AT_STEEL, AT_SYNC, FALLEN, WAITING, DONE };

struct Runner {
    int x = 0;          // 1/100 px
    int flag = 0;       // px
    Stop stop = WALKING;
    int t = 0;          // ticks left until the respawn
    int dark = 1000;    // ticks since the light went out (0 = lit)
    bool lit = false;
    int steel = -1;     // index of the steel door it waits at
    int falls = 0, idle_falls = 0, returns = 0, here = 0;  // here = falls since the last new flag
    int px() const { return x / 100; }
};

struct World {
    const Section *s = nullptr;
    Runner r[2];
    uint32_t tick = 0;

    void begin(const Section &sec) { s = &sec; r[0] = r[1] = Runner(); tick = 0; }
    bool done() const { return r[0].stop == DONE && r[1].stop == DONE; }
    bool bridge(int p) const { return r[p].lit || r[p].dark < kGrace; }
    // Ticks into the steam cycle; below kJetOn the steam is out.
    int jetAt(int p, const Obj &o) const {
        return (int)((tick + o.a) % (kJetOn + (r[p].here >= kAssistFalls ? kJetOffAssist : kJetOff)));
    }
    const Obj *plate(int p, int n) const {
        for (const Obj &o : s->side[p]) if (o.k == PLATE && n-- == 0) return &o;
        return nullptr;
    }
    bool pressed(int p, int n) const {
        const Obj *o = plate(p, n);
        return o && r[p].stop != FALLEN && r[p].px() >= o->x && r[p].px() <= o->x + o->w;
    }
    // hold[p]: the player on side p holds A. It lights the OTHER side only.
    void step(const bool hold[2]) {
        for (int p = 0; p < 2; ++p) {
            const bool on = hold[p ^ 1];
            if (on != r[p].lit) r[p].idle_falls = 0;
            r[p].lit = on;
            r[p].dark = on ? 0 : r[p].dark + 1;
        }
        for (int p = 0; p < 2; ++p) move(p);
        unjam();
        ++tick;
    }

private:
    void fall(Runner &q) { q.stop = FALLEN; q.t = kRespawn; ++q.falls; ++q.idle_falls; ++q.here; }
    void move(int p) {
        Runner &q = r[p];
        if (q.stop == DONE) return;
        if (q.stop == FALLEN) {
            if (--q.t > 0) return;
            q.x = q.flag * 100;
            q.stop = q.idle_falls >= kIdleFalls ? WAITING : WALKING;
            return;
        }
        if (q.stop == WAITING) {  // nobody helps: no endless retries, one key press goes on
            if (q.idle_falls) return;
        }
        q.stop = WALKING;
        q.steel = -1;
        const int front = q.x + kBody * 100, next = front + kSpeed;
        for (int i = 0; i < (int)s->side[p].size(); ++i) {
            const Obj &o = s->side[p][i];
            const int ox = o.x * 100;
            if (o.k == GAP && o.a && !bridge(p) && front < ox && next >= ox) q.stop = AT_EDGE;
            if (o.k == WALL && q.lit && front < ox && next >= ox) q.stop = AT_WALL;
            if (o.k == STEEL && front < ox && next >= ox && !pressed(p ^ 1, o.a)) q.stop = AT_STEEL, q.steel = i;
            if (o.k == SYNC && front < ox && next >= ox && r[p ^ 1].x + kBody * 100 + kSpeed < ox) q.stop = AT_SYNC;
        }
        if (q.stop == WALKING) q.x += kSpeed;
        for (const Obj &o : s->side[p]) {
            const int ox = o.x * 100, oe = (o.x + o.w) * 100;
            if (o.k == FLAG && q.x >= ox && o.x > q.flag) q.flag = o.x, q.here = 0;
            if (o.k == GAP && q.x >= ox && q.x < oe && !bridge(p)) return fall(q);
            if (o.k == JET && q.x >= ox && q.x < oe && jetAt(p, o) < kJetOn) return fall(q);
        }
        if (q.x >= s->length * 100) q.x = s->length * 100, q.stop = DONE;
    }
    // A left the plate too early, B stands at the steel door it opened and A cannot go on either:
    // the tether pulls A back to the flag before that plate.
    void unjam() {
        for (int b = 0; b < 2; ++b) {
            Runner &A = r[b ^ 1], &B = r[b];
            if (B.stop != AT_STEEL) continue;
            const Obj *o = plate(b ^ 1, s->side[b][B.steel].a);
            if (A.px() <= o->x + o->w || (A.stop != AT_STEEL && A.stop != AT_SYNC && A.stop != DONE)) continue;
            int f = 0;
            for (const Obj &g : s->side[b ^ 1]) if (g.k == FLAG && g.x <= o->x && g.x > f) f = g.x;
            A.x = f * 100, A.flag = f, A.stop = WALKING, ++A.returns;
            return;
        }
    }
};

// What the runner's owner would call out: should the partner hold now? Looks only at what is
// on the owner's own screen, plus "have you passed my steel door yet".
struct Caller {
    bool go = false;       // steam: the order to let go was given
    bool blink = false;    // set for one call: "let go for a moment"
    uint32_t next_blink = 0;
    bool want(const World &w, int p) {
        const Runner &q = w.r[p];
        const auto &side = w.s->side[p];
        const int front = q.px() + kBody;
        blink = false;
        if (q.stop == FALLEN || q.stop == WAITING) { go = false; return (w.tick / 60) % 2; }
        bool in_gap = false;
        for (const Obj &o : side) if (o.k == GAP && q.px() >= o.x - kBody && q.px() < o.x + o.w) in_gap = true;
        if (in_gap) {
            if (q.stop == AT_WALL && w.tick >= next_blink) blink = true, next_blink = w.tick + 250;
            return true;
        }
        int plates = 0;
        for (size_t i = 0; i < side.size(); ++i) {
            const Obj &o = side[i];
            if (o.k == PLATE) ++plates;
            if (o.k == GAP && o.x >= front) return o.x - front < 94;
            if (o.k != WALL || o.x <= front) { if (o.k == WALL) go = false; continue; }
            const bool jet = i + 1 < side.size() && side[i + 1].k == JET;
            const bool park = i > 0 && side[i - 1].k == PLATE;
            if (!jet && !park) return false;
            if (o.x - front > 40) return false;
            if (jet) {  // call "go" when the steam has just stopped
                const int t = w.jetAt(p, side[i + 1]);
                if (q.stop == AT_WALL && t >= kJetOn && t < kJetOn + 20) go = true;
                return !go;
            }
            for (const Obj &d : w.s->side[p ^ 1])
                if (d.k == STEEL && d.a == plates - 1) return w.r[p ^ 1].px() <= d.x;  // until you are through
            return false;
        }
        return false;
    }
};

}  // namespace ch1
