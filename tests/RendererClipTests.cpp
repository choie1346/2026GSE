#define NOMINMAX
#include <windows.h>
#include "../SimpleGame/Renderer.h"
#include "../SimpleGame/SceneGraph.h"
#include <iostream>
#include <stdexcept>

void require(bool condition,const char* message){if(!condition)throw std::runtime_error(message);}
struct FixtureResult {std::vector<unsigned char> pixels;std::uint64_t draws;};
FixtureResult renderFixture(bool batched){
    _putenv_s("SG_BATCHING",batched?"1":"0");
    Renderer r(128,96);require(r.IsInitialized(),"fixture renderer");
    glDisable(GL_SCISSOR_TEST);glClearColor(0,0,0,1);r.BeginFrame();r.SetWorld(0,0,0);r.SetMaterial(0);
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    for(int i=0;i<100;++i){float x=-60.f+float(i%20)*5;float y=-40.f+float(i/20)*4;
        r.DrawSolidQuad(x,y,x+12,y,x+12,y+8,x,y+8,.1f,.5f,.9f,.3f);}
    for(int i=0;i<20;++i)r.DrawShadow(-40.f+i*4.f,5,4,8);
    Renderer::ModelVertex mesh[]={{0,0,1,0,0,.7f},{5,0,0,1,0,.7f},{0,5,0,0,1,.7f}};
    GLuint buffer=0;glGenBuffers(1,&buffer);glBindBuffer(GL_ARRAY_BUFFER,buffer);glBufferData(GL_ARRAY_BUFFER,sizeof(mesh),mesh,GL_STATIC_DRAW);
    for(int i=0;i<20;++i)r.DrawCachedModel(buffer,3,-45.f+i*4.f,15,1,i%2?.3f:0);
    r.PushClipState();ActorRect clip{-40,-20,40,45};r.SetClipRect(&clip,128,96);
    r.DrawText(-55,30,L"ABC ABC 가나다",1,.8f,.2f,.8f);r.PopClipState();
    r.DrawStaticGeometry("test",10,-15,[&]{r.SetMaterial(0);r.DrawSolidQuad(0,0,5,0,5,5,0,5,.8f,.2f,.1f,1);});
    r.DrawStaticGeometry("test",20,-15,[&]{throw std::runtime_error("static cache was rebuilt");});
    r.Flush("fixture_readback");
    FixtureResult result;result.pixels.resize(128*96*4);result.draws=r.FrameDrawCalls();
    glReadPixels(0,0,128,96,GL_RGBA,GL_UNSIGNED_BYTE,result.pixels.data());
    require(glGetError()==GL_NO_ERROR,"fixture OpenGL error");
    size_t textPixels=0;for(size_t i=0;i<result.pixels.size();i+=4)
        if(result.pixels[i]>100&&result.pixels[i+1]>60&&result.pixels[i+2]<70)++textPixels;
    require(textPixels>20,"glyph atlas text produced no visible pixels");
    r.EndFrame(0);r.PrintFrameDrawCalls();glDeleteBuffers(1,&buffer);return result;
}
int main(){
    const wchar_t* className=L"SceneGraphClipTest";
    WNDCLASSW wc{};wc.style=CS_OWNDC;wc.lpfnWndProc=DefWindowProcW;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=className;
    RegisterClassW(&wc);
    // No WS_VISIBLE: exercise the real driver without opening a user-facing window.
    HWND window=CreateWindowW(className,L"",WS_POPUP,0,0,128,96,nullptr,nullptr,wc.hInstance,nullptr);
    HDC dc=GetDC(window);HGLRC context=nullptr;int result=0;
    try {
        PIXELFORMATDESCRIPTOR pfd{};pfd.nSize=sizeof(pfd);pfd.nVersion=1;
        pfd.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER;pfd.iPixelType=PFD_TYPE_RGBA;pfd.cColorBits=32;
        int format=ChoosePixelFormat(dc,&pfd);require(format&&SetPixelFormat(dc,format,&pfd),"pixel format");
        context=wglCreateContext(dc);require(context&&wglMakeCurrent(dc,context),"OpenGL context");
        require(glewInit()==GLEW_OK&&GLEW_VERSION_3_3,"OpenGL 3.3 required");
        while(glGetError()!=GL_NO_ERROR){}
        {
            Renderer renderer(128,96);require(renderer.IsInitialized(),"renderer initialization");
            SceneGraph scene;auto& panel=scene.Create("Panel");panel.space=ActorSpace::Screen;panel.SetClip({-40,-30,40,30});
            auto& child=scene.Create(panel,"Child",{20,10});child.SetClip({-30,-20,40,30});child.SetBounds({-128,-96,128,96});
            child.onDraw=[](Actor&,const ActorDrawContext& c){c.renderer.DrawSolidQuad(-64,-48,64,-48,64,48,-64,48,1,0,0,1);};
            ActorDrawContext draw{renderer,{},128,96,0,&renderer};
            for(int scale=1;scale<=2;++scale){
                glDisable(GL_SCISSOR_TEST);glClearColor(0,0,0,1);renderer.BeginFrame();renderer.SetWorld(0,0,0);renderer.SetMaterial(0);
                require(renderer.FrameDrawCalls()==0,"draw counter resets each frame");
                glDisable(GL_BLEND);glViewport(0,0,128/scale,96/scale);
                glEnable(GL_SCISSOR_TEST);glScissor(0,0,128,96);
                scene.PrepareRender(draw);scene.Draw(ActorLayer::World,draw);
                require(renderer.FrameDrawCalls()==1,"world draw counted once");
                GLint box[4]{};glGetIntegerv(GL_SCISSOR_BOX,box);
                require(glIsEnabled(GL_SCISSOR_TEST)&&box[0]==0&&box[1]==0&&box[2]==128&&box[3]==96,"scissor restoration");
                unsigned char inside[4]{},outside[4]{};
                glReadPixels(64/scale,48/scale,1,1,GL_RGBA,GL_UNSIGNED_BYTE,inside);
                glReadPixels(44/scale,48/scale,1,1,GL_RGBA,GL_UNSIGNED_BYTE,outside);
                require(inside[0]>200&&inside[1]<20,"inside nested clip should be red");
                require(outside[0]<20&&outside[1]<20,"outside nested clip should remain black");
                require(glGetError()==GL_NO_ERROR,"OpenGL error");
                glDisable(GL_SCISSOR_TEST);renderer.EndFrame(0);
                require(renderer.FrameDrawCalls()==2,"postprocess draw included");
                scene.Draw(ActorLayer::World,draw);require(!glIsEnabled(GL_SCISSOR_TEST),"disabled scissor restoration after postprocess");
                require(renderer.FrameDrawCalls()==3,"draws after postprocess included");
                renderer.PrintFrameDrawCalls();
            }
        }
        auto reference=renderFixture(false);auto optimized=renderFixture(true);
        require(reference.pixels==optimized.pixels,"batched pixels differ from unbatched reference (alpha/order/text/instances)");
        require(optimized.draws*4<reference.draws,"fixture draw calls were not reduced by at least 75 percent");
        std::cout<<"Batching fixture draw calls: "<<reference.draws<<" -> "<<optimized.draws<<" (identical pixels)\n";
        std::cout<<"Renderer clip pixel tests passed (nested clips, viewport scaling, state restoration)\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';result=1;}
    wglMakeCurrent(nullptr,nullptr);if(context)wglDeleteContext(context);
    if(dc)ReleaseDC(window,dc);if(window)DestroyWindow(window);UnregisterClassW(className,wc.hInstance);
    return result;
}
