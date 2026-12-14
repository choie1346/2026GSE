#pragma once
#include <string>
#include <vector>
#include <cstdint>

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
struct Player {int hp=0,maxHp=100,level=1,xp=0,nextLevelXp=40,gold=0,potions=0,shards=0,weapon=0;float x=0,y=0;bool moving=false,running=false;std::string location;};
struct Task {std::string text;int value=0,total=1;};
struct Boss {std::string id,name,state,pattern;int hp=0,maxHp=1,stage=1;bool active=false;float x=0,y=0;};
struct Species {std::string name;int alive=0;};
struct Pledge {std::string name,memory;};
struct Game {
    std::string mode="title",panel="none",chapter,title,objective,latestMemory,readingMemory,endingTitle;
    bool paused=true,dryFountain=false,dormantFlowers=false,bellSilent=false,freedSpirits=false;
    bool muted=false,audioAvailable=false;
    int phase=0,quest=1,totalQuests=20,memories=0,unreadMemories=0,memoryPage=0,memoryPages=0,support=0,ending=-1;
    int kills=0;float musicVolume=0,effectsVolume=0;double fps=0;std::uint64_t frames=0,drawCalls=0;
    Player player;std::vector<Task> tasks;std::vector<Boss> bosses;std::vector<Species> species;std::vector<Pledge> pledges;
};
std::string Utf8(const wchar_t* text);
// Read game state on the main thread. The worker only owns serialized copies.
void Start();
bool Due();
void Submit(const std::vector<Region>& regions,const Game& game);
void Stop();
}
