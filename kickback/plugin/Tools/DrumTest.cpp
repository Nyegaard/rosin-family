// SPDX-License-Identifier: AGPL-3.0-or-later
// The drums without a window: what each one plays, how long, and what it costs. "all", or the names of some drums; "wav <folder>" also writes them down.
#include "../Source/Kits.h"
#include "../Source/Engine.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <memory>
using namespace kb;
static bool bad = false;
static void check (bool good, const char* what, const std::string& more = {}) { std::printf ("%s %s%s\n", good ? "ok  " : "FAIL", what, more.empty() ? "" : (": " + more).c_str()); bad = bad || ! good; }
static void wav (const std::string& file, const std::vector<float>& L, const std::vector<float>& R, int rate)
{
    std::ofstream o (file, std::ios::binary); const auto put = [&] (std::uint32_t v, int bytes) { for (int i = 0; i < bytes; ++i) o.put ((char) (v >> (8 * i))); }; const auto bytes = (std::uint32_t) L.size() * 6;
    o << "RIFF"; put (36 + bytes, 4); o << "WAVEfmt "; put (16, 4); put (1, 2); put (2, 2); put ((std::uint32_t) rate, 4); put ((std::uint32_t) rate * 6, 4); put (6, 2); put (24, 2); o << "data"; put (bytes, 4);
    for (size_t i = 0; i < L.size(); ++i) for (float x : { L[i], R[i] }) { const int v = (int) std::lround (std::max (-1.f, std::min (1.f, x)) * 8388607); put ((std::uint32_t) v, 3); }
}
struct Rig
{
    Engine e; Values v = defaults(); double sr = 48000;
    Rig() { v[Room] = 0; for (int i = 0; i < kDrums; ++i) v[(size_t) at (i, Pan)] = 0; e.alone = true; }
    bool start() { bool good = true; e.prepare (sr, v); for (int i = 0; i < kDrums; ++i) good = build (i) && good; return good; }
    std::vector<Wire> wires; std::array<std::string, kDrums> which;      // whose circuit each drum has: "@606"
    bool build (int i, const std::string& edits = {}) { spice::V k[spice::kVars]; Engine::knobs (v, i, k); std::string why; auto b = Board::make (deckText (i, which[(size_t) i]), edits, i, e.step (v), Engine::world (v), k, wires, &why); if (b == nullptr) { check (false, drum (i).name, why); return false; } e.insert (std::move (b)); return true; }
    void play (double seconds, std::vector<float>& L, std::vector<float>& R, Clock c = {}, bool seq = false) { const int n = (int) (seconds * sr), from = (int) L.size(); L.resize ((size_t) (from + n)); R.resize ((size_t) (from + n)); for (int i = 0; i < n;) { const int m = std::min (512, n - i); e.render (&L[(size_t) (from + i)], &R[(size_t) (from + i)], m, v, c, seq); c.beat += m * c.bpm / 60 / sr; i += m; } }
};
static double pitchOf (const std::vector<float>& x, double sr, int from, int to) { double first = -1, last = -1; int waves = 0; for (int i = std::max (1, from); i < to && i < (int) x.size(); ++i) if (x[(size_t) i - 1] < 0 && x[(size_t) i] >= 0) { const double at = i - x[(size_t) i] / (x[(size_t) i] - x[(size_t) i - 1]); if (first < 0) first = at; else ++waves; last = at; } return waves > 0 ? waves * sr / (last - first) : 0; }

// every joint's voltage before, during and after a hit
static void nodes (int d, float velocity, const std::string& machine)
{
    const auto made = std::make_unique<Rig>(); auto& r = *made; r.which[(size_t) d] = machine; r.start(); r.e.chosen = d; std::vector<float> L, R; r.play (0.05, L, R); const auto& c = *r.e.circuit (d); std::vector<std::vector<std::pair<float, float>>> seen; const double at[] { 0.02, 0.022, 0.03, 0.05, 0.1, 0.3 }; r.e.hit (d, 0, 0, 0); r.play (0.021, L, R);
    for (double t : at) { if (seen.size() == 1) r.e.hit (d, velocity, 0, 0); r.play (t, L, R); seen.emplace_back(); for (int s = 0; s < c.slots; ++s) seen.back().push_back ({ r.e.seen.lo[s].load(), r.e.seen.hi[s].load() }); }
    for (size_t n = 1; n < c.deck.nodes.size(); ++n) { const int s = c.slot[n]; std::printf ("%-6s", c.deck.nodes[n].c_str()); for (const auto& x : seen) std::printf ("  %8.3f..%-8.3f", x[(size_t) s].first, x[(size_t) s].second); std::printf ("\n"); }
}

