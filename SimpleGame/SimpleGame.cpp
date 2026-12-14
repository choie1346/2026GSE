/* Copyright 2022 Lee Taek Hee (Tech University of Korea).
   Distributed under the What The Hell License, without warranty. */
#include "stdafx.h"
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include <set>
#include <queue>
#include <chrono>
#include "Dependencies/glew.h"
#include "Dependencies/freeglut.h"
#include "Renderer.h"
#include "FirstLevel.h"
#include "OpenWorld.h"
#include "SceneGraph.h"
#include "GameUI.h"
#include "VillageLayout.h"
#include "Story.h"
bool firstLevelActive=true;

using V=ActorPoint;
struct C { float r, g, b, a; };
struct Person : Actor { const wchar_t* name; C coat; const wchar_t* lines[3]; int talks;
    float talkingUntil=0;
    V home;std::vector<V> route;std::set<size_t> stops;size_t waypoint=0;float pause=0,steps=0,yaw=0;bool strolling=false;
    Person(const wchar_t* name,V p,C coat,std::initializer_list<const wchar_t*> lines,int talks):Actor("Person",p),name(name),coat(coat),talks(talks){std::copy(lines.begin(),lines.end(),this->lines);}
};
struct Building : Actor {C roof;int style=0,facing=0;float yaw=-.78539816f;bool placed=false;ActorRect footprint;V door,road;
    Building(V p,C roof):Actor("Building",p),roof(roof){} };
struct Structure : Actor {int asset;float size,yaw;bool placed=false;ActorRect footprint,approach;std::vector<ActorRect> colliders;
    Structure(const char* name,V p,int asset,float size,int facing=0):Actor(name,p),asset(asset),size(size),yaw(-.78539816f+facing*1.57079633f){} };
