#include "../Source/Display.h"
#include "../Source/Reaper.h"
#include <iostream>
using namespace stage;
void check(bool ok,const char* msg) { if(!ok) throw std::runtime_error(msg); }

struct Host final : ReaperHost {
    int refs=1;
    Steinberg::tresult PLUGIN_API queryInterface(const Steinberg::TUID id,void** out) override {
        DECLARE_UID(expected,0x79655E36,0x77EE4267,0xA573FEF7,0x4912C27C)
        if(std::memcmp(expected,id,16)) return -1;
        *out=this; addRef(); return 0;
    }
    Steinberg::uint32 PLUGIN_API addRef() override { return ++refs; }
    Steinberg::uint32 PLUGIN_API release() override { return --refs; }
    void* target=master;
    void* PLUGIN_API getReaperParent(uint32_t w) override { return w==3?static_cast<void*>(this):target; }
    void* PLUGIN_API reaperExtended(uint32_t,void*,void*,void*) override { return nullptr; }
    using P=void*;
    static inline char master[16],bus[16]={1},child[16]={2},send[16]={3};
    void* PLUGIN_API getReaperApi(const char* key) override {
#define FN(name,func) if(!strcmp(key,#name)) return reinterpret_cast<P>(+func)
        FN(CountTracks,[](P){return 3;});
        FN(GetTrack,[](P,int i)->P{return i==0?bus:i==1?child:send;});
        FN(GetMasterTrack,[](P)->P{return master;});
        FN(GetTrackName,[](P,char* out,int){std::strcpy(out,"Test");return true;});
        FN(GetTrackGUID,[](P p){return p;});
        FN(GetTrackColor,[](P){return 0;});
        FN(ColorFromNative,[](int,int*,int*,int*){});
        FN(GetTrackUIPan,[](P,double* a,double* b,int* mode){*a=-1;*b=.5;*mode=6;return true;});
        FN(GetParentTrack,[](P p)->P{return p==child?bus:nullptr;});
        FN(GetMediaTrackInfo_Value,[](P p,const char*){return p==send?0.:1.;});
        FN(GetTrackNumSends,[](P p,int){return p==send?1:0;});
        FN(GetTrackSendInfo_Value,[](P,int,int,const char*){return 0.;});
        FN(GetSetTrackSendInfo,[](P,int,int,const char*,P)->P{return bus;});
        FN(Track_GetPeakInfo,[](P,int ch){return ch?.4:.2;});
#undef FN
        return nullptr;
    }
};

template<class T> void passthrough(AudioProcessor& plugin) {
    plugin.setProcessingPrecision(sizeof(T)==4?AudioProcessor::singlePrecision:AudioProcessor::doublePrecision);
    plugin.setRateAndBufferSizeDetails(48000,513);
    plugin.prepareToPlay(48000,513);
    AudioBuffer<T> audio(2,513);
    for(int c=0;c<2;++c) for(int i=0;i<513;++i) audio.setSample(c,i,T(std::sin(i*.1+c)));
    AudioBuffer<T> copy; copy.makeCopyOf(audio);
    MidiBuffer midi;
    plugin.processBlock(audio,midi);
    for(int c=0;c<2;++c) check(!std::memcmp(audio.getReadPointer(c),copy.getReadPointer(c),513*sizeof(T)),"Audio changed");
    plugin.releaseResources();
}

void preview() {
    Display display;
    display.setSize(1100,700);
    const char* names[]={"Lead vocal","Kick","Bass","Snare","Rhythm guitar","Electric piano","Backing vocals","Room L","Room R","Plate","Overheads","Shaker"};
    double pans[]={0,0,0,-.13,-.68,.56,.27,-.88,.88,-.22,.05,.79};
    int db[]={-7,-3,-14,-19,-16,-20,-28,-37,-37,-41,-33,-25};
    for(int frame=0;frame<100;++frame) {
        std::vector<Track> tracks;
        for(int i=0;i<12;++i) {
            Track t;
            t.name=t.id=names[i]; t.direct=true;
            t.current={frame*.04,pans[i],Decibels::decibelsToGain(double(db[i])),i==10?.92:i==5?.7:i==9?.8:.1};
            t.colour=Colour::fromHSV(std::fmod(.11f+i*.173f,1.f),.52f,.96f,1.f);
            tracks.push_back(t);
        }
        display.scene.update(tracks);
    }
    auto image=display.createComponentSnapshot(display.getLocalBounds());
    auto output=File::getCurrentWorkingDirectory().getChildFile("stage.png").createOutputStream();
    check(output!=nullptr,"Preview file");
    output->setPosition(0); output->truncate();
    check(PNGImageFormat().writeImageToStream(image,*output),"Preview render");
}

int main() try {
    ScopedJuceInitialiser_GUI gui;
    Host host;
    {
        std::unique_ptr<AudioProcessor> p(createPluginFilter());
        auto* api=dynamic_cast<Reaper*>(p->getVST3ClientExtensions());
        check(api!=nullptr,"No VST3 bridge");
        std::vector<Track> frame;
        check(api->read(frame,0).isNotEmpty(),"Unsupported host");
        api->setIHostApplication(&host);
        check(api->read(frame,0).isEmpty() && frame.size()==3,"REAPER discovery");
        check(frame[0].direct && !frame[1].direct && !frame[2].direct && connected(frame).size()==3,"Routing");
        check(frame[0].current.pan==-.25 && frame[0].current.width==.75 && frame[0].current.amplitude==.4,"Dual pan");
        host.target=Host::bus;
        std::vector<Track> feeds;
        check(api->read(feeds,0).isEmpty() && api->destination=="Test","Bus discovery");
        check(feeds.size()==2 && feeds[0].direct && feeds[1].direct,"Folder child and send");
        check(connected(feeds).count(frame[0].id)==0,"Bus included itself");
        host.target=Host::child;
        feeds.clear();
        check(api->read(feeds,0).isEmpty() && connected(feeds).empty(),"Unrelated feeds leaked into leaf");
        host.target=Host::master;
        frame[0].outputs={frame[1].id};
        frame[0].direct=false;
        check(connected(frame).empty(),"Disconnected cycle");
        frame[0].direct=true;
        check(connected(frame).size()==3,"Connected cycle");
        std::unique_ptr<AudioProcessorEditor> editor(p->createEditor());
        auto* d=dynamic_cast<Display*>(editor->getChildComponent(0));
        check(d && d->scene.tracks.size()==3,"Initial editor");
        d->freeze.setToggleState(true,dontSendNotification);
        api->setIHostApplication(nullptr);
        Thread::sleep(70); Timer::callPendingTimersSynchronously();
        check(d->scene.tracks.size()==3,"Freeze");
        d->freeze.setToggleState(false,dontSendNotification);
        Thread::sleep(70); Timer::callPendingTimersSynchronously();
        check(d->scene.tracks.empty(),"Resume");
        passthrough<float>(*p); passthrough<double>(*p);
    }
    check(host.refs==1,"Host ownership");
    History h;
    for(int i=0;i<40;++i) {
        Track t; t.current={double(i),double(i)/40,1,0}; h.append(t);
    }
    for(int n:{3,10,30}) check(std::abs(h.average(n).pan-(39-n*.5)/40)<.00001,"Rolling window");
    preview();
    return 0;
} catch(const std::exception& e) {std::cerr<<e.what()<<std::endl;return 1;}
