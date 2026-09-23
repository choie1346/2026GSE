#pragma once

#include <string>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <vector>
#include <chrono>
#include "Actor.h"
#include "Profiler.h"

#include "Dependencies\glew.h"

// Windows maps DrawText to DrawTextW; keep the C++ member name identical in every translation unit.
#ifdef DrawText
#undef DrawText
#endif

class Renderer : public ActorClipTarget
{
public:
    void PushClipState() override;
    void SetClipRect(const ActorRect* rect,int width,int height) override;
    void PopClipState() override;
	struct ModelVertex { float x, y, r, g, b, a; };
	void DrawCachedModel(GLuint buffer, int vertexCount, float x, float y, float scale=1.f, float flash=0.f, int material=0);
	void DrawFlame(float x, float y, float size);
	Renderer(int windowSizeX, int windowSizeY);
	~Renderer();

	bool IsInitialized();
	void BeginFrame();
	void EndFrame(float timeSeconds);
    // Report after overlays/UI: EndFrame only finishes the postprocess pass.
    void PrintFrameDrawCalls();
    void Flush(const char* reason="explicit");
    void DrawStaticGeometry(const std::string& key,float x,float y,const std::function<void()>& build);
    void ClearStaticGeometry();
    std::uint64_t FrameDrawCalls() const { return m_FrameDrawCalls; }
	void SetMaterial(int material);
    float TextAdvance(wchar_t character);
	void DrawShadow(float x, float y, float radius, float length);
	void SetWorld(float cameraX, float cameraY, float time);
	void SetWindowSize(int windowSizeX, int windowSizeY);
	void DrawSolidRect(float x, float y, float z, float size, float r, float g, float b, float a);
	void DrawSolidTriangle(float x1, float y1, float x2, float y2, float x3, float y3, float r, float g, float b, float a);
	void DrawSolidQuad(float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4, float r, float g, float b, float a);
	void DrawSolidEllipse(float x, float y, float radiusX, float radiusY, int segments, float r, float g, float b, float a);
	void DrawText(float x, float y, const wchar_t* text, float r, float g, float b, float a);

private:
    struct BatchVertex {float x,y,r,g,b,a,u,v;};
    struct Instance {float m00,m01,m10,m11,x,y,flash,pad;};
    struct StaticPart {GLuint buffer=0;int count=0,material=0;};
    struct Atlas {GLuint texture=0;int x=1,y=1,row=0;};
    struct GpuFrame {GLuint query[6]{};bool pending=false;std::uint64_t frame=0;};
    std::vector<BatchVertex> m_Batch;
    std::vector<Instance> m_Instances;
    std::map<std::string,std::vector<StaticPart>> m_StaticGeometry;
    std::vector<StaticPart>* m_Capture=nullptr;
    std::vector<Atlas> m_Atlases;
    ActorPoint m_PrimitiveOffset{};
    GpuFrame m_GpuFrames[8];GpuFrame* m_CurrentGpu=nullptr;
    GLuint m_BatchProgram=0,m_BatchTexture=0,m_InstanceMesh=0,m_ActiveProgram=0;
    GLuint m_BatchVao=0,m_ModelVao=0,m_InstanceBuffer=0,m_ShadowMesh=0;
    int m_Material=0,m_BatchMaterial=0,m_InstanceCount=0,m_InstanceMaterial=0;
    bool m_Batching=true,m_StaticCaching=true,m_LogEveryFrame=false,m_Postprocess=true;
    int m_Vsync=1;
    std::uint64_t m_DrawRequests=0,m_UploadBytes=0,m_Vertices=0,m_InstanceDraws=0,m_InstanceTotal=0,m_ProgramChanges=0,m_GlyphMisses=0;
    void UseProgram(GLuint program);
    void QueueTriangle(const BatchVertex& a,const BatchVertex& b,const BatchVertex& c,GLuint texture=0);
    void QueueInstance(GLuint mesh,int count,int material,const Instance& instance);
    void PollGpu();
    const std::vector<ActorPoint>& Circle(int segments);
    void DrawArraysCounted(GLenum mode, GLint first, GLsizei count);
    std::uint64_t m_FrameDrawCalls=0, m_FrameNumber=0;
    std::chrono::steady_clock::time_point m_PreviousFrameStart{};
    double m_FrameFps=0;
    struct ClipState {GLboolean enabled;GLint box[4];GLint viewport[4];};
    std::vector<ClipState> m_ClipStates;
	void Initialize(int windowSizeX, int windowSizeY);
	bool ReadFile(const char* filename, std::string *target);
	bool AddShader(GLuint ShaderProgram, const char* pShaderText, GLenum ShaderType);
	GLuint CompileShaders(const char* filenameVS, const char* filenameFS);
	GLint Uniform(GLuint program,const char* name);
	void CreateVertexBufferObjects();
	void CreateSceneTarget();
	void DestroySceneTarget();
	void GetGLPosition(float x, float y, float *newX, float *newY);
	bool EnsureTextFont();
    struct Glyph {
        GLuint texture=0;
        int width=0, height=0, left=0, top=0, advance=0;
        float u0=0,v0=0,u1=0,v1=0;
    };
    const Glyph& GetTextGlyph(wchar_t character);

	bool m_Initialized = false;
	
	unsigned int m_WindowSizeX = 0;
	unsigned int m_WindowSizeY = 0;

	GLuint m_VBORect = 0;
	GLuint m_VBOTriangle = 0;
	GLuint m_VBOFullscreen = 0;
	GLuint m_SolidRectShader = 0;
	GLuint m_DrawShader = 0;
	GLuint m_LakeShader = 0;
    GLuint m_TextShader = 0;
	GLuint m_PostProcessShader = 0;
	GLuint m_SceneFramebuffer = 0;
	GLuint m_SceneTexture = 0;
    int m_RenderScale = 1;
	void* m_TextFont = NULL;
    std::map<wchar_t, Glyph> m_TextGlyphs;
	std::map<GLuint,std::map<std::string,GLint>> m_Uniforms;
};

