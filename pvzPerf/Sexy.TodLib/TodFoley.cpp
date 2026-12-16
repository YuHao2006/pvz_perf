#include "TodFoley.h"
#include "TodDebug.h"
#include "TodCommon.h"
#include "sound/SoundManager.h"
#include "platform/Audio.h"
#include <bit>

static int gFoleyParamArraySize;        //[0x6A9F04]
static const FoleyParams* gFoleyParamArray;   //[0x6A9F00]

constexpr FoleyParams gLawnFoleyParamArray[(int)FoleyType::NUM_FOLEY] = {  //0x69FAD0
	{ FoleyType::FOLEY_SUN,                     10.0f,  { &Sexy::SOUND_POINTS}, 0U },
	{ FoleyType::FOLEY_SPLAT,                   10.0f,  { &Sexy::SOUND_SPLAT, &Sexy::SOUND_SPLAT2, &Sexy::SOUND_SPLAT3}, 0U },
	{ FoleyType::FOLEY_LAWNMOWER,               10.0f,  { &Sexy::SOUND_LAWNMOWER}, 0U },
	{ FoleyType::FOLEY_THROW,                   10.0f,  { &Sexy::SOUND_THROW, &Sexy::SOUND_THROW, &Sexy::SOUND_THROW, &Sexy::SOUND_THROW2 }, 0U },
	{ FoleyType::FOLEY_SPAWN_SUN,               10.0f,  { &Sexy::SOUND_THROW}, 0U },
	{ FoleyType::FOLEY_CHOMP,                   0.0f,   { &Sexy::SOUND_CHOMP, &Sexy::SOUND_CHOMP2}, 0U },
	{ FoleyType::FOLEY_CHOMP_SOFT,              4.0f,   { &Sexy::SOUND_CHOMPSOFT}, 0U },
	{ FoleyType::FOLEY_PLANT,                   0.0f,   { &Sexy::SOUND_PLANT, &Sexy::SOUND_PLANT2}, 0U },
	{ FoleyType::FOLEY_USE_SHOVEL,              0.0f,   { &Sexy::SOUND_PLANT2}, 0U },
	{ FoleyType::FOLEY_DROP,                    0.0f,   { &Sexy::SOUND_TAP2}, 0U },
	{ FoleyType::FOLEY_BLEEP,                   0.0f,   { &Sexy::SOUND_BLEEP}, 0U },
	{ FoleyType::FOLEY_GROAN,                   0.0f,   { &Sexy::SOUND_GROAN, &Sexy::SOUND_GROAN2, &Sexy::SOUND_GROAN3, &Sexy::SOUND_GROAN4, &Sexy::SOUND_GROAN5, &Sexy::SOUND_GROAN6 }, 0U },
	{ FoleyType::FOLEY_BRAINS,                  0.0f,   { &Sexy::SOUND_GROAN, &Sexy::SOUND_GROAN2, &Sexy::SOUND_GROAN3, &Sexy::SOUND_GROAN4, &Sexy::SOUND_GROAN5, &Sexy::SOUND_GROAN6, &Sexy::SOUND_SUKHBIR4, &Sexy::SOUND_SUKHBIR5, &Sexy::SOUND_SUKHBIR6 }, 0U },
	{ FoleyType::FOLEY_SUKHBIR,                 0.0f,   { &Sexy::SOUND_GROAN, &Sexy::SOUND_GROAN2, &Sexy::SOUND_GROAN3, &Sexy::SOUND_GROAN4, &Sexy::SOUND_GROAN5, &Sexy::SOUND_GROAN6, &Sexy::SOUND_SUKHBIR, &Sexy::SOUND_SUKHBIR2, &Sexy::SOUND_SUKHBIR3 }, 0U },
	{ FoleyType::FOLEY_JACKINTHEBOX,            0.0f,   { &Sexy::SOUND_JACKINTHEBOX}, 7U },
	{ FoleyType::FOLEY_ART_CHALLENGE,           0.0f,   { &Sexy::SOUND_DIAMOND}, 0U },
	{ FoleyType::FOLEY_ZAMBONI,                 5.0f,   { &Sexy::SOUND_ZAMBONI}, 0U },
	{ FoleyType::FOLEY_THUNDER,                 10.0f,  { &Sexy::SOUND_THUNDER}, 0U },
	{ FoleyType::FOLEY_FROZEN,                  0.0f,   { &Sexy::SOUND_FROZEN}, 0U },
	{ FoleyType::FOLEY_ZOMBIESPLASH,            10.0f,  { &Sexy::SOUND_PLANT_WATER, &Sexy::SOUND_ZOMBIE_ENTERING_WATER}, 0U },
	{ FoleyType::FOLEY_BOWLINGIMPACT,           -3.0f,  { &Sexy::SOUND_BOWLINGIMPACT}, 0U },
	{ FoleyType::FOLEY_SQUISH,                  0.0f,   { &Sexy::SOUND_CHOMP, &Sexy::SOUND_CHOMP2}, 0U },
	{ FoleyType::FOLEY_TIRE_POP,                0.0f,   { &Sexy::SOUND_BALLOON_POP}, 0U },
	{ FoleyType::FOLEY_EXPLOSION,               0.0f,   { &Sexy::SOUND_EXPLOSION}, 0U },
	{ FoleyType::FOLEY_SLURP,                   2.0f,   { &Sexy::SOUND_SLURP}, 0U },
	{ FoleyType::FOLEY_LIMBS_POP,               10.0f,  { &Sexy::SOUND_LIMBS_POP}, 0U },
	{ FoleyType::FOLEY_POGO_ZOMBIE,             4.0f,   { &Sexy::SOUND_POGO_ZOMBIE}, 0U },
	{ FoleyType::FOLEY_SNOW_PEA_SPARKLES,       10.0f,  { &Sexy::SOUND_SNOW_PEA_SPARKLES}, 0U },
	{ FoleyType::FOLEY_ZOMBIE_FALLING,          10.0f,  { &Sexy::SOUND_ZOMBIE_FALLING_1, &Sexy::SOUND_ZOMBIE_FALLING_2}, 0U },
	{ FoleyType::FOLEY_PUFF,                    10.0f,  { &Sexy::SOUND_PUFF}, 0U },
	{ FoleyType::FOLEY_FUME,                    10.0f,  { &Sexy::SOUND_FUME}, 0U },
	{ FoleyType::FOLEY_COIN,                    10.0f,  { &Sexy::SOUND_COIN}, 0U },
	{ FoleyType::FOLEY_KERNEL_SPLAT,            10.0f,  { &Sexy::SOUND_KERNELPULT, &Sexy::SOUND_KERNELPULT2}, 0U },
	{ FoleyType::FOLEY_DIGGER,                  0.0f,   { &Sexy::SOUND_DIGGER_ZOMBIE}, 7U },
	{ FoleyType::FOLEY_JACK_SURPRISE,           1.0f,   { &Sexy::SOUND_JACK_SURPRISE, &Sexy::SOUND_JACK_SURPRISE, &Sexy::SOUND_JACK_SURPRISE2}, 0U },
	{ FoleyType::FOLEY_VASE_BREAKING,           -5.0f,  { &Sexy::SOUND_VASE_BREAKING}, 0U },
	{ FoleyType::FOLEY_POOL_CLEANER,            2.0f,   { &Sexy::SOUND_POOL_CLEANER}, 0U },
	{ FoleyType::FOLEY_BASKETBALL,              10.0f,  { &Sexy::SOUND_BASKETBALL}, 0U },
	{ FoleyType::FOLEY_IGNITE,                  5.0f,   { &Sexy::SOUND_IGNITE, &Sexy::SOUND_IGNITE, &Sexy::SOUND_IGNITE, &Sexy::SOUND_IGNITE2}, 0U },
	{ FoleyType::FOLEY_FIREPEA,                 10.0f,  { &Sexy::SOUND_FIREPEA}, 0U },
	{ FoleyType::FOLEY_THUMP,                   2.0f,   { &Sexy::SOUND_GARGANTUAR_THUMP}, 0U },
	{ FoleyType::FOLEY_SQUASH_HMM,              2.0f,   { &Sexy::SOUND_SQUASH_HMM, &Sexy::SOUND_SQUASH_HMM, &Sexy::SOUND_SQUASH_HMM2}, 0U },
	{ FoleyType::FOLEY_MAGNETSHROOM,            2.0f,   { &Sexy::SOUND_MAGNETSHROOM}, 0U },
	{ FoleyType::FOLEY_BUTTER,                  2.0f,   { &Sexy::SOUND_BUTTER}, 0U },
	{ FoleyType::FOLEY_BUNGEE_SCREAM,           2.0f,   { &Sexy::SOUND_BUNGEE_SCREAM, &Sexy::SOUND_BUNGEE_SCREAM2, &Sexy::SOUND_BUNGEE_SCREAM3}, 0U },
	{ FoleyType::FOLEY_BOSS_EXPLOSION_SMALL,    2.0f,   { &Sexy::SOUND_EXPLOSION}, 0U },
	{ FoleyType::FOLEY_SHIELD_HIT,              10.0f,  { &Sexy::SOUND_SHIELDHIT, &Sexy::SOUND_SHIELDHIT2}, 0U },
	{ FoleyType::FOLEY_SWING,                   2.0f,   { &Sexy::SOUND_SWING}, 0U },
	{ FoleyType::FOLEY_BONK,                    2.0f,   { &Sexy::SOUND_BONK}, 0U },
	{ FoleyType::FOLEY_RAIN,                    0.0f,   { &Sexy::SOUND_RAIN}, 5U },
	{ FoleyType::FOLEY_DOLPHIN_BEFORE_JUMPING,  0.0f,   { &Sexy::SOUND_DOLPHIN_BEFORE_JUMPING}, 0U },
	{ FoleyType::FOLEY_DOLPHIN_APPEARS,         0.0f,   { &Sexy::SOUND_DOLPHIN_APPEARS}, 0U },
	{ FoleyType::FOLEY_PLANT_WATER,             0.0f,   { &Sexy::SOUND_PLANT_WATER}, 0U },
	{ FoleyType::FOLEY_ZOMBIE_ENTERING_WATER,   0.0f,   { &Sexy::SOUND_ZOMBIE_ENTERING_WATER}, 0U },
	{ FoleyType::FOLEY_GRAVEBUSTERCHOMP,        0.0f,   { &Sexy::SOUND_GRAVEBUSTERCHOMP}, 4U },
	{ FoleyType::FOLEY_CHERRYBOMB,              0.0f,   { &Sexy::SOUND_CHERRYBOMB}, 0U },
	{ FoleyType::FOLEY_JALAPENO_IGNITE,         0.0f,   { &Sexy::SOUND_JALAPENO}, 0U },
	{ FoleyType::FOLEY_REVERSE_EXPLOSION,       0.0f,   { &Sexy::SOUND_REVERSE_EXPLOSION}, 0U },
	{ FoleyType::FOLEY_PLASTIC_HIT,             5.0f,   { &Sexy::SOUND_PLASTICHIT, &Sexy::SOUND_PLASTICHIT2}, 0U },
	{ FoleyType::FOLEY_WINMUSIC,                0.0f,   { &Sexy::SOUND_WINMUSIC}, 8U },
	{ FoleyType::FOLEY_BALLOONINFLATE,          10.0f,  { &Sexy::SOUND_BALLOONINFLATE}, 0U },
	{ FoleyType::FOLEY_BIGCHOMP,                -2.0f,  { &Sexy::SOUND_BIGCHOMP}, 0U },
	{ FoleyType::FOLEY_MELONIMPACT,             -5.0f,  { &Sexy::SOUND_MELONIMPACT, &Sexy::SOUND_MELONIMPACT2}, 0U },
	{ FoleyType::FOLEY_PLANTGROW,               -2.0f,  { &Sexy::SOUND_PLANTGROW}, 0U },
	{ FoleyType::FOLEY_SHOOP,                   -5.0f,  { &Sexy::SOUND_SHOOP}, 0U },
	{ FoleyType::FOLEY_JUICY,                   2.0f,   { &Sexy::SOUND_JUICY}, 0U },
	{ FoleyType::FOLEY_NEWSPAPER_RARRGH,        -2.0f,  { &Sexy::SOUND_NEWSPAPER_RARRGH, &Sexy::SOUND_NEWSPAPER_RARRGH2, &Sexy::SOUND_NEWSPAPER_RARRGH2}, 0U },
	{ FoleyType::FOLEY_NEWSPAPER_RIP,           -2.0f,  { &Sexy::SOUND_NEWSPAPER_RIP}, 0U },
	{ FoleyType::FOLEY_FLOOP,                   0.0f,   { &Sexy::SOUND_FLOOP}, 0U },
	{ FoleyType::FOLEY_COFFEE,                  0.0f,   { &Sexy::SOUND_COFFEE}, 0U },
	{ FoleyType::FOLEY_LOW_GROAN,               2.0f,   { &Sexy::SOUND_LOWGROAN, &Sexy::SOUND_LOWGROAN2}, 0U },
	{ FoleyType::FOLEY_PRIZE,                   0.0f,   { &Sexy::SOUND_PRIZE}, 0U },
	{ FoleyType::FOLEY_YUCK,                    1.0f,   { &Sexy::SOUND_YUCK, &Sexy::SOUND_YUCK, &Sexy::SOUND_YUCK2}, 0U },
	{ FoleyType::FOLEY_UMBRELLA,                2.0f,   { &Sexy::SOUND_THROW2}, 0U },
	{ FoleyType::FOLEY_GRASSSTEP,               2.0f,   { &Sexy::SOUND_GRASSSTEP}, 0U },
	{ FoleyType::FOLEY_SHOVEL,                  5.0f,   { &Sexy::SOUND_SHOVEL}, 0U },
	{ FoleyType::FOLEY_COB_LAUNCH,              10.0f,  { &Sexy::SOUND_COBLAUNCH}, 0U },
	{ FoleyType::FOLEY_WATERING,                10.0f,  { &Sexy::SOUND_WATERING}, 0U },
	{ FoleyType::FOLEY_POLEVAULT,               5.0f,   { &Sexy::SOUND_POLEVAULT}, 0U },
	{ FoleyType::FOLEY_GRAVESTONE_RUMBLE,       10.0f,  { &Sexy::SOUND_GRAVESTONE_RUMBLE}, 0U },
	{ FoleyType::FOLEY_DIRT_RISE,               5.0f,   { &Sexy::SOUND_DIRT_RISE}, 0U },
	{ FoleyType::FOLEY_FERTILIZER,              0.0f,   { &Sexy::SOUND_FERTILIZER}, 0U },
	{ FoleyType::FOLEY_PORTAL,                  0.0f,   { &Sexy::SOUND_PORTAL}, 0U },
	{ FoleyType::FOLEY_WAKEUP,                  0.0f,   { &Sexy::SOUND_WAKEUP}, 0U },
	{ FoleyType::FOLEY_BUGSPRAY,                0.0f,   { &Sexy::SOUND_BUGSPRAY}, 0U },
	{ FoleyType::FOLEY_SCREAM,                  0.0f,   { &Sexy::SOUND_SCREAM}, 0U },
	{ FoleyType::FOLEY_PAPER,                   0.0f,   { &Sexy::SOUND_PAPER}, 0U },
	{ FoleyType::FOLEY_MONEYFALLS,              0.0f,   { &Sexy::SOUND_MONEYFALLS}, 0U },
	{ FoleyType::FOLEY_IMP,                     5.0f,   { &Sexy::SOUND_IMP, &Sexy::SOUND_IMP2}, 0U },
	{ FoleyType::FOLEY_HYDRAULIC_SHORT,         3.0f,   { &Sexy::SOUND_HYDRAULIC_SHORT}, 0U },
	{ FoleyType::FOLEY_HYDRAULIC,               0.0f,   { &Sexy::SOUND_HYDRAULIC}, 0U },
	{ FoleyType::FOLEY_GARGANTUDEATH,           3.0f,   { &Sexy::SOUND_GARGANTUDEATH}, 0U },
	{ FoleyType::FOLEY_CERAMIC,                 0.0f,   { &Sexy::SOUND_CERAMIC}, 0U },
	{ FoleyType::FOLEY_BOSS_BOULDER_ATTACK,     0.0f,   { &Sexy::SOUND_BOSSBOULDERATTACK}, 0U },
	{ FoleyType::FOLEY_CHIME,                   0.0f,   { &Sexy::SOUND_CHIME}, 0U },
	{ FoleyType::FOLEY_CRAZY_DAVE_SHORT,        0.0f,   { &Sexy::SOUND_CRAZYDAVESHORT1, &Sexy::SOUND_CRAZYDAVESHORT2, &Sexy::SOUND_CRAZYDAVESHORT3}, 16U },
	{ FoleyType::FOLEY_CRAZY_DAVE_LONG,         0.0f,   { &Sexy::SOUND_CRAZYDAVELONG1, &Sexy::SOUND_CRAZYDAVELONG2, &Sexy::SOUND_CRAZYDAVELONG3}, 16U },
	{ FoleyType::FOLEY_CRAZY_DAVE_EXTRA_LONG,   0.0f,   { &Sexy::SOUND_CRAZYDAVEEXTRALONG1, &Sexy::SOUND_CRAZYDAVEEXTRALONG2, &Sexy::SOUND_CRAZYDAVEEXTRALONG3}, 16U },
	{ FoleyType::FOLEY_CRAZY_DAVE_CRAZY,        0.0f,   { &Sexy::SOUND_CRAZYDAVECRAZY}, 0U },
	{ FoleyType::FOLEY_PHONOGRAPH,              0.0f,   { &Sexy::SOUND_PHONOGRAPH}, 0U },
	{ FoleyType::FOLEY_DANCER,                  0.0f,   { &Sexy::SOUND_DANCER}, 6U },
	{ FoleyType::FOLEY_FINAL_FANFARE,           0.0f,   { &Sexy::SOUND_FINALFANFARE}, 0U },
	{ FoleyType::FOLEY_CRAZY_DAVE_SCREAM,       0.0f,   { &Sexy::SOUND_CRAZYDAVESCREAM}, 0U },
	{ FoleyType::FOLEY_CRAZY_DAVE_SCREAM_2,     0.0f,   { &Sexy::SOUND_CRAZYDAVESCREAM2}, 0U }
};

