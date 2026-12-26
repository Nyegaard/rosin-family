// SPDX-License-Identifier: AGPL-3.0-or-later
#include "Ui.h"

namespace dbui
{
juce::Font font (float size, bool bold) { static const bool has = juce::Font::findAllTypefaceNames().contains ("Bahnschrift"); return juce::Font (has ? juce::FontOptions ("Bahnschrift", size, bold ? juce::Font::bold : juce::Font::plain) : juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain)); }
juce::Font mono (float size) { static const bool has = juce::Font::findAllTypefaceNames().contains ("Consolas"); return juce::Font (juce::FontOptions (has ? juce::String ("Consolas") : juce::Font::getDefaultMonospacedFontName(), size, juce::Font::plain)); }

Look::Look()
{
    setColour (juce::ResizableWindow::backgroundColourId, col::desk);
    setColour (juce::Slider::textBoxTextColourId, col::text); setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack); setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack); setColour (juce::Slider::textBoxHighlightColourId, col::blue.withAlpha (0.35f));
    setColour (juce::Label::textColourId, col::muted); setColour (juce::Label::textWhenEditingColourId, col::text);
    setColour (juce::ComboBox::backgroundColourId, col::panel2); setColour (juce::ComboBox::outlineColourId, col::line); setColour (juce::ComboBox::textColourId, col::text); setColour (juce::ComboBox::arrowColourId, col::blue);
    setColour (juce::PopupMenu::backgroundColourId, col::panel2); setColour (juce::PopupMenu::textColourId, col::text); setColour (juce::PopupMenu::headerTextColourId, col::blue); setColour (juce::PopupMenu::highlightedBackgroundColourId, col::blue); setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::ToggleButton::textColourId, col::text); setColour (juce::ToggleButton::tickColourId, col::red); setColour (juce::ToggleButton::tickDisabledColourId, col::line);
    setColour (juce::TextButton::buttonColourId, col::panel); setColour (juce::TextButton::buttonOnColourId, col::amber); setColour (juce::TextButton::textColourOffId, col::text); setColour (juce::TextButton::textColourOnId, col::text);
    setColour (juce::TextEditor::backgroundColourId, col::panel2); setColour (juce::TextEditor::textColourId, col::text); setColour (juce::TextEditor::highlightColourId, col::blue.withAlpha (0.35f)); setColour (juce::TextEditor::highlightedTextColourId, col::text); setColour (juce::CaretComponent::caretColourId, col::text);
    setColour (juce::TooltipWindow::backgroundColourId, col::panel2); setColour (juce::TooltipWindow::textColourId, col::text); setColour (juce::TooltipWindow::outlineColourId, col::line);
    setColour (juce::ScrollBar::thumbColourId, col::line);
}

