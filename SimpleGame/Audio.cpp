#include "stdafx.h"
#define NOMINMAX
#include <windows.h>
#include <xaudio2.h>
#include <wrl/client.h>
#include <array>
#include <vector>
#include <fstream>
#include <string>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include "Audio.h"
#pragma comment(lib,"xaudio2.lib")
#pragma comment(lib,"ole32.lib")

namespace Audio {
namespace {
constexpr int MusicCount=int(Theme::Count),EffectCount=int(Effect::Count),VoiceCount=12;
struct Clip {WAVEFORMATEX format{};std::vector<BYTE> pcm;};
struct Music {IXAudio2SourceVoice* voice=nullptr;float fade=0;};
std::array<Clip,MusicCount> music;
std::array<Clip,EffectCount> effects;
std::array<Music,MusicCount> channels;
std::array<IXAudio2SourceVoice*,VoiceCount> voices{};
std::array<float,EffectCount> lastPlayed;
Microsoft::WRL::ComPtr<IXAudio2> engine;
IXAudio2MasteringVoice* master=nullptr;
Settings settings{.38f,.70f,false,false};
Theme current=Theme::Title;
float clockSeconds=0;
bool comOwned=false,assetsReady=false;
const wchar_t* musicNames[]={L"title",L"village",L"forest",L"boss",L"ending"};
const wchar_t* effectNames[]={L"click",L"open",L"close",L"coin",L"quest",L"pickup",L"potion",L"rune",L"bell",L"deny",L"death",L"swing",L"hit",L"hurt",L"step"};

bool load(Clip& clip,const std::wstring& path){
    std::ifstream stream(path,std::ios::binary);if(!stream)return false;
    char riff[4],wave[4];unsigned size=0;
    if(!stream.read(riff,4)||!stream.read(reinterpret_cast<char*>(&size),4)||!stream.read(wave,4)
        ||std::memcmp(riff,"RIFF",4)||std::memcmp(wave,"WAVE",4))return false;
    bool format=false,data=false;
    while(stream&&(!format||!data)){
        char kind[4];unsigned bytes=0;if(!stream.read(kind,4)||!stream.read(reinterpret_cast<char*>(&bytes),4))break;
        if(bytes>32*1024*1024)return false;
        if(!std::memcmp(kind,"fmt ",4)){
            if(bytes<16)return false;std::vector<char> raw(bytes);if(!stream.read(raw.data(),bytes))return false;
            std::memcpy(&clip.format,raw.data(),16);clip.format.cbSize=0;format=true;
        }else if(!std::memcmp(kind,"data",4)){
            clip.pcm.resize(bytes);if(!stream.read(reinterpret_cast<char*>(clip.pcm.data()),bytes))return false;data=true;
        }else stream.seekg(bytes,std::ios::cur);
        if(bytes&1)stream.seekg(1,std::ios::cur);
    }
    const auto& f=clip.format;
    return format&&data&&!clip.pcm.empty()&&f.wFormatTag==WAVE_FORMAT_PCM&&f.wBitsPerSample==16
        &&f.nSamplesPerSec==22050&&(f.nChannels==1||f.nChannels==2)&&f.nBlockAlign==f.nChannels*2
        &&f.nAvgBytesPerSec==f.nSamplesPerSec*f.nBlockAlign&&clip.pcm.size()%f.nBlockAlign==0;
}
void applyVolumes(){
    if(master)master->SetVolume(settings.muted?0.f:.85f);
    for(auto& channel:channels)if(channel.voice)channel.voice->SetVolume(channel.fade*settings.music);
    for(auto* voice:voices)if(voice)voice->SetVolume(settings.effects);
}
bool startMusic(int index){
    auto& channel=channels[index];auto& clip=music[index];
    if(!channel.voice){
        if(FAILED(engine->CreateSourceVoice(&channel.voice,&clip.format)))return false;
        XAUDIO2_BUFFER buffer{};buffer.AudioBytes=UINT32(clip.pcm.size());buffer.pAudioData=clip.pcm.data();
        buffer.Flags=XAUDIO2_END_OF_STREAM;buffer.LoopCount=XAUDIO2_LOOP_INFINITE;
        if(FAILED(channel.voice->SubmitSourceBuffer(&buffer))){channel.voice->DestroyVoice();channel.voice=nullptr;return false;}
    }
    channel.voice->SetVolume(channel.fade*settings.music);
    return SUCCEEDED(channel.voice->Start());
}
}

void Initialize(bool playback){
    Shutdown();settings={.38f,.70f,false,false};current=Theme::Title;clockSeconds=0;lastPlayed.fill(-100);
    wchar_t executable[32768]{};GetModuleFileNameW(nullptr,executable,32768);
    std::wstring folder=executable;folder.resize(folder.find_last_of(L"\\/"));folder+=L"/Assets/Audio/";
    assetsReady=true;
    for(int i=0;i<MusicCount;++i)assetsReady=load(music[i],folder+musicNames[i]+L".wav")&&assetsReady;
    for(int i=0;i<EffectCount;++i)assetsReady=load(effects[i],folder+effectNames[i]+L".wav")&&assetsReady;
    if(!assetsReady){std::cerr<<"AUDIO: missing or invalid PCM assets; rebuild to copy Assets/Audio\n";return;}
    std::cout<<"AUDIO_ASSETS_READY: five looping scores and fifteen effects\n";
    if(!playback)return;
    HRESULT com=CoInitializeEx(nullptr,COINIT_MULTITHREADED);comOwned=SUCCEEDED(com);
    if(FAILED(com)&&com!=RPC_E_CHANGED_MODE)return;
    if(FAILED(XAudio2Create(engine.GetAddressOf()))||FAILED(engine->CreateMasteringVoice(&master))){
        std::cerr<<"AUDIO: output device unavailable; gameplay continues silently\n";Shutdown();return;}
    for(auto& voice:voices)if(FAILED(engine->CreateSourceVoice(&voice,&effects[0].format))){Shutdown();return;}
    settings.available=true;applyVolumes();if(!startMusic(int(current))){Shutdown();std::cerr<<"AUDIO: music voice could not start\n";return;}
    std::cout<<"AUDIO_DEVICE_READY: XAudio2 output, bounded 12-voice effect pool\n";
}
void Shutdown(){
    for(auto& voice:voices)if(voice){voice->DestroyVoice();voice=nullptr;}
    for(auto& channel:channels){if(channel.voice)channel.voice->DestroyVoice();channel={};}
    if(master){master->DestroyVoice();master=nullptr;}engine.Reset();settings.available=false;
    if(comOwned){CoUninitialize();comOwned=false;}
}
void SetTheme(Theme theme){
    if(theme==Theme::Count||theme==current)return;current=theme;
    if(settings.available)startMusic(int(current));
}
void Update(float seconds){
    seconds=std::max(0.f,std::min(.1f,seconds));clockSeconds+=seconds;
    for(int i=0;i<MusicCount;++i){auto& channel=channels[i];float goal=i==int(current)?1.f:0.f;
        channel.fade+=std::max(-seconds/1.4f,std::min(seconds/1.4f,goal-channel.fade));
        if(channel.voice){channel.voice->SetVolume(channel.fade*settings.music);if(channel.fade<=0&&goal==0)channel.voice->Stop();}
    }
}
void Play(Effect effect){
    int index=int(effect);if(index<0||index>=EffectCount||!settings.available||settings.muted||settings.effects<=0)return;
    if(clockSeconds-lastPlayed[index]<(effect==Effect::Step?.12f:.045f))return;
    // Never steal another effect's voice: retain hits, dialogue and UI feedback together.
    for(auto* voice:voices){XAUDIO2_VOICE_STATE state{};voice->GetState(&state,XAUDIO2_VOICE_NOSAMPLESPLAYED);if(state.BuffersQueued)continue;
        auto& clip=effects[index];XAUDIO2_BUFFER buffer{};buffer.AudioBytes=UINT32(clip.pcm.size());buffer.pAudioData=clip.pcm.data();buffer.Flags=XAUDIO2_END_OF_STREAM;
        voice->SetVolume(settings.effects*(effect==Effect::Step?.42f:1.f));
        if(SUCCEEDED(voice->SubmitSourceBuffer(&buffer))&&SUCCEEDED(voice->Start()))lastPlayed[index]=clockSeconds;
        return;
    }
}
void SetMusicVolume(float volume){settings.music=std::max(0.f,std::min(1.f,volume));applyVolumes();}
void SetEffectsVolume(float volume){settings.effects=std::max(0.f,std::min(1.f,volume));applyVolumes();}
void ToggleMute(){settings.muted=!settings.muted;applyVolumes();}
Settings GetSettings(){return settings;}
void SelfTest(){
    if(!assetsReady)throw std::runtime_error("Audio asset regression");
    auto saved=settings;auto theme=current;
    if(settings.available){
        auto* voice=channels[int(current)].voice;XAUDIO2_VOICE_STATE state{};
        if(!voice)throw std::runtime_error("Audio music voice missing");voice->GetState(&state,XAUDIO2_VOICE_NOSAMPLESPLAYED);
        if(state.BuffersQueued!=1)throw std::runtime_error("Audio loop submission regression");
        master->SetVolume(0);float volume=1;master->GetVolume(&volume);if(volume!=0)throw std::runtime_error("Audio device mute regression");
        Play(Effect::Click);bool queued=false;for(auto* source:voices){source->GetState(&state,XAUDIO2_VOICE_NOSAMPLESPLAYED);queued|=state.BuffersQueued>0;}
        if(!queued)throw std::runtime_error("Audio effect submission regression");
        std::cout<<"AUDIO_DEVICE_SELFTEST PASS: real output device, looping music and independent effect submission, master mute\n";
    }
    for(const auto& clip:music)if(clip.format.nChannels!=2||clip.pcm.size()<22050*4*30)throw std::runtime_error("Music loop regression");
    for(const auto& clip:effects)if(clip.format.nChannels!=1)throw std::runtime_error("Effect format regression");
    SetMusicVolume(-1);SetEffectsVolume(2);if(settings.music!=0||settings.effects!=1)throw std::runtime_error("Audio volume clamp regression");
    ToggleMute();if(settings.muted==saved.muted)throw std::runtime_error("Audio mute regression");
    SetTheme(Theme::Boss);Update(.04f);if(current!=Theme::Boss||channels[int(Theme::Boss)].fade<=0)throw std::runtime_error("Audio crossfade regression");
    settings=saved;current=theme;for(auto& channel:channels)channel.fade=0;applyVolumes();
    std::cout<<"AUDIO_SELFTEST PASS: 20 PCM assets, loop lengths, bounded voices, music/effect volume clamp, mute and crossfade\n";
}
}
