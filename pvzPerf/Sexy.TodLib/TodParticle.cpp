#include "TodDebug.h"
#include "Definition.h"
#include "TodParticle.h"
#include "EffectSystem.h"
#include "Reanimator.h"
#include "ReanimClock.h"
#include "GameConstants.h"
#include "generated/GeneratedDefinitions.h"
#include "graphics/Graphics.h"
#include "graphics/AtlasDraw.h"
#include "graphics/DDInterface.h"
#include "graphics/RenderInterface.h"
#include <stdexcept>
#include <limits>

void DrawParticleSprite(Graphics* g, ParticleEffect effect, float x, float y)
{
    const auto& definition = gParticleDefArray[effect];
    const auto& region = definition.mImageRects[0];
    DrawAtlasImage(g, TextureSource{definition.mTextures[0], 0}, region,
                   x + region.mLeft, y + region.mTop);
}

namespace
{
// 原素材参数的 10ms 标度，仅用于单位换算，不是独立的模拟步长。
constexpr std::int64_t ParticleSourceIntervalNs = 10'000'000;
constexpr std::int64_t ParticleCycle = ParticleClock::Cycle;
using ParticleClock::LifeFraction;
constexpr std::uint32_t RandomMultiplier = 1664525U;
constexpr std::uint32_t RandomIncrement = 1013904223U;
constexpr std::uint32_t InverseMultiplier = 4276115653U;
static_assert(std::uint32_t(std::uint64_t(RandomMultiplier) * InverseMultiplier) == 1U);

std::uint32_t NextParticleRandom(std::uint32_t& state)
{
	// Explicit state belongs to the effect and is saved with it. No global
	// draws occur during zero-duration or paused updates.
	state = state * RandomMultiplier + RandomIncrement;
	return state;
}
template<size_t Tracks>
void SampleInterpolation(InterpolationCache<Tracks>& cache, int fieldCount, std::uint32_t& state)
{
    TOD_ASSERT(fieldCount >= 0 && fieldCount <= MAX_PARTICLE_FIELDS);
    const auto sample = [&] { return static_cast<float>(NextParticleRandom(state) >> 8) * 0x1p-24f; };
    for (int i = 0; i < fieldCount; ++i)
    {
        cache.mFields[i][0] = sample();
        cache.mFields[i][1] = sample();
    }
    for (float& value : cache.mTracks)
        value = sample();
}

float ShakeSample(std::uint32_t seed, std::int64_t age, unsigned axis)
{
	if (age < 0) return 0.0f;
	std::uint32_t value = seed ^ static_cast<std::uint32_t>(age) * 0x9e3779b9U ^
		static_cast<std::uint32_t>(std::uint64_t(age) >> 32) ^ axis * 0x85ebca6bU;
	value ^= value >> 16; value *= 0x7feb352dU;
	value ^= value >> 15; value *= 0x846ca68bU;
	value ^= value >> 16;
	return static_cast<float>(value >> 8) * (2.0f / 16777216.0f) - 1.0f;
}
std::int64_t SampleClockIncrement(float rate, std::uint64_t deltaNs)
{
	// Source rates are per second, independent of the current logic frequency.
	const double units = static_cast<double>(rate) * static_cast<double>(deltaNs) * 1000.0;
	if (!std::isfinite(units) || units >= static_cast<double>(std::numeric_limits<std::int64_t>::max()) ||
		units <= static_cast<double>(std::numeric_limits<std::int64_t>::min()))
		throw std::overflow_error("particle sampled rate exceeds clock range");
	return static_cast<std::int64_t>(std::llround(units));
}
}

float TodParticleEmitter::RandomFloat(float maximum)
{
	return static_cast<float>(NextParticleRandom(mParticleCluster->mRandomState) >> 8) *
		(1.0f / 16777216.0f) * maximum;
}
int TodParticleEmitter::RandomInt(int maximum)
{
	return maximum > 0 ? static_cast<int>(NextParticleRandom(mParticleCluster->mRandomState) %
		static_cast<std::uint32_t>(maximum)) : 0;
}
int gParticleDefCount;                      // [0x6A9F08]
TodParticleDefinition* gParticleDefArray;   // [0x6A9F0C]
std::atomic<bool> gParticleAllDefinitionDataLoaded{false};
static int gParticleParamArraySize;				// [0x6A9F10]
static ParticleParams* gParticleParamArray;		// [0x6A9F14]

ParticleParams gLawnParticleArray[(int)ParticleEffect::NUM_PARTICLES] = {
	{ ParticleEffect::PARTICLE_MELONSPLASH, "particles\\MelonImpact.xml" },
	{ ParticleEffect::PARTICLE_WINTERMELON, "particles\\WinterMelonImpact.xml" },
	{ ParticleEffect::PARTICLE_FUMECLOUD, "particles\\FumeCloud.xml" },
	{ ParticleEffect::PARTICLE_POPCORNSPLASH, "particles\\PopcornSplash.xml" },
	{ ParticleEffect::PARTICLE_POWIE, "particles\\Powie.xml" },
	{ ParticleEffect::PARTICLE_JACKEXPLODE, "particles\\JackExplode.xml" },
	{ ParticleEffect::PARTICLE_ZOMBIE_HEAD, "particles\\ZombieHead.xml" },
	{ ParticleEffect::PARTICLE_ZOMBIE_ARM, "particles\\ZombieArm.xml" },
	{ ParticleEffect::PARTICLE_ZOMBIE_TRAFFIC_CONE, "particles\\ZombieTrafficCone.xml" },
	{ ParticleEffect::PARTICLE_ZOMBIE_PAIL, "particles\\ZombiePail.xml" },
	{ ParticleEffect::PARTICLE_ZOMBIE_HELMET, "particles\\ZombieHelmet.xml" },
	{ ParticleEffect::PARTICLE_ZOMBIE_FLAG, "particles\\ZombieFlag.xml" },
	{ ParticleEffect::PARTICLE_ZOMBIE_DOOR, "particles\\ZombieDoor.xml" },
	{ ParticleEffect::PARTICLE_ZOMBIE_NEWSPAPER, "particles\\ZombieNewspaper.xml" },
	{ ParticleEffect::PARTICLE_ZOMBIE_HEADLIGHT, "particles\\ZombieHeadLight.xml" },
	{ ParticleEffect::PARTICLE_POW, "particles\\Pow.xml" },
	{ ParticleEffect::PARTICLE_ZOMBIE_POGO, "particles\\ZombiePogo.xml" },
	{ ParticleEffect::PARTICLE_ZOMBIE_NEWSPAPER_HEAD, "particles\\ZombieNewspaperHead.xml" },
	{ ParticleEffect::PARTICLE_ZOMBIE_BALLOON_HEAD, "particles\\ZombieBalloonHead.xml" },
	{ ParticleEffect::PARTICLE_SOD_ROLL, "particles\\SodRoll.xml" },
	{ ParticleEffect::PARTICLE_GRAVE_STONE_RISE, "particles\\GraveStoneRise.xml" },
	{ ParticleEffect::PARTICLE_PLANTING, "particles\\Planting.xml" },
	{ ParticleEffect::PARTICLE_PLANTING_POOL, "particles\\PlantingPool.xml" },
	{ ParticleEffect::PARTICLE_ZOMBIE_RISE, "particles\\ZombieRise.xml" },
	{ ParticleEffect::PARTICLE_GRAVE_BUSTER, "particles\\GraveBuster.xml" },
	{ ParticleEffect::PARTICLE_GRAVE_BUSTER_DIE, "particles\\GraveBusterDie.xml" },
	{ ParticleEffect::PARTICLE_POOL_SPLASH, "particles\\PoolSplash.xml" },
	{ ParticleEffect::PARTICLE_ICE_SPARKLE, "particles\\IceSparkle.xml" },
	{ ParticleEffect::PARTICLE_SEED_PACKET, "particles\\SeedPacket.xml" },
	{ ParticleEffect::PARTICLE_TALL_NUT_BLOCK, "particles\\TallNutBlock.xml" },
	{ ParticleEffect::PARTICLE_DOOM, "particles\\Doom.xml" },
	{ ParticleEffect::PARTICLE_DIGGER_RISE, "particles\\DiggerRise.xml" },
	{ ParticleEffect::PARTICLE_DIGGER_TUNNEL, "particles\\DiggerTunnel.xml" },
	{ ParticleEffect::PARTICLE_DANCER_RISE, "particles\\DancerRise.xml" },
	{ ParticleEffect::PARTICLE_POOL_SPARKLY, "particles\\PoolSparkly.xml" },
	{ ParticleEffect::PARTICLE_WALLNUT_EAT_SMALL, "particles\\WallnutEatSmall.xml" },
	{ ParticleEffect::PARTICLE_WALLNUT_EAT_LARGE, "particles\\WallnutEatLarge.xml" },
	{ ParticleEffect::PARTICLE_PEA_SPLAT, "particles\\PeaSplat.xml" },
	{ ParticleEffect::PARTICLE_BUTTER_SPLAT, "particles\\ButterSplat.xml" },
	{ ParticleEffect::PARTICLE_CABBAGE_SPLAT, "particles\\CabbageSplat.xml" },
	{ ParticleEffect::PARTICLE_PUFF_SPLAT, "particles\\PuffSplat.xml" },
	{ ParticleEffect::PARTICLE_STAR_SPLAT, "particles\\StarSplat.xml" },
	{ ParticleEffect::PARTICLE_ICE_TRAP, "particles\\IceTrap.xml" },
	{ ParticleEffect::PARTICLE_SNOWPEA_SPLAT, "particles\\SnowPeaSplat.xml" },
	{ ParticleEffect::PARTICLE_SNOWPEA_PUFF, "particles\\SnowPeaPuff.xml" },
	{ ParticleEffect::PARTICLE_SNOWPEA_TRAIL, "particles\\SnowPeaTrail.xml" },
	{ ParticleEffect::PARTICLE_LANTERN_SHINE, "particles\\LanternShine.xml" },
	{ ParticleEffect::PARTICLE_SEED_PACKET_PICKUP, "particles\\Award.xml" },
	{ ParticleEffect::PARTICLE_POTATO_MINE, "particles\\PotatoMine.xml" },
	{ ParticleEffect::PARTICLE_POTATO_MINE_RISE, "particles\\PotatoMineRise.xml" },
	{ ParticleEffect::PARTICLE_PUFFSHROOM_TRAIL, "particles\\PuffShroomTrail.xml" },
	{ ParticleEffect::PARTICLE_PUFFSHROOM_MUZZLE, "particles\\PuffShroomMuzzle.xml" },
	{ ParticleEffect::PARTICLE_SEED_PACKET_FLASH, "particles\\SeedPacketFlash.xml" },
	{ ParticleEffect::PARTICLE_WHACK_A_ZOMBIE_RISE, "particles\\WhackAZombieRise.xml" },
	{ ParticleEffect::PARTICLE_ZOMBIE_LADDER, "particles\\ZombieLadder.xml" },
	{ ParticleEffect::PARTICLE_UMBRELLA_REFLECT, "particles\\UmbrellaReflect.xml" },
	{ ParticleEffect::PARTICLE_SEED_PACKET_PICK, "particles\\SeedPacketPick.xml" },
	{ ParticleEffect::PARTICLE_ICE_TRAP_ZOMBIE, "particles\\IceTrapZombie.xml" },
	{ ParticleEffect::PARTICLE_ICE_TRAP_RELEASE, "particles\\IceTrapRelease.xml" },
	{ ParticleEffect::PARTICLE_ZAMBONI_SMOKE, "particles\\ZamboniSmoke.xml" },
	{ ParticleEffect::PARTICLE_GLOOMCLOUD, "particles\\GloomCloud.xml" },
	{ ParticleEffect::PARTICLE_ZOMBIE_POGO_HEAD, "particles\\ZombiePogoHead.xml" },
	{ ParticleEffect::PARTICLE_ZAMBONI_TIRE, "particles\\ZamboniTire.xml" },
	{ ParticleEffect::PARTICLE_ZAMBONI_EXPLOSION, "particles\\ZamboniExplosion.xml" },
	{ ParticleEffect::PARTICLE_ZAMBONI_EXPLOSION2, "particles\\ZamboniExplosion2.xml" },
	{ ParticleEffect::PARTICLE_CATAPULT_EXPLOSION, "particles\\CatapultExplosion.xml" },
	{ ParticleEffect::PARTICLE_MOWER_CLOUD, "particles\\MowerCloud.xml" },
	{ ParticleEffect::PARTICLE_BOSS_ICE_BALL, "particles\\BossIceBallTrail.xml" },
	{ ParticleEffect::PARTICLE_BLASTMARK, "particles\\BlastMark.xml" },
	{ ParticleEffect::PARTICLE_COIN_PICKUP_ARROW, "particles\\CoinPickupArrow.xml" },
	{ ParticleEffect::PARTICLE_PRESENT_PICKUP, "particles\\PresentPickup.xml" },
	{ ParticleEffect::PARTICLE_IMITATER_MORPH, "particles\\ImitaterMorph.xml" },
	{ ParticleEffect::PARTICLE_MOWERED_ZOMBIE_HEAD, "particles\\MoweredZombieHead.xml" },
	{ ParticleEffect::PARTICLE_MOWERED_ZOMBIE_ARM, "particles\\MoweredZombieArm.xml" },
	{ ParticleEffect::PARTICLE_ZOMBIE_HEAD_POOL, "particles\\ZombieHeadPool.xml" },
	{ ParticleEffect::PARTICLE_ZOMBIE_BOSS_FIREBALL, "particles\\Zombie_boss_fireball.xml" },
	{ ParticleEffect::PARTICLE_FIREBALL_DEATH, "particles\\FireballDeath.xml" },
	{ ParticleEffect::PARTICLE_ICEBALL_DEATH, "particles\\IceballDeath.xml" },
	{ ParticleEffect::PARTICLE_ICEBALL_TRAIL, "particles\\Iceball_Trail.xml" },
	{ ParticleEffect::PARTICLE_FIREBALL_TRAIL, "particles\\Fireball_Trail.xml" },
	{ ParticleEffect::PARTICLE_BOSS_EXPLOSION, "particles\\BossExplosion.xml" },
	{ ParticleEffect::PARTICLE_SCREEN_FLASH, "particles\\ScreenFlash.xml" },
	{ ParticleEffect::PARTICLE_TROPHY_SPARKLE, "particles\\TrophySparkle.xml" },
	{ ParticleEffect::PARTICLE_PORTAL_CIRCLE, "particles\\PortalCircle.xml" },
	{ ParticleEffect::PARTICLE_PORTAL_SQUARE, "particles\\PortalSquare.xml" },
	{ ParticleEffect::PARTICLE_POTTED_PLANT_GLOW, "particles\\PottedPlantGlow.xml" },
	{ ParticleEffect::PARTICLE_POTTED_WATER_PLANT_GLOW, "particles\\PottedWaterPlantGlow.xml" },
	{ ParticleEffect::PARTICLE_POTTED_ZEN_GLOW, "particles\\PottedZenGlow.xml" },
	{ ParticleEffect::PARTICLE_MIND_CONTROL, "particles\\MindControl.xml" },
	{ ParticleEffect::PARTICLE_VASE_SHATTER, "particles\\VaseShatter.xml" },
	{ ParticleEffect::PARTICLE_VASE_SHATTER_LEAF, "particles\\VaseShatterLeaf.xml" },
	{ ParticleEffect::PARTICLE_VASE_SHATTER_ZOMBIE, "particles\\VaseShatterZombie.xml" },
	{ ParticleEffect::PARTICLE_AWARD_PICKUP_ARROW, "particles\\AwardPickupArrow.xml" },
	{ ParticleEffect::PARTICLE_ZOMBIE_SEAWEED, "particles\\Zombie_seaweed.xml" },
	{ ParticleEffect::PARTICLE_ZOMBIE_MUSTACHE, "particles\\ZombieMustache.xml" },
	{ ParticleEffect::PARTICLE_ZOMBIE_SUNGLASS, "particles\\ZombieFutureGlasses.xml" },
	{ ParticleEffect::PARTICLE_ZOMBIE_PINATA, "particles\\Pinata.xml" },
	{ ParticleEffect::PARTICLE_DUST_SQUASH, "particles\\Dust_Squash.xml" },
	{ ParticleEffect::PARTICLE_DUST_FOOT, "particles\\Dust_Foot.xml" },
	{ ParticleEffect::PARTICLE_ZOMBIE_DAISIES, "particles\\Daisy.xml" },
	{ ParticleEffect::PARTICLE_CREDIT_STROBE, "particles\\Credits_Strobe.xml" },
	{ ParticleEffect::PARTICLE_CREDITS_RAYSWIPE, "particles\\Credits_RaysWipe.xml" },
	{ ParticleEffect::PARTICLE_CREDITS_ZOMBIEHEADWIPE, "particles\\Credits_ZombieHeadWipe.xml" },
	{ ParticleEffect::PARTICLE_STARBURST, "particles\\Starburst.xml" },
	{ ParticleEffect::PARTICLE_CREDITS_FOG, "particles\\Credits_fog.xml" },
	{ ParticleEffect::PARTICLE_PERSENT_PICK_UP_ARROW, "particles\\UpsellArrow.xml" },
};

