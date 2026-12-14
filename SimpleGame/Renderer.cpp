#include "stdafx.h"
#define NOMINMAX
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#pragma comment(lib,"windowscodecs.lib")
#pragma comment(lib,"ole32.lib")
#include <climits>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <vector>
#include "Renderer.h"
#include "OpenWorld.h"
#include "Story.h"
#include "ShaderSources.generated.h"

void Renderer::PushClipState() {
    Flush("pass_begin");
    ClipState state{};state.enabled=glIsEnabled(GL_SCISSOR_TEST);
    glGetIntegerv(GL_SCISSOR_BOX,state.box);glGetIntegerv(GL_VIEWPORT,state.viewport);
    m_ClipStates.push_back(state);
}
void Renderer::SetClipRect(const ActorRect* rect,int width,int height) {
    Flush("clip_change");
    if(m_ClipStates.empty())return;
    const auto& state=m_ClipStates.back();
    if(!rect){glScissor(state.box[0],state.box[1],state.box[2],state.box[3]);
        if(state.enabled)glEnable(GL_SCISSOR_TEST);else glDisable(GL_SCISSOR_TEST);return;}
    // Coordinates are centered logical pixels. The viewport may be an offscreen
    // target with a different resolution, not necessarily the window framebuffer.
    float sx=float(state.viewport[2])/float(std::max(1,width));
    float sy=float(state.viewport[3])/float(std::max(1,height));
    int left=state.viewport[0]+int(std::floor((rect->left+width*.5f)*sx));
    int bottom=state.viewport[1]+int(std::floor((rect->bottom+height*.5f)*sy));
    int right=state.viewport[0]+int(std::ceil((rect->right+width*.5f)*sx));
    int top=state.viewport[1]+int(std::ceil((rect->top+height*.5f)*sy));
    left=std::max(left,state.viewport[0]);bottom=std::max(bottom,state.viewport[1]);
    right=std::min(right,state.viewport[0]+state.viewport[2]);top=std::min(top,state.viewport[1]+state.viewport[3]);
    if(state.enabled){left=std::max(left,state.box[0]);bottom=std::max(bottom,state.box[1]);
        right=std::min(right,state.box[0]+state.box[2]);top=std::min(top,state.box[1]+state.box[3]);}
    glEnable(GL_SCISSOR_TEST);glScissor(left,bottom,std::max(0,right-left),std::max(0,top-bottom));
}
void Renderer::PopClipState() {
    Flush("pass_end");
    if(m_ClipStates.empty())return;const auto state=m_ClipStates.back();m_ClipStates.pop_back();
    glScissor(state.box[0],state.box[1],state.box[2],state.box[3]);
    if(state.enabled)glEnable(GL_SCISSOR_TEST);else glDisable(GL_SCISSOR_TEST);
}

Renderer::Renderer(int windowSizeX, int windowSizeY)
{
	Initialize(windowSizeX, windowSizeY);
}

Renderer::~Renderer()
{
    DestroyCharacters();
    Flush("shutdown");ClearStaticGeometry();
    glDeleteTextures(UiImageCount,m_UiImages);
    for(auto& atlas:m_Atlases)glDeleteTextures(1,&atlas.texture);
    for(auto& frame:m_GpuFrames)if(frame.query[0])glDeleteQueries(6,frame.query);
    if(m_BatchVao)glDeleteVertexArrays(1,&m_BatchVao);
    if(m_ModelVao)glDeleteVertexArrays(1,&m_ModelVao);
    if(m_InstanceBuffer)glDeleteBuffers(1,&m_InstanceBuffer);
    if(m_ShadowMesh)glDeleteBuffers(1,&m_ShadowMesh);
    m_TextGlyphs.clear();
    if(m_TextShader) glDeleteProgram(m_TextShader);

	if (m_TextFont != NULL)
	{
		DeleteObject((HFONT)m_TextFont);
		m_TextFont = NULL;
	}

	if (m_VBORect > 0)
	{
		glDeleteBuffers(1, &m_VBORect);
	}
	if (m_VBOTriangle > 0)
	{
		glDeleteBuffers(1, &m_VBOTriangle);
	}
	if (m_VBOFullscreen > 0)
	{
		glDeleteBuffers(1, &m_VBOFullscreen);
	}
	if (m_SolidRectShader > 0)
	{
		glDeleteProgram(m_SolidRectShader);
	}
	if (m_PostProcessShader > 0)
	{
		glDeleteProgram(m_PostProcessShader);
	}
	DestroySceneTarget();
    if (m_LakeShader) glDeleteProgram(m_LakeShader);
}

