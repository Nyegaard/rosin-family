// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// The solver. A Circuit is a deck made ready to run: which nodes are unknown, in what order to eliminate them, and the
// list of multiplications that takes. A Batch is four copies of it running side by side, each with its own parts.
//
// The method is SPICE's: every capacitor and coil becomes a resistor and a current source for the length of one step
// (trapezoidal), every transistor, diode and valve a straight line through where it is now, the lot goes into one matrix,
// and Newton's method goes round until the voltages agree with the curves. What is different is what it takes to do it
// in time: the steps have one length, the nodes that only touch straight parts are eliminated beforehand (their share
// changes only when a knob turns), the order of elimination is worked out once, and four voices share every instruction.
#include "Deck.h"
#include <array>
#include <atomic>
#include <complex>
#include <memory>

namespace spice
{
struct Pins { int n = 0; int slot[5] {}, row[5] {}; int pos[5][5] {}; };    // row and pos are -1 where there is nothing to solve

class Circuit
{
public:
    explicit Circuit (Deck);
    bool ok() const { return deck.errors.empty(); }

    Deck deck;
    int known = 1, unknown = 0, straight = 0, slots = 1;     // voltages: ground, then those given by a source, then the unknown; of these the straight ones first
    std::vector<int> slot;                                   // deck node -> voltage slot
    std::vector<int> nodeOf;                                 // and back
    unsigned knobs = 0;                                      // which knobs change a part's value
    int nPos = 0, nVals = 0;

    struct Stamp { int pos, val; double sign; };
    struct Given { int row, slot, val; double sign; };
    struct Linear { char kind; int part, a, b, val, val2; };           // a, b: voltage slots
    struct Cap { int part, a, b, ra, rb, val; double farads; };        // part -1: inside a transistor
    struct Coil { int part, a, b, ra, rb, val; };
    struct Source { int part, slot; };
    struct Current { int part, ra, rb, val; };                         // val >= 0: a voltage source that isn't tied to ground
    struct Row { int ik, row, first, count; };
    struct Update { std::uint16_t kj, ij; };
    struct Pivot { int diag, first, count, ufirst, ucount; };
    struct Upper { std::uint16_t pos, col; };
    std::vector<Stamp> stamps; std::vector<Given> givens; std::vector<Linear> linears; std::vector<Cap> caps; std::vector<Coil> coils;
    std::vector<Source> sources; std::vector<Current> currents;
    std::vector<Pivot> pivots; std::vector<Row> rows; std::vector<Update> updates; std::vector<Upper> uppers;
    std::vector<int> diags;

    int where (int r, int c) const { return table[(size_t) (r * unknown + c)]; }
    Pins pins (const Part&) const;

private:
    void arrange();
    std::vector<int> table;                                  // dense lookup of the sparse matrix, only used while building
};

struct World                                                 // what all parts of one instrument share
{
    double celsius = 27, tolerance = 0;                      // tolerance 0: every part is exactly what it says. 1: the box of leftovers
    unsigned serial = 1;
    bool operator== (const World& o) const { return celsius == o.celsius && tolerance == o.tolerance && serial == o.serial; }
};

class Batch
{
public:
    Batch (std::shared_ptr<const Circuit>, int firstLane);
    const Circuit& circuit() const { return *c; }

    // ---- between steps: anything that isn't a signal
    void setStep (V seconds);                                // the length of a step may differ between lanes
    void refresh (const V* vars, const World&, const std::atomic<float>* scales);      // cheap when nothing has changed
    // ---- one step
    void step (const V* sig);
    void settle (const V* sig);                              // finds where it rests with these signals, as SPICE does before it starts
    void adopt (const Batch& before);                        // takes over the voltages of a circuit with the same node and part names
    void restart (int lane, const Batch& from);              // one lane, after it went up in smoke

    void touch (int slotIndex, double siemens, V volts);     // a finger on a joint: a poor resistor to whatever the hand picks up

