#if defined(_M_X64) || defined(__SSE2__)
#include <emmintrin.h>
#endif
#include "generated/ReanimLookData.h"
#include "graphics/Graphics.h"
#include "TodDebug.h"
#include "TodCommon.h"
#include "Definition.h"
#include "Reanimator.h"
#include "PagedPool.inl"
#include "ReanimSprite.h"
#include "graphics/AtlasDraw.h"
#include <chrono>
#include "ReanimRenderSemantics.h"
#include "generated/GeneratedDefinitions.h"
#include "generated/FactoredAppearance.h"
#include "Attachment.h"
#include "EffectSystem.h"
#include "GameConstants.h"
#include "graphics/Font.h"
#include <bit>
#include <array>
#include "graphics/MemoryImage.h"
#include "graphics/DDInterface.h"
#include "graphics/RenderInterface.h"
#if defined(PVZ_GPU_RECTANGLES)
#include "graphics/GpuRectangle.inl"
#endif

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>
#include <string>
#include <stdexcept>
#include "paklib/PakInterface.h"

using namespace std::chrono_literals;

const ReanimRegion& ReanimSprite::Region() const
{
    return GeneratedDefinitions::Reanimations[definition].mImageRects[slot];
}

TextureSource ReanimSprite::Texture() const
{
    return {GeneratedDefinitions::Reanimations[definition].AtlasForRow(0), 0};
}

void ReanimSprite::Draw(Graphics* g, int x, int y) const
{
    const auto& r = Region();
    DrawAtlasImage(g, Texture(), r, x + r.mOffsetX, y + r.mOffsetY);
}

void ReanimSprite::DrawScaled(Graphics* g, float x, float y, float sx, float sy) const
{
    const auto& r = Region();
    DrawAtlasImageScaled(g, Texture(), r, x + r.mOffsetX * sx, y + r.mOffsetY * sy, sx, sy);
}

static bool ReanimFullLast(ReanimLoopType loop);
static void ConfigureFramePeriod(Reanimation& animation, std::int64_t requestedPeriod);
static void BindFramePosition(Reanimation& animation, std::int64_t nowNs,
    std::int64_t phaseNs);

unsigned int GeneratedDefinitions::ActiveReanimatorCount = 0;


std::uint32_t ReanimatorTrackIdAt(ReanimationType theReanimType, int theTrackIndex)
{
	if ((unsigned)theReanimType >= GeneratedDefinitions::ActiveReanimatorCount)
		return 0;
	const ReanimatorDefinition& aDef = GeneratedDefinitions::Reanimations[(int)theReanimType];
	if (aDef.mTracks.tracks == nullptr || (unsigned)theTrackIndex >= (unsigned)aDef.mTracks.count)
		return 0;
	return static_cast<std::uint32_t>(aDef.mTracks.tracks[theTrackIndex].mTrackId);
}

static int ReanimatorTrackIndexOf(const Reanimation& animation, ReanimTrackId theTrackId)
{
    if (animation.mHasCustomDefinition)
    {
        const auto& tracks = animation.Definition()->mTracks;
        for (int i = 0; i < tracks.count; ++i)
            if (tracks.tracks[i].mTrackId == theTrackId)
                return i;
        return -1;
    }
    return ReanimLookup::Track(static_cast<unsigned>(animation.mReanimationType), theTrackId);
}


ReanimationParams gLawnReanimationArray[(int)ReanimationType::NUM_REANIMS] = { //0x6A1340
	{ ReanimationType::REANIM_LOADBAR_SPROUT,                       "reanim\\LoadBar_sprout.reanim" },
	{ ReanimationType::REANIM_LOADBAR_ZOMBIEHEAD,                   "reanim\\LoadBar_Zombiehead.reanim" },
	{ ReanimationType::REANIM_SODROLL,                              "reanim\\SodRoll.reanim" },
	{ ReanimationType::REANIM_FINAL_WAVE,                           "reanim\\FinalWave.reanim" },
	{ ReanimationType::REANIM_PEASHOOTER,                           "reanim\\PeaShooterSingle.reanim" },
	{ ReanimationType::REANIM_WALLNUT,                              "reanim\\Wallnut.reanim" },
	{ ReanimationType::REANIM_LILYPAD,                              "reanim\\Lilypad.reanim" },
	{ ReanimationType::REANIM_SUNFLOWER,                            "reanim\\SunFlower.reanim" },
	{ ReanimationType::REANIM_LAWNMOWER,                            "reanim\\LawnMower.reanim" },
	{ ReanimationType::REANIM_READYSETPLANT,                        "reanim\\StartReadySetPlant.reanim" },
	{ ReanimationType::REANIM_CHERRYBOMB,                           "reanim\\CherryBomb.reanim" },
	{ ReanimationType::REANIM_SQUASH,                               "reanim\\Squash.reanim" },
	{ ReanimationType::REANIM_DOOMSHROOM,                           "reanim\\DoomShroom.reanim" },
	{ ReanimationType::REANIM_SNOWPEA,                              "reanim\\SnowPea.reanim" },
	{ ReanimationType::REANIM_REPEATER,                             "reanim\\PeaShooter.reanim" },
	{ ReanimationType::REANIM_SUNSHROOM,                            "reanim\\SunShroom.reanim" },
	{ ReanimationType::REANIM_TALLNUT,                              "reanim\\Tallnut.reanim" },
	{ ReanimationType::REANIM_FUMESHROOM,                           "reanim\\Fumeshroom.reanim" },
	{ ReanimationType::REANIM_PUFFSHROOM,                           "reanim\\Puffshroom.reanim" },
	{ ReanimationType::REANIM_HYPNOSHROOM,                          "reanim\\Hypnoshroom.reanim" },
	{ ReanimationType::REANIM_CHOMPER,                              "reanim\\Chomper.reanim" },
	{ ReanimationType::REANIM_ZOMBIE,                               "reanim\\Zombie.reanim" },
	{ ReanimationType::REANIM_SUN,                                  "reanim\\Sun.reanim" },
	{ ReanimationType::REANIM_POTATOMINE,                           "reanim\\PotatoMine.reanim" },
	{ ReanimationType::REANIM_SPIKEWEED,                            "reanim\\Caltrop.reanim" },
	{ ReanimationType::REANIM_SPIKEROCK,                            "reanim\\SpikeRock.reanim" },
	{ ReanimationType::REANIM_THREEPEATER,                          "reanim\\ThreePeater.reanim" },
	{ ReanimationType::REANIM_MARIGOLD,                             "reanim\\Marigold.reanim" },
	{ ReanimationType::REANIM_ICESHROOM,                            "reanim\\IceShroom.reanim" },
	{ ReanimationType::REANIM_ZOMBIE_FOOTBALL,                      "reanim\\Zombie_football.reanim" },
	{ ReanimationType::REANIM_ZOMBIE_NEWSPAPER,                     "reanim\\Zombie_paper.reanim" },
	{ ReanimationType::REANIM_ZOMBIE_ZAMBONI,                       "reanim\\Zombie_zamboni.reanim" },
	{ ReanimationType::REANIM_SPLASH,                               "reanim\\splash.reanim" },
	{ ReanimationType::REANIM_JALAPENO,                             "reanim\\Jalapeno.reanim" },
	{ ReanimationType::REANIM_JALAPENO_FIRE,                        "reanim\\fire.reanim" },
	{ ReanimationType::REANIM_COIN_SILVER,                          "reanim\\Coin_silver.reanim" },
	{ ReanimationType::REANIM_ZOMBIE_CHARRED,                       "reanim\\Zombie_charred.reanim" },
	{ ReanimationType::REANIM_ZOMBIE_CHARRED_IMP,                   "reanim\\Zombie_charred_imp.reanim" },
	{ ReanimationType::REANIM_ZOMBIE_CHARRED_DIGGER,                "reanim\\Zombie_charred_digger.reanim" },
	{ ReanimationType::REANIM_ZOMBIE_CHARRED_ZAMBONI,               "reanim\\Zombie_charred_zamboni.reanim" },
	{ ReanimationType::REANIM_ZOMBIE_CHARRED_CATAPULT,              "reanim\\Zombie_charred_catapult.reanim" },
	{ ReanimationType::REANIM_ZOMBIE_CHARRED_GARGANTUAR,            "reanim\\Zombie_charred_gargantuar.reanim" },
	{ ReanimationType::REANIM_SCRAREYSHROOM,                        "reanim\\ScaredyShroom.reanim" },
	{ ReanimationType::REANIM_PUMPKIN,                              "reanim\\Pumpkin.reanim" },
	{ ReanimationType::REANIM_PLANTERN,                             "reanim\\Plantern.reanim" },
	{ ReanimationType::REANIM_TORCHWOOD,                            "reanim\\Torchwood.reanim" },
	{ ReanimationType::REANIM_SPLITPEA,                             "reanim\\SplitPea.reanim" },
	{ ReanimationType::REANIM_SEASHROOM,                            "reanim\\SeaShroom.reanim" },
	{ ReanimationType::REANIM_BLOVER,                               "reanim\\Blover.reanim" },
	{ ReanimationType::REANIM_FLOWER_POT,                           "reanim\\Pot.reanim" },
	{ ReanimationType::REANIM_CACTUS,                               "reanim\\Cactus.reanim" },
	{ ReanimationType::REANIM_TANGLEKELP,                           "reanim\\Tanglekelp.reanim" },
	{ ReanimationType::REANIM_STARFRUIT,                            "reanim\\Starfruit.reanim" },
	{ ReanimationType::REANIM_POLEVAULTER,                          "reanim\\Zombie_polevaulter.reanim" },
	{ ReanimationType::REANIM_BALLOON,                              "reanim\\Zombie_balloon.reanim" },
	{ ReanimationType::REANIM_GARGANTUAR,                           "reanim\\Zombie_gargantuar.reanim" },
	{ ReanimationType::REANIM_IMP,                                  "reanim\\Zombie_imp.reanim" },
	{ ReanimationType::REANIM_DIGGER,                               "reanim\\Zombie_digger.reanim" },
	{ ReanimationType::REANIM_DIGGER_DIRT,                          "reanim\\Digger_rising_dirt.reanim" },
	{ ReanimationType::REANIM_ZOMBIE_DOLPHINRIDER,                  "reanim\\Zombie_dolphinrider.reanim" },
	{ ReanimationType::REANIM_POGO,                                 "reanim\\Zombie_pogo.reanim" },
	{ ReanimationType::REANIM_BOBSLED,                              "reanim\\Zombie_bobsled.reanim" },
	{ ReanimationType::REANIM_JACKINTHEBOX,                         "reanim\\Zombie_jackbox.reanim" },
	{ ReanimationType::REANIM_SNORKEL,                              "reanim\\Zombie_snorkle.reanim" },
	{ ReanimationType::REANIM_BUNGEE,                               "reanim\\Zombie_bungi.reanim" },
	{ ReanimationType::REANIM_CATAPULT,                             "reanim\\Zombie_catapult.reanim" },
	{ ReanimationType::REANIM_LADDER,                               "reanim\\Zombie_ladder.reanim" },
	{ ReanimationType::REANIM_PUFF,                                 "reanim\\Puff.reanim" },
	{ ReanimationType::REANIM_SLEEPING,                             "reanim\\Z.reanim" },
	{ ReanimationType::REANIM_GRAVE_BUSTER,                         "reanim\\Gravebuster.reanim" },
	{ ReanimationType::REANIM_ZOMBIES_WON,                          "reanim\\ZombiesWon.reanim" },
	{ ReanimationType::REANIM_MAGNETSHROOM,                         "reanim\\Magnetshroom.reanim" },
	{ ReanimationType::REANIM_BOSS,                                 "reanim\\Zombie_boss.reanim" },
	{ ReanimationType::REANIM_CABBAGEPULT,                          "reanim\\Cabbagepult.reanim" },
	{ ReanimationType::REANIM_KERNELPULT,                           "reanim\\Cornpult.reanim" },
	{ ReanimationType::REANIM_MELONPULT,                            "reanim\\Melonpult.reanim" },
	{ ReanimationType::REANIM_COFFEEBEAN,                           "reanim\\Coffeebean.reanim" },
	{ ReanimationType::REANIM_UMBRELLALEAF,                         "reanim\\Umbrellaleaf.reanim" },
	{ ReanimationType::REANIM_GATLINGPEA,                           "reanim\\GatlingPea.reanim" },
	{ ReanimationType::REANIM_CATTAIL,                              "reanim\\Cattail.reanim" },
	{ ReanimationType::REANIM_GLOOMSHROOM,                          "reanim\\GloomShroom.reanim" },
	{ ReanimationType::REANIM_BOSS_ICEBALL,                         "reanim\\Zombie_boss_iceball.reanim" },
	{ ReanimationType::REANIM_BOSS_FIREBALL,                        "reanim\\Zombie_boss_fireball.reanim" },
	{ ReanimationType::REANIM_COBCANNON,                            "reanim\\CobCannon.reanim" },
	{ ReanimationType::REANIM_GARLIC,                               "reanim\\Garlic.reanim" },
	{ ReanimationType::REANIM_GOLD_MAGNET,                          "reanim\\GoldMagnet.reanim" },
	{ ReanimationType::REANIM_WINTER_MELON,                         "reanim\\WinterMelon.reanim" },
	{ ReanimationType::REANIM_TWIN_SUNFLOWER,                       "reanim\\TwinSunflower.reanim" },
	{ ReanimationType::REANIM_POOL_CLEANER,                         "reanim\\PoolCleaner.reanim" },
	{ ReanimationType::REANIM_ROOF_CLEANER,                         "reanim\\RoofCleaner.reanim" },
	{ ReanimationType::REANIM_FIRE_PEA,                             "reanim\\FirePea.reanim" },
	{ ReanimationType::REANIM_IMITATER,                             "reanim\\Imitater.reanim" },
	{ ReanimationType::REANIM_YETI,                                 "reanim\\Zombie_yeti.reanim" },
	{ ReanimationType::REANIM_BOSS_DRIVER,                          "reanim\\Zombie_Boss_driver.reanim" },
	{ ReanimationType::REANIM_LAWN_MOWERED_ZOMBIE,                  "reanim\\LawnMoweredZombie.reanim" },
	{ ReanimationType::REANIM_CRAZY_DAVE,                           "reanim\\CrazyDave.reanim" },
	{ ReanimationType::REANIM_TEXT_FADE_ON,                         "reanim\\TextFadeOn.reanim" },
	{ ReanimationType::REANIM_HAMMER,                               "reanim\\Hammer.reanim" },
	{ ReanimationType::REANIM_SLOT_MACHINE_HANDLE,                  "reanim\\SlotMachine.reanim" },
	{ ReanimationType::REANIM_CREDITS_FOOTBALL,                     "reanim\\Credits_Football.reanim" },
	{ ReanimationType::REANIM_CREDITS_JACKBOX,                      "reanim\\Credits_Jackbox.reanim" },
	{ ReanimationType::REANIM_SELECTOR_SCREEN,                      "reanim\\SelectorScreen.reanim" },
	{ ReanimationType::REANIM_PORTAL_CIRCLE,                        "reanim\\Portal_Circle.reanim" },
	{ ReanimationType::REANIM_PORTAL_SQUARE,                        "reanim\\Portal_Square.reanim" },
	{ ReanimationType::REANIM_ZENGARDEN_SPROUT,                     "reanim\\ZenGarden_sprout.reanim" },
	{ ReanimationType::REANIM_ZENGARDEN_WATERINGCAN,                "reanim\\ZenGarden_wateringcan.reanim" },
	{ ReanimationType::REANIM_ZENGARDEN_FERTILIZER,                 "reanim\\ZenGarden_fertilizer.reanim" },
	{ ReanimationType::REANIM_ZENGARDEN_BUGSPRAY,                   "reanim\\ZenGarden_bugspray.reanim" },
	{ ReanimationType::REANIM_ZENGARDEN_PHONOGRAPH,                 "reanim\\ZenGarden_phonograph.reanim" },
	{ ReanimationType::REANIM_DIAMOND,                              "reanim\\Diamond.reanim" },
	{ ReanimationType::REANIM_ZOMBIE_HAND,                          "reanim\\Zombie_hand.reanim" },
	{ ReanimationType::REANIM_STINKY,                               "reanim\\Stinky.reanim" },
	{ ReanimationType::REANIM_RAKE,                                 "reanim\\Rake.reanim" },
	{ ReanimationType::REANIM_RAIN_CIRCLE,                          "reanim\\Rain_circle.reanim" },
	{ ReanimationType::REANIM_RAIN_SPLASH,                          "reanim\\Rain_splash.reanim" },
	{ ReanimationType::REANIM_ZOMBIE_SURPRISE,                      "reanim\\Zombie_surprise.reanim" },
	{ ReanimationType::REANIM_COIN_GOLD,                            "reanim\\Coin_gold.reanim" },
	{ ReanimationType::REANIM_TREEOFWISDOM,                         "reanim\\TreeOfWisdom.reanim" },
	{ ReanimationType::REANIM_TREEOFWISDOM_CLOUDS,                  "reanim\\TreeOfWisdomClouds.reanim" },
	{ ReanimationType::REANIM_TREEOFWISDOM_TREEFOOD,                "reanim\\TreeFood.reanim" },
	{ ReanimationType::REANIM_CREDITS_MAIN,                         "reanim\\Credits_Main.reanim" },
	{ ReanimationType::REANIM_CREDITS_MAIN2,                        "reanim\\Credits_Main2.reanim" },
	{ ReanimationType::REANIM_CREDITS_MAIN3,                        "reanim\\Credits_Main3.reanim" },
	{ ReanimationType::REANIM_ZOMBIE_CREDITS_DANCE,                 "reanim\\Zombie_credits_dance.reanim" },
	{ ReanimationType::REANIM_CREDITS_STAGE,                        "reanim\\Credits_stage.reanim" },
	{ ReanimationType::REANIM_CREDITS_BIGBRAIN,                     "reanim\\Credits_BigBrain.reanim" },
	{ ReanimationType::REANIM_CREDITS_FLOWER_PETALS,                "reanim\\Credits_Flower_petals.reanim" },
	{ ReanimationType::REANIM_CREDITS_INFANTRY,                     "reanim\\Credits_Infantry.reanim" },
	{ ReanimationType::REANIM_CREDITS_THROAT,                       "reanim\\Credits_Throat.reanim" },
	{ ReanimationType::REANIM_CREDITS_CRAZYDAVE,                    "reanim\\Credits_CrazyDave.reanim" },
	{ ReanimationType::REANIM_CREDITS_BOSSDANCE,                    "reanim\\Credits_Bossdance.reanim" },
	{ ReanimationType::REANIM_ZOMBIE_CREDITS_SCREEN_DOOR,           "reanim\\Zombie_Credits_Screendoor.reanim" },
	{ ReanimationType::REANIM_ZOMBIE_CREDITS_CONEHEAD,              "reanim\\Zombie_Credits_Conehead.reanim" },
	{ ReanimationType::REANIM_CREDITS_ZOMBIEARMY1,                  "reanim\\Credits_ZombieArmy1.reanim" },
	{ ReanimationType::REANIM_CREDITS_ZOMBIEARMY2,                  "reanim\\Credits_ZombieArmy2.reanim" },
	{ ReanimationType::REANIM_CREDITS_TOMBSTONES,                   "reanim\\Credits_Tombstones.reanim" },
	{ ReanimationType::REANIM_CREDITS_SOLARPOWER,                   "reanim\\Credits_SolarPower.reanim" },
	{ ReanimationType::REANIM_CREDITS_ANYHOUR,                      "reanim\\Credits_Anyhour.reanim" },
	{ ReanimationType::REANIM_CREDITS_WEARETHEUNDEAD,               "reanim\\Credits_WeAreTheUndead.reanim" },
	{ ReanimationType::REANIM_CREDITS_DISCOLIGHTS,                  "reanim\\Credits_DiscoLights.reanim" },
	{ ReanimationType::REANIM_FLAG,                                 "reanim\\Zombie_FlagPole.reanim" },
	{ ReanimationType::REANIM_DANCER,                               "reanim\\Zombie_disco.reanim" }, // @Patoke: GOTY has different reanim name
	{ ReanimationType::REANIM_BACKUP_DANCER,                        "reanim\\Zombie_backup.reanim" }, // @Patoke: GOTY has different reanim name
};