struct Tree : Actor { float size; Tree(V p,float size):Actor("Tree",p),size(size){} };
struct Pillar : Actor {float height;ActorRect footprint;Pillar(V p,float height):Actor("Pillar",p),height(height){} };
constexpr float HerbSize=2.2f;
struct Herb : Actor { bool picked;Herb(V p,bool picked):Actor("Herb",p),picked(picked){} };
const int MapSize = 72;
const int MapMinX=-36,MapMaxX=36;
const V Lake = {27, 24}, Ruin = {26, 9}, Bell = OpenWorld::BellLayout(), Well = {15.7f,16.4f};
bool villagePaused=false;
Renderer* renderer = nullptr;
int width = 1600, height = 1000;
int& stage=Story::Get().phase;
int& collected=Story::Get().herbs;
float timeNow = 0, lastTime = 0, walk = 0, messageTime = 0;
SceneGraph village;
Actor& villageWorld=village.Create("VillageWorld");
Actor& villagePlayer=village.Create(villageWorld,"Player",{18,19});
Actor& villageHud=village.Create("HUD");
V& player=villagePlayer.p;
V camera = {}, facing = {0, -1};
bool keys[256] = {}, moving = false;
std::wstring message;
ActorCollection<Person> people{village.Create(villageWorld,"people")};
ActorCollection<Building> buildings{village.Create(villageWorld,"buildings")};
ActorCollection<Tree> trees{village.Create(villageWorld,"trees")};
ActorCollection<Pillar> pillars{village.Create(villageWorld,"pillars")};
ActorCollection<Herb> herbs{village.Create(villageWorld,"herbs")};
ActorCollection<Structure> structures{village.Create(villageWorld,"VillageStructures")};
VillageLayout::Network villageStreets;
constexpr float ManorSize=2.7f,RoomSize=1.8f,RoomYaw=-.78539816f;
const V RoomOrigin={-300,-100};
bool inMayorHouse=false;
V manorRoadTarget;
Actor& mayorRoom=village.Create(villageWorld,"MayorInterior",OpenWorld::VillageLocal(RoomOrigin));
struct RoomProp {int asset;V local;float scale;ActorRect collider;};
std::vector<RoomProp> roomProps;
V roomPoint(V local){auto p=Renderer::EnvironmentOffset(local,RoomSize,RoomYaw);return {RoomOrigin.x+p.x,RoomOrigin.y+p.y};}
V localRoomPoint(V local){return OpenWorld::VillageLocal(roomPoint(local));}
Structure* manor(){for(auto& p:structures)if(p.asset==36)return &p;return nullptr;}
V mayorDoorLocal(){auto* p=manor();if(!p)return {};auto d=Renderer::EnvironmentOffset({0,-3.35f},p->size,p->yaw);return {p->p.x+d.x,p->p.y+d.y};}
bool roomBlocked(V world){
    auto center=OpenWorld::VillageLocal(RoomOrigin);V p{world.x-center.x,world.y-center.y};
    auto bounds=renderer->EnvironmentFootprint(37,RoomSize,RoomYaw);
    if(p.x<bounds.left+.28f||p.x>bounds.right-.28f||p.y<bounds.bottom+.28f||p.y>bounds.top-.28f)return true;
    for(auto& item:roomProps)if(!item.collider.Empty()&&VillageLayout::Contains(item.collider.Translated(Renderer::EnvironmentOffset(item.local,RoomSize,RoomYaw)),p))return true;
    return false;
}
float dist(V a, V b) { return std::hypot(a.x-b.x, a.y-b.y); }
V iso(V p) { return {(p.x-p.y)*42, -(p.x+p.y)*21}; }
V screen(V p) { V s=iso(p); return {s.x-camera.x,s.y-camera.y}; }
C shade(C c,float s) { return {c.r*s,c.g*s,c.b*s,c.a}; }
void rect(float x,float y,float w,float h,C c) {
    renderer->DrawSolidQuad(x-w/2,y-h/2,x+w/2,y-h/2,x+w/2,y+h/2,x-w/2,y+h/2,c.r,c.g,c.b,c.a);
}
void tri(V a,V b,V d,C c) { renderer->DrawSolidTriangle(a.x,a.y,b.x,b.y,d.x,d.y,c.r,c.g,c.b,c.a); }
void ellipse(float x,float y,float rx,float ry,C c) { renderer->DrawLitEllipse(x,y,rx,ry,c.r,c.g,c.b,c.a); }
void diamond(V p,float w,float h,C c) {
    renderer->DrawSolidQuad(p.x,p.y+h/2,p.x+w/2,p.y,p.x,p.y-h/2,p.x-w/2,p.y,c.r,c.g,c.b,c.a);
}
bool visible(V p,float margin=150) { V s=screen(p); return std::abs(s.x)<width/2+margin && std::abs(s.y)<height/2+margin; }
void text(float x,float y,const std::wstring& s,C c={.92f,.94f,.89f,1}) { renderer->DrawText(x,y,s.c_str(),c.r,c.g,c.b,c.a); }
void say(const std::wstring& s) { message=s; messageTime=Story::DialogueDuration; }
bool lake(V p) { return std::pow((p.x-Lake.x)/5.8f,2)+std::pow((p.y-Lake.y)/4.5f,2)<1; }
bool ruin(V p) { return dist(p,Ruin)<3.5f; }
struct Curve { V a,b,c,d; };
const Curve paths[] = {
    {{18,18},{15,20},{12,16},{10.8f,12.2f}},
    {{18,18},{20,19.2f},{21,18.5f},{23,20.2f}},
    {{18,18},{16.9f,14},{19.5f,12},{18,10}},
    {{18,10},{20,8.8f},{23,11.4f},{26,9}},
    {{18,18},{19,21},{17,23},{18,26}},
    {{18,10},{18,8},{18,6},{18,5.5f}},
    {{18,5.5f},{24,5.5f},{30,5.5f},{36,5.5f}},
    {{18,22},{19,22},{20,22},{20.6f,22.8f}},
    {{20.6f,22.8f},{20.2f,23.5f},{20.3f,24},{20.4f,24.5f}},
    {{20.4f,24.5f},{20.3f,26},{20.8f,27},{22.1f,28.6f}},
    {{18,26},{19,27.5f},{21,28.5f},{22.1f,28.6f}},
    {{18,10},{19,11},{20,12},{21.4f,12.4f}}
};
V curvePoint(const Curve& c,float t) {
    float s=1-t;
    return {s*s*s*c.a.x+3*s*s*t*c.b.x+3*s*t*t*c.c.x+t*t*t*c.d.x,
        s*s*s*c.a.y+3*s*s*t*c.b.y+3*s*t*t*c.c.y+t*t*t*c.d.y};
}
bool road(V p) {
    if((p.x<7||p.y>33)&&(std::abs(std::remainder(p.x,8.f))<.85f||std::abs(std::remainder(p.y,8.f))<.85f))return true;
    if(dist(p,{18,18})<4.3f) return true;
    for(const auto& c:paths) for(int i=0;i<=48;++i) if(dist(p,curvePoint(c,i/48.f))<(c.a.y==5.5f?1.7f:.85f)) return true;
    return false;
}
ActorRect layoutRect(ActorRect footprint,V p){float s=OpenWorld::VillageScale;return {p.x+footprint.left/s,p.y+footprint.bottom/s,p.x+footprint.right/s,p.y+footprint.top/s};}
ActorRect insetRect(ActorRect r,float amount){return {r.left+amount,r.bottom+amount,r.right-amount,r.top-amount};}
void buildStreetNetwork(){
    villageStreets.Clear();
    for(auto& c:paths)for(int i=0;i<64;++i)villageStreets.Add(curvePoint(c,i/64.f),curvePoint(c,(i+1)/64.f),c.a.y==5.5f?1.7f:.85f);
    for(int x=-32;x<=32;x+=8)villageStreets.Add({float(x),x<7?0.f:33.f},{float(x),72},.85f);
    for(int y=8;y<72;y+=8)villageStreets.Add({-36,float(y)},{y<34?7.f:36.f,float(y)},.85f);
    for(int i=0;i<64;++i){float a=i*6.2831853f/64,b=(i+1)*6.2831853f/64;villageStreets.Add({18+std::cos(a)*3.5f,18+std::sin(a)*3.5f},{18+std::cos(b)*3.5f,18+std::sin(b)*3.5f},.55f);}
}
bool layoutWater(ActorRect bounds){float x=std::max(bounds.left,std::min(bounds.right,Lake.x)),y=std::max(bounds.bottom,std::min(bounds.top,Lake.y));return std::pow((x-Lake.x)/6.05f,2)+std::pow((y-Lake.y)/4.75f,2)<1;}
bool reservedForPeople(ActorRect bounds){
    if(VillageLayout::Circle(bounds,{18,22.3f},.65f)||VillageLayout::Circle(bounds,Bell,.70f))return true;
    for(auto& n:people)if(VillageLayout::Circle(bounds,n.p,.60f))return true;
    for(auto& h:herbs)if(VillageLayout::Circle(bounds,h.p,.65f))return true;
    for(auto& n:Story::Get().nodes)if(n.p.x<0&&VillageLayout::Circle(bounds,OpenWorld::ContractVillage(OpenWorld::VillageLocal(n.p)),.72f))return true;
    return false;
}
bool withinVillage(ActorRect a){return a.left>MapMinX+.7f&&a.right<MapMaxX-.7f&&a.bottom>.7f&&a.top<MapSize-.7f;}
bool placeHouse(Building& b,V at){
    auto closest=villageStreets.Nearest(at);V delta{closest.x-at.x,closest.y-at.y};
    int facing=std::abs(delta.x)>std::abs(delta.y)?(delta.x>0?1:3):(delta.y>0?0:2);
    float yaw=-.78539816f+facing*1.57079633f;auto footprint=renderer->EnvironmentFootprint(b.style,2.45f,yaw);auto area=layoutRect(footprint,at);
    if(!withinVillage(area)||layoutWater(area)||villageStreets.Occupied(area)||reservedForPeople(area)||VillageLayout::Circle(area,Well,1.05f)||VillageLayout::Circle(area,Ruin,3.8f))return false;
    V entry=at;
    if(facing==0)entry.y=area.top+.26f;if(facing==1)entry.x=area.right+.26f;if(facing==2)entry.y=area.bottom-.26f;if(facing==3)entry.x=area.left-.26f;
    auto target=villageStreets.Nearest(entry);
    for(auto& prop:structures){auto occupied=layoutRect(prop.footprint,prop.p);
        if(VillageLayout::Overlap(area,occupied,.40f)||VillageLayout::SegmentHits(occupied,entry,target,.20f))return false;}
    for(auto& other:buildings)if(&other!=&b&&other.placed){auto occupied=layoutRect(other.footprint,other.p);
        if(VillageLayout::Overlap(area,occupied,.45f)||VillageLayout::SegmentHits(occupied,entry,target,.20f)||VillageLayout::SegmentHits(area,other.door,other.road,.20f))return false;}
    b.p=at;b.facing=facing;b.yaw=yaw;b.footprint=footprint;b.door=entry;b.road=target;b.placed=true;return true;
}
template<class Place> bool nearestPlacement(V original,Place place,float limit=9.f){
    if(place(original))return true;
    for(float r=.25f;r<=limit;r+=.25f)for(int i=0;i<32;++i){float a=i*6.2831853f/32;
        if(place({original.x+std::cos(a)*r,original.y+std::sin(a)*r}))return true;}
    return false;
}
void planHouses(){for(auto& b:buildings){V original=b.p;if(!nearestPlacement(original,[&](V p){return placeHouse(b,p);}))throw std::runtime_error("No road-clear house plot");}}
void structureColliders(Structure& prop){
    prop.colliders.clear();
    auto post=[&](V local,float radius){auto p=Renderer::EnvironmentOffset(local,prop.size,prop.yaw);float r=radius*prop.size*.66f;prop.colliders.push_back({p.x-r,p.y-r,p.x+r,p.y+r});};
    if(prop.asset==18){post({-1.66f,0},.40f);post({1.66f,0},.40f);post({2.38f,.66f},.42f);}
    else if(prop.asset==28){post({-1.7f,0},.37f);post({1.7f,0},.37f);}
    else if(prop.asset==23){for(int i=0;i<6;++i){float a=i*1.04719755f;post({std::cos(a)*1.68f,std::sin(a)*1.68f},.15f);}}
    else prop.colliders.push_back(prop.footprint);
}
bool placeStructure(Structure& prop,V at,bool permitPlaza,bool permitRoad){
    prop.footprint=renderer->EnvironmentFootprint(prop.asset,prop.size,prop.yaw);structureColliders(prop);auto area=layoutRect(prop.footprint,at);
    if(prop.asset==33||prop.asset==34||prop.asset==36){auto front=Renderer::EnvironmentOffset({0,prop.asset==36?-3.35f:-2.4f},prop.size,prop.yaw);prop.approach={front.x-.9f,front.y-.9f,front.x+.9f,front.y+.9f};}
    bool fountain=prop.asset==35;
    if(!withinVillage(area)||layoutWater(area)||(!permitRoad&&reservedForPeople(area)))return false;
    if(!permitRoad&&villageStreets.Occupied(area,!permitPlaza,.08f))return false;
    if(permitRoad&&!fountain)for(auto collider:prop.colliders){auto column=layoutRect(collider,at);if(villageStreets.Occupied(column,false,.06f)||reservedForPeople(column))return false;}
    for(auto& b:buildings)if(b.placed&&(VillageLayout::Overlap(area,layoutRect(b.footprint,b.p),.20f)||VillageLayout::SegmentHits(area,b.door,b.road,.16f)
        ||(!prop.approach.Empty()&&VillageLayout::Overlap(layoutRect(prop.approach,at),layoutRect(b.footprint,b.p),.10f))))return false;
    for(auto& other:structures)if(&other!=&prop&&other.placed){
        if(VillageLayout::Overlap(area,layoutRect(other.footprint,other.p),.20f))return false;
        if(!prop.approach.Empty()&&VillageLayout::Overlap(layoutRect(prop.approach,at),layoutRect(other.footprint,other.p),.10f))return false;
        if(!other.approach.Empty()&&VillageLayout::Overlap(area,layoutRect(other.approach,other.p),.10f))return false;
    }
    prop.p=at;prop.placed=true;return true;
}
void planStructures(){
    auto add=[&](const char* name,V p,int asset,float scale,int facing=0,bool plaza=false,bool street=false){
        Structure prototype(name,p,asset,scale,facing);
        if(nearestPlacement(p,[&](V at){return placeStructure(prototype,at,plaza,street);},6.f))structures.push_back(prototype);
        else std::cerr<<"No free site for "<<name<<'\n';
    };
    add("MemoryFountain",{18,18},35,2.8f,0,true,true);
    add("VillageWell",Well,17,1.9f,0,true);
    add("AncientArch",{26,7.8f},18,1.85f,0,true,true);
    add("AncientMoonAltar",{26,11.2f},30,1.6f);
    add("VillageGate",{18,8.2f},28,2.7f,0,true,true);
    add("GardenPavilion",{10,23},23,1.7f);
    add("MoonShrine",{25,13},30,1.55f);
    add("SouthFountain",{19,28},22,1.85f);
    add("WestMarket",{9,18},34,1.7f,1);
    add("SquareMarket",{21.7f,20.4f},19,1.65f,3,true);
    add("SouthMarket",{17,28},19,1.6f,1);
    add("WestWindmill",{-20,22},26,1.8f,1);
    add("OuterStorage",{-12,30},31,1.65f);
    add("GardenPavilion",{4,54},23,1.65f);
    add("GardenFountain",{20,62},22,1.8f);
    add("OuterMarket",{-28,46},19,1.65f,2);
    add("ForestShrine",{-20,66},30,1.6f);
    add("NoticeBoard",{19.2f,21.0f},25,1.55f,0,true);
    add("TradersCart",{20.8f,12.0f},24,1.55f,1);
    add("VillageStorage",{12,20},31,1.45f,1);
    add("BlacksmithForge",{22,12.4f},33,1.8f,1);
    add("HerbalistGarden",{9.2f,19.5f},27,1.6f,1);
    add("TownBookstall",{13.6f,21.0f},19,1.5f,1,true);
    add("TownFruitstall",{22.8f,20.3f},19,1.5f,3,true);
    add("TownCaravan",{22.8f,14.3f},24,1.5f,2,true);
    add("SquareNoticeBoard",{14,22.4f},25,1.4f,1,true);
    for(auto p:{V{15,19},V{17,22},V{21,18},V{23,19},V{18,25},V{10,22}})add("ParkBench",p,20,1.3f,0,true);
    for(auto p:{V{16.4f,15.8f},V{20.8f,18},V{15.3f,20.7f},V{19.8f,22},V{18.9f,12},V{17.0f,8.3f},V{23.2f,18.2f},V{24,11.0f},V{10,22},V{11,17},V{-24,41},V{9,55}})
        add("StreetLantern",p,21,1.3f,0,true);
    int index=0;for(auto& b:buildings){if(index++>=16)break;V at=b.door;at.x+=b.facing%2==0?1.0f:0;at.y+=b.facing%2?1.0f:0;
        add("DoorstepFlowers",at,27,1.15f,b.facing,true);}
    for(auto p:{V{13,22.8f},V{22,13},V{24,11.8f},V{-29,45},V{3,55}})add("GardenFence",p,29,1.6f,0,true);
}
bool blocked(V p) {
    Performance::Profiler::Get().Count("collision.village_queries");
    if(dist(p,OpenWorld::VillageLocal(RoomOrigin))<20)return roomBlocked(p);
    V layout=OpenWorld::ContractVillage(p);
    if(p.x>=17.f&&p.x<=36.f&&p.y>=4.2f&&p.y<=6.8f)return false;
    if(layout.x<MapMinX+.5f||layout.y<.5f||layout.x>35.5f||layout.y>MapSize-.5f||lake(layout))return true;
    for(const auto& b:buildings)if(VillageLayout::Contains(b.footprint.Translated(b.p),p))return true;
    for(const auto& prop:structures)for(auto collider:prop.colliders)if(VillageLayout::Contains(collider.Translated(prop.p),p))return true;
    for(const auto& t:trees) if(dist(p,t.p)<.42f) return true;
    for(const auto& t:pillars)if(VillageLayout::Contains(t.footprint.Translated(t.p),p))return true;
    return false;
}
void reset() {
    PERF_SCOPE("village.reset");if(renderer)renderer->ClearStaticGeometry();
    Story::Get().Reset();player={18,22.3f};walk=0;moving=false;villagePaused=false;
    inMayorHouse=false;mayorRoom.visible=false;
    std::fill(keys,keys+256,false);
    structures.clear();buildStreetNetwork();
    buildings={{{14,15},{.52f,.22f,.19f,1}},{{20,14},{.29f,.38f,.43f,1}},
        {{14,21},{.45f,.24f,.32f,1}},{{22,17},{.48f,.29f,.17f,1}},
        {{20,23},{.28f,.38f,.34f,1}},{{16,24},{.52f,.24f,.19f,1}},
        {{12,17},{.27f,.34f,.43f,1}},{{24,15},{.46f,.26f,.24f,1}},{{15,12},{.35f,.37f,.39f,1}}};
    people={
        {L"마라 촌장",{17,16},{.47f,.35f,.54f,1},{L"왔구나. 저녁 종을 울려야 하는데 약초가 모자라네. 잠깐 도와주겠니?",L"숲 입구, 호숫가, 옛 예배당에 하나씩 있단다. 세 포기면 충분해.",L"수고했다. …아니, 방금 누구와 함께 온 것 같아서."},0},
        {L"어부 토벤",{23,19},{.23f,.46f,.54f,1},{L"오늘은 빈 그물만 세 번 건졌어. 물고기들도 종소리를 기다리나 봐.",L"호숫가 얕은 돌밭을 찾아봐. 푸른 꽃이 하나 보일 거야.",L"물이 잠잠해졌네. 내일은 배를 띄울 수 있겠어."},0},
        {L"빵집 주인 일제",{13,19},{.72f,.46f,.29f,1},{L"막 구운 빵 냄새가 나지? 늘 하나씩 남는데, 오늘도 손이 먼저 움직였네.",L"돌아오는 길에 들러. 따뜻한 걸로 남겨 둘게.",L"빵 하나를 따로 뒀는데… 누구 몫이었더라?"},0},
        {L"경비병 렌",{19,15.5f},{.35f,.41f,.47f,1},{L"북쪽 길은 열려 있어. 무너진 돌담에는 가까이 가지 마.",L"예배당은 북쪽 갈림길에서 동쪽으로. 기둥 사이로 들어가면 돼.",L"출입 장부가 한 장 비었군. 아침에는 분명 적어 뒀는데."},0},
        {L"니아",{18,21},{.77f,.43f,.49f,1},{L"우리 집 식탁에는 의자가 하나 더 있어. 아무도 거기 앉으면 안 된대.",L"약초 찾는 거야? 반짝이는 꽃이면 나도 봤어!",L"엄마가 의자는 원래 세 개였대. 내가 잘못 셌나?"},0},
        {L"약초꾼 오린",{11,18},{.31f,.53f,.35f,1},{L"푸른 꽃잎에 은빛 줄기가 있으면 달빛풀이지. 다른 풀과 헷갈리진 않을 거야.",L"뿌리는 남겨 두렴. 내년에도 꽃을 봐야 하니까.",L"손을 씻어도 향이 남을 거야. 하루쯤 지나면 괜찮아."},0},
        {L"직조공 셀라",{15,22},{.57f,.43f,.63f,1},{L"옷 안쪽에 이름을 수놓는 중이야. 잃어버려도 주인을 찾을 수 있게.",L"숲 입구에 내가 묶어 둔 붉은 천이 있어. 그쪽으로 가 봐.",L"이 옷의 주인이 누구였지? 이름까지 지워졌네."},0},
        {L"순례자 에다",{21,20},{.66f,.59f,.34f,1},{L"하룻밤 묵으려다 사흘째야. 이 마을, 이상하게 발길이 안 떨어져.",L"옛 예배당에는 이름을 새긴 돌이 있어. 누가 모두 긁어 놓았더군.",L"내일은 떠나려고. 내가 어디서 왔는지 아직 기억할 때."},0},
        {L"방앗간지기 돈",{19,24},{.48f,.43f,.34f,1},{L"밀가루 배달이 하나 남았어. 주소가 없어서 종일 들고 다니네.",L"광장으로 돌아오면 종부터 찾아. 해가 금방 넘어갈 거야.",L"배달은 다 끝났어. 빈 자루를 왜 들고 있었는지 모르겠군."},0},
        {L"도예가 주리",{13,15.8f},{.61f,.34f,.27f,1},{L"호수 진흙으로 빚으면 유약이 푸르게 나와. 다른 곳 흙으로는 안 돼.",L"옛 예배당 바닥도 같은 흙으로 구웠대. 지금은 이끼투성이지만.",L"가마 속 그릇이 하나 깨졌어. 종이 울릴 때였나."},0},
        {L"마구간지기 카데",{23,16.5f},{.39f,.46f,.34f,1},{L"말들이 북쪽 길만 보면 멈춰 서. 예전에는 잘 다녔는데.",L"돌아올 땐 광장 쪽으로 와. 북쪽 길을 따라가면 잔향의 숲이야.",L"말들이 이제 조용하네. 오늘은 푹 자겠어."},0},
        {L"정원사 미라",{16,25.5f},{.43f,.57f,.35f,1},{L"누가 화단에 발자국을 남겼어. 아이들한테 물어도 아니래.",L"달빛풀은 밟아도 다시 일어나더라. 그래도 조심히 다뤄 줘.",L"발자국이 없어졌네. 비도 안 왔는데."},0},
        {L"나룻배꾼 보라",{21,24},{.25f,.43f,.51f,1},{L"나루는 문 닫았어. 돌아오는 배가 없어서 말이야.",L"호수는 돌아서 가. 얕아 보여도 바닥이 갑자기 꺼져.",L"배를 기다렸다고? 나는 오늘 하루 종일 그물을 손봤는데."},0},
        {L"이야기꾼 유나",{16.7f,20.5f},{.64f,.32f,.36f,1},{L"옛날에는 저 종을 두 사람이 함께 울렸대. 혼자서는 너무 무거웠거든.",L"어느 날부터 혼자 울릴 수 있게 됐지. 그 뒤 이야기는 아무도 몰라.",L"종은 원래 한 사람이 울리는 거야. 내가 다른 말을 했니?"},0},
        {L"북문지기 하네",{18,11.5f},{.35f,.42f,.44f,1},{L"예배당에 간다면 낮에 다녀와. 밤에는 돌계단이 잘 안 보여.",L"입구의 무너진 기둥만 피하면 돼. 안쪽은 아직 걸을 만해.",L"예배당 쪽에서 불빛을 봤어. 네가 켜 두고 온 건가?"},0},
        {L"숲지기 소리",{10,13},{.26f,.47f,.32f,1},{L"올해는 안개가 낮게 깔리네. 길 가장자리만 보고 걸어.",L"붉은 천 옆에 달빛풀이 있어. 뿌리까지 뽑지는 말고.",L"숲이 갑자기 조용해졌어. 늘 듣던 소리가 하나 빠진 것 같아."},0},
        {L"조사자 이벤",{27.8f,11},{.46f,.40f,.34f,1},{L"묘비인 줄 알았는데 마을 사람들 이름이 새겨져 있어. 살아 있는 사람들 말이야.",L"돌에 난 자국을 봐. 오래된 상처 위에 새로 긁은 흔적이 있어.",L"내 수첩에도 빈 줄이 생겼어. 잉크가 번진 건 아닌데."},0},
        {L"호숫가 노인 가란",{29,29},{.49f,.47f,.41f,1},{L"저녁 종이 울리면 모두 집으로 돌아가지. 늘 한 사람만 빼고.",L"누가 남았는지는 묻지 말게. 대답할 수 있는 사람이 없어.",L"또 저녁이 왔구먼. 자네는 집으로 돌아가게."},0},
        {L"대장장이 브람",{21.4f,12.4f},{.50f,.31f,.22f,1},{L"숲에 가려면 검부터 챙겨. 수련검과 달빛강철검을 팔고 있네.",L"무기는 대장간에서 구입할 수 있어. 손에 맞는 걸 골라 보게.",L"잊힌 이름을 칼날 안쪽에 새겨 두겠네."},0}
    };
    herbs={{{10.8f,12.2f},false},{{23,20.2f},false},{{26,9},false}};
    pillars={{{24.2f,8.6f},85},{{27.8f,8.6f},70},{{24.2f,10.5f},58},{{27.8f,10.5f},76},{{26,6.8f},32}};
    // Dense outer districts with streets kept free for walking.
    for(int x=-29;x<33;x+=8)for(int y=11;y<69;y+=8){
        V p={std::floor(x/8.f)*8+4,std::floor(y/8.f)*8+4};int facing=int(buildings.size())%4;
        p.x+=facing==1?1.2f:facing==3?-1.2f:0;p.y+=facing==0?1.2f:facing==2?-1.2f:0;
        if(p.x>7&&p.y<34)continue;
        if(lake(p)||ruin(p)||road(p))continue;
        buildings.push_back({p,{.25f+.02f*((x+32)%3),.37f,.43f,1}});
    }
    // Reserve the civic manor before fitting ordinary cottages around it.
    Structure prototype("MayorHouse",{12.7f,26.5f},36,ManorSize,1);
    if(!nearestPlacement(prototype.p,[&](V p){return placeStructure(prototype,p,false,false);},5.f))throw std::runtime_error("No accessible mayor manor plot");
    structures.push_back(prototype);
    auto doorOffset=Renderer::EnvironmentOffset({0,-3.35f},ManorSize,prototype.yaw);
    V manorDoor{prototype.p.x+doorOffset.x/OpenWorld::VillageScale,prototype.p.y+doorOffset.y/OpenWorld::VillageScale};
    manorRoadTarget=villageStreets.Nearest(manorDoor);villageStreets.Add(manorDoor,manorRoadTarget,.65f);
    planHouses();planStructures();
    for(auto& b:buildings)b.SetBounds(renderer->EnvironmentScreenBounds(b.style,2.45f,b.yaw));
    for(auto& prop:structures)prop.SetBounds(renderer->EnvironmentScreenBounds(prop.asset,prop.size,prop.yaw));
    trees.clear();
    for(int x=MapMinX+2;x<MapMaxX-1;x+=2) for(int y=2;y<MapSize-1;y+=2) {
        V p={x+.35f*std::sin(float(y*7)),y+.35f*std::cos(float(x*5))};
        if((x<12||y<7||x>31||y>31)&&!road(p)&&!villageStreets.Occupied({p.x-.3f,p.y-.3f,p.x+.3f,p.y+.3f},false,0)&&!lake(p)&&!ruin(p)) {
            bool clear=true;
            for(auto& prop:structures)if(VillageLayout::Circle(layoutRect(prop.footprint,prop.p),p,.70f))clear=false;
            for(auto& prop:structures)if(!prop.approach.Empty()&&VillageLayout::Circle(layoutRect(prop.approach,prop.p),p,.5f))clear=false;
            for(const auto& b:buildings)if(VillageLayout::Circle(layoutRect(b.footprint,b.p),p,.70f)||VillageLayout::SegmentHits({p.x-.5f,p.y-.5f,p.x+.5f,p.y+.5f},b.door,b.road,.30f))clear=false;
            for(const auto& h:herbs) if(dist(p,h.p)<1.3f) clear=false;
            for(const auto& n:people) if(dist(p,n.p)<1.3f) clear=false;
            if(clear) trees.push_back({p,.85f+float((x+y)%5)*.1f});
        }
    }
    auto* decor=villageWorld.Parent()?&villageWorld:nullptr;
    if(decor){
        Actor* old=nullptr;for(auto& child:decor->Children())if(child->name=="VillageDetails")old=child.get();
        if(old)decor->Remove(*old);
        auto details=std::make_shared<Actor>("VillageDetails");decor->Add(details);
        for(int x=MapMinX+1;x<MapMaxX-1;x+=3)for(int y=2;y<MapSize-1;y+=3){
            V p={x+.35f,y+.25f};if(road(p)||villageStreets.Occupied({p.x-.2f,p.y-.2f,p.x+.2f,p.y+.2f},false,0)||lake(p)||ruin(p))continue;
            bool free=true;for(auto& prop:structures)if(VillageLayout::Circle(layoutRect(prop.footprint,prop.p),p,.35f))free=false;
            for(auto& prop:structures)if(!prop.approach.Empty()&&VillageLayout::Circle(layoutRect(prop.approach,prop.p),p,.30f))free=false;
            for(auto& b:buildings)if(VillageLayout::Circle(layoutRect(b.footprint,b.p),p,.35f)||VillageLayout::SegmentHits({p.x-.2f,p.y-.2f,p.x+.2f,p.y+.2f},b.door,b.road,.30f))free=false;
            if(!free)continue;
            auto detail=std::make_shared<Actor>("ShrubsAndFlowers",OpenWorld::ExpandVillage(p));detail->SetBounds({-45,-25,45,55});
            detail->onDraw=[x,y](Actor& a,const ActorDrawContext&){auto v=screen(a.WorldPosition());
                renderer->DrawEnvironment((x+y)%2==0?12:11,v.x,v.y,(x+y)%2==0?.75f:1.f);
            };details->Add(detail);
        }
        // Cobblestones in the plaza use the same rounded 3D stones as the reference tile.
        for(int x=15;x<=20;++x)for(int y=16;y<=21;++y){
            V p={x+.5f,y+.5f};if(dist(p,{18,18})>2.3f)continue;
            auto path=std::make_shared<Actor>("CeramicCobblestones",OpenWorld::ExpandVillage(p));
            path->layer=ActorLayer::Ground;path->SetBounds({-130,-75,130,100});
            path->onDraw=[](Actor& a,const ActorDrawContext&){auto v=screen(a.WorldPosition());renderer->DrawEnvironment(13,v.x,v.y,1.65f);};
            details->Add(path);
        }
    }
    for(auto& b:buildings)b.p=OpenWorld::ExpandVillage(b.p);
    for(auto& n:people)n.p=OpenWorld::ExpandVillage(n.p);
    for(auto& t:trees)t.p=OpenWorld::ExpandVillage(t.p);
    for(auto& h:herbs)h.p=OpenWorld::ExpandVillage(h.p);
    for(auto& p:pillars){p.p=OpenWorld::ExpandVillage(p.p);p.footprint=renderer->EnvironmentFootprint(32,p.height/55.f,-.78539816f);p.SetBounds(renderer->EnvironmentScreenBounds(32,p.height/55.f,-.78539816f));}
    for(auto& prop:structures)prop.p=OpenWorld::ExpandVillage(prop.p);
    auto clearPosition=[](V point){
        auto free=[](V p){for(auto r:{V{0,0},V{.55f,0},V{-.55f,0},V{0,.55f},V{0,-.55f},V{.4f,.4f},V{-.4f,-.4f},V{.4f,-.4f},V{-.4f,.4f}})if(blocked({p.x+r.x,p.y+r.y}))return false;return true;};
        if(free(point))return point;
        for(float radius=.4f;radius<5;radius+=.4f)for(int i=0;i<16;++i){
            float angle=i*6.2831853f/16;V candidate={point.x+std::cos(angle)*radius,point.y+std::sin(angle)*radius};
            if(free(candidate))return candidate;
        }
        throw std::runtime_error("Village object has no accessible position");
    };
    for(auto& prop:structures){int merchant=prop.name=="BlacksmithForge"?Story::Smith:prop.name=="WestMarket"?Story::Orin:-1;
        if(merchant>=0){auto front=Renderer::EnvironmentOffset({0,-2.4f},prop.size,prop.yaw);people[merchant].p={prop.p.x+front.x,prop.p.y+front.y};}}
    for(auto& n:people)n.p=clearPosition(n.p);
    people[Story::Mara].p=localRoomPoint({-1.4f,2.0f});people[Story::Mara].visible=false;
    for(auto& h:herbs)h.p=clearPosition(h.p);
    auto& story=Story::Get();
    for(size_t i=0;i<people.size();++i)story.npc[i]=people[i].WorldPosition();
    for(int i=0;i<3;++i)story.herbPoints[i]=herbs[i].WorldPosition();
    for(auto& n:story.nodes)if(n.p.x<0){auto local=clearPosition(OpenWorld::VillageLocal(n.p));n.p={local.x+OpenWorld::VillageOffset,local.y};}
    auto segmentFree=[](V a,V b){int count=std::max(1,int(dist(a,b)*8));for(int i=0;i<=count;++i){float t=float(i)/count;V p{a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t};
        for(auto r:{V{.18f,0},V{-.18f,0},V{0,.18f},V{0,-.18f}})if(blocked({p.x+r.x,p.y+r.y}))return false;}return true;};
    for(size_t id=0;id<people.size();++id){auto& n=people[id];n.home=n.p;n.route.clear();n.stops.clear();n.waypoint=0;n.pause=.2f*float(id%4);n.steps=0;n.yaw=0;n.strolling=false;
        if(id==Story::Mara||id==Story::Smith||id==Story::Orin)continue;
        // Search walkable streets instead of pacing within a tiny circle at spawn.
        constexpr int side=41,center=20,total=side*side;constexpr float spacing=.5f;
        std::vector<int> parent(total,-1);std::queue<int> pending;int start=center*side+center;parent[start]=start;pending.push(start);
        auto point=[&](int cell){return V{n.home.x+(cell%side-center)*spacing,n.home.y+(cell/side-center)*spacing};};
        while(!pending.empty()){int cell=pending.front();pending.pop();for(auto d:{V{1,0},V{0,1},V{-1,0},V{0,-1}}){int x=cell%side+int(d.x),y=cell/side+int(d.y);
            if(x<0||x>=side||y<0||y>=side)continue;int next=y*side+x;if(parent[next]>=0||!segmentFree(point(cell),point(next)))continue;parent[next]=cell;pending.push(next);}}
        for(int branch=0;branch<2;++branch){int best=-1;float score=-1e9f,angle=float(id)*1.9f+branch*3.14159f;
            for(int cell=0;cell<total;++cell)if(parent[cell]>=0){V p=point(cell);float reach=dist(p,n.home);if(reach<3||reach>8.5f)continue;
                auto layout=OpenWorld::ContractVillage(p);float value=reach+2.f*((p.x-n.home.x)*std::cos(angle)+(p.y-n.home.y)*std::sin(angle))/reach;
                if(road(layout))value+=2;if(value>score){score=value;best=cell;}}
            if(best<0)continue;std::vector<V> leg;for(int cell=best;cell!=start;cell=parent[cell])leg.push_back(point(cell));
            for(auto it=leg.rbegin();it!=leg.rend();++it)n.route.push_back(*it);n.stops.insert(n.route.size()-1);
            for(size_t i=1;i<leg.size();++i)n.route.push_back(leg[i]);n.route.push_back(n.home);n.stops.insert(n.route.size()-1);
        }
        if(n.route.empty())throw std::runtime_error("NPC has no walkable street route");
    }
    player=OpenWorld::ExpandVillage({18,22.3f});
    camera=iso(player); camera.y-=20;
    say(L"마라 촌장은 광장 서쪽의 큰 저택 안에 있습니다. 노란 표시를 따라 현관에서 E를 누르세요.");
}
int nearPerson() {
    int best=-1; float d=1.2f;
    for(int i=0;i<(int)people.size();++i) if((i==Story::Mara)==inMayorHouse&&dist(player,people[i].p)<d) {d=dist(player,people[i].p);best=i;}
    return best;
}
int nearHerb() {for(int i=0;i<(int)herbs.size();++i)if(!herbs[i].picked&&dist(player,herbs[i].p)<1.1f)return i;return -1;}
void interact() {
    PERF_SCOPE("village.interact");
    int h=nearHerb(), n=nearPerson();
    if(stage==1&&h>=0){herbs[h].picked=true;Story::Get().herbTaken[h]=true;++collected;if(collected==3)stage=2;say(collected==3?L"세 포기를 모두 모았습니다. 광장의 종으로 돌아가세요.":L"달빛풀을 조심스럽게 꺾었습니다. 손에 풀 향기가 남습니다.");}
    else if(stage==2&&dist(player,OpenWorld::ExpandVillage(Bell))<1.2f) {Story::Get().RingBell();}
    else if(n>=0) {
        Person& p=people[n];
        p.talkingUntil=timeNow+Story::DialogueDuration;
        ++p.talks;
        if(Story::Get().Talk(n))return;
        int line=stage>=3?2:(stage==0?0:1);
        if((p.talks-1)%2&&stage<3) line=1-line;
        say(std::wstring(p.name)+L"\n"+p.lines[line]);
        if(n==0&&stage==0)stage=1;
    } else if(dist(player,OpenWorld::ExpandVillage(Ruin))<2) say(L"이름이 지워진 기념비\n돌을 긁어낸 자리가 유난히 희다. 아직 돌가루가 남아 있다.");
    else if(dist(player,OpenWorld::ExpandVillage(Bell))<1.2f){auto end=Story::Get().World().mood;
        say(end==0?L"종의 심장에 금이 갔다. 이제 누구의 이름으로도 울리지 않는다.":end==2?L"수호자가 떠난 종에는 잊힌 이름만 남았다. 더는 기억을 빼앗지 않는다.":end==3?L"종 아래에 매일 함께 읽을 이름들이 걸렸다. 누구도 혼자 사라지지 않는다.":L"매일의 작은 종과 축제의 큰 종. 달빛풀의 향이 안쪽에 남아 있다.");}
}
void shadow(V p,float radius,float tall) {
    V s=screen(p);
    renderer->DrawShadow(s.x,s.y,radius,tall*.65f);
}
void box(V p,float w,float d,float h,C c) {
    V s=screen(p);
    renderer->SetMaterial(1);
    renderer->DrawSolidQuad(s.x-w/2,s.y,s.x,s.y-d/2,s.x,s.y-d/2+h,s.x-w/2,s.y+h,c.r*.48f,c.g*.48f,c.b*.48f,c.a);
    renderer->DrawSolidQuad(s.x,s.y-d/2,s.x+w/2,s.y,s.x+w/2,s.y+h,s.x,s.y-d/2+h,c.r,c.g,c.b,c.a);
    diamond({s.x,s.y+h},w,d,shade(c,1.1f));
    renderer->SetMaterial(0);
}
V groundScreen(V p){return screen(OpenWorld::ExpandVillage(p));}
void buildGround() {
    for(int material:{2,5,12}){
    renderer->SetMaterial(material);
    for(int x=MapMinX;x<MapMaxX;++x) for(int y=0;y<MapSize;++y) {
        V p={x+.5f,y+.5f};
        C c=ruin(p)?C{.43f,.46f,.41f,1}:C{.37f,.55f,.33f,1};
        if(x<12||y<7) c={.29f,.46f,.29f,1};
        bool gridRoad=(p.x<7||p.y>33)&&(std::abs(std::remainder(p.x,8.f))<.85f||std::abs(std::remainder(p.y,8.f))<.85f);
        bool paved=gridRoad||dist(p,{18,18})<5.3f;
        if((ruin(p)||paved?12:2)!=material)continue;
        if(paved)c={.44f,.50f,.53f,1};
        diamond(groundScreen(p),84.5f*OpenWorld::VillageScale,42.5f*OpenWorld::VillageScale,c);
    }
    }
    // Continuous Bezier ribbons share edges; the wider layers soften soil into grass.
    renderer->SetMaterial(12);
    for(int layer=3;layer>=0;--layer) {
        float halfWidth=.55f+layer*.025f;
        C soil={.48f,.53f,.55f,layer==0?1.f:.20f};
        for(const auto& c:paths) for(int i=0;i<64;++i) {
            float t=i/64.f, u=(i+1)/64.f;
            float roadWidth=c.a.y==5.5f?1.35f+layer*.015f:halfWidth;
            V a=curvePoint(c,t),b=curvePoint(c,u);
            V before=curvePoint(c,std::max(0.f,t-.005f)),after=curvePoint(c,std::min(1.f,t+.005f));
            V nextBefore=curvePoint(c,std::max(0.f,u-.005f)),nextAfter=curvePoint(c,std::min(1.f,u+.005f));
            float len=std::max(.001f,dist(before,after)),nextLen=std::max(.001f,dist(nextBefore,nextAfter));
            V n={-(after.y-before.y)/len*roadWidth,(after.x-before.x)/len*roadWidth};
            V m={-(nextAfter.y-nextBefore.y)/nextLen*roadWidth,(nextAfter.x-nextBefore.x)/nextLen*roadWidth};
            V q0=groundScreen({a.x+n.x,a.y+n.y}),q1=groundScreen({a.x-n.x,a.y-n.y});
            V q2=groundScreen({b.x-m.x,b.y-m.y}),q3=groundScreen({b.x+m.x,b.y+m.y});
            renderer->DrawSolidQuad(q0.x,q0.y,q1.x,q1.y,q2.x,q2.y,q3.x,q3.y,soil.r,soil.g,soil.b,soil.a);
        }
        for(int i=0;i<96;++i) {
            float a=i*6.2831853f/96,b=(i+1)*6.2831853f/96,r=4.15f+layer*.08f;
            tri(groundScreen({18,18}),groundScreen({18+r*std::cos(a),18+r*std::sin(a)}),groundScreen({18+r*std::cos(b),18+r*std::sin(b)}),soil);
        }
    }
    renderer->SetMaterial(0);
    // Each front door has its own short path to the nearest public road.
    renderer->SetMaterial(12);
    for(auto& house:buildings){
        V start=OpenWorld::ContractVillage(house.p),offset=Renderer::EnvironmentOffset({0,-1.48f},2.45f,house.yaw);
        start.x+=offset.x/OpenWorld::VillageScale;start.y+=offset.y/OpenWorld::VillageScale;V end=house.road;
        float dx=end.x-start.x,dy=end.y-start.y,len=std::max(.001f,std::hypot(dx,dy));V n{-dy/len*.29f,dx/len*.29f};
        auto a=groundScreen({start.x+n.x,start.y+n.y}),b=groundScreen({start.x-n.x,start.y-n.y}),c=groundScreen({end.x-n.x,end.y-n.y}),d=groundScreen({end.x+n.x,end.y+n.y});
        renderer->DrawSolidQuad(a.x,a.y,b.x,b.y,c.x,c.y,d.x,d.y,.59f,.49f,.34f,1);
    }
    if(auto* home=manor()){
        V start=OpenWorld::ContractVillage(mayorDoorLocal()),end=manorRoadTarget;
        float dx=end.x-start.x,dy=end.y-start.y,len=std::max(.001f,std::hypot(dx,dy));V n{-dy/len*.52f,dx/len*.52f};
        auto a=groundScreen({start.x+n.x,start.y+n.y}),b=groundScreen({start.x-n.x,start.y-n.y}),c=groundScreen({end.x-n.x,end.y-n.y}),d=groundScreen({end.x+n.x,end.y+n.y});
        renderer->DrawSolidQuad(a.x,a.y,b.x,b.y,c.x,c.y,d.x,d.y,.54f,.57f,.54f,1);
    }
    renderer->SetMaterial(0);
    // A continuous projected shoreline avoids a staircase of water tiles.
    const int segments=128;
    V center=groundScreen(Lake);
    for(int i=0;i<segments;++i) {
        float a=i*6.2831853f/segments,b=(i+1)*6.2831853f/segments;
        V pa=groundScreen({Lake.x+6.05f*std::cos(a),Lake.y+4.75f*std::sin(a)});
        V pb=groundScreen({Lake.x+6.05f*std::cos(b),Lake.y+4.75f*std::sin(b)});
        tri(center,pa,pb,{.33f,.68f,.72f,1});
    }
    renderer->SetMaterial(3);
    for(int i=0;i<segments;++i) {
        float a=i*6.2831853f/segments,b=(i+1)*6.2831853f/segments;
        tri(center,groundScreen({Lake.x+5.8f*std::cos(a),Lake.y+4.5f*std::sin(a)}),groundScreen({Lake.x+5.8f*std::cos(b),Lake.y+4.5f*std::sin(b)}),{.16f,.44f,.51f,1});
    }
    renderer->SetMaterial(0);

}
struct CameraOriginScope {
    V previous;
    CameraOriginScope():previous(camera){camera={};}
    ~CameraOriginScope(){camera=previous;}
};
void ground(){
    V offset=iso({OpenWorld::VillageOffset,0});
    renderer->DrawStaticGeometry("village_ground",offset.x-camera.x,offset.y-camera.y,[]{CameraOriginScope origin;buildGround();});
}
void buildHouse(const Building& b) {
    V s=screen(b.p);
    // Raised stone foundation and doorstep establish real wall thickness.
    box(b.p,112,62,12,{.45f,.46f,.40f,1});
    box(b.p,94,47,76,{.69f,.67f,.54f,1});
    box({b.p.x+.65f,b.p.y-.05f},31,24,8,{.63f,.62f,.51f,1});
    // Gables and two distinct roof slopes share the wall footprint.
    renderer->SetMaterial(1);
    tri({s.x,s.y+40},{s.x+55,s.y+68},{s.x+27.5f,s.y+104},{.65f,.66f,.59f,1});
    renderer->SetMaterial(4);
    renderer->DrawSolidQuad(s.x-55,s.y+68,s.x,s.y+40,s.x+27.5f,s.y+104,s.x-27.5f,s.y+132,
        b.roof.r*.46f,b.roof.g*.46f,b.roof.b*.46f,1);
    renderer->DrawSolidQuad(s.x-27.5f,s.y+132,s.x+27.5f,s.y+104,s.x+55,s.y+68,s.x,s.y+96,
        b.roof.r*1.38f,b.roof.g*1.38f,b.roof.b*1.38f,1);
    renderer->SetMaterial(0);
    auto beam=[&](V a,V d,float thickness,C c) {
        float len=std::max(.01f,dist(a,d));
        V n={-(d.y-a.y)*thickness/len,(d.x-a.x)*thickness/len};
        renderer->DrawSolidQuad(a.x+n.x,a.y+n.y,d.x+n.x,d.y+n.y,d.x-n.x,d.y-n.y,a.x-n.x,a.y-n.y,c.r,c.g,c.b,c.a);
    };
    // Deep eaves, ridgeline tiles and a small projecting dormer.
    beam({s.x-55,s.y+68},{s.x,s.y+40},5,{.12f,.16f,.17f,1});
    beam({s.x,s.y+40},{s.x+55,s.y+68},5,{.16f,.20f,.21f,1});
    for(int i=0;i<12;++i){float t=i/12.f;
        V p={s.x-27.5f+55*t,s.y+132-28*t};
        ellipse(p.x,p.y+1,4.5f,3.2f,shade(b.roof,1.55f));
    }
    renderer->DrawSolidQuad(s.x+4,s.y+80,s.x+25,s.y+90,s.x+25,s.y+115,s.x+4,s.y+105,.56f,.58f,.53f,1);
    tri({s.x-1,s.y+105},{s.x+15,s.y+128},{s.x+31,s.y+116},shade(b.roof,1.3f));
    renderer->DrawSolidQuad(s.x+9,s.y+86,s.x+20,s.y+91,s.x+20,s.y+107,s.x+9,s.y+102,.10f,.17f,.20f,1);
    beam({s.x+14,s.y+89},{s.x+14,s.y+104},1,{.74f,.68f,.49f,1});
    C timber={.27f,.29f,.25f,1};
    beam({s.x-48,s.y},{s.x-48,s.y+63},2,timber);
    beam({s.x,s.y-23},{s.x,s.y+40},2.5f,timber);
    beam({s.x+47,s.y},{s.x+47,s.y+62},2,timber);
    beam({s.x,s.y+12},{s.x+47,s.y+35},1.6f,timber);
    beam({s.x-47,s.y+29},{s.x,s.y+6},1.6f,timber);
    beam({s.x-27.5f,s.y+132},{s.x+27.5f,s.y+104},2.5f,shade(b.roof,1.28f));
    beam({s.x,s.y+40},{s.x+27.5f,s.y+104},2,timber);
    beam({s.x+27.5f,s.y+104},{s.x+55,s.y+68},2,timber);
    // Recessed openings follow the slant of their respective walls.
    renderer->DrawSolidQuad(s.x+9,s.y-19,s.x+25,s.y-11,s.x+25,s.y+24,s.x+9,s.y+16,.20f,.23f,.21f,1);
    for(int i=0;i<3;++i) beam({s.x+12+i*5.f,s.y-15+i*2.5f},{s.x+12+i*5.f,s.y+15+i*2.5f},.5f,{.40f,.38f,.29f,1});
    ellipse(s.x+22,s.y+4,1.4f,1.4f,{.86f,.70f,.34f,1});
    renderer->DrawSolidQuad(s.x-38,s.y+14,s.x-15,s.y+3,s.x-15,s.y+27,s.x-38,s.y+38,.20f,.26f,.27f,1);
    renderer->DrawSolidQuad(s.x-34,s.y+16,s.x-19,s.y+9,s.x-19,s.y+25,s.x-34,s.y+32,.83f,.73f,.48f,1);
    beam({s.x-26,s.y+12},{s.x-26,s.y+29},1,timber);
    beam({s.x-34,s.y+24},{s.x-19,s.y+17},1,timber);
    for(int i=0;i<3;++i) {
        ellipse(s.x-35+i*8,s.y+10-i*3,4,4,{.33f,.48f,.32f,1});
        ellipse(s.x-35+i*8,s.y+13-i*3,2.5f,2.5f,{.77f,.45f,.53f,1});
    }
    // Masonry corners, lantern, stacked goods and layered chimney.
    for(int row=0;row<6;++row){
        rect(s.x-45,s.y+8+row*9,10,7,{.66f,.64f,.53f,1});
        rect(s.x+43,s.y+8+row*9,8,7,{.79f,.76f,.62f,1});
    }
    rect(s.x+31,s.y+29,3,18,{.12f,.13f,.12f,1});
    rect(s.x+31,s.y+25,8,11,{.95f,.66f,.24f,1});
    box({b.p.x-.65f,b.p.y+.75f},21,15,21,{.48f,.32f,.17f,1});
    box({b.p.x-.95f,b.p.y+.45f},18,13,14,{.58f,.40f,.22f,1});
    rect(s.x-10,s.y+111,12,30,{.49f,.51f,.47f,1});
    rect(s.x-10,s.y+128,17,4,{.60f,.62f,.56f,1});
}
void house(const Building& b){
    V s=screen(b.p);
    renderer->DrawHouse(s.x,s.y,2.45f,b.style,b.yaw);
}
void tree(const Tree& t){
    auto v=screen(t.p);int species=std::abs(int(t.p.x*3+t.p.y))%3;
    FirstLevel::DrawDecoration(*renderer,species?49+species:16,v.x,v.y,t.size);
}
void character(V p,C coat,int id,bool hero=false) {
    V at=screen(p);
    int kind=hero?0:(id==0||id==17)?1:(id==5||id==15)?2:(id==3||id==14)?3:4;
    float yaw=hero?0.f:(id%3-1)*.23f;
    int variant=kind==4?id%8:-1;
    renderer->DrawCharacter(kind,at.x,at.y,id==4?.87f:1.06f,yaw,walk,hero&&moving?1.f:0.f,0.f,false,variant);
}
void drawHerb(const Herb& h) {
    if(h.picked||Story::Get().World().dormantFlowers)return;V s=screen(h.p);float bob=std::sin(timeNow*2.5f)*2;
    renderer->DrawGlow(s.x,s.y+14*HerbSize,30*HerbSize,.40f,.82f,1,.20f);
    rect(s.x,s.y+8*HerbSize,2*HerbSize,16*HerbSize,{.30f,.61f,.39f,1});
    ellipse(s.x-6*HerbSize,s.y+8*HerbSize,7*HerbSize,3*HerbSize,{.35f,.70f,.48f,1});
    ellipse(s.x+5*HerbSize,s.y+12*HerbSize,7*HerbSize,3*HerbSize,{.44f,.79f,.54f,1});
    for(int i=0;i<5;++i){float a=i*1.2566f;ellipse(s.x+std::cos(a)*5*HerbSize,s.y+(18+bob+std::sin(a)*4)*HerbSize,4*HerbSize,4*HerbSize,{.68f,.91f,1,1});}
    ellipse(s.x,s.y+(18+bob)*HerbSize,2.2f*HerbSize,2.2f*HerbSize,{.97f,.85f,.50f,1});
}
std::wstring wrap(const std::wstring& s,int columns) {
    std::wstring out;float n=0,limit=columns*12.f;
    for(wchar_t ch:s) {
        if(ch==L'\n') {out+=ch;n=0;continue;}
        float size=renderer->TextAdvance(ch);
        if(n+size>limit&&n>0) {out+=L'\n';n=0;}
        out+=ch;n+=size;
    }
    return out;
}
void hud(bool showMessage=true) {
    if(showMessage&&messageTime>0)GameUI::Toast(*renderer,width,height,message);
    int n=nearPerson();
    std::wstring prompt=stage==1&&nearHerb()>=0?L"달빛풀 줍기":n>=0?std::wstring(L"대화: ")+people[n].name:dist(player,OpenWorld::ExpandVillage(Bell))<1.2f?L"종 살펴보기":dist(player,OpenWorld::ExpandVillage(Ruin))<2?L"기념비 조사":L"";
    V world{player.x+OpenWorld::VillageOffset,player.y};int node=Story::Get().Nearby(world);
    if(node>=0)prompt=Story::Get().phase==Story::Finished?L"기억의 분수 · 결말 다시 보기":Story::Get().nodes[node].name+L" 조사·채집";
    if(!inMayorHouse&&dist(player,mayorDoorLocal())<1.65f)prompt=L"촌장님 집 들어가기";
    if(inMayorHouse&&dist(world,roomPoint({2.6f,-3.82f}))<1.5f)prompt=L"촌장님 집 나가기";
    if(!prompt.empty())GameUI::Prompt(*renderer,width,height,prompt);
}
void updateVillage(float dt) {
    PERF_SCOPE("village.player_update");
    float sx=float(keys['d'])-float(keys['a']),sy=float(keys['w'])-float(keys['s']);
    V v={sx-sy,-sx-sy};float len=std::hypot(v.x,v.y);V old=player;
    if(villagePlayer.IsEnabled()&&len>0) {v.x/=len;v.y/=len;V p={player.x+v.x*3.8f*dt,player.y};if(!blocked(p))player=p;p={player.x,player.y+v.y*3.8f*dt};if(!blocked(p))player=p;facing={sx,sy};}
    moving=dist(old,player)>.0001f;if(moving)walk+=dt*10;
    camera=iso(villagePlayer.WorldPosition());camera.y-=20;
    for(size_t id=0;id<people.size();++id){auto& n=people[id];n.strolling=false;
        if(!villagePaused&&!n.route.empty()&&timeNow>=n.talkingUntil&&dist(n.p,player)>1.15f){
            n.pause-=dt;if(n.pause<=0){auto target=n.route[n.waypoint];float d=dist(n.p,target);
                if(d<.035f){n.pause=n.stops.count(n.waypoint)?1.1f+float(id%3)*.4f:0;n.waypoint=(n.waypoint+1)%n.route.size();}
                else {float speed=(id==4?1.3f:id==3||id==14?1.5f:1.1f),step=std::min(d,speed*dt);V delta{(target.x-n.p.x)/d,(target.y-n.p.y)/d};
                    V next{n.p.x+delta.x*step,n.p.y+delta.y*step};
                    if(!blocked(next)){n.p=next;n.yaw=OpenWorld::FacingYaw(delta);n.steps+=step*8;n.strolling=true;}}
            }
        }
        Story::Get().npc[id]=n.WorldPosition();
    }
}
void configureVillage() {
    // This group is mounted in FirstLevel's graph; a root sibling never received updates.
    auto& controller=village.Create(villageWorld,"VillageController");
    controller.onUpdate=[](Actor&,float dt){updateVillage(dt);};
    auto& terrain=village.Create(villageWorld,"Terrain");terrain.layer=ActorLayer::Ground;terrain.drawOrder=-100;terrain.SetBounds({-13400,-4500,2000,3400});
    terrain.onDraw=[](Actor&,const ActorDrawContext&){if(!inMayorHouse)ground();};
    auto& ui=villageHud;ui.layer=ActorLayer::UI;ui.space=ActorSpace::Screen;
    ui.onDraw=[](Actor&,const ActorDrawContext&){hud();};
    buildings.configure=[](Building& b){b.style=int(buildings.size())%6;b.SetBounds({-300,-200,330,490});b.onShadow=[](Actor& a,const ActorDrawContext&){shadow(a.WorldPosition(),135,320);};b.onDraw=[](Actor& a,const ActorDrawContext&){Building view(static_cast<Building&>(a));view.p=a.WorldPosition();house(view);};};
    structures.configure=[](Structure& prop){prop.onShadow=[](Actor& a,const ActorDrawContext&){auto& p=static_cast<Structure&>(a);shadow(a.WorldPosition(),25*p.size,75*p.size);};
        if(prop.asset==18||prop.asset==23){auto floor=std::make_shared<Actor>("WalkableStructureFloor");floor->layer=ActorLayer::Ground;floor->SetBounds({-350,-180,350,180});
            floor->onDraw=[](Actor& a,const ActorDrawContext&){auto& p=static_cast<Structure&>(*a.Parent());auto v=screen(p.WorldPosition());renderer->DrawEnvironmentGround(p.asset,v.x,v.y,p.size,p.yaw);};prop.Add(floor);}
        prop.onDraw=[](Actor& a,const ActorDrawContext&){auto& p=static_cast<Structure&>(a);auto v=screen(a.WorldPosition());auto ending=Story::Get().World();bool seasonal=ending.mood==3&&p.asset==27&&std::abs(int(p.p.x*10+p.p.y*17))%3==0;renderer->DrawEnvironment(p.asset,v.x,v.y,p.size,p.yaw,seasonal);
            if(p.asset==36&&dist(player,mayorDoorLocal())>2.5f){auto door=mayorDoorLocal();door.x+=OpenWorld::VillageOffset;auto at=screen(door);GameUI::Canvas ink{*renderer,1,at.x,at.y};
                ink.panel(-86,88,172,34);ink.center(0,99,L"마라 촌장님의 집",.51f,GameUI::Gold);}
            if(p.asset==21)renderer->DrawGlow(v.x,v.y+2.88f*p.size*39*.8660254f,24*p.size,1,.74f,.34f,.24f);
            if(p.asset==30)renderer->DrawGlow(v.x,v.y+1.8f*p.size*39*.8660254f,25*p.size,.44f,.90f,1,.20f);
            if(p.asset==33){auto offset=Renderer::EnvironmentOffset({-.73f,-.12f},p.size,p.yaw);auto fire=screen({a.WorldPosition().x+offset.x,a.WorldPosition().y+offset.y});renderer->DrawGlow(fire.x,fire.y+28*p.size,38*p.size,1,.48f,.16f,.28f);}
        };};
    trees.configure=[](Tree& t){t.SetBounds({-95*t.size,-80*t.size,110*t.size,280*t.size});t.onShadow=[](Actor& a,const ActorDrawContext&){auto& t=static_cast<Tree&>(a);shadow(a.WorldPosition(),35*t.size,155*t.size);};t.onDraw=[](Actor& a,const ActorDrawContext&){Tree view(static_cast<Tree&>(a));view.p=a.WorldPosition();tree(view);};};
    people.configure=[](Person& n){n.SetBounds({-125,-50,125,175});n.onShadow=[](Actor& a,const ActorDrawContext&){shadow(a.WorldPosition(),12,30);};n.onDraw=[](Actor& a,const ActorDrawContext&){auto p=a.WorldPosition();auto& n=static_cast<Person&>(a);int id=0;for(const auto& other:people){if(&other==&n)break;++id;}auto at=screen(p);renderer->DrawVillager(id,at.x,at.y,1.06f,n.yaw,n.steps,n.strolling?1.f:0.f);
        if(id==Story::Orin||id==Story::Smith){auto v=screen(p);renderer->DrawGlow(v.x,v.y+18,38,id==Story::Smith?1.f:.4f,.76f,id==Story::Smith?.3f:.7f,.2f);
            renderer->DrawText(v.x-58,v.y+124,id==Story::Smith?L"대장간 · 브람":L"약초 상점 · 오린",1,.87f,.54f,1,.44f);}
    };};
    pillars.configure=[](Pillar& p){p.onShadow=[](Actor& a,const ActorDrawContext&){shadow(a.WorldPosition(),17,static_cast<Pillar&>(a).height);};p.onDraw=[](Actor& a,const ActorDrawContext&){auto s=screen(a.WorldPosition());renderer->DrawEnvironment(32,s.x,s.y,static_cast<Pillar&>(a).height/55.f);};};
    herbs.configure=[](Herb& h){h.SetBounds({-66,-32,66,86});h.onDraw=[](Actor& a,const ActorDrawContext&){Herb view(static_cast<Herb&>(a));view.p=a.WorldPosition();drawHerb(view);};};
    villagePlayer.SetBounds({-30,-30,40,80});
    villagePlayer.onShadow=[](Actor& a,const ActorDrawContext&){shadow(a.WorldPosition(),13,35);};
    villagePlayer.onDraw=[](Actor& a,const ActorDrawContext&){character(a.WorldPosition(),{.30f,.46f,.67f,1},20,true);};
    auto& bell=village.Create(villageWorld,"Bell",OpenWorld::ExpandVillage(Bell));
    bell.SetBounds(renderer->EnvironmentScreenBounds(Renderer::VillageBell,1.05f,0));
    bell.onShadow=[](Actor& a,const ActorDrawContext&){shadow(a.WorldPosition(),41,88);};
    bell.onDraw=[](Actor& a,const ActorDrawContext&){auto p=screen(a.WorldPosition());renderer->DrawEnvironment(Renderer::VillageBell,p.x,p.y,1.05f,0);
        auto state=Story::Get().World();if(state.mood==0){GameUI::Canvas c{*renderer,1,p.x,p.y};GameUI::Color crack{.12f,.08f,.05f,1};
            c.tri(-1,80,2,80,-3,68,crack);c.tri(-3,68,-1,67,3,57,crack);c.tri(3,57,1,56,-4,44,crack);}
        if(state.mood==1||state.mood==3)renderer->DrawGlow(p.x,p.y+67,34,state.mood==1?1.f:.45f,.78f,.43f,.14f+.035f*std::sin(timeNow*1.6f));
    };
    auto& bellFloor=village.Create(bell,"BellTerrace");bellFloor.layer=ActorLayer::Ground;bellFloor.SetBounds({-90,-55,90,55});
    bellFloor.onDraw=[](Actor& a,const ActorDrawContext&){auto p=screen(a.WorldPosition());renderer->DrawEnvironmentGround(Renderer::VillageBell,p.x,p.y,1.05f,0);};
    mayorRoom.visible=false;
    auto roomMesh=[](const char* name,int asset,V local,float scale,ActorLayer layer){
        auto offset=Renderer::EnvironmentOffset(local,RoomSize,RoomYaw);auto& a=village.Create(mayorRoom,name,offset);a.layer=layer;
        a.SetBounds(renderer->EnvironmentScreenBounds(asset,scale,RoomYaw));
        a.onDraw=[asset,scale](Actor& a,const ActorDrawContext&){auto p=screen(a.WorldPosition());renderer->DrawEnvironment(asset,p.x,p.y,scale,RoomYaw);};return &a;
    };
    roomMesh("MayorWoodenFloor",37,{},RoomSize,ActorLayer::Ground)->drawOrder=-10;
    roomMesh("MayorCutawayWalls",38,{},RoomSize,ActorLayer::Ground)->drawOrder=-5;
    auto furnishing=[&](const char* name,int asset,V at,float scale){
        auto* actor=roomMesh(name,asset,at,scale,ActorLayer::World);
        auto bounds=renderer->EnvironmentFootprint(asset,scale,RoomYaw);
        // Physical bases, not overhanging tabletops or the invisible rear wall.
        bounds=insetRect(bounds,.06f);roomProps.push_back({asset,at,scale,bounds});return actor;
    };
    furnishing("MayorWritingDesk",39,{-1.4f,.65f},1.55f);
    furnishing("MayorLibrary",40,{.3f,3.65f},1.65f);
    furnishing("MayorChair",41,{-1.4f,3.00f},1.45f);
    furnishing("VisitorChair",41,{2.9f,.15f},1.45f);
    furnishing("MayorFireplace",42,{-3.25f,3.5f},1.65f);
    auto* exit=roomMesh("MayorExitThreshold",43,{2.6f,-3.82f},RoomSize,ActorLayer::Ground);exit->drawOrder=2;
    auto& exitLabel=village.Create(mayorRoom,"MayorExitLabel",Renderer::EnvironmentOffset({2.6f,-3.82f},RoomSize,RoomYaw));
    exitLabel.layer=ActorLayer::Overlay;exitLabel.SetBounds({-85,-25,85,65});exitLabel.onDraw=[](Actor& a,const ActorDrawContext&){auto v=screen(a.WorldPosition());GameUI::Canvas ink{*renderer,1,v.x,v.y};ink.center(0,16,L"광장으로 나가기",.43f,GameUI::Gold);};
}

