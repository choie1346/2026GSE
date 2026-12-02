#pragma once
#include "Actor.h"
#include <cmath>
#include <limits>

namespace VillageLayout {
using Point=ActorPoint;using Rect=ActorRect;
inline Rect Expand(Rect a,float margin){return {a.left-margin,a.bottom-margin,a.right+margin,a.top+margin};}
inline bool Overlap(Rect a,Rect b,float margin=0){a=Expand(a,margin);return a.left<b.right&&a.right>b.left&&a.bottom<b.top&&a.top>b.bottom;}
inline bool Contains(Rect a,Point p){return p.x>=a.left&&p.x<=a.right&&p.y>=a.bottom&&p.y<=a.top;}
inline bool Circle(Rect a,Point p,float radius){float x=std::max(a.left,std::min(a.right,p.x)),y=std::max(a.bottom,std::min(a.top,p.y));return std::hypot(x-p.x,y-p.y)<radius;}
inline bool SegmentHits(Rect a,Point start,Point end,float margin=0){
    a=Expand(a,margin);float low=0,high=1;
    auto slab=[&](float p,float d,float lo,float hi){if(std::abs(d)<.000001f)return p>=lo&&p<=hi;
        float first=(lo-p)/d,last=(hi-p)/d;if(first>last)std::swap(first,last);low=std::max(low,first);high=std::min(high,last);return low<=high;};
    return slab(start.x,end.x-start.x,a.left,a.right)&&slab(start.y,end.y-start.y,a.bottom,a.top);
}
struct Street {Point a,b;float halfWidth;Rect bounds;};
class Network {
    std::vector<Street> streets;
public:
    const std::vector<Street>& Segments()const{return streets;}
    void Clear(){streets.clear();}
    void Add(Point a,Point b,float width){streets.push_back({a,b,width,Expand({std::min(a.x,b.x),std::min(a.y,b.y),std::max(a.x,b.x),std::max(a.y,b.y)},width)});}
    bool Occupied(Rect area,bool plaza=true,float clearance=.15f)const{
        if(plaza&&Circle(area,{18,18},4.3f+clearance))return true;
        for(auto& s:streets)if(Overlap(area,s.bounds,clearance)&&SegmentHits(area,s.a,s.b,s.halfWidth+clearance))return true;
        return false;
    }
    Point Nearest(Point p,bool plaza=true)const{
        Point result{};float best=std::numeric_limits<float>::max();
        auto consider=[&](Point q){float d=std::hypot(q.x-p.x,q.y-p.y);if(d<best){best=d;result=q;}};
        for(auto& s:streets){float dx=s.b.x-s.a.x,dy=s.b.y-s.a.y;
            float t=std::max(0.f,std::min(1.f,((p.x-s.a.x)*dx+(p.y-s.a.y)*dy)/std::max(.00001f,dx*dx+dy*dy)));consider({s.a.x+dx*t,s.a.y+dy*t});}
        if(plaza){float dx=p.x-18,dy=p.y-18,len=std::max(.001f,std::hypot(dx,dy));consider({18+dx/len*4.15f,18+dy/len*4.15f});}
        return result;
    }
};
}