// whole kits: loudness, the highest peak, and how much of one core they take. "kits", or the numbers of some; "wav <folder>" as well
static void kitTest (int i, const std::string& folder, bool each)
{
    const auto made = std::make_unique<Rig>(); auto& r = *made; r.e.alone = std::getenv ("HANDS") == nullptr; const auto& k = kits()[(size_t) i]; r.v = valuesOf (i); r.v[Volume] = each ? r.v[Volume] : 0; r.wires = readWires (k.wires); for (const auto& [id, c] : k.circuits) for (int d = 0; d < kDrums; ++d) if (std::string (id) == drum (d).id) r.which[(size_t) d] = "@" + std::string (c); bool good = r.start(); for (const auto& [id, text] : k.solder) for (int d = 0; d < kDrums; ++d) if (std::string (id) == drum (d).id) good = r.build (d, text) && good; for (const auto& w : r.wires) { r.e.wires[w.a] |= 1u << w.b; r.e.wires[w.b] |= 1u << w.a; }
    if (const int p = (int) r.v[PedalP]; p > 0) { spice::V kn[spice::kVars]; Engine::pedalKnobs (r.v, kn); std::string why; auto b = Board::make (pedalText (p), "", 0, r.e.step (r.v), Engine::world (r.v), kn, {}, &why); check (b != nullptr, "pedal", why); r.e.insertPedal (std::move (b), p); }
    std::string line; std::vector<float> all[2]; for (int p = 0; p < (int) k.patterns.size(); ++p)
    {
        r.e.patterns.read (p, k.patterns[(size_t) p]); r.v[PatternP] = (float) p; Clock c; c.bpm = r.v[Tempo]; c.running = true; const double beats = std::max (16, r.e.patterns.length[(size_t) p].load()) / 4 * 2, s = beats * 60 / c.bpm; std::vector<float> L, R; const auto t0 = std::chrono::steady_clock::now(); double worst = 0; const int blocks = (int) (s * 48000 / 512);
        for (int b = 0; b < blocks; ++b) { const auto a = std::chrono::steady_clock::now(); r.play (512 / 48000.0, L, R, c, true); c.beat += 512 * c.bpm / 60 / 48000; worst = std::max (worst, std::chrono::duration<double> (std::chrono::steady_clock::now() - a).count() * 48000 / 512); }
        const double took = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() * 48000 / (double) L.size(); double e = 0; float peak = 0; for (size_t q = 0; q < L.size(); ++q) { e += 0.5 * (L[q] * L[q] + R[q] * R[q]); peak = std::max (peak, std::max (std::abs (L[q]), std::abs (R[q]))); }
        // as loud as its loudest 400 milliseconds, which is nearer to what one hears than the average
        double most = 0; for (size_t q = 0; q + 19200 < L.size(); q += 4800) { double x = 0; for (size_t z = q; z < q + 19200; ++z) x += 0.5 * (L[z] * L[z] + R[z] * R[z]); most = std::max (most, x / 19200); }
        char t[220]; std::snprintf (t, sizeof t, "  %c: %5.1f dB, %5.1f at most, peak %.2f, cpu %3.0f%% (%3.0f)", 'A' + p, 10 * std::log10 (e / (double) L.size() + 1e-12), 10 * std::log10 (most + 1e-12), peak, 100 * took, 100 * worst); line += t; all[0].insert (all[0].end(), L.begin(), L.end()); all[1].insert (all[1].end(), R.begin(), R.end());
    }
    std::printf ("%s %2d %-20s smoke %d%s\n", good && r.e.seen.smoke == 0 ? "ok  " : "FAIL", i, k.name, r.e.seen.smoke.load(), line.c_str()); bad = bad || ! good || r.e.seen.smoke > 0; if (! folder.empty()) wav (folder + "/kit" + std::to_string (i) + ".wav", all[0], all[1], 48000);
}

