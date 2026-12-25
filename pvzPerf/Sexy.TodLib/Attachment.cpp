#include "Attachment.h"
#include "EffectPools.h"
#include "UpdateAttachment.inl"

AttachmentHeads::operator bool() const noexcept
{
    return reanim != AttachReanimID::None || particle != AttachParticleID::None;
}

AttachReanim* FirstReanim(AttachReanimID head)
{
    if (head == AttachReanimID::None) return nullptr;
    const auto slot = static_cast<unsigned>(head);
    auto& pool = Effects::animations->mAttached;
    return pool.IsAllocated(slot) ? &pool[slot] : nullptr;
}

TodParticleCluster* FirstParticle(AttachParticleID head)
{
    if (head == AttachParticleID::None) return nullptr;
    auto* cluster = Effects::particles->FindCluster(static_cast<unsigned>(head));
    return cluster && cluster->mIncoming ? cluster : nullptr;
}

AttachReanim* AttachReanim::Next() const
{
    return mNext == AttachReanimID::None ? nullptr :
        &mAnimation.mReanimationHolder->mAttached[static_cast<unsigned>(mNext)];
}

// The incoming link is either the stable owner's head or the predecessor's
// next field. Explicit removal (e.g. EndBlink) works even with a paused parent.
void AttachReanim::Unlink()
{
    if (!mIncoming) return;
    *mIncoming = mNext;
    if (auto* next = Next()) next->mIncoming = mIncoming;
    mIncoming = nullptr;
    mNext = AttachReanimID::None;
}

Reanimation* FindReanimAttachment(AttachReanimID head)
{
    auto* node = FirstReanim(head);
    return node ? &node->mAnimation : nullptr;
}

namespace
{
// Both chains share the limit. Insertion is rare and never moves live nodes.
struct Tails
{
    AttachReanimID* reanim;
    AttachParticleID* particle;
    unsigned count = 0;
};

Tails FindTails(AttachmentHeads& owner)
{
    Tails tails{&owner.reanim, &owner.particle};
    for (auto* node = FirstReanim(owner.reanim); node; node = node->Next())
    {
        tails.reanim = &node->mNext;
        ++tails.count;
    }
    for (auto* node = FirstParticle(owner.particle); node; node = node->Next())
    {
        tails.particle = &node->mNext;
        ++tails.count;
    }
    return tails;
}
}

bool IsFullOfAttachments(AttachmentHeads& owner)
{
    return FindTails(owner).count >= MAX_EFFECTS_PER_ATTACHMENT;
}

AttachReanim* LinkReanim(AttachmentHeads& owner, Reanimation* animation, float x, float y)
{
    if (!animation) return nullptr;
    auto& holder = *Effects::animations;
    const auto slot = holder.IndexOf(animation);
    if (slot < holder.Capacity || slot >= holder.PlantBase || holder.IsIndependent(*animation))
        return nullptr;
    const auto local = slot - holder.Capacity;
    auto& node = holder.mAttached[local];
    if (node.mIncoming) return nullptr;
    const auto tails = FindTails(owner);
    if (tails.count >= MAX_EFFECTS_PER_ATTACHMENT)
    {
        holder.Release(holder.PackedID(slot));
        return nullptr;
    }
    node.mOffset.LoadIdentity();
    node.mOffset.m02 = x;
    node.mOffset.m12 = y;
    node.mIncoming = tails.reanim;
    *tails.reanim = static_cast<AttachReanimID>(local);
    return &node;
}

TodParticleCluster* LinkParticle(AttachmentHeads& owner, ParticleClusterID id, float x, float y)
{
    auto& holder = *Effects::particles;
    auto* cluster = holder.FindCluster(id);
    if (!cluster || cluster->mIncoming || !cluster->mIsAttachment || cluster->mDrawAsCutsceneParticle)
        return nullptr;
    const auto tails = FindTails(owner);
    if (tails.count >= MAX_EFFECTS_PER_ATTACHMENT)
    {
        holder.FreeParticleCluster(id);
        return nullptr;
    }
    cluster->mOffset = SexyVector2(x, y);
    cluster->mIncoming = tails.particle;
    *tails.particle = static_cast<AttachParticleID>(id);
    return cluster;
}

void AttachmentUpdateAt(AttachmentHeads& owner, std::int64_t nowNs, std::uint64_t deltaNs)
{
    UpdateAttachmentEffects(owner, nowNs, deltaNs, [](Reanimation& child, auto now, auto delta) {
        return child.UpdateAt(now, delta);
    });
}

void AttachmentUpdateAndMoveAt(AttachmentHeads& owner, float x, float y,
    std::int64_t nowNs, std::uint64_t deltaNs)
{
    if (!owner) return;
    AttachmentUpdateAt(owner, nowNs, deltaNs);
    for (auto* node = FirstReanim(owner.reanim); node; node = node->Next())
    {
        const auto position = node->mOffset * SexyVector2(x, y);
        node->mAnimation.mOverlayMatrix.m02 = position.x;
        node->mAnimation.mOverlayMatrix.m12 = position.y;
    }
    for (auto* node = FirstParticle(owner.particle); node; node = node->Next())
        node->SystemMove(x + node->mOffset.x, y + node->mOffset.y);
}

