#pragma once
#include "FrequencyView.h"
namespace stage {
inline const Colour cream{0xfff4eddb}, ink{0xff17211f}, gold{0xffdbb26c}, mint{0xff79d4bb};

class Display : public Component {
public:
    Scene scene;
    String status, destination="Master";
    FrequencyView frequency;
    Camera stageCamera{0,.92f},start;
    bool dragging=false;
    void updateCameraButton() {
        auto& c=frequency.camera;
        frontButton.setButtonText(c.yaw==0 && c.pitch==0?"3D":"Front");
    }
    void mouseDown(const MouseEvent& e) override {
        dragging=e.y>=76 && e.y<getHeight()-38 && (spectrum.getToggleState()?e.x<getWidth()-230:!top.getToggleState());
        start=spectrum.getToggleState()?frequency.camera:stageCamera;
    }
    void mouseDrag(const MouseEvent& e) override {
        if(!dragging) return;
        auto& camera=spectrum.getToggleState()?frequency.camera:stageCamera;
        camera.rotate(start,float(e.getDistanceFromDragStartX()),float(e.getDistanceFromDragStartY()));
        if(!spectrum.getToggleState()) camera.pitch=jmax(.22f,camera.pitch);
        updateCameraButton();
        frequency.mouse={-1,-1};
        repaint();
    }
    void mouseDoubleClick(const MouseEvent&) override {
        if(!dragging) return;
        if(spectrum.getToggleState()) frequency.camera={};
        else stageCamera={0,.92f};
        updateCameraButton();
        repaint();
    }
    void mouseUp(const MouseEvent&) override { dragging=false; }
    void mouseMove(const MouseEvent& e) override { frequency.mouse=e.getPosition(); if(spectrum.getToggleState()) repaint(); }
    void mouseExit(const MouseEvent&) override { frequency.mouse={-1,-1}; repaint(); }
    void mouseWheelMove(const MouseEvent&,const MouseWheelDetails& wheel) override {
        frequency.scroll+=wheel.deltaY>0?-1:1;
        repaint();
    }
    TextButton spectrum{"Spectrum"},top{"Top view"},expand{"Expand folders"},freeze{"Freeze"},trails{"Trails"},
               hide{"Hide inactive"},screen{"Full screen"};
    TextButton halo{"Halo 10s"};
    TextButton frontButton{"Front"};
    ComboBox average;
    Display() {
        for(auto* b:{&spectrum,&top,&expand,&freeze,&trails,&halo,&hide,&screen}) {
            addAndMakeVisible(b);
            b->setClickingTogglesState(b!=&screen);
            b->setColour(TextButton::buttonColourId,ink);
            b->setColour(TextButton::buttonOnColourId,gold);
            b->setColour(TextButton::textColourOffId,cream);
            b->setColour(TextButton::textColourOnId,ink);
            b->onClick=[this]{ repaint(); };
        }
        halo.setToggleState(true,dontSendNotification);
        halo.setVisible(false);
        addChildComponent(frontButton);
        frontButton.setColour(TextButton::buttonColourId,ink);
        frontButton.setColour(TextButton::textColourOffId,cream);
        frontButton.onClick=[this] {
            auto& c=frequency.camera;
            c=c.yaw==0 && c.pitch==0?Camera{}:Camera{0,0};
            updateCameraButton();
            repaint();
        };
        spectrum.onClick=[this] {
            top.setVisible(!spectrum.getToggleState());
            frontButton.setVisible(spectrum.getToggleState());
            trails.setVisible(!spectrum.getToggleState());
            halo.setVisible(spectrum.getToggleState());
            repaint();
        };
        average.addItemList({"Live","Avg 3 s","Avg 10 s","Avg 30 s"},1);
        average.setSelectedId(1,dontSendNotification);
        average.onChange=[this]{ repaint(); };
        average.setColour(ComboBox::backgroundColourId,ink);
        average.setColour(ComboBox::textColourId,cream);
        addAndMakeVisible(average);
    }
    void resized() override {
        auto x=getWidth()-843;
        for(auto* b:{&spectrum,&top,&expand,&freeze,&trails,&hide}) {
            int w=b==&expand?132:b==&hide?116:(b==&top || b==&spectrum)?88:74;
            b->setBounds(x,24,w,30);
            x+=w+6;
        }
        halo.setBounds(trails.getBounds());
        frontButton.setBounds(top.getBounds());
        average.setBounds(x,24,106,30);
        screen.setBounds(x+112,24,112,30);
    }
    void paint(Graphics& g) override {
        float w=(float)getWidth(),h=(float)getHeight();
        g.fillAll(cream);
        auto text=[&](String s,float x,float y,float width,float size,Colour c,int align=Justification::centred){
            g.setColour(c);
            g.setFont(FontOptions(size));
            g.drawText(s,Rectangle<float>(x,y,width,size+5),align);
        };
        text("YODO AUDIO     /     REAPER",24,10,180,11,ink,Justification::left);
        text("YodoStage",22,25,180,32,ink,Justification::left);
        g.setColour(ink);
        g.fillRoundedRectangle(16,76,w-32,h-114,12);
        const float centre=w*.5f,back=160,front=h-122;
        Camera::Projection stageProjection(stageCamera,{96,back,w-192,front-back},true);
        auto point=[&](double pan,double depth) {
            if(!top.getToggleState()) return stageProjection(float(pan),.5f,float(depth));

            return Point<float>(centre+float(pan)*(centre-96),back+float(depth)*(front-back));
        };
        auto position=[&](Sample s) {
            auto db=Decibels::gainToDecibels(s.amplitude);
            return point(jlimit(-1.,1.,s.pan),jlimit(0.,1.,(db+48)/48));
        };
        if(!spectrum.getToggleState()) {
        text(top.getToggleState()?"TOP VIEW":"STAGE VIEW",40,94,140,13,gold,Justification::left);
        text("BACK    /    -48 dB",centre-100,105,200,12,cream.withAlpha(.65f));
        text("FRONT    /    0 dB",centre-100,front+48,200,12,cream.withAlpha(.65f));
        for(int i=-4;i<=4;++i) {
            auto a=point(i*.25,0),b=point(i*.25,1);
            g.setColour(i==0?gold.withAlpha(.42f):cream.withAlpha(.11f));
            g.drawLine({a,b});
            if(i%2==0) text(i==0?"C":String(std::abs(i)*25)+(i<0?" L":" R"),b.x-40,b.y+21,80,12,gold);
        }
        for(int i=0;i<=8;++i) {
            auto a=point(-1,i*.125),b=point(1,i*.125);
            g.setColour(cream.withAlpha(i%2?.07f:.16f));
            g.drawLine({a,b});
            if(i%2==0) text(String(i*6-48),a.x-50,a.y-8,36,11,cream.withAlpha(.6f));
        }
        }
        int shown=0;
        std::vector<Rectangle<float>> labels;
        const double windows[]={.16,3,10,30};
        auto seconds=windows[jlimit(0,3,average.getSelectedItemIndex())];
        std::vector<std::pair<const History*,Sample>> visible;
        for(auto& entry:scene.tracks) {
            auto& history=entry.second;
            if(!expand.getToggleState() && !history.track.direct) continue;
            auto sample=history.average(seconds);
            double age=sample.time-history.lastActive;
            if(hide.getToggleState() && age>(spectrum.getToggleState() && halo.getToggleState()?haloSeconds:1.5) && sample.amplitude<.001) continue;
            visible.emplace_back(&history,sample);
            auto pt=position(sample);
            labels.emplace_back(pt.x-25,pt.y-10,50,20);
        }
        if(spectrum.getToggleState()) {
            frequency.draw(g,w,h,visible,status,destination,halo.getToggleState());
            return;
        }
        for(auto& item:visible) {
            auto& history=*item.first;
            auto sample=item.second;
            double age=sample.time-history.lastActive;
            ++shown;
            auto c=history.track.colour;
            if(c.getPerceivedBrightness()<.4f) c=c.interpolatedWith(cream,.35f);
            auto pt=position(sample);
            if(trails.getToggleState()) {
                auto last=pt;
                for(auto it=history.samples.rbegin();it!=history.samples.rend();++it) {
                    auto elapsed=sample.time-it->time;
                    if(elapsed>2) break;
                    auto p=position(*it);
                    g.setColour(c.withAlpha(float(.5-.24*elapsed)));
                    g.drawLine({last,p},1.6f);
                    last=p;
                }
            }
            float strength=jlimit(0.f,1.f,float(1+Decibels::gainToDecibels(sample.amplitude)/48));
            float alpha=sample.amplitude>.001?.65f+.35f*strength:.24f+.4f*float(std::exp(-age*3));
            if(sample.spread>.01 && strength>0) {
                auto a=point(std::max(-1.,sample.pan-sample.spread),strength);
                auto b=point(std::min(1.,sample.pan+sample.spread),strength);
                g.setColour(c.withAlpha(alpha*.18f));
                g.drawLine({a,b},10);
                g.setColour(c.withAlpha(alpha*.8f));
                g.drawLine({a,b},2);
            }
            float r=6+strength*(23+float(sample.width)*38);
            g.setGradientFill(ColourGradient(c.withAlpha(alpha*.45f),pt,c.withAlpha(0.f),pt.translated(r*1.7f,0),true));
            g.fillEllipse(pt.x-r*1.7f,pt.y-r*1.7f,r*3.4f,r*3.4f);
            g.setColour(c.withAlpha(alpha));
            g.fillEllipse(pt.x-r,pt.y-5-strength*3,r*2,10+strength*6);
            g.setColour(cream.withAlpha(alpha));
            g.fillEllipse(pt.x-2,pt.y-2,4,4);
            Rectangle<float> box(pt.x-62,pt.y-33,124,21);
            for(int k=0;k<120;++k) {
                if(std::none_of(labels.begin(),labels.end(),[&](auto other){return box.intersects(other);})) break;
                int row=k/9+1,col=k%9;
                box.setCentre(pt.x+(col%2?-1:1)*((col+1)/2)*125.f,pt.y+(row%2?1:-1)*((row+1)/2)*24.f);
                box=box.constrainedWithin({28,122,w-56,front-96});
            }
            labels.push_back(box);
            g.setColour(c.withAlpha(alpha*.5f));
            g.drawLine({pt,box.getCentre()});
            g.setColour(ink.withAlpha(.92f));
            g.fillRoundedRectangle(box,5);
            text(history.track.name,box.getX()+3,box.getY(),118,15,cream.withAlpha(.46f+.54f*alpha));
        }
        text(String(shown)+(shown==1?" TRACK":" TRACKS"),w-190,94,150,13,mint,Justification::right);
        if(!shown) text(status.isNotEmpty()?status:scene.tracks.empty()?"No incoming track feeds":"No active tracks",30,(back+front)/2,w-60,18,cream);
        text(destination.isEmpty()?String():(expand.getToggleState()?"ALL FEEDS   /   ":"DIRECT   /   ")+destination,
             24,h-30,centre-266,12,ink,Justification::left);
        text("Track pan     /     Level-based depth     /     Stereo spread",centre-240,h-30,480,12,ink);
        text(freeze.getToggleState()?"FROZEN":"YODO AUDIO     /     STAGE",w-230,h-30,206,12,ink,Justification::right);
    }
};
}
