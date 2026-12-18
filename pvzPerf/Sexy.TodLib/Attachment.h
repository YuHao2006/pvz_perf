#pragma once
#include "ConstEnums.h"
#include "generated/ParticleEmitterName.h"
#include "DataArray.h"
#include "TodCommon.h"
#include "misc/SexyMatrix.h"

namespace Sexy
{
    class Graphics;
}
using namespace Sexy;

#define MAX_EFFECTS_PER_ATTACHMENT 16
inline constexpr unsigned ATTACH_EFFECT_CAPACITY = 2048;

class Reanimation;
class TodParticleCluster;

class AttachEffect
{
public:
    unsigned int            mEffectID;
    EffectType              mEffectType;
    SexyTransform2D         mOffset;
    bool                    mDontDrawIfParentHidden;
    bool                    mDontPropogateColor;

    // Only the head stores the live count. Zero marks a run for reclamation.
    std::uint8_t            mNumEffects = 0;

    AttachEffect&           EffectAt(int index);
    const AttachEffect&     EffectAt(int index) const;
    void                    UpdateAt(std::int64_t nowNs, std::uint64_t deltaNs);
    void                    RebaseClock(std::int64_t previousNowNs, std::int64_t nowNs);
    void                    SetPosition(const SexyVector2& thePosition);
    void                    SetMatrix(const SexyTransform2D& theMatrix);
    void                    OverrideColor(const Color& theColor);
    void                    OverrideScale(float theScale);
    void                    Draw(Graphics* g, bool theParentHidden, std::int64_t nowNs);
    void                    AttachmentDie();
    void                    Detach(std::int64_t previousNowNs, std::int64_t nowNs);
    void                    CrossFade(ParticleEmitterName theName, std::int64_t nowNs);
    void                    CrossFade(ParticleEmitterNameRange theRange, std::int64_t nowNs);
    void                    PropogateColor(const Color& theColor, bool theEnableAdditiveColor, const Color& theAdditiveColor, bool theEnableOverlayColor, const Color& theOverlayColor);
};

using AttachmentPool = DataArray<AttachEffect, ATTACH_EFFECT_CAPACITY, MAX_EFFECTS_PER_ATTACHMENT>;
static_assert(sizeof(AttachEffect) == 48);

inline AttachEffect& AttachEffect::EffectAt(int index)
{
    return AttachmentPool::DataArrayRunItem(*this, index);
}

inline const AttachEffect& AttachEffect::EffectAt(int index) const
{
    return AttachmentPool::DataArrayRunItem(*this, index);
}

// For object-owned effects. Track owners use Reanimation's attachment methods to activate the track.
AttachEffect*               AttachReanim(AttachmentID& theAttachmentID, Reanimation* theReanimation, float theOffsetX, float theOffsetY, unsigned capacity = 2);
AttachEffect*               AttachParticle(AttachmentID& theAttachmentID, TodParticleCluster* theParticleCluster, float theOffsetX, float theOffsetY, unsigned capacity = 2);
/*inline*/ void             AttachmentPropogateColor(AttachmentID& theAttachmentID, const Color& theColor, bool theEnableAdditiveColor, const Color& theAdditiveColor, bool theEnableOverlayColor, const Color& theOverlayColor);
/*inline*/ void             AttachmentOverrideColor(AttachmentID& theAttachmentID, const Color& theColor);
/*inline*/ void             AttachmentOverrideScale(AttachmentID& theAttachmentID, float theScale);
void                        AttachmentUpdateAndMoveAt(AttachmentID& theAttachmentID, float theX, float theY, std::int64_t nowNs, std::uint64_t deltaNs);
void                        AttachmentUpdateAndSetMatrixAt(AttachmentID& theAttachmentID, SexyTransform2D& theMatrix, std::int64_t nowNs, std::uint64_t deltaNs);
/*inline*/ void             AttachmentDraw(AttachmentID& theAttachmentID, Graphics* g, bool theParentHidden, std::int64_t nowNs);
/*inline*/ void             AttachmentDetach(AttachmentID& theAttachmentID, std::int64_t previousNowNs, std::int64_t nowNs);
/*inline*/ void             AttachmentDetachCrossFadeParticleType(AttachmentID& theAttachmentID, ParticleEffect theParticleEffect);
/*inline*/ void             AttachmentDetachCrossFadeParticleType(AttachmentID& theAttachmentID, ParticleEffect theParticleEffect, ParticleEmitterName theName, std::int64_t nowNs);
/*inline*/ void             AttachmentDetachCrossFadeParticleType(AttachmentID& theAttachmentID, ParticleEffect theParticleEffect, ParticleEmitterNameRange theRange, std::int64_t nowNs);
/*inline*/ void             AttachmentReanimTypeDie(AttachmentID& theAttachmentID, ReanimationType theReanimType);
/*inline*/ void             AttachmentDie(AttachmentID& theAttachmentID);
/*inline*/ void             AttachmentCrossFade(AttachmentID& theAttachmentID, ParticleEmitterName theName, std::int64_t nowNs);
/*inline*/ void             AttachmentCrossFade(AttachmentID& theAttachmentID, ParticleEmitterNameRange theRange, std::int64_t nowNs);
AttachEffect*               FindFirstAttachment(AttachmentID& theAttachmentID);
Reanimation*                FindReanimAttachment(AttachmentID& theAttachmentID);
AttachEffect*               CreateEffectAttachment(AttachmentID& theAttachmentID, EffectType theEffectType, unsigned int theDataID, float theOffsetX, float theOffsetY, unsigned capacity = MAX_EFFECTS_PER_ATTACHMENT);
/*inline*/ bool             IsFullOfAttachments(AttachmentID& theAttachmentID);

class AttachmentHolder
{
public:
    AttachmentPool mAttachments;
    void InitializeHolder();
    void FreeAll();
};
