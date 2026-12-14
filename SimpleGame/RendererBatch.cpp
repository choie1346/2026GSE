#include "stdafx.h"
#include "Renderer.h"
#include <cmath>
#include <cstddef>

void Renderer::UseProgram(GLuint program){
    if(m_ActiveProgram==program)return;
    glUseProgram(program);m_ActiveProgram=program;++m_ProgramChanges;
}
const std::vector<ActorPoint>& Renderer::Circle(int segments){
    static std::map<int,std::vector<ActorPoint>> tables;
    auto& points=tables[segments];
    if(points.empty())for(int i=0;i<=segments;++i){float a=i*6.283185307f/segments;points.push_back({std::cos(a),std::sin(a)});}
    return points;
}
void Renderer::QueueTriangle(const BatchVertex& a,const BatchVertex& b,const BatchVertex& c,GLuint texture){
    GLuint program=texture?m_TextShader:m_DrawShader;int material=texture?0:m_Material;
    if(!m_Instances.empty()||(!m_Batch.empty()&&(m_BatchProgram!=program||m_BatchTexture!=texture||m_BatchMaterial!=material)))Flush("batch_state_change");
    if(m_Batch.size()>=60000)Flush("batch_capacity");
    m_BatchProgram=program;m_BatchTexture=texture;m_BatchMaterial=material;
    for(auto vertex:{a,b,c}){vertex.x+=m_PrimitiveOffset.x;vertex.y+=m_PrimitiveOffset.y;m_Batch.push_back(vertex);}
}
void Renderer::QueueInstance(GLuint mesh,int count,int material,const Instance& instance){
    if(!m_Batch.empty()||(!m_Instances.empty()&&(m_InstanceMesh!=mesh||m_InstanceCount!=count||m_InstanceMaterial!=material)))Flush("mesh_change");
    m_InstanceMesh=mesh;m_InstanceCount=count;m_InstanceMaterial=material;
    m_Instances.push_back(instance);if(!m_Batching||m_Instances.size()>=4096)Flush("instance_capacity");
}
void Renderer::Flush(const char* reason){
    if(m_Batch.empty()&&m_Instances.empty())return;
    PERF_SCOPE("render.batch_flush");Performance::Profiler::Get().Count(std::string("render.flush_reason.")+reason);
    if(m_Capture){
        if(!m_Batch.empty()){
            std::vector<ModelVertex> vertices;vertices.reserve(m_Batch.size());
            for(auto& v:m_Batch)vertices.push_back({v.x,v.y,v.r,v.g,v.b,v.a});
            StaticPart part;part.count=int(vertices.size());part.material=m_BatchMaterial;glGenBuffers(1,&part.buffer);
            glBindBuffer(GL_ARRAY_BUFFER,part.buffer);glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(ModelVertex),vertices.data(),GL_STATIC_DRAW);
            m_UploadBytes+=vertices.size()*sizeof(ModelVertex);m_Capture->push_back(part);m_Batch.clear();
        }
        return;
    }
    if(!m_Batch.empty()){
        if(!m_BatchVao){glGenVertexArrays(1,&m_BatchVao);glBindVertexArray(m_BatchVao);glBindBuffer(GL_ARRAY_BUFFER,m_VBOTriangle);
            glEnableVertexAttribArray(0);glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,sizeof(BatchVertex),nullptr);
            glEnableVertexAttribArray(2);glVertexAttribPointer(2,4,GL_FLOAT,GL_FALSE,sizeof(BatchVertex),(void*)offsetof(BatchVertex,r));
            glEnableVertexAttribArray(3);glVertexAttribPointer(3,2,GL_FLOAT,GL_FALSE,sizeof(BatchVertex),(void*)offsetof(BatchVertex,u));
        }else glBindVertexArray(m_BatchVao);
        UseProgram(m_BatchProgram);glUniform1i(Uniform(m_BatchProgram,"u_Model"),1);glUniform1i(Uniform(m_BatchProgram,"u_Instanced"),0);
        glUniform2f(Uniform(m_BatchProgram,"u_ModelScale"),2.f*m_Zoom/m_WindowSizeX,2.f*m_Zoom/m_WindowSizeY);
        glUniform4f(Uniform(m_BatchProgram,"u_Trans"),0,0,0,1);glUniform4f(Uniform(m_BatchProgram,"u_Color"),1,1,1,1);
        glUniform1i(Uniform(m_BatchProgram,"u_Material"),m_BatchMaterial);glVertexAttrib1f(1,1);
        if(m_BatchProgram==m_LakeShader)glUniform1i(Uniform(m_BatchProgram,"u_GenericWater"),m_BatchMaterial==8);
        if(m_BatchTexture){glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,m_BatchTexture);glUniform1i(Uniform(m_BatchProgram,"u_Glyph"),0);
            bool image=false;for(auto texture:m_UiImages)image|=texture==m_BatchTexture;
            glUniform1i(Uniform(m_BatchProgram,"u_ColorImage"),image);}
        glBindBuffer(GL_ARRAY_BUFFER,m_VBOTriangle);const auto bytes=m_Batch.size()*sizeof(BatchVertex);
        // Orphan once per batch rather than replacing a tiny buffer per primitive.
        glBufferData(GL_ARRAY_BUFFER,bytes,nullptr,GL_STREAM_DRAW);glBufferSubData(GL_ARRAY_BUFFER,0,bytes,m_Batch.data());m_UploadBytes+=bytes;
        DrawArraysCounted(GL_TRIANGLES,0,int(m_Batch.size()));m_Batch.clear();glBindVertexArray(0);
    }
    if(!m_Instances.empty()){
        if(!m_ModelVao)glGenVertexArrays(1,&m_ModelVao);
        if(!m_InstanceBuffer)glGenBuffers(1,&m_InstanceBuffer);
        glBindVertexArray(m_ModelVao);glBindBuffer(GL_ARRAY_BUFFER,m_InstanceMesh);
        glEnableVertexAttribArray(0);glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,sizeof(ModelVertex),nullptr);
        glEnableVertexAttribArray(2);glVertexAttribPointer(2,4,GL_FLOAT,GL_FALSE,sizeof(ModelVertex),(void*)offsetof(ModelVertex,r));
        glBindBuffer(GL_ARRAY_BUFFER,m_InstanceBuffer);auto bytes=m_Instances.size()*sizeof(Instance);
        glBufferData(GL_ARRAY_BUFFER,bytes,nullptr,GL_STREAM_DRAW);glBufferSubData(GL_ARRAY_BUFFER,0,bytes,m_Instances.data());m_UploadBytes+=bytes;
        glEnableVertexAttribArray(4);glVertexAttribPointer(4,4,GL_FLOAT,GL_FALSE,sizeof(Instance),nullptr);glVertexAttribDivisor(4,1);
        glEnableVertexAttribArray(5);glVertexAttribPointer(5,4,GL_FLOAT,GL_FALSE,sizeof(Instance),(void*)offsetof(Instance,x));glVertexAttribDivisor(5,1);
        GLuint program=(m_InstanceMaterial==3||m_InstanceMaterial==8)?m_LakeShader:m_SolidRectShader;UseProgram(program);
        glUniform1i(Uniform(program,"u_Model"),1);glUniform1i(Uniform(program,"u_Instanced"),1);
        glUniform2f(Uniform(program,"u_ModelScale"),2.f*m_Zoom/m_WindowSizeX,2.f*m_Zoom/m_WindowSizeY);
        glUniform4f(Uniform(program,"u_Color"),1,1,1,1);glUniform1i(Uniform(program,"u_Material"),m_InstanceMaterial);glVertexAttrib1f(1,1);
        if(program==m_LakeShader)glUniform1i(Uniform(program,"u_GenericWater"),m_InstanceMaterial==8);
        glDrawArraysInstanced(GL_TRIANGLES,0,m_InstanceCount,int(m_Instances.size()));
        ++m_FrameDrawCalls;++m_InstanceDraws;m_InstanceTotal+=m_Instances.size();m_Vertices+=size_t(m_InstanceCount)*m_Instances.size();
        m_Instances.clear();glUniform1i(Uniform(program,"u_Instanced"),0);glBindVertexArray(0);
    }
}
void Renderer::DrawCachedModel(GLuint buffer,int vertexCount,float x,float y,float scale,float flash,int material){
    if(!buffer||vertexCount<=0)return;++m_DrawRequests;
    QueueInstance(buffer,vertexCount,material,{scale,0,0,scale,x,y,flash,0});
}
void Renderer::DrawShadow(float x,float y,float radius,float length){
    ++m_DrawRequests;
    if(!m_ShadowMesh){
        // Concentric alpha rings give a continuous penumbra while retaining instancing.
        std::vector<ModelVertex> vertices;const auto& points=Circle(64);
        const float radii[]={0,.35f,.65f,.85f,1.f,1.18f};
        const float alpha[]={.36f,.30f,.20f,.10f,.025f,0};
        auto vertex=[&](ActorPoint p,int ring){return ModelVertex{p.x*radii[ring],p.y*radii[ring],.035f,.05f,.065f,alpha[ring]};};
        for(int ring=0;ring<5;++ring)for(int i=0;i<64;++i){
            auto a=vertex(points[i],ring),b=vertex(points[i+1],ring),c=vertex(points[i+1],ring+1),d=vertex(points[i],ring+1);
            for(auto v:{a,b,c,a,c,d})vertices.push_back(v);
        }
        glGenBuffers(1,&m_ShadowMesh);glBindBuffer(GL_ARRAY_BUFFER,m_ShadowMesh);
        glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(ModelVertex),vertices.data(),GL_STATIC_DRAW);
    }
    float along=radius+length*.32f,across=radius*.38f+length*.06f;
    QueueInstance(m_ShadowMesh,64*5*6,0,{along*.88f,across*.47f,-along*.47f,across*.88f,x+length*.24f,y-length*.13f,0,0});
    QueueInstance(m_ShadowMesh,64*5*6,0,{radius*.7f,0,0,radius*.28f,x,y,0,0});
}
void Renderer::DrawSolidRect(float x,float y,float,float size,float r,float g,float b,float a){
    float half=size*.5f;DrawSolidQuad(x-half,y-half,x+half,y-half,x+half,y+half,x-half,y+half,r,g,b,a);
}
void Renderer::DrawSolidTriangle(float x1,float y1,float x2,float y2,float x3,float y3,float r,float g,float b,float a){
    ++m_DrawRequests;QueueTriangle({x1,y1,r,g,b,a,0,0},{x2,y2,r,g,b,a,0,0},{x3,y3,r,g,b,a,0,0});
    if(!m_Batching)Flush("batching_disabled");
}
void Renderer::DrawSolidQuad(float x1,float y1,float x2,float y2,float x3,float y3,float x4,float y4,float r,float g,float b,float a){
    ++m_DrawRequests;QueueTriangle({x1,y1,r,g,b,a,0,0},{x2,y2,r,g,b,a,0,0},{x3,y3,r,g,b,a,0,0});
    QueueTriangle({x1,y1,r,g,b,a,0,0},{x3,y3,r,g,b,a,0,0},{x4,y4,r,g,b,a,0,0});
    if(!m_Batching)Flush("batching_disabled");
}
void Renderer::DrawSolidEllipse(float x,float y,float rx,float ry,int segments,float r,float g,float b,float a){
    ++m_DrawRequests;const auto& points=Circle((std::max)(8,(std::min)(96,segments)));
    for(size_t i=0;i+1<points.size();++i)QueueTriangle({x,y,r,g,b,a,0,0},{x+points[i].x*rx,y+points[i].y*ry,r,g,b,a,0,0},
        {x+points[i+1].x*rx,y+points[i+1].y*ry,r,g,b,a,0,0});
    if(!m_Batching)Flush("batching_disabled");
}
void Renderer::DrawGlow(float x,float y,float radius,float red,float green,float blue,float strength){
    SetMaterial(0);
    auto vertex=[&](int ring,float angle){float t=ring/8.f;
        float alpha=strength*(std::exp(-t*t*5.f)-std::exp(-5.f));
        return BatchVertex{x+std::cos(angle)*radius*t,y+std::sin(angle)*radius*t*.65f,red,green,blue,alpha,0,0};};
    for(int ring=0;ring<8;++ring)for(int i=0;i<32;++i){float a=i*6.2831853f/32,b=(i+1)*6.2831853f/32;
        auto p=vertex(ring,a),q=vertex(ring,b),u=vertex(ring+1,b),v=vertex(ring+1,a);QueueTriangle(p,q,u);QueueTriangle(p,u,v);}
}
void Renderer::DrawLitEllipse(float x,float y,float rx,float ry,float r,float g,float b,float a){
    ++m_DrawRequests;
    auto vertex=[&](float radius,float angle){
        float nx=radius*std::cos(angle),ny=radius*std::sin(angle),nz=std::sqrt(std::max(0.f,1-radius*radius));
        float light=.57f+.65f*std::max(0.f,-nx*.48f+ny*.55f+nz*.68f);
        return BatchVertex{x+nx*rx,y+ny*ry,r*light,g*light,b*light,a,0,0};
    };
    for(int ring=0;ring<4;++ring)for(int i=0;i<24;++i){
        float a=i*6.2831853f/24,b=(i+1)*6.2831853f/24;
        auto p=vertex(ring/4.f,a),q=vertex(ring/4.f,b),u=vertex((ring+1)/4.f,b),v=vertex((ring+1)/4.f,a);
        QueueTriangle(p,q,u);QueueTriangle(p,u,v);
    }
    if(!m_Batching)Flush("lit_ellipse");
}
void Renderer::DrawText(float x,float y,const wchar_t* text,float r,float g,float b,float a,float scale){
    PERF_SCOPE("text.layout_queue");if(!text||!EnsureTextFont())return;float start=x;
    for(auto c=text;*c;++c){if(*c==L'\n'){x=start;y-=42*scale;continue;}const auto& glyph=GetTextGlyph(*c);
        if(glyph.texture){++m_DrawRequests;float left=x+glyph.left*.64f*scale,bottom=y+(glyph.top-glyph.height)*.64f*scale;
            float right=left+glyph.width*.64f*scale,top=bottom+glyph.height*.64f*scale;
            QueueTriangle({left,bottom,r,g,b,a,glyph.u0,glyph.v1},{right,bottom,r,g,b,a,glyph.u1,glyph.v1},{right,top,r,g,b,a,glyph.u1,glyph.v0},glyph.texture);
            QueueTriangle({left,bottom,r,g,b,a,glyph.u0,glyph.v1},{right,top,r,g,b,a,glyph.u1,glyph.v0},{left,top,r,g,b,a,glyph.u0,glyph.v0},glyph.texture);
            if(!m_Batching)Flush("batching_disabled");}
        x+=glyph.advance*.64f*scale;
    }
}
void Renderer::DrawStaticGeometry(const std::string& key,float x,float y,const std::function<void()>& build){
    PERF_SCOPE("cache.static_geometry");
    if(!m_StaticCaching){Flush("uncached_geometry_begin");auto old=m_PrimitiveOffset;m_PrimitiveOffset={x,y};
        try{build();Flush("uncached_geometry_end");}catch(...){m_PrimitiveOffset=old;throw;}m_PrimitiveOffset=old;return;}
    auto found=m_StaticGeometry.find(key);
    if(found==m_StaticGeometry.end()){
        Flush("static_capture_begin");auto& parts=m_StaticGeometry[key];m_Capture=&parts;
        try{build();Flush("static_capture_end");}catch(...){m_Capture=nullptr;m_Batch.clear();
            for(auto& part:parts)glDeleteBuffers(1,&part.buffer);m_StaticGeometry.erase(key);throw;}
        m_Capture=nullptr;found=m_StaticGeometry.find(key);Performance::Profiler::Get().Count("cache.static_misses");
    }else Performance::Profiler::Get().Count("cache.static_hits");
    for(const auto& part:found->second)DrawCachedModel(part.buffer,part.count,x,y,1,0,part.material);
}
void Renderer::ClearStaticGeometry(){
    Flush("static_cache_clear");for(auto& item:m_StaticGeometry)for(auto& part:item.second)glDeleteBuffers(1,&part.buffer);m_StaticGeometry.clear();
}
void Renderer::PollGpu(){
    PERF_SCOPE("profiling.gpu_poll");
    for(auto& frame:m_GpuFrames)if(frame.pending){
        GLint available=0;glGetQueryObjectiv(frame.query[5],GL_QUERY_RESULT_AVAILABLE,&available);if(!available)continue;
        GLuint64 times[6];for(int i=0;i<6;++i)glGetQueryObjectui64v(frame.query[i],GL_QUERY_RESULT,&times[i]);
        const char* names[]={"world","postprocess","ui"};
        for(int i=0;i<3;++i)Performance::Profiler::Get().Gpu(frame.frame,names[i],double(times[2*i+1]-times[2*i])/1000000.0);
        frame.pending=false;
    }
}
