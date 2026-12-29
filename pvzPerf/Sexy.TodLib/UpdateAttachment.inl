#pragma once
#include "Attachment.h"
#include "EffectPools.h"

inline void SetAttachmentColor(Reanimation& child, const Color& color, bool additive,
    const Color& additiveColor, bool overlay, const Color& overlayColor)
{
    child.mColorOverride = color;
    child.mExtraAdditiveColor = additiveColor;
    child.mEnableExtraAdditiveDraw = additive;
    child.mExtraOverlayColor = overlayColor;
    child.mEnableExtraOverlayDraw = overlay;
}

inline void SetAttachmentColor(TodParticleCluster& cluster, const Color& color, bool additive)
{
    for (auto& emitter : cluster.Emitters())
    {
        emitter.mColorOverride = color;
        emitter.mExtraAdditiveDrawOverride = additive;
    }
}
