#pragma once
#include "Actor.h"
#include <cmath>
namespace Combat {
enum Species {Slime,Wolf,MossKing,AlphaWolf,StoneWarden,ThornSeer,FinalGuardian};
enum Shape {Circle,Ring,Beam,Cone};
struct Stats {int hp,damage,xp;float speed,reach,interval;const wchar_t* name;};
inline Stats Details(int species){
    const Stats data[]={{32,13,6,1.55f,1.25f,1.7f,L"숲 슬라임"},{44,16,8,3.0f,1.5f,1.4f,L"회색 늑대"},
        {440,24,26,1.5f,5.5f,2.5f,L"이끼 왕 슬라임"},{480,25,28,3.3f,7.f,2.3f,L"안개송곳니"},{620,32,32,1.4f,6.f,2.8f,L"무너진 파수꾼"},
        {460,25,30,2.0f,7.f,2.5f,L"가시 숲의 예언자"},{1200,34,65,2.4f,8.f,2.1f,L"망각의 수호자"}};
    return data[species>=0&&species<7?species:0];
}
struct Hazard {
    Shape shape=Circle;ActorPoint a,b;
    float radius=1,inner=0,warning=.8f,life=.3f,age=0;
    int damage=10;bool hit=false;
    bool Warning()const{return age<warning;}
    bool Expired()const{return age>warning+life;}
    bool Contains(ActorPoint p)const{
        float dx=p.x-a.x,dy=p.y-a.y,d=std::hypot(dx,dy);
        if(shape==Circle)return d<=radius;
        if(shape==Ring)return d<=radius&&d>=inner;
        float vx=b.x-a.x,vy=b.y-a.y,len=std::hypot(vx,vy);
        if(shape==Cone)return d<=radius&&(d<.01f||(dx*vx+dy*vy)/std::max(.001f,d*len)>=inner);
        float t=std::max(0.f,std::min(1.f,(dx*vx+dy*vy)/std::max(.001f,len*len)));
        return std::hypot(dx-t*vx,dy-t*vy)<=radius;
    }
};
inline int Enrage(int species,int hp,int maximum){return species==FinalGuardian?(hp*3<maximum?2:hp*3<maximum*2?1:0):species>=MossKing&&hp*2<maximum?1:0;}
inline const wchar_t* PatternName(int species,int pattern){
    const wchar_t* names[][6]={{L"점액 도약",L"몸통 강타"},{L"추적 돌진",L"부채 할퀴기",L"짧은 물기"},
        {L"왕의 도약",L"점액 장판",L"원형 충격파",L"독성 포자"},{L"연속 돌진",L"송곳니 휩쓸기",L"무리의 포효",L"교차 돌진"},
        {L"대지 강타",L"바깥 고리 충격파",L"낙석",L"십자 균열"},{L"가시 뿌리",L"가시 꽃 폭발",L"세 갈래 저주",L"씨앗 소환"},
        {L"망각의 연격",L"대검 휩쓸기",L"봉인의 파동",L"기억의 유성",L"성역 붕괴",L"잊힌 무리 소환"}};
    return names[species][pattern];
}
}