//0x471890
ReanimatorTrackInstance::ReanimatorTrackInstance()
{
	mBlendEndTimeNs = 0;
	mBlendDurationNs = 0;
	mShakeOverride = 0.0f;
	mShakeX = 0.0f;
	mShakeY = 0.0f;
	mAttachments = {};
	mIgnoreClipRect = false;
	mTruncateDisappearingFrames = true;
	mTrackColor = Color::White;
	mIgnoreColorOverride = false;
	mIgnoreExtraAdditiveColor = false;
}

//0x471920
static_assert(std::size(ReanimLooks::layouts) == NUM_REANIMS);

Reanimation::Reanimation()
{
	mStartTimeNs = 0;
	mFrameAgeNs = 0;
	mPendingTiming = false;
	mCurrentFrame = 0;
	mFramePeriodNs = 1;
	mRootFrameScale = 1.0;
	mPeriodNs = 1;
	mAnimRate = 12.0f;
	mPlaybackGeneration = 0;
	mLoopType = ReanimLoopType::REANIM_PLAY_ONCE;
	mLastFrameNs = 0;
	mCycleCrossings = 0;
    mRootDisplacement = 0;
	mHasLastFrame = false;
	mFrameStart = 0;
	mFrameCount = 0;
	mFrameBasePose = -1;
	mOverlayMatrix.LoadIdentity();
	mColorOverride = Color::White;
	mExtraAdditiveColor = Color::White;
	mEnableExtraAdditiveDraw = false;
	mExtraOverlayColor = Color::White;
	mEnableExtraOverlayDraw = false;
	mLoopCount = 0;
	mDrawPosition = 0;
	mBoardDrawPhase = ReanimationDrawPhase::Boundary;
	mBoardDrawRowOrScreenPass = 0;
	mReanimationHolder = nullptr;
	mFilterEffect = FilterEffect::FILTER_EFFECT_NONE;
	mReanimationType = ReanimationType::REANIM_NONE;
	mVariant = 0;
}

Reanimation::Reanimation(ReanimationHolder& owner, ReanimationType type, float x, float y,
    BoardDrawPlacement placement, std::int64_t nowNs) : Reanimation()
{
    mReanimationHolder = &owner;
    ReanimationInitializeType(x, y, type, nowNs);
    SetBoardDrawPlacement(placement);
}

// Custom timelines borrow a definition until their tracks are released.
// A standalone preview can borrow the holder's track allocator without a slot.
CustomAnimationBindings& Reanimation::CustomBindings() const noexcept
{
    if (mReanimationHolder)
        return mReanimationHolder->mCustomDefinitions;
    static CustomAnimationBindings standalone;
    return standalone;
}

ReanimatorDefinition* Reanimation::CustomDefinition() const noexcept
{
    for (const auto& [animation, definition] : CustomBindings())
        if (animation == this) return definition;
    return nullptr;
}

namespace
{
// The link is outside the assignable track payload. Restoring a saved pose
// cannot overwrite the successor, and attachment back-links stay stable.
struct TrackNode
{
    ReanimatorTrackInstance state;
    ReanimTrackEntry next;
};

PagedObjectPool<512, Objects<TrackNode>::Column> trackStates;
static_assert(kReanimTrackCapacity < UINT8_MAX);

// Only chains with multiple nodes need a directory. before[i] is the index
// of the last stored track below i, plus one. Zero means the head link.
// Empty tracks share their predecessor, so seeking into a gap takes one hop.
struct TrackDirectory
{
    std::uint32_t slots[kReanimTrackCapacity];
    std::uint8_t before[kReanimTrackCapacity + 1]{};

    explicit TrackDirectory(ReanimTrackEntry first) noexcept
    {
        Register(first, kReanimTrackCapacity);
    }

    void Register(ReanimTrackEntry entry, unsigned successor) noexcept
    {
        slots[entry.index] = entry.slot;
        std::fill(before + entry.index + 1, before + successor + 1, entry.index + 1);
    }

    void Unregister(unsigned index, unsigned successor) noexcept
    {
        std::fill(before + index + 1, before + successor + 1, before[index]);
    }

    ReanimTrackEntry& Incoming(ReanimTrackEntry& head, unsigned index) const
    {
        const unsigned prev = before[index];
        return prev ? trackStates[slots[prev - 1]].next : head;
    }
};

PagedObjectPool<256, Objects<TrackDirectory>::Column> trackDirectories;
static_assert(decltype(trackDirectories)::SlotCount * 2 == decltype(trackStates)::SlotCount);

ReanimatorTrackInstance* LookupTrack(const Reanimation& animation, unsigned index)
{
    if (index >= kReanimTrackCapacity)
        return nullptr;
    if (animation.mTrackHead.index == index)
        return &trackStates[animation.mTrackHead.slot].state;
    if (animation.mTrackCount < 2)
        return nullptr;
    const auto& directory = trackDirectories[animation.mTrackDirectory];
    if (directory.before[index + 1] != index + 1)
        return nullptr;
    return &trackStates[directory.slots[index]].state;
}

void KillTrackAttachments(Reanimation& animation)
{
    for (auto entry = animation.mTrackHead; entry.slot != UINT32_MAX; entry = entry.Next())
        AttachmentDie(trackStates[entry.slot].state.mAttachments);
}
}

Reanimation::~Reanimation()
{
    KillTrackAttachments(*this);
    ReanimationDelete();
}

unsigned ReanimationHolder::TrackInstanceCount() noexcept
{
    return trackStates.Size();
}

bool ReanimatorTrackInstance::IsDefault(bool truncate) const noexcept
{
    return !mBlendEndTimeNs && !mAttachments && !mIgnoreClipRect &&
        mTruncateDisappearingFrames == truncate && !mIgnoreColorOverride && !mIgnoreExtraAdditiveColor &&
        !std::bit_cast<unsigned>(mShakeOverride) && !std::bit_cast<unsigned>(mShakeX) &&
        !std::bit_cast<unsigned>(mShakeY) && mTrackColor == Color::White;
}

ReanimTrackEntry ReanimTrackEntry::Next() const
{
    return trackStates[slot].next;
}

const ReanimatorTrackInstance& Reanimation::DefaultTrack() const
{
    static const ReanimatorTrackInstance normal;
    static const ReanimatorTrackInstance keep = [] {
        ReanimatorTrackInstance state;
        state.mTruncateDisappearingFrames = false;
        return state;
    }();
    return mKeepDisappearingFrames ? keep : normal;
}

const ReanimatorTrackInstance& Reanimation::ReadTrack(unsigned index) const
{
    if (auto* state = LookupTrack(*this, index))
        return *state;
    return DefaultTrack();
}

ReanimatorTrackInstance* Reanimation::FindTrack(unsigned index)
{
    return LookupTrack(*this, index);
}

ReanimatorTrackInstance& Reanimation::EditTrack(unsigned index)
{
    if (index >= kReanimTrackCapacity || !Definition() || index >= unsigned(Definition()->mTracks.count))
        throw std::out_of_range("Invalid animation track");

    if (auto* existing = FindTrack(index))
        return *existing;

    const auto slot = trackStates.Alloc();
    auto& node = trackStates[slot];
    node.state.mTruncateDisappearingFrames = !mKeepDisappearingFrames;
    const ReanimTrackEntry entry{slot, static_cast<std::uint8_t>(index)};
    if (mTrackCount == 0)
        mTrackHead = entry;
    else
    {
        if (mTrackCount == 1)
        {
            try
            {
                mTrackDirectory = trackDirectories.Alloc(mTrackHead);
            }
            catch (...)
            {
                trackStates.Free(slot);
                throw;
            }
        }
        auto& directory = trackDirectories[mTrackDirectory];
        auto& link = directory.Incoming(mTrackHead, index);
        node.next = link;
        link = entry;
        directory.Register(entry, node.next.index);
    }
    ++mTrackCount;
    return node.state;
}

void Reanimation::RemoveTrack(ReanimTrackEntry entry)
{
    const auto next = entry.Next();
    if (mTrackCount == 1)
        mTrackHead = {};
    else
    {
        auto& directory = trackDirectories[mTrackDirectory];
        directory.Incoming(mTrackHead, entry.index) = next;
        if (mTrackCount == 2)
        {
            trackDirectories.Free(mTrackDirectory);
            mTrackDirectory = UINT32_MAX;
        }
        else
            directory.Unregister(entry.index, next.index);
    }
    if (--mTrackCount == 0)
        mHasActiveTrackEffects = false;
    trackStates.Free(entry.slot);
}

ReanimatorTrackInstance& ReanimTrackEntry::State() const
{
    return trackStates[slot].state;
}

ReanimTrackEntry* Reanimation::FinishTrackUpdate(ReanimTrackEntry& link)
{
    if (!link.State().IsDefault(!mKeepDisappearingFrames))
        return &trackStates[link.slot].next;
    RemoveTrack(link);
    return &link;
}

void Reanimation::ReleaseDefaultTrack(unsigned index)
{
    if (index >= kReanimTrackCapacity)
        return;
    const auto entry = mTrackCount > 1
        ? trackDirectories[mTrackDirectory].Incoming(mTrackHead, index) : mTrackHead;
    if (entry.index == index && trackStates[entry.slot].state.IsDefault(!mKeepDisappearingFrames))
        RemoveTrack(entry);
}

void Reanimation::FreeTracks()
{
    while (mTrackHead.slot != UINT32_MAX)
    {
        const auto slot = mTrackHead.slot;
        mTrackHead = mTrackHead.Next();
        trackStates.Free(slot);
    }
    if (mTrackDirectory != UINT32_MAX)
    {
        trackDirectories.Free(mTrackDirectory);
        mTrackDirectory = UINT32_MAX;
    }
    mTrackCount = 0;
    mNextBlendTrack = 0;
    mKeepDisappearingFrames = false;
    mHasActiveTrackEffects = false;
}

void Reanimation::ReanimationDelete()
{
    FreeTracks();
    if (mHasCustomDefinition)
    {
        std::erase_if(CustomBindings(), [this](const auto& entry) { return entry.first == this; });
        mHasCustomDefinition = false;
    }
}

//0x471A60
void Reanimation::ReanimationInitializeType(float theX, float theY, ReanimationType theReanimType, std::int64_t nowNs)
{
	TOD_ASSERT(theReanimType >= 0 && theReanimType < GeneratedDefinitions::ActiveReanimatorCount);
	ReanimatorEnsureDefinitionLoaded(theReanimType, false);
	mReanimationType = theReanimType;
	ReanimationInitialize(theX, theY, &GeneratedDefinitions::Reanimations[(int)theReanimType], nowNs);
}

void ReanimationPreload(ReanimationType theReanimationType)
{
	TOD_ASSERT(theReanimationType >= 0 && theReanimationType < GeneratedDefinitions::ActiveReanimatorCount);

	ReanimatorEnsureDefinitionLoaded(theReanimationType,true);
}

