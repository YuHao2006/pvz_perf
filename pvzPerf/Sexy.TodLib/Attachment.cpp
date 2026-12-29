#include "Attachment.h"
#include "EffectPools.h"
#include "Lawn/Board.h"
#include "Lawn/Projectile.h"
#include "UpdateAttachment.inl"
#include <algorithm>
#include <stdexcept>

namespace AttachmentHandle
{
static_assert(ReanimationHolder::PageSize <= 4096 && ReanimationHolder::AnimationPool::PageCount <= 256);
static_assert(ParticleClusterPool::SlotCount <= Particle);
static_assert(AttachmentPool::SlotCount >= ReanimationHolder::Capacity + ParticleClusterPool::SlotCount);
static_assert((AttachmentPool::PageCount << AttachmentPool::SlotPageShift) <= Track);

// Animation slots are 0x00PP0SSS. Compact the page, leaving bit 20 for the kind.
// The owner removes its entry before either child slot can be reused.
static constexpr unsigned Animation(unsigned slot)
{
    return ((slot >> 16) << 12) | (slot & 0xfff);
}

static constexpr unsigned UnpackAnimation(unsigned handle)
{
    return ((handle >> 12) << 16) | (handle & 0xfff);
}

static_assert(UnpackAnimation(Animation(0xff03ffu)) == 0xff03ffu);
static_assert((Animation(0x100000u) & Particle) == 0);

std::uint32_t AnimationSlot(std::uint32_t handle)
{
    return UnpackAnimation(handle);
}

std::uint32_t ParticleSlot(std::uint32_t handle)
{
    return handle ^ Particle;
}
}

using AttachmentHandle::AnimationSlot;

// First use writes the fixed capacity. Empty groups never access their handles.
AttachEffect::AttachEffect() noexcept : top(0) {}

template<unsigned N>
AttachmentGroup<N>::AttachmentGroup() noexcept {}

template struct AttachmentGroup<SMALL_ATTACHMENT_LIMIT>;
template struct AttachmentGroup<MAX_EFFECTS_PER_ATTACHMENT>;

std::uint32_t* AttachEffect::Values() noexcept
{
    TOD_ASSERT(top > 0);
    return capacity == SMALL_ATTACHMENT_LIMIT
        ? static_cast<SmallAttachmentGroup&>(*this).handles.data()
        : static_cast<LargeAttachmentGroup&>(*this).handles.data();
}

const std::uint32_t* AttachEffect::Values() const noexcept
{
    return const_cast<AttachEffect*>(this)->Values();
}

AttachEffect::operator bool() const noexcept { return top != 0; }
AttachEffect* AttachEffect::Get() noexcept { return top ? this : nullptr; }
const AttachEffect* AttachEffect::Get() const noexcept { return top ? this : nullptr; }

unsigned AttachEffect::Count() const noexcept { return top; }

SingleAttachment::operator bool() const noexcept
{
    // Pending DAT64 keys must not refer to live slots during a partial read.
    return (slot & 0x80000000u) == 0;
}

void SingleAttachment::SetPendingKey(unsigned key)
{
    if (key != UINT32_MAX && key >= ReanimationHolder::Capacity + ParticleClusterPool::SlotCount)
        throw std::runtime_error("Invalid attachment key");
    slot = key | 0x80000000u;
}

unsigned SingleAttachment::PendingKey() const noexcept
{
    return slot == UINT32_MAX ? UINT32_MAX : slot & 0x7fffffffu;
}

AttachmentRef*& AttachmentPool::Owner(unsigned slot)
{
    return Storage(slot).owners[slot & LocalMask];
}

AttachmentRef::operator bool() const noexcept { return slot != UINT32_MAX; }

const AttachEffect* AttachmentRef::Get() const
{
    if (slot == UINT32_MAX || !Effects::animations) return nullptr;
    auto& groups = Effects::animations->mAttachmentGroups;
    // Also exclude copied references and unbound save keys during failed restoration.
    if (!groups.IsAllocated(slot) || groups.Owner(slot) != this) return nullptr;
    return &groups[slot];
}