void Renderer::Initialize(int windowSizeX, int windowSizeY)
{
    m_Batching=Performance::Environment("SG_BATCHING","1")!="0";
    m_StaticCaching=Performance::Environment("SG_STATIC_CACHE","1")!="0";
    m_LogEveryFrame=Performance::Environment("SG_LOG_EVERY_FRAME","0")=="1";
    m_Postprocess=Performance::Environment("SG_POSTPROCESS","1")!="0";
    m_Atmosphere=Performance::Environment("SG_ATMOSPHERE","1")!="0";
    m_Vsync=Performance::Environment("SG_VSYNC","1")=="0"?0:1;
	SetWindowSize(windowSizeX, windowSizeY);

	m_SolidRectShader = CompileShaders("./Shaders/SolidRect.vs", "./Shaders/SolidRect.fs");
    m_LakeShader = CompileShaders("./Shaders/SolidRect.vs", "./Shaders/Lake.fs");
    m_DrawShader = m_SolidRectShader;
    m_TextShader = CompileShaders("./Shaders/SolidRect.vs", "./Shaders/Text.fs");
    glVertexAttrib1f(1,1.f);
	m_PostProcessShader = CompileShaders("./Shaders/PostProcess.vs", "./Shaders/PostProcess.fs");
	CreateVertexBufferObjects();
	CreateSceneTarget();
    const bool charactersReady=InitializeCharacters();
    const bool uiReady=InitializeUiImages();
    const char* required[] = {"u_Color","u_Origin","u_Time","u_Material","u_RenderScale","u_Model","u_ModelScale","u_Flame"};
    if(m_SolidRectShader) for(const char* name:required) {
        if(Uniform(m_SolidRectShader,name)<0) {
            std::cerr << "Missing material uniform: " << name << std::endl;
            glDeleteProgram(m_SolidRectShader);m_SolidRectShader=0;m_DrawShader=0;
            break;
        }
    }
    if(m_LakeShader && (Uniform(m_LakeShader,"u_GenericWater")<0 ||
        Uniform(m_LakeShader,"u_ModelScale")<0)) {
        std::cerr << "Lake shader is out of date. Copy Shaders and ShaderSources.generated.h together." << std::endl;
        glDeleteProgram(m_LakeShader);m_LakeShader=0;
    }
    if(m_SolidRectShader && glGetAttribLocation(m_SolidRectShader,"a_Tint")!=2) {
        std::cerr << "Cached-model tint attribute is missing." << std::endl;
        glDeleteProgram(m_SolidRectShader);m_SolidRectShader=0;m_DrawShader=0;
    }

	if (uiReady && charactersReady && m_SolidRectShader > 0 && m_LakeShader > 0 && m_TextShader > 0 && m_PostProcessShader > 0 && m_SceneFramebuffer > 0 && m_VBORect > 0 && m_VBOTriangle > 0 && m_VBOFullscreen > 0)
	{
		m_Initialized = true;
        Performance::Profiler::Get().Metadata({{"opengl_vendor",reinterpret_cast<const char*>(glGetString(GL_VENDOR))},
            {"opengl_renderer",reinterpret_cast<const char*>(glGetString(GL_RENDERER))},{"opengl_version",reinterpret_cast<const char*>(glGetString(GL_VERSION))},
#ifdef NDEBUG
            {"build","release"},
#else
            {"build","debug"},
#endif
            {"batching",m_Batching?"enabled":"disabled"},{"static_cache",m_StaticCaching?"enabled":"disabled"},
            {"vsync_requested",std::to_string(m_Vsync)},{"postprocess",m_Postprocess?"enabled":"disabled"}});
        using SwapInterval=BOOL(WINAPI*)(int);
        PROC swapProc=wglGetProcAddress("wglSwapIntervalEXT");
        if(reinterpret_cast<INT_PTR>(swapProc)>3)
            reinterpret_cast<SwapInterval>(swapProc)(m_Vsync);
        using GetSwapInterval=int(WINAPI*)();auto getSwap=wglGetProcAddress("wglGetSwapIntervalEXT");
        if(reinterpret_cast<INT_PTR>(getSwap)>3)Performance::Profiler::Get().Gauge("present.vsync_interval",reinterpret_cast<GetSwapInterval>(getSwap)());
    }
    else {
        if(Performance::Environment("SG_BENCHMARK_FRAMES","0")=="0")
            MessageBoxW(nullptr,L"렌더링 초기화에 실패했습니다. 콘솔의 셰이더·Assets 오류를 확인하고 Build.ps1로 다시 빌드해 주세요.",L"렌더링 오류",MB_OK|MB_ICONERROR);
    }
}

