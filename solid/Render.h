// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// Draws one picture of a workbench with the graphics card: solid parts, wires, glass, light and shadows. It knows nothing about circuits or
// windows: somebody hands it a Frame. Grown out of the renderer in Hexwire. Here y is up, x to the right and z towards you.
#include "Shapes.h"
#include <cstdint>
#include <memory>
#include <string>

namespace solid
{
constexpr int kLive = 1024;                     // lights that wires and solder can carry: one for every joint and part
struct Strand { V3 at, n; float r, g, b, metal, rough, live; };      // a corner of a wire. live: which light it carries, or -1
struct Picture { int id = 0, wide = 0, high = 0, channels = 1; std::vector<std::uint8_t> data; };      // something printed. A new id for every new one

struct Frame
{
    struct Thing { Kind kind = kResistor; V3 at, x, y, z; std::array<V3, kTints> tint {}; unsigned chosen = 0; float glow = 0, hot = 0, clear = 1; };      // chosen: which tints aren't the shape's own. clear: less than 1 is a ghost
    struct Print { V3 at, x, y, z, colour; int cell = 0; Kind on = kSheet; float strength = 1; };     // from the sheet of labels
    struct Halo { V3 at, colour; float size = 1; };
    struct Lamp { V3 at, colour; };

    float time = 0; V3 eye, middle; M4 view, lens; float wide = 60, deep = 32;      // wide, deep: half the size of the board
    std::vector<Thing> things; std::vector<Print> prints; std::vector<Halo> halos; std::vector<Lamp> lamps; std::vector<Strand> loose;      // loose: wires that move
    std::array<std::array<float, 4>, kLive> live {};
    std::shared_ptr<const std::vector<Strand>> strands; int strandsId = 0;           // wires that stay
    std::shared_ptr<const Picture> board, labels; int columns = 8, rows = 32;        // board: red is paint, green is how much light gets there, blue is flux. labels: cells next to each other
};

class Renderer
{
public:
    Renderer(); ~Renderer();
    bool start();                                              // with the context at hand. false: this graphics card can't do it, see trouble()
    void draw (const Frame&, int wide, int high);               // onto whatever is bound now
    void again (int wide, int high);                           // the last one once more, for next to nothing
    std::vector<std::uint8_t> copy (int wide, int high);       // the last one as red, green, blue and one more byte, bottom row first. Read from a sheet of its own: a window that nobody sees may have nothing in it
    void stop();
    const char* trouble() const { return problem.c_str(); }
private:
    struct Inside; std::unique_ptr<Inside> in; std::string problem;
};
} // namespace solid
