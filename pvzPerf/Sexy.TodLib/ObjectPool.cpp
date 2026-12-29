#include "PagedPool.inl"
#include "TodParticle.h"
#include "Attachment.h"
#ifndef PVZ_PARTICLE_POOL_ONLY
#include "GameConstants.h"
#include "Lawn/Plant.h"
#include "Lawn/System/PlayerInfo.h"
#ifndef PVZ_GIFT_POOL_ONLY
#include "Lawn/Board.h"
#include "Lawn/Widget/ActorDemo.h"
#endif
#endif

// Instantiate each distinct slot map once. Different table lists can share it.
template class ObjectPool<PARTICLE_CLUSTER_PAGE_SIZE>;
template class ObjectPool<PARTICLE_EMITTER_PAGE_SIZE>;
template class ObjectPool<PARTICLE_PAGE_SIZE>;

#define INSTANTIATE(Container, ...) \
    template class PoolDetail::Rows<__VA_ARGS__>; \
    template class Container<__VA_ARGS__>

template class SlotSelection<PARTICLE_CLUSTER_PAGE_SIZE>;
template class Objects<TodParticleCluster>::Column<PARTICLE_CLUSTER_PAGE_SIZE>;
template class SlotIndexTable<1, MAX_GRID_SIZE_Y + 2>::Column<PARTICLE_CLUSTER_PAGE_SIZE>;
INSTANTIATE(ObjectPool, PARTICLE_CLUSTER_PAGE_SIZE, Objects<TodParticleCluster>::Column, SlotSelection, ParticleDrawGroups::Column);
template class PagedPool<ParticleClusterPage>;
template struct SlotIndexRange<PagedPool<ParticleClusterPage>>;
template class Objects<TodParticleEmitter>::Column<PARTICLE_EMITTER_PAGE_SIZE>;
INSTANTIATE(ObjectPool, PARTICLE_EMITTER_PAGE_SIZE, Objects<TodParticleEmitter>::Column, EmitterSamples);
template class PagedPool<ParticleEmitterPage>;
template class Objects<ParticleSlot>::Column<PARTICLE_PAGE_SIZE>;
INSTANTIATE(ObjectPool, PARTICLE_PAGE_SIZE, Objects<ParticleSlot>::Column, ParticleSamples);
template class PagedPool<ParticlePage>;
template std::uint32_t PagedPool<ParticleClusterPage>::Alloc<>();
template std::uint32_t PagedPool<ParticleEmitterPage>::Alloc<>();
template std::uint32_t PagedPool<ParticlePage>::Alloc<>();
template unsigned PagedPool<ParticlePage>::IndexOf<TodParticle>(const TodParticle*) const noexcept;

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
template class ObjectPool<Lawn::DemoCapacity>;
template class Objects<PlantDemo>::Column<Lawn::DemoCapacity>;
template class Objects<ZombieDemo>::Column<Lawn::DemoCapacity>;
INSTANTIATE(ObjectPool, Lawn::DemoCapacity, Objects<PlantDemo>::Column);
INSTANTIATE(ObjectPool, Lawn::DemoCapacity, Objects<ZombieDemo>::Column);
template std::uint16_t Lawn::PlantDemoPool::Alloc(SeedType&, std::int64_t&);
template std::uint16_t Lawn::PlantDemoPool::Alloc(SeedType&, std::int64_t&, ReanimAction&);
template std::uint16_t Lawn::ZombieDemoPool::Alloc(ZombieType&, std::int64_t&);
template std::uint16_t Lawn::ZombieDemoPool::Alloc(StandaloneZombie&);

template class ObjectPool<ReanimationHolder::BodyCapacity>;
template class ObjectPool<PICKUP_PAGE_SIZE>;
template<unsigned N>
void BoardState::PlantObjects<N>::Construct(unsigned slot)
{
    ::new (this->Address(slot)) Plant();
}

template class Objects<Plant>::Column<PLANT_POOL_CAPACITY>;
INSTANTIATE(DataArray, PLANT_POOL_CAPACITY, BoardState::PlantObjects, BoardState::PlantBodies);
template<unsigned N>
void BoardState::ZombieColumns<N>::Construct(unsigned slot) noexcept
{
    visuals[slot] = {};
}