bool Renderer::IsInitialized()
{
	return m_Initialized;
}

void Renderer::DrawArraysCounted(GLenum mode, GLint first, GLsizei count)
{
    ++m_FrameDrawCalls;m_Vertices+=count;
    glDrawArrays(mode,first,count);
}

void Renderer::PrintFrameDrawCalls()
{
    Flush("frame_end");
    if(m_CurrentGpu){glQueryCounter(m_CurrentGpu->query[5],GL_TIMESTAMP);m_CurrentGpu->pending=true;m_CurrentGpu=nullptr;}
    auto& perf=Performance::Profiler::Get();
    perf.Gauge("render.draw_calls",double(m_FrameDrawCalls));perf.Gauge("render.logical_draw_requests",double(m_DrawRequests));
    perf.Gauge("render.vertices_submitted",double(m_Vertices));perf.Gauge("render.upload_bytes",double(m_UploadBytes));
    perf.Gauge("render.instance_draw_calls",double(m_InstanceDraws));perf.Gauge("render.instances",double(m_InstanceTotal));
    perf.Gauge("render.program_changes",double(m_ProgramChanges));perf.Gauge("text.glyph_cache_misses",double(m_GlyphMisses));
    perf.Gauge("text.atlas_pages",double(m_Atlases.size()));perf.Gauge("cache.static_geometry_entries",double(m_StaticGeometry.size()));
    perf.Gauge("window.width_px",m_WindowSizeX);perf.Gauge("window.height_px",m_WindowSizeY);
    size_t staticBytes=0;for(const auto& item:m_StaticGeometry)for(const auto& part:item.second)staticBytes+=size_t(part.count)*sizeof(ModelVertex);
    perf.Gauge("memory.static_geometry_gpu_bytes",double(staticBytes));perf.Gauge("memory.glyph_atlas_gpu_bytes",double(m_Atlases.size()*1024*1024));
    perf.Gauge("memory.batch_cpu_capacity_bytes",double(m_Batch.capacity()*sizeof(BatchVertex)+m_Instances.capacity()*sizeof(Instance)));
    if(perf.Detailed())for(int i=0;i<16;++i){auto error=glGetError();if(error==GL_NO_ERROR)break;perf.Count("opengl.error."+std::to_string(error));}
    if(m_LogEveryFrame){std::cout<<"[Frame "<<m_FrameNumber<<"] draw calls: "<<m_FrameDrawCalls<<" | FPS: ";
        if(m_FrameNumber<2)std::cout<<"N/A";else std::cout<<std::round(m_FrameFps*10)/10;std::cout<<'\n';}
}

