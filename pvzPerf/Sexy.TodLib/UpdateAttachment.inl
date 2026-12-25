#pragma once
#include "Attachment.h"
#include "EffectPools.h"

// Child callbacks may recursively release their own descendants. Read the
// successor first and let the owning pool unlink each expired node once.
template<class UpdateAnimation>
inline void UpdateAttachmentEffects(AttachmentHeads& owner, std::int64_t nowNs,
    std::uint64_t deltaNs, UpdateAnimation updateAnimation)
{
    for (auto* node = FirstReanim(owner.reanim); node; )
    {
        auto* next = node->Next();
        auto& child = node->mAnimation;
        if (updateAnimation(child, nowNs, deltaNs))
            Effects::animations->Release(Effects::animations->IDOf(&child));
        node = next;
    }
    for (auto* node = FirstParticle(owner.particle); node; )
    {
        auto* next = node->Next();
        if (node->Update(deltaNs, nowNs, nowNs - static_cast<std::int64_t>(deltaNs)))
            Effects::particles->FreeParticleCluster(node->ID());
        node = next;
    }
}
