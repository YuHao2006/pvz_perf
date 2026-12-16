#include "TodDebug.h"
#include "Attachment.h"
#include "Reanimator.h"
#include "TodParticle.h"
#include "EffectSystem.h"
#include "graphics/Graphics.h"

//0x404490
void AttachEffect::UpdateAt(std::int64_t nowNs, std::uint64_t deltaNs)
{
	TOD_ASSERT(gEffectSystem);

	for (int i = 0; i < mNumEffects; i++)
	{
		AttachEffect* aAttachEffect = &EffectAt(i);
		bool isEmpty = true;
		switch (aAttachEffect->mEffectType)
		{
		case EffectType::EFFECT_PARTICLE:
		{
			TodParticleCluster* aParticleCluster = gEffectSystem->mParticleHolder->mParticleClusters.Find(aAttachEffect->mEffectID);
			if (aParticleCluster && !aParticleCluster->mDead)
			{
				aParticleCluster->Update(deltaNs, nowNs, nowNs - static_cast<std::int64_t>(deltaNs));
				isEmpty = false;
			}
			break;
		}

		case EffectType::EFFECT_TRAIL:
			// Trail 系统已退役：池恒空，此类型不可能再出现。保持与空池一致的
			// 语义（效果视为已消亡，从附件中移除）。
			break;

		case EffectType::EFFECT_REANIM:
		{
			Reanimation* aReanimation = gEffectSystem->mReanimationHolder->mReanimations.DataArrayTryToGet(aAttachEffect->mEffectID);
			if (aReanimation && !aReanimation->mDead)
			{
				aReanimation->UpdateAt(nowNs, deltaNs);
				isEmpty = false;
			}
			break;
		}


		default:
			TOD_ASSERT(false);
			break;
		}

		if (isEmpty)
		{
			const int count = mNumEffects;
			for (int j = i + 1; j < count; ++j)
				EffectAt(j - 1) = EffectAt(j);
			--i;
			mNumEffects = static_cast<std::uint8_t>(count - 1);
		}
	}

}

//0x404610
void AttachEffect::SetPosition(const SexyVector2& thePosition)
{
	TOD_ASSERT(gEffectSystem);

	for (int i = 0; i < mNumEffects; i++)
	{
		AttachEffect* aAttachEffect = &EffectAt(i);
		SexyVector2 aNewPos = aAttachEffect->mOffset * thePosition;

		switch (aAttachEffect->mEffectType)
		{
		case EffectType::EFFECT_PARTICLE:
		{
			TodParticleCluster* aParticleCluster = gEffectSystem->mParticleHolder->mParticleClusters.Find(aAttachEffect->mEffectID);
			if (aParticleCluster)
			{
				aParticleCluster->SystemMove(aNewPos.x, aNewPos.y);
			}
			break;
		}

		case EffectType::EFFECT_TRAIL:
			// Trail 系统已退役；枚举值保留（Attachment 存档按 int 序列化 mEffectType）。
			break;

		case EffectType::EFFECT_REANIM:
		{
			Reanimation* aReanimation = gEffectSystem->mReanimationHolder->mReanimations.DataArrayTryToGet(aAttachEffect->mEffectID);
			if (aReanimation)
			{
				aReanimation->mOverlayMatrix.m02 = aNewPos.x;
				aReanimation->mOverlayMatrix.m12 = aNewPos.y;
			}
			break;
		}


		case EffectType::EFFECT_OTHER:
			break;

		default:
			break;
	}
	}
}

void AttachEffect::RebaseClock(std::int64_t previousNowNs, std::int64_t nowNs)
{
    for (int i = 0; i < mNumEffects; ++i)
    {
        const auto& effect = EffectAt(i);
        if (effect.mEffectType == EFFECT_PARTICLE)
        {
            if (auto* particle = gEffectSystem->mParticleHolder->mParticleClusters.Find(effect.mEffectID))
                particle->RebaseClock(previousNowNs, nowNs);
        }
        else if (effect.mEffectType == EFFECT_REANIM)
        {
            if (auto* animation = gEffectSystem->mReanimationHolder->mReanimations.DataArrayTryToGet(effect.mEffectID))
                animation->RebaseTime(nowNs);
        }
    }
}