// a skirted knob with a white line, on a printed scale
void Look::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s)
{
    const auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h); const auto c = b.getCentre(); const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f - 1.5f, at = start + pos * (end - start); const bool both = s.getMinimum() < 0 && s.getMaximum() > 0;
    for (int i = 0; i <= 10; ++i) { const float a = start + (float) i * 0.1f * (end - start), in = r - (i % 5 == 0 ? 5.5f : 3.5f); g.setColour (col::muted.withAlpha (i % 5 == 0 ? 0.95f : 0.6f)); g.drawLine (c.x + in * std::sin (a), c.y - in * std::cos (a), c.x + r * std::sin (a), c.y - r * std::cos (a), i % 5 == 0 ? 1.4f : 1.f); }
    const float k = r - 7.f, zero = both ? (float) s.valueToProportionOfLength (0) : 0.f; juce::Path arc; arc.addCentredArc (c.x, c.y, k + 2.6f, k + 2.6f, 0, start + zero * (end - start), at, true); g.setColour (s.isEnabled() ? col::red : col::line); g.strokePath (arc, juce::PathStrokeType (2.2f));
    g.setColour (juce::Colours::black.withAlpha (0.28f)); g.fillEllipse (c.x - k + 1, c.y - k + 2.5f, 2 * k, 2 * k);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5b6265), c.x - k * 0.6f, c.y - k, juce::Colour (0xff1b1f21), c.x + k * 0.5f, c.y + k, false)); g.fillEllipse (c.x - k, c.y - k, 2 * k, 2 * k);
    juce::Path grip; for (int i = 0; i < 24; ++i) { const float a = (float) i * 0.2618f + at; grip.startNewSubPath (c.x + k * 0.84f * std::sin (a), c.y - k * 0.84f * std::cos (a)); grip.lineTo (c.x + k * 0.98f * std::sin (a), c.y - k * 0.98f * std::cos (a)); } g.setColour (juce::Colours::black.withAlpha (0.45f)); g.strokePath (grip, juce::PathStrokeType (1.2f));
    const float t = k * 0.72f; g.setGradientFill (juce::ColourGradient (juce::Colour (0xff70787b), c.x, c.y - t, juce::Colour (0xff363c3f), c.x, c.y + t, false)); g.fillEllipse (c.x - t, c.y - t, 2 * t, 2 * t);
    g.setColour (juce::Colours::white); g.drawLine (c.x + t * 0.2f * std::sin (at), c.y - t * 0.2f * std::cos (at), c.x + k * 0.95f * std::sin (at), c.y - k * 0.95f * std::cos (at), 2.2f);
}
void Look::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto b = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f); g.setColour (col::panel2); g.fillRoundedRectangle (b, 3.f); g.setColour (box.isMouseOver (true) ? col::blue : col::line); g.drawRoundedRectangle (b, 3.f, 1.f);
    juce::Path a; const float x = (float) w - 9.f, y = (float) h * 0.5f; a.addTriangle (x - 3.5f, y - 2, x + 3.5f, y - 2, x, y + 3); g.setColour (col::blue); g.fillPath (a);
}
void Look::positionComboBoxText (juce::ComboBox& box, juce::Label& label) { label.setBounds (3, 1, box.getWidth() - 17, box.getHeight() - 2); label.setFont (getComboBoxFont (box)); label.setMinimumHorizontalScale (0.7f); label.setJustificationType (juce::Justification::centred); }
void Look::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& c, bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f); auto base = c; if (over) base = base.brighter (0.12f); if (down) base = base.darker (0.15f); g.setGradientFill (juce::ColourGradient (base.brighter (0.14f), 0, r.getY(), base.darker (0.07f), 0, r.getBottom(), false)); g.fillRoundedRectangle (r, 3.f); g.setColour (juce::Colours::black.withAlpha (0.45f)); g.drawRoundedRectangle (r, 3.f, 1.f);
}
void Look::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)      // a flip switch
{
    const auto c = b.getLocalBounds().toFloat().getCentre(); const bool on = b.getToggleState(); g.setColour (juce::Colour (0xff3a4144)); g.fillEllipse (c.x - 10, c.y - 10, 20, 20); g.setColour (over ? col::blue : col::line); g.drawEllipse (c.x - 10, c.y - 10, 20, 20, 1.5f);
    const float dy = on ? -13.f : 13.f; g.setGradientFill (juce::ColourGradient (juce::Colours::white, c.x - 4, 0, juce::Colour (0xff80888a), c.x + 5, 0, false)); juce::Path p; p.addLineSegment ({ c.x, c.y, c.x, c.y + dy }, 5.f); g.fillPath (p); g.fillEllipse (c.x - 4.5f, c.y + dy - 4.5f, 9, 9); if (on) { g.setColour (col::red); g.fillEllipse (c.x + 15, c.y - 4, 8, 8); }
}

static void styleLabel (juce::Label& l, const juce::String& text) { l.setText (text, juce::dontSendNotification); l.setJustificationType (juce::Justification::centred); l.setFont (font (12.f)); l.setMinimumHorizontalScale (0.85f); l.setInterceptsMouseClicks (false, false); l.setBorderSize ({}); }
Knob::Knob (Rig& p, int index, const juce::String& text, const juce::String& tip) : param (index)
{
    const auto id = p.param (index)->getParameterID(); slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag); slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 15); slider.setTooltip (tip); slider.setScrollWheelEnabled (true); styleLabel (label, text); addAndMakeVisible (slider); addAndMakeVisible (label);
    slider.hostParam = p.param (index); att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, id, slider); if (auto* r = p.param (index)) slider.setDoubleClickReturnValue (true, r->convertFrom0to1 (r->getDefaultValue()));
}
void Knob::resized() { label.setBounds (ours ? 8 : 0, 0, getWidth() - (ours ? 8 : 0), 14); slider.setBounds (1, 14, getWidth() - 2, getHeight() - 15); }
void Knob::rename (const juce::String& t, const juce::String& tip, bool isOurs, bool percent)
{
    if (label.getText() != t || ours != isOurs) { label.setText (t, juce::dontSendNotification); ours = isOurs; resized(); repaint(); } slider.setTooltip (tip); if (percent == inPercent) return; inPercent = percent;
    if (textWas == nullptr) { textWas = slider.textFromValueFunction; valueWas = slider.valueFromTextFunction; }
    if (percent) { slider.textFromValueFunction = [this] (double v) { return juce::String (juce::roundToInt (slider.valueToProportionOfLength (v) * 100)) + "%"; }; slider.valueFromTextFunction = [this] (const juce::String& s) { return slider.proportionOfLengthToValue (juce::jlimit (0.0, 1.0, s.getDoubleValue() / 100)); }; } else { slider.textFromValueFunction = textWas; slider.valueFromTextFunction = valueWas; } slider.updateText();
}
static void dot (juce::Graphics& g, float x, float y) { g.setColour (col::red); g.fillEllipse (juce::Rectangle<float> (5.f, 5.f).withCentre ({ x, y })); }
void Knob::paint (juce::Graphics& g) { if (ours) dot (g, juce::jmax (4.f, 4.f + (float) getWidth() * 0.5f - juce::GlyphArrangement::getStringWidth (label.getFont(), label.getText()) * 0.5f - 6.f), 7.5f); }
Choice::Choice (Rig& p, int index, const juce::String& text, const juce::String& tip)
{
    if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (p.param (index))) box.addItemList (c->choices, 1); box.setTooltip (tip); styleLabel (label, text); addAndMakeVisible (box); addAndMakeVisible (label); box.hostParam = p.param (index); att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, p.param (index)->getParameterID(), box);
}
void Choice::resized() { label.setBounds (0, 0, getWidth(), 14); box.setBounds (1, (getHeight() - 22) / 2 + 2, getWidth() - 2, 22); }
Toggle::Toggle (Rig& p, int index, const juce::String& text, const juce::String& tip)
{
    styleLabel (label, text); button.setTooltip (tip); addAndMakeVisible (button); addAndMakeVisible (label); button.hostParam = p.param (index); att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, p.param (index)->getParameterID(), button);
}
void Toggle::resized() { label.setBounds (0, 0, getWidth(), 14); button.setBounds (0, 16, getWidth(), getHeight() - 20); }

