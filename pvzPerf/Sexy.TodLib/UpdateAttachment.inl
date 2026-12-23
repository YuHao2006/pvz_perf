#pragma once
#include "TodDebug.h"
#include "Attachment.h"
#include "Reanimator.h"
#include "TodParticle.h"
#include "EffectSystem.h"

template<class UpdateAnimation>
inline bool UpdateAttachmentEffects(AttachEffect& effects, std::int64_t nowNs,
    std::uint64_t deltaNs, UpdateAnimation updateAnimation)
{
	TOD_ASSERT(gEffectSystem);

	for (int i = 0; i < effects.mNumEffects; i++)
	{
		AttachEffect* aAttachEffect = &effects.EffectAt(i);
		bool isEmpty = true;
		switch (aAttachEffect->mEffectType)
		{
		case EffectType::EFFECT_PARTICLE:
		{
			TodParticleCluster* aParticleCluster = gEffectSystem->mParticleHolder->FindCluster(aAttachEffect->mEffectID);
			if (aParticleCluster && !aParticleCluster->IsDead())
			{
				isEmpty = aParticleCluster->Update(deltaNs, nowNs, nowNs - static_cast<std::int64_t>(deltaNs));
				if (isEmpty)
					aParticleCluster->MarkDead();
			}
			break;
		}

		case EffectType::EFFECT_TRAIL:
			// Trail 系统已退役：池恒空，此类型不可能再出现。保持与空池一致的
			// 语义（效果视为已消亡，从附件中移除）。
			break;

		case EffectType::EFFECT_REANIM:
		{
            auto& holder = *gEffectSystem->mReanimationHolder;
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
		{
			const int count = effects.mNumEffects;
			for (int j = i + 1; j < count; ++j)
				effects.EffectAt(j - 1) = effects.EffectAt(j);
			--i;
			effects.mNumEffects = static_cast<std::uint8_t>(count - 1);
		}
	}
	return effects.mNumEffects == 0;
}
