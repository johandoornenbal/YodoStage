#include "../Source/Display.h"
#include "../Source/Reaper.h"
#include <iostream>
using namespace stage;
void check(bool ok,const char* msg) { if(!ok) throw std::runtime_error(msg); }

struct Host final : ReaperHost {
    int refs=1,transport=1,pauses=0,plays=0;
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
        FN(GetPlayPositionEx,[](P){return 1.;});
        FN(GetPlayStateEx,[](P p){return static_cast<Host*>(p)->transport;});
        FN(OnPauseButtonEx,[](P p){auto* h=static_cast<Host*>(p); ++h->pauses; h->transport=2;});
        FN(OnPlayButtonEx,[](P p){auto* h=static_cast<Host*>(p); ++h->plays; h->transport=1;});
        FN(CountTrackMediaItems,[](P p){return p==child?1:0;});
        FN(CreateTrackAudioAccessor,[](P p){return p;});
        FN(DestroyAudioAccessor,[](P){});
        FN(AudioAccessorValidateState,[](P){return false;});
        FN(GetAudioAccessorSamples,[](P,int rate,int,double,int n,double* out){
            for(int i=0;i<n;++i) out[i*2]=std::sin(2*MathConstants<double>::pi*1000*i/rate);
            return 1;
        });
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

void haloChecks() {
    History h;
    Track t;
    t.current.origin=Origin::insert;
    t.current.amplitude=.5;
    t.current.bands[10]=1;
    h.append(t);
    auto initial=h.halo();
    check(initial.opacity==1 && initial.widths[10]>0,"Halo missing");
    t.current.time=2;
    t.current.bands[10]=0;
    t.current.bands[20]=1;
    h.append(t);
    t.current.time=5;
    t.current.amplitude=0;
    h.append(t);
    auto fading=h.halo();
    check(std::abs(fading.widths[10]-.5f*initial.widths[10])<1.e-5f && fading.widths[20]>fading.widths[10],"Independent band decay");
    t.current.time=10;
    h.append(t);
    check(h.halo().widths[10]==0 && h.halo().widths[20]>0,"Ten second band expiry");
    t.current.time=12;
    h.append(t);
    check(h.halo().opacity==0,"Halo remaining after silence");
}
void imageChecks() {
    auto measure=[](double left,double right,double independent,double span=1.) {
        Stereo audio{};
        for(int i=0;i<fftSize;++i) {
            double a=i%2?1.:-1., b=i%4<2?1.:-1.;
            audio[i*2]=left*a;
            audio[i*2+1]=right*a+independent*b;
        }
        Sample s;
        s.amplitude=.25;
        measureImage(s,audio,span);
        return s;
    };
    auto mono=measure(1,1,0),wide=measure(1,0,1),biased=measure(1,.5,0);
    check(mono.spread==0 && mono.pan==0,"Dual mono");
    check(wide.spread>.99 && wide.pan==0 && wide.halfWidth()>mono.halfWidth(),"Stereo width");
    check(biased.pan<0 && biased.spread==0,"Correlated balance");
    check(measure(1,0,0).pan==-1 && measure(0,1,0).pan==1,"Single channels");
    check(measure(1,0,1,0).spread==0 && measure(1,0,1,.5).spread==.5,"Pan width controls");
    check(measure(0,0,0).spread==0 && measure(1,-1,0).spread==1,"Silence and polarity");
    History h;
    Track t;
    t.current=wide; t.current.bands[30]=1;
    h.append(t);
    check(h.average(3).spread==1 && h.halo().widths[30]==wide.halfWidth(),"Stereo history");
}
void spectraChecks() {
    Tap tap;
    tap.prepare(48000);
    AudioBuffer<float> buffer(2,fftSize);
    for(int i=0;i<fftSize;++i) {
        float a=float(std::sin(i*2*MathConstants<double>::pi*1000/48000));
        buffer.setSample(0,i,a);
        buffer.setSample(1,i,-a);
    }
    tap.push(buffer);
    Stereo stereo;
    auto rate=tap.copy(stereo);
    check(rate==48000 && stereo[2]==-stereo[3],"Stereo tap");
    Analyser analyser;
    auto bands=analyser.measure(stereo,rate);
    auto peak=std::max_element(bands.begin(),bands.end());
    check(*peak>.6f && std::abs(int(peak-bands.begin())-45)<=1,"1 kHz opposite-phase peak");
    auto width=[](double db,double pan){return spectrumHalfWidth(Decibels::decibelsToGain(db),pan);};
    check(spectrumHalfWidth(0,0)==0 && width(0,0)<1,"Width bounds");
    check(width(-18,0)>1.5*width(-18,1) && width(-18,0)>width(-18,.5),"Centre emphasis");
    check(width(-18,.4)==width(-18,-.4),"Symmetric width");
    for(double pan:{0.,.5,1.}) {
        // The previous squared dB mapping had a 3.24 ratio at -6 vs -30.
        check(width(-6,pan)>3.24*width(-30,pan),"Loudness contrast");
        for(int db=-59;db<=0;++db) check(width(db,pan)>width(db-1,pan),"Increasing width");
    }
    stereo.fill(0);
    check(analyser.measure(stereo,rate)==Bands{},"Silence");
}
void preview() {
    Display display;
    display.setSize(1100,700);
    const char* names[]={"Lead vocal","Kick","Bass","Snare","Rhythm guitar","Electric piano","Backing vocals","Room L","Room R","Plate","Overheads","Shaker"};
    double pans[]={0,0,0,-.13,-.68,.56,.27,-.88,.88,-.22,.05,.79};
    int db[]={-7,-3,-14,-19,-16,-20,-28,-37,-37,-41,-33,-25};
    Analyser analyser;
    const double notes[]={235,60,107,196,330,440,350,770,970,520,2600,6300};
    std::array<Bands,12> shapes;
    std::array<Sample,12> images;
    for(int i=0;i<12;++i) {
        Stereo audio{};
        for(int k=1;k<=32 && k*notes[i]<20000;++k)
            for(int j=0;j<fftSize;++j)
                audio[j*2]+=std::sin(j*2*MathConstants<double>::pi*notes[i]*k/48000)/std::pow(k,i==1?2.:.82);
        for(int j=0;j<fftSize;++j)
            audio[j*2+1]=(i==10 || i==5 || i==9)?audio[((j+713)%fftSize)*2]:audio[j*2];
        measureImage(images[i],audio,1-std::abs(pans[i]));
        shapes[i]=analyser.measure(audio,48000);
    }
    for(int frame=0;frame<100;++frame) {
        std::vector<Track> tracks;
        for(int i=0;i<12;++i) {
            Track t;
            t.name=t.id=names[i]; t.direct=true;
            t.current={frame*.04,pans[i],Decibels::decibelsToGain(double(db[i])),i==10?.92:i==5?.7:i==9?.8:.1};
            t.current.origin=i%3?Origin::media:Origin::insert;
            t.current.bands=shapes[i];
            t.current.spread=images[i].spread;
            t.colour=Colour::fromHSV(std::fmod(.11f+i*.173f,1.f),.52f,.96f,1.f);
            tracks.push_back(t);
        }
        display.scene.update(tracks);
    }
    for(bool spectrum:{false,true}) {
    display.spectrum.setToggleState(spectrum,dontSendNotification);
    display.spectrum.onClick();
    auto image=display.createComponentSnapshot(display.getLocalBounds());
    if(spectrum) {
        auto& shapes=display.frequency.shapes;
        check(shapes.size()==12,"Missing projected spectra");
        for(size_t i=0;i<shapes.size();++i) {
            check(!shapes[i].box.isEmpty(),"Missing track name");
            for(size_t j=0;j<i;++j)
                check(!shapes[i].box.intersects(shapes[j].box),"Overlapping labels");
        }
        display.frontButton.onClick();
        Camera::Projection front(display.frequency.camera,{0,0,800,400});
        check(front(.6f,.2f,0)==front(.6f,.2f,1),"Flat view depends on level");
        display.frontButton.onClick();
        auto view=display.frequency.camera;
        view.rotate(view,-180,36);
        Camera::Projection angled(view,{0,0,800,400});
        check(angled(0,.5f,0).getDistanceFrom(angled(0,.5f,1))>50,"Missing depth");
        display.frequency.camera=view;
        display.setSize(1020,540);
        display.createComponentSnapshot(display.getLocalBounds());
        for(auto& shape:shapes) check(display.getLocalBounds().toFloat().contains(shape.peak),"Peak off screen");
    }
    auto output=File::getCurrentWorkingDirectory().getChildFile(spectrum?"spectrum.png":"stage.png").createOutputStream();
    check(output!=nullptr,"Preview file");
    output->setPosition(0); output->truncate();
    check(PNGImageFormat().writeImageToStream(image,*output),"Preview render");
    }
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
        {
            Spectra spectra;
            spectra.capture(&host,feeds,false);
            check(feeds[0].current.origin==Origin::media && feeds[0].current.bands[45]>.5f,"Pre-FX media");
            check(feeds[1].current.origin==Origin::unavailable,"Unavailable feed");
            Reaper source;
            host.target=Host::send;
            source.setIHostApplication(&host);
            source.timerCallback();
            host.target=Host::bus;
            source.tap.prepare(48000);
            AudioBuffer<double> samples(2,fftSize);
            samples.clear();
            for(int i=0;i<fftSize;++i) samples.setSample(1,i,std::sin(2*MathConstants<double>::pi*1000*i/48000));
            source.tap.push(samples);
            spectra.capture(&host,feeds,false);
            check(feeds[1].current.pan==.5 && feeds[1].current.spread==0,"Right only dual pan");
            check(feeds[1].current.origin==Origin::insert && feeds[1].current.bands[45]>.5f,"Insert spectrum");
        }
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
        auto clickFreeze=[&] {
            d->freeze.setToggleState(!d->freeze.getToggleState(),dontSendNotification);
            d->freeze.onClick();
        };
        clickFreeze();
        check(host.transport==2 && host.pauses==1,"Freeze should pause playback");
        clickFreeze();
        check(host.transport==1 && host.plays==1,"Unfreeze should resume playback");
        for(int state:{0,2,5,6}) {
            host.transport=state;
            clickFreeze(); clickFreeze();
            check(host.transport==state && host.plays==1 && host.pauses==1,"Unexpected transport change");
        }
        host.transport=1;
        clickFreeze();
        host.transport=0;
        clickFreeze();
        check(host.plays==1 && host.transport==0,"Manual stop must win");
        clickFreeze();
        api->setIHostApplication(nullptr);
        Thread::sleep(70); Timer::callPendingTimersSynchronously();
        check(d->scene.tracks.size()==3,"Freeze");
        clickFreeze();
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
    haloChecks();
    imageChecks();
    spectraChecks();
    preview();
    return 0;
} catch(const std::exception& e) {std::cerr<<e.what()<<std::endl;return 1;}
