// SPDX-License-Identifier: GPL-3.0-only
#include "Processor.h"

using namespace juce;
namespace {
using Rect = Rectangle<int>;
const Colour paper(0xfff3f3ec), ink(0xff111519), card(0xff1b2026), edge(0xff333b42),
             quiet(0xffa2adb5), mint(0xff70ead0), amber(0xffffb578), red(0xffff8d87);
constexpr int W=960, H=620;
enum Hit { Mode=100, Panic, Previous, Next, Piano=200, Shape=300, ButtonId=400, Knob=500 };
struct Area { Rect r; int id; };

class Editor final : public AudioProcessorEditor, private Timer {
    ChoralRoot& p;
    Display frame;
    Image lcd{Image::RGB,240,240,true};
    std::vector<Area> areas;
    bool panel=false;
    int hover=-1, pressed=-1, lastY=0;
    unsigned pinned=0;
    std::array<int,8> rotations {};
    float scale() const { return jmin(getWidth()/(float)W,getHeight()/(float)H); }
    static void box(Graphics& g,Rect r,Colour c,float rad=7) {
        g.setColour(c); g.fillRoundedRectangle(r.toFloat(),rad);
    }
    static void label(Graphics& g,Rect r,String txt,float size,Colour c,
                      Justification align=Justification::centredLeft,bool bold=false) {
        g.setColour(c);
        g.setFont(Font("Segoe UI",size,bold ? Font::bold : Font::plain));
        g.drawFittedText(txt,r,align,1,0.8f);
    }
    void hit(Rect r,int id) { areas.push_back({r,id}); }
    void pill(Graphics& g, Rect r, int id, const String& txt, bool on=false, Colour accent=mint) {
        hit(r,id);
        auto bg=on ? accent : hover==id ? edge.brighter(.15f) : edge;
        box(g,r,bg,6);
        label(g,r.reduced(3,0),txt,15,on?ink:accent==mint?paper:accent,Justification::centred,true);
    }
    void control(Graphics& g,Rect r,int id,const String& name) {
        auto* param=p.controls[id];
        bool number=dynamic_cast<AudioParameterInt*>(param)!=nullptr;
        const bool binary=param->getNumSteps()==2;
        bool active=binary && p.get(id);
        hit(r,id);
        box(g,r,hover==id ? edge : card);
        auto x=r.getX(),y=r.getY(),w=r.getWidth();
        label(g,{x+11,y+4,w-16,17},name,12,quiet,Justification::centredLeft,true);
        auto v=param->getCurrentValueAsText();
        if ((id==Voicing || id==Transpose || id==Level) && p.get(id)>0) v="+"+v;
        if (id==Level) v+=" dB";
        if (id==StrumTime) v+=" ms";
        label(g,{x+10,y+20,w-27,26},v,18,active?mint:paper,Justification::centredLeft,true);
        if (binary) {
            g.setColour(active?mint:quiet.darker(.55f));
            g.fillEllipse((float)r.getRight()-20,(float)y+28,8,8);
        } else if (number) {
            box(g,{x+10,r.getBottom()-6,w-20,2},edge.brighter(.15f),1);
            box(g,{x+10,r.getBottom()-6,roundToInt((w-20)*param->getValue()),2},amber,1);
        } else {
            Path vPath;
            auto xp=(float)r.getRight()-17;
            vPath.startNewSubPath(xp-4,(float)y+30); vPath.lineTo(xp,(float)y+34); vPath.lineTo(xp+4,(float)y+30);
            g.setColour(quiet); g.strokePath(vPath,PathStrokeType(1.5f));
        }
    }
    void timerCallback() override {
        {
            SpinLock::ScopedTryLockType lock(p.displayLock);
            if (!lock.isLocked()) return;
            frame=p.display;
        }
        Image::BitmapData pix(lcd,Image::BitmapData::writeOnly);
        for (int y=0;y<240;++y) for (int x=0;x<240;++x) {
            auto i=(y*240+x)*2;
            int v=(frame.lcd[i]<<8)|frame.lcd[i+1];
            pix.setPixelColour(x,y,Colour::fromRGB((uint8)((v>>11)*255/31),(uint8)(((v>>5)&63)*255/63),(uint8)((v&31)*255/31)));
        }
        repaint();
    }
    void playView(Graphics& g) {
        const int ids[]={KeyMode,Tonic,Scale,PlayStyle,Voicing,Transpose,Latch,Bass,
                         Perform,Division,Pattern,StrumTime,Engine,BassStyle,InputMode,Level};
        const char* names[]={"KEY MODE","TONIC","SCALE","PLAY STYLE","VOICING","TRANSPOSE","LATCH","BASS",
                             "PERFORMANCE","DIVISION","PATTERN","RATE AT 120 BPM","ENGINE","BASS MODE","MIDI INPUT","LEVEL"};
        for (int i=0;i<16;++i)
            control(g,{300+(i%4)*161,80+(i/4)*64,153,56},ids[i],names[i]);
    }
    void panelView(Graphics& g) {
        const char* labels[]={"FX","Key","Bass",frame.fmLayout?"Lock":"Latch","Edit","Opt","Home",
                              "Save","Perf","Seq","Play","Rec","Oct -","Oct +"};
        for(int i=0;i<14;++i) {
            bool lit=frame.leds[27+i]>=2 || (i==10 && frame.leds[41]) || (p.buttons.load() & (1u<<i));
            pill(g,{300+92*(i%7),80+45*(i/7),84,37},ButtonId+i,labels[i],lit,i==11?red:mint);
        }
        const char* knobs[]={"Select","Algorithm","Presets","Knob 1","Knob 2","Knob 3","Knob 4","Master"};
        const Colour colours[]={paper,paper,paper,amber,mint,Colour(0xff97b3ff),Colour(0xffee9cde),paper};
        for(int i=0;i<8;++i) {
            Rect r(300+i*80,183,76,96);
            hit(r,Knob+i);
            auto x=(float)r.getCentreX(), y=(float)r.getY()+34.f;
            g.setColour(hover==Knob+i?edge.brighter(.18f):edge); g.fillEllipse(x-28,y-28,56,56);
            g.setColour(card); g.fillEllipse(x-24,y-24,48,48);
            g.setColour(colours[i]);
            float angle=rotations[i]*.2f;
            g.drawLine(x+std::sin(angle)*12,y-std::cos(angle)*12,x+std::sin(angle)*24,y-std::cos(angle)*24,3);
            label(g,r.removeFromBottom(28),knobs[i],14,colours[i],Justification::centred,true);
        }
        box(g,{300,291,636,37},card);
        label(g,{312,291,612,37},"Hold for layers     /     Right-click to pin     /     Drag or scroll to turn     /     Home to return",14,quiet);
    }
    void keyboard(Graphics& g) {
        int white=0;
        const char* keyNames[]={"6","Dim","m7","Min","M7","Maj","9"};
        const char* classic[]={"6","Dim","m7","Min","M7","Maj","Lock","9","Sus"};
        for (int layer=0;layer<2;++layer) {
            white=0;
            for (int i=0;i<27;++i) {
                int note=53+i;
                bool black=MidiMessage::isMidiNoteBlack(note);
                if (layer==(int)black) {
                    auto x=24+57*white;
                    Rect k=black ? Rect(x-18,460,36,74) : Rect(x,460,55,116);
                    bool chord=i<(frame.fmLayout?7:9);
                    bool held=((p.panelKeys.load()>>i)&1u) || (frame.leds[i]==2 && chord);
                    bool lit=held || frame.notes[note];
                    Colour base=black?Colour(0xff262b31):paper;
                    if (chord) base=black?Colour(0xff574439):Colour(0xfff2d6bc);
                    if (hover==Piano+i) base=base.interpolatedWith(mint,.35f);
                    if (black) box(g,k.expanded(2,2),ink,5);
                    box(g,k,lit?(chord?amber:mint):base,4);
                    if (chord || note%12==0)
                        label(g,k.withTop(k.getBottom()-27),chord ? String(frame.fmLayout?keyNames[i]:classic[i])
                             :MidiMessage::getMidiNoteName(note,true,true,3),
                             14,black&&!lit?paper:ink,Justification::centred,true);
                    if (!chord && frame.leds[i]) {
                        g.setColour(frame.leds[i]==3?Colour(0xff0b886e):black?quiet:edge.withAlpha(.5f));
                        g.fillEllipse((float)k.getCentreX()-2.5f,(float)k.getBottom()-(note%12?10:32),5,5);
                    }
                    hit(k,Piano+i);
                }
                if (!black) ++white;
            }
        }
    }
    void paint(Graphics& g) override {
        areas.clear();
        g.fillAll(ink);
        g.addTransform(AffineTransform::scale(scale()));
        for(int i=0;i<5;++i) {
            const int h[]={14,28,20,34,18};
            box(g,{25+7*i,35-h[i]/2,4,h[i]},mint,2);
        }
        label(g,{73,10,186,47},"ChoralRoot",30,paper,Justification::centredLeft,true);
        label(g,{242,14,78,42},"FM-1",15,quiet,Justification::centredLeft,true);
        pill(g,{345,18,92,34},Mode,"Play",!panel);
        pill(g,{441,18,92,34},Mode+1,"Panel",panel);
        label(g,{600,17,210,36},String(frame.bpm)+" BPM    /    HOST SYNC",14,quiet,Justification::centredRight,true);
        pill(g,{840,18,96,34},Panic,"Panic",false,red);
        g.setColour(edge); g.drawHorizontalLine(68,24,936);
        box(g,{24,80,256,248},Colour(0xff000000),10);
        g.drawImageAt(lcd,32,84);
        if (frame.fault) label(g,{34,130,224,80},"Reload the instrument",18,red,Justification::centred);
        if (panel) panelView(g); else playView(g);
        box(g,{24,340,256,54},card);
        pill(g,{32,349,36,36},Previous,"<");
        pill(g,{236,349,36,36},Next,">");
        label(g,{72,345,160,43},String::fromUTF8(frame.sound),16,paper,Justification::centred,true);
        control(g,{300,340,153,54},MonitorSound,"AUDIO");
        control(g,{461,340,153,54},OutputMode,"MIDI OUT");
        String notes;
        for(int i=0;i<128;++i) if (frame.notes[i]) notes+=MidiMessage::getMidiNoteName(i,true,true,3)+"  ";
        label(g,{635,342,296,20},"OUTPUT NOTES",12,quiet,Justification::centredLeft,true);
        label(g,{634,362,302,26},notes.isEmpty()?"Play a root":notes,18,notes.isEmpty()?quiet:mint,Justification::centredLeft,true);
        const char* quality[]={"Auto","Dim","Min","Maj","Sus"};
        const char* ext[]={"6","m7","M7","9"};
        label(g,{24,406,67,38},"CHORD",12,quiet,Justification::centredLeft,true);
        for (int i=0;i<5;++i) pill(g,{91+84*i,408,78,34},Shape+i,quality[i],p.get(Quality)==i);
        label(g,{536,406,106,38},"EXTENSIONS",12,quiet,Justification::centredLeft,true);
        for (int i=0;i<4;++i) pill(g,{646+74*i,408,68,34},Sixth+i,ext[i],p.get(Sixth+i)!=0,amber);
        keyboard(g);
        String hint=panel?"The FM-1 keys control layers and play roots. Use Oct - and Oct + for Back and OK."
                         :"Play C3 for a chord. Choose MIDI only to hear your instrument on a second Live track.";
        if (hover>=0 && hover<ControlCount && dynamic_cast<AudioParameterInt*>(p.controls[hover]))
            hint="Drag up or down to adjust. Hold Shift for fine control. Double-click to reset.";
        if (hover==OutputMode || hover==MonitorSound || !p.get(MonitorSound))
            hint="Live track 2    /    MIDI From   >   ChoralRoot track   >   ChoralRoot plug-in    /    Monitor   >   In";
        label(g,{24,581,910,34},hint,14,quiet);
    }
    int lookup(const MouseEvent& e) {
        auto pt=(e.position/scale()).roundToInt();
        for (auto it=areas.rbegin();it!=areas.rend();++it) if (it->r.contains(pt)) return it->id;
        return -1;
    }
    void mouseMove(const MouseEvent& e) override {
        hover=lookup(e);
        setMouseCursor(hover<0?MouseCursor::NormalCursor:MouseCursor::PointingHandCursor);
    }
    void mouseExit(const MouseEvent&) override { hover=-1; }
    void change(int id,int step) {
        if (id>=Knob) { p.turns[id-Knob]+=step; rotations[id-Knob]+=step; }
        else if (id>=0 && id<ControlCount) {
            auto range=p.controls[id]->getNormalisableRange();
            p.set(id,jlimit((int)range.start,(int)range.end,p.get(id)+step));
        }
    }
    void mouseWheelMove(const MouseEvent& e,const MouseWheelDetails& d) override {
        change(lookup(e),d.deltaY>0?1:-1);
    }
    void mouseDoubleClick(const MouseEvent& e) override {
        int id=lookup(e);
        if (id>=0 && id<ControlCount && dynamic_cast<AudioParameterInt*>(p.controls[id]))
            p.set(id,roundToInt(p.controls[id]->convertFrom0to1(p.controls[id]->getDefaultValue())));
    }
    void mouseDown(const MouseEvent& e) override {
        int id=pressed=lookup(e);
        lastY=e.y;
        if (id<0 || id>=Knob) return;
        if (id>=ButtonId) {
            unsigned bit=1u<<(id-ButtonId);
            if (e.mods.isPopupMenu() || (pinned&bit)) {
                pinned^=bit; p.buttons=pinned; pressed=-1;
            } else { p.buttons=pinned|bit; p.tapped.fetch_or(bit); }
        } else if (id>=Shape) p.set(Quality,id-Shape);
        else if (id>=Piano) { p.panelKeys=1u<<(id-Piano); p.keyTaps.fetch_or(p.panelKeys); }
        else if (id==Previous || id==Next) p.presets+=id==Next?1:-1;
        else if (id==Panic) { clear(); p.panic=true; }
        else if (id==Mode || id==Mode+1) { clear(); panel=id==Mode+1; }
        else if (id<ControlCount) {
            auto* param=p.controls[id];
            if (param->getNumSteps()==2) p.set(id,1-p.get(id));
            else if (auto* c=dynamic_cast<AudioParameterChoice*>(param)) {
                PopupMenu menu;
                for (int j=0;j<c->choices.size();++j) menu.addItem(j+1,c->choices[j],true,j==p.get(id));
                menu.showMenuAsync(PopupMenu::Options().withTargetScreenArea({e.getScreenX(),e.getScreenY(),1,1})
                    .withMinimumWidth(155).withStandardItemHeight(26).withParentComponent(this),
                    [safe=SafePointer<Editor>(this),id](int item) {
                        if (safe && item) safe->p.set(id,item-1);
                    });
            }
        }
        repaint();
    }
    void mouseDrag(const MouseEvent& e) override {
        if (pressed>=Piano && pressed<Shape) {
            int id=lookup(e);
            p.panelKeys=(id>=Piano && id<Shape) ? 1u<<(id-Piano) : 0;
        } else if (pressed>=Knob || (pressed>=0 && pressed<ControlCount &&
                     dynamic_cast<AudioParameterInt*>(p.controls[pressed]))) {
            int d=(lastY-e.y)/(e.mods.isShiftDown()?10:4);
            if (d) { change(pressed,d*(pressed==StrumTime && !e.mods.isShiftDown()?5:1)); lastY=e.y; }
        }
    }
    void mouseUp(const MouseEvent&) override {
        p.panelKeys=0; p.buttons=pinned; pressed=-1;
    }
    void clear() { pinned=0; p.buttons=0; p.panelKeys=0; p.tapped=0; p.keyTaps=0; }
public:
    explicit Editor(ChoralRoot& proc) : AudioProcessorEditor(proc),p(proc) {
        setOpaque(true);
        setResizable(true,true);
        setResizeLimits(720,465,1440,930);
        getConstrainer()->setFixedAspectRatio(W/(double)H);
        setSize(W,H);
        p.watch=true;
        startTimerHz(30);
    }
    ~Editor() override { stopTimer(); clear(); p.watch=false; }
};
}
AudioProcessorEditor* ChoralRoot::createEditor() { return new Editor(*this); }
