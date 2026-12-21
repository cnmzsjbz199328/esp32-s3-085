// Checks the chapter 1 layout: solvable for slow and fast teams, no jam after random play,
// nothing happens without keys. Design check only; it says nothing about real hands.
#include <stdio.h>
#include <deque>
#include <random>
#include "level.h"
using namespace ch1;

// One player: does what the partner calls, `delay` ticks later (seeing + speaking + pressing).
struct Player {
    std::deque<std::pair<uint32_t, bool>> q;
    bool last = false, hold = false;
    void call(bool want, bool blink, uint32_t now, int delay, std::mt19937 &rng) {
        if (blink && last && q.empty()) {  // "let go for a moment": one gesture, 80..250 ms
            const uint32_t at = now + delay * (80 + rng() % 41) / 100;
            q.push_back({at, false});
            q.push_back({at + 8 + rng() % 18, true});
        } else if (want != last) {
            last = want;
            uint32_t at = now + delay * (80 + rng() % 41) / 100;
            if (!q.empty() && at <= q.back().first) at = q.back().first + 1;
            q.push_back({at, want});
        }
        while (!q.empty() && q.front().first <= now) hold = q.front().second, q.pop_front();
    }
};
struct Result { bool ok = false; double sec = 0; int falls = 0, returns = 0, press[2] = {}, held[2] = {}, quiet[2] = {}, matters[2] = {}, samples = 0; };

// Would the partner's next 0.6 s be different if this player did the opposite now?
static bool matters(const World &w, const bool hold[2], int p) {
    World a = w, b = w;
    bool ha[2] = {hold[0], hold[1]}, hb[2] = {hold[0], hold[1]};
    hb[p] = !hb[p];
    for (int i = 0; i < 60; ++i) a.step(ha), b.step(hb);
    return a.r[p ^ 1].x != b.r[p ^ 1].x || a.r[p ^ 1].stop != b.r[p ^ 1].stop;
}

static Result play(const Section &s, int delay, uint32_t seed, int random_ticks, int limit = 20000) {
    std::mt19937 rng(seed);
    World w; w.begin(s);
    Player pl[2]; Caller c[2]; bool hold[2] = {false, false}; int still[2] = {}; Result r;
    while (!w.done() && (int)w.tick < limit) {
        const bool old[2] = {hold[0], hold[1]};
        if ((int)w.tick < random_ticks) {
            for (int p = 0; p < 2; ++p) if (rng() % 60 == 0) hold[p] = !hold[p];
        } else {
            for (int p = 0; p < 2; ++p) {
                const bool want = c[p ^ 1].want(w, p ^ 1);
                pl[p].call(want, c[p ^ 1].blink, w.tick, delay, rng);
                hold[p] = pl[p].hold;
            }
        }
        for (int p = 0; p < 2; ++p) {
            if (hold[p] != old[p]) { if (hold[p]) ++r.press[p]; still[p] = 0; }
            if (++still[p] > r.quiet[p]) r.quiet[p] = still[p];
            r.held[p] += hold[p];
        }
        if (w.tick % 10 == 0) { ++r.samples; for (int p = 0; p < 2; ++p) r.matters[p] += matters(w, hold, p); }
        w.step(hold);
    }
    r.ok = w.done(); r.sec = w.tick / 100.0;
    r.falls = w.r[0].falls + w.r[1].falls; r.returns = w.r[0].returns + w.r[1].returns;
    return r;
}

int main() {
    const auto ch = chapter();
    int bad = 0;
    printf("delay = call to key, +-20%%; means of 200 games per row\n");
    for (int delay : {25, 80, 120, 160}) {
        double total = 0, falls = 0;
        printf("delay %.2f s\n", delay / 100.0);
        for (const Section &s : ch) {
            Result a; int ok = 0;
            for (int i = 0; i < 200; ++i) {
                Result r = play(s, delay, 1000 + i, 0);
                ok += r.ok; a.sec += r.sec / 200; a.falls += r.falls; a.returns += r.returns;
                for (int p = 0; p < 2; ++p) a.press[p] += r.press[p], a.held[p] += r.held[p], a.quiet[p] += r.quiet[p], a.matters[p] += r.matters[p];
                a.samples += r.samples;
            }
            bad += ok != 200; total += a.sec; falls += a.falls / 200.0;
            printf("  %-14s ok %3d/200  %5.1f s  falls %.2f  pulled back %.2f  presses %.1f/%.1f  held %2.0f%%/%2.0f%%  key matters %2.0f%%/%2.0f%%  longest without a key change %.1f/%.1f s\n",
                   s.name, ok, a.sec, a.falls / 200.0, a.returns / 200.0, a.press[0] / 200.0, a.press[1] / 200.0,
                   a.held[0] / 2.0 / a.sec / 100 , a.held[1] / 2.0 / a.sec / 100,
                   100.0 * a.matters[0] / a.samples, 100.0 * a.matters[1] / a.samples, a.quiet[0] / 20000.0, a.quiet[1] / 20000.0);
        }
        printf("  total %.0f s, %.2f falls\n", total, falls);
    }
    printf("random keys for 40 s, then a 0.8 s team (500 games per section)\n");
    for (const Section &s : ch) {
        int ok = 0; double worst = 0; int ret = 0;
        for (int i = 0; i < 500; ++i) { Result r = play(s, 80, 5000 + i, 4000); ok += r.ok; ret += r.returns; if (r.sec > worst) worst = r.sec; }
        bad += ok != 500;
        printf("  %-14s finished %d/500, slowest %.0f s, pulled back %d times\n", s.name, ok, worst, ret);
    }
    printf("no keys / keys always held for 5 min\n");
    for (const Section &s : ch)
        for (int mode = 0; mode < 2; ++mode) {
            World w; w.begin(s); const bool h[2] = {mode == 1, mode == 1};
            while (!w.done() && w.tick < 30000) w.step(h);
            printf("  %-14s %s: %s, falls %d/%d\n", s.name, mode ? "held" : "none", w.done() ? "FINISHED" : "stuck", w.r[0].falls, w.r[1].falls);
            bad += w.done() && !(mode && &s == &ch[0]);  // section 1 teaches "hold": holding on is enough there
        }
    printf("%s\n", bad ? "FAILED" : "all checks passed");
    return bad != 0;
}
