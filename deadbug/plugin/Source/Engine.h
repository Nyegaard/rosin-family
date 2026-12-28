// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// Eight boards and somebody to play them. The oscillators are written down as sources (that is what a signal generator is
// to SPICE); everything they go into is solved.
#include "Live.h"
#include <thread>
#include "Params.h"
#include "Space.h"

namespace db
{
struct Clock { double bpm = 120, beat = 0; bool running = false; };

// for the window: what the newest voice's board is doing
struct Seen
{
    static constexpr int kNodes = 128, kScope = 8192;
    std::atomic<float> lo[kNodes] {}, hi[kNodes] {};                   // each voltage's range over the last moment, by slot
    std::atomic<int> board { -1 }; std::atomic<const void*> circuit { nullptr };
    std::atomic<int> probe { -1 };                                     // the slot the scope is clipped to
    std::atomic<float> trace[kScope] {}, phase[kScope] {}; std::atomic<int> head { 0 };
    std::atomic<float> supply { 1 }, cutAmps { 0 }, cutHz { 0 }, load { 0 }, rounds { 0 }, loud { 0 };
    std::atomic<int> voices { 0 }, smoke { 0 };                        // smoke: how often a board went to infinity and was replaced
};

class Engine
{
public:
    ~Engine();
    void prepare (double rate, const Values&);
    double step (const Values& v) const { return 1.0 / (sr * over (v)); }      // the length of one step
    int finer = 1;                                                      // for the tests: steps this many times shorter, 8 at most
    int over (const Values& v) const { return finer * (v[Quality] > 0.5f ? 4 : 2) * (sr < 32000 ? 2 : 1) / (sr > 64000 && v[Quality] < 0.5f ? 2 : 1); }

    // ---- message thread
    void insert (std::unique_ptr<Live>);                              // the next board; heard from the next block on
    void insertPedal (std::unique_ptr<Live>, int pedal);
    void collect();                                                    // throws away what the audio is done with
    static spice::World world (const Values&);
    static void knobs (const Values&, spice::V* vars);
    std::shared_ptr<const spice::Circuit> circuit() const { return shown; }
    const Tuning& tuning() const { return shownTuning; }
    void turn (int part, float scale);                                 // a part, by hand
    std::atomic<float> finger { 0 }; std::atomic<int> fingerSlot { -1 };       // a hand on a joint

    // ---- audio thread
    void ready (const Values&, const Clock&, bool settled = true);      // settled: the values belong together, nothing is still arriving
    void render (float* L, float* R, int n, const Values&, Clock);
    void noteOn (int note, float velocity); void noteOff (int note); void allOff (bool now); void pedal (bool down);
    void bend (float x) { bender = x; } void wheel (float x) { modwheel = x; } void press (float x) { pressure = x; }
    int sounding() const;

    Seen seen;

private:
    enum Stage { Off, Attack, Decay, Release };
    struct Envelope { Stage at = Off; float y = 0; void start() { at = Attack; } void stop() { if (at != Off) at = Release; } float go (float a, float d, float s, float r, float dt); };
    struct Voice { int note = -1; bool held = false, kept = false; float vel = 0, pitch = 69, target = 69, chance = 0, drift = 0, driftTo = 0, off = 0, pan = 0; unsigned age = 0; Envelope amp, cut; };
    struct Osc { spice::V ph { 0.0 }, last { 0.0 }; };

    void tick (const Clock&);
    void chunk (float* L, float* R, int n, Clock);
    void follow (); void arrive();
    void swap();
    void start (int voice, int note, float velocity, bool fresh);
    void batch (int b, float* outL, float* outR, int steps);
    void pedalRun (float* L, float* R, int steps);
    spice::V osc (Osc&, int wave, spice::V dt, spice::V width, spice::V* wrapped, spice::V* since, const spice::V* restart, const spice::V* restartSince);

    double sr = 48000; int os = 2; Values now {}, want {}; Space space; float level = -1;
    // Another sound, board or pedal: what plays fades out, everything changes at once, and the new one comes up. Ten thousandths of a second
    std::atomic<bool> abrupt { false }; bool fading = false, catching = false; float gate = 1; int hush = 0;      // hush: samples a new pedal gets to find its feet before it is heard
    std::unique_ptr<Live> live, pedalLive; int pedalNow = 0;
    std::atomic<Live*> next { nullptr }, nextPedal { nullptr }; std::array<std::atomic<Live*>, 16> done {};
    std::shared_ptr<const spice::Circuit> shown; Tuning shownTuning; Live* latest = nullptr;

    std::array<Voice, kVoices> voices; unsigned ages = 0; int newest = 0; std::vector<int> heldNotes; bool pedalDown = false; int modeSeen = -1;
    std::atomic<float> bender { 0 }, modwheel { 0 }, pressure { 0 }; float bendNow = 0, wheelNow = 0;
    int left = 0;                                                    // samples until the next tick
    double lfoPhase = 0, lfoBeat = 0; float lfoChance = 0; double pedalPhase = 0; float sag = 0, hum = 0; double lfoWas = 0, lfoNow = 0, humWas = 0, humNow = 0; std::uint32_t dice = 0x1234567;
    struct Lanes { int often = 1; Osc a, b; spice::V sub { 1.0 }, subLast { 0.0 }, dtA { 0.001 }, dtB { 0.001 }, dtA1 { 0.001 }, dtB1 { 0.001 }, amps { 1e-6 }, amps1 { 1e-6 }, amp { 0.0 }, amp1 { 0.0 }, width { 0.5 }, width1 { 0.5 }, panL { 0.5 }, panR { 0.5 }, jump { 0.0 }, was { 0.0 }, key { 0.0 }; bool on = false, swapped = false, fresh = false; };
    Lanes lanes[kBatches]; spice::Noise noise[kBatches]; spice::V dull[kBatches][2];
    spice::V supplyNow { 1.0 };
    std::vector<float> fir; std::array<std::vector<float>, 2> hist; int histAt = 0; std::array<float, 2> dcX {}, dcY {};
    std::array<spice::V, Seen::kNodes> low, high; int lookAt = 0;

    // A second pair of hands: voices five to eight on another core. The work is offered, and whoever gets to it first does it, so the
    // audio never waits for a thread that hasn't woken up. The sound is the same either way
    struct Helper { std::thread thread; std::atomic<unsigned> bell { 0 }; std::atomic<bool> open { false }, quit { false }; std::atomic<int> state { 0 }; int steps = 0; float l[512], r[512]; } helper; enum { Nothing, Offered, Taken, Ready };
    void help(); void together (float* l, float* r, int steps);
public:
    std::atomic<bool> alone { false }, steady { false };                              // for the tests: everything on one thread
};
} // namespace db