//0x515CE0
void TodParticleLoadDefinitions(ParticleParams* theParticleParamArray, int theParticleParamArraySize)
{
	if (gParticleParamArray || gParticleDefArray)
		return;
	if (theParticleParamArray != gLawnParticleArray ||
		theParticleParamArraySize != (int)ParticleEffect::NUM_PARTICLES)
		throw std::invalid_argument("invalid static particle catalog");
	gParticleAllDefinitionDataLoaded.store(false,std::memory_order_release);
	gParticleParamArraySize = theParticleParamArraySize;
	gParticleParamArray = theParticleParamArray;
	gParticleDefCount = theParticleParamArraySize;
	gParticleDefArray = GeneratedDefinitions::Particles;

	try
	{
	GeneratedDefinitions::LoadParticleImages();
	if (gSexyAppBase)
		gSexyAppBase->mCompletedLoadingThreadTasks += 6 * gParticleParamArraySize;
	gParticleAllDefinitionDataLoaded.store(true,std::memory_order_release);
	}
	catch (...)
	{
		TodParticleFreeDefinitions();
		throw;
	}
}

//0x515E30
void TodParticleFreeDefinitions()
{
	gParticleAllDefinitionDataLoaded.store(false,std::memory_order_release);
	GeneratedDefinitions::ReleaseParticleImages();
	gParticleDefArray = nullptr;
	gParticleDefCount = 0;
	gParticleParamArray = nullptr;
	gParticleParamArraySize = 0;
}

TodParticleDefinition* TodParticleCluster::CustomDefinition() const noexcept
{
    for (const auto& [slot, definition] : mParticleHolder->mCustomDefinitions)
        if (slot == mSlot) return definition;
    return nullptr;
}

std::span<TodParticleEmitter> TodParticleCluster::EmitterBlock() const
{
    auto& pool = mParticleHolder->mEmitters;
    const unsigned head = mParticleHolder->mParticleClusters.Head(mSlot);
    return pool.DataArrayRun(pool.PackedID(head));
}

void TodParticleCluster::SetBoardDrawOrder(int theLegacyOrder)
{
	SetBoardDrawPlacement(BoardDrawPlacement::Decode(theLegacyOrder));
}

void TodParticleCluster::SetBoardDrawPlacement(BoardDrawPlacement thePlacement)
{
	using Stage = BoardDrawPlacement::Stage;
	mBoardDrawRowOrScreenPass = thePlacement.mPass;
	mDrawPosition = thePlacement.mPosition;
	if (mEffectType == PARTICLE_ZOMBIE_BOSS_FIREBALL && thePlacement.mStage == Stage::Screen &&
		thePlacement.mPass == static_cast<unsigned>(ScreenDrawPass::LawnTop) && mDrawPosition >= 7)
	{
		const unsigned aPosition = static_cast<unsigned>(mDrawPosition - 7);
		if (aPosition % RENDER_LAYER_ROW_OFFSET == 0 && aPosition / RENDER_LAYER_ROW_OFFSET < MAX_GRID_SIZE_Y)
		{
			mBoardDrawRowOrScreenPass = static_cast<std::uint8_t>(aPosition / RENDER_LAYER_ROW_OFFSET);
			mBoardDrawPhase = ParticleDrawPhase::BossSpitBurst;
			if (mParticleHolder)
				mParticleHolder->RefreshBoardDrawSlot(*this);
			return;
		}
	}
	switch (thePlacement.mStage)
	{
	case Stage::Boundary: mBoardDrawPhase = ParticleDrawPhase::Boundary; break;
	case Stage::Ground: mBoardDrawPhase = ParticleDrawPhase::Ground; break;
	case Stage::Approach: mBoardDrawPhase = ParticleDrawPhase::LawnApproach; break;
	case Stage::Plant: mBoardDrawPhase = ParticleDrawPhase::PlantForeground; break;
	case Stage::Zombie: mBoardDrawPhase = ParticleDrawPhase::ZombieForeground; break;
	case Stage::PostFlight:
		if (mDrawPosition == 0 && mEffectType == PARTICLE_WALLNUT_EAT_SMALL)
			mBoardDrawPhase = ParticleDrawPhase::NutCrumbs;
		else if (mDrawPosition == 1)
			mBoardDrawPhase = ParticleDrawPhase::ProjectileImpact;
		else
			mBoardDrawPhase = ParticleDrawPhase::PostFlight;
		break;
	case Stage::Screen: mBoardDrawPhase = ParticleDrawPhase::ScreenForeground; break;
	}
	if (mParticleHolder)
		mParticleHolder->RefreshBoardDrawSlot(*this);
}

void TodParticleCluster::SetAttachment(bool theAttached)
{
	mIsAttachment = theAttached;
	if (mParticleHolder)
		mParticleHolder->RefreshBoardDrawSlot(*this);
}

void TodParticleCluster::SetCutsceneAttachment()
{
	mDrawAsCutsceneParticle = true;
	SetAttachment(true);
}

int TodParticleCluster::LegacyPlacementOrder() const
{
	const int row = mBoardDrawRowOrScreenPass * RENDER_LAYER_ROW_OFFSET;
	switch (mBoardDrawPhase)
	{
	case ParticleDrawPhase::Boundary:
		return BoardBoundaryPosition{static_cast<BoardBoundaryPass>(mBoardDrawRowOrScreenPass), mDrawPosition}.LegacyOrder();
	case ParticleDrawPhase::LawnApproach:
		return LawnApproachPosition{mBoardDrawRowOrScreenPass, static_cast<unsigned>(mDrawPosition)}.LegacyOrder();
	case ParticleDrawPhase::PlantForeground:
		return PlantForegroundPosition{mBoardDrawRowOrScreenPass, static_cast<unsigned>(mDrawPosition)}.LegacyOrder();
	case ParticleDrawPhase::Ground:
		return GroundDrawPosition{mBoardDrawRowOrScreenPass, static_cast<unsigned>(mDrawPosition)}.LegacyOrder();
	case ParticleDrawPhase::NutCrumbs: return RENDER_LAYER_PROJECTILE + row;
	case ParticleDrawPhase::PostFlight:
		return PostFlightDrawPosition{mBoardDrawRowOrScreenPass, static_cast<unsigned>(mDrawPosition)}.LegacyOrder();
	case ParticleDrawPhase::ScreenForeground:
		return ScreenBoardPosition{static_cast<ScreenDrawPass>(mBoardDrawRowOrScreenPass), mDrawPosition}.LegacyOrder();
	case ParticleDrawPhase::ProjectileImpact: return RENDER_LAYER_PROJECTILE + 1 + row;
	case ParticleDrawPhase::BossSpitBurst: return RENDER_LAYER_TOP + 6 + row;
	case ParticleDrawPhase::ZombieForeground:
		return ZombieForegroundPosition{mBoardDrawRowOrScreenPass, static_cast<unsigned>(mDrawPosition)}.LegacyOrder();
	}
	return mDrawPosition;
}

unsigned TodParticleCluster::EmitterCapacity(const TodParticleDefinition& definition, ParticleEffect type)
{
	const int count = definition.mEmitterDefCount;
	// These effects have no external CrossFade call. Keep both slots if
	// a replacement definition activates both or links a duration target.
	if (count == 2 && (type == ParticleEffect::PARTICLE_ZAMBONI_SMOKE ||
		type == ParticleEffect::PARTICLE_ICE_TRAP_ZOMBIE ||
		type == ParticleEffect::PARTICLE_BOSS_ICE_BALL))
	{
		const auto& source = definition.mEmitterDefs[0];
		const auto& target = definition.mEmitterDefs[1];
		if (source.mOnDurationEmitterIndex < 0 && !FloatTrackIsSet(source.mCrossFadeDuration) &&
			FloatTrackIsSet(target.mCrossFadeDuration))
			return 1;
	}
	return std::bit_ceil(static_cast<unsigned>(std::clamp(count, 1, MAX_EMITTERS_PER_CLUSTER)));
}

//0x515E90 : (edx = theEffectType, *theDefinition, ecx = theRenderOrder, theY, theX, *this)
void TodParticleCluster::TodParticleInitializeFromDef(float theX, float theY, BoardDrawPlacement thePlacement, TodParticleDefinition* theDefinition, ParticleEffect theEffectType, std::int64_t nowNs, std::uint32_t theVariant)
{
	TOD_ASSERT(mParticleHolder);
	mEffectType = theEffectType;
    if (Definition() != theDefinition)
    {
        mParticleHolder->mCustomDefinitions.emplace_back(mSlot, theDefinition);
        mHasCustomDefinition = true;
    }
	mVariant = theVariant;
	SetBoardDrawPlacement(thePlacement);
	auto slots = EmitterBlock();
	mRandomState = static_cast<std::uint32_t>(Sexy::Rand(0x7fffffff));

	for (int i = 0; i < theDefinition->mEmitterDefCount && mEmitterCount < MAX_EMITTERS_PER_CLUSTER; ++i)
	{
		auto& def = theDefinition->mEmitterDefs[i];
		if (FloatTrackIsSet(def.mCrossFadeDuration))
			continue;
		if (TestBit(def.mParticleFlags, (int)ParticleFlags::PARTICLE_DIE_IF_OVERLOADED) && mParticleHolder->IsOverLoaded())
		{
			ParticleClusterDie();
			return;
		}
		auto& emitter = slots[mEmitterCount++];
		emitter.TodEmitterInitialize(theX, theY, this, nowNs, i);
	}
}

ParticleInterpolation& TodParticle::Interpolation() const
{
    auto& holder = *mParticleEmitter->mParticleCluster->mParticleHolder;
    return holder.mData->mInterpolation->mParticles[holder.mParticles.DataArrayIndexOf(this)];
}

EmitterInterpolation& TodParticleEmitter::Interpolation() const
{
    auto& holder = *mParticleCluster->mParticleHolder;
    return holder.mData->mInterpolation->mEmitters[holder.mEmitters.DataArrayIndexOf(this)];
}

void TodParticleEmitter::RestoreInterpolation(std::span<const ParticleID> roster)
{
	auto* const emitterDef = EmitterDefinition();
    auto state = mInterpolationSeed;
    SampleInterpolation(Interpolation(), emitterDef->mSystemFields.count, state);
    for (const auto id : roster)
    {
        auto* particle = mParticleCluster->mParticleHolder->mParticles.DataArrayGet(id);
        // The saved shake seed follows fields, tracks, duration, speed and two offsets.
        state = particle->mRandomSeed;
        const int fields = emitterDef->mParticleFields.count;
        for (int j = 0; j < 2 * fields + NUM_PARTICLE_TRACKS + 5; ++j)
            state = (state - RandomIncrement) * InverseMultiplier;
        SampleInterpolation(particle->Interpolation(), fields, state);
    }
}

//0x515F70 : (*theEmitterDef, *theSystem, theY, theX, ecx = *this)
void TodParticleEmitter::TodEmitterInitialize(float theX, float theY, TodParticleCluster* theSystem, std::int64_t nowNs, int definitionIndex)
{
	auto* catalog = theSystem->Definition();
	if (!catalog || definitionIndex < 0 || definitionIndex >= catalog->mEmitterDefCount || definitionIndex >= ParticleLayout::Custom)
		throw std::out_of_range("invalid emitter definition index");
	const auto* emitterDef = &catalog->mEmitterDefs[definitionIndex];
	mSpawnRemainder = 0;
	mParticlesSpawned = 0;
	mBirthTimeNs = nowNs;
	mDead = false;
	mColorOverride = Sexy::Color::White;
	mSystemCenter.x = theX;
	mSystemCenter.y = theY;
	mSystemPositionOriginX = mSystemPositionOriginY = 0;
	mSystemPositionBound = 1;
	mCrossFadeEmitterID = ParticleEmitterID::PARTICLEEMITTERID_NULL;
	mCrossFadeEndTimeNs = 0;
	mFrameOverride = -1;
	mParticleCluster = theSystem;
	mFirstBatch = mLastBatch = mUpdateBatch = NO_PARTICLE_SLOT;
	mParticleCount = 0;
	mScaleOverride = 1.0f;
	mExtraAdditiveDrawOverride = false;
	mSystemDurationNs = 0;
	mDefinitionIndex = theSystem->EmitterIndex(definitionIndex);

	if (FloatTrackIsSet(emitterDef->mSystemDuration))
		mSystemDurationNs = Sexy::TicksToNs(FloatTrackEvaluate(emitterDef->mSystemDuration, 0.0f, RandomFloat(1.0f)));
	else
		mSystemDurationNs = Sexy::TicksToNs(FloatTrackEvaluate(emitterDef->mParticleDuration, 0.0f, 1.0f));
	mSystemDurationNs = std::max(ParticleSourceIntervalNs, mSystemDurationNs);
	RefreshParticleLifeFraction(*this, nowNs);

    mInterpolationSeed = theSystem->mRandomState;
    SampleInterpolation(Interpolation(), emitterDef->mSystemFields.count, theSystem->mRandomState);

	// Birth samples offsets and minimum-active births without advancing time.
	SampleSystemPosition(0.0);
	UpdateSpawning(0, nowNs);
}

namespace
{
// Capture the original count: fade targets appended during an update start next tick.
class EmitterCursor
{
    std::span<TodParticleEmitter> remaining;

public:
    explicit EmitterCursor(TodParticleCluster& owner)
    {
        if (owner.mEmitterCount)
        {
            auto& holder = *owner.mParticleHolder;
            remaining = {holder.mEmitters.mBlock + holder.mParticleClusters.Head(owner.mSlot), owner.mEmitterCount};
        }
    }

    TodParticleEmitter* Next()
    {
        if (remaining.empty())
            return nullptr;
        auto* emitter = &remaining.front();
        remaining = remaining.subspan(1);
        return emitter;
    }
};
}

//0x5160C0
void TodParticleCluster::ParticleClusterDie()
{
    if (mParticleHolder)
    {
        EmitterCursor emitters(*this);
        while (auto* emitter = emitters.Next())
            emitter->DeleteAll();
        // The first emitter owns this header. Release its block at the delete queue.
        mEmitterCount = 0;
    }
#if defined(PVZ_GPU_VULKAN) || defined(PVZ_GPU_WEBGPU) || defined(PVZ_GPU_WEBGL) || defined(PVZ_GPU_OPENGL)
    if (mEffectType == ParticleEffect::PARTICLE_SEED_PACKET_PICKUP && mParticleHolder)
        mParticleHolder->mData->mAwardLightBuffer.reset();
#endif
	mDead = true;
	if (mParticleHolder)
		mParticleHolder->RefreshBoardDrawSlot(*this);
}