static_assert([] {
    for (int i = 0; i < NUM_FOLEY; ++i)
    {
        const auto& row = gLawnFoleyParamArray[i];
        if (row.mFoleyType != i || !row.mSfxID[0])
            return false;
    }
    return true;
}(), "Each FoleyType needs a matching row and at least one sample");

void TodFoleyInitialize(const FoleyParams* theFoleyParamArray, int theFoleyParamArraySize)
{
	TOD_ASSERT(gFoleyParamArray == nullptr && gFoleyParamArraySize == 0);
	gFoleyParamArray = theFoleyParamArray;
	gFoleyParamArraySize = theFoleyParamArraySize;
}

void TodFoley::ReleaseInstance(FoleyInstance& instance)
{
    const auto index = &instance - mInstances;
    instance.mInstance->Release();
    auto* link = &mFoleyTypeData[instance.mType].mHead;
    while (*link != index + 1)
        link = &mInstances[*link - 1].mNext;
    *link = instance.mNext;
    mActive &= ~(1u << index);
    instance = {};
}

void SoundSystemReleaseFinishedInstances(TodFoley* system)
{
    for (auto active = system->mActive; active; active &= active - 1)
    {
        auto& instance = system->mInstances[std::countr_zero(active)];
        if (!instance.mPaused && !instance.mInstance->IsPlaying())
            system->ReleaseInstance(instance);
    }
}

