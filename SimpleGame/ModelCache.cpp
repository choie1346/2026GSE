#include "stdafx.h"
#define NOMINMAX
#include <windows.h>
#include "ModelCache.h"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <utility>

namespace {
using Vertex=Renderer::ModelVertex;
static_assert(sizeof(Vertex)==6*sizeof(float),"Cache vertex layout changed; increment the version.");
using Vertices=std::vector<Vertex>;
struct Color {float r,g,b,a;};
void triangle(Vertices& v,float ax,float ay,float bx,float by,float cx,float cy,Color c) {
    v.push_back({ax,ay,c.r,c.g,c.b,c.a});v.push_back({bx,by,c.r,c.g,c.b,c.a});v.push_back({cx,cy,c.r,c.g,c.b,c.a});
}
void rectangle(Vertices& v,float x,float y,float w,float h,Color c) {
    triangle(v,x-w/2,y-h/2,x+w/2,y-h/2,x+w/2,y+h/2,c);
    triangle(v,x-w/2,y-h/2,x+w/2,y+h/2,x-w/2,y+h/2,c);
}
void oval(Vertices& v,float x,float y,float rx,float ry,Color c) {
    auto vertex=[&](float radius,float angle){
        float nx=radius*std::cos(angle),ny=radius*std::sin(angle),nz=std::sqrt(std::max(0.f,1-radius*radius));
        float light=.57f+.65f*std::max(0.f,-nx*.48f+ny*.55f+nz*.68f);
        return Vertex{x+nx*rx,y+ny*ry,c.r*light,c.g*light,c.b*light,c.a};
    };
    for(int ring=0;ring<5;++ring)for(int i=0;i<32;++i){
        float a=i*6.2831853f/32,b=(i+1)*6.2831853f/32;
        auto p=vertex(ring/5.f,a),q=vertex(ring/5.f,b),u=vertex((ring+1)/5.f,b),w=vertex((ring+1)/5.f,a);
        for(auto point:{p,q,u,p,u,w})v.push_back(point);
    }
}
#include "ModelArt.inl"
uint32_t checksum(const Vertices& v) {
    uint32_t result=2166136261u;
    const auto* bytes=reinterpret_cast<const unsigned char*>(v.data());
    for(size_t i=0;i<v.size()*sizeof(Vertex);++i) result=(result^bytes[i])*16777619u;
    return result;
}
}
ModelCache::~ModelCache() {for(auto& m:models){if(m.buffer)glDeleteBuffers(1,&m.buffer);if(m.ground)glDeleteBuffers(1,&m.ground);}}
void ModelCache::Build() {
    models.clear();models.resize(58);
    for(int type=0;type<2;++type)for(int frame=0;frame<8;++frame) {
        auto& v=models[type*8+frame].vertices;
        if(type){
            float bounce=std::sin(frame*6.2831853f/8),squash=1.f+bounce*.12f;
            oval(v,0,19/squash,25*squash,23/squash,{.20f,.73f,.49f,1});
            oval(v,-6,28/squash,9*squash,7/squash,{.51f,.95f,.73f,1});
            oval(v,-10,32/squash,4,2.4f,{.94f,1.f,.95f,1});
            for(float x:{-8.f,8.f}){oval(v,x,21/squash,3,4.4f,{.055f,.10f,.12f,1});oval(v,x-.8f,23/squash,1,1.2f,{1,1,1,1});}
            oval(v,0,13/squash,3.2f,1.6f,{.08f,.24f,.17f,1});
            continue;
        }
        makeHero(v,0,frame);
    }
    makeTree(models[16].vertices,0);makeTree(models[50].vertices,1);makeTree(models[51].vertices,2);
    for(int direction=1;direction<4;++direction)for(int frame=0;frame<8;++frame)
        makeHero(models[26+(direction-1)*8+frame].vertices,direction,frame);
    for(int kind=0;kind<6;++kind)makeStructure(models[52+kind].vertices,kind);
    auto& rock=models[17].vertices;oval(rock,0,9,28,18,{.36f,.42f,.43f,1});oval(rock,-7,16,19,12,{.53f,.58f,.56f,1});
    auto& loot=models[18].vertices;oval(loot,0,9,8,10,{.46f,.63f,.60f,1});rectangle(loot,0,20,5,6,{.83f,.71f,.44f,1});oval(loot,-2,12,3,5,{.76f,.91f,.85f,1});
    auto& camp=models[19].vertices;
    for(int i=0;i<8;++i){float a=i*6.2831853f/8;oval(camp,std::cos(a)*21,std::sin(a)*9,8,6,{.46f,.49f,.46f,1});}
    rectangle(camp,0,5,32,7,{.33f,.24f,.16f,1});
    auto& shard=models[20].vertices;
    triangle(shard,0,25,-9,10,0,0,{.58f,.82f,.85f,1});triangle(shard,0,25,0,0,9,10,{.35f,.58f,.71f,1});
    auto& sword=models[21].vertices;
    rectangle(sword,0,20,5,29,{.75f,.83f,.87f,1});triangle(sword,-2.5f,34.5f,2.5f,34.5f,0,41,{.87f,.92f,.94f,1});
    rectangle(sword,0,8,19,4,{.83f,.65f,.31f,1});rectangle(sword,0,2,4,12,{.41f,.28f,.17f,1});
    auto& bush=models[22].vertices;
    for(int i=0;i<5;++i)oval(bush,(i-2)*7.f,7.f+(i%2)*6.f,11,10,{.27f,.48f,.23f,1});
    auto& flowers=models[23].vertices;
    for(int i=0;i<7;++i){float x=(i-3)*5.f,y=float(i%3)*4;
        rectangle(flowers,x,y+5,1.5f,10,{.24f,.40f,.20f,1});
        oval(flowers,x,y+12,3.6f,3,{.85f,.65f+(i%2)*.15f,.40f,1});}
    auto& crate=models[24].vertices;
    rectangle(crate,0,13,27,26,{.34f,.22f,.13f,1});
    for(int i=0;i<4;++i)rectangle(crate,-10.f+i*7.f,13,5,24,{.59f,.40f,.22f,1});
    rectangle(crate,0,4,29,4,{.26f,.19f,.12f,1});rectangle(crate,0,22,29,4,{.71f,.52f,.30f,1});
    auto& ruin=models[25].vertices;
    for(int row=0;row<5;++row)for(int col=0;col<3;++col){
        if(row>2&&col==2)continue;
        float x=col*16.f-24+(row%2)*4,y=row*12.f;
        rectangle(ruin,x,y+6,15,11,{.39f+col*.07f,.41f+col*.06f,.35f+col*.05f,1});
        rectangle(ruin,x,y+10,15,2,{.69f,.68f,.55f,1});}
    oval(ruin,-15,7,19,6,{.22f,.36f,.16f,1});

}
bool ModelCache::Read(const std::wstring& path) {
    PERF_SCOPE("assets.model_cache_read");
    FILE* file=nullptr;if(_wfopen_s(&file,path.c_str(),L"rb")!=0)return false;
    uint32_t header[3]={};bool ok=fread(header,sizeof(header),1,file)==1&&header[0]==0x4D434831&&header[1]==6&&header[2]==58;
    std::vector<Mesh> loaded(58);
    for(auto& m:loaded) {
        if(!ok)break;uint32_t count=0,hash=0;
        ok=fread(&count,4,1,file)==1&&fread(&hash,4,1,file)==1&&count>0&&count<=200000&&count%3==0;
        if(!ok)break;m.vertices.resize(count);
        ok=fread(m.vertices.data(),sizeof(Vertex),count,file)==count&&checksum(m.vertices)==hash;
        for(const auto& v:m.vertices)if(!std::isfinite(v.x)||!std::isfinite(v.y)||std::abs(v.x)>512||std::abs(v.y)>512||
            !std::isfinite(v.r)||!std::isfinite(v.g)||!std::isfinite(v.b)||!std::isfinite(v.a)||v.a<0||v.a>1)ok=false;
    }
    if(ok&&fgetc(file)!=EOF)ok=false;fclose(file);
    if(ok)models=std::move(loaded);return ok;
}
bool ModelCache::Write(const std::wstring& path) const {
    PERF_SCOPE("assets.model_cache_write");
    std::wstring temp=path+L"."+std::to_wstring(GetCurrentProcessId())+L".tmp";
    FILE* file=nullptr;if(_wfopen_s(&file,temp.c_str(),L"wb")!=0)return false;
    uint32_t header[]={0x4D434831,6,58};bool ok=fwrite(header,sizeof(header),1,file)==1;
    for(const auto& m:models){uint32_t count=(uint32_t)m.vertices.size(),hash=checksum(m.vertices);
        ok=ok&&fwrite(&count,4,1,file)==1&&fwrite(&hash,4,1,file)==1&&fwrite(m.vertices.data(),sizeof(Vertex),count,file)==count;}
    if(fclose(file)!=0)ok=false;
    if(ok)ok=MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
    if(!ok)DeleteFileW(temp.c_str());return ok;
}
void ModelCache::Load() {
    PERF_SCOPE("assets.model_cache_load_upload");
    if(!models.empty())return;
    wchar_t folder[32768]={};DWORD length=GetEnvironmentVariableW(L"LOCALAPPDATA",folder,32768);
    std::wstring path;
    if(length>0&&length<32768){path=std::wstring(folder)+L"\\MoonlitVillage";CreateDirectoryW(path.c_str(),nullptr);path+=L"\\models-v6.bin";}
    if(!path.empty()&&Read(path))status=L"모델 캐시 불러옴";
    else {Build();status=!path.empty()&&Write(path)?L"모델 캐시 저장 완료":L"모델 캐시 저장 실패: 이번 실행은 메모리 모델 사용";}
    size_t bytes=0;for(const auto& m:models)bytes+=m.vertices.size()*sizeof(Vertex);
    Performance::Profiler::Get().Gauge("memory.model_cache_gpu_bytes",double(bytes));
    Performance::Profiler::Get().Gauge("assets.model_meshes",double(models.size()));
    for(size_t i=0;i<models.size();++i){auto& m=models[i];
        // makeStructure starts with the same 5-ring, 32-segment floor oval.
        m.groundCount=i>=52?5*32*6:0;m.worldCount=int(m.vertices.size())-m.groundCount;
        if(m.groundCount){glGenBuffers(1,&m.ground);glBindBuffer(GL_ARRAY_BUFFER,m.ground);glBufferData(GL_ARRAY_BUFFER,m.groundCount*sizeof(Vertex),m.vertices.data(),GL_STATIC_DRAW);}
        glGenBuffers(1,&m.buffer);glBindBuffer(GL_ARRAY_BUFFER,m.buffer);
        glBufferData(GL_ARRAY_BUFFER,m.worldCount*sizeof(Vertex),m.vertices.data()+m.groundCount,GL_STATIC_DRAW);}
}
void ModelCache::Draw(Renderer& r,int model,float x,float y,float scale,float flash) const {
    if(model<0||model>=(int)models.size())return;
    if(model==16||model==50||model==51){r.DrawEnvironment(model==51?7:6,x,y,scale*1.35f);return;}
    if(model==17){r.DrawEnvironment(8,x,y,scale*.85f);return;}
    if(model==22){r.DrawEnvironment(11,x,y,scale*.70f);return;}
    const auto& m=models[model];r.DrawCachedModel(m.buffer,m.worldCount,x,y,scale,flash);
}
void ModelCache::DrawGround(Renderer& r,int model,float x,float y,float scale)const{
    if(model<0||model>=int(models.size()))return;const auto& m=models[model];
    if(m.groundCount)r.DrawCachedModel(m.ground,m.groundCount,x,y,scale);
}
