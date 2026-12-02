#pragma once
#include <string>
#include <vector>

namespace Monitoring {
struct Npc {
    std::string id, name, state;
    float x=0, y=0;
    int talks=0;
};
struct Region {
    std::string id, name, status="normal";
    bool active=false;
    int monsterCount=0;
    std::vector<Npc> npcs;
};
std::string Utf8(const wchar_t* text);
// Read game state on the main thread. The worker only owns serialized copies.
void Start();
bool Due();
void Submit(const std::vector<Region>& regions);
void Stop();
}
