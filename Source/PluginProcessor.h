#pragma once

#include <JuceHeader.h>

class CensorBeepAudioProcessor final : public juce::AudioProcessor
{
public:
    static constexpr double beepFrequencyHz = 1000.0;
    static constexpr double crossfadeSeconds = 0.002;
    static constexpr double levelSmoothingSeconds = 0.005;

    CensorBeepAudioProcessor();
    ~CensorBeepAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

   #ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
   #endif

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;
    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getParameters() noexcept { return parameters; }
    const juce::AudioProcessorValueTreeState& getParameters() const noexcept
    {
        return parameters;
    }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    static float cosineMix (double linearPosition) noexcept;

    void resetDspState (double sampleRate) noexcept;
    void updateRequestedState() noexcept;
    void advanceOscillator() noexcept;
    void advanceCrossfade() noexcept;

    juce::AudioProcessorValueTreeState parameters;
    std::atomic<float>* censorValue = nullptr;
    std::atomic<float>* levelValue = nullptr;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> levelGain;
    float lastLevelDb = -12.0f;
    double phase = 0.0;
    double phaseIncrement = 0.0;
    double mixPosition = 0.0;
    double mixIncrement = 1.0;
    bool targetIsBeep = false;
    bool oscillatorRunning = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CensorBeepAudioProcessor)
};
