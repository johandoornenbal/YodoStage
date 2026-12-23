#pragma once
#include "Stage.h"
namespace stage {
struct Camera {
    float yaw=.42f, pitch=.28f;
    void rotate(Camera start,float dx,float dy) {
        yaw=jlimit(-1.22f,1.22f,start.yaw+dx*.006f);
        pitch=jlimit(-.98f,1.45f,start.pitch+dy*.006f);
    }
    struct Projection {
        float cy,sy,cp,sp,depth,scale,aspect;
        Point<float> offset{};
        // Rotate the scene about its centre, then fit the projected corners.
        Projection(Camera view,Rectangle<float> area,bool stageMode=false):
            cy(std::cos(view.yaw)),sy(std::sin(view.yaw)),cp(std::cos(view.pitch)),sp(std::sin(view.pitch)),
            depth(stageMode?.85f:.47f),scale(1),aspect(area.getHeight()/area.getWidth()) {
            float l=100,r=-100,t=100,b=-100;
            for(float x:{-1.f,1.f}) for(float y:{0.f,1.f}) for(float z:{0.f,1.f}) {
                auto p=(*this)(x,stageMode?.5f:y,z);
                l=std::min(l,p.x); r=std::max(r,p.x);
                t=std::min(t,p.y); b=std::max(b,p.y);
            }
            scale=std::min(area.getWidth()/(r-l),area.getHeight()/(b-t));
            offset=area.getCentre()-Point<float>((l+r)*.5f,(t+b)*.5f)*scale;
        }
        Point<float> operator()(float pan,float height,float level) const {
            float z=(2*level-1)*depth,y=(2*height-1)*aspect;
            float d=cy*z-sy*pan;
            float perspective=(sy==0 && sp==0)?scale:scale*4.f/(4.f-sp*y-cp*d);
            return offset+Point<float>(cy*pan+sy*z,sp*d-cp*y)*perspective;
        }
    };
};
}
