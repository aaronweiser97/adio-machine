#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include "Arpeggiator.h"
#include "Effects.h"
#include "PresetManager.h"
#include "SynthEngine.h"

class ADIOMachineProcessor : public juce::AudioProcessor
{
public:
    ADIOMachineProcessor();
    ~ADIOMachineProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Alle Regler. Die KI setzt später Werte über diese Parameter.
    juce::AudioProcessorValueTreeState apvts;

    // Presets (Bibliothek, eigene, KI-Varianten). Muss nach apvts stehen.
    PresetManager presets { apvts };

    // Für die Bildschirmtastatur im Editor
    juce::MidiKeyboardState keyboardState;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    static constexpr int kNumVoices = 8;

    adio::ADIOSynth synth;
    adio::VoiceParams voiceParams;
    std::atomic<float>* masterGain = nullptr;
    std::atomic<float>* analogDrive = nullptr;
    std::atomic<float> midiModWheel { 0.0f };
    std::atomic<float> midiAftertouch { 0.0f };
    std::atomic<float> lastPlayedNote { -1.0f };

    // Arpeggiator
    adio::Arpeggiator arp;
    std::vector<adio::ArpEvent> arpEvents;
    std::atomic<float>* arpOn = nullptr;
    std::atomic<float>* arpPattern = nullptr;
    std::atomic<float>* arpRate = nullptr;
    std::atomic<float>* arpOctaves = nullptr;
    std::atomic<float>* arpGate = nullptr;
    bool arpWasOn = false;
    double freeBeat = 0.0;

    // Effekte
    struct FxSlotPtrs
    {
        std::atomic<float>* type = nullptr;
        std::atomic<float>* on = nullptr;
        std::atomic<float>* mix = nullptr;
        std::atomic<float>* p[4] {};
    };
    FxSlotPtrs fxPtrs[adio::kNumFxSlots];
    adio::FxChain fx;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ADIOMachineProcessor)
};