//0x516160
TodParticle* TodParticleEmitter::SpawnParticle(int theIndex, int theSpawnCount, std::int64_t nowNs)
{
	return SpawnBatch(1, theIndex, theSpawnCount, nowNs);
}

TodParticle* TodParticleEmitter::SpawnBatch(unsigned count, int index, int total, std::int64_t nowNs)
{
	if (!count || count > MAX_PARTICLES_PER_EMITTER - mParticleCount)
		return nullptr;
	auto& pool = mParticleCluster->mParticleHolder->mParticles;
	const auto id = pool.DataArrayAllocContiguous(std::bit_ceil(count), count);
	if (!id)
		return nullptr;
	const unsigned first = id & DATA_ARRAY_INDEX_MASK;
	try
	{
		for (unsigned i = 0; i < count; ++i)
			InitializeParticle(&pool.mBlock[first + i], index + static_cast<int>(i), total, nowNs);
	}
	catch (...)
	{
		pool.DataArrayFreeContiguous(id);
		throw;
	}
	AppendBatch(first, count);
	mParticlesSpawned += static_cast<int>(count);
	return &pool.mBlock[first];
}

void TodParticleEmitter::InitializeParticle(TodParticle* aParticle, int theIndex, int theSpawnCount, std::int64_t nowNs)
{
	auto* const emitterDef = EmitterDefinition();
    aParticle->mParticleEmitter = this;
    SampleInterpolation(aParticle->Interpolation(), emitterDef->mParticleFields.count, mParticleCluster->mRandomState);

	float aParticleDurationInterp = RandomFloat(1.0f);
	float aLaunchSpeedInterp = RandomFloat(1.0f);
	float aEmitterOffsetXInterp = RandomFloat(1.0f);
	float aEmitterOffsetYInterp = RandomFloat(1.0f);
	const auto& aHolder = *mParticleCluster->mParticleHolder;
	const auto& aData = *aHolder.mData;
	const double aSystemTime = aData.mEmitterLifeFractions[aHolder.mEmitters.DataArrayIndexOf(this)];
	aParticle->mParticleDurationNs = Sexy::TicksToNs(FloatTrackEvaluate(emitterDef->mParticleDuration, aSystemTime, aParticleDurationInterp));
	aParticle->mParticleDurationNs = std::max(ParticleSourceIntervalNs, aParticle->mParticleDurationNs);
	std::int64_t initialAgeNs = 0;
	aParticle->mRandomSeed = NextParticleRandom(mParticleCluster->mRandomState);
	if (TestBit(emitterDef->mParticleFlags, (int)ParticleFlags::PARTICLE_RANDOM_START_TIME))
		initialAgeNs = static_cast<std::int64_t>(ReanimClock::MulDiv(
			NextParticleRandom(mParticleCluster->mRandomState), aParticle->mParticleDurationNs,
			UINT64_C(1) << 32));
	aParticle->mBirthTimeNs = ReanimClock::Subtract(nowNs, initialAgeNs);
	aParticle->mAnimationBirthTimeNs = nowNs;
	float aLaunchSpeed = FloatTrackEvaluate(emitterDef->mLaunchSpeed, aSystemTime, aLaunchSpeedInterp) * 0.01f;
	float aLaunchAngleInterp = RandomFloat(1.0f);

	float aLaunchAngle;
	if (emitterDef->mEmitterType == EmitterType::EMITTER_CIRCLE_PATH)
	{
		// 发射角度 = 根据路径定义计算的圆周上的基础角度 + 根据发射角度定义计算的额外偏移的角度
		aLaunchAngle = FloatTrackEvaluate(emitterDef->mEmitterPath, aSystemTime, Interpolation().mTracks[ParticleClusterTracks::TRACK_EMITTER_PATH]) * 2 * PI;
		aLaunchAngle += DEG_TO_RAD(FloatTrackEvaluate(emitterDef->mLaunchAngle, aSystemTime, aLaunchAngleInterp));
	}
	else if (emitterDef->mEmitterType == EmitterType::EMITTER_CIRCLE_EVEN_SPACING)
		// 基础发射角度要使 theSpawnCount 个粒子平均布满圆周
		aLaunchAngle = 2 * PI * theIndex / theSpawnCount + DEG_TO_RAD(FloatTrackEvaluate(emitterDef->mLaunchAngle, aSystemTime, aLaunchAngleInterp));
	else if (FloatTrackIsConstantZero(emitterDef->mLaunchAngle))
		// 未定义的轨道，发射角度直接取 [0, 2π] 的随机值
		aLaunchAngle = RandomFloat((float)(2 * PI));
	else
		// 其他情况下，根据发射角度的定义值计算
		aLaunchAngle = DEG_TO_RAD(FloatTrackEvaluate(emitterDef->mLaunchAngle, aSystemTime, aLaunchAngleInterp));

	float aPosX, aPosY;
	switch (emitterDef->mEmitterType)
	{
	case EmitterType::EMITTER_CIRCLE:
	case EmitterType::EMITTER_CIRCLE_PATH:
	case EmitterType::EMITTER_CIRCLE_EVEN_SPACING: {
	    float aEmitterRadiusInterp = RandomFloat(1.0f);
	    float aRadius = FloatTrackEvaluate(emitterDef->mEmitterRadius, aSystemTime, aEmitterRadiusInterp);
	    // ★ 以竖直向下的方向为 0 角度
	    aPosX = sin(aLaunchAngle) * aRadius;
	    aPosY = cos(aLaunchAngle) * aRadius;
	    break;
	}
	case EmitterType::EMITTER_BOX: {
	    float aEmitterBoxXInterp = RandomFloat(1.0f);
	    float aEmitterBoxYInterp = RandomFloat(1.0f);
	    aPosX = FloatTrackEvaluate(emitterDef->mEmitterBoxX, aSystemTime, aEmitterBoxXInterp);
	    aPosY = FloatTrackEvaluate(emitterDef->mEmitterBoxY, aSystemTime, aEmitterBoxYInterp);
	    break;
	}
	case EmitterType::EMITTER_BOX_PATH: {
	    float aEmitterPathPosition =
	        FloatTrackEvaluate(emitterDef->mEmitterPath, aSystemTime, Interpolation().mTracks[ParticleClusterTracks::TRACK_EMITTER_PATH]);
	    float aMinX = FloatTrackEvaluate(emitterDef->mEmitterBoxX, aSystemTime, 0.0f);
	    float aMaxX = FloatTrackEvaluate(emitterDef->mEmitterBoxX, aSystemTime, 1.0f);
	    float aMinY = FloatTrackEvaluate(emitterDef->mEmitterBoxY, aSystemTime, 0.0f);
	    float aMaxY = FloatTrackEvaluate(emitterDef->mEmitterBoxY, aSystemTime, 1.0f);
	    float aDistanceX = aMaxX - aMinX;                                                            // 路径矩形的横向宽度
	    float aDistanceY = aMaxY - aMinY;                                                            // 路径矩形的纵向高度
	    float aPathPos = aEmitterPathPosition * (aDistanceY + aDistanceX + aDistanceY + aDistanceX); // 发射点位于矩形边上的位置
	    // ★ 注释规定：以矩形左上的顶点开始，按逆时针方向依次将矩形的四个顶点标记为 A、B、C、D，并标记发射点为 P
	    // ★           如此，aPathPos 即为 P 点与 A 点在矩形路径上的距离。注意，游戏中取横向水平向右和纵向竖直向下为正方向。
	    if (aPathPos < aDistanceY) // 发射点落在矩形 AB 边（左边）上
	    {
	        aPosX = aMinX;            // 横坐标 = 矩形左端横坐标
	        aPosY = aMinY + aPathPos; // 纵坐标 = 矩形底端坐标 + |PA|
	    }
	    else if (aPathPos < aDistanceY + aDistanceX) // 发射点落在矩形 BC 边（顶边）上
	    {
	        aPosX = aMinX + (aPathPos - aDistanceY); // 横坐标 = 矩形左端横坐标 + |PB|
	        aPosY = aMaxY;
	    }
	    else if (aPathPos < aDistanceY + aDistanceX + aDistanceY) // 发射点落在矩形 CD 边（右边）上
	    {
	        aPosX = aMaxX;
	        aPosY = aMaxY - (aPathPos - aDistanceY - aDistanceX); // 纵坐标 = 矩形顶端纵坐标 - |PC|
	    }
	    else // 发射点落在矩形 AD 边（底边）上
	    {
	        aPosX = aMaxX - (aPathPos - aDistanceY - aDistanceX - aDistanceY); // 横坐标 = 矩形右端横坐标 - |PD|
	        aPosY = aMinY;
	    }
	    break;
	}
	default:
	    TOD_ASSERT(false);
	    break;
	}
	float aEmitterSkewXInterp = RandomFloat(1.0f);
	float aEmitterSkewYInterp = RandomFloat(1.0f);
	float aSkewX = FloatTrackEvaluate(emitterDef->mEmitterSkewX, aSystemTime, aEmitterSkewXInterp);
	float aSkewY = FloatTrackEvaluate(emitterDef->mEmitterSkewY, aSystemTime, aEmitterSkewYInterp);
	aParticle->mPosition.x = mSystemCenter.x + aPosX + aPosY * aSkewX;  // 横向（左右）倾斜的幅度受纵坐标影响
	aParticle->mPosition.y = mSystemCenter.y + aPosY + aPosX * aSkewY;  // 纵向（上下）倾斜的幅度受横坐标影响
	aParticle->mVelocity.x = sin(aLaunchAngle) * aLaunchSpeed;
	aParticle->mVelocity.y = cos(aLaunchAngle) * aLaunchSpeed;
	aParticle->mPosition.x += FloatTrackEvaluate(emitterDef->mEmitterOffsetX, aSystemTime, aEmitterOffsetXInterp);  // 横坐标加上横向偏移值
	aParticle->mPosition.y += FloatTrackEvaluate(emitterDef->mEmitterOffsetY, aSystemTime, aEmitterOffsetYInterp);  // 纵坐标加上纵向偏移值
	
	aParticle->mAnimationSampleIntegral = 0;
	if (emitterDef->mAnimated || FloatTrackIsSet(emitterDef->mAnimationRate))
		aParticle->mImageFrame = 0;  // 如果定义了粒子动态或动画速率，则粒子的当前帧将在后续根据粒子时间值或动画循环率实时计算，此处先初始化为 0
	else
		aParticle->mImageFrame = RandomInt(emitterDef->mImageFrames);  // 对于帧固定的粒子，在贴图的所有帧中随机取得一帧，后续一般不再变化

	if (TestBit(emitterDef->mParticleFlags, (int)ParticleFlags::PARTICLE_RANDOM_LAUNCH_SPIN))
		aParticle->mSpinPosition = RandomFloat((float)(2 * PI));  // 在 [0, 2π] 之间随机取得一个初始旋转角度
	else if (TestBit(emitterDef->mParticleFlags, (int)ParticleFlags::PARTICLE_ALIGN_LAUNCH_SPIN))
		aParticle->mSpinPosition = aLaunchAngle;  // 粒子旋转角度对齐发射角度
	else
		aParticle->mSpinPosition = 0.0f;  // 默认无初始旋转
	aParticle->mSpinVelocity = 0.0f;
	aParticle->mCrossFadeDurationNs = 0;
	aParticle->mCrossFadeParticleID = ParticleID::PARTICLEID_NULL;

	// Initialize authored POSITION/SHAKE/angle offsets at birth without giving
	// the newly created particle a hidden physics or lifetime update.
	UpdateParticle(aParticle, 0, nowNs, -1);
}

//0x516820
void TodParticleEmitter::UpdateParticleField(TodParticle* theParticle, const ParticleInterpolation& samples, ParticleField* theParticleField, double theParticleTimeValue, int theFieldIndex, std::uint64_t deltaNs, std::int64_t previousAgeNs, std::int64_t ageNs)
{
	TOD_ASSERT(theFieldIndex < MAX_PARTICLE_FIELDS);
	float aInterpX = samples.mFields[theFieldIndex][0];
	float aInterpY = samples.mFields[theFieldIndex][1];
	float x = FloatTrackEvaluate(theParticleField->mX, theParticleTimeValue, aInterpX);
	float y = FloatTrackEvaluate(theParticleField->mY, theParticleTimeValue, aInterpY);

	switch (theParticleField->mFieldType)
	{
	case ParticleFieldType::FIELD_INVALID:

	    break;
	case ParticleFieldType::FIELD_FRICTION: {
	    // 原素材摩擦系数按纳秒步长换算，每次主更新直接积分；大步长钳零，避免速度反向。
	    theParticle->mVelocity.x *=
	        static_cast<float>(std::max(0.0, 1.0 - x * static_cast<double>(deltaNs) / ParticleSourceIntervalNs));
	    theParticle->mVelocity.y *=
	        static_cast<float>(std::max(0.0, 1.0 - y * static_cast<double>(deltaNs) / ParticleSourceIntervalNs));
	    break;
	}
	case ParticleFieldType::FIELD_ACCELERATION: {
	    // 加速度场
	    theParticle->mVelocity.x += static_cast<float>(0.01f * x * static_cast<double>(deltaNs) / ParticleSourceIntervalNs);
	    theParticle->mVelocity.y += static_cast<float>(0.01f * y * static_cast<double>(deltaNs) / ParticleSourceIntervalNs);
	    break;
	}
	case ParticleFieldType::FIELD_ATTRACTOR: {
	    // 弹性力场
	    float aDiffX = x - (theParticle->mPosition.x - this->mSystemCenter.x);
	    float aDiffY = y - (theParticle->mPosition.y - this->mSystemCenter.y);
	    // 加速度的方向始终从粒子所在位置指向“标准位置”
	    theParticle->mVelocity.x += static_cast<float>(0.01f * aDiffX * static_cast<double>(deltaNs) / ParticleSourceIntervalNs);
	    theParticle->mVelocity.y += static_cast<float>(0.01f * aDiffY * static_cast<double>(deltaNs) / ParticleSourceIntervalNs);
	    break;
	}
	case ParticleFieldType::FIELD_MAX_VELOCITY: {
	    // 限速场
	    theParticle->mVelocity.x = ClampFloat(theParticle->mVelocity.x, -x, x);
	    theParticle->mVelocity.y = ClampFloat(theParticle->mVelocity.y, -y, y);
	    break;
	}
	case ParticleFieldType::FIELD_VELOCITY: {
	    // 匀速场
	    theParticle->mPosition.x += static_cast<float>(0.01 * x * static_cast<double>(deltaNs) / ParticleSourceIntervalNs);
	    theParticle->mPosition.y += static_cast<float>(0.01 * y * static_cast<double>(deltaNs) / ParticleSourceIntervalNs);
	    break;
	}
	case ParticleFieldType::FIELD_POSITION: {
	    // 定位场
	    float aLastX = FloatTrackEvaluateFromLastTime(theParticleField->mX,
	                                                  LifeFraction(previousAgeNs, theParticle->mParticleDurationNs), aInterpX);
	    float aLastY = FloatTrackEvaluateFromLastTime(theParticleField->mY,
	                                                  LifeFraction(previousAgeNs, theParticle->mParticleDurationNs), aInterpY);
	    theParticle->mPosition.x += x - aLastX;
	    theParticle->mPosition.y += y - aLastY;
	    break;
	}
	case ParticleFieldType::FIELD_GROUND_CONSTRAINT: {
	    if (deltaNs > 0 && theParticle->mPosition.y > this->mSystemCenter.y + y)
	    {
	        theParticle->mPosition.y = this->mSystemCenter.y + y; // 将坐标重置至地面
	        float aCollisionReflect =
	            FloatTrackEvaluate(this->EmitterDefinition()->mCollisionReflect, theParticleTimeValue,
	                               samples.mTracks[ParticleTracks::TRACK_PARTICLE_COLLISION_REFLECT]);
	        float aCollisionSpin = FloatTrackEvaluate(this->EmitterDefinition()->mCollisionSpin, theParticleTimeValue,
	                                                  samples.mTracks[ParticleTracks::TRACK_PARTICLE_COLLISION_SPIN]) /
	                               1000.0f;
	        theParticle->mSpinVelocity = theParticle->mVelocity.y * aCollisionSpin;
	        theParticle->mVelocity.x *= aCollisionReflect;
	        theParticle->mVelocity.y *= -aCollisionReflect;
	    }
	    break;
	}
	case ParticleFieldType::FIELD_SHAKE: {
	    // 震动
	    float aLastX = FloatTrackEvaluateFromLastTime(theParticleField->mX,
	                                                  LifeFraction(previousAgeNs, theParticle->mParticleDurationNs), aInterpX);
	    float aLastY = FloatTrackEvaluateFromLastTime(theParticleField->mY,
	                                                  LifeFraction(previousAgeNs, theParticle->mParticleDurationNs), aInterpY);
	    // 先恢复上一次震动效果的影响
	    theParticle->mPosition.x -= aLastX * ShakeSample(theParticle->mRandomSeed, previousAgeNs, 0);
	    theParticle->mPosition.y -= aLastY * ShakeSample(theParticle->mRandomSeed, previousAgeNs, 1);
	    theParticle->mPosition.x += x * ShakeSample(theParticle->mRandomSeed, ageNs, 0);
	    theParticle->mPosition.y += y * ShakeSample(theParticle->mRandomSeed, ageNs, 1);
	    break;
	}
	case ParticleFieldType::FIELD_CIRCLE: {
	    // 圆周
	    SexyVector2 aToCenter = theParticle->mPosition - this->mSystemCenter;
	    SexyVector2 aMotion = aToCenter.Perp().Normalize(); // 标准化的法向量
	    float aRadius = aToCenter.Magnitude();
	    aMotion *= static_cast<float>(0.01 * (x + aRadius * y) * static_cast<double>(deltaNs) / ParticleSourceIntervalNs);
	    theParticle->mPosition += aMotion;
	    break;
	}
	case ParticleFieldType::FIELD_AWAY: {
	    // 远离
	    SexyVector2 aToCenter = theParticle->mPosition - this->mSystemCenter;
	    SexyVector2 aMotion = aToCenter.Normalize(); // 标准化的方向向量
	    float aRadius = aToCenter.Magnitude();
	    aMotion *= static_cast<float>(0.01 * (x + aRadius * y) * static_cast<double>(deltaNs) / ParticleSourceIntervalNs);
	    theParticle->mPosition += aMotion;
	    break;
	}
	default:
	    TOD_ASSERT(false);
	    break;
	}

}

