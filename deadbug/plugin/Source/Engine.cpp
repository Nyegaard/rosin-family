// SPDX-License-Identifier: AGPL-3.0-or-later
#include "Engine.h"
#include <chrono>
#include <cstring>

#ifdef _WIN32
 #define NOMINMAX
 #define WIN32_LEAN_AND_MEAN
 #include <windows.h>
 #undef near
 #undef far
static void urgent()      // the class Windows keeps for audio, if it will have us
{
    SetThreadPriority (GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL); if (auto* dll = LoadLibraryW (L"avrt.dll")) if (auto* ask = (HANDLE (WINAPI*) (LPCWSTR, LPDWORD)) (void*) GetProcAddress (dll, "AvSetMmThreadCharacteristicsW")) { DWORD task = 0; ask (L"Pro Audio", &task); }
}
#elif defined (__APPLE__)
 #include <pthread.h>
 #include <pthread/qos.h>
static void urgent() { pthread_set_qos_class_self_np (QOS_CLASS_USER_INTERACTIVE, 0); }
#else
static void urgent() {}
#endif

namespace db
{
using namespace spice;
static constexpr int kTick = 8;                 // samples between two looks at the knobs
namespace kinds { enum { Pct, Hz, Oct, Sec, Rate, Semis, Cents, Deg, Db, Choice, Bool, Int }; }
static constexpr int kKind[] {
#define X(e, id, name, lo, hi, def, mid, kind, choices) kinds::kind,
    DB_PARAMS
#undef X
};

// ------------------------------------------------------------------ setting up
Engine::~Engine() { helper.quit = true; ++helper.bell; helper.bell.notify_all(); if (helper.thread.joinable()) helper.thread.join(); delete next.exchange (nullptr); delete nextPedal.exchange (nullptr); collect(); }

void Engine::prepare (double rate, const Values& v)
{
    sr = rate; os = over (v); space.prepare (rate); left = 0; sag = 0; level = -1; gate = 1; hush = 0; fading = catching = false; now = want = v; voices = {}; heldNotes.clear(); heldNotes.reserve (64); pedalDown = false; for (auto& l : lanes) l = Lanes {}; dcX = dcY = {};
    if (! helper.thread.joinable()) { try { helper.thread = std::thread ([this] { help(); }); } catch (...) {} }      // without it everything still plays, on one core
    for (int b = 0; b < kBatches; ++b) { std::uint64_t s[2][4]; for (int i = 0; i < 2; ++i) { std::uint64_t x = 88172645463325252ull + (std::uint64_t) (2 * b + i) * 7919; for (auto& y : s[i]) { x ^= x << 13; x ^= x >> 7; x ^= x << 17; y = x; } } noise[b].seed (s[0], s[1]); dull[b][0] = dull[b][1] = 0.0; }
    const int taps = 48 * os + 1; fir.assign ((size_t) taps, 0.f); double total = 0; const auto bessel = [] (double x) { double t = 1, s = 1; for (int k = 1; k < 30; ++k) { t *= x * x / (4.0 * k * k); s += t; } return s; };
    for (int i = 0; i < taps; ++i) { const double x = i - (taps - 1) * 0.5, y = 2.0 * x / (taps - 1), c = 0.462 / os, w = bessel (8.6 * std::sqrt (std::max (0.0, 1 - y * y))) / bessel (8.6), f = x == 0 ? 2 * c : std::sin (6.283185307179586 * c * x) / (3.14159265358979 * x); fir[(size_t) i] = (float) (f * w); total += f * w; }
    for (auto& f : fir) f = (float) (f / total); for (auto& h : hist) h.assign ((size_t) taps * 2, 0.f); histAt = 0; for (auto& x : low) x = 0.0; for (auto& x : high) x = 0.0;
}

World Engine::world (const Values& v) { World w; w.celsius = v[Celsius]; w.tolerance = v[Tolerance]; w.serial = (unsigned) std::lround (v[Serial]); return w; }
void Engine::knobs (const Values& v, V* k) { for (int i = 0; i < kVars; ++i) k[i] = 0.0; k[vRes] = v[Res]; k[vDrive] = v[Drive]; k[vShape] = v[Shape]; k[vAmount] = v[Amount]; k[vTone] = v[Tone]; for (int i = 0; i < 4; ++i) k[vBend1 + i] = v[(size_t) (Bend1 + i)]; k[vCut] = std::clamp (std::log2 (v[Cutoff] / 20.0) / 9.966, 0.0, 1.0); }

// abrupt is said before and after: before, so nothing is taken while it still sounds, and after, in case the sound had just faded out for something else
void Engine::insert (std::unique_ptr<Live> l) { collect(); if (l == nullptr) return; const bool jump = ! l->same; if (jump) abrupt = true; shown = l->circuit; shownTuning = l->tuning; latest = l.get(); delete next.exchange (l.release()); if (jump) abrupt = true; }
void Engine::insertPedal (std::unique_ptr<Live> l, int kind) { collect(); if (l == nullptr) { l = std::make_unique<Live>(); kind = 0; } l->board = kind; abrupt = true; delete nextPedal.exchange (l.release()); abrupt = true; }      // no pedal is an empty board
void Engine::collect() { for (auto& d : done) delete d.exchange (nullptr); }
void Engine::turn (int part, float scale) { if (latest != nullptr && shown != nullptr && part >= 0 && part < (int) shown->deck.parts.size()) latest->scales[(size_t) part] = scale; }

void Engine::swap()
{
    const auto away = [this] (std::unique_ptr<Live>& l) { if (l == nullptr) return; for (auto& d : done) { Live* none = nullptr; if (d.compare_exchange_strong (none, l.get())) { l.release(); return; } } };
    if (auto* n = next.exchange (nullptr))
    {
        if (n->same && live != nullptr) for (int b = 0; b < kBatches; ++b) n->batch[b]->adopt (*live->batch[b]);
        away (live); live.reset (n); for (auto& l : lanes) { l.swapped = true; l.fresh = ! n->same; }
        for (auto& x : low) x = 0.0; for (auto& x : high) x = 0.0; seen.board = n->board; seen.circuit = n->circuit.get();
    }
    if (auto* n = nextPedal.exchange (nullptr)) { away (pedalLive); pedalLive.reset (n); pedalNow = n->board; if (fading && pedalNow > 0) hush = (int) (0.015 * sr); }      // plugged into a sound that is already there, its capacitors thump
}

// ------------------------------------------------------------------ the player
float Engine::Envelope::go (float a, float d, float s, float r, float dt)
{
    switch (at)
    {
        case Off: y = 0; break;
        case Attack: y += (1.25f - y) * (1 - std::exp (-dt * 1.609f / a)); if (y >= 1) { y = 1; at = Decay; } break;
        case Decay: y += (s - y) * (1 - std::exp (-dt * 4.6f / d)); break;
        case Release: y -= y * (1 - std::exp (-dt * 4.6f / r)); if (y < 1e-4f) { y = 0; at = Off; } break;
    }
    return y;
}

int Engine::sounding() const { int n = 0; for (const auto& v : voices) n += v.amp.at != Off; return n; }

void Engine::start (int i, int note, float vel, bool fresh)
{
    auto& v = voices[(size_t) i]; const bool idle = v.amp.at == Off; v.note = note; v.target = (float) note; v.held = true; v.kept = false; v.vel = vel; v.age = ++ages; newest = i;
    lanes[i / kLanes].key.set (i % kLanes, 1.0); dice = dice * 1664525u + 1013904223u; v.chance = (float) (dice >> 8) / 8388608.f - 1; if (fresh || idle) { v.amp.start(); v.cut.start(); } if (idle || now[Glide] < 0.002f) v.pitch = v.target;
}

void Engine::noteOn (int note, float vel)
{
    const int mode = (int) now[Mode]; heldNotes.erase (std::remove (heldNotes.begin(), heldNotes.end(), note), heldNotes.end()); const bool tied = ! heldNotes.empty(); if (heldNotes.size() < 60) heldNotes.push_back (note);
    if (mode == 0)
    {
        int best = -1; for (int i = 0; i < kVoices && best < 0; ++i) if (voices[(size_t) i].note == note && voices[(size_t) i].amp.at != Off) best = i;
        for (int pass = 0; pass < 2 && best < 0; ++pass) for (int i = 0; i < kVoices && best < 0; ++i) if (voices[(size_t) i].amp.at == Off && (pass == 1 || lanes[i / kLanes].on)) best = i;      // a batch that is running anyway costs nothing more
        for (int pass = 0; pass < 2 && best < 0; ++pass) for (int i = 0; i < kVoices; ++i) if ((pass == 1 || ! voices[(size_t) i].held) && (best < 0 || voices[(size_t) i].age < voices[(size_t) best].age)) best = i;
        start (best, note, vel, true); return;
    }
    const int n = mode == 3 ? 4 : 1; const bool slide = mode == 2 && tied; const float from = voices[0].pitch;
    for (int i = 0; i < n; ++i) { const bool idle = voices[(size_t) i].amp.at == Off; start (i, note, vel, ! slide); auto& v = voices[(size_t) i]; if (now[Glide] >= 0.002f && ! idle && (mode != 2 || tied)) v.pitch = i == 0 ? from : voices[0].pitch; else v.pitch = v.target; }
    newest = 0;
}

void Engine::noteOff (int note)
{
    const int mode = (int) now[Mode]; heldNotes.erase (std::remove (heldNotes.begin(), heldNotes.end(), note), heldNotes.end());
    if (mode != 0 && ! heldNotes.empty()) { if (voices[0].note == note) { const int back = heldNotes.back(); const int n = mode == 3 ? 4 : 1; for (int i = 0; i < n; ++i) { auto& v = voices[(size_t) i]; v.note = back; v.target = (float) back; if (now[Glide] < 0.002f) v.pitch = v.target; } } return; }
    for (auto& v : voices) if (v.held && (v.note == note || mode != 0)) { v.held = false; if (pedalDown) v.kept = true; else { v.amp.stop(); v.cut.stop(); } }
}
void Engine::pedal (bool down) { pedalDown = down; if (! down) for (auto& v : voices) if (v.kept) { v.kept = false; if (! v.held) { v.amp.stop(); v.cut.stop(); } } }
void Engine::allOff (bool atOnce) { heldNotes.clear(); for (auto& v : voices) { v.held = v.kept = false; v.amp.stop(); v.cut.stop(); if (atOnce) { v.amp.at = v.cut.at = Off; v.amp.y = v.cut.y = 0; } } if (atOnce) { for (auto& l : lanes) l.amp = l.amp1 = 0.0; space.prepare (sr); for (auto& h : hist) std::fill (h.begin(), h.end(), 0.f); dcX = dcY = {}; } }

// ------------------------------------------------------------------ the knobs, every eight samples
static const double kSyncBeats[14] { 0, 16, 8, 4, 2, 1.5, 1, 2.0 / 3, 0.75, 0.5, 1.0 / 3, 0.25, 1.0 / 6, 0.125 };
static const double kEchoBeats[8] { 1.5, 1, 2.0 / 3, 0.75, 0.5, 1.0 / 3, 0.25, 2 };

void Engine::ready (const Values& v, const Clock&, bool settled)
{
    want = v; if (settled && ! fading && abrupt.load()) { if (sounding() == 0) arrive(); else fading = true; } if (fading) return;
    if (sounding() == 0) now = want; else for (int i = 0; i < kParams; ++i) if (kKind[i] >= kinds::Choice) now[(size_t) i] = want[(size_t) i];
    if (const int m = (int) now[Mode]; m != modeSeen) { if (modeSeen >= 0) allOff (false); modeSeen = m; } if (! abrupt.load()) swap();
}
void Engine::arrive()
{
    abrupt = false; swap(); now = want; fading = false; catching = true; if (const int m = (int) now[Mode]; m != modeSeen) { if (modeSeen >= 0) allOff (false); modeSeen = m; }
}
void Engine::follow()      // a knob that jumps gets there in a few thousandths of a second
{
    const float quick = 1 - std::exp (-(float) kTick / (0.005f * (float) sr)), calm = 1 - std::exp (-(float) kTick / (0.04f * (float) sr)); for (int i = 0; i < kParams; ++i)
    {
        auto& x = now[(size_t) i]; const float y = want[(size_t) i]; const float c = i == Supply || i == Celsius || i == Tolerance ? calm : quick; if (x == y || kKind[i] >= kinds::Choice) continue;      // a power supply has big capacitors, and heat takes its time
        if (std::abs (y - x) < 1e-4f * (std::abs (y) + 1e-3f)) x = y; else if (kKind[i] == kinds::Hz && x > 0 && y > 0) x *= std::pow (y / x, c); else x += (y - x) * c;
    }
}

void Engine::tick (const Clock& clock)
{
    const Values& v = now;     const float dt = (float) (kTick / sr); const int steps = kTick * os; const double per = 1.0 / (sr * os);
    wheelNow += (modwheel.load() - wheelNow) * 0.05f; bendNow += (bender.load() - bendNow) * 0.2f; const float squeeze = pressure.load();
    // the slow hand
    const int sync = (int) v[LfoSync]; const double was = lfoPhase; if (sync > 0) { const double beat = clock.running ? clock.beat : (lfoBeat += dt * clock.bpm / 60); lfoPhase = beat / kSyncBeats[sync]; lfoPhase -= std::floor (lfoPhase); } else { lfoPhase += dt * v[LfoRate]; lfoPhase -= std::floor (lfoPhase); }
    if (lfoPhase < was) { dice = dice * 1664525u + 1013904223u; lfoChance = (float) (dice >> 8) / 8388608.f - 1; }
    const float p = (float) lfoPhase, lfo = v[LfoWave] < 0.5f ? 1 - 4 * std::abs (p - 0.5f) : v[LfoWave] < 1.5f ? std::sin (6.2831853f * p) : v[LfoWave] < 2.5f ? (p < 0.5f ? 1.f : -1.f) : v[LfoWave] < 3.5f ? 1 - 2 * p : lfoChance;
    pedalPhase += dt * v[PedalRate]; pedalPhase -= std::floor (pedalPhase); hum += dt * 50; hum -= std::floor (hum); lfoWas = lfoNow; lfoNow = lfo; humWas = humNow; humNow = 0.9 * std::sin (6.2831853 * hum) + 0.2 * std::sin (18.849556 * hum);

    if (live == nullptr) return; const auto w = world (v); V k[kVars]; knobs (v, k);
    for (int i = 0; i < 4; ++i) { float b = v[(size_t) (Bend1 + i)]; b *= 1 - v[LfoBend] * (0.5f - 0.5f * lfo); b *= 1 - v[WheelBend] * (1 - wheelNow); k[vBend1 + i] = b; } k[vWheel] = wheelNow;
    // the battery: what all the boards draw together pulls it down, and it takes a moment
    double drawn = 0; if (live->vcc >= 0 && live->sup >= 0) for (int b = 0; b < kBatches; ++b) if (lanes[b].on) drawn += sum (live->batch[b]->voltage (live->sup) - live->batch[b]->voltage (live->vcc)) / 15.0;
    if (! std::isfinite (drawn)) drawn = 0; const float t = v[Battery], wantSag = (float) std::clamp (drawn * 1000 * t * t / 12.0, 0.0, 0.8); sag += (wantSag - sag) * (1 - std::exp (-dt / 0.03f)); const double power = v[Supply] * (1 - sag); supplyNow = power; seen.supply = (float) power;

    for (int b = 0; b < kBatches; ++b)
    {
        auto& l = lanes[b]; bool on = false; for (int i = 0; i < kLanes; ++i) on = on || voices[(size_t) (b * kLanes + i)].amp.at != Off; const bool waking = on && ! l.on; l.on = on || bits (gt (vmax (l.amp, l.amp1), 0.0)) != 0; if (! l.on) continue;
        V h = per, cutKnob = k[vCut];
        for (int i = 0; i < kLanes; ++i)
        {
            const int index = b * kLanes + i; auto& x = voices[(size_t) index]; const float a = x.amp.go (v[AttackA], v[DecayA], v[SustainA], v[ReleaseA], dt), f = x.cut.go (v[AttackF], v[DecayF], v[SustainF], v[ReleaseF], dt);
            x.pitch = v[Glide] < 0.002f || std::abs (x.target - x.pitch) < 0.002f ? x.target : x.pitch + (x.target - x.pitch) * (1 - std::exp (-dt * 3.5f / v[Glide]));
            if (--x.driftTo < 0) { dice = dice * 1664525u + 1013904223u; x.off = (float) (dice >> 8) / 8388608.f - 1; x.driftTo = (0.25f + 0.9f * (float) (dice & 255) / 255.f) / dt; } x.drift += (x.off - x.drift) * (1 - std::exp (-dt / 0.7f));
            static constexpr float apart[4] { -1, 0.38f, -0.31f, 1 }, wide[8] { -0.55f, 0.55f, 0.25f, -0.25f, -0.8f, 0.8f, 0.4f, -0.4f }; const bool stack = v[Mode] > 2.5f, many = v[Mode] < 0.5f;
            const float cents = x.drift * (1.2f + 7 * v[Tolerance]) + (stack ? apart[i] * v[Detune] : 0), semis = x.pitch + 12 * v[Octave] + bendNow * v[BendRange] + v[LfoPitch] * lfo + cents * 0.01f - 14 * sag;
            const double fa = 440 * std::exp2 ((semis - 69) / 12.0), fb = fa * std::exp2 ((v[SemiB] + v[FineB] * 0.01) / 12.0);
            const double hz = v[Cutoff] * std::exp2 (v[EnvCut] * f + v[Track] * (semis - 60) / 12 + v[LfoCut] * lfo + v[VelCut] * (x.vel - 0.75f) + v[WheelCut] * wheelNow + 2 * squeeze);
            const double most = 0.44 * std::min (sr * os, 192000.0) * 0.5, safe = std::clamp (hz, 12.0, most), warped = sr * os / 3.14159265358979 * std::tan (3.14159265358979 * safe / (sr * os));      // the steps bend pitch near the top: ask for a little more
            const float pan = std::clamp ((stack ? apart[i] : many ? wide[index] : 0.f) * v[Spread], -1.f, 1.f), angle = (pan + 1) * 0.785398f;
            l.dtA1.set (i, std::min (fa * per, 0.45)); l.dtB1.set (i, std::min (fb * per, 0.45)); l.amps1.set (i, live->tuning.amps (warped)); cutKnob.set (i, std::clamp (std::log2 (hz / 20) / 9.966, 0.0, 1.0));
            l.width1.set (i, std::clamp (v[Width] + 0.48f * v[LfoWidth] * lfo, 0.03f, 0.97f)); l.amp1.set (i, a * (1 - v[VelAmp] * (1 - x.vel))); l.panL.set (i, std::cos (angle)); l.panR.set (i, std::sin (angle)); if (live->circuit->deck.clock > 0) h.set (i, std::clamp (fa * per / live->circuit->deck.clock, 1e-9, 4e-5));
            if (index == newest) { seen.cutAmps = (float) live->tuning.amps (safe); seen.cutHz = (float) hz; seen.loud = a; }
        }
        if (waking || l.fresh) { l.fresh = false; l.dtA = l.dtA1; l.dtB = l.dtB1; l.amps = l.amps1; l.width = l.width1; }
        k[vCut] = cutKnob; auto& board = *live->batch[b]; l.often = live->circuit->deck.clock > 0 ? std::clamp ((int) std::ceil (largest (h) / live->circuit->deck.longest), 1, 16) : 1; board.setStep (h * (1.0 / l.often)); board.touch (fingerSlot.load(), finger.load() > 0 ? 1.0 / (4000.0 + 700000.0 * std::pow (1.0 - finger.load(), 3)) : 1e-15, 1.4 * std::sin (6.2831853f * hum) + 0.35 * std::sin (18.849556f * hum)); board.refresh (k, w, live->scales.get()); k[vCut] = 0.0;      // a board that runs faster with the key takes shorter steps up there
    }
    seen.voices = sounding(); (void) steps;
    if (pedalLive != nullptr && pedalNow > 0) { V q[kVars]; knobs (v, q); auto pw = w; pw.serial += 5000; pedalLive->batch[0]->setStep (per); pedalLive->batch[0]->refresh (q, pw, pedalLive->scales.get()); }
}

// ------------------------------------------------------------------ the oscillators
SPICE_INLINE static V wave (int kind, V p, V width)
{
    if (kind == 0) return p + p - 1.0;
    if (kind == 1) return sel (lt (p, width), 1.0, -1.0) - (width + width - 1.0);
    if (kind == 2) return 1.0 - 4.0 * vabs (p - 0.5);
    const V x = p - 0.5, y = 8.0 * x - 16.0 * x * vabs (x); return -(0.225 * (y * vabs (y) - y) + y);
}
V Engine::osc (Osc& o, int kind, V dt, V width, V* wrapped, V* since, const V* restart, const V* restartSince)
{
    const V from = o.ph; V p = from + dt; const V over1 = ge (p, 1.0); p = sel (over1, p - 1.0, p); V here = 0.0, before = 0.0;
    // a jump of a wave between two steps: a little of it already belongs to the step before
    const auto edge = [&] (V mask, V d, V height) { d = clampv (d, 0.0, 1.0); const V e = 1.0 - d; here = here - both (mask, height * e * e * 0.5); before = before + both (mask, height * d * d * 0.5); };
    if (kind == 0) edge (over1, p / dt, -2.0);
    else if (kind == 1) { edge (over1, p / dt, 2.0); const V q = p - width; edge (both (lt (q, dt), ge (q, 0.0)), q / dt, -2.0); }
    if (wrapped != nullptr) { *wrapped = over1; *since = p / dt; }
    if (restart != nullptr && bits (*restart) != 0)
    {
        V at = from + dt * (1.0 - *restartSince); at = at - vfloor (at); const V height = wave (kind, 1e-12, width) - wave (kind, at, width);
        here = sel (*restart, 0.0, here); before = sel (*restart, 0.0, before); edge (*restart, *restartSince, height); p = sel (*restart, *restartSince * dt, p);
    }
    o.ph = p; const V out = o.last + before; o.last = wave (kind, p, width) + here; return out;
}

void Engine::batch (int b, float* outL, float* outR, int steps)
{
    auto& l = lanes[b]; auto& board = *live->batch[b]; const double per = 1.0 / (kTick * os); const V dA = (l.dtA1 - l.dtA) * per, dB = (l.dtB1 - l.dtB) * per, dC = (l.amps1 - l.amps) * per, dE = (l.amp1 - l.amp) * per, dW = (l.width1 - l.width) * per;
    V a = l.dtA, bb = l.dtB, amps = l.amps, amp = l.amp, width = l.width; const int first = kTick - left; if (first > 0) { const double f = first * os; a += dA * f; bb += dB * f; amps += dC * f; amp += dE * f; width += dW * f; }
    V sig[kSigs]; for (auto& x : sig) x = 0.0; sig[sOne] = 1.0; sig[sSupply] = supplyNow; const int wa = (int) now[WaveA], wb = (int) now[WaveB]; const bool sync = now[Sync] > 0.5f; const V la (now[LevelA] * now[LevelA]), lb (now[LevelB] * now[LevelB]), ls (now[SubP] * now[SubP]), ln (now[NoiseP] * now[NoiseP] * std::sqrt (os * sr / 48000.0) * 0.8);
    const bool watch = newest / kLanes == b; const int lane = newest % kLanes, nodes = std::min (Seen::kNodes, live->circuit->slots), probe = seen.probe.load(); Noise hiss = noise[b]; double lfo = lfoWas + (lfoNow - lfoWas) * per * first * os, mains = humWas + (humNow - humWas) * per * first * os; const double dL = (lfoNow - lfoWas) * per, dH = (humNow - humWas) * per;
    const V fade (std::exp (-1.0 / (0.004 * sr * os))), knock (std::exp (-1.0 / (0.001 * sr * os)));
    // hiss ends where hearing does, as from a real one. What lies above would only make the circuit jump at every step, and cost five times as much
    const double ng = std::tan (3.14159265358979 * std::min (16000.0 / (sr * os), 0.3)), n1 = 1 / (1 + ng * (ng + 1.41421356)), n2 = ng * n1, n3 = ng * n2; V d1 = dull[b][0], d2 = dull[b][1];
    for (int i = 0; i < steps; ++i)
    {
        a += dA; bb += dB; amps += dC; amp += dE; width += dW; V ta = a, tb = bb, cut = amps;
        // a volt on one of these joints is an octave, whoever put it there
        if (live->senseA >= 0) { const V x = board.voltage (live->senseA); if (bits (gt (vabs (x), 1e-7)) != 0) ta = clampv (a * vexp2 (clampv (x, -8.0, 8.0)), 1e-7, 0.45); }
        if (live->senseB >= 0) { const V x = board.voltage (live->senseB); if (bits (gt (vabs (x), 1e-7)) != 0) tb = clampv (bb * vexp2 (clampv (x, -8.0, 8.0)), 1e-7, 0.45); }
        if (live->senseCut >= 0) { const V x = board.voltage (live->senseCut); if (bits (gt (vabs (x), 1e-7)) != 0) cut = clampv (amps * vexp2 (clampv (x, -8.0, 8.0)), 1e-10, 0.05); }
        V wrap, since; const V ya = osc (l.a, wa, ta, width, &wrap, &since, nullptr, nullptr), yb = osc (l.b, wb, tb, width, nullptr, nullptr, sync ? &wrap : nullptr, sync ? &since : nullptr);
        const V flipped = sel (wrap, -l.sub, l.sub), d = clampv (since, 0.0, 1.0), e = 1.0 - d, h = flipped - l.sub, ys = l.subLast + both (wrap, h * d * d * 0.5); l.subLast = flipped - both (wrap, h * e * e * 0.5); l.sub = flipped;
        const V v3 = hiss.next() - d2, v1 = d1 * n1 + v3 * n2, n = d2 + d1 * n2 + v3 * n3; d1 = v1 * 2.0 - d1; d2 = n * 2.0 - d2; lfo += dL; mains += dH;
        sig[sOscA] = ya * la; sig[sOscB] = yb * lb; sig[sSub] = ys * ls; sig[sNoise] = n * ln; sig[sCut] = cut; sig[sAmp] = amp; sig[sIn] = ya * la + yb * lb; sig[sKey] = l.key; l.key = l.key * knock; sig[sLfo] = lfo; sig[sHum] = mains;
        for (int k = 0; k < l.often; ++k) board.step (sig);
        V y = board.out(); const V fine = lt (vabs (y), 1e3);
        if (bits (fine) != 15) { y = both (fine, y); for (int q = 0; q < kLanes; ++q) if ((bits (fine) >> q & 1) == 0) board.restart (q, *live->rest[b]); ++seen.smoke; }      // the magic smoke got out: that lane gets a new board
        if (l.swapped) { l.jump = l.was - y; l.swapped = false; } y = y + l.jump; l.jump = l.jump * fade; l.was = y;
        outL[i] += (float) sum (y * l.panL); outR[i] += (float) sum (y * l.panR);
        if (watch)
        {
            if ((i & 3) == 0) for (int q = 1; q < nodes; ++q) { const V x = board.voltage (q); low[(size_t) q] = vmin (low[(size_t) q], x); high[(size_t) q] = vmax (high[(size_t) q], x); }
            if (i % os == os - 1) { const int at = seen.head.load (std::memory_order_relaxed); seen.trace[at] = probe > 0 && probe < nodes ? (float) board.voltage (probe)[lane] : 0.f; seen.phase[at] = (float) l.a.ph[lane]; seen.head.store ((at + 1) & (Seen::kScope - 1), std::memory_order_release); }
        }
    }
    noise[b] = hiss; dull[b][0] = d1; dull[b][1] = d2; if (left * os == steps) { l.dtA = l.dtA1; l.dtB = l.dtB1; l.amps = l.amps1; l.amp = l.amp1; l.width = l.width1; }
    if (watch && (lookAt += steps) > (int) (0.02 * sr * os)) { lookAt = 0; for (int q = 1; q < nodes; ++q) { const V x = board.voltage (q); seen.lo[q] = (float) low[(size_t) q][lane]; seen.hi[q] = (float) high[(size_t) q][lane]; low[(size_t) q] = high[(size_t) q] = x; } seen.rounds = (float) ((double) board.total / std::max (1LL, board.steps)); board.total = board.steps = 0; }
}

void Engine::pedalRun (float* L, float* R, int steps)
{
    auto& b = *pedalLive->batch[0]; V sig[kSigs]; for (auto& x : sig) x = 0.0; sig[sOne] = 1.0; sig[sSupply] = supplyNow; const float g = std::exp2 (now[PedalOut] / 6.0206f); const double tri = 1 - 4 * std::abs (pedalPhase - 0.5); sig[sLfo] = V (tri, tri * 0.94, 0, 0); const double dH = (humNow - humWas) / (kTick * os); double mains = humWas + dH * (kTick - left) * os;
    for (int i = 0; i < steps; ++i) { mains += dH; sig[sHum] = mains; sig[sIn] = V ((double) L[i], (double) R[i], 0, 0); b.step (sig); const V y = b.out(); double a = y[0], c = y[1]; if (! (std::abs (a) < 1e3 && std::abs (c) < 1e3)) { for (int q = 0; q < kLanes; ++q) b.restart (q, *pedalLive->rest[0]); a = c = 0; seen.smoke = seen.smoke.load() + 1; } L[i] = (float) a * g; R[i] = (float) c * g; }
}

void Engine::render (float* L, float* R, int n, const Values& v, Clock clock)
{
    want = v; for (int at = 0; at < n;) { const int m = std::min (256, n - at); chunk (L + at, R + at, m, clock); at += m; clock.beat += m * clock.bpm / 60 / sr; }
    helper.open.store (false, std::memory_order_release);      // it may sleep until the next block
}
void Engine::help()
{
    noTinyNumbers(); urgent(); unsigned heard = 0;
    for (;;)
    {
        helper.bell.wait (heard); heard = helper.bell.load(); if (helper.quit) return;
        while (helper.open.load (std::memory_order_acquire))
        {
            int offered = Offered; if (helper.state.load (std::memory_order_relaxed) != Offered || ! helper.state.compare_exchange_strong (offered, Taken, std::memory_order_acq_rel)) { breathe(); continue; }
            batch (1, helper.l, helper.r, helper.steps); helper.state.store (Ready, std::memory_order_release);
        }
    }
}
void Engine::together (float* l, float* r, int steps)
{
    if (alone) { batch (0, l, r, steps); batch (1, l, r, steps); return; }
    if (! helper.open.load (std::memory_order_relaxed)) { helper.open.store (true, std::memory_order_release); ++helper.bell; helper.bell.notify_one(); }
    std::fill_n (helper.l, steps, 0.f); std::fill_n (helper.r, steps, 0.f); helper.steps = steps; helper.state.store (Offered, std::memory_order_release); batch (0, l, r, steps);
    int offered = Offered; if (helper.state.compare_exchange_strong (offered, Taken, std::memory_order_acq_rel)) batch (1, helper.l, helper.r, steps); else while (helper.state.load (std::memory_order_acquire) != Ready) breathe();
    helper.state.store (Nothing, std::memory_order_relaxed); for (int i = 0; i < steps; ++i) { l[i] += helper.l[i]; r[i] += helper.r[i]; }
}

void Engine::chunk (float* L, float* R, int n, Clock clock)
{
    const Values& v = now; float loud[256]; const auto began = std::chrono::steady_clock::now(); const float slow = 1 - std::exp (-1.f / (0.01f * (float) sr)), down = 1 / (0.004f * (float) sr), up = 1 / (0.006f * (float) sr); float goal = std::exp2 (v[Volume] / 6.0206f); if (level < 0) level = goal; const int taps = (int) fir.size(); const float dc = 1 - 6.2831853f * 14.f / (float) sr; int done2 = 0;
    while (done2 < n)
    {
        if (left == 0) { if (fading) { if (gate <= 0) { arrive(); goal = std::exp2 (v[Volume] / 6.0206f); } } else { if (! abrupt.load()) swap(); follow(); goal = std::exp2 (v[Volume] / 6.0206f); } tick (clock); left = kTick; } const int m = std::min (left, n - done2), steps = m * os; float a[kTick * 64], b[kTick * 64]; std::fill_n (a, steps, 0.f); std::fill_n (b, steps, 0.f);
        if (live != nullptr) { if (lanes[0].on && lanes[1].on) together (a, b, steps); else for (int q = 0; q < kBatches; ++q) if (lanes[q].on) batch (q, a, b, steps); }
        for (int i = 0; i < steps; ++i) { a[i] *= 2; b[i] *= 2; } if (pedalLive != nullptr && pedalNow > 0) pedalRun (a, b, steps);
        for (int i = 0; i < m; ++i)
        {
            for (int k = 0; k < os; ++k) { hist[0][(size_t) histAt] = hist[0][(size_t) (histAt + taps)] = a[i * os + k]; hist[1][(size_t) histAt] = hist[1][(size_t) (histAt + taps)] = b[i * os + k]; if (++histAt == taps) histAt = 0; }
            float y[2]; for (int c = 0; c < 2; ++c) { const float x = dot (hist[(size_t) c].data() + histAt, fir.data(), taps); y[c] = x - dcX[(size_t) c] + dc * dcY[(size_t) c]; dcX[(size_t) c] = x; dcY[(size_t) c] = y[c]; }
            if (hush > 0 && ! fading) { --hush; gate = 0; } else gate = fading ? std::max (0.f, gate - down) : std::min (1.f, gate + up); level += (goal - level) * slow; loud[done2 + i] = level; float g = gate * gate * (3 - 2 * gate); if (catching) { if (std::abs (level - goal) < 0.01f * goal) catching = false; else if (level > goal) g *= goal / level; }      // the echo of the last sound keeps its loudness for a moment, the new one doesn't get it
            L[done2 + i] = y[0] * g; R[done2 + i] = y[1] * g;
        }
        left -= m; done2 += m; clock.beat += m * clock.bpm / 60 / sr;
    }
    space.run (L, R, n, v[Chorus], v[Echo], (float) (kEchoBeats[(int) v[EchoTime]] * 60 / clock.bpm), v[EchoBack], v[Room], v[RoomSize]);
    const auto top = [] (float x) { const float y = std::abs (x); return y < 0.8f ? x : std::copysign (0.8f + 0.199f * std::tanh ((y - 0.8f) / 0.199f), x); };
    for (int i = 0; i < n; ++i) { L[i] = top (L[i] * loud[i]); R[i] = top (R[i] * loud[i]); }
    const double took = std::chrono::duration<double> (std::chrono::steady_clock::now() - began).count() * sr / n; seen.load = seen.load.load() + (1 - std::exp (-(float) n / (0.5f * (float) sr))) * ((float) took - seen.load.load());
}
} // namespace db