void Reanimation::ReanimationInitialize(float theX, float theY, ReanimatorDefinition* theDefinition, std::int64_t nowNs)
{
	TOD_ASSERT(mTrackCount == 0);
    if (!theDefinition)
        throw std::invalid_argument("Missing animation definition");
    const auto& timeline = theDefinition->mTracks;
    if (static_cast<unsigned>(timeline.count) > kReanimTrackCapacity)
        throw std::length_error("Animation exceeds track capacity");
    if (timeline.count && (!timeline.tracks || !timeline.frames || timeline.frameCount <= 0))
        throw std::invalid_argument("Missing animation frame data");
    if (timeline.count && timeline.frameCount > UINT16_MAX)
        throw std::length_error("Animation exceeds 65535 frames");
	mOverlayMatrix.m02 = theX;
	mOverlayMatrix.m12 = theY;
    if (Definition() != theDefinition)
    {
        CustomBindings().emplace_back(this, theDefinition);
        mHasCustomDefinition = true;
    }
	mVariant = 0;
	mAnimRate = theDefinition->mFPS;
	mLastFrameNs = 0;
	mHasLastFrame = false;

    mFrameCount = timeline.count ? static_cast<std::uint16_t>(timeline.frameCount) : 0;
    mKeepDisappearingFrames = false;
	ConfigureFramePeriod(*this, ReanimClock::PeriodFromRate(mFrameCount, mAnimRate == 0 ? 12.0f : mAnimRate));
	mStartTimeNs = nowNs;
    mFrameAgeNs = 0;
	mCurrentFrame = 0;
	mCycleCrossings = 0;
    mRootDisplacement = 0;
	mPendingTiming = false;

    mNextBlendTrack = 0;
    mHasActiveTrackEffects = false;
}

static bool ReanimFullLast(ReanimLoopType loop)
{
	return loop == ReanimLoopType::REANIM_LOOP_FULL_LAST_FRAME ||
		loop == ReanimLoopType::REANIM_PLAY_ONCE_FULL_LAST_FRAME ||
		loop == ReanimLoopType::REANIM_PLAY_ONCE_FULL_LAST_FRAME_AND_HOLD;
}

static int FrameIntervals(const Reanimation& animation)
{
    return std::max(1, ReanimFullLast(animation.mLoopType) ? animation.mFrameCount : animation.mFrameCount - 1);
}

static void ConfigureFramePeriod(Reanimation& animation, std::int64_t requestedPeriod)
{
    const int intervals = FrameIntervals(animation);
    animation.mFramePeriodNs = requestedPeriod / intervals;
    if (animation.mFramePeriodNs <= 0) throw std::overflow_error("keyframe duration below one nanosecond");
    animation.mPeriodNs = ReanimClock::Product(animation.mFramePeriodNs, intervals);
    animation.mRootFrameScale = ReanimFullLast(animation.mLoopType) ? 1.0 :
        double(animation.mFrameCount) / intervals;
}

static void BindFramePosition(Reanimation& animation, std::int64_t nowNs,
    std::int64_t phaseNs)
{
    phaseNs = std::clamp<std::int64_t>(phaseNs, 0, animation.mPeriodNs);
    const auto q = animation.mFramePeriodNs;
    const auto frame = phaseNs / q;
    const auto remainder = phaseNs % q;
    const bool reverse = animation.mAnimRate < 0;
    animation.mCurrentFrame = int(frame + (reverse && remainder != 0));
    const auto age = reverse && remainder != 0 ? q - remainder : remainder;
    animation.mStartTimeNs = ReanimClock::Subtract(nowNs, age);
    animation.mFrameAgeNs = age;
}

static std::int64_t FramePhase(const Reanimation& animation, const ReanimFramePosition& position)
{
    const auto start = std::int64_t(position.frame) * animation.mFramePeriodNs;
    return animation.mAnimRate < 0 ? start - position.ageNs : start + position.ageNs;
}

static void FrameCoordinates(const Reanimation& animation, const ReanimFramePosition& position,
    int& before, double& fraction)
{
    before = position.frame;
    fraction = double(position.ageNs) / double(animation.mFramePeriodNs);
    if (animation.mAnimRate < 0 && position.ageNs != 0)
    {
        --before;
        fraction = 1.0 - fraction;
    }
    before = std::clamp(before, 0, FrameIntervals(animation));
}

void Reanimation::Seek(std::int64_t numerator, std::int64_t denominator)
{
    ++mPlaybackGeneration;
    const auto phase = std::clamp<std::int64_t>(ReanimClock::SignedMulDiv(numerator, mPeriodNs, denominator), 0, mPeriodNs);
    const auto now = (mStartTimeNs + mFrameAgeNs);
    BindFramePosition(*this, now, phase);
    mPendingTiming &= 2;
    mCycleCrossings = 0;
    mRootDisplacement = 0;
    mLastFrameNs = phase;
    mHasLastFrame = false;
}

void Reanimation::SeekRatio(float ratio)
{
    if (!std::isfinite(ratio)) throw std::out_of_range("nonfinite animation seek phase");
    ++mPlaybackGeneration;
    const double position = double(std::clamp(ratio, 0.0f, 1.0f)) * mPeriodNs;
    const auto phase = position >= double(mPeriodNs) ? mPeriodNs : std::int64_t(position);
    const auto now = (mStartTimeNs + mFrameAgeNs);
    BindFramePosition(*this, now, phase);
    mPendingTiming &= 2;
    mCycleCrossings = 0;
    mRootDisplacement = 0;
    mLastFrameNs = phase;
    mHasLastFrame = false;
}

void Reanimation::SynchronizePhase(const Reanimation& source)
{
    ++mPlaybackGeneration;
    const auto position = source.SamplePlayback();
    const auto phase = source.mFrameCount > 0 ?
        ReanimClock::SignedMulDiv(position.phaseNs, mPeriodNs, source.mPeriodNs) : 0;
    const auto now = (mStartTimeNs + mFrameAgeNs);
    BindFramePosition(*this, now, phase);
    mPendingTiming |= 1;
    mLastFrameNs = source.mFrameCount > 0 ?
        ReanimClock::SignedMulDiv(source.mLastFrameNs, mPeriodNs, source.mPeriodNs) : 0;
    mCycleCrossings = source.mCycleCrossings;
    mRootDisplacement = 0;
    mHasLastFrame = source.mHasLastFrame;
}

#if defined(_MSC_VER)
__declspec(noinline)
#else
__attribute__((noinline, cold))
#endif
static ReanimFramePosition SampleFrameSigned(const Reanimation& animation, std::int64_t age)
{
    const auto q = animation.mFramePeriodNs;
    const int intervals = FrameIntervals(animation);
    const bool reverse = animation.mAnimRate < 0;
    const bool looping = animation.mLoopType == REANIM_LOOP || animation.mLoopType == REANIM_LOOP_FULL_LAST_FRAME;
    auto phase = std::int64_t(animation.mCurrentFrame) * q;
    std::int64_t cycles = 0;
    ReanimClock::Advance(phase, cycles, animation.mPeriodNs, reverse ? -1 : 1, age);
    if (!looping && cycles != 0) return {0, cycles > 0 ? intervals : 0, 0};
    const auto frame = phase / q, remainder = phase % q;
    return {cycles, int(frame + (reverse && remainder != 0)),
        reverse && remainder != 0 ? q - remainder : remainder};
}

static ReanimFramePosition SampleFrameByDivision(const Reanimation& animation,
    std::int64_t nowNs, std::int64_t offsetNs)
{
    if (animation.mFrameCount <= 0) return {0, animation.mCurrentFrame, 0};
    const auto requested = ReanimClock::Add(nowNs, offsetNs);
    const auto age = animation.mAnimRate == 0 ? animation.mFrameAgeNs : ReanimClock::Subtract(requested, animation.mStartTimeNs);
    const auto q = animation.mFramePeriodNs;
    const int intervals = FrameIntervals(animation);
    const bool reverse = animation.mAnimRate < 0;
    const bool looping = animation.mLoopType == REANIM_LOOP || animation.mLoopType == REANIM_LOOP_FULL_LAST_FRAME;
    if (!reverse && age >= 0) {
        // Quotient/remainder advance any number of keyframes in one operation.
        // Keep a seek exactly at the endpoint until time actually advances.
        if (age == 0) return {0, animation.mCurrentFrame, 0};
        const auto elapsed = static_cast<unsigned long long>(age);
        const auto period = static_cast<unsigned long long>(q);
        const auto steps = elapsed / period;
        const auto remainder = elapsed % period;
        const auto frame = static_cast<unsigned long long>(animation.mCurrentFrame) + steps;
        if (frame < static_cast<unsigned long long>(intervals))
            return {0, int(frame), std::int64_t(remainder)};
        if (!looping) return {0, intervals, 0};
        const auto cycles = frame / static_cast<unsigned long long>(intervals);
        if (cycles > INT64_MAX) throw std::overflow_error("animation cycle overflow");
        return {std::int64_t(cycles), int(frame % static_cast<unsigned long long>(intervals)),
            std::int64_t(remainder)};
    }
    return SampleFrameSigned(animation, age);
}

ReanimFramePosition Reanimation::SampleFrameAt(std::int64_t nowNs, std::int64_t offsetNs) const
{
    // ConsumeTimeAt and all timing mutations publish a normalized frame cache.
    // Ordinary consumers of that same timestamp share it without another divide.
    if (offsetNs == 0 && mFrameCount > 0 &&
        (nowNs == (mStartTimeNs + mFrameAgeNs) || mAnimRate == 0))
        return {0, mCurrentFrame, mFrameAgeNs};
    return SampleFrameByDivision(*this, nowNs, offsetNs);
}

ReanimPlaybackPosition Reanimation::SamplePlayback(std::int64_t offsetNs) const
{
    const auto nowNs = (mStartTimeNs + mFrameAgeNs);
    return SamplePlaybackAt(nowNs, offsetNs);
}

ReanimPlaybackPosition Reanimation::SamplePlaybackAt(std::int64_t nowNs, std::int64_t offsetNs) const
{
    const auto position = SampleFrameAt(nowNs, offsetNs);
    return {position.cycles, FramePhase(*this, position)};
}

// The pose is evaluated when sampled. Only its expiry needs a tick.
void Reanimation::RefreshBlendDeadline(std::int64_t beforeNs, std::int64_t deltaNs)
{
    mNextBlendTrack = 0;
    std::int64_t next = 0;
    auto cursor = mTrackHead;
    while (cursor.slot != UINT32_MAX)
    {
        const auto entry = cursor;
        auto& node = trackStates[entry.slot];
        cursor = node.next;
        auto& track = node.state;
        auto& endNs = track.mBlendEndTimeNs;
        if (!endNs)
            continue;
        if (endNs <= beforeNs)
        {
            endNs = 0;
            if (track.IsDefault(!mKeepDisappearingFrames))
                RemoveTrack(entry);
            continue;
        }
        if (deltaNs)
            endNs = ReanimClock::Add(endNs, deltaNs);
        if (endNs && (!next || endNs < next))
        {
            next = endNs;
            mNextBlendTrack = static_cast<std::uint8_t>(entry.index + 1);
        }
    }
}

void Reanimation::RebaseTime(std::int64_t nowNs)
{
    const auto beforeNs = mStartTimeNs + mFrameAgeNs;
    const auto deltaNs = ReanimClock::Subtract(nowNs, beforeNs);
    mStartTimeNs = ReanimClock::Add(mStartTimeNs, deltaNs);
    if (deltaNs && mTrackCount)
    {
        if (mNextBlendTrack)
            RefreshBlendDeadline(beforeNs, deltaNs);
        if (mHasActiveTrackEffects)
        {
            for (auto entry = mTrackHead; entry.slot != UINT32_MAX; entry = entry.Next())
            {
                auto& attachments = trackStates[entry.slot].state.mAttachments;
                if (attachments)
                    AttachmentRebaseClock(attachments, beforeNs, nowNs);
            }
        }
    }
    mPendingTiming = false;
}

void Reanimation::ApplyRate(float rate)
{
    if (!std::isfinite(rate)) throw std::overflow_error("nonfinite animation rate");
    if (rate == mAnimRate) return;
    const auto now = (mStartTimeNs + mFrameAgeNs);
    const auto position = SampleFrameAt(now);
    const auto oldFramePeriod = mFramePeriodNs;
    const bool reverse = mAnimRate < 0;
    ConfigureFramePeriod(*this, rate == 0 || mFrameCount <= 0 ? mPeriodNs :
        ReanimClock::PeriodFromRate(mFrameCount, rate));
    // Convert only the age inside one keyframe. Avoid multiplying whole-cycle
    // phase by another whole-cycle period merely to cancel the frame count.
    std::uint64_t remainder;
    const auto converted = ReanimClock::MulDiv(position.ageNs, mFramePeriodNs,
        oldFramePeriod, &remainder);
    const auto frameStart = std::int64_t(position.frame) * mFramePeriodNs;
    const auto phase = reverse ? frameStart - std::int64_t(converted + (remainder != 0)) :
        frameStart + std::int64_t(converted);
    const auto lastFrame = mLastFrameNs / oldFramePeriod;
    const auto lastAge = mLastFrameNs % oldFramePeriod;
    mLastFrameNs = lastFrame * mFramePeriodNs +
        ReanimClock::SignedMulDiv(lastAge, mFramePeriodNs, oldFramePeriod);

    mAnimRate = rate;
    BindFramePosition(*this, now, phase);
}

void Reanimation::ChangeLoopType(ReanimLoopType loop)
{
    if (loop == mLoopType) return;
    const auto position = SamplePlayback();
    const auto oldPeriod = mPeriodNs;
    mLoopType = loop;
    ConfigureFramePeriod(*this, mFrameCount > 0 && mAnimRate != 0 ?
        ReanimClock::PeriodFromRate(mFrameCount, mAnimRate) : oldPeriod);
    const auto phase = ReanimClock::SignedMulDiv(position.phaseNs, mPeriodNs, oldPeriod);
    const auto now = (mStartTimeNs + mFrameAgeNs);
    BindFramePosition(*this, now, phase);
    mPendingTiming &= 2;
    mCycleCrossings = 0;
    mRootDisplacement = 0;
    mLastFrameNs = phase;
    mHasLastFrame = false;
    mLoopCount = 0;
    ++mPlaybackGeneration;
}

bool Reanimation::Advance(std::int64_t deltaNs)
{
    mPendingTiming = 0;
    return ConsumeTimeAt(ReanimClock::Add(mStartTimeNs + mFrameAgeNs, deltaNs));
}

static double GroundCycleDisplacement(const Reanimation& animation)
{
    if (animation.mFrameCount <= 1) return 0;
    const auto* track = animation.RootTrack();
    if (!track) return 0;
    const auto* keys = track->x;
    return (double(keys[animation.mFrameStart + animation.mFrameCount - 1]) -
        keys[animation.mFrameStart]) * animation.mRootFrameScale;
}

