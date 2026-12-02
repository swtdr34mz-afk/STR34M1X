/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (STR34M1X) */
/* STR34M1X as a plugin for the mix bus (VST3, AU on the Mac, LV2 and VST3 on Linux) and a standalone app: the engine
 * (dsp/pocket.h), its parameters for the host, the phone link (PhoneLink.h: started when the panel first opens, or
 * when the project had it running), the reference track (a file, level-matched, looped while the host plays) and
 * the notes the phones send (each with the song position it was sent at, kept in the project). */
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "pocket.h"
#include "PhoneLink.h"

class PkProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    PkProcessor();
    ~PkProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout &layouts) const override;
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;
    using AudioProcessor::processBlock;
    void reset() override;

    juce::AudioProcessorParameter *getBypassParameter() const override { return params[P_BYPASS]; }
    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "STR34M1X"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int, const juce::String &) override {}

    void getStateInformation(juce::MemoryBlock &destData) override;
    void setStateInformation(const void *data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::String paramId(int i);
    juce::RangedAudioParameter *param(int i) const { return params[(size_t)i]; }
    float value(int i) const { auto *p = params[(size_t)i]; return p->convertFrom0to1(p->getValue()); }
    void setValue(int i, float v);          /* (notifies the host) */

    std::atomic<float> uiScale{ -1.0f };     /* the window's size, saved with the project; -1: never set */
    static float lastScale();
    static void rememberScale(float s);
    static juce::File userFolder();

    /* the link */
    PhoneLink link;
    void startLink();
    std::atomic<int> addressIndex{ 0 };
    juce::String linkUrl() const { return link.url(addressIndex.load()); }

    /* the reference */
    void loadReference(const juce::File &f, std::function<void(bool)> done = {});
    void clearReference();
    juce::String referenceName() const;
    bool hasReference() const { return refReady.load(); }
    void restartReference() { refRestart.store(true); }

    /* the notes from the phones */
    struct Note { double seconds; juce::String text; };
    std::vector<Note> notes;                  /* (message thread) */
    void clearNotes() { notes.clear(); notesChanged = true; }
    bool notesChanged = false;

    /* the meters, for the panel */
    std::atomic<float> momentary{ -70 }, shortTerm{ -70 }, integrated{ -70 }, peakDb{ -180 }, bassLost{ 0 }, monoLoss{ 0 },
        platformGain{ 0 }, refGainDb{ 0 };
    std::atomic<bool> resetIntegrated{ false };
    std::atomic<double> songSeconds{ 0.0 };
    std::atomic<bool> playing{ false };

    void poll();                              /* (the timer's work: the phones' commands, the status; tests call it) */

private:
    void timerCallback() override { poll(); }
    void handle(const juce::String &json);
    void sendStatus();

    pk_t *engine = nullptr;
    std::vector<juce::RangedAudioParameter *> params;
    std::vector<std::atomic<float> *> raw;
    std::vector<float> phL, phR, outL, outR, refBlkL, refBlkR, monoBuf;
    double rate = 44100.0;
    bool wasPlaying = false;

    /* the reference, swapped under a lock the audio thread only tries */
    mutable juce::SpinLock refLock;
    std::unique_ptr<juce::AudioBuffer<float>> ref;      /* at the host's rate */
    std::atomic<bool> refReady{ false }, refRestart{ false }, refFailed{ false };
    std::atomic<double> refRate{ 0.0 };
    juce::int64 refPos = 0;
    juce::String refName, refPath;
    juce::ThreadPool loader{ 1 };
    bool linkWanted = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PkProcessor)
};

juce::String pkValueText(int i, float v);
juce::String pkParamName(int i);
juce::String pkSongTime(double seconds);
