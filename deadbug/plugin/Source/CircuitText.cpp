// SPDX-License-Identifier: AGPL-3.0-or-later
#include "CircuitText.h"
#include "../../../drawing/Schema.h"
using namespace dbui;

static std::string keptPlaces (const std::string& text, const std::string& now, const std::string& edits)      // the drawing stays as it was, unless the text brings a new one
{
    auto a = text, b = now; return schema::placesFromComments (a) == schema::placesFromComments (b) ? schema::withPlaces ("", schema::placesOf (edits)) : std::string();
}
Sheet::Sheet (Rig& p) : proc (p)
{
    editor.setMultiLine (true, false); editor.setReturnKeyStartsNewLine (true); editor.setTabKeyUsedAsCharacter (true); editor.setFont (mono (15.f)); editor.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xfff4f0e2)); editor.setColour (juce::TextEditor::outlineColourId, col::line); editor.setColour (juce::TextEditor::focusedOutlineColourId, col::line); editor.setScrollbarsShown (true); addAndMakeVisible (editor);
    for (auto* b : { &on, &load, &save, &close }) addAndMakeVisible (b); on.setColour (juce::TextButton::buttonColourId, col::amber);
    on.setTooltip ("Solders this text together and plays it, as your own board"); load.setTooltip ("Opens a circuit written for SPICE, a .cir file. It needs a line that says where the sound comes out, like .out out 0 1"); save.setTooltip ("Writes this text to a file"); close.setTooltip ("Closes the text. Nothing changes until you power it on");
    on.onClick = [this] { if (power()) setVisible (false); }; close.onClick = [this] { setVisible (false); };
    load.onClick = [this] { chooser = std::make_unique<juce::FileChooser> ("Open a circuit", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.cir;*.net;*.sp;*.txt"); chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& c) { if (c.getResult().existsAsFile()) filesDropped ({ c.getResult().getFullPathName() }, 0, 0); }); };
    save.onClick = [this] { chooser = std::make_unique<juce::FileChooser> ("Save the circuit", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("circuit.cir"), "*.cir"); chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this] (const juce::FileChooser& c) { if (c.getResult() != juce::File()) { auto out = editor.getText().toStdString(); if (const auto at = schema::placesAsComments (keptPlaces (out, proc.deck(), proc.solder())); ! at.empty()) { schema::placesFromComments (out); if (! out.empty() && out.back() != '\n') out += "\n"; out += at; } bad = ! c.getResult().replaceWithText (juce::String::fromUTF8 (out.c_str()), false, false, "\n"); message = bad ? "That file can't be written" : "Saved as " + c.getResult().getFileName(); repaint(); } }); };
}
void Sheet::open() { show (juce::String::fromUTF8 (proc.deck().c_str())); }
void Sheet::show (const juce::String& t) { editor.setText (t, false); editor.setCaretPosition (0); bad = false; message = proc.isOwn() ? "Your own board. Change it and power it on." : "This is the board you hear. Change it and power it on, and it becomes your own; the original stays."; setVisible (true); toFront (true); repaint(); }
bool Sheet::power()
{
    const auto t0 = editor.getText().toStdString(); if (proc.powerOn (t0, keptPlaces (t0, proc.deck(), proc.solder()))) return true; bad = true; message = proc.trouble; repaint(); if (message.startsWith ("Line ")) { const int n = message.substring (5).getIntValue(); const auto t = editor.getText(); int at = 0; for (int i = 1; i < n && at >= 0; ++i) at = t.indexOfChar (at, '\n') + 1; const int end = t.indexOfChar (at, '\n'); if (isShowing()) editor.grabKeyboardFocus(); editor.setHighlightedRegion ({ at, end < 0 ? t.length() : end }); } return false;
}
bool Sheet::isInterestedInFileDrag (const juce::StringArray& f) { return f.size() == 1 && juce::File (f[0]).hasFileExtension ("cir;net;sp;txt"); }
void Sheet::filesDropped (const juce::StringArray& f, int, int) { const juce::File file (f[0]); if (file.getSize() > 200000) { bad = true; message = "That file is too long to be a circuit for this"; repaint(); return; } show (file.loadFileAsString()); message = file.getFileName() + ". Power it on to hear it."; repaint(); }
void Sheet::paint (juce::Graphics& g) { g.fillAll (col::panel); g.setColour (bad ? col::red : col::muted); g.setFont (font (14.f, bad)); g.drawFittedText (message, 12, getHeight() - 36, getWidth() - 490, 28, juce::Justification::centredLeft, 2); }
void Sheet::resized() { editor.setBounds (10, 10, getWidth() - 20, getHeight() - 52); int x = getWidth() - 10; for (auto* b : { &close, &save, &load, &on }) { const int w = b == &close ? 130 : 100; x -= w; b->setBounds (x, getHeight() - 35, w, 26); x -= 7; } }