bool Reanimation::ConsumeTimeAt(std::int64_t nowNs)
{
    if (!mFrameCount) return false;
    const auto previousAge = mFrameAgeNs;
    const auto previousFrame = std::int64_t(mCurrentFrame) * mFramePeriodNs;
    mLastFrameNs = mAnimRate < 0 ? previousFrame - previousAge : previousFrame + previousAge;
    mHasLastFrame = true;
    // The keyframe usually spans several updates. Keep the endpoint, reverse
    // and cycle paths in the general sampler, including backward timestamps.
    if (mAnimRate > 0 && nowNs >= mStartTimeNs && mCurrentFrame < FrameIntervals(*this))
    {
        const auto elapsed = static_cast<std::uint64_t>(nowNs) - static_cast<std::uint64_t>(mStartTimeNs);
        if (elapsed < static_cast<std::uint64_t>(mFramePeriodNs))
        {
            mFrameAgeNs = static_cast<std::int64_t>(elapsed);
            mCycleCrossings = 0;
            return false;
        }
    }
    const auto frame = SampleFrameByDivision(*this, nowNs, 0);
    const auto phase = FramePhase(*this, frame);
    const auto crossed = frame.cycles;
    mCycleCrossings = crossed;
    if (frame.cycles != 0)
        mRootDisplacement += double(frame.cycles) * GroundCycleDisplacement(*this);
    const bool looping = mLoopType == REANIM_LOOP || mLoopType == REANIM_LOOP_FULL_LAST_FRAME;
    // A held endpoint has no advancing age. Its frame index no longer changes,
    // but its birth must follow now or the cached phase grows beyond the action.
    const bool heldEndpoint = !looping &&
        ((mAnimRate > 0 && frame.frame == FrameIntervals(*this)) ||
         (mAnimRate < 0 && frame.frame == 0));
    if (frame.frame != mCurrentFrame || frame.cycles != 0 || mAnimRate == 0 || heldEndpoint)
    {
        mCurrentFrame = frame.frame;
        mStartTimeNs = ReanimClock::Subtract(nowNs, frame.ageNs);
    }
    mFrameAgeNs = frame.ageNs;
    if (looping && crossed != 0)
    {
        if (crossed < -INT_MAX || crossed > INT_MAX) throw std::overflow_error("animation loop counter overflow");
        const auto loops = ReanimClock::Add(mLoopCount, crossed < 0 ? -crossed : crossed);
        if (loops > INT_MAX) throw std::overflow_error("animation loop counter overflow");
        mLoopCount = int(loops);
    }
    else if (!looping && ((mAnimRate > 0 && phase == mPeriodNs) || (mAnimRate < 0 && phase == 0)))
    {
        mLoopCount = 1;
        return mLoopType == REANIM_PLAY_ONCE || mLoopType == REANIM_PLAY_ONCE_FULL_LAST_FRAME;
    }
    return false;
}

double Reanimation::RootMotion(float scale, std::int64_t offsetNs) const
{
    const auto* track = RootTrack();
    return track ? SampleRootMotion(*track, scale, offsetNs) : 0;
}

double Reanimation::SampleRootMotion(const ReanimatorRootMotion& track, float scale, std::int64_t offsetNs) const
{
    if (mFrameCount <= 1) return 0;
    const auto* keys = track.x;
    const auto now = (mStartTimeNs + mFrameAgeNs);
    const auto position = SampleFrameAt(now, offsetNs);
    int frame; double fraction;
    FrameCoordinates(*this, position, frame, fraction);
    const double first = keys[mFrameStart];
    const double before = keys[mFrameStart + std::min(frame, mFrameCount - 1)];
    const double after = keys[mFrameStart + std::min(frame + 1, mFrameCount - 1)];
    const double cycle = double(keys[mFrameStart + mFrameCount - 1]) - first;
    const double local = (before - first + (after - before) * fraction) * mRootFrameScale;
    const double pending = double(position.cycles) * (cycle * mRootFrameScale);
    return (mRootDisplacement + pending + local) * scale;
}

double Reanimation::RootMotionClamped(float scale,
    float minimumVelocityPixelsPerSecond, std::int64_t offsetNs) const
{
    if (mFrameCount <= 1) return 0;
    const auto* track = RootTrack();
    if (!track) return 0;
    const auto* keys = track->x;
    const auto now = (mStartTimeNs + mFrameAgeNs);
    const auto position = SampleFrameAt(now, offsetNs);
    int frame; double fraction;
    FrameCoordinates(*this, position, frame, fraction);
    const int intervals = FrameIntervals(*this);
    const double minimum = double(minimumVelocityPixelsPerSecond) * double(mFramePeriodNs) / 1e9;
    double cyclePixels = 0, prefixPixels = 0, selectedPixels = 0;
    for (int i = 0; i < intervals; ++i)
    {
        const double delta = double(keys[mFrameStart + std::min(i + 1, mFrameCount - 1)]) - keys[mFrameStart + i];
        const double displacement = std::max(delta * mRootFrameScale * scale, minimum);
        cyclePixels += displacement;
        if (i < frame) prefixPixels += displacement;
        else if (i == frame) selectedPixels = displacement;
    }
    // Only the chocolate snail uses the per-interval minimum. Its crawl has a
    // nonzero authored ground displacement; scale the physical completed root
    // base into this curve rather than retaining a lifetime cycle counter.
    const double normalizedCycle = (double(keys[mFrameStart + mFrameCount - 1]) -
        keys[mFrameStart]) * mRootFrameScale;
    if (normalizedCycle == 0)
    {
        if (cyclePixels != 0)
            throw std::logic_error("clamped root requires a nonzero authored cycle displacement");
        return prefixPixels + selectedPixels * fraction;
    }
    const double completed = (mRootDisplacement / normalizedCycle) * cyclePixels;
    return completed + double(position.cycles) * cyclePixels + prefixPixels + selectedPixels * fraction;
}

ReanimEventInterval Reanimation::EventsThisStep() const
{
    const auto current = mFrameCount ? FramePhase(*this, {0, mCurrentFrame, mFrameAgeNs}) : 0;
    return {*this, current};
}

// Half-open intervals: forward [previous,current), reverse (current,previous].
// Return signed multiplicity; callers can dispatch each occurrence after a large step.
static std::int64_t CountTimedEvents(const Reanimation& animation, std::int64_t phase,
    std::int64_t numerator, std::int64_t denominator)
{
    if (!animation.mHasLastFrame || animation.mFrameCount <= 0)
        return 0;
    if (numerator < 0 || denominator <= 0 || numerator > denominator)
        throw std::out_of_range("animation event phase");
    const auto period = animation.mPeriodNs;
    const auto threshold = ReanimClock::CeilMulDiv(numerator, period, denominator);
    return ReanimClock::EventCount(animation.mLastFrameNs, 0, phase, animation.mCycleCrossings, period, threshold);
}

std::int64_t ReanimEventInterval::Count(std::int64_t numerator, std::int64_t denominator) const
{
    return CountTimedEvents(animation, currentNs, numerator, denominator);
}

bool ReanimEventInterval::Crossed(float fraction) const
{
    TOD_ASSERT(fraction >= 0.0f && fraction <= 1.0f);
    return Count(ReanimClock::EventNumerator(fraction), ReanimClock::EventScale) != 0;
}

std::int64_t Reanimation::TimedEventCount(std::int64_t numerator, std::int64_t denominator) const
{
    const auto phase = FramePhase(*this, {0, mCurrentFrame, mFrameAgeNs});
    return CountTimedEvents(*this, phase, numerator, denominator);
}

//0x471BC0
// GOTY @Patoke: 0x4761C0
bool Reanimation::PrepareLiveAt(std::int64_t nowNs)
{
    bool finished = false;
    if (nowNs != mStartTimeNs + mFrameAgeNs)
    {
        finished = ConsumeTimeAt(nowNs);
        mPendingTiming |= 2;
    }
    mPendingTiming |= 1;
    return finished;
}

bool ReanimationHolder::PrepareTimeAt(ReanimationID id, std::int64_t nowNs)
{
    auto* animation = Find(id);
    return animation && animation->PrepareLiveAt(nowNs);
}

bool Reanimation::PrepareTimeAt(std::int64_t nowNs)
{
    return PrepareLiveAt(nowNs);
}

bool Reanimation::AdvanceLiveAt(std::int64_t nowNs, std::uint64_t& deltaNs)
{
    const bool newTime = nowNs != mStartTimeNs + mFrameAgeNs;
    // A pose prepared earlier in this tick already consumed its endpoint.
    const bool finished = (!(mPendingTiming & 1) || newTime) ? ConsumeTimeAt(nowNs) :
        mLoopCount > 0 && (mLoopType == REANIM_PLAY_ONCE || mLoopType == REANIM_PLAY_ONCE_FULL_LAST_FRAME);
    if (!(mPendingTiming & 2) && !newTime)
        deltaNs = 0;
    mPendingTiming = 0;
    if (mNextBlendTrack && ReadTrack(mNextBlendTrack - 1).mBlendEndTimeNs <= nowNs)
        RefreshBlendDeadline(nowNs);
    return finished;
}

bool Reanimation::AdvanceAt(std::int64_t nowNs, std::uint64_t& deltaNs)
{
    return mFrameCount && AdvanceLiveAt(nowNs, deltaNs);
}

bool Reanimation::UpdateTrackEffects(ReanimatorTrackInstance& track)
{
    const float shake = track.mShakeOverride;
    if (shake != 0.0f)
    {
        track.mShakeX = RandRangeFloat(-shake, shake);
        track.mShakeY = RandRangeFloat(-shake, shake);
    }
    return shake != 0.0f;
}

void ReanimationHolder::UpdateSlot(unsigned slot, std::int64_t nowNs, std::uint64_t deltaNs)
{
    if ((*this)[slot].UpdateAt(nowNs, deltaNs))
        Release(slot < Capacity ? slot : PackedID(slot));
}

bool Reanimation::UpdateAt(std::int64_t nowNs, std::uint64_t deltaNs)
{
    if (!mFrameCount) return false;
    const bool finished = AdvanceLiveAt(nowNs, deltaNs);
    if (mHasActiveTrackEffects)
        UpdateActiveTracks(nowNs, deltaNs);
    return finished;
}

void Reanimation::UpdateActiveTracks(std::int64_t nowNs, std::uint64_t deltaNs)
{
    mHasActiveTrackEffects = false;
    auto cursor = mTrackHead;
    while (cursor.slot != UINT32_MAX)
    {
        const auto entry = cursor;
        auto& node = trackStates[entry.slot];
        cursor = node.next;
        auto& state = node.state;
        const bool shaking = UpdateTrackEffects(state);
        if (state.mAttachments)
        {
            SexyTransform2D overlay;
            GetAttachmentOverlayMatrix(entry.index, overlay);
            AttachmentUpdateAndSetMatrixAt(state.mAttachments, overlay, nowNs, deltaNs);
        }
        if (shaking || state.mAttachments)
            mHasActiveTrackEffects = true;
        else if (state.IsDefault(!mKeepDisappearingFrames))
            RemoveTrack(entry);
    }
}

void Reanimation::RebuildTrackActivity()
{
    RefreshBlendDeadline(mStartTimeNs + mFrameAgeNs);
    mHasActiveTrackEffects = false;
    for (auto entry = mTrackHead; entry.slot != UINT32_MAX; entry = entry.Next())
    {
        const auto& track = trackStates[entry.slot].state;
        if (track.mShakeOverride != 0.0f || track.mAttachments)
        {
            mHasActiveTrackEffects = true;
            break;
        }
    }
}

//0x471E50
static inline void InterpolatePose(auto& pose, const ReanimatorSourceTransform& before,
    const ReanimatorSourceTransform& after, float fraction)
{
#if defined(_M_X64) || defined(__SSE2__)
    if constexpr (std::is_same_v<decltype(pose), ReanimatorBlendTransform&>)
    {
        // Blend starts write the seven numeric channels for every visible
        // track. Replace the packed cel/slot lane before any arithmetic.
        static_assert(offsetof(ReanimatorSourceTransform, mScaleX) == 16);
        static_assert(offsetof(ReanimatorSourceTransform, mAlpha) == 28);
        const auto interpolate = [t = _mm_set1_ps(fraction)](__m128 a, __m128 b) {
            return _mm_add_ps(a, _mm_mul_ps(t, _mm_sub_ps(b, a)));
        };
        const auto loadScale = [](const ReanimatorSourceTransform& source) {
            __m128 lanes;
            const auto* bytes = reinterpret_cast<const std::byte*>(&source);
            std::memcpy(&lanes, bytes + offsetof(ReanimatorSourceTransform, mScaleX), sizeof(lanes));
            return _mm_shuffle_ps(lanes, lanes, _MM_SHUFFLE(3, 3, 1, 0));
        };
        __m128 left, right;
        std::memcpy(&left, &before, sizeof(left));
        std::memcpy(&right, &after, sizeof(right));
        const auto position = interpolate(left, right);
        const auto scale = interpolate(loadScale(before), loadScale(after));
        auto* bytes = reinterpret_cast<std::byte*>(&pose);
        std::memcpy(bytes, &position, sizeof(position));
        std::memcpy(bytes + offsetof(ReanimatorBlendTransform, mScaleX), &scale, 2 * sizeof(float));
        pose.mAlpha = _mm_cvtss_f32(_mm_shuffle_ps(scale, scale, _MM_SHUFFLE(3, 3, 3, 3)));
        return;
    }
#endif
    pose.mTransX = FloatLerp(before.mTransX, after.mTransX, fraction);
    pose.mTransY = FloatLerp(before.mTransY, after.mTransY, fraction);
    pose.mSkewX = FloatLerp(before.mSkewX, after.mSkewX, fraction);
    pose.mSkewY = FloatLerp(before.mSkewY, after.mSkewY, fraction);
    pose.mScaleX = FloatLerp(before.mScaleX, after.mScaleX, fraction);
    pose.mScaleY = FloatLerp(before.mScaleY, after.mScaleY, fraction);
    pose.mAlpha = FloatLerp(before.mAlpha, after.mAlpha, fraction);
}

static inline void ApplyActiveBlend(auto& pose, const ReanimatorTrackInstance& track, std::int64_t now)
{
    if (!track.mBlendEndTimeNs || track.mBlendEndTimeNs <= now)
        return;

    const auto& previous = track.mBlendTransform;
    const float factor = float(track.mBlendEndTimeNs - now) / float(track.mBlendDurationNs);
    pose.mTransX = FloatLerp(pose.mTransX, previous.mTransX, factor);
    pose.mTransY = FloatLerp(pose.mTransY, previous.mTransY, factor);
    pose.mScaleX = FloatLerp(pose.mScaleX, previous.mScaleX, factor);
    pose.mScaleY = FloatLerp(pose.mScaleY, previous.mScaleY, factor);
    pose.mAlpha = FloatLerp(pose.mAlpha, previous.mAlpha, factor);

    // The original discards an angle outside the half-turn window instead of wrapping it.
    const auto blendAngle = [factor](float current, float old) {
        if (old > current + 180.0f || old < current - 180.0f)
            old = current;
        return FloatLerp(current, old, factor);
    };
    pose.mSkewX = blendAngle(pose.mSkewX, previous.mSkewX);
    pose.mSkewY = blendAngle(pose.mSkewY, previous.mSkewY);
}

//0x471F90
// GOTY @Patoke: 0x476580
void Reanimation::GetCurrentTransform(int theTrackIndex, ReanimatorTransform* theTransformCurrent, const ReanimatorFrameTime* theFrameTime)
{
	ReanimatorFrameTime aFrameTime;
	if (theFrameTime == nullptr)
	{
		GetFrameTime(&aFrameTime);
		theFrameTime = &aFrameTime;
	}
	GetTransformAtTime(theTrackIndex, theTransformCurrent, theFrameTime);  // 结合两帧之间的自然补间取得基础变换
    if (mNextBlendTrack && theTransformCurrent->mFrame >= 0)
        ApplyActiveBlend(*theTransformCurrent, ReadTrack(theTrackIndex), mStartTimeNs + mFrameAgeNs);
}