void Renderer::BeginFrame()
{
    // Start-to-start time includes presentation, console output, and frame pacing.
    const auto now=std::chrono::steady_clock::now();
    if(m_FrameNumber>0){
        const double seconds=std::chrono::duration<double>(now-m_PreviousFrameStart).count();
        m_FrameFps=seconds>0?1.0/seconds:0.0;
    }
    m_PreviousFrameStart=now;
    Flush("frame_begin");
    m_FrameDrawCalls=m_DrawRequests=m_UploadBytes=m_Vertices=m_InstanceDraws=m_InstanceTotal=m_ProgramChanges=m_GlyphMisses=0;
    PollGpu();
    ++m_FrameNumber;
    if(Performance::Profiler::Get().SampleFrame()){
        auto& frame=m_GpuFrames[m_FrameNumber%8];
        if(!frame.pending){if(!frame.query[0])glGenQueries(6,frame.query);frame.frame=Performance::Profiler::Get().Frame();m_CurrentGpu=&frame;glQueryCounter(frame.query[0],GL_TIMESTAMP);}
        else Performance::Profiler::Get().Count("profiling.gpu_samples_skipped");
    }
	if (m_SceneFramebuffer > 0)
	{
		glBindFramebuffer(GL_FRAMEBUFFER, m_SceneFramebuffer);
	}
	else
	{
		glBindFramebuffer(GL_FRAMEBUFFER, 0);
	}

	glViewport(0, 0, m_WindowSizeX*m_RenderScale, m_WindowSizeY*m_RenderScale);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void Renderer::SetMaterial(int material)
{
    if(m_Material!=material)Flush("material_change");
    m_Material=material;
    m_DrawShader=(material==3||material==8)?m_LakeShader:m_SolidRectShader;
}

void Renderer::SetWorld(float cameraX, float cameraY, float time)
{
    Flush("world_change");
    m_CameraX=cameraX;m_CameraY=cameraY;
    GLuint programs[] = {m_SolidRectShader, m_LakeShader};
    for (GLuint program : programs) if (program) {
        UseProgram(program);
        glUniform2f(Uniform(program,"u_Origin"),cameraX-m_WindowSizeX*.5f/m_Zoom,cameraY-m_WindowSizeY*.5f/m_Zoom);
        glUniform1f(Uniform(program,"u_Time"),time);
        glUniform1f(Uniform(program,"u_RenderScale"),(float)m_RenderScale*m_Zoom);
        auto lake=OpenWorld::VillageWorldPoint({27,24});
        glUniform4f(Uniform(program,"u_Lake"),lake.x,lake.y,5.8f*OpenWorld::VillageScale,4.5f*OpenWorld::VillageScale);
    }
}

void Renderer::DrawFlame(float x,float y,float size)
{
    Flush("flame_uniform");
    SetMaterial(7);UseProgram(m_DrawShader);
    glUniform4f(Uniform(m_DrawShader,"u_Flame"),
        (x*m_Zoom+m_WindowSizeX*.5f)*m_RenderScale,(y*m_Zoom+m_WindowSizeY*.5f)*m_RenderScale,size*m_RenderScale*m_Zoom,size*2*m_RenderScale*m_Zoom);
    DrawSolidQuad(x-size,y,x+size,y,x+size,y+size*2,x-size,y+size*2,1,1,1,1);
    SetMaterial(0);
}

void Renderer::EndFrame(float timeSeconds)
{
    PERF_SCOPE("render.postprocess.submit");Flush("postprocess");
    if(m_CurrentGpu){glQueryCounter(m_CurrentGpu->query[1],GL_TIMESTAMP);glQueryCounter(m_CurrentGpu->query[2],GL_TIMESTAMP);}
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glViewport(0, 0, m_WindowSizeX, m_WindowSizeY);

	if (m_SceneTexture == 0 || m_PostProcessShader == 0 || m_VBOFullscreen == 0)
	{
		return;
	}

	glDisable(GL_BLEND);
	glClear(GL_COLOR_BUFFER_BIT);
	UseProgram(m_PostProcessShader);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, m_SceneTexture);
	glUniform1i(Uniform(m_PostProcessShader, "u_Scene"), 0);
	glUniform1f(Uniform(m_PostProcessShader, "u_Time"), timeSeconds);
    glUniform1i(Uniform(m_PostProcessShader,"u_Ending"),OpenWorld::InMayorHouse()?-1:Story::Get().World().mood);
    glUniform1i(Uniform(m_PostProcessShader,"u_Enabled"),m_Postprocess?1:0);
	glUniform1i(Uniform(m_PostProcessShader,"u_Atmosphere"),m_Atmosphere&&!OpenWorld::InMayorHouse()?1:0);
	glUniform2f(Uniform(m_PostProcessShader,"u_Camera"),m_CameraX,m_CameraY);
	glUniform2f(Uniform(m_PostProcessShader,"u_Viewport"),(float)m_WindowSizeX/m_Zoom,(float)m_WindowSizeY/m_Zoom);
	glUniform2f(Uniform(m_PostProcessShader, "u_Resolution"), (float)m_WindowSizeX*m_RenderScale, (float)m_WindowSizeY*m_RenderScale);

	int attribPosition = glGetAttribLocation(m_PostProcessShader, "a_Position");
	glEnableVertexAttribArray(attribPosition);
	glBindBuffer(GL_ARRAY_BUFFER, m_VBOFullscreen);
	glVertexAttribPointer(attribPosition, 3, GL_FLOAT, GL_FALSE, sizeof(float) * 3, 0);
	DrawArraysCounted(GL_TRIANGLES, 0, 6);
	glDisableVertexAttribArray(attribPosition);

	glBindTexture(GL_TEXTURE_2D, 0);
	UseProgram(0);
    if(m_CurrentGpu){glQueryCounter(m_CurrentGpu->query[3],GL_TIMESTAMP);glQueryCounter(m_CurrentGpu->query[4],GL_TIMESTAMP);}
	glEnable(GL_BLEND);
}

