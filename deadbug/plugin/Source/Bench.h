// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// The circuit itself, soldered together in the air over a sheet of copper, the way it is done when there is no time for a
// board: "dead bug" style. Every part can be turned, swapped or cut out, and a wire soldered between any two joints.
#include "Ui.h"

namespace dbui
{
// words and numbers that the bench and the drawing share
juce::String voltsText (double);
juce::String aboutPart (const spice::Deck&, int part, double value);     // "4.7k, a resistor"
const char* binNote (const std::string& model);                          // what is special about it; null when nothing is known
void shelves (juce::PopupMenu&, const std::vector<std::string>& types, const std::string& now, const std::function<void (std::string type, std::string model)>&);      // the parts bin as a menu, a heading for every kind
std::vector<std::string> family (const std::string& type);               // what can take its place on the board
juce::Colour ledLight (const std::string& model); juce::Colour ledBody (const std::string& model); float ledOn (const spice::Model&, float volts);
double valueNow (DeadbugProcessor&, const spice::Part&);                 // with the knobs where they are

class Bench : public juce::Component, public Synced
{
public:
    explicit Bench (DeadbugProcessor&);
    ~Bench() override;
    void sync() override;
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override; void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseDoubleClick (const juce::MouseEvent&) override;

    juce::String hint() const { return words; }                          // what is under the mouse, in a sentence
    juce::Point<float> partAt (const juce::String& name) const;          // for the tests
    juce::Point<float> jointAt (const juce::String& node) const;
    bool solder (const std::string& a, const std::string& b, const std::string& kind, const std::string& value);
    void setPart (const std::string& verb, const std::string& name, const std::string& rest);       // set, swap, cut, bend, tap
    void unset (const std::string& verb, const std::string& name);
    void swap (const std::string& name, const std::string& model);      // another one from the bin
    void putProbe (const std::string& node); void listen (const std::string& node);      // empty: where the drawing says
    std::string probeNode() const;
    int partsDrawn() const { return (int) items.size(); }

private:
    friend class Bench3;                                                 // the same with depth: it shows what is here, and passes on what hands do
    struct Bent { int slot, from, to; juce::Point<float> a, b; juce::String tag; };      // something soldered in by hand
    std::vector<Bent> bentWires() const; std::vector<std::pair<juce::Point<float>, juce::Point<float>>> tapWires() const;
    float ledNow (const std::string& part) const;                                       // how brightly it shines
    static juce::Point<float> turnedBy (juce::Point<float>, int turn); static juce::String jackName (const spice::Part&); static juce::Colour jackColour (const spice::Part&);
    int made = 0;                                                        // one more every time something is somewhere else

    struct Pin { int node; juce::Point<float> at, dir; };
    struct Item { int part; bool cut = false; float x = 0, y = 0; int turn = 0; std::vector<Pin> pins; juce::Rectangle<float> body; juce::String value; };
    struct Wire { int node; juce::Point<float> a, elbow, b; };

    void lay();                                                          // where everything goes
    void route();
    void draw();                                                         // everything that doesn't move, into a picture
    void drawPart (juce::Graphics&, const Item&) const;
    juce::String describe (int part) const; juce::String describeNode (int node) const;
    double valueOf (const spice::Part&) const;
    int partUnder (juce::Point<float>) const; int nodeUnder (juce::Point<float>, float reach = 11.f) const;
    int slotOf (int node) const;                                         // in the circuit that is playing
    juce::Point<float> nearest (int node, juce::Point<float> to) const;
    void askBend (int a, int b); void partMenu (int part); void nodeMenu (int node); void binMenu (int part);
    void lift();
    juce::Path cable (juce::Point<float> a, juce::Point<float> b, float sag) const;

    DeadbugProcessor& proc; unsigned seen = 0xffffffff; std::shared_ptr<const spice::Circuit> live; spice::Deck base; std::string text, soldered;
    std::vector<Item> items; std::vector<Wire> wires; std::vector<std::vector<juce::Point<float>>> joints; std::vector<char> rail; std::vector<double> railVolts; juce::Image picture, plate; bool stale = true;
    std::vector<float> mean, swing;                                      // of every node, smoothed
    int overPart = -1, overNode = -1, fromNode = -1, turning = -1; float factor0 = 1, factor = 1; juce::Point<float> downAt, mouseAt; bool wiring = false, holding = false; int held = 0; juce::String words; float phase = 0;
};
} // namespace dbui
