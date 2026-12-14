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
    static constexpr int NameStoneFirst=44,NameStoneCount=3,VillageBell=47;
    void PushClipState() override;
    void SetClipRect(const ActorRect* rect,int width,int height) override;
    void PopClipState() override;
	struct ModelVertex { float x, y, r, g, b, a; };
	void DrawCachedModel(GLuint buffer, int vertexCount, float x, float y, float scale=1.f, float flash=0.f, int material=0);
	void DrawFlame(float x, float y, float size);
    // Real 3D meshes composited in the world's existing painter order.
    void DrawCharacter(int kind,float x,float y,float scale=1.f,float yaw=0.f,float walk=0.f,float moving=0.f,float flash=0.f,bool studio=false,int variant=-1,int part=0);
    void DrawHouse(float x,float y,float scale=2.45f,int style=0,float yaw=-.78539816f);
    void DrawEnvironment(int asset,float x,float y,float scale=1.f,float yaw=-.78539816f,bool quiet=false);
    void DrawEnvironmentGround(int asset,float x,float y,float scale=1.f,float yaw=-.78539816f);
    void DrawVillager(int id,float x,float y,float scale,float yaw,float walk,float moving);
    void DrawCreature(int species,float x,float y,float scale,float yaw,float walk,float moving,float flash=0);
    ActorRect EnvironmentFootprint(int asset,float scale,float yaw) const;
    ActorRect EnvironmentScreenBounds(int asset,float scale,float yaw) const;
    static ActorPoint EnvironmentOffset(ActorPoint local,float scale,float yaw);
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
    std::uint64_t FrameNumber() const { return m_FrameNumber; }
	void SetMaterial(int material);
    float TextAdvance(wchar_t character);
	void DrawShadow(float x, float y, float radius, float length);
	void SetZoom(float zoom){Flush("zoom_change");m_Zoom=zoom;}
    void SetWorld(float cameraX, float cameraY, float time);
	void SetWindowSize(int windowSizeX, int windowSizeY);
	void DrawSolidRect(float x, float y, float z, float size, float r, float g, float b, float a);
	void DrawSolidTriangle(float x1, float y1, float x2, float y2, float x3, float y3, float r, float g, float b, float a);
	void DrawSolidQuad(float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4, float r, float g, float b, float a);
	void DrawSolidEllipse(float x, float y, float radiusX, float radiusY, int segments, float r, float g, float b, float a);
    void DrawGlow(float x,float y,float radius,float r,float g,float b,float strength=.2f);
    void DrawLitEllipse(float x,float y,float rx,float ry,float r,float g,float b,float a);
	void DrawText(float x, float y, const wchar_t* text, float r, float g, float b, float a, float scale=1.f);
    enum UiImage { TitleLogo, MenuButtons, TitleHelp, UiPanel, UiIcons, UiWidgets, UiTitles, UiImageCount };
    void DrawUiImage(UiImage image,float x,float y,float width,float height,float v0=0,float v1=1,float tint=1);
    void DrawUiRegion(UiImage image,float x,float y,float width,float height,float u0,float v0,float u1,float v1,float tint=1,float alpha=1);
    void DrawUiPatch(UiImage image,float x,float y,float width,float height,float border,float u0=0,float v0=0,float u1=1,float v1=1,float tint=1);

private:
    GLuint m_UiImages[UiImageCount]{};
    bool InitializeUiImages();
    struct CharacterMesh {
        GLuint vao=0,vbo=0,ibo=0,paint=0,shadow[8]{};
        int indices=0,groundIndices=0,quietIndices=0;
        float shoulder=1.36f,hip=.80f;
        float shadowYaw[8]{1000.f,1000.f,1000.f,1000.f,1000.f,1000.f,1000.f,1000.f};
        float minX=0,minY=0,minZ=0,maxX=0,maxY=0,maxZ=0;
    };
    static constexpr int EnvironmentCount=48,NpcCount=19,CreatureCount=7;
    static constexpr int ActorCount=5+EnvironmentCount+NpcCount+CreatureCount;
    CharacterMesh m_Characters[ActorCount];
    std::vector<GLuint> m_VillagerPaints;
    GLuint m_CharacterShader=0,m_CharacterShadowFbo=0,m_CharacterShadowDepth=0,m_SceneDepth=0;
    bool InitializeCharacters();
    void DestroyCharacters();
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
    float m_Zoom=1.f;
    float m_CameraX=0,m_CameraY=0;
    bool m_Atmosphere=true;
    int m_RenderScale = 1;
	void* m_TextFont = NULL;
    std::map<wchar_t, Glyph> m_TextGlyphs;
	std::map<GLuint,std::map<std::string,GLint>> m_Uniforms;
};

