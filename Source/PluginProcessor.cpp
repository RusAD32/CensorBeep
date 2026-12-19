#include "PluginProcessor.h"

#include "ParameterIds.h"
#include "PluginEditor.h"

#include <algorithm>
#include <array>
#include <cmath>

CensorBeepAudioProcessor::CensorBeepAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "CensorBeepState", createParameterLayout())
#else
    : parameters (*this, nullptr, "CensorBeepState", createParameterLayout())
#endif
{
    censorValue = parameters.getRawParameterValue (censorbeep::ParameterIds::censor);
    levelValue = parameters.getRawParameterValue (censorbeep::ParameterIds::level);

    jassert (censorValue != nullptr);
    jassert (levelValue != nullptr);
}

const juce::String CensorBeepAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool CensorBeepAudioProcessor::acceptsMidi() const
{
    return false;
}

bool CensorBeepAudioProcessor::producesMidi() const
{
    return false;
}

bool CensorBeepAudioProcessor::isMidiEffect() const
{
    return false;
}

double CensorBeepAudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int CensorBeepAudioProcessor::getNumPrograms()
{
    return 1;
}

int CensorBeepAudioProcessor::getCurrentProgram()
{
    return 0;
}

void CensorBeepAudioProcessor::setCurrentProgram (int)
{
}

const juce::String CensorBeepAudioProcessor::getProgramName (int index)
{
    return index == 0 ? juce::String ("Default") : juce::String();
}

void CensorBeepAudioProcessor::changeProgramName (int, const juce::String&)
{
}

void CensorBeepAudioProcessor::prepareToPlay (double sampleRate, int)
{
    resetDspState (sampleRate);
}

void CensorBeepAudioProcessor::releaseResources()
{
}

