// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// Sixteen circuits and somebody to hit them. Each drum is solved by itself, four machines at once (the four lanes of the
// solver), and only while there is something to hear. What the original shares, they share: the accent line, the hiss,
// and six square waves that never stop. Wires soldered from one drum to another make them go in step.
#include "../../../spice/Board.h"
#include "../../../deadbug/plugin/Source/Space.h"
#include "Kit.h"
#include "Pattern.h"
#include <atomic>
#include <memory>
#include <thread>

namespace kb
{
inline constexpr int kLanes = 4, kWires = 4, kChunk = 32, kMost = 8; inline constexpr float kSoft = 0.4f;      // kSoft: a soft step, as a velocity. kWires: how many a drum can have to other drums. kMost: hits a drum can take in one chunk

struct Clock { double bpm = 120, beat = 0; bool running = false; };

struct Wire { int a = -1, b = -1; std::string from, to; double ohms = 10000; };      // from a joint of one drum to a joint of another
std::vector<Wire> readWires (const std::string&); std::string writeWires (const std::vector<Wire>&);

struct Board                                         // a circuit with the power on. Made on the message thread, handed to the audio thread whole
{
    std::shared_ptr<const spice::Circuit> circuit; std::unique_ptr<spice::Batch> batch, rest;      // rest: what it goes back to if it goes up in smoke
    std::unique_ptr<std::atomic<float>[]> scales;    // parts turned by hand, while it plays
    double strike = 1e-3, squares[6] { 1, 1, 1, 1, 1, 1 }, times = 1, apart = 0; bool metal = false;      // how long a hit holds its line, how often and how far apart, whether the six squares are in it, and their pitches against the usual ones
    int drum = 0, send = -1; bool same = false;      // same: only something soldered, so the voltages can stay
    struct End { int slot = -1, wire = -1; double ohms = 0; } ends[kWires];      // wires to other drums: which joint, and which wire of the list
    static std::unique_ptr<Board> make (const std::string& deckText, const std::string& edits, int drum, double step, const spice::World&, const spice::V* vars, const std::vector<Wire>& wires = {}, std::string* problem = nullptr);
};
std::string withWires (const std::string& deckText, int drum, const std::vector<Wire>&);      // the wires to other drums, written into the circuit
inline constexpr double kLine = 5000;                // a wire is a line that is one step long; this is its wave resistance

struct Seen                                          // for the window: what the chosen drum is doing
{
    static constexpr int kNodes = 192, kScope = 32768;
    std::atomic<float> lo[kNodes] {}, hi[kNodes] {}; std::atomic<int> board { -1 }; std::atomic<const void*> circuit { nullptr };
    std::atomic<int> probe { -1 }; std::atomic<float> trace[kScope] {}, phase[kScope] {}; std::atomic<int> head { 0 };      // phase: 1 where it was struck
    std::atomic<int> of { -1 }, ofProbe { -1 }, ofJoints { 0 }; std::atomic<unsigned> fresh { 0 };      // whose curve that is, at which joint of how many. Counts up when it starts over
    std::atomic<float> supply { 1 }, load { 0 }, rounds { 0 }, loud { 0 }; std::atomic<int> voices { 0 }, smoke { 0 };
    std::atomic<float> glow[kDrums] {};              // how loud each drum is
    std::atomic<unsigned> hits[kDrums] {};           // counts
    std::atomic<int> step { -1 }; std::atomic<float> beat { 0 };
};

class Engine
{
public:
    Engine(); ~Engine();
    void prepare (double rate, const Values&);
    int over (const Values& v) const { return finer * (v[Quality] > 0.5f ? 4 : 2) * (sr < 32000 ? 2 : 1) / (sr > 64000 && v[Quality] < 0.5f ? 2 : 1); }
    double step (const Values& v) const { return 1.0 / (sr * over (v)); }
    int finer = 1;                                   // for the tests: steps this many times shorter, 8 at most

    // ---- message thread
    void insert (std::unique_ptr<Board>);
    void insertPedal (std::unique_ptr<Board>, int pedal);
    void collect();                                  // throws away what the audio is done with
    static spice::World world (const Values&);
    static void knobs (const Values&, int drum, spice::V*);
    static void pedalKnobs (const Values&, spice::V*);
    void turn (int drum, int part, float scale);     // a part, by hand
    std::shared_ptr<const spice::Circuit> circuit (int drum) const { return shown[(size_t) drum]; }
    std::atomic<float> finger { 0 }; std::atomic<int> fingerSlot { -1 };       // a hand on a joint of the chosen drum
    std::atomic<int> chosen { 0 };                   // the drum on the bench
    std::atomic<unsigned> wires[kDrums] {};          // who is soldered to whom, one bit each

