#pragma once

#include <windows.h>
#include <cstdio>
#include <cstring>
#include "gameplay/dialogue/ChapterDialogue.h"
#include "telemetry/RtPerformanceEvidence.h"

namespace horde::platform::windows {

// Optional, local observer. Only publishes while this process was launched for
// a live playtest. The reader opens the named mapping read-only.
class WindowsLivePlaytest {
    struct Page { volatile LONG revision; unsigned length; char json[2048]; };
    HANDLE mapping_ = nullptr;
    Page* page_ = nullptr;
    ULONGLONG lastMs_ = 0;
public:
    WindowsLivePlaytest() {
        wchar_t opt[4]{};
        if (GetEnvironmentVariableW(L"HORDE_RT_PLAYTEST_LINK",opt,4)!=1 || opt[0]!=L'1') return;
        wchar_t name[80]{};
        swprintf_s(name,L"Local\\HordeLanternRT.Playtest.%lu",GetCurrentProcessId());
        mapping_=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(Page),name);
        if (mapping_ && GetLastError()!=ERROR_ALREADY_EXISTS)
            page_=static_cast<Page*>(MapViewOfFile(mapping_,FILE_MAP_WRITE,0,0,sizeof(Page)));
    }
    ~WindowsLivePlaytest() {
        if (page_) UnmapViewOfFile(page_);
        if (mapping_) CloseHandle(mapping_);
    }
    WindowsLivePlaytest(const WindowsLivePlaytest&)=delete;
    WindowsLivePlaytest& operator=(const WindowsLivePlaytest&)=delete;

    template<class Simulation>
    void Update(const Simulation& sim,const telemetry::RtLifecyclePublishedState* publication,
                bool paused,double frameMs) {
        if (!page_) return;
        const auto now=GetTickCount64();
        if (now-lastMs_<200) return;
        lastMs_=now;
        const auto* frame=publication && publication->hasCompletedEvidence && publication->presented
            ? &publication->completedEvidence : nullptr;
        if (frame && (frame->identity.submitted.frame.sceneEpoch!=publication->sceneEpoch ||
                      frame->identity.submitted.frame.measurementGeneration!=publication->measurementGeneration ||
                      frame->identity.submitted.submissionSerial!=frame->presentation.lastSuccessfulPresentSubmissionSerial ||
                      frame->presentation.outcome!=telemetry::RtPresentationOutcome::Presented)) frame=nullptr;
        const auto* dimensions=frame && frame->scene.dimensions ? &*frame->scene.dimensions : nullptr;
        char gpu[32]="null";
        if (frame && frame->gpu.hasDuration && telemetry::RtSampleAvailable(frame->gpu.status) &&
            frame->gpu.completedSubmissionSerial==frame->identity.submitted.submissionSerial)
            std::snprintf(gpu,sizeof(gpu),"%.3f",double(frame->gpu.durationNanoseconds)/1.0e6);
        char skin[32]="null";
        if (frame && telemetry::RtSampleAvailable(frame->scene.stages.status)) {
            const auto& stage=frame->scene.stages.values[telemetry::RtStageIndex(telemetry::RtStage::CharacterSkin)];
            std::snprintf(skin,sizeof(skin),"%.4f",double(stage.durationNanoseconds)/1.0e6);
        }
        const auto line=sim.chapterDialogue.line;
        const auto& cue=gameplay::dialogue::Spec(line);
        char json[sizeof(Page::json)];
        const auto n=std::snprintf(json,sizeof(json),
            "{\"schema\":1,\"sample_ms\":%llu,\"simulation_tick\":%llu,\"paused\":%s,"
            "\"player_xz\":[%.4f,%.4f],\"yaw\":%.5f,\"pitch\":%.5f,\"cue\":\"%s\",\"speaker\":\"%s\","
            "\"rt_presented\":%s,\"completed_submission\":%llu,\"render_tick\":%llu,"
            "\"backend\":\"%s\",\"render_size\":[%u,%u],\"output_size\":[%u,%u],"
            "\"application_frame_ms\":%.3f,\"gpu_ms\":%s,\"character_skin_cpu_ms\":%s}",
            now,static_cast<unsigned long long>(sim.tickIndex),paused?"true":"false",
            sim.playerX,sim.playerZ,sim.playerYawRadians,sim.playerPitchRadians,
            line==gameplay::dialogue::Line::None?"":cue.stableId,line==gameplay::dialogue::Line::None?"":cue.speaker,
            frame?"true":"false",frame?static_cast<unsigned long long>(frame->identity.submitted.submissionSerial):0ull,
            frame?static_cast<unsigned long long>(frame->identity.submitted.frame.simulationTick):0ull,
            frame?telemetry::RtExecutionModeName(frame->scene.pipeline.executionMode):"unavailable",
            dimensions?dimensions->internalWidth:0,dimensions?dimensions->internalHeight:0,
            dimensions?dimensions->outputWidth:0,dimensions?dimensions->outputHeight:0,frameMs,gpu,skin);
        if (n<=0 || static_cast<size_t>(n)>=sizeof(json)) return;
        InterlockedIncrement(&page_->revision);
        std::memcpy(page_->json,json,n);
        page_->length=static_cast<unsigned>(n);
        InterlockedIncrement(&page_->revision);
    }
};
}
