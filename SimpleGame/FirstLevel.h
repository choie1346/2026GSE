#pragma once
#include "Monitoring.h"
class Renderer;
class SceneGraph;
namespace FirstLevel {
    void Initialize();
    void DrawDecoration(Renderer& renderer,int model,float x,float y,float scale=1.f);
    bool InForest();
    bool OnTitleScreen();
    SceneGraph* GetSceneGraph();
    void Shutdown();
    void Update(float deltaTime);
    void Draw(Renderer& renderer,int width,int height);
    void KeyDown(unsigned char key);
    void KeyUp(unsigned char key);
    void MouseButton(bool pressed,int x,int y,int width,int height);
    void MouseMove(int x,int y,int width,int height);
    void ClearInput();
    void SetSprinting(bool held);
    bool DismissPanels();
    Monitoring::Region MonitorRegion(bool active);
    Monitoring::Game MonitorGame();
}
