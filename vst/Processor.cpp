// SPDX-License-Identifier: GPL-3.0-only
#include "Processor.h"
#include "device.h"
#include "wasm-rt-exceptions.h"
#include "wasm-rt-impl.h"

using namespace juce;
constexpr int flashSize = 1 << 20;
struct Hardware {
    w2c_fm fm {};
    bool fault = false;
    float *left = nullptr, *right = nullptr;
    uint32_t* events = nullptr;
    uint8_t* bytes(u32 off) { return fm.w2c_memory.data + off; }
    explicit Hardware(const void* flash = nullptr, int master = 724) {
        static const bool initialised = (wasm_rt_init(), true);
        ignoreUnused(initialised);
        if (wasm_rt_impl_try()) { fault = true; return; }
        wasm2c_fm_instantiate(&fm, reinterpret_cast<w2c_wasi__snapshot__preview1*>(&fm));
        w2c_fm_0x5Finitialize(&fm);
        if (flash) {
            memcpy(bytes(w2c_fm_web_flash_stage(&fm)), flash, flashSize);
            w2c_fm_web_flash_stage_len(&fm, flashSize);
        }
        w2c_fm_vst_start(&fm);
        if (master != 724) w2c_fm_web_enc(&fm,7,roundToInt((master - 724) / 16.0));
        left = reinterpret_cast<float*>(bytes(w2c_fm_web_out_l(&fm)));
        right = reinterpret_cast<float*>(bytes(w2c_fm_web_out_r(&fm)));
        events = reinterpret_cast<uint32_t*>(bytes(w2c_fm_vst_buffer(&fm)));
    }
    ~Hardware() { if (fm.w2c_memory.data) wasm2c_fm_free(&fm); }
    int save(void* dest) {
        if (fault || wasm_rt_impl_try()) return -1;
        auto master = w2c_fm_vst_save(&fm);
        memcpy(dest, bytes(w2c_fm_web_flash(&fm)), flashSize);
        return (int)master;
    }
};