void Panel::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (0.5f); g.setGradientFill (juce::ColourGradient (col::panel.brighter (0.05f), 0, 0, col::panel.darker (0.05f), 0, b.getBottom(), false)); g.fillRoundedRectangle (b, 4.f); g.setColour (juce::Colours::black.withAlpha (0.5f)); g.drawRoundedRectangle (b, 4.f, 1.f); if (title.isEmpty()) return;
    g.setColour (stripe); g.fillRect (8.f, 14.f, b.getWidth() - 16.f, 1.6f); const auto f = font (12.f, true); const float w = juce::GlyphArrangement::getStringWidth (f, title) + 10; g.setColour (col::panel); g.fillRect (14.f, 6.f, w, 14.f); g.setColour (stripe); g.setFont (f); g.drawText (title, juce::Rectangle<float> (19.f, 6.f, w, 15.f), juce::Justification::centredLeft); if (dotMeans.isEmpty()) return;
    const auto small = font (11.f); const float wide = juce::GlyphArrangement::getStringWidth (small, dotMeans) + 18, x = b.getWidth() - 14 - wide; g.setColour (col::panel); g.fillRect (x, 6.f, wide, 14.f); dot (g, x + 7, 14.f); g.setColour (col::muted); g.setFont (small); g.drawText (dotMeans, juce::Rectangle<float> (x + 13, 6.f, wide, 15.f), juce::Justification::centredLeft);
}
void Panel::resized()
{
    if (items.empty()) return; const int top = title.isEmpty() ? 6 : 23, rows = ((int) items.size() + cols - 1) / cols, cw = (getWidth() - 10) / cols, ch = (getHeight() - top - 3) / rows;
    for (size_t i = 0; i < items.size(); ++i) items[i]->setBounds (5 + (int) i % cols * cw + (cw - juce::jmin (cw - 2, 92)) / 2, top + (int) i / cols * ch, juce::jmin (cw - 2, 92), ch - 2);
}

juce::Rectangle<float> tube (juce::Graphics& g, juce::Rectangle<float> b, juce::Colour glow)      // a screen behind glass, with its grid
{
    g.setColour (juce::Colour (0xff11181a)); g.fillRoundedRectangle (b, 9.f); const auto s = b.reduced (5.f); g.setGradientFill (juce::ColourGradient (glow.withMultipliedSaturation (0.8f).withMultipliedBrightness (0.17f), s.getCentreX(), s.getCentreY(), glow.withMultipliedBrightness (0.06f), s.getX(), s.getY(), true)); g.fillRoundedRectangle (s, 7.f);
    g.setColour (glow.withAlpha (0.13f)); for (int i = 1; i < 10; ++i) g.drawVerticalLine (juce::roundToInt (s.getX() + s.getWidth() * (float) i / 10), s.getY(), s.getBottom()); for (int i = 1; i < 6; ++i) g.drawHorizontalLine (juce::roundToInt (s.getY() + s.getHeight() * (float) i / 6), s.getX(), s.getRight()); g.setColour (glow.withAlpha (0.25f)); g.drawVerticalLine (juce::roundToInt (s.getCentreX()), s.getY(), s.getBottom()); g.drawHorizontalLine (juce::roundToInt (s.getCentreY()), s.getX(), s.getRight()); return s;
}
void glass (juce::Graphics& g, juce::Rectangle<float> s) { g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.07f), s.getX(), s.getY(), juce::Colours::transparentWhite, s.getX() + s.getWidth() * 0.45f, s.getBottom(), false)); g.fillRoundedRectangle (s, 7.f); }
void beam (juce::Graphics& g, const juce::Path& p, juce::Colour c) { g.setColour (c.withAlpha (0.12f)); g.strokePath (p, juce::PathStrokeType (7.f)); g.setColour (c.withAlpha (0.3f)); g.strokePath (p, juce::PathStrokeType (3.4f)); g.setColour (c.brighter (0.5f)); g.strokePath (p, juce::PathStrokeType (1.4f)); }
} // namespace dbui