//0x404780
void AttachEffect::OverrideColor(const Color& theColor)
{
	TOD_ASSERT(gEffectSystem);

	for (int i = 0; i < mNumEffects; i++)
	{
		AttachEffect* aAttachEffect = &EffectAt(i);
		switch (aAttachEffect->mEffectType)
		{
		case EffectType::EFFECT_PARTICLE:
		{
			TodParticleCluster* aParticleCluster = gEffectSystem->mParticleHolder->mParticleClusters.Find(aAttachEffect->mEffectID);
			if (aParticleCluster)
			{
				aParticleCluster->OverrideColor(ParticleEmitterName::unnamed, theColor);
			}
			break;
		}

		case EffectType::EFFECT_REANIM:
		{
			Reanimation* aReanimation = gEffectSystem->mReanimationHolder->mReanimations.DataArrayTryToGet(aAttachEffect->mEffectID);
			if (aReanimation)
			{
				aReanimation->mColorOverride = theColor;
			}
			break;
		}

		case EffectType::EFFECT_TRAIL:
		case EffectType::EFFECT_OTHER:
			break;

		default:
			break;
	}
	}
}

//0x404890
void AttachEffect::PropogateColor(const Color& theColor, bool theEnableAdditiveColor, const Color& theAdditiveColor, bool theEnableOverlayColor, const Color& theOverlayColor)
{
	TOD_ASSERT(gEffectSystem);

	for (int i = 0; i < mNumEffects; i++)
	{
		AttachEffect* aAttachEffect = &EffectAt(i);
		if (aAttachEffect->mDontPropogateColor)
		{
			continue;
		}

		switch (aAttachEffect->mEffectType)
		{
		case EffectType::EFFECT_PARTICLE:
		{
			TodParticleCluster* aParticleCluster = gEffectSystem->mParticleHolder->mParticleClusters.Find(aAttachEffect->mEffectID);
			if (aParticleCluster)
			{
				aParticleCluster->OverrideColor(ParticleEmitterRanges::All, theColor);
				aParticleCluster->OverrideExtraAdditiveDraw(ParticleEmitterRanges::All, theEnableAdditiveColor);
			}
			break;
		}

		case EffectType::EFFECT_REANIM:
		{
			Reanimation* aReanimation = gEffectSystem->mReanimationHolder->mReanimations.DataArrayTryToGet(aAttachEffect->mEffectID);
			if (aReanimation)
			{
				aReanimation->mColorOverride = theColor;
				aReanimation->mExtraAdditiveColor = theAdditiveColor;
				aReanimation->mEnableExtraAdditiveDraw = theEnableAdditiveColor;
				aReanimation->mExtraOverlayColor = theOverlayColor;
				aReanimation->mEnableExtraOverlayDraw = theEnableOverlayColor;
				aReanimation->PropogateColorToAttachments();
			}
			break;
		}

		case EffectType::EFFECT_TRAIL:
		case EffectType::EFFECT_OTHER:
			break;

		default:
			break;
	}
	}
}

//0x404A40
void AttachEffect::OverrideScale(float theScale)
{
	TOD_ASSERT(gEffectSystem);

	for (int i = 0; i < mNumEffects; i++)
	{
		AttachEffect* aAttachEffect = &EffectAt(i);
		switch (aAttachEffect->mEffectType)
		{
		case EffectType::EFFECT_PARTICLE:
		{
			TodParticleCluster* aParticleCluster = gEffectSystem->mParticleHolder->mParticleClusters.Find(aAttachEffect->mEffectID);
			if (aParticleCluster)
			{
				aParticleCluster->OverrideScale(ParticleEmitterRanges::All, theScale);
			}
			break;
		}

		case EffectType::EFFECT_REANIM:
		{
			Reanimation* aReanimation = gEffectSystem->mReanimationHolder->mReanimations.DataArrayTryToGet(aAttachEffect->mEffectID);
			if (aReanimation)
			{
				aReanimation->mOverlayMatrix.m00 = theScale;
				aReanimation->mOverlayMatrix.m11 = theScale;
			}
			break;
		}

		case EffectType::EFFECT_TRAIL:
		case EffectType::EFFECT_OTHER:
			break;

		default:
			break;
	}
	}
}