void Renderer::SetWindowSize(int windowSizeX, int windowSizeY)
{
    PERF_SCOPE("window.resize");
    Flush("resize");
	if (windowSizeX <= 0)
	{
		windowSizeX = 1;
	}
	if (windowSizeY <= 0)
	{
		windowSizeY = 1;
	}

	m_WindowSizeX = windowSizeX;
	m_WindowSizeY = windowSizeY;
	glViewport(0, 0, windowSizeX, windowSizeY);
	if (m_SceneFramebuffer > 0)
	{
		CreateSceneTarget();
	}
}

void Renderer::CreateVertexBufferObjects()
{
	float rect[] =
	{
		-1.f / m_WindowSizeX, -1.f / m_WindowSizeY, 0.f,
		-1.f / m_WindowSizeX,  1.f / m_WindowSizeY, 0.f,
		 1.f / m_WindowSizeX,  1.f / m_WindowSizeY, 0.f,

		-1.f / m_WindowSizeX, -1.f / m_WindowSizeY, 0.f,
		 1.f / m_WindowSizeX,  1.f / m_WindowSizeY, 0.f,
		 1.f / m_WindowSizeX, -1.f / m_WindowSizeY, 0.f,
	};

	glGenBuffers(1, &m_VBORect);
	glBindBuffer(GL_ARRAY_BUFFER, m_VBORect);
	glBufferData(GL_ARRAY_BUFFER, sizeof(rect), rect, GL_STATIC_DRAW);

	glGenBuffers(1, &m_VBOTriangle);
	glBindBuffer(GL_ARRAY_BUFFER, m_VBOTriangle);
	glBufferData(GL_ARRAY_BUFFER, sizeof(float) * 9, NULL, GL_DYNAMIC_DRAW);

	float fullscreen[] =
	{
		-1.f, -1.f, 0.f,
		 1.f, -1.f, 0.f,
		 1.f,  1.f, 0.f,
		-1.f, -1.f, 0.f,
		 1.f,  1.f, 0.f,
		-1.f,  1.f, 0.f
	};
	glGenBuffers(1, &m_VBOFullscreen);
	glBindBuffer(GL_ARRAY_BUFFER, m_VBOFullscreen);
	glBufferData(GL_ARRAY_BUFFER, sizeof(fullscreen), fullscreen, GL_STATIC_DRAW);
}

void Renderer::CreateSceneTarget()
{
    PERF_SCOPE("render.framebuffer_allocate");
	DestroySceneTarget();

	if (m_PostProcessShader == 0 || m_WindowSizeX == 0 || m_WindowSizeY == 0)
	{
		return;
	}

	glGenTextures(1, &m_SceneTexture);
    GLint maxTextureSize=0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE,&maxTextureSize);
    // Native resolution plus edge antialiasing is the default, including maximized windows.
    // Supersampling remains available explicitly for screenshots.
    m_RenderScale=Performance::Environment("SG_QUALITY","standard")=="high"?2:1;
    Performance::Profiler::Get().Gauge("render.resolution_scale",m_RenderScale);
    if(m_WindowSizeX*m_RenderScale>unsigned(maxTextureSize)||m_WindowSizeY*m_RenderScale>unsigned(maxTextureSize))m_RenderScale=1;
	glBindTexture(GL_TEXTURE_2D, m_SceneTexture);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, m_WindowSizeX*m_RenderScale, m_WindowSizeY*m_RenderScale, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);

	glGenFramebuffers(1, &m_SceneFramebuffer);
	glBindFramebuffer(GL_FRAMEBUFFER, m_SceneFramebuffer);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_SceneTexture, 0);
    glGenRenderbuffers(1,&m_SceneDepth);glBindRenderbuffer(GL_RENDERBUFFER,m_SceneDepth);
    glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT24,m_WindowSizeX*m_RenderScale,m_WindowSizeY*m_RenderScale);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,m_SceneDepth);
	glDrawBuffer(GL_COLOR_ATTACHMENT0);

	if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
	{
		std::cout << "장면 프레임버퍼를 만들 수 없습니다. 기본 화면으로 계속합니다.\n";
		DestroySceneTarget();
        m_RenderScale=1;
	}

	glBindTexture(GL_TEXTURE_2D, 0);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Renderer::DestroySceneTarget()
{
    if(m_SceneDepth){glDeleteRenderbuffers(1,&m_SceneDepth);m_SceneDepth=0;}
	if (m_SceneFramebuffer > 0)
	{
		glDeleteFramebuffers(1, &m_SceneFramebuffer);
		m_SceneFramebuffer = 0;
	}
	if (m_SceneTexture > 0)
	{
		glDeleteTextures(1, &m_SceneTexture);
		m_SceneTexture = 0;
	}
}

