#pragma once
#include "Actor.h"
#include <cmath>
namespace OpenWorld {
constexpr float VillageOffset=-36.f;
constexpr float Zoom=1.45f;
constexpr float RoadY=5.5f;
constexpr float VillageScale=2.5f;
constexpr float WalkSpeed=4.8f,RunSpeed=8.3f;
inline ActorPoint BellLayout(){return {14.8f,18};}
inline ActorPoint ExpandVillage(ActorPoint p){return {36.f+(p.x-36.f)*VillageScale,RoadY+(p.y-RoadY)*VillageScale};}
inline ActorPoint ContractVillage(ActorPoint p){return {36.f+(p.x-36.f)/VillageScale,RoadY+(p.y-RoadY)/VillageScale};}
inline ActorPoint VillageWorldPoint(ActorPoint layout){auto p=ExpandVillage(layout);p.x+=VillageOffset;return p;}
inline ActorPoint VillageSpawn(){return VillageWorldPoint({18,22.3f});}
inline ActorPoint VillageLocal(ActorPoint p){return {p.x-VillageOffset,p.y};}
inline bool Gateway(ActorPoint p){return p.x>=-19.f&&p.x<=21.5f&&p.y>=4.f&&p.y<=7.f;}
inline int Facing(ActorPoint d){float x=d.x-d.y,y=-d.x-d.y;return std::abs(y)>std::abs(x)?(y>0?1:0):(x<0?2:3);}
inline int Facing8(ActorPoint d){
    const float step=.7853981634f;
    float x=d.x-d.y,down=d.x+d.y;
    return (int(std::floor(std::atan2(x,down)/step+.5f))+8)%8;
}
inline float FacingYaw(ActorPoint d){return Facing8(d)*.7853981634f;}
void MountVillage(Actor& world);
bool VillageCanStand(ActorPoint world);
void SyncVillage(ActorPoint world,ActorPoint view,float animation,bool walking);
void VillageInteract();
bool InMayorHouse();
ActorPoint ViewCamera(ActorPoint world);
float ViewZoom(ActorPoint world);
bool TryMayorDoor(ActorPoint& world);
ActorPoint MayorDoor();
ActorPoint MayorExit();
void LeaveMayorHouse();
void MayorHouseSelfTest();
int CollectedHerbs();
void VillageQuestSelfTest();
void VillageLayoutSelfTest();
void VillageLivingSelfTest();
void SetVillagePaused(bool paused);
ActorPoint VillageLandmarkView(const std::string& name);
ActorPoint VillageStructurePoint(const std::string& name);
ActorPoint PreviewQuest(int state);
void VillageHud(bool showMessage=true);
void DrawVillageLights();
void ResetVillage();
std::vector<ActorPoint> VillageInteractionPoints();
}