AttachEffect* AttachmentRef::Get()
{
    return const_cast<AttachEffect*>(std::as_const(*this).Get());
}

namespace
{
LargeAttachmentGroup& Acquire(AttachmentRef& owner, unsigned& parent)
{
    auto& groups = Effects::animations->mAttachmentGroups;
    if (!owner)
    {
        owner.slot = groups.Alloc();
        groups.Owner(owner.slot) = &owner;
    }
    else if (!groups.IsAllocated(owner.slot) || groups.Owner(owner.slot) != &owner)
        throw std::logic_error("Invalid attachment owner");
    parent = owner.slot;
    return groups[parent];
}

SmallAttachmentGroup& Acquire(SmallAttachmentGroup& list, unsigned& parent)
{
    TOD_ASSERT(parent < AttachmentHandle::Track);
    parent |= AttachmentHandle::Track;
    return list;
}

template<class Owner, class Release>
std::uint32_t* ReserveEntry(Owner& owner, unsigned& parent, Release release)
{
    try
    {
        auto& list = Acquire(owner, parent);
        if (list.top < list.handles.size())
        {
            if (!list.top)
                list.capacity = static_cast<std::uint8_t>(list.handles.size());
            return &list.handles[list.top++];
        }
    }
    catch (...)
    {
        release();
        throw;
    }
    release();
    return nullptr;
}

constexpr unsigned LooseOwner = 1u << 27;
constexpr unsigned InlineMask = AttachmentHandle::ShotOwner | AttachmentHandle::PickupOwner | LooseOwner;
constexpr unsigned SlotMask = AttachmentHandle::Track - 1;
static_assert(BoardState::ProjectilePool::SlotCount <= SlotMask);
static_assert(BoardState::PickupPool::SlotCount <= SlotMask);

// Standalone previews have no board slot to use for an external release.
unsigned RegisterLoose(std::uint32_t* values)
{
    auto& owners = Effects::animations->mLooseAttachmentOwners;
    auto where = std::find(owners.begin(), owners.end(), values);
    if (where == owners.end())
        where = std::find(owners.begin(), owners.end(), nullptr);
    const auto index = static_cast<unsigned>(where - owners.begin());
    if (index >= SlotMask) throw std::bad_alloc();
    if (where == owners.end()) owners.push_back(values);
    else *where = values;
    return LooseOwner | index;
}

template<class Release>
std::uint32_t* ReserveEntry(SingleAttachment& owner, unsigned& parent, Release release)
{
    if (owner)
    {
        release();
        return nullptr;
    }
    if (parent == UINT32_MAX)
    {
        try { parent = RegisterLoose(&owner.slot); }
        catch (...) { release(); throw; }
    }
    return &owner.slot;
}

std::uint32_t* InlineOwner(unsigned parent)
{
    const unsigned slot = parent & SlotMask;
    if (parent & AttachmentHandle::ShotOwner) return &BoardState::projectiles[slot].mAttachments.slot;
    if (parent & AttachmentHandle::PickupOwner) return &BoardState::pickups[slot].mAttachments.slot;
    return Effects::animations->mLooseAttachmentOwners.at(slot);
}

void FreeEmptyGroup(unsigned parent)
{
    if (parent & InlineMask)
    {
        if (parent & LooseOwner)
        {
            auto& owners = Effects::animations->mLooseAttachmentOwners;
            owners[parent & SlotMask] = nullptr;
            while (!owners.empty() && !owners.back()) owners.pop_back();
        }
        return;
    }
    if (parent & AttachmentHandle::Track) return;
    auto& groups = Effects::animations->mAttachmentGroups;
    *groups.Owner(parent) = {};
    groups.Free(parent);
}

// The caller exits immediately if the last entry released an external group.
bool Erase(AttachEffect& list, unsigned index, unsigned parent)
{
    TOD_ASSERT(index < list.top);
    auto* first = list.Values() + index;
    if (index + 1 < list.top)
        std::move(first + 1, list.Values() + list.top, first);
    if (--list.top) return false;
    FreeEmptyGroup(parent);
    return true;
}

void Unlink(unsigned parent, unsigned slot, bool particle)
{
    if (parent & InlineMask)
    {
        auto* entry = InlineOwner(parent);
        if (!entry || *entry != slot) throw std::logic_error("Missing direct attachment");
        *entry = UINT32_MAX;
        FreeEmptyGroup(parent);
        return;
    }
    const unsigned handle = particle ? AttachmentHandle::Particle | slot : AttachmentHandle::Animation(slot);
    auto& list = (parent & AttachmentHandle::Track)
        ? AttachmentHandle::TrackList(parent ^ AttachmentHandle::Track)
        : Effects::animations->mAttachmentGroups[parent];
    for (unsigned i = 0; i < list.top; ++i)
        if (list.Values()[i] == handle)
        {
            Erase(list, i, parent);
            return;
        }
    throw std::logic_error("Missing child in its attachment group");
}

template<class Owner>
AttachReanim* AddAnimation(Owner& owner, ReanimationID id, float x, float y, unsigned parent)
{
    auto& holder = *Effects::animations;
    auto* entryNode = holder.mAnimations.Find(id);
    if (!entryNode || entryNode->mAttachment != NO_ATTACHMENT) return nullptr;
    const auto slot = ReanimationHolder::SlotOf(id);
    if (holder.mAnimations.Indexed(slot)) return nullptr;
    auto& node = *entryNode;
    auto* entry = ReserveEntry(owner, parent, [&] { holder.Release(id); });
    if (!entry) return nullptr;
    node.mOffset.LoadIdentity();
    node.mOffset.m02 = x;
    node.mOffset.m12 = y;
    node.mAttachment = parent;
    if constexpr (std::is_same_v<Owner, SingleAttachment>)
        *entry = slot;
    else
        *entry = AttachmentHandle::Animation(slot);
    return &node;
}

template<class Owner>
TodParticleCluster* AddParticle(Owner& owner, ParticleClusterID id, float x, float y, unsigned parent)
{
    auto& holder = *Effects::particles;
    auto* node = holder.FindCluster(id);
    if (!node || node->mAttachment != NO_ATTACHMENT || !node->mIsAttachment || node->mDrawAsCutsceneParticle)
        return nullptr;
    auto* entry = ReserveEntry(owner, parent, [&] { holder.FreeParticleCluster(id); });
    if (!entry) return nullptr;
    node->mOffset = SexyVector2(x, y);
    node->mAttachment = parent;
    if constexpr (std::is_same_v<Owner, SingleAttachment>)
        *entry = id;
    else
        *entry = AttachmentHandle::Particle | id;
    return node;
}

void ApplyOverlay(AttachReanim& node, const SexyTransform2D& matrix)
{
    node.mAnimation.mOverlayMatrix = matrix * node.mOffset;
}

void ApplyOverlay(TodParticleCluster& node, const SexyTransform2D& matrix)
{
    const auto position = matrix * node.mOffset;
    node.SystemMove(position.x, position.y);
}

void ReleaseChild(AttachReanim& node, unsigned slot)
{
    node.mAttachment = NO_ATTACHMENT;
    Effects::animations->mAnimations.FreeSlot(slot);
}

void ReleaseChild(TodParticleCluster& node, unsigned slot)
{
    node.mAttachment = NO_ATTACHMENT;
    Effects::particles->FreeParticleCluster(static_cast<ParticleClusterID>(slot));
}

template<class Child>
bool ReleaseAt(AttachEffect& list, unsigned index, Child& node, unsigned slot)
{
    const bool empty = Erase(list, index, node.mAttachment);
    ReleaseChild(node, slot);
    return empty;
}

template<class Animation, class Particle>
void VisitEffects(const AttachEffect* list, Animation animation, Particle particle)
{
    if (!list) return;
    const auto* values = list->Values();
    for (unsigned i = 0; i < list->Count(); ++i)
    {
        const auto handle = values[i];
        if (handle & AttachmentHandle::Particle)
            particle(Effects::particles->mClusters[AttachmentHandle::ParticleSlot(handle)]);
        else
            animation(Effects::animations->mAnimations[AnimationSlot(handle)]);
    }
}
}

