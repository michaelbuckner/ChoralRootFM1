// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Controls.h"
#include <array>

struct Hardware;
struct Display {
    std::array<uint8_t, 240 * 240 * 2> lcd {};
    std::array<uint8_t, 42> leds {};
    std::array<bool,128> notes {};
    char sound[40] {};
    int bpm = 120;
    bool fmLayout = true, fault = false;
};

class ChoralRoot final : public juce::AudioProcessor, private juce::Timer {
public:
    ChoralRoot();
    ~ChoralRoot() override;
    const juce::String getName() const override { return "ChoralRoot"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 6; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int index) override {
        return index == 0 ? "Default" : juce::String{};
    }
    void changeProgramName(int, const juce::String&) override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void prepareToPlay(double, int) override;
    void releaseResources() override;
    void reset() override { resetPending = true; }
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;

    int get(int i) const;
    void set(int i, int v);
    std::array<juce::RangedAudioParameter*, ControlCount> controls {};
    std::atomic<unsigned> panelKeys {0}, buttons {0}, tapped {0}, keyTaps {0};
    std::array<std::atomic<int>,8> turns {};
    std::atomic<int> presets {0};
    std::atomic<bool> panic {false}, watch {false};
    juce::SpinLock displayLock;
    Display display;

private:
    void timerCallback() override;
    void run(juce::AudioBuffer<float>&, const juce::MidiBuffer&);
    void receive(juce::MidiMessage, int);
    void drain(int);
    void flush(int);
    void silence(int);
    void publish();
    void updatePanel();
    std::unique_ptr<Hardware> hw;
    std::array<int,ControlCount> values {};
    std::array<std::atomic<int>,DeviceControls> feedback {};
    std::atomic<bool> panelEdited {false};
    unsigned previousButtons=0;
    int notifyDelay=0;
    std::atomic<bool> resetPending {false};
    juce::MidiBuffer output;
    std::array<uint8_t,128> playing {};
    std::array<bool,128> held {}, pedalHeld {};
    double ratio=1, position=128;
    int tempo=120, framesToGUI=0, mask=0, route=0;
    unsigned hostKeys=0;
    float prevL=0, prevR=0;
    bool sustain=false, rolling=false, fresh=true;
    juce::SmoothedValue<float> gain;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChoralRoot)
};