SoundInstance* AcquireSoundWithFoleyCleanup(SoundManager& manager, TodFoley* system, unsigned id)
{
    // Ordinary samples share the backend channels with Foley.
    if (auto* sound = manager.GetSoundInstance(id))
        return sound;
    if (!system || !system->mActive)
        return nullptr;
    const auto before = system->mActive;
    SoundSystemReleaseFinishedInstances(system);
    return before != system->mActive ? manager.GetSoundInstance(id) : nullptr;
}

struct FoleyTypeState
{
    FoleyInstance* first = nullptr;
    unsigned occupied = 0;
    bool recent = false;
};

static FoleyTypeState InspectFoleyType(TodFoley& system, FoleyType type, bool limitRate = false)
{
    FoleyTypeState state;
    auto slot = system.mFoleyTypeData[type].mHead;
    while (slot)
    {
        auto& instance = system.mInstances[slot - 1];
        slot = instance.mNext;
        if (!instance.mPaused && !instance.mInstance->IsPlaying())
        {
            system.ReleaseInstance(instance);
            continue;
        }
        // Stop order follows the original type-local slot, even after reuse.
        if (!state.first || instance.mTypeSlot < state.first->mTypeSlot)
            state.first = &instance;
        state.occupied |= 1u << instance.mTypeSlot;
        if (limitRate && gSexyAppBase->mUpdateCount - instance.mStartTime < 10U)
        {
            state.recent = true;
            break;
        }
    }
    return state;
}

