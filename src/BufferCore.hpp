// Pure buffer logic, no game code here (tested by test/core_test.cpp).
// A jump click made too early is not dropped: its release is held back until
// the game uses the click (landing or orb) or the window runs out.
#pragma once
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <deque>
#include <string>
#include <string_view>

namespace tb {

// Same order as the game's IconType.
enum Mode : int { Cube, Ship, Ball, Ufo, Wave, Robot, Spider, Swing, ModeCount };

constexpr double TICKS_PER_SECOND = 240.0;
constexpr int MAX_WINDOW = 30; // ticks (1 tick = 1/240 s)
constexpr std::array<int, ModeCount> DEFAULT_WINDOW = { 10, 0, 10, 10, 0, 10, 10, 10 };

// Modes whose click acts when the player is standing on something.
inline bool usesGround(int mode) {
    return mode == Cube || mode == Ball || mode == Robot || mode == Spider;
}

struct Snapshot {
    int mode = Cube;
    bool onGround = false;
    bool touchingOrb = false;
    bool canAct() const { return touchingOrb || (usesGround(mode) && onGround); }
};

struct Event {
    bool rescued;  // false: the window ran out
    int mode;
    int ticks;     // rescued: how early the click was
    double time;   // level time in seconds
};

using Bins = std::array<int, MAX_WINDOW>; // bins[i]: chance came i+1 ticks after the click

class Core {
public:
    std::array<int, ModeCount> window = DEFAULT_WINDOW;
    std::array<Bins, ModeCount> histogram{};
    std::deque<Event> log;
    int rescued = 0, expired = 0, attemptRescued = 0;

    // Jump pressed. flush() this channel first. targets: bit 0 = P1, bit 1 = P2.
    void press(int ch, double now, int targets, Snapshot const* players) {
        auto& c = m_channels[ch];
        c = {};
        c.down = true;
        c.pressTick = now;
        for (int p = 0; p < 2; ++p) {
            if (!(targets & (1 << p))) continue;
            auto const& s = players[p];
            m_probes[p].active = false;
            if (window[s.mode] <= 0 || s.canAct()) continue;
            c.waiting |= 1 << p;
            m_probes[p] = { true, s.mode, now };
        }
    }

    // Jump released. true: send it to the game now. false: it is being held.
    bool release(int ch, double now, Snapshot const* players) {
        auto& c = m_channels[ch];
        if (!c.down) return true;
        c.down = false;
        int widest = 0;
        for (int p = 0; p < 2; ++p) {
            if (c.waiting & (1 << p)) widest = (std::max)(widest, window[players[p].mode]);
        }
        if (widest <= 0 || now > c.pressTick + widest + EPS) {
            c.waiting = 0;
            return true;
        }
        c.pending = true;
        c.releaseAt = c.pressTick + widest;
        c.tapLength = now - c.pressTick;
        return false;
    }

    // The player's click took effect (jump, flip or orb). true: it saved a held click.
    bool used(int player, double now, int mode) {
        bool saved = false;
        int bit = 1 << player;
        record(player, now);
        for (auto& c : m_channels) {
            if (!(c.waiting & bit)) continue;
            c.waiting &= ~bit;
            if (!c.pending) continue; // still physically held: the game did it alone
            saved = true;
            ++rescued;
            ++attemptRescued;
            push({ true, mode, clampTicks(now - c.pressTick), now / 240.0 });
            // Robot jump height depends on hold time, so keep the tap length.
            if (!c.waiting) c.releaseAt = now + (mode == Robot ? (std::max)(c.tapLength - 1.0, 0.0) : 0.0);
        }
        return saved;
    }

    // Once per player per tick, before it moves: when did an early click get its chance?
    void observe(int player, double now, Snapshot const& s) {
        auto& probe = m_probes[player];
        if (!probe.active) return;
        if (now - probe.start > MAX_WINDOW || s.mode != probe.mode) {
            probe.active = false;
        } else if (s.canAct()) {
            record(player, now);
        }
    }