namespace OpenWorld {
void MountVillage(Actor& world){
    auto children=village.root.Children();
    for(auto& child:children)if(child.get()==&villageWorld){village.root.Remove(*child);world.Add(child);break;}
    villageWorld.p={VillageOffset,0};villagePlayer.visible=false;
}
bool VillageCanStand(ActorPoint p){return !blocked(VillageLocal(p));}
void SyncVillage(ActorPoint p,ActorPoint view,float animation,bool walking){
    player=VillageLocal(p);camera=view;walk=animation;moving=walking;
}
void VillageInteract(){interact();}
bool InMayorHouse(){return inMayorHouse;}
float ViewZoom(ActorPoint world){
    if(inMayorHouse)return std::min({1.03f,width/1550.f,height/960.f});
    return Zoom;
}
ActorPoint ViewCamera(ActorPoint world){
    if(inMayorHouse){auto p=iso(RoomOrigin);p.y+=100;return p;}
    // Follow the collision-resolved position only. Scenery proximity never pans or zooms.
    auto p=iso(world);p.y-=20;return p;
}
ActorPoint MayorDoor(){auto p=mayorDoorLocal();return {p.x+VillageOffset,p.y};}
ActorPoint MayorExit(){return roomPoint({2.6f,-3.82f});}
void LeaveMayorHouse(){inMayorHouse=false;mayorRoom.visible=false;if(people.size())people[Story::Mara].visible=false;}
bool TryMayorDoor(ActorPoint& world){
    if(!inMayorHouse&&dist(world,MayorDoor())<1.65f){
        inMayorHouse=true;mayorRoom.visible=true;people[Story::Mara].visible=true;world=roomPoint({2.6f,-2.45f});
        say(L"마라 촌장님의 집\n안쪽 집무실에서 촌장님과 E로 대화하세요. 현관에서 E를 누르면 광장으로 나갑니다.");
    }else if(inMayorHouse&&dist(world,MayorExit())<1.5f){LeaveMayorHouse();world=MayorDoor();say(L"촌장님 집을 나왔습니다.");}
    else return false;
    player=VillageLocal(world);camera=iso(world);camera.y-=20;moving=false;return true;
}
int CollectedHerbs(){return collected;}
ActorPoint PreviewQuest(int state){
    reset();stage=state==2?2:1;collected=state==2?3:0;
    if(state==2){for(auto& h:herbs)h.picked=true;auto p=VillageWorldPoint(Bell);return {p.x+.6f,p.y+.6f};}
    if(state==3)return VillageSpawn();
    auto p=herbs[1].WorldPosition();return {p.x+.6f,p.y-.6f};
}
void VillageQuestSelfTest(){
    auto require=[](bool ok){if(!ok)throw std::runtime_error("Village quest regression");};
    reset();player=herbs[0].p;interact();require(stage==0&&collected==0&&!herbs[0].picked);
    V entering=MayorDoor();require(TryMayorDoor(entering));player=people[0].p;interact();require(stage==1);
    V leaving=MayorExit();require(TryMayorDoor(leaving));
    for(int i=0;i<3;++i){player=herbs[i].p;interact();require(collected==i+1&&herbs[i].picked);interact();require(collected==i+1);}
    require(stage==2&&CollectedHerbs()==3);player=ExpandVillage(Bell);interact();require(stage==Story::Missing&&CollectedHerbs()==0);
    reset();require(stage==0&&collected==0);for(auto& h:herbs)require(!h.picked);
    std::cout<<"VILLAGE_QUEST_SELFTEST PASS: accept, collect three herbs once, bell delivery, reset\n";
}
void VillageLivingSelfTest(){
    auto require=[](bool ok){if(!ok)throw std::runtime_error("Village NPC patrol regression");};
    player=ExpandVillage({-30,60});villagePaused=false;float oldTime=timeNow;
    // Exercise the mounted gameplay graph, not just the patrol helper in isolation.
    FirstLevel::ClearInput();float beforeRuntime=people[1].steps;
    for(int frame=0;frame<100;++frame){timeNow+=.04f;FirstLevel::GetSceneGraph()->Update(.04f);}
    require(people[1].steps>beforeRuntime+.5f);
    for(int frame=0;frame<900;++frame){timeNow+=.04f;updateVillage(.04f);for(auto& n:people)require(!blocked(n.p));}
    int mobile=0,fixed=0;
    for(size_t id=0;id<people.size();++id){auto& n=people[id];if(id==Story::Mara||id==Story::Orin||id==Story::Smith){require(n.route.empty()&&dist(n.p,n.home)<.001f);++fixed;}
        else {if(n.steps<.1f)std::wcerr<<L"NPC did not patrol: "<<n.name<<L"\n";require(!n.route.empty()&&n.steps>5.f);float reach=0;for(auto p:n.route)reach=std::max(reach,dist(p,n.home));require(reach>=3);++mobile;}}
    villagePaused=true;std::vector<V> before;for(auto& n:people)before.push_back(n.p);updateVillage(.1f);for(size_t i=0;i<people.size();++i)require(dist(before[i],people[i].p)<.001f);
    std::cout<<"LIVING_VILLAGE_SELFTEST PASS: mounted gameplay graph updates "<<mobile<<" street patrols, "<<fixed<<" fixed merchants/indoor elder, clear routes and panel pause\n";
    timeNow=oldTime;reset();
}
void MayorHouseSelfTest(){
    auto require=[](bool ok){if(!ok)throw std::runtime_error("Mayor house regression");};
    require(manor()&&manor()->size>2.45f&&!InMayorHouse()&&!people[Story::Mara].visible);
    auto door=MayorDoor();require(!blocked(VillageLocal(door)));require(dist(Story::Get().Goal(door).p,door)<.01f);
    V outside{door.x+4,door.y};require(!TryMayorDoor(outside));
    require(TryMayorDoor(door)&&InMayorHouse()&&mayorRoom.visible&&people[Story::Mara].visible);
    require(!blocked(VillageLocal(door))&&dist(door,MayorExit())>1.5f);
    auto roomCenter=VillageLocal(RoomOrigin);require(blocked({roomCenter.x+10,roomCenter.y}));
    // Flood fill checks the front door, elder and exit are joined around real furniture.
    constexpr int side=65;constexpr float step=.2f;std::vector<bool> reached(side*side);std::queue<int> cells;
    auto at=[&](int i){return V{roomCenter.x+(i%side-32)*step,roomCenter.y+(i/side-32)*step};};
    auto fits=[&](V p){for(auto r:{V{.2f,.2f},V{-.2f,.2f},V{.2f,-.2f},V{-.2f,-.2f}})if(blocked({p.x+r.x,p.y+r.y}))return false;return true;};
    V entry=VillageLocal(door);int start=int(std::round((entry.y-roomCenter.y)/step)+32)*side+int(std::round((entry.x-roomCenter.x)/step)+32);
    require(fits(at(start)));reached[start]=true;cells.push(start);
    while(!cells.empty()){int i=cells.front();cells.pop();for(auto d:{V{1,0},V{-1,0},V{0,1},V{0,-1}}){int x=i%side+int(d.x),y=i/side+int(d.y);if(x<0||y<0||x>=side||y>=side)continue;int j=y*side+x;if(!reached[j]&&fits(at(j))){reached[j]=true;cells.push(j);}}}
    for(V target:{people[Story::Mara].p,VillageLocal(MayorExit())}){bool reachable=false;for(int i=0;i<side*side;++i)if(reached[i]&&dist(at(i),target)<1.1f)reachable=true;require(reachable);}
    player=people[Story::Mara].p;require(nearPerson()==Story::Mara);interact();require(stage==Story::Herbs);
    require(dist(Story::Get().Goal(door).p,MayorExit())<.01f);
    door=MayorExit();require(TryMayorDoor(door)&&!InMayorHouse()&&dist(door,MayorDoor())<.01f);
    require(!people[Story::Mara].visible&&!mayorRoom.visible);
    std::cout<<"MAYOR_HOUSE_SELFTEST PASS: large signed manor, door entry/exit, elder indoors, furniture collision, reachable dialogue, quest routing\n";
    reset();
}
void VillageLayoutSelfTest(){
    int checks=0;auto require=[&](bool ok,const char* detail){++checks;if(!ok){std::cerr<<"Village layout: "<<detail<<" check "<<checks<<std::endl;throw std::runtime_error("Village layout regression");}};
    int directions[4]{};std::set<int> types;
    for(size_t i=0;i<buildings.size();++i){auto& b=buildings[i];auto p=ContractVillage(b.p);auto area=layoutRect(b.footprint,p);
        require(!villageStreets.Occupied(area,true,.14f),"house overlaps road");++directions[b.facing];
        for(size_t j=i+1;j<buildings.size();++j)require(!VillageLayout::Overlap(area,layoutRect(buildings[j].footprint,ContractVillage(buildings[j].p)),.44f),"houses overlap");
        for(int step=0;step<=24;++step){float t=step/24.f;auto q=ExpandVillage({b.door.x+(b.road.x-b.door.x)*t,b.door.y+(b.road.y-b.door.y)*t});
            for(auto offset:{V{0,0},V{.20f,0},V{-.20f,0},V{0,.20f},V{0,-.20f}})require(!blocked({q.x+offset.x,q.y+offset.y}),"front door access blocked");}
    }
    for(auto count:directions)require(count>0,"missing house direction");
    for(auto& p:structures){types.insert(p.asset);require(p.placed,"unplaced structure");
        if(p.asset==18||p.asset==28||p.asset==23)require(!blocked(p.p),"opening blocked");
        if(p.asset==18)for(auto step:{V{0,.45f},V{0,-.45f},V{.45f,0},V{-.45f,0}})
            for(auto radius:{V{.2f,0},V{-.2f,0},V{0,.2f},V{0,-.2f}})require(!blocked({p.p.x+step.x+radius.x,p.p.y+step.y+radius.y}),"ruin floor walkthrough blocked");
        if(p.asset==28){auto local=ContractVillage(p.p),street=villageStreets.Nearest(local,false);require(dist(local,street)<.25f,"gate misses road");
            for(int i=-8;i<=8;++i)require(!blocked({p.p.x,p.p.y+i*.10f}),"gate passage blocked");}
    }
    require(types.size()>=15,"missing village structures");
    auto fountain=VillageStructurePoint("MemoryFountain"),altar=Story::Get().nodes[8].p;
    require(dist(fountain,VillageWorldPoint({18,18}))<.01f,"memory fountain is not in the central plaza");
    require(!blocked(VillageLocal(altar))&&dist(fountain,altar)<8,"memory fountain interaction is inaccessible");
    std::cout<<"VILLAGE_LAYOUT_SELFTEST PASS: "<<buildings.size()<<" houses, four facings ("<<directions[0]<<','<<directions[1]<<','<<directions[2]<<','<<directions[3]<<"), zero road/house overlaps, all front paths clear, "<<structures.size()<<" structures and "<<types.size()+1<<" types including ruined columns\n";
    auto path=Performance::Environment("SG_LAYOUT_REPORT_PATH","");if(path.empty())return;std::ofstream out(path);
    require(bool(out),"layout report open");out<<"{\"houses\":[";
    auto point=[&](V p){out<<'['<<p.x<<','<<p.y<<']';};auto rect=[&](ActorRect a){out<<'['<<a.left<<','<<a.bottom<<','<<a.right<<','<<a.top<<']';};
    bool first=true;for(auto& b:buildings){if(!first)out<<',';first=false;auto p=ContractVillage(b.p);out<<"{\"position\":";point(p);out<<",\"bounds\":";rect(layoutRect(b.footprint,p));out<<",\"door\":";point(b.door);out<<",\"road\":";point(b.road);out<<",\"facing\":"<<b.facing<<",\"style\":"<<b.style<<'}';}
    out<<"],\"structures\":[";first=true;for(auto& s:structures){if(!first)out<<',';first=false;auto p=ContractVillage(s.p);out<<"{\"name\":"<<Performance::Quote(s.name)<<",\"asset\":"<<s.asset<<",\"position\":";point(p);out<<",\"bounds\":";rect(layoutRect(s.footprint,p));out<<'}';}
    out<<"],\"streets\":[";first=true;for(auto& s:villageStreets.Segments()){if(!first)out<<',';first=false;out<<"{\"a\":";point(s.a);out<<",\"b\":";point(s.b);out<<",\"halfWidth\":"<<s.halfWidth<<'}';}out<<"]}";
}
ActorPoint VillageLandmarkView(const std::string& name){
    for(auto& p:structures)if(p.name==name){float start=p.asset==26?6.f:3.f;
        auto front=Renderer::EnvironmentOffset({0,-1},p.size,p.yaw);float initial=p.asset==33||p.asset==34?std::atan2(front.y,front.x):3.14159265f;
        for(float r=start;r<start+4;r+=.5f)for(int i=0;i<16;++i){float angle=initial+i*.39269908f;V view{p.p.x+std::cos(angle)*r,p.p.y+std::sin(angle)*r};if(!blocked(view))return {view.x+VillageOffset,view.y};}}
    return VillageSpawn();
}
void VillageHud(bool showMessage){hud(showMessage);}
void SetVillagePaused(bool paused){villagePaused=paused;}
ActorPoint VillageStructurePoint(const std::string& name){for(auto& p:structures)if(p.name==name)return p.WorldPosition();return VillageSpawn();}
void DrawVillageLights(){
    for(auto& p:structures){auto v=screen(p.WorldPosition());
        if((p.asset==21||p.asset==30||p.asset==22)&&std::abs(v.x)<width/Zoom/2+150&&std::abs(v.y)<height/Zoom/2+150)
            renderer->DrawGlow(v.x,v.y,75*p.size,p.asset==30?.4f:1.f,.85f,.58f,.17f);}
    for(auto& house:buildings){auto p=house.WorldPosition(),offset=Renderer::EnvironmentOffset({0,-1.45f},2.45f,house.yaw);auto v=screen({p.x+offset.x,p.y+offset.y});if(std::abs(v.x)<width/Zoom/2+90&&std::abs(v.y)<height/Zoom/2+90)
        renderer->DrawGlow(v.x,v.y,70,1,.81f,.45f,.16f);}
}
void ResetVillage(){reset();}
std::vector<ActorPoint> VillageInteractionPoints(){
    std::vector<ActorPoint> points;
    for(size_t id=0;id<people.size();++id)if(id!=Story::Mara)points.push_back(people[id].WorldPosition());
    points.push_back(MayorDoor());
    for(const auto& herb:herbs)points.push_back(herb.WorldPosition());
    for(const auto& node:Story::Get().nodes)if(node.p.x<0)points.push_back(node.p);
    points.push_back(VillageWorldPoint(Bell));
    return points;
}
}