//0x472020
void Reanimation::GetTransformAtTime(int theTrackIndex, ReanimatorTransform* theTransform, const ReanimatorFrameTime* theFrameTime)
{
	auto* const definition = Definition();
	TOD_ASSERT(theTrackIndex >= 0 && theTrackIndex < definition->mTracks.count);
    const auto& tracks = definition->mTracks;
    const auto& aTransBefore = tracks.Frame(theFrameTime->mAnimFrameBeforeInt)[theTrackIndex];
    const auto& aTransAfter = tracks.Frame(theFrameTime->mAnimFrameAfterInt)[theTrackIndex];
    const auto* text = tracks.tracks[theTrackIndex].mText;
    InterpolatePose(*theTransform, aTransBefore, aTransAfter, theFrameTime->mFraction);
	theTransform->mImageSlot = aTransBefore.mImageSlot;
    theTransform->mFont = text ? text[theFrameTime->mAnimFrameBeforeInt].mFont : nullptr;
    theTransform->mText = text ? text[theFrameTime->mAnimFrameBeforeInt].mText : nullptr;

	if (aTransBefore.mFrame != -1.0f && aTransAfter.mFrame == -1.0f && theFrameTime->mFraction > 0.0f && ReadTrack(theTrackIndex).mTruncateDisappearingFrames)
		theTransform->mFrame = -1.0f;  // 当从一个非空白帧过渡至空白帧时，若轨道设置了截断消失帧，则删去过渡的过程
	else
		theTransform->mFrame = aTransBefore.mFrame;
}

//0x4720F0
void Reanimation::MatrixFromTransform(const ReanimatorTransform& theTransform, SexyMatrix3& theMatrix)
{
    // Evaluate each skew axis once; sin/cos share their angle reduction.
    // The resulting transform is reused for all four image corners.
	float aSkewX = -DEG_TO_RAD(theTransform.mSkewX);
	float aSkewY = -DEG_TO_RAD(theTransform.mSkewY);

    float sinX,cosX,sinY,cosY;
    FastSinCos(aSkewX, sinX, cosX);
    if (aSkewY == aSkewX)
    {
        sinY = sinX;
        cosY = cosX;
    }
    else
        FastSinCos(aSkewY, sinY, cosY);
	theMatrix.m00 = cosX * theTransform.mScaleX;
	theMatrix.m10 = -sinX * theTransform.mScaleX;
	theMatrix.m20 = 0.0f;
	theMatrix.m01 = sinY * theTransform.mScaleY;
	theMatrix.m11 = cosY * theTransform.mScaleY;
	theMatrix.m21 = 0.0f;
	theMatrix.m02 = theTransform.mTransX;
	theMatrix.m12 = theTransform.mTransY;
	theMatrix.m22 = 1.0f;
}

static unsigned TextureRow(const FactoredAppearance::Axis* axes, unsigned image, int track)
{
    if (!axes)
        return image;
    const auto axis = axes[track];
    return axis.radix == 1 ? 0 : (image / axis.stride) % axis.radix;
}

static TextureSource AnimationTexture(const ReanimatorDefinition& definition, unsigned row,
    FilterEffect filter)
{
    auto* texture = definition.AtlasForRow(row);
    if (!texture)
        throw std::logic_error("reanimation appearance atlas is not uploaded");

    static constexpr std::uint32_t flags[] = {
        0, std::uint32_t(GpuImageColorFilter::WashedOut),
        std::uint32_t(GpuImageColorFilter::LessWashedOut),
        std::uint32_t(GpuImageColorFilter::White)
    };
    return {texture, flags[static_cast<int>(filter) + 1]};
}

static bool ApplyTrackAlpha(Color& color, float alpha)
{
    if (alpha != 1.0f)
        color.mAlpha = FloatRoundToInt(alpha * color.mAlpha);
    color.mAlpha = ClampInt(color.mAlpha, 0, 255);
    return color.mAlpha > 0;
}

static Color TrackLayerColor(Color layer, int alpha)
{
    layer.mAlpha = ColorComponentMultiply(layer.mAlpha, alpha);
    return layer;
}

#if defined(PVZ_GPU_RECTANGLES)
static RectanglePose TrackPose(const SexyTransform2D& overlay, const auto& pose, float dx, float dy)
{
    const float x = overlay.m00 * pose.mTransX + overlay.m01 * pose.mTransY + overlay.m02 + dx;
    const float y = overlay.m10 * pose.mTransX + overlay.m11 * pose.mTransY + overlay.m12 + dy;
    return {x, y, pose.mSkewX, pose.mSkewY, pose.mScaleX, pose.mScaleY};
}
#endif

// Sample once for a range. Resolve texture overrides only after rejecting
// hidden keyframes and fully transparent tracks.
struct Reanimation::DrawContext
{
    const ReanimatorDefinition* definition;
    const FactoredAppearance::Axis* axes;
    std::uint32_t image;
    Color whiteTint;
    const ReanimatorFrameTime& frame;
    const ReanimatorSourceTransform* before;
    const ReanimatorSourceTransform* after;
    const ReanimatorTrackInstance& defaults;

    DrawContext(const Reanimation& animation, const ReanimatorFrameTime& time)
        : definition(animation.Definition()),
          axes(animation.ImageVariant() == 0 || animation.mHasCustomDefinition ? nullptr :
              FactoredAppearance::Get(static_cast<unsigned>(animation.mReanimationType)).tracks),
          image(animation.ImageVariant()), whiteTint(ColorsMultiply(Color::White, animation.mColorOverride)), frame(time),
          before(definition ? definition->mTracks.Frame(time.mAnimFrameBeforeInt) : nullptr),
          after(definition ? definition->mTracks.Frame(time.mAnimFrameAfterInt) : nullptr),
          defaults(animation.DefaultTrack())
    {
    }
};

bool Reanimation::DrawTrack(Graphics* g, int index, const ReanimatorFrameTime* time)
{
    ReanimatorFrameTime frame;
    if (!time)
    {
        GetFrameTime(&frame);
        time = &frame;
    }
    const DrawContext context(*this, *time);
    return context.before[index].mFrame >= 0 && DrawSampledTrack(g, index, context, ReadTrack(index));
}

bool Reanimation::DrawSampledTrack(Graphics* g, int theTrackIndex, const DrawContext& context,
    const ReanimatorTrackInstance& state)
{
    const auto* definition = context.definition;
    const auto* theFrameTime = &context.frame;
    const auto* aTrackInstance = &state;
    const auto& aBefore = context.before[theTrackIndex];
    const auto& aAfter = context.after[theTrackIndex];
    // Frame/image/text metadata comes from the preceding keyframe even during
	// blending. Reject invisible/control tracks before interpolating transforms.
    if (aAfter.mFrame == -1 && theFrameTime->mFraction > 0.0f && aTrackInstance->mTruncateDisappearingFrames)
        return false;
	const auto aSlot = aBefore.mImageSlot;
	const bool aHasImage = aSlot != 0;
    const ReanimatorFrameText* text = nullptr;
    if (!aHasImage)
    {
        const auto* labels = definition->mTracks.tracks[theTrackIndex].mText;
        if (labels)
        {
            const auto& label = labels[theFrameTime->mAnimFrameBeforeInt];
            if (label.mFont && label.mText)
                text = &label;
        }
        if (!text && !ReanimRenderSemantics::IsFullscreenTrack(
                static_cast<ReanimTrackId>(ReanimatorTrackIdAt(mReanimationType, theTrackIndex))))
            return false;
    }
    ReanimatorTransform aTransform;
    InterpolatePose(aTransform, aBefore, aAfter, theFrameTime->mFraction);
    ApplyActiveBlend(aTransform, *aTrackInstance, mStartTimeNs + mFrameAgeNs);

	Color aColor = aTrackInstance->mTrackColor;
	if (!aTrackInstance->mIgnoreColorOverride)  // 除非轨道无视动画的覆写颜色
	{
		aColor = aColor == Color::White ? context.whiteTint : ColorsMultiply(aColor, mColorOverride);  // 将轨道颜色与动画的覆写颜色进行正片叠底混合
	}
	if (g->mColorizeImages)  // 若 Graphics 着色
	{
		aColor = ColorsMultiply(aColor, g->mColor);  // 将颜色再与 Graphics 的颜色进行正片叠底混合
	}
	if (!ApplyTrackAlpha(aColor, aTransform.mAlpha))
		return false;
	const ReanimRegion* aImageRect = nullptr;
    unsigned appearanceRow = 0;
    unsigned regionIndex = 0;
	if (aHasImage)
	{
        appearanceRow = TextureRow(context.axes, context.image, theTrackIndex);
        regionIndex = aSlot + appearanceRow;
        TOD_ASSERT(regionIndex < definition->mImageRegionCount);
        aImageRect = &definition->mImageRects[regionIndex];
		// Blank appearances keep attachments visible, but fully transparent
		// tracks above still report hidden. Neither case needs a matrix.
		if (aImageRect->mWidth == 0 || aImageRect->mHeight == 0)
			return true;
	}

	Color aExtraAdditiveColor, aExtraOverlayColor;
	if (mEnableExtraAdditiveDraw)
		aExtraAdditiveColor = TrackLayerColor(mExtraAdditiveColor, aColor.mAlpha);
	if (mEnableExtraOverlayDraw)
		aExtraOverlayColor = TrackLayerColor(mExtraOverlayColor, aColor.mAlpha);

	Rect aClipRect = g->mClipRect;
	if (aTrackInstance->mIgnoreClipRect)  // 如果轨道无视裁剪矩形
	{
		aClipRect = Rect(0, 0, BOARD_WIDTH, BOARD_HEIGHT);  // 裁剪矩形重置为屏幕矩形
	}

    float offsetX, offsetY;
    if (aHasImage)
	{
        offsetX = aImageRect->mOffsetX;
        offsetY = aImageRect->mOffsetY;
	}
	else if (text)  // 如果存在字体且文本不为空
	{
        offsetX = -text->mFont->StringWidth(text->mText) * 0.5f;
        offsetY = text->mFont->mAscent;
	}
	else
	{
		// Fullscreen fills destination space. Its authored rotation, scale and
		// position never participate, so skip their interpolation-to-matrix
		// conversion and trigonometry entirely.
		Color aOldColor = g->mColor;
		g->mColor = aColor;
		g->FillRect(-g->mTransX, -g->mTransY,
			g->mDestImage->mWidth, g->mDestImage->mHeight);
		g->mColor = aOldColor;
		return true;
	}

    const auto& overlay = mOverlayMatrix;
    const float drawOffsetX = aTrackInstance->mShakeX + g->mTransX - 0.5f;
    const float drawOffsetY = aTrackInstance->mShakeY + g->mTransY - 0.5f;
    SexyMatrix3 aMatrix;
#if defined(PVZ_GPU_RECTANGLES)
    const bool instance = aHasImage && g->mDestImage &&
        g->mDestImage->IsGpuDrawTarget() &&
        g->mDestImage->mRenderOwner->mTransformStack.empty();
    if (!instance)
#endif
    {
        SexyMatrix3 local;
        MatrixFromTransform(aTransform, local);
        const float tx = local.m00 * offsetX + local.m01 * offsetY + local.m02;
        const float ty = local.m10 * offsetX + local.m11 * offsetY + local.m12;
        aMatrix.m00 = overlay.m00 * local.m00 + overlay.m01 * local.m10;
        aMatrix.m01 = overlay.m00 * local.m01 + overlay.m01 * local.m11;
        aMatrix.m02 = overlay.m00 * tx + overlay.m01 * ty + overlay.m02;
        aMatrix.m10 = overlay.m10 * local.m00 + overlay.m11 * local.m10;
        aMatrix.m11 = overlay.m10 * local.m01 + overlay.m11 * local.m11;
        aMatrix.m12 = overlay.m10 * tx + overlay.m11 * ty + overlay.m12;
        aMatrix.m20 = overlay.m20 * local.m00 + overlay.m21 * local.m10;
        aMatrix.m21 = overlay.m20 * local.m01 + overlay.m21 * local.m11;
        aMatrix.m22 = overlay.m20 * tx + overlay.m21 * ty + overlay.m22;
        SexyMatrix3Translation(aMatrix, drawOffsetX, drawOffsetY);  // 轨道震动及 g 的影响
    }

	if (aHasImage)
	{
		const TextureRegion& aSrcRect = *aImageRect;
		auto* aTexture = definition->AtlasForRow(appearanceRow);
        const auto external = definition->mExternalRegionBegin;
        if (external && regionIndex >= external)
        {
            const auto id = GeneratedDefinitions::ExternalTextureIds[definition->mExternalBindingOffset +
                (regionIndex - external)];
            if (id)
                aTexture = GeneratedDefinitions::ExternalTextures[id - 1];
        }
		if (!aTexture)
			throw std::logic_error("reanimation appearance atlas is not uploaded");
		TextureSource source{aTexture,0};
		static constexpr std::uint32_t filterFlags[] = {
			0, std::uint32_t(GpuImageColorFilter::WashedOut),
			std::uint32_t(GpuImageColorFilter::LessWashedOut),
			std::uint32_t(GpuImageColorFilter::White)
		};
		if (mFilterEffect != FilterEffect::FILTER_EFFECT_NONE)
		{
			source.mSamplingFlags = (source.mSamplingFlags & ~0x30000000u) |
				filterFlags[static_cast<int>(mFilterEffect) + 1];
		}
        const auto drawImage = [&](const Color& tint, int mode) {
#if defined(PVZ_GPU_RECTANGLES)
            if (instance)
            {
                auto& render = *g->mDestImage->mRenderOwner;
                const Rect* clip = aClipRect == Rect(0,0,BOARD_WIDTH,BOARD_HEIGHT) ? nullptr : &aClipRect;
                MappedRectangleRun run;
                Image* target = g->mDestImage == App::ddInterface->mScreenImage ? nullptr : g->mDestImage;
                if (render.BeginRectangleRun(run, source, clip, mode, false, clip != nullptr, target))
                {
                    WriteRectangleLayers(run, TrackPose(overlay, aTransform, drawOffsetX, drawOffsetY),
                        overlay.m00, overlay.m01, overlay.m10, overlay.m11, aSrcRect, offsetX, offsetY,
                        tint.ToInt());
                    render.mRenderer->EndRectangleRun(run);
                }
                return;
            }
#endif
            TodBltMatrix(g,source,aMatrix,aClipRect,tint,mode,aSrcRect,false);
        };
        drawImage(aColor,g->mDrawMode);
        if (mEnableExtraAdditiveDraw)
            drawImage(aExtraAdditiveColor,Graphics::DRAWMODE_ADDITIVE);
        if (mEnableExtraOverlayDraw)
        {
            source.mSamplingFlags = (source.mSamplingFlags & ~0x30000000u) |
                std::uint32_t(GpuImageColorFilter::White);
            drawImage(aExtraOverlayColor,Graphics::DRAWMODE_NORMAL);
        }
	}
	else if (text)  // 如果不存在图像但存在文本
	{
		TodDrawStringMatrix(g, text->mFont, aMatrix, text->mText, aColor);
		if (mEnableExtraAdditiveDraw)
		{
			int aOldMode = g->mDrawMode;  // 备份绘制模式
			g->mDrawMode = Graphics::DRAWMODE_ADDITIVE;
			TodDrawStringMatrix(g, text->mFont, aMatrix, text->mText, aExtraAdditiveColor);
			g->mDrawMode = aOldMode;  // 还原绘制模式
		}
	}
	return true;
}

ReanimCanvas Reanimation::TrackCanvas(unsigned imageSlot) const
{
    const auto& region = Definition()->mImageRects[imageSlot];
    if (mHasCustomDefinition)
        return {region.mWidth, region.mHeight};
    return GeneratedDefinitions::CanvasFor(static_cast<unsigned>(mReanimationType), imageSlot, region);
}

