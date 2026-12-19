#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <memory>
#include <new>

#include "ParameterIds.h"
#include "PluginProcessor.h"

namespace allocationTracking
{
std::atomic<bool> enabled { false };
std::atomic<int> count { 0 };
}

void* operator new (std::size_t size)
{
    if (auto* memory = std::malloc (size))
    {
        if (allocationTracking::enabled.load (std::memory_order_relaxed))
            allocationTracking::count.fetch_add (1, std::memory_order_relaxed);

        return memory;
    }

    throw std::bad_alloc {};
}

void* operator new[] (std::size_t size)
{
    return ::operator new (size);
}

void operator delete (void* memory) noexcept
{
    std::free (memory);
}

void operator delete[] (void* memory) noexcept
{
    ::operator delete (memory);
}

void operator delete (void* memory, std::size_t) noexcept
{
    ::operator delete (memory);
}

void operator delete[] (void* memory, std::size_t) noexcept
{
    ::operator delete[] (memory);
}

namespace
{
int failures = 0;

void expect (bool condition, const char* message)
{
    if (! condition)
    {
        std::cerr << "FAIL: " << message << '\n';
        ++failures;
    }
}

bool approximatelyEqual (float left, float right, float tolerance = 1.0e-5f)
{
    return std::abs (left - right) <= tolerance;
}

bool exactlyEqual (float left, float right)
{
    return std::bit_cast<std::uint32_t> (left)
        == std::bit_cast<std::uint32_t> (right);
}

bool bufferIsFinite (const juce::AudioBuffer<float>& buffer)
{
    for (auto channel = 0; channel < buffer.getNumChannels(); ++channel)
        for (auto sample = 0; sample < buffer.getNumSamples(); ++sample)
            if (! std::isfinite (buffer.getSample (channel, sample)))
                return false;

    return true;
}

void setParameter (CensorBeepAudioProcessor& processor,
                   const char* parameterId,
                   float rawValue)
{
    auto* parameter = processor.getParameters().getParameter (parameterId);
    expect (parameter != nullptr, parameterId);

    if (parameter != nullptr)
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (rawValue));
}

void fillDrySignal (juce::AudioBuffer<float>& buffer, int absoluteStart = 0)
{
    for (auto sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto position = static_cast<float> (absoluteStart + sample);
        buffer.setSample (0, sample,
                          0.37f * std::sin (position * 0.071f) + 0.11f);

        if (buffer.getNumChannels() > 1)
            buffer.setSample (1, sample,
                              -0.29f * std::cos (position * 0.043f) - 0.07f);
    }
}

float expectedSine (int absoluteSample, double sampleRate, float gain = 1.0f)
{
    const auto phase = juce::MathConstants<double>::twoPi
                     * CensorBeepAudioProcessor::beepFrequencyHz
                     * static_cast<double> (absoluteSample)
                     / sampleRate;
    return static_cast<float> (std::sin (phase)) * gain;
}

float expectedCosineMix (double position)
{
    const auto clamped = juce::jlimit (0.0, 1.0, position);
    return static_cast<float> (
        0.5 - 0.5 * std::cos (juce::MathConstants<double>::pi * clamped));
}

bool setLayout (CensorBeepAudioProcessor& processor,
                juce::AudioChannelSet input,
                juce::AudioChannelSet output)
{
    auto layout = processor.getBusesLayout();
    layout.inputBuses.set (0, input);
    layout.outputBuses.set (0, output);
    return processor.setBusesLayout (layout);
}

bool parametersEqual (const CensorBeepAudioProcessor& processor,
                      float expectedCensor,
                      float expectedLevel)
{
    const auto* censor = processor.getParameters().getRawParameterValue (
        censorbeep::ParameterIds::censor);
    const auto* level = processor.getParameters().getRawParameterValue (
        censorbeep::ParameterIds::level);

    return censor != nullptr && level != nullptr
        && approximatelyEqual (censor->load(), expectedCensor)
        && approximatelyEqual (level->load(), expectedLevel, 0.051f);
}
} // namespace