//0x516D70
void TodParticleEmitter::SampleSystemPosition(double theTimeValue)
{
	auto* const emitterDef = EmitterDefinition();
	// 原版增量（2026-10-27 恢复）：位置场曲线按当前时间采样，与上次采样
	// 求差加进系统中心（v2.0 UpdateSystemPositionField 语义）。绝对值+
	// 双精度锚点重建已退役；mSystemPositionOrigin* 转用作"上次采样值"
	//（字段沿用，存档布局不变），mSystemPositionBound 即"已取基线"标志。
	if (emitterDef->mSystemFields.count == 0)
		return;
    const auto& samples = Interpolation();
	double x = 0, y = 0;
	for (int i = 0; i < emitterDef->mSystemFields.count; ++i)
	{
		TOD_ASSERT(i < MAX_PARTICLE_FIELDS);
		const auto& field = emitterDef->mSystemFields.Fields[i];
		TOD_ASSERT(field.mFieldType == ParticleFieldType::FIELD_SYSTEM_POSITION);
		x += FloatTrackEvaluate(field.mX, theTimeValue, samples.mFields[i][0]);
		y += FloatTrackEvaluate(field.mY, theTimeValue, samples.mFields[i][1]);
	}
	if (!mSystemPositionBound)
	{
		mSystemPositionOriginX = x;
		mSystemPositionOriginY = y;
		mSystemPositionBound = 1;
		return;
	}
	mSystemCenter.x += static_cast<float>(x - mSystemPositionOriginX);
	mSystemCenter.y += static_cast<float>(y - mSystemPositionOriginY);
	mSystemPositionOriginX = x;
	mSystemPositionOriginY = y;
}


// IDT3 resolves the first target definition at compile time.
bool TodParticleEmitter::CrossFadeParticleOnDuration(TodParticle* theParticle, std::int64_t nowNs)
{
	const int aIndex = EmitterDefinition()->mOnDurationEmitterIndex;
	auto* definition = mParticleCluster->Definition();
	if (definition && aIndex >= 0 && aIndex < definition->mEmitterDefCount)
		return CrossFadeParticleToDef(theParticle, nowNs, aIndex);
	return false;
}

// 按发射器 def 交叉淡入：分配目标发射器实例、入系统表并转移粒子。
bool TodParticleEmitter::CrossFadeParticleToDef(TodParticle* theParticle, std::int64_t nowNs, int definitionIndex)
{
	auto* aEmitter = mParticleCluster->AppendEmitter();
	if (!aEmitter)
	{
		TodTraceAndLog("Too many emitters to cross fade\n");
		return false;
	}
	aEmitter->TodEmitterInitialize(mSystemCenter.x, mSystemCenter.y, mParticleCluster, nowNs, definitionIndex);
	return CrossFadeParticle(theParticle, aEmitter, nowNs);
}

//0x516F00
bool TodParticleEmitter::UpdateParticle(TodParticle* theParticle, std::uint64_t deltaNs, std::int64_t nowNs)
{
	return UpdateParticle(theParticle, deltaNs, nowNs, ParticleLifeAgeAt(ReanimClock::Subtract(nowNs, static_cast<std::int64_t>(deltaNs)), theParticle->mBirthTimeNs, theParticle->mParticleDurationNs));
}

bool TodParticleEmitter::UpdateParticle(TodParticle* theParticle, std::uint64_t deltaNs, std::int64_t nowNs, std::int64_t previousAgeNs)
{
	auto* const emitterDef = EmitterDefinition();
	if (deltaNs > INT64_MAX) throw std::overflow_error("particle lifetime interval exceeds clock range");
	const auto durationNs = theParticle->mParticleDurationNs;
	auto ageNs = ReanimClock::Subtract(nowNs, theParticle->mBirthTimeNs);
	if (ageNs >= durationNs && TestBit(emitterDef->mParticleFlags, PARTICLE_PARTICLE_LOOPS))
	{
		ageNs %= durationNs;
		theParticle->mBirthTimeNs = ReanimClock::Subtract(nowNs, ageNs);
	}

	// Publish the final sample before a duration callback can start a fade.
	const auto& holder = *mParticleCluster->mParticleHolder;
	const double aParticleTime = LifeFraction(ageNs, durationNs);
	const auto slot = holder.mParticles.DataArrayIndexOf(theParticle);
    const auto& samples = holder.mData->mInterpolation->mParticles[slot];
    holder.mData->mParticleLifeFractions[slot] = aParticleTime;
	if (ageNs >= durationNs)
	{
		if (theParticle->mCrossFadeDurationNs <= 0 &&
			(emitterDef->mOnDurationEmitterIndex < 0 || !CrossFadeParticleOnDuration(theParticle, nowNs)))
			return false;
		ageNs = durationNs;
	}
	if (theParticle->mCrossFadeParticleID != ParticleID::PARTICLEID_NULL &&
		mParticleCluster->mParticleHolder->mParticles.DataArrayTryToGet(theParticle->mCrossFadeParticleID) == nullptr)
		return false;  // 当粒子不存在交叉混合时，可以删除粒子

	const int aParticleFieldCount = emitterDef->mParticleFields.count;  // 装载后 def 只读，场数外提免逐场重载
	// 所有力场、位移和旋转统一按当前逻辑步长逐帧累加。
	for (int i = 0; i < aParticleFieldCount; ++i)
		UpdateParticleField(theParticle, samples, &emitterDef->mParticleFields.Fields[i], aParticleTime, i, deltaNs, previousAgeNs, ageNs);
	const float aSpinSpeed = FloatTrackEvaluate(emitterDef->mParticleSpinSpeed, aParticleTime,
		samples.mTracks[ParticleTracks::TRACK_PARTICLE_SPIN_SPEED]) * 0.01;
	const float aSpinAngle = FloatTrackEvaluate(emitterDef->mParticleSpinAngle, aParticleTime,
		samples.mTracks[ParticleTracks::TRACK_PARTICLE_SPIN_ANGLE]);
	const auto previousSpinAngle = [&] {
		return FloatTrackEvaluateFromLastTime(emitterDef->mParticleSpinAngle,
			LifeFraction(previousAgeNs, theParticle->mParticleDurationNs), samples.mTracks[ParticleTracks::TRACK_PARTICLE_SPIN_ANGLE]);
	};
	theParticle->mPosition += theParticle->mVelocity * static_cast<float>(static_cast<double>(deltaNs) / ParticleSourceIntervalNs);
	theParticle->mSpinPosition += static_cast<float>(DEG_TO_RAD(aSpinSpeed * static_cast<double>(deltaNs) / ParticleSourceIntervalNs +
		aSpinAngle - previousSpinAngle()) + theParticle->mSpinVelocity * static_cast<double>(deltaNs) / ParticleSourceIntervalNs);

	if (FloatTrackIsSet(emitterDef->mAnimationRate))  // 如果定义了动画速率
	{
		if (!TodParticleConstantAnimationRate(emitterDef->mAnimationRate))
		{
			const auto increment = SampleClockIncrement(FloatTrackEvaluate(emitterDef->mAnimationRate,
				aParticleTime, samples.mTracks[ParticleTracks::TRACK_PARTICLE_ANIMATION_RATE]),
				deltaNs) % ParticleCycle;
			theParticle->mAnimationSampleIntegral = (theParticle->mAnimationSampleIntegral + increment) % ParticleCycle;
			if (theParticle->mAnimationSampleIntegral < 0) theParticle->mAnimationSampleIntegral += ParticleCycle;
		}
	}

	return true;
}

// A fixed duration track can still vary with emitter age. Only the
// random interpolation needs to be identical within this one emission.
static bool CanBatchParticles(const TodEmitterDefinition& def)
{
	if (def.mOnDurationEmitterIndex >= 0 || FloatTrackIsSet(def.mCrossFadeDuration) ||
		TestBit(def.mParticleFlags, PARTICLE_RANDOM_START_TIME) ||
		TestBit(def.mParticleFlags, PARTICLE_PARTICLE_LOOPS))
		return false;
	const auto& duration = def.mParticleDuration;
	for (int i = 0; i < duration.mCountNodes; ++i)
		if (duration.mNodes[i].mLow != duration.mNodes[i].mHigh)
			return false;
	return true;
}

//0x517160
void TodParticleEmitter::UpdateSpawning(std::uint64_t deltaNs, std::int64_t nowNs)
{
	TodParticleEmitter* aCrossFadeEmitter = mCrossFadeEmitterID ? mParticleCluster->EmitterRosterEmitterAt(int(mCrossFadeEmitterID) - 1) : nullptr;
	TodParticleEmitter* aSpawningEmitter = !aCrossFadeEmitter ? this : aCrossFadeEmitter;  // 各项数据的计算均以此“主发射器”为准
	const auto& aHolder = *aSpawningEmitter->mParticleCluster->mParticleHolder;
	const auto& aData = *aHolder.mData;
	const double aSystemTime = aData.mEmitterLifeFractions[aHolder.mEmitters.DataArrayIndexOf(aSpawningEmitter)];
	const auto systemEvaluate = [&systemSamples = aSpawningEmitter->Interpolation(), aSystemTime](const FloatParameterTrack& track, ParticleClusterTracks index) {
		return FloatTrackEvaluate(track, aSystemTime, systemSamples.mTracks[int(index)]);
	};
	const auto rate = systemEvaluate(
		aSpawningEmitter->EmitterDefinition()->mSpawnRate, ParticleClusterTracks::TRACK_SPAWN_RATE);
	// 发射计数累加制（2026-10-27 恢复）：当前速率采样 × 本步时长，定点
	// 余数累加（mSpawnRemainder 即"上次发射以来的相位"）。恒定速率的
	// 解析积分（ConstantRateIntegral 对 elapsed 求曲线原函数）已移除。
	std::int64_t whole, fraction;
	{
		const auto increment = SampleClockIncrement(rate, deltaNs);
		whole = increment / ParticleCycle;
		fraction = increment % ParticleCycle;
	}
	// Split before adding so even a valid near-int64 sampled rate cannot overflow.
	const auto fractional = mSpawnRemainder + fraction;
	auto count = ReanimClock::Add(whole, fractional / ParticleCycle);
	mSpawnRemainder = fractional % ParticleCycle;
	// A total-time phase can wrap backwards while its whole count increases.
	// Normalize the pair together; C++ truncation alone would emit too early.
	if (count > 0 && mSpawnRemainder < 0)
	{
		--count;
		mSpawnRemainder += ParticleCycle;
	}
	else if (count < 0 && mSpawnRemainder > 0)
	{
		++count;
		mSpawnRemainder -= ParticleCycle;
	}
	int aSpawnCount = static_cast<int>(std::clamp<std::int64_t>(count, 0, MAX_PARTICLE_SPAWNS_PER_UPDATE));

	int aSpawnMinActive = (int)systemEvaluate(aSpawningEmitter->EmitterDefinition()->mSpawnMinActive, ParticleClusterTracks::TRACK_SPAWN_MIN_ACTIVE);
	if (aSpawnMinActive >= 0 && aSpawnCount < aSpawnMinActive - ParticleRosterCount())
		aSpawnCount = aSpawnMinActive - ParticleRosterCount();  // 至少确保将粒子数量增加至 aSpawnMinActive 个
	int aSpawnMaxActive = (int)systemEvaluate(aSpawningEmitter->EmitterDefinition()->mSpawnMaxActive, ParticleClusterTracks::TRACK_SPAWN_MAX_ACTIVE);
	if (aSpawnMaxActive >= 0 && aSpawnCount > aSpawnMaxActive - ParticleRosterCount())
		aSpawnCount = aSpawnMaxActive - ParticleRosterCount();  // 至多保证粒子数量不会超过 aSpawnMaxActive 个
	if (FloatTrackIsSet(aSpawningEmitter->EmitterDefinition()->mSpawnMaxLaunched))
	{
		int aSpawnMaxLaunched = systemEvaluate(aSpawningEmitter->EmitterDefinition()->mSpawnMaxLaunched, ParticleClusterTracks::TRACK_SPAWN_MAX_LAUNCHED);
		if (aSpawnCount > aSpawnMaxLaunched - mParticlesSpawned)
			aSpawnCount = aSpawnMaxLaunched - mParticlesSpawned;  // 确保发射数量不超过发射器总共能发射的最大数量
	}

	if (aSpawnCount <= 0)
		return;
	const auto available = MAX_PARTICLES_PER_EMITTER - mParticleCount;
	const unsigned countToSpawn = std::min(static_cast<unsigned>(aSpawnCount), available);
	if (countToSpawn > 1 && !aCrossFadeEmitter && CanBatchParticles(*EmitterDefinition()) &&
		SpawnBatch(countToSpawn, 0, aSpawnCount, nowNs))
		return;

	// Fragmentation may leave enough singles but no suitable buddy block.
	for (unsigned i = 0; i < countToSpawn; ++i)
	{
		TodParticle* aParticle = SpawnParticle(i, aSpawnCount, nowNs);
		if (!aParticle)
			break;
		if (aCrossFadeEmitter)
			CrossFadeParticle(aParticle, aCrossFadeEmitter, nowNs);
	}
}

//0x5172C0
void TodParticleEmitter::DeleteNonCrossFading()
{
	auto& pool = mParticleCluster->mParticleHolder->mParticles;
	for (auto first = mLastBatch; first != NO_PARTICLE_SLOT;)
	{
		auto& head = pool.mBlock[first];
		const auto prev = head.mPrevBatch;
		if (head.mCrossFadeDurationNs <= 0)
		{
			if (head.mCrossFadeParticleID)
				DeleteParticle(&head);
			else
				ReleaseBatch(first);
		}
		first = prev;
	}
}