//0x472C00
void Reanimation::GetTrackMatrix(int theTrackIndex, SexyTransform2D& theMatrix)
{
	const auto* aTrackInstance = &ReadTrack(theTrackIndex);
	ReanimatorTransform aTransform;
	GetCurrentTransform(theTrackIndex, &aTransform);
	int aImageFrame = FloatRoundToInt(aTransform.mFrame);
	const auto canvas = TrackCanvas(aTransform.mImageSlot);

	theMatrix.LoadIdentity();
	if (canvas.width != 0 && aImageFrame >= 0)
	{
		SexyMatrix3Translation(theMatrix, canvas.CenterX(), canvas.CenterY());
	}
	else if (aTransform.mFont != nullptr && aTransform.mText != nullptr)
		SexyMatrix3Translation(theMatrix, 0.0f, aTransform.mFont->mAscent);

	SexyTransform2D aTransformMatrix;
	MatrixFromTransform(aTransform, aTransformMatrix);
	SexyMatrix3Multiply(theMatrix, aTransformMatrix, theMatrix);  // 以动画变换矩阵作用 theMatrix
	SexyMatrix3Multiply(theMatrix, mOverlayMatrix, theMatrix);  // 以动画覆写矩阵作用 theMatrix
	SexyMatrix3Translation(theMatrix, aTrackInstance->mShakeX - 0.5f, aTrackInstance->mShakeY - 0.5f);  // 轨道震动的影响
}

//0x472D90
void Reanimation::GetFrameTime(ReanimatorFrameTime* theFrameTime)
{
	auto* const definition = Definition();
	TOD_ASSERT(mFrameStart + mFrameCount <= definition->mTracks.frameCount);
    const auto now = (mStartTimeNs + mFrameAgeNs);
    const auto position = SampleFrameAt(now);
    int frame; double fraction;
    FrameCoordinates(*this, position, frame, fraction);
    theFrameTime->mFraction = float(fraction);
	theFrameTime->mAnimFrameBeforeInt = mFrameStart + static_cast<int>(frame);
	if (theFrameTime->mAnimFrameBeforeInt >= mFrameStart + mFrameCount - 1)  // 如果当前处于结束的一帧
	{
		theFrameTime->mAnimFrameBeforeInt = mFrameStart + mFrameCount - 1;
		theFrameTime->mAnimFrameAfterInt = theFrameTime->mAnimFrameBeforeInt;  // 将前、后的整数帧均赋值为最后一帧
	}
	else
		theFrameTime->mAnimFrameAfterInt = theFrameTime->mAnimFrameBeforeInt + 1;  // 后一整数帧等于前一整数帧的后一帧
	TOD_ASSERT(theFrameTime->mAnimFrameBeforeInt >= 0 && theFrameTime->mAnimFrameAfterInt < definition->mTracks.frameCount);
}

//0x472E40

void Reanimation::Draw(Graphics* g)
{
    const auto* definition = Definition();
    if (!definition || !definition->mTracks.count)
        return;
    const ReanimRange all{0, static_cast<std::uint8_t>(definition->mTracks.count)};
    ReanimatorFrameTime frame;
    GetFrameTime(&frame);
    auto cursor = mTrackHead;
    DrawRanges(g, {&all, 1}, frame, cursor);
}

void Reanimation::DrawRanges(Graphics* g, std::span<const ReanimRange> ranges)
{
    auto cursor = mTrackHead;
    DrawRanges(g, ranges, cursor);
}

void Reanimation::DrawRanges(Graphics* g, std::span<const ReanimRange> ranges, ReanimTrackEntry& cursor)
{
    if (ranges.empty())
        return;
    auto* const definition = Definition();
    if (!definition || !definition->mTracks.count)
        return;
    ReanimatorFrameTime frame;
    GetFrameTime(&frame);
    DrawRanges(g, ranges, frame, cursor);
}

void Reanimation::DrawRanges(Graphics* g, std::span<const ReanimRange> ranges, const ReanimatorFrameTime& frame, ReanimTrackEntry& cursor)
{
    if (ranges.empty())
        return;
    const DrawContext context(*this, frame);
    if (!context.definition)
        return;
#if defined(PVZ_GPU_RECTANGLES)
    // A normal track may be grouped until the next stateful track or material change.
    auto* render = g->mDestImage && g->mDestImage->IsGpuDrawTarget() &&
        g->mDestImage->mRenderOwner->mTransformStack.empty() ? g->mDestImage->mRenderOwner : nullptr;
    const auto& definition = *context.definition;
    const Rect* clip = g->mClipRect == Rect(0, 0, BOARD_WIDTH, BOARD_HEIGHT) ? nullptr : &g->mClipRect;
    const Color tint = g->mColorizeImages ? ColorsMultiply(context.whiteTint, g->mColor) : context.whiteTint;
    const float dx = g->mTransX - 0.5f;
    const float dy = g->mTransY - 0.5f;
    TextureSource atlas;
    if (render && !definition.mExternalRegionBegin && !definition.mSplitAtlas && definition.mTexture)
        atlas = AnimationTexture(definition, 0, mFilterEffect);

    // Close the writable range before another draw can use the frame buffer.
    MappedRectangleRun run;
    TextureSource material = atlas;
    const Color* additive = mEnableExtraAdditiveDraw ? &mExtraAdditiveColor : nullptr;
    const auto finishRun = [&]() {
        if (run.next)
            render->mRenderer->EndRectangleRun(run);
    };
#else
    const auto finishRun = []() {};
#endif
    const auto drawOrdinary = [&](int track) {
        const auto& before = context.before[track];
        if (before.mFrame < 0)
            return;
#if defined(PVZ_GPU_RECTANGLES)
        if (render && before.mImageSlot && !mEnableExtraOverlayDraw && !definition.mExternalRegionBegin)
        {
            const auto& after = context.after[track];
            if (after.mFrame == -1 && frame.mFraction > 0.0f && !mKeepDisappearingFrames)
                return;
            const auto row = TextureRow(context.axes, context.image, track);
            const auto index = before.mImageSlot + row;
            TOD_ASSERT(index < definition.mImageRegionCount);
            const auto& region = definition.mImageRects[index];
            if (!region.mWidth || !region.mHeight)
                return;

            ReanimatorTransform pose;
            InterpolatePose(pose, before, after, frame.mFraction);
            Color color = tint;
            if (!ApplyTrackAlpha(color, pose.mAlpha))
                return;
            if (!atlas.mTexture)
            {
                const auto source = AnimationTexture(definition, row, mFilterEffect);
                if (material.mTexture != source.mTexture || material.mSamplingFlags != source.mSamplingFlags)
                {
                    finishRun();
                    material = source;
                }
            }
            if (run.next && run.next == run.end)
                finishRun();
            if (!run.next && !render->BeginRectangleRun(run, material, clip, g->mDrawMode,
                    mEnableExtraAdditiveDraw, clip != nullptr,
                    g->mDestImage == App::ddInterface->mScreenImage ? nullptr : g->mDestImage))
            {
                DrawSampledTrack(g, track, context, context.defaults);
                return;
            }
            const auto& overlay = mOverlayMatrix;
            const auto extra = additive ? TrackLayerColor(*additive, color.mAlpha).ToInt() : 0u;
            WriteRectangleLayers(run, TrackPose(overlay, pose, dx, dy),
                overlay.m00, overlay.m01, overlay.m10, overlay.m11, region, region.mOffsetX, region.mOffsetY,
                color.ToInt(), additive != nullptr, extra);
            return;
        }
#endif
        finishRun();
        DrawSampledTrack(g, track, context, context.defaults);
    };
    const auto draw = [&](int begin, int end) {
        if (begin >= end)
            return;
        while (cursor.index < begin)
            cursor = cursor.Next();

        for (int track = begin; track < end; ++track)
        {
            if (track != cursor.index)
            {
                drawOrdinary(track);
                continue;
            }
            finishRun();
            const auto& node = trackStates[cursor.slot];
            cursor = node.next;
            const auto& state = node.state;
            const bool drawn = context.before[track].mFrame >= 0 && DrawSampledTrack(g, track, context, state);
            const auto& attachment = state.mAttachments;
            if (attachment.reanim != AttachReanimID::None)
                DrawAttachedReanims(attachment.reanim, g, !drawn);
            if (attachment.particle != AttachParticleID::None)
                DrawAttachedParticles(attachment.particle, g, !drawn, mStartTimeNs + mFrameAgeNs);
        }
        finishRun();
    };

    // All tracks are present in the default look, including texture-only blanks
    // whose children can still be visible. A whole-track BLANK omits its children.
    if (mVariant == context.image)
    {
        for (const auto range : ranges)
        {
            TOD_ASSERT(range.begin <= range.end && range.end <= context.definition->mTracks.count);
            if (range.end <= context.definition->mTracks.count)
                draw(range.begin, range.end);
        }
        return;
    }

    // Both lists follow physical order. Continue from the first requested
    // interval that has not ended, including intervals crossing the split.
    const auto& layout = ReanimLooks::layouts[static_cast<unsigned>(mReanimationType)];
    for (unsigned i = 0; i < layout.count; ++i)
    {
        const auto& block = ReanimLooks::blocks[layout.blocks + i];
        const auto& plan = ReanimLooks::plans[block.plans + LookIndex(i)];
        for (unsigned k = 0; k < plan.count; ++k)
        {
            const auto visible = ReanimLooks::intervals[plan.first + k];
            while (!ranges.empty() && ranges.front().begin < visible.end)
            {
                const auto range = ranges.front();
                draw(std::max(range.begin, visible.begin), std::min(range.end, visible.end));
                if (range.end > visible.end)
                    break;
                ranges = ranges.subspan(1);
            }
            if (ranges.empty())
                return;
        }
    }
}

//0x472F30
// GOTY @Patoke: 0x477640
int Reanimation::FindTrackIndex(ReanimTrackId theTrackId)
{
	const int aTrackIndex = ReanimatorTrackIndexOf(*this, theTrackId);
	if (aTrackIndex < 0)
	{
		// 1073 原版此处 TodTrace 后返回 0（静默回轨道 0），是查错轨道这类
		// bug 的掩盖器；现改为硬错退出。正确性由 bench 全域穷举对拍背书
		//（全部已装载定义的合法 (type,id) 查询零 miss）。需要"查不到则
		// 无操作"语义的调用点应使用 TrackExists 预判。
		TodErrorMessageBox(StrFormat(
				"FindTrackIndex: track id=%u not in reanim type %d ('%s')\n"
				"Caller bug — no silent fallback to track 0 anymore.",
				(unsigned)theTrackId, (int)mReanimationType,
			(int)mReanimationType >= 0 && (int)mReanimationType < (int)GeneratedDefinitions::ActiveReanimatorCount
				? gLawnReanimationArray[(int)mReanimationType].mReanimFileName
				: "<def freed>").c_str(), "Error");
		exit(0);
	}
	return aTrackIndex;
}

// GOTY @Patoke: 0x464B18
ReanimTrackId Reanimation::GetTrackId(int theTrackIndex) const
{
	auto* const definition = Definition();
	if (definition == nullptr || definition->mTracks.tracks == nullptr ||
		(unsigned)theTrackIndex >= (unsigned)definition->mTracks.count)
		return ReanimTrackId::None;
	return definition->mTracks.tracks[theTrackIndex].mTrackId;
}

AttachReanim* Reanimation::AttachReanimToTrack(ReanimTrackId track, Reanimation* child, float x, float y)
{
	return AttachReanimToTrackIndex(FindTrackIndex(track), child, x, y);
}

AttachReanim* Reanimation::AttachReanimToTrackIndex(int index, Reanimation* child, float x, float y)
{
	TOD_ASSERT(static_cast<unsigned>(index) < static_cast<unsigned>(Definition()->mTracks.count));
	auto* effect = LinkReanim(EditTrack(index).mAttachments, child, x, y);
	if (effect)
		mHasActiveTrackEffects = true;
	else
		ReleaseDefaultTrack(index);
	return effect;
}

TodParticleCluster* Reanimation::AttachParticleToTrackIndex(int index, ParticleClusterID particle, float x, float y)
{
	TOD_ASSERT(static_cast<unsigned>(index) < static_cast<unsigned>(Definition()->mTracks.count));
	auto* effect = LinkParticle(EditTrack(index).mAttachments, particle, x, y);
	if (effect)
		mHasActiveTrackEffects = true;
	else
		ReleaseDefaultTrack(index);
	return effect;
}

//0x472F80
bool Reanimation::AttachToAnotherReanimation(Reanimation* theAttachReanim, ReanimTrackId theTrackId, ReanimationID childID)
{
    if (theAttachReanim->Definition()->mTracks.count > 0)
        return AttachToAnotherReanimation(theAttachReanim, theAttachReanim->FindTrackIndex(theTrackId));
    if (mReanimationHolder)
        mReanimationHolder->InsertIndependent(childID);
    return true;
}

bool Reanimation::AttachToAnotherReanimation(Reanimation* theAttachReanim, int index)
{

	if (theAttachReanim->mFrameBasePose == -1)
		theAttachReanim->mFrameBasePose = theAttachReanim->mFrameStart;  // 将当前动作的起始帧作为变换基准帧
	if (!theAttachReanim->AttachReanimToTrackIndex(index, this, 0.0f, 0.0f))
		return false;

	RebaseTime(theAttachReanim->mStartTimeNs + theAttachReanim->mFrameAgeNs);
	return true;
}

static void ValidateActionRange(const Reanimation& animation, ReanimAction range)
{
    if (!range.Valid())
        throw std::logic_error("Missing animation range");
    const auto* definition = animation.Definition();
    if (!definition || range.start + range.count > definition->mTracks.frameCount)
        throw std::out_of_range("Action exceeds animation timeline");
}

void Reanimation::SetBasePoseFromAnim(ReanimAction range)
{
    ValidateActionRange(*this, range);
    mFrameBasePose = range.start;
}

//0x472FD0
void Reanimation::GetTrackBasePoseMatrix(int theTrackIndex, SexyTransform2D& theBasePosMatrix)
{
	if (mFrameBasePose == NO_BASE_POSE)
	{
		theBasePosMatrix.LoadIdentity();
		return;
	}

	int aBasePos = mFrameBasePose == -1 ? mFrameStart : mFrameBasePose;
	ReanimatorFrameTime aStartTime = { 0.0f, aBasePos, aBasePos };
	ReanimatorTransform aTransformStart;
	GetTransformAtTime(theTrackIndex, &aTransformStart, &aStartTime);
	MatrixFromTransform(aTransformStart, theBasePosMatrix);
}

//0x473070
TodParticleCluster* Reanimation::AttachParticleToTrack(ReanimTrackId theTrackId, ParticleClusterID theParticleCluster, float thePosX, float thePosY)
{
	int aTrackIndex = FindTrackIndex(theTrackId);
	SexyTransform2D aBasePoseMatrix;
	GetTrackBasePoseMatrix(aTrackIndex, aBasePoseMatrix);  // 取得轨道基础形态的变换矩阵
	SexyVector2 aPosition = aBasePoseMatrix * SexyVector2(thePosX, thePosY);  // 以基础形态的矩阵变换位置向量
	if (theParticleCluster == PARTICLECLUSTERID_NULL) return nullptr;
	return AttachParticleToTrackIndex(aTrackIndex, theParticleCluster, aPosition.x, aPosition.y);
}