ChoralRoot::ChoralRoot() : AudioProcessor(BusesProperties().withOutput("Stereo", AudioChannelSet::stereo(),true)),
                           hw(std::make_unique<Hardware>()) {
    auto param = [this](Control c, const char* id, const char* label, StringArray options, int initial) {
        addParameter(controls[c] = new AudioParameterChoice(ParameterID(id,1),label,options,initial));
    };
    auto number = [this](Control c, const char* id, const char* label, int lo, int hi, int initial) {
        addParameter(controls[c] = new AudioParameterInt(ParameterID(id,1),label,lo,hi,initial));
    };
    param(KeyMode,"key","Key mode",{"Off","On"},1);
    param(Tonic,"tonic","Tonic",{"C","C#","D","Eb","E","F","F#","G","Ab","A","Bb","B"},0);
    param(Scale,"scale","Scale",{"Major","Minor","Dorian","Phrygian","Lydian","Mixolydian","Locrian",
        "Harmonic minor","Melodic minor","Major pent.","Minor pent.","Blues","Phrygian dom.","Double harmonic",
        "Hirajoshi","Whole tone","Dim W-H","Dim H-W","Bebop dom.","Bebop major","Bebop minor","6-Dim","m6-Dim"},0);
    param(PlayStyle,"style","Play style",{"Simple","Advanced","Free"},0);
    number(Transpose,"transpose","Transpose",-24,24,0);
    number(Voicing,"voicing","Voicing",-12,12,0);
    param(Bass,"bass","Bass",{"Off","On"},0);
    param(BassStyle,"bassStyle","Bass mode",{"Chords only","Unison","Single notes","Solo"},0);
    param(Latch,"latch","Latch",{"Off","On"},0);
    param(Perform,"perform","Performance",{"Off","Strum","Strum 2 oct","Slop","Arpeggio","Arp 2 oct","Pattern","Harp"},0);
    param(Division,"division","Division",{"2/1","1/1","1/2","1/2 T","1/4","1/4 T","1/8","1/8 T","1/16","1/16 T","1/32","1/32 T"},6);
    number(Pattern,"pattern","Pattern",1,12,1);
    number(StrumTime,"rate","Rate (ms)",1,1000,35);
    param(Engine,"engine","Engine",{"FM6","FM Tone","VA","CZ-1","P5","Wheel","Grain"},0);
    param(Quality,"quality","Chord",{"Auto","Dim","Minor","Major","Sus"},0);
    param(Sixth,"sixth","Sixth",{"Off","On"},0);
    param(Seventh,"seventh","Minor seventh",{"Off","On"},0);
    param(MajorSeven,"major7","Major seventh",{"Off","On"},0);
    param(Ninth,"ninth","Ninth",{"Off","On"},0);
    param(InputMode,"input","MIDI input",{"All roots","FM-1 keys"},0);
    param(OutputMode,"output","MIDI out",{"Performance","Bass","Both","Raw chord"},0);
    param(MonitorSound,"monitor","Audio",{"MIDI only","FM-1 + MIDI"},1);
    number(Level,"level","Level (dB)",-60,6,-3);
    for (auto& f : feedback) f = -1;
    for (auto& t : turns) t = 0;
    startTimerHz(24);
}
ChoralRoot::~ChoralRoot() { stopTimer(); }
int ChoralRoot::get(int i) const {
    auto* p = controls[(size_t)i];
    return roundToInt(p->convertFrom0to1(p->getValue()));
}
void ChoralRoot::set(int i, int value) {
    auto* p=controls[(size_t)i];
    p->beginChangeGesture();
    p->setValueNotifyingHost(p->convertTo0to1((float)value));
    p->endChangeGesture();
}
void ChoralRoot::timerCallback() {
    // A preset change, completed loop or edit on the emulated front panel
    // can alter the saved flash without changing any exposed parameter.
    if (panelEdited.exchange(false)) notifyDelay=5;
    if (notifyDelay>0 && --notifyDelay==0)
        updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
    for (int i=0;i<DeviceControls;++i) {
        int f = feedback[i].exchange(-1);
        if (f >= 0 && get(i) == (f >> 16) - 128) set(i,(f & 65535) - 128);
    }
}
bool ChoralRoot::isBusesLayoutSupported(const BusesLayout& b) const {
    return b.getMainOutputChannelSet() == AudioChannelSet::stereo() && b.getMainInputChannelSet().isDisabled();
}
void ChoralRoot::prepareToPlay(double rate, int block) {
    ratio = 44100.0 / rate;
    output.ensureSize((size_t)jmax(65536,block*64));
    gain.reset(rate,0.008);
    gain.setCurrentAndTargetValue(get(MonitorSound) ? Decibels::decibelsToGain((float)get(Level)) : 0.f);
    resetPending = true;
}
void ChoralRoot::releaseResources() { resetPending = true; }

void ChoralRoot::drain(int sample) {
    auto n = w2c_fm_vst_drain(&hw->fm);
    static constexpr int routes[] = {1,2,3,4};
    for (unsigned i=0;i<n;++i) {
        uint32_t x=hw->events[i];
        int bit=1 << (x >> 16), key=(x >> 8) & 127;
        auto velocity=(uint8)(x & 127);
        if (!(routes[route] & bit)) continue;
        auto& owners=playing[(size_t)key];
        if (velocity) {
            if (owners) output.addEvent(MidiMessage::noteOff(1,key),sample);
            owners |= (uint8_t)bit;
            output.addEvent(MidiMessage::noteOn(1,key,velocity),sample);
        } else if (owners & bit) {
            owners &= (uint8_t)~bit;
            if (!owners) output.addEvent(MidiMessage::noteOff(1,key),sample);
        }
    }
}
void ChoralRoot::silence(int sample) {
    for (int i=0;i<128;++i)
        if (playing[(size_t)i]) output.addEvent(MidiMessage::noteOff(1,i),sample);
    playing.fill(0);
}
void ChoralRoot::flush(int sample) {
    auto* f=&hw->fm;
    hostKeys=0;
    held.fill(false);
    pedalHeld.fill(false);
    sustain=false;
    w2c_fm_web_keys(f,panelKeys.load());
    w2c_fm_vst_stop(f);
    drain(sample);
    silence(sample);
}
void ChoralRoot::receive(MidiMessage m, int at) {
    auto* f=&hw->fm;
    if (m.isAllNotesOff() || m.isAllSoundOff()) { flush(at); return; }
    if (m.isController() && m.getControllerNumber()==64) {
        sustain=m.getControllerValue()>=64;
        if (!sustain) {
            for (int i=0;i<128;++i)
                if (pedalHeld[i]) { pedalHeld[i]=false; w2c_fm_vst_key(f,i,0); drain(at); }
        }
    } else if (m.isNoteOnOrOff()) {
        int key=m.getNoteNumber();
        bool down=m.isNoteOn();
        if (values[InputMode] && key>=53 && key<=79) {
            auto bit=1u << (key-53);
            hostKeys=down ? hostKeys | bit : hostKeys & ~bit;
            w2c_fm_web_keys(f,hostKeys | panelKeys.load());
        } else {
            if (down && (held[key] || pedalHeld[key])) w2c_fm_vst_key(f,key,0);
            held[key]=down;
            pedalHeld[key]=!down && sustain;
            if (!pedalHeld[key]) w2c_fm_vst_key(f,key,down ? m.getVelocity() : 0);
        }
    } else if (m.isController() || m.isPitchWheel() || m.isChannelPressure()) {
        output.addEvent(m,at);
    }
    drain(at);
}

