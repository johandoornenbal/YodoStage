#pragma once
#include "Camera.h"
namespace stage {
struct FrequencyView {
    Camera camera;
    int scroll=0;
    Point<int> mouse{-1,-1};
    using List=std::vector<std::pair<const History*,Sample>>;
    struct Shape {
        int index;
        float level;
        Path path, glow;
        float fade=0;
        Point<float> peak;
        Rectangle<float> box;
    };
    std::vector<Shape> shapes;
    void draw(Graphics& g,float w,float h,const List& list,String status,String destination,bool showHalo) {
        const Colour paper{0xfff4eddb},accent{0xffdbb26c},dark{0xff101916};
        auto label=[&](String s,float x,float y,float width,Colour c,int align=Justification::centred){
            g.setColour(c);
            g.setFont(FontOptions(13.f));
            g.drawText(s,Rectangle<float>(x,y,width,20),align);
        };
        float left=88,right=w-254,bottom=h-92,upper=142,mid=(left+right)*.5f;
        Camera::Projection project(camera,{left,upper,right-left,bottom-upper});
        label("FREQUENCY   /   Hz",36,94,160,accent,Justification::left);
        label("Drag to rotate    /    Double-click to reset",mid-145,94,290,paper.withAlpha(.8f));
        auto line=[&](Point<float> a,Point<float> b,Colour c) {
            g.setColour(c); g.drawLine({a,b});
        };
        auto faint=paper.withAlpha(.13f);
        for(int i=-4;i<=4;++i) {
            float x=i*.25f;
            auto p=project(x,0,1),q=project(x,0,0);
            line(p,q,i?faint:accent.withAlpha(.65f));
            line(q,project(x,1,0),i?faint:accent.withAlpha(.35f));
            if(i%2==0) label(i?String(std::abs(i)*25)+(i<0?" L":" R"):"C",p.x-28,p.y+6,56,accent);
        }
        for(int i=1;i<=4;++i) {
            float z=.25f*i;
            line(project(-1,0,z),project(1,0,z),faint);
            if(std::abs(camera.yaw)>.32f && i<4) {
                auto p=project(camera.yaw>0?1:-1,0,z);
                label(String(-48+i*12),p.x+(camera.yaw>0?2:-40),p.y-10,38,paper.withAlpha(.65f));
            }
        }
        float last=10000;
        for(int f:{20,30,50,100,200,300,500,1000,2000,3000,5000,10000,20000}) {
            float height=std::log10(f/20.f)/3;
            auto a=project(-1,height,0);
            line(a,project(1,height,0),faint);
            if(last-a.y>=16 && (f==20000 || a.y-project(-1,1,0).y>=16)) {
                label(f>=1000?String(f/1000.,f==1500?1:0)+"k":String(f),a.x-58,a.y-10,49,paper.withAlpha(.82f),Justification::right);
                last=a.y;
            }
        }
        int count=int(list.size()),rows=int((bottom-upper+28)/30);
        scroll=jlimit(0,std::max(0,count-rows),scroll);
        int focus=-1;
        if(mouse.x>=right+24 && mouse.y>=upper-10 && mouse.y<upper-10+30*rows)
            focus=scroll+int((mouse.y-upper+10)/30);
        if(focus>=count) focus=-1;
        label(String(count)+" TRACKS"+(count>rows?"   /   SCROLL":""),right+43,94,180,accent,Justification::left);
        auto colour=[&](int i) {
            auto c=list[i].first->track.colour;
            return c.getPerceivedBrightness()<.4f?c.interpolatedWith(paper,.38f):c;
        };
        shapes.clear();
        for(int i=0;i<count;++i) {
            auto& s=list[i].second;
            auto memory=showHalo?list[i].first->halo():Halo{};
            bool live=s.amplitude>.001 && *std::max_element(s.bands.begin(),s.bands.end())>=.004f;
            if(!live && !memory.opacity) continue;
            auto pan=live?s.pan:memory.pan;
            auto amplitude=live?s.amplitude:memory.amplitude;
            float z=jlimit(0.f,1.f,float(1+Decibels::gainToDecibels(amplitude)/48));
            shapes.push_back({i,z,{},{},memory.opacity,{},{}});
            auto& shape=shapes.back();
            Bands widths{};
            float halfWidth=spectrumHalfWidth(amplitude,pan);
            if(live) for(int b=0;b<bandCount;++b)
                if(s.bands[b]>=.004f) widths[b]=halfWidth*std::sqrt(s.bands[b]);
            auto outline=[&](Path& path,const Bands& values) {
                auto edge=[&](int b,int side) {
                    float width=b<0 || b>=bandCount?0.f:values[b];
                    return project(jlimit(-1.f,1.f,float(pan)+side*width),
                                   jlimit(0.f,1.f,(b+.5f)/bandCount),z);
                };
                auto peak=std::max_element(values.begin(),values.end());
                shape.peak=edge(int(peak-values.begin()),0);
                for(int b=0;b<bandCount;) {
                    if(values[b]<=0) { ++b; continue; }
                    int first=b;
                    path.startNewSubPath(edge(first-1,0));
                    while(b<bandCount && values[b]>0) path.lineTo(edge(b++,-1));
                    path.lineTo(edge(b,0));
                    for(int k=b-1;k>=first;--k) path.lineTo(edge(k,1));
                    path.closeSubPath();
                }
            };
            if(memory.opacity) outline(shape.glow,memory.widths);
            if(live) outline(shape.path,widths);
        }
        std::stable_sort(shapes.begin(),shapes.end(),[](auto& a,auto& b){return a.level<b.level;});
        std::vector<Rectangle<float>> occupied;
        for(auto& shape:shapes) occupied.emplace_back(shape.peak.x-6,shape.peak.y-6,12,12);
        // Place the front tracks first. Leave excess labels in the scrollable list.
        for(auto it=shapes.rbegin();it!=shapes.rend();++it) {
            auto& s=*it;
            auto name=list[s.index].first->track.name;
            float width=jlimit(56.f,142.f,GlyphArrangement::getStringWidth(Font(FontOptions(13.f)),name)+28);
            for(int k=0;k<36;++k) {
                float x=s.peak.x+(k%2? -width-16:16);
                int row=k/2;
                float y=s.peak.y-11+((row+1)/2)*(row%2?-25:25);
                Rectangle<float> box(x,y,width,22);
                if(!Rectangle<float>(left-10,upper-12,right-left+26,bottom-upper+18).contains(box)) continue;
                if(std::any_of(occupied.begin(),occupied.end(),[&](auto r){return r.intersects(box);})) continue;
                s.box=box; occupied.push_back(box.expanded(3)); break;
            }
            if(focus<0 && s.box.contains(mouse.toFloat())) focus=s.index;
        }
        if(focus<0) for(auto it=shapes.rbegin();it!=shapes.rend();++it)
            if(it->path.contains(mouse.toFloat()) || it->glow.contains(mouse.toFloat())) { focus=it->index; break; }
        auto alpha=[&](int i){return focus<0 || focus==i?1.f:.19f;};
        for(int i=scroll;i<std::min(count,scroll+rows);++i) {
            float row=upper+(i-scroll)*30;
            auto origin=list[i].second.origin;
            g.setColour(colour(i).withAlpha(alpha(i)));
            g.fillRoundedRectangle(right+42,row-6,5,14,2);
            label(list[i].first->track.name,right+54,row-10,114,paper.withAlpha(.45f+.55f*alpha(i)),Justification::left);
            label(origin==Origin::insert?"TAP":origin==Origin::media?"PRE":"-",right+169,row-10,56,colour(i));
        }
        for(auto& s:shapes) if(s.fade>0) {
            auto c=colour(s.index);
            float opacity=alpha(s.index)*s.fade;
            g.setColour(c.withAlpha(opacity*.13f));
            g.fillPath(s.glow);
            for(float radius:{14.f,8.f,4.f}) {
                g.setColour(c.withAlpha(opacity*(.035f+.32f/radius)));
                g.strokePath(s.glow,PathStrokeType(radius,PathStrokeType::curved));
            }
        }
        for(auto& s:shapes) {
            auto c=colour(s.index);
            g.setColour(c.withAlpha(alpha(s.index)*.32f));
            g.fillPath(s.path);
            g.setColour(c.withAlpha(alpha(s.index)*.96f));
            g.strokePath(s.path,PathStrokeType(focus==s.index?2.f:1.35f));
        }
        for(auto& s:shapes) {
            float visibility=alpha(s.index)*(s.path.isEmpty()?s.fade*.72f:1.f);
            auto box=s.box;
            if(box.isEmpty()) continue;
            auto c=colour(s.index).withAlpha(visibility);
            line(s.peak,{box.getX()>s.peak.x?box.getX():box.getRight(),box.getCentreY()},c);
            g.setColour(c);
            g.fillEllipse(s.peak.x-3,s.peak.y-3,6,6);
            g.setColour(dark.withAlpha(.94f*visibility));
            g.fillRoundedRectangle(box,5);
            g.setColour(c);
            g.drawRoundedRectangle(box,5,1);
            g.fillEllipse(box.getX()+7,box.getCentreY()-3,6,6);
            label(list[s.index].first->track.name,box.getX()+18,box.getY()+1,box.getWidth()-23,paper.withAlpha(visibility),Justification::left);
        }
        if(shapes.empty()) label(status.isNotEmpty()?status:count?"Play audio or insert YodoStage on source tracks":"No visible feeds",left,(bottom+upper)/2,right-left,paper);
        label(destination,26,h-31,195,dark,Justification::left);
        label("Pan across   /   Louder toward front   /   PRE  pre-FX media   /   TAP  source insert",225,h-31,w-250,dark);
    }
};
}
