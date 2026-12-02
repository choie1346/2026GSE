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
    void submit(const std::vector<Region>& regions){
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
        out<<"]}";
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
void Submit(const std::vector<Region>& regions){sender().submit(regions);}
void Stop(){sender().stop();}
}
