// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// The circuit as a drawing: parts are moved by hand and their wires follow, a wire is pulled from one pin to another, and new
// parts come out of the tray. It arranges itself with code from Kelvin (see drawing/Tidy.h), whose looks and manners it
// also borrows. Everything done here is a change to the circuit's text, so the bench and the text always agree with it.
#include "Bench.h"
#include "../../../drawing/Schema.h"

namespace dbui
{
class Drawing : public juce::Component, public Synced
{
public:
    using P = juce::Point<float>;
    Drawing (DeadbugProcessor&, Bench&);
    ~Drawing() override;
    void sync() override;
    void paint (juce::Graphics&) override; void resized() override;
    void mouseMove (const juce::MouseEvent&) override; void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override; void mouseMagnify (const juce::MouseEvent&, float) override;
    bool keyPressed (const juce::KeyPress&) override;

    juce::String hint() const { return words; }                                    // what is under the mouse, in a sentence
    std::function<void()> onBigger; void setBigger (bool);

    // ---- what the hands do, also for the tests. False: it can't be done, and the note says why
    bool connect (const std::string& a, const std::string& b);                      // two joints, by name
    bool plugIn (int item, int pin, const std::string& node);                       // one end of one part to a joint
    bool cutWire (int wire);
    bool put (const std::string& kind, const std::string& value, tidy::Pt at, int shape, const std::vector<std::string>& nodes = {});
    bool putInto (int wire, const std::string& kind, const std::string& value, tidy::Pt at);      // a part with two ends, into a wire
    bool takeOut (const std::string& part);
    bool type (const std::string& part, const std::string& value);
    void turn (int item, int shape);
    void tidyUp(); void fit();

    P partAt (const juce::String& name) const, pinAt (const juce::String& name, int pin) const, valueAt (const juce::String& name) const, wireAt (const juce::String& node) const, slotAt (const juce::String& kind) const, screen (tidy::Pt) const;
    const schema::Plan& planned() const { return plan; } const tidy::Drawing& drawn() const { return d; } juce::String noteShown() const { return note; }

private:
    struct Target { enum Kind { None, Pin, Value, Body, Wire, Mark } kind = None; int item = -1, pin = -1, net = -1, wire = -1; bool operator== (const Target&) const = default; };
    struct Slot { std::string kind, value; const char* tip; };
    enum class Hand { None, Pan, Move, Wire, Turn, Carry };

    bool makeRoom(); void rebuild (bool fresh); void emptyHands(); void still (float scale);                            // still: everything that doesn't move, into a picture
    P cell (P screen) const { return (screen - origin) / unit(); } P at (P cell) const { return origin + cell * unit(); } float unit() const { return 10.f * zoom; }
    void zoomBy (float, P); Target under (P, float reach = 1) const; int netOf (const Target&) const; juce::Rectangle<float> box (const tidy::Rect&) const, valueBox (int item) const;
    juce::String valueText (int item) const, tell (const Target&) const; bool turns (int item) const;
    void symbol (juce::Graphics&, const schema::Item&, const spice::Part*, const std::string& type, int shape, P centre, float unit, float alpha) const;
    void wireColour (int net, juce::Colour&, float& glow) const; void paintTray (juce::Graphics&); void paintWires (juce::Graphics&); void paintHands (juce::Graphics&);
    int slotUnder (P) const; juce::Rectangle<float> slotBox (int) const;
    schema::Text text() const { return { proc.deck(), proc.solder() }; } std::vector<schema::Place> placed() const;
    bool change (schema::Text, std::vector<schema::Place> extra = {}); void remember(); void say (const juce::String&); void ownFirst (std::function<void()>);
    void letGo (P); void dropCarried (P);
    void partMenu (int item); void netMenu (const Target&, P); void emptyMenu (P); void binMenu (int item); void slotMenu (int slot); void show (juce::PopupMenu&);
    juce::PopupMenu partsMenu (std::function<void (std::string, std::string)>) const; void grow (const Target&, tidy::Pt, P);
    void ask (juce::Rectangle<float>, const juce::String& start, std::function<bool (const std::string&)>);
    void press (const juce::MouseEvent&);

    DeadbugProcessor& proc; Bench& bench; schema::Plan plan; tidy::Drawing d; std::shared_ptr<const spice::Circuit> live;
    unsigned seen = 0xffffffff, plans = 0; int boardSeen = -1; std::string deckSeen, editsSeen; bool mine = false;
    float zoom = 1; P origin; juce::Image picture; bool stale = true; float pictureScale = 0; std::vector<juce::String> values;
    std::vector<float> mean, swing; std::vector<std::vector<float>> hops;                         // hops: where each level wire steps over another
    Target over, from; int picked = -1; Hand hand = Hand::None; P downAt, mouseAt, originAt; bool dragging = false, big = false; int held = 0; bool finger = false;
    tidy::Drawing base; std::set<int> touched; tidy::Pt startAt, lastAt; int slot = -1, carryShape = 0; float factor = 1, factor0 = 1; int knobHeld = -1; Grip grip { proc };
    std::vector<Slot> slots; juce::String words, note; juce::uint32 noteUntil = 0; float phase = 0;
    juce::TextButton less { "-" }, more { "+" }, all { "Fit" }, tidy { "Tidy" }, volts { "Volts" }, bigger { "Bigger" }; std::unique_ptr<juce::TextEditor> typing;
};
} // namespace dbui
