#pragma once

#include <JuceHeader.h>

#include "PluginProcessor.h"

class CensorBeepAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit CensorBeepAudioProcessorEditor (CensorBeepAudioProcessor&);
    ~CensorBeepAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    void handleCensorButtonState();

    CensorBeepAudioProcessor& audioProcessor;
    juce::TooltipWindow tooltipWindow { this, 700 };
    std::unique_ptr<juce::Drawable> RusADLogo;
    juce::TextButton censorButton { "CENSOR" };
    juce::Slider levelSlider;
    juce::Label levelLabel;
    std::unique_ptr<juce::ParameterAttachment> censorAttachment;
    std::unique_ptr<SliderAttachment> levelAttachment;
    bool censorButtonPressed = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CensorBeepAudioProcessorEditor)
};
