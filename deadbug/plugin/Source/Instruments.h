// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// The two screens on the right: the scope, clipped to any joint, and the filter
#include "Curve.h"
#include "Ui.h"

namespace dbui
{
class Scope : public juce::Component, public juce::SettableTooltipClient, public Synced
{
public:
    explicit Scope (DeadbugProcessor& p) : proc (p) { setTooltip ("What the voltage at the yellow probe does over time. Right-click a joint on the bench to move the probe. Click here for the loop view: the voltage now against a moment ago"); }
    void sync() override; void paint (juce::Graphics&) override; void mouseUp (const juce::MouseEvent&) override;
    juce::String where;                                  // the joint's name
private:
    DeadbugProcessor& proc; std::vector<float> line, sweep; float mid = 0, span = 1; double perDivision = 0; bool loop = false; int still = 0;
};
class Plot : public juce::Component, public juce::SettableTooltipClient, public Synced
{
public:
    explicit Plot (DeadbugProcessor& p) : proc (p) { setTooltip ("What this circuit does to every pitch right now, worked out as SPICE's .AC does it. Drag sideways for Cutoff, up and down for Resonance"); }
    void sync() override; void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override;
private:
    DeadbugProcessor& proc; db::Curve curve; std::array<float, db::Curve::kPoints> drawn {}; bool any = false; float cut0 = 0, res0 = 0, top = 0; int beat = 0; float hz = 0;
};
} // namespace dbui