//0x473110
// GOTY @Patoke: 0x477810
void Reanimation::GetAttachmentOverlayMatrix(int theTrackIndex, SexyTransform2D& theOverlayMatrix)
{
	ReanimatorTransform aTransform;
	GetCurrentTransform(theTrackIndex, &aTransform);  // 取得含混合、不含覆写的自然变换
	SexyTransform2D aTransformMatrix;
	MatrixFromTransform(aTransform, aTransformMatrix);
	SexyMatrix3Multiply(aTransformMatrix, mOverlayMatrix, aTransformMatrix);  // 以动画覆写矩阵作用于动画变换矩阵

    if (mFrameBasePose == NO_BASE_POSE)
    {
        theOverlayMatrix = aTransformMatrix;
        return;
    }
    const int baseFrame = mFrameBasePose == -1 ? mFrameStart : mFrameBasePose;
    const auto* key = Definition()->mTracks.Frame(baseFrame) + theTrackIndex;
    // Static keys are immutable. A direct-mapped collision only recomputes
    // the inverse. Never retain a pointer into a caller's mutable definition.
    struct CachedInverse
    {
        const ReanimatorSourceTransform* source;
        SexyTransform2D inverse;
    };
    static thread_local CachedInverse entries[128]{};
    const unsigned index = static_cast<unsigned>(mReanimationType) * 31 + theTrackIndex;
    auto& entry = entries[index % std::size(entries)];
    if (mHasCustomDefinition || entry.source != key)
    {
        SexyTransform2D basis;
        GetTrackBasePoseMatrix(theTrackIndex, basis);
        SexyMatrix3Inverse(basis, entry.inverse);
        entry.source = mHasCustomDefinition ? nullptr : key;
    }
    theOverlayMatrix = aTransformMatrix * entry.inverse;
}

//0x4731D0
void Reanimation::GetFramesForTrackIndex(int theTrackIndex, int& theFrameStart, int& theFrameCount)
{
    const auto& tracks = Definition()->mTracks;
    TOD_ASSERT(theTrackIndex >= 0 && theTrackIndex < tracks.count);
    const auto& track = tracks.tracks[theTrackIndex];
    if (!mHasCustomDefinition && track.mFrameCount)
    {
        theFrameStart = track.mFirstFrame;
        theFrameCount = track.mFrameCount;
        return;
    }

    int first = 0;
    while (first < tracks.frameCount && tracks.Frame(first)[theTrackIndex].mFrame < 0)
        ++first;
    if (first == tracks.frameCount)
    {
        theFrameStart = 0;
        theFrameCount = 1;
        return;
    }
    int last = tracks.frameCount - 1;
    while (tracks.Frame(last)[theTrackIndex].mFrame < 0)
        --last;
    theFrameStart = first;
    theFrameCount = last - first + 1;
}

//0x473280
void Reanimation::SetFramesForLayer(ReanimAction range)
{
    ValidateActionRange(*this, range);
    SetFrameRange(range.start, range.count);
}

void Reanimation::SetFramesForLayerIndex(int theTrackIndex)
{
    int start = 0, count = 0;
    if (Definition()->mTracks.count)
        GetFramesForTrackIndex(theTrackIndex, start, count);
    SetFrameRange(start, count);
}

void Reanimation::SetFrameRange(int start, int count)
{
    if (static_cast<unsigned>(start) > UINT16_MAX || count < 0 || count > UINT16_MAX - start)
        throw std::out_of_range("Invalid animation frame range");
    const auto nowNs = mStartTimeNs + mFrameAgeNs;
    ++mPlaybackGeneration;
    mHasLastFrame = false;
    mCycleCrossings = 0;
    mRootDisplacement = 0;
    mPendingTiming &= 2;
    mFrameStart = start;
    mFrameCount = count;
    if (!count)
    {
        mStartTimeNs = nowNs;
        mFrameAgeNs = 0;
        return;
    }
    ConfigureFramePeriod(*this, mAnimRate == 0 ? mPeriodNs :
        ReanimClock::PeriodFromRate(count, mAnimRate));
    mLastFrameNs = mAnimRate >= 0 ? 0 : mPeriodNs - 1;
    BindFramePosition(*this, nowNs, mLastFrameNs);
}

//0x4732C0
void Reanimation::SetRootMotionRange()
{
    const auto& root = Definition()->mRootMotion;
    TOD_ASSERT(root.x && root.end > root.start);
    SetFrameRange(root.start, root.end - root.start);
}

bool Reanimation::IsActionShowing(ReanimAction id)
{
    const auto [start, count] = id;
    ReanimatorFrameTime frame;
    GetFrameTime(&frame);
    return frame.mAnimFrameAfterInt >= start && frame.mAnimFrameAfterInt < start + count;
}

bool Reanimation::TrackExists(ReanimTrackId theTrackId)
{
	return ReanimatorTrackIndexOf(*this, theTrackId) >= 0;
}

//0x473310
void Reanimation::StartBlend(std::chrono::nanoseconds blendDuration)
{
    const auto& tracks = Definition()->mTracks;
    if (!tracks.count)
        return;

    ReanimatorFrameTime time;
    GetFrameTime(&time);
    const auto duration = std::max<std::int64_t>(0, blendDuration.count());
    const auto end = duration ? ReanimClock::Add(mStartTimeNs + mFrameAgeNs, duration) : 0;
    std::int64_t next = 0;
    mNextBlendTrack = 0;
    const auto* current = tracks.Frame(time.mAnimFrameBeforeInt);
    const auto* following = tracks.Frame(time.mAnimFrameAfterInt);
    for (int i = 0; i < tracks.count; ++i)
    {
        const auto& before = current[i];
        const auto& after = following[i];
        auto* track = FindTrack(i);
        const bool truncate = track ? track->mTruncateDisappearingFrames : !mKeepDisappearingFrames;
        if (before.mFrame >= 0 && !(after.mFrame == -1 && time.mFraction > 0 && truncate))
        {
            if (!end)
            {
                if (track)
                {
                    track->mBlendEndTimeNs = 0;
                    ReleaseDefaultTrack(i);
                }
                continue;
            }
            ReanimatorBlendTransform pose;
            pose.mFrame = static_cast<float>(before.mFrame);
            InterpolatePose(pose, before, after, time.mFraction);
            if (track)
                ApplyActiveBlend(pose, *track, mStartTimeNs + mFrameAgeNs);
            else
                track = &EditTrack(i);
            track->mBlendTransform = pose;
            track->mBlendDurationNs = duration;
            track->mBlendEndTimeNs = end;
        }
        // Hidden tracks retain their previous pose and possibly an earlier deadline.
        if (track && track->mBlendEndTimeNs && (!next || track->mBlendEndTimeNs < next))
        {
            next = track->mBlendEndTimeNs;
            mNextBlendTrack = static_cast<std::uint8_t>(i + 1);
        }
    }
}

//0x4733F0
void Reanimation::SetShakeOverride(ReanimTrackId theTrackId, float theShakeAmount)
{
    const int index = FindTrackIndex(theTrackId);
    if (theShakeAmount != 0.0f)
    {
        EditTrack(index).mShakeOverride = theShakeAmount;
        mHasActiveTrackEffects = true;
    }
    else if (auto* state = FindTrack(index))
    {
        state->mShakeOverride = 0;
        // Stopping freezes the last sampled X/Y offsets until the track is destroyed.
        ReleaseDefaultTrack(index);
    }
}

void Reanimation::SetTrackColor(unsigned index, const Color& color)
{
    if (color != Color::White)
        EditTrack(index).mTrackColor = color;
    else if (auto* state = FindTrack(index))
    {
        state->mTrackColor = color;
        ReleaseDefaultTrack(index);
    }
}

void Reanimation::SetTrackClipOverride(unsigned index, bool ignore)
{
    if (ignore)
        EditTrack(index).mIgnoreClipRect = true;
    else if (auto* state = FindTrack(index))
    {
        state->mIgnoreClipRect = false;
        ReleaseDefaultTrack(index);
    }
}

std::uint32_t Reanimation::AppearanceStateCount(ReanimationType type, const ReanimatorDefinition& definition)
{
	const auto layout = FactoredAppearance::Get(static_cast<unsigned>(type));
	return layout.tracks ? layout.states : definition.mVariantCount;
}

std::uint32_t Reanimation::AppearanceStateCount() const
{
	return mHasCustomDefinition ? Definition()->mVariantCount : AppearanceStateCount(mReanimationType, *Definition());
}

std::uint32_t Reanimation::AppearanceRow(int track) const
{
	const auto* axes = mHasCustomDefinition ? nullptr : FactoredAppearance::Get(static_cast<unsigned>(mReanimationType)).tracks;
	return TextureRow(axes, ImageVariant(), track);
}

//0x473470
void Reanimation::SelectVariant(std::uint32_t theVariant)
{
	if (!Definition() || theVariant > UINT16_MAX || theVariant >= AppearanceStateCount())
		throw std::out_of_range("reanimation appearance variant out of range");
	mVariant = (mVariant & 0xffff0000u) | theVariant;
}

//0x473490
// GOTY @Patoke: 0x477BB0
void Reanimation::SetVariantOption(ReanimTrackId theTrackId, std::uint32_t theOption)
{
    SetVariantOptionAt(FindTrackIndex(theTrackId), theOption);
}

void Reanimation::SetVariantOptionAt(int track, std::uint32_t theOption)
{
    auto* const definition = Definition();
    TOD_ASSERT(static_cast<unsigned>(track) < static_cast<unsigned>(definition->mTracks.count));
	if (const auto* axes = mHasCustomDefinition ? nullptr : FactoredAppearance::Get(static_cast<unsigned>(mReanimationType)).tracks)
	{
		const auto axis = axes[track];
		if (theOption >= axis.radix)
			throw std::out_of_range("reanimation appearance track option out of range");
		// Replace only this digit of the logical ID shared with saved games.
		mVariant = mVariant - TextureRow(axes, ImageVariant(), track) * axis.stride + theOption * axis.stride;
		return;
	}
	if (theOption >= definition->mVariantActionCounts[track])
	{
		if (theOption == 0 && definition->mVariantActionCounts[track] == 0)
			return;
		throw std::out_of_range("reanimation appearance track option out of range");
	}
	mVariant = (mVariant & 0xffff0000u) | definition->mVariantTransitions[
		std::size_t(ImageVariant()) * definition->mVariantActionCount +
		definition->mVariantActionStarts[track] + theOption];
}

std::uint32_t Reanimation::VariantOption(ReanimTrackId theTrackId)
{
	auto* const definition = Definition();
	const int track = FindTrackIndex(theTrackId);
	if (!mHasCustomDefinition && FactoredAppearance::Get(static_cast<unsigned>(mReanimationType)).tracks)
		return AppearanceRow(track);
	return definition->mVariantOptions[std::size_t(ImageVariant()) * definition->mTracks.count + track];
}

//0x4734B0
void Reanimation::SetTruncateDisappearingFrames(ReanimTrackId theTrackId, bool theTruncateDisappearingFrames)
{
    const int index = FindTrackIndex(theTrackId);
    if (theTruncateDisappearingFrames == mKeepDisappearingFrames)
        EditTrack(index).mTruncateDisappearingFrames = theTruncateDisappearingFrames;
    else if (auto* state = FindTrack(index))
    {
        state->mTruncateDisappearingFrames = theTruncateDisappearingFrames;
        ReleaseDefaultTrack(index);
    }
}

void Reanimation::SetTruncateDisappearingFramesAll(bool theTruncateDisappearingFrames)
{
    mKeepDisappearingFrames = !theTruncateDisappearingFrames;
    auto cursor = mTrackHead;
    while (cursor.slot != UINT32_MAX)
    {
        const auto entry = cursor;
        auto& node = trackStates[entry.slot];
        cursor = node.next;
        node.state.mTruncateDisappearingFrames = theTruncateDisappearingFrames;
        if (node.state.IsDefault(theTruncateDisappearingFrames))
            RemoveTrack(entry);
    }
}

ReanimationHolder::ReanimationHolder() = default;

AttachReanim::AttachReanim(ReanimationHolder& holder, ReanimationType type, float x, float y,
    BoardDrawPlacement placement, std::int64_t nowNs) : mAnimation(holder, type, x, y, placement, nowNs)
{
}

ReanimationHolder::BodyPool* ReanimationHolder::BodyPoolFor(unsigned slot) const
{
    if (slot < PlantBase || slot >= PickupBase) return nullptr;
    return slot < ZombieBase ? mPlantBodies : mZombieBodies;
}

unsigned ReanimationHolder::Size() const
{
    return mSlots.Size() + mAttached.Size() + (mPlantBodies ? mPlantBodies->Size() : 0)
        + (mZombieBodies ? mZombieBodies->Size() : 0)
        + (mPickupBodies ? mPickupBodies->Size() : 0);
}
unsigned ReanimationHolder::AllocationEnd() const
{
    if (mPickupBodies && mPickupBodies->Size()) return PickupBase + mPickupBodies->AllocationEnd();
    if (mZombieBodies && mZombieBodies->Size()) return ZombieBase + mZombieBodies->AllocationEnd();
    if (mPlantBodies && mPlantBodies->Size()) return PlantBase + mPlantBodies->AllocationEnd();
    return mAttached.Size() ? Capacity + mAttached.AllocationEnd() : mSlots.AllocationEnd();
}

unsigned ReanimationHolder::MaxSize() { return SlotCount; }
unsigned ReanimationHolder::SlotOf(unsigned id) { return AttachedPool::SlotOf(id); }

unsigned ReanimationHolder::IndexOf(const Reanimation* item) const
{
    const auto slot = mSlots.IndexOf(item);
    if (slot < Capacity) return slot;
    const auto start = reinterpret_cast<std::uintptr_t>(item) - offsetof(AttachReanim, mAnimation);
    const auto attached = mAttached.IndexOf(reinterpret_cast<const AttachReanim*>(start));
    if (attached < AttachedCapacity) return Capacity + attached;
    if (mPlantBodies)
    {
        const auto index = mPlantBodies->IndexOf(item);
        if (index < BodyCapacity) return PlantBase + index;
    }
    if (mZombieBodies)
    {
        const auto index = mZombieBodies->IndexOf(item);
        if (index < BodyCapacity) return ZombieBase + index;
    }
    if (mPickupBodies)
    {
        const auto index = mPickupBodies->IndexOf(item);
        if (index < PickupCapacity) return PickupBase + index;
    }
    return InvalidID;
}

bool ReanimationHolder::IsAllocated(unsigned slot) const
{
    if (slot < Capacity) return mSlots.IsAllocated(slot);
    if (slot < PlantBase) return mAttached.IsAllocated(slot - Capacity);
    if (slot >= PickupBase) return mPickupBodies && mPickupBodies->IsAllocated(slot - PickupBase);
    auto* bodies = BodyPoolFor(slot);
    return bodies && bodies->IsAllocated(slot % BodyCapacity);
}

Reanimation& ReanimationHolder::operator[](unsigned slot)
{
    if (slot < Capacity) return mSlots[slot];
    if (slot < PlantBase) return mAttached[slot - Capacity].mAnimation;
    if (slot >= PickupBase) return (*mPickupBodies)[slot - PickupBase];
    return (*BodyPoolFor(slot))[slot % BodyCapacity];
}

// Only the low 12 bits name a slot. The attached range is wider than
// its starting offset, so setting a tag bit would alias two different IDs.
static unsigned AttachedID(unsigned local)
{
    return local == ReanimationHolder::AttachedPool::InvalidID
        ? ReanimationHolder::InvalidID : local + ReanimationHolder::Capacity;
}

