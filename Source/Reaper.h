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

struct Reaper : VST3ClientExtensions {
    ReaperHost* host=nullptr;
    ~Reaper() override { if(host) host->release(); }
    void setIHostApplication(Steinberg::FUnknown* app) override {
        DECLARE_UID(iid,0x79655E36,0x77EE4267,0xA573FEF7,0x4912C27C)
        void* ptr=nullptr;
        if(app) app->queryInterface(iid,&ptr);
        if(host) host->release();
        host=static_cast<ReaperHost*>(ptr);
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
            frame.push_back(std::move(t));
        }
        return {};
    }
};
}