void TodParticleEmitter::DeleteAll()
{
	while (mParticleCount)
		ReleaseBatch(mLastBatch);
}

//0x517370
// GOTY @Patoke: 0x521A20
// Clock ownership stays outside the system. New emitters/particles born
// after the previous sample must not inherit the earlier part of the interval.
void TodParticleCluster::RebaseClock(std::int64_t previousNowNs, std::int64_t nowNs)
{
    EmitterCursor emitters(*this);
    while (auto* emitter = emitters.Next())
    {
        const auto shift = ReanimClock::Subtract(nowNs, std::max(previousNowNs, emitter->mBirthTimeNs));
        emitter->mBirthTimeNs = ReanimClock::Add(emitter->mBirthTimeNs, shift);
        if (emitter->mCrossFadeEndTimeNs != 0)
            emitter->mCrossFadeEndTimeNs = ReanimClock::Add(emitter->mCrossFadeEndTimeNs, shift);
        auto* slots = mParticleHolder->mParticles.mBlock;
        for (auto first = emitter->mFirstBatch; first != NO_PARTICLE_SLOT; first = slots[first].mNextBatch)
        {
            for (unsigned j = 0; j < slots[first].mBatchSize; ++j)
            {
                auto* particle = &slots[first + j];
                const auto particleShift = ReanimClock::Subtract(nowNs,
                    std::max(previousNowNs, particle->mAnimationBirthTimeNs));
                particle->mBirthTimeNs = ReanimClock::Add(particle->mBirthTimeNs, particleShift);
                particle->mAnimationBirthTimeNs = ReanimClock::Add(particle->mAnimationBirthTimeNs, particleShift);
            }
        }
    }
}

void TodParticleCluster::Update(std::uint64_t deltaNs, std::int64_t nowNs, std::int64_t previousNowNs)
{
    if (deltaNs > INT64_MAX) throw std::overflow_error("particle update exceeds clock range");
    if (mDontUpdate || deltaNs == 0)
    {
        if (nowNs != previousNowNs) RebaseClock(previousNowNs, nowNs);
        return;
    }
	// Publish all emitter ratios before any emitter samples a crossfade partner.
	EmitterCursor prepare(*this);
	EmitterCursor active(*this);
	bool aEmitterAlive = false;
	const int aEmitterCount = EmitterRosterCount();
	// Freeze each traversal before another emitter can append crossfade targets.
	for (int i = 0; i < aEmitterCount; ++i)
	{
		auto* emitter = prepare.Next();
		RefreshParticleLifeFraction(*emitter, nowNs);
		emitter->mUpdateBatch = emitter->mLastBatch;
	}
	for (int i = 0; i < aEmitterCount; i++)
	{
		TodParticleEmitter* emitter = active.Next();
		const auto emitterDelta = std::min<std::uint64_t>(deltaNs,
            std::max<std::int64_t>(0, ReanimClock::Subtract(nowNs, emitter->mBirthTimeNs)));
		emitter->UpdatePending(emitterDelta, nowNs, std::max(previousNowNs, emitter->mBirthTimeNs));
		if ((FloatTrackIsSet(emitter->EmitterDefinition()->mCrossFadeDuration) && emitter->ParticleRosterCount() > 0) || !emitter->mDead)
			aEmitterAlive = true;
	}
	if (!aEmitterAlive)
	{
		mDead = true;
		if (mParticleHolder)
			mParticleHolder->RefreshBoardDrawSlot(*this);
	}
}

//0x5173E0
bool TodParticleEmitter::CrossFadeParticle(TodParticle* theParticle, TodParticleEmitter* theToEmitter, std::int64_t nowNs)
{
	const auto& aHolder = *mParticleCluster->mParticleHolder;
	const auto& aData = *aHolder.mData;
	if (theParticle->mCrossFadeDurationNs > 0)  // 粒子已处于交叉混合的过程中
	{
		TodTrace("We don't support cross fading more than one at a time\n");
		return false;
	}
	if (!FloatTrackIsSet(theToEmitter->EmitterDefinition()->mCrossFadeDuration))  // 目标发射器未设定交叉混合时长轨道
	{
		TodTrace("Can't cross fade to emitter that doesn't have CrossFadeDuration");
		return false;
	}
	TOD_ASSERT(theToEmitter != this);  // 不能交叉混合至自身

	TodParticle* aToParticle = theToEmitter->SpawnParticle(0, 1, nowNs);
	if (aToParticle == nullptr)
		return false;
	// The source now has an individual lifetime and may be deleted by its target.
	SplitBatch(theParticle);
	if (mCrossFadeEndTimeNs > nowNs)  // Existing fade uses its remaining duration.
		theParticle->mCrossFadeDurationNs = std::max<std::int64_t>(0, ReanimClock::Subtract(mCrossFadeEndTimeNs, nowNs));  // 源粒子的交叉混合的时长即为源发射器交叉混合的剩余时长
	else
	{
		float aCrossFadeDurationInterp = RandomFloat(1.0f);
		theParticle->mCrossFadeDurationNs = Sexy::TicksToNs(FloatTrackEvaluate(theToEmitter->EmitterDefinition()->mCrossFadeDuration,
			aData.mEmitterLifeFractions[aHolder.mEmitters.DataArrayIndexOf(this)], aCrossFadeDurationInterp));
		theParticle->mCrossFadeDurationNs = std::max(ParticleSourceIntervalNs, theParticle->mCrossFadeDurationNs);
	}
	if (!FloatTrackIsSet(theToEmitter->EmitterDefinition()->mParticleDuration))  // 如果目标发射器未定义粒子持续时间
	{
		aToParticle->mParticleDurationNs = theParticle->mCrossFadeDurationNs;  // 目标粒子的持续时间等于交叉混合的时间
		RefreshParticleLifeFraction(*aToParticle, nowNs);
	}
	aToParticle->mCrossFadeParticleID = (ParticleID)mParticleCluster->mParticleHolder->mParticles.DataArrayGetID(theParticle);  // 赋值交叉混合来源的粒子编号
	return true;
}

//0x517490
void TodParticleEmitter::DeleteParticle(TodParticle* theParticle)
{
	if (!theParticle || theParticle->mParticleEmitter != this)
		return;
	SplitBatch(theParticle);
	auto& pool = mParticleCluster->mParticleHolder->mParticles;
	const auto source = theParticle->mCrossFadeParticleID;
	theParticle->mCrossFadeParticleID = ParticleID::PARTICLEID_NULL;
	const auto slot = pool.DataArrayIndexOf(theParticle);
	ReleaseBatch(slot);
	if (auto* fading = pool.DataArrayTryToGet(source))
		fading->mParticleEmitter->DeleteParticle(fading);
}

//0x517550
void TodParticleEmitter::Update(std::uint64_t deltaNs, std::int64_t nowNs, std::int64_t previousNowNs)
{
	RefreshParticleLifeFraction(*this, nowNs);
	mUpdateBatch = mLastBatch;
	UpdatePending(deltaNs, nowNs, previousNowNs);
}

void TodParticleEmitter::UpdatePending(std::uint64_t deltaNs, std::int64_t nowNs, std::int64_t previousNowNs)
{
	auto* const emitterDef = EmitterDefinition();
	const auto& aHolder = *mParticleCluster->mParticleHolder;
	const auto& aData = *aHolder.mData;
	if (mDead || deltaNs == 0)
		return;

	if (deltaNs > INT64_MAX)
		throw std::overflow_error("particle emitter lifetime exceeds clock range");
	const auto previousAgeNs = ParticleLifeAgeAt(previousNowNs, mBirthTimeNs, mSystemDurationNs);
	const bool loops = TestBit(emitterDef->mParticleFlags, (unsigned int)ParticleFlags::PARTICLE_CLUSTER_LOOPS);
	auto spawnDelta = loops ? deltaNs : std::min<std::uint64_t>(deltaNs,
		previousAgeNs >= mSystemDurationNs ? 0 : ReanimClock::Subtract(mSystemDurationNs, previousAgeNs));
	if (mCrossFadeEmitterID != ParticleEmitterID::PARTICLEEMITTERID_NULL)
		spawnDelta = std::min<std::uint64_t>(spawnDelta,
			std::max<std::int64_t>(0, ReanimClock::Subtract(mCrossFadeEndTimeNs, previousNowNs)));
	auto ageNs = ReanimClock::Subtract(nowNs, mBirthTimeNs);
	bool aDie = false;
	if (ageNs >= mSystemDurationNs)  // 发射器的生命周期结束时
	{
		if (loops)
			{
			ageNs %= mSystemDurationNs;
			mBirthTimeNs = ReanimClock::Subtract(nowNs, ageNs);
			RefreshParticleLifeFraction(*this, nowNs);
		}
		else
		{
			ageNs = mSystemDurationNs;
			aDie = true;
		}
	}

	if (mCrossFadeEndTimeNs != 0 && nowNs >= mCrossFadeEndTimeNs)
		aDie = true;
	if (mCrossFadeEmitterID != ParticleEmitterID::PARTICLEEMITTERID_NULL)
	{
		TodParticleEmitter* aCrossFadeEmitter = mParticleCluster->EmitterRosterEmitterAt(int(mCrossFadeEmitterID) - 1);
		if (nowNs >= mCrossFadeEndTimeNs || aCrossFadeEmitter == nullptr || aCrossFadeEmitter->mDead)
			aDie = true;
	}

	SampleSystemPosition(emitterDef->mSystemFields.count ? aData.mEmitterLifeFractions[aHolder.mEmitters.DataArrayIndexOf(this)] : 0.0);
	auto* slots = aHolder.mParticles.mBlock;
	while (mUpdateBatch != NO_PARTICLE_SLOT)
	{
		const auto first = mUpdateBatch;
		auto& head = slots[first];
		mUpdateBatch = head.mPrevBatch;
		for (unsigned i = head.mBatchSize; i > 0; --i)
		{
			auto& particle = slots[first + i - 1];
			const auto age = ParticleLifeAgeAt(previousNowNs, particle.mBirthTimeNs, particle.mParticleDurationNs);
			if (UpdateParticle(&particle, deltaNs, nowNs, age))
				continue;

			// Multi-particle runs share an expiry and have no crossfade dependencies.
			if (head.mBatchSize > 1)
				ReleaseBatch(first);
			else
				DeleteParticle(&particle);
			break;
		}
	}
	if (spawnDelta != 0) UpdateSpawning(spawnDelta, nowNs);

	if (aDie)
	{
		DeleteNonCrossFading();
		if (ParticleRosterCount() == 0)
		{
			mDead = true;
			return;
		}
	}
}

//0x518210
// 粒子轨道求值、三角函数和插值全部在 CPU 完成；
// GPU 只绘制 TodTriangleGroup 合批后的三角形。

namespace
{
// 交叉混合通道插值：未设定侧让位于已设定侧（v2.0 原语义）
float CrossFadeLerp(float theFrom, float theTo, bool theFromIsSet, bool theToIsSet, float theFraction)
{
    if (!theFromIsSet)
        return theTo;
    if (!theToIsSet)
        return theFrom;
    return theFrom + (theTo - theFrom) * theFraction;
}
}

bool TodParticleEmitter::GetRenderParams(TodParticle* theParticle, ParticleRenderParams* theParams, std::int64_t nowNs)
{
	return GetRenderParamsDepth(theParticle, theParams, 0, nowNs);
}

