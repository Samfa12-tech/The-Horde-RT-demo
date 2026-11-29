#pragma once
#include "gameplay/dialogue/ChapterDialogue.h"
#include "gameplay/dialogue/HeadNeckAttention.h"
#include <algorithm>
#include <cmath>

namespace horde::gameplay::dialogue {
struct CompanionActingPose {
    float headPitch=0,headYaw=0,chestPitch=0;
    HeadNeckAttentionPose headAttention{};
    bool recognitionActive=false;
    bool operator==(const CompanionActingPose&) const=default;
};
// Model-space inclination at the last frame of Kit|hearth_sit.
inline constexpr float kTavernSeatedHeadRestPitch=.105f;

inline bool HearthTableBeat(const Snapshot& speech) {
    return speech.line == Line::TavernLimit || speech.line == Line::TavernWork ||
        (speech.line == Line::None && speech.hearthLinesResolved == kHearthLines.size() - 1);
}

// Transient 60 Hz presentation state. Story, route, speech completion and saves
// remain authoritative elsewhere; an animation can never accept lantern proof.
class CompanionActing {
public:
    const CompanionActingPose& State() const {return state_;}
    void Reset() {state_={};recognitionSeconds_=-1;}
    void Step(float seconds,const Snapshot& speech,bool exterior,bool alive,
              bool grounded,bool walking,bool freshVisibleProof,bool seated=false,
              std::optional<Tuple> lookTargetFromHead={},HeadNeckAttentionPose attention={}) {
        if(speech.paused || !std::isfinite(seconds) || seconds<=0)return;
        const float dt=std::min(seconds,.05f);
        const bool body=exterior && alive && grounded;
        if(!body)recognitionSeconds_=-1;
        // Only the live director's false->true proof transaction supplies this
        // edge. Restoring an accepted story/active line never supplies it.
        else if(freshVisibleProof && speech.proofAccepted)recognitionSeconds_=0;
        float recognition=0;
        if(recognitionSeconds_>=0) {
            recognitionSeconds_+=dt;
            if(recognitionSeconds_>=1.2f)recognitionSeconds_=-1;
            else recognition=std::sin(3.14159265359f*recognitionSeconds_/1.2f);
        }
        state_.recognitionActive=recognitionSeconds_>=0;
        float headPitch=0,headYaw=0,chestPitch=0;
        // Grate/rescue calls remain unseen; Keeper speech never animates Kit.
        const bool standingLine=!seated && speech.line>=Line::ReunionQuestion && speech.line<=Line::FlaskTopup;
        const bool seatedLine=seated && (speech.line==Line::TavernLimit || speech.line==Line::TavernWork ||
            speech.line==Line::TavernIntroduce || speech.line==Line::TavernHoardAnswer || IsKitTreasureTalkLine(speech.line) ||
            (IsTavernLanternLine(speech.line) && !IsTavernLanternVoice(speech.line)));
        const bool listening=seated && IsTavernLanternVoice(speech.line);
        const bool tableBeat = seated && HearthTableBeat(speech);
        float glance = tableBeat && speech.line == Line::None ? 1.f : 0.f;
        const auto ease=[](float value) {
            const float x=std::clamp(value,0.f,1.f);return x*x*(3.f-2.f*x);
        };
        if(body && (standingLine || seatedLine || listening) &&
           std::isfinite(speech.elapsed) && std::isfinite(speech.duration) && speech.duration>0) {
            const float t=std::clamp(speech.elapsed,0.0f,speech.duration);
            const float edge=std::clamp(std::min(t,speech.duration-t)/.2f,0.0f,1.0f);
            const float envelope=edge*edge*(3-2*edge)*(walking?.4f:1.0f);
            headPitch=listening?0.f:static_cast<float>(.035*std::sin(double(t)*5)*envelope);
            headYaw=listening?0.f:static_cast<float>(.025*std::sin(double(t)*2.3)*envelope);
            chestPitch=walking || seated ? 0 : static_cast<float>(.012*std::sin(double(t)*3.1)*envelope);
            const float progress = t / speech.duration;
            if (speech.line == Line::TavernLimit && tableBeat)
                glance = ease((progress - .82f) / .18f);
            else if (speech.line == Line::TavernWork && tableBeat)
                glance = ease((.45f - progress) / .28f);
            else if (speech.line == Line::TavernIntroduce || IsTavernLanternLine(speech.line))
                glance = ease((progress - .35f) / .20f) * ease((.88f - progress) / .19f);
        }
        if (body && seated && glance > 0.f && lookTargetFromHead) {
            const auto& target = *lookTargetFromHead;
            if (std::isfinite(target.x) && std::isfinite(target.y) && std::isfinite(target.z) && target.z > .1f) {
                const float pitch = std::atan2(-target.y, std::hypot(target.x, target.z));
                const float yawLimit = tableBeat ? .67f : .47f;
                headPitch = std::lerp(headPitch, std::clamp(pitch - kTavernSeatedHeadRestPitch, -.24f, .35f), glance);
                headYaw = std::lerp(headYaw, std::clamp(std::atan2(target.x, target.z), -yawLimit, yawLimit), glance);
            }
        }
        headPitch+=.14f*recognition;chestPitch+=.035f*recognition;
        const auto approach=[dt](float from,float to,float speed){return from+std::clamp(to-from,-speed*dt,speed*dt);};
        state_.headPitch=approach(state_.headPitch,headPitch,.65f);
        state_.headYaw=approach(state_.headYaw,headYaw,seated?.70f:.35f);
        state_.chestPitch=approach(state_.chestPitch,chestPitch,.25f);
        state_.headAttention=attention;
    }
private:
    CompanionActingPose state_{};
    float recognitionSeconds_=-1;
};
} // namespace horde::gameplay::dialogue
