#pragma once
#include "Stage.h"
namespace stage {
struct FrequencyView {
    int scroll=0;
    Point<int> mouse{-1,-1};
    using List=std::vector<std::pair<const History*,Sample>>;
    void draw(Graphics& g,float w,float h,const List& list,String status,String destination) {
        const Colour paper{0xfff4eddb},accent{0xffdbb26c};
        auto label=[&](String s,float x,float y,float width,Colour c,int align=Justification::centred){
            g.setColour(c);
            g.setFont(FontOptions(13.f));
            g.drawText(s,Rectangle<float>(x,y,width,20),align);
        };
        float left=88,right=w-254,bottom=h-92,upper=142,mid=(left+right)*.5f;
        auto y=[&](float f){ return bottom-(bottom-upper)*std::log10(f/20)/3; };
        label("FREQUENCY   /   Hz",36,94,180,accent,Justification::left);
        label("PAN",mid-50,94,100,accent);
        for(int i=-4;i<=4;++i) {
            float x=mid+i*(right-left)/8;
            g.setColour(i==0?accent.withAlpha(.55f):paper.withAlpha(.11f));
            g.drawLine(x,upper,x,bottom);
            if(i%2==0) label(i?String(std::abs(i)*25)+(i<0?" L":" R"):"C",x-34,bottom+11,68,paper);
        }
        for(int f:{20,30,50,80,100,150,200,300,500,800,1000,1500,2000,3000,5000,8000,10000,15000,20000}) {
            float row=y(float(f));
            g.setColour(paper.withAlpha(.1f));
            g.drawLine(left,row,right,row);
            if(h>=650 || (f!=80 && f!=800 && f!=8000 && f!=150 && f!=1500 && f!=15000))
                label(f>=1000?String(f/1000.,f==1500?1:0)+"k":String(f),21,row-10,52,paper.withAlpha(.77f),Justification::right);
        }
        int count=int(list.size()),rows=int((bottom-upper+28)/30);
        scroll=jlimit(0,std::max(0,count-rows),scroll);
        int focus=-1;
        if(mouse.x>=right+24 && mouse.y>=upper-10 && mouse.y<upper-10+30*rows)
            focus=scroll+int((mouse.y-upper+10)/30);
        if(focus>=count) focus=-1;
        label(String(count)+" TRACKS"+(count>rows?"   /   SCROLL":""),right+43,94,180,accent,Justification::left);
        bool hasSignal=false;
        for(int i=0;i<count;++i) {
            auto& item=list[i];
            auto& s=item.second;
            auto& track=item.first->track;
            auto c=track.colour;
            if(c.getPerceivedBrightness()<.4f) c=c.interpolatedWith(paper,.38f);
            float alpha=focus<0 || focus==i?1.f:.12f;
            if(i>=scroll && i<scroll+rows) {
                float row=upper+(i-scroll)*30;
                g.setColour(c.withAlpha(alpha));
                g.fillRoundedRectangle(right+42,row-6,5,14,2);
                label(track.name,right+54,row-10,114,paper.withAlpha(.45f+.55f*alpha),Justification::left);
                label(s.origin==Origin::insert?"TAP":s.origin==Origin::media?"PRE":"-",right+169,row-10,56,c);
            }
            if(*std::max_element(s.bands.begin(),s.bands.end())<=0 || s.amplitude<=.001) continue;
            hasSignal=true;
            float x=mid+float(jlimit(-1.,1.,s.pan))*(right-left)*.5f;
            Path path;
            // Break the outline at spectral gaps so quiet bands stay empty.
            auto edge=[&](int b,int side) {
                float width=b<0 || b>=bandCount || s.bands[b]<.004f?0.f:extent(s.bands[b],s.amplitude);
                return Point<float>{x+side*(right-left)*.19f*width,bottom-(bottom-upper)*(b+.5f)/bandCount};
            };
            for(int b=0;b<bandCount;) {
                if(s.bands[b]<.004f) { ++b; continue; }
                int first=b;
                path.startNewSubPath(edge(first-1,0));
                while(b<bandCount && s.bands[b]>=.004f) path.lineTo(edge(b++,-1));
                path.lineTo(edge(b,0));
                for(int k=b-1;k>=first;--k) path.lineTo(edge(k,1));
                path.closeSubPath();
            }
            g.saveState();
            g.reduceClipRegion(Rectangle<float>(left,upper,right-left,bottom-upper).toNearestInt());
            g.setColour(c.withAlpha(alpha*.31f));
            g.fillPath(path);
            g.setColour(c.withAlpha(alpha*.92f));
            g.strokePath(path,PathStrokeType(focus==i?2.f:1.35f));
            g.restoreState();
        }
        if(!hasSignal) label(status.isNotEmpty()?status:count?"Play audio or insert YodoStage on source tracks":"No visible feeds",left,(bottom+upper)/2,right-left,paper);
        label(destination,26,h-31,195,Colour(0xff17211f),Justification::left);
        label("Width follows level     /     PRE  pre-FX media     /     TAP  source insert     /     -  no spectrum",225,h-31,w-250,Colour(0xff17211f));
    }
};
}
