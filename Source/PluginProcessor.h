// © 2026 Danvion Michael Grant — all rights reserved
// Tunsicelody Vibes — turntable / vinyl / sampler instrument for FL Studio (VST3).
#pragma once
#include <JuceHeader.h>
#include "Params.h"
#include "dsp/DeckEngine.h"
#include "dsp/MixerFx.h"
#include "dsp/Sampler.h"

class TunsicelodyProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    TunsicelodyProcessor();
    ~TunsicelodyProcessor() override;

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
    double getTailLengthSeconds() const override { return 2.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;
    float pv (int id) const { return raw[(size_t) id]->load (std::memory_order_relaxed); }
    void setParam (int id, float plainValue);

    // ---- commands from the editor (lock-free queue, applied at the start of the next block)
    enum Cmd { cPlay = 1, cPause, cStop, cSpinback, cNeedleDrop, cCue, cHotCue, cHotCueClear, cCleanStylus, cBrush, cRecordToggle, cPlayPause };
    void pushCommand (int type, double value = 0.0);
    void padFromUI (int pad, bool on, float velocity = 0.9f);

    // ---- scratching from the editor
    std::atomic<bool> handActive { false };
    std::atomic<double> handRev { 0.0 };
    std::atomic<int> nudge { 0 };

    // ---- audio loading (message thread)
    bool loadAudioFile (const juce::File& f, juce::String& error);
    void loadFactoryRecord();
    std::shared_ptr<const tv::AudioData> getRecord() const;
    std::shared_ptr<const tv::AudioData> getRecording() const;
    bool exportChops (const juce::File& folder, int& written);
    juce::String filePath, labelPath, status;

    // ---- readouts for the editor
    std::atomic<double> uiPosSec { 0 }, uiLenSec { 0 }, uiRev { 0 }, uiSpeed { 0 }, uiPitchPct { 0 }, uiBpm { 0 }, uiHostBpm { 120 };
    std::atomic<bool> uiMotor { false }, uiArmUp { true }, uiRecording { false };
    std::atomic<float> meterIn { 0 }, meterL { 0 }, meterR { 0 }, uiDust { 0 }, uiDirt { 0 }, uiRecSec { 0 };
    std::atomic<float> padAct[16];
    std::atomic<double> cues[5];            // seconds; < 0 = not set (0 = main cue, 1..4 hot cues)
    std::atomic<int64_t> tapPoints[64];     // Tap-Chop slice starts (samples of the record)
    std::atomic<int> uiSkips { 0 };

    // test hooks
    tv::DeckEngine& deckEngine() { return deck; }
    double getSecondsPerRev() const;
    void pollRecording() { timerCallback(); }   // the 10 Hz timer normally does this

private:
    void timerCallback() override;
    void applyCommand (int type, double v, double srcSr, int64_t len);
    void fillDeckParams (tv::DeckParams& d, double hostBpm);
    void fillMixerParams (tv::MixerParams& m);
    void fillSamplerParams (tv::SamplerParams& s);
    void publishRecord (std::shared_ptr<tv::AudioData> rec, bool isRecording);

    std::array<std::atomic<float>*, pid::kCount> raw {};

    juce::SpinLock recLock;
    std::shared_ptr<tv::AudioData> record, recording;

    struct Command { int type; double value; };
    juce::AbstractFifo cmdFifo { 256 };
    std::array<Command, 256> cmdBuf {};
    juce::AbstractFifo padFifo { 256 };
    std::array<tv::PadEvent, 256> padBuf {};

    tv::DeckEngine deck;
    tv::MixerFx mixer;
    tv::Sampler sampler;
    tv::SliceMap slices;
    juce::Reverb reverbFx;

    juce::AudioBuffer<float> work;      // 0,1 deck wet  2,3 deck dry  4 gate  5 fader  6,7 send
    std::vector<tv::PadEvent> padEvents;
    std::vector<float> capL, capR;
    std::atomic<int64_t> capPos { 0 };
    std::atomic<bool> recordingOn { false }, recordingDone { false };
    double sr = 44100.0, freePpq = 0.0;
    bool hostWasPlaying = false, midiPatternHeld = false, midiTransform = false;
    int midiPatternType = 0;
    float bend = 0.0f, modWheel = 0.0f;
    uint64_t lastSeed = 0;
    std::atomic<bool> recordChanged { true };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TunsicelodyProcessor)
};
