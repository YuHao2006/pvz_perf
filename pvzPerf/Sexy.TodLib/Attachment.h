#pragma once
#include "ConstEnums.h"
#include "Reanimator.h"
#include "TodParticle.h"

struct ParticleFade
{
    int sourceSlot = -1;
    unsigned targetDefinition = 0;
};

namespace AttachmentHandle
{
    inline constexpr std::uint32_t Particle = 1u << 20;
    inline constexpr unsigned ShotOwner = 1u << 25;
    inline constexpr unsigned PickupOwner = 1u << 26;
    inline constexpr std::uint32_t Track = 1u << 24;
    std::uint32_t AnimationSlot(std::uint32_t handle);
    std::uint32_t ParticleSlot(std::uint32_t handle);
    AttachEffect& TrackList(unsigned slot);
}

unsigned FirstAnimationSlot(const AttachEffect* list);
AttachReanim* FirstReanim(const AttachEffect* list);
TodParticleCluster* FirstParticle(const AttachEffect* list);
Reanimation* FindReanimAttachment(const AttachEffect* list);
AttachReanim* LinkReanim(AttachmentRef& owner, ReanimationID id, float x, float y, unsigned trackSlot = UINT32_MAX);
TodParticleCluster* LinkParticle(AttachmentRef& owner, ParticleClusterID cluster, float x, float y, unsigned trackSlot = UINT32_MAX);
AttachReanim* LinkReanim(SmallAttachmentGroup& list, ReanimationID id, float x, float y, unsigned trackSlot);
TodParticleCluster* LinkParticle(SmallAttachmentGroup& list, ParticleClusterID cluster, float x, float y, unsigned trackSlot);
AttachReanim* LinkReanim(SingleAttachment& owner, ReanimationID id, float x, float y, unsigned slot = UINT32_MAX);
TodParticleCluster* LinkParticle(SingleAttachment& owner, ParticleClusterID cluster, float x, float y, unsigned slot = UINT32_MAX);
// Single-owner operations use raw slots. FIREBALL is the only animated projectile.
TodParticleCluster* UpdateAttachedParticle(SingleAttachment& child, std::int64_t nowNs, std::uint64_t deltaNs);
void ReleaseAttachedParticle(SingleAttachment& child);
void ReleaseAttachedParticle(SingleAttachment& child, ParticleEffect type);
void DetachParticle(SingleAttachment& child, std::int64_t previous, std::int64_t now, ParticleFade fade);
void ReleaseAttachedAnimation(SingleAttachment& child);
bool IsFullOfAttachments(const AttachmentRef& owner);
void UnlinkAnimation(unsigned parent, unsigned slot);
void UnlinkParticle(unsigned parent, unsigned slot);

void AttachmentRebaseClock(const AttachEffect* list, std::int64_t previous, std::int64_t now);
void AttachmentPropogateColor(const AttachEffect* list, const Color& color, bool additive,
    const Color& additiveColor, bool overlay, const Color& overlayColor);
void AttachmentUpdateAt(AttachEffect* list, std::int64_t nowNs, std::uint64_t deltaNs);
void AttachmentUpdateAndMoveAt(AttachEffect* list, float x, float y, std::int64_t nowNs, std::uint64_t deltaNs);
void AttachmentUpdateAndSetMatrixAt(AttachEffect* list, const SexyTransform2D& matrix,
    std::int64_t nowNs, std::uint64_t deltaNs, const Reanimation* colorSource);
void AttachmentSetMatrix(const AttachEffect* list, const SexyTransform2D& matrix);
void DrawAttachments(const AttachEffect* list, Graphics* g, bool hidden, std::int64_t nowNs);
void AttachmentDetach(AttachEffect* list, std::int64_t previous, std::int64_t now, ParticleFade fade = {});
void AttachmentParticleTypeDie(AttachEffect* list, ParticleEffect type);
void AttachmentReanimTypeDie(AttachEffect* list, ReanimationType type);
void AttachmentDie(AttachEffect* list);
