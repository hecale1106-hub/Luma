// Toy game loop that calls the core in the same order as the hooks do.
#include <cstdio>
#include <cstdlib>
#include "../src/BufferCore.hpp"
using namespace tb;
static int fails = 0, checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) { ++fails; std::printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

struct Game {
    Core core;
    Snapshot p[2];
    bool gameHeld[2] = {false, false};
    int jumps[2] = {0, 0}, orbs = 0;
    double now = 0;
    int landAt[2] = {-1, -1}, orbAt = -1, players = 1;
    int step = 0;
    void press(int ch = 0, int targets = 1) {
        if (core.flush(ch)) gameHeld[ch] = false;
        core.press(ch, now, targets, p);
        gameHeld[ch] = true;
    }
    void release(int ch = 0) { if (core.release(ch, now, p)) gameHeld[ch] = false; }
    void run(int ticks) {
        while (ticks--) {
            ++step; ++now;
            for (int ch = 0; ch < 2; ++ch) if (core.tick(ch, now, p)) gameHeld[ch] = false;
            for (int i = 0; i < players; ++i) {
                core.observe(i, now, p[i]);
                bool wasGround = p[i].onGround;
                bool held = gameHeld[players == 1 ? 0 : i] || (players == 2 && gameHeld[0]);
                if (usesGround(p[i].mode) && wasGround && held) { // the game jumps
                    p[i].onGround = false; ++jumps[i];
                    core.used(i, now, p[i].mode);
                }
                // collisions happen after the movement
                if (step == landAt[i]) p[i].onGround = true;
                if (i == 0 && step == orbAt) {
                    p[0].touchingOrb = true;
                    if (gameHeld[0]) { ++orbs; core.used(0, now, p[0].mode); }
                } else if (i == 0) p[0].touchingOrb = false;
            }
        }
    }
};

int main() {
    { Game g; g.landAt[0] = 3; g.press(); g.release(); CHECK(g.gameHeld[0]); g.run(10);
      CHECK(g.jumps[0] == 1); CHECK(!g.gameHeld[0]); CHECK(g.core.rescued == 1); CHECK(g.core.expired == 0); }
    { Game g; g.landAt[0] = 20; g.press(); g.release(); g.run(6); CHECK(g.gameHeld[0]); g.run(1);
      CHECK(g.gameHeld[0]); g.run(4); CHECK(!g.gameHeld[0]); g.run(26); CHECK(g.jumps[0] == 0); CHECK(g.core.expired == 1);
      CHECK(g.core.samples(Cube) == 1); CHECK(g.core.histogram[Cube][20] == 1); } // missed, but measured
    { Game g; g.orbAt = 4; g.press(); g.release(); g.run(10); CHECK(g.orbs == 1); CHECK(!g.gameHeld[0]); CHECK(g.core.rescued == 1); }
    { Game g; g.p[0].onGround = true; g.press(); g.release(); CHECK(!g.gameHeld[0]); g.run(10); CHECK(g.core.rescued == 0); } // on ground: untouched
    { Game g; g.core.window[Cube] = 0; g.landAt[0] = 2; g.press(); g.release(); CHECK(!g.gameHeld[0]); g.run(5); CHECK(g.jumps[0] == 0); }
    { Game g; g.p[0].mode = Wave; g.press(); g.release(); CHECK(!g.gameHeld[0]); } // wave off by default
    { Game g; g.press(); g.run(10); g.release(); CHECK(g.gameHeld[0]); g.run(1); CHECK(!g.gameHeld[0]); } // long hold: released on next game tick
    { Game g; g.press(); g.release(); g.press(); CHECK(g.gameHeld[0]); g.release(); g.run(20); CHECK(!g.gameHeld[0]); CHECK(g.core.expired == 1); }
    { Game g; g.press(); g.release(); CHECK(g.core.flush(0)); CHECK(!g.core.flush(0)); g.core.newAttempt(); CHECK(g.core.release(0, 50, g.p)); }
    { Game g; g.p[0].mode = Robot; g.landAt[0] = 4; g.press(); g.run(2); g.release(); g.run(3);
      CHECK(g.jumps[0] == 1); CHECK(g.gameHeld[0]); g.run(2); CHECK(!g.gameHeld[0]); } // tap length kept
    { Game g; g.press(); g.release(); g.p[0].mode = Ship; g.run(1); CHECK(!g.gameHeld[0]); }
    { Game g; g.players = 2; g.landAt[0] = 2; g.landAt[1] = 5; g.press(0, 3); g.release(); g.run(3);
      CHECK(g.jumps[0] == 1); CHECK(g.gameHeld[0]); g.run(5); CHECK(g.jumps[1] == 1); CHECK(!g.gameHeld[0]); }
    { Core c; for (int i = 0; i < 10; ++i) c.histogram[Cube][i] = 1; c.window[Cube] = 5;
      CHECK(c.fitPercent(Cube) == 50); CHECK(c.suggest(Cube) == 8); CHECK(c.suggest(Ball) == 0);
      CHECK(binsFromText(binsToText(c.histogram[Cube])) == c.histogram[Cube]);
      Core d; CHECK(applyProfileCode(d, profileCode(c))); CHECK(d.window == c.window);
      CHECK(!applyProfileCode(d, "TB1-1.2")); CHECK(!applyProfileCode(d, "hola"));
      CHECK(applyProfileCode(d, "TB1-99.0.1.1.1.1.1.1")); CHECK(d.window[Cube] == MAX_WINDOW); }
    for (int who = 0; who < 2; ++who) for (int extra = 0; extra < 2; ++extra) {
        Game g; g.players = 2; g.core.window[Cube] = 5; g.landAt[who] = 4 + extra; g.press(0, 3); g.release(); g.run(12);
        CHECK(g.jumps[who] == (extra ? 0 : 1)); CHECK(!g.gameHeld[0]); }
    std::printf("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