int benchmarkFrames=0;
bool characterStudioEnabled=false,characterStudio=false,studioWalk=false;float studioYaw=.27f;int studioKind=-1,studioVariant=-1;
void drawCharacterStudio(){
    glClearColor(.35f,.54f,.74f,1);renderer->BeginFrame();renderer->SetZoom(1);renderer->SetWorld(0,0,timeNow);
    const wchar_t* names[]={L"주인공",L"촌장 마라",L"약초꾼",L"기사",L"마을 주민"};
    float scale=std::min(width/1600.f,height/1000.f);
    if(studioKind<0){for(int i=0;i<5;++i){float x=(i-2)*285.f*scale;
        renderer->DrawShadow(x,-260*scale,60*scale,85*scale);
        renderer->DrawSolidEllipse(x,-260*scale,47*scale,12*scale,40,.13f,.20f,.29f,.22f);
        renderer->DrawCharacter(i,x,-260*scale,5.3f*scale,studioYaw,timeNow*7,studioWalk?1.f:0.f,0.f,true);
        float labelWidth=0;for(const wchar_t* p=names[i];*p;++p)labelWidth+=renderer->TextAdvance(*p);
        renderer->DrawText(x-labelWidth*.5f,-310*scale,names[i],.09f,.16f,.27f,1);}}
    else if(studioKind==4&&studioVariant<0){
        const wchar_t* palettes[]={L"황토색",L"청록색",L"연두색",L"장밋빛",L"남색",L"자주색",L"적갈색",L"아이보리"};
        for(int i=0;i<8;++i){
            float x=(i%4-1.5f)*345*scale,y=(i<4?15.f:-345.f)*scale;
            renderer->DrawShadow(x,y,43*scale,60*scale);
            renderer->DrawCharacter(4,x,y,3.6f*scale,studioYaw,timeNow*7,studioWalk?1.f:0.f,0.f,true,i);
            float labelWidth=0;for(const wchar_t* p=palettes[i];*p;++p)labelWidth+=renderer->TextAdvance(*p);
            renderer->DrawText(x-labelWidth*.5f,y-36*scale,palettes[i],.09f,.16f,.27f,1);
        }
    }
    else {renderer->DrawShadow(0,-345*scale,125*scale,150*scale);
        renderer->DrawSolidEllipse(0,-345*scale,83*scale,19*scale,48,.13f,.20f,.29f,.24f);
        renderer->DrawCharacter(studioKind,0,-345*scale,8.0f*scale,studioYaw,timeNow*7,studioWalk?1.f:0.f,0.f,true,studioVariant);}
    renderer->EndFrame(timeNow);
    renderer->DrawText(-width*.5f+36,height*.5f-55,L"달빛마을  ·  캐릭터 살펴보기",.08f,.14f,.25f,1);
    renderer->DrawText(-width*.5f+36,-height*.5f+45,L"V 마을로 돌아가기   0 전체 / 1~5 개별   J / L 회전   K 걷기",.10f,.18f,.30f,1);
}

