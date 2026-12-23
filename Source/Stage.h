#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Spectrum.h"
#include <deque>
#include <map>
#include <set>

namespace stage {
using namespace juce;
struct Sample {
    double time=0, pan=0, amplitude=0, width=0;
    Bands bands{};
    Origin origin=Origin::unavailable;
    double spread=0;
    float halfWidth() const {
        float base=spectrumHalfWidth(amplitude,pan);
        // Keep the existing level cue while letting stereo fill the remaining space.
        return base+float(spread)*(1-base)*.92f;
    }
};

// The source tap precedes the track panner. Map the measured balance into
// its left/right limits. Proportional signals are mono even at different gains.
inline void measureImage(Sample& s,const Stereo& audio,double span) {
    double l=0,r=0,cross=0;
    for(int i=0;i<fftSize;++i) {
        double a=audio[2*i],b=audio[2*i+1];
        l+=a*a; r+=b*b; cross+=a*b;
    }
    double energy=l+r;
    if(!(energy>1.e-12) || !std::isfinite(energy)) return;
    double balance=(std::sqrt(r)-std::sqrt(l))/(std::sqrt(r)+std::sqrt(l));
    double difference=2*std::max(0.,std::sqrt(l*r)-cross)/energy;
    s.pan=jlimit(-1.,1.,s.pan+span*balance);
    s.spread=std::abs(span)*jlimit(0.,1.,difference);
    s.width=s.spread;
}
struct Track {
    String id, name;
    void* source=nullptr;
    double span=1;
    Colour colour{0xffd7ac61};
    bool direct=false;
    Sample current;
    std::vector<String> outputs;
};

// Walk backwards from the monitored track. A track can feed several buses or a cycle.
inline std::set<String> connected(const std::vector<Track>& tracks) {
    std::map<String,std::vector<String>> inputs;
    std::vector<String> pending;
    for(auto& t:tracks) {
        if(t.direct) pending.push_back(t.id);
        for(auto& out:t.outputs) inputs[out].push_back(t.id);
    }
    std::set<String> found;
    while(!pending.empty()) {
        auto id=pending.back();
        pending.pop_back();
        if(found.insert(id).second)
            for(auto& source:inputs[id]) pending.push_back(source);
    }
    return found;
}

constexpr double haloSeconds=10;
struct Halo {
    Bands widths{};
    float opacity=0;
    double pan=0, amplitude=0;
};
struct History {
    Track track;
    std::deque<Sample> samples;
    double lastActive=-100;
    void append(Track t) {
        track=std::move(t);
        auto s=track.current;
        if(s.amplitude>0.001) lastActive=s.time;
        samples.push_back(s);
        while(samples.front().time<s.time-30) samples.pop_front();
    }
    // Keep the strongest fading footprint in each band, independent of averaging.
    Halo halo() const {
        Halo result;
        for(auto it=samples.rbegin();it!=samples.rend();++it) {
            double age=samples.back().time-it->time;
            if(age>=haloSeconds || it->origin!=samples.back().origin) break;
            if(it->amplitude<=.001) continue;
            float fade=float(1-age/haloSeconds);
            float scale=it->halfWidth()*fade;
            for(int b=0;b<bandCount;++b) {
                if(it->bands[b]<.004f) continue;
                if(result.opacity==0) {
                    result.opacity=fade;
                    result.pan=it->pan;
                    result.amplitude=it->amplitude;
                }
                result.widths[b]=std::max(result.widths[b],scale*std::sqrt(it->bands[b]));
            }
        }
        return result;
    }
    Sample average(double seconds) const {
        auto result=samples.back();
        if(seconds<=0) return result;
        double power=0,pan=0,width=0,spread=0;
        int n=0;
        Bands energy{};
        for(auto i=samples.rbegin();i!=samples.rend() && i->time>=result.time-seconds;++i) {
            power+=i->amplitude*i->amplitude;
            pan+=i->pan;
            width+=i->width;
            spread+=i->spread*i->amplitude*i->amplitude;
            if(result.origin!=Origin::unavailable && i->origin==result.origin)
                for(int b=0;b<bandCount;++b) {
                    auto value=i->bands[b]*i->amplitude;
                    energy[b]+=float(value*value);
                }
            ++n;
        }
        result.pan=pan/n;
        result.amplitude=std::sqrt(power/n);
        result.width=width/n;
        result.spread=power>0?spread/power:0;
        for(int b=0;b<bandCount;++b) result.bands[b]=power>0?float(std::sqrt(energy[b]/power)):0;
        return result;
    }
};
struct Scene {
    std::map<String,History> tracks;
    void update(std::vector<Track> frame) {
        auto live=connected(frame);
        for(auto it=tracks.begin();it!=tracks.end();)
            if(!live.count(it->first)) it=tracks.erase(it);
            else ++it;
        for(auto& t:frame) if(live.count(t.id)) tracks[t.id].append(std::move(t));
    }
};
}