//0x404B20
void AttachEffect::CrossFade(ParticleEmitterName theName, std::int64_t nowNs)
{
	TOD_ASSERT(gEffectSystem);

	for (int i = 0; i < mNumEffects; i++)
	{
		AttachEffect* aAttachEffect = &EffectAt(i);
		if (aAttachEffect->mEffectType == EffectType::EFFECT_PARTICLE)
		{
			TodParticleCluster* aParticleCluster = gEffectSystem->mParticleHolder->mParticleClusters.Find(aAttachEffect->mEffectID);
			if (aParticleCluster)
			{
				aParticleCluster->CrossFade(theName, nowNs);
			}
		}
	}
}

void AttachEffect::CrossFade(ParticleEmitterNameRange theRange, std::int64_t nowNs)
{
	TOD_ASSERT(gEffectSystem);

	for (int i = 0; i < mNumEffects; i++)
	{
		AttachEffect* aAttachEffect = &EffectAt(i);
		if (aAttachEffect->mEffectType == EffectType::EFFECT_PARTICLE)
		{
			TodParticleCluster* aParticleCluster = gEffectSystem->mParticleHolder->mParticleClusters.Find(aAttachEffect->mEffectID);
			if (aParticleCluster)
			{
				aParticleCluster->CrossFade(theRange, nowNs);
			}
		}
	}
}

//0x404B80
void AttachEffect::SetMatrix(const SexyTransform2D& theMatrix)
{
	TOD_ASSERT(gEffectSystem);

	for (int i = 0; i < mNumEffects; i++)
	{
		AttachEffect* aAttachEffect = &EffectAt(i);
		SexyTransform2D aPosition = theMatrix * aAttachEffect->mOffset;

		switch (aAttachEffect->mEffectType)
		{
		case EffectType::EFFECT_PARTICLE:
		{
			TodParticleCluster* aParticleCluster = gEffectSystem->mParticleHolder->mParticleClusters.Find(aAttachEffect->mEffectID);
			if (aParticleCluster)
			{
				aParticleCluster->SystemMove(aPosition.m02, aPosition.m12);
			}
			break;
		}

		case EffectType::EFFECT_TRAIL:
		{
			// Trail 系统已退役；此类型不再有可设置的矩阵目标。
			break;
		}

		case EffectType::EFFECT_REANIM:
		{
			Reanimation* aReanimation = gEffectSystem->mReanimationHolder->mReanimations.DataArrayTryToGet(aAttachEffect->mEffectID);
			if (aReanimation)
			{
				aReanimation->mOverlayMatrix = aPosition;
			}
			break;
		}

		case EffectType::EFFECT_OTHER:
			break;

		default:
			break;
	}
	}
}

//0x404D10
void AttachEffect::Draw(Graphics* g, bool theParentHidden, std::int64_t nowNs)
{
	TOD_ASSERT(gEffectSystem);

	ParticleClusterIndex& aParticleClusters = gEffectSystem->mParticleHolder->mParticleClusters;
	DataArray<Reanimation, ReanimationHolder::Capacity>& aReanimations = gEffectSystem->mReanimationHolder->mReanimations;


	for (int i = 0; i < mNumEffects; i++)
	{
		AttachEffect* aAttachEffect = &EffectAt(i);
		if (theParentHidden && aAttachEffect->mDontDrawIfParentHidden)
		{
			continue;
		}

		switch (aAttachEffect->mEffectType)
		{
		case EffectType::EFFECT_PARTICLE:
		{
			TodParticleCluster* aParticleCluster = aParticleClusters.Find(aAttachEffect->mEffectID);
			if (aParticleCluster)
			{
				aParticleCluster->Draw(g, nowNs);
			}
			break;
		}

		case EffectType::EFFECT_TRAIL:
			// Trail 系统已退役：无可绘制目标。
			break;

		case EffectType::EFFECT_REANIM:
		{
			Reanimation* aReanimation = aReanimations.DataArrayTryToGet(aAttachEffect->mEffectID);
			if (aReanimation)
			{
				aReanimation->Draw(g);
			}
			break;
		}


		case EffectType::EFFECT_OTHER:
			break;

		default:
			break;
	}
	}
}