void ChoralRoot::updatePanel() {
    auto* f=&hw->fm;
    unsigned b=buttons.load();
    if (b!=previousButtons) { previousButtons=b; panelEdited=true; }
    w2c_fm_web_buttons(f,b);
    if (auto taps=tapped.exchange(0)) { w2c_fm_web_buttons_tap(f,taps); panelEdited=true; }
    w2c_fm_web_keys(f,hostKeys | panelKeys.load());
    if (auto taps=keyTaps.exchange(0)) w2c_fm_web_keys_tap(f,taps);
    for (unsigned i=0;i<8;++i)
        if (int steps=turns[i].exchange(0)) { w2c_fm_web_enc(f,i,steps); panelEdited=true; }
    if (int s=presets.exchange(0)) { w2c_fm_vst_preset(f,s); panelEdited=true; }
}
void ChoralRoot::publish() {
    auto* f=&hw->fm;
    // Return front-panel changes to the host from the message thread.
    for (int i=0;i<DeviceControls;++i) {
        int v=(int)w2c_fm_vst_get(f,i);
        feedback[i] = v==values[i] ? -1 : ((values[i]+128)<<16) | (v+128);
    }
    if (!watch) return;
    SpinLock::ScopedTryLockType lock(displayLock);
    if (!lock.isLocked()) return;
    memcpy(display.lcd.data(),hw->bytes(w2c_fm_web_fb(f)),display.lcd.size());
    memcpy(display.leds.data(),hw->bytes(w2c_fm_web_leds(f)),display.leds.size());
    auto* name = reinterpret_cast<char*>(hw->bytes(w2c_fm_vst_preset(f,0)));
    for (int j=0;j<39;++j) if (!(display.sound[j]=name[j])) break;
    display.fmLayout=w2c_fm_web_layout(f)!=0;
    display.bpm=tempo;
    for (int j=0;j<128;++j) display.notes[j]=playing[j]!=0;
    display.fault=false;
}