    // ---- audio thread
    struct Outs { float* L = nullptr; float* R = nullptr; };
    void render (float* L, float* R, int n, const Values&, Clock, bool sequence, const Outs* outs = nullptr);      // outs: drums with an output of their own
    static float voltsOf (float velocity); static float velocityOf (float volts); static float touchOf (float velocity) { return std::min (1.f, velocity / 0.6f); }      // below 3.6 V half of these circuits don't answer at all, so a softer touch than that also turns the drum down
    void hit (int drum, float velocity, float tune, int when) { push (drum, voltsOf (velocity), touchOf (velocity), tune, when); } void push (int drum, float volts, float touch, float tune, int when);      // when: samples into the next block. A key hit at 100 of 127 is a little more than a plain step
    void silence();
    void skip (int drum, long long step) { skipped[(size_t) drum] = step; }      // that step of the pattern has just been played by hand
    bool sounding() const;
    static inline int hands = -1;                    // helpers beside the sound's own thread. Below 0: as many as suit this computer
    std::atomic<bool> alone { false }, record { false };             // alone: everything on one thread, for the tests and for exports

    Patterns patterns; Seen seen;

private:
    struct Hit { int when; float volts, touch, tune; };
    struct Squares { spice::V ph[6], last[6]; };
    struct Drum
    {
        std::unique_ptr<Board> board; std::atomic<Board*> next { nullptr }; bool awake = false, moved = true; double quiet = 0, tune = 0; float gate = 1; enum { Stays, Swaps, Stops, Sleeps }; int ending = Stays;      // why it is on its way out
        std::array<Hit, kMost> hits; int count = 0; spice::V since { 1.0 }, volts { 4.0 }, late { 0.0 }; spice::Noise noise; spice::V dull { 0.0 }, dark1 { 0.0 }, dark2 { 0.0 }, dc { 0.0 };
        Squares squares; spice::V wave[kWires]; spice::V k[spice::kVars]; spice::V left { 0.5 }, right { 0.5 }; bool fresh = true; double touch = 1, touchTo = 1;
        float l[kChunk * 32], r[kChunk * 32]; float peak = 0; float slept = 0;
    };
    struct Down { std::array<std::vector<float>, 2> hist; int at = 0; std::array<float, 2> x {}, y {}; };      // back to the host's rate

    void chunk (float* L, float* R, int n, const Clock&, bool sequence, const Outs*, int offset);
    void sequence (int n, const Clock&); void strike (int drum, const Hit&);
    void swap(); void ready (Drum&, int drum, int n);
    void run (const int* who, int count, int n);
    void down (Down&, const float* l, const float* r, float* L, float* R, int n);
    void pedal (float* l, float* r, int steps);
    void wakeUp (Drum&, int drum);

    double sr = 48000; int os = 2; Values now {}; spice::World worldNow; db::Space space; float level = -1; std::vector<Hit> waiting[kDrums]; static constexpr int kPast = kChunk * 64; spice::V choke[kPast]; long long ticks = 0;      // choke: what the closed hat told the open one, read back exactly one chunk late, so that the two can be worked out side by side
     std::uint32_t dice = 0x2345671; std::array<long long, kDrums> skipped {}; bool fine = false;
    std::array<Drum, kDrums> drums; std::array<std::shared_ptr<const spice::Circuit>, kDrums> shown; std::array<Board*, kDrums> latest {};
    std::unique_ptr<Board> pedalBoard; std::atomic<Board*> nextPedal { nullptr }; int pedalNow = 0; float pedalIn = 0; double pedalPhase = 0; std::array<std::atomic<Board*>, 48> done {};
    std::vector<float> fir; Down clean, dirty; std::array<Down, kDrums> own; spice::V low[Seen::kNodes], high[Seen::kNodes]; int lookAt = 0; float hertz[6] {}; spice::V pitch[6];
    std::vector<float> wetL, wetR;

    // More hands: whoever is free takes the next drum, so the audio never waits for a thread that hasn't woken up. The sound is the same either way
    struct Job { int who[kDrums]; int count = 0, weight = 0; }; Job jobs[kDrums]; int jobCount = 0, jobLength = 0;
    std::vector<std::thread> helpers; std::atomic<unsigned> bell { 0 }; std::atomic<bool> open { false }, quit { false }; std::atomic<std::uint64_t> ticket { 0 }; std::atomic<int> finished { 0 };
    void help(); bool takeOne(); void together();
};
} // namespace kb