// 链式交叉混合求值带深度护栏：环/超长链（雾天无尽的连环 crossfade）在
// GPU 提交路径有显式环检测，CPU 递归版必须同等防护——否则 SIGSEGV 栈溢出
// 直杀进程（nubia 实机无尽进板即闪退、无 fatal 日志）。
bool TodParticleEmitter::GetRenderParamsDepth(TodParticle* theParticle, ParticleRenderParams* theParams, int theDepth, std::int64_t nowNs)
{
	TodParticleEmitter* aEmitter = theParticle->mParticleEmitter;
	TodEmitterDefinition* aDef = aEmitter->EmitterDefinition();

	// 快路：def 无任何已设渲染轨且覆写全默认——直给标准渲染参数，
	// 跳过下方 20 次轨道求值（无色无缩放的粒子 def 大多命中）
	if (aDef->mRenderTrackMask == 0 &&
		aEmitter->mColorOverride.mRed == 255 && aEmitter->mColorOverride.mGreen == 255 &&
		aEmitter->mColorOverride.mBlue == 255 && aEmitter->mColorOverride.mAlpha == 255 &&
		aEmitter->mScaleOverride == 1.0f)
	{
		theParams->mRedIsSet = theParams->mGreenIsSet = theParams->mBlueIsSet =
			theParams->mAlphaIsSet = theParams->mParticleScaleIsSet =
			theParams->mParticleStretchIsSet = theParams->mSpinPositionIsSet = false;
		theParams->mPositionIsSet = aDef->mParticleFields.count > 0 ||
			FloatTrackIsSet(aDef->mEmitterRadius) || FloatTrackIsSet(aDef->mEmitterOffsetX) ||
			FloatTrackIsSet(aDef->mEmitterOffsetY) || FloatTrackIsSet(aDef->mEmitterBoxX) ||
			FloatTrackIsSet(aDef->mEmitterBoxY);
		theParams->mRed = theParams->mGreen = theParams->mBlue = theParams->mAlpha = 255.0f;
		theParams->mParticleScale = 1.0f;
		// An omitted stretch track evaluates to one. Zero collapses the entire
		// vertical transform (for example the unadorned PowieWord emitter).
		theParams->mParticleStretch = 1.0f;
		theParams->mSpinPosition = theParticle->mSpinPosition;
		theParams->mPosX = theParticle->mPosition.x;
		theParams->mPosY = theParticle->mPosition.y;
		return true;
	}

	// 颜色。系统轨道、粒子轨道和覆写任一有定义即认为该通道已设定。
	theParams->mRedIsSet = FloatTrackIsSet(aDef->mSystemRed) || FloatTrackIsSet(aDef->mParticleRed) ||
		aEmitter->mColorOverride.mRed != 255.0f;
	theParams->mGreenIsSet = FloatTrackIsSet(aDef->mSystemGreen) || FloatTrackIsSet(aDef->mParticleGreen) ||
		aEmitter->mColorOverride.mGreen != 255.0f;
	theParams->mBlueIsSet = FloatTrackIsSet(aDef->mSystemBlue) || FloatTrackIsSet(aDef->mParticleBlue) ||
		aEmitter->mColorOverride.mBlue != 255.0f;
	theParams->mAlphaIsSet = FloatTrackIsSet(aDef->mSystemAlpha) || FloatTrackIsSet(aDef->mParticleAlpha) ||
		aEmitter->mColorOverride.mAlpha != 255.0f;
	// 缩放/拉伸
	theParams->mParticleScaleIsSet = FloatTrackIsSet(aDef->mParticleScale) || aEmitter->mScaleOverride != 1.0f;
	theParams->mParticleStretchIsSet = FloatTrackIsSet(aDef->mParticleStretch);
	// 旋转角度（随机初始角/对齐发射角也算已设定）
	theParams->mSpinPositionIsSet = FloatTrackIsSet(aDef->mParticleSpinSpeed) ||
		FloatTrackIsSet(aDef->mParticleSpinAngle) ||
		TestBit(aDef->mParticleFlags, (int)ParticleFlags::PARTICLE_RANDOM_LAUNCH_SPIN) ||
		TestBit(aDef->mParticleFlags, (int)ParticleFlags::PARTICLE_ALIGN_LAUNCH_SPIN);
	// 位置
	theParams->mPositionIsSet = aDef->mParticleFields.count > 0 ||
		FloatTrackIsSet(aDef->mEmitterRadius) || FloatTrackIsSet(aDef->mEmitterOffsetX) ||
		FloatTrackIsSet(aDef->mEmitterOffsetY) || FloatTrackIsSet(aDef->mEmitterBoxX) ||
		FloatTrackIsSet(aDef->mEmitterBoxY);

	const auto& aHolder = *aEmitter->mParticleCluster->mParticleHolder;
	const auto& aData = *aHolder.mData;
	const float aSystemTime = (aEmitter->mSystemDurationNs > 0 ? static_cast<float>(aData.mEmitterLifeFractions[aHolder.mEmitters.DataArrayIndexOf(aEmitter)]) : 0.0f);
	const float aParticleTime = (theParticle->mParticleDurationNs > 0 ? static_cast<float>(aData.mParticleLifeFractions[aHolder.mParticles.DataArrayIndexOf(theParticle)]) : 0.0f);
	const auto systemEvaluate = [&systemSamples = aEmitter->Interpolation(), aSystemTime](const FloatParameterTrack& track,
		ParticleClusterTracks index) {
		return FloatTrackEvaluate(track, aSystemTime, systemSamples.mTracks[int(index)]);
	};
	const auto particleEvaluate = [&samples = theParticle->Interpolation(), aParticleTime](const FloatParameterTrack& track,
		ParticleTracks index) {
		return FloatTrackEvaluate(track, aParticleTime, samples.mTracks[int(index)]);
	};

	// 实际颜色 = 粒子颜色 * 系统颜色 * 覆写颜色 * 亮度
	const float aBrightness = particleEvaluate(aDef->mParticleBrightness, ParticleTracks::TRACK_PARTICLE_BRIGHTNESS) *
		systemEvaluate(aDef->mSystemBrightness, ParticleClusterTracks::TRACK_SYSTEM_BRIGHTNESS);
	theParams->mRed = particleEvaluate(aDef->mParticleRed, ParticleTracks::TRACK_PARTICLE_RED) *
		systemEvaluate(aDef->mSystemRed, ParticleClusterTracks::TRACK_SYSTEM_RED) *
		aEmitter->mColorOverride.mRed * aBrightness;
	theParams->mGreen = particleEvaluate(aDef->mParticleGreen, ParticleTracks::TRACK_PARTICLE_GREEN) *
		systemEvaluate(aDef->mSystemGreen, ParticleClusterTracks::TRACK_SYSTEM_GREEN) *
		aEmitter->mColorOverride.mGreen * aBrightness;
	theParams->mBlue = particleEvaluate(aDef->mParticleBlue, ParticleTracks::TRACK_PARTICLE_BLUE) *
		systemEvaluate(aDef->mSystemBlue, ParticleClusterTracks::TRACK_SYSTEM_BLUE) *
		aEmitter->mColorOverride.mBlue * aBrightness;
	theParams->mAlpha = particleEvaluate(aDef->mParticleAlpha, ParticleTracks::TRACK_PARTICLE_ALPHA) *
		systemEvaluate(aDef->mSystemAlpha, ParticleClusterTracks::TRACK_SYSTEM_ALPHA) *
		aEmitter->mColorOverride.mAlpha * aBrightness;
	theParams->mPosX = theParticle->mPosition.x;
	theParams->mPosY = theParticle->mPosition.y;
	theParams->mParticleScale = particleEvaluate(aDef->mParticleScale, ParticleTracks::TRACK_PARTICLE_SCALE) *
		aEmitter->mScaleOverride;
	theParams->mParticleStretch = particleEvaluate(aDef->mParticleStretch, ParticleTracks::TRACK_PARTICLE_STRETCH);
	theParams->mSpinPosition = theParticle->mSpinPosition;

	// 交叉混合：把源粒子的渲染参数按比例混入（源→本粒子方向）
	TodParticle* aCrossFadeParticle = aEmitter->mParticleCluster->mParticleHolder->mParticles.DataArrayTryToGet(
		(unsigned int)theParticle->mCrossFadeParticleID);
	if (theDepth < 32 && aCrossFadeParticle != nullptr &&
		aCrossFadeParticle->mCrossFadeDurationNs > 0)
	{
		ParticleRenderParams aCrossFadeParams;
		if (GetRenderParamsDepth(aCrossFadeParticle, &aCrossFadeParams, theDepth + 1, nowNs))
		{
			float aFraction = aCrossFadeParticle->mCrossFadeDurationNs > 1
				? static_cast<float>(double(ParticleLifeAgeAt(nowNs, theParticle->mBirthTimeNs, theParticle->mParticleDurationNs)) / double(aCrossFadeParticle->mCrossFadeDurationNs - 1))
				: 1.0f;
			theParams->mRed = CrossFadeLerp(aCrossFadeParams.mRed, theParams->mRed, aCrossFadeParams.mRedIsSet, theParams->mRedIsSet, aFraction);
			theParams->mGreen = CrossFadeLerp(aCrossFadeParams.mGreen, theParams->mGreen, aCrossFadeParams.mGreenIsSet, theParams->mGreenIsSet, aFraction);
			theParams->mBlue = CrossFadeLerp(aCrossFadeParams.mBlue, theParams->mBlue, aCrossFadeParams.mBlueIsSet, theParams->mBlueIsSet, aFraction);
			theParams->mAlpha = CrossFadeLerp(aCrossFadeParams.mAlpha, theParams->mAlpha, aCrossFadeParams.mAlphaIsSet, theParams->mAlphaIsSet, aFraction);
			theParams->mParticleScale = CrossFadeLerp(
				aCrossFadeParams.mParticleScale, theParams->mParticleScale, aCrossFadeParams.mParticleScaleIsSet, theParams->mParticleScaleIsSet, aFraction);
			theParams->mParticleStretch = CrossFadeLerp(
				aCrossFadeParams.mParticleStretch, theParams->mParticleStretch, aCrossFadeParams.mParticleStretchIsSet, theParams->mParticleStretchIsSet, aFraction);
			theParams->mSpinPosition = CrossFadeLerp(
				aCrossFadeParams.mSpinPosition, theParams->mSpinPosition, aCrossFadeParams.mSpinPositionIsSet, theParams->mSpinPositionIsSet, aFraction);
			theParams->mPosX = CrossFadeLerp(aCrossFadeParams.mPosX, theParams->mPosX, aCrossFadeParams.mPositionIsSet, theParams->mPositionIsSet, aFraction);
			theParams->mPosY = CrossFadeLerp(aCrossFadeParams.mPosY, theParams->mPosY, aCrossFadeParams.mPositionIsSet, theParams->mPositionIsSet, aFraction);
			// 源已设定的通道视为本粒子也已设定
			theParams->mRedIsSet |= aCrossFadeParams.mRedIsSet;
			theParams->mGreenIsSet |= aCrossFadeParams.mGreenIsSet;
			theParams->mBlueIsSet |= aCrossFadeParams.mBlueIsSet;
			theParams->mAlphaIsSet |= aCrossFadeParams.mAlphaIsSet;
			theParams->mParticleScaleIsSet |= aCrossFadeParams.mParticleScaleIsSet;
			theParams->mParticleStretchIsSet |= aCrossFadeParams.mParticleStretchIsSet;
			theParams->mSpinPositionIsSet |= aCrossFadeParams.mSpinPositionIsSet;
			theParams->mPositionIsSet |= aCrossFadeParams.mPositionIsSet;
		}
	}
	return true;
}

static void ClipParticle(const ParticleRegion& sprite, TextureRegion& aRegion, float& localX, float& localY,
	TodParticle* theParticle, const TodEmitterDefinition* aEmitterDef, float aParticleTime, ParticleRenderParams* theParams)
{
	const auto particleEvaluate = [&samples = theParticle->Interpolation(), aParticleTime](const FloatParameterTrack& track,
		ParticleTracks index) {
		return FloatTrackEvaluate(track, aParticleTime, samples.mTracks[int(index)]);
	};
	const float aClipTop = particleEvaluate(aEmitterDef->mClipTop, ParticleTracks::TRACK_PARTICLE_CLIP_TOP);
	const float aClipBottom = particleEvaluate(aEmitterDef->mClipBottom, ParticleTracks::TRACK_PARTICLE_CLIP_BOTTOM);
	const float aClipLeft = particleEvaluate(aEmitterDef->mClipLeft, ParticleTracks::TRACK_PARTICLE_CLIP_LEFT);
	const float aClipRight = particleEvaluate(aEmitterDef->mClipRight, ParticleTracks::TRACK_PARTICLE_CLIP_RIGHT);
	const bool clipped = aClipLeft > 0 || aClipTop > 0 || aClipRight > 0 || aClipBottom > 0;
	if (!clipped) return;
	const float aCelWidth = 2 * (sprite.mLeft - sprite.mLocalX);
	const float aCelHeight = 2 * (sprite.mTop - sprite.mLocalY);
	if (aRegion.mWidth != aCelWidth || aRegion.mHeight != aCelHeight)
	{
		// Only animated clipping changes the packed pivot after loading.
		const int x = FloatRoundToInt(aClipLeft * aCelWidth);
		const int y = FloatRoundToInt(aClipTop * aCelHeight);
		const int w = int(aCelWidth) - FloatRoundToInt(aCelWidth * (aClipLeft + aClipRight));
		const int h = int(aCelHeight) - FloatRoundToInt(aCelHeight * (aClipTop + aClipBottom));
		const int left = sprite.mLeft, top = sprite.mTop;
		const int l = std::max(x, left), t = std::max(y, top);
		const int r = std::min(x + w, left + aRegion.mWidth);
		const int b = std::min(y + h, top + aRegion.mHeight);
		theParams->mPosX += aClipLeft * aCelWidth;
		theParams->mPosY += aClipTop * aCelHeight;
		localX = l - x - w * 0.5f;
		localY = t - y - h * 0.5f;
		aRegion = CropTextureRegion(aRegion, Rect(l - left, t - top, std::max(0, r - l), std::max(0, b - t)));
	}
	else
	{
		// Legacy clipping rounds source boundaries to texels before converting
		// them to UVs. The draw-position shift retains the unrounded fraction.
		theParams->mPosX += aClipLeft * aCelWidth;
		theParams->mPosY += aClipTop * aCelHeight;
		const float uSpan = aRegion.mU1 - aRegion.mU0, vSpan = aRegion.mV1 - aRegion.mV0;
		const int left = FloatRoundToInt(aClipLeft * aCelWidth);
		const int top = FloatRoundToInt(aClipTop * aCelHeight);
		aRegion.mWidth -= FloatRoundToInt(aCelWidth * (aClipLeft + aClipRight));
		aRegion.mHeight -= FloatRoundToInt(aCelHeight * (aClipTop + aClipBottom));
		localX = -aRegion.mWidth * 0.5f;
		localY = -aRegion.mHeight * 0.5f;
		aRegion.mU1 = aRegion.mU0 + uSpan * (float(left + aRegion.mWidth) / aCelWidth);
		aRegion.mV1 = aRegion.mV0 + vSpan * (float(top + aRegion.mHeight) / aCelHeight);
		aRegion.mU0 += uSpan * (float(left) / aCelWidth);
		aRegion.mV0 += vSpan * (float(top) / aCelHeight);
	}
}

// 求值完成的粒子 → 一个变换后的贴图三角形（v2.0 RenderParticle 语义，
// 图源从 Image cel 网格改为编译图集的逐帧 TextureRegion）。
static void RenderParticle(Graphics* g, TodParticle* theParticle, const Color& theColor,
	ParticleRenderParams* theParams, TodTriangleGroup* theTriangleGroup, std::int64_t nowNs, float targetScale)
{
	TodParticleEmitter* aEmitter = theParticle->mParticleEmitter;
	TodEmitterDefinition* aEmitterDef = aEmitter->EmitterDefinition();
	auto& aSystem = *aEmitter->mParticleCluster;
	TodParticleDefinition& aDefinition = *aSystem.Definition();
	if (!aEmitterDef->mImageRectCount) return;
	auto* const aAtlas = aDefinition.mTextures[aSystem.mVariant];
	if (!aAtlas) return;

	const auto& aHolder = *aSystem.mParticleHolder;
	const auto& aData = *aHolder.mData;
	const auto aParticleTime = (theParticle->mParticleDurationNs > 0 ? static_cast<float>(aData.mParticleLifeFractions[aHolder.mParticles.DataArrayIndexOf(theParticle)]) : 0.0f);
	int aFrame = aEmitter->mFrameOverride;
	if (aFrame == -1)
	{
		if (FloatTrackIsSet(aEmitterDef->mAnimationRate))
		{
			// 恒定速率：相位锚定取整帧；采样速率：装载期积分直接可用。
			const auto aPhase = TodParticleAnimationPhase(*theParticle, aEmitterDef->mAnimationRate, nowNs);
			const double aPhaseFraction = double(aPhase % ParticleClock::Cycle) / double(ParticleClock::Cycle);
			aFrame = ClampInt(int(aPhaseFraction * aEmitterDef->mImageFrames), 0, aEmitterDef->mImageFrames - 1);
		}
		else if (aEmitterDef->mAnimated)
			aFrame = ClampInt(int(aParticleTime * aEmitterDef->mImageFrames), 0, aEmitterDef->mImageFrames - 1);
		else
			aFrame = theParticle->mImageFrame;
	}
	aFrame = std::clamp(aFrame, 0, aEmitterDef->mImageRectCount - 1);
	const ParticleRegion& sprite = aDefinition.mImageRects[
		std::size_t(aSystem.mVariant) * aDefinition.mImageRectCount + aEmitterDef->mImageRectOffset + unsigned(aFrame)];
	if (!sprite.mWidth || !sprite.mHeight) return;
	float localX = sprite.mLocalX, localY = sprite.mLocalY;
	TextureRegion aRegion = sprite;
	if (aEmitterDef->mClipTop.mCountNodes || aEmitterDef->mClipBottom.mCountNodes ||
		aEmitterDef->mClipLeft.mCountNodes || aEmitterDef->mClipRight.mCountNodes)
		ClipParticle(sprite, aRegion, localX, localY, theParticle, aEmitterDef, aParticleTime, theParams);

	if (TestBit(aEmitterDef->mParticleFlags, (int)ParticleFlags::PARTICLE_ALIGN_TO_PIXELS))
	{
		theParams->mPosX = FloatRoundToInt(theParams->mPosX);
		theParams->mPosY = FloatRoundToInt(theParams->mPosY);
	}
	int aDrawMode = g->mDrawMode;
	if (TestBit(aEmitterDef->mParticleFlags, (int)ParticleFlags::PARTICLE_ADDITIVE))
		aDrawMode = Graphics::DRAWMODE_ADDITIVE;
	if (TestBit(aEmitterDef->mParticleFlags, (int)ParticleFlags::PARTICLE_FULLSCREEN))
	{
		// 全屏粒子先冲刷攒批再整屏填色（覆盖渲染目标，不随世界宽）
		theTriangleGroup->DrawGroup(g);
		Color anOldColor = g->mColor;
		int anOldDrawMode = g->mDrawMode;
		g->mColor = theColor;
		g->FillRect(-g->mTransX, -g->mTransY, g->mDestImage->mWidth, g->mDestImage->mHeight);
		g->mColor = anOldColor;
		g->mDrawMode = anOldDrawMode;
	}
	else
	{
		SexyMatrix3 aTransform;
		TodScaleRotateTransformMatrix(aTransform,
			theParams->mPosX * targetScale,
			theParams->mPosY * targetScale,
			theParams->mSpinPosition,
			theParams->mParticleScale * targetScale,
			theParams->mParticleStretch * theParams->mParticleScale * targetScale);
		if (!aRegion.mWidth || !aRegion.mHeight) return;
        const TextureSource aSource{aAtlas, Sexy::RenderInterface::sImageSamplingFlags};
		theTriangleGroup->AddTriangle(g, aSource, aTransform, g->mClipRect, theColor, aDrawMode, aRegion, localX, localY);
		if (aEmitter->mExtraAdditiveDrawOverride)
			theTriangleGroup->AddTriangle(g, aSource, aTransform, g->mClipRect, theColor, Graphics::DRAWMODE_ADDITIVE, aRegion, localX, localY);
	}
}