template class Objects<Zombie>::Column<ZOMBIE_PAGE_SIZE>;
template class SlotIndexTable<2, MAX_GRID_SIZE_Y>::Column<ZOMBIE_PAGE_SIZE>;
INSTANTIATE(DataArray, ZOMBIE_PAGE_SIZE, Objects<Zombie>::Column, BoardState::ZombieColumns, BoardState::ZombieRows::Column);
template class PagedPool<BoardState::ZombiePool>;
template struct SlotIndexRange<PagedPool<BoardState::ZombiePool>>;
template class Objects<LargeAttachmentGroup>::Column<AttachmentPool::PageSize>;
INSTANTIATE(ObjectPool, AttachmentPool::PageSize, Objects<LargeAttachmentGroup>::Column, AttachmentOwners);
template class PagedPool<AttachmentStorage::PageType, SlotEncoding::PageInHighWord>;
template std::uint32_t AttachmentStorage::Alloc<>();

template class Objects<AttachReanim>::Column<ReanimationHolder::PageSize>;
template class SlotIndexTable<1, 1>::Column<ReanimationHolder::PageSize>;
INSTANTIATE(DataArray, ReanimationHolder::PageSize, Objects<AttachReanim>::Column, ReanimationHolder::IndependentIndex::Column);
template class PagedPool<ReanimationHolder::AnimationPage, SlotEncoding::PageInHighWord>;
template struct SlotIndexRange<ReanimationHolder::AnimationPool>;
template std::uint32_t BoardState::PlantPool::Alloc<>();
template std::uint32_t PagedPool<BoardState::ZombiePool>::Alloc<>();

template class Objects<ZombieBodyReanimation>::Column<ZOMBIE_PAGE_SIZE>;
INSTANTIATE(ObjectPool, ZOMBIE_PAGE_SIZE, Objects<ZombieBodyReanimation>::Column);
template class PagedPool<ReanimationHolder::ZombieBodyPage>;
template class Objects<PickupBodyReanimation>::Column<PICKUP_PAGE_SIZE>;
INSTANTIATE(ObjectPool, PICKUP_PAGE_SIZE, Objects<PickupBodyReanimation>::Column);
template class PagedPool<ReanimationHolder::PickupBodyPage>;

template class Objects<Pickup>::Column<PICKUP_PAGE_SIZE>;
template class SlotIndexTable<1, BoardState::PickupPhaseCount>::Column<PICKUP_PAGE_SIZE>;
INSTANTIATE(ObjectPool, PICKUP_PAGE_SIZE, Objects<Pickup>::Column, BoardState::PickupPhases::Column);
template class PagedPool<BoardState::PickupPage>;
template struct SlotIndexRange<PagedPool<BoardState::PickupPage>>;
template class Objects<GridItem>::Column<GRID_ITEM_POOL_CAPACITY>;
INSTANTIATE(ObjectPool, GRID_ITEM_POOL_CAPACITY, Objects<GridItem>::Column, BoardState::GridItemLinks);
template class Objects<Projectile>::Column<PROJECTILE_PAGE_SIZE>;
INSTANTIATE(ObjectPool, PROJECTILE_PAGE_SIZE, Objects<Projectile>::Column);
template class PagedPool<BoardState::ProjectilePage>;
template class Objects<LawnMower>::Column<LAWNMOWER_POOL_CAPACITY>;
INSTANTIATE(ObjectPool, LAWNMOWER_POOL_CAPACITY, Objects<LawnMower>::Column);
template std::uint32_t PagedPool<BoardState::PickupPage>::Alloc<>();
template std::uint16_t ObjectPool<GRID_ITEM_POOL_CAPACITY, Objects<GridItem>::Column, BoardState::GridItemLinks>::Alloc(Board&, GridItemType&, int&, int&);
template std::uint32_t PagedPool<BoardState::ProjectilePage>::Alloc<>();
template std::uint16_t ObjectPool<LAWNMOWER_POOL_CAPACITY, Objects<LawnMower>::Column>::Alloc(Board&, int&);
template std::uint16_t ObjectPool<LAWNMOWER_POOL_CAPACITY, Objects<LawnMower>::Column>::Alloc<>();
#endif
#endif
