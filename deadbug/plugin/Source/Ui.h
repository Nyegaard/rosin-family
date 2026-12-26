// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// Colours, look and the small controls the window is built from: a pale instrument panel of the seventies
#include <juce_audio_utils/juce_audio_utils.h>
#include "HostMenu.h"
#include <Rig.h>

namespace dbui
{
namespace col
{
    inline const juce::Colour desk    { 0xff2a3639 };       // behind everything
    inline const juce::Colour panel   { 0xffd3d6cb };
    inline const juce::Colour panel2  { 0xffe6e8df };
    inline const juce::Colour line    { 0xff8d968f };
    inline const juce::Colour text    { 0xff1f2628 };
    inline const juce::Colour muted   { 0xff525d5b };
    inline const juce::Colour blue    { 0xff2b6a86 };
    inline const juce::Colour red     { 0xffc4402c };
    inline const juce::Colour light   { 0xffe9ece2 };       // text on the desk
    inline const juce::Colour dim     { 0xff9fb0ad };
    inline const juce::Colour phosphor{ 0xff7dffb0 };
    inline const juce::Colour amber   { 0xffffb648 };
    inline const std::array<juce::Colour, 4> bend { juce::Colour (0xffff5a45), juce::Colour (0xffffc832), juce::Colour (0xff49d97c), juce::Colour (0xff4fa8ff) };      // the four wires
}
juce::Font font (float size, bool bold = false);
juce::Font mono (float size);
juce::Rectangle<float> tube (juce::Graphics&, juce::Rectangle<float>, juce::Colour glow); void glass (juce::Graphics&, juce::Rectangle<float>); void beam (juce::Graphics&, const juce::Path&, juce::Colour);      // an oscilloscope: its screen, what lies over it, and what it draws

class Look : public juce::LookAndFeel_V4
{
public:
    Look();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (12.5f); }
    juce::Font getPopupMenuFont() override { return font (14.f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return font (13.f); }
    juce::Font getLabelFont (juce::Label& l) override { return l.getFont(); }
};

// Anything the window's timer keeps up to date
struct Synced { virtual ~Synced() = default; virtual void sync() = 0; };

class Knob : public juce::Component
{
public:
    Knob (Rig&, int param, const juce::String& label, const juce::String& tip);
    void resized() override;
    void rename (const juce::String& label, const juce::String& tip, bool isOurs = false, bool percent = false);      // ours: a red dot says that the instrument this follows has none
    void paint (juce::Graphics&) override; juce::String name() const { return label.getText(); }
    int param;
private:
    fam::HostMenu<juce::Slider> slider; juce::Label label; bool ours = false, inPercent = false; std::function<juce::String (double)> textWas; std::function<double (const juce::String&)> valueWas;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};
class Choice : public juce::Component
{
public:
    Choice (Rig&, int param, const juce::String& label, const juce::String& tip);
    void resized() override;
private:
    fam::HostMenu<juce::ComboBox> box; juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
};
class Toggle : public juce::Component
{
public:
    Toggle (Rig&, int param, const juce::String& label, const juce::String& tip);
    void resized() override;
private:
    fam::HostMenu<juce::ToggleButton> button; juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
};

class Panel : public juce::Component
{
public:
    Panel (juce::String t, int c) : title (std::move (t)), cols (c) {}
    void add (juce::Component* c) { items.push_back (c); addAndMakeVisible (c); }
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::Colour stripe { col::blue }; juce::String dotMeans;                 // what the red dots in it say, at the right end of its title
private:
    juce::String title; int cols; std::vector<juce::Component*> items;
};
} // namespace dbui