void UnlinkAnimation(unsigned parent, unsigned slot)
{
    Unlink(parent, slot, false);
}

void UnlinkParticle(unsigned parent, unsigned slot)
{
    Unlink(parent, slot, true);
}

unsigned FirstAnimationSlot(const AttachEffect* list)
{
    if (list)
    {
        const auto* values = list->Values();
        for (unsigned i = 0; i < list->Count(); ++i)
            if (!(values[i] & AttachmentHandle::Particle))
                return AnimationSlot(values[i]);
    }
    return UINT32_MAX;
}

AttachReanim* FirstReanim(const AttachEffect* list)
{
    const auto slot = FirstAnimationSlot(list);
    return slot == UINT32_MAX ? nullptr : &Effects::animations->mAnimations[slot];
}

TodParticleCluster* FirstParticle(const AttachEffect* list)
{
    if (list)
    {
        const auto* values = list->Values();
        for (unsigned i = 0; i < list->Count(); ++i)
            if (values[i] & AttachmentHandle::Particle)
                return &Effects::particles->mClusters[AttachmentHandle::ParticleSlot(values[i])];
    }
    return nullptr;
}

Reanimation* FindReanimAttachment(const AttachEffect* list)
{
    auto* first = FirstReanim(list);
    return first ? &first->mAnimation : nullptr;
}

