// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// A circuit as text, the way SPICE has read it since the seventies: one part per line, its kind given by the first letter
// of its name, then the nodes it sits between, then its value.
//
//   R1 in out 10k          resistor            Q1 c b e 2N3904      transistor
//   C1 out 0 22n           capacitor           D1 a k 1N4148        diode
//   L1 a b 18m             coil                J1 d g s J201        JFET          M1 d g s b 2N7000   MOSFET
//   V1 n 0 9               voltage source      I1 a b 1m            current source
//   E1 p m a b 20 LIM=9    amplifier (volts)   G1 p m a b 1m        amplifier (current)
//   X1 plate grid cathode 12AX7                X2 + - vcc vee out TL072           X3 a b NAME: a .subckt
//   X4 + - bias vcc vee out LM13700            an amplifier whose strength is the current into its bias pin (an OTA)
//   X5 + - vcc vee out LM3900                  an amplifier that compares two currents, not two voltages (a Norton amplifier)
//   X6 a k p q VTL5C3                          a lamp from a to k and, between p and q, a resistor that falls when it shines (a vactrol)
//   S1 a b arm 3 RO=1MEG   a contact that an arm turns past: a resistor from a to b that is all there when the voltage of arm is 3, and gone a volt away on either side (a scanner)
//
// Suffixes are SPICE's own: t g meg k m u n p f. So 1M is a thousandth; a million is 1MEG.
// What isn't SPICE: V and I can carry a signal of the synth (OSCA, OSCB, SUB, NOISE, CUT, AMP, IN, KEY, LFO, HUM, SUPPLY) or
// of the drum machine (ACCENT, PINK, WHITE, TRIG, SQ1 to SQ6, CHOKE, and WIRE1 to WIRE4 for what is soldered to another drum),
// values in {braces} can use the knobs, and a few dot-lines say where the sound comes out (.out), which node bends the
// pitch (.sense), how much current CUT may carry (.tune), what the knobs are called here (.knob), which of them the
// instrument it follows never had (.ours), which node other circuits hear as CHOKE (.send), and which op-amps never come
// near their rails (.calm), so that they can be solved as straight lines, which op-amps are comparators that only ever jump
// from one side to the other (.flip), where Cutoff isn't a frequency (.percent), how long a hit lasts and how often it comes (.strike, and KEY2 for the last of them) the pitches of the six square waves (.metal)
// and how long it has been switched on before the first hit, where something in it never stops (.warm).
// A field-effect transistor's .model can say how far its VTO strays with the serial number (SPREAD): 1 is as usual, 0 is one that somebody trimmed by hand.
#include "Simd.h"
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace spice
{
enum Sig { sOne, sSupply, sOscA, sOscB, sSub, sNoise, sCut, sAmp, sIn, sKey, sLfo, sHum, sAccent, sPink, sSq1, sSq2, sSq3, sSq4, sSq5, sSq6, sChoke, sWire1, sWire2, sWire3, sWire4, sTrig, sWhite, sKey2, kSigs };
enum Var { vRes, vDrive, vShape, vCut, vAmount, vTone, vBend1, vBend2, vBend3, vBend4, vWheel, kVars };

struct Expr                                 // a value with knobs in it, as a small program for a stack
{
    enum Op : std::uint8_t { Num, Knob, Add, Sub, Mul, Div, Pow, Neg, Min, Max, Exp, Ln, Sqrt, Abs };
    struct Step { Op op; double x = 0; int var = 0; };
    std::vector<Step> code;
    unsigned uses = 0;                      // which knobs, one bit each
    Expr() = default;
    explicit Expr (double x) { code.push_back ({ Num, x }); }
    bool plain() const { return code.size() == 1 && code[0].op == Num; }
    V eval (const V* vars) const;           // in Board.cpp, with everything else that needs the vectors
    double at (const V* vars) const;
    double fixed() const;                   // the same with all knobs at nothing, on any computer
};

struct Model
{
    std::string name, type;                 // type in capitals: D, NPN, PNP, NJF, PJF, NMOS, PMOS, TRIODE, OPAMP, OTA, NORTON, OPTO
    std::map<std::string, double> p;
    double get (const char* key, double otherwise) const { const auto i = p.find (key); return i == p.end() ? otherwise : i->second; }
};

struct Part
{
    char kind = 'R';                        // R C L V I E G D Q J M S, T (valve), U (op-amp), O (OTA), N (Norton amplifier), H (a lamp and a light-dependent resistor)
    std::string name;
    std::vector<int> n;                     // nodes, by number in Deck::nodes
    Expr value { 0.0 };
    double lim = 0, ro = 0;                 // for E: where it stops, and its own resistance. For S: its resistance when it touches
    std::string model;
    int sig = sOne;
    double scale = 1;                       // turned up or down by hand
    int bend = 0;                           // 1 to 4: soldered in by hand, its strength is a knob
    float x = -1, y = -1; int turn = 0;     // where it is on the bench
    int line = 0;
};

struct Joint { int node; float x, y; };
struct Knob { std::string name, tip; bool ours = false; };       // what a knob on the panel is called on this board. ours: the real one had none like it
struct Complaint { int line; std::string text; };

struct Deck
{
    std::string title;
    std::vector<std::string> nodes { "0" };
    std::vector<Part> parts;
    std::map<std::string, Model> models;
    std::map<std::string, Expr> params;
    std::vector<Joint> joints;
    std::vector<Complaint> errors, notes;   // errors: it won't run. notes: it runs, but something was read differently

    int outP = -1, outN = 0; double outGain = 1;
    int senseA = -1, senseB = -1, senseCut = -1;    // nodes that bend the oscillators and the cutoff, one volt per octave
    int sendFrom = -1;                              // the node that other circuits hear as CHOKE
    std::vector<std::string> calm;                  // op-amps that never come near their rails
    std::vector<std::string> flips;                 // op-amps that only ever say yes or no, and look at what they compare between two steps (.flip)
    void straighten();                              // makes plain amplifiers of those: a good deal quicker, and the same as long as it is true
    int tapFrom = -1;                               // the part (an E or G) whose input is what you hear, so the lead can be moved
    Knob knob[vTone + 1];                           // by Var
    double clock = 0;                               // above 0: the whole circuit runs slower or faster with the key. This many Hz is one round
    bool percent = false;                           // .percent: Cutoff moves something here that isn't a frequency, so it is shown in per cent
    double longest = 2.5e-6;                        // and the longest step it may take then, in its own seconds: .clock 2960 2.5u
    double vntol = 3e-4;                            // .options vntol: how near the voltages have to come before a step counts as solved
    double predict = 1;                             // .options predict: 1 guesses that a voltage goes on the way it went, 0 that it stays. Hiss goes nowhere
    double tuneLo = 0, tuneHi = 0;                  // the range of the CUT current, in amps; 0 = the deck doesn't use it
    bool tuneFine = false;                          // .tune 1u 1m fine: listen in the middle as well, for what bends there
    double strike = 1e-3;                           // .strike 2m: how long KEY stays down and TRIG stays up when a drum is hit
    int strikes = 1; double apart = 0;              // .strike 1m 3 10m: three times, ten milliseconds from one to the next. KEY2 goes down once more after the last
    double warm = 0;                                // .warm 1.2: switched on this many seconds before the first hit, for what never stops and needs a while to get going
    std::array<double, 6> metal {};                 // .metal f1 to f6: the pitches of SQ1 to SQ6, where they aren't the usual ones
    bool tuneEven = false;                          // .tune 1u 1m even: spread over the knob as it is, for what has no one pitch to follow

    int node (const std::string& name);             // makes it if it isn't there
    int find (const std::string& name) const;
    int part (const std::string& name) const;
    const Model* model (const std::string& name) const;     // the deck's own, else one from the parts bin
};

Deck read (const std::string& text);
bool number (const std::string& word, double& out);          // 22nF is 22e-9, and 4k7 is 4700 (SPICE itself would drop the 7)
std::string write (double value);                            // 22000 is 22k
const std::vector<Model>& bin();                             // the parts bin
std::string lower (std::string);
std::string upper (std::string);

// What was done to a board by hand, one line each. Kept as text, so it can be saved and read:
//   set R1 22k | swap Q3 AC127 | cut C2 | bend 1 R out cva 10k | tap b1 b2
struct Edits
{
    std::vector<std::string> lines;
    static Edits from (const std::string& text);
    std::string text() const;
    void put (const std::string& verb, const std::string& subject, const std::string& rest);    // replaces one like it
    bool drop (const std::string& verb, const std::string& subject);
    std::string get (const std::string& verb, const std::string& subject) const;
    void apply (Deck&) const;
};
} // namespace spice