void AttachmentSetMatrix(const AttachmentHeads& owner, const SexyTransform2D& matrix)
{
    for (auto* node = FirstReanim(owner.reanim); node; node = node->Next())
        node->mAnimation.mOverlayMatrix = matrix * node->mOffset;
    for (auto* node = FirstParticle(owner.particle); node; node = node->Next())
    {
        const auto position = matrix * node->mOffset;
        node->SystemMove(position.x, position.y);
    }
}

void AttachmentUpdateAndSetMatrixAt(AttachmentHeads& owner, const SexyTransform2D& matrix,
    std::int64_t nowNs, std::uint64_t deltaNs)
{
    AttachmentUpdateAt(owner, nowNs, deltaNs);
    AttachmentSetMatrix(owner, matrix);
}

void AttachmentRebaseClock(const AttachmentHeads& owner, std::int64_t previous, std::int64_t now)
{
    for (auto* node = FirstReanim(owner.reanim); node; node = node->Next())
        node->mAnimation.RebaseTime(now);
    for (auto* node = FirstParticle(owner.particle); node; node = node->Next())
        node->RebaseClock(previous, now);
}

void AttachmentPropogateColor(const AttachmentHeads& owner, const Color& color, bool additive,
    const Color& additiveColor, bool overlay, const Color& overlayColor)
{
    if (!owner) return;
    for (auto* node = FirstReanim(owner.reanim); node; node = node->Next())
    {
        if (node->mDontPropogateColor) continue;
        auto& child = node->mAnimation;
        child.mColorOverride = color;
        child.mExtraAdditiveColor = additiveColor;
        child.mEnableExtraAdditiveDraw = additive;
        child.mExtraOverlayColor = overlayColor;
        child.mEnableExtraOverlayDraw = overlay;
        child.PropogateColorToAttachments();
    }
    for (auto* node = FirstParticle(owner.particle); node; node = node->Next())
    {
        if (node->mDontPropogateColor) continue;
        for (auto& emitter : node->Emitters())
        {
            emitter.mColorOverride = color;
            emitter.mExtraAdditiveDrawOverride = additive;
        }
    }
}

void DrawAttachedReanims(AttachReanimID head, Graphics* g, bool hidden)
{
    for (auto* node = FirstReanim(head); node; node = node->Next())
        if (!hidden || !node->mDontDrawIfParentHidden)
            node->mAnimation.Draw(g);
}

void DrawAttachedParticles(AttachParticleID head, Graphics* g, bool hidden, std::int64_t nowNs)
{
    for (auto* node = FirstParticle(head); node; node = node->Next())
        if (!hidden || !node->mDontDrawIfParentHidden)
            node->Draw(g, nowNs);
}

void AttachmentDetach(AttachmentHeads& owner, std::int64_t previous, std::int64_t now, ParticleFade fade)
{
    while (auto* node = FirstReanim(owner.reanim))
    {
        auto& child = node->mAnimation;
        node->Unlink();
        auto& holder = *child.mReanimationHolder;
        holder.InsertIndependent(holder.IDOf(&child));
        child.RebaseTime(holder.mVisualTimeNs);
    }
    while (auto* cluster = FirstParticle(owner.particle))
    {
        if (cluster->mIncoming != &owner.particle) break;
        cluster->Unlink();
        if (fade.sourceSlot >= 0)
            cluster->FadeEmitterTo(fade.sourceSlot, fade.targetDefinition, now);
        cluster->RebaseClock(previous, now);
        cluster->ReturnToScene();
    }
    owner.particle = AttachParticleID::None;
}

void AttachmentReanimTypeDie(AttachReanimID head, ReanimationType type)
{
    for (auto* node = FirstReanim(head); node; )
    {
        auto* next = node->Next();
        if (node->mAnimation.mReanimationType == type)
            Effects::animations->Release(Effects::animations->IDOf(&node->mAnimation));
        node = next;
    }
}

void AttachmentParticleTypeDie(AttachParticleID head, ParticleEffect type)
{
    for (auto* node = FirstParticle(head); node; )
    {
        auto* next = node->Next();
        if (node->Definition() == &GeneratedDefinitions::Particles[type])
            Effects::particles->FreeParticleCluster(node->ID());
        node = next;
    }
}

void AttachmentDie(AttachmentHeads& owner)
{
    // Only the incoming link owns the child. A stale copy of a slot cannot
    // release a replacement, including during partial save restoration.
    if (owner.reanim != AttachReanimID::None)
    {
        while (auto* node = FirstReanim(owner.reanim))
        {
            if (node->mIncoming != &owner.reanim) break;
            Effects::animations->Release(Effects::animations->IDOf(&node->mAnimation));
        }
        owner.reanim = AttachReanimID::None;
    }
    if (owner.particle != AttachParticleID::None)
    {
        while (auto* node = FirstParticle(owner.particle))
        {
            if (node->mIncoming != &owner.particle) break;
            Effects::particles->FreeParticleCluster(node->ID());
        }
        owner.particle = AttachParticleID::None;
    }
}
