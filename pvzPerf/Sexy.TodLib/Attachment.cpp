#include "UpdateAttachment.inl"
#include "TodDebug.h"
#include "Attachment.h"
#include "Reanimator.h"
#include "TodParticle.h"
#include "EffectSystem.h"
#include "graphics/Graphics.h"

//0x404490
bool AttachEffect::UpdateAt(std::int64_t nowNs, std::uint64_t deltaNs)
{
    return UpdateAttachmentEffects(*this, nowNs, deltaNs, [](Reanimation& child, auto now, auto delta) {
        child.UpdateAt(now, delta);
    });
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
			TodParticleCluster* aParticleCluster = gEffectSystem->mParticleHolder->FindCluster(aAttachEffect->mEffectID);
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
            if (auto* particle = gEffectSystem->mParticleHolder->FindCluster(effect.mEffectID))
                particle->RebaseClock(previousNowNs, nowNs);
        }
        else if (effect.mEffectType == EFFECT_REANIM)
        {
            if (auto* animation = gEffectSystem->mReanimationHolder->mReanimations.DataArrayTryToGet(effect.mEffectID))
                animation->RebaseTime(nowNs);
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
			TodParticleCluster* aParticleCluster = gEffectSystem->mParticleHolder->FindCluster(aAttachEffect->mEffectID);
			if (aParticleCluster)
			{
				for (auto& emitter : aParticleCluster->Emitters())
				{
					emitter.mColorOverride = theColor;
					emitter.mExtraAdditiveDrawOverride = theEnableAdditiveColor;
				}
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
			TodParticleCluster* aParticleCluster = gEffectSystem->mParticleHolder->FindCluster(aAttachEffect->mEffectID);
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

	auto& particles = *gEffectSystem->mParticleHolder;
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
			TodParticleCluster* aParticleCluster = particles.FindCluster(aAttachEffect->mEffectID);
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
void AttachEffect::Detach(std::int64_t previousNowNs, std::int64_t nowNs, ParticleFade fade)
{
	TOD_ASSERT(gEffectSystem);

	auto& particles = *gEffectSystem->mParticleHolder;
	DataArray<Reanimation, ReanimationHolder::Capacity>& aReanimations = gEffectSystem->mReanimationHolder->mReanimations;


	for (int i = 0; i < mNumEffects; i++)
	{
		AttachEffect* aAttachEffect = &EffectAt(i);
		switch (aAttachEffect->mEffectType)
		{
		case EffectType::EFFECT_PARTICLE:
		{
			TodParticleCluster* aParticleCluster = particles.FindCluster(aAttachEffect->mEffectID);
			if (aParticleCluster)
			{
				TOD_ASSERT(aParticleCluster->mIsAttachment);
				if (fade.sourceSlot >= 0)
					aParticleCluster->FadeEmitterTo(fade.sourceSlot, fade.targetDefinition, nowNs);
				aParticleCluster->RebaseClock(previousNowNs,nowNs);
				aParticleCluster->ReturnToScene();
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
				TOD_ASSERT(!aReanimation->mReanimationHolder->IsIndependent(*aReanimation));
				aReanimation->mReanimationHolder->InsertIndependent(static_cast<ReanimationID>(aAttachEffect->mEffectID));
				// The recipient supplies its current timestamp. Ownership metadata
				// remains with the effect manager; the animation sees only nowNs.
				aReanimation->RebaseTime(aReanimation->mReanimationHolder->mVisualTimeNs);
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
	auto& attachments = gEffectSystem->mAttachmentHolder->mAttachments;
	attachments.MarkDead(attachments.TryGetID(this));
}

//0x404FC0
void AttachEffect::AttachmentDie()
{
	TOD_ASSERT(gEffectSystem);

	// Clear the count before cascading into animations that may reference us.
	const int count = mNumEffects;
	mNumEffects = 0;
	auto& attachments = gEffectSystem->mAttachmentHolder->mAttachments;
	attachments.MarkDead(attachments.TryGetID(this));
	auto* particles = gEffectSystem->mParticleHolder.get();
	DataArray<Reanimation, ReanimationHolder::Capacity> *aReanimations = nullptr;

	if (gEffectSystem->mReanimationHolder) aReanimations = &gEffectSystem->mReanimationHolder->mReanimations;


	for (int i = 0; i < count; i++)
	{
		AttachEffect* aAttachEffect = &EffectAt(i);
		switch (aAttachEffect->mEffectType)
		{
		case EffectType::EFFECT_PARTICLE:
		{
			TodParticleCluster* aParticleCluster = particles ? particles->FindCluster(aAttachEffect->mEffectID) : nullptr;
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
	mAttachments.DataArrayInitialize();
}

void AttachmentHolder::FreeAll()
{
	AttachEffect* head = nullptr;
	for (const auto poolSlot : mAttachmentSlots)
	{
		head = &mAttachments[poolSlot];
		head->AttachmentDie();
	}
	ClearIndexed(mAttachments, mAttachmentSlots);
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
		if (aAttachment->UpdateAt(nowNs, deltaNs))
			gEffectSystem->mAttachmentHolder->FreeEmpty(theAttachmentID);
		else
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
		if (aAttachment->UpdateAt(nowNs, deltaNs))
			gEffectSystem->mAttachmentHolder->FreeEmpty(theAttachmentID);
		else
			aAttachment->SetPosition(SexyVector2(theX, theY));
	}
	else
	{
		theAttachmentID = AttachmentID::ATTACHMENTID_NULL;
	}
}

//0x405270
void AttachmentReanimTypeDie(AttachmentID& id, ReanimationType type)
{
	auto& holder = *gEffectSystem->mAttachmentHolder;
	auto* head = holder.mAttachments.DataArrayTryToGet(id);
	if (!head || !head->mNumEffects)
	{
		id = ATTACHMENTID_NULL;
		return;
	}

	auto& animations = gEffectSystem->mReanimationHolder->mReanimations;
	for (int i = 0; i < head->mNumEffects;)
	{
		const auto& effect = head->EffectAt(i);
		const auto childID = effect.mEffectID;
		auto* child = effect.mEffectType == EFFECT_REANIM ? animations.DataArrayTryToGet(childID) : nullptr;
		if (!child || child->mReanimationType != type)
		{
			++i;
			continue;
		}

		// Unlink before destruction: the child can own attachments of its own.
		const int remaining = head->mNumEffects - 1;
		for (int j = i; j < remaining; ++j)
			head->EffectAt(j) = head->EffectAt(j + 1);
		head->mNumEffects = static_cast<std::uint8_t>(remaining);
		if (!remaining)
		{
			holder.FreeEmpty(id);
		}
		animations.DataArrayFree(childID);
		if (!remaining)
			return;
	}
}

//0x405300
void AttachmentParticleTypeDie(AttachmentID& id, ParticleEffect type)
{
    auto* attachment = FindFirstAttachment(id);
    if (!attachment)
        return;

    TOD_ASSERT(type >= 0 && type < gParticleDefCount);
    const auto* definition = &gParticleDefArray[type];
    for (int i = 0; i < attachment->mNumEffects; ++i)
    {
        auto& effect = attachment->EffectAt(i);
        if (effect.mEffectType != EFFECT_PARTICLE)
            continue;
        auto* group = gEffectSystem->mParticleHolder->FindCluster(effect.mEffectID);
        if (!group || group->Definition() != definition)
            continue;
        group->ParticleClusterDie();
        effect.mEffectID = 0;
        if (attachment->mNumEffects == 1)
        {
            // Let a same-tick replacement reserve its own capacity.
            attachment->mNumEffects = 0;
            auto& holder = *gEffectSystem->mAttachmentHolder;
            holder.mAttachments.MarkDead(id);
            id = ATTACHMENTID_NULL;
            return;
        }
    }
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
void AttachmentDetach(AttachmentID& theAttachmentID, std::int64_t previousNowNs, std::int64_t nowNs, ParticleFade fade)
{
	if (theAttachmentID == AttachmentID::ATTACHMENTID_NULL)
		return;

	TOD_ASSERT(gEffectSystem);
	AttachEffect* aAttachment = gEffectSystem->mAttachmentHolder->mAttachments.DataArrayTryToGet((unsigned int)theAttachmentID);
	theAttachmentID = AttachmentID::ATTACHMENTID_NULL;
	if (aAttachment)
	{
		aAttachment->Detach(previousNowNs, nowNs, fade);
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
		const unsigned id = pool.DataArrayAlloc(capacity);
		if (id == pool.InvalidID)
			return nullptr;
		gEffectSystem->mAttachmentHolder->mAttachmentSlots.set(id, true);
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
		if (previous && !previous->IsDead())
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
	return aAttachEffect;
}

//0x4055D0
AttachEffect* AttachReanim(AttachmentID& theAttachmentID, Reanimation* theReanimation, float theOffsetX, float theOffsetY, unsigned capacity)
{
	if (!theReanimation)
		return nullptr;

	// A fresh child has no scene entry. Failure must also retire it.
	TOD_ASSERT(!theReanimation->mReanimationHolder->IsIndependent(*theReanimation));
	const auto id = gEffectSystem->mReanimationHolder->mReanimations.DataArrayGetID(theReanimation);
	auto* effect = CreateEffectAttachment(theAttachmentID, EffectType::EFFECT_REANIM, id, theOffsetX, theOffsetY, capacity);
	if (!effect)
		theReanimation->ReanimationDie();
	return effect;
}

//0x405600
AttachEffect* AttachParticle(AttachmentID& theAttachmentID, TodParticleCluster* theParticleCluster, float theOffsetX, float theOffsetY, unsigned capacity)
{
	if (theParticleCluster == nullptr)
		return nullptr;

	TOD_ASSERT(theParticleCluster->mIsAttachment && !theParticleCluster->mDrawAsCutsceneParticle);
	const auto id = theParticleCluster->ID();
	auto* effect = CreateEffectAttachment(theAttachmentID, EffectType::EFFECT_PARTICLE, id, theOffsetX, theOffsetY, capacity);
	if (!effect)
		theParticleCluster->ParticleClusterDie();
	return effect;
}

bool IsFullOfAttachments(AttachmentID& theAttachmentID)
{
	TOD_ASSERT(gEffectSystem);
	auto slots = gEffectSystem->mAttachmentHolder->mAttachments.DataArrayRun(theAttachmentID);
	return !slots.empty() && slots.front().mNumEffects >= slots.size();
}
