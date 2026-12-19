#pragma once
#include "PluginProcessor.h"

namespace col
{
    const juce::Colour bg (0xff0a0c11), panel (0xff10141c), panel2 (0xff161b26), border (0xff222a38),
        text (0xffe7ebf3), muted (0xff7d889c), acc (0xff19e3c1), orange (0xffff9b3d), red (0xffff4d6a);
}

struct Look : juce::LookAndFeel_V4
{
    Look();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
};

class PitchRoll final : public juce::Component, private juce::Timer
{
public:
    explicit PitchRoll (AutotuneProcessor&);
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override;
    static constexpr int HL = 900;
    AutotuneProcessor& proc;
    std::array<float, HL> hm, hc, ht;
    int head = 0;
    PitchFrame cur;
    float yc = 60.f, pin = 0.f, pout = 0.f;
};

class KeyboardComp final : public juce::Component
{
public:
    explicit KeyboardComp (AutotuneProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    juce::Rectangle<float> keyRect (int pc) const;
    AutotuneProcessor& proc;
};

class AutotuneEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AutotuneEditor (AutotuneProcessor&);
    ~AutotuneEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override { kb.repaint(); latency.setText ("Latenz ca. " + juce::String (juce::roundToInt (proc.currentLatency() * 1000.0 / juce::jmax (1.0, proc.getSampleRate()))) + " ms (DAW-kompensiert)", juce::dontSendNotification); }
    void setParam (const juce::String& id, float plain);

    AutotuneProcessor& proc;
    Look look;
    PitchRoll roll;
    KeyboardComp kb;
    juce::Slider sRt, sFlex, sVib, sStr, sMix, sRef;
    juce::Label lRt, lFlex, lVib, lStr, lMix, lRef, latency;
    juce::ComboBox cKey, cScale, cVoice, cPreset;
    juce::ToggleButton bypass { "Bypass" };

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<SA> aRt, aFlex, aVib, aStr, aMix, aRef;
    std::unique_ptr<CA> aKey, aScale, aVoice;
    std::unique_ptr<BA> aBypass;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AutotuneEditor)
};
