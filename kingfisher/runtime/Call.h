#pragma once
#include <xaudio2.h>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace kf {
struct Recording {const int16_t* pcm; unsigned bytes; const char* name{};};
#include "call.inc"
enum class Voice { Call, Sing, Nightjar, Blackbird, Alarm };
static_assert(callEnds[3]*2==sizeof(callPcm));
constexpr Recording recording(Voice voice,unsigned notes=3,unsigned take=0) {
    if(voice==Voice::Blackbird) return songTakes[take];
    if(voice==Voice::Alarm) return alarmTakes[take];
    if(voice==Voice::Nightjar) return {nightjarPcm,sizeof(nightjarPcm)};
    return voice==Voice::Call?Recording{callPcm,2*callEnds[std::clamp(notes,2u,4u)-1]}:Recording{singPcm,sizeof(singPcm)};
}
constexpr unsigned duration(Voice voice,unsigned notes=3,unsigned take=0) {
    return recording(voice,notes,take).bytes*1000u/(2*callRate);
}

// One shared voice prevents a flock from stacking high-frequency whistles.
struct CallMix {
    float left{}, right{};
};

inline CallMix mixCall(Vector3 source, Vector3 camera, float yaw) {
    const float x=source.x-camera.x, y=source.y-camera.y;
    const float distance=std::hypot(x,y,source.z-camera.z);
    if(!std::isfinite(distance) || !std::isfinite(yaw) || distance>=42.f) return {};
    // GTA VI camera yaw is in radians, with zero looking along +Y.
    const float pan=std::clamp((x*std::cos(yaw)+y*std::sin(yaw))/std::max(1.f,distance),-.92f,.92f);
    const float gain=.48f*std::min(1.f,(42.f-distance)/12.f)*5.f/std::max(5.f,distance);
    return {gain*std::sqrt(.5f-.5f*pan),gain*std::sqrt(.5f+.5f*pan)};
}

// The song carries across the park. Keep the field recording audible at a
// typical spawn distance while preserving a short, smooth edge to its range.
inline CallMix mixBlackbird(Vector3 source,Vector3 camera,float yaw) {
    const float x=source.x-camera.x,y=source.y-camera.y;
    const float distance=std::hypot(x,y,source.z-camera.z);
    if(!std::isfinite(distance) || !std::isfinite(yaw) || distance>=125.f) return {};
    const float pan=std::clamp((x*std::cos(yaw)+y*std::sin(yaw))/std::max(1.f,distance),-.92f,.92f);
    const float gain=.76f*std::min(1.f,(125.f-distance)/25.f)/(1.f+distance/29.f);
    return {gain*std::sqrt(.5f-.5f*pan),gain*std::sqrt(.5f+.5f*pan)};
}

// A calling nightjar projects over a much larger territory than the kingfisher.
// Leave the near field bounded and taper the last 60 m to avoid a hard cutoff.
inline CallMix mixNightjar(Vector3 source,Vector3 camera,float yaw) {
    const float x=source.x-camera.x,y=source.y-camera.y;
    const float distance=std::hypot(x,y,source.z-camera.z);
    if(!std::isfinite(distance) || !std::isfinite(yaw) || distance>=250.f) return {};
    const float pan=std::clamp((x*std::cos(yaw)+y*std::sin(yaw))/std::max(1.f,distance),-.92f,.92f);
    const float gain=.82f*std::min(1.f,(250.f-distance)/60.f)/(1.f+distance/62.f);
    return {gain*std::sqrt(.5f-.5f*pan),gain*std::sqrt(.5f+.5f*pan)};
}

struct CallPlayer {
    CO_MTA_USAGE_COOKIE mta{};
    HMODULE lib{};
    IXAudio2* engine{};
    IXAudio2MasteringVoice* master{};
    IXAudio2SourceVoice* voice{};
    unsigned channels{};

    void close() {
        if(voice) voice->DestroyVoice();
        if(master) master->DestroyVoice();
        if(engine) engine->Release();
        if(lib) FreeLibrary(lib);
        if(mta) CoDecrementMTAUsage(mta);
        *this={};
    }
    bool open() {
        lib=LoadLibraryExW(L"xaudio2_9.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!lib) return false;
        // Keep COM available even if the host starts on an uninitialized thread.
        // VISE can shut the plugin down on a different thread.
        if(FAILED(CoIncrementMTAUsage(&mta))) {close();return false;}
        auto create=reinterpret_cast<decltype(&XAudio2Create)>(GetProcAddress(lib,"XAudio2Create"));
        WAVEFORMATEX format{WAVE_FORMAT_PCM,1,callRate,callRate*2,2,16,0};
        if(!create || FAILED(create(&engine,0,XAUDIO2_DEFAULT_PROCESSOR)) ||
           FAILED(engine->CreateMasteringVoice(&master)) ||
           FAILED(engine->CreateSourceVoice(&voice,&format))) {
            close();
            return false;
        }
        XAUDIO2_VOICE_DETAILS details{};
        master->GetVoiceDetails(&details);
        channels=details.InputChannels;
        if(!channels || channels>XAUDIO2_MAX_AUDIO_CHANNELS) {close();return false;}
        return true;
    }
    bool move(CallMix mix) {
        float matrix[XAUDIO2_MAX_AUDIO_CHANNELS]{mix.left,mix.right};
        if(channels==1) matrix[0]=std::hypot(mix.left,mix.right);
        return SUCCEEDED(voice->SetOutputMatrix(master,1,channels,matrix));
    }
    void stop() {
        if(!voice) return;
        voice->Stop();
        voice->FlushSourceBuffers();
    }
    bool play(CallMix mix,Voice kind=Voice::Call,unsigned notes=3,unsigned take=0) {
        if(!voice && !open()) return false;
        stop();
        XAUDIO2_BUFFER b{};
        b.Flags=XAUDIO2_END_OF_STREAM;
        const auto clip=recording(kind,notes,take);
        b.AudioBytes=clip.bytes;
        b.pAudioData=reinterpret_cast<const BYTE*>(clip.pcm);
        if(!move(mix) || FAILED(voice->SubmitSourceBuffer(&b)) || FAILED(voice->Start())) {
            close();
            return false;
        }
        return true;
    }
};
}
