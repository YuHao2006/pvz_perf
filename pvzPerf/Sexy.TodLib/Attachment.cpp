#include "UpdateAttachment.inl"
#include "TodDebug.h"
#include "Attachment.h"
#include "Reanimator.h"
#include "TodParticle.h"
#include "EffectSystem.h"
#include "graphics/Graphics.h"

AttachEffect* AttachmentHolder::Find(unsigned id)
{
    if (!mAttachments.IsAllocated(id)) return nullptr;
    auto& node = mAttachments[id];
    return node.mNumEffects ? &node : nullptr;
}

AttachEffect* AttachEffect::Next() const
{
    return mNext == UINT16_MAX ? nullptr : &Effects::attachments->mAttachments[mNext];
}

// The caller already visited the predecessor. Neither tail removal nor a
// sequence of adjacent expirations needs another walk through the chain.
AttachEffect* AttachmentHolder::Unlink(AttachmentID& id, AttachEffect* previous, AttachEffect& current)
{
    auto& head = mAttachments[id];
    const auto nextSlot = current.mNext;
    auto* next = nextSlot == UINT16_MAX ? nullptr : &mAttachments[nextSlot];
    const auto oldSlot = previous ? previous->mNext : static_cast<unsigned>(id);
    if (previous)
    {
        previous->mNext = nextSlot;
        --head.mNumEffects;
    }
    else
    {
        id = next ? static_cast<AttachmentID>(nextSlot) : ATTACHMENTID_NULL;
        if (next) next->mNumEffects = head.mNumEffects - 1;
    }
    mAttachments.Free(oldSlot);
    return next;
}

AttachEffect* AttachmentUpdateAt(AttachmentID& id, std::int64_t nowNs, std::uint64_t deltaNs)
{
    return UpdateAttachmentEffects(id, nowNs, deltaNs, [](Reanimation& child, auto now, auto delta) {
        return child.UpdateAt(now, delta);
    });
}

