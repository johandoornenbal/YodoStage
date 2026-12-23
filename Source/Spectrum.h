#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>

namespace stage {
constexpr int fftSize=4096, bandCount=80;
using Bands=std::array<float,bandCount>;
using Stereo=std::array<double,fftSize*2>;
enum class Origin { unavailable, media, insert };

inline float spectrumHalfWidth(double level,double pan) {
    auto strength=juce::jlimit(0.,1.,(juce::Decibels::gainToDecibels(level)+60)/60);
    // Keep the original quiet-level response at the sides. Taper the extra
    // centre width smoothly so automated pans don't jump at centre.
    const double centre=1.-juce::jlimit(0.,1.,pan*pan);
    const double centreCubed=centre*centre*centre;
    const double panFactor=1.+.55*centreCubed*centreCubed;
    const double levelFactor=1.+.35*strength*strength*strength;
    return float(.38*strength*strength*panFactor*levelFactor);
}

class Analyser {
    juce::dsp::FFT fft{12};
    juce::dsp::WindowingFunction<float> window{fftSize,juce::dsp::WindowingFunction<float>::hann};
    std::array<float,fftSize*2> data{};
public:
    // Preserve stereo power, including opposite-polarity channels. Spread each
    // bin over its frequency interval to avoid empty low-frequency bands.
    Bands measure(const Stereo& audio,double rate) {
        Bands power{};
        double total=0;
        if(rate<=0) return {};
        auto index=[](double hz){return int(std::floor(bandCount*std::log(hz/20)/std::log(1000.)));};
        for(int ch=0;ch<2;++ch) {
            for(int i=0;i<fftSize;++i) data[i]=float(audio[i*2+ch]);
            window.multiplyWithWindowingTable(data.data(),fftSize);
            fft.performFrequencyOnlyForwardTransform(data.data(),true);
            for(int k=1;k<fftSize/2;++k) {
                int lo=std::max(0,index((k-.5)*rate/fftSize));
                int hi=std::min(bandCount-1,index((k+.5)*rate/fftSize));
                if(hi<lo) continue;
                float energy=data[k]*data[k];
                total+=energy;
                for(int b=lo;b<=hi;++b) power[b]+=energy/(hi-lo+1);
            }
        }
        if(!(total>1.e-10) || !std::isfinite(total)) return {};
        for(auto& p:power) p=float(std::sqrt(p/total));
        return power;
    }
};

// A source instance publishes the most recent stereo window. No locks,
// heap allocations, FFT or host API calls on the audio thread.
class Tap {
    static constexpr unsigned size=fftSize*4;
    std::array<std::atomic<float>,size*2> ring;
    std::atomic<uint64_t> written{0};
    std::atomic<double> rate{0};
public:
    void prepare(double hz) { written=0; rate=hz; }
    template<class T> void push(const juce::AudioBuffer<T>& buffer) {
        if(!buffer.getNumChannels()) return;
        auto count=written.load(std::memory_order_relaxed);
        auto l=buffer.getReadPointer(0);
        auto r=buffer.getReadPointer(buffer.getNumChannels()>1?1:0);
        for(int i=0;i<buffer.getNumSamples();++i) {
            auto pos=(count++%size)*2;
            ring[pos].store(float(l[i]),std::memory_order_relaxed);
            ring[pos+1].store(float(r[i]),std::memory_order_relaxed);
        }
        written.store(count,std::memory_order_release);
    }
    double copy(Stereo& out) const {
        auto end=written.load(std::memory_order_acquire);
        if(end<fftSize) return 0;
        for(unsigned i=0;i<out.size();++i)
            out[i]=ring[((end-fftSize)*2+i)%(size*2)].load(std::memory_order_relaxed);
        return written.load()-end>size-fftSize?0:rate.load();
    }
};
}
