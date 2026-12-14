#include "stdafx.h"
#define NOMINMAX
#include <windows.h>
#include "Renderer.h"
#include "Story.h"
#include <cmath>
#include <cstdio>

namespace {
struct Vertex3D {float x,y,z,nx,ny,nz,r,g,b,metal,rough,ao,joint;};
struct PaintedVertex {float x,y,z,nx,ny,nz,u,v,profileU,profileV,joint;};
static_assert(sizeof(Vertex3D)==52,"Character asset stride changed");
static_assert(sizeof(PaintedVertex)==44,"Painted character asset stride changed");
struct Asset {
    std::vector<Vertex3D> vertices;
    std::vector<PaintedVertex> painted;
    std::vector<unsigned> indices;
    std::vector<unsigned char> atlas;
    unsigned width=0,height=0;
    float shoulder=1.36f,hip=.80f;
};

GLuint uploadPaint(unsigned width,unsigned height,const unsigned char* pixels){
    GLuint texture=0;
    glGenTextures(1,&texture);glBindTexture(GL_TEXTURE_2D,texture);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAX_LEVEL,2);
    GLint alignment=4;glGetIntegerv(GL_UNPACK_ALIGNMENT,&alignment);
    glPixelStorei(GL_UNPACK_ALIGNMENT,1);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGB8,width,height,0,GL_RGB,GL_UNSIGNED_BYTE,pixels);
    glGenerateMipmap(GL_TEXTURE_2D);glPixelStorei(GL_UNPACK_ALIGNMENT,alignment);
    return texture;
}

std::vector<GLuint> loadVillagerPaints(const std::wstring& path,size_t& bytes){
    FILE* file=nullptr;
    if(_wfopen_s(&file,path.c_str(),L"rb"))return {};
    unsigned header[5]={};
    bool ok=fread(header,sizeof(header),1,file)==1&&header[0]==0x31544356&&header[1]==1
        &&header[2]>0&&header[2]<=16&&header[3]>=4&&header[3]<=4096&&header[4]>=4&&header[4]<=4096;
    std::vector<GLuint> textures;
    if(ok){
        std::vector<unsigned char> pixels(size_t(header[3])*header[4]*3);
        for(unsigned i=0;i<header[2]&&ok;++i){
            ok=fread(pixels.data(),1,pixels.size(),file)==pixels.size();
            if(ok)textures.push_back(uploadPaint(header[3],header[4],pixels.data()));
        }
    }
    if(ok)ok=fgetc(file)==EOF&&!ferror(file);
    fclose(file);
    if(!ok){
        for(auto texture:textures)glDeleteTextures(1,&texture);
        std::cerr<<"Invalid villager.vct; using original villager paint.\n";
        return {};
    }
    bytes+=size_t(header[2])*header[3]*header[4]*3;
    std::cout<<"Villager appearances: "<<textures.size()<<" shared-mesh palettes\n";
    return textures;
}

template<class V> bool validGeometry(const V& v,float limit){
    const float normalLength=v.nx*v.nx+v.ny*v.ny+v.nz*v.nz;
    return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z)
        &&std::abs(v.x)<=limit&&std::abs(v.y)<=limit&&v.z>=-.3f&&v.z<=limit
        &&normalLength>=.98f&&normalLength<=1.02f
        &&v.joint>=0&&v.joint<=4;
}

