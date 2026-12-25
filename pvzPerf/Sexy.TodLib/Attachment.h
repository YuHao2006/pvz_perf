#pragma once
#include "ConstEnums.h"
#include "Reanimator.h"
#include "TodParticle.h"

inline constexpr unsigned MAX_EFFECTS_PER_ATTACHMENT = 16;

struct ParticleFade
{
    int sourceSlot = -1;
    unsigned targetDefinition = 0;
};

AttachReanim* FirstReanim(AttachReanimID head);
TodParticleCluster* FirstParticle(AttachParticleID head);
Reanimation* FindReanimAttachment(AttachReanimID head);
AttachReanim* LinkReanim(AttachmentHeads& owner, Reanimation* animation, float x, float y);
TodParticleCluster* LinkParticle(AttachmentHeads& owner, ParticleClusterID cluster, float x, float y);
bool IsFullOfAttachments(AttachmentHeads& owner);

void AttachmentRebaseClock(const AttachmentHeads& owner, std::int64_t previous, std::int64_t now);
void AttachmentPropogateColor(const AttachmentHeads& owner, const Color& color, bool additive,
    const Color& additiveColor, bool overlay, const Color& overlayColor);
void AttachmentUpdateAt(AttachmentHeads& owner, std::int64_t nowNs, std::uint64_t deltaNs);
void AttachmentUpdateAndMoveAt(AttachmentHeads& owner, float x, float y, std::int64_t nowNs, std::uint64_t deltaNs);
void AttachmentUpdateAndSetMatrixAt(AttachmentHeads& owner, const SexyTransform2D& matrix,
    std::int64_t nowNs, std::uint64_t deltaNs);
void AttachmentSetMatrix(const AttachmentHeads& owner, const SexyTransform2D& matrix);
void DrawAttachedReanims(AttachReanimID head, Graphics* g, bool hidden);
void DrawAttachedParticles(AttachParticleID head, Graphics* g, bool hidden, std::int64_t nowNs);
void AttachmentDetach(AttachmentHeads& owner, std::int64_t previous, std::int64_t now, ParticleFade fade = {});
void AttachmentParticleTypeDie(AttachParticleID head, ParticleEffect type);
void AttachmentReanimTypeDie(AttachReanimID head, ReanimationType type);
void AttachmentDie(AttachmentHeads& owner);
