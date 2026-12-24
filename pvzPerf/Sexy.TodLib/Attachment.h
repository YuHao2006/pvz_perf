#pragma once
#include "ConstEnums.h"
#include "ObjectPool.h"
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

struct ParticleFade
{
    int sourceSlot = -1;
    unsigned targetDefinition = 0;
};

class AttachEffect
{
public:
    unsigned int            mEffectID;
    EffectType              mEffectType;
    SexyTransform2D         mOffset;
    bool                    mDontDrawIfParentHidden : 1 = false;
    bool                    mDontPropogateColor : 1 = false;
    std::uint8_t            mNumEffects = 0; // Only the head carries the chain length.
    std::uint16_t           mNext = UINT16_MAX;

    AttachEffect*           Next() const;
    void                    RebaseClock(std::int64_t previousNowNs, std::int64_t nowNs);
    void                    SetPosition(const SexyVector2& thePosition);
    void                    SetMatrix(const SexyTransform2D& theMatrix);
    void                    Draw(Graphics* g, bool theParentHidden, std::int64_t nowNs);
    void                    DrawSingle(Graphics* g, bool theParentHidden, std::int64_t nowNs);
    void                    AttachmentDie();
    void                    Detach(std::int64_t previousNowNs, std::int64_t nowNs, ParticleFade fade);
    void                    PropogateColor(const Color& theColor, bool theEnableAdditiveColor, const Color& theAdditiveColor, bool theEnableOverlayColor, const Color& theOverlayColor);
};

using AttachmentPool = ObjectPool<AttachEffect, ATTACH_EFFECT_CAPACITY>;
static_assert(sizeof(AttachEffect) == 48);

// For object-owned effects. Track owners use Reanimation's attachment methods to activate the track.
AttachEffect*               AttachReanim(AttachmentID& theAttachmentID, Reanimation* theReanimation, float theOffsetX, float theOffsetY);
AttachEffect*               AttachParticle(AttachmentID& theAttachmentID, ParticleClusterID theParticleCluster, float theOffsetX, float theOffsetY);
/*inline*/ void             AttachmentPropogateColor(AttachmentID& theAttachmentID, const Color& theColor, bool theEnableAdditiveColor, const Color& theAdditiveColor, bool theEnableOverlayColor, const Color& theOverlayColor);
AttachEffect*               AttachmentUpdateAt(AttachmentID& id, std::int64_t nowNs, std::uint64_t deltaNs);
void                        AttachmentUpdateAndMoveAt(AttachmentID& theAttachmentID, float theX, float theY, std::int64_t nowNs, std::uint64_t deltaNs);
void                        AttachmentUpdateAndSetMatrixAt(AttachmentID& theAttachmentID, SexyTransform2D& theMatrix, std::int64_t nowNs, std::uint64_t deltaNs);
/*inline*/ void             AttachmentDraw(AttachmentID& theAttachmentID, Graphics* g, bool theParentHidden, std::int64_t nowNs);
/*inline*/ void             AttachmentDetach(AttachmentID& theAttachmentID, std::int64_t previousNowNs, std::int64_t nowNs, ParticleFade fade = {});
void                        AttachmentParticleTypeDie(AttachmentID& theAttachmentID, ParticleEffect theParticleEffect);
/*inline*/ void             AttachmentReanimTypeDie(AttachmentID& theAttachmentID, ReanimationType theReanimType);
/*inline*/ void             AttachmentDie(AttachmentID& theAttachmentID);
AttachEffect*               FindFirstAttachment(AttachmentID& theAttachmentID);
Reanimation*                FindReanimAttachment(AttachmentID& theAttachmentID);
AttachEffect*               CreateEffectAttachment(AttachmentID& theAttachmentID, EffectType theEffectType, unsigned int theDataID, float theOffsetX, float theOffsetY);
/*inline*/ bool             IsFullOfAttachments(AttachmentID& theAttachmentID);

class AttachmentHolder
{
public:
    AttachmentPool mAttachments;
    AttachEffect* Find(unsigned id);
    AttachEffect* Unlink(AttachmentID& id, AttachEffect* previous, AttachEffect& current);
    void FreeAll();
};