    // Once per tick, before the players move. true: send the held release now.
    bool tick(int ch, double now, Snapshot const* players) {
        auto& c = m_channels[ch];
        if (!c.pending) return false;
        if (c.waiting) {
            for (int p = 0; p < 2; ++p) {
                // e.g. went through a ship portal while the click was held
                if ((c.waiting & (1 << p)) && window[players[p].mode] <= 0) c.waiting &= ~(1 << p);
            }
            if (!c.waiting) c.releaseAt = now - 1.0;
        }
        if (now <= c.releaseAt + EPS && now >= c.pressTick) return false;
        if (c.waiting) {
            int mode = players[(c.waiting & 1) ? 0 : 1].mode;
            ++expired;
            push({ false, mode, clampTicks(c.releaseAt - c.pressTick), now / 240.0 });
        }
        c.pending = false;
        c.waiting = 0;
        return true;
    }

    // true: a release was being held, send it now (death, reset, new press, off).
    bool flush(int ch) {
        auto& c = m_channels[ch];
        bool held = c.pending;
        c.pending = false;
        c.waiting = 0;
        return held;
    }

    void newAttempt() {
        m_channels = {};
        m_probes = {};
        attemptRescued = 0;
    }

    void clearData() {
        histogram = {};
        log.clear();
        rescued = expired = attemptRescued = 0;
    }

    int samples(int mode) const {
        int n = 0;
        for (int v : histogram[mode]) n += v;
        return n;
    }

    // Percentage of early clicks that the current window would save.
    int fitPercent(int mode) const {
        int total = samples(mode), inside = 0;
        for (int i = 0; i < window[mode] && i < MAX_WINDOW; ++i) inside += histogram[mode][i];
        return total ? inside * 100 / total : 0;
    }

    // Smallest window that covers 80% of early clicks, 0 with fewer than 10 samples.
    int suggest(int mode) const {
        int total = samples(mode), sum = 0;
        if (total < 10) return 0;
        for (int i = 0; i < MAX_WINDOW; ++i) {
            sum += histogram[mode][i];
            if (sum * 100 >= total * 80) return i + 1;
        }
        return MAX_WINDOW;
    }

private:
    static constexpr double EPS = 0.01;

    struct Channel {
        bool down = false, pending = false;
        int waiting = 0; // players that have not used the click yet
        double pressTick = 0, releaseAt = 0, tapLength = 0;
    };
    struct Probe {
        bool active = false;
        int mode = 0;
        double start = 0;
    };

    std::array<Channel, 2> m_channels{};
    std::array<Probe, 2> m_probes{};

    static int clampTicks(double t) {
        return std::clamp(static_cast<int>(std::lround(t)), 1, MAX_WINDOW);
    }
    void record(int player, double now) {
        auto& probe = m_probes[player];
        if (!probe.active) return;
        probe.active = false;
        ++histogram[probe.mode][clampTicks(now - probe.start) - 1];
    }
    void push(Event e) {
        log.push_front(e);
        if (log.size() > 12) log.pop_back();
    }
};

// ---- text formats ----

// Reads up to n integers separated by 'sep'. Returns how many were read.
inline int parseInts(std::string_view text, char sep, int* out, int n) {
    int count = 0;
    char const* at = text.data();
    char const* end = at + text.size();
    while (count < n && at < end) {
        auto [next, error] = std::from_chars(at, end, out[count]);
        if (error != std::errc()) break;
        ++count;
        if (next == end || *next != sep) break;
        at = next + 1;
    }
    return count;
}

inline std::string binsToText(Bins const& bins) {
    std::string out;
    for (int i = 0; i < MAX_WINDOW; ++i) out += (i ? "," : "") + std::to_string(bins[i]);
    return out;
}

inline Bins binsFromText(std::string_view text) {
    Bins bins{};
    parseInts(text, ',', bins.data(), MAX_WINDOW);
    for (int& v : bins) v = (std::max)(v, 0);
    return bins;
}

inline std::string profileCode(Core const& core) {
    std::string out = "TB1-";
    for (int m = 0; m < ModeCount; ++m) out += (m ? "." : "") + std::to_string(core.window[m]);
    return out;
}

inline bool applyProfileCode(Core& core, std::string_view code) {
    auto start = code.find("TB1-");
    if (start == std::string_view::npos) return false;
    int values[ModeCount] = {};
    if (parseInts(code.substr(start + 4), '.', values, ModeCount) != ModeCount) return false;
    for (int m = 0; m < ModeCount; ++m) core.window[m] = std::clamp(values[m], 0, MAX_WINDOW);
    return true;
}

} // namespace tb
