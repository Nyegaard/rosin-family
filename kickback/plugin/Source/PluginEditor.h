// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// The window: sixteen rows of steps on top, the bench with the circuit of one of them below. The bench, the drawing and the
// bench with depth are Deadbug's, see Rig.h
#include "../../../deadbug/plugin/Source/Bench3.h"
#include "../../../deadbug/plugin/Source/CircuitText.h"
#include "../../../deadbug/plugin/Source/Drawing.h"
#include "../../../deadbug/plugin/Source/ScaledEditor.h"
#include "../../../deadbug/plugin/Source/UserPresets.h"
#include "PluginProcessor.h"

namespace kbui
{
// The pattern: a pad for every drum, and its steps
class Grid : public juce::Component, public dbui::Synced
{
public:
    explicit Grid (KickbackProcessor& p) : proc (p) {}
    void sync() override; void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseMove (const juce::MouseEvent&) override; void mouseExit (const juce::MouseEvent&) override; void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    juce::String hint() const { return words; } std::function<void()> onChoose;      // another drum on the bench
    struct Spot { int drum = -1, step = -1; bool mute = false; bool operator== (const Spot&) const = default; };
    Spot under (juce::Point<float>) const; juce::Rectangle<float> cell (int drum, int step) const, pad (int drum) const, mute (int drum) const;
    static constexpr float kRow = 20, kPad = 106, kSteps0 = 134;
private:
    int length() const { return proc.patterns().length[(size_t) proc.pattern()].load(); }
    void tell (const Spot&); void stepMenu (const Spot&); void padMenu (int drum); void change (const std::function<void()>&); void strengthen (int drum, int step, int hit);
    KickbackProcessor& proc; juce::String words; Spot over; int painting = -1, row = -1, last = -1, playing = -1; std::vector<std::uint32_t> seen; std::array<int, kb::kDrums> lit {}; std::array<kb::Step, kb::kSteps> copied; juce::uint32 wheeled = 0; Spot wheelAt; float wheelLeft = 0;
};

// Drag it into the song: the pattern as notes
class DragOut : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit DragOut (KickbackProcessor& p) : proc (p) { setTooltip ("Drag this into your song, or to a folder: the pattern as notes, for the drum map"); setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
    void paint (juce::Graphics&) override; void mouseDrag (const juce::MouseEvent&) override; juce::File write() const;
private:
    KickbackProcessor& proc; bool out = false;
};

// What the voltage at the yellow probe did since the drum was last hit
class Trace : public juce::Component, public juce::SettableTooltipClient, public dbui::Synced
{
public:
    explicit Trace (KickbackProcessor& p) : proc (p) { setTooltip ("What the voltage at the yellow probe does after a hit. Right-click a joint on the bench to move the probe. Click here to see more time, or less"); }
    void sync() override; void paint (juce::Graphics&) override; void mouseUp (const juce::MouseEvent&) override { proc.scopeMode = 1 - proc.scopeMode.load(); }
    juce::String where;
private:
    KickbackProcessor& proc; std::vector<float> line; int drum = -1, from = -1, many = 0; float lo = -1, hi = 1; unsigned hits = 0, fresh = 0; double rate = 48000;
};
} // namespace kbui

class KickbackEditor : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit KickbackEditor (KickbackProcessor&);
    ~KickbackEditor() override;
    void paint (juce::Graphics&) override; void resized() override; bool keyPressed (const juce::KeyPress&) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override; void filesDropped (const juce::StringArray&, int, int) override;
    void mouseUp (const juce::MouseEvent&) override; void mouseMove (const juce::MouseEvent&) override; juce::PopupMenu about(); void more (juce::PopupMenu&, const std::string& joint);
    void showPage (int); void showView (int); void layers(); void tick() { timerCallback(); }
    dbui::Bench bench; dbui::Bench3 round; dbui::Drawing drawing; kbui::Grid grid; kbui::Trace trace; Sheet sheet; std::unique_ptr<fam::PresetMenu> presets;
    int carryDrum = -1; std::string carryJoint;              // the end of a wire that is on its way to another drum
    dbui::Panel& row() { return *rows[(size_t) proc.board()]; }
private:
    void timerCallback() override; void names(); void drumChanged(); void hang();
    KickbackProcessor& proc; dbui::Look look; juce::TooltipWindow tips { this, 700 };
    fam::PresetBox presetBox; juce::TextButton before { "<" }, after { ">" }, play { "Play" }, rec { "Record" }, undo { "Undo" }, redo { "Redo" }, text { "Circuit text" }, clean { "As drawn" }, view { "Drawing" }, deep { "3D" }, wipe { "Clear" }, copy { "Copy to..." }, keep { "Keep these" };
    std::array<juce::TextButton, kb::kPatterns> letters; juce::ComboBox length, whose; kbui::DragOut drag; std::array<juce::TextButton, 2> pages; std::vector<std::unique_ptr<juce::Component>> controls; std::vector<std::unique_ptr<dbui::Panel>> panels; std::vector<int> pageOf;
    std::array<std::unique_ptr<dbui::Panel>, kb::kDrums> rows; std::array<std::array<dbui::Knob*, 8>, kb::kDrums> knobs {}; std::unique_ptr<juce::Component> warning;
    int shown = -1, drumShown = -1, viewShown = -1; float size = 1; bool big = false; juce::String line, lineSeen; unsigned boardsSeen = 0xffffffff; juce::String joined, how; int whoseFor = -1;
};