void TodParticleEmitter::DrawParticle(Graphics* g, TodParticle* theParticle, TodTriangleGroup* theTriangleGroup, std::int64_t nowNs, float targetScale)
{
	if (theParticle->mCrossFadeDurationNs > 0)  // 交叉混合的源粒子不直接绘制
		return;

	ParticleRenderParams aParams;
	if (GetRenderParams(theParticle, &aParams, nowNs))
	{
		Color aColor(
			ClampInt(FloatRoundToInt(aParams.mRed), 0, 255),
			ClampInt(FloatRoundToInt(aParams.mGreen), 0, 255),
			ClampInt(FloatRoundToInt(aParams.mBlue), 0, 255),
			ClampInt(FloatRoundToInt(aParams.mAlpha), 0, 255));
		if (aColor.mAlpha > 0)
		{
			aParams.mPosX += g->mTransX;
			aParams.mPosY += g->mTransY;

			TodParticle* aParticle;
			if (EmitterDefinition()->mImageRectCount)  // 有贴图时渲染本粒子
				aParticle = theParticle;
			else  // 无贴图时取交叉混合来源的图像
				aParticle = mParticleCluster->mParticleHolder->mParticles.DataArrayTryToGet(
					(unsigned int)theParticle->mCrossFadeParticleID);
			if (aParticle != nullptr)
				RenderParticle(g, aParticle, aColor, &aParams, theTriangleGroup, nowNs, targetScale);
		}
	}
}

#if defined(PVZ_GPU_VULKAN) || defined(PVZ_GPU_WEBGPU) || defined(PVZ_GPU_WEBGL) || defined(PVZ_GPU_OPENGL)
namespace
{
// Accumulate consecutive additive lights at half logical resolution. The flashes
// use normal blending and must retain their position in the painter's order.
void DrawAwardLights(TodParticleCluster& system, Graphics* g, std::int64_t nowNs)
{
    auto& render = *g->mDestImage->mRenderOwner;
    const int width = g->mDestImage->mWidth, height = g->mDestImage->mHeight;
    const Rect lightBounds(0, 0, (width + 1) / 2, (height + 1) / 2);
    const Rect compositeBounds(0, 0, lightBounds.mWidth * 2, lightBounds.mHeight * 2);
    const int count = system.EmitterRosterCount();
    EmitterCursor group(system);
    for (int i = 0; i < count;)
    {
        const int first = i;
        auto probe = group;
        int particles = 0;
        while (i < count)
        {
            auto* emitter = probe.Next();
            if (!TestBit(emitter->EmitterDefinition()->mParticleFlags, int(ParticleFlags::PARTICLE_ADDITIVE)))
                break;
            particles += emitter->ParticleRosterCount();
            ++i;
        }
        if (first == i)
        {
            group.Next()->Draw(g, nowNs);
            ++i;
            continue;
        }
        if (particles < 8)
        {
            for (int j = first; j < i; ++j)
                group.Next()->Draw(g, nowNs);
            continue;
        }

        render.SelectDrawSurface(g->mDestImage);
        if (!render.PreDraw()) return;
        auto& buffer = system.mParticleHolder->mData->mAwardLightBuffer;
        if (!buffer || buffer->mWidth != lightBounds.mWidth || buffer->mHeight != lightBounds.mHeight)
            buffer.reset(render.CreateRenderImage(lightBounds.mWidth, lightBounds.mHeight));
        {
            GpuImageDrawScope target(render, buffer.get());
            Graphics light(*g);
            light.mDestImage = buffer.get();
            light.mClipRect = lightBounds;
            render.FillRect(lightBounds, Color(0, 0, 0, 0), 2);
            for (int j = first; j < i; ++j)
                group.Next()->Draw(&light, nowNs, 0.5f);
        }
        render.StretchBlt(buffer.get(), compositeBounds, lightBounds, &g->mClipRect, Color::White,
            Graphics::DRAWMODE_ADDITIVE, false, false);
    }
}
}
#endif

//0x518370
void TodParticleCluster::Draw(Graphics* g, std::int64_t nowNs)
{
#if defined(PVZ_GPU_VULKAN) || defined(PVZ_GPU_WEBGPU) || defined(PVZ_GPU_WEBGL) || defined(PVZ_GPU_OPENGL)
    if (mEffectType == ParticleEffect::PARTICLE_SEED_PACKET_PICKUP &&
        g->mDestImage == gSexyAppBase->mDDInterface->mScreenImage &&
        g->mDestImage->mRenderOwner->mTransformStack.empty())
    {
        DrawAwardLights(*this, g, nowNs);
        return;
    }
#endif
	EmitterCursor emitters(*this);
	while (auto* emitter = emitters.Next())
		emitter->Draw(g, nowNs);
}

//0x5183A0
void TodParticleEmitter::Draw(Graphics* g, std::int64_t nowNs, float targetScale)
{
	if (!mParticleCount || TestBit(EmitterDefinition()->mParticleFlags, PARTICLE_SOFTWARE_ONLY))
		return;

	// Borrow the buffer only for this submission. A nested draw gets a separate
	// group, and a failed submission discards its unfinished vertices.
	auto& holder = *mParticleCluster->mParticleHolder;
	auto group = std::move(holder.mData->mDrawGroup);
	if (!group)
	{
		group = std::make_unique<TodTriangleGroup>();
#if defined(PVZ_GPU_VULKAN) || defined(PVZ_GPU_D3D12) || defined(PVZ_GPU_METAL) || defined(PVZ_GPU_OPENGL) || defined(PVZ_GPU_WEBGL) || defined(PVZ_GPU_WEBGPU)
		group->mQuadArray.reserve(MAX_PARTICLES_PER_EMITTER);
#else
		group->mVertArray.reserve(2 * MAX_PARTICLES_PER_EMITTER);
#endif
	}

	// Reverse both batches and members to preserve newest-first blending.
	auto* slots = holder.mParticles.mBlock;
	for (auto first = mLastBatch; first != NO_PARTICLE_SLOT; first = slots[first].mPrevBatch)
		for (unsigned i = slots[first].mBatchSize; i > 0; --i)
			DrawParticle(g, &slots[first + i - 1], group.get(), nowNs, targetScale);
	group->DrawGroup(g);
	group->mTexture = {};
	holder.mData->mDrawGroup = std::move(group);
}


//0x518440
void TodParticleCluster::SystemMove(float theX, float theY)
{
	EmitterCursor emitters(*this);
	while (auto* emitter = emitters.Next())
		emitter->SystemMove(theX, theY);
}

//0x518480
void TodParticleEmitter::SystemMove(float theX, float theY)
{
	// 原版累加（2026-10-27 恢复）：外部输入直接按位移差平移中心与全体
	// 粒子；不再保存外部输入的重复锚点。
	float aDeltaX = theX - mSystemCenter.x;
	float aDeltaY = theY - mSystemCenter.y;
	if (FloatApproxEqual(aDeltaX, 0.0f) && FloatApproxEqual(aDeltaY, 0.0f))
		return;
	mSystemCenter.x = theX;
	mSystemCenter.y = theY;
	if (!TestBit(EmitterDefinition()->mParticleFlags, (int)ParticleFlags::PARTICLE_PARTICLES_DONT_FOLLOW))
	{
		auto* slots = mParticleCluster->mParticleHolder->mParticles.mBlock;
		for (auto first = mFirstBatch; first != NO_PARTICLE_SLOT; first = slots[first].mNextBatch)
		{
			for (unsigned i = 0; i < slots[first].mBatchSize; ++i)
			{
				auto& position = slots[first + i].mPosition;
				position.x += aDeltaX;
				position.y += aDeltaY;
			}
		}
	}
}

//0x518560
void TodParticleCluster::OverrideColor(ParticleEmitterNameRange theRange, const Color& theColor)
{
	EmitterCursor emitters(*this);
	while (auto* aEmitter = emitters.Next())
	{
		if (theRange.Contains(static_cast<ParticleEmitterName>(aEmitter->EmitterDefinition()->mNameId)))
			aEmitter->mColorOverride = theColor;
	}
}

void TodParticleCluster::OverrideColor(ParticleEmitterName theName, const Color& theColor)
{
	EmitterCursor emitters(*this);
	while (auto* aEmitter = emitters.Next())
	{
		if (static_cast<ParticleEmitterName>(aEmitter->EmitterDefinition()->mNameId) == theName)
			aEmitter->mColorOverride = theColor;
	}
}


//0x5185D0
void TodParticleCluster::OverrideExtraAdditiveDraw(ParticleEmitterNameRange theRange, bool theEnableExtraAdditiveDraw)
{
	EmitterCursor emitters(*this);
	while (auto* aEmitter = emitters.Next())
	{
		if (theRange.Contains(static_cast<ParticleEmitterName>(aEmitter->EmitterDefinition()->mNameId)))
			aEmitter->mExtraAdditiveDrawOverride = theEnableExtraAdditiveDraw;
	}
}

void TodParticleCluster::OverrideExtraAdditiveDraw(ParticleEmitterName theName, bool theEnableExtraAdditiveDraw)
{
	EmitterCursor emitters(*this);
	while (auto* aEmitter = emitters.Next())
	{
		if (static_cast<ParticleEmitterName>(aEmitter->EmitterDefinition()->mNameId) == theName)
			aEmitter->mExtraAdditiveDrawOverride = theEnableExtraAdditiveDraw;
	}
}


//0x518560
void TodParticleCluster::OverrideFrame(ParticleEmitterNameRange theRange, int theFrame)
{
	EmitterCursor emitters(*this);
	while (auto* aEmitter = emitters.Next())
	{
		if (theRange.Contains(static_cast<ParticleEmitterName>(aEmitter->EmitterDefinition()->mNameId)))
			aEmitter->mFrameOverride = theFrame;
	}
}

void TodParticleCluster::OverrideFrame(ParticleEmitterName theName, int theFrame)
{
	EmitterCursor emitters(*this);
	while (auto* aEmitter = emitters.Next())
	{
		if (static_cast<ParticleEmitterName>(aEmitter->EmitterDefinition()->mNameId) == theName)
			aEmitter->mFrameOverride = theFrame;
	}
}


//0x518630
void TodParticleCluster::OverrideScale(ParticleEmitterNameRange theRange, float theScale)
{
	EmitterCursor emitters(*this);
	while (auto* aEmitter = emitters.Next())
	{
		if (theRange.Contains(static_cast<ParticleEmitterName>(aEmitter->EmitterDefinition()->mNameId)))
			aEmitter->mScaleOverride = theScale;
	}
}

void TodParticleCluster::OverrideScale(ParticleEmitterName theName, float theScale)
{
	EmitterCursor emitters(*this);
	while (auto* aEmitter = emitters.Next())
	{
		if (static_cast<ParticleEmitterName>(aEmitter->EmitterDefinition()->mNameId) == theName)
			aEmitter->mScaleOverride = theScale;
	}
}




//0x5186D0
void TodParticleEmitter::CrossFadeEmitter(TodParticleEmitter* theToEmitter, std::int64_t nowNs)
{
	const auto& aHolder = *mParticleCluster->mParticleHolder;
	const auto& aData = *aHolder.mData;
	if (mCrossFadeEndTimeNs > nowNs)
	{
		TodTraceAndLog("We don't support cross fading emitters more than one at a time\n");
		return;
	}
	if (!FloatTrackIsSet(theToEmitter->EmitterDefinition()->mCrossFadeDuration))
	{
		TodTrace("Can't cross fade to emitter that doesn't have CrossFadeDuration");
		return;
	}
	TOD_ASSERT(theToEmitter != this);
	const auto slots = mParticleCluster->EmitterBlock();
	if (slots.empty())
		return;
	const unsigned index = aHolder.mEmitters.DataArrayIndexOf(theToEmitter) -
		aHolder.mEmitters.DataArrayIndexOf(&slots.front());
	if (index >= mParticleCluster->mEmitterCount)
		return;

	float aCrossFadeDurationInterp = RandomFloat(1.0f);
	const auto durationNs = std::max(ParticleSourceIntervalNs, Sexy::TicksToNs(
		FloatTrackEvaluate(theToEmitter->EmitterDefinition()->mCrossFadeDuration, aData.mEmitterLifeFractions[aHolder.mEmitters.DataArrayIndexOf(this)], aCrossFadeDurationInterp)));
	mCrossFadeEndTimeNs = ReanimClock::Add(nowNs, durationNs);
	mCrossFadeEmitterID = static_cast<ParticleEmitterID>(index + 1);
	if (!FloatTrackIsSet(theToEmitter->EmitterDefinition()->mSystemDuration))
	{
		theToEmitter->mSystemDurationNs = durationNs;
		RefreshParticleLifeFraction(*theToEmitter, nowNs);
	}

	// A successful fade splits its source run in place. Capture both bounds
	// before the first split and keep visiting the original slots exactly once.
	auto* particles = aHolder.mParticles.mBlock;
	for (auto first = mLastBatch; first != NO_PARTICLE_SLOT;)
	{
		const auto previous = particles[first].mPrevBatch;
		for (unsigned i = particles[first].mBatchSize; i > 0; --i)
			CrossFadeParticle(&particles[first + i - 1], theToEmitter, nowNs);
		first = previous;
	}
}

//0x518790
void TodParticleCluster::CrossFade(ParticleEmitterName theName, std::int64_t nowNs)
{
	auto* definition = Definition();
	if (!definition)
		return;
	const auto aId = static_cast<std::size_t>(theName);
	const int aIndex = aId < definition->mEmitterIndexByName.size()
		? definition->mEmitterIndexByName[aId] : -1;
	TodEmitterDefinition* aEmitterDef = aIndex >= 0 && aIndex < definition->mEmitterDefCount
		? &definition->mEmitterDefs[aIndex] : nullptr;
	if (aEmitterDef == nullptr)
	{
		TodTraceAndLog("Can't find cross fade emitter id %u\n", static_cast<std::uint32_t>(theName));
		return;
	}
	if (!FloatTrackIsSet(aEmitterDef->mCrossFadeDuration))
	{
		TodTraceAndLog("Can't cross fade without duration set\n");
		return;
	}
	// Appended target emitters do not participate as sources in this call.
	EmitterCursor emitters(*this);
	while (auto* aEmitter = emitters.Next())
	{
		if (aEmitter->mDefinitionIndex != EmitterIndex(aIndex) && mEmitterCount < MAX_EMITTERS_PER_CLUSTER)
		{
			auto* aCrossFadeEmitter = AppendEmitter();
			if (!aCrossFadeEmitter)
				return;
			aCrossFadeEmitter->TodEmitterInitialize(aEmitter->mSystemCenter.x, aEmitter->mSystemCenter.y, this, nowNs, aIndex);
			aEmitter->CrossFadeEmitter(aCrossFadeEmitter, nowNs);
		}
	}
}

void TodParticleCluster::CrossFade(ParticleEmitterNameRange theRange, std::int64_t nowNs)
{
	auto* definition = Definition();
	if (!definition)
		return;
	// A range resolves one target, in definition declaration order.
	for (int i = 0; i < definition->mEmitterDefCount; i++)
	{
		const ParticleEmitterName aName = static_cast<ParticleEmitterName>(definition->mEmitterDefs[i].mNameId);
		if (theRange.Contains(aName))
		{
			CrossFade(aName, nowNs);
			return;
		}
	}
}

// Logical slots preserve same-layer draw order and the generation in old saves.
// Only the emitter pool owns objects. Vacant entries double as the free chain.
TodParticleCluster& ParticleClusterIndex::Bind(unsigned id, unsigned block)
{
    const unsigned slot = id & DATA_ARRAY_INDEX_MASK;
    mEntries[slot] = {static_cast<std::uint16_t>(block & DATA_ARRAY_INDEX_MASK), 0,
                      static_cast<std::uint16_t>(id >> DATA_ARRAY_KEY_SHIFT)};
    mActive[slot / 64] |= 1ULL << (slot % 64);
    ++mSize;
    auto& group = At(slot);
    group.mSlot = static_cast<std::uint16_t>(slot);
    return group;
}

