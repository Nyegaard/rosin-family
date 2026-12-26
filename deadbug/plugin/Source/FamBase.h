// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// The parts every plugin in the family repeats: a parameter table, factory presets, and saving state.
// A plugin lists its parameters once (fam::Def); the order of that list is the index used to read them on the
// audio thread (value (index)), so nothing is looked up by name while audio runs.
// From the Portamancer family; here it can also write degrees.
#include <juce_audio_processors/juce_audio_processors.h>
#include "FamPreset.h"

namespace fam
{
enum Kind { Pct, Bip, Hz, Sec, Ms, Db, Cents, Int, Choice, Bool, Semis, Rate, Oct, Deg, Bpm };

struct Def
{
    const char* id; const char* name;
    float lo, hi, def;
    float centre = 0.f;            // for a skewed range: the value at the middle of the knob (0 = straight)
    int kind = Pct;
    juce::StringArray choices {};
};

inline juce::String show (int kind, float v)
{
    switch (kind)
    {
        case Bip:   return (v > 0.005f ? "+" : "") + juce::String (juce::roundToInt (v * 100)) + "%";
        case Hz:    return v >= 19500.f ? juce::String ("Open") : v >= 1000 ? juce::String (v / 1000.f, 1) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz";
        case Sec:   return v < 1.f ? juce::String (juce::roundToInt (v * 1000.f)) + " ms" : juce::String (v, 1) + " s";
        case Ms:    return juce::String (juce::roundToInt (v)) + " ms";
        case Db:    return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " dB";
        case Cents: return juce::String (juce::roundToInt (v)) + " ct";
        case Semis: return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " st";
        case Oct:   return (v > 0.005f ? "+" : "") + juce::String (v, 1) + " oct";
        case Deg:   return juce::String (juce::roundToInt (v)) + juce::String::fromUTF8 (" \xc2\xb0") + "C";
        case Bpm:   return juce::String (v, 1);
        case Rate:  return juce::String (v, v < 1 ? 2 : 1) + " Hz";
        default:    return juce::String (juce::roundToInt (v * 100)) + "%";
    }
}

class Base : public juce::AudioProcessor
{
public:
    Base (const BusesProperties& buses, juce::String pluginName, std::vector<Def> d, const std::vector<Preset>& p)
        : AudioProcessor (buses), apvts (*this, nullptr, "PARAMS", layout (d)), name (std::move (pluginName)), defs (std::move (d)), presetList (p)
    {
        for (const auto& def : defs) raws.push_back (apvts.getRawParameterValue (def.id));
    }

    float value (int index) const { return raws[(size_t) index]->load (std::memory_order_relaxed); }
    void set (const char* id, float v) { if (auto* prm = apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (v)); }
    const char* presetAbout() const { return presetList.empty() ? "" : presetList[(size_t) juce::jlimit (0, (int) presetList.size() - 1, program)].about; }

    const juce::String getName() const override { return name; }
    bool hasEditor() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    void releaseResources() override {}
    int getNumPrograms() override { return juce::jmax (1, (int) presetList.size()); }
    int getCurrentProgram() override { return program; }
    const juce::String getProgramName (int i) override { return juce::isPositiveAndBelow (i, (int) presetList.size()) ? juce::String (presetList[(size_t) i].name) : juce::String(); }
    void changeProgramName (int, const juce::String&) override {}

    void setCurrentProgram (int i) override
    {
        if (! juce::isPositiveAndBelow (i, (int) presetList.size())) return;
        program = i;
        // every knob back to its default first, so a preset sounds the same whatever was loaded before it
        for (auto* prm : getParameters())
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm)) rp->setValueNotifyingHost (rp->getDefaultValue());
        for (const auto& [id, v] : presetList[(size_t) i].values) set (id, (float) v);
    }

    void getStateInformation (juce::MemoryBlock& dest) override
    {
        auto state = apvts.copyState();
        state.setProperty ("program", program, nullptr);
        state.setProperty ("userPreset", userPresetName, nullptr);
        if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
    }

    void setStateInformation (const void* data, int size) override
    {
        auto xml = getXmlFromBinary (data, size);
        if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
        auto tree = juce::ValueTree::fromXml (*xml);
        program = tree.getProperty ("program", 0);
        userPresetName = tree.getProperty ("userPreset").toString();
        apvts.replaceState (tree);
    }

    juce::AudioProcessorValueTreeState apvts;
    juce::String userPresetName;   // the user preset last loaded or saved (empty: a factory one)

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout (const std::vector<Def>& defs)
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        for (const auto& d : defs)
        {
            const juce::ParameterID pid { d.id, 1 };
            if (d.kind == Choice) l.add (std::make_unique<juce::AudioParameterChoice> (pid, d.name, d.choices, (int) d.def));
            else if (d.kind == Bool) l.add (std::make_unique<juce::AudioParameterBool> (pid, d.name, d.def > 0.5f));
            else if (d.kind == Int) l.add (std::make_unique<juce::AudioParameterInt> (pid, d.name, (int) d.lo, (int) d.hi, (int) d.def));
            else
            {
                juce::NormalisableRange<float> r (d.lo, d.hi);
                if (d.centre > 0.f) r.setSkewForCentre (d.centre);
                const int kind = d.kind;
                l.add (std::make_unique<juce::AudioParameterFloat> (pid, d.name, r, d.def,
                    juce::AudioParameterFloatAttributes().withStringFromValueFunction ([kind] (float v, int) { return show (kind, v); })));
            }
        }
        return l;
    }

    juce::String name;
    std::vector<Def> defs;
    const std::vector<Preset>& presetList;
    std::vector<std::atomic<float>*> raws;
    int program = 0;
};
} // namespace fam