static const FoleyParams* LookupFoley(FoleyType theFoleyType)
{
	TOD_ASSERT(theFoleyType >= 0 && theFoleyType < gFoleyParamArraySize);
	TOD_ASSERT(gFoleyParamArraySize <= NUM_FOLEY);
	const FoleyParams* aFoleyParams = &gFoleyParamArray[(int)theFoleyType];
	TOD_ASSERT(aFoleyParams->mFoleyType == theFoleyType);
	return aFoleyParams;
}

//0x515020
void TodFoley::PlayFoleyPitch(FoleyType theFoleyType, float thePitch)
{
	const FoleyParams* aFoleyParams = LookupFoley(theFoleyType);
    const bool limitRate = !TestBit(aFoleyParams->mFoleyFlags, FOLEYFLAGS_LOOP);
    const auto state = InspectFoleyType(*this, theFoleyType, limitRate);
    if (state.recent)
        return;
    if (state.first && TestBit(aFoleyParams->mFoleyFlags, FOLEYFLAGS_ONE_AT_A_TIME))
    {
        ++state.first->mRefCount;
        state.first->mStartTime = gSexyAppBase->mUpdateCount;
        return;
    }
    const int typeSlot = std::countr_one(state.occupied);
    if (typeSlot == MAX_FOLEY_INSTANCES)
        return;

	int aVariations = 0;
	intptr_t aVariationsArray[10];
	FoleyTypeData* aFoleyData = &mFoleyTypeData[(int)theFoleyType];
	for (int i = 0; i < 10; i++)
	{
		if (!TestBit(aFoleyParams->mFoleyFlags, FoleyFlags::FOLEYFLAGS_DONT_REPEAT) || aFoleyData->mLastVariationPlayed != i)  // 如果未重复或不禁止重复
		{
			if (aFoleyParams->mSfxID[i] == nullptr)
				break;
			aVariationsArray[aVariations] = i;
			aVariations++;
		}
	}
	TOD_ASSERT(aVariations > 0);
	int aVariation = TodPickFromArray(aVariationsArray, aVariations);
    aFoleyData->mLastVariationPlayed = static_cast<std::int8_t>(aVariation);
    if (mActive == UINT32_MAX)
    {
        SoundSystemReleaseFinishedInstances(this);
        if (mActive == UINT32_MAX)
            return;
    }
    auto* sound = AcquireSoundWithFoleyCleanup(*gSexyAppBase->mSoundManager, this, *aFoleyParams->mSfxID[aVariation]);
    if (!sound)
        return;

    const int index = std::countr_one(mActive);
    auto& instance = mInstances[index];
    instance.mInstance = sound;
    instance.mRefCount = 1;
    instance.mStartTime = gSexyAppBase->mUpdateCount;
    instance.mType = static_cast<FoleyInstance::TypeIndex>(theFoleyType);
    instance.mTypeSlot = static_cast<std::uint8_t>(typeSlot);
    instance.mNext = aFoleyData->mHead;
    aFoleyData->mHead = static_cast<std::uint8_t>(index + 1);
    mActive |= 1u << index;
    if (thePitch != 0.0f)
        sound->AdjustPitch(thePitch);
    if (TestBit(aFoleyParams->mFoleyFlags, FOLEYFLAGS_USES_MUSIC_VOLUME))
        ApplyMusicVolume(&instance);
    if (!sound->Play(TestBit(aFoleyParams->mFoleyFlags, FOLEYFLAGS_LOOP), false))
        ReleaseInstance(instance);
}

