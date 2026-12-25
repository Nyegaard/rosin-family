// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// What the parts of a circuit look like with depth: in millimetres, z is up, and x runs along whatever has two ends. The way they are built,
// most of their measurements and the colours are after Kelvin (crates/render/src/model3d/synth), https://github.com/hridaya423/kelvin.
// Radio valves, metal cans, sockets, potentiometers and the test probe are our own.
#include "Geo.h"
#include <vector>

namespace solid
{
struct Finish { V3 colour; float metal = 0, rough = 0.45f, solid = 1; bool operator== (const Finish&) const = default; };      // solid: less than 1 is glass
enum Tint { kOwn, kBand1, kBand2, kBand3, kBand4, kSkin, kGlow, kTints };             // which colour somebody else may choose. kGlow: shines by itself
struct Corner { V3 at, n; float u = 0, v = 0; };
struct Piece { Finish finish; Tint tint = kOwn; std::vector<Corner> corners; };       // three corners to a triangle
struct Shape { std::vector<Piece> pieces; V3 low, high; };

struct Stand                                                                          // where something is, and which way its own x, y and z go
{
    V3 origin, x { 1, 0, 0 }, y { 0, 1, 0 }, z { 0, 0, 1 };
    V3 operator() (V3 p) const { return origin + x * p.x + y * p.y + z * p.z; }
    bool mirrored() const { return dot (across (x, y), z) < 0; }
    static Stand turned (V3 origin, float angle) { const float s = std::sin (angle), c = std::cos (angle); return { origin, { c, s, 0 }, { -s, c, 0 }, { 0, 0, 1 } }; }
    static Stand along (V3 centre, V3 axis) { const V3 up = std::abs (axis.z) > 0.5f ? V3 { 1, 0, 0 } : V3 { 0, 0, 1 }; return { centre, up, across (axis, up), axis }; }      // its z runs along the axis
};

using P2 = std::array<float, 2>; using Ring = std::vector<P2>;
class Builder
{
public:
    void triangle (const Finish&, Tint, V3 a, V3 b, V3 c);
    void quad (const Finish&, Tint, V3 a, V3 b, V3 c, V3 d);
    void loft (const Finish&, Tint, const Stand&, const std::vector<std::pair<Ring, float>>& rings, bool capLow, bool capHigh);      // a skin over rings, each at its own height
    void extrude (const Finish&, Tint, const Stand&, const Ring&, float z0, float z1);
    void box (const Finish&, Tint, const Stand&, V3 low, V3 high);
    void body (const Finish&, Tint, const Stand&, P2 centre, P2 size, float z0, float z1, float corner, float bevel);                // moulded, with soft edges
    void revolve (const Finish&, Tint, const Stand&, const std::vector<P2>& profile, int sides, bool closed = true);                 // turned on a lathe: radius and height, step by step
    void shell (const Finish&, Tint, const Stand&, float radius, float z0, float z1, float from, float to, int steps);              // part of a skin around something round
    void tube (const Finish&, Tint, const std::vector<V3>& path, float radius, int sides);
    void ribbon (const Finish&, Tint, const Stand&, const std::vector<P2>& path, float thick, float wide);                          // sheet metal, bent
    Shape done() const;                                                                                                             // smooth where it is round, sharp where it is an edge
private:
    struct Group { Finish finish; Tint tint; std::vector<std::array<V3, 3>> triangles; }; std::vector<Group> groups;
    std::vector<std::array<V3, 3>>& group (const Finish&, Tint);
};
Ring circle (float radius, int sides); Ring rounded (float wide, float tall, float radius, int steps);
void tube (std::vector<Corner>&, const std::vector<V3>& path, float radius, int sides);      // the same, straight into corners
std::vector<V3> bent (const std::vector<V3>& corners, float radius);                         // a wire that is bent at them rather than folded

V3 band (int digit);                                                                         // 0 to 9: black, brown, red ...
std::array<V3, 4> bands (double ohms);                                                       // of a resistor: two digits, how many noughts, five percent

enum Kind { kResistor, kFilm, kDisc, kElectrolytic, kCoil, kGlassDiode, kPlasticDiode, kLed, kTransistor, kCan, kPowerCan, kChip, kNoval, kOctal, kBottle, kModule, kSource, kJack, kPot, kCap, kSolder, kBlob, kHole, kProbe, kFinger, kSheet, kCurve, kWrap, kKinds };
const Shape& shape (Kind);                                                                   // made once. kSheet, kCurve, kWrap: something to print on, one wide and one high; the last two lie around something with a radius of 1, along it and across it
constexpr float kCurveAngle = 0.9f, kWrapAngle = 1.6f;      // how far around they go
namespace size { constexpr float filmWide = 5.1f, filmDeep = 3.3f, filmTall = 4.f, chipWide = 6.35f, chipLong = 9.8f, chipTall = 3.3f, moduleWide = 9.1f, moduleDeep = 6.3f, moduleTall = 5.6f, transistorTall = 4.7f, sourceTall = 1.5f, canTall = 4.2f, potWide = 3.3f, potTall = 1.9f; }
} // namespace solid