//0x404E80
void AttachEffect::Detach(std::int64_t previousNowNs, std::int64_t nowNs)
{
	TOD_ASSERT(gEffectSystem);

	ParticleClusterIndex& aParticleClusters = gEffectSystem->mParticleHolder->mParticleClusters;
	DataArray<Reanimation, ReanimationHolder::Capacity>& aReanimations = gEffectSystem->mReanimationHolder->mReanimations;


	for (int i = 0; i < mNumEffects; i++)
	{
		AttachEffect* aAttachEffect = &EffectAt(i);
		switch (aAttachEffect->mEffectType)
		{
		case EffectType::EFFECT_PARTICLE:
		{
			TodParticleCluster* aParticleCluster = aParticleClusters.Find(aAttachEffect->mEffectID);
			if (aParticleCluster)
			{
				TOD_ASSERT(aParticleCluster->mIsAttachment);
				aParticleCluster->RebaseClock(previousNowNs,nowNs);
				aParticleCluster->SetAttachment(false);
			}
			break;
		}

		case EffectType::EFFECT_TRAIL:
			// Trail 系统已退役：无需解除附件归属标记。
			break;

		case EffectType::EFFECT_REANIM:
		{
			Reanimation* aReanimation = aReanimations.DataArrayTryToGet(aAttachEffect->mEffectID);
			if (aReanimation)
			{
				TOD_ASSERT(aReanimation->mIsAttachment);
				aReanimation->SetAttachment(false);
				// The recipient supplies its current timestamp. Ownership metadata
				// remains with the effect manager; the animation sees only nowNs.
				aReanimation->RebaseTime(nowNs);
			}
			break;
		}


		case EffectType::EFFECT_OTHER:
			break;

		default:
			break;
	}

		aAttachEffect->mEffectID = 0U;
	}

	mNumEffects = 0;
}

//0x404FC0
void AttachEffect::AttachmentDie()
{
	TOD_ASSERT(gEffectSystem);

	// Clear the count before cascading into animations that may reference us.
	const int count = mNumEffects;
	mNumEffects = 0;
	ParticleClusterIndex *aParticleClusters = nullptr;
	DataArray<Reanimation, ReanimationHolder::Capacity> *aReanimations = nullptr;

	if (gEffectSystem->mParticleHolder) aParticleClusters = &gEffectSystem->mParticleHolder->mParticleClusters;
	if (gEffectSystem->mReanimationHolder) aReanimations = &gEffectSystem->mReanimationHolder->mReanimations;


	for (int i = 0; i < count; i++)
	{
		AttachEffect* aAttachEffect = &EffectAt(i);
		switch (aAttachEffect->mEffectType)
		{
		case EffectType::EFFECT_PARTICLE:
		{
			TodParticleCluster* aParticleCluster = aParticleClusters?aParticleClusters->Find(aAttachEffect->mEffectID):nullptr;
			if (aParticleCluster)
			{
				aParticleCluster->ParticleClusterDie();
			}
			break;
		}

		case EffectType::EFFECT_TRAIL:
			// Trail 系统已退役：无池可标记死亡。
			break;

		case EffectType::EFFECT_REANIM:
		{
			Reanimation* aReanimation = aReanimations?aReanimations->DataArrayTryToGet(aAttachEffect->mEffectID):nullptr;
			if (aReanimation)
			{
				aReanimation->ReanimationDie();
			}
			break;
		}


		case EffectType::EFFECT_OTHER:
			break;

		default:
			break;
	}

		aAttachEffect->mEffectID = 0U;
	}

}