//0x404610
void AttachEffect::SetPosition(const SexyVector2& thePosition)
{
	TOD_ASSERT(Effects::attachments);

	for (auto* aAttachEffect = this; aAttachEffect; aAttachEffect = aAttachEffect->Next())
	{
		SexyVector2 aNewPos = aAttachEffect->mOffset * thePosition;

		switch (aAttachEffect->mEffectType)
		{
		case EffectType::EFFECT_PARTICLE:
		{
			TodParticleCluster* aParticleCluster = Effects::particles->FindCluster(aAttachEffect->mEffectID);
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
			Reanimation* aReanimation = Effects::animations->Find(aAttachEffect->mEffectID);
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
    for (auto* node = this; node; node = node->Next())
    {
        const auto& effect = *node;
        if (effect.mEffectType == EFFECT_PARTICLE)
        {
            if (auto* particle = Effects::particles->FindCluster(effect.mEffectID))
                particle->RebaseClock(previousNowNs, nowNs);
        }
        else if (effect.mEffectType == EFFECT_REANIM)
        {
            if (auto* animation = Effects::animations->Find(effect.mEffectID))
                animation->RebaseTime(nowNs);
        }
    }
}

//0x404890
void AttachEffect::PropogateColor(const Color& theColor, bool theEnableAdditiveColor, const Color& theAdditiveColor, bool theEnableOverlayColor, const Color& theOverlayColor)
{
	TOD_ASSERT(Effects::attachments);

	for (auto* aAttachEffect = this; aAttachEffect; aAttachEffect = aAttachEffect->Next())
	{
		if (aAttachEffect->mDontPropogateColor)
		{
			continue;
		}

		switch (aAttachEffect->mEffectType)
		{
		case EffectType::EFFECT_PARTICLE:
		{
			TodParticleCluster* aParticleCluster = Effects::particles->FindCluster(aAttachEffect->mEffectID);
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
			Reanimation* aReanimation = Effects::animations->Find(aAttachEffect->mEffectID);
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
	TOD_ASSERT(Effects::attachments);

	for (auto* aAttachEffect = this; aAttachEffect; aAttachEffect = aAttachEffect->Next())
	{
		SexyTransform2D aPosition = theMatrix * aAttachEffect->mOffset;

		switch (aAttachEffect->mEffectType)
		{
		case EffectType::EFFECT_PARTICLE:
		{
			TodParticleCluster* aParticleCluster = Effects::particles->FindCluster(aAttachEffect->mEffectID);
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
			Reanimation* aReanimation = Effects::animations->Find(aAttachEffect->mEffectID);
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
    // New effects prepend, but the oldest effect still paints first.
    if (mNext != UINT16_MAX)
    {
        AttachEffect* older[MAX_EFFECTS_PER_ATTACHMENT - 1];
        unsigned count = 0;
        for (auto* node = Next(); node; node = node->Next())
            older[count++] = node;
        while (count)
            older[--count]->DrawSingle(g, theParentHidden, nowNs);
    }
    DrawSingle(g, theParentHidden, nowNs);
}

void AttachEffect::DrawSingle(Graphics* g, bool theParentHidden, std::int64_t nowNs)
{
    if (theParentHidden && mDontDrawIfParentHidden) return;
    if (mEffectType == EFFECT_PARTICLE)
    {
        if (auto* cluster = Effects::particles->FindCluster(mEffectID))
            cluster->Draw(g, nowNs);
    }
    else if (mEffectType == EFFECT_REANIM)
    {
        if (auto* animation = Effects::animations->Find(mEffectID))
            animation->Draw(g);
    }
}

//0x404E80
void AttachEffect::Detach(std::int64_t previousNowNs, std::int64_t nowNs, ParticleFade fade)
{
	TOD_ASSERT(Effects::attachments);

	auto& particles = *Effects::particles;
	auto& aReanimations = *Effects::animations;


    if (mEffectType == EFFECT_PARTICLE)
    {
        if (auto* cluster = particles.FindCluster(mEffectID))
        {
            TOD_ASSERT(cluster->mIsAttachment);
            if (fade.sourceSlot >= 0)
                cluster->FadeEmitterTo(fade.sourceSlot, fade.targetDefinition, nowNs);
            cluster->RebaseClock(previousNowNs, nowNs);
            cluster->ReturnToScene();
        }
    }
    else if (mEffectType == EFFECT_REANIM)
    {
        if (auto* child = aReanimations.Find(mEffectID))
        {
            aReanimations.InsertIndependent(static_cast<ReanimationID>(mEffectID));
            child->RebaseTime(aReanimations.mVisualTimeNs);
        }
    }
}

void AttachEffect::AttachmentDie()
{
    const auto child = std::exchange(mEffectID, UINT32_MAX);
    if (mEffectType == EFFECT_PARTICLE)
        Effects::particles->FreeParticleCluster(static_cast<ParticleClusterID>(child));
    else if (mEffectType == EFFECT_REANIM)
        Effects::animations->ReleaseOwned(child);
}

void AttachmentHolder::FreeAll()
{
    // A child animation may recursively release other attachments.
    for (unsigned slot = 0; slot < mAttachments.AllocationEnd(); ++slot)
    {
        if (!Find(slot)) continue;
        auto id = static_cast<AttachmentID>(slot);
        AttachmentDie(id);
    }
}

void AttachmentUpdateAndSetMatrixAt(AttachmentID& id, SexyTransform2D& matrix,
    std::int64_t nowNs, std::uint64_t deltaNs)
{
    if (id != ATTACHMENTID_NULL)
        if (auto* head = AttachmentUpdateAt(id, nowNs, deltaNs))
            head->SetMatrix(matrix);
}

void AttachmentUpdateAndMoveAt(AttachmentID& id, float x, float y,
    std::int64_t nowNs, std::uint64_t deltaNs)
{
    if (id != ATTACHMENTID_NULL)
        if (auto* head = AttachmentUpdateAt(id, nowNs, deltaNs))
            head->SetPosition(SexyVector2(x, y));
}

void AttachmentReanimTypeDie(AttachmentID& id, ReanimationType type)
{
    auto& holder = *Effects::attachments;
    auto& animations = *Effects::animations;
    auto* effect = holder.Find(id);
    if (!effect) id = ATTACHMENTID_NULL;
    AttachEffect* previous = nullptr;
    while (effect)
    {
        const auto childID = effect->mEffectID;
        auto* child = effect->mEffectType == EFFECT_REANIM ? animations.Find(childID) : nullptr;
        if (child && child->mReanimationType == type)
        {
            effect = holder.Unlink(id, previous, *effect);
            animations.ReleaseOwned(childID);
        }
        else
        {
            previous = effect;
            effect = effect->Next();
        }
    }
}

void AttachmentParticleTypeDie(AttachmentID& id, ParticleEffect type)
{
    auto& holder = *Effects::attachments;
    auto& particles = *Effects::particles;
    auto* effect = holder.Find(id);
    if (!effect) id = ATTACHMENTID_NULL;
    AttachEffect* previous = nullptr;
    while (effect)
    {
        auto* group = effect->mEffectType == EFFECT_PARTICLE ? particles.FindCluster(effect->mEffectID) : nullptr;
        if (group && group->Definition() == &GeneratedDefinitions::Particles[type])
        {
            effect = holder.Unlink(id, previous, *effect);
            particles.FreeParticleCluster(group->ID());
        }
        else
        {
            previous = effect;
            effect = effect->Next();
        }
    }
}

void AttachmentPropogateColor(AttachmentID& theAttachmentID, const Color& theColor, bool theEnableAdditiveColor, const Color& theAdditiveColor, bool theEnableOverlayColor, const Color& theOverlayColor)
{
	if (theAttachmentID == AttachmentID::ATTACHMENTID_NULL)
		return;

	TOD_ASSERT(Effects::attachments);
	AttachEffect* aAttachment = Effects::attachments->Find((unsigned int)theAttachmentID);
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

	TOD_ASSERT(Effects::attachments);
	AttachEffect* aAttachment = Effects::attachments->Find((unsigned int)theAttachmentID);
	if (aAttachment)
	{
		aAttachment->Draw(g, theParentHidden, nowNs);
	}
}

// Invalidate the owner before releasing any child. Detached nodes remain
// allocated until their callback has finished, including recursive teardown.
template<class Action>
static void ReleaseAttachments(AttachmentID& id, Action action)
{
    if (id == ATTACHMENTID_NULL) return;
    auto& holder = *Effects::attachments;
    unsigned slot = std::exchange(id, ATTACHMENTID_NULL);
    auto* effect = holder.Find(slot);
    if (!effect) return;
    effect->mNumEffects = 0;
    while (effect)
    {
        const auto next = effect->mNext;
        action(*effect);
        holder.mAttachments.Free(slot);
        slot = next;
        effect = next == UINT16_MAX ? nullptr : &holder.mAttachments[next];
    }
}

void AttachmentDie(AttachmentID& id)
{
    ReleaseAttachments(id, [](AttachEffect& effect) { effect.AttachmentDie(); });
}

void AttachmentDetach(AttachmentID& id, std::int64_t previousNowNs, std::int64_t nowNs, ParticleFade fade)
{
    ReleaseAttachments(id, [&](AttachEffect& effect) { effect.Detach(previousNowNs, nowNs, fade); });
}

Reanimation* FindReanimAttachment(AttachmentID& id)
{
    Reanimation* oldest = nullptr;
    for (auto* effect = FindFirstAttachment(id); effect; effect = effect->Next())
        if (effect->mEffectType == EFFECT_REANIM)
            if (auto* child = Effects::animations->Find(effect->mEffectID))
                oldest = child;
    return oldest;
}

AttachEffect* FindFirstAttachment(AttachmentID& id)
{
    return Effects::attachments->Find(id);
}

AttachEffect* CreateEffectAttachment(AttachmentID& theAttachmentID, EffectType theEffectType,
    unsigned int theDataID, float theOffsetX, float theOffsetY)
{
    auto& holder = *Effects::attachments;
    auto* head = holder.Find(theAttachmentID);
    if (head && head->mNumEffects >= MAX_EFFECTS_PER_ATTACHMENT)
        return nullptr;
    const auto slot = holder.mAttachments.Alloc();
    if (slot == AttachmentPool::InvalidID) return nullptr;
    auto* aAttachEffect = &holder.mAttachments[slot];
    aAttachEffect->mNumEffects = 1;
    if (head)
    {
        aAttachEffect->mNext = static_cast<std::uint16_t>(theAttachmentID);
        aAttachEffect->mNumEffects += std::exchange(head->mNumEffects, 0);
    }
    theAttachmentID = static_cast<AttachmentID>(slot);
	aAttachEffect->mEffectType = theEffectType;
	aAttachEffect->mEffectID = theDataID;
	aAttachEffect->mDontDrawIfParentHidden = false;
	aAttachEffect->mDontPropogateColor = false;
	aAttachEffect->mOffset.LoadIdentity();
	aAttachEffect->mOffset.m02 = theOffsetX;
	aAttachEffect->mOffset.m12 = theOffsetY;
	return aAttachEffect;
}

//0x4055D0
AttachEffect* AttachReanim(AttachmentID& theAttachmentID, Reanimation* theReanimation, float theOffsetX, float theOffsetY)
{
	if (!theReanimation)
		return nullptr;

	// A fresh child has no scene entry. Failure must also retire it.
	TOD_ASSERT(!theReanimation->mReanimationHolder->IsIndependent(*theReanimation));
	const auto id = Effects::animations->IDOf(theReanimation);
	auto* effect = CreateEffectAttachment(theAttachmentID, EffectType::EFFECT_REANIM, id, theOffsetX, theOffsetY);
	if (!effect)
		Effects::animations->ReleaseOwned(id);
	return effect;
}

//0x405600
AttachEffect* AttachParticle(AttachmentID& theAttachmentID, ParticleClusterID id, float theOffsetX, float theOffsetY)
{
	if (id == PARTICLECLUSTERID_NULL)
		return nullptr;

	TOD_ASSERT(Effects::particles->FindCluster(id) && Effects::particles->FindCluster(id)->mIsAttachment);
	auto* effect = CreateEffectAttachment(theAttachmentID, EffectType::EFFECT_PARTICLE, id, theOffsetX, theOffsetY);
	if (!effect)
		Effects::particles->FreeParticleCluster(id);
	return effect;
}

bool IsFullOfAttachments(AttachmentID& theAttachmentID)
{
	TOD_ASSERT(Effects::attachments);
    const auto* head = FindFirstAttachment(theAttachmentID);
    return head && head->mNumEffects >= MAX_EFFECTS_PER_ATTACHMENT;
}