bool IsFullOfAttachments(const AttachmentRef& owner)
{
    const auto* list = owner.Get();
    return list && list->Count() == list->capacity;
}

AttachReanim* LinkReanim(AttachmentRef& owner, ReanimationID id, float x, float y, unsigned slot)
{
    return AddAnimation(owner, id, x, y, slot);
}

AttachReanim* LinkReanim(SmallAttachmentGroup& list, ReanimationID id, float x, float y, unsigned slot)
{
    return AddAnimation(list, id, x, y, slot);
}

TodParticleCluster* LinkParticle(AttachmentRef& owner, ParticleClusterID id, float x, float y, unsigned slot)
{
    return AddParticle(owner, id, x, y, slot);
}

TodParticleCluster* LinkParticle(SmallAttachmentGroup& list, ParticleClusterID id, float x, float y, unsigned slot)
{
    return AddParticle(list, id, x, y, slot);
}

AttachReanim* LinkReanim(SingleAttachment& owner, ReanimationID id, float x, float y, unsigned slot)
{
    return AddAnimation(owner, id, x, y, slot);
}

TodParticleCluster* LinkParticle(SingleAttachment& owner, ParticleClusterID id, float x, float y, unsigned slot)
{
    return AddParticle(owner, id, x, y, slot);
}

template<class PlaceAnimation, class PlaceParticle>
static void UpdateAttachmentEffects(AttachEffect* list, std::int64_t nowNs, std::uint64_t deltaNs,
    PlaceAnimation placeAnimation, PlaceParticle placeParticle, const Reanimation* colorSource = nullptr)
{
    if (!list) return;
    const auto* values = list->Values();
    const auto previousNs = nowNs - static_cast<std::int64_t>(deltaNs);
    for (unsigned i = 0; i < list->Count(); )
    {
        const auto handle = values[i];
        if (handle & AttachmentHandle::Particle)
        {
            const auto slot = AttachmentHandle::ParticleSlot(handle);
            auto& node = Effects::particles->mClusters[slot];
            if (node.Update(deltaNs, nowNs, previousNs))
            {
                if (ReleaseAt(*list, i, node, slot)) return;
                continue;
            }
            placeParticle(node);
            if (colorSource && !node.mDontPropogateColor)
                SetAttachmentColor(node, colorSource->mColorOverride, colorSource->mEnableExtraAdditiveDraw);
        }
        else
        {
            const auto slot = AnimationSlot(handle);
            auto& node = Effects::animations->mAnimations[slot];
            auto& child = node.mAnimation;
            const auto* source = node.mDontPropogateColor ? nullptr : colorSource;
            if (child.UpdateWithColorSource(nowNs, deltaNs, source))
            {
                if (ReleaseAt(*list, i, node, slot)) return;
                continue;
            }
            placeAnimation(node);
            if (source)
                SetAttachmentColor(child, source->mColorOverride, source->mEnableExtraAdditiveDraw,
                    source->mExtraAdditiveColor, source->mEnableExtraOverlayDraw, source->mExtraOverlayColor);
        }
        ++i;
    }
}

