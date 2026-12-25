// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// Eight patterns of up to 32 steps. The window writes them while the audio reads them, one number at a time.
#include "Kit.h"
#include <atomic>
#include <cstdint>
#include <sstream>

namespace kb
{
struct Step                                          // packed into one number, so that nobody ever sees half of one
{
    int hit = 0;                                     // 0 nothing, 1 soft, 2 as it is, 3 accented
    int tune = 0;                                    // semitones, -24 to 24
    int rolls = 1;                                   // 1 to 4 hits in the time of one
    int chance = 4;                                  // of four
    std::uint32_t pack() const { return (std::uint32_t) (hit & 3) | (std::uint32_t) ((tune + 32) & 63) << 2 | (std::uint32_t) ((rolls - 1) & 3) << 8 | (std::uint32_t) ((chance - 1) & 3) << 10; }
    static Step unpack (std::uint32_t x) { return { (int) (x & 3), (int) (x >> 2 & 63) - 32, (int) (x >> 8 & 3) + 1, (int) (x >> 10 & 3) + 1 }; }
    bool plain() const { return tune == 0 && rolls == 1 && chance == 4; }
    bool operator== (const Step&) const = default;
};
inline constexpr std::uint32_t kEmpty = 32u << 2 | 3u << 10;

struct Patterns
{
    std::array<std::array<std::array<std::atomic<std::uint32_t>, kSteps>, kDrums>, kPatterns> steps; std::array<std::atomic<int>, kPatterns> length;
    Patterns() { for (int p = 0; p < kPatterns; ++p) clear (p); }
    void clear (int p) { for (auto& d : steps[(size_t) p]) for (auto& s : d) s = kEmpty; length[(size_t) p] = 16; }
    Step get (int p, int d, int s) const { return Step::unpack (steps[(size_t) p][(size_t) d][(size_t) s].load (std::memory_order_relaxed)); }
    void set (int p, int d, int s, const Step& x) { steps[(size_t) p][(size_t) d][(size_t) s].store (x.pack(), std::memory_order_relaxed); }

    // One line for each drum that plays: "bd X...x...X...o..." Then what is special about a step: "bd@4 +3 x2 50%"
    std::string text (int p) const
    {
        std::ostringstream o; const int n = length[(size_t) p]; o << "length " << n << "\n";
        for (int d = 0; d < kDrums; ++d)
        {
            bool any = false; std::string row; for (int s = 0; s < kSteps; ++s) { const auto x = get (p, d, s); any = any || x.hit > 0 || ! x.plain(); if (s < n || x.hit > 0) { while ((int) row.size() < s) row += '.'; row += ".oxX"[x.hit]; } }
            if (! any) continue; o << drum (d).id << " " << row << "\n";
            for (int s = 0; s < kSteps; ++s) if (const auto x = get (p, d, s); ! x.plain()) { o << drum (d).id << "@" << s + 1; if (x.tune != 0) o << (x.tune > 0 ? " +" : " ") << x.tune; if (x.rolls > 1) o << " x" << x.rolls; if (x.chance < 4) o << " " << x.chance * 25 << "%"; o << "\n"; }
        }
        return o.str();
    }
    void read (int p, const std::string& text2)
    {
        clear (p); std::istringstream in (text2); std::string line;
        while (std::getline (in, line))
        {
            std::istringstream l (line); std::string name, w; l >> name; if (name == "length") { int n = 16; l >> n; length[(size_t) p] = std::max (1, std::min ((int) kSteps, n)); continue; }
            const auto mark = name.find ('@'); int d = -1; for (int i = 0; i < kDrums; ++i) if (name.substr (0, mark) == drum (i).id) d = i; if (d < 0) continue;
            if (mark == std::string::npos) { l >> w; for (int s = 0; s < (int) w.size() && s < kSteps; ++s) { auto x = get (p, d, s); x.hit = w[(size_t) s] == 'X' ? 3 : w[(size_t) s] == 'x' ? 2 : w[(size_t) s] == 'o' ? 1 : 0; set (p, d, s, x); } continue; }
            const int s = std::atoi (name.c_str() + mark + 1) - 1; if (s < 0 || s >= kSteps) continue; auto x = get (p, d, s);
            while (l >> w) { if (w[0] == 'x') x.rolls = std::max (1, std::min (4, std::atoi (w.c_str() + 1))); else if (w.back() == '%') x.chance = std::max (1, std::min (4, std::atoi (w.c_str()) / 25)); else x.tune = std::max (-24, std::min (24, std::atoi (w.c_str()))); }
            set (p, d, s, x);
        }
    }
};
} // namespace kb
