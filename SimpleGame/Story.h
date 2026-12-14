#pragma once
#include "Actor.h"
#include <array>
#include <string>
#include <vector>
#include <cstdint>

// Campaign rules and narrative state live outside the renderer and level geometry.
namespace Story {
enum Phase {Arrival,Herbs,Bell,Missing,Footprints,Keepsake,Outfit,Echoes,Patrol,Reeds,LakeSeal,NameProof,Records,Oath,Watchers,SealCraft,TempleSeal,Council,Names,Guardian,Return,Decision,Finished};
enum class Panel {None,Blacksmith,Herbalist,LakePuzzle,TemplePuzzle,EndingChoice,Ending,Journal,Memory};
enum class Memory {Arrival,EveningBell,Ribbon,LakeVoices,War,Portrait,Letter,Roots,Fangs,Watch,Thorns,Lantern,MarkedName,Mayor,Witnesses,RestoredName,Return,PledgeNia,PledgeOrin,PledgeSella,Aftermath,Count};
struct WorldState {bool dormantFlowers=false,dryFountain=false,bellSilent=false,freedSpirits=false;int mood=-1;};
enum class Kind {Reed,LakeRune,Record,TempleRune,Altar,Footprint,Ribbon,LakeMemory,OathLight,NameStone};
constexpr int Mara=0,Ren=3,Nia=4,Orin=5,Sella=6,Iven=16,Smith=18,QuestCount=20;
constexpr int FinalRole=6;
constexpr float DialogueDuration=6.f;
struct Task {std::wstring text;int value=0,total=1;};
struct Node {Kind kind;ActorPoint p;std::wstring name;bool taken=false;};
struct Target {ActorPoint p;std::wstring name;float height=44;bool valid=false;};
struct Campaign {
    int phase=Arrival,herbs=0,gold=40,echoKills=0,echoShards=0,watcherKills=0,ending=-1;
    int pendingXp=0,puzzleStep=0,support=0,patrolKills=0,oathStep=0,nameStep=0,journalPage=-1;
    unsigned testimonies=0;
    unsigned defeatedBosses=0;
    bool hintVisible=false;
    bool boughtWeapon=false,boughtPotion=false,bossDefeated=false;
    bool inventorySeen=false;
    bool ribbonFound=false,smithReady=false,herbsReady=false,returnedToNia=false;
    Panel panel=Panel::None;
    std::array<int,3> wheels{{0,0,0}};
    std::array<ActorPoint,19> npc{};
    std::array<ActorPoint,3> herbPoints{};
    std::array<bool,3> herbTaken{{false,false,false}};
    std::vector<Node> nodes;
    std::wstring message,panelMessage;
    std::vector<Memory> memories;
    std::uint32_t knownMemories=0,readMemories=0;
    int memoryIndex=0,memoryPage=0,endingPage=0;
    Panel memoryReturn=Panel::None;
    void Remember(Memory id);
    int UnreadMemories()const;
    int LatestUnread()const;
    bool OpenMemories();
    void CloseMemories();
    void SelectMemory(int delta);
    void TurnMemory(int delta);
    void ReadNext();
    void NextEnding();
    std::vector<std::wstring> EndingPages()const;
    std::wstring AftermathDialogue(int person)const;
    WorldState World()const;
    void Reset();
    void Advance(int next,const std::wstring& text,int coins=0,int xp=0);
    bool Talk(int person);
    void RingBell();
    void Purchased(bool weapon);
    int SupplyReserve(bool buyingWeapon)const;
    bool CanAffordSupply(bool buyingWeapon,int cost)const;
    void Kill(int role);
    void Shard();
    bool EnemyActive(int role)const;
    bool Active(size_t node)const;
    int Nearby(ActorPoint player)const;
    bool Interact(ActorPoint player);
    void Rune(int symbol);
    void Turn(int row,int delta=1);
    void SubmitTemple();
    bool Choose(int choice);
    bool CanShare()const{return support>=3;}
    std::wstring Title()const;
    int QuestNumber()const;
    std::wstring Chapter()const;
    std::wstring Description()const;
    std::wstring Hint()const;
    int Count(Kind kind)const;
    std::wstring Objective()const;
    std::vector<Task> Tasks()const;
    std::wstring Journal()const;
    std::wstring EndingTitle()const;
    std::wstring EndingText()const;
    Target Goal(ActorPoint player)const;
    float Progress()const;
};
Campaign& Get();
ActorPoint HuntCenter(int role);
const wchar_t* BossName(int role);
const wchar_t* QuestTitle(int number);
const wchar_t* MemoryTitle(Memory id);
std::vector<std::wstring> MemoryPages(Memory id,const Campaign& story);
const wchar_t* PledgeCost(int person);
void NarrativeSelfTest();
void SelfTest();
}