unsigned ReanimationHolder::PackedID(unsigned slot) const
{
    if (slot < Capacity || slot >= PlantBase) return IsAllocated(slot) ? slot : InvalidID;
    return AttachedID(mAttached.PackedID(slot - Capacity));
}

unsigned ReanimationHolder::RestoreAt(unsigned slot)
{
    if (slot < Capacity)
        return mSlots.RestoreAt(slot) == AnimationPool::InvalidID ? InvalidID : slot;
    if (slot < PlantBase) return AttachedID(mAttached.RestoreAt(slot - Capacity));
    if (slot >= PickupBase)
        return mPickupBodies && mPickupBodies->AllocAt(slot - PickupBase) != PickupBodies::InvalidID ? slot : InvalidID;
    auto* bodies = BodyPoolFor(slot);
    if (!bodies || bodies->AllocAt(slot % BodyCapacity) == BodyPool::InvalidID)
        return InvalidID;
    return slot;
}

ReanimationID ReanimationHolder::IDOf(const Reanimation* animation) const
{
    return static_cast<ReanimationID>(PackedID(IndexOf(animation)));
}

Reanimation* ReanimationHolder::Find(unsigned id)
{
    if (id < Capacity) return mSlots.IsAllocated(id) ? &mSlots[id] : nullptr;
    if (id >= PickupBase && id < SlotCount)
        return IsAllocated(id) ? &(*mPickupBodies)[id - PickupBase] : nullptr;
    if (auto* bodies = BodyPoolFor(id))
    {
        const unsigned slot = id % BodyCapacity;
        return bodies->IsAllocated(slot) ? &(*bodies)[slot] : nullptr;
    }
    auto* node = mAttached.Find(id - Capacity);
    return node ? &node->mAnimation : nullptr;
}

bool ReanimationHolder::Release(unsigned id)
{
    if (id < Capacity)
    {
        if (!mSlots.Free(id)) return false;
    }
    else if (id >= PickupBase && id < SlotCount)
        return mPickupBodies && mPickupBodies->Free(id - PickupBase);
    else if (auto* bodies = BodyPoolFor(id))
        return bodies->Free(id % BodyCapacity);
    else
    {
        const auto child = id - Capacity;
        auto* node = mAttached.Find(child);
        if (!node) return false;
        node->Unlink();
        mAttached.Free(child);
    }
    mIndependentSlots.set(SlotOf(id), false);
    return true;
}

void ReanimationHolder::ReleaseAll()
{
    while (mPickupBodies && mPickupBodies->Size())
        mPickupBodies->Free(mPickupBodies->AllocationEnd() - 1);
    for (auto* bodies : {mPlantBodies, mZombieBodies})
        while (bodies && bodies->Size())
            bodies->Free(bodies->AllocationEnd() - 1);
    while (mSlots.Size())
        Release(mSlots.AllocationEnd() - 1);
    while (mAttached.Size())
        Release(AttachedID(mAttached.PackedID(mAttached.AllocationEnd() - 1)));
}

Reanimation* ReanimationHolder::CreateBody(unsigned id, float y, BoardDrawPlacement placement,
    ReanimationType type, std::int64_t nowNs)
{
    auto* bodies = BodyPoolFor(id);
    if (!bodies) throw std::logic_error("Actor animation pool is not bound");
    const auto slot = id % BodyCapacity;
    bodies->Free(slot);
    if (bodies->AllocAt(slot) == BodyPool::InvalidID) throw std::bad_alloc();
    auto& body = (*bodies)[slot];
    body.mReanimationHolder = this;
    try
    {
        body.ReanimationInitializeType(0, y, type, nowNs);
        body.SetBoardDrawPlacement(placement);
        return &body;
    }
    catch (...)
    {
        bodies->Free(slot);
        throw;
    }
}

ReanimationID ReanimationHolder::TryAllocAttached(float x, float y, BoardDrawPlacement placement,
    ReanimationType type, std::int64_t nowNs)
{
    try
    {
        const auto id = mAttached.Alloc(*this, type, x, y, placement, nowNs);
        return static_cast<ReanimationID>(AttachedID(id));
    }
    catch (const std::bad_alloc&)
    {
        return REANIMATIONID_INVALID;
    }
}

ReanimationID ReanimationHolder::AllocateBlank()
{
    if (mSlots.Size() == mSlots.SlotCount) return REANIMATIONID_INVALID;
    const auto id = mSlots.Alloc();
    mSlots[id].mReanimationHolder = this;
    return static_cast<ReanimationID>(id);
}

void ReanimationHolder::DisposeHolder()
{
	ReleaseAll();
}

//0x473500
ReanimationHolder::~ReanimationHolder()
{
	DisposeHolder();
}

void ReanimationHolder::InitializeHolder()
{
	ReleaseAll();
}

void Reanimation::SetBoardDrawOrder(int theLegacyOrder)
{
	SetBoardDrawPlacement(BoardDrawPlacement::Decode(theLegacyOrder));
}

void Reanimation::SetBoardDrawPlacement(BoardDrawPlacement thePlacement)
{
	using Stage = BoardDrawPlacement::Stage;
	mBoardDrawRowOrScreenPass = thePlacement.mPass;
	mDrawPosition = thePlacement.mPosition;
	switch (thePlacement.mStage)
	{
	case Stage::Boundary: mBoardDrawPhase = ReanimationDrawPhase::Boundary; break;
	case Stage::Ground: mBoardDrawPhase = ReanimationDrawPhase::Ground; break;
	case Stage::Approach: mBoardDrawPhase = ReanimationDrawPhase::LawnApproach; break;
	case Stage::Plant: mBoardDrawPhase = ReanimationDrawPhase::PlantForeground; break;
	case Stage::Zombie: mBoardDrawPhase = ReanimationDrawPhase::ZombieForeground; break;
	case Stage::PostFlight:
		if (mDrawPosition == 1)
			mBoardDrawPhase = ReanimationDrawPhase::ProjectileImpact;
		else
			mBoardDrawPhase = ReanimationDrawPhase::PostFlight;
		break;
	case Stage::Screen: mBoardDrawPhase = ReanimationDrawPhase::ScreenForeground; break;
	}
}

int Reanimation::LegacyPlacementOrder() const
{
	const int row = mBoardDrawRowOrScreenPass * RENDER_LAYER_ROW_OFFSET;
	switch (mBoardDrawPhase)
	{
	case ReanimationDrawPhase::Boundary:
		return BoardBoundaryPosition{static_cast<BoardBoundaryPass>(mBoardDrawRowOrScreenPass), mDrawPosition}.LegacyOrder();
	case ReanimationDrawPhase::LawnApproach:
		return LawnApproachPosition{mBoardDrawRowOrScreenPass, static_cast<unsigned>(mDrawPosition)}.LegacyOrder();
	case ReanimationDrawPhase::PlantForeground:
		return PlantForegroundPosition{mBoardDrawRowOrScreenPass, static_cast<unsigned>(mDrawPosition)}.LegacyOrder();
	case ReanimationDrawPhase::Ground:
		return GroundDrawPosition{mBoardDrawRowOrScreenPass, static_cast<unsigned>(mDrawPosition)}.LegacyOrder();
	case ReanimationDrawPhase::PostFlight:
		return PostFlightDrawPosition{mBoardDrawRowOrScreenPass, static_cast<unsigned>(mDrawPosition)}.LegacyOrder();
	case ReanimationDrawPhase::ScreenForeground:
		return ScreenBoardPosition{static_cast<ScreenDrawPass>(mBoardDrawRowOrScreenPass), mDrawPosition}.LegacyOrder();
	case ReanimationDrawPhase::ProjectileImpact: return RENDER_LAYER_PROJECTILE + 1 + row;
	case ReanimationDrawPhase::ZombieForeground:
		return ZombieForegroundPosition{mBoardDrawRowOrScreenPass, static_cast<unsigned>(mDrawPosition)}.LegacyOrder();
	}
	return mDrawPosition;
}

bool ReanimationHolder::IsIndependent(const Reanimation& animation) const
{
    const unsigned slot = IndexOf(&animation);
    return mIndependentSlots.contains(slot);
}

bool ReanimationHolder::InsertIndependent(ReanimationID id)
{
    const auto* animation = Find(id);
    if (!animation) return false;
    const unsigned slot = SlotOf(id);
    if (slot >= PlantBase || (slot >= Capacity && mAttached[slot - Capacity].mIncoming)) return false;
    mIndependentSlots.set(slot, true);
    return true;
}

//0x473590
ReanimationID ReanimationHolder::TryAllocReanimation(float theX, float theY, BoardDrawPlacement thePlacement, ReanimationType theReanimationType, std::int64_t nowNs)
{
    try
    {
        const auto slot = mSlots.Alloc(*this, theReanimationType, theX, theY, thePlacement, nowNs);
        return static_cast<ReanimationID>(slot);
    }
    catch (const std::bad_alloc&)
    {
        return REANIMATIONID_INVALID;
    }
}

//0x4735E0
void ReanimatorEnsureDefinitionLoaded(ReanimationType theReanimType, bool theIsPreloading)
{
	TOD_ASSERT(theReanimType >= 0 && theReanimType < GeneratedDefinitions::ActiveReanimatorCount);
	if (theIsPreloading && App::sessionOpen && (App::shuttingDown || App::closeRequested))
		return;
	GeneratedDefinitions::LoadReanimationImages((int)theReanimType);
}

//0x473750
void ReanimatorLoadDefinitions(ReanimationParams* theReanimationParamArray, int theReanimationParamArraySize)
{
	if (GeneratedDefinitions::ActiveReanimatorCount)
		return;
	if (theReanimationParamArray != gLawnReanimationArray ||
		theReanimationParamArraySize != (int)ReanimationType::NUM_REANIMS)
		throw std::invalid_argument("invalid static reanimation catalog");
	GeneratedDefinitions::ActiveReanimatorCount = theReanimationParamArraySize;

	// Definitions are static. Early loading-screen atlases bind on the primary
	// thread; the remaining PNGs decode on the loading thread.
}

// Decode definitions and their owned atlas PNGs on the loading thread.
// 就绪门（原子）：UploadAll（主线程 gate）在装载线程写 def 条目期间
// 禁止遍历，防数据竞争（tracks 指针半写窗口）。
static std::atomic<bool> gReanimatorAllDefinitionDataLoaded{false};

void ReanimatorLoadAllDefinitionData()
{
	if (GeneratedDefinitions::ActiveReanimatorCount == 0)
		return;

	GeneratedDefinitions::LoadAllImages();
	gReanimatorAllDefinitionDataLoaded.store(true, std::memory_order_release);

}

void ReanimatorPreloadAll()
{
	if (GeneratedDefinitions::ActiveReanimatorCount == 0)
		return;

	for (unsigned int i = 0; i < GeneratedDefinitions::ActiveReanimatorCount; ++i)
	{
		const ReanimationType aType = (ReanimationType)i;
		ReanimatorEnsureDefinitionLoaded(aType, true);
		ReanimationPreload(aType);
	}
}

int ReanimatorUploadAllTexturesToGPU()
{
	if (App::ddInterface == nullptr ||
		App::ddInterface->mRenderInterface == nullptr ||
		App::ddInterface->mRenderInterface->mRenderer == nullptr ||
		GeneratedDefinitions::ActiveReanimatorCount == 0)
		return -1;
	// 就绪门：全量定义装载（装载线程）未完成前禁止遍历（tracks 半写窗口）
	if (!gReanimatorAllDefinitionDataLoaded.load(std::memory_order_acquire) ||
		!gParticleAllDefinitionDataLoaded.load(std::memory_order_acquire))
		return -1;

	const int uploaded = DefinitionUploadAtlasImages();
	return uploaded;
}

//0x473870
void ReanimatorFreeDefinitions()
{
	gReanimatorAllDefinitionDataLoaded.store(false,std::memory_order_release);
	GeneratedDefinitions::ReleaseReanimationImages();
	GeneratedDefinitions::ActiveReanimatorCount = 0;
}

//0x473930
bool Reanimation::IsTrackShowing(ReanimTrackId theTrackId)
{
	auto* const definition = Definition();
	ReanimatorFrameTime aFrameTime;
	GetFrameTime(&aFrameTime);
	int aTrackIndex = FindTrackIndex(theTrackId);
	TOD_ASSERT(aTrackIndex >= 0 && aTrackIndex < definition->mTracks.count);
    return definition->mTracks.Frame(aFrameTime.mAnimFrameAfterInt)[aTrackIndex].mFrame >= 0;
}

void Reanimation::ApplyLook(ReanimLook look)
{
    if (mHasCustomDefinition || static_cast<unsigned>(mReanimationType) >= NUM_REANIMS)
        return;
    const auto& layout = ReanimLooks::layouts[static_cast<unsigned>(mReanimationType)];
    if (!layout.count)
        return;
    const unsigned column = ReanimLooks::columns[layout.columns + static_cast<unsigned>(look)];
    if (!column)
        return; // Shared commands such as blinking do not apply to every definition.

    unsigned variant = ImageVariant();
    for (unsigned i = 0; i < layout.count; ++i)
    {
        const auto& block = ReanimLooks::blocks[layout.blocks + i];
        const auto next = block.next + LookIndex(i) * layout.width + column - 1;
        variant |= unsigned(ReanimLooks::next[next]) << (16 + 8 * i);
    }
    mVariant = variant;
}

bool Reanimation::ValidAppearance() const
{
    const auto type = static_cast<unsigned>(mReanimationType);
    if (type >= NUM_REANIMS || !Definition() || ImageVariant() >= AppearanceStateCount())
        return false;
    const auto& layout = ReanimLooks::layouts[type];
    for (unsigned i = 0; i < 2; ++i)
    {
        const auto states = i < layout.count ? ReanimLooks::blocks[layout.blocks + i].states : 1;
        if (LookIndex(i) >= states)
            return false;
    }
    return true;
}

void Reanimation::PropogateColorToAttachments()
{
	for (auto entry = mTrackHead; entry.slot != UINT32_MAX; entry = entry.Next())
		AttachmentPropogateColor(
			trackStates[entry.slot].state.mAttachments, mColorOverride, mEnableExtraAdditiveDraw, mExtraAdditiveColor, mEnableExtraOverlayDraw, mExtraOverlayColor
		);
}

//0x473B70
bool Reanimation::ShouldTriggerTimedEvent(float theEventTime)
{
    TOD_ASSERT(theEventTime >= 0.0f && theEventTime <= 1.0f);
    return TimedEventCount(ReanimClock::EventNumerator(theEventTime), ReanimClock::EventScale) != 0;
}

//0x473BF0
// GOTY @Patoke: 0x478310
void Reanimation::PlayReanim(ReanimAction range, ReanimLoopType theLoopType, std::chrono::nanoseconds blendDuration, float theAnimRate)
{
    // Validate before starting a blend or mutating the current playback.
    ValidateActionRange(*this, range);
    if (!std::isfinite(theAnimRate))
        throw std::overflow_error("nonfinite animation rate");
	if (blendDuration > 0ns)  // 当需要补间过渡时，开始混合
		StartBlend(blendDuration);
    // The new layer restarts playback. Only a paused animation needs to
    // carry its old period through a change of loop type.
    if (theAnimRate != 0)
        mAnimRate = theAnimRate;
    if (mAnimRate == 0)
        ChangeLoopType(theLoopType);
    else if (mLoopType != theLoopType)
    {
        mLoopType = theLoopType;
        ++mPlaybackGeneration;
    }
	mLoopCount = 0;
    SetFrameRange(range.start, range.count);
}

bool Reanimation::IsAnimPlaying(ReanimAction range)
{
    return range.Valid() && mFrameStart == range.start && mFrameCount == range.count;
}
