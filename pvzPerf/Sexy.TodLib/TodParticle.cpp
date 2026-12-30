#include "TodDebug.h"
#include "Definition.h"
#include "TodParticle.h"
#include "EffectSystem.h"
#include "Reanimator.h"
#include "Attachment.h"
#include "ReanimClock.h"
#include "GameConstants.h"
#include "generated/GeneratedDefinitions.h"
#include "graphics/Graphics.h"
#include "graphics/AtlasDraw.h"
#include "graphics/DDInterface.h"
#include "graphics/RenderInterface.h"
#if defined(PVZ_GPU_RECTANGLES)
#include "graphics/GpuRectangle.inl"
#endif
#include <array>
#include <bit>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <utility>
#if defined(__AVX__) || defined(__SSE4_1__)
#include <smmintrin.h>
#elif defined(_M_X64) || defined(__SSE2__)
#include <emmintrin.h>
#endif

namespace ParticleMotion
{
#include "generated/ParticleCurves.inc"
}

void DrawParticleSprite(Graphics* g, ParticleEffect effect, float x, float y)
{
    const auto& definition = GeneratedDefinitions::Particles[effect];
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

// For draw i the original LCG yields seed * multiplier[i] + increment[i]
// modulo 2^32. Index zero initializes padding lanes without consuming a draw.
struct RandomJump
{
    std::uint32_t multiplier, increment;
};
constexpr auto SampleJumps = [] {
    constexpr unsigned count = std::max(int(NUM_PARTICLE_TRACKS), int(NUM_SYSTEM_TRACKS)) + 2 * MAX_PARTICLE_FIELDS;
    std::array<RandomJump, count + 1> jumps{};
    std::uint32_t multiplier = 1, increment = 0;
    for (unsigned i = 1; i <= count; ++i)
    {
        multiplier *= RandomMultiplier;
        increment = increment * RandomMultiplier + RandomIncrement;
        jumps[i] = {multiplier, increment};
    }
    return jumps;
}();

template<unsigned Tracks, const auto& Layouts>
void SampleInterpolation(InterpolationCache<Tracks, Layouts>& cache, unsigned emitter,
                         int fieldCount, std::uint32_t& state)
{
    TOD_ASSERT(fieldCount >= 0 && fieldCount <= MAX_PARTICLE_FIELDS);
    const auto draw = [state](unsigned i) {
        const auto jump = SampleJumps[i];
        return state * jump.multiplier + jump.increment;
    };
    const unsigned axes = fieldCount * 2;
    for (unsigned i = 0; i < cache.Width; ++i)
    {
#ifdef PVZ_PARTICLE_POOL_ONLY
        const unsigned position = i < Tracks ? axes + i + 1 : i - Tracks + 1;
#else
        const unsigned position = Layouts[emitter].draw[i];
#endif
        cache.values[i] = static_cast<float>(draw(position) >> 8) * 0x1p-24f;
    }
    state = draw(axes + Tracks);
}

#if defined(_MSC_VER)
#define MOTION_INLINE __forceinline
#elif defined(__clang__) || defined(__GNUC__)
#define MOTION_INLINE inline __attribute__((always_inline))
#else
#define MOTION_INLINE inline
#endif

// Four independent samples, retaining the exact random sequence for both times.
MOTION_INLINE void ApplyShakeSamples(TodParticle& particle, std::int64_t previous, std::int64_t current,
    float previousX, float previousY, float currentX, float currentY)
{
    const auto key = [&](std::int64_t age) {
        return particle.mRandomSeed ^ static_cast<std::uint32_t>(age) * 0x9e3779b9u ^
            static_cast<std::uint32_t>(std::uint64_t(age) >> 32);
    };
    const auto before = key(previous);
    const auto now = key(current);
    constexpr std::uint32_t axisY = 0x85ebca6bu;
    alignas(16) float offsets[4];
#if defined(__AVX__) || defined(__SSE4_1__)
    auto words = _mm_setr_epi32(before, before ^ axisY, now, now ^ axisY);
    words = _mm_xor_si128(words, _mm_srli_epi32(words, 16));
    words = _mm_mullo_epi32(words, _mm_set1_epi32(0x7feb352du));
    words = _mm_xor_si128(words, _mm_srli_epi32(words, 15));
    words = _mm_mullo_epi32(words, _mm_set1_epi32(0x846ca68bu));
    words = _mm_xor_si128(words, _mm_srli_epi32(words, 16));
    const auto normalized = _mm_cvtepi32_ps(_mm_srli_epi32(words, 8));
    auto samples = _mm_sub_ps(_mm_mul_ps(normalized, _mm_set1_ps(0x1p-23f)), _mm_set1_ps(1.0f));
    if (previous < 0)
        samples = _mm_blend_ps(samples, _mm_setzero_ps(), 3);
    if (current < 0)
        samples = _mm_blend_ps(samples, _mm_setzero_ps(), 12);
    _mm_store_ps(offsets, _mm_mul_ps(samples, _mm_setr_ps(previousX, previousY, currentX, currentY)));
#elif defined(__clang__) && (defined(__aarch64__) || defined(__wasm_simd128__))
    using Words = std::uint32_t __attribute__((vector_size(16)));
    using Samples = float __attribute__((vector_size(16)));
    Words words{before, before ^ axisY, now, now ^ axisY};
    words ^= words >> 16;
    words *= 0x7feb352du;
    words ^= words >> 15;
    words *= 0x846ca68bu;
    words ^= words >> 16;
    auto samples = __builtin_convertvector(words >> 8, Samples) * 0x1p-23f - 1.0f;
    if (previous < 0)
        samples[0] = samples[1] = 0;
    if (current < 0)
        samples[2] = samples[3] = 0;
    samples *= Samples{previousX, previousY, currentX, currentY};
    std::memcpy(offsets, &samples, sizeof(samples));
#else
    const std::uint32_t seeds[] = {before, before ^ axisY, now, now ^ axisY};
    for (int i = 0; i < 4; ++i)
    {
        auto value = seeds[i];
        value ^= value >> 16;
        value *= 0x7feb352du;
        value ^= value >> 15;
        value *= 0x846ca68bu;
        value ^= value >> 16;
        offsets[i] = static_cast<float>(value >> 8) * (2.0f / 16777216.0f) - 1.0f;
    }
    offsets[0] = previousX * (previous < 0 ? 0.0f : offsets[0]);
    offsets[1] = previousY * (previous < 0 ? 0.0f : offsets[1]);
    offsets[2] = currentX * (current < 0 ? 0.0f : offsets[2]);
    offsets[3] = currentY * (current < 0 ? 0.0f : offsets[3]);
#endif
    particle.mPosition.x -= offsets[0];
    particle.mPosition.y -= offsets[1];
    particle.mPosition.x += offsets[2];
    particle.mPosition.y += offsets[3];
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
int GeneratedDefinitions::ActiveParticleCount = 0;
std::atomic<bool> gParticleAllDefinitionDataLoaded{false};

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
	if (GeneratedDefinitions::ActiveParticleCount)
		return;
	if (theParticleParamArray != gLawnParticleArray ||
		theParticleParamArraySize != (int)ParticleEffect::NUM_PARTICLES)
		throw std::invalid_argument("invalid static particle catalog");
	gParticleAllDefinitionDataLoaded.store(false,std::memory_order_release);
	GeneratedDefinitions::ActiveParticleCount = theParticleParamArraySize;

	try
	{
	GeneratedDefinitions::LoadParticleImages();
	if (App::sessionOpen)
		App::completedLoadingThreadTasks += 6 * theParticleParamArraySize;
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
	GeneratedDefinitions::ActiveParticleCount = 0;
}

ParticleClusterID TodParticleCluster::ID() const
{
    return static_cast<ParticleClusterID>(mSlot);
}

TodParticleEmitter& TodParticleCluster::EmitterIterator::operator*() const
{
    return pool[slot];
}

void TodParticleCluster::EmitterIterator::operator++()
{
    slot = pool[slot].mNextEmitter;
}

bool TodParticleCluster::EmitterIterator::operator!=(const EmitterIterator& other) const
{
    return slot != other.slot;
}

TodParticleCluster::EmitterIterator TodParticleCluster::EmitterRange::begin() const
{
    return {pool, head};
}

TodParticleCluster::EmitterIterator TodParticleCluster::EmitterRange::end() const
{
    return {pool, NO_PARTICLE_SLOT};
}

TodParticleCluster::EmitterRange TodParticleCluster::Emitters() const
{
    return {mParticleHolder->mEmitters, mFirstEmitter};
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

void TodParticleCluster::ReturnToScene()
{
	mIsAttachment = false;
	mDrawAsCutsceneParticle = false;
	mParticleHolder->RefreshBoardDrawSlot(*this);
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

//0x515E90 : (edx = theEffectType, *theDefinition, ecx = theRenderOrder, theY, theX, *this)
bool TodParticleCluster::Initialize(float theX, float theY, BoardDrawPlacement thePlacement, ParticleEffect theEffectType, std::int64_t nowNs, std::uint32_t theVariant)
{
	TOD_ASSERT(mParticleHolder);
	mEffectType = theEffectType;
    const auto* theDefinition = Definition();
	mVariant = theVariant;
	SetBoardDrawPlacement(thePlacement);
    mRandomState = static_cast<std::uint32_t>(Sexy::Rand(0x7fffffff));
    // Prepend in reverse so initialization, RNG and drawing follow authored order.
    auto& pool = mParticleHolder->mEmitters;
    for (int i = theDefinition->mEmitterDefCount - 1; i >= 0; --i)
    {
        const auto& def = theDefinition->mEmitterDefs[i];
        if (FloatTrackIsSet(def.mCrossFadeDuration))
            continue;
        if (mEmitterCount == MAX_EMITTERS_PER_CLUSTER)
            return false;
        const auto slot = pool.Alloc();
        pool[slot].mDefinitionIndex = static_cast<std::uint16_t>(i);
        pool[slot].mNextEmitter = mFirstEmitter;
        mFirstEmitter = slot;
        ++mEmitterCount;
    }
    std::uint8_t local = 0;
    for (auto slot = mFirstEmitter; slot != NO_PARTICLE_SLOT; slot = pool[slot].mNextEmitter)
    {
        auto& emitter = pool[slot];
        const auto index = emitter.mDefinitionIndex;
        emitter.mLocalSlot = local++;
        emitter.TodEmitterInitialize(theX, theY, this, nowNs, index, slot);
    }
    return true;
}

// Borrow all three columns for the lifetime of this slot.
ParticlePool::Row ParticlePool::GetRow(unsigned slot)
{
    auto& page = Storage(slot);
    const auto local = slot & LocalMask;
    auto& [particle, links] = page[local];
    return {particle, links, page.mInterpolation[local]};
}

ParticleInterpolation& ParticlePool::Interpolation(unsigned slot)
{
    return Storage(slot).mInterpolation[slot & LocalMask];
}

EmitterInterpolation& ParticleEmitterPool::Interpolation(unsigned slot)
{
    return Storage(slot).mInterpolation[slot & LocalMask];
}

ParticleInterpolation& TodParticle::Interpolation() const
{
    auto& holder = *mParticleEmitter->mParticleCluster->mParticleHolder;
    return holder.mParticles.Interpolation(holder.mParticles.IndexOf(this));
}

EmitterInterpolation& TodParticleEmitter::Interpolation() const
{
    auto& holder = *mParticleCluster->mParticleHolder;
    return holder.mEmitters.Interpolation(holder.mEmitters.IndexOf(this));
}

void TodParticleEmitter::RestoreInterpolation(std::span<const ParticleID> roster, unsigned emitterSlot)
{
	auto* const emitterDef = EmitterDefinition();
    auto state = mInterpolationSeed;
    auto& holder = *mParticleCluster->mParticleHolder;
    SampleInterpolation(holder.mEmitters.Interpolation(emitterSlot), mDefinitionIndex, emitterDef->mSystemFields.count, state);
    for (const auto id : roster)
    {
        auto* particle = mParticleCluster->mParticleHolder->FindParticle(id);
        // The saved shake seed follows fields, tracks, duration, speed and two offsets.
        state = particle->mRandomSeed;
        const int fields = emitterDef->mParticleFields.count;
        for (int j = 0; j < 2 * fields + NUM_PARTICLE_TRACKS + 5; ++j)
            state = (state - RandomIncrement) * InverseMultiplier;
        SampleInterpolation(holder.mParticles.Interpolation(id), mDefinitionIndex, fields, state);
    }
}

//0x515F70 : (*theEmitterDef, *theSystem, theY, theX, ecx = *this)
void TodParticleEmitter::TodEmitterInitialize(float theX, float theY, TodParticleCluster* theSystem, std::int64_t nowNs, int definitionIndex, unsigned slot)
{
	auto* catalog = theSystem->Definition();
	if (!catalog || definitionIndex < 0 || definitionIndex >= catalog->mEmitterDefCount)
		throw std::out_of_range("invalid emitter definition index");
	const auto* emitterDef = &catalog->mEmitterDefs[definitionIndex];
	mSpawnRemainder = 0;
	mParticlesSpawned = 0;
	mBirthTimeNs = nowNs;
	mColorOverride = Sexy::Color::White;
	mSystemCenter.x = theX;
	mSystemCenter.y = theY;
	mSystemPositionOriginX = mSystemPositionOriginY = 0;
	mSystemPositionBound = 1;
	mCrossFadeEmitterID = ParticleEmitterID::PARTICLEEMITTERID_NULL;
	mCrossFadeEndTimeNs = 0;
	mFrameOverride = -1;
	mParticleCluster = theSystem;
	mParticleFirst = NO_PARTICLE_SLOT;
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
	auto& pool = theSystem->mParticleHolder->mEmitters;
	if (slot == NO_PARTICLE_SLOT) slot = pool.IndexOf(this);
	mLifeFraction = 0.0;
	mInterpolationSeed = theSystem->mRandomState;
	SampleInterpolation(pool.Interpolation(slot), mDefinitionIndex, emitterDef->mSystemFields.count, theSystem->mRandomState);

	// Birth samples offsets and minimum-active births without advancing time.
	SampleSystemPosition(0.0, *emitterDef, slot);
	UpdateSpawning(0, nowNs, *emitterDef, slot);
}

void TodParticleCluster::StopEmitters()
{
    auto& pool = mParticleHolder->mEmitters;
    while (mFirstEmitter != NO_PARTICLE_SLOT)
    {
        const auto slot = mFirstEmitter;
        auto& emitter = pool[slot];
        mFirstEmitter = emitter.mNextEmitter;
        emitter.DeleteAll();
        pool.Free(slot);
    }
    mEmitterCount = 0;
#if defined(PVZ_GPU_VULKAN) || defined(PVZ_GPU_WEBGPU) || defined(PVZ_GPU_WEBGL) || defined(PVZ_GPU_OPENGL)
    if (mEffectType == ParticleEffect::PARTICLE_SEED_PACKET_PICKUP && mParticleHolder)
        mParticleHolder->mData->mAwardLightBuffer.reset();
#endif
}

struct TodParticleEmitter::ParticleStep
{
	std::int64_t previousAge;
	std::int64_t age;
	double previousFraction;
	double fraction;

	// Avoid a separate sampling call per run, including single-particle runs.
#ifdef _MSC_VER
	__forceinline
#endif
    static ParticleStep Sample(TodParticle& particle, bool loops,
        std::int64_t nowNs, std::int64_t previousAge)
    {
        const auto duration = particle.mParticleDurationNs;
        auto age = ReanimClock::Subtract(nowNs, particle.mBirthTimeNs);
        if (age >= duration && loops)
        {
            age %= duration;
            particle.mBirthTimeNs = ReanimClock::Subtract(nowNs, age);
        }
        // Evaluate both endpoints together. A negative age has a distinct sentinel.
        age = std::min(age, duration);
#if defined(_M_X64) || defined(__SSE2__)
        if (previousAge >= 0 && age >= 0)
        {
            const auto ages = _mm_setr_pd(double(std::min(previousAge, duration)), double(age));
            const auto fractions = _mm_div_pd(ages, _mm_set1_pd(double(std::max<std::int64_t>(1, duration))));
            double endpoints[2];
            _mm_storeu_pd(endpoints, fractions);
            return {previousAge, age, endpoints[0], endpoints[1]};
        }
#endif
        return {previousAge, age, LifeFraction(previousAge, duration), LifeFraction(age, duration)};
    }
};

namespace
{
template<class F>
void VisitParticles(const TodParticleEmitter& emitter, F visit)
{
    auto& pool = emitter.mParticleCluster->mParticleHolder->mParticles;
    for (auto slot = emitter.mParticleFirst; slot != NO_PARTICLE_SLOT; )
    {
        auto& [particle, links] = pool[slot];
        visit(particle, slot);
        slot = links.next;
    }
}
}

void TodParticleEmitter::PrependParticle(std::uint32_t slot, ParticleLinks& links)
{
    auto& pool = mParticleCluster->mParticleHolder->mParticles;
    links.next = mParticleFirst;
    if (mParticleFirst != NO_PARTICLE_SLOT)
        std::get<ParticleLinks>(pool[mParticleFirst]).previous = slot;
    mParticleFirst = slot;
    ++mParticleCount;
}

TodParticle* TodParticleEmitter::SpawnParticle(int index, int total, std::int64_t nowNs)
{
	return SpawnOne(index, total, nowNs, *EmitterDefinition(), mLifeFraction);
}

TodParticle* TodParticleEmitter::SpawnOne(int index, int total, std::int64_t nowNs,
	const TodEmitterDefinition& definition, double systemTime)
{
	auto& holder = *mParticleCluster->mParticleHolder;
	auto& data = *holder.mData;
	auto& pool = holder.mParticles;
    if (mParticleCount == MAX_PARTICLES_PER_EMITTER)
        return nullptr;
    const auto slot = pool.Alloc();
    const auto row = pool.GetRow(slot);
	try
	{
		InitializeParticle(row, index, total, nowNs, definition, systemTime);
	}
	catch (...)
	{
        pool.Free(slot);
        throw;
    }
    PrependParticle(slot, row.links);
    data.mPeakParticleSlots = std::max(data.mPeakParticleSlots, pool.Size());
	++mParticlesSpawned;
	++data.mLiveParticles;
	data.mPeakParticles = std::max(data.mPeakParticles, data.mLiveParticles);
	return &row.particle;
}

void TodParticleEmitter::InitializeParticle(const ParticlePool::Row& row, int theIndex, int theSpawnCount, std::int64_t nowNs,
	const TodEmitterDefinition& definition, double aSystemTime)
{
	auto* aParticle = &row.particle;
	aParticle->mParticleEmitter = this;
	auto& samples = row.samples;
	SampleInterpolation(samples, mDefinitionIndex, definition.mParticleFields.count, mParticleCluster->mRandomState);

	float aParticleDurationInterp = RandomFloat(1.0f);
	float aLaunchSpeedInterp = RandomFloat(1.0f);
	float aEmitterOffsetXInterp = RandomFloat(1.0f);
	float aEmitterOffsetYInterp = RandomFloat(1.0f);
	aParticle->mParticleDurationNs = Sexy::TicksToNs(FloatTrackEvaluate(definition.mParticleDuration, aSystemTime, aParticleDurationInterp));
	aParticle->mParticleDurationNs = std::max(ParticleSourceIntervalNs, aParticle->mParticleDurationNs);
	std::int64_t initialAgeNs = 0;
	aParticle->mRandomSeed = NextParticleRandom(mParticleCluster->mRandomState);
	if (TestBit(definition.mParticleFlags, (int)ParticleFlags::PARTICLE_RANDOM_START_TIME))
		initialAgeNs = static_cast<std::int64_t>(ReanimClock::MulDiv(
			NextParticleRandom(mParticleCluster->mRandomState), aParticle->mParticleDurationNs,
			UINT64_C(1) << 32));
	aParticle->mBirthTimeNs = ReanimClock::Subtract(nowNs, initialAgeNs);
	aParticle->mAnimationBirthTimeNs = nowNs;
	float aLaunchSpeed = FloatTrackEvaluate(definition.mLaunchSpeed, aSystemTime, aLaunchSpeedInterp) * 0.01f;
	float aLaunchAngleInterp = RandomFloat(1.0f);

	float aLaunchAngle;
	if (definition.mEmitterType == EmitterType::EMITTER_CIRCLE_PATH)
	{
		// 发射角度 = 根据路径定义计算的圆周上的基础角度 + 根据发射角度定义计算的额外偏移的角度
		aLaunchAngle = FloatTrackEvaluate(definition.mEmitterPath, aSystemTime, Interpolation().Weight(mDefinitionIndex, TRACK_EMITTER_PATH)) * 2 * PI;
		aLaunchAngle += DEG_TO_RAD(FloatTrackEvaluate(definition.mLaunchAngle, aSystemTime, aLaunchAngleInterp));
	}
	else if (definition.mEmitterType == EmitterType::EMITTER_CIRCLE_EVEN_SPACING)
		// 基础发射角度要使 theSpawnCount 个粒子平均布满圆周
		aLaunchAngle = 2 * PI * theIndex / theSpawnCount + DEG_TO_RAD(FloatTrackEvaluate(definition.mLaunchAngle, aSystemTime, aLaunchAngleInterp));
	else if (FloatTrackIsConstantZero(definition.mLaunchAngle))
		// 未定义的轨道，发射角度直接取 [0, 2π] 的随机值
		aLaunchAngle = RandomFloat((float)(2 * PI));
	else
		// 其他情况下，根据发射角度的定义值计算
		aLaunchAngle = DEG_TO_RAD(FloatTrackEvaluate(definition.mLaunchAngle, aSystemTime, aLaunchAngleInterp));

	float aPosX, aPosY;
	switch (definition.mEmitterType)
	{
	case EmitterType::EMITTER_CIRCLE:
	case EmitterType::EMITTER_CIRCLE_PATH:
	case EmitterType::EMITTER_CIRCLE_EVEN_SPACING: {
	    float aEmitterRadiusInterp = RandomFloat(1.0f);
	    float aRadius = FloatTrackEvaluate(definition.mEmitterRadius, aSystemTime, aEmitterRadiusInterp);
	    // ★ 以竖直向下的方向为 0 角度
	    aPosX = sin(aLaunchAngle) * aRadius;
	    aPosY = cos(aLaunchAngle) * aRadius;
	    break;
	}
	case EmitterType::EMITTER_BOX: {
	    float aEmitterBoxXInterp = RandomFloat(1.0f);
	    float aEmitterBoxYInterp = RandomFloat(1.0f);
	    aPosX = FloatTrackEvaluate(definition.mEmitterBoxX, aSystemTime, aEmitterBoxXInterp);
	    aPosY = FloatTrackEvaluate(definition.mEmitterBoxY, aSystemTime, aEmitterBoxYInterp);
	    break;
	}
	case EmitterType::EMITTER_BOX_PATH: {
	    float aEmitterPathPosition =
	        FloatTrackEvaluate(definition.mEmitterPath, aSystemTime, Interpolation().Weight(mDefinitionIndex, TRACK_EMITTER_PATH));
	    float aMinX = FloatTrackEvaluate(definition.mEmitterBoxX, aSystemTime, 0.0f);
	    float aMaxX = FloatTrackEvaluate(definition.mEmitterBoxX, aSystemTime, 1.0f);
	    float aMinY = FloatTrackEvaluate(definition.mEmitterBoxY, aSystemTime, 0.0f);
	    float aMaxY = FloatTrackEvaluate(definition.mEmitterBoxY, aSystemTime, 1.0f);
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
	float aSkewX = FloatTrackEvaluate(definition.mEmitterSkewX, aSystemTime, aEmitterSkewXInterp);
	float aSkewY = FloatTrackEvaluate(definition.mEmitterSkewY, aSystemTime, aEmitterSkewYInterp);
	aParticle->mPosition.x = mSystemCenter.x + aPosX + aPosY * aSkewX;  // 横向（左右）倾斜的幅度受纵坐标影响
	aParticle->mPosition.y = mSystemCenter.y + aPosY + aPosX * aSkewY;  // 纵向（上下）倾斜的幅度受横坐标影响
	aParticle->mVelocity.x = sin(aLaunchAngle) * aLaunchSpeed;
	aParticle->mVelocity.y = cos(aLaunchAngle) * aLaunchSpeed;
	aParticle->mPosition.x += FloatTrackEvaluate(definition.mEmitterOffsetX, aSystemTime, aEmitterOffsetXInterp);  // 横坐标加上横向偏移值
	aParticle->mPosition.y += FloatTrackEvaluate(definition.mEmitterOffsetY, aSystemTime, aEmitterOffsetYInterp);  // 纵坐标加上纵向偏移值
	
	aParticle->mAnimationSampleIntegral = 0;
	if (definition.mAnimated || FloatTrackIsSet(definition.mAnimationRate))
		aParticle->mImageFrame = 0;  // 如果定义了粒子动态或动画速率，则粒子的当前帧将在后续根据粒子时间值或动画循环率实时计算，此处先初始化为 0
	else
		aParticle->mImageFrame = RandomInt(definition.mImageFrames);  // 对于帧固定的粒子，在贴图的所有帧中随机取得一帧，后续一般不再变化

	if (TestBit(definition.mParticleFlags, (int)ParticleFlags::PARTICLE_RANDOM_LAUNCH_SPIN))
		aParticle->mSpinPosition = RandomFloat((float)(2 * PI));  // 在 [0, 2π] 之间随机取得一个初始旋转角度
	else if (TestBit(definition.mParticleFlags, (int)ParticleFlags::PARTICLE_ALIGN_LAUNCH_SPIN))
		aParticle->mSpinPosition = aLaunchAngle;  // 粒子旋转角度对齐发射角度
	else
		aParticle->mSpinPosition = 0.0f;  // 默认无初始旋转
	aParticle->mSpinVelocity = 0.0f;
	aParticle->mCrossFadeDurationNs = 0;

	// Position, shake and velocity limits can affect a particle even at age zero.
	// Leave time integration to the first nonzero update.
	const double life = LifeFraction(initialAgeNs, aParticle->mParticleDurationNs);
	aParticle->mLifeFraction = life;
	const ParticleStep initial{-1, initialAgeNs, -1.0, life};
	for (int i = 0; i < definition.mParticleFields.count; ++i)
	{
		auto& field = definition.mParticleFields.Fields[i];
		const auto type = field.mFieldType;
		// At rest the original field operations also determine the sign of zero velocity.
		if (aLaunchSpeed == 0.0f || type == FIELD_POSITION || type == FIELD_SHAKE || type == FIELD_MAX_VELOCITY)
			ApplyParticleField(aParticle, samples, definition, field, i, 0, initial);
	}
	const double angle = FloatTrackEvaluate(definition.mParticleSpinAngle, life,
		samples.Weight(mDefinitionIndex, TRACK_PARTICLE_SPIN_ANGLE));
	aParticle->mSpinPosition += static_cast<float>(DEG_TO_RAD(angle));
}

namespace
{
// Movement integrator shared by birth and subsequent updates.
template<class Step>
MOTION_INLINE void IntegrateParticleField(TodParticle* theParticle, const ParticleInterpolation& samples,
    const TodEmitterDefinition& definition, const SexyVector2& center, std::uint64_t deltaNs,
    const Step& step, ParticleFieldType kind, float x, float y, float aLastX, float aLastY)
{
	switch (kind)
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
	    float aDiffX = x - (theParticle->mPosition.x - center.x);
	    float aDiffY = y - (theParticle->mPosition.y - center.y);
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
	    theParticle->mPosition.x += x - aLastX;
	    theParticle->mPosition.y += y - aLastY;
	    break;
	}
	case ParticleFieldType::FIELD_GROUND_CONSTRAINT: {
	    if (deltaNs > 0 && theParticle->mPosition.y > center.y + y)
	    {
	        theParticle->mPosition.y = center.y + y; // 将坐标重置至地面
	        float aCollisionReflect =
	            FloatTrackEvaluate(definition.mCollisionReflect, step.fraction,
	                               samples.Weight(theParticle->mParticleEmitter->mDefinitionIndex, TRACK_PARTICLE_COLLISION_REFLECT));
	        float aCollisionSpin = FloatTrackEvaluate(definition.mCollisionSpin, step.fraction,
	                                                  samples.Weight(theParticle->mParticleEmitter->mDefinitionIndex, TRACK_PARTICLE_COLLISION_SPIN)) /
	                               1000.0f;
	        theParticle->mSpinVelocity = theParticle->mVelocity.y * aCollisionSpin;
	        theParticle->mVelocity.x *= aCollisionReflect;
	        theParticle->mVelocity.y *= -aCollisionReflect;
	    }
	    break;
	}
	case ParticleFieldType::FIELD_SHAKE: {
	    // 震动
	    // 先恢复上一次震动效果的影响
	    ApplyShakeSamples(*theParticle, step.previousAge, step.age, aLastX, aLastY, x, y);
	    break;
	}
    case ParticleFieldType::FIELD_CIRCLE:
    case ParticleFieldType::FIELD_AWAY:
    {
        const auto offset = theParticle->mPosition - center;
        const float radius = offset.Magnitude();
        auto motion = kind == FIELD_CIRCLE ? offset.Perp() : offset;
        if (radius != 0.0f)
            motion = motion / radius;
        motion *= static_cast<float>(0.01 * (x + radius * y) * static_cast<double>(deltaNs) / ParticleSourceIntervalNs);
        theParticle->mPosition += motion;
        break;
    }
	default:
	    TOD_ASSERT(false);
	    break;
	}

}
}

//0x516820
#ifdef _MSC_VER
__forceinline
#endif
void TodParticleEmitter::ApplyParticleField(TodParticle* theParticle, const ParticleInterpolation& samples,
    const TodEmitterDefinition& definition, const ParticleField& field, int index,
    std::uint64_t deltaNs, const ParticleStep& step)
{
    TOD_ASSERT(index < MAX_PARTICLE_FIELDS);
    const float weightX = samples.Weight(mDefinitionIndex, NUM_PARTICLE_TRACKS + 2 * index);
    const float weightY = samples.Weight(mDefinitionIndex, NUM_PARTICLE_TRACKS + 2 * index + 1);
    const float x = FloatTrackEvaluate(field.mX, step.fraction, weightX);
    const float y = FloatTrackEvaluate(field.mY, step.fraction, weightY);
    float beforeX = 0.0f, beforeY = 0.0f;
    if (field.mFieldType == FIELD_POSITION || field.mFieldType == FIELD_SHAKE)
    {
        beforeX = FloatTrackEvaluateFromLastTime(field.mX, step.previousFraction, weightX);
        beforeY = FloatTrackEvaluateFromLastTime(field.mY, step.previousFraction, weightY);
    }
    IntegrateParticleField(theParticle, samples, definition, mSystemCenter, deltaNs, step,
                           field.mFieldType, x, y, beforeX, beforeY);
}

//0x516D70
void TodParticleEmitter::SampleSystemPosition(double theTimeValue)
{
	SampleSystemPosition(theTimeValue, *EmitterDefinition(), mParticleCluster->mParticleHolder->mEmitters.IndexOf(this));
}

void TodParticleEmitter::SampleSystemPosition(double theTimeValue, const TodEmitterDefinition& definition, unsigned slot)
{
	// 原版增量（2026-10-27 恢复）：位置场曲线按当前时间采样，与上次采样
	// 求差加进系统中心（v2.0 UpdateSystemPositionField 语义）。绝对值+
	// 双精度锚点重建已退役；mSystemPositionOrigin* 转用作"上次采样值"
	//（字段沿用，存档布局不变），mSystemPositionBound 即"已取基线"标志。
	if (definition.mSystemFields.count == 0)
		return;
    const auto& samples = mParticleCluster->mParticleHolder->mEmitters.Interpolation(slot);
	double x = 0, y = 0;
	for (int i = 0; i < definition.mSystemFields.count; ++i)
	{
		TOD_ASSERT(i < MAX_PARTICLE_FIELDS);
		const auto& field = definition.mSystemFields.Fields[i];
		TOD_ASSERT(field.mFieldType == ParticleFieldType::FIELD_SYSTEM_POSITION);
		x += FloatTrackEvaluate(field.mX, theTimeValue, samples.Weight(mDefinitionIndex, NUM_SYSTEM_TRACKS + 2 * i));
		y += FloatTrackEvaluate(field.mY, theTimeValue, samples.Weight(mDefinitionIndex, NUM_SYSTEM_TRACKS + 2 * i + 1));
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


// The resource compiler resolves OnDuration to the first matching definition.
bool TodParticleEmitter::CrossFadeParticleToDef(TodParticle* theParticle, std::int64_t nowNs, int definitionIndex, unsigned source)
{
	if (definitionIndex < 0)
		return false;
	const auto* definition = mParticleCluster->Definition();
	if (!definition || definitionIndex >= definition->mEmitterDefCount)
		return false;
    const auto slot = mParticleCluster->AppendEmitter();
    if (slot == ParticleEmitterPool::InvalidID)
        return false;
    auto& emitter = mParticleCluster->mParticleHolder->mEmitters[slot];
    emitter.TodEmitterInitialize(mSystemCenter.x, mSystemCenter.y, mParticleCluster, nowNs, definitionIndex, slot);
    return CrossFadeParticle(theParticle, &emitter, nowNs, source);
}

namespace ParticleMotion
{
template<int Curve>
MOTION_INLINE float Evaluate(double t, float a, float b)
{
    if constexpr (Curve == 1)
    {
        // Match Curves::Linear, including clamping and double-precision interpolation.
        if (t <= 0.0)
            return a;
        if (t >= 1.0)
            return b;
        return static_cast<float>((double(b) - a) * t + a);
    }
    return TodEvaluateCurve(Curve, t, a, b);
}

template<unsigned Index>
MOTION_INLINE float Endpoint(float weight)
{
    constexpr auto& key = catalogNodes[Index];
    // A negative zero can have a distinct bit pattern at a segment boundary.
    if constexpr (key.mDistribution == 1 && key.mLow == key.mHigh &&
        std::bit_cast<std::uint32_t>(key.mLow) != 0x80000000u &&
        std::bit_cast<std::uint32_t>(key.mHigh) != 0x80000000u)
        return key.mLow;
    return Evaluate<key.mDistribution>(weight, key.mLow, key.mHigh);
}

// Use normal time and the existing random weight. No resampling table.
template<unsigned I, unsigned End>
MOTION_INLINE float Segment(double t, float weight)
{
    constexpr auto& a = catalogNodes[I];
    constexpr auto& b = catalogNodes[I + 1];
    if (t <= b.mTime)
    {
        constexpr auto span = b.mTime - a.mTime;
        const double u = span > 0.0 ? (t - a.mTime) / span : 1.0;
        return Evaluate<a.mCurveType>(u, Endpoint<I>(weight), Endpoint<I + 1>(weight));
    }
    if constexpr (I + 2 < End)
        return Segment<I + 1, End>(t, weight);
    return Endpoint<I + 1>(weight);
}

template<ParticleMotionCurve Curve>
MOTION_INLINE float Sample(const FloatParameterTrack& track, double t, float weight)
{
    if constexpr (Curve.count == 0)
        return 0.0f;
    else if constexpr (Curve.count == 1)
    {
        constexpr auto& key = catalogNodes[Curve.first];
        if constexpr (key.mLow == key.mHigh)
            return key.mLow;
        return Endpoint<Curve.first>(weight);
    }
    // Bound unrolling for custom catalogues with many keys.
    else if constexpr (Curve.count <= 4)
    {
        constexpr auto& first = catalogNodes[Curve.first];
        if constexpr (Curve.count == 2 && first.mTime == 0.0 && first.mCurveType == 1 &&
                      catalogNodes[Curve.first + 1].mTime == 1.0)
            return Evaluate<1>(t, Endpoint<Curve.first>(weight), Endpoint<Curve.first + 1>(weight));
        if (t < first.mTime)
            return Endpoint<Curve.first>(weight);
        return Segment<Curve.first, Curve.first + Curve.count>(t, weight);
    }
    else
        return FloatTrackEvaluate(track, t, weight);
}
}

// Shared for one emitter step. Do not retain these values across a spawn,
// a change of clock, or a different definition in the same cluster.
struct TodParticleEmitter::ParticleBatch
{
    TodParticleEmitter& emitter;
    const TodEmitterDefinition& definition;
    std::uint64_t deltaNs;
    std::int64_t nowNs;
    ParticlePool& pool = emitter.mParticleCluster->mParticleHolder->mParticles;
    float motionScale = static_cast<float>(static_cast<double>(deltaNs) / ParticleSourceIntervalNs);
    const bool loops = TestBit(definition.mParticleFlags, PARTICLE_PARTICLE_LOOPS);
    bool variableRate = FloatTrackIsSet(definition.mAnimationRate) &&
        !TodParticleConstantAnimationRate(definition.mAnimationRate);

#ifdef PVZ_PARTICLE_POOL_ONLY
    // The standalone physics fixture supplies synthetic forces and has no game catalog.
    void AdvanceFixture(TodParticle& particle, const ParticleStep& step, const ParticleInterpolation& samples) const
    {
        const auto fields = definition.mParticleFields;
        for (int i = 0; i < fields.count; ++i)
            emitter.ApplyParticleField(&particle, samples, definition, fields.Fields[i], i, deltaNs, step);
        const float speed = FloatTrackEvaluate(definition.mParticleSpinSpeed, step.fraction,
            samples.Weight(emitter.mDefinitionIndex, TRACK_PARTICLE_SPIN_SPEED)) * 0.01;
        const auto weight = samples.Weight(emitter.mDefinitionIndex, TRACK_PARTICLE_SPIN_ANGLE);
        Integrate(particle, speed, FloatTrackEvaluate(definition.mParticleSpinAngle, step.fraction, weight),
            FloatTrackEvaluateFromLastTime(definition.mParticleSpinAngle, step.previousFraction, weight));
    }
#else
    template<std::size_t Plan, std::size_t I>
    MOTION_INLINE void ApplyField(TodParticle& particle, const ParticleStep& step,
                                  const ParticleInterpolation& samples) const
    {
        constexpr auto field = ParticleMotion::motionPlans[Plan].fields[I];
        const auto& force = definition.mParticleFields.Fields[I];
        constexpr auto kind = static_cast<ParticleFieldType>(field.kind);
        const float weightX = samples.Weight(emitter.mDefinitionIndex, NUM_PARTICLE_TRACKS + 2 * I);
        const float weightY = samples.Weight(emitter.mDefinitionIndex, NUM_PARTICLE_TRACKS + 2 * I + 1);
        const float x = ParticleMotion::Sample<field.x>(force.mX, step.fraction, weightX);
        const float y = ParticleMotion::Sample<field.y>(force.mY, step.fraction, weightY);
        float beforeX = 0.0f, beforeY = 0.0f;
        if constexpr (kind == FIELD_POSITION || kind == FIELD_SHAKE)
        {
            if (step.previousFraction >= 0.0)
            {
                beforeX = ParticleMotion::Sample<field.x>(force.mX, step.previousFraction, weightX);
                beforeY = ParticleMotion::Sample<field.y>(force.mY, step.previousFraction, weightY);
            }
        }
        IntegrateParticleField(&particle, samples, definition, emitter.mSystemCenter, deltaNs,
                               step, kind, x, y, beforeX, beforeY);
    }

    template<std::size_t Plan, std::size_t... I>
    MOTION_INLINE void Move(TodParticle& particle, const ParticleStep& step,
                            const ParticleInterpolation& samples, std::index_sequence<I...>) const
    {
        (ApplyField<Plan, I>(particle, step, samples), ...);
        constexpr auto& plan = ParticleMotion::motionPlans[Plan];
        const float speed = ParticleMotion::Sample<plan.speed>(definition.mParticleSpinSpeed,
            step.fraction, samples.Weight(emitter.mDefinitionIndex, TRACK_PARTICLE_SPIN_SPEED)) * 0.01;
        const auto weight = samples.Weight(emitter.mDefinitionIndex, TRACK_PARTICLE_SPIN_ANGLE);
        const float angle = ParticleMotion::Sample<plan.angle>(definition.mParticleSpinAngle, step.fraction, weight);
        const float before = step.previousFraction < 0.0 ? 0.0f :
            ParticleMotion::Sample<plan.angle>(definition.mParticleSpinAngle, step.previousFraction, weight);
        Integrate(particle, speed, angle, before);
    }

    template<std::size_t Plan>
    static void Run(const ParticleBatch& batch, TodParticle& particle, const ParticleStep& step,
                    const ParticleInterpolation& samples)
    {
        batch.Move<Plan>(particle, step, samples,
            std::make_index_sequence<ParticleMotion::motionPlans[Plan].count>{});
    }

    using Motion = void (*)(const ParticleBatch&, TodParticle&, const ParticleStep&, const ParticleInterpolation&);
    template<std::size_t... I>
    static Motion Resolve(unsigned emitterIndex, std::index_sequence<I...>)
    {
        // Multiple emitters with the same plan point at the same specialization.
        static constexpr Motion programs[] = {Run<ParticleMotion::motionIndex[I]>...};
        return programs[emitterIndex];
    }

    // Resolve once for the whole emitter chain. The loader validates the plan against the catalog.
    const Motion motion = Resolve(emitter.mDefinitionIndex,
        std::make_index_sequence<std::size(ParticleMotion::motionIndex)>{});
#endif
    MOTION_INLINE void Integrate(TodParticle& particle, float speed, float angle, float previousAngle) const
    {
        particle.mPosition += particle.mVelocity * motionScale;
        particle.mSpinPosition += static_cast<float>(DEG_TO_RAD(speed * static_cast<double>(deltaNs) /
            ParticleSourceIntervalNs + angle - previousAngle) +
            particle.mSpinVelocity * static_cast<double>(deltaNs) / ParticleSourceIntervalNs);
    }

    // Keep the per-particle call inside the emitter loop under MSVC, as for field evaluation.
#ifdef _MSC_VER
    __forceinline
#endif
    bool Advance(const ParticlePool::Row& row, unsigned slot, std::int64_t previousAge) const
    {
        auto& particle = row.particle;
        const auto step = ParticleStep::Sample(particle, loops, nowNs, previousAge);
        // Publish the final sample before a duration callback can start a fade.
        particle.mLifeFraction = step.fraction;
        if (step.age >= particle.mParticleDurationNs && particle.mCrossFadeDurationNs <= 0 &&
            !emitter.CrossFadeParticleToDef(&particle, nowNs, definition.mOnDurationEmitterIndex, slot))
            return false;

        const auto& samples = row.samples;
#ifdef PVZ_PARTICLE_POOL_ONLY
        AdvanceFixture(particle, step, samples);
#else
        motion(*this, particle, step, samples);
#endif

        if (variableRate)
        {
            const auto increment = SampleClockIncrement(FloatTrackEvaluate(definition.mAnimationRate,
                step.fraction, samples.Weight(emitter.mDefinitionIndex, TRACK_PARTICLE_ANIMATION_RATE)), deltaNs) % ParticleCycle;
            particle.mAnimationSampleIntegral = (particle.mAnimationSampleIntegral + increment) % ParticleCycle;
            if (particle.mAnimationSampleIntegral < 0)
                particle.mAnimationSampleIntegral += ParticleCycle;
        }
        return true;
    }

    void Update(std::int64_t previousNowNs) const
    {
        auto slot = emitter.mParticleFirst;
        while (slot != NO_PARTICLE_SLOT)
        {
            const auto row = pool.GetRow(slot);
            auto& particle = row.particle;
            if (row.links.fadeSource == NO_PARTICLE_SLOT || particle.mAnimationBirthTimeNs != nowNs)
            {
                const auto age = ParticleLifeAgeAt(previousNowNs, particle.mBirthTimeNs, particle.mParticleDurationNs);
                if (!Advance(row, slot, age))
                {
                    // A fade chain can also free the next particle in this emitter.
                    slot = emitter.DeleteLinkedParticle(slot);
                    continue;
                }
            }
            slot = row.links.next;
        }
    }
};

#undef MOTION_INLINE

//0x516F00
bool TodParticleEmitter::UpdateParticle(TodParticle* theParticle, std::uint64_t deltaNs, std::int64_t nowNs)
{
	return UpdateParticle(theParticle, deltaNs, nowNs, ParticleLifeAgeAt(ReanimClock::Subtract(nowNs, static_cast<std::int64_t>(deltaNs)), theParticle->mBirthTimeNs, theParticle->mParticleDurationNs));
}

bool TodParticleEmitter::UpdateParticle(TodParticle* theParticle, std::uint64_t deltaNs, std::int64_t nowNs, std::int64_t previousAgeNs)
{
	if (deltaNs > INT64_MAX) throw std::overflow_error("particle lifetime interval exceeds clock range");
	const ParticleBatch batch{*this, *EmitterDefinition(), deltaNs, nowNs};
	const auto slot = batch.pool.IndexOf(theParticle);
	return slot != ParticlePool::InvalidID && batch.Advance(batch.pool.GetRow(slot), slot, previousAgeNs);
}

//0x517160
void TodParticleEmitter::UpdateSpawning(std::uint64_t deltaNs, std::int64_t nowNs)
{
	UpdateSpawning(deltaNs, nowNs, *EmitterDefinition(), mParticleCluster->mParticleHolder->mEmitters.IndexOf(this));
}

void TodParticleEmitter::UpdateSpawning(std::uint64_t deltaNs, std::int64_t nowNs,
    const TodEmitterDefinition& definition, unsigned emitterSlot)
{
	unsigned slot = emitterSlot;
	TodParticleEmitter* aCrossFadeEmitter = mCrossFadeEmitterID ? mParticleCluster->FindEmitter(int(mCrossFadeEmitterID) - 1, &slot) : nullptr;
	// A fade uses the target's spawn policy, but births still belong to this emitter.
	const auto& spawnDef = aCrossFadeEmitter ? *aCrossFadeEmitter->EmitterDefinition() : definition;
	auto& aHolder = *mParticleCluster->mParticleHolder;
	const double aSystemTime = aCrossFadeEmitter ? aCrossFadeEmitter->mLifeFraction : mLifeFraction;
	const auto spawnIndex = aCrossFadeEmitter ? aCrossFadeEmitter->mDefinitionIndex : mDefinitionIndex;
	const auto systemEvaluate = [spawnIndex, &systemSamples = aHolder.mEmitters.Interpolation(slot), aSystemTime](const FloatParameterTrack& track, ParticleClusterTracks index) {
		return FloatTrackEvaluate(track, aSystemTime, systemSamples.Weight(spawnIndex, index));
	};
	const auto rate = systemEvaluate(
		spawnDef.mSpawnRate, ParticleClusterTracks::TRACK_SPAWN_RATE);
	// 发射计数累加制（2026-10-27 恢复）：当前速率采样 × 本步时长，定点
	// 余数累加（mSpawnRemainder 即"上次发射以来的相位"）。恒定速率的
	// 解析积分（ConstantRateIntegral 对 elapsed 求曲线原函数）已移除。
	const auto increment = SampleClockIncrement(rate, deltaNs);
	const auto whole = increment / ParticleCycle;
	const auto fraction = increment % ParticleCycle;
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
	const int scheduled = aSpawnCount;

	int aSpawnMinActive = (int)systemEvaluate(spawnDef.mSpawnMinActive, ParticleClusterTracks::TRACK_SPAWN_MIN_ACTIVE);
	if (aSpawnMinActive >= 0 && aSpawnCount < aSpawnMinActive - ParticleRosterCount())
		aSpawnCount = aSpawnMinActive - ParticleRosterCount();  // 至少确保将粒子数量增加至 aSpawnMinActive 个
	int aSpawnMaxActive = (int)systemEvaluate(spawnDef.mSpawnMaxActive, ParticleClusterTracks::TRACK_SPAWN_MAX_ACTIVE);
	if (aSpawnMaxActive >= 0 && aSpawnCount > aSpawnMaxActive - ParticleRosterCount())
		aSpawnCount = aSpawnMaxActive - ParticleRosterCount();  // 至多保证粒子数量不会超过 aSpawnMaxActive 个
	if (FloatTrackIsSet(spawnDef.mSpawnMaxLaunched))
	{
		int aSpawnMaxLaunched = systemEvaluate(spawnDef.mSpawnMaxLaunched, ParticleClusterTracks::TRACK_SPAWN_MAX_LAUNCHED);
		if (aSpawnCount > aSpawnMaxLaunched - mParticlesSpawned)
			aSpawnCount = aSpawnMaxLaunched - mParticlesSpawned;  // 确保发射数量不超过发射器总共能发射的最大数量
	}

	if (aSpawnCount <= 0)
		return;
	// The block bounds simultaneous survivors. A long step may also contain
	// expired births that consume RNG and immediately return their slots.
	const auto available = MAX_PARTICLES_PER_EMITTER - mParticleCount;
	const unsigned countToSpawn = std::min(static_cast<unsigned>(aSpawnCount), available);
	// Each whole cycle crossed inside this step has its own birth time. When
	// capacity clips a burst, keep the most recent admitted rate births.
	const unsigned timed = std::min(countToSpawn, static_cast<unsigned>(scheduled));
	const auto lastCrossing = std::min(scheduled, aSpawnCount);
	for (unsigned i = 0; i < countToSpawn; ++i)
	{
		std::uint64_t ageNs = 0;
		if (i < timed)
		{
			// Floor elapsed time so a fractional crossing is born on the first
			// integer nanosecond at or after it. Never round the period itself.
			const auto phase = (count - lastCrossing + timed - 1 - i) * ParticleCycle + mSpawnRemainder;
			ageNs = ReanimClock::MulDiv(phase, deltaNs, increment);
		}
		const auto birthNs = ReanimClock::Subtract(nowNs, static_cast<std::int64_t>(ageNs));
		TodParticle* aParticle = SpawnOne(i, aSpawnCount, birthNs, definition, mLifeFraction);
		if (!aParticle)
			break;
        // SpawnOne prepends the birth. Save its slot before any duration callback.
        const unsigned born = mParticleFirst;
        if (ageNs && !ParticleBatch{*this, definition, ageNs, nowNs}.Advance(aHolder.mParticles.GetRow(born), born, 0))
        {
            DeleteLinkedParticle(born);
			continue;
		}
		if (aCrossFadeEmitter)
			CrossFadeParticle(aParticle, aCrossFadeEmitter, nowNs, born);
	}
}

//0x5172C0
void TodParticleEmitter::DeleteNonCrossFading()
{
    auto& pool = mParticleCluster->mParticleHolder->mParticles;
    auto slot = mParticleFirst;
    while (slot != NO_PARTICLE_SLOT)
    {
        const auto& [particle, links] = pool[slot];
        slot = particle.mCrossFadeDurationNs == 0 ? DeleteLinkedParticle(slot) : links.next;
    }
}

void TodParticleEmitter::DeleteAll()
{
    while (mParticleFirst != NO_PARTICLE_SLOT)
        DeleteLinkedParticle(mParticleFirst);
}

//0x517370
// GOTY @Patoke: 0x521A20
// Clock ownership stays outside the system. New emitters/particles born
// after the previous sample must not inherit the earlier part of the interval.
void TodParticleCluster::RebaseClock(std::int64_t previousNowNs, std::int64_t nowNs)
{
    for (auto& emitter : Emitters())
    {
        const auto shift = ReanimClock::Subtract(nowNs, std::max(previousNowNs, emitter.mBirthTimeNs));
        emitter.mBirthTimeNs = ReanimClock::Add(emitter.mBirthTimeNs, shift);
        if (emitter.mCrossFadeEndTimeNs != 0)
            emitter.mCrossFadeEndTimeNs = ReanimClock::Add(emitter.mCrossFadeEndTimeNs, shift);
        VisitParticles(emitter, [&](TodParticle& particle, unsigned) {
            const auto shift = ReanimClock::Subtract(nowNs,
                std::max(previousNowNs, particle.mAnimationBirthTimeNs));
            particle.mBirthTimeNs = ReanimClock::Add(particle.mBirthTimeNs, shift);
            particle.mAnimationBirthTimeNs = ReanimClock::Add(particle.mAnimationBirthTimeNs, shift);
        });
    }
}

bool TodParticleCluster::Update(std::uint64_t deltaNs, std::int64_t nowNs, std::int64_t previousNowNs)
{
    if (deltaNs > INT64_MAX) throw std::overflow_error("particle update exceeds clock range");
    if (mDontUpdate || deltaNs == 0)
    {
        if (nowNs != previousNowNs) RebaseClock(previousNowNs, nowNs);
        return false;
    }
    auto& pool = mParticleHolder->mEmitters;
    // 1073 (0x521A20) advances each emitter before visiting its successor.
    // A fade reads the target's last published fraction, even across a loop.
    auto* link = &mFirstEmitter;
    auto slot = mFirstEmitter;
    while (slot != NO_PARTICLE_SLOT)
    {
        auto& emitter = pool[slot];
        const auto next = emitter.mNextEmitter; // OnDuration may append at the tail.
        const auto start = std::max(previousNowNs, emitter.mBirthTimeNs);
        const auto emitterDelta = std::min<std::uint64_t>(deltaNs,
            std::max<std::int64_t>(0, ReanimClock::Subtract(nowNs, start)));
        if (emitter.UpdatePending(slot, emitterDelta, nowNs, start))
        {
            *link = emitter.mNextEmitter;
            --mEmitterCount;
            pool.Free(slot);
        }
        else
            link = &emitter.mNextEmitter;
        slot = next;
    }
    return mFirstEmitter == NO_PARTICLE_SLOT;
}

//0x5173E0
bool TodParticleEmitter::CrossFadeParticle(TodParticle* theParticle, TodParticleEmitter* theToEmitter, std::int64_t nowNs, unsigned source)
{
	const auto& aHolder = *mParticleCluster->mParticleHolder;
	if (theParticle->mCrossFadeDurationNs > 0)  // 粒子已处于交叉混合的过程中
	{
		TodTrace("We don't support cross fading more than one at a time\n");
		return false;
	}
	const auto& targetDef = *theToEmitter->EmitterDefinition();
	if (!FloatTrackIsSet(targetDef.mCrossFadeDuration))  // 目标发射器未设定交叉混合时长轨道
	{
		TodTrace("Can't cross fade to emitter that doesn't have CrossFadeDuration");
		return false;
	}
    if (theToEmitter == this || theToEmitter->mParticleCluster != mParticleCluster || theParticle->mParticleEmitter != this)
        return false;
    auto& pool = aHolder.mParticles;
    if (source == NO_PARTICLE_SLOT) source = pool.IndexOf(theParticle);
    if (source == ParticlePool::InvalidID) return false;

	TodParticle* aToParticle = theToEmitter->SpawnParticle(0, 1, nowNs);
	if (aToParticle == nullptr)
		return false;
	if (mCrossFadeEndTimeNs > nowNs)  // Existing fade uses its remaining duration.
		theParticle->mCrossFadeDurationNs = std::max<std::int64_t>(0, ReanimClock::Subtract(mCrossFadeEndTimeNs, nowNs));  // 源粒子的交叉混合的时长即为源发射器交叉混合的剩余时长
	else
	{
		float aCrossFadeDurationInterp = RandomFloat(1.0f);
		theParticle->mCrossFadeDurationNs = Sexy::TicksToNs(FloatTrackEvaluate(targetDef.mCrossFadeDuration,
			mLifeFraction, aCrossFadeDurationInterp));
		theParticle->mCrossFadeDurationNs = std::max(ParticleSourceIntervalNs, theParticle->mCrossFadeDurationNs);
	}
	if (!FloatTrackIsSet(targetDef.mParticleDuration))  // 如果目标发射器未定义粒子持续时间
	{
		aToParticle->mParticleDurationNs = theParticle->mCrossFadeDurationNs;  // 目标粒子的持续时间等于交叉混合的时间
		RefreshParticleLifeFraction(*aToParticle, nowNs);
	}
    const auto target = theToEmitter->mParticleFirst;
    std::get<ParticleLinks>(pool[source]).fadeTarget = target;
    std::get<ParticleLinks>(pool[target]).fadeSource = source;
	return true;
}

//0x517490
void TodParticleEmitter::DeleteParticle(TodParticle* particle)
{
    if (!particle || particle->mParticleEmitter != this) return;
    const auto slot = mParticleCluster->mParticleHolder->mParticles.IndexOf(particle);
    if (slot != ParticlePool::InvalidID)
        DeleteLinkedParticle(slot);
}

// A target owns its fading source. Removing a source independently only
// disconnects its target. A fade chain may lead back into this emitter.
std::uint32_t TodParticleEmitter::DeleteLinkedParticle(std::uint32_t slot)
{
    auto& holder = *mParticleCluster->mParticleHolder;
    auto& pool = holder.mParticles;
    auto resume = slot;
    while (slot != NO_PARTICLE_SLOT)
    {
        auto& [particle, links] = pool[slot];
        auto& emitter = *particle.mParticleEmitter;
        if (slot == resume)
            resume = links.next;
        if (links.previous == NO_PARTICLE_SLOT)
            emitter.mParticleFirst = links.next;
        else
            std::get<ParticleLinks>(pool[links.previous]).next = links.next;
        if (links.next != NO_PARTICLE_SLOT)
            std::get<ParticleLinks>(pool[links.next]).previous = links.previous;

        if (links.fadeTarget != NO_PARTICLE_SLOT)
            std::get<ParticleLinks>(pool[links.fadeTarget]).fadeSource = NO_PARTICLE_SLOT;
        const auto source = links.fadeSource;
        if (source != NO_PARTICLE_SLOT)
            std::get<ParticleLinks>(pool[source]).fadeTarget = NO_PARTICLE_SLOT;

        --emitter.mParticleCount;
        --holder.mData->mLiveParticles;
        pool.Free(slot);
        slot = source;
    }
    return resume;
}

//0x517550
bool TodParticleEmitter::UpdatePending(unsigned emitterSlot, std::uint64_t deltaNs, std::int64_t nowNs, std::int64_t previousNowNs)
{
	auto ageNs = ReanimClock::Subtract(nowNs, mBirthTimeNs);
	if (deltaNs == 0)
	{
		mLifeFraction = LifeFraction(ageNs, mSystemDurationNs);
		return false;
	}
	if (deltaNs > INT64_MAX)
		throw std::overflow_error("particle emitter lifetime exceeds clock range");

	const auto& definition = *EmitterDefinition();
	const bool loops = TestBit(definition.mParticleFlags, PARTICLE_CLUSTER_LOOPS);
	const bool crossFading = mCrossFadeEmitterID != ParticleEmitterID::PARTICLEEMITTERID_NULL;
	auto spawnDelta = deltaNs;
	if (!loops)
	{
		const auto previousAgeNs = ParticleLifeAgeAt(previousNowNs, mBirthTimeNs, mSystemDurationNs);
		spawnDelta = std::min<std::uint64_t>(deltaNs,
			previousAgeNs >= mSystemDurationNs ? 0 : ReanimClock::Subtract(mSystemDurationNs, previousAgeNs));
	}
	if (crossFading)
		spawnDelta = std::min<std::uint64_t>(spawnDelta,
			std::max<std::int64_t>(0, ReanimClock::Subtract(mCrossFadeEndTimeNs, previousNowNs)));
	bool aDie = false;
	if (ageNs >= mSystemDurationNs)  // 发射器的生命周期结束时
	{
		if (loops)
		{
			ageNs %= mSystemDurationNs;
			mBirthTimeNs = ReanimClock::Subtract(nowNs, ageNs);
		}
		else
			aDie = true;
	}

	mLifeFraction = LifeFraction(ageNs, mSystemDurationNs);
	if (mCrossFadeEndTimeNs != 0 && nowNs >= mCrossFadeEndTimeNs)
		aDie = true;
	if (crossFading)
	{
		TodParticleEmitter* aCrossFadeEmitter = mParticleCluster->FindEmitter(int(mCrossFadeEmitterID) - 1);
		if (nowNs >= mCrossFadeEndTimeNs || aCrossFadeEmitter == nullptr)
			aDie = true;
	}

	if (definition.mSystemFields.count)
		SampleSystemPosition(mLifeFraction, definition, emitterSlot);
	if (mParticleFirst != NO_PARTICLE_SLOT)
		ParticleBatch{*this, definition, deltaNs, nowNs}.Update(previousNowNs);
	// 到期后普通新粒子会在下方立即清除。交叉淡出的最后一段仍可能给目标发射器生成粒子。
	if (spawnDelta != 0 && (!aDie || crossFading))
		UpdateSpawning(spawnDelta, nowNs, definition, emitterSlot);

	if (!aDie)
		return false;
	DeleteNonCrossFading();
	return mParticleCount == 0;
}

//0x518210
// 粒子轨道求值、三角函数和插值全部在 CPU 完成；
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

// 同一发射器各批粒子共用当前寿命比例和系统轨道随机样本。
struct EmitterColors
{
	float red, green, blue, alpha, brightness;
};

EmitterColors SampleEmitterColors(const TodParticleEmitter& emitter, const TodEmitterDefinition& def,
    const EmitterInterpolation& samples)
{
	const float time = emitter.mSystemDurationNs > 0 ? static_cast<float>(emitter.mLifeFraction) : 0.0f;
	return {
		FloatTrackEvaluate(def.mSystemRed, time, samples.Weight(emitter.mDefinitionIndex, TRACK_SYSTEM_RED)),
		FloatTrackEvaluate(def.mSystemGreen, time, samples.Weight(emitter.mDefinitionIndex, TRACK_SYSTEM_GREEN)),
		FloatTrackEvaluate(def.mSystemBlue, time, samples.Weight(emitter.mDefinitionIndex, TRACK_SYSTEM_BLUE)),
		FloatTrackEvaluate(def.mSystemAlpha, time, samples.Weight(emitter.mDefinitionIndex, TRACK_SYSTEM_ALPHA)),
		FloatTrackEvaluate(def.mSystemBrightness, time, samples.Weight(emitter.mDefinitionIndex, TRACK_SYSTEM_BRIGHTNESS))
	};
}

void SetChannelFlags(const TodParticleEmitter* aEmitter, const TodEmitterDefinition* aDef,
	ParticleRenderParams* theParams)
{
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
}

bool EvaluateParticleParams(const ParticlePool::Row& row, ParticleRenderParams* theParams, int theDepth,
	std::int64_t nowNs, const TodEmitterDefinition* aDef, const EmitterColors* sharedColors)
{
	const auto* theParticle = &row.particle;
	TodParticleEmitter* aEmitter = theParticle->mParticleEmitter;

	// 无渲染轨且覆写全默认时，直接使用标准渲染参数。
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

	// 普通批量绘制只消费数值。交叉混合和单独查询还需要区分哪些通道有定义。
    const auto source = row.links.fadeSource;
    if (!sharedColors || source != NO_PARTICLE_SLOT)
        SetChannelFlags(aEmitter, aDef, theParams);

	const auto colors = sharedColors ? *sharedColors : SampleEmitterColors(*aEmitter, *aDef, aEmitter->Interpolation());
	const float aParticleTime = theParticle->mParticleDurationNs > 0 ? static_cast<float>(theParticle->mLifeFraction) : 0.0f;
	const auto particleEvaluate = [aEmitter, &samples = row.samples, aParticleTime](const FloatParameterTrack& track,
		ParticleTracks index) {
		return FloatTrackEvaluate(track, aParticleTime, samples.Weight(aEmitter->mDefinitionIndex, index));
	};

	// 实际颜色 = 粒子颜色 * 系统颜色 * 覆写颜色 * 亮度
	const float aBrightness = particleEvaluate(aDef->mParticleBrightness, ParticleTracks::TRACK_PARTICLE_BRIGHTNESS) * colors.brightness;
	theParams->mRed = particleEvaluate(aDef->mParticleRed, ParticleTracks::TRACK_PARTICLE_RED) *
		colors.red * aEmitter->mColorOverride.mRed * aBrightness;
	theParams->mGreen = particleEvaluate(aDef->mParticleGreen, ParticleTracks::TRACK_PARTICLE_GREEN) *
		colors.green * aEmitter->mColorOverride.mGreen * aBrightness;
	theParams->mBlue = particleEvaluate(aDef->mParticleBlue, ParticleTracks::TRACK_PARTICLE_BLUE) *
		colors.blue * aEmitter->mColorOverride.mBlue * aBrightness;
	theParams->mAlpha = particleEvaluate(aDef->mParticleAlpha, ParticleTracks::TRACK_PARTICLE_ALPHA) *
		colors.alpha * aEmitter->mColorOverride.mAlpha * aBrightness;
	theParams->mPosX = theParticle->mPosition.x;
	theParams->mPosY = theParticle->mPosition.y;
	theParams->mParticleScale = particleEvaluate(aDef->mParticleScale, ParticleTracks::TRACK_PARTICLE_SCALE) *
		aEmitter->mScaleOverride;
	theParams->mParticleStretch = particleEvaluate(aDef->mParticleStretch, ParticleTracks::TRACK_PARTICLE_STRETCH);
	theParams->mSpinPosition = theParticle->mSpinPosition;

	// 交叉混合：把源粒子的渲染参数按比例混入（源→本粒子方向）
	// 限制连环交叉混合的递归深度，避免雾天无尽的长链或环耗尽栈空间。
	if (theDepth >= 32 || source == NO_PARTICLE_SLOT)
		return true;
	auto& pool = aEmitter->mParticleCluster->mParticleHolder->mParticles;
	if (!pool.IsAllocated(source))
		return true;
	const auto sourceRow = pool.GetRow(source);
	const auto* aCrossFadeParticle = &sourceRow.particle;
	if (aCrossFadeParticle->mCrossFadeDurationNs > 0)
	{
		ParticleRenderParams aCrossFadeParams;
		// 淡出的源粒子可能属于另一个发射器，按它自己的曲线和寿命取样。
		const auto* sourceDef = aCrossFadeParticle->mParticleEmitter->EmitterDefinition();
		if (EvaluateParticleParams(sourceRow, &aCrossFadeParams, theDepth + 1, nowNs, sourceDef, nullptr))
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
}

bool TodParticleEmitter::GetRenderParams(TodParticle* theParticle, ParticleRenderParams* theParams, std::int64_t nowNs)
{
	return GetRenderParamsDepth(theParticle, theParams, 0, nowNs);
}

bool TodParticleEmitter::GetRenderParamsDepth(TodParticle* theParticle, ParticleRenderParams* theParams, int theDepth, std::int64_t nowNs)
{
	auto& pool = theParticle->mParticleEmitter->mParticleCluster->mParticleHolder->mParticles;
	const auto slot = pool.IndexOf(theParticle);
	if (slot == ParticlePool::InvalidID) return false;
	return EvaluateParticleParams(pool.GetRow(slot), theParams, theDepth, nowNs,
		theParticle->mParticleEmitter->EmitterDefinition(), nullptr);
}

static void ClipParticle(const ParticleRegion& sprite, TextureRegion& aRegion, float& localX, float& localY,
	const ParticleInterpolation& samples, unsigned emitterIndex, const TodEmitterDefinition* aEmitterDef, float aParticleTime, ParticleRenderParams* theParams)
{
	const auto particleEvaluate = [&samples, emitterIndex, aParticleTime](const FloatParameterTrack& track,
		ParticleTracks index) {
		return FloatTrackEvaluate(track, aParticleTime, samples.Weight(emitterIndex, index));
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

#if defined(PVZ_GPU_RECTANGLES)
using ParticleDrawBatch = RectangleBatch;
#else
using ParticleDrawBatch = TodQuadGroup;
#endif

static void RenderParticle(Graphics* g, const ParticlePool::Row& row, const TodEmitterDefinition* aEmitterDef,
	const Color& theColor, ParticleRenderParams* theParams, ParticleDrawBatch& batch, std::int64_t nowNs, float targetScale)
{
	if (!aEmitterDef->mImageRectCount) return;
	const auto* theParticle = &row.particle;
	TodParticleEmitter* aEmitter = theParticle->mParticleEmitter;
	auto& aSystem = *aEmitter->mParticleCluster;
	TodParticleDefinition& aDefinition = *aSystem.Definition();
	auto* const aAtlas = aDefinition.mTextures[aSystem.mVariant];
	if (!aAtlas) return;

	const bool needsClip = aEmitterDef->mClipTop.mCountNodes || aEmitterDef->mClipBottom.mCountNodes ||
		aEmitterDef->mClipLeft.mCountNodes || aEmitterDef->mClipRight.mCountNodes;
	const bool sampleLife = needsClip || (aEmitter->mFrameOverride == -1 && aEmitterDef->mAnimated);
	const float life = sampleLife && theParticle->mParticleDurationNs > 0 ? static_cast<float>(theParticle->mLifeFraction) : 0.0f;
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
			aFrame = ClampInt(int(life * aEmitterDef->mImageFrames), 0, aEmitterDef->mImageFrames - 1);
		else
			aFrame = theParticle->mImageFrame;
	}
	aFrame = std::clamp(aFrame, 0, aEmitterDef->mImageRectCount - 1);
	const ParticleRegion& sprite = aDefinition.mImageRects[
		std::size_t(aSystem.mVariant) * aDefinition.mImageRectCount + aEmitterDef->mImageRectOffset + unsigned(aFrame)];
	if (!sprite.mWidth || !sprite.mHeight) return;
	float localX = sprite.mLocalX, localY = sprite.mLocalY;
	TextureRegion aRegion = sprite;
	if (needsClip)
		ClipParticle(sprite, aRegion, localX, localY, row.samples, aEmitter->mDefinitionIndex, aEmitterDef, life, theParams);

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
#if defined(PVZ_GPU_RECTANGLES)
        batch.Finish();
#else
        batch.DrawGroup(g);
#endif
		Color anOldColor = g->mColor;
		int anOldDrawMode = g->mDrawMode;
		g->mColor = theColor;
		g->FillRect(-g->mTransX, -g->mTransY, g->mDestImage->mWidth, g->mDestImage->mHeight);
		g->mColor = anOldColor;
		g->mDrawMode = anOldDrawMode;
	}
	else
	{
        if (!aRegion.mWidth || !aRegion.mHeight) return;
        const TextureSource aSource{aAtlas, Sexy::RenderState::imageSamplingFlags};
        const bool additive = aEmitter->mExtraAdditiveDrawOverride;
#if defined(PVZ_GPU_RECTANGLES)
        if (g->mClipRect.mWidth <= 0 || g->mClipRect.mHeight <= 0) return;
        auto* destination = g->mDestImage;
        if (!destination || !App::ddInterface || !destination->mRenderOwner)
            throw NonScreenDrawError(DrawOperation::BltQuadsTex);
        const auto* clip = g->mClipRect == Rect(0,0,BOARD_WIDTH,BOARD_HEIGHT) ? nullptr : &g->mClipRect;
        const auto tint = theColor.ToInt();
        if (destination == App::ddInterface->mScreenImage && destination->mRenderOwner->mTransformStack.empty())
        {
            const float angle = -theParams->mSpinPosition * 57.295779513f;
            const RectanglePose pose{theParams->mPosX * targetScale, theParams->mPosY * targetScale,
                angle, angle, theParams->mParticleScale * targetScale,
                theParams->mParticleStretch * theParams->mParticleScale * targetScale};
            const auto write = [&](int mode, bool pair) {
                auto* run = batch.Select(*destination, aSource, clip, mode, pair, false);
                if (!run) return false;
                WriteRectangleLayers(*run, pose, 1, 0, 0, 1, aRegion, localX, localY, tint, pair, tint);
                return true;
            };
            if (!write(aDrawMode, additive) && additive)
            {
                // Separate blend pipelines must preserve base, glow, base, glow.
                write(aDrawMode, false);
                write(Graphics::DRAWMODE_ADDITIVE, false);
            }
            return;
        }
#endif
		SexyMatrix3 aTransform;
		TodScaleRotateTransformMatrix(aTransform,
			theParams->mPosX * targetScale,
			theParams->mPosY * targetScale,
			theParams->mSpinPosition,
			theParams->mParticleScale * targetScale,
			theParams->mParticleStretch * theParams->mParticleScale * targetScale);
#if defined(PVZ_GPU_RECTANGLES)
        // Keep the original matrix arithmetic for transformed draws and light targets.
        const auto origin = aTransform * SexyVector2(localX, localY);
        const auto vertical = aTransform * SexyVector2(localX, localY + aRegion.mHeight);
        const auto horizontal = aTransform * SexyVector2(localX + aRegion.mWidth, localY);
        const auto write = [&](int mode) {
            if (auto* run = batch.Select(*destination, aSource, clip, mode, false, false))
                WriteImageRectangle(*run->next++, origin, vertical, horizontal,
                    aRegion.mU0, aRegion.mV0, aRegion.mU1, aRegion.mV1, tint, run->material);
        };
        write(aDrawMode);
        if (additive) write(Graphics::DRAWMODE_ADDITIVE);
#else
        batch.AddQuad(g, aSource, aTransform, g->mClipRect, theColor, aDrawMode, aRegion, localX, localY);
        if (additive)
            batch.AddQuad(g, aSource, aTransform, g->mClipRect, theColor, Graphics::DRAWMODE_ADDITIVE, aRegion, localX, localY);
#endif
	}
}

static void DrawSampledParticle(Graphics* g, const ParticlePool::Row& row, ParticleDrawBatch& batch,
	std::int64_t nowNs, float targetScale, const TodEmitterDefinition* definition, const EmitterColors* sharedColors)
{
	if (row.particle.mCrossFadeDurationNs > 0)  // 交叉混合的源粒子不直接绘制
		return;

	ParticleRenderParams aParams{};
	if (EvaluateParticleParams(row, &aParams, 0, nowNs, definition, sharedColors))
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

			if (!definition->mImageRectCount)
			{
				// A textureless fade target draws the source's sprite with the blended parameters.
				auto& pool = row.particle.mParticleEmitter->mParticleCluster->mParticleHolder->mParticles;
				if (!pool.IsAllocated(row.links.fadeSource))
					return;
				const auto source = pool.GetRow(row.links.fadeSource);
				RenderParticle(g, source, source.particle.mParticleEmitter->EmitterDefinition(),
					aColor, &aParams, batch, nowNs, targetScale);
				return;
			}
			RenderParticle(g, row, definition, aColor, &aParams, batch, nowNs, targetScale);
		}
	}
}

void TodParticleEmitter::DrawParticle(Graphics* g, TodParticle* theParticle, TodQuadGroup* theQuadGroup, std::int64_t nowNs, float targetScale)
{
	auto& pool = mParticleCluster->mParticleHolder->mParticles;
	const auto slot = pool.IndexOf(theParticle);
	if (slot == ParticlePool::InvalidID) return;
#if defined(PVZ_GPU_RECTANGLES)
    if (theQuadGroup && !theQuadGroup->mQuadArray.empty()) theQuadGroup->DrawGroup(g);
    ParticleDrawBatch batch;
#else
    auto& batch = *theQuadGroup;
#endif
    DrawSampledParticle(g, pool.GetRow(slot), batch, nowNs, targetScale, theParticle->mParticleEmitter->EmitterDefinition(), nullptr);
#if defined(PVZ_GPU_RECTANGLES)
    batch.Finish();
#endif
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
    const FRect compositeBounds(0, 0, lightBounds.mWidth * 2, lightBounds.mHeight * 2);
    auto& pool = system.mParticleHolder->mEmitters;
    auto slot = system.mFirstEmitter;
    while (slot != NO_PARTICLE_SLOT)
    {
        const auto first = slot;
        int particles = 0;
        while (slot != NO_PARTICLE_SLOT &&
               TestBit(pool[slot].EmitterDefinition()->mParticleFlags, int(ParticleFlags::PARTICLE_ADDITIVE)))
        {
            particles += pool[slot].ParticleRosterCount();
            slot = pool[slot].mNextEmitter;
        }
        if (first == slot)
        {
            pool[slot].Draw(g, nowNs, slot);
            slot = pool[slot].mNextEmitter;
            continue;
        }
        if (particles < 8)
        {
            for (auto i = first; i != slot; i = pool[i].mNextEmitter)
                pool[i].Draw(g, nowNs, i);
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
            for (auto i = first; i != slot; i = pool[i].mNextEmitter)
                pool[i].Draw(&light, nowNs, i, 0.5f);
        }
        render.StretchBlt(buffer.get(), compositeBounds, lightBounds, &g->mClipRect, Color::White,
            Graphics::DRAWMODE_ADDITIVE);
    }
}
}
#endif

//0x518370
void TodParticleCluster::Draw(Graphics* g, std::int64_t nowNs)
{
#if defined(PVZ_GPU_VULKAN) || defined(PVZ_GPU_WEBGPU) || defined(PVZ_GPU_WEBGL) || defined(PVZ_GPU_OPENGL)
    if (mEffectType == ParticleEffect::PARTICLE_SEED_PACKET_PICKUP &&
        g->mDestImage == App::ddInterface->mScreenImage &&
        g->mDestImage->mRenderOwner->mTransformStack.empty())
    {
        DrawAwardLights(*this, g, nowNs);
        return;
    }
#endif
    auto& pool = mParticleHolder->mEmitters;
    for (auto slot = mFirstEmitter; slot != NO_PARTICLE_SLOT; slot = pool[slot].mNextEmitter)
        pool[slot].Draw(g, nowNs, slot);
}

//0x5183A0
void TodParticleEmitter::Draw(Graphics* g, std::int64_t nowNs, unsigned emitterSlot, float targetScale)
{
	if (!mParticleCount)
		return;
	const auto& definition = *EmitterDefinition();
	if (TestBit(definition.mParticleFlags, PARTICLE_SOFTWARE_ONLY))
		return;

#if defined(PVZ_GPU_RECTANGLES)
    ParticleDrawBatch batch;
#else
	// Borrow the buffer only for this submission. A nested draw gets a separate
	// group, and a failed submission discards its unfinished vertices.
	auto& holder = *mParticleCluster->mParticleHolder;
	auto group = std::move(holder.mData->mDrawGroup);
	if (!group)
	{
		group = std::make_unique<TodQuadGroup>();
		group->mQuadArray.reserve(MAX_PARTICLES_PER_EMITTER);
	}

    auto& batch = *group;
#endif
    // Walk the birth list so reusing a lower slot cannot reorder survivors.
	const auto colors = SampleEmitterColors(*this, definition,
        mParticleCluster->mParticleHolder->mEmitters.Interpolation(emitterSlot));
	auto& particles = mParticleCluster->mParticleHolder->mParticles;
	for (auto slot = mParticleFirst; slot != NO_PARTICLE_SLOT; )
	{
		const auto row = particles.GetRow(slot);
		DrawSampledParticle(g, row, batch, nowNs, targetScale, &definition, &colors);
		slot = row.links.next;
	}
#if defined(PVZ_GPU_RECTANGLES)
    batch.Finish();
#else
    group->DrawGroup(g);
    group->mTexture = {};
    holder.mData->mDrawGroup = std::move(group);
#endif
}


//0x518440
void TodParticleCluster::SystemMove(float theX, float theY)
{
    for (auto& emitter : Emitters())
        emitter.SystemMove(theX, theY);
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
		VisitParticles(*this, [&](TodParticle& particle, unsigned) {
			particle.mPosition.x += aDeltaX;
			particle.mPosition.y += aDeltaY;
		});
	}
}

//0x518560
void TodParticleCluster::OverrideColor(const Color& color)
{
    for (auto& emitter : Emitters())
        emitter.mColorOverride = color;
}

void TodParticleCluster::OverrideFrame(int frame)
{
    for (auto& emitter : Emitters())
        emitter.mFrameOverride = frame;
}

//0x518630
void TodParticleCluster::OverrideScale(float scale)
{
    for (auto& emitter : Emitters())
        emitter.mScaleOverride = scale;
}

//0x5186D0
void TodParticleEmitter::CrossFadeEmitter(int targetSlot, std::int64_t nowNs)
{
	if (mCrossFadeEndTimeNs > nowNs)
	{
		TodTraceAndLog("We don't support cross fading emitters more than one at a time\n");
		return;
	}
	auto* targetEmitter = mParticleCluster->FindEmitter(targetSlot);
	if (!targetEmitter || targetEmitter == this)
		return;
	const auto& target = *targetEmitter->EmitterDefinition();
	if (!FloatTrackIsSet(target.mCrossFadeDuration))
	{
		TodTrace("Can't cross fade to emitter that doesn't have CrossFadeDuration");
		return;
	}

	float aCrossFadeDurationInterp = RandomFloat(1.0f);
	const auto durationNs = std::max(ParticleSourceIntervalNs, Sexy::TicksToNs(
		FloatTrackEvaluate(target.mCrossFadeDuration, mLifeFraction, aCrossFadeDurationInterp)));
	mCrossFadeEndTimeNs = ReanimClock::Add(nowNs, durationNs);
	mCrossFadeEmitterID = static_cast<ParticleEmitterID>(targetSlot + 1);
	if (!FloatTrackIsSet(target.mSystemDuration))
	{
		targetEmitter->mSystemDurationNs = durationNs;
		RefreshParticleLifeFraction(*targetEmitter, nowNs);
	}

	VisitParticles(*this, [&](TodParticle& particle, unsigned slot) {
		CrossFadeParticle(&particle, targetEmitter, nowNs, slot);
	});
}

//0x518790
void TodParticleCluster::FadeEmitterTo(int sourceSlot, unsigned targetDefinition, std::int64_t nowNs)
{
    auto* source = FindEmitter(sourceSlot);
    if (!source || source->mCrossFadeEmitterID) return;
    const auto* definition = Definition();
    if (!definition || targetDefinition >= definition->mEmitterDefCount ||
        !FloatTrackIsSet(definition->mEmitterDefs[targetDefinition].mCrossFadeDuration))
        return;

    // Initial slots omit deferred emitters. The target gets a live slot on demand.
    const unsigned slot = AppendEmitter();
    if (slot == ParticleEmitterPool::InvalidID)
        return;
    auto& target = mParticleHolder->mEmitters[slot];
    target.TodEmitterInitialize(source->mSystemCenter.x, source->mSystemCenter.y, this,
        nowNs, targetDefinition, slot);
    source->CrossFadeEmitter(target.mLocalSlot, nowNs);
}

TodParticleCluster* TodParticleHolder::FindCluster(unsigned id) const
{
    return mClusters.IsAllocated(id) ? &mClusters[id] : nullptr;
}

void TodParticleHolder::ReleaseOwned(ParticleClusterID& id)
{
    if (id == PARTICLECLUSTERID_NULL) return;
    const auto slot = id;
    id = PARTICLECLUSTERID_NULL;
    FreeParticleCluster(slot);
}

void ParticleClusterPool::SetSceneSlot(unsigned slot, bool present)
{
    Storage(slot).Select(slot & LocalMask, present);
}

// An update can free the last slot in a page. Keep only the next slot
// number across the call and reread the current page index on return.
unsigned ParticleClusterPool::NextSceneSlot(unsigned first) const
{
    const auto pages = ActivePageCount();
    unsigned local = first & LocalMask;
    for (unsigned page = first / PageSize; page < pages; ++page)
    {
        const auto& storage = Storage(page * PageSize);
        const auto end = storage.AllocationEnd();
        const auto found = storage.NextSelected(local, end);
        if (found < end)
            return page * PageSize + found;
        local = 0;
    }
    return InvalidID;
}

void TodParticleHolder::UpdateScene(std::int64_t battleNs, std::int64_t waterNs,
    std::uint64_t battleDeltaNs, std::uint64_t waterDeltaNs)
{
    if (battleDeltaNs == 0 && waterDeltaNs == 0)
        return;

    struct Interval
    {
        std::int64_t now;
        std::uint64_t delta;
        std::int64_t previous = ReanimClock::Subtract(now, static_cast<std::int64_t>(delta));
    };
    const Interval battle{battleNs, battleDeltaNs};
    const Interval water{waterNs, waterDeltaNs};

    for (unsigned slot = mClusters.NextSceneSlot(0); slot != ParticleClusterPool::InvalidID;
         slot = mClusters.NextSceneSlot(slot + 1))
    {
        auto& cluster = mClusters[slot];
        const auto& clock = cluster.mEffectType == PARTICLE_POOL_SPARKLY ? water : battle;
        if (cluster.Update(clock.delta, clock.now, clock.previous))
            FreeParticleCluster(cluster.ID());
    }
}

void TodParticleHolder::UpdateOwned(ParticleClusterID& id, std::int64_t nowNs, std::uint64_t deltaNs)
{
    auto* group = FindCluster(id);
    if (!group)
        id = PARTICLECLUSTERID_NULL;
    else if (group->Update(deltaNs, nowNs, ReanimClock::Subtract(nowNs, static_cast<std::int64_t>(deltaNs))))
        ReleaseOwned(id);
}

void TodParticleHolder::FreeParticleCluster(ParticleClusterID id)
{
    auto* cluster = FindCluster(id);
    if (!cluster) return;
    const auto slot = cluster->mSlot;
    if (cluster->mAttachment != NO_ATTACHMENT)
        UnlinkParticle(cluster->mAttachment, slot);
    ReleaseClusterResources(*cluster);
    if (mClusters.Indexed(slot))
        ++mClusters.mDrawRevision;
    mClusters.Free(slot);
}

void TodParticleHolder::ReleaseClusterResources(TodParticleCluster& cluster)
{
    if (cluster.mEmitterCount)
        cluster.StopEmitters();

}

unsigned TodParticleHolder::AttachedClusterCount() const
{
    unsigned count = 0;
    for (const auto slot : AllocatedSlots(mClusters))
        count += mClusters[slot].mAttachment != NO_ATTACHMENT;
    return count;
}

void TodParticleHolder::ClearParticleClusters()
{
    while (mClusters.Size())
        FreeParticleCluster(static_cast<ParticleClusterID>(mClusters.AllocationEnd() - 1));
}

TodParticleData::TodParticleData() = default;

//0x518870
TodParticleData::~TodParticleData()
{
	Dispose();
}

TodParticleHolder::TodParticleHolder(TodParticleData* theData)
	: mClusters(theData->mClusters), mEmitters(theData->mEmitters), mParticles(theData->mParticles), mData(theData)
{
}

TodParticleEmitter* TodParticleCluster::EmitterRosterEmitterAt(int index) const
{
    if (static_cast<unsigned>(index) >= mEmitterCount)
        return nullptr;
    for (auto& emitter : Emitters())
        if (!index--) return &emitter;
    return nullptr;
}

TodParticleEmitter* TodParticleCluster::FindEmitter(int localSlot, unsigned* outSlot) const
{
    auto& pool = mParticleHolder->mEmitters;
    for (auto slot = mFirstEmitter; slot != NO_PARTICLE_SLOT; slot = pool[slot].mNextEmitter)
    {
        auto& emitter = pool[slot];
        if (emitter.mLocalSlot != localSlot) continue;
        if (outSlot) *outSlot = slot;
        return &emitter;
    }
    return nullptr;
}

unsigned TodParticleCluster::AppendEmitter()
{
    if (mEmitterCount == MAX_EMITTERS_PER_CLUSTER)
        return ParticleEmitterPool::InvalidID;
    auto& pool = mParticleHolder->mEmitters;
    // Append in 1073 order while reserving bindings still named by fading sources.
    std::uint64_t used = 0;
    auto* tail = &mFirstEmitter;
    while (*tail != NO_PARTICLE_SLOT)
    {
        auto& emitter = pool[*tail];
        used |= UINT64_C(1) << emitter.mLocalSlot;
        if (emitter.mCrossFadeEmitterID)
            used |= UINT64_C(1) << (emitter.mCrossFadeEmitterID - 1);
        tail = &emitter.mNextEmitter;
    }
    if (used == UINT64_MAX) return ParticleEmitterPool::InvalidID;
    const auto slot = pool.Alloc();
    auto& emitter = pool[slot];
    emitter.mLocalSlot = static_cast<std::uint8_t>(std::countr_one(used));
    emitter.mNextEmitter = NO_PARTICLE_SLOT;
    *tail = slot;
    ++mEmitterCount;
    return slot;
}

TodParticle* TodParticleHolder::FindParticle(unsigned id) const
{
    return mParticles.IsAllocated(id) ? &std::get<TodParticle>(mParticles[id]) : nullptr;
}

void TodParticleEmitter::RestoreParticles(std::span<const ParticleID> slots, unsigned emitterSlot)
{
    auto& holder = *mParticleCluster->mParticleHolder;
    for (auto it = slots.rbegin(); it != slots.rend(); ++it)
    {
        if (!holder.mParticles.IsAllocated(*it))
            throw std::runtime_error("Invalid particle roster ID");
        const auto row = holder.mParticles.GetRow(*it);
        row.particle.mParticleEmitter = this;
        PrependParticle(*it, row.links);
    }
	auto& data = *holder.mData;
	data.mLiveParticles += mParticleCount;
	data.mPeakParticles = std::max(data.mPeakParticles, data.mLiveParticles);
	data.mPeakParticleSlots = std::max(data.mPeakParticleSlots, holder.mParticles.Size());
	RestoreInterpolation(slots, emitterSlot);
}

void TodParticleEmitter::CollectParticleIDs(ParticleID* output) const
{
	unsigned remaining = mParticleCount;
	VisitParticles(*this, [&](TodParticle&, unsigned slot) {
		output[--remaining] = static_cast<ParticleID>(slot);
	});
}

TodParticle* TodParticleEmitter::ParticleRosterParticleAt(int index) const
{
	const auto id = ParticleRosterIDAt(index);
	return mParticleCluster->mParticleHolder->FindParticle(id);
}

ParticleID TodParticleEmitter::ParticleRosterIDAt(int index) const
{
	if (static_cast<unsigned>(index) >= mParticleCount)
		return PARTICLEID_NULL;
    auto& pool = mParticleCluster->mParticleHolder->mParticles;
    auto slot = mParticleFirst;
    for (int i = mParticleCount - 1; i > index; --i)
        slot = std::get<ParticleLinks>(pool[slot]).next;
    return static_cast<ParticleID>(slot);
}

//0x518900
void TodParticleData::Initialize()
{
	mLiveParticles = mPeakParticles = mPeakParticleSlots = 0;
}

//0x5189A0
void TodParticleData::Dispose()
{
	++mClusters.mDrawRevision;
	mClusters.ClearIndexes();
	mAwardLightBuffer.reset();
	mDrawGroup.reset();
	mLiveParticles = 0;
}

ParticleClusterPool::IndexRange TodParticleHolder::BoardDrawSlots() const
{
    return mClusters.IndexSlots(0, 0);
}

ParticleClusterPool::IndexRange TodParticleHolder::NutCrumbDrawSlots(unsigned row) const
{
    return mClusters.IndexSlots(0, row + 1);
}

void TodParticleHolder::RefreshBoardDrawSlot(TodParticleCluster& cluster)
{
    mClusters.SetSceneSlot(cluster.mSlot, !cluster.mIsAttachment && !cluster.mUpdatedByOwner);
    if (cluster.mIsAttachment && !cluster.mDrawAsCutsceneParticle)
    {
        if (mClusters.Indexed(cluster.mSlot))
        {
            mClusters.Unindex(cluster.mSlot);
            ++mClusters.mDrawRevision;
        }
        return;
    }
    // Group zero is the normal draw list. Crumbs have a separate pass for
    // each lawn row and the boundary immediately below the lawn.
    unsigned group = 0;
    if (!cluster.mIsAttachment && cluster.mBoardDrawPhase == ParticleDrawPhase::NutCrumbs &&
        cluster.mBoardDrawRowOrScreenPass <= MAX_GRID_SIZE_Y)
        group = cluster.mBoardDrawRowOrScreenPass + 1;
    mClusters.SetIndex(cluster.mSlot, 0, group);
    ++mClusters.mDrawRevision;
}

void TodParticleHolder::RebuildBoardDrawSlots()
{
    ++mClusters.mDrawRevision;
    mClusters.ClearIndexes();
    ForEachCluster([this](TodParticleCluster& cluster) { RefreshBoardDrawSlot(cluster); });
}

ParticleClusterID TodParticleHolder::AllocParticleCluster(float theX, float theY, BoardDrawPlacement thePlacement, ParticleEffect theParticleEffect, std::int64_t nowNs, std::uint32_t theVariant, ParticleOwner owner)
{
    if (static_cast<unsigned>(theParticleEffect) >= static_cast<unsigned>(GeneratedDefinitions::ActiveParticleCount))
        throw std::out_of_range("particle effect out of range");
    if (theVariant >= GeneratedDefinitions::Particles[theParticleEffect].mVariantCount)
		throw std::out_of_range("particle appearance variant out of range");
    const auto first = mClusters.Alloc();
    auto* cluster = &mClusters[first];
	cluster->mSlot = first;
	cluster->mParticleHolder = this;
	cluster->mIsAttachment = owner == ParticleOwner::Object || owner == ParticleOwner::Cutscene;
    cluster->mUpdatedByOwner = owner == ParticleOwner::Board;
	cluster->mDrawAsCutsceneParticle = owner == ParticleOwner::Cutscene;
	try
	{
		if (!cluster->Initialize(theX, theY, thePlacement, theParticleEffect, nowNs, theVariant))
        {
            FreeParticleCluster(cluster->ID());
            return PARTICLECLUSTERID_NULL;
        }
	}
	catch (...)
	{
		FreeParticleCluster(cluster->ID());
		throw;
	}
	return cluster->ID();
}