bool Renderer::AddShader(GLuint program, const char* source, GLenum type)
{
    GLuint shader=glCreateShader(type);
    if(!shader) return false;
    glShaderSource(shader,1,&source,nullptr);
    glCompileShader(shader);
    GLint success=0;
    glGetShaderiv(shader,GL_COMPILE_STATUS,&success);
    if(!success) {
        char log[8192]={};
        glGetShaderInfoLog(shader,sizeof(log),nullptr,log);
        std::cerr << "Shader compile failed: " << log << std::endl;
        glDeleteShader(shader);
        return false;
    }
    glAttachShader(program,shader);
    glDeleteShader(shader);
    return true;
}

bool Renderer::ReadFile(const char* filename, std::string* target)
{
    // Linked with Renderer.cpp itself; no resource compiler or runtime path lookup.
    for(const auto& shader : ShaderSources::entries) {
        if(std::strcmp(filename,shader.path)==0) {
            target->assign(shader.source);
            std::cout << "Compiled-in shader: " << filename << " (" << target->size() << " bytes)" << std::endl;
            return true;
        }
    }
    std::cerr << "Unknown compiled-in shader: " << filename << std::endl;
    return false;
}

GLuint Renderer::CompileShaders(const char* vertexFile, const char* fragmentFile)
{
    std::string vertex,fragment;
    if(!ReadFile(vertexFile,&vertex)||!ReadFile(fragmentFile,&fragment)) return 0;
    GLuint program=glCreateProgram();
    if(!program) return 0;
    if(!AddShader(program,vertex.c_str(),GL_VERTEX_SHADER)||!AddShader(program,fragment.c_str(),GL_FRAGMENT_SHADER)) {
        glDeleteProgram(program);
        return 0;
    }
    glLinkProgram(program);
    GLint success=0;
    glGetProgramiv(program,GL_LINK_STATUS,&success);
    if(!success) {
        char log[8192]={};
        glGetProgramInfoLog(program,sizeof(log),nullptr,log);
        std::cerr << fragmentFile << ": " << log << std::endl;
        glDeleteProgram(program);
        return 0;
    }
    return program;
}

bool Renderer::InitializeUiImages()
{
    using Microsoft::WRL::ComPtr;
    const HRESULT apartment=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    if(FAILED(apartment)&&apartment!=RPC_E_CHANGED_MODE)return false;
    bool ready=true;
    { // Release WIC objects before balancing COM initialization.
        ComPtr<IWICImagingFactory> factory;
        ready=SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(factory.GetAddressOf())));
        wchar_t executable[32768]{};GetModuleFileNameW(nullptr,executable,32768);
        std::wstring folder=executable;folder.resize(folder.find_last_of(L"\\/"));
        const wchar_t* names[]={L"moonlit-village-logo-v1.png",L"moonlit-menu-buttons-v1.png",L"moonlit-menu-help-v1.png",
            L"moonlit-panel-v1.png",L"moonlit-icons-v1.png",L"moonlit-widgets-v1.png",L"moonlit-titles-v1.png"};
        for(int i=0;ready&&i<UiImageCount;++i){
            ComPtr<IWICBitmapDecoder> decoder;ComPtr<IWICBitmapFrameDecode> frame;ComPtr<IWICFormatConverter> converter;
            const auto path=folder+L"/Assets/UI/"+names[i];UINT width=0,height=0;
            ready=SUCCEEDED(factory->CreateDecoderFromFilename(path.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnLoad,&decoder))
                &&SUCCEEDED(decoder->GetFrame(0,&frame))&&SUCCEEDED(frame->GetSize(&width,&height))
                &&width>0&&height>0&&width<=4096&&height<=4096
                &&SUCCEEDED(factory->CreateFormatConverter(&converter))
                &&SUCCEEDED(converter->Initialize(frame.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));
            if(!ready){std::wcerr<<L"Cannot decode menu artwork: "<<path<<L"\n";break;}
            std::vector<unsigned char> rgba(size_t(width)*height*4);
            ready=SUCCEEDED(converter->CopyPixels(nullptr,width*4,UINT(rgba.size()),rgba.data()));
            if(!ready)break;
            glGenTextures(1,&m_UiImages[i]);glBindTexture(GL_TEXTURE_2D,m_UiImages[i]);
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,width,height,0,GL_RGBA,GL_UNSIGNED_BYTE,rgba.data());
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            glGenerateMipmap(GL_TEXTURE_2D);m_UploadBytes+=rgba.size();
        }
    }
    if(SUCCEEDED(apartment))CoUninitialize();
    if(ready)std::cout<<"MENU_ARTWORK_READY: seven RGBA images decoded and cached\n";
    return ready;
}

