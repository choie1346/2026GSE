#include "stdafx.h"
#include "FirstLevel.h"
#include "OpenWorld.h"
#include "SceneGraph.h"
#include "ModelCache.h"
#include "GameUI.h"
#include "Story.h"
#include "Combat.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <queue>
#include <random>
#include <string>
#include <vector>
#include <utility>
#include <cassert>
#include <iterator>
#include <set>

namespace FirstLevel {
namespace {
constexpr int Size=80;
constexpr int Chunks=(Size+7)/8;
constexpr int MaxLevel=20;
constexpr float BodyRadius=.20f;
using Point=ActorPoint;
float distance(Point a,Point b){return std::hypot(a.x-b.x,a.y-b.y);}
Point iso(Point p){return {(p.x-p.y)*42,-(p.x+p.y)*21};}
enum Tile {Grass,Water,Rock,Tree,Path};
struct Enemy : Actor {Point home,aim,dashVelocity,jumpFrom,jumpTo;int hp=32,maxHp=32,role=0,species=Combat::Slime,action=0,chain=0,ownerRole=0;
    std::wstring castLabel;
    bool summoned=false;float cooldown=0,windup=0,respawn=0,flash=0,phase=0,dashDelay=-1,dashRemaining=0,jumpDelay=-1,jumpRemaining=0;};
enum Item {Shard};
struct Drop : Actor {Item kind; Drop(Point p,Item kind):Actor("Drop",p),kind(kind){} };
struct FloatText : Actor {std::wstring text;float life;bool damage; FloatText(Point p,std::wstring text,float life,bool damage):Actor("FloatingText",p),text(std::move(text)),life(life),damage(damage){} };
struct StaticMesh {
    GLuint buffer=0;
    int count=0;
    ~StaticMesh(){if(buffer)glDeleteBuffers(1,&buffer);}
    void Upload(const std::vector<Renderer::ModelVertex>& vertices){
        if(!buffer)glGenBuffers(1,&buffer);
        count=int(vertices.size());
        glBindBuffer(GL_ARRAY_BUFFER,buffer);
        glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(Renderer::ModelVertex),vertices.data(),GL_STATIC_DRAW);
    }
};
struct State {
    ModelCache models;
    std::mt19937 rng{std::random_device{}()};
    unsigned seed=0;
    std::array<Tile,Size*Size> tiles;
    std::array<int,Size*Size> flow;
    std::array<StaticMesh,3> terrain;
    StaticMesh minimap;
    SceneGraph scene;
    Actor& controller=scene.Create("LevelController");
    Actor& world=scene.Create("World");
    Actor& hud=scene.Create("HUD");
    Actor& scenery=scene.Create(world,"Scenery");
    Actor& enemyGroup=scene.Create(world,"Enemies");
    Actor& dropGroup=scene.Create(world,"Drops");
    Actor& textGroup=scene.Create(world,"FloatingTexts");
    Actor& playerActor=scene.Create(world,"Player",{20.5f,20.5f});
    ActorCollection<Enemy> enemies{enemyGroup};
    ActorCollection<Drop> drops{dropGroup};
    ActorCollection<FloatText> floating{textGroup};
    std::vector<Combat::Hazard> hazards;
    Point& player=playerActor.p;
    Point direction{1,1};
    Point mouseDirection{0,-1},slashDirection{0,-1};
    int xp=0,totalXp=0,level=1,hp=100,points=0,strength=0,vitality=0,guard=0;
    int potions=0,shards=0,kills=0,pickups=0,weapon=0;
    bool held[256]={},statsOpen=false,inventoryOpen=false,complete=false,dead=false;
    bool mouseAttack=false,sprinting=false;
    bool npcGallery=false;
    bool titleScreen=false,titleHelp=false;
    bool audioOpen=false;
    int soundHp=-1,soundPhase=-1,soundGold=-1,soundShards=-1,soundPotions=-1,soundPanel=-1,soundLevel=-1,soundPuzzle=-1;
    std::array<int,3> soundWheels{{-1,-1,-1}};
    float stepSound=0;
    int titleHover=0;
    int inventorySelection=0;
    int reachableTiles=0;
    float time=0,walk=0,attackCooldown=0,slash=0,invulnerable=0,flowTimer=0,noticeTimer=0;
    bool moving=false;
    std::wstring notice;
    int maxHp()const{return 100+(level-1)*20+vitality*12;}
    int attack()const{return 12+(level-1)*3+strength*2+weapon*5;}
    int defense()const{return 2+level-1+guard;}
    int threshold()const{return 40+(level-1)*30;}
};
std::unique_ptr<State> game;
const Point Camp={20.5f,20.5f};
const Point Landmarks[]={{12.5f,14.5f},{28.5f,22.5f},{34.5f,34.5f},{53.5f,16.5f},{25.5f,58.5f},{58.5f,58.5f}};
int biome(Point p);
int index(int x,int y){return y*Size+x;}
bool inside(int x,int y){return x>0&&y>0&&x<Size-1&&y<Size-1;}
bool open(const State& s,int x,int y){return ((x==0&&y>=4&&y<=6)||inside(x,y))&&(s.tiles[index(x,y)]==Grass||s.tiles[index(x,y)]==Path);}
bool canStand(const State& s,Point p){
    Performance::Profiler::Get().Count("collision.footprint_queries");
    for(float x:{-BodyRadius,BodyRadius})for(float y:{-BodyRadius,BodyRadius}){Point q={p.x+x,p.y+y};if(q.x<0){if(!OpenWorld::VillageCanStand(q))return false;}else if(!open(s,int(std::floor(q.x)),int(std::floor(q.y))))return false;}
    return true;
}
void cacheTerrain(State& s){
    PERF_SCOPE("terrain.build_upload");
    using Vertex=Renderer::ModelVertex;
    std::array<std::vector<Vertex>,3> ground;
    std::vector<Vertex> map;
    auto quad=[](std::vector<Vertex>& vertices,Point a,Point b,Point c,Point d,float r,float g,float blue){
        for(Point p:{a,b,c,a,c,d})vertices.push_back({p.x,p.y,r,g,blue,1});
    };
    for(int y=0;y<Size;++y)for(int x=0;x<Size;++x){
        Tile t=s.tiles[index(x,y)];Point v=iso({x+.5f,y+.5f});
        int group=t==Water?2:t==Path?1:0;
        if(t==Water){
            quad(ground[0],{v.x,v.y+21},{v.x+42,v.y},{v.x,v.y-21},{v.x-42,v.y},.35f,.54f,.33f);
            auto waterAt=[&](int nx,int ny){return nx>=0&&ny>=0&&nx<Size&&ny<Size&&s.tiles[index(nx,ny)]==Water;};
            std::vector<Point> outline;
            for(int corner=0;corner<4;++corner){
                int sx=(corner==0||corner==3)?-1:1,sy=corner<2?-1:1;
                bool rounded=!waterAt(x+sx,y)&&!waterAt(x,y+sy);
                float radius=rounded?.25f:0.f;
                float cx=x+.5f+sx*(.5f-radius),cy=y+.5f+sy*(.5f-radius);
                for(int step=0;step<=5;++step){
                    float angle=(-3.14159265f+corner*1.5707963f)+step*1.5707963f/5;
                    outline.push_back(iso({cx+radius*std::cos(angle),cy+radius*std::sin(angle)}));
                }
            }
            for(size_t i=0;i<outline.size();++i)for(auto p:{v,outline[i],outline[(i+1)%outline.size()]})ground[2].push_back({p.x,p.y,.15f,.39f,.48f,1});
        }else{
            int zone=biome({x+.5f,y+.5f});const float colors[][3]={{.35f,.54f,.33f},{.25f,.40f,.36f},{.25f,.43f,.29f},{.27f,.36f,.41f},{.48f,.48f,.43f},{.35f,.28f,.37f},{.25f,.29f,.39f}};
            float red=colors[zone][0],green=colors[zone][1],blue=colors[zone][2];if(t==Path){red=(red+.61f)*.5f;green=(green+.53f)*.5f;blue=(blue+.44f)*.5f;}
            quad(ground[group],{v.x,v.y+21},{v.x+42,v.y},{v.x,v.y-21},{v.x-42,v.y},red,green,blue);
        }
        float mx=float(x),my=float(Size-1-y);bool free=open(s,x,y);
        quad(map,{mx,my},{mx+1,my},{mx+1,my+1},{mx,my+1},free?.34f:.12f,free?.45f:.20f,free?.35f:.24f);
    }
    for(int i=0;i<3;++i)s.terrain[i].Upload(ground[i]);
    s.minimap.Upload(map);
}
void move(State& s,Point& p,Point velocity,float dt){
    Performance::Profiler::Get().Count("collision.move_queries");
    Point test={p.x+velocity.x*dt,p.y};if(canStand(s,test))p=test;
    test={p.x,p.y+velocity.y*dt};if(canStand(s,test))p=test;
}
bool lineClear(const State& s,Point a,Point b){
    Performance::Profiler::Get().Count("collision.line_queries");
    int steps=std::max(1,int(distance(a,b)*12));
    for(int i=0;i<=steps;++i){float t=float(i)/steps;Point p={a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t};
        if(!open(s,int(std::floor(p.x)),int(std::floor(p.y))))return false;}
    return true;
}
void flood(State& s,int source){
    PERF_SCOPE("navigation.flow_field");
    s.flow.fill(-1);if(source<0||source>=Size*Size)return;std::queue<int> q;q.push(source);s.flow[source]=0;
    while(!q.empty()){int id=q.front();q.pop();int x=id%Size,y=id/Size;
        for(auto d:{std::pair<int,int>{1,0},{-1,0},{0,1},{0,-1}}){int nx=x+d.first,ny=y+d.second;
            if(open(s,nx,ny)&&s.flow[index(nx,ny)]<0){s.flow[index(nx,ny)]=s.flow[id]+1;q.push(index(nx,ny));}}}
}
void say(State& s,const std::wstring& text){s.notice=text;s.noticeTimer=Story::DialogueDuration;}
void checkComplete(State& s){
    s.complete=Story::Get().phase==Story::Finished;
}
void buildScenery(State& s);
void configureScene(State& s);
void campaignIntegrationTest(State& s);
void combatSelfTest(State& s);
void cameraSelfTest(State& s);
void titleSelfTest(State& s);
void audioUiSelfTest(State& s);
void narrativeUiSelfTest(State& s);
void suppliesAndDialogueSelfTest(State& s);
void updateHazards(State& s,float dt);
void scheduleAttack(State& s,Enemy& e);
bool enemyActive(const Enemy& e){return Story::Get().EnemyActive(e.role)&&(!e.summoned||Story::Get().EnemyActive(e.ownerRole));}
int biome(Point p){for(int role=2;role<=Story::FinalRole;++role)if(distance(p,Story::HuntCenter(role))<(role==Story::FinalRole?10.f:8.f))return role;return p.x>38?1:0;}
void generate(State& s){
    PERF_SCOPE("level.generate");
    s.seed=s.rng();Performance::Profiler::Get().Gauge("level.seed",s.seed);std::mt19937 random(s.seed);s.tiles.fill(Grass);
    for(int x=0;x<Size;++x)for(int y=0;y<Size;++y)if(!inside(x,y))s.tiles[index(x,y)]=Tree;
    for(int i=0;i<260;++i){int cx=2+random()%(Size-4),cy=2+random()%(Size-4),rx=1+random()%3,ry=1+random()%3;
        Tile type=Tile(1+random()%3);
        for(int x=cx-rx;x<=cx+rx;++x)for(int y=cy-ry;y<=cy+ry;++y)
            if(inside(x,y)&&std::pow(float(x-cx)/rx,2)+std::pow(float(y-cy)/ry,2)<=1&&distance({x+.5f,y+.5f},Camp)>4)
                s.tiles[index(x,y)]=type;
    }
    // A three-tile road joins the village north road to the forest camp.
    for(int x=0;x<=21;++x)for(int y=4;y<=6;++y)s.tiles[index(x,y)]=Path;
    for(int x=19;x<=21;++x)for(int y=5;y<=21;++y)s.tiles[index(x,y)]=Path;
    for(int x=5;x<Size-5;++x)for(int d=-1;d<=1;++d)s.tiles[index(x,40+d)]=Path;
    for(int y=5;y<Size-5;++y)for(int d=-1;d<=1;++d)s.tiles[index(40+d,y)]=Path;
    for(auto p:Landmarks){int cx=int(p.x),cy=int(p.y);
        for(int x=cx-2;x<=cx+2;++x)for(int y=cy-2;y<=cy+2;++y)s.tiles[index(x,y)]=Grass;
        s.tiles[index(cx,cy)]=Rock;
    }
    auto protectedTile=[](int x,int y){for(auto p:Landmarks)if(x==int(p.x)&&y==int(p.y))return true;return false;};
    auto clear=[&](Point p,int radius){for(int y=int(p.y)-radius;y<=int(p.y)+radius;++y)for(int x=int(p.x)-radius;x<=int(p.x)+radius;++x)
        if(inside(x,y)&&!protectedTile(x,y))s.tiles[index(x,y)]=Grass;};
    auto connect=[&](Point a,Point b){int x=int(a.x),y=int(a.y);auto paint=[&](){for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx)
        if(inside(x+dx,y+dy)&&!protectedTile(x+dx,y+dy))s.tiles[index(x+dx,y+dy)]=Path;};
        while(x!=int(b.x)){paint();x+=x<int(b.x)?1:-1;}while(y!=int(b.y)){paint();y+=y<int(b.y)?1:-1;}paint();};
    for(int role=1;role<=Story::FinalRole;++role){auto center=Story::HuntCenter(role);int radius=role==Story::FinalRole?9:role>=2?7:4;clear(center,radius);
        if(role>=2)for(int i=0;i<24;++i){float angle=i*6.283185f/24;int x=int(center.x+std::cos(angle)*(radius-.4f)),y=int(center.y+std::sin(angle)*(radius-.4f));
            if(i%6<2||!inside(x,y)||protectedTile(x,y))continue;s.tiles[index(x,y)]=role==2?Water:role==3?Tree:role==4||role==6?Rock:Tree;}
        connect(Camp,center);
    }
    for(auto& node:Story::Get().nodes)if(node.p.x>=0){clear(node.p,2);connect(node.p,{40.5f,node.p.y});}
    auto carve=[&](int x,int y){for(auto p:Landmarks)if(x==int(p.x)&&y==int(p.y))return;s.tiles[index(x,y)]=Path;};
    // Connect every walkable component to camp. No walkable island is discarded.
    flood(s,index(20,20));
    for(int y=1;y<Size-1;++y)for(int x=1;x<Size-1;++x)if(open(s,x,y)&&s.flow[index(x,y)]<0){
        int cx=x,cy=y;
        while(cx!=20){carve(cx,cy);cx+=cx<20?1:-1;}
        while(cy!=20){carve(cx,cy);cy+=cy<20?1:-1;}
        s.tiles[index(20,20)]=Path;flood(s,index(20,20));
    }
    // A second flood validates the same grid used by collision and enemy navigation.
    flood(s,index(20,20));
    bool valid=true;
    for(int y=1;y<Size-1;++y)for(int x=1;x<Size-1;++x)if(open(s,x,y)) {
        Point center={x+.5f,y+.5f};
        if(s.flow[index(x,y)]<0||!canStand(s,center))valid=false;
        // Adjacent cell centers must also admit the character's full footprint.
        for(auto d:{std::pair<int,int>{1,0},{0,1}})if(open(s,x+d.first,y+d.second))
            for(int step=1;step<4;++step)
                if(!canStand(s,{center.x+d.first*step*.25f,center.y+d.second*step*.25f}))valid=false;
    }
    if(!valid){for(int y=1;y<Size-1;++y)for(int x=1;x<Size-1;++x)s.tiles[index(x,y)]=Grass;for(auto p:Landmarks)s.tiles[index(int(p.x),int(p.y))]=Rock;for(int y=4;y<=6;++y)s.tiles[index(0,y)]=Path;flood(s,index(20,20));}
    s.reachableTiles=0;
    for(int y=1;y<Size-1;++y)for(int x=1;x<Size-1;++x)if(open(s,x,y)) {
        assert(s.flow[index(x,y)]>=0);
        ++s.reachableTiles;
    }
    std::cout<<"Level 1 seed="<<s.seed<<", connected walkable cells="<<s.reachableTiles<<std::endl;
    std::vector<Point> candidates;
    for(int y=1;y<Size-1;++y)for(int x=1;x<Size-1;++x)if(x>=10&&open(s,x,y)&&distance({x+.5f,y+.5f},Camp)>5)candidates.push_back({x+.5f,y+.5f});
    std::shuffle(candidates.begin(),candidates.end(),random);s.enemies.clear();
    for(Point p:candidates){bool free=true;for(int role=1;role<=Story::FinalRole;++role)if(distance(p,Story::HuntCenter(role))<9)free=false;
        for(auto& node:Story::Get().nodes)if(node.p.x>=0&&distance(p,node.p)<3.5f)free=false;
        for(const auto& e:s.enemies)if(distance(e.p,p)<2.5f)free=false;
        if(free){Enemy e;e.p=e.home=p;e.phase=float(random()%100);e.species=p.x>38||(int(p.x+p.y)%4==0)?Combat::Wolf:Combat::Slime;e.hp=e.maxHp=Combat::Details(e.species).hp;s.enemies.push_back(e);}if(s.enemies.size()==72)break;}
    const Point offsets[]={{-1.5f,0},{1.5f,0},{0,1.5f},{0,-1.5f}};
    for(int role=1;role<=Story::FinalRole;++role)for(int i=0;i<(role==1?3:1);++i){auto center=Story::HuntCenter(role);Enemy e;e.role=role;e.species=role==1?Combat::Slime:role;
        e.p=e.home=role>=2?center:Point{center.x+offsets[i].x,center.y+offsets[i].y};e.hp=e.maxHp=Combat::Details(e.species).hp;e.phase=float(i*11);e.cooldown=1;s.enemies.push_back(e);}
    s.drops.clear();s.hazards.clear();
    cacheTerrain(s);
    buildScenery(s);
}
void restart(State& s){
    PERF_SCOPE("level.restart");
    s.player=OpenWorld::VillageSpawn();OpenWorld::ResetVillage();s.direction={1,1};s.xp=s.totalXp=0;s.level=1;s.hp=100;s.points=s.strength=s.vitality=s.guard=0;
    s.potions=0;s.shards=s.kills=s.pickups=s.weapon=0;s.complete=s.dead=s.moving=false;s.statsOpen=s.inventoryOpen=false;
    s.attackCooldown=s.slash=s.invulnerable=s.flowTimer=0;s.floating.clear();std::fill(std::begin(s.held),std::end(s.held),false);
    s.mouseAttack=s.sprinting=false;s.walk=0;s.inventorySelection=0;
    s.titleScreen=s.titleHelp=s.audioOpen=false;s.soundHp=-1;s.soundPhase=-1;
    generate(s);say(s,L"마라 촌장은 광장 서쪽의 큰 저택 안에 있습니다.\n현관에서 E로 입장  ·  E 대화·조사  ·  J 여정 기록");
}
void startAdventure(State& s){
    s.titleScreen=s.titleHelp=false;Audio::Play(Audio::Effect::Quest);FirstLevel::ClearInput();OpenWorld::SetVillagePaused(false);
    say(s,L"달빛마을에 도착했습니다. 노란 표시를 따라 촌장님 집으로 가세요.\nE 집 출입·대화  ·  J 여정 기록");
}
void addXp(State& s,int amount){
    s.totalXp+=amount;
    if(s.level==MaxLevel)return;
    s.xp+=amount;
    while(s.level<MaxLevel&&s.xp>=s.threshold()){
        s.xp-=s.threshold();++s.level;s.points+=2;s.hp=s.maxHp();
        say(s,L"레벨 "+std::to_wstring(s.level)+L" 달성! 최대 체력 +20 · 공격 +3 · 방어 +1\n능력 포인트 2점을 얻었습니다. C를 눌러 배분하세요.");
    }
    if(s.level==MaxLevel)s.xp=0;
    checkComplete(s);
}
void attack(State& s){
    PERF_SCOPE("combat.attack");
    if(s.player.x<7||!s.playerActor.IsEnabled()||s.dead||s.attackCooldown>0||s.statsOpen||s.inventoryOpen||Story::Get().panel!=Story::Panel::None)return;
    s.attackCooldown=.48f;s.slash=.20f;Audio::Play(Audio::Effect::Swing);
    s.slashDirection=s.mouseAttack?s.mouseDirection:s.direction;s.direction=s.slashDirection;
    for(auto& e:s.enemies){if(!e.IsEnabled()||e.hp<=0||!enemyActive(e))continue;float d=distance(e.p,s.player);
        float dot=(e.p.x-s.player.x)*s.slashDirection.x+(e.p.y-s.player.y)*s.slashDirection.y;
        if(d<1.8f&&(d<.5f||dot/d>.20f)&&lineClear(s,s.player,e.p)){
            int damage=std::max(1,s.attack()-(e.species==Combat::StoneWarden?4:e.species==Combat::FinalGuardian?3:0));e.hp-=damage;e.flash=.16f;
            Audio::Play(Audio::Effect::Hit);
            // A successful strike interrupts the telegraphed counterattack.
            if(e.role<2)e.cooldown=std::max(e.cooldown,.3f);
            s.floating.push_back({e.p,std::to_wstring(damage),.8f,true});
            if(e.hp<=0){++s.kills;int reward=e.summoned?0:Combat::Details(e.species).xp;addXp(s,reward);
                if(!e.summoned){s.drops.push_back({e.p,Shard});Story::Get().gold+=e.role==Story::FinalRole?20:e.role>=2?12:e.role?6:3;Story::Get().Kill(e.role);}
                if(reward)s.floating.push_back({e.p,L"EXP +"+std::to_wstring(reward)+L" (자동)",1.5f,false});e.respawn=14;e.windup=0;
                if(e.role>=2)s.hazards.clear();}
        }
    }
}
void pickup(State& s){
    PERF_SCOPE("inventory.pickup");
    if(!s.playerActor.IsEnabled()||s.dead||s.statsOpen||s.inventoryOpen||Story::Get().panel!=Story::Panel::None)return;
    bool picked=false;
    for(auto it=s.drops.begin();it!=s.drops.end();){
        if(it->IsEnabled()&&distance(s.player,it->p)<1.3f&&lineClear(s,s.player,it->p)){
            ++s.pickups;picked=true;
            ++s.shards;Story::Get().Shard();say(s,L"기억 조각을 얻었습니다. 상점에서 판매할 수도 있습니다.");
            it=s.drops.erase(it);
        }else ++it;
    }
    if(!picked&&distance(s.player,Camp)<2.8f) {
        s.hp=s.maxHp();say(s,L"모닥불 곁에서 잠시 쉬었습니다. 체력을 모두 회복했습니다.");
    }
    checkComplete(s);
}
void potion(State& s){
    PERF_SCOPE("inventory.potion");
    if(s.dead)return;
    if(s.potions==0){say(s,L"회복약이 없습니다.");return;}
    if(s.hp==s.maxHp()){say(s,L"체력이 가득 차 있습니다.");return;}
    --s.potions;s.hp=std::min(s.maxHp(),s.hp+50);say(s,L"회복약을 사용했습니다. 체력 +50");
}
void allocate(State& s,unsigned char key){
    PERF_SCOPE("character.allocate_stats");
    if(!s.statsOpen||s.points<=0||s.dead)return;
    if(key=='1'){++s.strength;}else if(key=='2'){++s.vitality;s.hp+=12;}else if(key=='3'){++s.guard;}else return;
    --s.points;say(s,L"능력치가 즉시 반영되었습니다.");
    checkComplete(s);
}
void buy(State& s,int row){
    auto& story=Story::Get();bool smith=story.panel==Story::Panel::Blacksmith;
    if(s.dead||row<0||row>1||(!smith&&story.panel!=Story::Panel::Herbalist))return;
    int cost=smith?(row?70:20):(row?20:8);
    if(smith&&s.weapon>=row+1){story.panelMessage=L"이미 같거나 더 좋은 무기를 장착 중입니다.";return;}
    if(story.gold<cost){Audio::Play(Audio::Effect::Deny);story.panelMessage=L"골드가 부족합니다. 기억 조각을 팔거나 숲의 적을 물리쳐 보세요.";return;}
    if(!story.CanAffordSupply(smith,cost)){Audio::Play(Audio::Effect::Deny);story.panelMessage=smith?L"회복약 구입비 8 G를 남겨야 합니다. 수련검을 먼저 구입하거나 골드를 더 모아 주세요.":L"수련검 구입비 20 G를 남겨야 합니다. 회복약 한 병을 구입하거나 골드를 더 모아 주세요.";return;}
    story.gold-=cost;
    if(smith){s.weapon=row+1;story.panelMessage=row?L"달빛강철검을 장착했습니다. 공격력 +10":L"수련검을 장착했습니다. 공격력 +5";}
    else {s.potions+=row?3:1;story.panelMessage=L"회복약을 구매했습니다. 현재 "+std::to_wstring(s.potions)+L"병";}
    story.Purchased(smith);
}
void sell(State& s){
    auto& story=Story::Get();if(story.panel!=Story::Panel::Blacksmith&&story.panel!=Story::Panel::Herbalist)return;
    if(!s.shards){story.panelMessage=L"판매할 기억 조각이 없습니다.";return;}
    int value=s.shards*2;story.gold+=value;s.shards=0;story.panelMessage=std::to_wstring(value)+L" G를 받았습니다. 퀘스트 조사 기록은 남아 있습니다.";
}
bool campaignKey(State& s,unsigned char key){
    auto& story=Story::Get();using Story::Panel;
    if(story.panel==Panel::None)return false;
    if(story.panel==Panel::Memory){
        if(key=='k')story.CloseMemories();
        else if(key=='['||key==']')story.SelectMemory(key==']'?1:-1);
        else if(key==8)story.TurnMemory(-1);
        else if(key==13||key==' '||key=='e')story.ReadNext();
        Audio::Play(Audio::Effect::Click);ClearInput();return true;
    }
    s.mouseAttack=false;
    if(story.panel==Panel::Journal&&(key=='['||key==']')){int page=story.journalPage<0?(story.QuestNumber()-1)/5:story.journalPage;story.journalPage=std::max(0,std::min(3,page+(key==']'?1:-1)));return true;}
    if(story.panel==Panel::LakePuzzle||story.panel==Panel::TemplePuzzle){
        if(key=='h'){story.hintVisible=!story.hintVisible;return true;}
        if(key=='r'){story.puzzleStep=0;story.wheels={{0,0,0}};story.panelMessage=L"처음부터 다시 맞춰 보세요.";return true;}
    }
    if(key=='j'&&story.panel==Panel::Journal){story.panel=Panel::None;ClearInput();return true;}
    if(story.panel==Panel::Blacksmith||story.panel==Panel::Herbalist){if(key=='1'||key=='2')buy(s,key-'1');if(key=='3')sell(s);}
    else if(story.panel==Panel::LakePuzzle&&key>='1'&&key<='3')story.Rune(key-'1');
    else if(story.panel==Panel::TemplePuzzle){if(key>='1'&&key<='3')story.Turn(key-'1');if(key==13)story.SubmitTemple();}
    else if(story.panel==Panel::EndingChoice&&key>='1'&&key<='4')story.Choose(key-'1');
    else if(story.panel==Panel::Ending&&key==13){story.NextEnding();ClearInput();}
    return true;
}
Point screen(Point p,Point camera){Point v=iso(p);return {v.x-camera.x,v.y-camera.y};}
void rectangle(Renderer& r,float x,float y,float w,float h,float red,float green,float blue,float alpha=1){
    r.DrawSolidQuad(x,y,x+w,y,x+w,y+h,x,y+h,red,green,blue,alpha);
}
void label(Renderer& r,float x,float y,const std::wstring& text,float red=.93f,float green=.94f,float blue=.90f){r.DrawText(x,y,text.c_str(),red,green,blue,1);}
}
void Initialize(){if(game)return;game.reset(new State);auto seed=Performance::Environment("SG_SEED","");if(!seed.empty())game->rng.seed(static_cast<unsigned>(std::stoul(seed)));game->models.Load();std::wcout<<game->models.Status()<<std::endl;configureScene(*game);OpenWorld::MountVillage(game->world);restart(*game);
    if(Performance::Environment("SG_WORLD_SELFTEST","0")=="1"){
        auto& s=*game;
        int checks=0;auto require=[&](bool ok){++checks;if(!ok){std::cerr<<"Open-world check failed: "<<checks<<std::endl;throw std::runtime_error("Open-world traversal regression");}};
        for(int seed=0;seed<12;++seed){
            s.rng.seed(seed);generate(s);s.player=OpenWorld::VillageSpawn();
            s.xp=23;s.potions=7;s.shards=3;
            std::vector<Point> route={OpenWorld::VillageWorldPoint({20.475f,20.475f}),OpenWorld::VillageWorldPoint({21.5f,18}),OpenWorld::VillageWorldPoint({20.475f,15.525f}),OpenWorld::VillageWorldPoint({18,14.5f}),OpenWorld::VillageWorldPoint({18,10}),OpenWorld::VillageWorldPoint({18,5.5f}),{-.1f,5.5f},{.1f,5.5f},{20.5f,5.5f},Camp,{20.5f,5.5f},{-.1f,5.5f},OpenWorld::VillageWorldPoint({18,5.5f}),OpenWorld::VillageWorldPoint({18,14.5f}),OpenWorld::VillageWorldPoint({20.475f,15.525f}),OpenWorld::VillageWorldPoint({21.5f,18}),OpenWorld::VillageWorldPoint({20.475f,20.475f}),OpenWorld::VillageSpawn()};
            for(auto target:route){
                for(int step=0;distance(s.player,target)>.015f&&step<3000;++step){
                    float d=distance(s.player,target),speed=std::min(3.7f,d/.016f);
                    move(s,s.player,{(target.x-s.player.x)/d*speed,(target.y-s.player.y)/d*speed},.016f);
                }
                require(distance(s.player,target)<.02f);
            }
            require(s.xp==23&&s.potions==7&&s.shards==3);
            require(!canStand(s,{-0.1f,15.f})&&!canStand(s,{0.1f,15.f}));
            for(auto& e:s.enemies)require(e.home.x>=10&&canStand(s,e.home));
            for(auto p:Landmarks)require(!canStand(s,p));
            flood(s,index(20,20));
            for(auto target:{Point{40.5f,5.5f},Point{40.5f,40.5f},Point{74.5f,40.5f},Point{40.5f,74.5f}})
                require(s.flow[index(int(target.x),int(target.y))]>=0&&canStand(s,target));
            for(auto& node:Story::Get().nodes)if(node.p.x>=0)require(s.flow[index(int(node.p.x),int(node.p.y))]>=0&&canStand(s,node.p));
            for(int role=1;role<=Story::FinalRole;++role){auto target=Story::HuntCenter(role);require(s.flow[index(int(target.x),int(target.y))]>=0&&canStand(s,target));}
            s.player={-.5f,5.5f};KeyDown('d');KeyDown('s');
            for(int frame=0;frame<30;++frame)Update(.016f);
            require(s.player.x>0&&s.player.x<7);require(OpenWorld::Facing(s.direction)==3);KeyUp('d');KeyUp('s');
            KeyDown('a');KeyDown('w');KeyDown('c');auto paused=s.player;Update(.04f);
            require(distance(paused,s.player)==0);KeyUp('c');KeyDown('c');KeyUp('c');
            for(int frame=0;frame<30;++frame)Update(.016f);
            require(s.player.x<0);require(OpenWorld::Facing(s.direction)==2);KeyUp('a');KeyUp('w');
            require(s.xp==23&&s.potions==7&&s.shards==3);
        }
        require(OpenWorld::Facing({-1,-1})==1&&OpenWorld::Facing({1,1})==0);
        const Point directions[]={{1,1},{1,0},{1,-1},{0,-1},{-1,-1},{-1,0},{-1,1},{0,1}};
        for(int i=0;i<8;++i)require(OpenWorld::Facing8(directions[i])==i);
        const unsigned char diagonalKeys[][2]={{'w','d'},{'w','a'},{'s','d'},{'s','a'}};
        const int expectedFacing[]={3,5,1,7};
        for(int i=0;i<4;++i){
            s.player={-18,5.5f};Point before=s.player;
            KeyDown(diagonalKeys[i][0]);KeyDown(diagonalKeys[i][1]);Update(.016f);
            require(OpenWorld::Facing8(s.direction)==expectedFacing[i]);
            require(std::abs(distance(before,s.player)-OpenWorld::WalkSpeed*.016f)<.0001f);
            KeyUp(diagonalKeys[i][0]);KeyUp(diagonalKeys[i][1]);Update(.016f);
            require(!s.moving&&OpenWorld::Facing8(s.direction)==expectedFacing[i]);
        }
        std::cout<<"EIGHT_DIRECTION_INPUT_SELFTEST PASS: diagonal key pairs, normalized speed, stop facing\n";
        ClearInput();s.player={-18,5.5f};KeyDown('d');KeyDown('s');Point startWalk=s.player;Update(.04f);float walking=distance(startWalk,s.player);
        s.player=startWalk;SetSprinting(true);Update(.04f);float running=distance(startWalk,s.player);
        require(std::abs(walking-OpenWorld::WalkSpeed*.04f)<.0001f&&std::abs(running-OpenWorld::RunSpeed*.04f)<.0001f);
        SetSprinting(false);s.player=startWalk;Update(.04f);require(std::abs(distance(startWalk,s.player)-walking)<.0001f);
        KeyDown('c');KeyUp('c');SetSprinting(true);auto stopped=s.player;Update(.04f);require(distance(stopped,s.player)==0);
        require(DismissPanels());require(!s.sprinting&&!s.moving&&!s.held['d']&&!s.held['s']);
        for(int i=0;i<4;++i){s.player={-18,5.5f};SetSprinting(true);KeyDown(diagonalKeys[i][0]);KeyDown(diagonalKeys[i][1]);auto before=s.player;Update(.016f);
            require(std::abs(distance(before,s.player)-OpenWorld::RunSpeed*.016f)<.0001f);ClearInput();}
        std::cout<<"SPRINT_INPUT_SELFTEST PASS: walk/run/release speed, normalized diagonals, pause and input reset\n";
        OpenWorld::VillageLayoutSelfTest();
        // Validate access from the old square to the new western and southern districts.
        constexpr int villageSize=180;
        constexpr float minX=-180.f,minY=-8.25f;
        std::array<bool,villageSize*villageSize> visited{};std::queue<int> pending;
        auto gridIndex=[&](Point p){return int(p.y-minY)*villageSize+int(p.x-minX);};
        const int start=gridIndex(OpenWorld::VillageSpawn());visited[start]=true;pending.push(start);
        while(!pending.empty()){
            int id=pending.front();pending.pop();int x=id%villageSize,y=id/villageSize;
            Point from={minX+x+.5f,minY+y+.5f};
            for(auto d:{Point{1,0},Point{-1,0},Point{0,1},Point{0,-1}}){
                int nx=x+int(d.x),ny=y+int(d.y);if(nx<0||ny<0||nx>=villageSize||ny>=villageSize)continue;
                Point to={from.x+d.x,from.y+d.y};int next=ny*villageSize+nx;
                if(!visited[next]&&canStand(s,to)&&canStand(s,{from.x+d.x*.5f,from.y+d.y*.5f})){
                    visited[next]=true;pending.push(next);
                }
            }
        }
        for(auto layout:{Point{-17,48},Point{-32,64},Point{32,64}})require(visited[gridIndex(OpenWorld::VillageWorldPoint(layout))]);
        for(auto target:OpenWorld::VillageInteractionPoints()){
            bool reachable=false;
            int tx=int(target.x-minX),ty=int(target.y-minY);
            for(int y=ty-1;y<=ty+1;++y)for(int x=tx-1;x<=tx+1;++x){
                if(x<0||y<0||x>=villageSize||y>=villageSize)continue;
                Point p={minX+x+.5f,minY+y+.5f};
                if(visited[y*villageSize+x]&&distance(p,target)<1.1f)reachable=true;
            }
            if(!reachable)std::cerr<<"Unreachable village interaction: "<<target.x<<','<<target.y<<"\n";
            require(reachable);
        }
        std::cout<<"CERAMIC_VILLAGE_ACCESS PASS: 180 by 180 world units, NPCs, herbs and bell reachable\n";
        OpenWorld::MayorHouseSelfTest();
        OpenWorld::VillageLivingSelfTest();
        OpenWorld::VillageQuestSelfTest();
        Story::SelfTest();Story::NarrativeSelfTest();combatSelfTest(s);campaignIntegrationTest(s);
        ClearInput();s.statsOpen=s.inventoryOpen=s.dead=false;s.level=1;s.vitality=0;s.hp=25;s.potions=3;s.points=2;
        for(auto size:{Point{960,640},Point{1600,1000},Point{2880,1659}}){
            int w=int(size.x),h=int(size.y);float ui=GameUI::Scale(w,h);
            auto title=GameUI::PlayerNameBounds();
            require(std::abs((title.w*ui)/(title.h*ui)-GameUI::HeadingAspect(10))<.00001f);
            require(title.x>=89&&title.x+title.w<=338&&title.y>=-43&&title.y+title.h<=-4);
            auto quest=GameUI::QuestHeadingBounds();require(std::abs((quest.w*ui)/(quest.h*ui)-GameUI::HeadingAspect(11))<.00001f);
            require(quest.x>=15&&quest.x+quest.w<=250&&quest.y>=-40&&quest.y+quest.h<=-6);
            auto click=[&](int slot){int x=int(w*.5f+(-226+slot*92+42)*ui),y=int(h-82*ui);
                MouseButton(true,x,y,w,h);MouseButton(false,x,y,w,h);};
            s.hp=25;s.potions=3;
            click(0);require(s.hp==75&&s.potions==2&&!s.mouseAttack);
            click(0);require(s.hp==s.maxHp()&&s.potions==1);
            click(0);require(s.hp==s.maxHp()&&s.potions==1);
            click(3);require(s.statsOpen&&!s.inventoryOpen);
            click(4);require(s.inventoryOpen&&!s.statsOpen);
            click(4);require(!s.inventoryOpen&&!s.statsOpen);
        }
        KeyDown('c');KeyUp('c');KeyDown('2');KeyUp('2');require(s.maxHp()==112&&s.hp==112&&s.points==1);
        std::cout<<"HUD_INPUT_SELFTEST PASS: clickable slots at three resolutions, potion recovery/clamp/count, dialogs, vitality maximum HP\n";
        std::cout<<"HUD_TITLE_ASPECT_SELFTEST PASS: player and quest title artwork ratios at three resolutions, contained in their own header areas\n";
        for(auto size:{Point{960,640},Point{1600,1000},Point{2880,1659}}){
            int w=int(size.x),h=int(size.y);float ui=GameUI::Scale(w,h);
            auto click=[&](GameUI::Rect area){int x=int(w*.5f+(area.x+area.w*.5f)*ui),y=int(h*.5f-(area.y+area.h*.5f)*ui);MouseButton(true,x,y,w,h);MouseButton(false,x,y,w,h);};
            ClearInput();s.statsOpen=true;s.inventoryOpen=false;s.points=3;s.strength=s.vitality=s.guard=0;s.hp=100;
            click(GameUI::StatButton(0));click(GameUI::StatButton(1));click(GameUI::StatButton(2));require(s.strength==1&&s.vitality==1&&s.guard==1&&s.points==0&&s.hp==112);
            click(GameUI::StatButton(0));require(s.strength==1&&s.points==0);click(GameUI::CloseButton());require(!s.statsOpen);
            s.inventoryOpen=true;s.potions=2;s.hp=20;click(GameUI::InventorySlot(0));click(GameUI::UseButton());require(s.hp==70&&s.potions==1);
            click(GameUI::UseButton());click(GameUI::UseButton());require(s.hp==s.maxHp()&&s.potions==0);
            s.hp=10;click(GameUI::UseButton());require(s.hp==10&&s.potions==0);click(GameUI::InventorySlot(2));require(s.inventorySelection==2);
            MouseButton(true,w/2,h/2,w,h);MouseButton(false,w/2,h/2,w,h);require(!s.mouseAttack);
            require(DismissPanels()&&!s.inventoryOpen);
            for(auto anchor:{Point{0,0},Point{5000,5000},Point{-5000,-5000},Point{100,-8000}}){auto marker=GameUI::PlaceMarker(w,h,anchor);
                require(std::abs(marker.p.x)<w*.5f&&std::abs(marker.p.y)<h*.5f);}
        }
        std::cout<<"PANELS_INPUT_SELFTEST PASS: stat allocation/empty points, potion use/clamp/empty, selection, close, click blocking, marker bounds at three sizes\n";
        cameraSelfTest(s);titleSelfTest(s);audioUiSelfTest(s);narrativeUiSelfTest(s);suppliesAndDialogueSelfTest(s);
        std::cout<<"OPEN_WORLD_SELFTEST PASS: 12 seeds, continuous round trips, expanded forest roads and village districts, boundary collision, spawn clearance, persistent inventory"<<std::endl;
        restart(s);
    }
    if(Performance::Environment("SG_NARRATIVE_SELFTEST","0")=="1"){Story::NarrativeSelfTest();narrativeUiSelfTest(*game);}
    auto scene=Performance::Environment("SG_BENCHMARK_SCENE","");
    if(scene=="forest")game->player=Camp;
    auto facing=Performance::Environment("SG_FACING","");
    if(facing=="back")game->direction={-1,-1};
    if(facing=="left")game->direction={-1,1};
    if(facing=="right")game->direction={1,-1};
    if(facing=="front-left")game->direction={0,1};
    if(facing=="front-right")game->direction={1,0};
    if(facing=="back-left")game->direction={-1,0};
    if(facing=="back-right")game->direction={0,-1};
    if(scene=="shrine")game->player={28.5f,24.5f};
    if(scene=="expanded")game->player={40.5f,40.5f};
    if(scene=="district")game->player=OpenWorld::VillageWorldPoint({-16,48});
    if(scene=="lake")game->player=OpenWorld::VillageWorldPoint({23,20});
    if(scene=="residential")game->player=OpenWorld::VillageWorldPoint({14,17.5f});
    if(scene=="gateway")game->player={0,5.5f};
    if(scene=="stats"){game->statsOpen=true;game->level=3;game->points=3;game->strength=2;game->vitality=1;game->guard=1;game->xp=18;game->hp=126;}
    if(scene=="inventory"){game->inventoryOpen=true;game->potions=5;game->shards=12;game->weapon=1;game->hp=64;game->player=OpenWorld::PreviewQuest(2);}
    if(scene=="herb")game->player=OpenWorld::PreviewQuest(1);
    if(scene=="quest-bell")game->player=OpenWorld::PreviewQuest(2);
    if(scene=="quest-edge")game->player=OpenWorld::PreviewQuest(3);
    if(scene=="well")game->player=OpenWorld::VillageLandmarkView("VillageWell");
    if(scene=="ruins")game->player=OpenWorld::VillageLandmarkView("AncientArch");
    if(scene=="market")game->player=OpenWorld::VillageLandmarkView("WestMarket");
    if(scene=="windmill")game->player=OpenWorld::VillageLandmarkView("WestWindmill");
    if(scene=="gate")game->player=OpenWorld::VillageLandmarkView("VillageGate");
    if(scene=="fountain")game->player=OpenWorld::VillageLandmarkView("SouthFountain");
    if(scene=="pavilion")game->player=OpenWorld::VillageLandmarkView("GardenPavilion");
    if(scene=="blacksmith"||scene=="herbalist"){int id=scene=="blacksmith"?Story::Smith:Story::Orin;game->player=Story::Get().npc[id];Story::Get().Talk(id);}
    if(scene=="lake-puzzle"){auto& story=Story::Get();story.phase=Story::LakeSeal;game->player=story.nodes[3].p;story.Interact(game->player);}
    if(scene=="temple-puzzle"){auto& story=Story::Get();story.phase=Story::TempleSeal;game->player=story.nodes[7].p;story.Interact(game->player);}
    if(scene=="temple-floor"||scene=="temple-floor-front"||scene=="temple-floor-back"||scene=="temple-floor-left"||scene=="temple-floor-right"){
        game->player=OpenWorld::VillageStructurePoint("AncientArch");
        if(scene=="temple-floor-front")game->player.y+=.45f;if(scene=="temple-floor-back")game->player.y-=.45f;
        if(scene=="temple-floor-left")game->player.x-=.45f;if(scene=="temple-floor-right")game->player.x+=.45f;
    }
    if(scene=="forge")game->player=OpenWorld::VillageLandmarkView("BlacksmithForge");
    if(scene=="guardian"||scene=="guardian-enraged"||scene=="boss-moss"||scene=="boss-wolf"||scene=="boss-stone"||scene=="boss-thorn"){
        int role=scene=="boss-moss"?2:scene=="boss-wolf"?3:scene=="boss-stone"?4:scene=="boss-thorn"?5:Story::FinalRole;
        Story::Get().phase=role==Story::FinalRole?Story::Guardian:Story::Watchers;auto p=Story::HuntCenter(role);game->player={p.x-3,p.y+1};game->weapon=2;game->level=4;game->hp=game->maxHp();
        for(auto& e:game->enemies)if(e.role==role){if(scene=="guardian-enraged"){e.hp=e.maxHp/4;e.action=4;}if(scene=="boss-stone")e.action=1;scheduleAttack(*game,e);}
    }
    if(scene=="wolves"||scene=="slimes"){for(auto& e:game->enemies)if(!e.role&&e.species==(scene=="wolves"?Combat::Wolf:Combat::Slime)){Point p{e.p.x-1.5f,e.p.y};if(canStand(*game,p)){game->player=p;game->weapon=1;break;}}}
    if(scene=="memory-fountain")game->player=OpenWorld::VillageLandmarkView("MemoryFountain");
    if(scene=="mayor-house")game->player=OpenWorld::MayorDoor();
    if(scene=="mayor-interior"||scene=="mayor-dialogue"){
        game->player=OpenWorld::MayorDoor();OpenWorld::TryMayorDoor(game->player);
        if(scene=="mayor-dialogue"){game->player=Story::Get().npc[Story::Mara];game->player.x+=.75f;game->player.y-=.1f;Point view=OpenWorld::ViewCamera(game->player);OpenWorld::SyncVillage(game->player,view,0,false);OpenWorld::VillageInteract();}
    }
    if(scene=="boss-quest")Story::Get().phase=Story::Watchers;
    if(scene=="npc-lineup")game->npcGallery=true;
    if(scene=="ending-choice"||scene=="ending"){auto& story=Story::Get();story.phase=Story::Decision;story.support=5;story.testimonies=31;game->player=story.nodes[8].p;story.Interact(game->player);if(scene=="ending")story.Choose(3);}
    if(scene=="ending-stop"||scene=="ending-keep"||scene=="ending-release"){auto& story=Story::Get();story.phase=Story::Decision;story.support=5;story.testimonies=31;game->player=story.nodes[8].p;story.Interact(game->player);story.Choose(scene=="ending-stop"?0:scene=="ending-keep"?1:2);}
    if(scene=="journal"){auto& story=Story::Get();story.phase=Story::Council;story.panel=Story::Panel::Journal;}
    if(scene=="reeds"){auto& story=Story::Get();story.phase=Story::Reeds;game->player=story.nodes[1].p;}
    if(scene=="records"){auto& story=Story::Get();story.phase=Story::Records;game->player=story.nodes[4].p;}
    if(scene=="footprints"){Story::Get().phase=Story::Footprints;game->player=Story::Get().nodes[9].p;}
    if(scene=="oath"){Story::Get().phase=Story::Oath;game->player=Story::Get().nodes[15].p;}
    if(scene=="names"||scene=="names-lit"){auto& story=Story::Get();story.phase=Story::Names;game->player={story.nodes[19].p.x+.6f,story.nodes[19].p.y+1.5f};
        if(scene=="names-lit"){story.Interact(story.nodes[18].p);story.Interact(story.nodes[20].p);}}
    if(scene=="bell-front"||scene=="bell-back"){auto p=OpenWorld::VillageWorldPoint(OpenWorld::BellLayout());game->player={p.x+(scene=="bell-front"?.85f:-.85f),p.y+(scene=="bell-front"?.85f:-.85f)};}
    if(scene=="quest-log"){Story::Get().phase=Story::Names;Story::Get().panel=Story::Panel::Journal;}
    if(scene=="shop-reserve"||scene=="shop-budget-ready"){
        auto& story=Story::Get();story.phase=Story::Outfit;story.gold=scene=="shop-reserve"?72:78;
        game->player=story.npc[Story::Smith];story.Talk(Story::Smith);
    }
    if(scene=="memory-rules"||scene=="memory-mayor"||scene=="memory-boss"||scene=="memory-name"){
        auto& story=Story::Get();story.Remember(scene=="memory-rules"?Story::Memory::War:scene=="memory-mayor"?Story::Memory::Mayor:scene=="memory-boss"?Story::Memory::Watch:Story::Memory::RestoredName);story.OpenMemories();}
    if(scene=="memory-costs"){auto& story=Story::Get();story.phase=Story::Decision;story.testimonies=31;story.support=5;story.panel=Story::Panel::EndingChoice;}
    if(scene=="after-stop"||scene=="after-keep"||scene=="after-release"||scene=="after-share"){
        auto& story=Story::Get();story.phase=Story::Decision;story.testimonies=31;story.support=5;story.panel=Story::Panel::EndingChoice;
        story.Choose(scene=="after-stop"?0:scene=="after-keep"?1:scene=="after-release"?2:3);story.panel=Story::Panel::None;
        auto p=story.nodes[8].p;game->player={p.x+.7f,p.y+.7f};game->noticeTimer=0;
    }
    if(scene=="echoes"){Story::Get().phase=Story::Echoes;auto center=Story::HuntCenter(1);game->player={center.x-3,center.y};game->weapon=1;}
    if(!scene.empty()&&scene!="village")game->noticeTimer=0;
    game->titleScreen=scene=="start-screen"||scene=="title-help"||(Performance::Environment("SG_BENCHMARK_FRAMES","0")=="0"&&Performance::Environment("SG_CHARACTER_STUDIO","0")!="1");
    game->titleHelp=scene=="title-help";
    if(scene=="sound-settings")game->audioOpen=true;
}
void DrawDecoration(Renderer& r,int model,float x,float y,float scale){if(game){
    if(model==53)r.DrawGlow(x,y+50*scale,45*scale,.45f,.96f,1,.24f+.025f*std::sin(game->time*1.6f));
    game->models.Draw(r,model,x,y,scale);
}}
void Shutdown(){game.reset();}
SceneGraph* GetSceneGraph(){return game?&game->scene:nullptr;}
void KeyDown(unsigned char key){
    if(!game)return;State& s=*game;
    if(key=='m'){Audio::ToggleMute();return;}
    if(key=='o'){s.audioOpen=!s.audioOpen;ClearInput();Audio::Play(s.audioOpen?Audio::Effect::Open:Audio::Effect::Close);return;}
    if(s.audioOpen){auto v=Audio::GetSettings();if(key=='1')Audio::SetMusicVolume(v.music-.1f);if(key=='2')Audio::SetMusicVolume(v.music+.1f);
        if(key=='3')Audio::SetEffectsVolume(v.effects-.1f);if(key=='4'){Audio::SetEffectsVolume(v.effects+.1f);Audio::Play(Audio::Effect::Click);}return;}
    if(s.titleScreen){if(key==13||key==' ')startAdventure(s);return;}
    if(key=='k'&&!s.dead){auto& story=Story::Get();if(story.panel==Story::Panel::Memory)story.CloseMemories();
        else if(story.panel==Story::Panel::None||story.panel==Story::Panel::Journal){s.statsOpen=s.inventoryOpen=false;if(!story.OpenMemories())say(s,L"아직 발견한 기억이 없습니다.");}
        ClearInput();return;}
    if(s.held[key])return;s.held[key]=true;
    if(campaignKey(s,key))return;
    if(key=='r'){
        if(s.dead){s.dead=false;s.hp=s.maxHp();OpenWorld::LeaveMayorHouse();s.player=OpenWorld::VillageSpawn();s.invulnerable=3;ClearInput();say(s,L"마을에서 깨어났습니다. 퀘스트와 구매한 장비는 그대로입니다.");}
        else if(Story::Get().phase==Story::Finished)restart(s);
        else say(s,L"모험을 계속하세요. 쓰러졌을 때 R로 마을에서 회복할 수 있습니다.");return;
    }
    if(key=='t'){say(s,Story::Get().Objective()+L"\n노란 다이아몬드를 따라가세요. 마을 북쪽 길 ↔ 숲 서쪽 길로 이어집니다.");return;}
    if(key=='j'&&!s.dead){s.statsOpen=s.inventoryOpen=false;Story::Get().journalPage=-1;Story::Get().panel=Story::Panel::Journal;ClearInput();return;}
    if(key=='c'){s.statsOpen=!s.statsOpen;s.inventoryOpen=false;s.mouseAttack=false;return;}
    if(key=='i'){s.inventoryOpen=!s.inventoryOpen;s.statsOpen=false;s.mouseAttack=false;return;}
    if(key=='e'&&!s.dead&&!s.statsOpen&&!s.inventoryOpen){
        Audio::Play(Audio::Effect::Click);
        if(OpenWorld::TryMayorDoor(s.player)){s.noticeTimer=0;ClearInput();return;}
        if(!Story::Get().Interact(s.player)){if(s.player.x<0){s.noticeTimer=0;OpenWorld::VillageInteract();}else pickup(s);}
        if(Story::Get().panel!=Story::Panel::None)ClearInput();
    }
    if(key=='q')potion(s);if(key==' ')attack(s);allocate(s,key);
}
void KeyUp(unsigned char key){if(game)game->held[key]=false;}
void ClearInput(){if(game){std::fill(std::begin(game->held),std::end(game->held),false);game->mouseAttack=false;game->moving=game->sprinting=false;}}
void SetSprinting(bool held){if(game)game->sprinting=held&&!game->titleScreen&&!game->audioOpen;}
bool DismissPanels(){if(game&&Story::Get().panel==Story::Panel::Memory&&!game->audioOpen){Story::Get().CloseMemories();ClearInput();return true;}if(game&&game->audioOpen){game->audioOpen=false;ClearInput();Audio::Play(Audio::Effect::Close);return true;}if(game&&game->titleScreen&&game->titleHelp){game->titleHelp=false;return true;}if(!game||(!game->statsOpen&&!game->inventoryOpen&&Story::Get().panel==Story::Panel::None))return false;game->statsOpen=game->inventoryOpen=false;Story::Get().panel=Story::Panel::None;ClearInput();return true;}
void MouseMove(int x,int y,int width,int height){
    if(!game||!game->titleScreen)return;
    float ui=GameUI::Scale(width,height),px=(x-width*.5f)/ui,py=(height*.5f-y)/ui;
    game->titleHover=GameUI::StartButton().contains(px,py)?1:GameUI::TitleHelpButton().contains(px,py)?2:0;
}
void MouseButton(bool pressed,int x,int y,int width,int height){
    if(!game)return;State& s=*game;
    float scale=GameUI::Scale(width,height),px=(x-width*.5f)/scale,py=(height*.5f-y)/scale;
    if(s.audioOpen){s.mouseAttack=false;if(!pressed)return;
        if(GameUI::CloseButton().contains(px,py)){s.audioOpen=false;ClearInput();Audio::Play(Audio::Effect::Close);return;}
        auto v=Audio::GetSettings();
        if(GameUI::MusicDown().contains(px,py))Audio::SetMusicVolume(v.music-.1f);
        else if(GameUI::MusicUp().contains(px,py))Audio::SetMusicVolume(v.music+.1f);
        else if(GameUI::EffectsDown().contains(px,py))Audio::SetEffectsVolume(v.effects-.1f);
        else if(GameUI::EffectsUp().contains(px,py))Audio::SetEffectsVolume(v.effects+.1f);
        else if(GameUI::MuteButton().contains(px,py))Audio::ToggleMute();
        Audio::Play(Audio::Effect::Click);return;
    }
    if(GameUI::SoundButton(width,height).contains(px,py)){s.mouseAttack=false;if(pressed){s.audioOpen=true;ClearInput();Audio::Play(Audio::Effect::Open);}return;}
    if(s.titleScreen){s.mouseAttack=false;if(pressed){float ui=GameUI::Scale(width,height),px=(x-width*.5f)/ui,py=(height*.5f-y)/ui;
        if(GameUI::StartButton().contains(px,py))startAdventure(s);else if(GameUI::TitleHelpButton().contains(px,py))s.titleHelp=!s.titleHelp;}return;}
    auto& story=Story::Get();using Story::Panel;
    if(story.panel==Panel::None&&!s.statsOpen&&!s.inventoryOpen&&!s.dead&&story.UnreadMemories()>0&&GameUI::MemoryNoticeButton(width,height).contains(px,py)){
        s.mouseAttack=false;if(pressed){story.OpenMemories();ClearInput();}return;
    }
    if(story.panel!=Panel::None){
        s.mouseAttack=false;if(!pressed)return;
        float scale=GameUI::Scale(width,height),px=(x-width*.5f)/scale,py=(height*.5f-y)/scale;
        if(GameUI::CloseButton().contains(px,py)){DismissPanels();return;}
        if(story.panel==Panel::Memory){
            if(GameUI::MemoryOlder().contains(px,py))story.SelectMemory(-1);
            else if(GameUI::MemoryNewer().contains(px,py))story.SelectMemory(1);
            else if(GameUI::MemoryBack().contains(px,py))story.TurnMemory(-1);
            else if(GameUI::ContinueButton().contains(px,py))story.ReadNext();
            Audio::Play(Audio::Effect::Click);ClearInput();return;
        }
        if(story.panel==Panel::Journal&&GameUI::MemoryOpen().contains(px,py)){story.OpenMemories();ClearInput();return;}
        if(story.panel==Panel::Journal){if(GameUI::JournalPrev().contains(px,py))campaignKey(s,'[');if(GameUI::JournalNext().contains(px,py))campaignKey(s,']');return;}
        if(story.panel==Panel::LakePuzzle||story.panel==Panel::TemplePuzzle){
            if(GameUI::PuzzleResetButton().contains(px,py)){campaignKey(s,'r');return;}
            if(GameUI::PuzzleHintButton().contains(px,py)){campaignKey(s,'h');return;}
        }
        if(story.panel==Panel::Blacksmith||story.panel==Panel::Herbalist){for(int row=0;row<2;++row)if(GameUI::ShopBuyButton(row).contains(px,py))buy(s,row);if(GameUI::SellButton().contains(px,py))sell(s);}
        else if(story.panel==Panel::LakePuzzle){for(int i=0;i<3;++i)if(GameUI::RuneButton(i).contains(px,py))story.Rune(i);}
        else if(story.panel==Panel::TemplePuzzle){for(int i=0;i<3;++i){if(GameUI::WheelButton(i).contains(px,py))story.Turn(i);if(GameUI::WheelBackButton(i).contains(px,py))story.Turn(i,-1);}if(GameUI::TempleSubmit().contains(px,py))story.SubmitTemple();}
        else if(story.panel==Panel::EndingChoice){for(int i=0;i<4;++i)if(GameUI::EndingButton(i).contains(px,py))story.Choose(i);}
        else if(story.panel==Panel::Ending){if(GameUI::ContinueButton().contains(px,py)){story.NextEnding();ClearInput();}else if(GameUI::MemoryBack().contains(px,py))story.endingPage=std::max(0,story.endingPage-1);}
        return;
    }
    // The illustrated action slots support both keyboard and mouse input.
    float ui=GameUI::Scale(width,height),buttonX=(x-width*.5f)/ui+226,buttonY=(height-y)/ui-22;
    if(buttonX>=0&&buttonX<452&&buttonY>=0&&buttonY<=94){
        int slot=int(buttonX/92);
        if(slot<5&&buttonX-slot*92<=84){
            s.mouseAttack=false;
            if(pressed){const unsigned char shortcuts[]={'q',' ','e','c','i'};auto key=shortcuts[slot];
                if(!s.held[key]){KeyDown(key);KeyUp(key);}}
            return;
        }
    }
    if(s.statsOpen||s.inventoryOpen){
        s.mouseAttack=false;
        if(!pressed)return;
        float px=(x-width*.5f)/ui,py=(height*.5f-y)/ui;
        if(GameUI::CloseButton().contains(px,py)){DismissPanels();return;}
        if(s.statsOpen){for(int i=0;i<3;++i)if(GameUI::StatButton(i).contains(px,py))allocate(s,static_cast<unsigned char>('1'+i));}
        else{
            for(int i=0;i<8;++i)if(GameUI::InventorySlot(i).contains(px,py))s.inventorySelection=i;
            if(s.inventorySelection==0&&GameUI::UseButton().contains(px,py))potion(s);
        }
        return;
    }
    s.mouseAttack=pressed&&!s.dead&&!s.statsOpen&&!s.inventoryOpen;
    if(!s.mouseAttack)return;
    // Invert the current camera, including the manor view and fixed interior camera.
    float zoom=OpenWorld::ViewZoom(s.player);Point camera=OpenWorld::ViewCamera(s.player),anchor=screen(s.player,camera);
    float sx=(x-width*.5f)/zoom-anchor.x,sy=(height*.5f-y)/zoom-anchor.y;
    Point direction={sx/84.f-sy/42.f,-sx/84.f-sy/42.f};
    float length=std::hypot(direction.x,direction.y);
    if(length>.01f)s.mouseDirection={direction.x/length,direction.y/length};
    attack(s);
}
namespace {
void cameraSelfTest(State& s){
    auto require=[](bool ok){if(!ok)throw std::runtime_error("Collision camera regression");};
    restart(s);s.invulnerable=1000;
    auto push=[&](Point start,unsigned char a,unsigned char b,Point direction){
        s.player=start;require(canStand(s,start));ClearInput();KeyDown(a);KeyDown(b);
        for(int frame=0;frame<100;++frame)Update(.04f);ClearInput();
        Point stopped=s.player,view=OpenWorld::ViewCamera(stopped);float zoom=OpenWorld::ViewZoom(stopped);
        require(!canStand(s,{stopped.x+direction.x*OpenWorld::WalkSpeed*.04f,stopped.y+direction.y*OpenWorld::WalkSpeed*.04f}));
        KeyDown(a);KeyDown(b);for(int frame=0;frame<40;++frame){Update(.04f);require(distance(stopped,s.player)<.0001f);
            require(distance(view,OpenWorld::ViewCamera(s.player))<.0001f&&std::abs(zoom-OpenWorld::ViewZoom(s.player))<.0001f);}ClearInput();
    };
    push(OpenWorld::MayorDoor(),'a','w',{-1,0});push({11.5f,14.5f},'d','s',{1,0});
    s.player=OpenWorld::MayorDoor();require(OpenWorld::TryMayorDoor(s.player));push(s.player,'d','s',{1,0});
    OpenWorld::LeaveMayorHouse();s.player=Camp;auto p=s.player,view=OpenWorld::ViewCamera(p);KeyDown('d');KeyDown('s');Update(.016f);ClearInput();
    require(distance(p,s.player)>0);auto change=iso({s.player.x-p.x,s.player.y-p.y}),next=OpenWorld::ViewCamera(s.player);
    require(distance({next.x-view.x,next.y-view.y},change)<.001f);
    std::cout<<"CAMERA_COLLISION_SELFTEST PASS: manor wall, forest rock, interior wall; blocked input holds camera/zoom, accepted displacement alone moves outdoor camera\n";
    restart(s);
}
void titleSelfTest(State& s){
    auto require=[](bool ok){if(!ok)throw std::runtime_error("Title screen regression");};
    restart(s);s.titleScreen=true;auto player=s.player,npc=Story::Get().npc[1];int hp=s.hp;
    for(unsigned char k:{'d','e','c','i','j','q'}){KeyDown(k);KeyUp(k);}SetSprinting(true);Update(.2f);
    require(OnTitleScreen()&&distance(player,s.player)==0&&distance(npc,Story::Get().npc[1])==0&&s.hp==hp&&Story::Get().phase==Story::Arrival&&!s.statsOpen&&!s.inventoryOpen&&!s.sprinting);
    for(auto size:{Point{960,640},Point{1600,1000},Point{2880,1659}}){int w=int(size.x),h=int(size.y);float ui=GameUI::Scale(w,h);
        auto click=[&](GameUI::Rect a){int x=int(w*.5f+(a.x+a.w*.5f)*ui),y=int(h*.5f-(a.y+a.h*.5f)*ui);MouseButton(true,x,y,w,h);MouseButton(false,x,y,w,h);};
        auto hover=[&](GameUI::Rect a){MouseMove(int(w*.5f+(a.x+a.w*.5f)*ui),int(h*.5f-(a.y+a.h*.5f)*ui),w,h);};
        s.titleScreen=true;hover(GameUI::StartButton());require(s.titleHover==1);hover(GameUI::TitleHelpButton());require(s.titleHover==2);
        MouseMove(w-1,h-1,w,h);require(s.titleHover==0);
        s.titleScreen=true;MouseButton(true,w-1,h-1,w,h);require(OnTitleScreen());click(GameUI::TitleHelpButton());require(s.titleHelp&&OnTitleScreen());require(DismissPanels()&&!s.titleHelp);
        click(GameUI::TitleHelpButton());require(s.titleHelp);click(GameUI::TitleHelpButton());require(!s.titleHelp&&OnTitleScreen());
        click(GameUI::StartButton());require(!OnTitleScreen()&&!s.mouseAttack&&!s.held['d']&&!s.sprinting&&Story::Get().phase==Story::Arrival);
    }
    s.titleScreen=true;KeyDown(13);KeyUp(13);require(!OnTitleScreen());
    std::cout<<"TITLE_INPUT_SELFTEST PASS: world frozen before start, blocked game keys, help/escape and close artwork, image hover and start click at three resolutions, Enter, no click-through attack\n";
    restart(s);
}
void audioUiSelfTest(State& s){
    auto require=[](bool ok){if(!ok)throw std::runtime_error("Audio UI input regression");};
    auto saved=Audio::GetSettings();restart(s);
    for(auto size:{Point{960,640},Point{1600,1000},Point{2880,1659}}){
        int w=int(size.x),h=int(size.y);float ui=GameUI::Scale(w,h);
        auto click=[&](GameUI::Rect a){int x=int(w*.5f+(a.x+a.w*.5f)*ui),y=int(h*.5f-(a.y+a.h*.5f)*ui);MouseButton(true,x,y,w,h);MouseButton(false,x,y,w,h);};
        s.titleScreen=true;click(GameUI::SoundButton(w,h));require(s.audioOpen&&OnTitleScreen());
        Audio::SetMusicVolume(.5f);Audio::SetEffectsVolume(.5f);
        click(GameUI::MusicDown());require(std::abs(Audio::GetSettings().music-.4f)<.001f);
        click(GameUI::EffectsUp());require(std::abs(Audio::GetSettings().effects-.6f)<.001f);
        bool muted=Audio::GetSettings().muted;click(GameUI::MuteButton());require(Audio::GetSettings().muted!=muted);KeyDown('m');require(Audio::GetSettings().muted==muted);
        auto player=s.player,npc=Story::Get().npc[1];int hp=s.hp,level=s.level;
        KeyDown('d');KeyDown(' ');KeyDown('e');KeyDown('c');SetSprinting(true);Update(.04f);
        require(distance(s.player,player)==0&&distance(Story::Get().npc[1],npc)==0&&s.hp==hp&&s.level==level&&!s.mouseAttack&&!s.sprinting);
        click(GameUI::CloseButton());require(!s.audioOpen&&OnTitleScreen());click(GameUI::StartButton());require(!OnTitleScreen());
        KeyDown('o');require(s.audioOpen);player=s.player;KeyDown('d');Update(.04f);require(distance(s.player,player)==0);
        require(DismissPanels()&&!s.audioOpen&&!s.mouseAttack);KeyUp('o');KeyUp('d');
    }
    Audio::SetMusicVolume(saved.music);Audio::SetEffectsVolume(saved.effects);if(Audio::GetSettings().muted!=saved.muted)Audio::ToggleMute();restart(s);
    std::cout<<"AUDIO_UI_SELFTEST PASS: title/game settings, independent volumes, mute, keyboard/mouse at three resolutions, frozen world, no click-through attack\n";
}
void narrativeUiSelfTest(State& s){
    auto require=[](bool ok){if(!ok)throw std::runtime_error("Memory UI regression");};
    restart(s);auto& story=Story::Get();story.Remember(Story::Memory::Arrival);story.Remember(Story::Memory::EveningBell);
    auto key=[](unsigned char k){KeyDown(k);KeyUp(k);};
    for(auto size:{Point{960,640},Point{1600,1000},Point{2880,1659}}){int w=int(size.x),h=int(size.y);float ui=GameUI::Scale(w,h);story.readMemories=0;
        auto click=[&](GameUI::Rect a){int x=int(w*.5f+(a.x+a.w*.5f)*ui),y=int(h*.5f-(a.y+a.h*.5f)*ui);MouseButton(true,x,y,w,h);MouseButton(false,x,y,w,h);};
        int phase=story.phase,gold=story.gold;auto player=s.player,npc=story.npc[1];click(GameUI::MemoryNoticeButton(w,h));require(story.panel==Story::Panel::Memory);
        key('d');key('q');Update(.04f);require(distance(player,s.player)==0&&distance(npc,story.npc[1])==0&&story.phase==phase&&story.gold==gold&&!s.mouseAttack);
        key('e');require(story.memoryPage==1);require(DismissPanels()&&story.panel==Story::Panel::None&&story.UnreadMemories()==2);
        key('j');key('k');require(story.panel==Story::Panel::Memory&&story.memoryReturn==Story::Panel::Journal);
        click(GameUI::MemoryOlder());require(story.memoryIndex==0&&story.memoryPage==0);click(GameUI::ContinueButton());require(story.memoryPage==1);
        click(GameUI::MemoryBack());require(story.memoryPage==0);click(GameUI::ContinueButton());click(GameUI::ContinueButton());
        require(story.panel==Story::Panel::Journal&&story.UnreadMemories()==1);click(GameUI::CloseButton());
        key('k');int guard=8;while(story.panel==Story::Panel::Memory&&guard--)click(GameUI::ContinueButton());
        require(story.panel==Story::Panel::None&&story.UnreadMemories()==0&&!s.mouseAttack&&story.phase==phase&&story.gold==gold);
    }
    std::cout<<"MEMORY_UI_SELFTEST PASS: unread notice, K/journal entry, paging, return panel, pause, read marks and no click-through at three resolutions\n";
    restart(s);
}
void suppliesAndDialogueSelfTest(State& s){
    auto require=[](bool ok){if(!ok)throw std::runtime_error("Supplies or dialogue regression");};
    restart(s);auto& story=Story::Get();
    say(s,L"시간이 지나면 사라지는 대화");s.statsOpen=true;Update(Story::DialogueDuration-.1f);require(s.noticeTimer>0);
    Update(.2f);require(s.noticeTimer==0&&s.statsOpen);s.statsOpen=false;
    story.panel=Story::Panel::Blacksmith;story.message=L"상점이 열려 있어도 만료되는 대화";Update(.01f);require(s.noticeTimer==Story::DialogueDuration);
    Update(Story::DialogueDuration+.1f);require(s.noticeTimer==0&&story.panel==Story::Panel::Blacksmith);
    story.message=L"새 대화";Update(.01f);require(s.noticeTimer==Story::DialogueDuration);DismissPanels();
    auto key=[](unsigned char k){KeyDown(k);KeyUp(k);};
    for(auto size:{Point{960,640},Point{1600,1000},Point{2880,1659}}){int w=int(size.x),h=int(size.y);float ui=GameUI::Scale(w,h);
        auto click=[&](GameUI::Rect a){int x=int(w*.5f+(a.x+a.w*.5f)*ui),y=int(h*.5f-(a.y+a.h*.5f)*ui);MouseButton(true,x,y,w,h);MouseButton(false,x,y,w,h);};
        auto setup=[&](int gold,Story::Panel panel){story.phase=Story::Outfit;story.gold=gold;story.boughtWeapon=story.boughtPotion=false;story.panel=panel;story.message.clear();s.weapon=s.potions=0;};
        for(int wallet:{70,72,77}){setup(wallet,Story::Panel::Blacksmith);require(!story.CanAffordSupply(true,70));
            click(GameUI::ShopBuyButton(1));require(story.gold==wallet&&s.weapon==0&&!story.boughtWeapon);
            key('2');require(story.gold==wallet&&s.weapon==0&&!story.boughtWeapon&&story.panelMessage.find(L"8 G")!=std::wstring::npos);}
        setup(78,Story::Panel::Blacksmith);require(story.CanAffordSupply(true,70));click(GameUI::ShopBuyButton(1));require(story.gold==8&&s.weapon==2&&story.phase==Story::Outfit);
        story.panel=Story::Panel::Herbalist;click(GameUI::ShopBuyButton(0));require(story.gold==0&&s.potions==1&&story.phase==Story::Echoes);
        setup(39,Story::Panel::Herbalist);key('2');require(story.gold==39&&s.potions==0&&!story.boughtPotion);
        story.gold=40;click(GameUI::ShopBuyButton(1));require(story.gold==20&&s.potions==3);story.panel=Story::Panel::Blacksmith;key('1');require(story.gold==0&&s.weapon==1&&story.phase==Story::Echoes);
        setup(28,Story::Panel::Herbalist);key('1');require(story.gold==20&&s.potions==1);story.panel=Story::Panel::Blacksmith;click(GameUI::ShopBuyButton(0));require(story.gold==0&&story.phase==Story::Echoes);
        setup(72,Story::Panel::Blacksmith);story.phase=Story::Arrival;key('2');require(story.gold==72&&s.weapon==0);
        story.phase=Story::Echoes;story.boughtWeapon=story.boughtPotion=true;s.weapon=1;story.gold=70;key('2');require(story.gold==0&&s.weapon==2);
        DismissPanels();
    }
    std::cout<<"SUPPLIES_DIALOGUE_SELFTEST PASS: six-second expiry during paused UI, fresh dialogue reset, 70/72/77 gold protected, 78-gold sword/potion completion, potion-first reserve, keyboard/mouse at three resolutions, normal later upgrades\n";
    restart(s);
}
void campaignIntegrationTest(State& s){
    int checks=0;auto require=[&](bool ok){++checks;if(!ok){std::cerr<<"Campaign integration check "<<checks<<" failed\n";throw std::runtime_error("Campaign integration regression");}};
    auto key=[](unsigned char k){KeyDown(k);KeyUp(k);};
    auto interactAt=[&](Point p){s.player=p;Point camera=iso(p);OpenWorld::SyncVillage(p,camera,s.walk,false);key('e');};
    auto click=[&](GameUI::Rect area,int width,int height){float scale=GameUI::Scale(width,height);int x=int(width*.5f+(area.x+area.w*.5f)*scale),y=int(height*.5f-(area.y+area.h*.5f)*scale);MouseButton(true,x,y,width,height);MouseButton(false,x,y,width,height);};
    restart(s);auto& story=Story::Get();require(s.weapon==0&&s.potions==0&&s.drops.size()==0);
    interactAt(OpenWorld::MayorDoor());require(OpenWorld::InMayorHouse());
    auto indoorStart=s.player;KeyDown('d');Update(.04f);KeyUp('d');ClearInput();require(distance(indoorStart,s.player)>0);
    interactAt(story.npc[Story::Mara]);require(story.phase==Story::Herbs);
    interactAt(OpenWorld::MayorExit());require(!OpenWorld::InMayorHouse());
    for(auto p:story.herbPoints)interactAt(p);require(story.phase==Story::Bell);
    interactAt(OpenWorld::VillageWorldPoint(OpenWorld::BellLayout()));require(story.phase==Story::Missing&&story.gold==58);
    interactAt(story.npc[Story::Nia]);require(story.phase==Story::Footprints);
    for(int i=9;i<=11;++i){require(canStand(s,story.nodes[i].p));interactAt(story.nodes[i].p);}require(story.phase==Story::Keepsake);
    interactAt(story.nodes[12].p);interactAt(story.npc[Story::Nia]);require(story.phase==Story::Outfit);int outfitGold=story.gold;
    interactAt(story.npc[Story::Smith]);require(story.panel==Story::Panel::Blacksmith);
    key('1');require(s.weapon==1&&story.gold==outfitGold-20);key('1');require(story.gold==outfitGold-20);key('2');require(s.weapon==1&&story.gold==outfitGold-20);
    auto paused=s.player;key('d');SetSprinting(true);Update(.04f);require(distance(paused,s.player)==0&&s.hp==100);DismissPanels();
    interactAt(story.npc[Story::Orin]);require(story.panel==Story::Panel::Herbalist);key('1');require(s.potions==1&&story.gold==outfitGold-28&&story.phase==Story::Echoes);DismissPanels();
    auto fight=[&](int role){
        for(auto& enemy:s.enemies)if(enemy.role==role){require(canStand(s,enemy.p));bool approach=false;
            for(int side=0;side<16&&!approach;++side){float angle=side*.39269908f;Point at{enemy.p.x+std::cos(angle)*.6f,enemy.p.y+std::sin(angle)*.6f};
                if(canStand(s,at)&&lineClear(s,at,enemy.p)){s.player=at;s.direction={-std::cos(angle),-std::sin(angle)};approach=true;}}
            require(approach);
            for(int swing=0;swing<200&&enemy.hp>0;++swing){s.attackCooldown=0;attack(s);}require(enemy.hp<=0);pickup(s);if(role==0&&story.patrolKills>=4)break;}
    };
    fight(1);require(story.phase==Story::Patrol&&story.echoKills==3&&story.echoShards==3);fight(0);require(story.patrolKills==4);interactAt(story.npc[Story::Ren]);require(story.phase==Story::Reeds);
    for(int i=0;i<3;++i){interactAt(story.nodes[i].p);require(canStand(s,story.nodes[i].p));}require(story.phase==Story::LakeSeal);
    interactAt(story.nodes[3].p);key('2');require(story.puzzleStep==0);key('1');require(story.puzzleStep==1);DismissPanels();interactAt(story.nodes[3].p);key('3');key('2');require(story.phase==Story::NameProof);
    for(int i=13;i<=14;++i)interactAt(story.nodes[i].p);require(story.phase==Story::Records);
    for(int i=4;i<7;++i){require(canStand(s,story.nodes[i].p));interactAt(story.nodes[i].p);}require(story.phase==Story::Oath);
    interactAt(story.nodes[16].p);require(story.oathStep==0);for(int i:{15,17,16})interactAt(story.nodes[i].p);require(story.phase==Story::Watchers);
    for(int role=2;role<=5;++role)fight(role);require(story.phase==Story::SealCraft);
    for(int id=int(Story::Memory::Roots);id<=int(Story::Memory::Thorns);++id)require((story.knownMemories&(std::uint32_t(1)<<id))!=0);
    interactAt(story.npc[Story::Smith]);interactAt(story.npc[Story::Orin]);require(story.phase==Story::TempleSeal);
    interactAt(story.nodes[7].p);key(13);require(story.phase==Story::TempleSeal);key('1');key('1');key('2');key('3');key('3');key('3');key(13);require(story.phase==Story::Council);
    interactAt(OpenWorld::MayorDoor());require(OpenWorld::InMayorHouse());interactAt(story.npc[Story::Mara]);
    interactAt(OpenWorld::MayorExit());interactAt(story.npc[Story::Iven]);require(story.phase==Story::Names&&story.support==2);
    for(int i:{18,20,19})interactAt(story.nodes[i].p);require(story.phase==Story::Guardian);
    require((story.knownMemories&(std::uint32_t(1)<<int(Story::Memory::RestoredName)))!=0);
    fight(Story::FinalRole);require(story.phase==Story::Return&&story.bossDefeated);
    interactAt(story.nodes[8].p);require(story.phase==Story::Return);interactAt(story.npc[Story::Nia]);interactAt(story.nodes[8].p);require(story.phase==Story::Decision&&story.support==2);
    interactAt(story.nodes[8].p);key('4');require(story.phase==Story::Decision);DismissPanels();interactAt(story.npc[Story::Nia]);require(story.CanShare());
    interactAt(story.nodes[8].p);key('4');require(story.phase==Story::Finished&&story.ending==3&&story.panel==Story::Panel::Ending);while(story.panel==Story::Panel::Ending)key(13);require(story.panel==Story::Panel::None);
    // Real hit boxes and affordability rules at the supported window sizes.
    for(auto size:{Point{960,640},Point{1600,1000},Point{2880,1659}}){int w=int(size.x),h=int(size.y);
        story.panel=Story::Panel::Blacksmith;story.gold=100;s.weapon=0;click(GameUI::ShopBuyButton(0),w,h);require(story.gold==80&&s.weapon==1);click(GameUI::ShopBuyButton(1),w,h);require(story.gold==10&&s.weapon==2);
        click(GameUI::ShopBuyButton(0),w,h);require(story.gold==10&&s.weapon==2);s.shards=3;click(GameUI::SellButton(),w,h);require(story.gold==16&&s.shards==0);click(GameUI::SellButton(),w,h);require(story.gold==16);
        story.panel=Story::Panel::Herbalist;s.potions=0;click(GameUI::ShopBuyButton(1),w,h);require(s.potions==0&&story.gold==16);click(GameUI::ShopBuyButton(0),w,h);require(s.potions==1&&story.gold==8);click(GameUI::CloseButton(),w,h);require(story.panel==Story::Panel::None&&!s.mouseAttack);
        story.phase=Story::LakeSeal;story.puzzleStep=0;story.panel=Story::Panel::LakePuzzle;click(GameUI::RuneButton(0),w,h);click(GameUI::RuneButton(2),w,h);click(GameUI::RuneButton(1),w,h);require(story.phase==Story::NameProof);
        story.phase=Story::TempleSeal;story.wheels={{0,0,0}};story.panel=Story::Panel::TemplePuzzle;
        for(int row=0;row<3;++row)for(int count=0;count<(row==0?2:row==1?1:3);++count)click(GameUI::WheelButton(row),w,h);click(GameUI::TempleSubmit(),w,h);require(story.phase==Story::Council);
        for(int ending=0;ending<4;++ending){story.phase=Story::Decision;story.support=3;story.panel=Story::Panel::EndingChoice;click(GameUI::EndingButton(ending),w,h);require(story.phase==Story::Finished&&story.ending==ending);while(story.panel==Story::Panel::Ending)click(GameUI::ContinueButton(),w,h);require(story.panel==Story::Panel::None);}
        story.phase=Story::Names;story.journalPage=-1;story.panel=Story::Panel::Journal;click(GameUI::JournalPrev(),w,h);require(story.journalPage==2);click(GameUI::JournalNext(),w,h);require(story.journalPage==3);key('[');require(story.journalPage==2);DismissPanels();
    }
    story.phase=Story::Records;int savedGold=story.gold,savedWeapon=s.weapon,savedPotions=s.potions;s.dead=true;s.hp=0;key('r');require(!s.dead&&s.hp==s.maxHp()&&story.phase==Story::Records&&story.gold==savedGold&&s.weapon==savedWeapon&&s.potions==savedPotions);
    std::cout<<"CAMPAIGN_INTEGRATION_SELFTEST PASS: twenty quests through actual inputs, tracks/ribbon/patrol/memories/ordered lights/crafting/names/return, four endings, journal paging at three resolutions, pause, death recovery\n";
    restart(s);
}
}
void simulate(float dt){
    PERF_SCOPE("gameplay.player_rules");
    if(!game)return;State& s=*game;s.time+=dt;
    if(s.titleScreen||s.statsOpen||s.inventoryOpen||Story::Get().panel!=Story::Panel::None){s.moving=false;return;}
    s.attackCooldown=std::max(0.f,s.attackCooldown-dt);s.slash=std::max(0.f,s.slash-dt);s.invulnerable=std::max(0.f,s.invulnerable-dt);
    for(auto it=s.floating.begin();it!=s.floating.end();)if(it->life<=0)it=s.floating.erase(it);else ++it;
    if(s.dead){s.moving=false;return;}
    float x=float(s.held['d'])-s.held['a'],y=float(s.held['w'])-s.held['s'];Point v={x-y,-x-y};float len=std::hypot(v.x,v.y);
    Point old=s.player;
    const float speed=s.sprinting?OpenWorld::RunSpeed:OpenWorld::WalkSpeed;
    if(s.playerActor.IsEnabled()&&len>0){s.direction={v.x/len,v.y/len};move(s,s.player,{s.direction.x*speed,s.direction.y*speed},dt);}
    s.moving=distance(old,s.player)>.0001f;if(s.moving)s.walk+=dt*(s.sprinting?15.f:10.f);
    if(s.held[' ']||s.mouseAttack)attack(s);
    updateHazards(s,dt);
    s.flowTimer-=dt;if(s.flowTimer<=0){s.flowTimer=.20f;flood(s,s.player.x<7?index(7,5):index(int(s.player.x),int(s.player.y)));}
    checkComplete(s);
}
namespace {
void hazard(State& s,Combat::Shape shape,Point a,Point b,float radius,float inner,float warning,float life,int damage){
    if(s.hazards.size()<96)s.hazards.push_back({shape,a,b,radius,inner,warning,life,0,damage,false});
}
void updateHazards(State& s,float dt){
    for(auto& h:s.hazards){h.age+=dt;if(h.Warning()||h.Expired()||h.hit||s.dead||s.invulnerable>0||s.player.x<7||distance(s.player,Camp)<2.8f)continue;
        if(h.Contains(s.player)&&lineClear(s,h.a,s.player)){int damage=std::max(1,h.damage-s.defense());s.hp=std::max(0,s.hp-damage);s.invulnerable=.55f;h.hit=true;s.floating.push_back({s.player,L"-"+std::to_wstring(damage),.9f,true});
            if(!s.hp){s.dead=true;say(s,L"쓰러졌습니다. R로 마을에서 회복합니다.\n퀘스트·장비·골드는 유지됩니다.");}}
    }
    s.hazards.erase(std::remove_if(s.hazards.begin(),s.hazards.end(),[](const Combat::Hazard& h){return h.Expired();}),s.hazards.end());
}
Point safeDashEnd(State& s,Point a,Point b,float length){float d=std::max(.01f,distance(a,b));Point dir{(b.x-a.x)/d,(b.y-a.y)/d},end=a;
    for(float t=.15f;t<=length;t+=.15f){Point p{a.x+dir.x*t,a.y+dir.y*t};if(!canStand(s,p))break;end=p;}return end;
}
void dash(State& s,Enemy& e,float delay,int damage){
    auto end=safeDashEnd(s,e.p,s.player,e.role>=2?6.f:4.5f);e.dashVelocity={(end.x-e.p.x)/.34f,(end.y-e.p.y)/.34f};e.dashDelay=delay;e.windup=delay;
    hazard(s,Combat::Beam,e.p,end,e.role>=2?.75f:.42f,0,delay,.36f,damage);
}
void summon(State& s,const Enemy& boss,int species){
    int alive=0;for(auto& e:s.enemies)if(e.summoned&&e.hp>0&&e.ownerRole==boss.role)++alive;if(alive>=4)return;
    for(int i=0;i<2;++i){Point p{boss.home.x+(i?2.f:-2.f),boss.home.y+1.5f};if(!canStand(s,p))continue;Enemy add;add.summoned=true;add.ownerRole=boss.role;add.species=species;add.p=add.home=p;add.hp=add.maxHp=Combat::Details(species).hp;add.cooldown=1.2f;s.enemies.push_back(add);}
}
void pruneSummons(State& s){
    // Remove only after scene updates finish: attacks and AI may hold enemy references.
    for(auto it=s.enemies.begin();it!=s.enemies.end();){
        if(it->summoned&&(it->hp<=0||!Story::Get().EnemyActive(it->ownerRole)))it=s.enemies.erase(it);
        else ++it;
    }
}
void scheduleAttack(State& s,Enemy& e){
    auto stats=Combat::Details(e.species);int rage=Combat::Enrage(e.species,e.hp,e.maxHp);float warning=rage==2?.70f:rage?.82f:1.f;
    e.aim=s.player;int pattern=e.action++%(e.species==Combat::FinalGuardian?6:e.role>=2?4:e.species==Combat::Wolf?3:2);
    e.castLabel=Combat::PatternName(e.species,pattern);
    e.cooldown=stats.interval*(rage==2?.68f:rage?.80f:1.f)+.65f;e.windup=.65f*warning;
    auto circle=[&](Point at,float radius,float delay=.85f,float life=.32f){hazard(s,Combat::Circle,at,at,radius,0,delay*warning,life,stats.damage);};
    auto ring=[&](float outer,float inner){hazard(s,Combat::Ring,e.p,e.p,outer,inner,1.05f*warning,.36f,stats.damage);};
    auto cone=[&](Point aim,float radius,float cosine){hazard(s,Combat::Cone,e.p,aim,radius,cosine,.75f*warning,.32f,stats.damage);};
    auto cross=[&](float reach){for(auto dir:{Point{1,0},Point{0,1}})hazard(s,Combat::Beam,{e.p.x-dir.x*reach,e.p.y-dir.y*reach},{e.p.x+dir.x*reach,e.p.y+dir.y*reach},rage?.85f:.65f,0,.95f*warning,.65f,stats.damage);};
    auto rain=[&](int count){circle(s.player,1.25f,1.15f);for(int i=0;i<count-1;++i){float a=i*6.2831853f/std::max(1,count-1);circle({s.player.x+std::cos(a)*2.8f,s.player.y+std::sin(a)*2.8f},1.15f,1.25f+i*.05f);}};
    auto leap=[&](float radius){e.jumpFrom=e.p;e.jumpTo=safeDashEnd(s,e.p,s.player,e.role>=2?5.f:3.5f);e.jumpDelay=.55f*warning;e.jumpRemaining=0;e.windup=e.jumpDelay+.45f;circle(e.jumpTo,radius,e.jumpDelay/warning+.45f/warning);};
    if(e.species==Combat::Slime){if(pattern==0)leap(1.15f);else circle(e.p,1.45f,.60f);}
    else if(e.species==Combat::Wolf){if(pattern==0)dash(s,e,.65f,stats.damage);else if(pattern==1)cone(s.player,2.f,.60f);else circle(e.p,1.35f,.38f);}
    else if(e.species==Combat::MossKing){if(pattern==0)leap(2.5f);else if(pattern==1||pattern==3){for(int i=-1;i<=1;++i)circle({s.player.x+i*1.9f,s.player.y+(i%2)*1.5f},1.25f,1.0f,3.2f);}else ring(4.8f,1.8f);}
    else if(e.species==Combat::AlphaWolf){if(pattern==0||pattern==3){e.chain=rage?2:1;dash(s,e,.75f*warning,stats.damage);}else if(pattern==1)cone(s.player,3.0f,.45f);else{summon(s,e,Combat::Wolf);circle(e.p,3.1f,1.05f);}}
    else if(e.species==Combat::StoneWarden){if(pattern==0)cone(s.player,4.2f,.35f);else if(pattern==1)ring(5.5f,2.1f);else if(pattern==2)rain(rage?6:4);else cross(5.8f);}
    else if(e.species==Combat::ThornSeer){if(pattern==0)cross(6.5f);else if(pattern==1)rain(rage?7:5);else if(pattern==2){float a=std::atan2(s.player.y-e.p.y,s.player.x-e.p.x);for(int i=-1;i<=1;++i)cone({e.p.x+std::cos(a+i*.6f),e.p.y+std::sin(a+i*.6f)},6.f,.95f);}else{summon(s,e,Combat::Slime);ring(5.8f,2.0f);}}
    else {
        if(pattern==0){e.chain=rage==2?2:1;dash(s,e,.70f*warning,stats.damage);}
        else if(pattern==1)cone(s.player,4.5f,.25f);
        else if(pattern==2)ring(6.3f,2.45f);
        else if(pattern==3)rain(rage?8:5);
        else if(pattern==4)cross(7.2f);
        else {summon(s,e,Combat::Wolf);circle(s.player,2.f,1.1f);}
        if(rage&&pattern==2)circle(s.player,1.15f,1.35f);
        if(rage==2&&pattern==4)rain(4);
    }
}
}
void updateEnemy(State& s,Enemy& e,float dt){
    PERF_SCOPE("gameplay.enemy_ai");
    if(s.titleScreen||s.statsOpen||s.inventoryOpen||s.dead||Story::Get().panel!=Story::Panel::None||!enemyActive(e))return;
    e.flash=std::max(0.f,e.flash-dt);e.cooldown=std::max(0.f,e.cooldown-dt);e.windup=std::max(0.f,e.windup-dt);
    if(e.hp<=0){if(e.role||e.summoned)return;e.respawn-=dt;if(e.respawn<=0&&distance(e.home,s.player)>6){e.p=e.home;e.hp=e.maxHp;e.cooldown=1;e.action=0;}return;}
    if(s.player.x<7){e.dashDelay=e.jumpDelay=-1;e.dashRemaining=e.jumpRemaining=0;return;}
    if(e.dashDelay>=0){e.dashDelay-=dt;if(e.dashDelay<=0){e.dashRemaining=.34f;e.dashDelay=-1;}}
    if(e.dashRemaining>0){move(s,e.p,e.dashVelocity,std::min(dt,e.dashRemaining));e.dashRemaining-=dt;e.phase+=dt*18;
        if(e.dashRemaining<=0&&e.chain>0){--e.chain;dash(s,e,.42f,Combat::Details(e.species).damage);}return;}
    if(e.jumpDelay>=0){e.jumpDelay-=dt;if(e.jumpDelay<=0){e.jumpRemaining=.45f;e.jumpDelay=-1;}}
    if(e.jumpRemaining>0){e.jumpRemaining=std::max(0.f,e.jumpRemaining-dt);float t=1-e.jumpRemaining/.45f;e.p={e.jumpFrom.x+(e.jumpTo.x-e.jumpFrom.x)*t,e.jumpFrom.y+(e.jumpTo.y-e.jumpFrom.y)*t};return;}
    if(e.windup>0)return;
    auto stats=Combat::Details(e.species);float d=distance(e.p,s.player),aggro=e.role>=2?14.f:e.species==Combat::Wolf?11.f:8.f;
    bool safe=distance(s.player,Camp)<2.8f;
    if(d<stats.reach+(e.species==Combat::Slime?2.f:0)&&e.cooldown<=0&&!safe&&lineClear(s,e.p,s.player)){scheduleAttack(s,e);return;}
    Point target=e.home;bool chasing=d<aggro&&!safe;
    if(chasing)target=s.player;
    if(e.role>=2&&distance(e.p,e.home)>10){chasing=false;target=e.home;}
    if(!chasing&&distance(e.p,e.home)<.2f)return;
    if(chasing&&d<.95f)return;
    int cx=int(e.p.x),cy=int(e.p.y);int best=s.flow[index(cx,cy)];
    bool routed=chasing&&!lineClear(s,e.p,target)&&best>0;
    if(routed){target=e.p;for(auto delta:{Point{1,0},Point{-1,0},Point{0,1},Point{0,-1}}){int nx=cx+int(delta.x),ny=cy+int(delta.y);
        if(open(s,nx,ny)){int cost=s.flow[index(nx,ny)];if(cost>=0&&cost<best){best=cost;target={nx+.5f,ny+.5f};}}}
        if(int(target.x)!=cx&&std::abs(e.p.y-(cy+.5f))>.08f)target={e.p.x,cy+.5f};
        else if(int(target.y)!=cy&&std::abs(e.p.x-(cx+.5f))>.08f)target={cx+.5f,e.p.y};}
    float length=distance(target,e.p);if(length>.02f){float speed=std::min(stats.speed*(Combat::Enrage(e.species,e.hp,e.maxHp)?1.16f:1.f),length/std::max(.001f,dt));
        move(s,e.p,{(target.x-e.p.x)/length*speed,(target.y-e.p.y)/length*speed},dt);e.phase+=dt*(e.species==Combat::Wolf?13.f:8.f);}
}
namespace {
void combatSelfTest(State& s){
    std::string context="hazard geometry";int checks=0;
    auto require=[&](bool ok){++checks;if(!ok){std::cerr<<"Combat check "<<checks<<" failed: "<<context<<std::endl;throw std::runtime_error("Combat pattern regression");}};
    restart(s);auto& story=Story::Get();s.player=Story::HuntCenter(2);s.hp=s.maxHp();int initial=s.hp;
    s.hazards.clear();hazard(s,Combat::Ring,s.player,s.player,4,1.5f,.8f,.4f,25);updateHazards(s,.9f);require(s.hp==initial);
    s.hazards.clear();hazard(s,Combat::Circle,s.player,s.player,2,0,.6f,.4f,25);updateHazards(s,.4f);require(s.hp==initial);updateHazards(s,.22f);require(s.hp<initial);
    int after=s.hp;s.invulnerable=0;updateHazards(s,.05f);require(s.hp==after);s.hazards.clear();
    Combat::Hazard cone;cone.shape=Combat::Cone;cone.a={0,0};cone.b={1,0};cone.radius=4;cone.inner=.5f;require(cone.Contains({2,0})&&!cone.Contains({-1,0}));
    Combat::Hazard beam;beam.shape=Combat::Beam;beam.a={0,0};beam.b={4,0};beam.radius=.4f;require(beam.Contains({2,.2f})&&!beam.Contains({2,1.5f}));
    for(int species=0;species<=Combat::FinalGuardian;++species){Enemy e;e.species=species;e.role=species>=2?species:0;e.hp=e.maxHp=Combat::Details(species).hp;
        context="patterns species "+std::to_string(species);
        e.p=e.home=Story::HuntCenter(species>=2?species:1);s.player={e.p.x+2,e.p.y};story.phase=species==Combat::FinalGuardian?Story::Guardian:Story::Watchers;
        std::set<int> shapes;int number=species==Combat::FinalGuardian?6:species>=2?4:species==Combat::Wolf?3:2;
        for(int pattern=0;pattern<number;++pattern){s.hazards.clear();e.dashDelay=e.jumpDelay=-1;e.dashRemaining=e.jumpRemaining=0;scheduleAttack(s,e);require(!s.hazards.empty());
            for(auto& h:s.hazards){require(h.warning>=.25f&&h.damage>0);shapes.insert(h.shape);}
            if(e.dashDelay>=0){Point end{e.p.x+e.dashVelocity.x*.34f,e.p.y+e.dashVelocity.y*.34f};require(canStand(s,end));}
        }
        if(species>=2)require(shapes.size()>=2);
        if(species>=2){e.action=0;e.hp=e.maxHp;s.hazards.clear();scheduleAttack(s,e);float normal=e.cooldown;e.action=0;e.hp=e.maxHp/4;s.hazards.clear();scheduleAttack(s,e);require(e.cooldown<normal);}
        // Advance real AI/movement and attack clocks, including phase transitions.
        e.action=0;e.cooldown=0;e.windup=0;e.dashDelay=e.jumpDelay=-1;e.dashRemaining=e.jumpRemaining=0;e.hp=e.maxHp;s.hazards.clear();s.hp=2000;s.dead=false;s.invulnerable=0;
        for(int frame=0;frame<600;++frame){context="live species "+std::to_string(species)+" frame "+std::to_string(frame);float angle=frame*.007f;Point wanted{e.home.x+std::cos(angle)*3.f,e.home.y+std::sin(angle)*3.f};if(canStand(s,wanted))s.player=wanted;
            if(frame%12==0)flood(s,index(int(s.player.x),int(s.player.y)));
            if(frame==300)e.hp=e.maxHp/4;s.invulnerable=std::max(0.f,s.invulnerable-.016f);updateEnemy(s,e,.016f);updateHazards(s,.016f);require(canStand(s,e.p));}
        context="action count species "+std::to_string(species)+" actions "+std::to_string(e.action);require(e.action>=2&&!s.dead);
    }
    restart(s);s.player=Story::HuntCenter(1);auto& enemy=s.enemies[0];enemy.role=0;enemy.summoned=false;enemy.species=Combat::Slime;enemy.hp=1;enemy.p={s.player.x+.7f,s.player.y};s.direction={1,0};int beforeXp=s.totalXp;attack(s);
    require(s.totalXp==beforeXp+Combat::Details(Combat::Slime).xp&&Combat::Details(Combat::Slime).xp<20);int awarded=s.totalXp;pickup(s);require(s.totalXp==awarded);
    s.hazards.clear();hazard(s,Combat::Circle,s.player,s.player,2,0,.5f,.3f,20);s.statsOpen=true;float age=s.hazards[0].age;simulate(.04f);require(s.hazards[0].age==age);s.statsOpen=false;
    restart(s);story.phase=Story::Watchers;s.player=Story::HuntCenter(3);s.direction={1,0};s.invulnerable=100;
    Enemy* summoner=nullptr;for(auto& e:s.enemies)if(e.role==3)summoner=&e;require(summoner!=nullptr);
    const auto baseline=s.enemies.size();context="summon lifecycle through real attacks and scene updates";
    for(int wave=0;wave<10;++wave){
        summon(s,*summoner,Combat::Wolf);require(s.enemies.size()>baseline);
        for(auto& e:s.enemies)if(e.summoned){e.hp=1;e.p={s.player.x+.7f,s.player.y};}
        int xp=s.totalXp,gold=story.gold;auto drops=s.drops.size();s.attackCooldown=0;attack(s);Update(.016f);
        require(s.enemies.size()==baseline&&s.totalXp==xp&&story.gold==gold&&s.drops.size()==drops);
        require(summoner->hp>0&&summoner->Parent()!=nullptr);
    }
    summon(s,*summoner,Combat::Wolf);require(s.enemies.size()>baseline);story.phase=Story::SealCraft;Update(.016f);
    require(s.enemies.size()==baseline);
    std::cout<<"SUMMON_LIFECYCLE_SELFTEST PASS: ten killed waves removed from scene, no rewards, original enemies preserved, surviving summons removed when owner encounter ends\n";
    std::cout<<"COMBAT_SELFTEST PASS: seven species, four unique mid bosses, final boss phases, safe ring/cone/beam regions, warning damage timing, one hit per hazard, safe dash endpoints, automatic reduced XP, pause\n";
    restart(s);
}
void drawModel(State& s,Actor& actor,const ActorDrawContext& c,int model,float flash=0){
    auto p=actor.WorldPosition();auto v=screen(p,c.camera);
    if(model==53)c.renderer.DrawGlow(v.x,v.y+50,45,.45f,.96f,1,.24f+.025f*std::sin(s.time*1.6f));
    if(model==17){
        int choice=std::abs(int(p.x*3+p.y*7))%9;
        c.renderer.DrawEnvironment(choice==0?10:choice%2?8:9,v.x,v.y,.85f);
    }
    else s.models.Draw(c.renderer,model,v.x,v.y,1,flash);
    if(model==19)c.renderer.DrawFlame(v.x,v.y+5,27);
}
void modelShadow(Actor& actor,const ActorDrawContext& c,bool tree=false){
    auto p=actor.WorldPosition();auto v=screen(p,c.camera);
    c.renderer.DrawShadow(v.x,v.y,tree?26.f:13.f,tree?70.f:30.f);
}
void drawHazards(State& s,const ActorDrawContext& c){
    auto& r=c.renderer;r.SetMaterial(0);
    for(auto& h:s.hazards){if(h.Expired())continue;auto at=screen(h.a,c.camera);if(std::abs(at.x)>c.width*.5f+600||std::abs(at.y)>c.height*.5f+400)continue;
        bool warning=h.Warning();float progress=std::min(1.f,h.age/std::max(.01f,h.warning));float red=1,green=warning?.70f:.22f,blue=warning?.20f:.16f,alpha=warning?.18f+.08f*progress:.42f;
        auto tri=[&](Point a,Point b,Point d){a=screen(a,c.camera);b=screen(b,c.camera);d=screen(d,c.camera);r.DrawSolidTriangle(a.x,a.y+2,b.x,b.y+2,d.x,d.y+2,red,green,blue,alpha);};
        auto line=[&](Point a,Point b){a=screen(a,c.camera);b=screen(b,c.camera);float dx=b.x-a.x,dy=b.y-a.y,len=std::max(.01f,std::hypot(dx,dy));float nx=-dy/len*1.5f,ny=dx/len*1.5f;
            r.DrawSolidQuad(a.x+nx,a.y+ny+2,b.x+nx,b.y+ny+2,b.x-nx,b.y-ny+2,a.x-nx,a.y-ny+2,red,green,blue,.85f);};
        if(h.shape==Combat::Beam){float length=std::max(.01f,distance(h.a,h.b));Point n{-(h.b.y-h.a.y)/length*h.radius,(h.b.x-h.a.x)/length*h.radius};
            Point a{h.a.x+n.x,h.a.y+n.y},b{h.b.x+n.x,h.b.y+n.y},d{h.b.x-n.x,h.b.y-n.y},e{h.a.x-n.x,h.a.y-n.y};tri(a,b,d);tri(a,d,e);line(a,b);line(d,e);line(a,e);line(b,d);
        }else{
            float start=0,span=6.2831853f;if(h.shape==Combat::Cone){float angle=std::atan2(h.b.y-h.a.y,h.b.x-h.a.x),half=std::acos(h.inner);start=angle-half;span=half*2;}
            for(int i=0;i<48;++i){float a=start+span*i/48,b=start+span*(i+1)/48;Point p{h.a.x+std::cos(a)*h.radius,h.a.y+std::sin(a)*h.radius},q{h.a.x+std::cos(b)*h.radius,h.a.y+std::sin(b)*h.radius};
                if(h.shape==Combat::Ring){Point u{h.a.x+std::cos(a)*h.inner,h.a.y+std::sin(a)*h.inner},v{h.a.x+std::cos(b)*h.inner,h.a.y+std::sin(b)*h.inner};tri(p,q,v);tri(p,v,u);line(u,v);}else tri(h.a,p,q);line(p,q);
            }
            if(h.shape==Combat::Cone){line(h.a,{h.a.x+std::cos(start)*h.radius,h.a.y+std::sin(start)*h.radius});line(h.a,{h.a.x+std::cos(start+span)*h.radius,h.a.y+std::sin(start+span)*h.radius});}
        }
    }
}
void drawHud(State& s,Renderer& r,int width,int height){
    if(s.titleScreen){GameUI::TitleScreen(r,width,height,s.time,s.titleHelp,s.titleHover);GameUI::SoundShortcut(r,width,height);if(s.audioOpen)GameUI::SoundSettings(r,width,height);return;}
    const bool forest=s.player.x>=0;
    const float ui=GameUI::Scale(width,height);
    auto& story=Story::Get();
    GameUI::Player(r,width,height,s.hp,s.maxHp(),s.level,s.xp,s.threshold(),s.points,s.time);
    GameUI::Actions(r,width,height,s.potions,s.points,s.attackCooldown,forest,s.sprinting&&s.moving);
    GameUI::SoundShortcut(r,width,height);
    GameUI::MemoryNotice(r,width,height,story);
    if(s.audioOpen){GameUI::SoundSettings(r,width,height);return;}
    if(story.panel!=Story::Panel::None){GameUI::CampaignPanel(r,width,height,story,s.weapon,s.potions,s.shards);return;}
    if(!s.statsOpen&&!s.inventoryOpen&&!s.dead){
        const wchar_t* regions[]={L"잔향의 숲 · 초목 길",L"그늘진 늑대 숲",L"이끼 습지",L"안개송곳니 굴",L"무너진 채석장",L"가시 정원",L"망각의 성역"};
        GameUI::CampaignQuest(r,width,height,story,(forest?regions[biome(s.player)]:OpenWorld::InMayorHouse()?L"촌장님의 집 · 집무실":L"달빛마을 · 분수 광장")+std::wstring(L"  ·  ")+std::to_wstring(story.gold)+L" G");
        auto goal=story.Goal(s.player);
        if(story.phase==Story::Echoes||story.phase==Story::Watchers||story.phase==Story::Guardian||(story.phase==Story::Patrol&&story.patrolKills<4)){float best=1e9f;
            for(auto& e:s.enemies)if((story.phase==Story::Patrol?e.role==0:e.role>0)&&e.hp>0&&enemyActive(e)&&distance(e.p,s.player)<best){best=distance(e.p,s.player);goal.p=e.p;goal.name=e.role==0?L"숲길의 몬스터":e.role==1?L"숲의 잔향":Story::BossName(e.role);}
            if(story.phase==Story::Echoes&&story.echoKills==3)for(auto& drop:s.drops)if(distance(drop.p,s.player)<best){best=distance(drop.p,s.player);goal={drop.p,L"기억 조각",35,true};}
        }
        if(goal.valid&&story.phase!=Story::Finished){auto camera=OpenWorld::ViewCamera(s.player);float zoom=OpenWorld::ViewZoom(s.player);auto marker=screen(goal.p,camera);marker.x*=zoom;marker.y=(marker.y+goal.height)*zoom+49*ui;
            GameUI::QuestMarker(r,width,height,marker,s.time,goal.name);}
        const Enemy* boss=nullptr;float nearest=15;
        for(auto& e:s.enemies)if(e.role>=2&&e.hp>0&&enemyActive(e)&&distance(e.p,s.player)<nearest){nearest=distance(e.p,s.player);boss=&e;}
        if(boss){GameUI::Canvas b{r,ui,0,height*.5f-182*ui};b.panel(-180,-78,360,89);b.center(0,-13,Combat::Details(boss->species).name,.61f,GameUI::Gold);
            b.bar(-163,-35,326,12,float(boss->hp)/boss->maxHp,{.73f,.27f,.34f,1});int rage=Combat::Enrage(boss->species,boss->hp,boss->maxHp);
            b.center(0,-50,rage==2?L"3단계 · 기억 붕괴":rage?L"2단계 · 격노":L"1단계 · 탐색",.39f,GameUI::Muted);
            b.center(0,-68,boss->windup>0?boss->castLabel:L"공격 후 빈틈을 노리세요",.40f,boss->windup>0?GameUI::Gold:GameUI::Muted);}
    }
    if(!forest&&!s.statsOpen&&!s.inventoryOpen&&!s.dead){
        OpenWorld::VillageHud(s.noticeTimer<=0);
        if(s.noticeTimer>0)GameUI::Toast(r,width,height,s.notice);
        return;
    }
    if(forest){
    // The minimap shows blocked terrain, reachable ground, loot and enemies.
    float mx=width*.5f-180*ui,my=height*.5f-(22+GameUI::CampaignHeight(r,story)+18+148)*ui,unit=148.f*ui/Size;
    GameUI::Canvas map{r,ui,mx,my};map.panel(-8,-8,164,164);
    r.DrawCachedModel(s.minimap.buffer,s.minimap.count,mx,my,unit);
    for(const auto& e:s.enemies)if(e.hp>0&&story.EnemyActive(e.role))rectangle(r,mx+e.p.x*unit-1,my+(Size-e.p.y)*unit-1,3,3,.95f,.36f,.26f);
    for(size_t i=0;i<story.nodes.size();++i)if(story.Active(i)&&story.nodes[i].p.x>=0)rectangle(r,mx+story.nodes[i].p.x*unit-2,my+(Size-story.nodes[i].p.y)*unit-2,4,4,1,.83f,.26f);
    for(const auto& d:s.drops)rectangle(r,mx+d.p.x*unit-1,my+(Size-d.p.y)*unit-1,3,3,.92f,.80f,.38f);
    rectangle(r,mx+Camp.x*unit-2,my+(Size-Camp.y)*unit-2,5,5,.98f,.72f,.30f);
    if(s.player.x>=0)rectangle(r,mx+s.player.x*unit-2,my+(Size-s.player.y)*unit-2,5,5,.84f,.94f,1);
    rectangle(r,mx-3,my+(Size-5.5f)*unit-3,7,7,.45f,.9f,1);
    }
    if(s.statsOpen)GameUI::Stats(r,width,height,{s.level,s.hp,s.maxHp(),s.attack(),s.defense(),s.points,s.strength,s.vitality,s.guard,s.xp,s.threshold()});
    if(s.inventoryOpen)GameUI::Inventory(r,width,height,{s.potions,s.shards,OpenWorld::CollectedHerbs(),s.weapon,s.inventorySelection,s.hp,s.maxHp(),s.noticeTimer>0?s.notice:L"",story.gold});
    if((s.noticeTimer>0||s.dead)&&!s.statsOpen&&!s.inventoryOpen){
        GameUI::Toast(r,width,height,s.notice);
    }
    bool nearby=false;for(const auto& drop:s.drops)if(distance(s.player,drop.p)<1.3f)nearby=true;
    if(!s.dead&&!s.statsOpen&&!s.inventoryOpen) {
        int node=story.Nearby(s.player);
        if(node>=0)GameUI::Prompt(r,width,height,story.nodes[node].name+L" 조사");
        else if(nearby)GameUI::Prompt(r,width,height,L"기억 조각 줍기 · EXP 자동 적립");
        else if(distance(s.player,Camp)<2.8f)GameUI::Prompt(r,width,height,L"모닥불에서 휴식");
    }
}
void buildScenery(State& s){
    s.scenery.ClearChildren();
    // Spatial groups allow entire 8x8 regions to be rejected in one bounds test.
    std::array<Actor*,Chunks*Chunks> chunks{};
    for(int i=0;i<Chunks*Chunks;++i)chunks[i]=&s.scene.Create(s.scenery,"SceneryChunk");
    for(int y=0;y<Size;++y)for(int x=0;x<Size;++x){Tile t=s.tiles[index(x,y)];
        if(t==Grass && (x*17+y*31)%4==0 && distance({x+.5f,y+.5f},Camp)>2&&biome({x+.5f,y+.5f})<2){
            auto& detail=s.scene.Create(*chunks[(y/8)*Chunks+x/8],"GroundCover",{x+.5f,y+.5f});
            detail.SetBounds({-35,-15,35,35});
            detail.onDraw=[&s,x,y](Actor& a,const ActorDrawContext& c){drawModel(s,a,c,(x+y)%3?22:23);};
        }
        if(t==Grass&&(x*7+y*13)%19==0&&biome({x+.5f,y+.5f})<2){
            auto& tuft=s.scene.Create(*chunks[(y/8)*Chunks+x/8],"CeramicGrassTuft",{x+.45f,y+.60f});
            tuft.SetBounds({-18,-12,18,28});
            tuft.onDraw=[](Actor& a,const ActorDrawContext& c){auto v=screen(a.WorldPosition(),c.camera);c.renderer.DrawEnvironment(12,v.x,v.y,.60f);};
        }
        if(t==Path&&(x*13+y*7)%5==0){
            auto& pebble=s.scene.Create(*chunks[(y/8)*Chunks+x/8],"TrailPebbles",{x+.5f,y+.5f});
            pebble.SetBounds({-14,-6,14,12});
            pebble.onDraw=[&s](Actor& a,const ActorDrawContext& c){auto v=screen(a.WorldPosition(),c.camera);s.models.Draw(c.renderer,17,v.x,v.y,.24f);};
        }
        bool landmark=false;for(auto p:Landmarks)if(x==int(p.x)&&y==int(p.y))landmark=true;
        if(landmark)continue;
        if(t!=Rock&&t!=Tree)continue;
        auto& a=s.scene.Create(*chunks[(y/8)*Chunks+x/8],t==Tree?"Tree":"Rock",{x+.5f,y+.5f});
        a.SetBounds(t==Tree?ActorRect{-100,-90,115,280}:ActorRect{-65,-45,70,135});
        a.onDraw=[&s,t](Actor& a,const ActorDrawContext& c){int zone=biome(a.WorldPosition());auto v=screen(a.WorldPosition(),c.camera);
            if(t==Rock&&(zone==4||zone==6))c.renderer.DrawEnvironment(32,v.x,v.y,zone==6?1.05f:.8f);
            else if(t==Tree&&zone==5)c.renderer.DrawEnvironment(7,v.x,v.y,1.4f);
            else drawModel(s,a,c,t==Tree?((int(a.p.x)+int(a.p.y))%3==0?16:50+(int(a.p.x)%2)):((int(a.p.x)+int(a.p.y))%5==0?25:17));};
        a.onShadow=[t](Actor& a,const ActorDrawContext& c){modelShadow(a,c,t==Tree);};
    }
    for(int role=2;role<=Story::FinalRole;++role){auto center=Story::HuntCenter(role);auto& arena=s.scene.Create(s.scenery,"BossArena",center);arena.layer=ActorLayer::Ground;arena.drawOrder=-30;arena.SetBounds({-900,-450,900,450});
        arena.onDraw=[role](Actor& a,const ActorDrawContext& c){auto center=a.WorldPosition();float radius=role==Story::FinalRole?8.f:5.7f;const float tint[][3]={{.22f,.36f,.25f},{.23f,.29f,.35f},{.43f,.44f,.41f},{.32f,.24f,.34f},{.20f,.24f,.34f}};auto color=tint[role-2];
            auto mid=screen(center,c.camera);c.renderer.SetMaterial(13);
            auto radiusAt=[&](float angle){return role==2?radius*(.88f+.09f*std::sin(angle*3)):role==3?radius*(.92f+.07f*std::sin(angle*5)):role==5?radius*(.88f+.1f*std::cos(angle*4)):radius;};
            for(int i=0;i<64;++i){float x=i*6.2831853f/64,y=(i+1)*6.2831853f/64;auto p=screen({center.x+std::cos(x)*radiusAt(x),center.y+std::sin(x)*radiusAt(x)},c.camera),q=screen({center.x+std::cos(y)*radiusAt(y),center.y+std::sin(y)*radiusAt(y)},c.camera);
                c.renderer.DrawSolidTriangle(mid.x,mid.y,p.x,p.y,q.x,q.y,color[0],color[1],color[2],.92f);}
            c.renderer.SetMaterial(0);
        };
        auto& sign=s.scene.Create(s.scenery,"ArenaSign",{center.x-2,center.y-6.4f});sign.SetBounds({-140,-20,140,100});sign.onDraw=[role](Actor& a,const ActorDrawContext& c){auto v=screen(a.WorldPosition(),c.camera);GameUI::Canvas ink{c.renderer,1,v.x,v.y};ink.rect(-4,0,8,56,{.3f,.21f,.14f,1});ink.panel(-118,36,236,38);ink.center(0,48,Story::BossName(role),.48f,GameUI::Gold);};
    }
    for(int i=0;i<6;++i){auto& a=s.scene.Create(s.scenery,"Landmark",Landmarks[i]);a.SetBounds({-75,-50,85,120});
        a.onDraw=[&s,i](Actor& a,const ActorDrawContext& c){drawModel(s,a,c,52+i);};
        a.onShadow=[](Actor& a,const ActorDrawContext& c){auto v=screen(a.WorldPosition(),c.camera);c.renderer.DrawShadow(v.x,v.y,35,65);};
        auto& floor=s.scene.Create(a,"LandmarkFloor");floor.layer=ActorLayer::Ground;floor.SetBounds({-55,-25,55,25});
        floor.onDraw=[&s,i](Actor& a,const ActorDrawContext& c){auto v=screen(a.WorldPosition(),c.camera);s.models.DrawGround(c.renderer,52+i,v.x,v.y);};
    }
    for(size_t i=0;i<Story::Get().nodes.size();++i){auto& a=s.scene.Create(s.scenery,"StorySite",Story::Get().nodes[i].p);a.SetBounds({-85,-45,85,130});
        if(Story::Get().nodes[i].kind==Story::Kind::Footprint)a.layer=ActorLayer::Ground;
        a.onDraw=[i](Actor& a,const ActorDrawContext& c){auto& story=Story::Get();auto& node=story.nodes[i];
            bool stone=node.kind==Story::Kind::NameStone;
            bool lit=node.taken&&(stone||(node.kind==Story::Kind::OathLight&&story.phase==Story::Oath));
            if(!story.Active(i)&&!lit&&!stone)return;auto v=screen(a.WorldPosition(),c.camera);GameUI::Canvas ink{c.renderer,1,v.x,v.y};
            c.renderer.DrawGlow(v.x,v.y+(stone?43.f:22.f),52,.45f,.83f,1,stone?(lit?.30f:.08f):.22f);
            if(node.kind==Story::Kind::Reed){ink.icon(-13,18,7);ink.icon(10,28,7);}
            else if(node.kind==Story::Kind::Record){ink.plate(-17,3,34,45,{.77f,.72f,.54f,1});for(int line=0;line<4;++line)ink.rect(-11,12+line*8.f,22,1.5f,{.33f,.34f,.30f,1});}
            else if(node.kind==Story::Kind::Footprint){for(int j=0;j<3;++j){float x=-14+j*12.f,y=(j%2?6.f:0);ink.ellipse(x,y,4,7,{.36f,.29f,.20f,.95f});ink.ellipse(x+1,y+9,4,3,{.36f,.29f,.20f,.95f});}}
            else if(node.kind==Story::Kind::Ribbon){ink.tri(-24,5,0,16,-24,30,{.25f,.56f,.84f,1});ink.tri(24,5,24,30,0,16,{.40f,.69f,.92f,1});ink.diamond(0,16,7,GameUI::Gold);}
            else if(node.kind==Story::Kind::LakeMemory){float bob=std::sin(c.time*1.8f)*4;ink.icon(0,23+bob,6);ink.ellipse(0,1,19,5,{.44f,.74f,.87f,.25f});}
            else if(stone)c.renderer.DrawEnvironment(Renderer::NameStoneFirst+int(i)-18,v.x,v.y,1.15f,0);
            else if(node.kind==Story::Kind::OathLight){c.renderer.DrawEnvironment(30,v.x,v.y,.90f);if(lit)c.renderer.DrawFlame(v.x,v.y+83,.65f);ink.center(0,-19,node.name,.41f,lit?GameUI::Gold:GameUI::Muted);}
            else if(node.kind!=Story::Kind::Altar){c.renderer.DrawEnvironment(30,v.x,v.y,1.1f);}
        };
        auto kind=Story::Get().nodes[i].kind;
        if(kind==Story::Kind::Record||kind==Story::Kind::LakeRune||kind==Story::Kind::TempleRune||kind==Story::Kind::OathLight||kind==Story::Kind::NameStone){auto& floor=s.scene.Create(a,"StorySiteFloor");floor.layer=ActorLayer::Ground;floor.SetBounds({-85,-40,85,40});
            floor.onDraw=[i,kind](Actor& a,const ActorDrawContext& c){auto v=screen(a.WorldPosition(),c.camera);
                if(kind==Story::Kind::NameStone)c.renderer.DrawEnvironmentGround(Renderer::NameStoneFirst+int(i)-18,v.x,v.y,1.15f,0);
                else c.renderer.DrawEnvironment(13,v.x,v.y,1.1f);};}
        if(kind==Story::Kind::NameStone){a.SetBounds({-95,-55,95,140});a.onShadow=[](Actor& a,const ActorDrawContext& c){auto v=screen(a.WorldPosition(),c.camera);c.renderer.DrawShadow(v.x,v.y,23,45);};}
    }
    auto& ambient=s.scene.Create(s.scenery,"Fireflies");ambient.layer=ActorLayer::Effect;ambient.ClearBounds();
    ambient.onDraw=[](Actor&,const ActorDrawContext& c){if(OpenWorld::InMayorHouse())return;
        auto ending=Story::Get().World();if(ending.mood>=0&&ending.mood!=1){
            int count=ending.mood==2?20:14;for(int i=0;i<count;++i){
                float speed=ending.mood==2?21.f:ending.mood==0?-17.f:-9.f;
                float x=std::sin(i*17.1f)*c.width*.48f+std::sin(c.time*.4f+i)*18;
                float y=std::fmod(i*73.f+c.time*speed+c.height*100,float(c.height))-c.height*.5f;
                if(ending.mood==0)c.renderer.DrawSolidEllipse(x,y,2,2,8,.85f,.92f,1,.55f);
                else if(ending.mood==2)c.renderer.DrawGlow(x,y,8,.55f,.88f,1,.30f);
                else c.renderer.DrawSolidEllipse(x,y,3,1.5f,8,1,.80f,.47f,.60f);
            }return;
        }
        for(int i=0;i<28;++i){
        float x=std::sin(i*17.f+c.time*.08f)*c.width*.5f,y=std::cos(i*29.f+c.time*.11f)*c.height*.45f;
        float pulse=.5f+.5f*std::sin(c.time*1.2f+i);bool blue=i%3!=0;
        c.renderer.DrawGlow(x,y,blue?17.f:13.f,blue?.50f:1.f,blue?.82f:.87f,blue?1.f:.55f,.24f*pulse);
        c.renderer.DrawSolidEllipse(x,y,1.5f,1.5f,12,blue?.65f:1.f,blue?.93f:.95f,blue?1.f:.68f,.73f*pulse);
    }};
    auto& camp=s.scene.Create(s.scenery,"Campfire",Camp);

    camp.SetBounds({-35,-35,45,65});
    camp.onDraw=[&s](Actor& a,const ActorDrawContext& c){drawModel(s,a,c,19);};
    camp.onShadow=[](Actor& a,const ActorDrawContext& c){modelShadow(a,c);};
}
void configureScene(State& s){
    s.controller.onUpdate=[](Actor&,float dt){simulate(dt);};
    for(auto p:{Point{-18,7.2f},Point{-3,7.2f},Point{3,7.2f},Point{20.5f,8.f}}){
        auto& sign=s.scene.Create(s.world,"RoadSign",p);sign.SetBounds({-145,-20,220,105});
        sign.onShadow=[](Actor& a,const ActorDrawContext& c){modelShadow(a,c);};
        sign.onDraw=[](Actor& a,const ActorDrawContext& c){auto v=screen(a.WorldPosition(),c.camera);auto& r=c.renderer;
            rectangle(r,v.x-4,v.y,8,55,.29f,.22f,.15f);
            rectangle(r,v.x-125,v.y+39,290,49,.16f,.20f,.17f,.98f);
            label(r,v.x-115,v.y+51,a.p.x<0?L"잔향의 숲 →":L"← 달빛마을",.96f,.85f,.59f);
        };
    }
    for(int i=0;i<3;++i){auto& ground=s.scene.Create(s.world,"TerrainBatch");ground.layer=ActorLayer::Ground;ground.drawOrder=-100;ground.SetBounds({-Size*42.f,-Size*42.f,Size*42.f,21});
        ground.onDraw=[&s,i](Actor& a,const ActorDrawContext& c){const int materials[]={13,5,8};const auto& mesh=s.terrain[i];auto offset=screen(a.WorldPosition(),c.camera);
            if(mesh.count)c.renderer.DrawCachedModel(mesh.buffer,mesh.count,offset.x,offset.y,1,0,materials[i]);};}
    s.playerActor.SetBounds({-45,-35,55,120});
    s.playerActor.onDraw=[&s](Actor& a,const ActorDrawContext& c){auto v=screen(a.WorldPosition(),c.camera);
        if(s.titleScreen)return;
        c.renderer.DrawCharacter(0,v.x,v.y,1.12f,OpenWorld::FacingYaw(s.direction),s.walk,s.moving?1.f:0.f,s.invulnerable>0?.6f:0);};
    s.playerActor.onShadow=[&s](Actor& a,const ActorDrawContext& c){if(!s.titleScreen)modelShadow(a,c);};
    auto& slash=s.scene.Create(s.playerActor,"Slash");slash.layer=ActorLayer::Effect;slash.SetBounds({-110,-35,110,85});
    slash.onDraw=[&s](Actor& a,const ActorDrawContext& c){if(s.slash<=0)return;auto p=a.WorldPosition();Point center=screen(p,c.camera);float angle=std::atan2(s.slashDirection.y,s.slashDirection.x);
        for(int i=0;i<16;++i){float a=angle-1.1f+i*2.2f/16,b=a+2.2f/16;
            Point va=screen({p.x+std::cos(a)*1.8f,p.y+std::sin(a)*1.8f},c.camera);
            Point vb=screen({p.x+std::cos(b)*1.8f,p.y+std::sin(b)*1.8f},c.camera);
            c.renderer.DrawSolidTriangle(center.x,center.y+25,va.x,va.y+25,vb.x,vb.y+25,.85f,.91f,.78f,s.slash*2.5f);}};
    auto& telegraphs=s.scene.Create(s.world,"AttackTelegraphs");telegraphs.layer=ActorLayer::Ground;telegraphs.drawOrder=100;telegraphs.onDraw=[&s](Actor&,const ActorDrawContext& c){drawHazards(s,c);};
    s.enemies.configure=[&s](Enemy& e){e.name="Enemy";e.SetBounds({-180,-120,180,330});
        e.onUpdate=[&s](Actor& a,float dt){updateEnemy(s,static_cast<Enemy&>(a),dt);};
        e.onDraw=[&s](Actor& a,const ActorDrawContext& c){auto& e=static_cast<Enemy&>(a);if(e.hp<=0||!enemyActive(e))return;
            auto v=screen(a.WorldPosition(),c.camera);float size=e.species==Combat::FinalGuardian?2.f:e.species==Combat::MossKing?2.5f:e.role>=2?1.7f:e.species==Combat::Wolf?.9f:.80f;
            if(e.jumpRemaining>0)v.y+=std::sin((1-e.jumpRemaining/.45f)*3.14159265f)*(e.role>=2?90.f:42.f);
            auto delta=Point{s.player.x-e.p.x,s.player.y-e.p.y};if(e.dashRemaining>0)delta=e.dashVelocity;
            c.renderer.DrawCreature(e.species,v.x,v.y,size,OpenWorld::FacingYaw(delta),e.phase,e.dashRemaining>0?1.f:e.windup<=0?.6f:0,e.flash>0?.7f:0);
        };
        e.onShadow=[](Actor& a,const ActorDrawContext& c){auto& e=static_cast<Enemy&>(a);if(e.hp>0&&enemyActive(e)){auto v=screen(a.WorldPosition(),c.camera);c.renderer.DrawShadow(v.x,v.y,e.role>=2?38.f:14.f,e.role>=2?80.f:30.f);}};
        auto& health=s.scene.Create(e,"HealthAndWindup");health.layer=ActorLayer::Effect;health.SetBounds({-125,-60,125,230});
        health.onDraw=[&s,&e](Actor& a,const ActorDrawContext& c){auto p=a.WorldPosition();if(e.hp<=0||distance(s.player,p)>=12||!enemyActive(e))return;auto v=screen(p,c.camera);auto& r=c.renderer;
            float y=v.y+(e.role>=2?190.f:e.species==Combat::Wolf?70.f:55.f),w=e.role>=2?100.f:38.f;
            rectangle(r,v.x-w*.5f,y,w,5,.10f,.10f,.12f);rectangle(r,v.x-w*.5f,y,w*e.hp/e.maxHp,5,.79f,.31f,.27f);
            if(e.role||e.species==Combat::Wolf){GameUI::Canvas ink{r,1,v.x,y+14};ink.center(0,0,e.role?Story::BossName(e.role):L"회색 늑대",.44f,GameUI::Gold);}
        };
    };
    s.drops.configure=[&s](Drop& d){d.SetBounds({-35,-35,45,45});
        d.onDraw=[&s](Actor& a,const ActorDrawContext& c){drawModel(s,a,c,20);};
        d.onShadow=[](Actor& a,const ActorDrawContext& c){modelShadow(a,c);};
    };
    s.floating.configure=[&s](FloatText& f){f.layer=ActorLayer::Overlay;f.SetBounds({-30,40,64.f*float(f.text.size()),150});
        f.onUpdate=[&s](Actor& a,float dt){if(s.statsOpen||s.inventoryOpen||Story::Get().panel!=Story::Panel::None)return;auto& f=static_cast<FloatText&>(a);f.life-=dt;if(f.life<=0&&f.Parent())f.Parent()->Remove(f);};
        f.onDraw=[](Actor& a,const ActorDrawContext& c){auto& f=static_cast<FloatText&>(a);auto p=a.WorldPosition();auto v=screen(p,c.camera);
            label(c.renderer,v.x-20,v.y+82+(1.5f-f.life)*20,f.text,1,f.damage?.66f:.91f,.60f);};};
    auto& hud=s.hud;hud.layer=ActorLayer::UI;hud.space=ActorSpace::Screen;
    hud.onDraw=[&s](Actor&,const ActorDrawContext& c){drawHud(s,c.renderer,c.width,c.height);};
}
} // namespace
Monitoring::Region MonitorRegion(bool active){
    Monitoring::Region region;
    region.id="forest";region.name=Monitoring::Utf8(L"잔향의 숲");region.active=active;
    if(!game){region.status="offline";return region;}
    bool attacking=false;
    for(const auto& enemy:game->enemies){
        if(enemy.hp>0&&enemyActive(enemy)){++region.monsterCount;if(enemy.windup>0)attacking=true;}
    }
    region.status=game->dead?"danger":attacking?"warning":"normal";
    return region;
}
Monitoring::Game MonitorGame(){
    Monitoring::Game out;if(!game)return out;const auto& s=*game;const auto& story=Story::Get();
    const char* panels[]={"none","blacksmith","herbalist","lake-puzzle","temple-puzzle","ending-choice","ending","journal","memory"};
    out.panel=s.audioOpen?"sound-settings":s.statsOpen?"stats":s.inventoryOpen?"inventory":panels[int(story.panel)];
    out.paused=s.titleScreen||s.dead||s.audioOpen||s.statsOpen||s.inventoryOpen||story.panel!=Story::Panel::None;
    out.mode=s.titleScreen?"title":s.dead?"dead":story.phase==Story::Finished?"ending":out.paused?"paused":"playing";
    out.player.hp=s.hp;out.player.maxHp=s.maxHp();out.player.level=s.level;out.player.xp=s.xp;out.player.nextLevelXp=s.threshold();
    out.player.gold=story.gold;out.player.potions=s.potions;out.player.shards=s.shards;out.player.weapon=s.weapon;
    out.player.x=s.player.x;out.player.y=s.player.y;out.player.moving=s.moving&&!out.paused;out.player.running=out.player.moving&&s.sprinting;
    out.player.location=Monitoring::Utf8(OpenWorld::InMayorHouse()?L"촌장님의 집":s.player.x>=0?L"잔향의 숲":L"달빛마을");
    out.phase=story.phase;out.quest=story.QuestNumber();out.chapter=Monitoring::Utf8(story.Chapter().c_str());out.title=Monitoring::Utf8(story.Title().c_str());out.objective=Monitoring::Utf8(story.Objective().c_str());
    for(auto& task:story.Tasks())out.tasks.push_back({Monitoring::Utf8(task.text.c_str()),task.value,task.total});
    out.memories=int(story.memories.size());out.unreadMemories=story.UnreadMemories();int unread=story.LatestUnread();
    if(!story.memories.empty())out.latestMemory=Monitoring::Utf8(Story::MemoryTitle(story.memories[unread>=0?unread:int(story.memories.size())-1]));
    if(story.panel==Story::Panel::Memory&&!story.memories.empty()){
        auto id=story.memories[story.memoryIndex];out.readingMemory=Monitoring::Utf8(Story::MemoryTitle(id));out.memoryPage=story.memoryPage+1;out.memoryPages=int(Story::MemoryPages(id,story).size());}
    out.support=story.support;out.ending=story.ending;if(story.ending>=0)out.endingTitle=Monitoring::Utf8(story.EndingTitle().c_str());
    const int ids[]={Story::Mara,Story::Iven,Story::Nia,Story::Orin,Story::Sella};const wchar_t* names[]={L"마라 촌장",L"조사자 이벤",L"니아",L"약초꾼 오린",L"직조공 셀라"};
    for(int i=0;i<5;++i)if(story.testimonies&(1u<<i))out.pledges.push_back({Monitoring::Utf8(names[i]),Monitoring::Utf8(Story::PledgeCost(ids[i]))});
    auto world=story.World();out.dryFountain=world.dryFountain;out.dormantFlowers=world.dormantFlowers;out.bellSilent=world.bellSilent;out.freedSpirits=world.freedSpirits;
    out.kills=s.kills;for(int species=0;species<7;++species)out.species.push_back({Monitoring::Utf8(Combat::Details(species).name),0});
    for(const auto& enemy:s.enemies){bool active=enemy.IsEnabled()&&enemyActive(enemy)&&enemy.hp>0;
        if(active)++out.species[enemy.species].alive;
        if(enemy.role>=2&&!enemy.summoned){Monitoring::Boss boss;boss.id="boss-"+std::to_string(enemy.role);boss.name=Monitoring::Utf8(Combat::Details(enemy.species).name);
            boss.hp=std::max(0,enemy.hp);boss.maxHp=enemy.maxHp;boss.stage=Combat::Enrage(enemy.species,enemy.hp,enemy.maxHp)+1;boss.active=active;
            boss.x=enemy.p.x;boss.y=enemy.p.y;boss.state=enemy.hp<=0?"defeated":!active?"sealed":enemy.windup>0?"casting":s.player.x>=0&&distance(enemy.p,s.player)<15?"combat":"idle";
            if(active&&enemy.windup>0)boss.pattern=Monitoring::Utf8(enemy.castLabel.c_str());out.bosses.push_back(boss);}
    }
    auto audio=Audio::GetSettings();out.musicVolume=audio.music;out.effectsVolume=audio.effects;out.muted=audio.muted;out.audioAvailable=audio.available;
    return out;
}
bool InForest(){return game&&game->player.x>=0;}
bool OnTitleScreen(){return game&&game->titleScreen;}
void soundFrame(State& s,float dt){
    auto& story=Story::Get();bool known=s.soundHp>=0;
    if(known){
        if(s.hp<s.soundHp)Audio::Play(s.dead?Audio::Effect::Death:Audio::Effect::Hurt);
        if(story.phase!=s.soundPhase||s.level>s.soundLevel)Audio::Play(story.phase==Story::Finished?(story.ending==0?Audio::Effect::Hit:story.ending==1?Audio::Effect::Bell:story.ending==2?Audio::Effect::Rune:Audio::Effect::Quest):s.soundPhase==Story::Bell?Audio::Effect::Bell:Audio::Effect::Quest);
        if(story.gold!=s.soundGold)Audio::Play(Audio::Effect::Coin);
        if(s.shards>s.soundShards)Audio::Play(Audio::Effect::Pickup);
        if(s.potions<s.soundPotions)Audio::Play(Audio::Effect::Potion);
        if(int(story.panel)!=s.soundPanel)Audio::Play(story.panel==Story::Panel::None?Audio::Effect::Close:Audio::Effect::Open);
        if(story.puzzleStep!=s.soundPuzzle||story.wheels!=s.soundWheels)Audio::Play(Audio::Effect::Rune);
    }
    s.soundHp=s.hp;s.soundPhase=story.phase;s.soundGold=story.gold;s.soundShards=s.shards;s.soundPotions=s.potions;
    s.soundPanel=int(story.panel);s.soundLevel=s.level;s.soundPuzzle=story.puzzleStep;s.soundWheels=story.wheels;
    bool boss=false;if(!s.titleScreen&&s.player.x>=0)for(auto& e:s.enemies)
        if(e.role>=2&&e.hp>0&&enemyActive(e)&&distance(s.player,e.p)<15){boss=true;break;}
    Audio::SetTheme(s.titleScreen?Audio::Theme::Title:story.phase==Story::Finished?(story.ending==0?Audio::Theme::Forest:story.ending==1?Audio::Theme::Title:story.ending==2?Audio::Theme::Ending:Audio::Theme::Village):boss?Audio::Theme::Boss:s.player.x>=0?Audio::Theme::Forest:Audio::Theme::Village);
    if(s.moving&&!s.audioOpen&&!s.dead&&!s.titleScreen&&story.panel==Story::Panel::None&&!s.statsOpen&&!s.inventoryOpen){
        s.stepSound-=dt;if(s.stepSound<=0){Audio::Play(Audio::Effect::Step);s.stepSound=s.sprinting?.27f:.40f;}
    }else s.stepSound=0;
}
void Update(float dt){if(game){
    auto& s=*game;s.noticeTimer=std::max(0.f,s.noticeTimer-dt);
    if(s.titleScreen||s.audioOpen){s.time+=dt;s.moving=false;OpenWorld::SetVillagePaused(true);soundFrame(s,dt);return;}
    OpenWorld::SetVillagePaused(s.statsOpen||s.inventoryOpen||s.dead||Story::Get().panel!=Story::Panel::None);s.scene.Update(dt);pruneSummons(s);auto& story=Story::Get();
    if(story.pendingXp){int reward=story.pendingXp;story.pendingXp=0;addXp(s,reward);}
    if(!story.message.empty()){say(s,story.message);story.message.clear();}
    Point camera=OpenWorld::ViewCamera(s.player);OpenWorld::SyncVillage(s.player,camera,s.walk,s.moving);soundFrame(s,dt);
}}

