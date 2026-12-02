#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <fstream>
#include <codecvt>
#include <iomanip>
#include <iostream>
#include <locale>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace Performance {
using Clock=std::chrono::steady_clock;
inline double Milliseconds(Clock::duration d){return std::chrono::duration<double,std::milli>(d).count();}
inline std::string Environment(const char* key,const char* fallback){
#ifdef _MSC_VER
    char* value=nullptr;size_t size=0;_dupenv_s(&value,&size,key);
    std::string result=value?value:fallback;free(value);return result;
#else
    auto value=std::getenv(key);return value?value:fallback;
#endif
}
inline std::string Quote(const std::string& value){
    std::ostringstream out;out<<'"';
    for(unsigned char c:value){if(c=='"'||c=='\\')out<<'\\'<<char(c);
        else if(c<32)out<<"\\u"<<std::hex<<std::setw(4)<<std::setfill('0')<<int(c)<<std::dec;
        else out<<char(c);}
    out<<'"';return out.str();
}
inline std::string LogPathUtf8(){
#ifdef _MSC_VER
    wchar_t* value=nullptr;size_t size=0;_wdupenv_s(&value,&size,L"SG_PROFILE_PATH");
    std::wstring wide=value?value:L"performance.jsonl";free(value);
    return std::wstring_convert<std::codecvt_utf8_utf16<wchar_t>>().to_bytes(wide);
#else
    return Environment("SG_PROFILE_PATH","performance.jsonl");
#endif
}
class Profiler {
public:
    struct Metric {double total=0,max=0;size_t calls=0;};
    static Profiler& Get(){static Profiler instance;return instance;}
    bool Enabled()const{return level>0;}
    bool Detailed()const{return level>1;}
    bool SampleFrame()const{return Enabled()&&(frame%frameStride==0);}
    std::uint64_t Frame()const{return frame;}
    void AddTime(const std::string& name,double ms){if(!Enabled())return;auto& m=cpu[name];m.total+=ms;m.max=(std::max)(m.max,ms);++m.calls;}
    void Count(const std::string& name,double value=1){if(Enabled())counters[name]+=value;}
    void Gauge(const std::string& name,double value){if(Enabled())gauges[name]=value;}
    void BeginFrame(const char* scene){
        auto now=Clock::now();if(sceneName!=scene){samples.clear();summaryStart=now;}
        frameMs=started?Milliseconds(now-lastStart):0;lastStart=now;started=true;++frame;sceneName=scene;
        if(Enabled()&&frameMs>0)samples.push_back(frameMs);
    }
    void Metadata(const std::map<std::string,std::string>& fields){
        if(!Enabled())return;auto out=Stream();out<<"{\"schema_version\":1,\"event\":\"session\",\"session_id\":"<<Quote(session);
        for(auto& field:fields)out<<','<<Quote(field.first)<<':'<<Quote(field.second);
        out<<",\"profile_level\":"<<level<<",\"frame_sample_stride\":"<<frameStride<<",\"target_frame_ms\":8.333333}";Write(out.str());
    }
    void Gpu(std::uint64_t sourceFrame,const std::string& pass,double ms){
        if(!Enabled())return;auto out=Stream();out<<"{\"schema_version\":1,\"event\":\"gpu_pass\",\"session_id\":"<<Quote(session)
            <<",\"frame_id\":"<<sourceFrame<<",\"available_at_frame_id\":"<<frame<<",\"pass\":"<<Quote(pass)<<",\"gpu_ms\":"<<ms<<'}';Write(out.str());
    }
    void EndFrame(){
        if(!Enabled()){cpu.clear();counters.clear();return;}
        auto begin=Clock::now();
        // Skip JSON construction too, not just the file write, on unsampled frames.
        if(SampleFrame()){
        auto out=Stream();
        out<<"{\"schema_version\":1,\"event\":\"frame\",\"session_id\":"<<Quote(session)<<",\"frame_id\":"<<frame
            <<",\"scene\":"<<Quote(sceneName)<<",\"frame_interval_ms\":";
        if(frameMs>0)out<<frameMs;else out<<"null";
        out<<",\"fps\":";if(frameMs>0)out<<1000.0/frameMs;else out<<"null";
        out<<",\"cpu_render_callback_ms\":"<<Milliseconds(begin-lastStart)<<",\"logging_ms_previous\":"<<loggingMs
            <<",\"over_120fps_budget\":"<<(frameMs>1000.0/120.0?"true":"false")<<",\"cpu_scopes\":{";
        bool first=true;for(auto& item:cpu){if(!first)out<<',';first=false;
            out<<Quote(item.first)<<":{\"total_ms\":"<<item.second.total<<",\"max_ms\":"<<item.second.max<<",\"calls\":"<<item.second.calls<<'}';}
        out<<"},\"counters\":";Numbers(out,counters);out<<",\"gauges\":";Numbers(out,gauges);out<<'}';Write(out.str());
        }
        cpu.clear();counters.clear();
        if(Milliseconds(begin-summaryStart)>=1000&&!samples.empty()){
            auto sorted=samples;std::sort(sorted.begin(),sorted.end());double total=0;for(double x:sorted)total+=x;
            auto percentile=[&](double p){return sorted[(std::min)(sorted.size()-1,size_t(std::ceil(p*sorted.size())-1))];};
            auto summary=Stream();summary<<"{\"schema_version\":1,\"event\":\"summary\",\"session_id\":"<<Quote(session)
                <<",\"frame_id\":"<<frame<<",\"scene\":"<<Quote(sceneName)<<",\"frames\":"<<samples.size()
                <<",\"fps\":"<<1000.0*samples.size()/total<<",\"frame_ms_p50\":"<<percentile(.5)
                <<",\"frame_ms_p95\":"<<percentile(.95)<<",\"frame_ms_p99\":"<<percentile(.99)
                <<",\"draw_calls_latest\":"<<gauges["render.draw_calls"]<<",\"log_path\":"<<Quote(pathUtf8)<<'}';
            auto line=summary.str();Write(line);std::cout<<line<<'\n';file.flush();samples.clear();summaryStart=begin;
        }
        loggingMs=Milliseconds(Clock::now()-begin);
    }
private:
    int level=std::atoi(Environment("SG_PROFILE","1").c_str());
    int frameStride=(std::max)(1,std::atoi(Environment("SG_PROFILE_FRAME_STRIDE","10").c_str()));
    size_t rotateBytes=size_t((std::max)(1,(std::min)(1024,std::atoi(Environment("SG_PROFILE_ROTATE_MB","16").c_str()))))*1024*1024;
    int keepFiles=(std::max)(1,(std::min)(16,std::atoi(Environment("SG_PROFILE_KEEP_FILES","4").c_str())));
    std::string path=Environment("SG_PROFILE_PATH","performance.jsonl");
    std::string pathUtf8=LogPathUtf8();
    std::string session=std::to_string(std::chrono::system_clock::now().time_since_epoch().count());
    std::ofstream file;
    size_t bytes=0;bool failed=false,started=false;
    std::uint64_t frame=0;std::string sceneName="unknown";
    Clock::time_point lastStart{},summaryStart=Clock::now();double frameMs=0,loggingMs=0;
    std::map<std::string,Metric> cpu;
    std::map<std::string,double> counters,gauges;
    std::vector<double> samples;
    static std::ostringstream Stream(){std::ostringstream out;out.imbue(std::locale::classic());out<<std::fixed<<std::setprecision(6);return out;}
    static void Numbers(std::ostringstream& out,const std::map<std::string,double>& values){
        out<<'{';bool first=true;for(auto& item:values){if(!first)out<<',';first=false;out<<Quote(item.first)<<':'<<item.second;}out<<'}';
    }
    void Write(const std::string& line){
        if(failed)return;
        if(!file.is_open()){file.open(path,std::ios::out|std::ios::app|std::ios::binary);if(file){file.seekp(0,std::ios::end);bytes=size_t(file.tellp());}}
        if(bytes+line.size()>rotateBytes){
            file.close();
            if(keepFiles>1){std::remove((path+"."+std::to_string(keepFiles-1)).c_str());
                for(int i=keepFiles-2;i>=1;--i)std::rename((path+"."+std::to_string(i)).c_str(),(path+"."+std::to_string(i+1)).c_str());
                std::rename(path.c_str(),(path+".1").c_str());}
            file.open(path,std::ios::out|std::ios::trunc|std::ios::binary);bytes=0;
        }
        if(!file){failed=true;std::cerr<<"{\"event\":\"profiling_error\",\"reason\":\"log_open_failed\",\"path\":"<<Quote(pathUtf8)<<"}\n";return;}
        file<<line<<'\n';bytes+=line.size()+1;
        if(!file){failed=true;std::cerr<<"{\"event\":\"profiling_error\",\"reason\":\"log_write_failed\"}\n";}
    }
};
class Scope {
    std::string name;Clock::time_point start;bool enabled;
public:
    explicit Scope(const std::string& name,bool detail=false):name(name),enabled(Profiler::Get().Enabled()&&(!detail||Profiler::Get().Detailed())){if(enabled)start=Clock::now();}
    ~Scope(){if(enabled)Profiler::Get().AddTime(name,Milliseconds(Clock::now()-start));}
};
}
#define PERF_JOIN_IMPL(a,b) a##b
#define PERF_JOIN(a,b) PERF_JOIN_IMPL(a,b)
#define PERF_SCOPE(name) Performance::Scope PERF_JOIN(performanceScope_,__LINE__)(name)