// how loud each drum is for a string of voltages
static void sweep()
{
    const auto made = std::make_unique<Rig>(); auto& r = *made; r.start(); const float volts[] { 1.f, 1.5f, 2.f, 2.5f, 3.f, 3.6f, 4.5f, 5.5f, 8.f, 11.f, 14.f }; std::printf ("%-12s", "volts"); for (float v : volts) std::printf ("%7.1f", v); std::printf ("\n");
    for (int d = 0; d < kDrums; ++d) { std::printf ("%-12s", drum (d).name); for (float v : volts) { std::vector<float> L, R; r.play (0.05, L, R); L.clear(); r.e.push (d, v, 1, 0, 0); r.play (0.3, L, R); double e = 0; for (float x : L) e += x * x; std::printf ("%7.1f", 10 * std::log10 (e / (double) L.size() + 1e-12)); r.e.silence(); r.play (0.3, L, R); } std::printf ("\n"); }
}
// what a wire between two drums changes: "join bd.bt:sd.w5:47k"
static void join (std::string text)
{
    for (auto& ch : text) if (ch == ':') ch = ' '; const auto w = readWires (text); if (w.empty()) { std::printf ("%s?\n", text.c_str()); return; } std::printf ("%-24s", text.c_str());
    for (int d : { w[0].a, w[0].b }) for (float volts : { 5.5f, 12.f })
    {
        std::vector<float> got[2]; for (int with = 0; with < 2; ++with) { const auto made = std::make_unique<Rig>(); auto& r = *made; r.v[(size_t) at (w[0].a, Level)] = r.v[(size_t) at (w[0].b, Level)] = 0.7f; if (with) { r.wires = w; r.e.wires[w[0].a] = 1u << w[0].b; r.e.wires[w[0].b] = 1u << w[0].a; } if (! r.start()) return; std::vector<float> L, R; r.play (0.1, L, R); L.clear(); R.clear(); r.e.push (d, volts, 1, 0, 0); r.play (0.6, L, R); got[with] = L; if (r.e.seen.smoke > 0) std::printf (" SMOKE"); }
        double a = 0, b = 0, c = 0; for (size_t i = 0; i < got[0].size(); ++i) { a += got[0][i] * got[0][i]; b += got[1][i] * got[1][i]; c += std::pow (got[1][i] - got[0][i], 2.0); } float peak = 0; for (float x : got[1]) peak = std::max (peak, std::abs (x)); std::printf ("  %s %4.1f V: change %6.1f dB, level %+5.1f, peak %.2f", drum (d).id, volts, 10 * std::log10 (c / a + 1e-12), 10 * std::log10 (b / a), peak);
    }
    std::printf ("\n");
}
// what must hold on every computer: "drums", and "kits1" to "kits4" for a quarter of the kits each. For the checks GitHub makes
static void eachDrum()
{
    static const float pitch[kDrums] { 50, 0, 90, 140, 190, 0, 0, 0, 0, 0, 815, 199, 287, 419, 2541, 0 }, size[kDrums] { .322f, .332f, .233f, .240f, .246f, .283f, .258f, .227f, .164f, .182f, .256f, .195f, .192f, .202f, .199f, .250f };
    const auto made = std::make_unique<Rig>(); auto& r = *made; if (! r.start()) return; for (int d = 0; d < kDrums; ++d)
    {
        std::vector<float> L, R; r.play (0.05, L, R); r.e.hit (d, 0.66f, 0, 0); L.clear(); R.clear(); while (L.size() < 5 * 48000) { r.play (0.02, L, R); if (! r.e.sounding()) break; }
        float peak = 0; bool real = true; for (float x : L) { peak = std::max (peak, std::abs (x)); real = real && std::isfinite (x); } size_t last = 0; for (size_t i = 0; i < L.size(); ++i) if (std::abs (L[i]) > peak * 0.1f) last = i; const double hz = pitchOf (L, 48000, (int) (last * 0.3), (int) std::min (9600.0, last * 1.6)), off = 20 * std::log10 (peak / size[d] + 1e-9);
        char t[160]; std::snprintf (t, sizeof t, "%.1f Hz, %+.1f dB from what it was, quiet after %.2f s, burnt out %d", hz, off, (double) L.size() / 48000, r.e.seen.smoke.load()); check (real && ! r.e.sounding() && r.e.seen.smoke == 0 && std::abs (off) < (drum (d).metal ? 5 : 3) && (pitch[d] == 0 || std::abs (hz / pitch[d] - 1) < 0.03), drum (d).name, t);
    }
}
// the circuits a drum can have instead: as loud as the TR-808's (halfway between as high and as loud), in tune, and well behaved with every knob at either end. "others1" to "others6" are a sixth each
static void others (int part)
{
    struct Known { const char* plan; float hz, peak; }; static const Known known[] { { "bd6", 60, .41f }, { "sd6", 0, .32f }, { "lt6", 132, .22f }, { "ht6", 196, .24f }, { "ch6", 0, .20f }, { "oh6", 0, .17f }, { "cy6", 0, .20f }, { "bd9", 52, .37f }, { "sd9", 0, .34f }, { "lt9", 0, .25f }, { "mt9", 0, .26f }, { "ht9", 0, .28f }, { "rs9", 0, .19f }, { "cp9", 0, .44f }, { "bd1", 50, .40f }, { "sd1", 0, .33f }, { "cp1", 0, .41f }, { "ch1", 0, .15f }, { "oh1", 0, .14f }, { "cy1", 0, .24f },
        { "bd7", 64, .33f }, { "sd7", 0, .30f }, { "rs7", 1119, .30f }, { "cp7", 0, .24f }, { "ch7", 0, .15f }, { "oh7", 0, .16f }, { "cy7", 0, .17f }, { "cb7", 0, .31f }, { "lc7", 141, .22f }, { "mc7", 216, .20f }, { "hc7", 356, .22f }, { "cl7", 2339, .22f }, { "ma7", 0, .25f }, { "bd8", 64, .41f }, { "sd8", 0, .27f }, { "rs8", 1483, .33f }, { "cp8", 0, .25f }, { "ch8", 0, .15f }, { "oh8", 0, .15f }, { "cy8", 0, .20f }, { "cb8", 0, .22f }, { "lc8", 207, .21f }, { "mc8", 389, .25f }, { "hc8", 644, .26f }, { "cl8", 2343, .23f }, { "ma8", 0, .28f }, { "ohg", 0, .18f }, { "bd5", 81, .30f }, { "sd5", 0, .29f }, { "mt5", 120, .22f }, { "rs5", 1215, .21f }, { "ch5", 0, .17f }, { "oh5", 0, .19f }, { "cy5", 0, .17f }, { "mc5", 204, .21f }, { "hc5", 308, .24f }, { "cl5", 1454, .22f },
        { "bds", 67, .32f }, { "sds", 0, .24f }, { "mts", 147, .24f }, { "hts", 221, .27f }, { "rss", 1216, .21f }, { "cys", 0, .16f }, { "mcs", 480, .21f }, { "hcs", 722, .26f }, { "cls", 2028, .27f }, { "mas", 0, .21f },
        { "bdu", 77, .30f }, { "sdu", 0, .27f }, { "ltu", 150, .20f }, { "mtu", 186, .22f }, { "htu", 231, .23f }, { "bdv", 95, .27f }, { "sdv", 0, .27f }, { "ltv", 190, .19f }, { "mtv", 226, .20f }, { "htv", 271, .21f } };
    const auto made = std::make_unique<Rig>(); auto& r = *made; r.e.prepare (r.sr, r.v); int count = 0; for (int d = 0; d < kDrums; ++d) for (size_t k = 1; k < circuits (d).size(); ++k)
    {
        if (count++ % 6 != part) continue; r.which[(size_t) d] = "@" + std::string (circuits (d)[k].id); const auto plan = planOf (d, r.which[(size_t) d]); if (! r.build (d)) continue; const Known* w = nullptr; for (const auto& x : known) if (plan == x.plan) w = &x;
        for (int way = 0; way < 9; ++way)      // as it comes, each of three knobs down and up, and two gentle hits: one with a long decay
        {
            const DrumParam turn[] { Tone, Decay, Extra }; for (auto q : turn) r.v[(size_t) at (d, q)] = 0.5f; if (way > 0 && way < 7) r.v[(size_t) at (d, turn[(way - 1) / 2])] = way % 2 ? 0.f : 1.f; if (way == 7) r.v[(size_t) at (d, Decay)] = 1.f; std::vector<float> L, R; r.play (0.3, L, R); r.e.hit (d, way > 6 ? 0.4f : way > 0 ? 1.f : 0.66f, 0, 0); L.clear(); R.clear(); const auto before = r.e.seen.smoke.load(); while (L.size() < 9 * 48000) { r.play (0.02, L, R); if (! r.e.sounding()) break; }
            float peak = 0; bool real = true; for (float x : L) { peak = std::max (peak, std::abs (x)); real = real && std::isfinite (x); } size_t last = 0; for (size_t i = 0; i < L.size(); ++i) if (std::abs (L[i]) > peak * 0.1f) last = i; const double hz = pitchOf (L, 48000, (int) (last * 0.3), (int) std::min (9600.0, last * 1.6)), off = w ? 20 * std::log10 (peak / w->peak + 1e-9) : 99; const bool quiet = ! r.e.sounding() && r.e.seen.smoke == before && real; if (r.e.sounding()) { std::vector<float> a, b; r.e.silence(); r.play (0.3, a, b); }
            char t[180]; std::snprintf (t, sizeof t, "%s, %.1f Hz, peak %.3f, quiet after %.2f s", way == 0 ? "middle" : way == 7 ? "Decay up, gently" : way == 8 ? "gently" : (std::string (turn[(way - 1) / 2] == Tone ? "Tone" : turn[(way - 1) / 2] == Decay ? "Decay" : "Extra") + (way % 2 ? " down" : " up")).c_str(), hz, peak, (double) L.size() / 48000); check (quiet && (way > 0 ? peak > (way > 6 ? 0.006f : 0.02f) && peak < 1.8f : std::abs (off) < (drum (d).metal ? 5 : 3) && (w->hz == 0 || std::abs (hz / w->hz - 1) < 0.05)), plan.c_str(), t);
        }
    }
}
int main (int argc, char** argv)
{
    if (argc > 1 && ! std::strncmp (argv[1], "others", 6)) { spice::noTinyNumbers(); for (int i = 0; i < 6; ++i) if (argv[1][6] == 0 || argv[1][6] == '1' + i) others (i); return bad; }
    if (argc > 1 && ! std::strcmp (argv[1], "drums")) { spice::noTinyNumbers(); eachDrum(); return bad; }
    if (argc > 1 && ! std::strncmp (argv[1], "kits", 4) && argv[1][4] >= '1' && argv[1][4] <= '4') { spice::noTinyNumbers(); for (int i = argv[1][4] - '1'; i < (int) kits().size(); i += 4) kitTest (i, {}, true); return bad; }
    if (argc > 2 && ! std::strcmp (argv[1], "join")) { spice::noTinyNumbers(); for (int i = 2; i < argc; ++i) join (argv[i]); return 0; }
    if (argc > 1 && ! std::strcmp (argv[1], "sweep")) { spice::noTinyNumbers(); sweep(); return 0; }
    if (argc > 1 && ! std::strcmp (argv[1], "kits")) { spice::noTinyNumbers(); std::string folder; std::vector<int> who; bool level = false; for (int i = 2; i < argc; ++i) if (! std::strcmp (argv[i], "wav")) folder = argv[++i]; else if (! std::strcmp (argv[i], "level")) level = true; else who.push_back (std::atoi (argv[i])); if (who.empty()) for (int i = 0; i < (int) kits().size(); ++i) who.push_back (i); for (int i : who) kitTest (i, folder, level); return bad; }
    if (argc > 2 && ! std::strcmp (argv[1], "nodes")) { spice::noTinyNumbers(); for (int d = 0; d < kDrums; ++d) if (! std::strcmp (argv[2], drum (d).id)) nodes (d, argc > 3 ? (float) std::atof (argv[3]) : 0.66f, argc > 4 ? "@" + std::string (argv[4]) : std::string()); return 0; }
    spice::noTinyNumbers(); std::string folder; std::vector<int> who; float volts = 0.66f, decay = -1, tone = -1, extra = -1; std::string machine;
    for (int i = 1; i < argc; ++i) { if (! std::strcmp (argv[i], "wav")) { folder = argv[++i]; continue; } if (! std::strcmp (argv[i], "of")) { machine = argv[++i]; continue; } if (! std::strcmp (argv[i], "vel")) { volts = (float) std::atof (argv[++i]); continue; } if (! std::strcmp (argv[i], "decay")) { decay = (float) std::atof (argv[++i]); continue; } if (! std::strcmp (argv[i], "tone")) { tone = (float) std::atof (argv[++i]); continue; } if (! std::strcmp (argv[i], "extra")) { extra = (float) std::atof (argv[++i]); continue; } for (int d = 0; d < kDrums; ++d) if (! std::strcmp (argv[i], drum (d).id) || ! std::strcmp (argv[i], "all")) who.push_back (d); }
    const auto made = std::make_unique<Rig>(); auto& r = *made; if (! machine.empty()) { std::vector<int> have; for (int d : who) if (planOf (d, "@" + machine).size() == 3) { r.which[(size_t) d] = "@" + machine; have.push_back (d); } who = have; } if (! r.start()) return 1; for (int d : who) { if (decay >= 0) r.v[(size_t) at (d, Decay)] = decay; if (tone >= 0) r.v[(size_t) at (d, Tone)] = tone; if (extra >= 0) r.v[(size_t) at (d, Extra)] = extra; }
    std::printf ("%-12s %5s %5s %7s %7s %7s %8s %8s %7s %7s %6s\n", "drum", "parts", "nodes", "peak", "rms", "pitch", "-20 dB", "-60 dB", "sleeps", "cpu %", "rounds");
    for (int d : who)
    {
        const auto& c = *r.e.circuit (d); std::vector<float> L, R; r.play (std::getenv ("LEAD") != nullptr ? std::atof (std::getenv ("LEAD")) : 0.05, L, R); r.e.hit (d, volts, 0, 0); const auto t0 = std::chrono::steady_clock::now(); double busy = 0; L.clear(); R.clear(); double asleep = -1; r.e.chosen = d; float rounds = 0;
        while (L.size() < 5 * 48000) { const auto a = std::chrono::steady_clock::now(); r.play (0.02, L, R); if (r.e.sounding()) { busy += std::chrono::duration<double> (std::chrono::steady_clock::now() - a).count(); rounds = std::max (rounds, r.e.seen.rounds.load()); } else if (asleep < 0) { asleep = (double) L.size() / 48000; break; } }
        (void) t0; float peak = 0; double e = 0; for (float x : L) { peak = std::max (peak, std::abs (x)); } for (size_t i = 0; i < 4800; ++i) e += L[i] * L[i]; const auto below = [&] (double db) { const double lim = peak * std::pow (10, db / 20); size_t last = 0; for (size_t i = 0; i < L.size(); ++i) if (std::abs (L[i]) > lim) last = i; return last / 48.0; };
        std::printf ("%-12s %5d %5d %7.3f %7.3f %7.1f %7.0fms %7.0fms %6.2fs %7.1f %6.2f  smoke %d\n", drum (d).name, (int) c.deck.parts.size(), c.unknown, peak, std::sqrt (e / 4800), pitchOf (L, 48000, (int) (below (-20) * 48 * 0.3), (int) std::min (9600.0, below (-20) * 48 * 1.6)), below (-20), below (-60), asleep, 100 * busy / (asleep > 0 ? asleep : 5), rounds, r.e.seen.smoke.load());
        if (! folder.empty()) wav (folder + "/" + planOf (d, r.which[(size_t) d]) + ".wav", L, R, 48000); r.e.silence(); std::vector<float> a, b; r.play (0.3, a, b);
    }
    return bad;
}