void AttachmentHolder::InitializeHolder()
{
	mAttachments.DataArrayInitialize(ATTACH_EFFECT_CAPACITY, DataArrayKind::Attachments);
}

void AttachmentHolder::FreeAll()
{
	AttachEffect* head = nullptr;
	for (unsigned cursor = 0; mAttachments.IterateNext(cursor, head);)
		head->AttachmentDie();
	mAttachments.DataArrayFreeAll();
}

void AttachmentUpdateAndSetMatrixAt(AttachmentID& theAttachmentID, SexyTransform2D& theMatrix,
	std::int64_t nowNs, std::uint64_t deltaNs)
{
	if (theAttachmentID == AttachmentID::ATTACHMENTID_NULL)
		return;

	TOD_ASSERT(gEffectSystem);
	AttachEffect* aAttachment = gEffectSystem->mAttachmentHolder->mAttachments.DataArrayTryToGet((unsigned int)theAttachmentID);
	if (aAttachment)
	{
		aAttachment->UpdateAt(nowNs, deltaNs);
		aAttachment->SetMatrix(theMatrix);
	}
	else
	{
		theAttachmentID = AttachmentID::ATTACHMENTID_NULL;
	}
}

//0x405200
void AttachmentUpdateAndMoveAt(AttachmentID& theAttachmentID, float theX, float theY,
	std::int64_t nowNs, std::uint64_t deltaNs)
{
	if (theAttachmentID == AttachmentID::ATTACHMENTID_NULL)
		return;

	TOD_ASSERT(gEffectSystem);
	AttachEffect* aAttachment = gEffectSystem->mAttachmentHolder->mAttachments.DataArrayTryToGet((unsigned int)theAttachmentID);
	if (aAttachment)
	{
		aAttachment->UpdateAt(nowNs, deltaNs);
		aAttachment->SetPosition(SexyVector2(theX, theY));
	}
	else
	{
		theAttachmentID = AttachmentID::ATTACHMENTID_NULL;
	}
}

void AttachmentOverrideColor(AttachmentID& theAttachmentID, const Color& theColor)
{
	if (theAttachmentID == AttachmentID::ATTACHMENTID_NULL)
		return;

	TOD_ASSERT(gEffectSystem);
	AttachEffect* aAttachment = gEffectSystem->mAttachmentHolder->mAttachments.DataArrayTryToGet((unsigned int)theAttachmentID);
	if (aAttachment)
	{
		aAttachment->OverrideColor(theColor);
	}
}

void AttachmentOverrideScale(AttachmentID& theAttachmentID, float theScale)
{
	if (theAttachmentID == AttachmentID::ATTACHMENTID_NULL)
		return;

	TOD_ASSERT(gEffectSystem);
	AttachEffect* aAttachment = gEffectSystem->mAttachmentHolder->mAttachments.DataArrayTryToGet((unsigned int)theAttachmentID);
	if (aAttachment)
	{
		aAttachment->OverrideScale(theScale);
	}
}

//0x405270
void AttachmentReanimTypeDie(AttachmentID& theAttachmentID, ReanimationType theReanimType)
{
	AttachEffect* aAttachment = gEffectSystem->mAttachmentHolder->mAttachments.DataArrayTryToGet((unsigned int)theAttachmentID);
	if (aAttachment == nullptr)
	{
		return;
	}

	for (int i = 0; i < aAttachment->mNumEffects; i++)
	{
		AttachEffect* aAttachEffect = &aAttachment->EffectAt(i);
		if (aAttachEffect->mEffectType == EffectType::EFFECT_REANIM)
		{
			Reanimation* aReanimation = gEffectSystem->mReanimationHolder->mReanimations.DataArrayTryToGet(aAttachEffect->mEffectID);
			if (aReanimation && aReanimation->mReanimationType == theReanimType)
			{
				aReanimation->ReanimationDie();
			}
		}
	}
}

