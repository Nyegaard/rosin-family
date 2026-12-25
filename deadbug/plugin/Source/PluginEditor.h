// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "Bench3.h"
#include "Drawing.h"
#include "Instruments.h"
#include "ScaledEditor.h"
#include "UserPresets.h"

// The circuit as text, over the bench: read it, change it, power it on
class Sheet : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    explicit Sheet (DeadbugProcessor&);
    void open(); void paint (juce::Graphics&) override; void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray&) override; void filesDropped (const juce::StringArray&, int, int) override;
    void show (const juce::String& text); bool power(); juce::TextEditor editor; juce::String message;
private:
    DeadbugProcessor& proc; juce::TextButton on { "Power on" }, load { "Open a file..." }, save { "Save as..." }, close { "Back to the circuit" }; std::unique_ptr<juce::FileChooser> chooser; bool bad = false;
};

class DeadbugEditor : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit DeadbugEditor (DeadbugProcessor&);
    ~DeadbugEditor() override;
    void paint (juce::Graphics&) override; void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray&) override; void filesDropped (const juce::StringArray&, int, int) override;
    void mouseUp (const juce::MouseEvent&) override; void mouseMove (const juce::MouseEvent&) override; juce::PopupMenu realBoards(); juce::PopupMenu about();      // click the name: what this is, whose work is in it, what you may do with it
    void showPage (int); void showView (int); void layers(); void tick() { timerCallback(); }
    dbui::Bench bench; dbui::Bench3 round; dbui::Drawing drawing; dbui::Scope scope; dbui::Plot plot; Sheet sheet; std::unique_ptr<fam::PresetMenu> presets;
private:
    void timerCallback() override; void names();
    DeadbugProcessor& proc; dbui::Look look; juce::TooltipWindow tips { this, 700 };
    fam::PresetBox presetBox; juce::TextButton before { "<" }, after { ">" }, play { "Play" }, undo { "Undo" }, redo { "Redo" }, text { "Circuit text" }, clean { "As drawn" }, view { "Drawing" }, deep { "3D" }; juce::ComboBox phrase;
    std::array<juce::TextButton, 6> boards; juce::TextButton real { "Real synths" }; std::array<juce::TextButton, 2> pages; std::vector<std::unique_ptr<juce::Component>> controls; std::vector<std::unique_ptr<dbui::Panel>> panels; std::vector<int> pageOf; juce::MidiKeyboardComponent keyboard;
    std::array<dbui::Knob*, 4> filter {}, bends {}; dbui::Panel* filterPanel = nullptr; int shown = -1, boardShown = -1, viewShown = -1; bool big = false; juce::String line, lineSeen, bendsSeen; std::unique_ptr<juce::Component> warning;
};