bool readMesh(const std::wstring& path,Asset& asset,float limit=4){
    FILE* f=nullptr;if(_wfopen_s(&f,path.c_str(),L"rb"))return false;
    unsigned h[4]={};
    bool ok=fread(h,sizeof(h),1,f)==1&&h[0]==0x3448434D&&(h[1]==1||h[1]==2)
        &&h[2]>0&&h[2]<3000000&&h[3]>0&&h[3]<9000000&&h[3]%3==0;
    if(ok&&h[1]==2){
        unsigned dimensions[2]={};
        float pivots[2]={};
        ok=fread(dimensions,sizeof(dimensions),1,f)==1&&fread(pivots,sizeof(pivots),1,f)==1
            &&dimensions[0]>=4&&dimensions[0]<=4096&&dimensions[1]>=4&&dimensions[1]<=4096
            &&pivots[0]>pivots[1]&&pivots[0]<4&&pivots[1]>0;
        if(ok){
            asset.width=dimensions[0];asset.height=dimensions[1];
            asset.shoulder=pivots[0];asset.hip=pivots[1];
            asset.painted.resize(h[2]);
            ok=fread(asset.painted.data(),sizeof(PaintedVertex),h[2],f)==h[2];
        }
    }else if(ok){
        asset.vertices.resize(h[2]);
        ok=fread(asset.vertices.data(),sizeof(Vertex3D),h[2],f)==h[2];
    }
    if(ok){
        asset.indices.resize(h[3]);
        ok=fread(asset.indices.data(),sizeof(unsigned),h[3],f)==h[3];
    }
    if(ok&&asset.width){
        asset.atlas.resize(size_t(asset.width)*asset.height*3);
        ok=fread(asset.atlas.data(),1,asset.atlas.size(),f)==asset.atlas.size();
    }
    if(ok)ok=fgetc(f)==EOF&&!ferror(f);
    fclose(f);
    if(!ok)return false;
    for(const auto& v:asset.painted)
        if(!validGeometry(v,limit)||!(v.u>=0&&v.u<=1&&v.v>=0&&v.v<=1
           &&v.profileU>=0&&v.profileU<=1&&v.profileV>=0&&v.profileV<=1))return false;
    for(const auto& v:asset.vertices)
        if(!validGeometry(v,limit)||!std::isfinite(v.r)||!std::isfinite(v.g)||!std::isfinite(v.b)
           ||!(v.metal>=0&&v.metal<=1&&v.rough>=.04f&&v.rough<=1&&v.ao>=0&&v.ao<=1))return false;
    for(auto i:asset.indices)if(i>=h[2])return false;
    return true;
}
}
bool Renderer::InitializeCharacters(){
    m_CharacterShader=CompileShaders("./Shaders/Character.vs","./Shaders/Character.fs");if(!m_CharacterShader)return false;
    wchar_t exe[32768]={};GetModuleFileNameW(nullptr,exe,32768);std::wstring folder=exe;folder=folder.substr(0,folder.find_last_of(L"\\/"));
    const wchar_t* names[]={L"hero",L"elder",L"herbalist",L"knight",L"villager",
        L"house-red",L"house-teal",L"house-blue",L"house-plum",L"house-moss",L"house-sand",
        L"round-tree",L"pine",L"round-rock",L"angular-rock",L"stone-spire",L"shrub",L"grass-tuft",L"stone-path",L"grass-tile",L"dirt-tile",L"water-tile",
        L"village-well",L"ruin-arch",L"market-stall",L"park-bench",L"street-lantern",L"village-fountain",L"garden-pavilion",L"traders-cart",L"notice-board",L"windmill",L"flower-planter",L"village-gate",L"garden-fence",L"moon-shrine",L"storage-shed",L"broken-pillar",L"blacksmith-forge",L"herbalist-stall",L"memory-fountain",
        L"mayor-house",L"mayor-room-floor",L"mayor-room-walls",L"mayor-desk",L"mayor-bookshelf",L"mayor-chair",L"mayor-fireplace",L"mayor-exit",
        L"name-stone-el",L"name-stone-an",L"name-stone-ri",L"village-bell",
        L"mara",L"toben",L"ilse",L"ren",L"nia",L"orin",L"sella",L"eda",L"don",L"juri",L"kade",L"mira",L"bora",L"yuna",L"hane",L"sori",L"iven",L"garan",L"bram",
        L"slime",L"wolf",L"moss-king",L"alpha-wolf",L"stone-warden",L"thorn-seer",L"final-guardian"};size_t bytes=0;
    static_assert(sizeof(names)/sizeof(names[0])==ActorCount,"Actor registry mismatch");
    for(int i=0;i<ActorCount;++i){Asset asset;bool environment=i>=5&&i<5+EnvironmentCount;
        auto path=folder+(i>=5+EnvironmentCount?L"\\Assets\\Actors\\":environment?L"\\Assets\\Environment\\":L"\\Assets\\Characters\\")+names[i]+L".mch";
        if(!readMesh(path,asset,environment?8.f:4.f)){
            if(i>=5)std::wcerr<<L"Missing/invalid ceramic environment asset "<<names[i]<<L".mch\n";
            else std::cerr<<"Missing/invalid 3D character asset "<<i<<" (Assets/Characters). Rebuild with runtime assets.\n";
            return false;
        }
        auto& m=m_Characters[i];
        m.indices=int(asset.indices.size());m.shoulder=asset.shoulder;m.hip=asset.hip;
        // Walkable terraces belong to the ground pass, independently of the arch's anchor.
        const bool relic=i>=5+NameStoneFirst&&i<=5+VillageBell;
        if(i==5+18||i==5+23||relic){
            const float floorHeight=relic?(i==5+VillageBell?.17f:.23f):i==5+18?.15f:.27f;
            std::vector<unsigned> ground,above;
            for(size_t k=0;k<asset.indices.size();k+=3){bool low=true;
                for(int j=0;j<3;++j)low=low&&asset.vertices[asset.indices[k+j]].z<=floorHeight;
                auto& destination=low?ground:above;
                destination.insert(destination.end(),asset.indices.begin()+k,asset.indices.begin()+k+3);
            }
            m.groundIndices=int(ground.size());ground.insert(ground.end(),above.begin(),above.end());asset.indices.swap(ground);
            if(m.groundIndices==0||m.groundIndices==m.indices)throw std::runtime_error("Walkable structure ground split failed");
        }
        // Preserve the authored stone/pots while allowing the ending to stop water and flowers.
        if(i==5+27||i==5+35){std::vector<unsigned> solid,magic;
            for(size_t k=0;k<asset.indices.size();k+=3){bool removable=true;float highest=-100;
                for(int j=0;j<3;++j){const auto& v=asset.vertices[asset.indices[k+j]];highest=std::max(highest,v.z);
                    bool water=v.r<.31f&&v.g>=.39f&&v.b>.50f;
                    bool petal=(v.r>.35f&&v.b>.25f&&v.g<.25f)||(v.b>.75f&&v.g>.70f)||(v.r>.75f&&v.g>.35f&&v.g<.6f);
                    removable=removable&&(i==5+35?water:petal);}
                if(i==5+35)removable=removable&&highest<2.63f;
                auto& out=removable?magic:solid;out.insert(out.end(),asset.indices.begin()+k,asset.indices.begin()+k+3);
            }
            m.quietIndices=int(solid.size());solid.insert(solid.end(),magic.begin(),magic.end());asset.indices.swap(solid);
            if(m.quietIndices==0||m.quietIndices==m.indices)throw std::runtime_error("Ending prop material split failed");
            std::cout<<"AFTERMATH_MESH_READY "<<(i-5)<<": "<<m.quietIndices/3<<" solid / "<<(m.indices-m.quietIndices)/3<<" water or flower triangles\n";
        }
        const bool painted=asset.width!=0;
        const size_t count=painted?asset.painted.size():asset.vertices.size();
        const size_t stride=painted?sizeof(PaintedVertex):sizeof(Vertex3D);
        auto bounds=[&](const auto& vertices){for(const auto& v:vertices){
            m.minX=std::min(m.minX,v.x);m.maxX=std::max(m.maxX,v.x);
            m.minY=std::min(m.minY,v.y);m.maxY=std::max(m.maxY,v.y);
            m.minZ=std::min(m.minZ,v.z);m.maxZ=std::max(m.maxZ,v.z);
        }};
        bounds(asset.vertices);bounds(asset.painted);
        glGenVertexArrays(1,&m.vao);glBindVertexArray(m.vao);
        glGenBuffers(1,&m.vbo);glBindBuffer(GL_ARRAY_BUFFER,m.vbo);
        const void* vertices=painted?static_cast<const void*>(asset.painted.data()):asset.vertices.data();
        glBufferData(GL_ARRAY_BUFFER,count*stride,vertices,GL_STATIC_DRAW);
        glGenBuffers(1,&m.ibo);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,m.ibo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER,asset.indices.size()*sizeof(unsigned),asset.indices.data(),GL_STATIC_DRAW);
        const int sizes[]={3,3,painted?4:3,painted?1:4},offsets[]={0,12,24,painted?40:36};
        for(int a=0;a<4;++a){glEnableVertexAttribArray(a);glVertexAttribPointer(a,sizes[a],GL_FLOAT,GL_FALSE,static_cast<GLsizei>(stride),reinterpret_cast<void*>(size_t(offsets[a])));}
        if(painted){
            m.paint=uploadPaint(asset.width,asset.height,asset.atlas.data());
        }
        bytes+=count*stride+asset.indices.size()*sizeof(unsigned)+asset.atlas.size();
        std::cout<<(i>=11?"CeramicNature ":i>=5?"VillageHouse ":"Character3D ")<<i<<": "<<count<<" vertices, "<<m.indices/3<<" triangles"<<(painted?" (painted SD)":"")<<"\n";
    }glBindVertexArray(0);
    if(m_Characters[4].paint)m_VillagerPaints=loadVillagerPaints(folder+L"\\Assets\\Characters\\villager.vct",bytes);
    glGenTextures(1,&m_CharacterShadowDepth);glBindTexture(GL_TEXTURE_2D,m_CharacterShadowDepth);
    glTexImage2D(GL_TEXTURE_2D,0,GL_DEPTH_COMPONENT24,1024,1024,0,GL_DEPTH_COMPONENT,GL_FLOAT,nullptr);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_BORDER);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_BORDER);
    float border[4]={1,1,1,1};glTexParameterfv(GL_TEXTURE_2D,GL_TEXTURE_BORDER_COLOR,border);
    glGenFramebuffers(1,&m_CharacterShadowFbo);glBindFramebuffer(GL_FRAMEBUFFER,m_CharacterShadowFbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,m_CharacterShadowDepth,0);glDrawBuffer(GL_NONE);glReadBuffer(GL_NONE);
    bool ok=glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;glBindFramebuffer(GL_FRAMEBUFFER,0);
    Performance::Profiler::Get().Gauge("memory.character_gpu_bytes",double(bytes));return ok;
}
void Renderer::DestroyCharacters(){
    for(auto texture:m_VillagerPaints)glDeleteTextures(1,&texture);
    m_VillagerPaints.clear();
    for(auto& m:m_Characters){if(m.vao)glDeleteVertexArrays(1,&m.vao);if(m.vbo)glDeleteBuffers(1,&m.vbo);if(m.ibo)glDeleteBuffers(1,&m.ibo);if(m.paint)glDeleteTextures(1,&m.paint);for(auto shadow:m.shadow)if(shadow)glDeleteTextures(1,&shadow);m={};}
    if(m_CharacterShader)glDeleteProgram(m_CharacterShader);if(m_CharacterShadowFbo)glDeleteFramebuffers(1,&m_CharacterShadowFbo);if(m_CharacterShadowDepth)glDeleteTextures(1,&m_CharacterShadowDepth);
}
void Renderer::DrawCharacter(int kind,float x,float y,float scale,float yaw,float walk,float moving,float flash,bool studio,int variant,int part){
    if(kind<0||kind>=ActorCount||!m_Characters[kind].indices)return;
    const bool environment=kind>=5&&kind<5+EnvironmentCount;
    auto& source=m_Characters[kind];
    const int first=part==2?source.groundIndices:0;
    const int count=part==3?source.quietIndices:part==1?source.groundIndices:source.indices-first;
    if(!count)return;
    Flush("character_3d");PERF_SCOPE("render.character_3d");auto& mesh=m_Characters[kind];
    GLint framebuffer=0,viewport[4];glGetIntegerv(GL_FRAMEBUFFER_BINDING,&framebuffer);glGetIntegerv(GL_VIEWPORT,viewport);
    GLint clip[4];glGetIntegerv(GL_SCISSOR_BOX,clip);
    GLboolean scissor=glIsEnabled(GL_SCISSOR_TEST),blend=glIsEnabled(GL_BLEND),depth=glIsEnabled(GL_DEPTH_TEST),mask;
    glGetBooleanv(GL_DEPTH_WRITEMASK,&mask);glDisable(GL_SCISSOR_TEST);glDisable(GL_BLEND);glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glDepthFunc(GL_LESS);
    UseProgram(m_CharacterShader);glBindVertexArray(mesh.vao);
    glUniform3f(Uniform(m_CharacterShader,"u_Pose"),yaw,walk,moving);glUniform1f(Uniform(m_CharacterShader,"u_Flash"),flash);
    glUniform4f(Uniform(m_CharacterShader,"u_Screen"),x,y,2.f*m_Zoom/m_WindowSizeX,2.f*m_Zoom/m_WindowSizeY);
    glUniform1f(Uniform(m_CharacterShader,"u_Size"),scale*39.f);
    glUniform1i(Uniform(m_CharacterShader,"u_Painted"),mesh.paint!=0);
    glUniform1i(Uniform(m_CharacterShader,"u_Studio"),studio);
    glUniform1i(Uniform(m_CharacterShader,"u_Building"),environment);
    glUniform1f(Uniform(m_CharacterShader,"u_FloorOffset"),kind==18?-.18f:0.f);
    glUniform2f(Uniform(m_CharacterShader,"u_JointHeight"),mesh.shoulder,mesh.hip);
    GLuint paint=mesh.paint;
    if(kind==4&&variant>=0&&!m_VillagerPaints.empty())paint=m_VillagerPaints[size_t(variant)%m_VillagerPaints.size()];
    glActiveTexture(GL_TEXTURE2);glBindTexture(GL_TEXTURE_2D,paint);
    glUniform1i(Uniform(m_CharacterShader,"u_Paint"),2);
    // Environment lighting depends on mesh + rotation, not actor position or scale.
    // Reuse one self-shadow map for every tree/house of the same kind.
    const bool cached=environment;
    const int rotation=((int(std::floor((yaw+.78539816f)/1.57079633f+.5f))%4)+4)%4+(part==3?4:0);
    auto& cachedShadow=mesh.shadow[rotation];
    const bool updateShadow=!cached||!cachedShadow||std::abs(mesh.shadowYaw[rotation]-yaw)>.0001f;
    glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,0);
    if(cached&&!cachedShadow){
        glGenTextures(1,&cachedShadow);glBindTexture(GL_TEXTURE_2D,cachedShadow);
        glTexImage2D(GL_TEXTURE_2D,0,GL_DEPTH_COMPONENT24,512,512,0,GL_DEPTH_COMPONENT,GL_FLOAT,nullptr);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_BORDER);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_BORDER);
        float border[4]={1,1,1,1};glTexParameterfv(GL_TEXTURE_2D,GL_TEXTURE_BORDER_COLOR,border);
        glBindTexture(GL_TEXTURE_2D,0);
    }
    const GLuint shadowTexture=cached?cachedShadow:m_CharacterShadowDepth;
    if(updateShadow){
        glBindFramebuffer(GL_FRAMEBUFFER,m_CharacterShadowFbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,shadowTexture,0);
        const int shadowSize=cached?512:1024;
        glViewport(0,0,shadowSize,shadowSize);glClear(GL_DEPTH_BUFFER_BIT);
        glUniform1i(Uniform(m_CharacterShader,"u_ShadowPass"),1);glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(1.5f,2.f);
        const int shadowCount=part==3?mesh.quietIndices:mesh.indices;
        glDrawElements(GL_TRIANGLES,shadowCount,GL_UNSIGNED_INT,nullptr);glDisable(GL_POLYGON_OFFSET_FILL);
        glBindFramebuffer(GL_FRAMEBUFFER,framebuffer);glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
        mesh.shadowYaw[rotation]=yaw;++m_FrameDrawCalls;m_Vertices+=size_t(shadowCount);
        Performance::Profiler::Get().Count("render.self_shadow_updates");
    }else Performance::Profiler::Get().Count("render.self_shadow_cache_hits");
    // Only clear this actor's projected rectangle. Clearing the entire supersampled
    // framebuffer hundreds of times dominated the old forest GPU pass.
    float left=1e9f,right=-1e9f,bottom=1e9f,top=-1e9f;
    const float cosine=std::cos(yaw),sine=std::sin(yaw),size=scale*39.f;
    const float tz=studio?1.f:environment?.8660254f:.91f,ty=studio?0.f:environment?.5f:.414f;
    const float padding=environment?.03f:.65f;
    for(int i=0;i<8;++i){
        float px=(i&1?mesh.maxX:mesh.minX),py=(i&2?mesh.maxY:mesh.minY),pz=(i&4?mesh.maxZ:mesh.minZ);
        float rx=cosine*px-sine*py,ry=sine*px+cosine*py;
        float sx=x+rx*size,sy=y+(tz*(pz+(kind==18?-.18f:0.f))+ty*ry)*size;
        left=std::min(left,sx-padding*size);right=std::max(right,sx+padding*size);
        bottom=std::min(bottom,sy-padding*size);top=std::max(top,sy+padding*size);
    }
    int l=viewport[0]+int(std::floor((left*m_Zoom/m_WindowSizeX+.5f)*viewport[2]))-2;
    int b=viewport[1]+int(std::floor((bottom*m_Zoom/m_WindowSizeY+.5f)*viewport[3]))-2;
    int rr=viewport[0]+int(std::ceil((right*m_Zoom/m_WindowSizeX+.5f)*viewport[2]))+2;
    int t=viewport[1]+int(std::ceil((top*m_Zoom/m_WindowSizeY+.5f)*viewport[3]))+2;
    l=std::max(l,viewport[0]);b=std::max(b,viewport[1]);rr=std::min(rr,viewport[0]+viewport[2]);t=std::min(t,viewport[1]+viewport[3]);
    if(scissor){l=std::max(l,clip[0]);b=std::max(b,clip[1]);rr=std::min(rr,clip[0]+clip[2]);t=std::min(t,clip[1]+clip[3]);}
    glEnable(GL_SCISSOR_TEST);glScissor(l,b,std::max(0,rr-l),std::max(0,t-b));
    // Each actor owns a depth island; scene graph painter ordering still handles buildings/trees in front.
    glClear(GL_DEPTH_BUFFER_BIT);glUniform1i(Uniform(m_CharacterShader,"u_ShadowPass"),0);
    glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,shadowTexture);glUniform1i(Uniform(m_CharacterShader,"u_Shadow"),1);
    glDrawElements(GL_TRIANGLES,count,GL_UNSIGNED_INT,reinterpret_cast<void*>(size_t(first)*sizeof(unsigned)));
    glBindVertexArray(0);glActiveTexture(GL_TEXTURE0);if(blend)glEnable(GL_BLEND);if(!depth)glDisable(GL_DEPTH_TEST);glDepthMask(mask);
    glScissor(clip[0],clip[1],clip[2],clip[3]);if(!scissor)glDisable(GL_SCISSOR_TEST);
    ++m_FrameDrawCalls;m_Vertices+=size_t(count);++m_DrawRequests;
    Performance::Profiler::Get().Count(!environment?"render.characters_3d":kind>=22?"render.structures_3d":kind>=11?"render.nature_3d":"render.houses_3d");
}
void Renderer::DrawVillager(int id,float x,float y,float scale,float yaw,float walk,float moving){if(id>=0&&id<NpcCount)DrawCharacter(5+EnvironmentCount+id,x,y,scale*(id==4?.87f/1.06f:1.f),yaw,walk,moving);}
void Renderer::DrawCreature(int species,float x,float y,float scale,float yaw,float walk,float moving,float flash){if(species>=0&&species<CreatureCount)DrawCharacter(5+EnvironmentCount+NpcCount+species,x,y,scale,yaw,walk,moving,flash);}