namespace
{
	template <typename DetachParticle>
	void AttachmentDetachParticleType(AttachmentID& theAttachmentID, ParticleEffect theParticleEffect, DetachParticle theDetachParticle)
	{
		AttachEffect* aAttachment = gEffectSystem->mAttachmentHolder->mAttachments.DataArrayTryToGet((unsigned int)theAttachmentID);
		if (aAttachment == nullptr)
		{
			return;
		}

		TOD_ASSERT(theParticleEffect >= 0 && theParticleEffect < gParticleDefCount);
		TodParticleDefinition* aDefinition = &gParticleDefArray[(int)theParticleEffect];

		for (int i = 0; i < aAttachment->mNumEffects; i++)
		{
			AttachEffect* aAttachEffect = &aAttachment->EffectAt(i);
			if (aAttachEffect->mEffectType == EffectType::EFFECT_PARTICLE)
			{
				TodParticleCluster* aParticleCluster = gEffectSystem->mParticleHolder->mParticleClusters.Find(aAttachEffect->mEffectID);
				if (aParticleCluster && aParticleCluster->Definition() == aDefinition)
				{
					theDetachParticle(aParticleCluster);
					aAttachEffect->mEffectID = 0U;
					// Retire a sole child immediately so a same-tick replacement
					// can reserve its own capacity before the next update.
					if (aAttachment->mNumEffects == 1)
					{
						aAttachment->mNumEffects = 0;
						theAttachmentID = ATTACHMENTID_NULL;
						return;
					}
				}
			}
		}
	}
}

//0x405300
void AttachmentDetachCrossFadeParticleType(AttachmentID& theAttachmentID, ParticleEffect theParticleEffect)
{
	AttachmentDetachParticleType(theAttachmentID, theParticleEffect, [](TodParticleCluster* theParticleCluster)
	{
		theParticleCluster->ParticleClusterDie();
	});
}

void AttachmentDetachCrossFadeParticleType(AttachmentID& theAttachmentID, ParticleEffect theParticleEffect, ParticleEmitterName theName, std::int64_t nowNs)
{
	AttachmentDetachParticleType(theAttachmentID, theParticleEffect, [theName, nowNs](TodParticleCluster* theParticleCluster)
	{
		theParticleCluster->SetAttachment(false);
		theParticleCluster->CrossFade(theName, nowNs);
	});
}

void AttachmentDetachCrossFadeParticleType(AttachmentID& theAttachmentID, ParticleEffect theParticleEffect, ParticleEmitterNameRange theRange, std::int64_t nowNs)
{
	AttachmentDetachParticleType(theAttachmentID, theParticleEffect, [theRange, nowNs](TodParticleCluster* theParticleCluster)
	{
		theParticleCluster->SetAttachment(false);
		theParticleCluster->CrossFade(theRange, nowNs);
	});
}

void AttachmentPropogateColor(AttachmentID& theAttachmentID, const Color& theColor, bool theEnableAdditiveColor, const Color& theAdditiveColor, bool theEnableOverlayColor, const Color& theOverlayColor)
{
	if (theAttachmentID == AttachmentID::ATTACHMENTID_NULL)
		return;

	TOD_ASSERT(gEffectSystem);
	AttachEffect* aAttachment = gEffectSystem->mAttachmentHolder->mAttachments.DataArrayTryToGet((unsigned int)theAttachmentID);
	if (aAttachment)
	{
		aAttachment->PropogateColor(theColor, theEnableAdditiveColor, theAdditiveColor, theEnableOverlayColor, theOverlayColor);
	}
}

void AttachmentCrossFade(AttachmentID& theAttachmentID, ParticleEmitterName theName, std::int64_t nowNs)
{
	if (theAttachmentID == AttachmentID::ATTACHMENTID_NULL)
		return;

	TOD_ASSERT(gEffectSystem);
	AttachEffect* aAttachment = gEffectSystem->mAttachmentHolder->mAttachments.DataArrayTryToGet((unsigned int)theAttachmentID);
	if (aAttachment)
	{
		aAttachment->CrossFade(theName, nowNs);
	}
}