void render() {
    auto& profiler=Performance::Profiler::Get();profiler.BeginFrame(firstLevelActive?"forest":"village");
    {PERF_SCOPE("render.submit");
        if(characterStudio)drawCharacterStudio();else FirstLevel::Draw(*renderer,width,height);
        renderer->PrintFrameDrawCalls();
        const auto capture=Performance::Environment("SG_CAPTURE_PATH","");
        if(!capture.empty()&&profiler.Frame()==3){
            std::vector<unsigned char> pixels(size_t(width)*height*3);
            glReadBuffer(GL_BACK);glPixelStorei(GL_PACK_ALIGNMENT,1);
            glReadPixels(0,0,width,height,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
            std::ofstream file(capture,std::ios::binary);file<<"P6\n"<<width<<" "<<height<<"\n255\n";
            for(int y=height-1;y>=0;--y)file.write(reinterpret_cast<const char*>(pixels.data()+size_t(y)*width*3),width*3);
        }
    }
    {PERF_SCOPE("present.swap_buffers");glutSwapBuffers();}
    profiler.EndFrame();
    if(benchmarkFrames>0&&profiler.Frame()>=static_cast<std::uint64_t>(benchmarkFrames))glutLeaveMainLoop();
}
void monitorGame() {
    if(!Monitoring::Due())return;
    auto game=FirstLevel::MonitorGame();
    using Clock=std::chrono::steady_clock;static auto previous=Clock::now();static std::uint64_t previousFrames=0;
    auto now=Clock::now();double seconds=std::chrono::duration<double>(now-previous).count();
    game.frames=renderer->FrameNumber();game.drawCalls=renderer->FrameDrawCalls();
    if(seconds>.05)game.fps=double(game.frames-previousFrames)/seconds;
    previous=now;previousFrames=game.frames;
    Monitoring::Region town;
    town.id="moonlit-village";town.name=Monitoring::Utf8(L"달빛 마을");town.active=!FirstLevel::InForest()&&game.mode!="title";
    for(size_t i=0;i<people.size();++i){
        const auto& person=people[i];
        Monitoring::Npc npc;
        npc.id="villager-"+std::to_string(i);npc.name=Monitoring::Utf8(person.name);
        bool working=(i==Story::Smith&&game.panel=="blacksmith")||(i==Story::Orin&&game.panel=="herbalist");
        npc.state=!person.IsEnabled()?"offline":person.talkingUntil>timeNow?"talking":person.strolling&&!game.paused?"moving":working?"working":"idle";
        auto position=person.WorldPosition();npc.x=position.x;npc.y=position.y;npc.talks=person.talks;
        town.npcs.push_back(npc);
    }
    Monitoring::Submit({town,FirstLevel::MonitorRegion(FirstLevel::InForest()&&game.mode!="title")},game);
}
void idle() {
    {PERF_SCOPE("gameplay.update");
        float now=glutGet(GLUT_ELAPSED_TIME)*.001f,dt=std::min(.04f,now-lastTime);lastTime=now;timeNow+=dt;messageTime=std::max(0.f,messageTime-dt);
        Audio::Update(dt);
        static float nextBell=4;static int lastEnding=-2;int ending=Story::Get().World().mood;
        if(ending!=lastEnding){nextBell=4;lastEnding=ending;}
        if(ending==1&&!FirstLevel::OnTitleScreen()&&!FirstLevel::InForest()&&Story::Get().panel==Story::Panel::None){nextBell-=dt;if(nextBell<=0){Audio::Play(Audio::Effect::Bell);nextBell=14;}}
        if(benchmarkFrames==0){bool focused=GetForegroundWindow()==WindowFromDC(wglGetCurrentDC());
            if(!focused)FirstLevel::ClearInput();FirstLevel::SetSprinting(focused&&(GetAsyncKeyState(VK_SHIFT)&0x8000)!=0);}
        if(!characterStudio)FirstLevel::Update(dt);firstLevelActive=FirstLevel::InForest();
        monitorGame();
    }
    if(benchmarkFrames>0)render();else glutPostRedisplay();
}
void down(unsigned char key,int,int) {
    PERF_SCOPE("input.key_down");
    if(key==27){if(FirstLevel::DismissPanels())return;glutLeaveMainLoop();return;}
    if(key>='A'&&key<='Z')key+=32;
    if(FirstLevel::OnTitleScreen()){FirstLevel::KeyDown(key);return;}
    if(key=='v'){if(characterStudioEnabled){characterStudio=!characterStudio;FirstLevel::ClearInput();}return;}
    if(characterStudio){if(key=='j')studioYaw-=.22f;if(key=='l')studioYaw+=.22f;if(key=='k')studioWalk=!studioWalk;if(key>='0'&&key<='5')studioKind=key-'1';return;}
    FirstLevel::KeyDown(key);
}
void up(unsigned char key,int,int) {if(key>='A'&&key<='Z')key+=32;keys[key]=false;FirstLevel::KeyUp(key);}
void mouse(int button,int state,int x,int y) {
    PERF_SCOPE("input.mouse_button");
    if(characterStudio)return;
    if(button==GLUT_LEFT_BUTTON)FirstLevel::MouseButton(state==GLUT_DOWN,x,y,width,height);
}
void resize(int w,int h) {width=std::max(1,w);height=std::max(1,h);if(renderer)renderer->SetWindowSize(width,height);}
void closeGame() {Monitoring::Stop();FirstLevel::Shutdown();Audio::Shutdown();delete renderer;renderer=nullptr;}
int main(int argc,char** argv) {
    SetProcessDPIAware();
    benchmarkFrames=std::max(0,std::atoi(Performance::Environment("SG_BENCHMARK_FRAMES","0").c_str()));
    if(benchmarkFrames>0){
        firstLevelActive=Performance::Environment("SG_BENCHMARK_SCENE","forest")!="village";
        width=std::max(128,std::atoi(Performance::Environment("SG_BENCHMARK_WIDTH","1600").c_str()));
        height=std::max(96,std::atoi(Performance::Environment("SG_BENCHMARK_HEIGHT","1000").c_str()));
    }
    glutInit(&argc,argv);glutInitDisplayMode(GLUT_DOUBLE|GLUT_RGBA|GLUT_DEPTH);
    glutInitWindowSize(width,height);glutCreateWindow("Moonlit Village");
    SetWindowTextW(WindowFromDC(wglGetCurrentDC()),L"달빛마을 · 이어진 세계");
    if(glewInit()!=GLEW_OK||!GLEW_VERSION_3_3){MessageBoxW(nullptr,L"OpenGL 3.3을 지원하는 그래픽 드라이버가 필요합니다.",L"초기화 오류",MB_OK);return 1;}
    renderer=new Renderer(width,height);if(!renderer->IsInitialized()){delete renderer;return 1;}
    glDisable(GL_DEPTH_TEST);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE,GLUT_ACTION_GLUTMAINLOOP_RETURNS);glutIgnoreKeyRepeat(1);
    configureVillage();reset();lastTime=glutGet(GLUT_ELAPSED_TIME)*.001f;
    Audio::Initialize(Performance::Environment("SG_AUDIO",benchmarkFrames>0?"0":"1")!="0");
    if(Performance::Environment("SG_WORLD_SELFTEST","0")=="1"||Performance::Environment("SG_AUDIO_SELFTEST","0")=="1")Audio::SelfTest();
    FirstLevel::Initialize();
    if(benchmarkFrames>0&&Performance::Environment("SG_BENCHMARK_SCENE","")!="village")messageTime=0;
    characterStudio=characterStudioEnabled=Performance::Environment("SG_CHARACTER_STUDIO","0")=="1";
    studioKind=std::atoi(Performance::Environment("SG_STUDIO_KIND","-1").c_str());
    studioVariant=std::atoi(Performance::Environment("SG_STUDIO_VARIANT","-1").c_str());
    studioYaw=std::strtof(Performance::Environment("SG_STUDIO_YAW",".27").c_str(),nullptr);
    studioWalk=Performance::Environment("SG_STUDIO_WALK","0")=="1";
    if(Performance::Environment("SG_CHARACTER_SELFTEST","0")=="1"){
        bool previous=characterStudio,previousEnabled=characterStudioEnabled;
        characterStudioEnabled=characterStudio=false;down('v',0,0);down('V',0,0);if(characterStudio)return 2;
        FirstLevel::KeyDown('c');FirstLevel::KeyUp('c');down('v',0,0);
        if(characterStudio||FirstLevel::MonitorGame().panel!="stats")return 2;FirstLevel::DismissPanels();
        characterStudioEnabled=true;down('v',0,0);if(!characterStudio)return 2;
        down('4',0,0);if(studioKind!=3)return 2;float oldYaw=studioYaw;down('l',0,0);if(studioYaw<=oldYaw)return 2;
        down('k',0,0);if(!studioWalk)return 2;down('v',0,0);if(characterStudio)return 2;
        characterStudio=previous;characterStudioEnabled=previousEnabled;studioKind=-1;studioYaw=.27f;studioWalk=false;
        std::cout<<"CHARACTER_INPUT_SELFTEST PASS: normal V/Shift+V blocked including stats panel; explicitly enabled studio selection, rotation, walking and return\n";
    }
    firstLevelActive=FirstLevel::InForest();
    Monitoring::Start();monitorGame();
    glutDisplayFunc(render);glutIdleFunc(idle);glutKeyboardFunc(down);glutKeyboardUpFunc(up);glutReshapeFunc(resize);glutCloseFunc(closeGame);
    glutMouseFunc(mouse);
    glutPassiveMotionFunc([](int x,int y){FirstLevel::MouseMove(x,y,width,height);});
    glutMotionFunc([](int x,int y){FirstLevel::MouseMove(x,y,width,height);});
    HWND gameWindow=WindowFromDC(wglGetCurrentDC());
    if(benchmarkFrames>0)glutHideWindow();
    if(gameWindow&&benchmarkFrames==0) {
        ShowWindow(gameWindow,SW_MAXIMIZE);
        RECT clientRect={};
        if(GetClientRect(gameWindow,&clientRect))
            resize(clientRect.right-clientRect.left,clientRect.bottom-clientRect.top);
    }
    glutMainLoop();Monitoring::Stop();return 0;
}