void AttachmentUpdateAt(AttachEffect* list, std::int64_t nowNs, std::uint64_t deltaNs)
{
    UpdateAttachmentEffects(list, nowNs, deltaNs, [](AttachReanim&) {}, [](TodParticleCluster&) {});
}

void AttachmentUpdateAndMoveAt(AttachEffect* list, float x, float y,
    std::int64_t nowNs, std::uint64_t deltaNs)
{
    UpdateAttachmentEffects(list, nowNs, deltaNs, [=](AttachReanim& node) {
        const auto position = node.mOffset * SexyVector2(x, y);
        node.mAnimation.mOverlayMatrix.m02 = position.x;
        node.mAnimation.mOverlayMatrix.m12 = position.y;
    }, [=](TodParticleCluster& node) {
        node.SystemMove(x + node.mOffset.x, y + node.mOffset.y);
    });
}

void AttachmentSetMatrix(const AttachEffect* list, const SexyTransform2D& matrix)
{
    const auto apply = [&](auto& node) { ApplyOverlay(node, matrix); };
    VisitEffects(list, apply, apply);
}

void AttachmentUpdateAndSetMatrixAt(AttachEffect* list, const SexyTransform2D& matrix,
    std::int64_t nowNs, std::uint64_t deltaNs, const Reanimation* colorSource)
{
    const auto apply = [&](auto& node) { ApplyOverlay(node, matrix); };
    UpdateAttachmentEffects(list, nowNs, deltaNs, apply, apply, colorSource);
}

void ReleaseAttachedParticle(SingleAttachment& child)
{
    if (!child) return;
    auto& node = Effects::particles->mClusters[child.slot];
    FreeEmptyGroup(node.mAttachment);
    ReleaseChild(node, child.slot);
    child = {};
}

void ReleaseAttachedParticle(SingleAttachment& child, ParticleEffect type)
{
    if (child && Effects::particles->mClusters[child.slot].mEffectType == type)
        ReleaseAttachedParticle(child);
}

void ReleaseAttachedAnimation(SingleAttachment& child)
{
    if (!child) return;
    auto& node = Effects::animations->mAnimations[child.slot];
    FreeEmptyGroup(node.mAttachment);
    ReleaseChild(node, child.slot);
    child = {};
}

TodParticleCluster* UpdateAttachedParticle(SingleAttachment& child, std::int64_t nowNs, std::uint64_t deltaNs)
{
    auto& cluster = Effects::particles->mClusters[child.slot];
    if (!cluster.Update(deltaNs, nowNs, nowNs - static_cast<std::int64_t>(deltaNs)))
        return &cluster;
    ReleaseAttachedParticle(child);
    return nullptr;
}

void AttachmentRebaseClock(const AttachEffect* list, std::int64_t previous, std::int64_t now)
{
    VisitEffects(list, [&](AttachReanim& node) { node.mAnimation.RebaseTime(now); },
        [&](TodParticleCluster& node) { node.RebaseClock(previous, now); });
}

void AttachmentPropogateColor(const AttachEffect* list, const Color& color, bool additive,
    const Color& additiveColor, bool overlay, const Color& overlayColor)
{
    VisitEffects(list, [&](AttachReanim& node) {
        if (node.mDontPropogateColor) return;
        auto& child = node.mAnimation;
        SetAttachmentColor(child, color, additive, additiveColor, overlay, overlayColor);
        child.PropogateColorToAttachments();
    }, [&](TodParticleCluster& node) {
        if (!node.mDontPropogateColor)
            SetAttachmentColor(node, color, additive);
    });
}

