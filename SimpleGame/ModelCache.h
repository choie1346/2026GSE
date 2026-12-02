#pragma once
#include "Renderer.h"
#include <vector>

// 0-7 front hero; 8-15 slime; 16-25 scenery/items; 26-49 back/left/right hero;
// 50-51 additional tree species; 52-57 gazebo/shrine/fountain/market/wagon/arch.
class ModelCache {
public:
    ~ModelCache();
    void Load();
    void Draw(Renderer& renderer,int model,float x,float y,float scale=1.f,float flash=0.f) const;
    void DrawGround(Renderer& renderer,int model,float x,float y,float scale=1.f) const;
    const std::wstring& Status() const { return status; }
private:
    struct Mesh { std::vector<Renderer::ModelVertex> vertices; GLuint buffer=0,ground=0;int groundCount=0,worldCount=0; };
    std::vector<Mesh> models;
    std::wstring status;
    void Build();
    bool Read(const std::wstring& path);
    bool Write(const std::wstring& path) const;
};