void AttachmentCrossFade(AttachmentID& theAttachmentID, ParticleEmitterNameRange theRange, std::int64_t nowNs)
{
	if (theAttachmentID == AttachmentID::ATTACHMENTID_NULL)
		return;

	TOD_ASSERT(gEffectSystem);
	AttachEffect* aAttachment = gEffectSystem->mAttachmentHolder->mAttachments.DataArrayTryToGet((unsigned int)theAttachmentID);
	if (aAttachment)
	{
		aAttachment->CrossFade(theRange, nowNs);
	}
}

//0x4053A0
void AttachmentDraw(AttachmentID& theAttachmentID, Graphics* g, bool theParentHidden, std::int64_t nowNs)
{
	if (theAttachmentID == AttachmentID::ATTACHMENTID_NULL)
		return;

	TOD_ASSERT(gEffectSystem);
	AttachEffect* aAttachment = gEffectSystem->mAttachmentHolder->mAttachments.DataArrayTryToGet((unsigned int)theAttachmentID);
	if (aAttachment)
	{
		aAttachment->Draw(g, theParentHidden, nowNs);
	}
}

//0x4053E0
void AttachmentDie(AttachmentID& theAttachmentID)
{
	if (theAttachmentID == AttachmentID::ATTACHMENTID_NULL)
		return;

	TOD_ASSERT(gEffectSystem);
	AttachEffect* aAttachment = gEffectSystem->mAttachmentHolder->mAttachments.DataArrayTryToGet((unsigned int)theAttachmentID);
	theAttachmentID = AttachmentID::ATTACHMENTID_NULL;
	if (aAttachment)
	{
		aAttachment->AttachmentDie();
	}
}

//0x405430
void AttachmentDetach(AttachmentID& theAttachmentID, std::int64_t previousNowNs, std::int64_t nowNs)
{
	if (theAttachmentID == AttachmentID::ATTACHMENTID_NULL)
		return;

	TOD_ASSERT(gEffectSystem);
	AttachEffect* aAttachment = gEffectSystem->mAttachmentHolder->mAttachments.DataArrayTryToGet((unsigned int)theAttachmentID);
	theAttachmentID = AttachmentID::ATTACHMENTID_NULL;
	if (aAttachment)
	{
		aAttachment->Detach(previousNowNs, nowNs);
	}
}

//0x405480
Reanimation* FindReanimAttachment(AttachmentID& theAttachmentID)
{
	TOD_ASSERT(gEffectSystem);
	AttachEffect* aAttachment = gEffectSystem->mAttachmentHolder->mAttachments.DataArrayTryToGet((unsigned int)theAttachmentID);
	if (aAttachment == nullptr)
	{
		return nullptr;
	}

	for (int i = 0; i < aAttachment->mNumEffects; i++)
	{
		AttachEffect* aAttachEffect = &aAttachment->EffectAt(i);
		if (aAttachEffect->mEffectType == EffectType::EFFECT_REANIM)
		{
			Reanimation* aReanimation = gEffectSystem->mReanimationHolder->mReanimations.DataArrayTryToGet(aAttachEffect->mEffectID);
			if (aReanimation)
			{
				return aReanimation;
			}
		}
	}

	return nullptr;
}

//0x405500
AttachEffect* FindFirstAttachment(AttachmentID& theAttachmentID)
{
	TOD_ASSERT(gEffectSystem);
	AttachEffect* aAttachment = gEffectSystem->mAttachmentHolder->mAttachments.DataArrayTryToGet((unsigned int)theAttachmentID);
	if (aAttachment == nullptr)
	{
		return nullptr;
	}

	return (aAttachment->mNumEffects == 0) ? nullptr : &aAttachment->EffectAt(0);
}