void DrawAttachments(const AttachEffect* list, Graphics* g, bool hidden, std::int64_t nowNs)
{
    VisitEffects(list, [&](AttachReanim& node) {
        if (!hidden || !node.mDontDrawIfParentHidden)
            node.mAnimation.Draw(g);
    }, [&](TodParticleCluster& node) {
        if (!hidden || !node.mDontDrawIfParentHidden)
            node.Draw(g, nowNs);
    });
}

static void ReturnParticleToScene(TodParticleCluster& cluster, std::int64_t previous, std::int64_t now, ParticleFade fade)
{
    cluster.mAttachment = NO_ATTACHMENT;
    if (fade.sourceSlot >= 0)
        cluster.FadeEmitterTo(fade.sourceSlot, fade.targetDefinition, now);
    cluster.RebaseClock(previous, now);
    cluster.ReturnToScene();
}

void DetachParticle(SingleAttachment& child, std::int64_t previous, std::int64_t now, ParticleFade fade)
{
    auto& cluster = Effects::particles->mClusters[child.slot];
    FreeEmptyGroup(cluster.mAttachment);
    child = {};
    ReturnParticleToScene(cluster, previous, now, fade);
}

void AttachmentDetach(AttachEffect* list, std::int64_t previous, std::int64_t now, ParticleFade fade)
{
    if (!list) return;
    auto& holder = *Effects::animations;
    while (list->Count())
    {
        const auto handle = list->Values()[0];
        if (handle & AttachmentHandle::Particle)
        {
            auto& cluster = Effects::particles->mClusters[AttachmentHandle::ParticleSlot(handle)];
            const auto empty = Erase(*list, 0, cluster.mAttachment);
            ReturnParticleToScene(cluster, previous, now, fade);
            if (empty) return;
        }
        else
        {
            const auto slot = AnimationSlot(handle);
            auto& node = holder.mAnimations[slot];
            const auto id = static_cast<ReanimationID>(holder.PackedID(slot));
            const auto empty = Erase(*list, 0, node.mAttachment);
            node.mAttachment = NO_ATTACHMENT;
            holder.InsertIndependent(id);
            node.mAnimation.RebaseTime(holder.mVisualTimeNs);
            if (empty) return;
        }
    }
}

void AttachmentReanimTypeDie(AttachEffect* list, ReanimationType type)
{
    if (!list) return;
    const auto* values = list->Values();
    for (unsigned i = 0; i < list->Count(); )
    {
        const auto handle = values[i];
        if (!(handle & AttachmentHandle::Particle))
        {
            const auto slot = AnimationSlot(handle);
            auto& node = Effects::animations->mAnimations[slot];
            if (node.mAnimation.mReanimationType == type)
            {
                if (ReleaseAt(*list, i, node, slot)) return;
                continue;
            }
        }
        ++i;
    }
}

void AttachmentParticleTypeDie(AttachEffect* list, ParticleEffect type)
{
    if (!list) return;
    const auto* values = list->Values();
    for (unsigned i = 0; i < list->Count(); )
    {
        const auto handle = values[i];
        if (handle & AttachmentHandle::Particle)
        {
            const auto slot = AttachmentHandle::ParticleSlot(handle);
            auto& node = Effects::particles->mClusters[slot];
            if (node.Definition() == &GeneratedDefinitions::Particles[type])
            {
                if (ReleaseAt(*list, i, node, slot)) return;
                continue;
            }
        }
        ++i;
    }
}

void AttachmentDie(AttachEffect* list)
{
    if (!list || !list->Count()) return;
    const unsigned count = list->Count();
    const auto* values = list->Values();
    list->top = 0;
    unsigned parent = NO_ATTACHMENT;
    for (unsigned i = 0; i < count; ++i)
    {
        const auto handle = values[i];
        if (handle & AttachmentHandle::Particle)
        {
            const auto slot = AttachmentHandle::ParticleSlot(handle);
            auto& node = Effects::particles->mClusters[slot];
            parent = node.mAttachment;
            ReleaseChild(node, slot);
        }
        else
        {
            const auto slot = AnimationSlot(handle);
            auto& node = Effects::animations->mAnimations[slot];
            parent = node.mAttachment;
            ReleaseChild(node, slot);
        }
    }
    FreeEmptyGroup(parent);
}