void Renderer::DrawUiImage(UiImage image,float x,float y,float width,float height,float v0,float v1,float tint)
{DrawUiRegion(image,x,y,width,height,0,v0,1,v1,tint);}

void Renderer::DrawUiRegion(UiImage image,float x,float y,float width,float height,float u0,float v0,float u1,float v1,float tint,float alpha)
{
    if(image<0||image>=UiImageCount||!m_UiImages[image]||width<=0||height<=0)return;
    const auto texture=m_UiImages[image];++m_DrawRequests;
    QueueTriangle({x,y,tint,tint,tint,alpha,u0,v1},{x+width,y,tint,tint,tint,alpha,u1,v1},{x+width,y+height,tint,tint,tint,alpha,u1,v0},texture);
    QueueTriangle({x,y,tint,tint,tint,alpha,u0,v1},{x+width,y+height,tint,tint,tint,alpha,u1,v0},{x,y+height,tint,tint,tint,alpha,u0,v0},texture);
    if(!m_Batching)Flush("image_batching_disabled");
}

void Renderer::DrawUiPatch(UiImage image,float x,float y,float width,float height,float border,float u0,float v0,float u1,float v1,float tint)
{
    const float edge=std::min(border,std::min(width,height)*.49f),du=(u1-u0)*.20f,dv=(v1-v0)*.20f;
    const float xs[]={x,x+edge,x+width-edge,x+width},ys[]={y,y+edge,y+height-edge,y+height};
    const float us[]={u0,u0+du,u1-du,u1},vs[]={v1,v1-dv,v0+dv,v0};
    for(int row=0;row<3;++row)for(int col=0;col<3;++col)
        DrawUiRegion(image,xs[col],ys[row],xs[col+1]-xs[col],ys[row+1]-ys[row],us[col],vs[row+1],us[col+1],vs[row],tint);
}

bool Renderer::EnsureTextFont()
{
	if (m_TextFont != NULL)
	{
		return true;
	}

	HDC deviceContext = wglGetCurrentDC();
	if (deviceContext == NULL)
	{
		return false;
	}

	HFONT font = CreateFontW(
		-50,
		0,
		0,
		0,
		FW_BOLD,
		FALSE,
		FALSE,
		FALSE,
		HANGEUL_CHARSET,
		OUT_TT_PRECIS,
		CLIP_DEFAULT_PRECIS,
		ANTIALIASED_QUALITY,
		DEFAULT_PITCH | FF_ROMAN,
		L"Batang");

	if (font == NULL)
	{
		return false;
	}

	m_TextFont = font;
	return true;
}

