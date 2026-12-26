// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "Ui.h"

// The circuit as text, over the bench: read it, change it, power it on
class Sheet : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    explicit Sheet (Rig&);
    void open(); void paint (juce::Graphics&) override; void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray&) override; void filesDropped (const juce::StringArray&, int, int) override;
    void show (const juce::String& text); bool power(); juce::TextEditor editor; juce::String message;
private:
    Rig& proc; juce::TextButton on { "Power on" }, load { "Open a file..." }, save { "Save as..." }, close { "Back to the circuit" }; std::unique_ptr<juce::FileChooser> chooser; bool bad = false;
};
