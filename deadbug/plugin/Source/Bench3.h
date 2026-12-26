// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// The same bench with depth: turn it round, go closer, and work on it as before. Every hand movement is passed on to the flat one, which
// knows what to do with it. The parts come from solid/Shapes, the picture from solid/Render.
#include <juce_opengl/juce_opengl.h>
#include "../../../solid/Render.h"
#include "Bench.h"

namespace dbui
{
class Bench3 : public juce::Component, public Synced, private juce::OpenGLRenderer
{
public:
    Bench3 (Rig&, Bench&);
    ~Bench3() override;
    void sync() override;
    void paint (juce::Graphics&) override;
    void resized() override { dirty = true; }
    void visibilityChanged() override;
    void mouseMove (const juce::MouseEvent&) override; void mouseExit (const juce::MouseEvent&) override; void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override; void mouseMagnify (const juce::MouseEvent&, float) override;

    juce::String hint() const;
    juce::String trouble() const;                                        // why there is no picture; empty when there is one, or none yet
    bool works() const { return drawing.load(); }

    // for the tests
    juce::Point<float> partAt (const juce::String& name) const, jointAt (const juce::String& node) const;     // on the screen
    void look (float yaw, float pitch, float closer);                     // at once. closer: 1 is all of it
    void settle();                                                        // everything where it is going to be
    const solid::Frame& compose();                                        // the picture as it would be now
    std::function<void (int wide, int high, const std::vector<std::uint8_t>&)> onDrawn;      // on the drawing thread, after every picture, with a copy of it

private:
    struct Eye { float yaw = 0, pitch = 0.95f, away = 100; solid::V3 to; };
    struct Box { int item; solid::V3 low, high; };
    struct Hit { int node = -1, part = -1; juce::Point<float> flat; };

    void newOpenGLContextCreated() override; void renderOpenGL() override; void openGLContextClosing() override;
    void frame();                                                         // before the screen is drawn again
    void rebuild();                                                       // wires, and what is painted on the copper: only when something was soldered
    void route (std::vector<solid::Strand>&) const;
    void paintBoard();
    int cell (const juce::String& text);                                  // where that is on the sheet of labels
    void letter();                                                        // the sheet itself, when it has changed
    void place (solid::Frame&, const Bench::Item&);
    void shine (solid::Frame&, solid::Frame::Thing&, const spice::Part&, solid::V3 at, float on) const;      // an LED
    void dangle (solid::Frame&, int slot, solid::V3 at, solid::V3 along);      // what is in the middle of a wire that was soldered in by hand
    Eye home (float pitch) const; void view (solid::Frame&) const; void glance (const Eye&);
    std::pair<solid::V3, solid::V3> ray (juce::Point<float>) const; juce::Point<float> onScreen (solid::V3) const; juce::Point<float> onPlane (juce::Point<float>, float height) const;
    Hit under (juce::Point<float>) const; void pass (const juce::MouseEvent&, juce::Point<float> flat, void (Bench::*) (const juce::MouseEvent&));

    solid::V3 at (juce::Point<float> flat, float high) const; juce::Point<float> flatOf (solid::V3) const;      // from the flat bench to this one, and back
    float midX = 424, midY = 210, wide = (848 - 14) / 15.f, deep = (420 - 14) / 15.f;      // of the sheet: in its own pixels, and half its size in steps

    Rig& proc; Bench& bench; juce::OpenGLContext gl; solid::Renderer renderer; std::unique_ptr<juce::VBlankAttachment> tick;
    solid::Frame next, ready, drawn; std::mutex handover; bool fresh = false, haveDrawn = false; int drawnWide = 0, drawnHigh = 0; std::atomic<bool> drawing { false }; mutable std::mutex wordsLock; juce::String problem;
    std::vector<Box> boxes; std::shared_ptr<const std::vector<solid::Strand>> strands; std::shared_ptr<const solid::Picture> board, labels; int seen = -1, ids = 0, strandsId = 0; std::map<juce::String, int> cells; bool cellsNew = false;
    Eye now, goal; bool dirty = true, first = true, used = false; double last = 0, clock = 0, waiting = 0; float warm = 0, heater = 0;
    enum { Nothing, Turning, Sliding, Working } hand = Nothing; juce::Point<float> downAt, downFlat, mouseAt; Eye downEye; bool overIt = false;
};
} // namespace dbui