void Draw(Renderer& r,int width,int height){
    if(!game)return;State& s=*game;Point camera=OpenWorld::ViewCamera(s.playerActor.WorldPosition());float zoom=OpenWorld::ViewZoom(s.player);
    static bool layoutChecked=false;
    if(!layoutChecked&&(Performance::Environment("SG_WORLD_SELFTEST","0")=="1"||Performance::Environment("SG_NARRATIVE_SELFTEST","0")=="1")){
        GameUI::Canvas measure{r,1,0,0};Story::Campaign preview;preview.Reset();preview.testimonies=31;preview.support=5;
        for(int i=0;i<int(Story::Memory::Count)-1;++i)for(auto& page:Story::MemoryPages(Story::Memory(i),preview))
            if(measure.lines(page,720,.64f)>9){std::wcerr<<L"Memory page overflow: "<<Story::MemoryTitle(Story::Memory(i))<<L"\n";throw std::runtime_error("Memory layout regression");}
        for(int ending=0;ending<4;++ending){preview.ending=ending;for(auto& page:preview.EndingPages())if(measure.lines(page,740,.60f)>10)throw std::runtime_error("Ending layout regression");}
        layoutChecked=true;std::cout<<"NARRATIVE_LAYOUT_SELFTEST PASS: all discovered memory pages and four ending page sets fit readable text areas\n";
    }
    if(s.npcGallery){
        glClearColor(.15f,.20f,.23f,1);r.BeginFrame();r.SetZoom(1);r.SetWorld(0,0,0);float ui=std::min(width/1600.f,height/1000.f);
        const wchar_t* names[]={L"마라 촌장",L"어부 토벤",L"빵집 일제",L"경비병 렌",L"니아",L"약초꾼 오린",L"직조공 셀라",L"순례자 에다",L"방앗간지기 돈",L"도예가 주리",L"마구간지기 카데",L"정원사 미라",L"나룻배꾼 보라",L"이야기꾼 유나",L"북문 기사 하네",L"숲지기 소리",L"조사자 이벤",L"노인 가란",L"대장장이 브람"};
        for(int id=0;id<19;++id){float x=(id%5-2)*295*ui,y=(240-(id/5)*215)*ui;r.DrawVillager(id,x,y,1.65f*ui,-.08f,0,0);GameUI::Canvas ink{r,ui,x,y};ink.center(0,-27,names[id],.53f,GameUI::Pale);}
        r.EndFrame(0);GameUI::Canvas ink{r,ui,0,0};ink.center(0,440,L"달빛마을 · 각자의 모습과 직업",.92f,GameUI::Pale);return;
    }
    OpenWorld::SyncVillage(s.player,camera,s.walk,s.moving);
    ActorDrawContext context{r,camera,int(width/zoom),int(height/zoom),s.time,&r};
    s.hud.SetClip({-width*.5f,-height*.5f,width*.5f,height*.5f});
    if(OpenWorld::InMayorHouse())glClearColor(.10f,.10f,.14f,1);else glClearColor(.12f,.20f,.18f,1);
    r.BeginFrame();r.SetZoom(zoom);r.SetWorld(camera.x,camera.y,s.time);
    s.scene.PrepareRender(context);
    Performance::Profiler::Get().Gauge("gameplay.enemies",double(s.enemies.size()));
    Performance::Profiler::Get().Gauge("gameplay.drops",double(s.drops.size()));
    Performance::Profiler::Get().Gauge("gameplay.floating_texts",double(s.floating.size()));
    Performance::Profiler::Get().Gauge("gameplay.total_xp",s.totalXp);Performance::Profiler::Get().Gauge("gameplay.hazards",double(s.hazards.size()));
    s.scene.Draw(ActorLayer::Ground,context);r.SetMaterial(0);
    auto campLight=screen(Camp,camera);r.DrawGlow(campLight.x,campLight.y,130,1,.72f,.32f,.22f+.015f*std::sin(s.time*3));
    for(int i=0;i<6;++i){auto v=screen(Landmarks[i],camera);if(std::abs(v.x)<context.width/2+130&&std::abs(v.y)<context.height/2+130)
        r.DrawGlow(v.x,v.y,110,i==1?.4f:1.f,.89f,.67f,.18f);}
    OpenWorld::DrawVillageLights();
    s.scene.Draw(ActorLayer::World,context);s.scene.Draw(ActorLayer::Effect,context);
    s.scene.Draw(ActorLayer::Overlay,context);r.EndFrame(s.time);r.SetZoom(1);
    context.width=width;context.height=height;
    s.scene.PrepareRender(context);s.scene.Draw(ActorLayer::UI,context);
}
} // FirstLevel
