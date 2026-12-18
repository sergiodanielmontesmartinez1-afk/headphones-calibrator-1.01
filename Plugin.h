#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Dsp.h"

class CalibradorProcessor : public juce::AudioProcessor {
public:
    CalibradorProcessor();

    void prepareToPlay(double sampleRate, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Calibrador"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 1.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // Se llaman desde el hilo de la interfaz.
    bool loadProfileText(const juce::String& text, const juce::String& name);
    void clearProfile();
    hc::Profile getProfile() const;
    juce::String getProfileName() const;
    std::unique_ptr<juce::XmlElement> createPreset();
    bool applyPreset(const juce::XmlElement&);

    juce::AudioProcessorValueTreeState params;

private:
    hc::Settings readSettings() const;
    void storeProfile(const hc::Profile&, const juce::String& text, const juce::String& name);

    hc::Engine engine;
    juce::SpinLock lock;          // protege pending / hasPending
    hc::Profile pending;
    bool hasPending = false;
    juce::CriticalSection infoLock;
    hc::Profile current;
    juce::String profileText, profileName;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CalibradorProcessor)
};
