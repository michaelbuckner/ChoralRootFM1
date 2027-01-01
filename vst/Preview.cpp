// SPDX-License-Identifier: GPL-3.0-only
#include "Processor.h"
#include <iostream>
using namespace juce;
int main() {
    ScopedJuceInitialiser_GUI gui;
    auto p=std::make_unique<ChoralRoot>();
    for (int i=0;i<p->getNumPrograms();++i) {
        if (p->getProgramName(i).trim().isEmpty()) {
            std::cerr<<"Empty host program name at index "<<i<<std::endl;
            return 9;
        }
    }
    p->setRateAndBufferSizeDetails(48000,256);
    p->prepareToPlay(48000,256);
    std::unique_ptr<AudioProcessorEditor> ui(p->createEditor());
    AudioBuffer<float> audio(2,256);
    MidiBuffer midi;
    for (int i=0;i<400;++i) {
        midi.clear();
        if (i==200) midi.addEvent(MidiMessage::noteOn(1,60,(uint8)95),0);
        p->processBlock(audio,midi);
    }
    Timer::callPendingTimersSynchronously();
    Thread::sleep(50);
    Timer::callPendingTimersSynchronously();
    for (int w:{960,720,1440}) {
        ui->setSize(w,w*620/960);
        auto image=ui->createComponentSnapshot(ui->getLocalBounds());
        auto file=File::getCurrentWorkingDirectory().getChildFile("build/play-"+String(w)+".png");
        FileOutputStream out(file);
        out.setPosition(0); out.truncate();
        if (!PNGImageFormat().writeImageToStream(image,out)) return 1;
    }
    if (p->display.fault || !p->display.notes[60]) return 2;

    auto step=[&](int blocks,int velocity=-1) {
        int notes=0;
        for(int i=0;i<blocks;++i) {
            midi.clear();
            if (i==0 && velocity>=0)
                midi.addEvent(velocity ? MidiMessage::noteOn(1,60,(uint8)velocity) : MidiMessage::noteOff(1,60),0);
            p->processBlock(audio,midi);
            for (auto e:midi) notes+=e.getMessage().isNoteOn();
        }
        return notes;
    };
    auto tap=[&](int button) {
        p->buttons=1u<<button;
        int n=step(12);
        p->buttons=0;
        return n+step(12);
    };
    step(15,0);
    p->presets=1;
    step(16);
    String sound(p->display.sound);
    if (sound=="TINE EP" || sound.isEmpty()) return 3;
    tap(11); // Rec, then one isolated chord, then close the take
    if (step(60,95)!=3) return 4;
    step(35,0);
    int replay=tap(11)+step(430);
    std::cout<<"Loop note-ons "<<replay<<std::endl;
    if (replay<3) return 5;
    tap(10); // stop
    MemoryBlock state;
    p->getStateInformation(state);
    p->presets=1;
    step(20);
    p->setStateInformation(state.getData(),(int)state.getSize());
    step(30);
    std::cout<<"Preset "<<sound<<" recalled as "<<p->display.sound<<std::endl;
    if (String(p->display.sound)!=sound) return 6;
    int recalled=tap(10)+step(430);
    std::cout<<"Recalled loop note-ons "<<recalled<<std::endl;
    if (recalled<3 || p->display.fault) return 7;
    p->panic=true;
    step(10);
    return step(430)==0?0:8;
}