int main()
{
    juce::ScopedJuceInitialiser_GUI initialiseJuceGui;

    {
        CensorBeepAudioProcessor processor;
        expect (! processor.acceptsMidi() && ! processor.producesMidi() && ! processor.isMidiEffect(),
                "audio effect does not expose MIDI capabilities");
        expect (! processor.isBusesLayoutSupported (juce::AudioProcessor::BusesLayout {}),
                "an empty host layout is rejected");
        expect (processor.getNumPrograms() == 1 && processor.getCurrentProgram() == 0
                    && processor.getProgramName (0).trim().isNotEmpty(),
                "the single factory program has a name for VST3 hosts");
        expect (processor.getName() == "CensorBeep", "host-visible plug-in name");
        const auto mono = juce::AudioChannelSet::mono();
        const auto stereo = juce::AudioChannelSet::stereo();
        const auto surround = juce::AudioChannelSet::create5point1();

        expect (setLayout (processor, mono, mono),
                "mono-to-mono layout is supported");
        expect (setLayout (processor, stereo, stereo),
                "stereo-to-stereo layout is supported");
        expect (! setLayout (processor, mono, stereo),
                "mismatched input/output layout is rejected");
        expect (! setLayout (processor, surround, surround),
                "surround layout is outside the MVP contract");
        expect (processor.getLatencySamples() == 0,
                "processor reports zero latency");
        expect (processor.getTailLengthSeconds() == 0.0,
                "processor reports no post-input tail");

        auto* censor = processor.getParameters().getParameter (
            censorbeep::ParameterIds::censor);
        auto* level = processor.getParameters().getParameter (
            censorbeep::ParameterIds::level);
        expect (censor != nullptr && censor->isAutomatable() && censor->isDiscrete(),
                "Censor is an automatable discrete parameter");
        expect (level != nullptr && level->isAutomatable() && ! level->isDiscrete(),
                "Level is an automatable continuous parameter");
    }

    {
        CensorBeepAudioProcessor processor;
        processor.prepareToPlay (48000.0, 256);
        juce::AudioBuffer<float> buffer (2, 256);
        juce::MidiBuffer midi;
        fillDrySignal (buffer);
        const juce::AudioBuffer<float> original (buffer);

        processor.processBlock (buffer, midi);

        auto identical = true;

        for (auto channel = 0; channel < buffer.getNumChannels(); ++channel)
            for (auto sample = 0; sample < buffer.getNumSamples(); ++sample)
                identical = identical
                         && exactlyEqual (buffer.getSample (channel, sample),
                                          original.getSample (channel, sample));

        expect (identical, "steady OFF path is exactly sample-transparent");

        allocationTracking::count.store (0, std::memory_order_relaxed);
        allocationTracking::enabled.store (true, std::memory_order_release);
        processor.processBlock (buffer, midi);
        allocationTracking::enabled.store (false, std::memory_order_release);
        expect (allocationTracking::count.load (std::memory_order_relaxed) == 0,
                "steady OFF processing performs no heap allocations");
    }

    {
        constexpr auto sampleRate = 48000.0;
        const auto fadeSamples = static_cast<int> (std::lround (
            sampleRate * CensorBeepAudioProcessor::crossfadeSeconds));
        expect (fadeSamples == 96, "2 ms crossfade is 96 samples at 48 kHz");

        CensorBeepAudioProcessor processor;
        setParameter (processor, censorbeep::ParameterIds::level, 0.0f);
        processor.prepareToPlay (sampleRate, 192);
        setParameter (processor, censorbeep::ParameterIds::censor, 1.0f);

        juce::AudioBuffer<float> buffer (2, 192);
        juce::MidiBuffer midi;

        for (auto sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            buffer.setSample (0, sample, 0.75f);
            buffer.setSample (1, sample, -0.25f);
        }

        processor.processBlock (buffer, midi);

        for (const auto sample : { 0, 24, 48, 72, 95, 96, 108, 144 })
        {
            const auto position = static_cast<double> (sample) / fadeSamples;
            const auto wet = expectedCosineMix (position);
            const auto dry = 1.0f - wet;
            const auto sine = expectedSine (sample, sampleRate);
            const auto expectedLeft = 0.75f * dry + sine * wet;
            const auto expectedRight = -0.25f * dry + sine * wet;

            expect (approximatelyEqual (buffer.getSample (0, sample), expectedLeft,
                                        2.0e-5f),
                    "OFF-to-ON left channel follows the 2 ms cosine crossfade");
            expect (approximatelyEqual (buffer.getSample (1, sample), expectedRight,
                                        2.0e-5f),
                    "OFF-to-ON right channel follows the 2 ms cosine crossfade");
        }

        expect (exactlyEqual (buffer.getSample (0, 0), 0.75f)
                    && exactlyEqual (buffer.getSample (1, 0), -0.25f),
                "first transition sample is unchanged dry signal");
        expect (approximatelyEqual (buffer.getSample (0, 108), 1.0f, 2.0e-5f)
                    && approximatelyEqual (buffer.getSample (1, 108), 1.0f,
                                           2.0e-5f),
                "phase-reset oscillator reaches its positive peak at 2.25 ms");
        expect (approximatelyEqual (buffer.getSample (0, 144),
                                    buffer.getSample (0, 96), 2.0e-5f),
                "steady oscillator period is 48 samples at 48 kHz");

        fillDrySignal (buffer);
        allocationTracking::count.store (0, std::memory_order_relaxed);
        allocationTracking::enabled.store (true, std::memory_order_release);
        processor.processBlock (buffer, midi);
        allocationTracking::enabled.store (false, std::memory_order_release);
        expect (allocationTracking::count.load (std::memory_order_relaxed) == 0,
                "steady ON processing performs no heap allocations");
        expect (approximatelyEqual (buffer.getSample (0, 120),
                                    buffer.getSample (1, 120), 1.0e-6f),
                "steady ON output contains no channel-dependent dry leakage");
    }

    for (const auto sampleRate : { 44100.0, 96000.0, 192000.0 })
    {
        CensorBeepAudioProcessor processor;
        setParameter (processor, censorbeep::ParameterIds::level, 0.0f);
        processor.prepareToPlay (sampleRate, 1024);
        setParameter (processor, censorbeep::ParameterIds::censor, 1.0f);

        const auto fadeSamples = static_cast<int> (std::lround (
            sampleRate * CensorBeepAudioProcessor::crossfadeSeconds));
        juce::AudioBuffer<float> buffer (2, fadeSamples + 160);
        juce::MidiBuffer midi;
        buffer.clear();
        processor.processBlock (buffer, midi);

        for (const auto offset : { 7, 31, 97, 149 })
        {
            const auto sample = fadeSamples + offset;
            const auto expected = expectedSine (sample, sampleRate);
            expect (approximatelyEqual (buffer.getSample (0, sample), expected,
                                        2.0e-5f),
                    "oscillator remains exactly 1000 Hz at supported sample rates");
            expect (approximatelyEqual (buffer.getSample (1, sample), expected,
                                        2.0e-5f),
                    "stereo beep channels remain phase coherent");
        }
    }

    {
        constexpr auto sampleRate = 48000.0;
        constexpr auto initialOnSamples = 200;
        const auto fadeSamples = static_cast<int> (std::lround (
            sampleRate * CensorBeepAudioProcessor::crossfadeSeconds));

        CensorBeepAudioProcessor processor;
        setParameter (processor, censorbeep::ParameterIds::level, 0.0f);
        processor.prepareToPlay (sampleRate, 256);
        setParameter (processor, censorbeep::ParameterIds::censor, 1.0f);
        juce::MidiBuffer midi;
        juce::AudioBuffer<float> leadIn (2, initialOnSamples);
        leadIn.clear();
        processor.processBlock (leadIn, midi);

        setParameter (processor, censorbeep::ParameterIds::censor, 0.0f);
        juce::AudioBuffer<float> fadeOut (2, 160);

        for (auto sample = 0; sample < fadeOut.getNumSamples(); ++sample)
        {
            fadeOut.setSample (0, sample, 0.75f);
            fadeOut.setSample (1, sample, -0.25f);
        }

        processor.processBlock (fadeOut, midi);

        for (const auto sample : { 0, 1, 24, 48, 72, 95, 96, 120 })
        {
            const auto position = 1.0
                                - static_cast<double> (sample) / fadeSamples;
            const auto wet = expectedCosineMix (position);
            const auto dry = 1.0f - wet;
            const auto sine = expectedSine (initialOnSamples + sample,
                                            sampleRate);
            const auto expectedLeft = 0.75f * dry + sine * wet;
            const auto expectedRight = -0.25f * dry + sine * wet;

            expect (approximatelyEqual (fadeOut.getSample (0, sample), expectedLeft,
                                        2.0e-5f),
                    "ON-to-OFF begins immediately and follows the cosine crossfade");
            expect (approximatelyEqual (fadeOut.getSample (1, sample), expectedRight,
                                        2.0e-5f),
                    "dry signal returns over exactly 2 ms");
        }

        expect (approximatelyEqual (fadeOut.getSample (0, 96), 0.75f)
                    && approximatelyEqual (fadeOut.getSample (1, 96), -0.25f),
                "dry signal is fully restored after 2 ms");
        expect (! approximatelyEqual (fadeOut.getSample (0, 1),
                                      fadeOut.getSample (1, 1), 1.0e-7f),
                "OFF transition starts without waiting for a sine zero crossing");
    }

    {
        constexpr auto sampleRate = 48000.0;
        CensorBeepAudioProcessor processor;
        processor.prepareToPlay (sampleRate, 512);
        setParameter (processor, censorbeep::ParameterIds::censor, 1.0f);
        juce::MidiBuffer midi;
        juce::AudioBuffer<float> warmup (2, 400);
        warmup.clear();
        processor.processBlock (warmup, midi);

        setParameter (processor, censorbeep::ParameterIds::level, 0.0f);
        juce::AudioBuffer<float> automated (2, 300);
        automated.clear();
        processor.processBlock (automated, midi);

        const auto firstSine = expectedSine (400, sampleRate);
        const auto firstGain = automated.getSample (0, 0) / firstSine;
        expect (firstGain > juce::Decibels::decibelsToGain (-12.0f)
                    && firstGain < 0.5f,
                "Level automation does not jump immediately to its new gain");

        const auto settledSample = 252;
        const auto settledSine = expectedSine (400 + settledSample, sampleRate);
        const auto settledGain = automated.getSample (0, settledSample) / settledSine;
        expect (approximatelyEqual (settledGain, 1.0f, 2.0e-4f),
                "Level automation reaches its target after 5 ms");
    }

    {
        CensorBeepAudioProcessor processor;
        setParameter (processor, censorbeep::ParameterIds::level, 0.0f);
        processor.prepareToPlay (48000.0, 256);
        juce::MidiBuffer midi;

        setParameter (processor, censorbeep::ParameterIds::censor, 1.0f);
        juce::AudioBuffer<float> first (2, 24);
        first.clear();
        processor.processBlock (first, midi);

        setParameter (processor, censorbeep::ParameterIds::censor, 0.0f);
        juce::AudioBuffer<float> second (2, 12);
        second.clear();
        processor.processBlock (second, midi);

        setParameter (processor, censorbeep::ParameterIds::censor, 1.0f);
        juce::AudioBuffer<float> third (2, 256);
        third.clear();
        processor.processBlock (third, midi);

        expect (bufferIsFinite (first) && bufferIsFinite (second)
                    && bufferIsFinite (third),
                "rapid ON/OFF/ON automation remains finite");

        auto bounded = true;

        for (auto channel = 0; channel < third.getNumChannels(); ++channel)
            for (auto sample = 0; sample < third.getNumSamples(); ++sample)
                bounded = bounded
                       && std::abs (third.getSample (channel, sample)) <= 1.00001f;

        expect (bounded, "reversing a transition cannot overshoot unity");
        expect (approximatelyEqual (third.getSample (0, 200),
                                    third.getSample (1, 200), 1.0e-6f),
                "reversed transition eventually reaches pure beep");
    }

    {
        constexpr auto sampleRate = 48000.0;
        constexpr auto totalSamples = 4096;

        CensorBeepAudioProcessor singleBlock;
        CensorBeepAudioProcessor variableBlocks;
        singleBlock.prepareToPlay (sampleRate, totalSamples);
        variableBlocks.prepareToPlay (sampleRate, 257);
        setParameter (singleBlock, censorbeep::ParameterIds::level, -3.7f);
        setParameter (variableBlocks, censorbeep::ParameterIds::level, -3.7f);
        setParameter (singleBlock, censorbeep::ParameterIds::censor, 1.0f);
        setParameter (variableBlocks, censorbeep::ParameterIds::censor, 1.0f);

        juce::AudioBuffer<float> reference (2, totalSamples);
        juce::AudioBuffer<float> partitioned (2, totalSamples);
        juce::MidiBuffer midi;
        fillDrySignal (reference);
        partitioned.clear();
        singleBlock.processBlock (reference, midi);

        // Use a deterministic pseudo-random sequence so this exercises tiny,
        // odd and full-sized blocks without making failures irreproducible.
        std::uint32_t randomState = 0x6d2b79f5u;
        auto offset = 0;

        while (offset < totalSamples)
        {
            randomState = randomState * 1664525u + 1013904223u;
            const auto requested = 1 + static_cast<int> (randomState % 257u);
            const auto blockSamples = std::min (requested,
                                                totalSamples - offset);
            juce::AudioBuffer<float> block (2, blockSamples);
            fillDrySignal (block, offset);
            variableBlocks.processBlock (block, midi);

            for (auto channel = 0; channel < block.getNumChannels(); ++channel)
                partitioned.copyFrom (channel, offset, block, channel, 0,
                                      blockSamples);

            offset += blockSamples;
        }

        auto identical = true;

        for (auto channel = 0; channel < reference.getNumChannels(); ++channel)
            for (auto sample = 0; sample < reference.getNumSamples(); ++sample)
                identical = identical
                         && exactlyEqual (reference.getSample (channel, sample),
                                          partitioned.getSample (channel, sample));

        expect (identical,
                "DSP output is invariant to deterministic variable block sizes");
    }

    {
        constexpr auto restartedSampleRate = 96000.0;

        CensorBeepAudioProcessor restarted;
        setParameter (restarted, censorbeep::ParameterIds::censor, 1.0f);
        setParameter (restarted, censorbeep::ParameterIds::level, -6.4f);
        restarted.prepareToPlay (48000.0, 256);

        juce::AudioBuffer<float> discarded (2, 333);
        juce::MidiBuffer midi;
        fillDrySignal (discarded);
        restarted.processBlock (discarded, midi);
        restarted.releaseResources();
        restarted.prepareToPlay (44100.0, 31);
        restarted.prepareToPlay (restartedSampleRate, 17);

        CensorBeepAudioProcessor fresh;
        setParameter (fresh, censorbeep::ParameterIds::censor, 1.0f);
        setParameter (fresh, censorbeep::ParameterIds::level, -6.4f);
        fresh.prepareToPlay (restartedSampleRate, 17);

        // A zero-length host callback must not consume any tone or fade samples.
        juce::AudioBuffer<float> empty (2, 0);
        restarted.processBlock (empty, midi);

        juce::AudioBuffer<float> restartedOutput (2, 257);
        juce::AudioBuffer<float> freshOutput (2, 257);
        fillDrySignal (restartedOutput);
        fillDrySignal (freshOutput);
        restarted.processBlock (restartedOutput, midi);
        fresh.processBlock (freshOutput, midi);

        auto identical = true;

        for (auto channel = 0; channel < freshOutput.getNumChannels(); ++channel)
            for (auto sample = 0; sample < freshOutput.getNumSamples(); ++sample)
                identical = identical
                         && exactlyEqual (freshOutput.getSample (channel, sample),
                                          restartedOutput.getSample (channel, sample));

        expect (identical,
                "repeated prepare/release resets DSP state like a fresh instance");
    }

    {
        CensorBeepAudioProcessor source;
        setParameter (source, censorbeep::ParameterIds::censor, 1.0f);
        setParameter (source, censorbeep::ParameterIds::level, -7.3f);
        juce::MemoryBlock state;
        source.getStateInformation (state);

        CensorBeepAudioProcessor restored;
        restored.setStateInformation (state.getData(),
                                      static_cast<int> (state.getSize()));
        const auto* restoredCensor = restored.getParameters().getRawParameterValue (
            censorbeep::ParameterIds::censor);
        const auto* restoredLevel = restored.getParameters().getRawParameterValue (
            censorbeep::ParameterIds::level);
        expect (restoredCensor != nullptr && restoredCensor->load() >= 0.5f,
                "project state restores Censor");
        expect (restoredLevel != nullptr
                    && approximatelyEqual (restoredLevel->load(), -7.3f, 0.051f),
                "project state restores Level");
    }

    {
        CensorBeepAudioProcessor processor;
        setParameter (processor, censorbeep::ParameterIds::censor, 1.0f);
        setParameter (processor, censorbeep::ParameterIds::level, -8.6f);

        juce::MemoryBlock validState;
        processor.getStateInformation (validState);

        const std::array<std::uint8_t, 17> garbage {
            0x43, 0x65, 0x6e, 0x73, 0x6f, 0x72, 0x42, 0x65, 0x65,
            0x70, 0xff, 0x00, 0x7f, 0x13, 0x37, 0xaa, 0x55
        };
        processor.setStateInformation (garbage.data(),
                                       static_cast<int> (garbage.size()));
        expect (parametersEqual (processor, 1.0f, -8.6f),
                "arbitrary malformed state leaves parameters unchanged");

        processor.setStateInformation (
            validState.getData(),
            static_cast<int> (validState.getSize() / 2));
        expect (parametersEqual (processor, 1.0f, -8.6f),
                "truncated project state leaves parameters unchanged");

        juce::XmlElement wrongRoot ("NotCensorBeepState");
        wrongRoot.setAttribute (censorbeep::ParameterIds::censor, false);
        wrongRoot.setAttribute (censorbeep::ParameterIds::level, -60.0);
        juce::MemoryBlock wrongRootState;
        juce::AudioProcessor::copyXmlToBinary (wrongRoot, wrongRootState);
        processor.setStateInformation (
            wrongRootState.getData(),
            static_cast<int> (wrongRootState.getSize()));
        expect (parametersEqual (processor, 1.0f, -8.6f),
                "state with an unexpected root tag is ignored");

        processor.setStateInformation (nullptr, 0);
        expect (parametersEqual (processor, 1.0f, -8.6f),
                "empty project state leaves parameters unchanged");
    }

    {
        CensorBeepAudioProcessor processor;
        std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
        expect (editor != nullptr && editor->getWidth() == 360
                    && editor->getHeight() == 270,
                "minimal editor constructs at its intended size");

        if (editor != nullptr)
        {
            const auto snapshot = editor->createComponentSnapshot (
                editor->getLocalBounds(), true);
            const auto logoPixel = snapshot.getPixelAt (24, 35);
            expect (logoPixel.getRed() > 220
                        && logoPixel.getGreen() > 220
                        && logoPixel.getBlue() > 220,
                    "embedded SVG RusAD logo paints in the editor header");

            juce::TextButton* censor = nullptr;
            juce::Slider* level = nullptr;
            for (auto* child : editor->getChildren())
            {
                if (auto* button = dynamic_cast<juce::TextButton*> (child))
                    censor = button;
                if (auto* slider = dynamic_cast<juce::Slider*> (child))
                    level = slider;
            }
            expect (censor != nullptr && level != nullptr, "editor exposes the hold button and level");
            if (censor != nullptr && level != nullptr)
            {
                level->setValue (-7.5, juce::sendNotificationSync);
                censor->setState (juce::Button::buttonDown);
                expect (parametersEqual (processor, 1.0f, -7.5f), "press starts censoring at the selected level");
                censor->setState (juce::Button::buttonNormal);
                expect (parametersEqual (processor, 0.0f, -7.5f), "release stops censoring");
                setParameter (processor, censorbeep::ParameterIds::censor, 1.0f);
                expect (censor->getToggleState(), "host automation lights the censor button");
                setParameter (processor, censorbeep::ParameterIds::censor, 0.0f);
                expect (! censor->getToggleState(), "the button follows automation back to off");

                censor->setState (juce::Button::buttonDown);
                expect (parametersEqual (processor, 1.0f, -7.5f), "a second press starts censoring");
                editor.reset();
                expect (parametersEqual (processor, 0.0f, -7.5f),
                        "closing the editor while holding the button releases the censor gesture");
            }
        }
    }

    if (failures == 0)
        std::cout << "CensorBeep processor tests passed\n";

    return failures == 0 ? 0 : 1;
}
