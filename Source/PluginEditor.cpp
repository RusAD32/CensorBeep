#include "PluginEditor.h"

#include "BinaryData.h"
#include "ParameterIds.h"

namespace
{
const auto backgroundTop = juce::Colour::fromRGB (18, 20, 25);
const auto backgroundBottom = juce::Colour::fromRGB (8, 9, 12);
const auto panelColour = juce::Colour::fromRGB (28, 31, 38);
const auto accentColour = juce::Colour::fromRGB (255, 190, 42);
const auto activeColour = juce::Colour::fromRGB (224, 55, 62);
const auto textColour = juce::Colour::fromRGB (244, 245, 247);
const auto mutedTextColour = juce::Colour::fromRGB (153, 158, 169);
}

CensorBeepAudioProcessorEditor::CensorBeepAudioProcessorEditor (
    CensorBeepAudioProcessor& owner)
    : AudioProcessorEditor (&owner),
      audioProcessor (owner)
{
    RusADLogo = juce::ImageCache::getFromMemory (BinaryData::RusADLogo_png,
                                                 BinaryData::RusADLogo_pngSize);

    censorButton.setClickingTogglesState (true);
    censorButton.setColour (juce::TextButton::buttonColourId, panelColour);
    censorButton.setColour (juce::TextButton::buttonOnColourId, activeColour);
    censorButton.setColour (juce::TextButton::textColourOffId, textColour);
    censorButton.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    censorButton.setTooltip (
        "Replace the input with a phase-reset 1000 Hz sine tone.");
    addAndMakeVisible (censorButton);

    levelSlider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    levelSlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 76, 24);
    levelSlider.setTextValueSuffix (" dB");
    levelSlider.setNumDecimalPlacesToDisplay (1);
    levelSlider.setColour (juce::Slider::rotarySliderFillColourId, accentColour);
    levelSlider.setColour (juce::Slider::rotarySliderOutlineColourId, panelColour);
    levelSlider.setColour (juce::Slider::thumbColourId, textColour);
    levelSlider.setColour (juce::Slider::textBoxTextColourId, textColour);
    levelSlider.setColour (juce::Slider::textBoxBackgroundColourId, panelColour);
    levelSlider.setColour (juce::Slider::textBoxOutlineColourId,
                           juce::Colours::transparentBlack);
    levelSlider.setTooltip ("Output level of the censor tone.");
    addAndMakeVisible (levelSlider);

    levelLabel.setText ("BEEP LEVEL", juce::dontSendNotification);
    levelLabel.setJustificationType (juce::Justification::centred);
    levelLabel.setColour (juce::Label::textColourId, mutedTextColour);
    levelLabel.setFont (juce::Font (juce::FontOptions { 12.0f }).boldened());
    addAndMakeVisible (levelLabel);

    auto& state = audioProcessor.getParameters();
    censorAttachment = std::make_unique<ButtonAttachment> (
        state, censorbeep::ParameterIds::censor, censorButton);
    levelAttachment = std::make_unique<SliderAttachment> (
        state, censorbeep::ParameterIds::level, levelSlider);

    setResizable (false, false);
    setSize (360, 270);
}

void CensorBeepAudioProcessorEditor::paint (juce::Graphics& graphics)
{
    graphics.setGradientFill (juce::ColourGradient (
        backgroundTop, 0.0f, 0.0f,
        backgroundBottom, 0.0f, static_cast<float> (getHeight()), false));
    graphics.fillAll();

    if (RusADLogo.isValid())
        graphics.drawImage (RusADLogo,
                            juce::Rectangle<float> (22.0f, 14.0f, 40.0f, 40.0f),
                            juce::RectanglePlacement::centred,
                            false);

    graphics.setColour (textColour);
    graphics.setFont (juce::Font (juce::FontOptions { 25.0f }).boldened());
    graphics.drawText ("CensorBeep", 70, 15, getWidth() - 92, 35,
                       juce::Justification::centredLeft);

    graphics.setColour (mutedTextColour);
    graphics.setFont (juce::Font (juce::FontOptions { 12.0f }));
    graphics.drawText ("1000 Hz  /  2 ms click-free crossfade",
                       70, 49, getWidth() - 92, 20,
                       juce::Justification::centredLeft);

    graphics.setColour (juce::Colours::white.withAlpha (0.07f));
    graphics.drawHorizontalLine (76, 22.0f, static_cast<float> (getWidth() - 22));
}

void CensorBeepAudioProcessorEditor::resized()
{
    censorButton.setBounds (22, 94, 178, 140);
    levelLabel.setBounds (218, 88, 120, 22);
    levelSlider.setBounds (214, 107, 128, 132);
}