void Renderer::DrawHouse(float x,float y,float scale,int style,float yaw){
    DrawEnvironment(style%6,x,y,scale,yaw);
}
void Renderer::DrawEnvironment(int asset,float x,float y,float scale,float yaw,bool quiet){
    if(asset<0||asset>=EnvironmentCount)return;
    if(asset==27||asset==35){auto state=Story::Get().World();quiet=quiet||(asset==27?state.dormantFlowers:state.dryFountain);}
    DrawCharacter(5+asset,x,y,scale,yaw,0,0,0,false,-1,quiet?3:2);
}
void Renderer::DrawEnvironmentGround(int asset,float x,float y,float scale,float yaw){
    if(asset<0||asset>=EnvironmentCount)return;
    DrawCharacter(5+asset,x,y,scale,yaw,0,0,0,false,-1,1);
}
ActorPoint Renderer::EnvironmentOffset(ActorPoint p,float scale,float yaw){
    float x=(std::cos(yaw)*p.x-std::sin(yaw)*p.y)*scale*39.f;
    float y=(std::sin(yaw)*p.x+std::cos(yaw)*p.y)*scale*39.f*.5f;
    return {x/84.f-y/42.f,-x/84.f-y/42.f};
}
ActorRect Renderer::EnvironmentFootprint(int asset,float scale,float yaw)const{
    if(asset<0||asset>=EnvironmentCount)return {};
    const auto& m=m_Characters[5+asset];ActorRect bounds{1e6f,1e6f,-1e6f,-1e6f};
    for(int i=0;i<4;++i){auto p=EnvironmentOffset({i&1?m.maxX:m.minX,i&2?m.maxY:m.minY},scale,yaw);
        bounds.left=std::min(bounds.left,p.x);bounds.right=std::max(bounds.right,p.x);
        bounds.bottom=std::min(bounds.bottom,p.y);bounds.top=std::max(bounds.top,p.y);}
    return bounds;
}
ActorRect Renderer::EnvironmentScreenBounds(int asset,float scale,float yaw)const{
    if(asset<0||asset>=EnvironmentCount)return {};
    const auto& m=m_Characters[5+asset];ActorRect bounds{1e6f,1e6f,-1e6f,-1e6f};
    for(int i=0;i<8;++i){float x=i&1?m.maxX:m.minX,y=i&2?m.maxY:m.minY,z=i&4?m.maxZ:m.minZ;
        float sx=(std::cos(yaw)*x-std::sin(yaw)*y)*scale*39.f;
        float sy=(.5f*(std::sin(yaw)*x+std::cos(yaw)*y)+.8660254f*z)*scale*39.f;
        bounds.left=std::min(bounds.left,sx-12);bounds.right=std::max(bounds.right,sx+12);
        bounds.bottom=std::min(bounds.bottom,sy-12);bounds.top=std::max(bounds.top,sy+12);}
    return bounds.Union({-65*scale,-75*scale,110*scale,30*scale});
}
