#include "PluginEditor.h"

#include "BinaryData.h"
#include "ParameterIds.h"

namespace
{
const auto backgroundTop = juce::Colour::fromRGB (36, 16, 58);
const auto backgroundBottom = juce::Colour::fromRGB (27, 15, 45);
const auto panelColour = juce::Colour::fromRGB (47, 23, 71);
const auto accentColour = juce::Colour::fromRGB (168, 90, 255);
const auto activeColour = juce::Colour::fromRGB (138, 43, 226);
const auto textColour = juce::Colours::white;
const auto mutedTextColour = juce::Colour::fromRGB (184, 166, 204);

void drawCensorPluginMark (juce::Graphics& graphics,
                           juce::Rectangle<float> bounds)
{
    const auto face = juce::Rectangle<float> (bounds.getX() + 5.0f,
                                               bounds.getY() + 1.0f,
                                               28.0f,
                                               28.0f);
    const auto markColour = accentColour.withAlpha (0.58f);

    graphics.setColour (markColour);
    juce::Path faceOutline;
    faceOutline.addArc (face.getX(), face.getY(),
                        face.getWidth(), face.getHeight(),
                        1.5f * juce::MathConstants<float>::pi,
                        2.5f * juce::MathConstants<float>::pi,
                        true);
    graphics.strokePath (faceOutline, juce::PathStrokeType (
        2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path brows;
    brows.startNewSubPath (face.getX() + 6.0f, face.getY() + 6.5f);
    brows.lineTo (face.getX() + 11.0f, face.getY() + 9.0f);
    brows.startNewSubPath (face.getRight() - 11.0f, face.getY() + 9.0f);
    brows.lineTo (face.getRight() - 6.0f, face.getY() + 6.5f);
    graphics.strokePath (brows, juce::PathStrokeType (
        2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    graphics.fillEllipse (face.getX() + 7.8f, face.getY() + 10.0f, 2.6f, 2.6f);
    graphics.fillEllipse (face.getRight() - 10.4f, face.getY() + 10.0f, 2.6f, 2.6f);

    constexpr auto symbolOffsetX = 1.5f;
    const auto x = [&bounds] (float value)
    {
        return bounds.getX() + symbolOffsetX + value;
    };
    const auto y = [&bounds] (float value) { return bounds.getY() + value; };

    juce::Path symbols;

    symbols.startNewSubPath (x (4.0f), y (16.5f));
    symbols.lineTo (x (2.8f), y (29.0f));
    symbols.startNewSubPath (x (10.0f), y (16.5f));
    symbols.lineTo (x (8.8f), y (29.0f));
    symbols.startNewSubPath (x (1.0f), y (20.0f));
    symbols.lineTo (x (12.0f), y (20.0f));
    symbols.startNewSubPath (x (0.5f), y (25.3f));
    symbols.lineTo (x (11.5f), y (25.3f));

    symbols.startNewSubPath (x (15.0f), y (19.5f));
    symbols.cubicTo (x (15.8f), y (16.2f),
                     x (24.5f), y (16.2f),
                     x (24.5f), y (20.5f));
    symbols.cubicTo (x (24.5f), y (23.2f),
                     x (19.5f), y (22.8f),
                     x (19.5f), y (25.3f));

    graphics.strokePath (symbols, juce::PathStrokeType (
        3.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    graphics.fillEllipse (x (17.7f), y (26.4f), 3.6f, 3.6f);

    constexpr auto dollarOffsetX = -7.0f;
    const auto dollarX = [&x] (float value) { return x (value + dollarOffsetX); };

    juce::Path dollar;
    dollar.startNewSubPath (dollarX (42.0f), y (18.0f));
    dollar.cubicTo (dollarX (40.7f), y (16.4f),
                    dollarX (35.5f), y (16.5f),
                    dollarX (35.5f), y (20.0f));
    dollar.cubicTo (dollarX (35.5f), y (22.8f),
                    dollarX (42.0f), y (21.9f),
                    dollarX (42.0f), y (25.5f));
    dollar.cubicTo (dollarX (42.0f), y (28.9f),
                    dollarX (36.8f), y (29.3f),
                    dollarX (35.2f), y (27.0f));
    dollar.startNewSubPath (dollarX (38.8f), y (14.8f));
    dollar.lineTo (dollarX (38.8f), y (17.0f));
    dollar.startNewSubPath (dollarX (38.8f), y (28.5f));
    dollar.lineTo (dollarX (38.8f), y (30.2f));
    graphics.strokePath (dollar, juce::PathStrokeType (
        3.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
}

CensorBeepAudioProcessorEditor::CensorBeepAudioProcessorEditor (
    CensorBeepAudioProcessor& owner)
    : AudioProcessorEditor (&owner),
      audioProcessor (owner)
{
    RusADLogo = juce::Drawable::createFromImageData (BinaryData::RusADLogo_svg,
                                                     BinaryData::RusADLogo_svgSize);
    jassert (RusADLogo != nullptr);

    censorButton.setClickingTogglesState (false);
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

    if (auto* censorParameter = state.getParameter (censorbeep::ParameterIds::censor))
    {
        censorAttachment = std::make_unique<juce::ParameterAttachment> (
            *censorParameter,
            [this] (float value)
            {
                censorButton.setToggleState (value >= 0.5f,
                                             juce::dontSendNotification);
            },
            nullptr);

        censorButton.onStateChange = [this] { handleCensorButtonState(); };
        censorAttachment->sendInitialUpdate();
    }
    else
    {
        jassertfalse;
    }

    levelAttachment = std::make_unique<SliderAttachment> (
        state, censorbeep::ParameterIds::level, levelSlider);

    setResizable (false, false);
    setSize (360, 270);
}

CensorBeepAudioProcessorEditor::~CensorBeepAudioProcessorEditor()
{
    censorButton.onStateChange = nullptr;

    if (censorButtonPressed && censorAttachment != nullptr)
    {
        censorAttachment->setValueAsPartOfGesture (0.0f);
        censorAttachment->endGesture();
    }
}

void CensorBeepAudioProcessorEditor::handleCensorButtonState()
{
    const auto isPressed = censorButton.isDown();

    if (isPressed == censorButtonPressed || censorAttachment == nullptr)
        return;

    censorButtonPressed = isPressed;
    censorButton.setToggleState (isPressed, juce::dontSendNotification);

    if (isPressed)
    {
        censorAttachment->beginGesture();
        censorAttachment->setValueAsPartOfGesture (1.0f);
    }
    else
    {
        censorAttachment->setValueAsPartOfGesture (0.0f);
        censorAttachment->endGesture();
    }
}

void CensorBeepAudioProcessorEditor::paint (juce::Graphics& graphics)
{
    graphics.setGradientFill (juce::ColourGradient (
        backgroundTop, 0.0f, 0.0f,
        backgroundBottom, 0.0f, static_cast<float> (getHeight()), false));
    graphics.fillAll();

    if (RusADLogo != nullptr)
        RusADLogo->drawWithin (
            graphics,
            juce::Rectangle<float> (22.0f, 14.0f, 40.0f, 40.0f),
            juce::RectanglePlacement::centred,
            1.0f);

    graphics.setColour (textColour);
    const auto titleFont = juce::Font (juce::FontOptions { 25.0f }).boldened();
    graphics.setFont (titleFont);
    graphics.drawText ("CensorBeep", 70, 15, getWidth() - 92, 35,
                       juce::Justification::centredLeft);

    const auto titleWidth = juce::GlyphArrangement::getStringWidth (titleFont,
                                                                    "CensorBeep");
    const auto pluginMarkX = 70.0f + titleWidth + 9.0f;
    drawCensorPluginMark (graphics,
                          juce::Rectangle<float> (pluginMarkX, 17.0f, 38.0f, 30.0f));

    graphics.setColour (juce::Colours::white.withAlpha (0.07f));
    graphics.drawHorizontalLine (76, 22.0f, static_cast<float> (getWidth() - 22));
}

void CensorBeepAudioProcessorEditor::resized()
{
    levelLabel.setBounds (33, 88, 120, 22);
    levelSlider.setBounds (29, 107, 128, 132);
    censorButton.setBounds (180, 94, 158, 140);
}