//0x405540
AttachEffect* CreateEffectAttachment(AttachmentID& theAttachmentID, EffectType theEffectType,
	unsigned int theDataID, float theOffsetX, float theOffsetY, unsigned capacity)
{
	auto& pool = gEffectSystem->mAttachmentHolder->mAttachments;
	auto slots = pool.DataArrayRun(theAttachmentID);
	auto* aAttachment = slots.empty() ? nullptr : &slots.front();
	if (!aAttachment || !aAttachment->mNumEffects)
	{
		if (capacity != 1 && capacity != 2 && capacity != 4 && capacity != MAX_EFFECTS_PER_ATTACHMENT)
			return nullptr;
		const unsigned id = pool.DataArrayAllocContiguous(capacity);
		if (!id)
			return nullptr;
		theAttachmentID = static_cast<AttachmentID>(id);
		slots = pool.DataArrayRun(id);
		aAttachment = &slots.front();
	}
	if (aAttachment->mNumEffects >= slots.size())
	{
		// EndBlink can retire the old animation before the track's next update.
		// Reuse its single slot only after the old generation has gone or died.
		if (aAttachment->mNumEffects != 1 || theEffectType != EFFECT_REANIM ||
			aAttachment->mEffectType != EFFECT_REANIM)
			return nullptr;
		auto* previous = gEffectSystem->mReanimationHolder->mReanimations.DataArrayTryToGet(aAttachment->mEffectID);
		if (previous && !previous->mDead)
			return nullptr;
		aAttachment->mNumEffects = 0;
	}

	AttachEffect* aAttachEffect = &aAttachment->EffectAt(aAttachment->mNumEffects);
	aAttachEffect->mEffectType = theEffectType;
	aAttachEffect->mEffectID = theDataID;
	aAttachEffect->mDontDrawIfParentHidden = false;
	aAttachEffect->mDontPropogateColor = false;
	aAttachEffect->mOffset.LoadIdentity();
	aAttachEffect->mOffset.m02 = theOffsetX;
	aAttachEffect->mOffset.m12 = theOffsetY;
	aAttachment->mNumEffects++;
	// P4 掩码联动：引用若直指 reanim 轨道字段（游戏侧 17 处直挂的反查兜底）
	ReanimMarkAttachmentIdRefOwner(theAttachmentID);
	return aAttachEffect;
}

//0x4055D0
AttachEffect* AttachReanim(AttachmentID& theAttachmentID, Reanimation* theReanimation, float theOffsetX, float theOffsetY, unsigned capacity)
{
	unsigned int aReanimId = gEffectSystem->mReanimationHolder->mReanimations.DataArrayGetID(theReanimation);
	AttachEffect* aAttachEffect = CreateEffectAttachment(theAttachmentID, EffectType::EFFECT_REANIM, aReanimId, theOffsetX, theOffsetY, capacity);

	if (!aAttachEffect)
	{
		if (!theReanimation->mIsAttachment)
			theReanimation->ReanimationDie();
		return nullptr;
	}
	TOD_ASSERT(!theReanimation->mIsAttachment);
	theReanimation->SetAttachment(true);

	return aAttachEffect;
}

//0x405600
AttachEffect* AttachParticle(AttachmentID& theAttachmentID, TodParticleCluster* theParticleCluster, float theOffsetX, float theOffsetY, unsigned capacity)
{
	if (theParticleCluster == nullptr)
		return nullptr;

	unsigned int aParticleId = gEffectSystem->mParticleHolder->mParticleClusters.ID(theParticleCluster);
	AttachEffect* aAttachEffect = CreateEffectAttachment(theAttachmentID, EffectType::EFFECT_PARTICLE, aParticleId, theOffsetX, theOffsetY, capacity);

	if (!aAttachEffect)
	{
		if (!theParticleCluster->mIsAttachment)
			theParticleCluster->ParticleClusterDie();
		return nullptr;
	}
	TOD_ASSERT(!theParticleCluster->mIsAttachment);
	theParticleCluster->SetAttachment(true);

	return aAttachEffect;
}

bool IsFullOfAttachments(AttachmentID& theAttachmentID)
{
	TOD_ASSERT(gEffectSystem);
	auto slots = gEffectSystem->mAttachmentHolder->mAttachments.DataArrayRun(theAttachmentID);
	return !slots.empty() && slots.front().mNumEffects >= slots.size();
}