void ChoralRoot::run(AudioBuffer<float>& audio, const MidiBuffer& midi) {
    auto* f=&hw->fm;
    int n=audio.getNumSamples();
    bool stop=resetPending.exchange(false);
    if (auto* playHead=getPlayHead()) {
        if (auto p=playHead->getPosition()) {
            if (auto bpm=p->getBpm()) tempo=jlimit(20,300,roundToInt(*bpm));
            stop |= rolling && !p->getIsPlaying();
            rolling=p->getIsPlaying();
        }
    }
    bool hard=panic.exchange(false);
    if (stop || hard || values[InputMode]!=get(InputMode) || route!=get(OutputMode)) {
        flush(0);
        if (hard) w2c_fm_vst_panic(f);
        position=128;
        prevL=prevR=0;
    }
    for (int i=0;i<ControlCount;++i) {
        int v=get(i);
        if (i<DeviceControls && (fresh || v!=values[i]) && v!=(int)w2c_fm_vst_get(f,i))
            w2c_fm_vst_set(f,i,v);
        values[i]=v;
    }
    route=values[OutputMode];
    fresh=false;
    w2c_fm_vst_tempo(f,tempo);
    int shape=values[Quality] ? 1 << (values[Quality]-1) : 0;
    for (int i=0;i<4;++i) shape |= values[Sixth+i] << (4+i);
    if (mask!=shape) { w2c_fm_vst_shape(f,mask,shape); mask=shape; }
    gain.setTargetValue(values[MonitorSound] ? Decibels::decibelsToGain((float)values[Level]) : 0.f);
    updatePanel();
    drain(0);
    auto* l=audio.getWritePointer(0);
    auto* r=audio.getWritePointer(1);
    auto it=midi.begin();
    // One source sample of causal interpolation. A firmware block is
    // rendered only as its first sample is due, including during MIDI-only use.
    for (int i=0;i<n;++i) {
        while (it!=midi.end() && (*it).samplePosition<=i) {
            receive((*it).getMessage(),i);
            ++it;
        }
        while (position>=128) {
            position-=128;
            prevL=hw->left[127]; prevR=hw->right[127];
            w2c_fm_web_render(f,128);
            drain(i);
        }
        int k=(int)position;
        float frac=(float)(position-k), level=gain.getNextValue();
        l[i]=level*((k ? hw->left[k-1] : prevL)*(1-frac)+hw->left[k]*frac);
        r[i]=level*((k ? hw->right[k-1] : prevR)*(1-frac)+hw->right[k]*frac);
        position+=ratio;
    }
    framesToGUI-=n;
    if (framesToGUI<=0) { publish(); framesToGUI=(int)(getSampleRate()/30); }
}
void ChoralRoot::processBlock(AudioBuffer<float>& audio, MidiBuffer& midi) {
    ScopedNoDenormals noDenormals;
    output.clear();
    if (!audio.getNumSamples() || audio.getNumChannels()<2) { midi.clear(); return; }
    if (hw->fault || wasm_rt_impl_try()) {
        hw->fault=true;
        audio.clear();
        silence(0);
        SpinLock::ScopedTryLockType lock(displayLock);
        if (lock.isLocked()) display.fault=true;
    } else run(audio,midi);
    midi.clear();
    midi.addEvents(output,0,-1,0);
}
void ChoralRoot::processBlockBypassed(AudioBuffer<float>& audio, MidiBuffer& midi) {
    output.clear(); silence(0);
    audio.clear(); midi.clear(); midi.addEvents(output,0,-1,0);
    resetPending=true;
}

void ChoralRoot::getStateInformation(MemoryBlock& state) {
    MemoryBlock flash(flashSize);
    int master;
    XmlElement xml("ChoralRoot");
    {
        const ScopedLock lock(getCallbackLock());
        master=hw->save(flash.getData());
        for (int i=0;i<ControlCount;++i) xml.setAttribute(controls[i]->paramID,get(i));
    }
    if (master>=0) {
        MemoryOutputStream compressed;
        {
            GZIPCompressorOutputStream zip(compressed,1);
            zip.write(flash.getData(),flashSize);
        }
        xml.setAttribute("master",master);
        xml.setAttribute("flash",compressed.getMemoryBlock().toBase64Encoding());
    }
    copyXmlToBinary(xml,state);
}
void ChoralRoot::setStateInformation(const void* data,int size) {
    auto xml=getXmlFromBinary(data,size);
    if (!xml || !xml->hasTagName("ChoralRoot")) return;
    MemoryBlock compressed,flash(flashSize);
    auto encoded=xml->getStringAttribute("flash");
    if (encoded.isNotEmpty()) {
        if (encoded.length()>2*flashSize || !compressed.fromBase64Encoding(encoded)) return;
        MemoryInputStream in(compressed,false);
        GZIPDecompressorInputStream zip(in);
        if (zip.read(flash.getData(),flashSize)!=flashSize) return;
    }
    auto next=std::make_unique<Hardware>(encoded.isEmpty()?nullptr:flash.getData(),
                                         jlimit(0,1023,xml->getIntAttribute("master",724)));
    if (next->fault) return;
    const ScopedLock lock(getCallbackLock());
    hw.swap(next);
    for (auto& x: feedback) x=-1;
    for (auto* p:controls) if (xml->hasAttribute(p->paramID))
        p->setValueNotifyingHost(p->convertTo0to1((float)xml->getIntAttribute(p->paramID)));
    mask=0;
    fresh=true;
    resetPending=true;
    framesToGUI=0;
}
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ChoralRoot; }
