/* Copyright 2022 Lee Taek Hee (Tech University of Korea).
   Distributed under the What The Hell License, without warranty. */
#include "stdafx.h"
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include "Dependencies/glew.h"
#include "Dependencies/freeglut.h"
#include "Renderer.h"
#include "FirstLevel.h"
#include "SceneGraph.h"
bool firstLevelActive=true;

using V=ActorPoint;
struct C { float r, g, b, a; };
struct Person : Actor { const wchar_t* name; C coat; const wchar_t* lines[3]; int talks;
    Person(const wchar_t* name,V p,C coat,std::initializer_list<const wchar_t*> lines,int talks):Actor("Person",p),name(name),coat(coat),talks(talks){std::copy(lines.begin(),lines.end(),this->lines);}
};
struct Building : Actor { C roof; Building(V p,C roof):Actor("Building",p),roof(roof){} };
struct Tree : Actor { float size; Tree(V p,float size):Actor("Tree",p),size(size){} };
struct Pillar : Actor { float height; Pillar(V p,float height):Actor("Pillar",p),height(height){} };
struct Herb : Actor { bool picked; Herb(V p,bool picked):Actor("Herb",p),picked(picked){} };
const int MapSize = 36;
const V Lake = {27, 24}, Ruin = {26, 9}, Bell = {18, 17}, Well = {16, 18};
Renderer* renderer = nullptr;
int width = 1600, height = 1000, stage = 0, collected = 0;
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
float dist(V a, V b) { return std::hypot(a.x-b.x, a.y-b.y); }
V iso(V p) { return {(p.x-p.y)*42, -(p.x+p.y)*21}; }
V screen(V p) { V s=iso(p); return {s.x-camera.x,s.y-camera.y}; }
C shade(C c,float s) { return {c.r*s,c.g*s,c.b*s,c.a}; }
void rect(float x,float y,float w,float h,C c) {
    renderer->DrawSolidQuad(x-w/2,y-h/2,x+w/2,y-h/2,x+w/2,y+h/2,x-w/2,y+h/2,c.r,c.g,c.b,c.a);
}
void tri(V a,V b,V d,C c) { renderer->DrawSolidTriangle(a.x,a.y,b.x,b.y,d.x,d.y,c.r,c.g,c.b,c.a); }
void ellipse(float x,float y,float rx,float ry,C c) { renderer->DrawSolidEllipse(x,y,rx,ry,32,c.r,c.g,c.b,c.a); }
void diamond(V p,float w,float h,C c) {
    renderer->DrawSolidQuad(p.x,p.y+h/2,p.x+w/2,p.y,p.x,p.y-h/2,p.x-w/2,p.y,c.r,c.g,c.b,c.a);
}
bool visible(V p,float margin=150) { V s=screen(p); return std::abs(s.x)<width/2+margin && std::abs(s.y)<height/2+margin; }
void text(float x,float y,const std::wstring& s,C c={.92f,.94f,.89f,1}) { renderer->DrawText(x,y,s.c_str(),c.r,c.g,c.b,c.a); }
void say(const std::wstring& s) { message=s; messageTime=10; }
bool lake(V p) { return std::pow((p.x-Lake.x)/5.8f,2)+std::pow((p.y-Lake.y)/4.5f,2)<1; }
bool ruin(V p) { return dist(p,Ruin)<3.5f; }
struct Curve { V a,b,c,d; };
const Curve paths[] = {
    {{18,18},{15,20},{12,16},{10.8f,12.2f}},
    {{18,18},{20,19.2f},{21,18.5f},{23,20.2f}},
    {{18,18},{16.9f,14},{19.5f,12},{18,10}},
    {{18,10},{20,8.8f},{23,11.4f},{26,9}},
    {{18,18},{19,21},{17,23},{18,26}}
};
V curvePoint(const Curve& c,float t) {
    float s=1-t;
    return {s*s*s*c.a.x+3*s*s*t*c.b.x+3*s*t*t*c.c.x+t*t*t*c.d.x,
        s*s*s*c.a.y+3*s*s*t*c.b.y+3*s*t*t*c.c.y+t*t*t*c.d.y};
}
bool road(V p) {
    if(dist(p,{18,18})<2.4f) return true;
    for(const auto& c:paths) for(int i=0;i<=48;++i) if(dist(p,curvePoint(c,i/48.f))<.85f) return true;
    return false;
}
bool blocked(V p) {
    Performance::Profiler::Get().Count("collision.village_queries");
    if(p.x<.5f||p.y<.5f||p.x>35.5f||p.y>35.5f||lake(p)||dist(p,Well)<.6f) return true;
    for(const auto& b:buildings) if(std::abs(p.x-b.p.x)<.85f&&std::abs(p.y-b.p.y)<.85f) return true;
    for(const auto& t:trees) if(dist(p,t.p)<.28f) return true;
    for(const auto& t:pillars) if(dist(p,t.p)<.42f) return true;
    return false;
}
void reset() {
    PERF_SCOPE("village.reset");if(renderer)renderer->ClearStaticGeometry();
    stage=collected=0; player={18,19}; walk=0; moving=false;
    std::fill(keys,keys+256,false);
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
        {L"마구간지기 카데",{23,16.5f},{.39f,.46f,.34f,1},{L"말들이 북쪽 길만 보면 멈춰 서. 예전에는 잘 다녔는데.",L"돌아올 땐 광장 쪽으로 와. 숲 안쪽은 길이 끊겼어.",L"말들이 이제 조용하네. 오늘은 푹 자겠어."},0},
        {L"정원사 미라",{16,25.5f},{.43f,.57f,.35f,1},{L"누가 화단에 발자국을 남겼어. 아이들한테 물어도 아니래.",L"달빛풀은 밟아도 다시 일어나더라. 그래도 조심히 다뤄 줘.",L"발자국이 없어졌네. 비도 안 왔는데."},0},
        {L"나룻배꾼 보라",{21,24},{.25f,.43f,.51f,1},{L"나루는 문 닫았어. 돌아오는 배가 없어서 말이야.",L"호수는 돌아서 가. 얕아 보여도 바닥이 갑자기 꺼져.",L"배를 기다렸다고? 나는 오늘 하루 종일 그물을 손봤는데."},0},
        {L"이야기꾼 유나",{16.7f,20.5f},{.64f,.32f,.36f,1},{L"옛날에는 저 종을 두 사람이 함께 울렸대. 혼자서는 너무 무거웠거든.",L"어느 날부터 혼자 울릴 수 있게 됐지. 그 뒤 이야기는 아무도 몰라.",L"종은 원래 한 사람이 울리는 거야. 내가 다른 말을 했니?"},0},
        {L"북문지기 하네",{18,11.5f},{.35f,.42f,.44f,1},{L"예배당에 간다면 낮에 다녀와. 밤에는 돌계단이 잘 안 보여.",L"입구의 무너진 기둥만 피하면 돼. 안쪽은 아직 걸을 만해.",L"예배당 쪽에서 불빛을 봤어. 네가 켜 두고 온 건가?"},0},
        {L"숲지기 소리",{10,13},{.26f,.47f,.32f,1},{L"올해는 안개가 낮게 깔리네. 길 가장자리만 보고 걸어.",L"붉은 천 옆에 달빛풀이 있어. 뿌리까지 뽑지는 말고.",L"숲이 갑자기 조용해졌어. 늘 듣던 소리가 하나 빠진 것 같아."},0},
        {L"조사자 이벤",{27.8f,11},{.46f,.40f,.34f,1},{L"묘비인 줄 알았는데 마을 사람들 이름이 새겨져 있어. 살아 있는 사람들 말이야.",L"돌에 난 자국을 봐. 오래된 상처 위에 새로 긁은 흔적이 있어.",L"내 수첩에도 빈 줄이 생겼어. 잉크가 번진 건 아닌데."},0},
        {L"호숫가 노인 가란",{29,29},{.49f,.47f,.41f,1},{L"저녁 종이 울리면 모두 집으로 돌아가지. 늘 한 사람만 빼고.",L"누가 남았는지는 묻지 말게. 대답할 수 있는 사람이 없어.",L"또 저녁이 왔구먼. 자네는 집으로 돌아가게."},0}
    };
    herbs={{{10.8f,12.2f},false},{{23,20.2f},false},{{26,9},false}};
    pillars={{{24.7f,8.5f},65},{{27.3f,8.5f},49},{{24.7f,10.5f},36},{{27.3f,10.5f},58},{{26,7.6f},18}};
    trees.clear();
    for(int x=2;x<35;x+=2) for(int y=2;y<35;y+=2) {
        V p={x+.35f*std::sin(float(y*7)),y+.35f*std::cos(float(x*5))};
        if((x<12||y<7||x>31||y>31)&&!road(p)&&!lake(p)&&!ruin(p)) {
            bool clear=true;
            for(const auto& h:herbs) if(dist(p,h.p)<1.3f) clear=false;
            for(const auto& n:people) if(dist(p,n.p)<1.3f) clear=false;
            if(clear) trees.push_back({p,.85f+float((x+y)%5)*.1f});
        }
    }
    camera=iso(player); camera.y-=20;
    say(L"마라 촌장이 광장에서 기다리고 있습니다.");
}
int nearPerson() {
    int best=-1; float d=1.2f;
    for(int i=0;i<(int)people.size();++i) if(dist(player,people[i].p)<d) {d=dist(player,people[i].p);best=i;}
    return best;
}
int nearHerb() { for(int i=0;i<(int)herbs.size();++i) if(!herbs[i].picked&&dist(player,herbs[i].p)<1.1f) return i; return -1; }
void interact() {
    PERF_SCOPE("village.interact");
    int h=nearHerb(), n=nearPerson();
    if(stage==1&&h>=0) {herbs[h].picked=true; ++collected; if(collected==3) stage=2; say(collected==3?L"세 포기를 모두 모았습니다. 광장의 종으로 돌아가세요.":L"달빛풀을 조심스럽게 꺾었습니다. 손에 풀 향기가 남습니다.");}
    else if(stage==2&&dist(player,Bell)<1.2f) {stage=3;say(L"종이 한 번 울렸다. 잠시 뒤, 누군가의 이름이 떠오르지 않았다.");}
    else if(n>=0) {
        Person& p=people[n];
        int line=stage==3?2:(stage==0?0:1);
        if(p.talks++%2&&stage!=3) line=1-line;
        say(std::wstring(p.name)+L"\n"+p.lines[line]);
        if(n==0&&stage==0) stage=1;
    } else if(dist(player,Ruin)<2) say(L"이름이 지워진 기념비\n돌을 긁어낸 자리가 유난히 희다. 아직 돌가루가 남아 있다.");
    else if(dist(player,Bell)<1.2f) say(L"종 아래에 약초를 놓았던 자국이 남아 있다. 매년 같은 자리에 놓은 듯하다.");
}
void shadow(V p,float radius,float tall) {
    V s=screen(p);
    renderer->DrawShadow(s.x,s.y,radius,tall*.65f);
}
void box(V p,float w,float d,float h,C c) {
    V s=screen(p);
    renderer->SetMaterial(1);
    renderer->DrawSolidQuad(s.x-w/2,s.y,s.x,s.y-d/2,s.x,s.y-d/2+h,s.x-w/2,s.y+h,c.r*.72f,c.g*.72f,c.b*.72f,c.a);
    renderer->DrawSolidQuad(s.x,s.y-d/2,s.x+w/2,s.y,s.x+w/2,s.y+h,s.x,s.y-d/2+h,c.r,c.g,c.b,c.a);
    diamond({s.x,s.y+h},w,d,shade(c,1.1f));
    renderer->SetMaterial(0);
}
void buildGround() {
    for(int x=0;x<MapSize;++x) for(int y=0;y<MapSize;++y) {
        V p={x+.5f,y+.5f};
        C c=ruin(p)?C{.43f,.46f,.41f,1}:C{.26f,.43f,.29f,1};
        if(x<12||y<7) c={.18f,.33f,.24f,1};
        renderer->SetMaterial(ruin(p)?1:2);
        diamond(screen(p),84.5f,42.5f,c);
    }
    // Continuous Bezier ribbons share edges; the wider layers soften soil into grass.
    renderer->SetMaterial(5);
    for(int layer=3;layer>=0;--layer) {
        float halfWidth=.55f+layer*.09f;
        C soil={.48f,.42f,.31f,layer==0?1.f:.20f};
        for(const auto& c:paths) for(int i=0;i<64;++i) {
            float t=i/64.f, u=(i+1)/64.f;
            V a=curvePoint(c,t),b=curvePoint(c,u);
            V before=curvePoint(c,std::max(0.f,t-.005f)),after=curvePoint(c,std::min(1.f,t+.005f));
            V nextBefore=curvePoint(c,std::max(0.f,u-.005f)),nextAfter=curvePoint(c,std::min(1.f,u+.005f));
            float len=std::max(.001f,dist(before,after)),nextLen=std::max(.001f,dist(nextBefore,nextAfter));
            V n={-(after.y-before.y)/len*halfWidth,(after.x-before.x)/len*halfWidth};
            V m={-(nextAfter.y-nextBefore.y)/nextLen*halfWidth,(nextAfter.x-nextBefore.x)/nextLen*halfWidth};
            V q0=screen({a.x+n.x,a.y+n.y}),q1=screen({a.x-n.x,a.y-n.y});
            V q2=screen({b.x-m.x,b.y-m.y}),q3=screen({b.x+m.x,b.y+m.y});
            renderer->DrawSolidQuad(q0.x,q0.y,q1.x,q1.y,q2.x,q2.y,q3.x,q3.y,soil.r,soil.g,soil.b,soil.a);
        }
        for(int i=0;i<96;++i) {
            float a=i*6.2831853f/96,b=(i+1)*6.2831853f/96,r=2.15f+layer*.08f;
            tri(screen({18,18}),screen({18+r*std::cos(a),18+r*std::sin(a)}),screen({18+r*std::cos(b),18+r*std::sin(b)}),soil);
        }
    }
    renderer->SetMaterial(0);
    // A continuous projected shoreline avoids a staircase of water tiles.
    const int segments=128;
    V center=screen(Lake);
    for(int i=0;i<segments;++i) {
        float a=i*6.2831853f/segments,b=(i+1)*6.2831853f/segments;
        V pa=screen({Lake.x+6.05f*std::cos(a),Lake.y+4.75f*std::sin(a)});
        V pb=screen({Lake.x+6.05f*std::cos(b),Lake.y+4.75f*std::sin(b)});
        tri(center,pa,pb,{.47f,.53f,.43f,1});
    }
    renderer->SetMaterial(3);
    for(int i=0;i<segments;++i) {
        float a=i*6.2831853f/segments,b=(i+1)*6.2831853f/segments;
        tri(center,screen({Lake.x+5.8f*std::cos(a),Lake.y+4.5f*std::sin(a)}),screen({Lake.x+5.8f*std::cos(b),Lake.y+4.5f*std::sin(b)}),{.16f,.44f,.51f,1});
    }
    renderer->SetMaterial(0);

}
struct CameraOriginScope {
    V previous;
    CameraOriginScope():previous(camera){camera={};}
    ~CameraOriginScope(){camera=previous;}
};
void ground(){
    renderer->DrawStaticGeometry("village_ground",-camera.x,-camera.y,[]{CameraOriginScope origin;buildGround();});
}
void buildHouse(const Building& b) {
    V s=screen(b.p);
    box(b.p,94,47,64,{.69f,.70f,.64f,1});
    // Gables and two distinct roof slopes share the wall footprint.
    renderer->SetMaterial(1);
    tri({s.x,s.y+40},{s.x+55,s.y+68},{s.x+27.5f,s.y+104},{.65f,.66f,.59f,1});
    renderer->SetMaterial(4);
    renderer->DrawSolidQuad(s.x-55,s.y+68,s.x,s.y+40,s.x+27.5f,s.y+104,s.x-27.5f,s.y+132,
        b.roof.r*.80f,b.roof.g*.80f,b.roof.b*.80f,1);
    renderer->DrawSolidQuad(s.x-27.5f,s.y+132,s.x+27.5f,s.y+104,s.x+55,s.y+68,s.x,s.y+96,
        b.roof.r*1.18f,b.roof.g*1.18f,b.roof.b*1.18f,1);
    renderer->SetMaterial(0);
    auto beam=[&](V a,V d,float thickness,C c) {
        float len=std::max(.01f,dist(a,d));
        V n={-(d.y-a.y)*thickness/len,(d.x-a.x)*thickness/len};
        renderer->DrawSolidQuad(a.x+n.x,a.y+n.y,d.x+n.x,d.y+n.y,d.x-n.x,d.y-n.y,a.x-n.x,a.y-n.y,c.r,c.g,c.b,c.a);
    };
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
    rect(s.x-10,s.y+111,12,30,{.49f,.51f,.47f,1});
    rect(s.x-10,s.y+128,17,4,{.60f,.62f,.56f,1});
}
void house(const Building& b){
    V s=screen(b.p);
    std::string key="house_"+std::to_string(b.roof.r)+"_"+std::to_string(b.roof.g)+"_"+std::to_string(b.roof.b);
    renderer->DrawStaticGeometry(key,s.x,s.y,[&]{CameraOriginScope origin;Building local(b);local.p={};buildHouse(local);});
    for(int i=0;i<5;++i) {
        float t=std::fmod(timeNow*.15f+i*.2f,1.f);
        ellipse(s.x-10+t*26,s.y+133+t*45,4+t*12,5+t*9,{.83f,.86f,.84f,(1-t)*.07f});
    }
}
void tree(const Tree& t) {
    V s=screen(t.p); float z=t.size;
    rect(s.x,s.y+22*z,9*z,46*z,{.30f,.26f,.20f,1});
    float sway=std::sin(timeNow*1.3f+t.p.x)*1.8f;
    for(int i=0;i<7;++i) {
        float a=i*2.399f;
        ellipse(s.x+std::cos(a)*18*z+sway,s.y+(63+std::sin(a)*17)*z,(24-i%3*2)*z,24*z,{.16f+i*.013f,.36f+i*.017f,.24f+i*.007f,1});
    }
    if(t.p.x<12&&t.p.y>10&&t.p.y<14) rect(s.x,s.y+25,13,4,{.75f,.22f,.25f,1});
}
void character(V p,C coat,int id,bool hero=false) {
    V s=screen(p);
    float scale=id==4?.78f:(id%5==0?1.04f:1.f);
    float cycle=hero&&moving?std::sin(walk):0;
    float breath=hero&&moving?std::abs(cycle)*1.1f:std::sin(timeNow*2+id)*.55f;
    auto point=[&](float x,float y)->V {return {s.x+x*scale,s.y+y*scale};};
    auto oval=[&](float x,float y,float rx,float ry,C c) {
        V v=point(x,y);ellipse(v.x,v.y,rx*scale,ry*scale,c);
    };
    auto limb=[&](V a,V b,float radius,C c) {
        float len=std::max(.01f,dist(a,b));
        V n={-(b.y-a.y)*radius/len,(b.x-a.x)*radius/len};
        renderer->DrawSolidQuad(a.x+n.x,a.y+n.y,b.x+n.x,b.y+n.y,b.x-n.x,b.y-n.y,a.x-n.x,a.y-n.y,c.r,c.g,c.b,c.a);
        ellipse(a.x,a.y,radius,radius,c);ellipse(b.x,b.y,radius,radius,c);
    };
    C skin={.78f-id%3*.04f,.62f-id%3*.025f,.49f-id%3*.02f,1};
    C leather={.27f,.25f,.22f,1},hair={.25f+id%4*.045f,.22f+id%3*.03f,.19f,1};
    for(int side=-1;side<=1;side+=2) {
        float step=side*cycle*3.8f;
        limb(point(side*4.f,23),point(side*4+step*.25f,13+step),2.9f*scale,{.32f,.34f,.34f,1});
        limb(point(side*4+step*.25f,13+step),point(side*4-step*.35f,4+step*.3f),2.5f*scale,leather);
        oval(side*4-step*.35f+1,3+step*.3f,4.2f,2.5f,leather);
    }
    // Tapered coat silhouette and lit folds, rather than a stack of circular body parts.
    renderer->DrawSolidQuad(s.x-7*scale,s.y+(42+breath)*scale,s.x+7*scale,s.y+(42+breath)*scale,
        s.x+10*scale,s.y+20*scale,s.x-9*scale,s.y+20*scale,coat.r,coat.g,coat.b,1);
    tri(point(-7,41+breath),point(-9,20),point(-2,20),shade(coat,.72f));
    tri(point(1,40+breath),point(3,21),point(7,22),shade(coat,1.14f));
    for(int side=-1;side<=1;side+=2) {
        float swing=-side*cycle*3;
        V shoulder=point(side*8.f,40+breath),elbow=point(side*11.f,32+swing),hand=point(side*10.f,25+swing);
        limb(shoulder,elbow,3.2f*scale,shade(coat,side<0?.78f:1.05f));
        limb(elbow,hand,2.5f*scale,coat);
        oval(side*10.f,24+swing,2.5f,3.2f,skin);
    }
    limb(point(-8,27),point(8,27),1.3f*scale,leather);
    oval(2,27,1.8f,1.8f,{.76f,.64f,.39f,1});
    oval(0,44+breath,2.8f,4,skin);
    oval(0,53+breath,7.5f,9,hair);
    oval(.7f,51+breath,6.3f,7.5f,skin);
    oval(-2,57+breath,6.5f,4.2f,hair);
    oval(-6,53+breath,2,4.5f,hair);
    bool back=hero&&facing.y>0;
    if(back) oval(0,53+breath,7,8.2f,hair);
    else {
        float gaze=hero?facing.x*1.2f:.5f;
        for(int side=-1;side<=1;side+=2) oval(gaze+side*2.1f,52+breath,.8f,1,{.16f,.18f,.18f,1});
        oval(1.2f,49.5f+breath,1,1,{.84f,.64f,.48f,1});
        if(id%5==0) oval(0,46+breath,4.3f,2.8f,shade(hair,1.6f));
    }
    if(id%4==0) {oval(0,60+breath,10,2.5f,shade(coat,.8f));oval(0,63+breath,6.5f,4,coat);}
    if(id%4==1) {
        limb(point(13,3),point(13,45),1.2f*scale,{.46f,.39f,.27f,1});
        oval(13,45,2,2,{.58f,.48f,.32f,1});
    }
    if(hero) {
        tri(point(-7,42),point(1,35),point(7,42),{.74f,.68f,.49f,1});
        limb(point(-6,41),point(7,26),1.2f*scale,{.53f,.41f,.27f,1});
        oval(8,24,4.5f,5.5f,leather);
    }
}
void drawHerb(const Herb& h) {
    if(h.picked) return; V s=screen(h.p); float bob=std::sin(timeNow*2.5f)*2;
    for(int i=5;i>0;--i) ellipse(s.x,s.y+14,7.f+i*3.f,5.f+i*2.f,{.40f,.82f,.82f,.025f});
    rect(s.x,s.y+8,2,16,{.30f,.61f,.39f,1});
    for(int i=0;i<5;++i) {float a=i*1.2566f;ellipse(s.x+std::cos(a)*5,s.y+18+bob+std::sin(a)*4,4,4,{.68f,.91f,.91f,1});}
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
void hud() {
    float left=-width*.5f+24,top=height*.5f-34;
    std::wstring objective=stage==0?L"저녁 종  ·  마라 촌장과 대화":stage==1?L"달빛풀 모으기  "+std::to_wstring(collected)+L" / 3":stage==2?L"광장의 종에 달빛풀 놓기":L"저녁 종  ·  완료";
    float headerWidth=std::min(530.f,float(width)-48);
    std::wstring objectiveLines=wrap(objective,std::max(12,int((headerWidth-24)/12)));
    int objectiveRows=1+int(std::count(objectiveLines.begin(),objectiveLines.end(),L'\n'));
    float headerHeight=objectiveRows*32.f+64;
    rect(left+headerWidth/2-8,top+22-headerHeight/2,headerWidth,headerHeight,{.07f,.10f,.10f,.86f});
    text(left,top,objectiveLines);
    text(left,top-objectiveRows*32.f-4,L"WASD 이동  E 대화  R 재시작  T 사냥터");
    const wchar_t* area=ruin(player)?L"잊힌 예배당":dist(player,Lake)<8?L"고요한 호수":player.x<12?L"붉은 실 숲":L"달빛마을";
    text(width*.5f-220,width<900?top-110:top,area);
    // Objective marker stays at the viewport edge when the target is off screen.
    V target=stage==0?people[0].p:Bell;
    if(stage==1) {float nearest=1000;for(const auto& h:herbs) if(!h.picked&&dist(player,h.p)<nearest){target=h.p;nearest=dist(player,h.p);}}
    if(stage<3) {V s=screen(target);float limitX=std::max(80.f,width*.5f-55),limitY=std::max(80.f,height*.5f-180);
        float factor=std::max(1.f,std::max(std::abs(s.x)/limitX,std::abs(s.y)/limitY));s.x/=factor;s.y/=factor;
        diamond({s.x,s.y+70},12,18,{.97f,.80f,.39f,1});}
    float panelWidth=std::min(900.f,float(width)-48);
    if(messageTime>0) {
        std::wstring lines=wrap(message,std::max(12,int((panelWidth-40)/12)));
        int rows=1+int(std::count(lines.begin(),lines.end(),L'\n'));
        float h=rows*32.f+28;
        rect(0,-height*.5f+45+h/2,panelWidth,h,{.055f,.075f,.08f,.92f});
        text(-panelWidth/2+20,-height*.5f+45+h-32,lines);
    }
    int n=nearPerson();
    std::wstring prompt=stage==1&&nearHerb()>=0?L"E  달빛풀 줍기":n>=0?std::wstring(L"E  대화: ")+people[n].name:dist(player,Bell)<1.2f?L"E  종 살펴보기":dist(player,Ruin)<2?L"E  기념비 조사":L"";
    text(-panelWidth/2+20,-height*.5f+16,prompt,{.96f,.82f,.50f,1});
}
void updateVillage(float dt) {
    PERF_SCOPE("village.player_update");
    float sx=float(keys['d'])-float(keys['a']),sy=float(keys['w'])-float(keys['s']);
    V v={sx-sy,-sx-sy};float len=std::hypot(v.x,v.y);V old=player;
    if(villagePlayer.IsEnabled()&&len>0) {v.x/=len;v.y/=len;V p={player.x+v.x*3.8f*dt,player.y};if(!blocked(p))player=p;p={player.x,player.y+v.y*3.8f*dt};if(!blocked(p))player=p;facing={sx,sy};}
    moving=dist(old,player)>.0001f;if(moving)walk+=dt*10;
    camera=iso(villagePlayer.WorldPosition());camera.y-=20;
}
void configureVillage() {
    auto& controller=village.Create("VillageController");
    controller.onUpdate=[](Actor&,float dt){updateVillage(dt);};
    auto& terrain=village.Create(villageWorld,"Terrain");terrain.layer=ActorLayer::Ground;terrain.SetBounds({-1600,-1600,1600,200});
    terrain.onDraw=[](Actor&,const ActorDrawContext&){ground();};
    auto& ui=villageHud;ui.layer=ActorLayer::UI;ui.space=ActorSpace::Screen;
    ui.onDraw=[](Actor&,const ActorDrawContext&){hud();};
    buildings.configure=[](Building& b){b.SetBounds({-80,-80,110,195});b.onShadow=[](Actor& a,const ActorDrawContext&){shadow(a.WorldPosition(),47,70);};b.onDraw=[](Actor& a,const ActorDrawContext&){Building view(static_cast<Building&>(a));view.p=a.WorldPosition();house(view);};};
    trees.configure=[](Tree& t){t.SetBounds({-65*t.size,-65*t.size,95*t.size,110*t.size});t.onShadow=[](Actor& a,const ActorDrawContext&){auto& t=static_cast<Tree&>(a);shadow(a.WorldPosition(),25*t.size,85*t.size);};t.onDraw=[](Actor& a,const ActorDrawContext&){Tree view(static_cast<Tree&>(a));view.p=a.WorldPosition();tree(view);};};
    people.configure=[](Person& n){n.SetBounds({-30,-30,40,80});n.onShadow=[](Actor& a,const ActorDrawContext&){shadow(a.WorldPosition(),12,30);};n.onDraw=[](Actor& a,const ActorDrawContext&){auto p=a.WorldPosition();auto& n=static_cast<Person&>(a);int id=0;for(const auto& other:people){if(&other==&n)break;++id;}character(p,n.coat,id);};};
    pillars.configure=[](Pillar& p){p.SetBounds({-35,-50,65,p.height+20});p.onShadow=[](Actor& a,const ActorDrawContext&){shadow(a.WorldPosition(),17,static_cast<Pillar&>(a).height);};p.onDraw=[](Actor& a,const ActorDrawContext&){auto p=a.WorldPosition();auto s=screen(p);box(p,25,18,static_cast<Pillar&>(a).height,{.54f,.57f,.52f,1});ellipse(s.x-5,s.y+12,8,5,{.29f,.42f,.29f,.8f});};};
    herbs.configure=[](Herb& h){h.SetBounds({-25,-10,25,35});h.onDraw=[](Actor& a,const ActorDrawContext&){Herb view(static_cast<Herb&>(a));view.p=a.WorldPosition();drawHerb(view);};};
    villagePlayer.SetBounds({-30,-30,40,80});
    villagePlayer.onShadow=[](Actor& a,const ActorDrawContext&){shadow(a.WorldPosition(),13,35);};
    villagePlayer.onDraw=[](Actor& a,const ActorDrawContext&){character(a.WorldPosition(),{.30f,.46f,.67f,1},20,true);};
    auto& bell=village.Create(villageWorld,"Bell",Bell);
    bell.SetBounds({-45,-45,70,80});
    bell.onShadow=[](Actor& a,const ActorDrawContext&){shadow(a.WorldPosition(),24,60);};
    bell.onDraw=[](Actor& a,const ActorDrawContext&){auto p=a.WorldPosition();auto s=screen(p);
        box(p,48,25,10,{.50f,.51f,.47f,1});rect(s.x-19,s.y+34,6,63,{.34f,.29f,.22f,1});rect(s.x+19,s.y+34,6,63,{.34f,.29f,.22f,1});
        rect(s.x,s.y+65,48,6,{.39f,.33f,.24f,1});ellipse(s.x,s.y+44,14,17,{.69f,.54f,.29f,1});ellipse(s.x,s.y+32,18,5,{.81f,.67f,.37f,1});};
    auto& well=village.Create(villageWorld,"Well",Well);
    well.SetBounds({-35,-35,45,35});
    well.onShadow=[](Actor& a,const ActorDrawContext&){shadow(a.WorldPosition(),21,20);};
    well.onDraw=[](Actor& a,const ActorDrawContext&){auto p=a.WorldPosition();auto s=screen(p);box(p,40,24,20,{.51f,.55f,.54f,1});ellipse(s.x,s.y+21,14,6,{.16f,.31f,.35f,1});};
}
int benchmarkFrames=0;
void render() {
    auto& profiler=Performance::Profiler::Get();profiler.BeginFrame(firstLevelActive?"forest":"village");
    {PERF_SCOPE("render.submit");
        if(firstLevelActive)FirstLevel::Draw(*renderer,width,height);
        else {
            glClearColor(.13f,.22f,.20f,1);renderer->BeginFrame();renderer->SetWorld(camera.x,camera.y,timeNow);
            ActorDrawContext context{*renderer,camera,width,height,timeNow,renderer};
            villageHud.SetClip({-width*.5f,-height*.5f,width*.5f,height*.5f});village.PrepareRender(context);
            village.Draw(ActorLayer::Ground,context);village.Draw(ActorLayer::World,context);
            renderer->EndFrame(timeNow);village.Draw(ActorLayer::UI,context);
        }
        renderer->PrintFrameDrawCalls();
    }
    {PERF_SCOPE("present.swap_buffers");glutSwapBuffers();}
    profiler.EndFrame();
    if(benchmarkFrames>0&&profiler.Frame()>=static_cast<std::uint64_t>(benchmarkFrames))glutLeaveMainLoop();
}
void idle() {
    {PERF_SCOPE("gameplay.update");
        float now=glutGet(GLUT_ELAPSED_TIME)*.001f,dt=std::min(.04f,now-lastTime);lastTime=now;timeNow+=dt;messageTime-=dt;
        if(firstLevelActive)FirstLevel::Update(dt);else village.Update(dt);
    }
    if(benchmarkFrames>0)render();else glutPostRedisplay();
}
void down(unsigned char key,int,int) {
    PERF_SCOPE("input.key_down");
    if(key==27){glutLeaveMainLoop();return;}
    if(key>='A'&&key<='Z')key+=32;
    if(key=='t'){
        firstLevelActive=!firstLevelActive;
        std::fill(keys,keys+256,false);
        FirstLevel::ClearInput();
        SetWindowTextW(WindowFromDC(wglGetCurrentDC()),firstLevelActive?L"달빛마을 - 잔향의 숲":L"달빛마을 - 저녁 종");
        return;
    }
    if(firstLevelActive){FirstLevel::KeyDown(key);return;}
    if(keys[key])return;keys[key]=true;
    if(key=='e')interact();if(key=='r')reset();
}
void up(unsigned char key,int,int) {if(key>='A'&&key<='Z')key+=32;keys[key]=false;FirstLevel::KeyUp(key);}
void mouse(int button,int state,int x,int y) {
    PERF_SCOPE("input.mouse_button");
    if(firstLevelActive&&button==GLUT_LEFT_BUTTON)FirstLevel::MouseButton(state==GLUT_DOWN,x,y,width,height);
}
void resize(int w,int h) {width=std::max(1,w);height=std::max(1,h);if(renderer)renderer->SetWindowSize(width,height);}
void closeGame() {FirstLevel::Shutdown();delete renderer;renderer=nullptr;}
int main(int argc,char** argv) {
    SetProcessDPIAware();
    benchmarkFrames=std::max(0,std::atoi(Performance::Environment("SG_BENCHMARK_FRAMES","0").c_str()));
    if(benchmarkFrames>0){
        firstLevelActive=Performance::Environment("SG_BENCHMARK_SCENE","forest")!="village";
        width=std::max(128,std::atoi(Performance::Environment("SG_BENCHMARK_WIDTH","1600").c_str()));
        height=std::max(96,std::atoi(Performance::Environment("SG_BENCHMARK_HEIGHT","1000").c_str()));
    }
    glutInit(&argc,argv);glutInitDisplayMode(GLUT_DOUBLE|GLUT_RGBA);
    glutInitWindowSize(width,height);glutCreateWindow("Moonlit Village");
    SetWindowTextW(WindowFromDC(wglGetCurrentDC()),L"달빛마을 - 잔향의 숲");
    if(glewInit()!=GLEW_OK||!GLEW_VERSION_3_3){MessageBoxW(nullptr,L"OpenGL 3.3을 지원하는 그래픽 드라이버가 필요합니다.",L"초기화 오류",MB_OK);return 1;}
    renderer=new Renderer(width,height);if(!renderer->IsInitialized()){delete renderer;return 1;}
    glDisable(GL_DEPTH_TEST);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE,GLUT_ACTION_GLUTMAINLOOP_RETURNS);glutIgnoreKeyRepeat(1);
    configureVillage();reset();lastTime=glutGet(GLUT_ELAPSED_TIME)*.001f;
    FirstLevel::Initialize();
    glutDisplayFunc(render);glutIdleFunc(idle);glutKeyboardFunc(down);glutKeyboardUpFunc(up);glutReshapeFunc(resize);glutCloseFunc(closeGame);
    glutMouseFunc(mouse);
    HWND gameWindow=WindowFromDC(wglGetCurrentDC());
    if(benchmarkFrames>0)glutHideWindow();
    if(gameWindow&&benchmarkFrames==0) {
        ShowWindow(gameWindow,SW_MAXIMIZE);
        RECT clientRect={};
        if(GetClientRect(gameWindow,&clientRect))
            resize(clientRect.right-clientRect.left,clientRect.bottom-clientRect.top);
    }
    glutMainLoop();return 0;
}
