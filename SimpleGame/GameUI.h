#pragma once
#include "Story.h"
#include "Renderer.h"
#include "Audio.h"
#include <algorithm>
#include <cmath>

// HUD primitives and cached menu artwork share the existing triangle batch.
namespace GameUI {
struct Color {float r,g,b,a=1;};
constexpr Color Ink{.035f,.055f,.11f,.93f},Gold{.91f,.77f,.47f,1},Pale{.93f,.96f,.94f,1},Muted{.68f,.79f,.81f,1};
inline float Scale(int width,int height){return std::min(2.f,std::min(width/1280.f,height/800.f));}
struct Rect {float x,y,w,h;bool contains(float a,float b)const{return a>=x&&a<=x+w&&b>=y&&b<=y+h;}};
inline float HeadingTop(int row){const float top[]={91,69,53,32};return top[row];}
inline float HeadingBottom(int row){const float bottom[]={232,205,187,163};return bottom[row];}
inline float HeadingAspect(int index){return (.247f-.003f)*1536.f/(HeadingBottom(index/4)-HeadingTop(index/4));}
inline Rect FitHeading(Rect box,int index){float aspect=HeadingAspect(index),h=std::min(box.h,box.w/aspect);return {box.x,box.y+(box.h-h)*.5f,h*aspect,h};}
inline Rect PlayerNameBounds(){return FitHeading({89,-43,249,39},10);}
inline Rect QuestHeadingBounds(){return FitHeading({15,-40,235,34},11);}
inline Rect CloseButton(){return {370,220,36,30};}
inline Rect StatButton(int row){return {292,90-row*96.f,88,40};}
inline Rect InventorySlot(int slot){return {-134+(slot%4)*132.f,78-(slot/4)*118.f,112,102};}
inline Rect UseButton(){return {268,-176,112,38};}
inline Rect StartButton(){return {-210,-224,420,94};}
inline Rect TitleHelpButton(){return {-160,-321,320,72};}
inline Rect SoundButton(int width,int height){float s=Scale(width,height);return {width/s*.5f-95,-height/s*.5f+25,70,45};}
inline Rect MusicDown(){return {-170,54,48,42};}
inline Rect MusicUp(){return {310,54,48,42};}
inline Rect EffectsDown(){return {-170,-50,48,42};}
inline Rect EffectsUp(){return {310,-50,48,42};}
inline Rect MuteButton(){return {-170,-177,350,46};}
inline Rect JournalPrev(){return {-380,-241,112,32};}
inline Rect JournalNext(){return {-250,-241,112,32};}
inline Rect MemoryOlder(){return {-382,132,112,32};}
inline Rect MemoryNewer(){return {-252,132,112,32};}
inline Rect MemoryBack(){return {-382,-238,152,38};}
inline Rect MemoryOpen(){return {232,-242,152,32};}
inline Rect MemoryNoticeButton(int width,int height){float s=Scale(width,height);return {-width/s*.5f+22,height/s*.5f-204,356,46};}
struct Canvas {
    Renderer& r;float s,x,y;
    void rect(float a,float b,float w,float h,Color c){r.DrawSolidQuad(x+a*s,y+b*s,x+(a+w)*s,y+b*s,x+(a+w)*s,y+(b+h)*s,x+a*s,y+(b+h)*s,c.r,c.g,c.b,c.a);}
    void tri(float ax,float ay,float bx,float by,float cx,float cy,Color c){r.DrawSolidTriangle(x+ax*s,y+ay*s,x+bx*s,y+by*s,x+cx*s,y+cy*s,c.r,c.g,c.b,c.a);}
    void ellipse(float a,float b,float rx,float ry,Color c){r.DrawSolidEllipse(x+a*s,y+b*s,rx*s,ry*s,32,c.r,c.g,c.b,c.a);}
    void diamond(float a,float b,float radius,Color c){tri(a-radius,b,a,b+radius,a+radius,b,c);tri(a-radius,b,a+radius,b,a,b-radius,c);}
    float textWidth(const std::wstring& str,float size){float w=0;for(auto ch:str)w+=r.TextAdvance(ch)*size;return w;}
    static bool punctuation(wchar_t ch){return ch==L'.'||ch==L','||ch==L'!'||ch==L'?'||ch==L')';}
    std::wstring wrapWords(const std::wstring& str,float width,float size){
        std::wstring out;float used=0;bool space=false;
        for(size_t pos=0;pos<str.size();){
            if(str[pos]==L'\n'){out+=L'\n';used=0;space=false;++pos;continue;}
            if(str[pos]==L' '){space=used>0;++pos;continue;}
            size_t end=pos;float word=0;while(end<str.size()&&str[end]!=L' '&&str[end]!=L'\n')word+=r.TextAdvance(str[end++])*size;
            float gap=space?r.TextAdvance(L' ')*size:0;
            if(used>0&&used+gap+word>width){out+=L'\n';used=0;gap=0;}
            if(gap>0){out+=L' ';used+=gap;}
            for(;pos<end;++pos){float advance=r.TextAdvance(str[pos])*size;
                if(used>0&&used+advance>width&&!punctuation(str[pos])){out+=L'\n';used=0;}
                out+=str[pos];used+=advance;
            }space=false;
        }return out;
    }
    int lines(const std::wstring& str,float width,float size){auto wrapped=wrapWords(str,width,size);return 1+int(std::count(wrapped.begin(),wrapped.end(),L'\n'));}
    void text(float a,float b,const std::wstring& str,float size=.6f,Color c=Pale){r.DrawText(x+a*s,y+b*s,str.c_str(),c.r,c.g,c.b,c.a,size*s);}
    void center(float a,float b,const std::wstring& str,float size=.6f,Color c=Pale){text(a-textWidth(str,size)*.5f,b,str,size,c);}
    void fit(float a,float b,float width,const std::wstring& str,float size=.6f,Color c=Pale){text(a,b,str,std::min(size,width/std::max(1.f,textWidth(str,1))),c);}
    void paragraph(float a,float b,float width,const std::wstring& str,float size=.55f,Color color=Pale){text(a,b,wrapWords(str,width,size),size,color);}
    void sprite(float a,float b,float w,float h,Renderer::UiImage image,int index,float tint=1){
        const float u=(index%4)*.25f,v=(index/4)*.25f;
        r.DrawUiRegion(image,x+a*s,y+b*s,w*s,h*s,u+.001f,v+.001f,u+.249f,v+.249f,tint);
    }
    void tile(float a,float b,float w,float h,int index,float tint=1){
        const float u=(index%4)*.25f,v=(index/4)*.25f;
        r.DrawUiPatch(Renderer::UiWidgets,x+a*s,y+b*s,w*s,h*s,std::min(13.f,h*.25f)*s,u+.008f,v+.008f,u+.242f,v+.242f,tint);
    }
    void heading(float a,float b,float w,float h,int index){
        int row=index/4;float u=(index%4)*.25f;
        r.DrawUiRegion(Renderer::UiTitles,x+a*s,y+b*s,w*s,h*s,u+.003f,(row*256+HeadingTop(row))/1024,u+.247f,(row*256+HeadingBottom(row))/1024);
    }
    void plate(float a,float b,float w,float h,Color color){
        tile(a,b,w,h,2,std::min(1.f,.70f+(color.r+color.g+color.b)*.17f));
    }
    void panel(float a,float b,float w,float h){
        r.DrawUiPatch(Renderer::UiPanel,x+a*s,y+b*s,w*s,h*s,std::min(34.f,h*.19f)*s);
    }
    void moon(float a,float b,float size){sprite(a-size,b-size,size*2,size*2,Renderer::UiIcons,12);}
    void heart(float a,float b,float size,Color color){sprite(a-size,b-size,size*2,size*2,Renderer::UiIcons,5,color.a);}
    void bar(float a,float b,float w,float h,float ratio,Color fill){
        ratio=std::max(0.f,std::min(1.f,ratio));tile(a,b,w,h,6);
        float inset=std::min(3.f,h*.20f),length=(w-2*inset)*ratio;
        if(length>0)sprite(a+inset,b+inset,length,h-2*inset,Renderer::UiWidgets,fill.r>fill.g?4:5);
    }
    void key(float a,float b,float w,const std::wstring& str){tile(a,b,w,20,3,.85f);float size=std::min(.43f,(w-8)/std::max(1.f,textWidth(str,1)));center(a+w*.5f,b+5,str,size,Pale);}
    void button(Rect area,const std::wstring& label,bool enabled=true){
        int symbol=label==L"×"?8:label==L"−"?9:label==L"+"?10:-1;
        if(symbol>=0){float d=std::min(area.w,area.h);sprite(area.x+(area.w-d)*.5f,area.y,d,d,Renderer::UiWidgets,symbol,enabled?1.f:.45f);return;}
        tile(area.x,area.y,area.w,area.h,0,enabled?1.f:.45f);
        float size=std::min(.58f,(area.w-24)/std::max(1.f,textWidth(label,1)));
        center(area.x+area.w*.5f,area.y+(area.h-20)*.5f,label,size,enabled?Pale:Muted);
    }
    void icon(float a,float b,int kind){if(kind>=0&&kind<16)sprite(a-21,b-21,42,42,Renderer::UiIcons,kind);}

};
inline void Player(Renderer& r,int width,int height,int hp,int maxHp,int level,int xp,int threshold,int points,float time){
    const float s=Scale(width,height);Canvas c{r,s,-width*.5f+22*s,height*.5f-22*s};
    c.panel(0,-126,356,126);c.sprite(13,-78,64,64,Renderer::UiIcons,3);
    c.plate(19,-91,52,23,{.18f,.22f,.31f,1});c.center(45,-85,L"Lv. "+std::to_wstring(level),.48f,Gold);
    auto name=PlayerNameBounds();c.heading(name.x,name.y,name.w,name.h,10);c.heart(95,-49,6,{.96f,.45f,.53f,1});
    c.bar(110,-63,228,21,float(hp)/std::max(1,maxHp),hp*4<=maxHp?Color{.79f,.20f,.28f,1}:Color{.69f,.28f,.39f,1});
    c.center(224,-58,std::to_wstring(hp)+L" / "+std::to_wstring(maxHp),.44f);
    c.text(89,-88,L"EXP",.40f,Muted);c.bar(125,-88,213,8,level>=20?1.f:float(xp)/std::max(1,threshold),{.40f,.71f,.75f,1});
    c.text(89,-111,level>=20?L"최고 레벨":std::to_wstring(xp)+L" / "+std::to_wstring(threshold),.40f,Muted);
    if(points>0)c.text(206,-111,L"능력 포인트 +"+std::to_wstring(points),.43f,Gold);
    if(hp*4<=maxHp&&hp>0)c.heart(331,-108,5,{.98f,.32f,.39f,.55f+.35f*std::sin(time*4)});
}
inline void Actions(Renderer& r,int width,int height,int potions,int points,float cooldown,bool forest,bool running=false){
    const float s=Scale(width,height);Canvas c{r,s,-226*s,-height*.5f+22*s};
    const wchar_t* keys[]={L"Q",L"SPACE",L"E",L"C",L"I"};
    const wchar_t* names[]={L"회복약",L"공격",forest?L"줍기·휴식":L"대화·채집",L"능력치",L"소지품"};
    const int icons[]={0,1,2,3,4};
    for(int i=0;i<5;++i){float x=i*92.f;
        c.panel(x,0,84,94);c.icon(x+42,64,icons[i]);c.key(x+21,8,42,keys[i]);c.center(x+42,32,names[i],.42f,Muted);
        if(i==0){c.ellipse(x+69,78,12,11,Ink);c.center(x+69,74,std::to_wstring(potions),.43f,potions?Pale:Color{.95f,.4f,.4f,1});}
        if(i==3&&points>0){c.ellipse(x+69,78,12,11,Gold);c.center(x+69,74,std::to_wstring(points),.43f,Ink);}
        if(i==1&&cooldown>0)c.rect(x+10,3,64*std::min(1.f,cooldown/.48f),2,{.70f,.84f,.90f,1});
    }
    if(width>=800){Canvas hint{r,s,-width*.5f+24*s,-height*.5f+26*s};hint.text(0,40,L"W A S D  이동",.48f,Muted);hint.text(0,19,running?L"SHIFT  달리는 중":L"SHIFT  달리기",.45f,running?Gold:Muted);hint.text(0,0,L"J 퀘스트  K 기억  T 안내",.42f,Muted);}
}
inline void Quest(Renderer& r,int width,int height,const std::wstring& title,const std::wstring& objective,float progress,const std::wstring& area){
    const float s=Scale(width,height);Canvas c{r,s,width*.5f-22*s-390*s,height*.5f-22*s};
    c.panel(0,-126,390,126);c.diamond(22,-24,5,Gold);c.fit(37,-30,330,title,.59f,Gold);
    c.fit(20,-65,350,objective,.59f);c.bar(20,-84,350,4,progress,{.70f,.65f,.41f,1});
    c.text(20,-111,area,.46f,Muted);c.diamond(369,-106,3,{.51f,.77f,.81f,1});
}
inline float CampaignHeight(Renderer& r,const Story::Campaign& story){Canvas measure{r,1,0,0};float result=159;for(auto& row:story.Tasks())result+=std::max(40.f,measure.lines(row.text,row.total>1?280.f:350.f,.55f)*24.f+14.f);return result;}
inline void CampaignQuest(Renderer& r,int width,int height,const Story::Campaign& story,const std::wstring& area){
    float s=Scale(width,height);auto rows=story.Tasks();float boxHeight=CampaignHeight(r,story);
    Canvas c{r,s,width*.5f-22*s-430*s,height*.5f-22*s};c.panel(0,-boxHeight,430,boxHeight);
    auto heading=QuestHeadingBounds();c.heading(heading.x,heading.y,heading.w,heading.h,11);c.fit(22,-54,290,story.Chapter(),.37f,Muted);c.text(327,-28,std::to_wstring(story.QuestNumber())+L" / 20",.43f,Gold);
    c.sprite(17,-88,24,28,Renderer::UiIcons,13);c.fit(47,-85,355,story.Title(),.66f,Gold);
    c.bar(22,-100,386,5,story.Progress(),{.40f,.69f,.65f,1});
    float y=-133;for(size_t i=0;i<rows.size();++i){auto& row=rows[i];bool done=row.value>=row.total;
        c.tile(22,y-1,19,19,2);
        if(done)c.sprite(23,y,17,17,Renderer::UiWidgets,11);
        float taskWidth=row.total>1?280.f:350.f;c.paragraph(53,y,taskWidth,row.text,.55f,done?Muted:Pale);
        if(row.total>1){c.plate(345,y-4,62,25,{.13f,.24f,.29f,1});c.center(376,y+2,std::to_wstring(row.value)+L" / "+std::to_wstring(row.total),.47f,Gold);}
        y-=std::max(40.f,c.lines(row.text,taskWidth,.55f)*24.f+14.f);
    }
    c.rect(22,-boxHeight+34,386,1,{.28f,.34f,.39f,1});c.fit(22,-boxHeight+13,285,area,.42f,Muted);c.text(327,-boxHeight+13,L"J  기록",.43f,Gold);
}
inline void TitleScreen(Renderer& r,int width,int height,float time,bool help,int hover=0){
    const float s=Scale(width,height);Canvas c{r,s,0,0};
    c.rect(-width/s*.5f,-height/s*.5f,width/s,height/s,{.018f,.035f,.065f,.89f});
    r.DrawGlow(0,125*s,330*s,.30f,.53f,.66f,.10f+std::sin(time*.5f)*.015f);
    if(help)r.DrawUiImage(Renderer::TitleHelp,-360*s,-125*s,720*s,480*s);
    else r.DrawUiImage(Renderer::TitleLogo,-360*s,-115*s,720*s,480*s);
    // Use the same logical rectangles for artwork, hover and click handling.
    auto start=StartButton(),guide=TitleHelpButton();
    if(hover)r.DrawGlow(0,(hover==1?start.y+start.h*.5f:guide.y+guide.h*.5f)*s,210*s,.72f,.57f,.28f,.14f);
    r.DrawUiImage(Renderer::MenuButtons,start.x*s,start.y*s,start.w*s,start.h*s,0,342.f/1024,hover==1?1.f:.91f);
    r.DrawUiImage(Renderer::MenuButtons,guide.x*s,guide.y*s,guide.w*s,guide.h*s,
        help?683.f/1024:342.f/1024,help?1.f:683.f/1024,hover==2?1.f:.91f);
}
inline void MemoryNotice(Renderer& r,int width,int height,const Story::Campaign& story){
    if(story.memories.empty()||story.UnreadMemories()==0)return;
    float s=Scale(width,height);Canvas c{r,s,0,0};auto a=MemoryNoticeButton(width,height);c.panel(a.x,a.y,a.w,a.h);
    c.key(a.x+12,a.y+13,26,L"K");c.fit(a.x+48,a.y+17,290,Story::MemoryTitle(story.memories[story.LatestUnread()]),.47f,Gold);
    c.text(a.x+48,a.y+3,L"새 기억 "+std::to_wstring(story.UnreadMemories())+L"개 · 기록에서 읽기",.32f,Muted);
}
inline void Toast(Renderer& r,int width,int height,const std::wstring& message){
    const float s=Scale(width,height);Canvas c{r,s,0,-height*.5f+136*s};
    const float w=std::min(700.f,width/s-48.f),size=.58f;
    std::wstring wrapped;float used=0;int rows=1;
    for(auto ch:message){if(ch==L'\n'){wrapped+=ch;used=0;++rows;continue;}float a=r.TextAdvance(ch)*size;
        if(used+a>w-42){wrapped+=L'\n';used=0;++rows;}wrapped+=ch;used+=a;}
    float h=rows*42*size+24;c.panel(-w*.5f,0,w,h);c.text(-w*.5f+21,h-12-32*size,wrapped,size);
}
inline void Prompt(Renderer& r,int width,int height,const std::wstring& message){
    const float s=Scale(width,height);Canvas c{r,s,0,-90*s};
    const float w=c.textWidth(message,.52f)+64;
    c.panel(-w*.5f,-13,w,40);c.key(-w*.5f+10,-3,25,L"E");c.text(-w*.5f+46,0,message,.52f,Gold);
}
struct MarkerPosition {ActorPoint p;bool edge;};
inline MarkerPosition PlaceMarker(int width,int height,ActorPoint anchor,float panelHeight=305){
    const float s=Scale(width,height),right=width*.5f-42*s,top=height*.5f-44*s,bottom=-height*.5f+240*s;
    float factor=std::max(1.f,std::max(std::abs(anchor.x)/std::max(1.f,right),anchor.y>=0?anchor.y/std::max(1.f,top):anchor.y/std::min(-1.f,bottom)));
    ActorPoint p{anchor.x/factor,anchor.y/factor};
    const float belowHud=height*.5f-std::max(220.f,panelHeight)*s;
    // Keep an indicator beside a HUD panel instead of dragging it far below its target.
    if(p.y>belowHud){float beside=std::max(-width*.5f+412*s,std::min(width*.5f-492*s,p.x));
        if(std::abs(beside-p.x)<p.y-belowHud)p.x=beside;else p.y=belowHud;}
    return {p,std::hypot(p.x-anchor.x,p.y-anchor.y)>.1f};
}
inline void QuestMarker(Renderer& r,int width,int height,ActorPoint anchor,float time,const std::wstring& name){
    const float s=Scale(width,height);auto placed=PlaceMarker(width,height,anchor,CampaignHeight(r,Story::Get())+28);
    Canvas c{r,s,placed.p.x,placed.p.y};
    r.DrawGlow(c.x,c.y,48*s,1,.79f,.27f,.15f+.025f*std::sin(time*2));
    c.sprite(-28,-35,56,70,Renderer::UiIcons,13);
    if(!placed.edge){c.rect(-.7f,-43,1.4f,11,Gold);c.tri(-4,-44,4,-44,0,-49,Gold);}
    else{float dx=anchor.x-c.x,dy=anchor.y-c.y,length=std::max(1.f,std::hypot(dx,dy));dx/=length;dy/=length;
        c.tri(dx*42,dy*42,dx*32-dy*5,dy*32+dx*5,dx*32+dy*5,dy*32-dx*5,Gold);
        float labelWidth=c.textWidth(name,.42f)+16,labelX=c.x>0?20-labelWidth:-20;
        c.plate(labelX,-68,labelWidth,23,Ink);c.text(labelX+8,-62,name,.42f,Gold);}
}
inline Canvas Window(Renderer& r,int width,int height){
    float s=Scale(width,height);Canvas c{r,s,0,0};
    c.rect(-width/s*.5f,-height/s*.5f,width/s,height/s,{.015f,.025f,.06f,.66f});
    c.panel(-430,-270,860,540);return c;
}
inline void WindowHeader(Canvas& c,const std::wstring& title,const std::wstring& subtitle){
    c.sprite(-401,198,800,12,Renderer::UiWidgets,7);
    const wchar_t* titles[]={L"능력치",L"소지품",L"여정 기록",L"대장간",L"약초 상점",L"호수의 세 달",L"예배당의 벽화",L"평화의 대가",L"여정의 끝",L"소리 설정"};
    int index=-1;for(int i=0;i<10;++i)if(title==titles[i])index=i;
    if(index>=0)c.heading(-402,212,270,48,index);else c.text(-382,226,title,.83f,Gold);
    c.fit(-110,228,460,subtitle,.46f,Muted);c.button(CloseButton(),L"×");
}
struct StatsData {int level,hp,maxHp,attack,defense,points,strength,vitality,guard,xp,threshold;};
inline void SoundShortcut(Renderer& r,int width,int height){
    float s=Scale(width,height);Canvas c{r,s,0,0};auto a=SoundButton(width,height);c.tile(a.x,a.y,a.w,a.h,0);
    c.sprite(a.x+6,a.y+9,28,28,Renderer::UiWidgets,15,Audio::GetSettings().muted?.45f:1.f);c.text(a.x+41,a.y+15,L"O",.46f,Gold);
}
inline void SoundSettings(Renderer& r,int width,int height){
    auto c=Window(r,width,height);auto v=Audio::GetSettings();WindowHeader(c,L"소리 설정",L"마을의 선율과 모험의 소리");
    c.text(-373,146,L"각 음량은 별도로 조절할 수 있습니다.",.55f,Muted);
    c.text(-369,67,L"배경음악",.67f,Gold);c.button(MusicDown(),L"−");c.button(MusicUp(),L"+");
    c.bar(-100,64,322,18,v.music,{.30f,.72f,.74f,1});c.center(267,65,std::to_wstring(int(v.music*100+.5f))+L"%",.58f);
    c.text(-369,-37,L"효과음",.67f,Gold);c.button(EffectsDown(),L"−");c.button(EffectsUp(),L"+");
    c.bar(-100,-40,322,18,v.effects,{.30f,.72f,.74f,1});c.center(267,-39,std::to_wstring(int(v.effects*100+.5f))+L"%",.58f);
    c.button(MuteButton(),v.muted?L"M  음소거 해제":L"M  전체 음소거");
    c.text(-369,-107,v.muted?L"현재 모든 소리가 꺼져 있습니다.":L"음악은 장소와 전투에 따라 부드럽게 전환됩니다.",.49f,Muted);
    c.text(-369,-241,L"1 / 2 음악 조절    3 / 4 효과음 조절",.43f,Muted);c.text(190,-241,L"O / ESC 닫기",.43f,Gold);
}
inline void Stats(Renderer& r,int width,int height,const StatsData& v){
    auto c=Window(r,width,height);
    c.panel(-406,-208,230,400);c.moon(-290,134,20);
    c.ellipse(-290,-73,74,13,{.20f,.28f,.37f,1});
    c.text(90,229,L"남은 포인트",.48f,Muted);c.plate(265,219,82,32,{.24f,.25f,.24f,1});c.center(306,226,std::to_wstring(v.points),.63f,Gold);
    const wchar_t* names[]={L"힘",L"체력",L"수비"};const wchar_t* details[]={L"포인트당 공격력 +2",L"포인트당 최대 체력 +12",L"포인트당 방어력 +1"};
    const int values[]={v.strength,v.vitality,v.guard};
    for(int i=0;i<3;++i){float y=68-i*96.f;c.panel(-152,y,558,84);
        if(i==1)c.heart(-116,y+43,12,{.91f,.40f,.48f,1});else c.icon(-116,y+43,i==0?1:8);
        c.text(-82,y+49,names[i],.67f);c.text(-82,y+21,details[i],.46f,Muted);
        c.center(207,y+34,std::to_wstring(values[i]),.92f,Gold);c.button(StatButton(i),L"+ 1",v.points>0);
        c.key(258,y+32,24,std::to_wstring(i+1));
    }
    c.text(-148,-178,L"배분 즉시 능력치에 반영됩니다.",.49f,Muted);
    c.text(-148,-202,L"레벨이 오르면 성장 포인트를 얻습니다.",.45f,Muted);
    c.text(-399,-244,L"1 · 2 · 3 또는 + 버튼으로 배분",.46f,Gold);c.text(200,-244,L"C / ESC  닫기",.46f,Muted);
    r.DrawCharacter(0,-290*c.s,-73*c.s,2.10f*c.s,.20f,0,0,0,true);
    c.center(-290,-107,L"Lv. "+std::to_wstring(v.level),.63f,Gold);
    c.center(-290,-135,L"체력 "+std::to_wstring(v.hp)+L" / "+std::to_wstring(v.maxHp),.47f);
    c.bar(-384,-153,186,8,float(v.hp)/std::max(1,v.maxHp),{.71f,.30f,.42f,1});
    c.center(-290,-183,L"공격 "+std::to_wstring(v.attack)+L"    방어 "+std::to_wstring(v.defense),.48f);
    WindowHeader(c,L"능력치",L"달빛의 여행자 · 성장 기록");
}
struct InventoryData {int potions,shards,herbs,weapon,selected,hp,maxHp;std::wstring notice;int gold=0;};
inline void Inventory(Renderer& r,int width,int height,const InventoryData& v){
    auto c=Window(r,width,height);
    c.panel(-406,-208,230,400);c.center(-290,157,L"장착 중인 장비",.56f,Gold);
    c.panel(-349,2,118,118);c.icon(-290,64,v.weapon?1:4);
    c.center(-290,-35,v.weapon==2?L"달빛강철검":v.weapon?L"수련검":L"무기 미장착",.58f);
    c.center(-290,-64,v.weapon?L"공격력 +"+std::to_wstring(v.weapon*5):L"대장장이에게 구매",.45f,Muted);
    c.rect(-384,-90,186,1,{.31f,.36f,.41f,1});c.text(-384,-119,L"퀘스트 물품",.51f,Gold);
    c.icon(-368,-160,7);c.text(-340,-158,L"달빛풀",.49f);c.text(-245,-158,std::to_wstring(v.herbs)+L" / 3",.49f);
    c.text(-384,-192,L"보유 골드  "+std::to_wstring(v.gold)+L" G",.51f,Gold);
    const wchar_t* names[]={L"회복약",L"기억 조각",L"달빛풀",v.weapon==2?L"달빛강철검":L"수련검"};const int icons[]={0,6,7,1},counts[]={v.potions,v.shards,v.herbs,v.weapon?1:0};
    for(int i=0;i<8;++i){auto area=InventorySlot(i);c.tile(area.x,area.y,area.w,area.h,i==v.selected?1:2);
        if(i<4){c.icon(area.x+area.w*.5f,area.y+58,icons[i]);c.center(area.x+area.w*.5f,area.y+16,names[i],.48f,counts[i]>0?Pale:Muted);
            c.ellipse(area.x+area.w-17,area.y+area.h-17,13,12,Ink);c.center(area.x+area.w-17,area.y+area.h-22,std::to_wstring(counts[i]),.42f,Gold);
        }else{c.diamond(area.x+area.w*.5f,area.y+area.h*.5f,4,{.20f,.28f,.36f,1});}
    }
    c.panel(-152,-208,558,140);int selected=std::max(0,std::min(7,v.selected));
    c.text(-131,-100,selected<4?names[selected]:L"빈 슬롯",.64f,Gold);
    const wchar_t* descriptions[]={L"약초꾼 오린에게 구매한 회복약.\n체력 50 회복 · Q 또는 사용 버튼.",L"숲에서 얻은 기억의 조각.\n상점에서 개당 2 G로 판매할 수 있습니다.",L"저녁 종 퀘스트에 필요한 약초.\n세 포기를 모아 광장의 종에 놓으세요.",L"대장장이 브람에게 구매하는 검.\n수련검 공격 +5 · 달빛강철검 공격 +10."};
    c.text(-131,-133,selected<4?descriptions[selected]:L"아직 아이템이 없습니다.",.46f,Muted);
    if(selected==0)c.button(UseButton(),v.hp>=v.maxHp?L"체력 가득":L"사용",v.potions>0&&v.hp<v.maxHp);
    if(!v.notice.empty())c.fit(-399,-243,590,v.notice,.46f,Gold);
    else c.text(-399,-243,L"아이템 선택 · Q 회복약 사용",.46f,Muted);
    c.text(200,-244,L"I / ESC  닫기",.46f,Muted);
    WindowHeader(c,L"소지품",L"가방과 장비 · 아이템을 눌러 확인");
}
inline void Dialog(Renderer& r,int width,int height,const std::wstring& message){
    const float s=Scale(width,height);Canvas c{r,s,0,0};
    c.rect(-width/s*.5f,-height/s*.5f,width/s,height/s,{.015f,.025f,.06f,.48f});
    const float w=std::min(660.f,width/s-48),size=.70f;
    std::wstring wrapped;float used=0;int rows=1;
    for(auto ch:message){if(ch==L'\n'){wrapped+=ch;used=0;++rows;continue;}float a=r.TextAdvance(ch)*size;
        if(used+a>w-48){wrapped+=L'\n';used=0;++rows;}wrapped+=ch;used+=a;}
    float h=rows*42*size+48;c.panel(-w*.5f,-h*.5f,w,h);
    c.text(-w*.5f+24,h*.5f-24-32*size,wrapped,size);
}
inline Rect ShopBuyButton(int row){return {242,72-row*124.f,140,42};}
inline Rect SellButton(){return {157,-198,225,38};}
inline Rect RuneButton(int index){return {-360+index*240.f,-152,216,116};}
inline Rect WheelButton(int row){return {284,41-row*72.f,78,42};}
inline Rect WheelBackButton(int row){return {190,41-row*72.f,78,42};}
inline Rect TempleSubmit(){return {155,-215,208,40};}
inline Rect PuzzleResetButton(){return {-370,-215,150,40};}
inline Rect PuzzleHintButton(){return {-200,-215,150,40};}
inline Rect EndingButton(int index){return {-382,101-index*78.f,764,66};}
inline Rect ContinueButton(){return {232,-238,152,38};}
inline void CampaignPanel(Renderer& r,int width,int height,const Story::Campaign& story,int weapon,int potions,int shards){
    using Story::Panel;auto c=Window(r,width,height);
    if(story.panel==Panel::Memory){
        WindowHeader(c,L"여정 기록",L"기억의 기록 · 발견한 장면을 다시 읽습니다");
        if(story.memories.empty()){c.text(-370,120,L"아직 발견한 기억이 없습니다.",.65f);return;}
        int index=std::max(0,std::min(int(story.memories.size())-1,story.memoryIndex));auto id=story.memories[index];
        auto pages=Story::MemoryPages(id,story);int page=std::max(0,std::min(int(pages.size())-1,story.memoryPage));
        c.fit(-382,174,670,Story::MemoryTitle(id),.76f,Gold);
        c.button(MemoryOlder(),L"[ 이전 기록",index>0);c.button(MemoryNewer(),L"] 다음 기록",index+1<int(story.memories.size()));
        c.text(75,143,L"기록 "+std::to_wstring(index+1)+L" / "+std::to_wstring(story.memories.size()),.46f,Muted);
        c.text(286,143,std::to_wstring(page+1)+L" / "+std::to_wstring(pages.size())+L"쪽",.47f,Gold);
        c.panel(-382,-175,764,292);c.paragraph(-360,77,720,pages[page],.64f,Pale);
        c.button(MemoryBack(),L"이전 쪽",page>0);c.button(ContinueButton(),page+1<int(pages.size())?L"ENTER 다음 쪽":L"ENTER 읽음·닫기");
        c.text(-200,-228,L"K / ESC 닫기",.43f,Muted);return;
    }
    if(story.panel==Panel::Blacksmith||story.panel==Panel::Herbalist){
        bool smith=story.panel==Panel::Blacksmith;
        WindowHeader(c,smith?L"대장간":L"약초 상점",smith?L"대장장이 브람 · 무기 제작과 판매":L"약초꾼 오린 · 회복약 판매");
        c.text(-382,165,L"보유 골드  "+std::to_wstring(story.gold)+L" G",.68f,Gold);
        c.text(120,165,L"회복약 "+std::to_wstring(potions)+L"병",.52f,Muted);
        const wchar_t* names[]={smith?L"수련검":L"회복약 1병",smith?L"달빛강철검":L"회복약 3병 묶음"};
        const int prices[]={smith?20:8,smith?70:20};
        for(int row=0;row<2;++row){float y=57-row*124.f;bool owned=smith&&weapon>=row+1;
            bool reserveBlocked=!owned&&story.gold>=prices[row]&&!story.CanAffordSupply(smith,prices[row]);
            c.panel(-382,y-15,764,104);c.icon(-338,y+39,smith?1:0);c.text(-297,y+49,names[row],.68f);
            c.text(-297,y+18,reserveBlocked?(smith?L"회복약 값 8 G를 남겨야 합니다":L"수련검 값 20 G를 남겨야 합니다"):smith?(row?L"공격력 +10 · 기존 무기 교체":L"공격력 +5 · 구매 즉시 장착"):L"한 병당 체력 50 회복 · Q로 사용",.47f,reserveBlocked?Gold:Muted);
            c.text(101,y+35,std::to_wstring(prices[row])+L" G",.64f,Gold);
            c.button(ShopBuyButton(row),owned?L"장착 중":reserveBlocked?L"준비 비용 확보":row?L"2  구매":L"1  구매",!owned&&story.CanAffordSupply(smith,prices[row]));
        }
        c.paragraph(-382,-125,740,story.panelMessage,.47f,Muted);
        c.text(-382,-184,L"기억 조각 "+std::to_wstring(shards)+L"개 · 개당 2 G",.49f,Muted);
        c.button(SellButton(),L"3  조각 모두 판매",shards>0);
        c.text(-382,-243,L"1 · 2 구매   3 판매   ESC 닫기",.46f,Gold);
        return;
    }
    if(story.panel==Panel::LakePuzzle){
        WindowHeader(c,L"호수의 세 달",L"단서를 읽고 달을 순서대로 선택하세요");
        c.panel(-370,85,740,96);c.text(-351,151,L"갈대의 노래",.49f,Gold);
        c.paragraph(-351,121,698,L"어린 달이 떠오르고, 둥근 달이 차오른 뒤,\n반쪽 달이 물에 잠긴다.",.58f);
        const int answer[]={0,2,1};const wchar_t* symbols[]={L"어린 달",L"반쪽 달",L"둥근 달"};
        for(int step=0;step<3;++step){float x=-176+step*176.f;c.plate(x-70,5,140,55,step<story.puzzleStep?Color{.15f,.33f,.33f,1}:Color{.10f,.14f,.22f,1});
            c.center(x,36,std::to_wstring(step+1),.42f,Muted);c.center(x,15,step<story.puzzleStep?symbols[answer[step]]:L"선택 대기",.48f,step<story.puzzleStep?Gold:Muted);}
        const wchar_t* names[]={L"1  어린 달",L"2  반쪽 달",L"3  둥근 달"};
        for(int i=0;i<3;++i){auto area=RuneButton(i);c.button(area,L"");
            c.sprite(area.x+82,area.y+52,52,52,Renderer::UiIcons,i==0?12:i==1?11:10);
            c.center(area.x+108,area.y+23,names[i],.62f,Gold);
        }
        c.button(PuzzleResetButton(),L"R  초기화");c.button(PuzzleHintButton(),L"H  힌트");
        c.fit(-370,-171,740,story.hintVisible?L"달이 생겨나고 → 가장 커지고 → 반으로 줄어드는 흐름입니다.":story.panelMessage.find(L"물결이")==0?L"순서가 맞지 않아 처음으로 돌아갔습니다. 단서를 다시 읽어 보세요.":story.puzzleStep?L"선택한 달의 빛이 이어지고 있습니다.":L"노래의 순서대로 세 문양을 누르세요.",.47f,Muted);
        c.text(-370,-248,L"1 · 2 · 3 선택   R 초기화   H 힌트   ESC 닫기",.45f,Muted);return;
    }
    if(story.panel==Panel::TemplePuzzle){
        WindowHeader(c,L"예배당의 벽화",L"각 문양의 수를 맞추고 봉인을 해제하세요");
        c.panel(-370,102,740,79);c.text(-351,150,L"오래된 벽화의 문장",.47f,Gold);
        c.paragraph(-351,121,700,L"두 송이 꽃이 한 별을 받치고, 세 번의 종소리가 이름을 감춘다.",.53f);
        const wchar_t* names[]={L"꽃의 수",L"별의 수",L"종의 수"};
        for(int row=0;row<3;++row){float y=34-row*72.f;c.panel(-370,y,734,60);
            c.icon(-335,y+30,row==0?7:row==1?15:9);c.text(-299,y+21,names[row],.56f);
            for(int i=0;i<story.wheels[row];++i)c.diamond(-137+i*33.f,y+29,8,row==0?Color{.40f,.76f,.61f,1}:row==1?Color{.51f,.75f,.94f,1}:Gold);
            c.center(132,y+19,std::to_wstring(story.wheels[row]),.78f,Gold);c.button(WheelBackButton(row),L"−");c.button(WheelButton(row),L"+");c.key(-208,y+20,25,std::to_wstring(row+1));}
        c.button(TempleSubmit(),L"ENTER  봉인 해제");
        c.button(PuzzleResetButton(),L"R  초기화");c.button(PuzzleHintButton(),L"H  힌트");
        c.fit(-370,-155,740,story.hintVisible?L"문장에 등장하는 꽃, 별, 종의 개수를 각각 세어 보세요.":story.panelMessage.find(L"봉인이")==0?L"아직 봉인이 열리지 않습니다. 문장에 적힌 개수를 다시 확인하세요.":L"+ / − 버튼으로 개수를 바꾸세요. 0부터 3까지 반복됩니다.",.47f,Muted);
        c.text(-370,-248,L"1 · 2 · 3 증가   ENTER 확인   R 초기화   H 힌트   ESC 닫기",.43f,Muted);return;
    }
    if(story.panel==Panel::EndingChoice){
        WindowHeader(c,L"평화의 대가",L"기억의 제단 · 마지막 선택");
        c.text(-382,170,L"이 선택으로 결말이 정해집니다.",.58f,Gold);
        const wchar_t* names[]={L"1  의식을 중단한다",L"2  의식을 유지한다",L"3  수호신을 해방한다",L"4  모두가 대가를 나눈다"};
        const wchar_t* detail[]={L"새 희생은 끝나지만 영혼들은 봉인에 남는다. 풍요는 사라진다.",L"자신의 생명과 이름을 바친다. 다음 해에도 의식은 이어진다.",L"영혼과 수호자를 모두 풀어 준다. 마을의 장벽도 사라진다.",L"세 명 이상이 고른 기억을 맡긴다. 각자의 소중한 장면을 잃는다."};
        for(int i=0;i<4;++i){auto area=EndingButton(i);bool enabled=i!=3||story.CanShare();c.button(area,L"",enabled);
            c.text(area.x+18,area.y+37,names[i],.59f,enabled?Gold:Muted);c.text(area.x+18,area.y+12,detail[i],.43f,Muted);}
        std::wstring costs;for(int id:{Story::Mara,Story::Iven,Story::Nia,Story::Orin,Story::Sella}){unsigned bit=id==Story::Mara?1:id==Story::Iven?2:id==Story::Nia?4:id==Story::Orin?8:16;
            if(story.testimonies&bit){if(!costs.empty())costs+=L" · ";costs+=Story::PledgeCost(id);}}
        c.paragraph(-382,-174,764,L"동의한 대가: "+(costs.empty()?L"아직 없음":costs),.41f,Gold);
        c.text(-382,-243,L"주민 동의 "+std::to_wstring(story.support)+L" / 5   ·   ESC로 돌아가 더 이야기할 수 있습니다.",.46f,Muted);return;
    }
    if(story.panel==Panel::Ending){
        WindowHeader(c,L"여정의 끝",L"달빛마을 · 선택의 기록");
        c.moon(-354,154,19);c.text(-314,142,story.EndingTitle(),.94f,Gold);
        auto pages=story.EndingPages();int page=std::max(0,std::min(int(pages.size())-1,story.endingPage));
        c.text(292,150,std::to_wstring(page+1)+L" / "+std::to_wstring(pages.size())+L"쪽",.47f,Gold);
        c.paragraph(-370,80,740,pages[page],.60f);
        if(page>0)c.button(MemoryBack(),L"이전 쪽");
        c.button(ContinueButton(),page+1<int(pages.size())?L"ENTER 다음 쪽":L"ENTER 계속 탐험");
        c.text(-190,-229,L"K 기록에서 다시 읽기",.42f,Muted);return;
    }
    WindowHeader(c,L"여정 기록",story.Chapter());
    c.button(MemoryOpen(),L"K 기억 기록",!story.memories.empty());
    int page=story.journalPage<0?(story.QuestNumber()-1)/5:story.journalPage;page=std::max(0,std::min(3,page));
    c.text(-380,168,L"퀘스트  "+std::to_wstring(page*5+1)+L"–"+std::to_wstring(page*5+5)+L" / 20",.47f,Gold);
    for(int row=0;row<5;++row){int number=page*5+row+1;float y=111-row*63.f;bool current=number==story.QuestNumber(),done=number<story.QuestNumber()||story.phase==Story::Finished;
        c.plate(-382,y-14,266,54,current?Color{.16f,.28f,.31f,1}:Color{.07f,.10f,.16f,1});
        c.text(-369,y+11,(number<10?L"0":L"")+std::to_wstring(number),.48f,done?Color{.44f,.77f,.61f,1}:Gold);
        c.fit(-334,y+11,205,Story::QuestTitle(number),.52f,current?Pale:Muted);
        c.text(-334,y-7,current?L"진행 중":done?L"완료":L"다음 이야기",.40f,done?Color{.44f,.77f,.61f,1}:Muted);
    }
    c.button(JournalPrev(),L"[  이전",page>0);c.button(JournalNext(),L"]  다음",page<3);
    c.panel(-96,-205,482,389);c.fit(-75,150,440,story.Title(),.73f,Gold);
    c.paragraph(-75,117,436,story.Description(),.51f,Muted);c.rect(-75,61,436,1,{.28f,.34f,.39f,1});
    float y=27;for(auto& task:story.Tasks()){bool done=task.value>=task.total;c.diamond(-65,y+7,4,done?Color{.44f,.77f,.61f,1}:Gold);
        c.paragraph(-50,y,333,task.text,.50f,done?Muted:Pale);if(task.total>1)c.text(301,y,std::to_wstring(task.value)+L"/"+std::to_wstring(task.total),.46f,Gold);
        y-=std::max(37.f,c.lines(task.text,333,.50f)*22.f+12.f);}
    c.paragraph(-75,-147,436,story.Hint(),.49f,Muted);c.text(-75,-239,L"J / ESC  닫기     [ / ]  목록 페이지",.42f,Muted);
}
}
