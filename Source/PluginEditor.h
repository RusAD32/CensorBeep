#pragma once

#include <JuceHeader.h>

#include "PluginProcessor.h"

class CensorBeepAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit CensorBeepAudioProcessorEditor (CensorBeepAudioProcessor&);
    ~CensorBeepAudioProcessorEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    CensorBeepAudioProcessor& audioProcessor;
    juce::TooltipWindow tooltipWindow { this, 700 };
    juce::Image RusADLogo;
    juce::TextButton censorButton { "CENSOR" };
    juce::Slider levelSlider;
    juce::Label levelLabel;
    std::unique_ptr<ButtonAttachment> censorAttachment;
    std::unique_ptr<SliderAttachment> levelAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CensorBeepAudioProcessorEditor)
};