void CensorBeepAudioProcessor::resetDspState (double sampleRate) noexcept
{
    const auto safeSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    phase = 0.0;
    phaseIncrement = juce::MathConstants<double>::twoPi
                   * beepFrequencyHz / safeSampleRate;
    mixPosition = 0.0;
    mixIncrement = 1.0 / std::max (1.0, std::round (
        safeSampleRate * crossfadeSeconds));
    targetIsBeep = false;
    oscillatorRunning = false;

    const auto levelDb = levelValue != nullptr ? levelValue->load() : -12.0f;
    const auto initialGain = juce::Decibels::decibelsToGain (levelDb);
    levelGain.reset (safeSampleRate, levelSmoothingSeconds);
    levelGain.setCurrentAndTargetValue (initialGain);
    lastLevelDb = levelDb;
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool CensorBeepAudioProcessor::isBusesLayoutSupported (
    const BusesLayout& layouts) const
{
    if (layouts.inputBuses.size() != 1 || layouts.outputBuses.size() != 1)
        return false;

    const auto input = layouts.getMainInputChannelSet();
    const auto output = layouts.getMainOutputChannelSet();

    return input == output
        && (input == juce::AudioChannelSet::mono()
            || input == juce::AudioChannelSet::stereo());
}
#endif

float CensorBeepAudioProcessor::cosineMix (double linearPosition) noexcept
{
    const auto position = std::clamp (linearPosition, 0.0, 1.0);
    return static_cast<float> (
        0.5 - 0.5 * std::cos (juce::MathConstants<double>::pi * position));
}

void CensorBeepAudioProcessor::updateRequestedState() noexcept
{
    const auto requestedBeep = censorValue != nullptr
                            && censorValue->load (std::memory_order_relaxed) >= 0.5f;

    if (requestedBeep == targetIsBeep)
        return;

    targetIsBeep = requestedBeep;

    // A new beep starts at a zero crossing. If automation reverses an active
    // fade-out, retain the running phase so the reversal itself stays smooth.
    if (targetIsBeep && mixPosition <= 0.0)
    {
        phase = 0.0;
        oscillatorRunning = true;
    }
}

void CensorBeepAudioProcessor::advanceOscillator() noexcept
{
    if (! oscillatorRunning)
        return;

    phase += phaseIncrement;

    if (phase >= juce::MathConstants<double>::twoPi)
        phase -= juce::MathConstants<double>::twoPi;
}

void CensorBeepAudioProcessor::advanceCrossfade() noexcept
{
    if (targetIsBeep)
    {
        mixPosition = std::min (1.0, mixPosition + mixIncrement);
        return;
    }

    mixPosition = std::max (0.0, mixPosition - mixIncrement);

    if (mixPosition <= 0.0)
    {
        oscillatorRunning = false;
        phase = 0.0;
    }
}

void CensorBeepAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                             juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const auto numberOfSamples = buffer.getNumSamples();
    const auto inputChannels = getTotalNumInputChannels();
    const auto outputChannels = getTotalNumOutputChannels();
    const auto channelsToProcess = std::min ({ inputChannels,
                                               outputChannels,
                                               buffer.getNumChannels() });

    for (auto channel = inputChannels;
         channel < std::min (outputChannels, buffer.getNumChannels());
         ++channel)
        buffer.clear (channel, 0, numberOfSamples);

    if (numberOfSamples == 0 || channelsToProcess == 0)
        return;

    const auto targetLevelDb = levelValue != nullptr ? levelValue->load() : -12.0f;

    if (! juce::exactlyEqual (targetLevelDb, lastLevelDb))
    {
        levelGain.setTargetValue (juce::Decibels::decibelsToGain (targetLevelDb));
        lastLevelDb = targetLevelDb;
    }

    updateRequestedState();

    // The steady OFF path must be exactly transparent, not just numerically
    // close to the input signal.
    if (! targetIsBeep && mixPosition <= 0.0)
    {
        levelGain.skip (numberOfSamples);
        return;
    }

    std::array<float*, 2> channelData {};

    for (auto channel = 0; channel < channelsToProcess; ++channel)
        channelData[static_cast<std::size_t> (channel)] = buffer.getWritePointer (channel);

    if (targetIsBeep && mixPosition >= 1.0)
    {
        jassert (oscillatorRunning);

        for (auto sample = 0; sample < numberOfSamples; ++sample)
        {
            const auto beepSample = static_cast<float> (std::sin (phase))
                                  * levelGain.getNextValue();

            for (auto channel = 0; channel < channelsToProcess; ++channel)
                channelData[static_cast<std::size_t> (channel)][sample] = beepSample;

            advanceOscillator();
        }

        return;
    }

    for (auto sample = 0; sample < numberOfSamples; ++sample)
    {
        const auto beepMix = cosineMix (mixPosition);
        const auto dryMix = 1.0f - beepMix;
        const auto smoothedLevel = levelGain.getNextValue();
        const auto beepSample = oscillatorRunning
            ? static_cast<float> (std::sin (phase)) * smoothedLevel
            : 0.0f;

        for (auto channel = 0; channel < channelsToProcess; ++channel)
        {
            auto* data = channelData[static_cast<std::size_t> (channel)];
            data[sample] = data[sample] * dryMix + beepSample * beepMix;
        }

        advanceOscillator();
        advanceCrossfade();
    }
}

bool CensorBeepAudioProcessor::hasEditor() const
{
    return true;
}

juce::AudioProcessorEditor* CensorBeepAudioProcessor::createEditor()
{
    return new CensorBeepAudioProcessorEditor (*this);
}

void CensorBeepAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void CensorBeepAudioProcessor::setStateInformation (const void* data,
                                                    int sizeInBytes)
{
    const auto xml = getXmlFromBinary (data, sizeInBytes);

    if (xml != nullptr && xml->hasTagName (parameters.state.getType()))
        parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorValueTreeState::ParameterLayout
CensorBeepAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { censorbeep::ParameterIds::censor, 1 },
        "Censor",
        false));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { censorbeep::ParameterIds::level, 1 },
        "Level",
        juce::NormalisableRange<float> { -60.0f, 0.0f, 0.1f },
        -12.0f,
        juce::AudioParameterFloatAttributes()
            .withLabel ("dB")
            .withStringFromValueFunction ([] (float value, int)
            {
                return juce::String (value, 1);
            })
            .withValueFromStringFunction ([] (const juce::String& text)
            {
                return text.getFloatValue();
            })));

    return layout;
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new CensorBeepAudioProcessor();
}
