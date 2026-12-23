#pragma once
#include "Stage.h"
#include <juce_audio_processors_headless/format_types/VST3_SDK/pluginterfaces/base/funknown.h>

namespace stage {
// ABI defined by Cockos in reaper-sdk/sdk/reaper_vst3_interfaces.h
struct ReaperHost : Steinberg::FUnknown {
    virtual void* PLUGIN_API getReaperApi(const char*)=0;
    virtual void* PLUGIN_API getReaperParent(uint32_t)=0;
    virtual void* PLUGIN_API reaperExtended(uint32_t,void*,void*,void*)=0;
};

struct Reaper : VST3ClientExtensions, private Timer {
    Tap tap;
    using Address=std::pair<void*,void*>;
    inline static std::mutex guard;
    inline static std::map<Reaper*,Address> sources;
    void timerCallback() override {
        Address key{};
        if(host) key={host->getReaperParent(3),host->getReaperParent(1)};
        std::lock_guard<std::mutex> lock(guard);
        sources[this]=key;
    }
    ReaperHost* host=nullptr;
    ~Reaper() override {
        stopTimer();
        { std::lock_guard<std::mutex> lock(guard); sources.erase(this); }
        if(host) host->release();
    }
    void setIHostApplication(Steinberg::FUnknown* app) override {
        DECLARE_UID(iid,0x79655E36,0x77EE4267,0xA573FEF7,0x4912C27C)
        void* ptr=nullptr;
        if(app) app->queryInterface(iid,&ptr);
        if(host) host->release();
        host=static_cast<ReaperHost*>(ptr);
        startTimer(400);
    }
    String destination;
    String read(std::vector<Track>& frame,double time) {
        destination.clear();
        if(!host) return "Open YodoStage as a native VST3 in REAPER";
        auto* project=host->getReaperParent(3);
        if(!project) return "Waiting for a REAPER project";
        using P=void*;
        using Key=const char*;
#define API(name, signature) auto name=reinterpret_cast<signature>(host->getReaperApi(#name)); if(!name) return "Unavailable REAPER API: " #name
        API(CountTracks,int(*)(P));
        API(GetTrack,P(*)(P,int));
        API(GetMasterTrack,P(*)(P));
        API(GetTrackName,bool(*)(P,char*,int));
        API(GetTrackGUID,P(*)(P));
        API(GetTrackColor,int(*)(P));
        API(ColorFromNative,void(*)(int,int*,int*,int*));
        API(GetTrackUIPan,bool(*)(P,double*,double*,int*));
        API(GetParentTrack,P(*)(P));
        API(GetMediaTrackInfo_Value,double(*)(P,Key));
        API(GetTrackNumSends,int(*)(P,int));
        API(GetTrackSendInfo_Value,double(*)(P,int,int,Key));
        API(GetSetTrackSendInfo,P(*)(P,int,int,Key,P));
        API(Track_GetPeakInfo,double(*)(P,int));
#undef API
        auto master=GetMasterTrack(project);
        auto target=host->getReaperParent(1);
        if(!target) return "Insert YodoStage on a track or master";
        if(target==master) destination="Master";
        auto id=[&](P tr){ return String::toHexString(GetTrackGUID(tr),16,0); };
        const int count=CountTracks(project);
        for(int i=0;i<count;++i) {
            auto tr=GetTrack(project,i);
            if(!tr) continue;
            Track t;
            t.id=id(tr);
            t.source=tr;
            char name[1024]={};
            GetTrackName(tr,name,sizeof(name));
            t.name=String::fromUTF8(name);
            if(t.name.isEmpty()) t.name="Track "+String(i+1);
            // Stop the graph at the monitored track, including in feedback routes.
            if(tr==target) {
                destination=t.name;
                continue;
            }
            auto route=[&](P dst) {
                if(dst==target) t.direct=true;
                else if(dst && dst!=master) t.outputs.push_back(id(dst));
            };
            // Uncoloured tracks need distinct, stable colours even after reordering.
            t.colour=Colour::fromHSV(float(unsigned(t.id.hashCode())%360)/360.f,.58f,.96f,1.f);
            if(auto colour=GetTrackColor(tr)) {
                int r=0,g=0,b=0;
                ColorFromNative(colour,&r,&g,&b);
                t.colour=Colour::fromRGB((uint8)r,(uint8)g,(uint8)b);
            }
            if(GetMediaTrackInfo_Value(tr,"B_MAINSEND")>0) {
                auto parent=GetParentTrack(tr);
                route(parent?parent:master);
            }
            for(int j=0,n=GetTrackNumSends(tr,0);j<n;++j) {
                if(GetTrackSendInfo_Value(tr,0,j,"B_MUTE") || GetTrackSendInfo_Value(tr,0,j,"I_SRCCHAN")<0) continue;
                route(GetSetTrackSendInfo(tr,0,j,"P_DESTTRACK",nullptr));
            }
            double a=0,b=0;
            int mode=0;
            GetTrackUIPan(tr,&a,&b,&mode);
            auto peak=std::max(Track_GetPeakInfo(tr,0),Track_GetPeakInfo(tr,1));
            t.current={time,mode==6?(a+b)*.5:a, std::isfinite(peak)?std::max(0.,peak):0.,
                       mode==6?std::abs(a-b)*.5:mode==5?std::abs(b):0.};
            t.span=mode==6?(b-a)*.5:(1.-std::abs(a))*(mode==5?b:1.);
            frame.push_back(std::move(t));
        }
        return {};
    }
};

// Editor-owned REAPER accessors are created, validated and released on the UI thread.
struct Spectra {
    using P=void*;
    using Release=void(*)(P);
    using Handle=std::unique_ptr<void,Release>;
    std::map<String,Handle> media;
    Analyser analyser;
    Stereo audio{};
    P previous=nullptr;
    void capture(ReaperHost* host,std::vector<Track>& frame,bool expanded,bool withSpectrum=true) {
        auto project=host?host->getReaperParent(3):nullptr;
        if(project!=previous) media.clear();
        previous=project;
        if(!project) return;
        auto create=reinterpret_cast<P(*)(P)>(host->getReaperApi("CreateTrackAudioAccessor"));
        auto release=reinterpret_cast<Release>(host->getReaperApi("DestroyAudioAccessor"));
        auto validate=reinterpret_cast<bool(*)(P)>(host->getReaperApi("AudioAccessorValidateState"));
        auto read=reinterpret_cast<int(*)(P,int,int,double,int,double*)>(host->getReaperApi("GetAudioAccessorSamples"));
        auto position=reinterpret_cast<double(*)(P)>(host->getReaperApi("GetPlayPositionEx"));
        auto state=reinterpret_cast<int(*)(P)>(host->getReaperApi("GetPlayStateEx"));
        auto items=reinterpret_cast<int(*)(P)>(host->getReaperApi("CountTrackMediaItems"));
        bool playing=state && (state(project)&1);
        double cursor=position?position(project):0;
        auto routes=connected(frame);
        std::set<String> used;
        for(auto& t:frame) {
            if(!routes.count(t.id) || (!expanded && !t.direct)) continue;
            auto& s=t.current;
            auto analyse=[&](double hz) {
                measureImage(s,audio,t.span);
                if(withSpectrum) s.bands=analyser.measure(audio,hz);
            };
            double rate=0;
            {
                std::lock_guard<std::mutex> lock(Reaper::guard);
                for(auto& pair:Reaper::sources) if(pair.second==Reaper::Address{project,t.source}) {
                    s.origin=Origin::insert;
                    rate=pair.first->tap.copy(audio);
                    break;
                }
            }
            if(s.origin==Origin::insert) {
                if(rate && s.amplitude>0) analyse(rate);
                continue;
            }
            if(!create || !release || !read || !validate || !position || !items || !items(t.source)) continue;
            used.insert(t.id);
            s.origin=Origin::media;
            if(!playing || s.amplitude<.00001) continue;
            auto it=media.find(t.id);
            if(it==media.end()) {
                auto ptr=create(t.source);
                if(!ptr) { s.origin=Origin::unavailable; continue; }
                it=media.emplace(t.id,Handle(ptr,release)).first;
            }
            validate(it->second.get());
            audio.fill(0);
            constexpr int hz=48000;
            int ok=read(it->second.get(),hz,2,cursor-double(fftSize)/hz,fftSize,audio.data());
            if(ok>0) analyse(hz);
            if(ok<0) s.origin=Origin::unavailable;
        }
        for(auto it=media.begin();it!=media.end();)
            if(!used.count(it->first)) it=media.erase(it);
            else ++it;
    }
};
}
