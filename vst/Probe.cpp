// SPDX-License-Identifier: GPL-3.0-only
// Load the actual VST3 bundle through a host, including its event buses.
// The optional second VST3 receives only the plug-in output, offline.
#include <juce_audio_processors/juce_audio_processors.h>
#include <iostream>
#include <set>
using namespace juce;
static void require(bool ok, String what) {
    if (!ok) throw std::runtime_error(what.toStdString());
}
struct Host : AudioPlayHead {
    bool rolling=false;
    double bpm=120;
    Optional<PositionInfo> getPosition() const override {
        PositionInfo pos; pos.setBpm(bpm); pos.setIsPlaying(rolling); return pos;
    }
};
struct Instrument {
    Host host;
    std::unique_ptr<AudioPluginInstance> p;
    AudioBuffer<float> audio;
    MidiBuffer midi;
    float peak=0;
    int block=256;
    Instrument(AudioPluginFormatManager& manager, String path, double rate=48000, int frames=256) : block(frames) {
        OwnedArray<PluginDescription> desc;
        manager.getFormat(0)->findAllTypesForFile(desc, File::getCurrentWorkingDirectory().getChildFile(path).getFullPathName());
        require(!desc.isEmpty(),"No VST3 classes found in "+path);
        String err;
        p=manager.createPluginInstance(*desc[0],rate,frames,err);
        require(p!=nullptr,err);
        p->setPlayHead(&host);
        p->prepareToPlay(rate,frames);
        audio.setSize(jmax(2,p->getTotalNumOutputChannels()),frames);
        std::cout<<p->getName()<<" @ "<<rate<<" Hz / "<<frames<<" samples, MIDI input "<<p->acceptsMidi()<<" output "<<p->producesMidi()<<std::endl;
    }
    ~Instrument() { p->releaseResources(); p->setPlayHead(nullptr); }
    AudioProcessorParameter* find(const String& name) {
        for (auto* x:p->getParameters()) if (x->getName(128)==name) return x;
        throw std::runtime_error("Missing "+name.toStdString());
    }
    void set(String name,int index) {
        auto* x=find(name);
        x->setValueNotifyingHost(index/(float)(x->getNumSteps()-1));
    }
    void tick() {
        audio.clear();
        p->processBlock(audio,midi);
        auto a=audio.getMagnitude(0,block);
        require(std::isfinite(a) && a<8,"Invalid audio");
        peak=jmax(peak,a);
    }
    void press(int key, int velocity, int when=0) {
        midi.addEvent(velocity ? MidiMessage::noteOn(1,key,(uint8)velocity) : MidiMessage::noteOff(1,key),when);
    }
    std::set<int> notes(bool down, int offset=-1) {
        std::set<int> keys;
        for (auto event:midi) {
            auto m=event.getMessage();
            if ((down && m.isNoteOn()) || (!down && m.isNoteOff())) {
                keys.insert(m.getNoteNumber());
                if (offset>=0) require(event.samplePosition==offset,"Wrong MIDI offset");
            }
        }
        return keys;
    }
};
int main(int argc,char** argv) {
    ScopedJuceInitialiser_GUI gui;
    try {
        require(argc>=2,"Probe ChoralRoot.vst3 [Massive.vst3]");
        AudioPluginFormatManager manager;
        manager.addFormat(new VST3PluginFormat);
        Instrument a(manager,argv[1]);
        require(a.p->acceptsMidi() && a.p->producesMidi() && a.p->hasEditor(),"Missing buses or editor");
        const std::set<int> triad{60,64,67};
        a.press(60,96,31);
        a.tick();
        std::cout<<"C root ->";
        for (auto note:a.notes(true)) std::cout<<" "<<note;
        std::cout<<std::endl;
        require(a.notes(true,31)==triad,"Wrong C triad");
        for (int i=0;i<80;++i) { a.midi.clear(); a.tick(); }
        std::cout<<"FM-1 peak "<<a.peak<<std::endl;
        require(a.peak>0.00001f,"Silent internal audio");
        a.midi.clear(); a.press(60,0,77); a.tick();
        require(a.notes(false,77)==triad,"Missing note-offs");
        a.midi.clear(); a.press(60,100); a.tick();
        a.midi.clear(); a.press(64,90); a.tick();
        a.midi.clear(); a.press(60,0); a.tick();
        require(a.notes(false)==std::set<int>{60},"Shared notes released prematurely");
        a.midi.clear(); a.press(64,0); a.tick();
        require(a.notes(false)==std::set<int>{64,67,71},"Shared notes stuck");
        a.set("Latch",1);
        a.midi.clear(); a.press(60,100); a.tick();
        a.midi.clear(); a.press(60,0); a.tick();
        require(a.notes(false).empty(),"Latch dropped");
        a.set("Latch",0);
        a.midi.clear(); a.tick();
        require(a.notes(false)==triad,"Latch release");
        a.set("MIDI input",1);
        std::set<int> panel;
        for(int i=0;i<40;++i) {
            a.midi.clear();
            if (i==0) a.press(56,100); // G#2, the hardware Minor key
            if (i==12) a.press(60,100);
            a.tick();
            for(auto note:a.notes(true)) panel.insert(note);
        }
        require(panel==std::set<int>{60,63,67},"FM-1 keybed");
        for(int i=0;i<10;++i) {
            a.midi.clear();
            if (!i) { a.press(60,0); a.press(56,0); }
            a.tick();
            for(auto note:a.notes(false)) panel.erase(note);
        }
        require(panel.empty(),"FM-1 release");
        a.set("MIDI input",0);
        a.set("Audio",0);
        a.set("Chord",2);
        a.set("Minor seventh",1);
        a.midi.clear();
        for(int i=0;i<6;++i) a.tick();
        a.peak=0;
        a.press(60,90); a.tick();
        const std::set<int> minor{60,63,67,70};
        require(a.notes(true)==minor && a.peak==0,"MIDI-only minor 7");
        MemoryBlock state;
        a.p->getStateInformation(state);
        std::cout<<"State "<<state.getSize()<<" bytes"<<std::endl;
        Instrument b(manager,argv[1],44100,127);
        b.p->setStateInformation(state.getData(),(int)state.getSize());
        b.press(60,94); b.tick();
        require(b.notes(true)==minor,"State recall");
        a.midi.clear(); a.press(60,0); a.tick();
        require(a.notes(false)==minor,"Instance isolation");
        b.host.rolling=true;
        b.midi.clear(); b.tick(); b.host.rolling=false;
        b.midi.clear(); b.tick();
        require(b.notes(false)==minor,"Transport stop");
        a.set("Chord",0); a.set("Minor seventh",0);
        a.set("Performance",4);
        for (int tempo : {120,90}) {
            a.host.bpm=tempo;
            int n=0;
            for (int i=0;i<186;++i) {
                a.midi.clear();
                if (!i) a.press(60,100);
                a.tick();
                n+=(int)a.notes(true).size();
            }
            std::cout<<"Arp at "<<tempo<<" BPM, hits "<<n<<std::endl;
            require(n==(tempo==120?4:3),"Host sync");
            a.midi.clear(); a.press(60,0); a.tick();
        }
        a.set("MIDI out",3);
        a.midi.clear(); a.press(60,96); a.tick();
        require(a.notes(true)==triad,"Raw chord during arp");
        a.midi.clear(); a.press(60,0); a.tick();
        a.set("Performance",0); a.set("Bass",1); a.set("MIDI out",1);
        a.midi.clear(); a.press(60,96); a.tick();
        require(a.notes(true).size()==1,"Bass only");
        a.midi.clear(); a.press(60,0); a.tick();
        a.set("Bass",0); a.set("MIDI out",0);
        Instrument c(manager,argv[1],96000,512);
        for (int engine=0;engine<7;++engine) {
            c.set("Engine",engine);
            for (int i=0;i<35;++i) { c.midi.clear(); c.tick(); }
            c.peak=0;
            for (int i=0;i<60;++i) {
                c.midi.clear();
                if (!i) c.press(60,100);
                c.tick();
            }
            std::cout<<c.find("Engine")->getCurrentValueAsText()<<" peak "<<c.peak<<std::endl;
            require(c.peak>0.00001f,"Silent engine");
            c.midi.clear(); c.press(60,0); c.tick();
        }
        if (argc>2) {
            Instrument synth(manager,argv[2]);
            float quiet=0;
            for (int i=0;i<32;++i) { synth.midi.clear(); synth.tick(); }
            quiet=synth.peak;
            for (int i=0;i<180;++i) {
                a.midi.clear();
                if (!i) a.press(60,94);
                if (i==120) a.press(60,0);
                a.tick();
                if (!i) require(a.notes(true)==triad,"External chord");
                if (i==120) require(a.notes(false)==triad,"External release");
                synth.midi=a.midi;
                synth.tick();
            }
            std::cout<<"Receiver idle "<<quiet<<", chord peak "<<synth.peak<<", generator peak "<<a.peak<<std::endl;
            require(synth.peak>quiet+0.0001f && a.peak==0,"External instrument audio");
        }
        std::cout<<"PASS"<<std::endl;
        return 0;
    } catch (const std::exception& e) {
        std::cerr<<"FAIL "<<e.what()<<std::endl;
        return 1;
    }
}