const Renderer::Glyph& Renderer::GetTextGlyph(wchar_t character)
{
    auto found=m_TextGlyphs.find(character);
    if(found!=m_TextGlyphs.end()) return found->second;
    PERF_SCOPE("text.glyph_rasterize_upload");++m_GlyphMisses;
    Glyph glyph;
    if(!EnsureTextFont()) return m_TextGlyphs.emplace(character,glyph).first->second;
    HDC dc=CreateCompatibleDC(nullptr);
    if(!dc) return m_TextGlyphs.emplace(character,glyph).first->second;
    HGDIOBJ previous=SelectObject(dc,(HFONT)m_TextFont);
    MAT2 transform={};
    transform.eM11.value=transform.eM22.value=1;
    GLYPHMETRICS metrics={};
    DWORD size=GetGlyphOutlineW(dc,character,GGO_GRAY8_BITMAP,&metrics,0,nullptr,&transform);
    if(size!=GDI_ERROR) {
        glyph.width=metrics.gmBlackBoxX; glyph.height=metrics.gmBlackBoxY;
        glyph.left=metrics.gmptGlyphOrigin.x; glyph.top=metrics.gmptGlyphOrigin.y;
        glyph.advance=metrics.gmCellIncX;
        if(size && glyph.width && glyph.height) {
            std::vector<unsigned char> bitmap(size);
            if(GetGlyphOutlineW(dc,character,GGO_GRAY8_BITMAP,&metrics,size,bitmap.data(),&transform)!=GDI_ERROR) {
                const int pitch=(glyph.width+3)&~3;
                std::vector<unsigned char> coverage(glyph.width*glyph.height);
                for(int y=0;y<glyph.height;++y) for(int x=0;x<glyph.width;++x)
                    coverage[y*glyph.width+x]=(unsigned char)(bitmap[y*pitch+x]*255/64);
                const int atlasSize=1024;
                if(m_Atlases.empty()||m_Atlases.back().y+glyph.height+2>atlasSize){
                    Atlas atlas;glGenTextures(1,&atlas.texture);glBindTexture(GL_TEXTURE_2D,atlas.texture);
                    std::vector<unsigned char> empty(atlasSize*atlasSize,0);
                    glTexImage2D(GL_TEXTURE_2D,0,GL_R8,atlasSize,atlasSize,0,GL_RED,GL_UNSIGNED_BYTE,empty.data());
                    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
                    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
                    m_Atlases.push_back(atlas);m_UploadBytes+=empty.size();
                }
                if(m_Atlases.back().x+glyph.width+1>atlasSize){auto& page=m_Atlases.back();page.x=1;page.y+=page.row+2;page.row=0;}
                if(m_Atlases.back().y+glyph.height+1>atlasSize){
                    // Retry on a fresh page without dropping the glyph.
                    Atlas atlas;glGenTextures(1,&atlas.texture);glBindTexture(GL_TEXTURE_2D,atlas.texture);
                    std::vector<unsigned char> empty(atlasSize*atlasSize,0);
                    glTexImage2D(GL_TEXTURE_2D,0,GL_R8,atlasSize,atlasSize,0,GL_RED,GL_UNSIGNED_BYTE,empty.data());
                    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
                    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
                    m_Atlases.push_back(atlas);m_UploadBytes+=empty.size();
                }
                auto& page=m_Atlases.back();glyph.texture=page.texture;
                glyph.u0=float(page.x)/atlasSize;glyph.v0=float(page.y)/atlasSize;
                glyph.u1=float(page.x+glyph.width)/atlasSize;glyph.v1=float(page.y+glyph.height)/atlasSize;
                glBindTexture(GL_TEXTURE_2D,page.texture);GLint alignment=4;glGetIntegerv(GL_UNPACK_ALIGNMENT,&alignment);
                glPixelStorei(GL_UNPACK_ALIGNMENT,1);
                glTexSubImage2D(GL_TEXTURE_2D,0,page.x,page.y,glyph.width,glyph.height,GL_RED,GL_UNSIGNED_BYTE,coverage.data());
                glPixelStorei(GL_UNPACK_ALIGNMENT,alignment);m_UploadBytes+=coverage.size();
                page.x+=glyph.width+2;page.row=(std::max)(page.row,glyph.height);
            }
        }
    }
    else {
        SIZE extent={};
        GetTextExtentPoint32W(dc,&character,1,&extent);
        glyph.advance=extent.cx;
        std::cerr << "Glyph rasterization failed: " << (unsigned)character << std::endl;
    }
    SelectObject(dc,previous);
    DeleteDC(dc);
    return m_TextGlyphs.emplace(character,glyph).first->second;
}

float Renderer::TextAdvance(wchar_t character)
{
    return GetTextGlyph(character).advance*.64f;
}

void Renderer::GetGLPosition(float x, float y, float *newX, float *newY)
{
	*newX = x * 2.f / m_WindowSizeX;
	*newY = y * 2.f / m_WindowSizeY;
}

GLint Renderer::Uniform(GLuint program,const char* name)
{
    auto& uniforms=m_Uniforms[program];
    auto found=uniforms.find(name);
    if(found!=uniforms.end())return found->second;
    GLint location=glGetUniformLocation(program,name);
    uniforms.emplace(name,location);
    return location;
}