//0x515240
// GOTY @Patoke: 0x51F900
void TodFoley::PlayFoley(FoleyType theFoleyType)
{
	const FoleyParams* aFoleyParams = LookupFoley(theFoleyType);
	float aPitch = 0.0f;
	if (aFoleyParams->mPitchRange != 0.0f)  // 如果定义了音高范围
		aPitch = Sexy::Rand(aFoleyParams->mPitchRange);  // 在范围内随机选取一个音高
	PlayFoleyPitch(theFoleyType, aPitch);
}

//0x515290
void TodFoley::StopFoley(FoleyType theFoleyType)
{
    auto* aFoleyInstance = InspectFoleyType(*this, theFoleyType).first;
	if (aFoleyInstance == nullptr)
		return;

	TOD_ASSERT(aFoleyInstance->mRefCount > 0);
	TOD_ASSERT(aFoleyInstance->mInstance);
    if (--aFoleyInstance->mRefCount == 0)
        ReleaseInstance(*aFoleyInstance);
}

void TodFoley::GamePause(bool entering)
{
    SoundSystemReleaseFinishedInstances(this);
    for (auto active = mActive; active; active &= active - 1)
    {
        auto& instance = mInstances[std::countr_zero(active)];
        const auto flags = gFoleyParamArray[instance.mType].mFoleyFlags;
        if (instance.mPaused == entering || !TestBit(flags, FOLEYFLAGS_MUTE_ON_PAUSE))
            continue;
        auto* sound = static_cast<NativeSoundInstance*>(instance.mInstance);
        if (entering)
            sound->PausePlayback(instance.mPauseOffset);
        else
            sound->ResumePlayback(instance.mPauseOffset, TestBit(flags, FOLEYFLAGS_LOOP));
        instance.mPaused = entering;
    }
}

