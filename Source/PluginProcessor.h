#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "RollEngine.h"
#include "DrumFinder.h"

class PM90AudioProcessor : public juce::AudioProcessor,
                           private juce::AudioProcessorValueTreeState::Listener,
                           private juce::AsyncUpdater
{
public:
    PM90AudioProcessor();
    ~PM90AudioProcessor() override;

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
    double getTailLengthSeconds() const override { return 3.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // ---- the roll ----
    std::shared_ptr<const pm::Roll> getRoll() const { return engine.getRoll(); }
    void setRoll (const pm::Roll& r);          // grid edits
    void newRoll();                            // NEW ROLL: write it again (locked parts stay)
    void randomise (int part = -1);            // RANDOM (all unlocked parts) or one part's dice
    void applyStyle (int style);
    bool isLocked (int part) const { return locks[(size_t) part]; }
    void setLocked (int part, bool b) { locks[(size_t) part] = b; storeLocks(); }

    // ---- sounds ----
    bool loadSample (const juce::File& f);
    void stepSound (int dir);                  // through the built-in sounds, then your Drum Finder snares / claps / percs
    juce::String soundName() const { auto s = engine.getRollSound(); return s ? juce::String (s->name) : juce::String(); }
    pm::DrumFinder& getFinder() { return finder; }
    void scanFolder (const juce::File& f) { finder.scan (f); apvts.state.setProperty ("finder", f.getFullPathName(), nullptr); }

    // ---- other ----
    void audition() { engine.audition(); }
    void stopAudition() { engine.stopAudition(); }
    bool isAuditioning() const { return engine.isAuditioning(); }
    int getState() const { return engine.getState(); }
    double getPositionBeats() const { return engine.getPositionBeats(); }
    double getBpm() const { return bpm.load(); }
    juce::File writeAudioFile();
    juce::File writeMidiFile();
    bool savePreset (const juce::File& f);
    bool loadPreset (const juce::File& f);
    pm::RollParams rollParams() const;
    pm::EngineParams currentParams() const;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void parameterChanged (const juce::String& id, float) override;
    void handleAsyncUpdate() override;
    void regenerate (bool keepLocked);
    void storeRoll();
    void storeLocks();
    void setP (const juce::String& id, float v);

    pm::RollEngine engine;
    pm::DrumFinder finder;
    juce::AudioFormatManager formats;
    std::mt19937 rng { (uint32_t) juce::Time::currentTimeMillis() };
    std::array<bool, pm::numParts> locks {};
    std::atomic<bool> needRegen { false };
    bool applying = false, restoring = false;
    int soundIndex = 0;
    juce::File sampleFile;
    std::atomic<double> bpm { 126.0 };
    double rate = 48000.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PM90AudioProcessor)
};