TodParticleCluster* ParticleClusterIndex::Allocate(unsigned capacity)
{
    if (mSize >= PARTICLE_CLUSTER_CAPACITY)
        return nullptr;
    const unsigned block = mPool.DataArrayAllocContiguous(capacity);
    if (!block)
        return nullptr;
    unsigned slot = mFreeHead;
    if (slot == NoFreeSlot)
        slot = mMaxUsedCount++;
    else
        mFreeHead = mEntries[slot].headOrNext;
    const unsigned id = (mNextKey << DATA_ARRAY_KEY_SHIFT) | slot;
    if (++mNextKey == DATA_ARRAY_MAX_SIZE)
        mNextKey = 1;
    return &Bind(id, block);
}

bool ParticleClusterIndex::IterateNext(TodParticleCluster*& cluster) const
{
    const unsigned slot = cluster ? cluster->mSlot + 1 : 0;
    if (slot >= mMaxUsedCount)
        return false;
    unsigned word = slot / 64;
    auto mask = mActive[word] & (~0ULL << (slot % 64));
    while (!mask)
    {
        if (++word * 64 >= mMaxUsedCount)
            return false;
        mask = mActive[word];
    }
    cluster = &At(word * 64 + std::countr_zero(mask));
    return true;
}

void ParticleClusterIndex::Free(TodParticleCluster* cluster)
{
    const unsigned slot = cluster->mSlot;
    const unsigned first = Head(slot);
    if (!cluster->mDead || cluster->mEmitterCount)
        cluster->ParticleClusterDie();
    if (cluster->mHasCustomDefinition)
    {
        auto& custom = cluster->mParticleHolder->mCustomDefinitions;
        if (!custom.empty())
            std::erase_if(custom, [slot](const auto& entry) { return entry.first == slot; });
    }
    mEntries[slot] = {mFreeHead, 0, 0};
    mFreeHead = static_cast<std::uint16_t>(slot);
    mActive[slot / 64] &= ~(1ULL << (slot % 64));
    --mSize;
    mPool.DataArrayFreeContiguous(mPool.PackedID(first));
}

void ParticleClusterIndex::Reset()
{
    mActive.fill(0);
    mEntries.fill({});
    mSize = mMaxUsedCount = 0;
    mFreeHead = NoFreeSlot;
    mNextKey = 1001;
}

void ParticleClusterIndex::Clear()
{
    ForEach([this](TodParticleCluster& group) { Free(&group); });
    mFreeHead = NoFreeSlot;
    mMaxUsedCount = 0;
}

void ParticleClusterIndex::RestoreOrder(unsigned used, unsigned nextKey, std::span<const unsigned short> freeSlots)
{
    Clear();
    mMaxUsedCount = used;
    mNextKey = nextKey;
    for (const auto slot : freeSlots)
    {
        mEntries[slot] = {mFreeHead, 0, 0};
        mFreeHead = slot;
    }
}

void ParticleClusterIndex::CopyFreeSlots(std::span<unsigned short> freeSlots) const
{
    unsigned slot = mFreeHead;
    for (auto i = freeSlots.size(); i > 0; --i)
    {
        freeSlots[i - 1] = static_cast<unsigned short>(slot);
        slot = mEntries[slot].headOrNext;
    }
}


TodParticleData::TodParticleData() = default;

//0x518870
TodParticleData::~TodParticleData()
{
	Dispose();
}

TodParticleHolder::TodParticleHolder(TodParticleData* theData)
	: mParticleClusters(theData->mParticleClusters),
	  mEmitters(theData->mEmitters), mParticles(theData->mParticles), mData(theData)
{
}

ParticleEmitterID TodParticleCluster::EmitterRosterIDAt(int index) const
{
    if (static_cast<unsigned>(index) >= mEmitterCount)
        return ParticleEmitterID::PARTICLEEMITTERID_NULL;
    // The wire format assigns distinct IDs to block interiors.
    const unsigned head = mParticleHolder->mParticleClusters.Head(mSlot);
    return static_cast<ParticleEmitterID>((mParticleHolder->mEmitters.PackedID(head) + index));
}

TodParticleEmitter* TodParticleCluster::EmitterRosterEmitterAt(int index) const
{
    if (static_cast<unsigned>(index) >= mEmitterCount)
        return nullptr;
    const unsigned head = mParticleHolder->mParticleClusters.Head(mSlot);
    return &mParticleHolder->mEmitters.mBlock[head + index];
}

TodParticleEmitter* TodParticleCluster::AppendEmitter()
{
    auto slots = EmitterBlock();
    if (mEmitterCount >= slots.size())
        return nullptr;
    return &slots[mEmitterCount++];
}

void TodParticleEmitter::RestoreBatches(std::span<const ParticleID> newestFirst)
{
	auto& pool = mParticleCluster->mParticleHolder->mParticles;
	mFirstBatch = mLastBatch = mUpdateBatch = NO_PARTICLE_SLOT;
	mParticleCount = 0;
	const bool canBatch = CanBatchParticles(*EmitterDefinition());
	while (!newestFirst.empty())
	{
		const unsigned id = static_cast<unsigned>(newestFirst.back());
		const unsigned first = id & DATA_ARRAY_INDEX_MASK;
		const auto& head = pool.mBlock[first];
		unsigned count = 1;
		if (canBatch && !head.mCrossFadeParticleID && !head.mCrossFadeDurationNs)
		{
			while (count < newestFirst.size() &&
				static_cast<unsigned>(newestFirst[newestFirst.size() - count - 1]) == id + count)
			{
				const auto& item = pool.mBlock[first + count];
				if (item.mBirthTimeNs != head.mBirthTimeNs || item.mParticleDurationNs != head.mParticleDurationNs ||
					item.mCrossFadeParticleID || item.mCrossFadeDurationNs)
					break;
				++count;
			}
			if (count > 1 && !pool.DataArrayJoinContiguous(id, count))
				count = 1;
		}
		AppendBatch(first, count);
		newestFirst = newestFirst.first(newestFirst.size() - count);
	}
}

// Keep batch links on their heads, ordered from oldest to newest.
// Interior particles retain stable IDs for crossfades and saves.
void TodParticleEmitter::AppendBatch(unsigned first, unsigned count)
{
	auto& holder = *mParticleCluster->mParticleHolder;
	auto* slots = holder.mParticles.mBlock;
	auto& head = slots[first];
	head.mBatchSize = static_cast<std::uint16_t>(count);
	head.mPrevBatch = mParticleCount ? mLastBatch : NO_PARTICLE_SLOT;
	head.mNextBatch = NO_PARTICLE_SLOT;
	if (mParticleCount)
		slots[mLastBatch].mNextBatch = static_cast<std::uint16_t>(first);
	else
		mFirstBatch = static_cast<std::uint16_t>(first);
	mLastBatch = static_cast<std::uint16_t>(first);
	mParticleCount += static_cast<std::uint16_t>(count);
	for (unsigned i = 1; i < count; ++i)
		slots[first + i].mBatchOffset = static_cast<std::uint16_t>(i);

	auto& data = *holder.mData;
	data.mLiveParticles += count;
	data.mPeakParticles = std::max(data.mPeakParticles, data.mLiveParticles);
	data.mPeakParticleSlots = std::max(data.mPeakParticleSlots, holder.mParticles.mSize);
}

void TodParticleEmitter::SplitBatch(TodParticle* particle)
{
	auto& pool = mParticleCluster->mParticleHolder->mParticles;
	const unsigned first = pool.DataArrayIndexOf(particle) - particle->mBatchOffset;
	auto& head = pool.mBlock[first];
	const unsigned count = head.mBatchSize;
	if (count == 1)
		return;
	const auto next = head.mNextBatch;
	pool.DataArraySplitContiguous(pool.PackedID(first));
	const auto last = static_cast<std::uint16_t>(first + count - 1);
	if (mUpdateBatch == first)
		mUpdateBatch = last;
	for (unsigned i = first; i <= last; ++i)
	{
		auto& item = pool.mBlock[i];
		item.mBatchSize = 1;
		item.mBatchOffset = 0;
		if (i != first)
			item.mPrevBatch = static_cast<std::uint16_t>(i - 1);
		item.mNextBatch = i == last ? next : static_cast<std::uint16_t>(i + 1);
	}
	if (next != NO_PARTICLE_SLOT)
		pool.mBlock[next].mPrevBatch = last;
	else
		mLastBatch = last;
}

void TodParticleEmitter::ReleaseBatch(unsigned first)
{
	auto& holder = *mParticleCluster->mParticleHolder;
	auto& pool = holder.mParticles;
	const auto& head = pool.mBlock[first];
	// A fade target can delete a source in an emitter still waiting to run.
	if (mUpdateBatch == first)
		mUpdateBatch = head.mPrevBatch;
	if (head.mPrevBatch != NO_PARTICLE_SLOT)
		pool.mBlock[head.mPrevBatch].mNextBatch = head.mNextBatch;
	else
		mFirstBatch = head.mNextBatch;
	if (head.mNextBatch != NO_PARTICLE_SLOT)
		pool.mBlock[head.mNextBatch].mPrevBatch = head.mPrevBatch;
	else
		mLastBatch = head.mPrevBatch;
	mParticleCount -= head.mBatchSize;
	holder.mData->mLiveParticles -= head.mBatchSize;
	pool.DataArrayFreeContiguous(pool.PackedID(first));
}

void TodParticleEmitter::CollectParticleIDs(ParticleID* output) const
{
	auto* slots = mParticleCluster->mParticleHolder->mParticles.mBlock;
	for (unsigned first = mFirstBatch; first != NO_PARTICLE_SLOT; first = slots[first].mNextBatch)
	{
		const unsigned end = first + slots[first].mBatchSize;
		for (unsigned i = first; i < end; ++i)
			*output++ = static_cast<ParticleID>(mParticleCluster->mParticleHolder->mParticles.PackedID(i));
	}
}

TodParticle* TodParticleEmitter::ParticleRosterParticleAt(int index) const
{
	if (static_cast<unsigned>(index) >= mParticleCount)
		return nullptr;
	auto* slots = mParticleCluster->mParticleHolder->mParticles.mBlock;
	unsigned first = mFirstBatch;
	while (index >= slots[first].mBatchSize)
	{
		index -= slots[first].mBatchSize;
		first = slots[first].mNextBatch;
	}
	return &slots[first + index];
}

ParticleID TodParticleEmitter::ParticleRosterIDAt(int index) const
{
	auto* particle = ParticleRosterParticleAt(index);
	return particle ? static_cast<ParticleID>(mParticleCluster->mParticleHolder->mParticles.DataArrayGetID(particle))
		: ParticleID::PARTICLEID_NULL;
}


//0x518900
void TodParticleData::Initialize()
{
    mInterpolation = std::make_unique<InterpolationTables>();
	mParticleLifeFractions.fill(0);
	mEmitterLifeFractions.fill(0);
	mEmitters.DataArrayInitialize(PARTICLE_EMITTER_CAPACITY, DataArrayKind::ParticleEmitters);
	mLiveParticles = mPeakParticles = mPeakParticleSlots = 0;
	mParticles.DataArrayInitialize(PARTICLE_POOL_CAPACITY, DataArrayKind::Particles);
}

//0x5189A0
void TodParticleData::Dispose()
{
	// Dispose owns all three resources. The borrowed holder may already
	// have gone out of scope, so drop the index without calling through it.
	mParticleClusters.Reset();
	for (auto& slots : mBoardDrawSlots)
		slots.clear();
	mAwardLightBuffer.reset();
	mDrawGroup.reset();
    mInterpolation.reset();
	mEmitters.DataArrayDispose();
	mParticles.DataArrayDispose();
	mLiveParticles = 0;
	mParticleLifeFractions.fill(0);
	mEmitterLifeFractions.fill(0);
}

std::span<const std::uint16_t> TodParticleHolder::BoardDrawSlots() const
{
	return mData->mBoardDrawSlots[0];
}

std::span<const std::uint16_t> TodParticleHolder::NutCrumbDrawSlots(unsigned theRow) const
{
	return mData->mBoardDrawSlots[theRow + 1];
}

void TodParticleHolder::RefreshBoardDrawSlot(const TodParticleCluster& theSystem)
{
	const auto aSlot = theSystem.mSlot;
	auto& entry = mParticleClusters.mEntries[aSlot];
	const auto aPreviousGroup = entry.drawGroup;
	std::uint8_t aGroup = 0;
	if (!theSystem.mDead && (!theSystem.mIsAttachment || theSystem.mDrawAsCutsceneParticle))
	{
		aGroup = 1;
		if (!theSystem.mIsAttachment && theSystem.mBoardDrawPhase == ParticleDrawPhase::NutCrumbs &&
			theSystem.mBoardDrawRowOrScreenPass <= MAX_GRID_SIZE_Y)
			aGroup = static_cast<std::uint8_t>(theSystem.mBoardDrawRowOrScreenPass + 2);
	}
	if (aPreviousGroup == aGroup)
		return;
	if (aGroup)
	{
		auto& aSlots = mData->mBoardDrawSlots[aGroup - 1];
		aSlots.insert(std::lower_bound(aSlots.begin(), aSlots.end(), aSlot), aSlot);
	}
	if (aPreviousGroup)
	{
		auto& aSlots = mData->mBoardDrawSlots[aPreviousGroup - 1];
		aSlots.erase(std::lower_bound(aSlots.begin(), aSlots.end(), aSlot));
	}
	entry.drawGroup = aGroup;
}

void TodParticleHolder::RebuildBoardDrawSlots()
{
	for (auto& aSlots : mData->mBoardDrawSlots)
		aSlots.clear();
	mParticleClusters.ForEach([this](TodParticleCluster& group) {
		mParticleClusters.mEntries[group.mSlot].drawGroup = 0;
		RefreshBoardDrawSlot(group);
	});
}

bool TodParticleHolder::IsOverLoaded()
{
	// Retain the original 900/1024 soft limit for effects flagged as expendable.
	return mParticleClusters.mSize > PARTICLE_CLUSTER_CAPACITY * 900 / 1024 ||
		mEmitters.mSize > PARTICLE_EMITTER_CAPACITY * 900 / 1024 ||
		mData->mLiveParticles > PARTICLE_POOL_CAPACITY * 900 / 1024;
}

TodParticleCluster* TodParticleHolder::AllocParticleClusterFromDef(float theX, float theY, BoardDrawPlacement thePlacement, TodParticleDefinition* theDefinition, ParticleEffect theParticleEffect, std::int64_t nowNs, std::uint32_t theVariant)
{
	if (!theDefinition || theVariant>=theDefinition->mVariantCount)
		throw std::out_of_range("particle appearance variant out of range");
	auto* cluster = mParticleClusters.Allocate(TodParticleCluster::EmitterCapacity(*theDefinition, theParticleEffect));
	if (!cluster)
		return nullptr;
	cluster->mParticleHolder = this;
	try
	{
		cluster->TodParticleInitializeFromDef(theX, theY, thePlacement, theDefinition, theParticleEffect, nowNs, theVariant);
	}
	catch (...)
	{
		mParticleClusters.Free(cluster);
		throw;
	}
	return cluster;
}

//0x518A70
TodParticleCluster* TodParticleHolder::AllocParticleCluster(float theX, float theY, BoardDrawPlacement thePlacement, ParticleEffect theParticleEffect, std::int64_t nowNs, std::uint32_t theVariant)
{
	TOD_ASSERT((int)theParticleEffect >= 0 && (int)theParticleEffect < gParticleDefCount);
	return AllocParticleClusterFromDef(theX, theY, thePlacement, &gParticleDefArray[(int)theParticleEffect], theParticleEffect, nowNs, theVariant);
}
