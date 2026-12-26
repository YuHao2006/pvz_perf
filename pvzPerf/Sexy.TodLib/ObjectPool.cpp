#include "PagedPool.inl"
#include "TodParticle.h"
#include "Attachment.h"
#ifndef PVZ_PARTICLE_POOL_ONLY
#include "GameConstants.h"
#include "Lawn/Plant.h"
#include "Lawn/System/PlayerInfo.h"
#ifndef PVZ_GIFT_POOL_ONLY
#include "Lawn/Board.h"
#endif
#endif

// Instantiate each distinct slot map once. Different table lists can share it.
template class ObjectPool<PARTICLE_CLUSTER_CAPACITY>;
template class ObjectPool<PARTICLE_EMITTER_CAPACITY>;
template class ObjectPool<PARTICLE_POOL_CAPACITY>;

#define INSTANTIATE(Container, ...) \
    template class PoolDetail::Rows<__VA_ARGS__>; \
    template class Container<__VA_ARGS__>

template class Objects<TodParticleCluster>::Column<PARTICLE_CLUSTER_CAPACITY>;
INSTANTIATE(ObjectPool, PARTICLE_CLUSTER_CAPACITY, Objects<TodParticleCluster>::Column, ClusterIndexes);
template class Objects<TodParticleEmitter>::Column<PARTICLE_EMITTER_CAPACITY>;
INSTANTIATE(ObjectPool, PARTICLE_EMITTER_CAPACITY, Objects<TodParticleEmitter>::Column, EmitterSamples);
template class Objects<ParticleSlot>::Column<PARTICLE_POOL_CAPACITY>;
INSTANTIATE(ObjectPool, PARTICLE_POOL_CAPACITY, Objects<ParticleSlot>::Column, ParticleSamples);
template std::uint16_t ParticleClusterPool::Alloc<>();
template std::uint16_t ParticleEmitterPool::Alloc<>();
template std::uint16_t ParticlePool::Alloc<>();
template std::uint16_t PoolDetail::Rows<PARTICLE_POOL_CAPACITY, Objects<ParticleSlot>::Column, ParticleSamples>::IndexOf<TodParticle>(const TodParticle*) const noexcept;

#ifndef PVZ_PARTICLE_POOL_ONLY
template class ObjectPool<Plant::MagnetCapacity>;
template class ObjectPool<GARDEN_GIFT_CAPACITY>;
static_assert(std::is_trivial_v<MagnetItem>);
template class Objects<MagnetItem>::Column<Plant::MagnetCapacity>;
INSTANTIATE(ObjectPool, Plant::MagnetCapacity, Objects<MagnetItem>::Column);
template class Objects<PottedPlant>::Column<GARDEN_GIFT_CAPACITY>;
INSTANTIATE(ObjectPool, GARDEN_GIFT_CAPACITY, Objects<PottedPlant>::Column);
template std::uint16_t Plant::MagnetPool::Alloc<>();
template std::uint16_t ObjectPool<GARDEN_GIFT_CAPACITY, Objects<PottedPlant>::Column>::Alloc<>();

#ifndef PVZ_GIFT_POOL_ONLY
template class ObjectPool<ReanimationHolder::BodyCapacity>;
template class ObjectPool<ReanimationHolder::PickupCapacity>;
template class Objects<Plant>::Column<PLANT_POOL_CAPACITY>;
INSTANTIATE(DataArray, PLANT_POOL_CAPACITY, Objects<Plant>::Column, BoardState::ActorBodies, BoardState::PlantPoses);
template class Objects<Zombie>::Column<ZOMBIE_POOL_CAPACITY>;
INSTANTIATE(DataArray, ZOMBIE_POOL_CAPACITY, Objects<Zombie>::Column, BoardState::ActorBodies);
template class Objects<AttachReanim>::Column<ReanimationHolder::AttachedCapacity>;
INSTANTIATE(DataArray, ReanimationHolder::AttachedCapacity, Objects<AttachReanim>::Column);
template std::uint32_t BoardState::ActorStorage<Plant, PLANT_POOL_CAPACITY>::Alloc<>();
template std::uint32_t BoardState::ActorStorage<Zombie, ZOMBIE_POOL_CAPACITY>::Alloc<>();
template std::uint32_t ReanimationHolder::AttachedPool::Alloc(
    ReanimationHolder&, ReanimationType&, float&, float&, BoardDrawPlacement&, std::int64_t&);

template class Objects<Reanimation>::Column<ReanimationHolder::BodyCapacity>;
INSTANTIATE(ObjectPool, ReanimationHolder::BodyCapacity, Objects<Reanimation>::Column);
template class Objects<Reanimation>::Column<ReanimationHolder::PickupCapacity>;
INSTANTIATE(ObjectPool, ReanimationHolder::PickupCapacity, Objects<Reanimation>::Column);
template class Objects<Reanimation>::Column<ReanimationHolder::Capacity>;
INSTANTIATE(ObjectPool, ReanimationHolder::Capacity, Objects<Reanimation>::Column);
template std::uint16_t ReanimationHolder::AnimationPool::Alloc(
    ReanimationHolder&, ReanimationType&, float&, float&, BoardDrawPlacement&, std::int64_t&);
template std::uint16_t ReanimationHolder::AnimationPool::Alloc<>();

template class Objects<Pickup>::Column<PICKUP_POOL_CAPACITY>;
INSTANTIATE(ObjectPool, PICKUP_POOL_CAPACITY, Objects<Pickup>::Column, BoardState::PickupDrawSlots);
template class Objects<GridItem>::Column<GRID_ITEM_POOL_CAPACITY>;
INSTANTIATE(ObjectPool, GRID_ITEM_POOL_CAPACITY, Objects<GridItem>::Column, BoardState::GridItemCells);
template class Objects<Projectile>::Column<PROJECTILE_POOL_CAPACITY>;
INSTANTIATE(ObjectPool, PROJECTILE_POOL_CAPACITY, Objects<Projectile>::Column);
template class Objects<LawnMower>::Column<LAWNMOWER_POOL_CAPACITY>;
INSTANTIATE(ObjectPool, LAWNMOWER_POOL_CAPACITY, Objects<LawnMower>::Column);
template std::uint16_t BoardState::PickupPool::Alloc<>();
template std::uint16_t BoardState::GridItemPool::Alloc(Board&, GridItemType&, int&, int&);
template std::uint16_t ObjectPool<PROJECTILE_POOL_CAPACITY, Objects<Projectile>::Column>::Alloc(
    int&, int&, BoardDrawPlacement&, int&, ProjectileType&);
template std::uint16_t ObjectPool<PROJECTILE_POOL_CAPACITY, Objects<Projectile>::Column>::Alloc(
    int&, int&, BoardDrawPlacement&, int&, ProjectileType&, std::int64_t&);
template std::uint16_t ObjectPool<LAWNMOWER_POOL_CAPACITY, Objects<LawnMower>::Column>::Alloc(Board&, int&);
template std::uint16_t ObjectPool<LAWNMOWER_POOL_CAPACITY, Objects<LawnMower>::Column>::Alloc<>();
#endif
#endif
