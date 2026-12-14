#include "stdafx.h"
#define NOMINMAX
#include <windows.h>
#include <winhttp.h>
#include "Monitoring.h"
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdlib>
#include <locale>
#include <mutex>
#include <sstream>
#include <thread>
#pragma comment(lib,"winhttp.lib")

namespace Monitoring {
namespace {
using Clock=std::chrono::steady_clock;
struct InternetHandle {
    HINTERNET value;
    explicit InternetHandle(HINTERNET value):value(value){}
    ~InternetHandle(){if(value)WinHttpCloseHandle(value);}
};
std::string env(const char* key,const char* fallback){
    char* value=nullptr;size_t size=0;_dupenv_s(&value,&size,key);
    std::string result=value?value:fallback;free(value);return result;
}
std::string quoted(const std::string& value){
    std::string result="\"";
    const char* hex="0123456789abcdef";
    for(unsigned char c:value){
        if(c=='"'||c=='\\'){result+='\\';result+=char(c);}
        else if(c<32){result+="\\u00";result+=hex[c>>4];result+=hex[c&15];}
        else result+=char(c);
    }
    return result+'"';
}
class Sender {
    std::mutex mutex;
    std::condition_variable changed;
    std::thread worker;
    std::string pending,worldId;
    bool stopping=false,enabled=false;
    INTERNET_PORT port=8765;
    Clock::time_point next;
    std::uint64_t sequence=0;
    bool send(const std::string& body){
        InternetHandle session(WinHttpOpen(L"SimpleGame Monitor/1",WINHTTP_ACCESS_TYPE_NO_PROXY,
            WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0));
        if(!session.value)return false;
        WinHttpSetTimeouts(session.value,500,500,500,500);
        InternetHandle connection(WinHttpConnect(session.value,L"127.0.0.1",port,0));
        if(!connection.value)return false;
        InternetHandle request(WinHttpOpenRequest(connection.value,L"POST",L"/api/messages",nullptr,
            WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,0));
        if(!request.value)return false;
        DWORD redirect=WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
        WinHttpSetOption(request.value,WINHTTP_OPTION_REDIRECT_POLICY,&redirect,sizeof(redirect));
        if(!WinHttpSendRequest(request.value,L"Content-Type: application/json; charset=utf-8\r\n",DWORD(-1),
            const_cast<char*>(body.data()),DWORD(body.size()),DWORD(body.size()),0)||!WinHttpReceiveResponse(request.value,nullptr))return false;
        DWORD status=0,size=sizeof(status);
        return WinHttpQueryHeaders(request.value,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX,&status,&size,WINHTTP_NO_HEADER_INDEX)&&status==202;
    }
    void run(){
        bool connected=false,reported=false;
        while(true){
            std::string body;
            {std::unique_lock<std::mutex> lock(mutex);
                changed.wait(lock,[this]{return stopping||!pending.empty();});
                if(stopping)return;
                body.swap(pending);
            }
            bool ok=send(body);
            if(!reported||ok!=connected){
                fprintf(stderr,"[monitor] %s (127.0.0.1:%u)\n",ok?"connected":"unavailable; retrying in background",unsigned(port));
                connected=ok;reported=true;
            }
        }
    }
public:
    ~Sender(){stop();}
    void start(){
        if(worker.joinable()||env("SG_MONITOR","1")=="0")return;
        int configuredPort=std::atoi(env("SG_MONITOR_PORT","8765").c_str());
        if(configuredPort<1||configuredPort>65535){fprintf(stderr,"[monitor] invalid SG_MONITOR_PORT\n");return;}
        port=INTERNET_PORT(configuredPort);worldId=env("SG_WORLD_ID","simplegame-local");
        if(worldId.empty()||worldId.size()>200){fprintf(stderr,"[monitor] invalid SG_WORLD_ID\n");return;}
        next=Clock::now();stopping=false;
        try{worker=std::thread([this]{run();});enabled=true;}
        catch(...){fprintf(stderr,"[monitor] could not start sender\n");}
    }
    bool due(){
        if(!enabled||Clock::now()<next)return false;
        next=Clock::now()+std::chrono::seconds(1);return true;
    }
    void submit(const std::vector<Region>& regions,const Game& game){
        if(!enabled)return;
        auto now=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
        sequence=(std::max)(sequence+1,std::uint64_t(now));
        std::ostringstream out;out.imbue(std::locale::classic());
        out<<"{\"schemaVersion\":1,\"type\":\"world.snapshot\",\"worldId\":"<<quoted(worldId)
           <<",\"name\":"<<quoted(Utf8(L"달빛마을 · 실제 게임"))<<",\"sequence\":"<<sequence<<",\"villages\":[";
        bool first=true;
        for(const auto& region:regions){
            if(!first)out<<',';first=false;
            out<<"{\"id\":"<<quoted(region.id)<<",\"name\":"<<quoted(region.name)<<",\"status\":"<<quoted(region.status)
               <<",\"active\":"<<(region.active?"true":"false")<<",\"monsterCount\":"<<region.monsterCount<<",\"npcs\":[";
            bool firstNpc=true;
            for(const auto& npc:region.npcs){
                if(!firstNpc)out<<',';firstNpc=false;
                // Village people have no HP mechanic: do not invent health values.
                out<<"{\"id\":"<<quoted(npc.id)<<",\"name\":"<<quoted(npc.name)<<",\"state\":"<<quoted(npc.state)
                   <<",\"hp\":null,\"maxHp\":null,\"x\":"<<npc.x<<",\"y\":"<<npc.y<<",\"talks\":"<<npc.talks<<'}';
            }
            out<<"]}";
        }
        out<<"],\"game\":{"<<"\"mode\":"<<quoted(game.mode)<<",\"panel\":"<<quoted(game.panel)<<",\"paused\":"<<(game.paused?"true":"false");
        const auto& p=game.player;
        out<<",\"player\":{\"hp\":"<<p.hp<<",\"maxHp\":"<<p.maxHp<<",\"level\":"<<p.level<<",\"xp\":"<<p.xp<<",\"nextLevelXp\":"<<p.nextLevelXp
           <<",\"gold\":"<<p.gold<<",\"potions\":"<<p.potions<<",\"shards\":"<<p.shards<<",\"weapon\":"<<p.weapon<<",\"x\":"<<p.x<<",\"y\":"<<p.y
           <<",\"location\":"<<quoted(p.location)<<",\"moving\":"<<(p.moving?"true":"false")<<",\"running\":"<<(p.running?"true":"false")<<'}';
        out<<",\"campaign\":{\"phase\":"<<game.phase<<",\"quest\":"<<game.quest<<",\"totalQuests\":"<<game.totalQuests<<",\"chapter\":"<<quoted(game.chapter)
           <<",\"title\":"<<quoted(game.title)<<",\"objective\":"<<quoted(game.objective)<<",\"tasks\":[";
        first=true;for(const auto& task:game.tasks){if(!first)out<<',';first=false;out<<"{\"text\":"<<quoted(task.text)<<",\"value\":"<<task.value<<",\"total\":"<<task.total<<'}';}out<<"]}";
        out<<",\"records\":{\"discovered\":"<<game.memories<<",\"unread\":"<<game.unreadMemories<<",\"latest\":"<<quoted(game.latestMemory)
           <<",\"reading\":"<<quoted(game.readingMemory)<<",\"page\":"<<game.memoryPage<<",\"pages\":"<<game.memoryPages<<'}';
        out<<",\"ending\":{\"choice\":"<<game.ending<<",\"title\":"<<quoted(game.endingTitle)<<",\"support\":"<<game.support<<",\"required\":3,\"pledges\":[";
        first=true;for(const auto& pledge:game.pledges){if(!first)out<<',';first=false;out<<"{\"name\":"<<quoted(pledge.name)<<",\"memory\":"<<quoted(pledge.memory)<<'}';}
        out<<"],\"world\":{\"dryFountain\":"<<(game.dryFountain?"true":"false")<<",\"dormantFlowers\":"<<(game.dormantFlowers?"true":"false")
           <<",\"bellSilent\":"<<(game.bellSilent?"true":"false")<<",\"freedSpirits\":"<<(game.freedSpirits?"true":"false")<<"}}";
        out<<",\"combat\":{\"kills\":"<<game.kills<<",\"species\":[";first=true;
        for(const auto& species:game.species){if(!first)out<<',';first=false;out<<"{\"name\":"<<quoted(species.name)<<",\"alive\":"<<species.alive<<'}';}
        out<<"],\"bosses\":[";first=true;
        for(const auto& boss:game.bosses){if(!first)out<<',';first=false;out<<"{\"id\":"<<quoted(boss.id)<<",\"name\":"<<quoted(boss.name)<<",\"state\":"<<quoted(boss.state)
            <<",\"pattern\":"<<quoted(boss.pattern)<<",\"hp\":"<<boss.hp<<",\"maxHp\":"<<boss.maxHp<<",\"stage\":"<<boss.stage<<",\"active\":"<<(boss.active?"true":"false")<<",\"x\":"<<boss.x<<",\"y\":"<<boss.y<<'}';}out<<"]}";
        out<<",\"performance\":{\"fps\":"<<game.fps<<",\"frames\":"<<game.frames<<",\"drawCalls\":"<<game.drawCalls<<'}';
        out<<",\"audio\":{\"music\":"<<game.musicVolume<<",\"effects\":"<<game.effectsVolume<<",\"muted\":"<<(game.muted?"true":"false")<<",\"available\":"<<(game.audioAvailable?"true":"false")<<"}}}";
        {std::lock_guard<std::mutex> lock(mutex);pending=out.str();}
        changed.notify_one();
    }
    void stop(){
        enabled=false;
        {std::lock_guard<std::mutex> lock(mutex);stopping=true;pending.clear();}
        changed.notify_one();if(worker.joinable())worker.join();
    }
};
Sender& sender(){static Sender instance;return instance;}
}
std::string Utf8(const wchar_t* text){
    int size=WideCharToMultiByte(CP_UTF8,0,text,-1,nullptr,0,nullptr,nullptr);
    if(size<=1)return {};
    std::string result(size,'\0');
    WideCharToMultiByte(CP_UTF8,0,text,-1,&result[0],size,nullptr,nullptr);result.pop_back();return result;
}
void Start(){sender().start();}
bool Due(){return sender().due();}
void Submit(const std::vector<Region>& regions,const Game& game){sender().submit(regions,game);}
void Stop(){sender().stop();}
}
