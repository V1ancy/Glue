#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

class PedalLookAndFeel : public juce::LookAndFeel_V4
{
public:
    juce::Colour accent { 0xfff2d03b };
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
};

class GlueEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit GlueEditor (GlueProcessor&);
    ~GlueEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void rebuildTexture();
    float moodAmount() const;

    struct Knob
    {
        juce::Slider slider;
        juce::String name, sub;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    GlueProcessor& proc;
    PedalLookAndFeel lnf;
    std::array<Knob, 8> knobs;
    juce::Image texture;
    float textureMood = -1.0f;
    float ledLevel = 0.0f;
    juce::Rectangle<float> body, sun, led;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GlueEditor)
};