void TodFoley::CancelPausedFoley()
{
    SoundSystemReleaseFinishedInstances(this);
    for (auto active = mActive; active; active &= active - 1)
    {
        auto& instance = mInstances[std::countr_zero(active)];
        if (instance.mPaused)
            ReleaseInstance(instance);
    }
}

//0x515460
void TodFoley::ApplyMusicVolume(FoleyInstance* theFoleyInstance)
{
	if (gSexyAppBase->mSfxVolume < 1e-6)
		theFoleyInstance->mInstance->SetVolume(0.0);
	else
		theFoleyInstance->mInstance->SetVolume(gSexyAppBase->mMusicVolume / gSexyAppBase->mSfxVolume);  // 这样得到的音量在乘以音效音量后就与音乐音量相等
}

//0x5154A0
void TodFoley::RehookupSoundWithMusicVolume()
{
    SoundSystemReleaseFinishedInstances(this);
    for (auto active = mActive; active; active &= active - 1)
    {
        auto& instance = mInstances[std::countr_zero(active)];
        if (TestBit(gFoleyParamArray[instance.mType].mFoleyFlags, FOLEYFLAGS_USES_MUSIC_VOLUME))
            ApplyMusicVolume(&instance);
    }
}

//0x515560
bool TodFoley::IsFoleyPlaying(FoleyType theFoleyType)
{
    return InspectFoleyType(*this, theFoleyType).first != nullptr;
}
