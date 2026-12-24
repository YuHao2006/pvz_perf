#pragma once
#include "TodDebug.h"
#include "Attachment.h"
#include "Reanimator.h"
#include "TodParticle.h"
#include "EffectSystem.h"

template<class UpdateAnimation>
inline AttachEffect* UpdateAttachmentEffects(AttachmentID& owner, std::int64_t nowNs,
    std::uint64_t deltaNs, UpdateAnimation updateAnimation)
{
	TOD_ASSERT(Effects::attachments);

    auto& attachments = *Effects::attachments;
    auto* aAttachEffect = attachments.Find(owner);
    if (!aAttachEffect)
    {
        owner = ATTACHMENTID_NULL;
        return nullptr;
    }
    AttachEffect* previous = nullptr;
    while (aAttachEffect)
    {
		bool isEmpty = true;
		switch (aAttachEffect->mEffectType)
		{
		case EffectType::EFFECT_PARTICLE:
		{
			TodParticleCluster* aParticleCluster = Effects::particles->FindCluster(aAttachEffect->mEffectID);
			if (aParticleCluster)
			{
				isEmpty = aParticleCluster->Update(deltaNs, nowNs, nowNs - static_cast<std::int64_t>(deltaNs));
				if (isEmpty)
				{
					aAttachEffect->mEffectID = PARTICLECLUSTERID_NULL;
					Effects::particles->FreeParticleCluster(aParticleCluster->ID());
				}
			}
			break;
		}

		case EffectType::EFFECT_TRAIL:
			// Trail 系统已退役：池恒空，此类型不可能再出现。保持与空池一致的
			// 语义（效果视为已消亡，从附件中移除）。
			break;

		case EffectType::EFFECT_REANIM:
		{
            auto& holder = *Effects::animations;
            const auto id = aAttachEffect->mEffectID;
            if (auto* child = holder.Find(id))
            {
                isEmpty = updateAnimation(*child, nowNs, deltaNs);
                if (isEmpty)
                {
                    aAttachEffect->mEffectID = REANIMATIONID_NULL;
                    holder.ReleaseOwned(id);
                }
            }
			break;
		}


		default:
			TOD_ASSERT(false);
			break;
		}

        if (isEmpty)
            aAttachEffect = attachments.Unlink(owner, previous, *aAttachEffect);
        else
        {
            previous = aAttachEffect;
            aAttachEffect = aAttachEffect->Next();
        }
    }
    return owner == ATTACHMENTID_NULL ? nullptr : &attachments.mAttachments[owner];
}