    V node (int deckNode) const { return deckNode < 0 ? V (0.0) : v[(size_t) c->slot[(size_t) deckNode]]; }
    V out() const { return (node (c->deck.outP) - node (c->deck.outN)) * c->deck.outGain; }
    V voltage (int slotIndex) const { return v[(size_t) slotIndex]; }

    // ---- the small-signal circuit around where it is now, for the picture of the filter
    struct Response { std::vector<double> G; int n = 0; };
    void response (int lane, const double* sigWeights, const double* hz, int count, std::complex<double>* out) const;

    int rounds = 0; long long total = 0, steps = 0;          // how often Newton went round
    int troubled = 0;                                        // steps that didn't settle in time
    double theta = 0.505;
    bool ease = false;                                       // a step that goes back and forth between the rails of an op-amp: halfway from now on
    int most = 14;                                           // rounds per step, at most
    double close = 3e-4;                                     // volts: near enough

private:
    struct Diode { Pins p; int part; V is, a, vt, crit, gmin; double bv; V vd; double nbv = 0.026; };
    struct Bjt { Pins p; int part; double s; V is, a, vt, crit, ibf, ibr, ivaf; V be, bc; };
    struct Fet { Pins p; int part; double s; bool junction; V vto, beta, lambda, is, a, vt, crit; V gs, gd; };
    struct Triode { Pins p; int part; V mu, ex, kg, kp, kvb, rgi, mu1, kg2, kp1; V pk, gk; };
    struct Opamp { Pins p; int part; V w; double go, head, slew; bool flips; V y, d1, x, d0, gain, hist, mid, swing, d, per, live; };
    struct Limited { Pins p; int part; double lim, go; V gain, d; };
    struct Ota { Pins p; int part, top; double head, vt, a, k; V is, off, ratio, crit; V d, b, y, hi, lo, near; };
    struct Norton { Pins p; int part, top; double head, low, go, bf, iq, c, leak, vt, a; V is, ratio, crit; V x, gain, hist, mid, swing, vp, vn, edge, gmost; };
    struct Cell { Pins p; int part; V is, a, vt, crit; double slope, dark, rise, fall; V per, vd, lit, g; };      // a lamp and, across from it, a resistor that listens to its light
    struct Contact { Pins p; int part; double on; V g; };                                                       // a resistor that comes and goes with where the arm is
    struct Lin3 { V i[3]; V g[3][3]; };

    static void curve (const Diode&, V vd, V& i, V& g);
    static void curve (const Bjt&, V be, V bc, V& ic, V& ib, V& cbe, V& cbc, V& bbe, V& bbc);
    static void curve (const Fet&, V gs, V ds, V& id, V& gm, V& gds);
    static void curve (const Ota&, V d, V b, V y, V near, V& i, V& gd, V& gb, V& gy, V& ib, V& gib);
    static void curve (const Norton&, V vp, V vn, V& ip, V& gp, V& im, V& gmp, V& gmn, V& in, V& gn);
    static void curve (const Triode&, V pk, V gk, V& ip, V& gp, V& gg, V& ig, V& ggg);
    void devices (const World&);
    void statics();
    int newton();
    void load();
    double miss() const;

    std::shared_ptr<const Circuit> c;
    int first;
    std::vector<V> v, before, rhs, rhs0, W, base, D, vals, gains;
    std::vector<V> cv, ci, li, lv, amounts;                  // capacitor volts and amps, coil amps and volts, source sizes
    std::vector<Diode> diodes; std::vector<Bjt> bjts; std::vector<Fet> fets; std::vector<Triode> triodes; std::vector<Opamp> opamps; std::vector<Limited> limits; std::vector<Ota> otas; std::vector<Norton> nortons; std::vector<Cell> cells; std::vector<Contact> contacts;
    std::vector<V> z1, z2, to1, to2, go1, go2;                         // how far off each part is, in standard deviations, and where that is going: another serial number slides in
    bool sliding = false;
    std::vector<float> scaleNow;
    std::vector<V> partValue;
    V h { 1.0 / 192000 }; V varsNow[kVars]; World worldNow; bool fresh = true, newStep = true;
    int touched = -1; double skin = 0; V hand { 0.0 };
};
} // namespace spice
