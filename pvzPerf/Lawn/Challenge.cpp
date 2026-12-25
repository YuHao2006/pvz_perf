#include "Sexy.TodLib/generated/ReanimSprites.h"
#include "LandscapeHud.h"
#include "LawnCommon.h"
#include "Pickup.h"
#include "Board.h"
#include "Plant.h"
#include "Zombie.h"
#include "GridItem.h"
#include "Cutscene.h"
#include "ZenGarden.h"
#include "LawnMower.h"
#include "Challenge.h"
#include "SeedPacket.h"
#include "LawnApp.h"
#include "graphics/DDInterface.h"
#include "Resources.h"
#include "CursorObject.h"
#include "System/Music.h"
#include "ToolTipWidget.h"
#include "MessageWidget.h"
#include "GameConstants.h"
#include "System/PlayerInfo.h"
#include "Widget/GameButton.h"
#include "Widget/StoreScreen.h"
#include "Sexy.TodLib/TodDebug.h"
#include "Sexy.TodLib/TodFoley.h"
#include "Sexy.TodLib/TodCommon.h"
#include "graphics/Font.h"
#include "Sexy.TodLib/Reanimator.h"
#include "Sexy.TodLib/EffectSystem.h"
#include "misc/Debug.h"
#include "misc/MTRand.h"
#include "misc/FrameCounterMath.h"
#include "Sexy.TodLib/TodParticle.h"
#include "Sexy.TodLib/TodStringFile.h"
#include "Sexy.TodLib/generated/EntityStrings.h"
#include "widget/WidgetManager.h"
#include "Widget/AchievementsWidget.h"
#include <chrono>
#include <stdexcept>

using namespace std::chrono_literals;

int gZombieWaves[NUM_LEVELS] = {  //0x6A34E8
	4,  6,  8,  10, 8,  10, 20, 10, 20, 20,
	10, 20, 10, 20, 10, 10, 20, 10, 20, 20,
	10, 20, 20, 30, 20, 20, 30, 20, 30, 30,
	10, 20, 10, 20, 20, 10, 20, 10, 20, 20,
	10, 20, 20, 30, 20, 20, 30, 20, 30, 30,
};

ZombieAllowedLevels gZombieAllowedLevels[NUM_ZOMBIE_TYPES] = {  //0x6A35B0
	{ ZOMBIE_NORMAL,
		{
			1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
			1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
			1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
			1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
			1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
		}
	},
	{ ZOMBIE_FLAG,
		{
			1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
			1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
			1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
			1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
			1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
		}
	},
	{ ZOMBIE_TRAFFIC_CONE,
		{
			0, 0, 1, 1, 1, 1, 1, 1, 1, 1,
			0, 1, 1, 1, 1, 1, 1, 1, 1, 1,
			1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
			1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
			1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
		}
	},
	{ ZOMBIE_POLEVAULTER,
		{
			0, 0, 0, 0, 0, 1, 1, 0, 1, 1,
			0, 0, 0, 1, 1, 0, 0, 0, 0, 0,
			0, 0, 0, 1, 0, 0, 0, 0, 1, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 1, 0, 0, 0, 0, 0, 0, 0, 0,
		}
	},
	{ ZOMBIE_PAIL,
		{
			0, 0, 0, 0, 0, 0, 0, 1, 1, 1,
			0, 1, 0, 0, 1, 0, 0, 0, 0, 0,
			0, 1, 0, 1, 0, 0, 1, 0, 1, 1,
			0, 0, 0, 0, 0, 0, 1, 0, 1, 1,
			0, 1, 0, 0, 1, 0, 0, 0, 1, 1,
		}
	},
	{ ZOMBIE_NEWSPAPER,
		{
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			1, 1, 0, 0, 1, 0, 0, 0, 0, 0,
			0, 1, 0, 1, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
		}
	},
	{ ZOMBIE_DOOR,
		{
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 1, 1, 0, 0, 1, 0, 1, 1,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
		}
	},
	{ ZOMBIE_FOOTBALL,
		{
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 1, 1, 0, 0, 1,
			0, 1, 0, 0, 1, 0, 0, 0, 0, 0,
			0, 1, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 1, 0, 0, 0, 0, 0, 0,
		}
	},
	{ ZOMBIE_DANCER,
		{
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 1, 1, 1,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
		}
	},
	{ ZOMBIE_BACKUP_DANCER,
		{
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 1, 1, 1,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0
		}
	},
	{ ZOMBIE_DUCKY_TUBE, { 0 } },
	{ ZOMBIE_SNORKEL,
		{
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 1, 1, 1, 0, 1, 0, 0, 1,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
		}
	},
	{ ZOMBIE_ZAMBONI,
		{
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 1, 1, 0, 1, 1,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
		}
	},
	{ ZOMBIE_BOBSLED,
		{
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 1, 1, 0, 1, 1,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
		}
	},
	{ ZOMBIE_DOLPHIN_RIDER,
		{
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 1, 1, 1,
			0, 0, 0, 1, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
		}
	},
	{ ZOMBIE_JACK_IN_THE_BOX,
		{
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			1, 1, 0, 0, 0, 0, 1, 0, 0, 1,
			0, 0, 0, 0, 0, 0, 0, 0, 1, 1,
		}
	},
	{ ZOMBIE_BALLOON,
		{
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 1, 1, 0, 0, 0, 0, 1, 1,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
		}
	},
	{ ZOMBIE_DIGGER,
		{
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 1, 1, 0, 0, 1,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
		}
	},
	{ ZOMBIE_POGO,
		{
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 1, 1, 1,
			0, 0, 0, 1, 0, 0, 0, 0, 0, 0,
		}
	},
	{ ZOMBIE_YETI, {0} },
	{ ZOMBIE_BUNGEE,
		{
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			1, 1, 0, 0, 0, 0, 1, 0, 1, 1,
		}
	},
	{ ZOMBIE_LADDER,
		{
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 1, 1, 1, 0, 1, 0, 1, 1,
		}
	},
	{ ZOMBIE_CATAPULT,
		{
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 1, 1, 0, 1, 1,
		}
	},
	{ ZOMBIE_GARGANTUAR,
		{
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 1, 1, 1,
		}
	},
	{ ZOMBIE_IMP,
		{
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 1, 1, 1,
		}
	},
	{ ZOMBIE_BOSS, {0} },
	{ ZOMBIE_PEA_HEAD, {0} },
	{ ZOMBIE_WALLNUT_HEAD, {0} },
	{ ZOMBIE_JALAPENO_HEAD, {0} },
	{ ZOMBIE_GATLING_HEAD, {0} },
	{ ZOMBIE_SQUASH_HEAD, {0} },
	{ ZOMBIE_TALLNUT_HEAD, {0} },
	{ ZOMBIE_REDEYE_GARGANTUAR, {0} },
};

static constexpr SeedType gArtChallengeWallnut[MAX_GRID_SIZE_Y][MAX_GRID_SIZE_X] = {  //0x6A3260
	{SEED_NONE,     SEED_NONE,      SEED_NONE,      SEED_NONE,      SEED_WALLNUT,   SEED_WALLNUT,   SEED_WALLNUT,   SEED_NONE,      SEED_NONE},
	{SEED_NONE,     SEED_NONE,      SEED_NONE,      SEED_WALLNUT,   SEED_NONE,      SEED_NONE,      SEED_NONE,      SEED_WALLNUT,   SEED_NONE},
	{SEED_NONE,     SEED_NONE,      SEED_NONE,      SEED_WALLNUT,   SEED_NONE,      SEED_NONE,      SEED_NONE,      SEED_WALLNUT,   SEED_NONE},
	{SEED_NONE,     SEED_NONE,      SEED_NONE,      SEED_WALLNUT,   SEED_NONE,      SEED_NONE,      SEED_NONE,      SEED_WALLNUT,   SEED_NONE},
	{SEED_NONE,     SEED_NONE,      SEED_NONE,      SEED_NONE,      SEED_WALLNUT,   SEED_WALLNUT,   SEED_WALLNUT,   SEED_NONE,      SEED_NONE},
	{SEED_NONE,     SEED_NONE,      SEED_NONE,      SEED_NONE,      SEED_NONE,      SEED_NONE,      SEED_NONE,      SEED_NONE,      SEED_NONE}
};

static constexpr SeedType gArtChallengeSunFlower[MAX_GRID_SIZE_Y][MAX_GRID_SIZE_X] = {  //0x6A3338
	{SEED_NONE,     SEED_NONE,      SEED_STARFRUIT, SEED_STARFRUIT, SEED_STARFRUIT, SEED_NONE,      SEED_NONE,      SEED_NONE,      SEED_NONE},
	{SEED_NONE,     SEED_STARFRUIT, SEED_WALLNUT,   SEED_WALLNUT,   SEED_WALLNUT,   SEED_STARFRUIT, SEED_NONE,      SEED_NONE,      SEED_NONE},
	{SEED_NONE,     SEED_NONE,      SEED_STARFRUIT, SEED_STARFRUIT, SEED_STARFRUIT, SEED_NONE,      SEED_NONE,      SEED_NONE,      SEED_NONE},
	{SEED_NONE,     SEED_NONE,      SEED_NONE,      SEED_UMBRELLA,  SEED_NONE,      SEED_NONE,      SEED_NONE,      SEED_NONE,      SEED_NONE},
	{SEED_NONE,     SEED_NONE,      SEED_UMBRELLA,  SEED_UMBRELLA,  SEED_UMBRELLA,  SEED_NONE,      SEED_NONE,      SEED_NONE,      SEED_NONE},
	{SEED_NONE,     SEED_NONE,      SEED_NONE,      SEED_NONE,      SEED_NONE,      SEED_NONE,      SEED_NONE,      SEED_NONE,      SEED_NONE}
};

static constexpr SeedType gArtChallengeStarFruit[MAX_GRID_SIZE_Y][MAX_GRID_SIZE_X] = {  //0x6A3410
	{SEED_NONE,     SEED_NONE,      SEED_NONE,      SEED_STARFRUIT, SEED_NONE,      SEED_NONE,      SEED_NONE,      SEED_NONE,      SEED_NONE},
	{SEED_NONE,     SEED_NONE,      SEED_NONE,      SEED_STARFRUIT, SEED_STARFRUIT, SEED_NONE,      SEED_NONE,      SEED_NONE,      SEED_NONE},
	{SEED_NONE,     SEED_STARFRUIT, SEED_STARFRUIT, SEED_STARFRUIT, SEED_STARFRUIT, SEED_STARFRUIT, SEED_STARFRUIT, SEED_NONE,      SEED_NONE},
	{SEED_NONE,     SEED_NONE,      SEED_NONE,      SEED_STARFRUIT, SEED_STARFRUIT, SEED_STARFRUIT, SEED_NONE,      SEED_NONE,      SEED_NONE},
	{SEED_NONE,     SEED_NONE,      SEED_NONE,      SEED_STARFRUIT, SEED_NONE,      SEED_NONE,      SEED_STARFRUIT, SEED_NONE,      SEED_NONE},
	{SEED_NONE,     SEED_NONE,      SEED_NONE,      SEED_NONE,      SEED_NONE,      SEED_NONE,      SEED_NONE,      SEED_NONE,      SEED_NONE}
};

//0x41F1B0
Challenge::Challenge() : mCloudsCounter{}
{
	mBoard = UI::board;
	mBeghouledMouseCapture = false;
	mBeghouledMouseDownX = 0;
	mBeghouledMouseDownY = 0;
	mChallengeStateCounter.Arm(mStateTimeNs, 0);
	mConveyorBeltCounter.Arm(mBeltTimeNs, 0);
	mChallengeScore = 0;
	mChallengeState = STATECHALLENGE_NORMAL;
	mShowBowlingLine = false;
	mLastConveyorSeedType = SEED_NONE;
	mSurvivalStage = 0;
	mSlotMachineRollCount = 0;
	mReanimChallenge = REANIMATIONID_NULL;
	mChallengeGridX = 0;
	mChallengeGridY = 0;
	mScaryPotterPots = 0;
	mBeghouledMatchesThisMove = 0;
	mRainCounter.Arm(mWeatherTimeNs, 0);
	mTreeOfWisdomTalkIndex = 0;
	for (int i = 0; i < 6; i++)
		mReanimClouds[i] = REANIMATIONID_NULL;
	memset(mBeghouledEated, 0, sizeof(mBeghouledEated));
	for (int i = 0; i < (int)BeghouledUpgrade::NUM_BEGHOULED_UPGRADES; i++)
		mBeghouledPurcasedUpgrade[i] = false;

	if (UI::board && Lawn::gameMode == GAMEMODE_MINIGAME_SLOT_MACHINE)
	{
		ReanimatorEnsureDefinitionLoaded(REANIM_SLOT_MACHINE_HANDLE, true);
		// The authored handle origin is local to the seed bank, independent of
		// the current viewport and the Board camera used by hit testing.
		Reanimation* aHandleReanim = Effects::NewReanimationPtr(96, -20, BoardDrawPlacement::BeforeBackdrop(), REANIM_SLOT_MACHINE_HANDLE, static_cast<std::int64_t>(mBoard->mLevelTimeNs));
		aHandleReanim->ApplyRate(0.0f);
		mReanimChallenge = Effects::ReanimationGetID(aHandleReanim);
	}
}

//0x41F320
static constexpr ReanimAction aGrowLayers[] = {
		ReanimActions::treeofWisdom::anim_grow1,
		ReanimActions::treeofWisdom::anim_grow2,
		ReanimActions::treeofWisdom::anim_grow3,
		ReanimActions::treeofWisdom::anim_grow4,
		ReanimActions::treeofWisdom::anim_grow5,
		ReanimActions::treeofWisdom::anim_grow6,
		ReanimActions::treeofWisdom::anim_grow7,
		ReanimActions::treeofWisdom::anim_grow8,
		ReanimActions::treeofWisdom::anim_grow9,
		ReanimActions::treeofWisdom::anim_grow10,
		ReanimActions::treeofWisdom::anim_grow11,
		ReanimActions::treeofWisdom::anim_grow12,
		ReanimActions::treeofWisdom::anim_grow13,
		ReanimActions::treeofWisdom::anim_grow14,
		ReanimActions::treeofWisdom::anim_grow15,
		ReanimActions::treeofWisdom::anim_grow16,
		ReanimActions::treeofWisdom::anim_grow17,
		ReanimActions::treeofWisdom::anim_grow18,
		ReanimActions::treeofWisdom::anim_grow19,
		ReanimActions::treeofWisdom::anim_grow20,
		ReanimActions::treeofWisdom::anim_grow21,
		ReanimActions::treeofWisdom::anim_grow22,
		ReanimActions::treeofWisdom::anim_grow23,
		ReanimActions::treeofWisdom::anim_grow24,
		ReanimActions::treeofWisdom::anim_grow25,
		ReanimActions::treeofWisdom::anim_grow26,
		ReanimActions::treeofWisdom::anim_grow27,
		ReanimActions::treeofWisdom::anim_grow28,
		ReanimActions::treeofWisdom::anim_grow29,
		ReanimActions::treeofWisdom::anim_grow30,
		ReanimActions::treeofWisdom::anim_grow31,
		ReanimActions::treeofWisdom::anim_grow32,
		ReanimActions::treeofWisdom::anim_grow33,
		ReanimActions::treeofWisdom::anim_grow34,
		ReanimActions::treeofWisdom::anim_grow35,
		ReanimActions::treeofWisdom::anim_grow36,
		ReanimActions::treeofWisdom::anim_grow37,
		ReanimActions::treeofWisdom::anim_grow38,
		ReanimActions::treeofWisdom::anim_grow39,
		ReanimActions::treeofWisdom::anim_grow40,
		ReanimActions::treeofWisdom::anim_grow41,
		ReanimActions::treeofWisdom::anim_grow42,
		ReanimActions::treeofWisdom::anim_grow43,
		ReanimActions::treeofWisdom::anim_grow44,
		ReanimActions::treeofWisdom::anim_grow45,
		ReanimActions::treeofWisdom::anim_grow46,
		ReanimActions::treeofWisdom::anim_grow47,
		ReanimActions::treeofWisdom::anim_grow48,
		ReanimActions::treeofWisdom::anim_grow49,
		ReanimActions::treeofWisdom::anim_grow50,
		ReanimActions::treeofWisdom::anim_grow51,
	};

void Challenge::LoadBeghouledBoardState(BeghouledBoardState* theBoardState)
{
	for (int i = 0; i < MAX_GRID_SIZE_X; i++)
		for (int j = 0; j < MAX_GRID_SIZE_Y; j++)
			theBoardState->mSeedType[i][j] = SEED_NONE;

	Plant* aPlant = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::plants.IsAllocated(poolSlot))
			continue;
		aPlant = &BoardState::plants[poolSlot];
		if (mBoard->IsPlantDeadAt(poolSlot)) continue;
		theBoardState->mSeedType[aPlant->mPlantCol][aPlant->mRow] = aPlant->mSeedType;
	}
}

//0x41F380
void Challenge::InitLevel()
{
	if (Lawn::gameMode == GAMEMODE_MINIGAME_RAINING_SEEDS)
	{
		mChallengeStateCounter.Arm(mStateTimeNs, 100);
		Lawn::PlayFoley(FOLEY_RAIN);
	}
	if (Lawn::IsStormyNightLevel())
	{
		mChallengeState = STATECHALLENGE_STORM_FLASH_2;
		mChallengeStateCounter.Arm(mStateTimeNs, 100);
		Lawn::PlayFoley(FOLEY_RAIN);
	}
	if (Lawn::IsFinalBossLevel())
	{
		mBoard->mSeedBank->AddSeed(SEED_CABBAGEPULT);
		mBoard->mSeedBank->AddSeed(SEED_JALAPENO);
		mBoard->mSeedBank->AddSeed(SEED_CABBAGEPULT);
		mBoard->mSeedBank->AddSeed(SEED_ICESHROOM);
		mConveyorBeltCounter.Arm(mBeltTimeNs, 1000);
	}
	if (Lawn::gameMode == GAMEMODE_LIMBO_ZEN_GARDEN)
	{
		Lawn::zenGarden->mGardenType = GARDEN_MAIN;
		Lawn::zenGarden->ZenGardenInitLevel();
	}
	if (Lawn::gameMode == GAMEMODE_MINIGAME_COLUMN)
	{
		mBoard->mSeedBank->AddSeed(SEED_POTATOMINE);
		mBoard->mSeedBank->AddSeed(SEED_TALLNUT);
		mBoard->mSeedBank->AddSeed(SEED_MELONPULT);
		mBoard->mSeedBank->AddSeed(SEED_MAGNETSHROOM);
		mBoard->mSeedBank->AddSeed(SEED_INSTANT_COFFEE);
		mBoard->mSeedBank->AddSeed(SEED_MELONPULT);
		mConveyorBeltCounter.Arm(mBeltTimeNs, 1000);
	}
	if (Lawn::gameMode == GAMEMODE_MINIGAME_INVISIGHOUL)
	{
		mBoard->mSeedBank->AddSeed(SEED_PEASHOOTER);
		mBoard->mSeedBank->AddSeed(SEED_ICESHROOM);
		mConveyorBeltCounter.Arm(mBeltTimeNs, 1000);
	}
	if (Lawn::IsIZombieLevel())
	{
		IZombieInitLevel();
	}
	if (Lawn::IsScaryPotterLevel())
	{
		ScaryPotterPopulate();
	}
	if (Lawn::IsFirstTimeAdventureMode() && mBoard->mLevel == 5)
	{
		mBoard->NewPlant(5, 1, SEED_PEASHOOTER, SEED_NONE);
		mBoard->NewPlant(7, 2, SEED_PEASHOOTER, SEED_NONE);
		mBoard->NewPlant(6, 3, SEED_PEASHOOTER, SEED_NONE);
	}
	if (Lawn::gameMode == GAMEMODE_MINIGAME_BEGHOULED_TWIST)
	{
		mChallengeGridX = -1;
		mChallengeGridY = -1;
	}
	if (Lawn::gameMode == GAMEMODE_TREE_OF_WISDOM)
	{
		TreeOfWisdomInit();
	}
}

//0x41F6E0
void Challenge::StartLevel()
{
	if (Lawn::IsWhackAZombieLevel())
	{
		mBoard->mCursorObject->mCursorType = CURSOR_TYPE_HAMMER;
		mBoard->mNextZombieWaveTimeNs = static_cast<long long>(mBoard->mLevelTimeNs) + 2'000'000'000LL;
		mBoard->mZombieWaveCountdownDurationNs = mBoard->mNextZombieWaveTimeNs - static_cast<long long>(mBoard->mLevelTimeNs);
	}
	if (Lawn::IsStormyNightLevel())
	{
		mChallengeState = STATECHALLENGE_STORM_FLASH_1;
		mChallengeStateCounter.Arm(mStateTimeNs, 400);
	}
	GameMode aGameMode = Lawn::gameMode;
	if (aGameMode == GAMEMODE_MINIGAME_BOBSLED_BONANZA)
	{
		for (int i = 0; i < MAX_GRID_SIZE_Y; i++)
		{
			if (mBoard->mPlantRow[i] != PLANTROW_POOL)
			{
				mBoard->mIceMinX[i] = 400;
				mBoard->mIceTimer[i].Arm(mBoard->mFieldTimeNs, 0x7FFFFFFF);
			}
		}
	}
	if (Lawn::IsWallnutBowlingLevel())
	{
		mBoard->mNextZombieWaveTimeNs = static_cast<long long>(mBoard->mLevelTimeNs) + 2'000'000'000LL;
		mBoard->mZombieWaveCountdownDurationNs = mBoard->mNextZombieWaveTimeNs - static_cast<long long>(mBoard->mLevelTimeNs);
		mBoard->mSeedBank->AddSeed(SEED_WALLNUT);
		mConveyorBeltCounter.Arm(mBeltTimeNs, 400);
		mShowBowlingLine = true;
	}
	if (aGameMode == GAMEMODE_LIMBO_SHOVEL || aGameMode == GAMEMODE_LIMBO_SQUIRREL)
	{
		ShovelAddWallnuts();
	}
	if (Lawn::IsScaryPotterLevel())
	{
		ScaryPotterStart();
	}
	if (Lawn::IsLittleTroubleLevel() || Lawn::IsStormyNightLevel() || Lawn::IsBungeeBlitzLevel() || aGameMode == GAMEMODE_MINIGAME_INVISIGHOUL)
	{
		mBoard->mNextZombieWaveTimeNs = static_cast<long long>(mBoard->mLevelTimeNs) + 2'000'000'000LL;
		mBoard->mZombieWaveCountdownDurationNs = mBoard->mNextZombieWaveTimeNs - static_cast<long long>(mBoard->mLevelTimeNs);
		mConveyorBeltCounter.Arm(mBeltTimeNs, 200);
	}
	if (Lawn::IsSurvivalMode() && mSurvivalStage == 0)
	{
		SexyString aMessage =
			Lawn::IsSurvivalNormal(aGameMode) ? TodReplaceNumberString(gStr.ADVICE_SURVIVE_FLAGS, UiTextPlaceholder::Flags, SURVIVAL_NORMAL_FLAGS) :
			Lawn::IsSurvivalHard(aGameMode) ? TodReplaceNumberString(gStr.ADVICE_SURVIVE_FLAGS, UiTextPlaceholder::Flags, SURVIVAL_HARD_FLAGS) :
			gStr.ADVICE_SURVIVE_ENDLESS;
		mBoard->DisplayAdvice(aMessage, MESSAGE_STYLE_HINT_FAST, ADVICE_SURVIVE_FLAGS);
	}
	if (aGameMode == GAMEMODE_MINIGAME_LAST_STAND && mSurvivalStage == 0)
	{
		mBoard->DisplayAdvice(TodReplaceNumberString(gStr.ADVICE_SURVIVE_FLAGS, UiTextPlaceholder::Flags, LAST_STAND_FLAGS), MESSAGE_STYLE_BIG_MIDDLE_FAST, ADVICE_SURVIVE_FLAGS);
	}
	if (aGameMode == GAMEMODE_LIMBO_ART_CHALLENGE_WALLNUT)
	{
		mBoard->DisplayAdvice(gStr.ADVICE_FILL_IN_WALLNUTS, MESSAGE_STYLE_HINT_FAST, ADVICE_NONE);
	}
	if (aGameMode == GAMEMODE_LIMBO_ART_CHALLENGE_SUNFLOWER)
	{
		mBoard->DisplayAdvice(gStr.ADVICE_FILL_IN_SPACES, MESSAGE_STYLE_HINT_FAST, ADVICE_NONE);
	}
	if (aGameMode == GAMEMODE_MINIGAME_SEEING_STARS)
	{
		mBoard->DisplayAdvice(gStr.ADVICE_FILL_IN_STARFRUIT, MESSAGE_STYLE_HINT_FAST, ADVICE_NONE);
	}
	if (Lawn::IsSlotMachineLevel())
	{
		mBoard->SetTutorialState(TUTORIAL_SLOT_MACHINE_PULL);
	}
	if (aGameMode == GAMEMODE_MINIGAME_BEGHOULED || aGameMode == GAMEMODE_MINIGAME_BEGHOULED_TWIST)
	{
		mBoard->mNextZombieWaveTimeNs = static_cast<long long>(mBoard->mLevelTimeNs) + 2'000'000'000LL;
		mBoard->mZombieWaveCountdownDurationNs = mBoard->mNextZombieWaveTimeNs - static_cast<long long>(mBoard->mLevelTimeNs);
		mChallengeStateCounter.Arm(mStateTimeNs, 1500);
		BeghouledMakeStartBoard();
		BeghouledUpdateCraters();

		if (aGameMode == GAMEMODE_MINIGAME_BEGHOULED)
		{
			mBoard->DisplayAdvice(gStr.ADVICE_BEGHOULED_DRAG_TO_MATCH_3, MESSAGE_STYLE_HINT_FAST, ADVICE_NONE);
		}
		else if (aGameMode == GAMEMODE_MINIGAME_BEGHOULED_TWIST)
		{
			mBoard->DisplayAdvice(gStr.ADVICE_BEGHOULED_TWIST_TO_MATCH_3, MESSAGE_STYLE_HINT_FAST, ADVICE_NONE);
		}
	}
	if (Lawn::IsMiniBossLevel())
	{
		mBoard->mNextZombieWaveTimeNs = static_cast<long long>(mBoard->mLevelTimeNs) + 1'000'000'000LL;
		mBoard->mZombieWaveCountdownDurationNs = mBoard->mNextZombieWaveTimeNs - static_cast<long long>(mBoard->mLevelTimeNs);
		mConveyorBeltCounter.Arm(mBeltTimeNs, 200);
	}
	if (aGameMode == GAMEMODE_MINIGAME_PORTAL_COMBAT)
	{
		PortalStart();
	}
	if (aGameMode == GAMEMODE_MINIGAME_COLUMN)
	{
		mBoard->mCurrentWave = 9;
		mBoard->mNextZombieWaveTimeNs = static_cast<long long>(mBoard->mLevelTimeNs) + 24'000'000'000LL;
	}
	if (aGameMode == GAMEMODE_LIMBO_AIR_RAID || aGameMode == GAMEMODE_MINIGAME_BOBSLED_BONANZA)
	{
		mBoard->mNextZombieWaveTimeNs = static_cast<long long>(mBoard->mLevelTimeNs) + 45'000'000'000LL;
	}
	if (aGameMode == GAMEMODE_MINIGAME_POGO_PARTY)
	{
		mBoard->mNextZombieWaveTimeNs = static_cast<long long>(mBoard->mLevelTimeNs) + 55'000'000'000LL;
	}
	if (aGameMode == GAMEMODE_MINIGAME_ZOMBIQUARIUM)
	{
		mBoard->DisplayAdvice(gStr.ADVICE_ZOMBIQUARIUM_CLICK_TO_FEED, MESSAGE_STYLE_HINT_TALL_FAST, ADVICE_ZOMBIQUARIUM_CLICK_TO_FEED);
		ZombiquariumSpawnSnorkle();
		ZombiquariumSpawnSnorkle();
	}
	if (Lawn::IsIZombieLevel())
	{
		IZombieStart();
	}
	if (Lawn::IsSquirrelLevel())
	{
		SquirrelStart();
	}
}

//0x420150
int Challenge::BeghouledTwistValidMove(int theGridX, int theGridY, BeghouledBoardState* theBoardState)
{
	if (theGridY == -1 || theGridX > 6 || theGridY > 3)
		return false;

	return
		theBoardState->mSeedType[theGridX][theGridY] != SEED_NONE &&
		theBoardState->mSeedType[theGridX + 1][theGridY] != SEED_NONE &&
		theBoardState->mSeedType[theGridX][theGridY + 1] != SEED_NONE &&
		theBoardState->mSeedType[theGridX + 1][theGridY + 1] != SEED_NONE;
}

//0x420190
int Challenge::BeghouledTwistMoveCausesMatch(int theGridX, int theGridY, BeghouledBoardState* theBoardState)
{
	// 1073 00422CD0 also rejects the left-edge sentinel before reading cells.
	if (theGridX == -1 || !BeghouledTwistValidMove(theGridX, theGridY, theBoardState))
		return false;

	SeedType aSeed1 = theBoardState->mSeedType[theGridX][theGridY];
	SeedType aSeed2 = theBoardState->mSeedType[theGridX + 1][theGridY];
	SeedType aSeed3 = theBoardState->mSeedType[theGridX][theGridY + 1];
	SeedType aSeed4 = theBoardState->mSeedType[theGridX + 1][theGridY + 1];

	theBoardState->mSeedType[theGridX + 1][theGridY] = aSeed1;
	theBoardState->mSeedType[theGridX + 1][theGridY + 1] = aSeed2;
	theBoardState->mSeedType[theGridX][theGridY] = aSeed3;
	theBoardState->mSeedType[theGridX][theGridY + 1] = aSeed4;

	int aHasMatch = BeghouledBoardHasMatch(theBoardState);

	theBoardState->mSeedType[theGridX][theGridY] = aSeed1;
	theBoardState->mSeedType[theGridX + 1][theGridY] = aSeed2;
	theBoardState->mSeedType[theGridX][theGridY + 1] = aSeed3;
	theBoardState->mSeedType[theGridX + 1][theGridY + 1] = aSeed4;

	return aHasMatch;
}

//0x420220
int Challenge::BeghouledTwistSquareFromMouse(int theX, int theY, int& theGridX, int& theGridY)
{
	const auto cell = mBoard->PixelToGrid(theX - 40, theY - 40);
	theGridX = cell.mX;
	theGridY = cell.mY;
	if (theGridX == -1 || theGridY == -1 || theGridX > 6 || theGridY > 3)
	{
		theGridX = -1;
		theGridY = -1;
		return false;
	}
	return true;
}

//0x420280
void Challenge::BeghouledTwistMouseDown(int x, int y)
{
	if (mBoard->HasLevelAwardDropped())
		return;

	BeghouledBoardState aBoardState;
	LoadBeghouledBoardState(&aBoardState);

	int aGridX, aGridY;
	if (BeghouledTwistSquareFromMouse(x, y, aGridX, aGridY) && BeghouledTwistValidMove(aGridX, aGridY, &aBoardState))
	{
		Plant* aPlant1 = mBoard->GetTopPlantAt(aGridX, aGridY, TOPPLANT_ANY);
		Plant* aPlant2 = mBoard->GetTopPlantAt(aGridX + 1, aGridY, TOPPLANT_ANY);
		Plant* aPlant3 = mBoard->GetTopPlantAt(aGridX, aGridY + 1, TOPPLANT_ANY);
		Plant* aPlant4 = mBoard->GetTopPlantAt(aGridX + 1, aGridY + 1, TOPPLANT_ANY);
		if (!BeghouledTwistMoveCausesMatch(aGridX, aGridY, &aBoardState))
		{
			{ aPlant1->mX = (mBoard->GridToPixelX(aPlant1->mPlantCol, aPlant1->mRow) + 20); if (aPlant1->IsBowlingNut()) aPlant1->mBowling.mRootBindingGeneration = 0; }
			aPlant2->mY = (mBoard->GridToPixelY(aPlant2->mPlantCol, aPlant2->mRow) + 20);
			aPlant3->mY = (mBoard->GridToPixelY(aPlant3->mPlantCol, aPlant3->mRow) - 20);
			{ aPlant4->mX = (mBoard->GridToPixelX(aPlant4->mPlantCol, aPlant4->mRow) - 20); if (aPlant4->IsBowlingNut()) aPlant4->mBowling.mRootBindingGeneration = 0; }
			Lawn::PlayFoley(FOLEY_FLOOP);
		}
		else
		{
			// 格桶同步（2026-10-04）：twist 旋转四连移直写坐标——普通拖拽
			// 交换已挂桶，此 twist 变体漏挂（同 FallIntoSquare 病）
			const int anOldCol1 = aPlant1->mPlantCol;
			aPlant1->mPlantCol++;
			aPlant1->RefreshDrawPlacement();
			mBoard->MovePlantCellBucket(aPlant1, aPlant1->mRow, anOldCol1);
			const int anOldRow2 = aPlant2->mRow;
			aPlant2->mRow++;
			aPlant2->RefreshDrawPlacement();
			mBoard->MovePlantCellBucket(aPlant2, anOldRow2, aPlant2->mPlantCol);
			const int anOldRow3 = aPlant3->mRow;
			aPlant3->mRow--;
			aPlant3->RefreshDrawPlacement();
			mBoard->MovePlantCellBucket(aPlant3, anOldRow3, aPlant3->mPlantCol);
			const int anOldCol4 = aPlant4->mPlantCol;
			aPlant4->mPlantCol--;
			aPlant4->RefreshDrawPlacement();
			mBoard->MovePlantCellBucket(aPlant4, aPlant4->mRow, anOldCol4);
			BeghouledStartFalling(STATECHALLENGE_BEGHOULED_MOVING);
		}
	}
}

//0x420670
void Challenge::BeghouledStartFalling(ChallengeState theState)
{
	mChallengeState = theState;
	mChallengeStateCounter.Arm(mStateTimeNs, 100);
	BeghouledCancelMatchFlashing();
	mBoard->ClearAdvice(AdviceType::ADVICE_BEGHOULED_NO_MOVES);
}

//0x4206E0
int Challenge::BeghouledIsValidMove(int theFromX, int theFromY, int theToX, int theToY, BeghouledBoardState* theBoardState)
{
	if (theFromX < 0 || theFromX > BEGHOULED_MAX_GRIDSIZEX || theToX < 0 || theToX > BEGHOULED_MAX_GRIDSIZEX ||
		theFromY < 0 || theFromY > BEGHOULED_MAX_GRIDSIZEY || theToY < 0 || theToY > BEGHOULED_MAX_GRIDSIZEY ||
		mBeghouledEated[theFromX][theFromY] || mBeghouledEated[theToX][theToY])
		return false;

	SeedType aSeedFrom = theBoardState->mSeedType[theFromX][theFromY];
	SeedType aSeedTo = theBoardState->mSeedType[theToX][theToY];
	if (aSeedFrom == SEED_NONE)
		return false;

	theBoardState->mSeedType[theFromX][theFromY] = aSeedTo;
	theBoardState->mSeedType[theToX][theToY] = aSeedFrom;

	int aValid = BeghouledBoardHasMatch(theBoardState);

	theBoardState->mSeedType[theFromX][theFromY] = aSeedFrom;
	theBoardState->mSeedType[theToX][theToY] = aSeedTo;

	return aValid;
}

//0x420760
void Challenge::BeghouledDragUpdate(int x, int y)
{
	int aDeltaX = x - mBeghouledMouseDownX;
	int aDeltaY = y - mBeghouledMouseDownY;
	if (abs(aDeltaX) >= 10 || abs(aDeltaY) >= 10)
	{
		mBoard->ClearAdvice(ADVICE_BEGHOULED_DRAG_TO_MATCH_3);
		mBeghouledMouseCapture = false;

		const auto [aGridXFrom, aGridYFrom] = mBoard->PixelToGrid(mBeghouledMouseDownX, mBeghouledMouseDownY);
		int aGridXTo, aGridYTo;
		if (abs(aDeltaX) > abs(aDeltaY))
		{
			aGridXTo = aGridXFrom + (aDeltaX > 0 ? 1 : -1);
			aGridYTo = aGridYFrom;
		}
		else
		{
			aGridXTo = aGridXFrom;
			aGridYTo = aGridYFrom + (aDeltaY > 0 ? 1 : -1);
		}

		BeghouledBoardState aBoardState;
		LoadBeghouledBoardState(&aBoardState);
		Plant* aPlantFrom = mBoard->GetTopPlantAt(aGridXFrom, aGridYFrom, TOPPLANT_ANY);
		if (!BeghouledIsValidMove(aGridXFrom, aGridYFrom, aGridXTo, aGridYTo, &aBoardState))
		{
			if (aPlantFrom)
			{
				if (aGridXTo > aGridXFrom)			{ aPlantFrom->mX += (30); if (aPlantFrom->IsBowlingNut()) aPlantFrom->mBowling.mRootBindingGeneration = 0; }
				else if (aGridXTo < aGridXFrom)		{ aPlantFrom->mX -= (30); if (aPlantFrom->IsBowlingNut()) aPlantFrom->mBowling.mRootBindingGeneration = 0; }
				else if (aGridYTo > aGridYFrom)		aPlantFrom->mY += (30);
				else if (aGridYTo < aGridYFrom)		aPlantFrom->mY -= (30);

				Lawn::PlayFoley(FOLEY_FLOOP);
			}
		}
		else
		{
			Plant* aPlantTo = mBoard->GetTopPlantAt(aGridXTo, aGridYTo, TOPPLANT_ANY);

			if (aPlantFrom)
			{
				const int anOldRow = aPlantFrom->mRow, anOldCol = aPlantFrom->mPlantCol;
				aPlantFrom->mPlantCol = aGridXTo;
				aPlantFrom->mRow = aGridYTo;
				aPlantFrom->RefreshDrawPlacement();
				mBoard->MovePlantCellBucket(aPlantFrom, anOldRow, anOldCol);
			}

			if (aPlantTo)
			{
				const int anOldRow = aPlantTo->mRow, anOldCol = aPlantTo->mPlantCol;
				aPlantTo->mPlantCol = aGridXFrom;
				aPlantTo->mRow = aGridYFrom;
				aPlantTo->RefreshDrawPlacement();
				mBoard->MovePlantCellBucket(aPlantTo, anOldRow, anOldCol);
			}

			BeghouledStartFalling(STATECHALLENGE_BEGHOULED_MOVING);
		}
	}
}

SeedType Challenge::BeghouledGetPlantAt(int theGridX, int theGridY, BeghouledBoardState* theBoardState)
{
	if (theGridX < 0 || theGridX > BEGHOULED_MAX_GRIDSIZEX || theGridY < 0 || theGridY > BEGHOULED_MAX_GRIDSIZEY)
		return SEED_NONE;

	return theBoardState->mSeedType[theGridX][theGridY];
}

//0x420A50
void Challenge::BeghouledRemoveHorizontalMatch(int theGridX, int theGridY, BeghouledBoardState* theBoardState)
{
	SeedType aSeedType = BeghouledGetPlantAt(theGridX, theGridY, theBoardState);
	do
	{
		Plant* aPlant = mBoard->GetTopPlantAt(theGridX, theGridY, TOPPLANT_ANY);
		if (aPlant)
		{
			aPlant->Die(static_cast<std::int64_t>(mBoard->mLevelTimeNs), Effects::animations->mVisualTimeNs, static_cast<std::int64_t>(mBoard->mLevelTimeNs));

		}
		theGridX++;
	} while (BeghouledGetPlantAt(theGridX, theGridY, theBoardState) == aSeedType);
}

//0x420B60
void Challenge::BeghouledRemoveVerticalMatch(int theGridX, int theGridY, BeghouledBoardState* theBoardState)
{
	SeedType aSeedType = BeghouledGetPlantAt(theGridX, theGridY, theBoardState);
	do
	{
		Plant* aPlant = mBoard->GetTopPlantAt(theGridX, theGridY, TOPPLANT_ANY);
		if (aPlant)
		{
			aPlant->Die(static_cast<std::int64_t>(mBoard->mLevelTimeNs), Effects::animations->mVisualTimeNs, static_cast<std::int64_t>(mBoard->mLevelTimeNs));
		}
		theGridY++;
	} while (BeghouledGetPlantAt(theGridX, theGridY, theBoardState) == aSeedType);
}

//0x420C60
void Challenge::BeghouledFallIntoSquare(int theGridX, int theGridY, BeghouledBoardState* theBoardState)
{
	if (mBeghouledEated[theGridX][theGridY])
		return;

	for (int aGridY = theGridY - 1; aGridY >= 0; aGridY--)
	{
		Plant* aPlant = mBoard->GetTopPlantAt(theGridX, aGridY, TOPPLANT_ANY);
		if (aPlant)
		{
			// 格桶同步（2026-10-04 B 树实测抓获：下落直写 mRow 不过桶→桶失步
			// →GetTopPlantAt 全瞎→消除 Die 错对象→匹配永存→卡死。格桶落地时
			// 本站漏挂——拖拽交换/禅园两站已挂，唯此站漏）
			const int anOldRow = aPlant->mRow;
			aPlant->mRow = theGridY;
			aPlant->RefreshDrawPlacement();
			mBoard->MovePlantCellBucket(aPlant, anOldRow, aPlant->mPlantCol);
			theBoardState->mSeedType[theGridX][theGridY] = aPlant->mSeedType;
			theBoardState->mSeedType[theGridX][aGridY] = SEED_NONE;
			BeghouledStartFalling(STATECHALLENGE_BEGHOULED_FALLING);
			break;
		}
	}
}

//0x420D50
void Challenge::BeghouledMakePlantsFall(BeghouledBoardState* theBoardState)
{
	for (int aGridY = BEGHOULED_MAX_GRIDSIZEY - 1; aGridY >= 0; aGridY--)
	{
		for (int aGridX = 0; aGridX < BEGHOULED_MAX_GRIDSIZEX; aGridX++)
		{
			if (BeghouledGetPlantAt(aGridX, aGridY, theBoardState) == SEED_NONE)
			{
				BeghouledFallIntoSquare(aGridX, aGridY, theBoardState);
			}
		}
	}
}

//0x420DB0
void Challenge::BeghouledUpdateCraters()
{
	if (mBoard->mSeedBank->mNumPackets != 5)
		return;

	SeedPacket* aSeedPacket = &mBoard->mSeedBank->mSeedPackets[4];
	TOD_ASSERT(aSeedPacket->mPacketType == SeedType::SEED_BEGHOULED_BUTTON_CRATER);
	aSeedPacket->SetActivate(BeghouledCanClearCrater());
}

//0x420E10
void Challenge::BeghouledClearCrater(int theCount)
{
	mBoard->ClearAdvice(ADVICE_BEGHOULED_USE_CRATER_1);
	mBoard->ClearAdvice(ADVICE_BEGHOULED_USE_CRATER_2);

	for (int aGridX = 0; aGridX < MAX_GRID_SIZE_X; aGridX++)
	{
		for (int aGridY = 0; aGridY < BEGHOULED_MAX_GRIDSIZEY; aGridY++)
		{
			if (mBeghouledEated[aGridX][aGridY])
			{
				mBeghouledEated[aGridX][aGridY] = false;
				if (--theCount == 0)
				{
					BeghouledUpdateCraters();
					return;
				}
			}
		}
	}
}

//0x420EF0
void Challenge::BeghouledScore(int theGridX, int theGridY, int theNumPlants, int theIsHorizontal)
{
	Lawn::PlayFoley(FOLEY_ART_CHALLENGE);

	float aPosX = mBoard->GridToPixelX(theGridX, theGridY);
	float aPosY = mBoard->GridToPixelY(theGridX, theGridY);
	if (theIsHorizontal)
	{
		aPosX += theNumPlants == 3 ? 80.0f : theNumPlants == 4 ? 120.0f : 160.0f;
	}
	else
	{
		aPosY += theNumPlants == 3 ? 80.0f : theNumPlants == 4 ? 120.0f : 160.0f;
	}

	mChallengeScore++;
	if (mBoard->mSeedBank->mNumPackets == 0)
	{
		mBoard->mSeedBank->mSeedPackets[0].SetPacketType(SEED_REPEATER, SEED_NONE);
		mBoard->mSeedBank->mSeedPackets[1].SetPacketType(SEED_FUMESHROOM, SEED_NONE);
		mBoard->mSeedBank->mSeedPackets[2].SetPacketType(SEED_TALLNUT, SEED_NONE);
		mBoard->mSeedBank->mSeedPackets[3].SetPacketType(SEED_BEGHOULED_BUTTON_SHUFFLE, SEED_NONE);
		mBoard->mSeedBank->mNumPackets = 4;

		mBoard->DisplayAdvice(gStr.ADVICE_BEGHOULED_SAVE_SUN, MESSAGE_STYLE_HINT_FAST, ADVICE_BEGHOULED_SAVE_SUN);

		if (BeghouledCanClearCrater())
		{
			mBoard->mSeedBank->mSeedPackets[4].SetPacketType(SEED_BEGHOULED_BUTTON_CRATER, SEED_NONE);
			mBoard->mSeedBank->mNumPackets = 5;
		}
	}
	else
	{
		if (!mBoard->mAdvice->IsBeingDisplayed())
		{
			SexyString aMsg = TodReplaceNumberString(gStr.ADVICE_BEGHOULED_MATCH_3, UiTextPlaceholder::Score, BEGHOULED_WINNING_SCORE);
			mBoard->DisplayAdvice(aMsg, MESSAGE_STYLE_HINT_FAST, ADVICE_BEGHOULED_MATCH_3);
		}
		if (mChallengeScore >= BEGHOULED_WINNING_SCORE - 5)
		{
			mBoard->DisplayAdvice(gStr.ADVICE_BEGHOULED_ALMOST_THERE, MESSAGE_STYLE_HINT_FAST, ADVICE_ALMOST_THERE);
		}
	}

	if (mChallengeScore >= BEGHOULED_WINNING_SCORE)
	{
		mChallengeScore = BEGHOULED_WINNING_SCORE;
		SpawnLevelAward(theGridX, theGridY);
		mBoard->ClearAdvice(ADVICE_NONE);
	}
	else
	{
		int aNumSuns = theNumPlants - 2 + mBeghouledMatchesThisMove;
		if (theNumPlants >= 5)
		{
			aNumSuns += 2;
		}
		aNumSuns = ClampInt(aNumSuns, 1, 5);

		for (int i = 0; i < aNumSuns; i++)
		{
			mBoard->AddPickup(aPosX + 20 * i - 10, aPosY, PICKUP_SUN, PICKUP_MOTION_TOSS);
		}
	}

	mBeghouledMatchesThisMove++;
}

//0x421430
void Challenge::BeghouledRemoveMatches(BeghouledBoardState* theBoardState)
{
	for (int aGridY = 0; aGridY < BEGHOULED_MAX_GRIDSIZEY; aGridY++)
	{
		for (int aGridX = 0; aGridX < BEGHOULED_MAX_GRIDSIZEX; aGridX++)
		{
			int aHorMatchLength = BeghouledHorizontalMatchLength(aGridX, aGridY, theBoardState);
			if (aHorMatchLength >= 3)
			{
				BeghouledRemoveHorizontalMatch(aGridX, aGridY, theBoardState);
				BeghouledScore(aGridX, aGridY, aHorMatchLength, true);
			}

			int aVerMatchLength = BeghouledVerticalMatchLength(aGridX, aGridY, theBoardState);
			if (aVerMatchLength >= 3)
			{
				BeghouledRemoveVerticalMatch(aGridX, aGridY, theBoardState);
				BeghouledScore(aGridX, aGridY, aVerMatchLength, false);
			}
		}
	}
}

//0x4214C0
int Challenge::BeghouledHorizontalMatchLength(int theGridX, int theGridY, BeghouledBoardState* theBoardState)
{
	SeedType aSeedType = BeghouledGetPlantAt(theGridX, theGridY, theBoardState);
	if (aSeedType == SEED_NONE || BeghouledGetPlantAt(theGridX - 1, theGridY, theBoardState) == aSeedType)
		return 0;

	int aLength = 1;
	while (BeghouledGetPlantAt(theGridX + aLength, theGridY, theBoardState) == aSeedType)
		aLength++;
	return aLength;
}

//0x421520
int Challenge::BeghouledVerticalMatchLength(int theGridX, int theGridY, BeghouledBoardState* theBoardState)
{
	SeedType aSeedType = BeghouledGetPlantAt(theGridX, theGridY, theBoardState);
	if (aSeedType == SEED_NONE || BeghouledGetPlantAt(theGridX, theGridY - 1, theBoardState) == aSeedType)
		return 0;

	int aLength = 1;
	while (BeghouledGetPlantAt(theGridX, theGridY + aLength, theBoardState) == aSeedType)
		aLength++;
	return aLength;
}

//0x421590
int Challenge::BeghouledBoardHasMatch(BeghouledBoardState* theBoardState)
{
	for (int aCol = 0; aCol < 8; aCol++)
	{
		for (int aRow = 0; aRow < 5; aRow++)
		{
			if (BeghouledHorizontalMatchLength(aCol, aRow, theBoardState) >= 3 ||
				BeghouledVerticalMatchLength(aCol, aRow, theBoardState) >= 3)
				return true;
		}
	}
	return false;
}

namespace
{
	enum class BeghouledMatchRule { Allow, RequireClean, KnownClean };

	// Resolve upgrades once per fill. The order determines which seed each random draw picks.
	struct BeghouledSeedPicker
	{
		static constexpr int choiceCount = 6;
		Challenge& challenge;
		const SeedType choices[choiceCount] = {
			challenge.mBeghouledPurcasedUpgrade[BEGHOULED_UPGRADE_FUMESHROOM] ? SEED_FUMESHROOM : SEED_PUFFSHROOM,
			SEED_STARFRUIT,
			SEED_MAGNETSHROOM,
			SEED_SNOWPEA,
			challenge.mBeghouledPurcasedUpgrade[BEGHOULED_UPGRADE_TALLNUT] ? SEED_TALLNUT : SEED_WALLNUT,
			challenge.mBeghouledPurcasedUpgrade[BEGHOULED_UPGRADE_REPEATER] ? SEED_REPEATER : SEED_PEASHOOTER
		};

		SeedType Pick(BeghouledBoardState* board, int x, int y, BeghouledMatchRule rule) const
		{
			TOD_ASSERT(board->mSeedType[x][y] == SEED_NONE);
			if (rule == BeghouledMatchRule::Allow)
				return TodPickFromArray(choices, choiceCount);
			if (rule == BeghouledMatchRule::RequireClean && challenge.BeghouledBoardHasMatch(board))
				throw std::invalid_argument("Cannot prevent matches on an already matched Beghouled board");

			// Only triples passing through the hole can be new: XX_, X_X, or _XX.
			const auto at = [&](int col, int row) { return challenge.BeghouledGetPlantAt(col, row, board); };
			const auto blocked = [](SeedType nearSeed, SeedType farSeed, SeedType opposite) {
				return nearSeed == farSeed || nearSeed == opposite ? nearSeed : SEED_NONE;
			};
			const auto left = at(x - 1, y), right = at(x + 1, y);
			const auto above = at(x, y - 1), below = at(x, y + 1);
			const auto fromLeft = blocked(left, at(x - 2, y), right);
			const auto fromRight = blocked(right, at(x + 2, y), left);
			const auto fromAbove = blocked(above, at(x, y - 2), below);
			const auto fromBelow = blocked(below, at(x, y + 2), above);

			// The extra row and column may end a run but never start one.
			SeedType eligible[choiceCount];
			int count = 0;
			for (const auto seed : choices)
			{
				if (y < BEGHOULED_MAX_GRIDSIZEY && (seed == fromLeft || seed == fromRight))
					continue;
				if (x < BEGHOULED_MAX_GRIDSIZEX && (seed == fromAbove || seed == fromBelow))
					continue;
				eligible[count++] = seed;
			}
			return TodPickFromArray(eligible, count);
		}

		bool Fill(BeghouledBoardState* board, BeghouledMatchRule rule) const
		{
			bool filled = false;
			for (int x = 0; x < BEGHOULED_MAX_GRIDSIZEX; ++x)
			{
				for (int y = 0; y < BEGHOULED_MAX_GRIDSIZEY; ++y)
				{
					auto& cell = board->mSeedType[x][y];
					if (cell != SEED_NONE || challenge.mBeghouledEated[x][y])
						continue;
					cell = Pick(board, x, y, rule);
					filled = true;
					if (rule == BeghouledMatchRule::RequireClean)
						rule = BeghouledMatchRule::KnownClean;
				}
			}
			return filled;
		}
	};
}

//0x4215E0
SeedType Challenge::BeghouledPickSeed(int theGridX, int theGridY, BeghouledBoardState* theBoardState, int theAllowMatches)
{
	const auto rule = theAllowMatches ? BeghouledMatchRule::Allow : BeghouledMatchRule::RequireClean;
	return BeghouledSeedPicker{*this}.Pick(theBoardState, theGridX, theGridY, rule);
}

//0x4216E0
void Challenge::BeghouledFillHoles(BeghouledBoardState* theBoardState, int theAllowMatches)
{
	const auto rule = theAllowMatches ? BeghouledMatchRule::Allow : BeghouledMatchRule::RequireClean;
	BeghouledSeedPicker{*this}.Fill(theBoardState, rule);
}

//0x421750
void Challenge::BeghouledCreatePlants(BeghouledBoardState* theOldBoardState, BeghouledBoardState* theNewBoardState)
{
	for (int aCol = 0; aCol < BEGHOULED_MAX_GRIDSIZEX; aCol++)
	{
		int aFallY = 80;
		for (int aRow = BEGHOULED_MAX_GRIDSIZEY - 1; aRow >= 0; aRow--)
		{
			SeedType aSeedType = theNewBoardState->mSeedType[aCol][aRow];
			if (theOldBoardState->mSeedType[aCol][aRow] == SEED_NONE && aSeedType != SEED_NONE)
			{
				aFallY -= 100;
				mBoard->NewPlant(aCol, aRow, aSeedType, SEED_NONE)->mY = aFallY;
				BeghouledStartFalling(STATECHALLENGE_BEGHOULED_FALLING);
			}
		}
	}
}

void Challenge::BeghouledMakeStartBoard()
{
	BeghouledBoardState aEmptyBoardState;
	LoadBeghouledBoardState(&aEmptyBoardState);
	BeghouledBoardState aBoardState = aEmptyBoardState;

	BeghouledFillHoles(&aBoardState, false);
	const bool hasMatch = BeghouledBoardHasMatch(&aBoardState);
	TOD_ASSERT(!hasMatch);

	if (!hasMatch)
	{
		BeghouledCreatePlants(&aEmptyBoardState, &aBoardState);
	}
}

//0x421810
void Challenge::BeghouledPopulateBoard()
{
	BeghouledBoardState aEmptyBoardState;
	LoadBeghouledBoardState(&aEmptyBoardState);
	const bool allowCascades = BeghouledBoardHasMatch(&aEmptyBoardState);
	const auto rule = allowCascades ? BeghouledMatchRule::Allow : BeghouledMatchRule::KnownClean;
	const BeghouledSeedPicker picker{*this};

	BeghouledBoardState aBoardState = aEmptyBoardState;
	// Without a new seed there is nothing to reroll. The caller still checks for a stuck board.
	if (!picker.Fill(&aBoardState, rule))
		return;
	if (!BeghouledCheckForPossibleMoves(&aBoardState))
	{
		// The second fill is final. Stuck detection runs after the plants land.
		aBoardState = aEmptyBoardState;
		picker.Fill(&aBoardState, rule);
	}

	// 根据填充的结果开始执行创建植物
	BeghouledCreatePlants(&aEmptyBoardState, &aBoardState);
}

//0x421890
int Challenge::BeghouledCheckForPossibleMoves(BeghouledBoardState* theBoardState)
{
	GameMode aGameMode = Lawn::gameMode;

	for (int aRow = 0; aRow < BEGHOULED_MAX_GRIDSIZEY; aRow++)
	{
		for (int aCol = 0; aCol < BEGHOULED_MAX_GRIDSIZEX; aCol++)
		{
			if (aGameMode == GameMode::GAMEMODE_MINIGAME_BEGHOULED)
			{
				if (BeghouledIsValidMove(aCol, aRow, aCol + 1, aRow, theBoardState) || BeghouledIsValidMove(aCol, aRow, aCol, aRow + 1, theBoardState))
				{
					return true;
				}
			}
			else if (aGameMode == GameMode::GAMEMODE_MINIGAME_BEGHOULED_TWIST)
			{
				if (BeghouledTwistMoveCausesMatch(aCol, aRow, theBoardState))
				{
					return true;
				}
			}
			else
			{
				return false;
			}
		}
	}

	return false;
}

void Challenge::BeghouledDragStart(int x, int y)
{
	if (!mBoard->HasLevelAwardDropped())
	{
		mBeghouledMouseCapture = true;
		mBeghouledMouseDownX = x;
		mBeghouledMouseDownY = y;
	}
}

//0x421920
int Challenge::MouseMove(int x, int y)
{
	if (Lawn::gameMode == GAMEMODE_MINIGAME_BEGHOULED && !mBoard->HasLevelAwardDropped())
	{
		if (mBeghouledMouseCapture)
		{
			BeghouledDragUpdate(x, y);
			return true;
		}

		HitResult aHitResult;
		mBoard->MouseHitTest(x, y, &aHitResult);
		if (aHitResult.mObjectType == OBJECT_TYPE_PLANT)
			return true;
	}

	if (Lawn::gameMode == GAMEMODE_LIMBO_ZEN_GARDEN && App::active)
	{
		if (mChallengeState == STATECHALLENGE_ZEN_FADING)
			mChallengeState = STATECHALLENGE_NORMAL;
		mChallengeStateCounter.Arm(mStateTimeNs, 3000);
	}
	return false;
}

//0x4219B0
int Challenge::UpdateToolTip(const HitResult& hit)
{
	if (!Lawn::IsSlotMachineLevel() ||
		hit.mObjectType != GameObjectType::OBJECT_TYPE_SLOT_MACHINE_HANDLE ||
		mBoard->mCursorObject->mCursorType != CursorType::CURSOR_TYPE_NORMAL ||
		mChallengeState != ChallengeState::STATECHALLENGE_NORMAL)
		return false;

	std::string_view warning;
	if (!mBoard->CanTakeSunMoney(25))
		warning = gStr.NOT_ENOUGH_SUN;

	Rect aSlotMachineHandleRect = SlotMachineGetHandleRect();
	mBoard->mToolTip->Show(gStr.SLOT_MACHINE_PULL_TOOLTIP, {}, warning);
	mBoard->mToolTip->mX = aSlotMachineHandleRect.mX + 15;
	mBoard->mToolTip->mY = aSlotMachineHandleRect.mY + 65;
	mBoard->mToolTip->mCenter = true;
	return true;
}

//0x421B10
void Challenge::MouseDownWhackAZombie(int theX, int theY)
{
	mBoard->mCursorObject->EnsureHammerAnimation().Seek(200);
	Lawn::PlayFoley(FOLEY_SWING);

	Zombie* aTopZombie = mBoard->FindWhackTarget(theX, theY);
	if (aTopZombie)
	{
		if (aTopZombie->mHelmType != HELMTYPE_NONE)
		{
			if (aTopZombie->mHelmType == HELMTYPE_PAIL)
			{
				Lawn::PlayFoley(FOLEY_SHIELD_HIT);
			}
			else if (aTopZombie->mHelmType == HELMTYPE_TRAFFIC_CONE)
			{
				Lawn::PlayFoley(FOLEY_PLASTIC_HIT);
			}

			const auto now = static_cast<std::int64_t>(mBoard->mLevelTimeNs);
			aTopZombie->TakeDamage(now, Effects::animations->mVisualTimeNs,
				now, 900, 0U, Zombie::HitKind::Helm);
		}
		else
		{
			Lawn::PlayFoley(FOLEY_BONK);
			Effects::AddTodParticle(theX - 3, theY + 9, BoardDrawPlacement::OnScreen(ScreenDrawPass::AboveUi), PARTICLE_POW, static_cast<std::int64_t>(mBoard->mLevelTimeNs));
			aTopZombie->DieWithLoot(static_cast<std::int64_t>(mBoard->mLevelTimeNs), Effects::animations->mVisualTimeNs, static_cast<std::int64_t>(mBoard->mLevelTimeNs));
			mBoard->ClearCursor();
		}
	}
}

//0x421E10
void Challenge::AdvanceCrazyDaveDialog()
{
	if (!mBoard->IsScaryPotterDaveTalking() || CrazyDave::messageIndex == -1)
		return;

	if (!CrazyDave::AdvanceText())
	{
		CrazyDave::Leave();
		return;
	}

	// “来，我会给你更多花瓶的。” || “这应该他们最后一波了。”
	if (CrazyDave::messageIndex == 2702 || CrazyDave::messageIndex == 2801)
	{
		ScaryPotterPopulate();
		Lawn::PlayFoley(FOLEY_PLANT);
		mBoard->PlaceRake();
	}
}

namespace
{
int MouseDownChallengeDefault(Challenge&, int, int, int, HitResult&)
{
	return false;
}

int MouseDownChallengeBeghouled(Challenge& c, int x, int y, int, HitResult& hit)
{
	if (c.mChallengeState != STATECHALLENGE_NORMAL || hit.mObjectType != OBJECT_TYPE_PLANT)
		return false;
	c.BeghouledDragStart(x, y);
	return true;
}

int MouseDownChallengeTwist(Challenge& c, int x, int y, int, HitResult&)
{
	if (c.mChallengeState != STATECHALLENGE_NORMAL)
		return false;
	c.BeghouledTwistMouseDown(x, y);
	// The original twist path also lets Board process the hit afterwards.
	return false;
}

int MouseDownChallengeSlotMachine(Challenge& c, int, int, int, HitResult& hit)
{
	auto& board = *c.mBoard;
	if (hit.mObjectType != OBJECT_TYPE_SLOT_MACHINE_HANDLE ||
		board.mCursorObject->mCursorType != CURSOR_TYPE_NORMAL || c.mChallengeState != STATECHALLENGE_NORMAL)
		return false;
	if (board.TakeSunMoney(25))
	{
		for (int i = 0; i < 3; ++i)
			board.mSeedBank->mSeedPackets[i].SlotMachineStart();
		Effects::ReanimationGet(c.mReanimChallenge)->PlayReanim(ReanimActions::SlotMachine::anim_pull, REANIM_PLAY_ONCE_AND_HOLD, 0ms, 36.0f);
		c.mChallengeState = STATECHALLENGE_SLOT_MACHINE_ROLLING;
		board.SetTutorialState(TUTORIAL_SLOT_MACHINE_COMPLETED);
		board.ClearAdvice(ADVICE_NONE);
		++c.mSlotMachineRollCount;
		Lawn::PlaySample(Sexy::SOUND_SLOT_MACHINE);
	}
	return true;
}

int MouseDownChallengeWhack(Challenge& c, int x, int y, int clicks, HitResult& hit)
{
	if (hit.mObjectType == OBJECT_TYPE_NONE &&
		c.mBoard->mCursorObject->mCursorType == CURSOR_TYPE_HAMMER && clicks >= 0)
	{
		c.MouseDownWhackAZombie(x, y);
		return true;
	}
	return false;
}

int MouseDownChallengeAquarium(Challenge& c, int x, int y, int clicks, HitResult& hit)
{
	// 1073 00424C2E: right click only taps glass; left click on empty
	// aquarium space reaches the paid feeding path (00424C5C).
	if (clicks < 0)
	{
		Lawn::PlaySample(Sexy::SOUND_TAPGLASS);
		return true;
	}
	if (hit.mObjectType == OBJECT_TYPE_NONE)
	{
		c.ZombiquariumMouseDown(x, y);
		return true;
	}
	return false;
}

int MouseDownChallengeVases(Challenge& c, int, int, int, HitResult& hit)
{
	if (hit.mObjectType == OBJECT_TYPE_SCARY_POT)
	{
		c.ScaryPotterMalletPot(static_cast<GridItem*>(hit.mObject));
		return true;
	}
	return false;
}

int MouseDownChallengeAdventure(Challenge& c, int x, int y, int clicks, HitResult& hit)
{
	switch (Lawn::playerInfo->mLevel)
	{
	case 15:
	    return MouseDownChallengeWhack(c, x, y, clicks, hit);
	case 35:
	    return MouseDownChallengeVases(c, x, y, clicks, hit);
	default:
	    return false;
	}
}

int MouseDownChallengeGarden(Challenge& c, int x, int y, int clicks, HitResult& hit)
{
	return Lawn::zenGarden->MouseDownZenGarden(x, y, clicks, &hit);
}

template<Challenge::MouseDownFn Handler>
int MouseDownChallengePlaying(Challenge& c, int x, int y, int clicks, HitResult& hit)
{
	// Shared precedence stays identical for every gameplay handler. Garden
	// bypasses this wrapper, just as it preceded the original scene guard.
	if (Lawn::gameScene != SCENE_PLAYING)
		return false;
	if (c.mBoard->IsScaryPotterDaveTalking() && CrazyDave::messageIndex != -1)
	{
		c.AdvanceCrazyDaveDialog();
		return true;
	}
	if (hit.mObjectType == OBJECT_TYPE_PICKUP && clicks >= 0)
		return false;
	return Handler(c, x, y, clicks, hit);
}
}

//0x421F10
int Challenge::MouseDown(int x, int y, int theClickCount, HitResult* theHitResult)
{
	switch (Lawn::gameMode)
	{
	case GAMEMODE_ADVENTURE:
	    return MouseDownChallengePlaying<MouseDownChallengeAdventure>(*this, x, y, theClickCount, *theHitResult);
	case GAMEMODE_MINIGAME_BEGHOULED:
	    return MouseDownChallengePlaying<MouseDownChallengeBeghouled>(*this, x, y, theClickCount, *theHitResult);
	case GAMEMODE_MINIGAME_BEGHOULED_TWIST:
	    return MouseDownChallengePlaying<MouseDownChallengeTwist>(*this, x, y, theClickCount, *theHitResult);
	case GAMEMODE_MINIGAME_SLOT_MACHINE:
	    return MouseDownChallengePlaying<MouseDownChallengeSlotMachine>(*this, x, y, theClickCount, *theHitResult);
	case GAMEMODE_MINIGAME_WHACK_A_ZOMBIE:
	    return MouseDownChallengePlaying<MouseDownChallengeWhack>(*this, x, y, theClickCount, *theHitResult);
	case GAMEMODE_MINIGAME_ZOMBIQUARIUM:
	    return MouseDownChallengePlaying<MouseDownChallengeAquarium>(*this, x, y, theClickCount, *theHitResult);
	case GAMEMODE_LIMBO_ZEN_GARDEN:
	    return MouseDownChallengeGarden(*this, x, y, theClickCount, *theHitResult);
	case GAMEMODE_SCARY_POTTER_1:
	case GAMEMODE_SCARY_POTTER_2:
	case GAMEMODE_SCARY_POTTER_3:
	case GAMEMODE_SCARY_POTTER_4:
	case GAMEMODE_SCARY_POTTER_5:
	case GAMEMODE_SCARY_POTTER_6:
	case GAMEMODE_SCARY_POTTER_7:
	case GAMEMODE_SCARY_POTTER_8:
	case GAMEMODE_SCARY_POTTER_9:
	case GAMEMODE_SCARY_POTTER_ENDLESS:
	    return MouseDownChallengePlaying<MouseDownChallengeVases>(*this, x, y, theClickCount, *theHitResult);
	default:
	    return MouseDownChallengePlaying<MouseDownChallengeDefault>(*this, x, y, theClickCount, *theHitResult);
	}
}

//0x4221B0
Rect Challenge::SlotMachineGetHandleRect()
{
	// MouseHitTest takes Board-local coordinates; the handle belongs to the
	// viewport's left HUD, so invert the camera only for this HUD rectangle.
	return Rect(App::screenBounds.mX - mBoard->mX + mBoard->mSeedBank->mX + 473,
		App::screenBounds.mY - mBoard->mY + mBoard->mSeedBank->mY, 55, 80);
}

//0x4221E0
int Challenge::MouseUp(int x, int y)
{
	(void)x;(void)y;
	if (Lawn::gameMode == GAMEMODE_MINIGAME_BEGHOULED)
	{
		if (mBeghouledMouseCapture && !mBoard->mAdvice->IsBeingDisplayed() && mChallengeScore == 0)
		{
			mBoard->DisplayAdvice(gStr.ADVICE_BEGHOULED_DRAG_TO_MATCH_3, MESSAGE_STYLE_HINT_FAST, ADVICE_BEGHOULED_DRAG_TO_MATCH_3);
		}

		mBeghouledMouseCapture = false;
	}

	return false;
}

//0x422290
void Challenge::ClearCursor()
{
	if (Lawn::gameMode == GAMEMODE_MINIGAME_BEGHOULED)
	{
		mBeghouledMouseCapture = false;
	}

	if (Lawn::IsWhackAZombieLevel() && !mBoard->HasLevelAwardDropped())
	{
		mBoard->mCursorObject->mCursorType = CURSOR_TYPE_HAMMER;
	}
}

//0x4222F0
void Challenge::UpdateBeghouledPlant(Plant* thePlant, std::optional<float>& maxStep)
{
	const float aDiffX = mBoard->GridToPixelX(thePlant->mPlantCol, thePlant->mRow) - thePlant->mX;
	const float aDiffY = mBoard->GridToPixelY(thePlant->mPlantCol, thePlant->mRow) - thePlant->mY;
	if (aDiffX == 0.0f && aDiffY == 0.0f)
		return;

	if (!maxStep)
	{
		const float speed = mChallengeState == STATECHALLENGE_BEGHOULED_MOVING ? 300.0f
			: TodAnimateCurveNs(900'000'000, 300'000'000, mChallengeStateCounter.Remaining(mStateTimeNs), 100.0f, 2000.0f, Curves::EaseIn);
		maxStep = speed * (static_cast<float>(Sexy::gUpdateIntervalNs) * 1.0e-9f);
	}

	const float step = *maxStep;
	const float aDeltaX = std::clamp(aDiffX, -step, step);
	const float aDeltaY = std::clamp(aDiffY, -step, step);
	thePlant->mX += aDeltaX;
	thePlant->mY += aDeltaY;
	if (aDiffX != 0.0f && thePlant->IsBowlingNut())
		thePlant->mBowling.mRootBindingGeneration = 0;

	if (thePlant->mState == STATE_MAGNETSHROOM_CHARGING || thePlant->mState == STATE_MAGNETSHROOM_SUCKING)
	{
		if (auto items = thePlant->MagnetItems(); !items.empty())
		{
			items.front().mPosX += aDeltaX;
			items.front().mPosY += aDeltaY;
		}
	}
}

//0x422480
void Challenge::BeghouledFlashPlant(int theFlashX, int theFlashY, int theFromX, int theFromY, int theToX, int theToY)
{
	if (theFlashX == theFromX && theFlashY == theFromY)
	{
		theFlashX = theToX;
		theFlashY = theToY;
	}
	else if (theFlashX == theToX && theFlashY == theToY)
	{
		theFlashX = theFromX;
		theFlashY = theFromY;
	}

	Plant* aFlashPlant = mBoard->GetTopPlantAt(theFlashX, theFlashY, PlantPriority::TOPPLANT_ONLY_NORMAL_POSITION);
	if (aFlashPlant && std::max<std::int64_t>(0, aFlashPlant->mBeghouledFlashEndTimeNs - static_cast<std::int64_t>(UI::board->mLevelTimeNs)) <= 3000000000LL)
		aFlashPlant->mBeghouledFlashEndTimeNs = static_cast<std::int64_t>(UI::board->mLevelTimeNs) + 3000000000LL;
}

//0x422510
int Challenge::BeghouledTwistFlashMatch(BeghouledBoardState* theBoardState, int theGridX, int theGridY)
{
	if (!BeghouledTwistMoveCausesMatch(theGridX, theGridY, theBoardState))
		return false;

	for (int i = 0; i < 4; i++)
	{
		Plant* aPlant = mBoard->GetTopPlantAt(theGridX + (i % 2), theGridY + (i / 2), PlantPriority::TOPPLANT_ANY);
		if (aPlant && std::max<std::int64_t>(0, aPlant->mBeghouledFlashEndTimeNs - static_cast<std::int64_t>(UI::board->mLevelTimeNs)) <= 3000000000LL)
		{
			aPlant->mBeghouledFlashEndTimeNs = static_cast<std::int64_t>(UI::board->mLevelTimeNs) + 3000000000LL;
		}
	}
	return true;
}

//0x422770
int Challenge::BeghouledFlashFromBoardState(BeghouledBoardState* theBoardState, int theFromX, int theFromY, int theToX, int theToY)
{
	TOD_ASSERT(theFromX >= 0 && theFromX < BEGHOULED_MAX_GRIDSIZEX && theFromY >= 0 && theFromY < BEGHOULED_MAX_GRIDSIZEY);
	TOD_ASSERT(theToX >= 0 && theToX < BEGHOULED_MAX_GRIDSIZEX && theToY >= 0 && theToY < BEGHOULED_MAX_GRIDSIZEY);

	if (mBeghouledEated[theFromX][theFromY] || mBeghouledEated[theToX][theToY])
		return false;

	SeedType aFromSeedType = theBoardState->mSeedType[theFromX][theFromY];
	SeedType aToSeedType = theBoardState->mSeedType[theToX][theToY];
	theBoardState->mSeedType[theFromX][theFromY] = aToSeedType;
	theBoardState->mSeedType[theToX][theToY] = aFromSeedType;

	int aHasMatch = false;
	for (int aRow = 0; aRow < BEGHOULED_MAX_GRIDSIZEY; aRow++)
	{
		for (int aCol = 0; aCol < BEGHOULED_MAX_GRIDSIZEX; aCol++)
		{
			if (BeghouledHorizontalMatchLength(aCol, aRow, theBoardState) >= 3)
			{
				for (int i = 0; i < 3; i++)
				{
					BeghouledFlashPlant(aCol + i, aRow, theFromX, theFromY, theToX, theToY);
				}
			}

			else if (BeghouledVerticalMatchLength(aCol, aRow, theBoardState) >= 3)
			{
				for (int i = 0; i < 3; i++)
				{
					BeghouledFlashPlant(aCol, aRow + i, theFromX, theFromY, theToX, theToY);
				}
			}
			else continue;

			aHasMatch = true;
			break;
		}
		// 1073 00425260 exits both scans after the first hinted triple.
		if (aHasMatch)
			break;
	}

	theBoardState->mSeedType[theFromX][theFromY] = aFromSeedType;
	theBoardState->mSeedType[theToX][theToY] = aToSeedType;
	return aHasMatch;
}

//0x4228E0
void Challenge::BeghouledCancelMatchFlashing()
{
	Plant* aPlant = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::plants.IsAllocated(poolSlot))
			continue;
		aPlant = &BoardState::plants[poolSlot];
		if (mBoard->IsPlantDeadAt(poolSlot)) continue;
		if (std::max<std::int64_t>(0, aPlant->mBeghouledFlashEndTimeNs - static_cast<std::int64_t>(UI::board->mLevelTimeNs)) >= 250000000LL)
			aPlant->mBeghouledFlashEndTimeNs = static_cast<std::int64_t>(UI::board->mLevelTimeNs) + 250000000LL;
	}
}

//0x422930
void Challenge::BeghouledFlashAMatch()
{
	BeghouledBoardState aBoardState;
	LoadBeghouledBoardState(&aBoardState);

	GameMode aGameMode = Lawn::gameMode;
	if (aGameMode == GameMode::GAMEMODE_MINIGAME_BEGHOULED)
	{
		for (int aRow = 0; aRow <= BEGHOULED_MAX_GRIDSIZEY - 1; aRow++)
		{
			for (int aCol = 0; aCol <= BEGHOULED_MAX_GRIDSIZEX - 1; aCol++)
			{
				if ((aCol < BEGHOULED_MAX_GRIDSIZEX - 1 && BeghouledFlashFromBoardState(&aBoardState, aCol, aRow, aCol + 1, aRow)) ||
					(aRow < BEGHOULED_MAX_GRIDSIZEY - 1 && BeghouledFlashFromBoardState(&aBoardState, aCol, aRow, aCol, aRow + 1)))
					return;
			}
		}
	}
	else if (aGameMode == GameMode::GAMEMODE_MINIGAME_BEGHOULED_TWIST)
	{
		for (int aRow = 0; aRow <= BEGHOULED_MAX_GRIDSIZEY - 1; aRow++)
		{
			for (int aCol = 0; aCol <= BEGHOULED_MAX_GRIDSIZEX - 1; aCol++)
			{
				if (BeghouledTwistFlashMatch(&aBoardState, aCol, aRow))
					return;
			}
		}
	}
}

// Match LoadBeghouledBoardState: use the last live slot anchored here,
// including squished plants, but not the right half of a neighbouring cannon.
static bool HasBeghouledPlant(Board& board, int col, int row)
{
	Plant* last = nullptr;
	for (int layer = 0; layer < PLANT_CELL_COUNT; ++layer)
	{
		for (Plant* plant = board.FirstCellAnchor(row, col, layer); plant; plant = board.NextCellAnchor(plant))
		{
			if (!plant->IsDead() && (!last || plant > last))
				last = plant;
		}
	}
	return last && last->mSeedType != SEED_NONE;
}

//0x4229F0
void Challenge::UpdateBeghouled()
{
	mBoard->mProgressMeterWidth = TodAnimateCurve(0, BEGHOULED_WINNING_SCORE, mChallengeScore, 0, PROGRESS_METER_COUNTER, Curves::Linear);

	// The last step onto a tile still counts as motion. Resolve matches on the next settled tick.
	std::optional<float> maxStep;
	Plant* aPlant = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::plants.IsAllocated(poolSlot))
			continue;
		aPlant = &BoardState::plants[poolSlot];
		if (mBoard->IsPlantDeadAt(poolSlot)) continue;
		UpdateBeghouledPlant(aPlant, maxStep);
	}

	if (mBoard->mSeedBank->mNumPackets > 4 && !mBoard->mAdvice->IsBeingDisplayed() && !mBoard->mHelpDisplayed[ADVICE_BEGHOULED_USE_CRATER_2])
	{
		int aCost = mBoard->GetCurrentPlantCost(SEED_BEGHOULED_BUTTON_CRATER, SEED_NONE);
		if (mBoard->CanTakeSunMoney(aCost) && BeghouledCanClearCrater() && !mBoard->HasLevelAwardDropped())
		{
			mBoard->DisplayAdvice(gStr.ADVICE_BEGHOULED_USE_CRATER_2, MESSAGE_STYLE_HINT_FAST, ADVICE_BEGHOULED_USE_CRATER_2);
		}
	}

	if (Lawn::gameMode == GAMEMODE_MINIGAME_BEGHOULED_TWIST && mChallengeState == STATECHALLENGE_NORMAL)
	{
		if (BeghouledTwistSquareFromMouse(App::widgetManager->mLastMouseX - mBoard->mX,
			App::widgetManager->mLastMouseY - mBoard->mY, mChallengeGridX, mChallengeGridY))
		{
			const int x = mChallengeGridX;
			const int y = mChallengeGridY;
			if (!HasBeghouledPlant(*mBoard, x, y) || !HasBeghouledPlant(*mBoard, x + 1, y) ||
				!HasBeghouledPlant(*mBoard, x, y + 1) || !HasBeghouledPlant(*mBoard, x + 1, y + 1))
			{
				mChallengeGridX = -1;
				mChallengeGridY = -1;
			}
		}
	}
	else
	{
		mChallengeGridX = -1;
		mChallengeGridY = -1;
	}

	if (!maxStep.has_value() && (mChallengeState == STATECHALLENGE_BEGHOULED_FALLING || mChallengeState == STATECHALLENGE_BEGHOULED_MOVING))
	{
		mChallengeState = STATECHALLENGE_NORMAL;
		mChallengeStateCounter.Arm(mStateTimeNs, 1500);

		BeghouledBoardState aBoardState;
		LoadBeghouledBoardState(&aBoardState);
		BeghouledRemoveMatches(&aBoardState);
		LoadBeghouledBoardState(&aBoardState);
		BeghouledMakePlantsFall(&aBoardState);
		BeghouledPopulateBoard();

		if (mChallengeState == STATECHALLENGE_BEGHOULED_FALLING)
			return;

		mChallengeStateCounter.Arm(mStateTimeNs, 1500);
		mBeghouledMatchesThisMove = 0;
		BeghouledCheckStuckState();
	}

	if (mChallengeStateCounter.Pending(mStateTimeNs))
	{
		mStateTimeNs = Sexy::Deadline::Add(mStateTimeNs, Sexy::gUpdateIntervalNs);
		if (mChallengeStateCounter.Due(mStateTimeNs) && !mBoard->HasLevelAwardDropped())
		{
			if (mChallengeState == STATECHALLENGE_NORMAL)
			{
				BeghouledFlashAMatch();
				mChallengeStateCounter.Arm(mStateTimeNs, 1500);
			}
			else if (mChallengeState == STATECHALLENGE_BEGHOULED_NO_MATCHES)
			{
				const auto lateNs = mStateTimeNs - mChallengeStateCounter.mEndNs;
				Effects::AddTodParticle(BOARD_WIDTH / 2, BOARD_HEIGHT / 2, BoardDrawPlacement::OnScreen(ScreenDrawPass::LawnTop, 1),
					PARTICLE_SCREEN_FLASH, static_cast<std::int64_t>(mBoard->mLevelTimeNs) - lateNs);
				BeghouledShuffle();
			}
		}
	}
}

namespace
{
	// 传送带出卡权重行（B 形态）：mSeed = 候选卡（写入 TodWeightedArray::mItem 域），mWeight = 权重。
	// 下方 14 组序列 = 原 UpdateConveyorBelt 14 支链体逐值迁移（行序 = 原数组下标序）。
	struct ConveyorSeedRow
	{
		SeedType mSeed;
		int mWeight;
	};
	struct ConveyorSeedSet
	{
		const ConveyorSeedRow* mRows;
		int mCount;
	};

	constexpr ConveyorSeedRow kConveyorRowsLevel10[] = {
		{ SeedType::SEED_PEASHOOTER, 20 }, { SeedType::SEED_CHERRYBOMB, 20 }, { SeedType::SEED_WALLNUT, 15 },
		{ SeedType::SEED_REPEATER, 20 }, { SeedType::SEED_SNOWPEA, 10 }, { SeedType::SEED_CHOMPER, 5 },
		{ SeedType::SEED_POTATOMINE, 10 },
	};
	constexpr ConveyorSeedRow kConveyorRowsLevel20[] = {
		{ SeedType::SEED_GRAVEBUSTER, 20 }, { SeedType::SEED_ICESHROOM, 15 }, { SeedType::SEED_DOOMSHROOM, 15 },
		{ SeedType::SEED_HYPNOSHROOM, 10 }, { SeedType::SEED_SCAREDYSHROOM, 15 }, { SeedType::SEED_FUMESHROOM, 15 },
		{ SeedType::SEED_PUFFSHROOM, 10 },
	};
	constexpr ConveyorSeedRow kConveyorRowsLevel30[] = {
		{ SeedType::SEED_LILYPAD, 25 }, { SeedType::SEED_SQUASH, 5 }, { SeedType::SEED_THREEPEATER, 25 },
		{ SeedType::SEED_TANGLEKELP, 5 }, { SeedType::SEED_JALAPENO, 10 }, { SeedType::SEED_SPIKEWEED, 10 },
		{ SeedType::SEED_TORCHWOOD, 10 }, { SeedType::SEED_TALLNUT, 10 },
	};
	constexpr ConveyorSeedRow kConveyorRowsLevel40[] = {
		{ SeedType::SEED_LILYPAD, 25 }, { SeedType::SEED_SEASHROOM, 10 }, { SeedType::SEED_MAGNETSHROOM, 5 },
		{ SeedType::SEED_BLOVER, 5 }, { SeedType::SEED_CACTUS, 15 }, { SeedType::SEED_STARFRUIT, 25 },
		{ SeedType::SEED_SPLITPEA, 5 }, { SeedType::SEED_PUMPKINSHELL, 10 },
	};
	constexpr ConveyorSeedRow kConveyorRowsFinalBoss[] = {
		{ SeedType::SEED_FLOWERPOT, 55 }, { SeedType::SEED_MELONPULT, 10 }, { SeedType::SEED_JALAPENO, 12 },
		{ SeedType::SEED_CABBAGEPULT, 10 }, { SeedType::SEED_KERNELPULT, 5 }, { SeedType::SEED_ICESHROOM, 8 },
	};
	constexpr ConveyorSeedRow kConveyorRowsShovel[] = {
		{ SeedType::SEED_PEASHOOTER, 100 },
	};
	constexpr ConveyorSeedRow kConveyorRowsBowling2[] = {
		{ SeedType::SEED_WALLNUT, 85 }, { SeedType::SEED_EXPLODE_O_NUT, 15 }, { SeedType::SEED_GIANT_WALLNUT, 15 },
	};
	constexpr ConveyorSeedRow kConveyorRowsBowling[] = {
		{ SeedType::SEED_WALLNUT, 85 }, { SeedType::SEED_EXPLODE_O_NUT, 15 },
	};
	constexpr ConveyorSeedRow kConveyorRowsLittleTrouble[] = {
		{ SeedType::SEED_LILYPAD, 25 }, { SeedType::SEED_WALLNUT, 15 }, { SeedType::SEED_PEASHOOTER, 25 },
		{ SeedType::SEED_CHERRYBOMB, 35 },
	};
	constexpr ConveyorSeedRow kConveyorRowsStormyNight[] = {
		{ SeedType::SEED_LILYPAD, 30 }, { SeedType::SEED_CACTUS, 10 }, { SeedType::SEED_PEASHOOTER, 20 },
		{ SeedType::SEED_PUFFSHROOM, 15 }, { SeedType::SEED_CHERRYBOMB, 25 },
	};
	constexpr ConveyorSeedRow kConveyorRowsBungeeBlitz[] = {
		{ SeedType::SEED_FLOWERPOT, 50 }, { SeedType::SEED_CHOMPER, 25 }, { SeedType::SEED_PUMPKINSHELL, 15 },
		{ SeedType::SEED_CHERRYBOMB, 10 },
	};
	constexpr ConveyorSeedRow kConveyorRowsPortalCombat[] = {
		{ SeedType::SEED_PEASHOOTER, 25 }, { SeedType::SEED_REPEATER, 20 }, { SeedType::SEED_TORCHWOOD, 10 },
		{ SeedType::SEED_CACTUS, 15 }, { SeedType::SEED_WALLNUT, 15 }, { SeedType::SEED_CHERRYBOMB, 15 },
	};
	constexpr ConveyorSeedRow kConveyorRowsColumn[] = {
		{ SeedType::SEED_FLOWERPOT, 155 }, { SeedType::SEED_MELONPULT, 5 }, { SeedType::SEED_CHOMPER, 5 },
		{ SeedType::SEED_PUMPKINSHELL, 15 }, { SeedType::SEED_JALAPENO, 10 }, { SeedType::SEED_SQUASH, 10 },
	};
	constexpr ConveyorSeedRow kConveyorRowsInvisighoul[] = {
		{ SeedType::SEED_PEASHOOTER, 25 }, { SeedType::SEED_WALLNUT, 15 }, { SeedType::SEED_KERNELPULT, 5 },
		{ SeedType::SEED_SQUASH, 15 }, { SeedType::SEED_LILYPAD, 30 }, { SeedType::SEED_ICESHROOM, 10 },
	};

	// 冒险关卡→出卡序列表（B 形态）：mLevel-1 直下标（1..50）；mRows == nullptr = 原链落空（断言）。
	// 槽值推导（关键遮蔽序）：非冒险模式 mBoard->mLevel 恒 0（Board::InitLevel），关卡支只在冒险命中；
	// 冒险重定向谓词按原链先后并入：5→IsWallnutBowlingLevel、25→IsLittleTroubleLevel、
	// 45→IsBungeeBlitzLevel、50→IsFinalBossLevel；40 槽 = 原 mLevel==40 关卡支
	// （IsStormyNightLevel 的冒险 40 级重定向在其后被遮蔽，仍为关卡 40 序列）。
	constexpr ConveyorSeedSet kConveyorSeedsPerLevel[FINAL_LEVEL] = {
		/* [1..4]   无传送带关卡（原链落空）                                    */ { nullptr, 0 }, { nullptr, 0 }, { nullptr, 0 }, { nullptr, 0 },
		/* [5]      冒险保龄球关（IsWallnutBowlingLevel 重定向）                */ { kConveyorRowsBowling, 2 },
		/* [6..9]   无传送带关卡（原链落空）                                    */ { nullptr, 0 }, { nullptr, 0 }, { nullptr, 0 }, { nullptr, 0 },
		/* [10]     冒险 10 关                                                  */ { kConveyorRowsLevel10, 7 },
		/* [11..19] 无传送带关卡（原链落空）                                    */ { nullptr, 0 }, { nullptr, 0 }, { nullptr, 0 }, { nullptr, 0 }, { nullptr, 0 }, { nullptr, 0 }, { nullptr, 0 }, { nullptr, 0 }, { nullptr, 0 },
		/* [20]     冒险 20 关                                                  */ { kConveyorRowsLevel20, 7 },
		/* [21..24] 无传送带关卡（原链落空）                                    */ { nullptr, 0 }, { nullptr, 0 }, { nullptr, 0 }, { nullptr, 0 },
		/* [25]     冒险小麻烦关（IsLittleTroubleLevel 重定向）                 */ { kConveyorRowsLittleTrouble, 4 },
		/* [26..29] 无传送带关卡（原链落空）                                    */ { nullptr, 0 }, { nullptr, 0 }, { nullptr, 0 }, { nullptr, 0 },
		/* [30]     冒险 30 关                                                  */ { kConveyorRowsLevel30, 8 },
		/* [31..39] 无传送带关卡（原链落空）                                    */ { nullptr, 0 }, { nullptr, 0 }, { nullptr, 0 }, { nullptr, 0 }, { nullptr, 0 }, { nullptr, 0 }, { nullptr, 0 }, { nullptr, 0 }, { nullptr, 0 },
		/* [40]     冒险 40 关（风暴之夜重定向被本支遮蔽）                      */ { kConveyorRowsLevel40, 8 },
		/* [41..44] 无传送带关卡（原链落空）                                    */ { nullptr, 0 }, { nullptr, 0 }, { nullptr, 0 }, { nullptr, 0 },
		/* [45]     冒险蹦极闪击关（IsBungeeBlitzLevel 重定向）                 */ { kConveyorRowsBungeeBlitz, 4 },
		/* [46..49] 无传送带关卡（原链落空）                                    */ { nullptr, 0 }, { nullptr, 0 }, { nullptr, 0 }, { nullptr, 0 },
		/* [50]     冒险最终 Boss 关（IsFinalBossLevel 重定向）                 */ { kConveyorRowsFinalBoss, 6 },
	};
	static_assert(sizeof(kConveyorSeedsPerLevel) / sizeof(kConveyorSeedsPerLevel[0]) == FINAL_LEVEL,
		"冒险关卡→传送带出卡表槽位须与 FINAL_LEVEL 同步");
	static_assert(kConveyorSeedsPerLevel[10 - 1].mRows == kConveyorRowsLevel10 &&
		kConveyorSeedsPerLevel[40 - 1].mRows == kConveyorRowsLevel40 &&
		kConveyorSeedsPerLevel[50 - 1].mRows == kConveyorRowsFinalBoss &&
		kConveyorSeedsPerLevel[5 - 1].mCount == 2,
		"冒险关卡→传送带出卡表关键槽锚（10/40/50 序列与 5 槽长度）须与原链一致");

	// 模式→出卡序列表（B 形态）：GameMode 直下标；仅非冒险分支查表（冒险 [0] 表外走关卡表）；
	// mRows == nullptr = 原链落空（断言）。槽值 = 原链各模式谓词支（挑战模式互斥，先后序无遮蔽）。
	constexpr ConveyorSeedSet kConveyorSeedsPerMode[GameMode::NUM_GAME_MODES] = {
	/* [ 0] GAMEMODE_ADVENTURE  (v1 0) */ { nullptr, 0 },
	/* [ 1] GAMEMODE_MINIGAME_BEGHOULED  (v1 20) */ { nullptr, 0 },
	/* [ 2] GAMEMODE_MINIGAME_BEGHOULED_TWIST  (v1 24) */ { nullptr, 0 },
	/* [ 3] GAMEMODE_MINIGAME_BOBSLED_BONANZA  (v1 28) */ { nullptr, 0 },
	/* [ 4] GAMEMODE_MINIGAME_COLUMN  (v1 27) */ { kConveyorRowsColumn, 6 },
	/* [ 5] GAMEMODE_MINIGAME_FINAL_BOSS  (v1 35) */ { kConveyorRowsFinalBoss, 6 },
	/* [ 6] GAMEMODE_MINIGAME_INVISIGHOUL  (v1 21) */ { kConveyorRowsInvisighoul, 6 },
	/* [ 7] GAMEMODE_MINIGAME_LAST_STAND  (v1 31) */ { nullptr, 0 },
	/* [ 8] GAMEMODE_MINIGAME_LITTLE_TROUBLE  (v1 25) */ { kConveyorRowsLittleTrouble, 4 },
	/* [ 9] GAMEMODE_MINIGAME_POGO_PARTY  (v1 34) */ { nullptr, 0 },
	/* [10] GAMEMODE_MINIGAME_PORTAL_COMBAT  (v1 26) */ { kConveyorRowsPortalCombat, 6 },
	/* [11] GAMEMODE_MINIGAME_RAINING_SEEDS  (v1 19) */ { nullptr, 0 },
	/* [12] GAMEMODE_MINIGAME_SEEING_STARS  (v1 22) */ { nullptr, 0 },
	/* [13] GAMEMODE_MINIGAME_SLOT_MACHINE  (v1 18) */ { nullptr, 0 },
	/* [14] GAMEMODE_MINIGAME_SPEED  (v1 29) */ { nullptr, 0 },
	/* [15] GAMEMODE_MINIGAME_WALLNUT_BOWLING  (v1 17) */ { kConveyorRowsBowling, 2 },
	/* [16] GAMEMODE_MINIGAME_WALLNUT_BOWLING_2  (v1 33) */ { kConveyorRowsBowling2, 3 },
	/* [17] GAMEMODE_MINIGAME_WAR_AND_PEAS  (v1 16) */ { nullptr, 0 },
	/* [18] GAMEMODE_MINIGAME_WAR_AND_PEAS_2  (v1 32) */ { nullptr, 0 },
	/* [19] GAMEMODE_MINIGAME_WHACK_A_ZOMBIE  (v1 30) */ { nullptr, 0 },
	/* [20] GAMEMODE_MINIGAME_ZOMBIQUARIUM  (v1 23) */ { nullptr, 0 },
	/* [21] GAMEMODE_LIMBO_AIR_RAID  (v1 41) */ { nullptr, 0 },
	/* [22] GAMEMODE_LIMBO_ART_CHALLENGE_SUNFLOWER  (v1 40) */ { nullptr, 0 },
	/* [23] GAMEMODE_LIMBO_ART_CHALLENGE_WALLNUT  (v1 36) */ { nullptr, 0 },
	/* [24] GAMEMODE_LIMBO_BIG_TIME  (v1 39) */ { nullptr, 0 },
	/* [25] GAMEMODE_LIMBO_BUNGEE_BLITZ  (v1 48) */ { kConveyorRowsBungeeBlitz, 4 },
	/* [26] GAMEMODE_LIMBO_GRAVE_DANGER  (v1 45) */ { nullptr, 0 },
	/* [27] GAMEMODE_LIMBO_HIGH_GRAVITY  (v1 44) */ { nullptr, 0 },
	/* [28] GAMEMODE_LIMBO_ICE  (v1 42) */ { nullptr, 0 },
	/* [29] GAMEMODE_LIMBO_RESODDED  (v1 38) */ { nullptr, 0 },
	/* [30] GAMEMODE_LIMBO_SHOVEL  (v1 46) */ { kConveyorRowsShovel, 1 },
	/* [31] GAMEMODE_LIMBO_SQUIRREL  (v1 49) */ { nullptr, 0 },
	/* [32] GAMEMODE_LIMBO_STORMY_NIGHT  (v1 47) */ { kConveyorRowsStormyNight, 5 },
	/* [33] GAMEMODE_LIMBO_SUNNY_DAY  (v1 37) */ { nullptr, 0 },
	/* [34] GAMEMODE_LIMBO_ZEN_GARDEN  (v1 43) */ { nullptr, 0 },
	/* [35] GAMEMODE_INTRO  (v1 71) */ { nullptr, 0 },
	/* [36] GAMEMODE_PUZZLE_I_ZOMBIE_1  (v1 61) */ { nullptr, 0 },
	/* [37] GAMEMODE_PUZZLE_I_ZOMBIE_2  (v1 62) */ { nullptr, 0 },
	/* [38] GAMEMODE_PUZZLE_I_ZOMBIE_3  (v1 63) */ { nullptr, 0 },
	/* [39] GAMEMODE_PUZZLE_I_ZOMBIE_4  (v1 64) */ { nullptr, 0 },
	/* [40] GAMEMODE_PUZZLE_I_ZOMBIE_5  (v1 65) */ { nullptr, 0 },
	/* [41] GAMEMODE_PUZZLE_I_ZOMBIE_6  (v1 66) */ { nullptr, 0 },
	/* [42] GAMEMODE_PUZZLE_I_ZOMBIE_7  (v1 67) */ { nullptr, 0 },
	/* [43] GAMEMODE_PUZZLE_I_ZOMBIE_8  (v1 68) */ { nullptr, 0 },
	/* [44] GAMEMODE_PUZZLE_I_ZOMBIE_9  (v1 69) */ { nullptr, 0 },
	/* [45] GAMEMODE_PUZZLE_I_ZOMBIE_ENDLESS  (v1 70) */ { nullptr, 0 },
	/* [46] GAMEMODE_SCARY_POTTER_1  (v1 51) */ { nullptr, 0 },
	/* [47] GAMEMODE_SCARY_POTTER_2  (v1 52) */ { nullptr, 0 },
	/* [48] GAMEMODE_SCARY_POTTER_3  (v1 53) */ { nullptr, 0 },
	/* [49] GAMEMODE_SCARY_POTTER_4  (v1 54) */ { nullptr, 0 },
	/* [50] GAMEMODE_SCARY_POTTER_5  (v1 55) */ { nullptr, 0 },
	/* [51] GAMEMODE_SCARY_POTTER_6  (v1 56) */ { nullptr, 0 },
	/* [52] GAMEMODE_SCARY_POTTER_7  (v1 57) */ { nullptr, 0 },
	/* [53] GAMEMODE_SCARY_POTTER_8  (v1 58) */ { nullptr, 0 },
	/* [54] GAMEMODE_SCARY_POTTER_9  (v1 59) */ { nullptr, 0 },
	/* [55] GAMEMODE_SCARY_POTTER_ENDLESS  (v1 60) */ { nullptr, 0 },
	/* [56] GAMEMODE_SURVIVAL_ENDLESS_STAGE_1  (v1 11) */ { nullptr, 0 },
	/* [57] GAMEMODE_SURVIVAL_ENDLESS_STAGE_2  (v1 12) */ { nullptr, 0 },
	/* [58] GAMEMODE_SURVIVAL_ENDLESS_STAGE_3  (v1 13) */ { nullptr, 0 },
	/* [59] GAMEMODE_SURVIVAL_ENDLESS_STAGE_4  (v1 14) */ { nullptr, 0 },
	/* [60] GAMEMODE_SURVIVAL_ENDLESS_STAGE_5  (v1 15) */ { nullptr, 0 },
	/* [61] GAMEMODE_SURVIVAL_HARD_STAGE_1  (v1 6) */ { nullptr, 0 },
	/* [62] GAMEMODE_SURVIVAL_HARD_STAGE_2  (v1 7) */ { nullptr, 0 },
	/* [63] GAMEMODE_SURVIVAL_HARD_STAGE_3  (v1 8) */ { nullptr, 0 },
	/* [64] GAMEMODE_SURVIVAL_HARD_STAGE_4  (v1 9) */ { nullptr, 0 },
	/* [65] GAMEMODE_SURVIVAL_HARD_STAGE_5  (v1 10) */ { nullptr, 0 },
	/* [66] GAMEMODE_SURVIVAL_NORMAL_STAGE_1  (v1 1) */ { nullptr, 0 },
	/* [67] GAMEMODE_SURVIVAL_NORMAL_STAGE_2  (v1 2) */ { nullptr, 0 },
	/* [68] GAMEMODE_SURVIVAL_NORMAL_STAGE_3  (v1 3) */ { nullptr, 0 },
	/* [69] GAMEMODE_SURVIVAL_NORMAL_STAGE_4  (v1 4) */ { nullptr, 0 },
	/* [70] GAMEMODE_SURVIVAL_NORMAL_STAGE_5  (v1 5) */ { nullptr, 0 },
	/* [71] GAMEMODE_TREE_OF_WISDOM  (v1 50) */ { nullptr, 0 },
	/* [72] GAMEMODE_CUSTOM_LEVEL（哨兵；策略层覆写）*/ { nullptr, 0 },
};
	static_assert(sizeof(kConveyorSeedsPerMode) / sizeof(kConveyorSeedsPerMode[0]) == (int)GameMode::NUM_GAME_MODES,
		"模式→传送带出卡表槽位须与 GameMode 枚举尾同步");
	static_assert(kConveyorSeedsPerMode[(int)GameMode::GAMEMODE_MINIGAME_COLUMN].mRows == kConveyorRowsColumn &&
		kConveyorSeedsPerMode[(int)GameMode::GAMEMODE_LIMBO_SHOVEL].mCount == 1 &&
		kConveyorSeedsPerMode[(int)GameMode::GAMEMODE_MINIGAME_FINAL_BOSS].mRows == kConveyorRowsFinalBoss,
		"模式→传送带出卡表关键槽锚（柱列/铲子/Boss 序列）须与原链一致");
}  // namespace

//0x422CD0
void Challenge::UpdateConveyorBelt()
{
	if (mBoard->HasLevelAwardDropped())
		return;

	mBoard->mSeedBank->UpdateConveyorBelt();
	mBeltTimeNs = Sexy::Deadline::Add(mBeltTimeNs, Sexy::gUpdateIntervalNs);
	if (mConveyorBeltCounter.Pending(mBeltTimeNs))
		return;
	const auto dueNs = ScheduledTimeNs(mBeltTimeNs, mConveyorBeltCounter.mEndNs);

	// 表外特例（保留原链）：速度倍率判别式混排——IsShovelLevel 谓词与 PORTAL_COMBAT 模式
	// 在同一支内 || 复合，且 IsFinalBossLevel 为模式+关卡复合谓词，不并入下方出卡数据表。
	float aConveyorSpeedMultiplier = 1;
	const bool finalBoss = Lawn::IsFinalBossLevel();
	if (finalBoss)
	{
		aConveyorSpeedMultiplier = 0.875f;
	}
	else if (Lawn::IsShovelLevel() || Lawn::gameMode == GAMEMODE_MINIGAME_PORTAL_COMBAT)
	{
		aConveyorSpeedMultiplier = 1.5f;
	}
	else if (Lawn::gameMode == GAMEMODE_MINIGAME_INVISIGHOUL)
	{
		aConveyorSpeedMultiplier = 2.0f;
	}
	else if (Lawn::gameMode == GAMEMODE_MINIGAME_COLUMN)
	{
		aConveyorSpeedMultiplier = 3.0f;
	}
	int aNumSeedsOnConveyor = mBoard->mSeedBank->GetNumSeedsOnConveyorBelt();
	const int delay = aNumSeedsOnConveyor > 8 ? 1000 : aNumSeedsOnConveyor > 6 ? 500 : aNumSeedsOnConveyor > 4 ? 425 : 400;
	mConveyorBeltCounter.Arm(dueNs, aConveyorSpeedMultiplier * delay);

	TodWeightedArray aSeedPickArray[20];
	int aSeedPickCount = 0;
	// B 形态 -> 常量表（上方 kConveyorSeedsPerLevel / kConveyorSeedsPerMode）：
	// 冒险按 mLevel-1 直下标，非冒险按 GameMode 直下标（非冒险 mLevel 恒 0，关卡支不可能命中，
	// 原链各谓词支的冒险重定向已并入关卡表槽值）；mRows == nullptr = 原链落空 else TOD_ASSERT(false)。
	const ConveyorSeedSet* aSeedSet = nullptr;
	if (Lawn::IsAdventureMode())
	{
		int aLevelIndex = mBoard->mLevel - 1;
		if ((unsigned)aLevelIndex < (unsigned)(sizeof(kConveyorSeedsPerLevel) / sizeof(kConveyorSeedsPerLevel[0])))
		{
			aSeedSet = &kConveyorSeedsPerLevel[aLevelIndex];
		}
	}
	else
	{
		int aMode = (int)Lawn::gameMode;
		if ((unsigned)aMode < (unsigned)(sizeof(kConveyorSeedsPerMode) / sizeof(kConveyorSeedsPerMode[0])))
		{
			aSeedSet = &kConveyorSeedsPerMode[aMode];
		}
	}
	TOD_ASSERT(aSeedSet != nullptr && aSeedSet->mRows != nullptr);
	if (aSeedSet != nullptr && aSeedSet->mRows != nullptr)
	{
		aSeedPickCount = aSeedSet->mCount;
		for (int i = 0; i < aSeedPickCount; i++)
		{
			aSeedPickArray[i].mItem = aSeedSet->mRows[i].mSeed;
			aSeedPickArray[i].mWeight = aSeedSet->mRows[i].mWeight;
		}
	}

	// Restored belts can contain cards beyond the first empty slot.
	std::array<std::uint8_t, SEED_ZOMBIE_IMP + 1> copies{};
	const auto& bank = *mBoard->mSeedBank;
	for (int i = 0; i < bank.mNumPackets; ++i)
	{
		const auto seed = static_cast<unsigned>(bank.mSeedPackets[i].mPacketType);
		if (seed < copies.size())
			++copies[seed];
	}
	const int emptyPots = finalBoss ? mBoard->CountEmptyPotsOrLilies(SEED_FLOWERPOT) : 0;
	for (int i = 0; i < aSeedPickCount; i++)
	{
		TodWeightedArray& aSeedPick = aSeedPickArray[i];
		SeedType aSeedType = (SeedType)aSeedPick.mItem;
		const int aCountInBank = copies[aSeedType];

		if (aSeedType == SEED_GRAVEBUSTER)
		{
			if (mBoard->GetGraveStonesCount() <= mBoard->CountPlantByType(aSeedType) + aCountInBank)
			{
				aSeedPick.mWeight = 0;
				continue;
			}
		}
		else if (aSeedType == SEED_LILYPAD)
		{
			aSeedPick.mWeight = TodAnimateCurve(0, 18, mBoard->CountPlantByType(aSeedType) + aCountInBank, aSeedPick.mWeight, 1, Curves::Linear);
		}
		else if (aSeedType == SEED_FLOWERPOT)
		{
			aSeedPick.mWeight = TodAnimateCurve(0, Lawn::gameMode == GAMEMODE_MINIGAME_COLUMN ? 45 : 35, mBoard->CountPlantByType(aSeedType) + aCountInBank, aSeedPick.mWeight, 1, Curves::Linear);
		}

		if (finalBoss)
		{
			if (aSeedType == SEED_MELONPULT || aSeedType == SEED_KERNELPULT || aSeedType == SEED_CABBAGEPULT)
			{
				if (emptyPots <= 2)
				{
					aSeedPick.mWeight /= 5;
				}
				else if (emptyPots <= 5)
				{
					aSeedPick.mWeight /= 3;
				}
			}

			if (aSeedType == SEED_FLOWERPOT && mBoard->GetBossZombie()->mZombiePhase == PHASE_BOSS_DROP_RV)
			{
				aSeedPick.mWeight = 500;
			}
		}

		if (aSeedPickCount > 2)
		{
			if (aCountInBank >= 4)
			{
				aSeedPick.mWeight = 1;
			}
			else if (aCountInBank >= 3)
			{
				aSeedPick.mWeight = 5;
			}
			else if (aSeedType == mLastConveyorSeedType)
			{
				aSeedPick.mWeight /= 2;
			}
		}
	}

	SeedType aSeedType = (SeedType)TodPickFromWeightedArray(aSeedPickArray, aSeedPickCount);
	const auto birthNs = static_cast<std::int64_t>(mBoard->mLevelTimeNs) - (mBeltTimeNs - dueNs);
	mBoard->mSeedBank->AddSeed(aSeedType, false, birthNs);
	mLastConveyorSeedType = aSeedType;
}

//0x4234A0
void Challenge::UpdateRainingSeeds()
{
	if (mBoard->HasLevelAwardDropped())
        return;
	mStateTimeNs = Sexy::Deadline::Add(mStateTimeNs, Sexy::gUpdateIntervalNs);
	if (mChallengeStateCounter.Pending(mStateTimeNs))
		return;
	const auto dueNs = ScheduledTimeNs(mStateTimeNs, mChallengeStateCounter.mEndNs);
	mChallengeStateCounter.Arm(dueNs, RandRangeInt(500, 999));
	const auto birthNs = static_cast<std::int64_t>(mBoard->mLevelTimeNs) - (mStateTimeNs - dueNs);
	Pickup* aPickup = mBoard->AddPickup(RandRangeInt(100, 649), 60, PICKUP_USABLE_SEED_PACKET, PICKUP_MOTION_FROM_SKY_SLOW, birthNs);
	if (!aPickup)
		return;

	SeedType aSeedType;
	do
		aSeedType = (SeedType)Rand(Lawn::GetSeedsAvailable());
	while (
		mBoard->SeedNotRecommendedForLevel(aSeedType) ||
		!Lawn::SeedTypeAvailable(aSeedType) ||
		Plant::IsUpgrade(aSeedType) ||
		aSeedType == SEED_SUNFLOWER ||
		aSeedType == SEED_TWINSUNFLOWER ||
		aSeedType == SEED_INSTANT_COFFEE ||
		aSeedType == SEED_UMBRELLA ||
		aSeedType == SEED_SUNSHROOM ||
		aSeedType == SEED_IMITATER
		);
	if (Rand(100) < TodAnimateCurve(0, 18, mBoard->CountPlantByType(SEED_LILYPAD), 30, 1, Curves::Linear))
		aSeedType = SEED_LILYPAD;

	aPickup->mCard.seed = aSeedType;
}

//0x423670
void Challenge::UpdateStormyNight()
{
    // The pause gate consumes the preceding update's crossing. Its length
    // may differ from this step, so remember the event, not a guessed delta.
    const bool firstFlash = mChallengeState == STATECHALLENGE_STORM_FLASH_1;
    if (mBoard->mPaused)
    {
        const auto remaining = mChallengeStateCounter.Remaining(mStateTimeNs);
        if (remaining == Sexy::TicksToNs(1))
            return;
        if (mStormDarkFramePending || (firstFlash && remaining == Sexy::TicksToNs(150)))
        {
            mStormDarkFramePending = false;
            mChallengeStateCounter.Arm(mStateTimeNs, 1);
            return;
        }
    }

    mStateTimeNs = Sexy::Deadline::Add(mStateTimeNs, Sexy::gUpdateIntervalNs);
    const bool crossed150 = mChallengeStateCounter.Crossed(mStateTimeNs, 150);
    if ((mChallengeStateCounter.Crossed(mStateTimeNs, 300) &&
            (firstFlash || mChallengeState == STATECHALLENGE_STORM_FLASH_2)) ||
        (crossed150 && (firstFlash || mChallengeState == STATECHALLENGE_STORM_FLASH_3)))
        Lawn::PlayFoley(FoleyType::FOLEY_THUNDER);

    const bool pending = mChallengeStateCounter.Pending(mStateTimeNs);
    mStormDarkFramePending = pending && firstFlash && crossed150;
    if (pending)
        return;

	if (Lawn::gameScene == GameScenes::SCENE_ZOMBIES_WON)
	{
		mChallengeStateCounter.Arm(mStateTimeNs, STORM_FLASH_TIME + RandRangeInt(-50, 50));
		mChallengeState = ChallengeState::STATECHALLENGE_STORM_FLASH_3;
		return;
	}
	else if (Lawn::gameScene != GameScenes::SCENE_PLAYING)
	{
		mChallengeState = ChallengeState::STATECHALLENGE_NORMAL;
		mChallengeStateCounter.Arm(mStateTimeNs, 0);
		return;
	}
	else
	{
		//判断是否存在雪人僵尸，存在则状态倒计时从 350~450 随机
		if (mBoard->CountZombieByType(ZombieType::ZOMBIE_YETI))
		{
			mChallengeStateCounter.Arm(mStateTimeNs, STORM_FLASH_TIME + RandRangeInt(200, 300));
		}
		else
		{
			int aMaxDur = Sexy::Rand(2) ? 400 : 750;
			mChallengeStateCounter.Arm(mStateTimeNs, STORM_FLASH_TIME + RandRangeInt(300, aMaxDur));
		}

		mChallengeState = (ChallengeState)RandRangeInt((int)STATECHALLENGE_STORM_FLASH_1, (int)STATECHALLENGE_STORM_FLASH_3);
	}
}

//0x423800
// GOTY @Patoke: 0x426320
void Challenge::UpdateSlotMachine()
{
	int aSunMoney = ClampInt(mBoard->mSunMoney, 0, 2000);
	if (aSunMoney >= SLOT_MACHINE_WINNING_SCORE - 100)
	{
		mBoard->DisplayAdvice(gStr.ADVICE_ALMOST_THERE, MESSAGE_STYLE_HINT_FAST, ADVICE_ALMOST_THERE);
	}
	if (aSunMoney >= 2000)
	{
		SpawnLevelAward(4, 2);
		mBoard->ClearAdvice(ADVICE_NONE);
	}
	mBoard->mProgressMeterWidth = TodAnimateCurve(0, SLOT_MACHINE_WINNING_SCORE, aSunMoney, 0, PROGRESS_METER_COUNTER, Curves::Linear);

	if (!mBoard->mAdvice->IsBeingDisplayed())
	{
		SexyString aMsg = TodReplaceNumberString(gStr.ADVICE_SLOT_MACHINE_COLLECT_SUN, UiTextPlaceholder::Score, SLOT_MACHINE_WINNING_SCORE);
		mBoard->DisplayAdvice(aMsg, MESSAGE_STYLE_SLOT_MACHINE, ADVICE_SLOT_MACHINE_COLLECT_SUN);
	}

	if (mChallengeState != STATECHALLENGE_SLOT_MACHINE_ROLLING)
	{
		if (!mBoard->mAdvice->IsBeingDisplayed() && !mBoard->HasLevelAwardDropped())
		{
			mBoard->DisplayAdviceAgain(gStr.ADVICE_SLOT_MACHINE_SPIN_AGAIN, MESSAGE_STYLE_SLOT_MACHINE, ADVICE_SLOT_MACHINE_SPIN_AGAIN);
		}
	}
	else if (mBoard->mSeedBank->mSeedPackets[0].mSlotMachineEndTimeNs == 0)
	{
		const auto nowNs = static_cast<std::int64_t>(mBoard->mLevelTimeNs);
		const auto birthNs = ScheduledTimeNs(nowNs, mBoard->mSeedBank->mSeedPackets[0].mRefreshStartTimeNs);
		auto* handle = Effects::ReanimationGet(mReanimChallenge);
		handle->PlayReanim(ReanimActions::SlotMachine::anim_return, REANIM_PLAY_ONCE_AND_HOLD, 0ms, 24.0f);
		handle->RebaseTime(birthNs);
		mChallengeState = STATECHALLENGE_NORMAL;

		SeedType aPacket1 = mBoard->mSeedBank->mSeedPackets[0].mPacketType;
		SeedType aPacket2 = mBoard->mSeedBank->mSeedPackets[1].mPacketType;
		SeedType aPacket3 = mBoard->mSeedBank->mSeedPackets[2].mPacketType;
		if (aPacket1 != aPacket2 || aPacket2 != aPacket3)
		{
			if (aPacket1 == aPacket2 || aPacket2 == aPacket3 || aPacket1 == aPacket3)
			{
				Lawn::PlayFoley(FOLEY_ART_CHALLENGE);
				SeedType aSeedType = (aPacket1 == aPacket2 || aPacket1 == aPacket3) ? aPacket1 : aPacket2;
				if (aSeedType == SEED_SLOT_MACHINE_DIAMOND)
				{
					mBoard->DisplayAdvice(gStr.ADVICE_SLOT_MACHINE_2_DIAMONDS, MESSAGE_STYLE_SLOT_MACHINE, ADVICE_NONE);
					mBoard->AddPickup(360, 85, PICKUP_DIAMOND, PICKUP_MOTION_TOSS, birthNs);
				}
				else if (aSeedType == SEED_SLOT_MACHINE_SUN)
				{
					mBoard->DisplayAdvice(gStr.ADVICE_SLOT_MACHINE_2_SUNS, MESSAGE_STYLE_SLOT_MACHINE, ADVICE_NONE);
					for (int i = 0; i < 4; i++)
					{
						mBoard->AddPickup(320 + i * 15, 85, PICKUP_SUN, PICKUP_MOTION_TOSS, birthNs);
					}
				}
				else
				{
					mBoard->DisplayAdvice(gStr.ADVICE_SLOT_MACHINE_2_OF_A_KIND, MESSAGE_STYLE_SLOT_MACHINE, ADVICE_NONE);
					if (auto* card = mBoard->AddPickup(360, 85, PICKUP_USABLE_SEED_PACKET, PICKUP_MOTION_TOSS, birthNs))
						card->mCard.seed = aSeedType;
				}
			}
		}
		else
		{
			Lawn::PlayFoley(FOLEY_ART_CHALLENGE);
			if (aPacket1 == SEED_SLOT_MACHINE_DIAMOND)
			{
				mBoard->DisplayAdvice(gStr.ADVICE_SLOT_MACHINE_DIAMOND_JACKPOT, MESSAGE_STYLE_SLOT_MACHINE, ADVICE_NONE);
				for (int i = 0; i < 5; i++)
				{
					mBoard->AddPickup(320 + i * 12, 85, PICKUP_DIAMOND, PICKUP_MOTION_TOSS, birthNs);
				}
			}
			else if (aPacket1 == SEED_SLOT_MACHINE_SUN)
			{
				mBoard->DisplayAdvice(gStr.ADVICE_SLOT_MACHINE_SUN_JACKPOT, MESSAGE_STYLE_SLOT_MACHINE, ADVICE_NONE);
				for (int i = 0; i < 20; i++)
				{
					mBoard->AddPickup(320 + i * 3, 85, PICKUP_SUN, PICKUP_MOTION_TOSS, birthNs);
				}
			}
			else
			{
				mBoard->DisplayAdvice(gStr.ADVICE_SLOT_MACHINE_3_OF_A_KIND, MESSAGE_STYLE_SLOT_MACHINE, ADVICE_NONE);
				// @Patoke: fix silly bug XD
				for (int i = 0; i < 3; i++)
				{
					if (auto* card = mBoard->AddPickup(320 + i * 20, 85, PICKUP_USABLE_SEED_PACKET, PICKUP_MOTION_TOSS, birthNs))
						card->mCard.seed = aPacket1;
				}
			}
		}
	}
}

//0x4244C0
void Challenge::BeghouledCheckStuckState()
{
	if (mChallengeState != STATECHALLENGE_NORMAL || mBoard->HasLevelAwardDropped())
		return;

	BeghouledBoardState aBoardState;
	LoadBeghouledBoardState(&aBoardState);
	if (!BeghouledCheckForPossibleMoves(&aBoardState))
	{
		mChallengeState = STATECHALLENGE_BEGHOULED_NO_MATCHES;
		mChallengeStateCounter.Arm(mStateTimeNs, 500);
		mBoard->DisplayAdviceAgain(gStr.ADVICE_BEGHOULED_NO_MOVES, MESSAGE_STYLE_HINT_FAST, ADVICE_BEGHOULED_NO_MOVES);
	}
}

//0x424590
void Challenge::ZombieAtePlant(/*Zombie* theZombie,*/ Plant* thePlant)
{
	// theZombie 参数在原版中被优化删去，此处参考内测版将其保留。注意：传入的 theZombie 可能为 nullptr
	if (Lawn::gameMode != GAMEMODE_MINIGAME_BEGHOULED && Lawn::gameMode != GAMEMODE_MINIGAME_BEGHOULED_TWIST)
		return;

	mBeghouledEated[thePlant->mPlantCol][thePlant->mRow] = true;

	if (mBoard->mSeedBank->mNumPackets == 4)
	{
		mBoard->mSeedBank->mSeedPackets[4].SetPacketType(SEED_BEGHOULED_BUTTON_CRATER);
		mBoard->mSeedBank->mNumPackets = 5;
		mBoard->DisplayAdvice(gStr.ADVICE_BEGHOULED_USE_CRATER_1, MESSAGE_STYLE_HINT_FAST, ADVICE_BEGHOULED_USE_CRATER_1);
	}

	BeghouledCheckStuckState();
	BeghouledUpdateCraters();
}

namespace
{
void UpdateChallengeDefault(Challenge&, std::uint64_t)
{
}

void UpdateChallengeSeedBank(Challenge& challenge)
{
	auto& board=*challenge.mBoard;
	if (board.mSeedBank->mY < 0 &&
		(board.AvailableSun() > 0 || board.mSeedBank->mY > Sexy::IMAGE_SEEDBANK->mWidth))
	{
		board.mSeedBank->mY += 2;
		if (board.mSeedBank->mY > 0)
			board.mSeedBank->mY = 0;
	}
}

void UpdateChallengeVases(Challenge& challenge, std::uint64_t)
{
	challenge.ScaryPotterUpdate();
	UpdateChallengeSeedBank(challenge);
}

void UpdateChallengeWhack(Challenge& challenge, std::uint64_t)
{
	// Its tutorial update does not read/write the HUD position, sun or coins.
	challenge.WhackAZombieUpdate();
	UpdateChallengeSeedBank(challenge);
}

void UpdateChallengeBeghouled(Challenge& challenge, std::uint64_t)
{
	challenge.UpdateBeghouled();
}

void UpdateChallengeIZombie(Challenge& challenge, std::uint64_t)
{
	challenge.IZombieUpdate();
}

void UpdateChallengeAdventure(Challenge& challenge, std::uint64_t deltaNs)
{
	switch (Lawn::playerInfo->mLevel)
	{
	case 15:
	    UpdateChallengeWhack(challenge, deltaNs);
	    break;
	case 35:
	    UpdateChallengeVases(challenge, deltaNs);
	    break;
	default:
	    break;
	}
}
}

//0x4246B0
void Challenge::Update(std::uint64_t theLevelDeltaNs)
{
	if (Lawn::IsStormyNightLevel())
		UpdateStormyNight();

	if (mBoard->mPaused)
	{
		if (Lawn::gameMode == GAMEMODE_MINIGAME_BEGHOULED_TWIST)
		{
			mChallengeGridX = -1;
			mChallengeGridY = -1;
		}
		return;
	}

	if (Lawn::gameMode == GAMEMODE_MINIGAME_RAINING_SEEDS || Lawn::IsStormyNightLevel())
	{
		UpdateRain();
	}

	if (Lawn::gameScene != SCENE_PLAYING && Lawn::gameMode != GAMEMODE_TREE_OF_WISDOM)
		return;

	if (mBoard->HasConveyorBeltSeedBank())
	{
		UpdateConveyorBelt();
	}
	switch (Lawn::gameMode)
	{
	case GAMEMODE_ADVENTURE:
	    UpdateChallengeAdventure(*this, theLevelDeltaNs);
	    break;
	case GAMEMODE_MINIGAME_BEGHOULED:
	case GAMEMODE_MINIGAME_BEGHOULED_TWIST:
	    UpdateChallengeBeghouled(*this, theLevelDeltaNs);
	    break;
	case GAMEMODE_MINIGAME_WHACK_A_ZOMBIE:
	    UpdateChallengeWhack(*this, theLevelDeltaNs);
	    break;
	case GAMEMODE_SCARY_POTTER_1:
	case GAMEMODE_SCARY_POTTER_2:
	case GAMEMODE_SCARY_POTTER_3:
	case GAMEMODE_SCARY_POTTER_4:
	case GAMEMODE_SCARY_POTTER_5:
	case GAMEMODE_SCARY_POTTER_6:
	case GAMEMODE_SCARY_POTTER_7:
	case GAMEMODE_SCARY_POTTER_8:
	case GAMEMODE_SCARY_POTTER_9:
	case GAMEMODE_SCARY_POTTER_ENDLESS:
	    UpdateChallengeVases(*this, theLevelDeltaNs);
	    break;
	case GAMEMODE_PUZZLE_I_ZOMBIE_1:
	case GAMEMODE_PUZZLE_I_ZOMBIE_2:
	case GAMEMODE_PUZZLE_I_ZOMBIE_3:
	case GAMEMODE_PUZZLE_I_ZOMBIE_4:
	case GAMEMODE_PUZZLE_I_ZOMBIE_5:
	case GAMEMODE_PUZZLE_I_ZOMBIE_6:
	case GAMEMODE_PUZZLE_I_ZOMBIE_7:
	case GAMEMODE_PUZZLE_I_ZOMBIE_8:
	case GAMEMODE_PUZZLE_I_ZOMBIE_9:
	case GAMEMODE_PUZZLE_I_ZOMBIE_ENDLESS:
	    UpdateChallengeIZombie(*this, theLevelDeltaNs);
	    break;
	case GAMEMODE_MINIGAME_SLOT_MACHINE: {
	    UpdateSlotMachine();
	    break;
	}
	case GAMEMODE_MINIGAME_SPEED: {

	    // Keep the second object update; independent effects retain normal age.
	    auto& board = *mBoard;
	    if (board.mLevelTimeNs > std::uint64_t(INT64_MAX) || theLevelDeltaNs > std::uint64_t(INT64_MAX) - board.mLevelTimeNs)
	        throw std::overflow_error("speed-mode battle timestamp exceeds clock range");
	    board.mLevelTimeNs += theLevelDeltaNs;
	    Effects::animations->mBattleTimeNs = static_cast<std::int64_t>(board.mLevelTimeNs);
	    Effects::RebaseIndependentBattleEffects(static_cast<std::int64_t>(board.mLevelTimeNs - theLevelDeltaNs),
	                                                        static_cast<std::int64_t>(board.mLevelTimeNs));
	    board.UpdateGame(theLevelDeltaNs);

	    break;
	}
	case GAMEMODE_MINIGAME_RAINING_SEEDS: {
	    UpdateRainingSeeds();
	    break;
	}
	case GAMEMODE_MINIGAME_PORTAL_COMBAT: {
	    UpdatePortalCombat();
	    break;
	}
	case GAMEMODE_LIMBO_SQUIRREL: {
	    SquirrelUpdate();
	    break;
	}
	case GAMEMODE_MINIGAME_ZOMBIQUARIUM: {
	    ZombiquariumUpdate();
	    break;
	}
	case GAMEMODE_TREE_OF_WISDOM: {
	    TreeOfWisdomUpdate();
	    break;
	}
	case GAMEMODE_LIMBO_ICE: {

	    if (mBoard->mLevelTimeNs - theLevelDeltaNs < 30'000'000'000 && mBoard->mLevelTimeNs >= 30'000'000'000)
	    {
	        Lawn::PlayFoley(FOLEY_FLOOP);
	        Lawn::PlaySample(Sexy::SOUND_LOSEMUSIC);
	    }

	    break;
	}
	case GAMEMODE_MINIGAME_LAST_STAND: {
	    LastStandUpdate();
	    break;
	}
	default:
	    UpdateChallengeDefault(*this, theLevelDeltaNs);
	    break;
	}

	Reanimation* aReanim = Effects::ReanimationTryToGet(mReanimChallenge);
	if (aReanim && !aReanim->mReanimationHolder->IsIndependent(*aReanim))
	{
		if (aReanim->UpdateAt(static_cast<std::int64_t>(mBoard->mLevelTimeNs), Sexy::gUpdateIntervalNs))
			Effects::ReleaseOwnedReanimation(mReanimChallenge);
	}
}

using ArtChallengeRow = SeedType[MAX_GRID_SIZE_X];

static const ArtChallengeRow* GetArtChallengeLayout(GameMode mode)
{
	switch (mode)
	{
	case GAMEMODE_LIMBO_ART_CHALLENGE_WALLNUT:   return gArtChallengeWallnut;
	case GAMEMODE_LIMBO_ART_CHALLENGE_SUNFLOWER: return gArtChallengeSunFlower;
	case GAMEMODE_MINIGAME_SEEING_STARS:         return gArtChallengeStarFruit;
	default:                                     return nullptr;
	}
}

//0x4249F0
SeedType Challenge::GetArtChallengeSeed(int theGridX, int theGridY)
{
	if (static_cast<unsigned>(theGridX) >= MAX_GRID_SIZE_X ||
		static_cast<unsigned>(theGridY) >= MAX_GRID_SIZE_Y)
		return SEED_NONE;

	const auto* layout = GetArtChallengeLayout(Lawn::gameMode);
	return layout ? layout[theGridY][theGridX] : SEED_NONE;
}

//0x424A40
void Challenge::SpawnLevelAward(int theGridX, int theGridY, std::int64_t birthNs)
{
	if (mBoard->HasLevelAwardDropped())
		return;

	if (birthNs < 0)
		birthNs = static_cast<std::int64_t>(mBoard->mLevelTimeNs);
	float aPosX = mBoard->GridToPixelX(theGridX, theGridY) + 40;
	float aPosY = mBoard->GridToPixelY(theGridX, theGridY) + 40;
	PickupType aPickupType =
		Lawn::IsFirstTimeAdventureMode() ? PICKUP_FINAL_SEED_PACKET :
		Lawn::IsAdventureMode() || Lawn::HasBeatenChallenge(Lawn::gameMode) ? PICKUP_AWARD_MONEY_BAG : PICKUP_TROPHY;

	mBoard->mLevelAwardSpawned = true;
	Lawn::boardResult = BOARDRESULT_WON;
	Lawn::PlayFoley(FOLEY_SPAWN_SUN);
	Pickup* aPickup = mBoard->AddPickup(aPosX, aPosY, aPickupType, PICKUP_MOTION_TOSS, birthNs);
	Effects::AddTodParticle(BOARD_WIDTH / 2, BOARD_HEIGHT / 2, BoardDrawPlacement::OnScreen(ScreenDrawPass::LawnTop, 1), PARTICLE_SCREEN_FLASH, birthNs);

	if (Lawn::gameMode == GAMEMODE_MINIGAME_ZOMBIQUARIUM)
	{
		aPickup->Collect(mBoard);
	}
	else if (!Lawn::IsIZombieLevel())
	{
		Zombie* aZombie = nullptr;
		for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
		{
			if (!BoardState::zombies.IsAllocated(poolSlot))
				continue;
			aZombie = &BoardState::zombies[poolSlot];
			if (mBoard->IsZombieDeadAt(poolSlot)) continue;
			if (!aZombie->IsDeadOrDying())
			{
				aZombie->TakeDamage(static_cast<std::int64_t>(mBoard->mLevelTimeNs), Effects::animations->mVisualTimeNs, static_cast<std::int64_t>(mBoard->mLevelTimeNs), 1800, 0U);
			}
		}
	}
}

//0x424C90
void Challenge::CheckForCompleteArtChallenge(int theGridX, int theGridY)
{
	if (mBoard->HasLevelAwardDropped())
		return;

	const auto* layout = GetArtChallengeLayout(Lawn::gameMode);
	for (int aGridY = 0; layout && aGridY < MAX_GRID_SIZE_Y; aGridY++)
	{
		for (int aGridX = 0; aGridX < MAX_GRID_SIZE_X; aGridX++)
		{
			SeedType aSeedType = layout[aGridY][aGridX];
			if (aSeedType != SEED_NONE)
			{
				Plant* aPlant = mBoard->GetTopPlantAt(aGridX, aGridY, TOPPLANT_ONLY_NORMAL_POSITION);
				if (aPlant == nullptr || aPlant->mSeedType != aSeedType)
				{
					return;
				}
			}
		}
	}
	SpawnLevelAward(theGridX, theGridY);
}

//0x424DE0
void Challenge::DrawArtChallenge(Graphics* g)
{
	g->mColorizeImages = true;
	g->mColor = Color(255, 255, 255, 100);

	const auto* layout = GetArtChallengeLayout(Lawn::gameMode);
	for (int aRow = 0; layout && aRow < MAX_GRID_SIZE_Y; aRow++)
	{
		for (int aCol = 0; aCol < MAX_GRID_SIZE_X; aCol++)
		{
			SeedType aSeedType = layout[aRow][aCol];
			if (aSeedType != SEED_NONE && mBoard->GetTopPlantAt(aCol, aRow, TOPPLANT_ONLY_NORMAL_POSITION) == nullptr)
			{
				Plant::DrawSeedType(g, aSeedType, SEED_NONE, VARIATION_NORMAL, mBoard->GridToPixelX(aCol, aRow), mBoard->GridToPixelY(aCol, aRow));
			}
		}
	}

	if (Lawn::gameMode == GAMEMODE_LIMBO_ART_CHALLENGE_WALLNUT)
	{
		// @Patoke: assets, removed, perhaps add back?
		//g->DrawImage(Sexy::IMAGE_GOOGLYEYE, 357, 174);
		//g->DrawImage(Sexy::IMAGE_GOOGLYEYE, 516, 174);
	}

	g->mColorizeImages = false;
}

//0x424FB0
void Challenge::DrawBeghouled(Graphics* g)
{
	for (int aGridY = 0; aGridY < MAX_GRID_SIZE_Y; aGridY++)
	{
		for (int aGridX = 0; aGridX < MAX_GRID_SIZE_X; aGridX++)
		{
			if (mBeghouledEated[aGridX][aGridY])
			{
				g->DrawImage(Sexy::IMAGE_CRATER, mBoard->GridToPixelX(aGridX, aGridY) - 8, mBoard->GridToPixelY(aGridX, aGridY) + 40, Rect(90, 0, 90, 61));
			}
		}
	}

	if (Lawn::gameMode == GAMEMODE_MINIGAME_BEGHOULED_TWIST)
	{
		HitResult aHitResult;
		mBoard->MouseHitTest(App::widgetManager->mLastMouseX - mBoard->mX,
			App::widgetManager->mLastMouseY - mBoard->mY, &aHitResult);
		if (mChallengeGridX != -1 && mChallengeGridY != -1 && aHitResult.mObjectType != OBJECT_TYPE_PICKUP)
		{
			float aPixelX = mBoard->GridToPixelX(mChallengeGridX, mChallengeGridY) + 80;
			float aPixelY = mBoard->GridToPixelY(mChallengeGridX, mChallengeGridY) + 100;

			// 1073 uses 0.001 here: one full turn every 1000 updates.
			constexpr std::uint64_t BEGHOULED_ROTATION_PERIOD_NS = 10'000'000'000;
			const float aRotation =
				-static_cast<float>(double(mBoard->mLevelTimeNs % BEGHOULED_ROTATION_PERIOD_NS) /
					BEGHOULED_ROTATION_PERIOD_NS) * 2 * PI;
			SexyTransform2D aTransform;
			// TodBltMatrix expects the pivot in destination coordinates.
			TodScaleRotateTransformMatrix(aTransform, aPixelX + g->mTransX, aPixelY + g->mTransY, aRotation, 1, 1);

			Image* aImageOverlay = Sexy::IMAGE_BEGHOULED_TWIST_OVERLAY;
			Rect aSrcRect = Rect(0, 0, aImageOverlay->mWidth, aImageOverlay->mHeight);
			TodBltMatrix(g, aImageOverlay, aTransform, g->mClipRect, Color(255, 255, 255, 128), g->mDrawMode, aSrcRect);
		}
	}
}

//0x4251E0
void Challenge::DrawSlotMachine(Graphics* g)
{
	if (Lawn::gameScene == SCENE_ZOMBIES_WON)
		return;

	Graphics gBoardParent = Graphics(*g);
	if (mSlotMachineRollCount < 3 && mBoard->mCursorObject->mCursorType == CURSOR_TYPE_NORMAL &&
		mChallengeState != STATECHALLENGE_SLOT_MACHINE_ROLLING && !mBoard->HasLevelAwardDropped())
	{
		gBoardParent.mColor = GetFlashingColorNs(mBoard->mLevelTimeNs, 750'000'000);
		gBoardParent.mColorizeImages = true;
	}
	gBoardParent.Translate(App::screenBounds.mX - mBoard->mX + mBoard->mSeedBank->mX,
		App::screenBounds.mY - mBoard->mY + mBoard->mSeedBank->mY);
	Effects::ReanimationGet(mReanimChallenge)->Draw(&gBoardParent);
}

//0x425300
void Challenge::DrawBackdrop(Graphics* g)
{
	GameMode aGameMode = Lawn::gameMode;
	if (Lawn::IsArtChallenge())
	{
		DrawArtChallenge(g);
	}
	if (Lawn::gameMode == GAMEMODE_TREE_OF_WISDOM)
	{
		TreeOfWisdomDraw(g);
	}
	if (Lawn::gameMode == GAMEMODE_MINIGAME_BEGHOULED || Lawn::gameMode == GAMEMODE_MINIGAME_BEGHOULED_TWIST)
	{
		DrawBeghouled(g);
	}

	if (Lawn::IsWallnutBowlingLevel() && mShowBowlingLine)
	{
		g->DrawImage(Sexy::IMAGE_WALLNUT_BOWLINGSTRIPE, 268, 77);
	}
	if (Lawn::gameMode == GAMEMODE_PUZZLE_I_ZOMBIE_1 || Lawn::gameMode == GAMEMODE_PUZZLE_I_ZOMBIE_2 || Lawn::gameMode == GAMEMODE_PUZZLE_I_ZOMBIE_3 ||
		Lawn::gameMode == GAMEMODE_PUZZLE_I_ZOMBIE_4 || Lawn::gameMode == GAMEMODE_PUZZLE_I_ZOMBIE_5)
	{
		g->DrawImage(Sexy::IMAGE_WALLNUT_BOWLINGSTRIPE, 352, 73);
	}
	if (Lawn::gameMode == GAMEMODE_PUZZLE_I_ZOMBIE_6 || Lawn::gameMode == GAMEMODE_PUZZLE_I_ZOMBIE_7 || Lawn::gameMode == GAMEMODE_PUZZLE_I_ZOMBIE_8 ||
		Lawn::gameMode == GAMEMODE_PUZZLE_I_ZOMBIE_ENDLESS)
	{
		g->DrawImage(Sexy::IMAGE_WALLNUT_BOWLINGSTRIPE, 432, 73);
	}
	if (Lawn::gameMode == GAMEMODE_PUZZLE_I_ZOMBIE_9)
	{
		g->DrawImage(Sexy::IMAGE_WALLNUT_BOWLINGSTRIPE, 512, 73);
	}

	if (aGameMode == GAMEMODE_MINIGAME_SLOT_MACHINE)
	{
		DrawSlotMachine(g);
	}
	if (aGameMode == GAMEMODE_LIMBO_ZEN_GARDEN)
	{
		Lawn::zenGarden->DrawBackdrop(g);
	}
}

//0x425460
void Challenge::PlantAdded(Plant* thePlant)
{
	if (Lawn::IsArtChallenge())
	{
		SeedType anArtSeed = GetArtChallengeSeed(thePlant->mPlantCol, thePlant->mRow);
		if (anArtSeed != SEED_NONE && anArtSeed == thePlant->mSeedType)
		{
			Lawn::PlayFoley(FOLEY_ART_CHALLENGE);
			Effects::AddTodParticle((thePlant->mX) + 40, (thePlant->mY) + 40, BoardDrawPlacement::OnScreen(ScreenDrawPass::LawnTop, 1), PARTICLE_PRESENT_PICKUP, static_cast<std::int64_t>(mBoard->mLevelTimeNs));
			CheckForCompleteArtChallenge(thePlant->mPlantCol, thePlant->mRow);
		}
	}
}

//0x425550
PlantingReason Challenge::CanPlantAt(int theGridX, int theGridY, SeedType theSeedType)
{
	if (Lawn::IsWallnutBowlingLevel())
	{
		return theGridX > 2 ? PLANTING_NOT_PASSED_LINE : PLANTING_OK;
	}
	else if (Lawn::IsIZombieLevel())
	{
		int aLimit = 6;
		if (Lawn::gameMode == GAMEMODE_PUZZLE_I_ZOMBIE_1 || Lawn::gameMode == GAMEMODE_PUZZLE_I_ZOMBIE_2 || Lawn::gameMode == GAMEMODE_PUZZLE_I_ZOMBIE_3 ||
			Lawn::gameMode == GAMEMODE_PUZZLE_I_ZOMBIE_4 || Lawn::gameMode == GAMEMODE_PUZZLE_I_ZOMBIE_5)
		{
			aLimit = 4;
		}
		if (Lawn::gameMode == GAMEMODE_PUZZLE_I_ZOMBIE_6 || Lawn::gameMode == GAMEMODE_PUZZLE_I_ZOMBIE_7 || Lawn::gameMode == GAMEMODE_PUZZLE_I_ZOMBIE_8 ||
			Lawn::gameMode == GAMEMODE_PUZZLE_I_ZOMBIE_ENDLESS)
		{
			aLimit = 5;
		}

		if (theSeedType == SEED_ZOMBIE_BUNGEE)
		{
			return theGridX < aLimit ? PLANTING_OK : PLANTING_NOT_HERE;
		}
		else if (IsZombieSeedType(theSeedType))
		{
			return theGridX >= aLimit ? PLANTING_OK : PLANTING_NOT_HERE;
		}
	}
	else if (Lawn::IsArtChallenge())
	{
		// Board::CanPlantAt still requires a gravestone for this seed.
		if (Lawn::gameMode == GAMEMODE_MINIGAME_SEEING_STARS && theSeedType == SEED_GRAVEBUSTER)
		{
			return PLANTING_OK;
		}

		SeedType anArtSeed = GetArtChallengeSeed(theGridX, theGridY);
		if (anArtSeed != SEED_NONE && anArtSeed != theSeedType && theSeedType != SEED_LILYPAD && theSeedType != SEED_PUMPKINSHELL)
		{
			return PLANTING_NOT_ON_ART;
		}
		if (Lawn::gameMode == GAMEMODE_LIMBO_ART_CHALLENGE_WALLNUT)
		{
			if ((theGridX == 4 || theGridX == 6) && theGridY == 1)
			{
				return PLANTING_NOT_HERE;
			}
		}
	}
	else if (Lawn::IsFinalBossLevel() && theGridX >= 8)
	{
		return PLANTING_NOT_HERE;
	}

	return PLANTING_OK;
}

//0x425690
void Challenge::InitZombieWavesSurvival()
{
	mBoard->mZombieAllowed[ZOMBIE_NORMAL] = true;
	MTRand aLevelRNG = MTRand(mBoard->GetLevelRandSeed());

	if (aLevelRNG.Next((unsigned int)5) == 0)
	{
		mBoard->mZombieAllowed[ZOMBIE_NEWSPAPER] = true;
	}
	else
	{
		mBoard->mZombieAllowed[ZOMBIE_TRAFFIC_CONE] = true;
	}

	const int completedFlags = mBoard->GetSurvivalFlagsCompleted();
	int aCapacity = std::min(mSurvivalStage + 1, 9);
	while (aCapacity > 0)
	{
		ZombieType aRandZombie = (ZombieType)aLevelRNG.Next((unsigned int)NUM_ZOMBIE_TYPES);
		if (mBoard->mZombieAllowed[aRandZombie])																	continue;
		if (mBoard->IsZombieTypePoolOnly(aRandZombie) && !mBoard->StageHasPool())									continue;
		if (mBoard->StageHasRoof() && (aRandZombie == ZOMBIE_DIGGER || aRandZombie == ZOMBIE_DANCER))				continue;
		if (mBoard->StageHasGraveStones() && aRandZombie == ZOMBIE_ZAMBONI)											continue;
		if (!mBoard->StageHasRoof() && !Lawn::IsSurvivalEndless(Lawn::gameMode) && aRandZombie == ZOMBIE_BUNGEE)	continue;
		// Retail 1073 (0x4282cc): both Gargantuar and Zamboni enter the
		// survival type pool only after four completed flags. This is a
		// roster-generation rule, not their within-round first-allowed wave.
		if (completedFlags < 4 &&
			(aRandZombie == ZOMBIE_GARGANTUAR || aRandZombie == ZOMBIE_ZAMBONI)) continue;
		if (completedFlags < 10 && aRandZombie == ZOMBIE_REDEYE_GARGANTUAR)								continue;
		if (Lawn::IsSurvivalNormal(Lawn::gameMode) && aRandZombie > ZOMBIE_SNORKEL)								continue;
		if (mBoard->IsZombieTypeSpawnedOnly(aRandZombie) || Zombie::IsZombotany(aRandZombie) ||
			aRandZombie == ZOMBIE_DUCKY_TUBE || aRandZombie == ZOMBIE_YETI)											continue;

		mBoard->mZombieAllowed[aRandZombie] = true;
		aCapacity--;
	}
}

void Challenge::InitZombieWavesFromList(ZombieType* theZombieList, int theListLength)
{
	for (int i = 0; i < theListLength; i++)
	{
		mBoard->mZombieAllowed[(int)theZombieList[i]] = true;
	}
}

namespace
{
// 模式→允许僵尸位掩码表（B 形态）：GameMode 直下标，1ULL<<ZombieType 逐位对应 mZombieAllowed。
// 未列模式（含 I_ZOMBIE/SCARY_POTTER/ZEN_GARDEN 等）= kZombieMaskDefault（原 else 组）。
// 表外：生存 [1..15]（RNG 生成，见调用点）与冒险 [0]（关卡重定向链，见调用点）。
constexpr uint64_t kZombieMaskDefault =
	(1ULL << ZOMBIE_NORMAL) | (1ULL << ZOMBIE_TRAFFIC_CONE) | (1ULL << ZOMBIE_PAIL);
constexpr uint64_t kModeZombieMask[GameMode::NUM_GAME_MODES] = {
	/* [ 0] GAMEMODE_ADVENTURE  (v1 0) */ kZombieMaskDefault,
	/* [ 1] GAMEMODE_MINIGAME_BEGHOULED  (v1 20) */ (1ULL << ZOMBIE_NORMAL) | (1ULL << ZOMBIE_TRAFFIC_CONE) | (1ULL << ZOMBIE_PAIL) | (1ULL << ZOMBIE_DOOR) | (1ULL << ZOMBIE_FOOTBALL) | (1ULL << ZOMBIE_NEWSPAPER),
	/* [ 2] GAMEMODE_MINIGAME_BEGHOULED_TWIST  (v1 24) */ (1ULL << ZOMBIE_NORMAL) | (1ULL << ZOMBIE_TRAFFIC_CONE) | (1ULL << ZOMBIE_PAIL) | (1ULL << ZOMBIE_DOOR) | (1ULL << ZOMBIE_FOOTBALL) | (1ULL << ZOMBIE_NEWSPAPER),
	/* [ 3] GAMEMODE_MINIGAME_BOBSLED_BONANZA  (v1 28) */ (1ULL << ZOMBIE_BOBSLED) | (1ULL << ZOMBIE_ZAMBONI),
	/* [ 4] GAMEMODE_MINIGAME_COLUMN  (v1 27) */ (1ULL << ZOMBIE_NORMAL) | (1ULL << ZOMBIE_TRAFFIC_CONE) | (1ULL << ZOMBIE_PAIL) | (1ULL << ZOMBIE_FOOTBALL),
	/* [ 5] GAMEMODE_MINIGAME_FINAL_BOSS  (v1 35) */ kZombieMaskDefault,
	/* [ 6] GAMEMODE_MINIGAME_INVISIGHOUL  (v1 21) */ (1ULL << ZOMBIE_NORMAL) | (1ULL << ZOMBIE_TRAFFIC_CONE) | (1ULL << ZOMBIE_PAIL) | (1ULL << ZOMBIE_DOLPHIN_RIDER) | (1ULL << ZOMBIE_ZAMBONI) | (1ULL << ZOMBIE_JACK_IN_THE_BOX),
	/* [ 7] GAMEMODE_MINIGAME_LAST_STAND  (v1 31) */ (1ULL << ZOMBIE_NORMAL) | (1ULL << ZOMBIE_TRAFFIC_CONE) | (1ULL << ZOMBIE_PAIL) | (1ULL << ZOMBIE_DOOR) | (1ULL << ZOMBIE_FOOTBALL) | (1ULL << ZOMBIE_NEWSPAPER) | (1ULL << ZOMBIE_JACK_IN_THE_BOX) | (1ULL << ZOMBIE_POLEVAULTER) | (1ULL << ZOMBIE_DOLPHIN_RIDER) | (1ULL << ZOMBIE_LADDER),
	/* [ 8] GAMEMODE_MINIGAME_LITTLE_TROUBLE  (v1 25) */ (1ULL << ZOMBIE_NORMAL) | (1ULL << ZOMBIE_TRAFFIC_CONE) | (1ULL << ZOMBIE_FOOTBALL) | (1ULL << ZOMBIE_SNORKEL),
	/* [ 9] GAMEMODE_MINIGAME_POGO_PARTY  (v1 34) */ (1ULL << ZOMBIE_POGO),
	/* [10] GAMEMODE_MINIGAME_PORTAL_COMBAT  (v1 26) */ (1ULL << ZOMBIE_NORMAL) | (1ULL << ZOMBIE_PAIL) | (1ULL << ZOMBIE_FOOTBALL) | (1ULL << ZOMBIE_BALLOON),
	/* [11] GAMEMODE_MINIGAME_RAINING_SEEDS  (v1 19) */ (1ULL << ZOMBIE_NORMAL) | (1ULL << ZOMBIE_TRAFFIC_CONE) | (1ULL << ZOMBIE_PAIL) | (1ULL << ZOMBIE_DOOR) | (1ULL << ZOMBIE_FOOTBALL) | (1ULL << ZOMBIE_NEWSPAPER) | (1ULL << ZOMBIE_JACK_IN_THE_BOX) | (1ULL << ZOMBIE_BUNGEE),
	/* [12] GAMEMODE_MINIGAME_SEEING_STARS  (v1 22) */ kZombieMaskDefault,
	/* [13] GAMEMODE_MINIGAME_SLOT_MACHINE  (v1 18) */ kZombieMaskDefault,
	/* [14] GAMEMODE_MINIGAME_SPEED  (v1 29) */ (1ULL << ZOMBIE_NORMAL) | (1ULL << ZOMBIE_TRAFFIC_CONE) | (1ULL << ZOMBIE_DOLPHIN_RIDER) | (1ULL << ZOMBIE_POLEVAULTER),
	/* [15] GAMEMODE_MINIGAME_WALLNUT_BOWLING  (v1 17) */ (1ULL << ZOMBIE_NORMAL) | (1ULL << ZOMBIE_TRAFFIC_CONE) | (1ULL << ZOMBIE_PAIL) | (1ULL << ZOMBIE_POLEVAULTER) | (1ULL << ZOMBIE_NEWSPAPER),
	/* [16] GAMEMODE_MINIGAME_WALLNUT_BOWLING_2  (v1 33) */ (1ULL << ZOMBIE_NORMAL) | (1ULL << ZOMBIE_TRAFFIC_CONE) | (1ULL << ZOMBIE_PAIL) | (1ULL << ZOMBIE_POLEVAULTER) | (1ULL << ZOMBIE_NEWSPAPER) | (1ULL << ZOMBIE_DANCER) | (1ULL << ZOMBIE_DOOR),
	/* [17] GAMEMODE_MINIGAME_WAR_AND_PEAS  (v1 16) */ (1ULL << ZOMBIE_PEA_HEAD) | (1ULL << ZOMBIE_WALLNUT_HEAD),
	/* [18] GAMEMODE_MINIGAME_WAR_AND_PEAS_2  (v1 32) */ (1ULL << ZOMBIE_PEA_HEAD) | (1ULL << ZOMBIE_WALLNUT_HEAD) | (1ULL << ZOMBIE_JALAPENO_HEAD) | (1ULL << ZOMBIE_GATLING_HEAD) | (1ULL << ZOMBIE_SQUASH_HEAD) | (1ULL << ZOMBIE_TALLNUT_HEAD),
	/* [19] GAMEMODE_MINIGAME_WHACK_A_ZOMBIE  (v1 30) */ (1ULL << ZOMBIE_NORMAL) | (1ULL << ZOMBIE_TRAFFIC_CONE) | (1ULL << ZOMBIE_PAIL),
	/* [20] GAMEMODE_MINIGAME_ZOMBIQUARIUM  (v1 23) */ kZombieMaskDefault,
	/* [21] GAMEMODE_LIMBO_AIR_RAID  (v1 41) */ (1ULL << ZOMBIE_BALLOON),
	/* [22] GAMEMODE_LIMBO_ART_CHALLENGE_SUNFLOWER  (v1 40) */ kZombieMaskDefault,
	/* [23] GAMEMODE_LIMBO_ART_CHALLENGE_WALLNUT  (v1 36) */ kZombieMaskDefault,
	/* [24] GAMEMODE_LIMBO_BIG_TIME  (v1 39) */ (1ULL << ZOMBIE_NORMAL) | (1ULL << ZOMBIE_TRAFFIC_CONE) | (1ULL << ZOMBIE_PAIL) | (1ULL << ZOMBIE_DOOR) | (1ULL << ZOMBIE_FOOTBALL) | (1ULL << ZOMBIE_JACK_IN_THE_BOX),
	/* [25] GAMEMODE_LIMBO_BUNGEE_BLITZ  (v1 48) */ (1ULL << ZOMBIE_NORMAL) | (1ULL << ZOMBIE_TRAFFIC_CONE) | (1ULL << ZOMBIE_PAIL) | (1ULL << ZOMBIE_LADDER),
	/* [26] GAMEMODE_LIMBO_GRAVE_DANGER  (v1 45) */ kZombieMaskDefault,
	/* [27] GAMEMODE_LIMBO_HIGH_GRAVITY  (v1 44) */ (1ULL << ZOMBIE_NORMAL) | (1ULL << ZOMBIE_TRAFFIC_CONE) | (1ULL << ZOMBIE_PAIL) | (1ULL << ZOMBIE_DOOR) | (1ULL << ZOMBIE_BALLOON),
	/* [28] GAMEMODE_LIMBO_ICE  (v1 42) */ kZombieMaskDefault,
	/* [29] GAMEMODE_LIMBO_RESODDED  (v1 38) */ kZombieMaskDefault,
	/* [30] GAMEMODE_LIMBO_SHOVEL  (v1 46) */ (1ULL << ZOMBIE_NORMAL) | (1ULL << ZOMBIE_TRAFFIC_CONE),
	/* [31] GAMEMODE_LIMBO_SQUIRREL  (v1 49) */ kZombieMaskDefault,
	/* [32] GAMEMODE_LIMBO_STORMY_NIGHT  (v1 47) */ (1ULL << ZOMBIE_NORMAL) | (1ULL << ZOMBIE_TRAFFIC_CONE) | (1ULL << ZOMBIE_DOLPHIN_RIDER) | (1ULL << ZOMBIE_BALLOON),
	/* [33] GAMEMODE_LIMBO_SUNNY_DAY  (v1 37) */ (1ULL << ZOMBIE_NORMAL) | (1ULL << ZOMBIE_PAIL) | (1ULL << ZOMBIE_TRAFFIC_CONE) | (1ULL << ZOMBIE_FOOTBALL) | (1ULL << ZOMBIE_POLEVAULTER) | (1ULL << ZOMBIE_JACK_IN_THE_BOX),
	/* [34] GAMEMODE_LIMBO_ZEN_GARDEN  (v1 43) */ kZombieMaskDefault,
	/* [35] GAMEMODE_INTRO  (v1 71) */ kZombieMaskDefault,
	/* [36] GAMEMODE_PUZZLE_I_ZOMBIE_1  (v1 61) */ kZombieMaskDefault,
	/* [37] GAMEMODE_PUZZLE_I_ZOMBIE_2  (v1 62) */ kZombieMaskDefault,
	/* [38] GAMEMODE_PUZZLE_I_ZOMBIE_3  (v1 63) */ kZombieMaskDefault,
	/* [39] GAMEMODE_PUZZLE_I_ZOMBIE_4  (v1 64) */ kZombieMaskDefault,
	/* [40] GAMEMODE_PUZZLE_I_ZOMBIE_5  (v1 65) */ kZombieMaskDefault,
	/* [41] GAMEMODE_PUZZLE_I_ZOMBIE_6  (v1 66) */ kZombieMaskDefault,
	/* [42] GAMEMODE_PUZZLE_I_ZOMBIE_7  (v1 67) */ kZombieMaskDefault,
	/* [43] GAMEMODE_PUZZLE_I_ZOMBIE_8  (v1 68) */ kZombieMaskDefault,
	/* [44] GAMEMODE_PUZZLE_I_ZOMBIE_9  (v1 69) */ kZombieMaskDefault,
	/* [45] GAMEMODE_PUZZLE_I_ZOMBIE_ENDLESS  (v1 70) */ kZombieMaskDefault,
	/* [46] GAMEMODE_SCARY_POTTER_1  (v1 51) */ kZombieMaskDefault,
	/* [47] GAMEMODE_SCARY_POTTER_2  (v1 52) */ kZombieMaskDefault,
	/* [48] GAMEMODE_SCARY_POTTER_3  (v1 53) */ kZombieMaskDefault,
	/* [49] GAMEMODE_SCARY_POTTER_4  (v1 54) */ kZombieMaskDefault,
	/* [50] GAMEMODE_SCARY_POTTER_5  (v1 55) */ kZombieMaskDefault,
	/* [51] GAMEMODE_SCARY_POTTER_6  (v1 56) */ kZombieMaskDefault,
	/* [52] GAMEMODE_SCARY_POTTER_7  (v1 57) */ kZombieMaskDefault,
	/* [53] GAMEMODE_SCARY_POTTER_8  (v1 58) */ kZombieMaskDefault,
	/* [54] GAMEMODE_SCARY_POTTER_9  (v1 59) */ kZombieMaskDefault,
	/* [55] GAMEMODE_SCARY_POTTER_ENDLESS  (v1 60) */ kZombieMaskDefault,
	/* [56] GAMEMODE_SURVIVAL_ENDLESS_STAGE_1  (v1 11) */ kZombieMaskDefault,
	/* [57] GAMEMODE_SURVIVAL_ENDLESS_STAGE_2  (v1 12) */ kZombieMaskDefault,
	/* [58] GAMEMODE_SURVIVAL_ENDLESS_STAGE_3  (v1 13) */ kZombieMaskDefault,
	/* [59] GAMEMODE_SURVIVAL_ENDLESS_STAGE_4  (v1 14) */ kZombieMaskDefault,
	/* [60] GAMEMODE_SURVIVAL_ENDLESS_STAGE_5  (v1 15) */ kZombieMaskDefault,
	/* [61] GAMEMODE_SURVIVAL_HARD_STAGE_1  (v1 6) */ kZombieMaskDefault,
	/* [62] GAMEMODE_SURVIVAL_HARD_STAGE_2  (v1 7) */ kZombieMaskDefault,
	/* [63] GAMEMODE_SURVIVAL_HARD_STAGE_3  (v1 8) */ kZombieMaskDefault,
	/* [64] GAMEMODE_SURVIVAL_HARD_STAGE_4  (v1 9) */ kZombieMaskDefault,
	/* [65] GAMEMODE_SURVIVAL_HARD_STAGE_5  (v1 10) */ kZombieMaskDefault,
	/* [66] GAMEMODE_SURVIVAL_NORMAL_STAGE_1  (v1 1) */ kZombieMaskDefault,
	/* [67] GAMEMODE_SURVIVAL_NORMAL_STAGE_2  (v1 2) */ kZombieMaskDefault,
	/* [68] GAMEMODE_SURVIVAL_NORMAL_STAGE_3  (v1 3) */ kZombieMaskDefault,
	/* [69] GAMEMODE_SURVIVAL_NORMAL_STAGE_4  (v1 4) */ kZombieMaskDefault,
	/* [70] GAMEMODE_SURVIVAL_NORMAL_STAGE_5  (v1 5) */ kZombieMaskDefault,
	/* [71] GAMEMODE_TREE_OF_WISDOM  (v1 50) */ kZombieMaskDefault,
	/* [72] GAMEMODE_CUSTOM_LEVEL（哨兵；策略层覆写）*/ kZombieMaskDefault,
};
static_assert(sizeof(kModeZombieMask) / sizeof(kModeZombieMask[0]) == (int)GameMode::NUM_GAME_MODES,
	"模式→僵尸掩码表槽位须与 GameMode 枚举尾同步");

// 位掩码展开到 mZombieAllowed（仅置 true，不触碰其余槽位，与原逐句赋值等价）
void ApplyZombieMask(bool* theList, uint64_t theMask)
{
	for (int aType = 0; aType < NUM_ZOMBIE_TYPES; aType++)
	{
		if (theMask & (1ULL << aType))
		{
			theList[aType] = true;
		}
	}
}
}  // namespace

//0x425840
void Challenge::InitZombieWaves()
{
	GameMode aGameMode = Lawn::gameMode;
	bool* aList = mBoard->mZombieAllowed;
	if (Lawn::IsSurvivalMode())
	{
		if (mSurvivalStage == 0)
		{
			if (Lawn::IsSurvivalNormal(Lawn::gameMode))
			{
				aList[ZOMBIE_NORMAL] = true;
				aList[ZOMBIE_TRAFFIC_CONE] = true;
			}
			else
			{
				aList[ZOMBIE_NORMAL] = true;
				aList[ZOMBIE_TRAFFIC_CONE] = true;
				aList[ZOMBIE_PAIL] = true;
			}
		}
		else InitZombieWavesSurvival();
	}
	else if (Lawn::IsAdventureMode())
	{
		// 冒险模式：关卡重定向链（表外特例；45/25/15/5/40 级各至多命中一个，次序无冲突）；
		// 重定向模式直接复用对应模式槽的掩码，未重定向关卡 = 默认组
		if (Lawn::IsBungeeBlitzLevel())
			ApplyZombieMask(aList, kModeZombieMask[GAMEMODE_LIMBO_BUNGEE_BLITZ]);
		else if (Lawn::IsLittleTroubleLevel())
			ApplyZombieMask(aList, kModeZombieMask[GAMEMODE_MINIGAME_LITTLE_TROUBLE]);
		else if (Lawn::IsWhackAZombieLevel())
			ApplyZombieMask(aList, kModeZombieMask[GAMEMODE_MINIGAME_WHACK_A_ZOMBIE]);
		else if (Lawn::IsWallnutBowlingLevel())
			ApplyZombieMask(aList, kModeZombieMask[GAMEMODE_MINIGAME_WALLNUT_BOWLING]);
		else if (Lawn::IsStormyNightLevel())
			ApplyZombieMask(aList, kModeZombieMask[GAMEMODE_LIMBO_STORMY_NIGHT]);
		else
			ApplyZombieMask(aList, kZombieMaskDefault);
	}
	else
	{
		// B 形态 -> 位掩码表（上方 kModeZombieMask，GameMode 直下标；未列模式 = 默认组）
		ApplyZombieMask(aList, kModeZombieMask[aGameMode]);
	}

	if (Lawn::CanSpawnYetis() && !Lawn::IsWhackAZombieLevel() && !Lawn::IsLittleTroubleLevel())
		aList[ZOMBIE_YETI] = true;
}

//0x425DA0
void Challenge::WhackAZombiePlaceGraves(int theGraveCount, std::int64_t birthNs)
{
	int aPickCount = 0;
	TodWeightedGridArray aPicks[36];

	for (int aCol = 3; aCol < MAX_GRID_SIZE_X; aCol++)
	{
		for (int aRow = 0; aRow < MAX_GRID_SIZE_Y; aRow++)
		{
			if (!mBoard->CanAddGraveStoneAt(aCol, aRow))
				continue;

			TodWeightedGridArray* aPick = &aPicks[aPickCount++];
			aPick->mWeight = mBoard->GetTopPlantAt(aCol, aRow, TOPPLANT_ANY) ? 1 : 100000;
			aPick->mX = aCol;
			aPick->mY = aRow;
		}
	}

	if (theGraveCount > aPickCount)
		theGraveCount = aPickCount;

	if (aPickCount == 0 || theGraveCount <= 0)
		return;

	for (int i = 0; i < theGraveCount; i++)
	{
		TodWeightedGridArray* aPick = TodPickFromWeightedGridArray(aPicks, aPickCount);
		mBoard->ClearPlantsForGrave(aPick->mX, aPick->mY);
		mBoard->AddAGraveStone(aPick->mX, aPick->mY, birthNs);
		aPick->mWeight = 0;
	}
}

//0x425FF0
void Challenge::WhackAZombieSpawning()
{
	TOD_ASSERT(Lawn::IsWhackAZombieLevel());
	TOD_ASSERT(mBoard->mCurrentWave >= 0 && mBoard->mCurrentWave <= mBoard->mNumWaves);

	const auto now = static_cast<long long>(mBoard->mLevelTimeNs);
	const auto previous = now - static_cast<long long>(Sexy::gUpdateIntervalNs);
	if (mBoard->mCurrentWave == mBoard->mNumWaves && now >= mBoard->mNextZombieWaveTimeNs)
		return;

	const auto graveNs = mBoard->mNextZombieWaveTimeNs - 1'000'000'000LL;
	if (mBoard->mCurrentWave > 0 && Sexy::CrossedTimeNs(previous, now, graveNs))
	{
		int aNumGraves = 5 - mBoard->GetGraveStonesCount();
		WhackAZombiePlaceGraves(std::max(1, aNumGraves), graveNs);
	}
	if (now >= mBoard->mNextZombieWaveTimeNs - 50'000'000LL &&
		previous < mBoard->mNextZombieWaveTimeNs - 50'000'000LL)
	{
		mBoard->NextWaveComing();
	}
	const bool newWave = now >= mBoard->mNextZombieWaveTimeNs;
	if (!newWave && mBoard->mNextZombieWaveTimeNs - now < 3'000'000'000LL)
		return;

	mStateTimeNs = Sexy::Deadline::Add(mStateTimeNs, Sexy::gUpdateIntervalNs);
	if (newWave)
	{
		const auto waveNs = mBoard->mNextZombieWaveTimeNs >= previous ? mBoard->mNextZombieWaveTimeNs : now;
		mBoard->mZombieWaveCountdownDurationNs = 20'000'000'000LL;
		mBoard->mNextZombieWaveTimeNs = waveNs + mBoard->mZombieWaveCountdownDurationNs;
		mBoard->mCurrentWave++;
		// Retail consumes the first of 1/300 ticks on the wave boundary itself.
		const auto waveStateNs = mStateTimeNs - (now - waveNs);
		mChallengeStateCounter.mEndNs = waveStateNs;
		if (mBoard->mCurrentWave == mBoard->mNumWaves)
			mChallengeStateCounter.Arm(waveStateNs, 299);
	}
	if ((newWave && mBoard->mCurrentWave < mBoard->mNumWaves) || mChallengeStateCounter.Crossed(mStateTimeNs))
	{
		const auto dueNs = mChallengeStateCounter.mEndNs;
		const auto spawnNs = now - (mStateTimeNs - dueNs);
		// 根据当前波数计算当前处于的阶段
		int aPhase = ClampInt((mBoard->mCurrentWave - 1) * 6 / 12, 0, 5);
		// 在不同阶段下出现路障、铁桶僵尸及出现二、三只僵尸的权重
        static constexpr int aDoubleChance[6] = { 0, 30, 10, 10, 15, 18 };
		static constexpr int aTripleChance[6] = { 0, 0, 0, 0, 10, 13 };
		static constexpr int aPailChance[6] = { 0, 0, 0, 10, 15, 15 };
		static constexpr int aConeChance[6] = { 0, 0, 30, 30, 30, 30 };
		// 默认的僵尸数量为 1 只
		int aZombieCount = 1;
		// 默认的僵尸类型为普通僵尸
		ZombieType aZombieType = ZOMBIE_NORMAL;
		// 分别取僵尸类型及僵尸数量的随机值
		int aNumHit = Rand(100);
		int aTypeHit = Rand(100);
		// 判断是否为最后一波
		int aIsFinalWave = mBoard->mCurrentWave == mBoard->mNumWaves;

		// 确定僵尸数量
		if (aIsFinalWave)
		{
			aZombieCount = 20;
		}
		else if (aNumHit < aTripleChance[aPhase])
		{
			aZombieCount = 3;
		}
		else if (aNumHit < aTripleChance[aPhase] + aDoubleChance[aPhase])
		{
			aZombieCount = 2;
		}

		// 确定僵尸类型
		if (aTypeHit < aPailChance[aPhase] && aZombieCount < 3)
		{
			aZombieType = ZOMBIE_PAIL;
		}
		else if (aTypeHit < aPailChance[aPhase] + aConeChance[aPhase])
		{
			aZombieType = ZOMBIE_TRAFFIC_CONE;
		}

		TodWeightedArray aGridPicks[MAX_GRAVE_STONES];
		int aGridPicksCount = 0;

		GridItem* aGridItem = nullptr;
		for (unsigned gridSlot = 0; gridSlot < BoardState::gridItems.AllocationEnd(); ++gridSlot)
		{
			if (!BoardState::gridItems.IsAllocated(gridSlot))
				continue;
			aGridItem = &BoardState::gridItems[gridSlot];
			if (aGridItem->mGridItemType == GRIDITEM_GRAVESTONE)
			{
				Plant* aPlant = mBoard->GetTopPlantAt(aGridItem->mGridX, aGridItem->mGridY, TOPPLANT_ONLY_NORMAL_POSITION);
				if (aPlant == nullptr || aPlant->mSeedType != SEED_GRAVEBUSTER)
				{
					aGridPicks[aGridPicksCount].mItem = (intptr_t)aGridItem;
					aGridPicks[aGridPicksCount].mWeight = 1;
					aGridPicksCount++;
				}
			}
		}
		float aMaxSpeed = TodAnimateCurve(1, 12, mBoard->mCurrentWave, 1, 3, Curves::EaseIn);
		if (aZombieCount > aGridPicksCount)
		{
			aZombieCount = aGridPicksCount;
		}

		for (int i = 0; i < aZombieCount; i++)
		{
			TodWeightedArray* aGrid = TodPickArrayItemFromWeightedArray(aGridPicks, aGridPicksCount);
			GridItem* aGraveStone = (GridItem*)aGrid->mItem;
			aGrid->mWeight = 0;

			if (aIsFinalWave)
			{
				aZombieType = Rand(2) == 0 ? ZOMBIE_TRAFFIC_CONE : ZOMBIE_PAIL;
				aMaxSpeed = 2;
			}

			Zombie* aZombie = mBoard->AddZombie(aZombieType, mBoard->mCurrentWave, spawnNs);
			if (aZombie == nullptr)
				break;

			aZombie->RiseFromGrave(spawnNs, Effects::animations->mVisualTimeNs, spawnNs, aGraveStone->mGridX, aGraveStone->mGridY);
			aZombie->mPhaseCounter.Arm(aZombie->ImmobilizedUntil(spawnNs), 50);
			aZombie->mVelX = RandRangeFloat(0.5f, aMaxSpeed);
			aZombie->UpdateAnimSpeed(spawnNs);
		}

		int aStateCounterMin = TodAnimateCurve(1, 12, mBoard->mCurrentWave, 100, 30, Curves::Linear);
		int aStateCounterMax = TodAnimateCurve(1, 12, mBoard->mCurrentWave, 200, 60, Curves::Linear);
		mChallengeStateCounter.Arm(dueNs, RandRangeInt(aStateCounterMin, aStateCounterMax));
		if (aIsFinalWave)
		{
			mBoard->mNextZombieWaveTimeNs = static_cast<long long>(mBoard->mLevelTimeNs) + 0LL;
			mChallengeStateCounter.Arm(mStateTimeNs, 0);
		}
	}
}

//0x426580
ZombieSpawningUpdateResult Challenge::UpdateZombieSpawning()
{
	if (Lawn::IsWhackAZombieLevel())
	{
		WhackAZombieSpawning();
		return ZombieSpawningUpdateResult::HANDLED_BY_CHALLENGE;
	}

	if (Lawn::IsFinalBossLevel() ||
		Lawn::gameMode == GAMEMODE_LIMBO_ICE ||
		Lawn::gameMode == GAMEMODE_LIMBO_ZEN_GARDEN ||
		Lawn::gameMode == GAMEMODE_TREE_OF_WISDOM ||
		Lawn::gameMode == GAMEMODE_MINIGAME_ZOMBIQUARIUM ||
		Lawn::IsIZombieLevel() ||
		Lawn::IsSquirrelLevel() ||
		Lawn::IsScaryPotterLevel() ||
		(Lawn::gameMode == GAMEMODE_MINIGAME_LAST_STAND && mChallengeState != STATECHALLENGE_LAST_STAND_ONSLAUGHT))
	{
		return ZombieSpawningUpdateResult::HANDLED_BY_CHALLENGE;
	}

	return ZombieSpawningUpdateResult::USE_BOARD_WAVE_SCHEDULER;
}

//0x426620
void Challenge::GraveDangerSpawnGraveAt(int theGridX, int theGridY, std::int64_t birthNs)
{
	mBoard->ClearPlantsForGrave(theGridX, theGridY);
	mBoard->mEnableGraveStones = true;
	if (birthNs < 0)
		birthNs = static_cast<std::int64_t>(mBoard->mLevelTimeNs);
	GridItem* aGraveStone = mBoard->AddAGraveStone(theGridX, theGridY, birthNs);
	if (aGraveStone)
	{
		aGraveStone->AddGraveStoneParticles(*mBoard, birthNs);
	}
}

//0x4266C0
void Challenge::GraveDangerSpawnRandomGrave(std::int64_t birthNs)
{
	int aPickCount = 0;
	TodWeightedGridArray aPicks[30];

	for (int aCol = 4; aCol < MAX_GRID_SIZE_X; aCol++)
	{
		for (int aRow = 0; aRow < MAX_GRID_SIZE_Y; aRow++)
		{
			if (mBoard->CanAddGraveStoneAt(aCol, aRow))
			{
				aPicks[aPickCount].mWeight = mBoard->GetTopPlantAt(aCol, aRow, TOPPLANT_ANY) ? 1 : 100000;
				aPicks[aPickCount].mX = aCol;
				aPicks[aPickCount].mY = aRow;
				aPickCount++;
			}
		}
	}

	if (aPickCount)
	{
		TodWeightedGridArray* aPick = TodPickFromWeightedGridArray(aPicks, aPickCount);
		GraveDangerSpawnGraveAt(aPick->mX, aPick->mY, birthNs);
	}
}

//0x426850
void Challenge::SpawnZombieWave(std::int64_t spawnNs)
{
	if (Lawn::IsContinuousChallenge() && mBoard->mCurrentWave == mBoard->mNumWaves)
	{
		mBoard->mCurrentWave = mBoard->mNumWaves - 1;
		for (int i = 0; i < MAX_ZOMBIES_IN_WAVE; i++)
		{
			ZombieType aWaveZombie = mBoard->mZombiesInWave[mBoard->mCurrentWave][i];
			if (aWaveZombie == ZOMBIE_INVALID)
			{
				break;
			}
			if (aWaveZombie == ZOMBIE_FLAG)
			{
				mBoard->mZombiesInWave[mBoard->mCurrentWave][i] = ZOMBIE_NORMAL;
			}
		}
	}

	int aIsFlagWave = mBoard->IsFlagWave(mBoard->mCurrentWave);
	if (Lawn::gameMode == GAMEMODE_LIMBO_GRAVE_DANGER && mBoard->mCurrentWave != mBoard->mNumWaves - 1)
	{
		if (aIsFlagWave)
		{
			mBoard->SpawnZombiesFromGraves(spawnNs);
		}
		else if (mBoard->mCurrentWave > 5)
		{
			GraveDangerSpawnRandomGrave(spawnNs);
		}
	}
	if (Lawn::IsSurvivalMode() && mBoard->mBackground == BACKGROUND_2_NIGHT && mBoard->mCurrentWave == mBoard->mNumWaves - 1)
	{
		int aNumGraves = mBoard->GetGraveStonesCount();
		const int aGraveLimit = Lawn::IsSurvivalNormal(Lawn::gameMode) ? 8 : 12;
		if (aNumGraves < aGraveLimit)
		{
			GraveDangerSpawnRandomGrave(spawnNs);
		}
	}
	if (Lawn::IsBungeeBlitzLevel() && aIsFlagWave)
	{
		mBoard->DisplayAdvice(gStr.ADVICE_BUNGEES_INCOMING, MESSAGE_STYLE_HINT_FAST, ADVICE_NONE);
	}
}

//0x426A20
void Challenge::DrawStormFlash(Graphics* g, std::int64_t theTimeNs, int theMaxAmount)
{
	MTRand aDrawRand = MTRand(static_cast<unsigned long>(mBoard->mLevelTimeNs / 60'000'000));
	int aDarkness = TodAnimateCurveNs(1'500'000'000, 0, theTimeNs, 255 - theMaxAmount, 255, Curves::Linear) + aDrawRand.NextNoAssert((unsigned int)64) - 32;
	// 设置暴风雨阴暗的颜色
	g->mColor = Color(0, 0, 0, ClampInt(aDarkness, 0, 255));
	// 绘制暴风雨阴暗的主色
	g->FillRect(-1000, -1000, 2800, 2600);

	// 设置闪电亮光的颜色
	g->mColor = Color(255, 255, 255, TodAnimateCurveNs(1'500'000'000, 750'000'000, theTimeNs, theMaxAmount, 0, Curves::Linear));
	// 绘制闪光
	g->FillRect(-1000, -1000, 2800, 2600);
}

//0x426B20
void Challenge::DrawWeather(Graphics* g)
{
	if (Lawn::IsStormyNightLevel() || Lawn::gameMode == GAMEMODE_MINIGAME_RAINING_SEEDS)
		DrawRain(g);

	if (Lawn::IsStormyNightLevel())
		DrawStormNight(g);
}

//0x426B90
void Challenge::DrawRain(Graphics* g)
{
	if (mBoard->mCutScene->IsBeforePreloading())
		return;

	// 1073 00429640: positive board X includes one extra tile to the left.
	const int aBoardOffsetX = (mBoard->mX > 0 ? mBoard->mX + 100 : mBoard->mX) / 100 * -100;
	// 1073 按有符号 int 取模（反汇编 00429640: `*(int*)(...) % 0xa1`），负计数器的
	// 负分数经曲线钳制回起点。曾改 uint 读取取"模恒非负"——0x80000000 起的计数器
	// 无符号取模为正、雨纹相位整体偏移全屏不符 1073（PortableRainCoffeeSmoke
	// 对拍参照实证）。直接在 ns 中保留同一有符号回卷区间，不先舍入到 tick。
	const auto aUnsignedTimeNs = mBoard->mEffectTimeNs;
	const auto aTimeNs = static_cast<std::int64_t>(aUnsignedTimeNs) -
		(aUnsignedTimeNs >= (std::uint64_t(1) << 31) * 10'000'000
			? (std::int64_t(1) << 32) * 10'000'000 : 0);
	int aTimeOffsetXEst = TodAnimateCurveNs(0, 1'000'000'000, aTimeNs % 1'000'000'000, 0, -100, Curves::Linear);
	int aTimeOffsetYEst = TodAnimateCurveNs(0, 200'000'000, aTimeNs % 200'000'000, -100, 0, Curves::Linear);

	// 绘制远景的雨
	for (int aHorCnt = 0; aHorCnt < 9; aHorCnt++)
	{
		for (int aVerCnt = 0; aVerCnt < 7; aVerCnt++)
		{
			int aImageX = aTimeOffsetXEst + 100 * aHorCnt + aBoardOffsetX;
			int aImageY = aTimeOffsetYEst + 100 * aVerCnt;
			g->DrawImage(Sexy::IMAGE_RAIN, aImageX, aImageY);
		}
	}

	float aTimeOffsetXCls = TodAnimateCurveNs(0, 1'610'000'000, aTimeNs % 1'610'000'000, 0, -100, Curves::Linear);
	float aTimeOffsetYCls = TodAnimateCurveNs(0, 330'000'000, aTimeNs % 330'000'000, -100, 0, Curves::Linear);
	// 绘制近景的雨
	for (int aHorCnt = 0; aHorCnt < 9; aHorCnt++)
	{
		for (int aVerCnt = 0; aVerCnt < 7; aVerCnt++)
		{
			float aRainScaleCls = 1.5f;
			float aImageClsX = (aHorCnt * 100 + aTimeOffsetXCls) * aRainScaleCls + aBoardOffsetX;
			float aImageClsY = (aVerCnt * 100 + aTimeOffsetYCls) * aRainScaleCls;
			TodDrawImageScaledF(g, Sexy::IMAGE_RAIN, aImageClsX, aImageClsY, aRainScaleCls, aRainScaleCls);
		}
	}
}

//0x426E90
void Challenge::DrawStormNight(Graphics* g)
{
	if (mChallengeState == STATECHALLENGE_STORM_FLASH_1 && mChallengeStateCounter.Remaining(mStateTimeNs) < Sexy::TicksToNs(300))
	{
		if (mChallengeStateCounter.Remaining(mStateTimeNs) > Sexy::TicksToNs(STORM_FLASH_TIME))
		{
			DrawStormFlash(g, mChallengeStateCounter.Remaining(mStateTimeNs) - std::int64_t(STORM_FLASH_TIME) * 10'000'000, 255);
		}
		else
		{
			DrawStormFlash(g, mChallengeStateCounter.Remaining(mStateTimeNs), 92);
		}
	}
	else if (mChallengeState == STATECHALLENGE_STORM_FLASH_2 && mChallengeStateCounter.Remaining(mStateTimeNs) < Sexy::TicksToNs(300))
	{
		DrawStormFlash(g, mChallengeStateCounter.Remaining(mStateTimeNs) / 2, 255);
	}
	else if (mChallengeState == STATECHALLENGE_STORM_FLASH_3 && mChallengeStateCounter.Remaining(mStateTimeNs) < Sexy::TicksToNs(150))
	{
		DrawStormFlash(g, mChallengeStateCounter.Remaining(mStateTimeNs), 255);
	}
	else
	{
		g->mColor = Color::Black;
		g->FillRect(-1000, -1000, BOARD_WIDTH + 2000, BOARD_HEIGHT + 2000);
	}

	mBoard->DrawUIBottom(g);
	mBoard->DrawTopRightUI(g);
}

//0x426F60
void Challenge::PlayBossEnter()
{
	// 1073 零售版实测（tools/dis1073.py @0x429a10，GOTY 地址系）：直呼
	// DataArrayAlloc + ZombieInitialize(0, ZOMBIE_BOSS, !Rand(5), null, 0)
	// ——僵王行号是字面量 0，不经 AddZombie/PickRowForNewZombie 随机挑选
	// （现代树此前误走随机行=移植偏离，2026-10-04 用户以原版行为纠正）。
	// AddZombieInRow(BOSS, 0, 0) 等价收编：池满守卫/变体骰与零售逐字一致。
	mBoard->AddZombieInRow(ZombieType::ZOMBIE_BOSS, 0, 0);
}

//0x426FC0
void Challenge::PortalStart()
{
	mChallengeStateCounter.Arm(mStateTimeNs, 9000);
	GridItem* aPortal;

	aPortal = mBoard->AddGridItem(GRIDITEM_PORTAL_SQUARE, 2, 0);
	aPortal->OpenPortal(*mBoard);

	aPortal = mBoard->AddGridItem(GRIDITEM_PORTAL_SQUARE, 9, 1);
	aPortal->OpenPortal(*mBoard);

	aPortal = mBoard->AddGridItem(GRIDITEM_PORTAL_CIRCLE, 9, 3);
	aPortal->OpenPortal(*mBoard);

	aPortal = mBoard->AddGridItem(GRIDITEM_PORTAL_CIRCLE, 2, 4);
	aPortal->OpenPortal(*mBoard);

	mBoard->mNextZombieWaveTimeNs = static_cast<long long>(mBoard->mLevelTimeNs) + 2'000'000'000LL;
	mBoard->mZombieWaveCountdownDurationNs = mBoard->mNextZombieWaveTimeNs - static_cast<long long>(mBoard->mLevelTimeNs);
	mConveyorBeltCounter.Arm(mBeltTimeNs, 200);
}

namespace
{
void TeleportZombie(Zombie& zombie, const GridItem& exit, int center)
{
	int offset = center - zombie.mX;
	if (zombie.IsWalkingBackwards())
		offset -= 60;
	zombie.mX = exit.mGridX * 80 - offset;
	zombie.mRootBindingGeneration = 0;
	zombie.SetRow(exit.mGridY);
	zombie.mY = zombie.GetPosYBasedOnRow(exit.mGridY);
	// Zamboni uses X's slot for its tire-speed ramp, not position.
	if (zombie.mZombieType != ZOMBIE_ZAMBONI)
		zombie.mVelocityX.bound = false;
	zombie.mVelocityY.bound = false;
	zombie.mLastPortalX = exit.mGridX;
}

GridItem* NextPortal(Board& board, unsigned cells, int row, int lastColumn, int& previous)
{
	GridItem* entrance = nullptr;
	int next = GRID_ITEM_POOL_CAPACITY;
	for (; cells; cells &= cells - 1)
	{
		const int x = std::countr_zero(cells);
		if (x == lastColumn)
			continue;
		if (auto* gate = board.OpenPortalAt(x, row, previous))
		{
			const int slot = BoardState::gridItems.IndexOf(gate);
			if (slot < next)
			{
				entrance = gate;
				next = slot;
			}
		}
	}
	previous = next;
	return entrance;
}

void UpdatePortalTravelers(Challenge& challenge)
{
	Board& board = *challenge.mBoard;
	// A mower updates and attacks immediately on arrival. Preserve gate order
	// so it sees zombies that have already crossed, but not later arrivals.
	LawnMower* mower = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::lawnMowers.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::lawnMowers.IsAllocated(poolSlot))
			continue;
		mower = &BoardState::lawnMowers[poolSlot];
		if (mower->mMowerState != MOWER_TRIGGERED)
			continue;
		GridItem* gate = nullptr;
		for (unsigned gridSlot = 0; gridSlot < BoardState::gridItems.AllocationEnd(); ++gridSlot)
		{
			if (!BoardState::gridItems.IsAllocated(gridSlot))
				continue;
			gate = &BoardState::gridItems[gridSlot];
			if (gate->IsOpenPortal())
				challenge.UpdatePortal(gate);
		}
		return;
	}

	Zombie* zombie = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::zombies.IsAllocated(poolSlot))
			continue;
		zombie = &BoardState::zombies[poolSlot];
		if (board.IsZombieDeadAt(poolSlot)) continue;
		int previous = -1;
		while (const unsigned occupied = board.OccupiedGridItemColumns(zombie->mRow))
		{
			const auto rect = zombie->GetHorizontalZombieRect();
			const int center = rect.mX + rect.mWidth / 2;
			// |center - (80 * col + 25)| <= 45. Adjacent gates overlap by 10 px.
			const unsigned offset = static_cast<unsigned>(center) + 20u;
			if (offset > GRID_ITEM_COLUMNS * 80 + 10)
				break;
			const int col = offset / 80;
			unsigned cells = 1u << col;
			if (col && offset % 80 <= 10)
				cells |= 1u << (col - 1);
			cells &= occupied;
			if (!cells)
				break;

			// A reversed zombie can land in another gate. Only later slots
			// can act again this tick, even after changing rows.
			auto* entrance = NextPortal(board, cells, zombie->mRow, zombie->mLastPortalX, previous);
			if (!entrance)
				break;
			if (auto* exit = challenge.GetOtherPortal(entrance))
				TeleportZombie(*zombie, *exit, center);
		}
	}
}
}

//0x4270A0
void Challenge::UpdatePortal(GridItem* thePortal)
{
	GridItem* anOtherPortal = GetOtherPortal(thePortal);
	if (anOtherPortal == nullptr)
		return;

	const int portalX = thePortal->mGridX * 80 + 25;
	Zombie* zombie = nullptr;
	for (ZombieRowCursor cursor; mBoard->IterateZombiesInRow(thePortal->mGridY, cursor, zombie); )
	{
		TOD_ASSERT(cursor.nextSlot && &BoardState::zombies[cursor.nextSlot - 1] == zombie);
		if (mBoard->IsZombieDeadAt(cursor.nextSlot - 1) || zombie->mRow != thePortal->mGridY || zombie->mLastPortalX == thePortal->mGridX)
			continue;
		const auto rect = zombie->GetHorizontalZombieRect();
		const int center = rect.mX + rect.mWidth / 2;
		if (abs(center - portalX) <= 45)
			TeleportZombie(*zombie, *anOtherPortal, center);
	}

	LawnMower* aLawnMower = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::lawnMowers.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::lawnMowers.IsAllocated(poolSlot))
			continue;
		aLawnMower = &BoardState::lawnMowers[poolSlot];
		if (aLawnMower->mMowerState == MOWER_TRIGGERED && aLawnMower->mRow == thePortal->mGridY && aLawnMower->mLastPortalX != thePortal->mGridX)
		{
			int aMowerX = aLawnMower->mPosX + 45;
			int aPortalX = thePortal->mGridX * 80 + 25;
			if (abs(aMowerX - aPortalX) <= 20)
			{
				aLawnMower->mPosX = anOtherPortal->mGridX * 80 + 25;
				aLawnMower->mRow = anOtherPortal->mGridY;
				aLawnMower->mPosY = (anOtherPortal->mGridY - thePortal->mGridY) * 100;
				aLawnMower->mLastPortalX = anOtherPortal->mGridX;
				if (aLawnMower->Update()) mBoard->FreeLawnMower(poolSlot);
			}
		}
	}
}

//0x4273C0
GridItem* Challenge::GetOtherPortal(GridItem* thePortal)
{
	if (auto* partner = mBoard->GridItemAtSlot(thePortal->mPartnerPortalID); partner && partner != thePortal &&
		partner->mGridItemType == thePortal->mGridItemType)
		return partner;

	// A closing gate remains eligible until it dies. During relocation the
	// first other live slot wins, so the reverse pairing can be different.
	GridItem* gate = nullptr;
	for (unsigned gridSlot = 0; gridSlot < BoardState::gridItems.AllocationEnd(); ++gridSlot)
	{
		if (!BoardState::gridItems.IsAllocated(gridSlot))
			continue;
		gate = &BoardState::gridItems[gridSlot];
		if (gate != thePortal && gate->mGridItemType == thePortal->mGridItemType)
		{
			thePortal->mPartnerPortalID = static_cast<std::uint16_t>(gridSlot);
			return gate;
		}
	}
	return nullptr;
}

//0x427410
GridItem* Challenge::GetPortalAt(int theGridX, int theGridY)
{
    return mBoard->OpenPortalAt(theGridX, theGridY);
}

//0x427470
void Challenge::MoveAPortal(std::int64_t birthNs)
{
	TodWeightedArray aPickArray[MAX_PORTALS];
	int aNumpicks = 0;

	GridItem* aGridItem = nullptr;
	for (unsigned gridSlot = 0; gridSlot < BoardState::gridItems.AllocationEnd(); ++gridSlot)
	{
		if (!BoardState::gridItems.IsAllocated(gridSlot))
			continue;
		aGridItem = &BoardState::gridItems[gridSlot];
		if (aGridItem->IsOpenPortal())
		{
			TOD_ASSERT(aNumpicks < MAX_PORTALS);
			aPickArray[aNumpicks].mWeight = 1;
			aPickArray[aNumpicks].mItem = (intptr_t)aGridItem;
			aNumpicks++;
		}
	}

	TOD_ASSERT(aNumpicks);
	GridItem* aPortal = (GridItem*)TodPickFromWeightedArray(aPickArray, aNumpicks);
	GridItem* aOtherPortal = GetOtherPortal(aPortal);
	TOD_ASSERT(aOtherPortal);

	TodWeightedGridArray aGridArray[MAX_PICK_GRID_SIZE];
	int aGridArrayCount = 0;
	for (int aGridX = 0; aGridX < 10; aGridX++)
	{
		for (int aGridY = 0; aGridY < 5; aGridY++)
		{
			// 1073 0x429FC5/0x429FCE: exclude the partner's row and the
			// relocating portal's old row; all columns 0..9 remain eligible.
			if (GetPortalAt(aGridX, aGridY) == nullptr &&
				aOtherPortal->mGridY != aGridY && aPortal->mGridY != aGridY)
			{
				TOD_ASSERT(aGridArrayCount < MAX_PICK_GRID_SIZE);
				aGridArray[aGridArrayCount].mX = aGridX;
				aGridArray[aGridArrayCount].mY = aGridY;
				aGridArray[aGridArrayCount].mWeight = 1;
				aGridArrayCount++;
			}
		}
	}

	TodWeightedGridArray* aGrid = TodPickFromWeightedGridArray(aGridArray, aGridArrayCount);
	GridItem* aNewPortal = mBoard->AddGridItem(aPortal->mGridItemType, aGrid->mX, aGrid->mY);
	aNewPortal->OpenPortal(*mBoard, birthNs);
	aPortal->ClosePortal(*mBoard, birthNs);
}

//0x4275E0
void Challenge::UpdatePortalCombat()
{
	UpdatePortalTravelers(*this);

	if (mBoard->HasLevelAwardDropped())
	{
		mBoard->ClearAdvice(ADVICE_PORTAL_RELOCATING);
	}
	else
	{
		mStateTimeNs = Sexy::Deadline::Add(mStateTimeNs, Sexy::gUpdateIntervalNs);
		if (mChallengeStateCounter.Due(mStateTimeNs))
		{
			mBoard->ClearAdvice(ADVICE_PORTAL_RELOCATING);
			const auto dueNs = ScheduledTimeNs(mStateTimeNs, mChallengeStateCounter.mEndNs);
			mChallengeStateCounter.Arm(dueNs, 6000);
			MoveAPortal(static_cast<std::int64_t>(mBoard->mLevelTimeNs) - (mStateTimeNs - dueNs));
		}
		else if (mChallengeStateCounter.Crossed(mStateTimeNs, 500))
		{
			mBoard->DisplayAdviceAgain(gStr.ADVICE_PORTAL_RELOCATING, MESSAGE_STYLE_HINT_FAST, ADVICE_PORTAL_RELOCATING);
		}
	}
}

//0x427800
float Challenge::PortalCombatRowSpawnWeight(int theGridY)
{
	if (GetPortalDistanceToMower(theGridY) < 5)
		return 0.01f;

	GridItem* aGridItem = 0;
	for (unsigned gridSlot = 0; gridSlot < BoardState::gridItems.AllocationEnd(); ++gridSlot)
	{
		if (!BoardState::gridItems.IsAllocated(gridSlot))
			continue;
		aGridItem = &BoardState::gridItems[gridSlot];
		if (aGridItem->IsOpenPortal() && aGridItem->mGridY == theGridY)
			return 1.0f;
	}

	return 0.2f;
}

//0x427870
GridItem* Challenge::GetPortalToLeft(int theGridX, int theGridY)
{
    unsigned cells = mBoard->OccupiedGridItemColumns(theGridY);
    cells &= (1u << std::clamp(theGridX, 0, GRID_ITEM_COLUMNS)) - 1;
    while (cells)
    {
        const int col = std::bit_width(cells) - 1;
        if (auto* portal = GetPortalAt(col, theGridY))
            return portal;
        cells &= ~(1u << col);
    }
    return nullptr;
}

//0x4278E0
int Challenge::GetPortalDistanceToMower(int theGridY)
{
	int aGridX = 10;
	int aGridY = theGridY;
	int aDistance = 0;

	while (aDistance < 40)
	{
		GridItem* aPortal = GetPortalToLeft(aGridX, aGridY);
		if (aPortal == nullptr)
		{
			aDistance += aGridX;
			break;
		}

		GridItem* aOtherPortal = GetOtherPortal(aPortal);
		TOD_ASSERT(aOtherPortal);

		aDistance += aGridX - aPortal->mGridX;
		aGridX = aOtherPortal->mGridX;
		aGridY = aOtherPortal->mGridY;
	}

	return aDistance;
}

//0x427970
GridItem* Challenge::GetPortalToRight(int theGridX, int theGridY)
{
    unsigned cells = mBoard->OccupiedGridItemColumns(theGridY);
    cells &= ~0u << (std::clamp(theGridX, -1, GRID_ITEM_COLUMNS) + 1);
    for (; cells; cells &= cells - 1)
        if (auto* portal = GetPortalAt(std::countr_zero(cells), theGridY))
            return portal;
    return nullptr;
}

// BONUS
GridItem* Challenge::GetPortalLeftRight(int theGridX, int theGridY, int theToLeft)
{
    return theToLeft ? GetPortalToLeft(theGridX, theGridY) : GetPortalToRight(theGridX, theGridY);
}
// BONUS_END

//0x4279E0
int Challenge::CanTargetZombieWithPortals(Plant* thePlant, Zombie* theZombie)
{
	PortalTargetPath path;
	return CanTargetZombieWithPortals(*thePlant, *theZombie, path);
}

bool Challenge::CanTargetZombieWithPortals(const Plant& plant, const Zombie& zombie, PortalTargetPath& path)
{
	for (std::size_t i = 0; i < path.segments.size(); ++i)
	{
		if (i == path.count)
		{
			int col = plant.mPlantCol;
			int row = plant.mRow;
			if (i != 0)
			{
				if (!path.entrance)
					break;
				auto* exit = GetOtherPortal(path.entrance);
				if (!exit)
				{
					path.entrance = nullptr;
					break;
				}
				col = exit->mGridX;
				row = exit->mGridY;
			}

			path.entrance = GetPortalToRight(col, row);
			path.segments[i] = {row, col * 80, path.entrance ? path.entrance->mGridX * 80 : 800};
			++path.count;
		}

		const auto& segment = path.segments[i];
		if (segment.row == zombie.mRow && zombie.mX > segment.left && zombie.mX < segment.right)
			return true;
	}
	return false;
}

namespace
{
// Beghouled 升级卡表（B 形态）：mPacketType 匹配行 → 统一升级流程
// （置已购标记 → 场上基础植物 Die 后按升级卡重种 → 停用卡牌）。
// SHUFFLE/CRATER 为异构按钮动作，表外保留（见调用点分支）。
struct BeghouledUpgradeRow
{
	SeedType mPacketType;         // 升级卡（重种的目标卡）
	BeghouledUpgrade mUpgrade;    // 已购标记槽
	SeedType mBaseSeedType;       // 被替换的基础植物
};
constexpr BeghouledUpgradeRow kBeghouledUpgrades[3] = {
	{ SeedType::SEED_REPEATER,   BeghouledUpgrade::BEGHOULED_UPGRADE_REPEATER,   SeedType::SEED_PEASHOOTER },
	{ SeedType::SEED_FUMESHROOM, BeghouledUpgrade::BEGHOULED_UPGRADE_FUMESHROOM, SeedType::SEED_PUFFSHROOM },
	{ SeedType::SEED_TALLNUT,    BeghouledUpgrade::BEGHOULED_UPGRADE_TALLNUT,    SeedType::SEED_WALLNUT },
};
static_assert(sizeof(kBeghouledUpgrades) / sizeof(kBeghouledUpgrades[0]) == 3,
	"Beghouled 升级卡表须为 3 行（双发/大喷菇/高坚果）");
}  // namespace

//0x427A60
void Challenge::BeghouledPacketClicked(SeedPacket* theSeedPacket)
{
	/*
	SeedType aPacketType = theSeedPacket->mPacketType;
	int aPacketCost = mBoard->GetCurrentPlantCost(aPacketType, SEED_NONE);
	if (!mBoard->CanTakeSunMoney(aPacketCost))
		return;

	int aUpgrade = aPacketType == SEED_REPEATER ? 0 : aPacketType == SEED_FUMESHROOM ? 1 : aPacketType == SEED_TALLNUT ? 2 : -1;
	if (aPacketType == SEED_BEGHOULED_BUTTON_SHUFFLE)
	{
		if (mChallengeState == STATECHALLENGE_BEGHOULED_FALLING || mChallengeState == STATECHALLENGE_BEGHOULED_MOVING)
			return;
		BeghouledShuffle();
	}
	else if (aPacketType == SEED_BEGHOULED_BUTTON_CRATER)
	{
		if (!BeghouledCanClearCrater() || mChallengeState == STATECHALLENGE_BEGHOULED_FALLING || mChallengeState == STATECHALLENGE_BEGHOULED_MOVING)
			return;
		BeghouledClearCrater(1);
		BeghouledStartFalling(STATECHALLENGE_BEGHOULED_FALLING);
	}
	else if (aUpgrade != -1 && !mBeghouledPurcasedUpgrade[aUpgrade])
	{
		mBeghouledPurcasedUpgrade[aUpgrade] = true;
		static constexpr SeedType gUpgradableSeedTypes[3] = { SEED_PEASHOOTER, SEED_PUFFSHROOM, SEED_WALLNUT };
		SeedType aSeedPrimary = gUpgradableSeedTypes[aUpgrade];

		Plant* aPlant = nullptr;
		for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
		{
			if (!BoardState::plants.IsAllocated(poolSlot))
				continue;
			aPlant = &BoardState::plants[poolSlot];
			if (mBoard->IsPlantDeadAt(poolSlot)) continue;
			if (aPlant->mSeedType == aSeedPrimary)
			{
				aPlant->Die(static_cast<std::int64_t>(mBoard->mLevelTimeNs), Effects::animations->mVisualTimeNs, static_cast<std::int64_t>(mBoard->mLevelTimeNs));
				mBoard->AddPlant(aPlant->mPlantCol, aPlant->mRow, aPacketType, SEED_NONE);
			}
		}
		theSeedPacket->SetActivate(false);
	}
	*/

	int aPacketCost = mBoard->GetCurrentPlantCost(theSeedPacket->mPacketType, SEED_NONE);
	if (!mBoard->CanTakeSunMoney(aPacketCost))
		return;

	// B 形态 -> 常量表（上方 kBeghouledUpgrades）：三张升级卡统一流程；
	// 未匹配/已购 = 原链落空（继续走按钮分支或末尾扣阳光）
	const BeghouledUpgradeRow* aUpgradeRow = nullptr;
	for (const BeghouledUpgradeRow& aRow : kBeghouledUpgrades)
	{
		if (theSeedPacket->mPacketType == aRow.mPacketType)
		{
			aUpgradeRow = &aRow;
			break;
		}
	}

	if (aUpgradeRow != nullptr && !mBoard->mChallenge->mBeghouledPurcasedUpgrade[(int)aUpgradeRow->mUpgrade])
	{
		mBoard->mChallenge->mBeghouledPurcasedUpgrade[(int)aUpgradeRow->mUpgrade] = true;

		Plant* aPlant = nullptr;
		for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
		{
			if (!BoardState::plants.IsAllocated(poolSlot))
				continue;
			aPlant = &BoardState::plants[poolSlot];
			if (mBoard->IsPlantDeadAt(poolSlot)) continue;
			if (aPlant->mSeedType == aUpgradeRow->mBaseSeedType)
			{
				aPlant->Die(static_cast<std::int64_t>(mBoard->mLevelTimeNs), Effects::animations->mVisualTimeNs, static_cast<std::int64_t>(mBoard->mLevelTimeNs));
				mBoard->AddPlant(aPlant->mPlantCol, aPlant->mRow, theSeedPacket->mPacketType, SEED_NONE);
			}
		}
		theSeedPacket->SetActivate(false);
	}
	else if (theSeedPacket->mPacketType == SEED_BEGHOULED_BUTTON_SHUFFLE)
	{
		if (mChallengeState == STATECHALLENGE_BEGHOULED_FALLING || mChallengeState == STATECHALLENGE_BEGHOULED_MOVING)
			return;

		BeghouledShuffle();
	}
	else if (theSeedPacket->mPacketType == SEED_BEGHOULED_BUTTON_CRATER)
	{
		if (!BeghouledCanClearCrater() || mChallengeState == STATECHALLENGE_BEGHOULED_FALLING || mChallengeState == STATECHALLENGE_BEGHOULED_MOVING)
			return;

		BeghouledClearCrater(1);
		BeghouledStartFalling(STATECHALLENGE_BEGHOULED_FALLING);
	}

	mBoard->TakeSunMoney(aPacketCost);
}

//0x427C70
void Challenge::BeghouledShuffle()
{
	mBoard->ClearAdvice(ADVICE_NONE);

	Plant* aPlant = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::plants.IsAllocated(poolSlot))
			continue;
		aPlant = &BoardState::plants[poolSlot];
		if (mBoard->IsPlantDeadAt(poolSlot)) continue;
		aPlant->Die(static_cast<std::int64_t>(mBoard->mLevelTimeNs), Effects::animations->mVisualTimeNs, static_cast<std::int64_t>(mBoard->mLevelTimeNs));
	}

	BeghouledStartFalling(STATECHALLENGE_BEGHOULED_FALLING);
}

//0x427D00
int Challenge::BeghouledCanClearCrater()
{
	for (int aRow = 0; aRow < 5; aRow++)
	{
		for (int aCol = 0; aCol < 8; aCol++)
		{
			if (mBeghouledEated[aCol][aRow])
			{
				return true;
			}
		}
	}

	return false;
}

//0x427D30
Zombie* Challenge::ZombiquariumSpawnSnorkle()
{
	Zombie* aZombie = mBoard->AddZombieInRow(ZOMBIE_SNORKEL, 0, 0);
	if (!aZombie) return nullptr;
	{ aZombie->mX = (RandRangeFloat(50, 650)); aZombie->mRootBindingGeneration = 0; }
	aZombie->mY = (RandRangeFloat(100, 400));
	return aZombie;
}

//0x427DD0
void Challenge::ZombiquariumPacketClicked(SeedPacket* theSeedPacket)
{
	int aCost = mBoard->GetCurrentPlantCost(theSeedPacket->mPacketType, SEED_NONE);
	if (mBoard->CanTakeSunMoney(aCost))
	{
		if (theSeedPacket->mPacketType == SEED_ZOMBIQUARIUM_SNORKLE)
		{
			if (mBoard->CountZombiesOnScreen() > 100)
				return;
			Zombie* aZombie = ZombiquariumSpawnSnorkle();
			if (!aZombie) return;

			if (mBoard->mTutorialState == TUTORIAL_ZOMBIQUARIUM_BUY_SNORKEL)
			{
				mBoard->ClearAdvice(ADVICE_ZOMBIQUARIUM_BUY_SNORKEL);
				mBoard->TutorialArrowRemove();
				mBoard->mTutorialState = TUTORIAL_ZOMBIQUARIUM_BOUGHT_SNORKEL;
			}

			Lawn::PlayFoley(FOLEY_ZOMBIESPLASH);
			Effects::AddTodParticle((aZombie->mX) + 60.0f, (aZombie->mY) + 20.0f, BoardDrawPlacement::OnScreen(ScreenDrawPass::LawnTop, 1), PARTICLE_PLANTING_POOL, static_cast<std::int64_t>(mBoard->mLevelTimeNs));
		}
		else if (theSeedPacket->mPacketType == SEED_ZOMBIQUARIUM_TROPHY)
		{
			SpawnLevelAward(2, 0);
			mBoard->ClearAdvice(ADVICE_NONE);
		}

		mBoard->TakeSunMoney(aCost);
	}
}

//0x427F60
void Challenge::ZombiquariumDropBrain(int x, int y)
{
	mBoard->ClearAdvice(ADVICE_ZOMBIQUARIUM_CLICK_TO_FEED);
	GridItem* aBrain = mBoard->AddGridItem(GRIDITEM_BRAIN, 0, 0);
	aBrain->mStateStartTimeNs = static_cast<std::int64_t>(mBoard->mLevelTimeNs);
	aBrain->mPosX = x - 15.0f;
	aBrain->mPosY = y - 15.0f;
	aBrain->mRootGeneration = 0;
	Lawn::PlaySample(Sexy::SOUND_TAP);
}

//0x428010
void Challenge::ZombiquariumMouseDown(int x, int y)
{
	if (x < 80 || x > 720 || y < 90 || y > 430)
		return;

	int aBrainsCount = 0;
	GridItem* aGridItem = nullptr;
	for (unsigned gridSlot = 0; gridSlot < BoardState::gridItems.AllocationEnd(); ++gridSlot)
	{
		if (!BoardState::gridItems.IsAllocated(gridSlot))
			continue;
		aGridItem = &BoardState::gridItems[gridSlot];
		if (aGridItem->mGridItemType == GRIDITEM_BRAIN)
		{
			aBrainsCount++;
		}
	}
	if (aBrainsCount < 3 && mBoard->TakeSunMoney(5))
	{
		ZombiquariumDropBrain(x, y);
	}
}

//0x4280A0
void Challenge::ZombiquariumUpdate()
{
	if (BoardState::zombies.Size() == 0 && !mBoard->HasLevelAwardDropped())
	{
		mBoard->ZombiesWon(nullptr);
		return;
	}
	if (!mBoard->mAdvice->IsBeingDisplayed() && !mBoard->mHelpDisplayed[ADVICE_ZOMBIQUARIUM_COLLECT_SUN])
	{
		SexyString aMsg = TodReplaceNumberString(gStr.ADVICE_ZOMBIQUARIUM_COLLECT_SUN, UiTextPlaceholder::Score, ZOMBIQUARIUM_WINNING_SCORE);
		mBoard->DisplayAdvice(aMsg, MESSAGE_STYLE_HINT_TALL_FAST, ADVICE_ZOMBIQUARIUM_COLLECT_SUN);
	}

	int aScore = ClampInt(mBoard->mSunMoney, 0, ZOMBIQUARIUM_WINNING_SCORE);
	mBoard->mProgressMeterWidth = TodAnimateCurve(0, ZOMBIQUARIUM_WINNING_SCORE, aScore, 0, PROGRESS_METER_COUNTER, Curves::Linear);
	if (aScore >= ZOMBIQUARIUM_WINNING_SCORE - 100)
	{
		mBoard->DisplayAdvice(gStr.ADVICE_ALMOST_THERE, MESSAGE_STYLE_HINT_TALL_FAST, ADVICE_ALMOST_THERE);
	}
	if (aScore >= 110 && mBoard->mTutorialState == TUTORIAL_OFF)
	{
		mBoard->mTutorialState = TUTORIAL_ZOMBIQUARIUM_BUY_SNORKEL;
		float aPosX = mBoard->mSeedBank->mX + mBoard->mSeedBank->mSeedPackets[0].mX;
		float aPosY = mBoard->mSeedBank->mY + mBoard->mSeedBank->mSeedPackets[0].mY;
        if(mBoard->mLandscapeHud) {const auto card=LandscapeHud::PacketBounds(*mBoard,0);aPosX=card.mX-App::screenBounds.mX;aPosY=card.mY;}
		mBoard->TutorialArrowShow(aPosX, aPosY);
		mBoard->DisplayAdvice(gStr.ADVICE_ZOMBIQUARIUM_BUY_SNORKEL, MESSAGE_STYLE_HINT_TALL_FAST, ADVICE_ZOMBIQUARIUM_BUY_SNORKEL);
	}
	else if (aScore < 100 && mBoard->mTutorialState == TUTORIAL_ZOMBIQUARIUM_BUY_SNORKEL)
	{
		mBoard->TutorialArrowRemove();
		mBoard->ClearAdvice(ADVICE_ZOMBIQUARIUM_BUY_SNORKEL);
		mBoard->mTutorialState = TUTORIAL_OFF;
	}
	if (aScore >= ZOMBIQUARIUM_WINNING_SCORE && mBoard->mTutorialState == TUTORIAL_ZOMBIQUARIUM_BOUGHT_SNORKEL)
	{
		mBoard->mTutorialState = TUTORIAL_ZOMBIQUARIUM_CLICK_TROPHY;
		float aPosX = mBoard->mSeedBank->mX + mBoard->mSeedBank->mSeedPackets[1].mX;
		float aPosY = mBoard->mSeedBank->mY + mBoard->mSeedBank->mSeedPackets[1].mY;
        if(mBoard->mLandscapeHud) {const auto card=LandscapeHud::PacketBounds(*mBoard,1);aPosX=card.mX-App::screenBounds.mX;aPosY=card.mY;}
		mBoard->TutorialArrowShow(aPosX, aPosY);
		mBoard->DisplayAdvice(gStr.ADVICE_ZOMBIQUARIUM_CLICK_TROPHY, MESSAGE_STYLE_HINT_TALL_FAST, ADVICE_ZOMBIQUARIUM_CLICK_TROPHY);
	}
	else if (aScore < ZOMBIQUARIUM_WINNING_SCORE && mBoard->mTutorialState == TUTORIAL_ZOMBIQUARIUM_CLICK_TROPHY)
	{
		mBoard->TutorialArrowRemove();
		mBoard->ClearAdvice(ADVICE_ZOMBIQUARIUM_CLICK_TROPHY);
		// 1073 retains the purchase milestone, allowing the trophy hint to return.
		mBoard->mTutorialState = TUTORIAL_ZOMBIQUARIUM_BOUGHT_SNORKEL;
	}

	GridItem* aGridItem = nullptr;
	for (unsigned gridSlot = 0; gridSlot < BoardState::gridItems.AllocationEnd(); ++gridSlot)
	{
		if (!BoardState::gridItems.IsAllocated(gridSlot))
			continue;
		aGridItem = &BoardState::gridItems[gridSlot];
		if (aGridItem->mGridItemType == GRIDITEM_BRAIN)
		{
			// GRIDITEM_BRAIN and Stinky are mutually exclusive types. Reuse the
			// saved root-motion fields as stable Y origin / integer fall time /
			// last published Y / binding flag; never integrate rounded mPosY.
			if (!aGridItem->mRootGeneration ||
				aGridItem->mPosY != aGridItem->mRootLastOutputX)
			{
				aGridItem->mRootWorldX = aGridItem->mPosY;
				aGridItem->mRootPeriodNs = static_cast<std::int64_t>(mBoard->mLevelTimeNs)-static_cast<std::int64_t>(Sexy::gUpdateIntervalNs);
				aGridItem->mRootGeneration = 1;
			}
			aGridItem->mPosY = static_cast<float>(aGridItem->mRootWorldX +
				double(0.15f) * double(static_cast<std::int64_t>(mBoard->mLevelTimeNs)-aGridItem->mRootPeriodNs) / 10'000'000.0);
			aGridItem->mRootLastOutputX = aGridItem->mPosY;
			if (aGridItem->mPosY >= 500.0f)
			{
				mBoard->FreeGridItem(gridSlot);
			}
		}
	}
}

//0x428510
void Challenge::ShovelAddWallnuts()
{
	// GOTY 1073 (0042AF70): these day-board challenges have five rows, not six pool rows.
	for (int aCol = 0; aCol < MAX_GRID_SIZE_X; aCol++)
	{
		for (int aRow = 0; aRow < 5; aRow++)
		{
			mBoard->AddPlant(aCol, aRow, SEED_WALLNUT, SEED_NONE);
		}
	}
}

void Challenge::ScaryPotterDontPlaceInCol(int theCol, TodWeightedGridArray* theGridArray, int theGridArrayCount)
{
	for (int i = 0; i < theGridArrayCount; i++)
	{
		if (theGridArray[i].mX == theCol)
		{
			theGridArray[i].mWeight = 0;
		}
	}
}

void Challenge::ScaryPotterFillColumnWithPlant(int theCol, SeedType theSeedType, TodWeightedGridArray* theGridArray, int theGridArrayCount)
{
	ScaryPotterDontPlaceInCol(theCol, theGridArray, theGridArrayCount);

	for (int i = 0; i < MAX_GRID_SIZE_Y - 1; i++)
	{
		Plant* aPlant = mBoard->NewPlant(theCol, i, theSeedType, SeedType::SEED_NONE);
		if (theSeedType == SeedType::SEED_POTATOMINE)
		{
			aPlant->mStateCountdown.Arm(mBoard->mLevelTimeNs, 10);
		}
	}
}

//0x428540
// GOTY @Patoke: 0x42AFA0
void Challenge::ScaryPotterPlacePot(ScaryPotType theScaryPotType, ZombieType theZombieType, SeedType theSeedType, int theCount, TodWeightedGridArray* theGridArray, int theGridArrayCount)
{
	ScaryPotType aPotType = theScaryPotType;
	while (theCount > 0)
	{
		TodWeightedGridArray* aGrid = TodPickFromWeightedGridArray(theGridArray, theGridArrayCount);

		GridItem* aScaryPot = mBoard->AddGridItem(GRIDITEM_SCARY_POT, aGrid->mX, aGrid->mY);
		aScaryPot->mGridItemState = GRIDITEM_STATE_SCARY_POT_QUESTION;
		aGrid->mWeight = 0;
		aScaryPot->mPot.zombie = theZombieType; aScaryPot->mPot.seed = theSeedType; aScaryPot->mPot.type = aPotType;
		if (aPotType == SCARYPOT_SUN)
		{
			aScaryPot->mPot.sunCount = Rand(3) + 1;
		}
		--theCount;
	}
}

//0x428620
// GOTY @Patoke: 0x42B040
void Challenge::ScaryPotterChangePotType(GridItemState thePotType, int theCount)
{
	TodWeightedArray aPotArray[MAX_SCARY_POTS];
	int aPotCount = 0;

	GridItem* aGridItem = nullptr;
	for (unsigned gridSlot = 0; gridSlot < BoardState::gridItems.AllocationEnd(); ++gridSlot)
	{
		if (!BoardState::gridItems.IsAllocated(gridSlot))
			continue;
		aGridItem = &BoardState::gridItems[gridSlot];
		if (aGridItem->mGridItemType == GRIDITEM_SCARY_POT)
		{
			if ((thePotType == GRIDITEM_STATE_SCARY_POT_LEAF && aGridItem->mPot.type == SCARYPOT_SEED) ||
				(thePotType == GRIDITEM_STATE_SCARY_POT_ZOMBIE && aGridItem->mPot.zombie == ZOMBIE_GARGANTUAR))
			{
				aPotArray[aPotCount].mItem = (intptr_t)aGridItem;
				aPotArray[aPotCount].mWeight = 1;
				aPotCount++;
			}
		}
	}
	if (theCount > aPotCount)
	{
		theCount = aPotCount;
	}

	for (int i = 0; i < theCount; i++)
	{
		TodWeightedArray* aScaryPotArray = TodPickArrayItemFromWeightedArray(aPotArray, aPotCount);
		aScaryPotArray->mWeight = 0;
		((GridItem*)(aScaryPotArray->mItem))->mGridItemState = thePotType;
	}
}

namespace
{
	// ScaryPotterPopulate 九关布阵表（槽 0..8 = GAMEMODE_SCARY_POTTER_1..9）：
	// 每关禁列 + PlacePot 常量序列（行序 = 原 case 调用序）；十关中 ENDLESS
	// 动态关（Gargantuar 随 mSurvivalStage 增长 + 15 关成就）表外特例。
	struct ScaryPotterPot
	{
		ScaryPotType mPotType;
		ZombieType mZombieType;
		SeedType mSeedType;
		int mCount;
	};
	// 每关 ScaryPotterDontPlaceInCol 禁列（-1 终止）
	constexpr int kScaryPotterDontPlaceCols[9][4] = {
		{0, 1, 2, 3},  // 0 SCARY_POTTER_1
		{0, 1, 2, 8},  // 1 SCARY_POTTER_2
		{0, 1, 2, -1},  // 2 SCARY_POTTER_3
		{0, 1, -1, -1},  // 3 SCARY_POTTER_4
		{0, 1, -1, -1},  // 4 SCARY_POTTER_5
		{0, 1, -1, -1},  // 5 SCARY_POTTER_6
		{0, 1, 2, -1},  // 6 SCARY_POTTER_7
		{0, 1, -1, -1},  // 7 SCARY_POTTER_8
		{0, 1, -1, -1},  // 8 SCARY_POTTER_9
	};
	// 每关 ScaryPotterPlacePot 序列（扁平表 + kScaryPotterPotBegin 段界）
	constexpr ScaryPotterPot kScaryPotterPots[] = {
	// 0 SCARY_POTTER_1
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_PEASHOOTER, 5},
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_SNOWPEA, 5},
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_SQUASH, 5},
	{SCARYPOT_ZOMBIE, ZOMBIE_NORMAL, SEED_NONE, 6},
	{SCARYPOT_ZOMBIE, ZOMBIE_PAIL, SEED_NONE, 3},
	{SCARYPOT_ZOMBIE, ZOMBIE_JACK_IN_THE_BOX, SEED_NONE, 1},
	// 1 SCARY_POTTER_2
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_LEFTPEATER, 7},
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_SNOWPEA, 3},
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_WALLNUT, 3},
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_POTATOMINE, 2},
	{SCARYPOT_ZOMBIE, ZOMBIE_NORMAL, SEED_NONE, 6},
	{SCARYPOT_ZOMBIE, ZOMBIE_PAIL, SEED_NONE, 3},
	{SCARYPOT_ZOMBIE, ZOMBIE_JACK_IN_THE_BOX, SEED_NONE, 1},
	// 2 SCARY_POTTER_3
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_LEFTPEATER, 6},
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_SNOWPEA, 4},
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_SQUASH, 2},
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_HYPNOSHROOM, 3},
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_WALLNUT, 3},
	{SCARYPOT_ZOMBIE, ZOMBIE_NORMAL, SEED_NONE, 8},
	{SCARYPOT_ZOMBIE, ZOMBIE_PAIL, SEED_NONE, 2},
	{SCARYPOT_ZOMBIE, ZOMBIE_DANCER, SEED_NONE, 1},
	{SCARYPOT_ZOMBIE, ZOMBIE_JACK_IN_THE_BOX, SEED_NONE, 1},
	// 3 SCARY_POTTER_4
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_PUFFSHROOM, 11},
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_HYPNOSHROOM, 4},
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_LEFTPEATER, 4},
	{SCARYPOT_ZOMBIE, ZOMBIE_JACK_IN_THE_BOX, SEED_NONE, 8},
	{SCARYPOT_ZOMBIE, ZOMBIE_NORMAL, SEED_NONE, 7},
	{SCARYPOT_ZOMBIE, ZOMBIE_FOOTBALL, SEED_NONE, 1},
	// 4 SCARY_POTTER_5
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_LEFTPEATER, 6},
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_PUMPKINSHELL, 3},
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_SQUASH, 4},
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_HYPNOSHROOM, 2},
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_SNOWPEA, 2},
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_MAGNETSHROOM, 3},
	{SCARYPOT_ZOMBIE, ZOMBIE_NORMAL, SEED_NONE, 6},
	{SCARYPOT_ZOMBIE, ZOMBIE_PAIL, SEED_NONE, 5},
	{SCARYPOT_ZOMBIE, ZOMBIE_JACK_IN_THE_BOX, SEED_NONE, 1},
	{SCARYPOT_ZOMBIE, ZOMBIE_FOOTBALL, SEED_NONE, 3},
	// 5 SCARY_POTTER_6
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_LEFTPEATER, 7},
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_SQUASH, 2},
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_TALLNUT, 5},
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_THREEPEATER, 2},
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_TORCHWOOD, 4},
	{SCARYPOT_ZOMBIE, ZOMBIE_NORMAL, SEED_NONE, 7},
	{SCARYPOT_ZOMBIE, ZOMBIE_POLEVAULTER, SEED_NONE, 5},
	{SCARYPOT_ZOMBIE, ZOMBIE_FOOTBALL, SEED_NONE, 2},  // 1073 0042BB5A/0042BB6A: 2 football + 1 jack complete 35 available cells.
	{SCARYPOT_ZOMBIE, ZOMBIE_JACK_IN_THE_BOX, SEED_NONE, 1},
	// 6 SCARY_POTTER_7
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_SPIKEWEED, 13},
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_WALLNUT, 3},
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_SQUASH, 3},
	{SCARYPOT_ZOMBIE, ZOMBIE_NORMAL, SEED_NONE, 10},
	{SCARYPOT_ZOMBIE, ZOMBIE_PAIL, SEED_NONE, 1},
	// 7 SCARY_POTTER_8
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_PUFFSHROOM, 7},
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_WALLNUT, 3},
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_SQUASH, 5},
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_LEFTPEATER, 4},
	{SCARYPOT_ZOMBIE, ZOMBIE_JACK_IN_THE_BOX, SEED_NONE, 8},
	{SCARYPOT_ZOMBIE, ZOMBIE_NORMAL, SEED_NONE, 4},
	{SCARYPOT_ZOMBIE, ZOMBIE_POGO, SEED_NONE, 4},
	// 8 SCARY_POTTER_9
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_LEFTPEATER, 6},
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_SNOWPEA, 2},
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_PEASHOOTER, 2},
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_THREEPEATER, 2},
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_SQUASH, 5},
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_POTATOMINE, 1},
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_WALLNUT, 1},
	{SCARYPOT_SEED, ZOMBIE_INVALID, SEED_PLANTERN, 1},
	{SCARYPOT_ZOMBIE, ZOMBIE_NORMAL, SEED_NONE, 8},
	{SCARYPOT_ZOMBIE, ZOMBIE_PAIL, SEED_NONE, 5},
	{SCARYPOT_ZOMBIE, ZOMBIE_JACK_IN_THE_BOX, SEED_NONE, 1},
	{SCARYPOT_ZOMBIE, ZOMBIE_GARGANTUAR, SEED_NONE, 1},
	};
	constexpr int kScaryPotterPotBegin[10] = {0, 6, 13, 22, 28, 38, 47, 52, 59, 71};
	static_assert(sizeof(kScaryPotterPots) / sizeof(kScaryPotterPots[0]) == kScaryPotterPotBegin[9],
		"kScaryPotterPots 槽位须与 kScaryPotterPotBegin 段界同步");
	static_assert(sizeof(kScaryPotterDontPlaceCols) / sizeof(kScaryPotterDontPlaceCols[0]) == 9,
		"kScaryPotterDontPlaceCols 槽位须与九关同步");
}  // namespace

//0x4286F0
// GOTY @Patoke: 0x42B0E0
void Challenge::ScaryPotterPopulate()
{
	int aGridArrayCount = 0;
	TodWeightedGridArray aGridArray[MAX_SCARY_POTS];
	for (int aGridX = 0; aGridX < MAX_GRID_SIZE_X; aGridX++)
	{
		for (int aGridY = 0; aGridY < MAX_GRID_SIZE_Y - 1; aGridY++)
		{
			aGridArray[aGridArrayCount].mX = aGridX;
			aGridArray[aGridArrayCount].mY = aGridY;
			aGridArray[aGridArrayCount].mWeight = 1;
			aGridArrayCount++;

			TOD_ASSERT(aGridArrayCount <= MAX_SCARY_POTS);
		}
	}

	if (Lawn::IsAdventureMode() && mBoard->mLevel == 35)
	{
		switch (mSurvivalStage)
		{
		case 0:
			ScaryPotterDontPlaceInCol(0, aGridArray, aGridArrayCount);
			ScaryPotterDontPlaceInCol(1, aGridArray, aGridArrayCount);
			ScaryPotterDontPlaceInCol(2, aGridArray, aGridArrayCount);
			ScaryPotterDontPlaceInCol(3, aGridArray, aGridArrayCount);
			ScaryPotterDontPlaceInCol(4, aGridArray, aGridArrayCount);
			ScaryPotterDontPlaceInCol(5, aGridArray, aGridArrayCount);
			ScaryPotterPlacePot(SCARYPOT_SEED, ZOMBIE_INVALID, SEED_PEASHOOTER, 5, aGridArray, aGridArrayCount);
			ScaryPotterPlacePot(SCARYPOT_SEED, ZOMBIE_INVALID, SEED_SQUASH, 5, aGridArray, aGridArrayCount);
			ScaryPotterPlacePot(SCARYPOT_ZOMBIE, ZOMBIE_NORMAL, SEED_NONE, 4, aGridArray, aGridArrayCount);
			ScaryPotterPlacePot(SCARYPOT_ZOMBIE, ZOMBIE_PAIL, SEED_NONE, 1, aGridArray, aGridArrayCount);
			break;
		case 1:
			ScaryPotterDontPlaceInCol(0, aGridArray, aGridArrayCount);
			ScaryPotterDontPlaceInCol(1, aGridArray, aGridArrayCount);
			ScaryPotterDontPlaceInCol(2, aGridArray, aGridArrayCount);
			ScaryPotterDontPlaceInCol(3, aGridArray, aGridArrayCount);
			ScaryPotterDontPlaceInCol(4, aGridArray, aGridArrayCount);
			ScaryPotterPlacePot(SCARYPOT_SEED, ZOMBIE_INVALID, SEED_PEASHOOTER, 4, aGridArray, aGridArrayCount);
			ScaryPotterPlacePot(SCARYPOT_SEED, ZOMBIE_INVALID, SEED_SNOWPEA, 5, aGridArray, aGridArrayCount);
			ScaryPotterPlacePot(SCARYPOT_SEED, ZOMBIE_INVALID, SEED_SQUASH, 4, aGridArray, aGridArrayCount);
			ScaryPotterPlacePot(SCARYPOT_ZOMBIE, ZOMBIE_NORMAL, SEED_NONE, 5, aGridArray, aGridArrayCount);
			ScaryPotterPlacePot(SCARYPOT_ZOMBIE, ZOMBIE_PAIL, SEED_NONE, 1, aGridArray, aGridArrayCount);
			ScaryPotterPlacePot(SCARYPOT_ZOMBIE, ZOMBIE_FOOTBALL, SEED_NONE, 1, aGridArray, aGridArrayCount);
			ScaryPotterChangePotType(GRIDITEM_STATE_SCARY_POT_LEAF, 2);
			break;
		case 2:
			ScaryPotterDontPlaceInCol(0, aGridArray, aGridArrayCount);
			ScaryPotterDontPlaceInCol(1, aGridArray, aGridArrayCount);
			ScaryPotterDontPlaceInCol(2, aGridArray, aGridArrayCount);
			ScaryPotterDontPlaceInCol(3, aGridArray, aGridArrayCount);
			ScaryPotterPlacePot(SCARYPOT_SEED, ZOMBIE_INVALID, SEED_PEASHOOTER, 5, aGridArray, aGridArrayCount);
			ScaryPotterPlacePot(SCARYPOT_SEED, ZOMBIE_INVALID, SEED_SNOWPEA, 5, aGridArray, aGridArrayCount);
			ScaryPotterPlacePot(SCARYPOT_SEED, ZOMBIE_INVALID, SEED_HYPNOSHROOM, 5, aGridArray, aGridArrayCount);
			ScaryPotterPlacePot(SCARYPOT_ZOMBIE, ZOMBIE_NORMAL, SEED_NONE, 6, aGridArray, aGridArrayCount);
			ScaryPotterPlacePot(SCARYPOT_ZOMBIE, ZOMBIE_PAIL, SEED_NONE, 2, aGridArray, aGridArrayCount);
			ScaryPotterPlacePot(SCARYPOT_ZOMBIE, ZOMBIE_DANCER, SEED_NONE, 1, aGridArray, aGridArrayCount);
			ScaryPotterPlacePot(SCARYPOT_ZOMBIE, ZOMBIE_JACK_IN_THE_BOX, SEED_NONE, 1, aGridArray, aGridArrayCount);
			ScaryPotterChangePotType(GRIDITEM_STATE_SCARY_POT_LEAF, 3);
			break;
		}
	}
	else if (Lawn::gameMode == GAMEMODE_SCARY_POTTER_ENDLESS)
	{
		// ENDLESS 动态关表外特例（Gargantuar 数随 mSurvivalStage 增长 +
		// 15 关成就）——体逐句保持原 case。
		int aNumExtraGargantuars = ClampInt(mSurvivalStage / 10, 0, 8);
		ScaryPotterDontPlaceInCol(0, aGridArray, aGridArrayCount);
		ScaryPotterDontPlaceInCol(1, aGridArray, aGridArrayCount);
		ScaryPotterPlacePot(SCARYPOT_SEED, ZOMBIE_INVALID, SEED_LEFTPEATER, 6, aGridArray, aGridArrayCount);
		ScaryPotterPlacePot(SCARYPOT_SEED, ZOMBIE_INVALID, SEED_SNOWPEA, 2, aGridArray, aGridArrayCount);
		ScaryPotterPlacePot(SCARYPOT_SEED, ZOMBIE_INVALID, SEED_PEASHOOTER, 1, aGridArray, aGridArrayCount);
		ScaryPotterPlacePot(SCARYPOT_SEED, ZOMBIE_INVALID, SEED_THREEPEATER, 2, aGridArray, aGridArrayCount);
		ScaryPotterPlacePot(SCARYPOT_SEED, ZOMBIE_INVALID, SEED_SQUASH, 5, aGridArray, aGridArrayCount);
		ScaryPotterPlacePot(SCARYPOT_SEED, ZOMBIE_INVALID, SEED_POTATOMINE, 1, aGridArray, aGridArrayCount);
		ScaryPotterPlacePot(SCARYPOT_SEED, ZOMBIE_INVALID, SEED_WALLNUT, 1, aGridArray, aGridArrayCount);
		ScaryPotterPlacePot(SCARYPOT_SEED, ZOMBIE_INVALID, SEED_PLANTERN, 1, aGridArray, aGridArrayCount);
		ScaryPotterPlacePot(SCARYPOT_SUN, ZOMBIE_INVALID, SEED_NONE, 1, aGridArray, aGridArrayCount);
		ScaryPotterPlacePot(SCARYPOT_ZOMBIE, ZOMBIE_NORMAL, SEED_NONE, 8 - aNumExtraGargantuars, aGridArray, aGridArrayCount);
		ScaryPotterPlacePot(SCARYPOT_ZOMBIE, ZOMBIE_PAIL, SEED_NONE, 5, aGridArray, aGridArrayCount);
		ScaryPotterPlacePot(SCARYPOT_ZOMBIE, ZOMBIE_JACK_IN_THE_BOX, SEED_NONE, 1, aGridArray, aGridArrayCount);
		ScaryPotterPlacePot(SCARYPOT_ZOMBIE, ZOMBIE_GARGANTUAR, SEED_NONE, 1 + aNumExtraGargantuars, aGridArray, aGridArrayCount);
		ScaryPotterChangePotType(GRIDITEM_STATE_SCARY_POT_LEAF, 2);

		if (mSurvivalStage == 15) // @Patoke: add achievement
			ReportAchievement::GiveAchievement(ChinaShop, true);

	}
	else
	{
		// B 形态 -> 常量表（上方 kScaryPotterDontPlaceCols / kScaryPotterPots，
		// 槽 0..8 = GAMEMODE_SCARY_POTTER_1..9，行序 = 原 case 调用序）；
		// 表外值（非 scary-potter 模式）落 TOD_ASSERT = 原 default。
		const int aLevelIndex = (int)Lawn::gameMode - (int)GAMEMODE_SCARY_POTTER_1;
		if (aLevelIndex < 0 || aLevelIndex > 8)
		{
			TOD_ASSERT(false);
		}
		else
		{
			for (int k = 0; k < 4 && kScaryPotterDontPlaceCols[aLevelIndex][k] != -1; k++)
			{
				ScaryPotterDontPlaceInCol(kScaryPotterDontPlaceCols[aLevelIndex][k], aGridArray, aGridArrayCount);
			}
			for (int k = kScaryPotterPotBegin[aLevelIndex]; k < kScaryPotterPotBegin[aLevelIndex + 1]; k++)
			{
				const ScaryPotterPot& aPot = kScaryPotterPots[k];
				ScaryPotterPlacePot(aPot.mPotType, aPot.mZombieType, aPot.mSeedType, aPot.mCount, aGridArray, aGridArrayCount);
			}
			ScaryPotterChangePotType(GRIDITEM_STATE_SCARY_POT_LEAF, 2);
		}
	}

	mScaryPotterPots = ScaryPotterCountPots();
}

//0x429500
void Challenge::ScaryPotterStart()
{
	if (Lawn::IsAdventureMode())
	{
		mBoard->DisplayAdvice(gStr.ADVICE_USE_SHOVEL_ON_POTS, MESSAGE_STYLE_HINT_STAY, ADVICE_USE_SHOVEL_ON_POTS);
	}
}

//0x4296A0
int Challenge::ScaryPotterIsCompleted()
{
	GridItem* aGridItem = nullptr;
	for (unsigned gridSlot = 0; gridSlot < BoardState::gridItems.AllocationEnd(); ++gridSlot)
	{
		if (!BoardState::gridItems.IsAllocated(gridSlot))
			continue;
		aGridItem = &BoardState::gridItems[gridSlot];
		if (aGridItem->mGridItemType == GRIDITEM_SCARY_POT)
		{
			return false;
		}
	}

	return !mBoard->AreEnemyZombiesOnScreen();
}

//0x4296F0
void Challenge::ScaryPotterUpdate()
{
	if (mChallengeState == STATECHALLENGE_SCARY_POTTER_MALLETING)
	{
		Reanimation* aMalletReanim = Effects::ReanimationGet(mReanimChallenge);
		if (aMalletReanim->mLoopCount > 0)
		{
			GridItem* aScaryPot = mBoard->GetGridItemAt(GRIDITEM_SCARY_POT, mChallengeGridX, mChallengeGridY);
			if (aScaryPot)
			{
				const auto nowNs = static_cast<std::int64_t>(mBoard->mLevelTimeNs);
				const auto hitNs = aScaryPot->mStateEndTimeNs;
				ScaryPotterOpenPot(aScaryPot, hitNs > 0 ? std::min(hitNs, nowNs) : nowNs);
			}

			mChallengeGridX = 0;
			mChallengeGridY = 0;
			Effects::RemoveReanimation(mReanimChallenge);
			mReanimChallenge = REANIMATIONID_NULL;
			mChallengeState = STATECHALLENGE_NORMAL;
		}
	}
}

//0x429760
void Challenge::ScaryPotterMalletPot(GridItem* theScaryPot)
{
	mChallengeGridX = theScaryPot->mGridX;
	mChallengeGridY = theScaryPot->mGridY;
	int aXPos = mBoard->GridToPixelX(theScaryPot->mGridX, theScaryPot->mGridY);
	int aYPos = mBoard->GridToPixelY(theScaryPot->mGridX, theScaryPot->mGridY);
	Reanimation* aMalletReanim = Effects::NewReanimationPtr(aXPos, aYPos,
		BoardDrawPlacement::OnScreen(ScreenDrawPass::LawnTop, 1), REANIM_HAMMER, Effects::animations->mVisualTimeNs);
	// 1073 0042C432 selects the real anim_open_pot track, not a missing-name fallback.
	aMalletReanim->PlayReanim(ReanimActions::Hammer::anim_open_pot, REANIM_PLAY_ONCE_AND_HOLD, 0ms, 40.0f);
	// The hammer runs on visual time. Keep the corresponding battle deadline
	// on its target to survive a held last frame and a save during the swing.
	theScaryPot->mStateEndTimeNs = Sexy::Deadline::Add(mBoard->mLevelTimeNs, aMalletReanim->mPeriodNs);
	mReanimChallenge = Effects::ReanimationGetID(aMalletReanim);
	aMalletReanim->mReanimationHolder->InsertIndependent(mReanimChallenge);
	mChallengeState = STATECHALLENGE_SCARY_POTTER_MALLETING;
	Lawn::PlayFoley(FOLEY_SWING);
}

//0x4298E0
int Challenge::ScaryPotterCountPots()
{
	int aCount = 0;
	GridItem* aGridItem = nullptr;
	for (unsigned gridSlot = 0; gridSlot < BoardState::gridItems.AllocationEnd(); ++gridSlot)
	{
		if (!BoardState::gridItems.IsAllocated(gridSlot))
			continue;
		aGridItem = &BoardState::gridItems[gridSlot];
		if (aGridItem->mGridItemType == GRIDITEM_SCARY_POT)
		{
			aCount++;
		}
	}
	return aCount;
}

//0x429930
int Challenge::PuzzleIsAwardStage()
{
	if (Lawn::IsAdventureMode())
		return false;

	int aGoal = Lawn::gameMode == GAMEMODE_PUZZLE_I_ZOMBIE_ENDLESS ? 3 : Lawn::gameMode == GAMEMODE_SCARY_POTTER_ENDLESS ? 10 : 1;
	// 1073 0042C4D0/0042C520 test the just-completed, one-based stage.
	// Preserve the original 32-bit ADD before signed remainder, without UB.
	return Sexy::FrameCounterMath::IncrementSigned32(mSurvivalStage) % aGoal == 0;
}

//0x429980
void Challenge::PuzzlePhaseComplete(int theGridX, int theGridY, std::int64_t birthNs)
{
	if (PuzzleIsAwardStage())
	{
		PickupType aPickupType;
		int aHit = Rand(100);
		if (aHit < 15)
		{
			aPickupType = Lawn::zenGarden->CanDropPottedPlantLoot() ? PICKUP_AWARD_PRESENT : PICKUP_AWARD_MONEY_BAG;
		}
		else if (aHit < 30)
		{
			aPickupType = Lawn::zenGarden->CanDropChocolate() ? PICKUP_AWARD_CHOCOLATE : PICKUP_AWARD_MONEY_BAG;
		}
		else
		{
			aPickupType = PICKUP_AWARD_BAG_DIAMOND;
		}

		int aPosX = mBoard->GridToPixelX(theGridX, theGridY) + 40;
		int aPosY = mBoard->GridToPixelY(theGridX, theGridY) + 40;
		mBoard->AddPickup(aPosX, aPosY, aPickupType, PICKUP_MOTION_TOSS, birthNs);
	}
	else
	{
		mBoard->FadeOutLevel();
	}
}

//0x429AC0
void Challenge::ScaryPotterOpenPot(GridItem* theScaryPot, std::int64_t birthNs)
{
	if (birthNs < 0)
		birthNs = static_cast<std::int64_t>(mBoard->mLevelTimeNs);
	int aXPos = mBoard->GridToPixelX(theScaryPot->mGridX, theScaryPot->mGridY);
	int aYPos = mBoard->GridToPixelY(theScaryPot->mGridX, theScaryPot->mGridY);
	switch (theScaryPot->mPot.type)
	{
	case SCARYPOT_SEED:
		if (auto* card = mBoard->AddPickup(aXPos + 20, aYPos, PICKUP_USABLE_SEED_PACKET, PICKUP_MOTION_FROM_PLANT, birthNs))
			card->mCard.seed = theScaryPot->mPot.seed;
		break;
	case SCARYPOT_ZOMBIE:
		{
			auto* zombie = mBoard->AddZombieInRow(theScaryPot->mPot.zombie, theScaryPot->mGridY, 0, birthNs);
			if (!zombie) break;
			zombie->mX = aXPos;
			zombie->mRootBindingGeneration = 0;
		}
		break;
	case SCARYPOT_SUN:
	{
		int aSunCount = theScaryPot->mPot.sunCount;
		for (int i = 0; i < aSunCount; i++)
		{
			mBoard->AddPickup(aXPos + 15 * i, aYPos, PICKUP_SUN, PICKUP_MOTION_FROM_PLANT, birthNs);
		}
		break;
	}
	default:
		TOD_ASSERT(false);
		break;
	}

    const int column = theScaryPot->mGridX;
    const int row = theScaryPot->mGridY;
    const auto potState = theScaryPot->mGridItemState;
	mBoard->FreeGridItem(BoardState::gridItems.IndexOf(theScaryPot));

	if (mBoard->mHelpIndex == ADVICE_USE_SHOVEL_ON_POTS)
	{
		mBoard->DisplayAdvice(gStr.ADVICE_DESTROY_POTS_TO_FINISH_LEVEL, MESSAGE_STYLE_HINT_FAST, ADVICE_DESTORY_POTS_TO_FINISIH_LEVEL);
	}
	if (ScaryPotterIsCompleted())
	{
		if (Lawn::IsScaryPotterLevel() && !mBoard->IsFinalScaryPotterStage())
		{
			PuzzlePhaseComplete(column, row, birthNs);
		}
		else
		{
			SpawnLevelAward(column, row, birthNs);
		}
	}

	Lawn::PlaySample(Sexy::SOUND_BONK);
	Lawn::PlayFoley(FOLEY_VASE_BREAKING);
	ParticleEffect anEffect =
		potState == GRIDITEM_STATE_SCARY_POT_LEAF ? PARTICLE_VASE_SHATTER_LEAF :
		potState == GRIDITEM_STATE_SCARY_POT_ZOMBIE ? PARTICLE_VASE_SHATTER_ZOMBIE :
		PARTICLE_VASE_SHATTER;
	Effects::AddTodParticle(aXPos + 20, aYPos, BoardDrawPlacement::GroundRow(0, 0), anEffect, birthNs);
}

//0x429DB0
void Challenge::ScaryPotterJackExplode(int thePosX, int thePosY, std::int64_t birthNs)
{
	const auto [aGridX, aGridY] = mBoard->PixelToGrid(thePosX, thePosY);

	GridItem* aGridItem = nullptr;
	for (unsigned gridSlot = 0; gridSlot < BoardState::gridItems.AllocationEnd(); ++gridSlot)
	{
		if (!BoardState::gridItems.IsAllocated(gridSlot))
			continue;
		aGridItem = &BoardState::gridItems[gridSlot];
		if (aGridItem->mGridItemType == GRIDITEM_SCARY_POT && GridInRange(aGridItem->mGridX, aGridItem->mGridY, aGridX, aGridY, 1, 1))
		{
			ScaryPotterOpenPot(aGridItem, birthNs);
		}
	}
}

//0x429E50
// GOTY @Patoke: 0x42C9F0
void Challenge::PuzzleNextStageClear()
{
	Lawn::PlaySample(Sexy::SOUND_HUGE_WAVE);
	mBoard->mNextSurvivalStageCounter.Arm(mBoard->mEndSequenceTimeNs, 0);
	mBoard->mProgressMeterWidth = 0;
	mBoard->mProgressMeterRemainder = 0;

	{
		Zombie* aZombie = nullptr;
		for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
		{
			if (!BoardState::zombies.IsAllocated(poolSlot))
				continue;
			aZombie = &BoardState::zombies[poolSlot];
			if (mBoard->IsZombieDeadAt(poolSlot)) continue;
			if (aZombie->IsOnBoard())
			{
				aZombie->DieNoLoot(static_cast<std::int64_t>(mBoard->mLevelTimeNs), Effects::animations->mVisualTimeNs, static_cast<std::int64_t>(mBoard->mLevelTimeNs));
			}
		}
	}
	{
		Plant* aPlant = nullptr;
		for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
		{
			if (!BoardState::plants.IsAllocated(poolSlot))
				continue;
			aPlant = &BoardState::plants[poolSlot];
			if (mBoard->IsPlantDeadAt(poolSlot)) continue;
			if (aPlant->mIsOnBoard)
			{
				aPlant->Die(static_cast<std::int64_t>(mBoard->mLevelTimeNs), Effects::animations->mVisualTimeNs, static_cast<std::int64_t>(mBoard->mLevelTimeNs));
			}
		}
	}
	mBoard->RefreshSeedPacketFromCursor();
	{
		Pickup* aPickup = nullptr;
		for (unsigned poolSlot = 0; poolSlot < BoardState::pickups.AllocationEnd(); ++poolSlot)
		{
			if (!BoardState::pickups.IsAllocated(poolSlot))
				continue;
			aPickup = &BoardState::pickups[poolSlot];
			if (aPickup->mType == PICKUP_USABLE_SEED_PACKET)
			{
				mBoard->FreePickup(poolSlot);
			}
			else
			{
				aPickup->TryAutoCollectAfterLevelAward(mBoard);
			}
		}
	}
	for (unsigned gridSlot = 0; gridSlot < BoardState::gridItems.AllocationEnd(); ++gridSlot)
	{
		if (BoardState::gridItems.IsAllocated(gridSlot))
			mBoard->FreeGridItem(gridSlot);
	}

	mSurvivalStage++;
	mBoard->ClearAdviceImmediately();
	mBoard->mLevelAwardSpawned = false;
	Effects::AddTodParticle(BOARD_WIDTH / 2, BOARD_HEIGHT / 2, BoardDrawPlacement::OnScreen(ScreenDrawPass::LawnTop, 1), PARTICLE_SCREEN_FLASH, static_cast<std::int64_t>(mBoard->mLevelTimeNs));
}

//0x42A040
ZombieType Challenge::IZombieSeedTypeToZombieType(SeedType theSeedType)
{
	// 僵尸种子（尾段连续区 SEED_ZOMBIE_NORMAL..SEED_ZOMBIE_IMP = 枚举序 60..74）
	// → 僵尸类型：按槽位直查（行序 = 枚举序）。
	static constexpr ZombieType kIZombieTypes[] = {
		ZOMBIE_NORMAL,        // SEED_ZOMBIE_NORMAL
		ZOMBIE_TRAFFIC_CONE,  // SEED_ZOMBIE_TRAFFIC_CONE
		ZOMBIE_POLEVAULTER,   // SEED_ZOMBIE_POLEVAULTER
		ZOMBIE_PAIL,          // SEED_ZOMBIE_PAIL
		ZOMBIE_LADDER,        // SEED_ZOMBIE_LADDER
		ZOMBIE_DIGGER,        // SEED_ZOMBIE_DIGGER
		ZOMBIE_BUNGEE,        // SEED_ZOMBIE_BUNGEE
		ZOMBIE_FOOTBALL,      // SEED_ZOMBIE_FOOTBALL
		ZOMBIE_BALLOON,       // SEED_ZOMBIE_BALLOON
		ZOMBIE_DOOR,          // SEED_ZOMBIE_SCREEN_DOOR
		ZOMBIE_ZAMBONI,       // SEED_ZOMBONI
		ZOMBIE_POGO,          // SEED_ZOMBIE_POGO
		ZOMBIE_DANCER,        // SEED_ZOMBIE_DANCER
		ZOMBIE_GARGANTUAR,    // SEED_ZOMBIE_GARGANTUAR
		ZOMBIE_IMP,           // SEED_ZOMBIE_IMP
	};
	static_assert(sizeof(kIZombieTypes) / sizeof(kIZombieTypes[0])
		== (int)SeedType::SEED_ZOMBIE_IMP - (int)SeedType::SEED_ZOMBIE_NORMAL + 1,
		"I, ZOMBIE 映射槽位须与 SeedType 枚举尾段同步");
	if (theSeedType >= SeedType::SEED_ZOMBIE_NORMAL && theSeedType <= SeedType::SEED_ZOMBIE_IMP)
	{
		return kIZombieTypes[(int)theSeedType - (int)SeedType::SEED_ZOMBIE_NORMAL];
	}
	TOD_ASSERT(false);
	return ZombieType::ZOMBIE_INVALID;
}

//0x42A0F0
// GOTY 1073: 0x42CC90
void Challenge::IZombiePlaceZombie(ZombieType theZombieType, int theGridX, int theGridY)
{
	Zombie* aZombie = mBoard->AddZombieInRow(theZombieType, theGridY, 0);
	if (!aZombie) return;
	if (theZombieType == ZOMBIE_BUNGEE)
	{
		aZombie->mBungee.mTargetCol = theGridX;
		aZombie->SetRow(theGridY);
		{ aZombie->mX = (mBoard->GridToPixelX(theGridX, theGridY)); aZombie->mRootBindingGeneration = 0; }
		aZombie->mY = (aZombie->GetPosYBasedOnRow(theGridY));
		aZombie->mBungee.mBungeeDrawPhase = BungeeDrawPhase::Grave;
	}
	else
	{
		{ aZombie->mX = (mBoard->GridToPixelX(theGridX, theGridY) - 30.0f); aZombie->mRootBindingGeneration = 0; }
	}
}

//0x42A210
void Challenge::IZombieMouseDownWithZombie(int theX, int theY, int theClickCount)
{
	if (theClickCount >= 0)
	{
		SeedType aSeedType = mBoard->mCursorObject->mType;
		const auto [aGridX, aGridY] = mBoard->PlantingPixelToGrid(theX, theY, aSeedType);
		if (aGridX != -1 && aGridY != -1 && theClickCount)
		{
			if (CanPlantAt(aGridX, aGridY, aSeedType) == PLANTING_OK)
			{
				if (BoardState::zombies.Size() >= BoardState::zombies.MaxSize()) return;
				if (Lawn::easyPlantingCheat || mBoard->TakeSunMoney(mBoard->GetCurrentPlantCost(aSeedType, SEED_NONE)))
				{
					mBoard->ClearAdvice(ADVICE_I_ZOMBIE_LEFT_OF_LINE);
					mBoard->ClearAdvice(ADVICE_I_ZOMBIE_NOT_PASSED_LINE);
					ZombieType aZombieType = IZombieSeedTypeToZombieType(aSeedType);
					IZombiePlaceZombie(aZombieType, aGridX, aGridY);

					TOD_ASSERT(mBoard->mCursorObject->mSeedBankIndex >= 0 && mBoard->mCursorObject->mSeedBankIndex < mBoard->mSeedBank->mNumPackets);
					mBoard->mSeedBank->mSeedPackets[mBoard->mCursorObject->mSeedBankIndex].WasPlanted();
					Lawn::PlayFoley(FOLEY_PLANT);
					mBoard->ClearCursor();
				}
			}
			else
			{
				mBoard->ClearAdvice(ADVICE_NONE);
				if (aSeedType == SEED_ZOMBIE_BUNGEE)
				{
					mBoard->DisplayAdvice(gStr.ADVICE_I_ZOMBIE_LEFT_OF_LINE, MESSAGE_STYLE_HINT_LONG, ADVICE_I_ZOMBIE_LEFT_OF_LINE);
				}
				else
				{
					mBoard->DisplayAdvice(gStr.ADVICE_I_ZOMBIE_NOT_PASSED_LINE, MESSAGE_STYLE_HINT_LONG, ADVICE_I_ZOMBIE_NOT_PASSED_LINE);
				}
			}

			return;
		}
	}
	mBoard->RefreshSeedPacketFromCursor();
	Lawn::PlayFoley(FOLEY_DROP);
}

//0x42A530
void Challenge::IZombieSetupPlant(Plant* thePlant)
{
	const auto animationNowNs = static_cast<std::int64_t>(mBoard->mLevelTimeNs);
	Reanimation* aBodyReanim = Effects::ReanimationTryToGet(thePlant->mBodyReanimID);
	Reanimation* aHeadReanim = Effects::ReanimationTryToGet(thePlant->HeadID(0));
	Reanimation* aHeadReanim2 = Effects::ReanimationTryToGet(thePlant->HeadID(1));
	Reanimation* aHeadReanim3 = Effects::ReanimationTryToGet(thePlant->HeadID(2));
	if (aBodyReanim) { aBodyReanim->PrepareTimeAt(animationNowNs); aBodyReanim->ApplyRate(0.0f); }
	if (aHeadReanim) { aHeadReanim->PrepareTimeAt(animationNowNs); aHeadReanim->ApplyRate(0.0f); }
	if (aHeadReanim2) { aHeadReanim2->PrepareTimeAt(animationNowNs); aHeadReanim2->ApplyRate(0.0f); }
	if (aHeadReanim3) { aHeadReanim3->PrepareTimeAt(animationNowNs); aHeadReanim3->ApplyRate(0.0f); }

	if (thePlant->mSeedType == SEED_POTATOMINE)
	{
		thePlant->PlayBodyReanim(static_cast<std::int64_t>(mBoard->mLevelTimeNs), ReanimActions::PotatoMine::anim_armed, REANIM_LOOP, 0ms, 0);
		thePlant->mState = STATE_POTATO_ARMED;
	}

	thePlant->mNextBlinkTimeNs = 0;
	thePlant->UpdateReanim(static_cast<std::int64_t>(mBoard->mLevelTimeNs), animationNowNs);
}

//0x42A660
// GOTY @Patoke: 0x42D250
void Challenge::IZombiePlacePlantInSquare(SeedType theSeedType, int theGridX, int theGridY)
{
	if (mBoard->CanPlantAt(theGridX, theGridY, theSeedType) == PLANTING_OK)
	{
		IZombieSetupPlant(mBoard->NewPlant(theGridX, theGridY, theSeedType));
	}
}

//0x42A6C0
// GOTY @Patoke: 0x42D2B0
void Challenge::IZombiePlacePlants(SeedType theSeedType, int theCount, int theGridY)
{
	// 关卡中植物（或限制红线）的列数
	int aColumns = 6;
	GameMode aGameMode = Lawn::gameMode;
	if (aGameMode >= GAMEMODE_PUZZLE_I_ZOMBIE_1 && aGameMode <= GAMEMODE_PUZZLE_I_ZOMBIE_5)
	{
		aColumns = 4;
	}
	else if (aGameMode != GAMEMODE_PUZZLE_I_ZOMBIE_9)
	{
		aColumns = 5;
	}

	// 只能生成在 aMinGridY 行与 aMaxGridY 行之间
	int aMinGridY, aMaxGridY;
	if (theGridY == -1)  // 参数 theGridY 使用默认的 -1 时，不限定生成范围
	{
		aMinGridY = 0;  // 从第 0 行开始
		aMaxGridY = 4;  // 至第 4 行结束
	}
	else
	{
		aMinGridY = theGridY;
		aMaxGridY = theGridY;  // 可种植范围从 theGridY 行至 theGridY 行，表示限定种植的行只能为 theGridY
	}

	int aGridArrayCount = 0;
	TodWeightedGridArray aGridArray[MAX_GRID_SIZE_X * MAX_GRID_SIZE_Y];
	// 将从 theGridY 行至 aMaxGridY 行的选择数据写入格子数组中
	for (int aRow = aMinGridY; aRow <= aMaxGridY; aRow++)
	{
		// 对于每一行，写入红线左侧每一列的选择数据
		for (int aCol = 0; aCol < aColumns; aCol++)
		{
			// 当且仅当格子内可以种植目标植物时
			if (mBoard->CanPlantAt(aCol, aRow, theSeedType) == PLANTING_OK)
			{
				// 坚果和火炬树桩只会出现在靠右侧的 3 列
				if ((theSeedType != SEED_WALLNUT && theSeedType != SEED_TORCHWOOD) || aColumns - aCol <= 3)
				{
					aGridArray[aGridArrayCount].mX = aCol;
					aGridArray[aGridArrayCount].mY = aRow;
					aGridArray[aGridArrayCount].mWeight = 1;
					aGridArrayCount++;
				}
			}
		}
	}

	if (theCount > aGridArrayCount)
		theCount = aGridArrayCount;

	// 依次选择 theCount 个格子并在这些格子中放置植物
	for (int i = 0; i < theCount; i++)
	{
		TodWeightedGridArray* aGrid = TodPickFromWeightedGridArray(aGridArray, aGridArrayCount);
		IZombiePlacePlantInSquare(theSeedType, aGrid->mX, aGrid->mY);
		aGrid->mWeight = 0;
	}
}

namespace
{
	// IZombieInitLevel 九关布阵表（槽 0..8 = GAMEMODE_PUZZLE_I_ZOMBIE_1..9）：
	// 每关先定点 InSquare 再限额 PlacePlants（原 case 内两类调用各自成段、段内
	// 序保持）；ENDLESS 动态关（随机阵型 + 10 关成就）表外特例。
	struct IZombieSquare
	{
		SeedType mSeedType;
		int mGridX;
		int mGridY;
	};
	struct IZombieRow
	{
		SeedType mSeedType;
		int mCount;
		int mGridY;
	};
	constexpr IZombieSquare kIZombieSquares[] = {
	// 0 PUZZLE_I_ZOMBIE_1
	{SEED_SUNFLOWER, 3, 2},
	{SEED_SUNFLOWER, 3, 3},
	// 1 PUZZLE_I_ZOMBIE_2
	{SEED_SPIKEWEED, 3, 0},
	{SEED_SUNFLOWER, 2, 0},
	{SEED_SUNFLOWER, 3, 3},
	// 2 PUZZLE_I_ZOMBIE_3
	{SEED_POTATOMINE, 3, 0},
	{SEED_SUNFLOWER, 2, 0},
	{SEED_POTATOMINE, 2, 2},
	{SEED_SUNFLOWER, 2, 4},
	{SEED_TORCHWOOD, 3, 3},
	// 3 PUZZLE_I_ZOMBIE_4
	{SEED_WALLNUT, 3, 0},
	{SEED_SUNFLOWER, 2, 0},
	{SEED_WALLNUT, 3, 1},
	{SEED_WALLNUT, 3, 2},
	{SEED_SUNFLOWER, 2, 2},
	{SEED_WALLNUT, 3, 3},
	{SEED_WALLNUT, 3, 4},
	{SEED_SUNFLOWER, 2, 4},
	// 4 PUZZLE_I_ZOMBIE_5
	{SEED_SUNFLOWER, 3, 2},
	{SEED_SUNFLOWER, 3, 3},
	// 5 PUZZLE_I_ZOMBIE_6
	{SEED_GARLIC, 4, 1},
	{SEED_GARLIC, 4, 3},
	// 6 PUZZLE_I_ZOMBIE_7
	{SEED_SUNFLOWER, 4, 2},
	{SEED_SUNFLOWER, 4, 4},
	// 7 PUZZLE_I_ZOMBIE_8
	// 8 PUZZLE_I_ZOMBIE_9
	{SEED_TALLNUT, 5, 1},
	{SEED_TORCHWOOD, 5, 3},
	};
	constexpr int kIZombieSquareBegin[10] = {0, 2, 5, 10, 18, 20, 22, 24, 24, 26};
	constexpr IZombieRow kIZombieRows[] = {
	// 0 PUZZLE_I_ZOMBIE_1
	{SEED_SUNFLOWER, 7, -1},
	{SEED_SQUASH, 3, -1},
	{SEED_PEASHOOTER, 6, -1},
	{SEED_SNOWPEA, 2, -1},
	// 1 PUZZLE_I_ZOMBIE_2
	{SEED_SPIKEWEED, 1, 0},
	{SEED_PEASHOOTER, 1, 0},
	{SEED_SNOWPEA, 2, 3},
	{SEED_SUNFLOWER, 1, 3},
	{SEED_SUNFLOWER, 4, -1},
	{SEED_SPIKEWEED, 2, -1},
	{SEED_SNOWPEA, 2, -1},
	{SEED_PEASHOOTER, 4, -1},
	// 2 PUZZLE_I_ZOMBIE_3
	{SEED_TORCHWOOD, 2, -1},
	{SEED_SUNFLOWER, 5, -1},
	{SEED_PEASHOOTER, 7, -1},
	{SEED_SPLITPEA, 1, -1},
	// 3 PUZZLE_I_ZOMBIE_4
	{SEED_PEASHOOTER, 1, 0},
	{SEED_SNOWPEA, 1, 1},
	{SEED_FUMESHROOM, 2, 2},
	{SEED_SNOWPEA, 1, 3},
	{SEED_PEASHOOTER, 1, 4},
	{SEED_PEASHOOTER, 2, -1},
	{SEED_SUNFLOWER, 4, -1},
	// 4 PUZZLE_I_ZOMBIE_5
	{SEED_CACTUS, 1, 1},
	{SEED_CACTUS, 1, 4},
	{SEED_MAGNETSHROOM, 1, -1},
	{SEED_SUNFLOWER, 5, -1},
	{SEED_PEASHOOTER, 8, -1},
	{SEED_SNOWPEA, 2, -1},
	// 5 PUZZLE_I_ZOMBIE_6
	{SEED_SUNFLOWER, 3, 1},
	{SEED_SUNFLOWER, 3, 3},
	{SEED_TORCHWOOD, 2, -1},
	{SEED_SUNFLOWER, 2, -1},
	{SEED_SPIKEWEED, 3, -1},
	{SEED_SNOWPEA, 1, -1},
	{SEED_PEASHOOTER, 5, -1},
	{SEED_SQUASH, 2, -1},
	{SEED_KERNELPULT, 2, -1},
	// 6 PUZZLE_I_ZOMBIE_7
	{SEED_SUNFLOWER, 6, -1},
	{SEED_POTATOMINE, 9, -1},
	{SEED_CHOMPER, 8, -1},
	// 7 PUZZLE_I_ZOMBIE_8
	{SEED_WALLNUT, 3, -1},
	{SEED_MAGNETSHROOM, 2, -1},
	{SEED_PEASHOOTER, 8, -1},
	{SEED_SQUASH, 2, -1},
	{SEED_POTATOMINE, 2, -1},
	{SEED_SUNFLOWER, 8, -1},
	// 8 PUZZLE_I_ZOMBIE_9
	{SEED_POTATOMINE, 4, 0},
	{SEED_SUNFLOWER, 2, 0},
	{SEED_SUNFLOWER, 2, 1},
	{SEED_THREEPEATER, 1, 1},
	{SEED_SNOWPEA, 1, 1},
	{SEED_SPLITPEA, 1, 1},
	{SEED_CHOMPER, 3, 2},
	{SEED_SUNFLOWER, 2, 2},
	{SEED_SQUASH, 1, 2},
	{SEED_PEASHOOTER, 3, 3},
	{SEED_SUNFLOWER, 2, 3},
	{SEED_SUNFLOWER, 1, 4},
	{SEED_FUMESHROOM, 1, 4},
	{SEED_SCAREDYSHROOM, 1, 4},
	{SEED_STARFRUIT, 1, 4},
	{SEED_SPLITPEA, 1, 4},
	{SEED_MAGNETSHROOM, 1, 4},
	};
	constexpr int kIZombieRowBegin[10] = {0, 4, 12, 16, 23, 29, 38, 41, 47, 64};
	static_assert(sizeof(kIZombieSquares) / sizeof(kIZombieSquares[0]) == kIZombieSquareBegin[9],
		"kIZombieSquares 槽位须与 kIZombieSquareBegin 段界同步");
	static_assert(sizeof(kIZombieRows) / sizeof(kIZombieRows[0]) == kIZombieRowBegin[9],
		"kIZombieRows 槽位须与 kIZombieRowBegin 段界同步");
}  // namespace

//0x42A890
// GOTY @Patoke: 0x42D440
void Challenge::IZombieInitLevel()
{
	mChallengeScore = 0;
	for (int aRow = 0; aRow < I_ZOMBIE_WINNING_SCORE; aRow++)
	{
		GridItem* aBrain = mBoard->AddGridItem(GRIDITEM_IZOMBIE_BRAIN, 0, aRow);
		aBrain->mBrainHealth = 70;
		aBrain->mPosX = mBoard->GridToPixelX(0, aRow) - 40;
		aBrain->mPosY = mBoard->GridToPixelY(0, aRow) + 40;
	}

	if (Lawn::gameMode == GAMEMODE_PUZZLE_I_ZOMBIE_ENDLESS)
	{
		// ENDLESS 动态关表外特例（随机阵型 + 10 关成就）——体逐句保持原
		// case（内层阵型 switch 随体保留）。
		if (mSurvivalStage == 10) // @Patoke: add achievement
			ReportAchievement::GiveAchievement(BetterOffDead, true);

		int aFormationHit = RandRangeInt(0, 4);

		int aPuffshroomCount = RandRangeInt(ClampInt(2 + mSurvivalStage / 3, 2, 4), ClampInt(3 + mSurvivalStage / 2, 2, 6));
		if (mSurvivalStage == 0)
		{
			aPuffshroomCount = 0;
		}
		else if (mSurvivalStage == 1)
		{
			aPuffshroomCount = 1;
		}
		else if (mSurvivalStage >= 10)
		{
			aPuffshroomCount = RandRangeInt(ClampInt(2 + mSurvivalStage / 3, 2, 5), ClampInt(3 + mSurvivalStage / 2, 2, 7));
		}
		int aSunflowerCount = 8 - aPuffshroomCount;
		IZombiePlacePlants(SEED_SUNFLOWER, aSunflowerCount, -1);
		IZombiePlacePlants(SEED_PUFFSHROOM, aPuffshroomCount, -1);

		if (aFormationHit == 0 && mSurvivalStage >= 1)
		{
			switch (RandRangeInt(0, 4))
			{
			case 0:  // 输出阵
				IZombiePlacePlants(SEED_SNOWPEA, 9, -1);
				IZombiePlacePlants(SEED_SPLITPEA, 4, -1);
				IZombiePlacePlants(SEED_REPEATER, 4, -1);
				break;
			case 1:  // 爆炸阵
				IZombiePlacePlants(SEED_POTATOMINE, 9, -1);
				IZombiePlacePlants(SEED_CHOMPER, 8, -1);
				break;
			case 2:  // 倾斜阵
				IZombiePlacePlants(SEED_SPIKEWEED, 9, -1);
				IZombiePlacePlants(SEED_STARFRUIT, 8, -1);
				break;
			case 3:  // 穿刺阵
				IZombiePlacePlants(SEED_FUMESHROOM, 9, -1);
				IZombiePlacePlants(SEED_MAGNETSHROOM, 8, -1);
				break;
			default:  // 回复阵
				IZombiePlacePlants(SEED_SCAREDYSHROOM, 12, -1);
				IZombiePlacePlants(SEED_SUNFLOWER, 5, -1);
			}
		}
		else
		{
			switch (RandRangeInt(0, 5))
			{
			case 0:
			case 1:
			case 2:  // 综合阵
				IZombiePlacePlants(SEED_WALLNUT, 1, -1);
				IZombiePlacePlants(SEED_TORCHWOOD, 1, -1);
				IZombiePlacePlants(SEED_POTATOMINE, 1, -1);
				IZombiePlacePlants(SEED_CHOMPER, 2, -1);
				IZombiePlacePlants(SEED_PEASHOOTER, 1, -1);
				IZombiePlacePlants(SEED_SPLITPEA, 1, -1);
				IZombiePlacePlants(SEED_KERNELPULT, 1, -1);
				IZombiePlacePlants(SEED_THREEPEATER, 1, -1);
				IZombiePlacePlants(SEED_SNOWPEA, 1, -1);
				IZombiePlacePlants(SEED_SQUASH, 1, -1);
				IZombiePlacePlants(SEED_FUMESHROOM, 1, -1);
				IZombiePlacePlants(SEED_UMBRELLA, 1, -1);
				IZombiePlacePlants(SEED_STARFRUIT, 1, -1);
				IZombiePlacePlants(SEED_MAGNETSHROOM, 1, -1);
				IZombiePlacePlants(SEED_SPIKEWEED, 2, -1);
				break;
			case 3:
			case 4:  // 控制阵
				IZombiePlacePlants(SEED_TORCHWOOD, 1, -1);
				IZombiePlacePlants(SEED_SPLITPEA, 3, -1);
				IZombiePlacePlants(SEED_REPEATER, 1, -1);
				IZombiePlacePlants(SEED_KERNELPULT, 3, -1);
				IZombiePlacePlants(SEED_THREEPEATER, 1, -1);
				IZombiePlacePlants(SEED_SNOWPEA, 3, -1);
				IZombiePlacePlants(SEED_UMBRELLA, 1, -1);
				IZombiePlacePlants(SEED_MAGNETSHROOM, 1, -1);
				IZombiePlacePlants(SEED_SPIKEWEED, 3, -1);
				break;
			default:  // 即死阵
				IZombiePlacePlants(SEED_POTATOMINE, 4, -1);
				IZombiePlacePlants(SEED_CHOMPER, 3, -1);
				IZombiePlacePlants(SEED_SQUASH, 3, -1);
				IZombiePlacePlants(SEED_FUMESHROOM, 4, -1);
				IZombiePlacePlants(SEED_SPIKEWEED, 3, -1);
				break;
			}
		}
	}
	else
	{
		// B 形态 -> 常量表（上方 kIZombieSquares / kIZombieRows，槽 0..8 =
		// GAMEMODE_PUZZLE_I_ZOMBIE_1..9）；表外值（非 I, ZOMBIE 模式）落
		// TOD_ASSERT = 原 default。
		const int aLevelIndex = (int)Lawn::gameMode - (int)GAMEMODE_PUZZLE_I_ZOMBIE_1;
		if (aLevelIndex < 0 || aLevelIndex > 8)
		{
			TOD_ASSERT(false);
		}
		else
		{
			for (int k = kIZombieSquareBegin[aLevelIndex]; k < kIZombieSquareBegin[aLevelIndex + 1]; k++)
			{
				IZombiePlacePlantInSquare(kIZombieSquares[k].mSeedType, kIZombieSquares[k].mGridX, kIZombieSquares[k].mGridY);
			}
			for (int k = kIZombieRowBegin[aLevelIndex]; k < kIZombieRowBegin[aLevelIndex + 1]; k++)
			{
				IZombiePlacePlants(kIZombieRows[k].mSeedType, kIZombieRows[k].mCount, kIZombieRows[k].mGridY);
			}
		}
	}

	mBoard->mBonusLawnMowersRemaining = 0;
}

//0x42B290
void Challenge::IZombieStart()
{
	mBoard->DisplayAdvice(gStr.ADVICE_I_ZOMBIE_EAT_ALL_BRAINS, MESSAGE_STYLE_HINT_FAST, ADVICE_I_ZOMBIE_EAT_ALL_BRAINS);
}

//0x42B340
void Challenge::IZombieUpdate()
{
	// Speed changes consume RNG even when a loss is impossible.
	Zombie* aZombie = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::zombies.IsAllocated(poolSlot))
			continue;
		aZombie = &BoardState::zombies[poolSlot];
		if (mBoard->IsZombieDeadAt(poolSlot)) continue;
		if (!aZombie->IsDeadOrDying() && aZombie->mZombiePhase != PHASE_POLEVAULTER_IN_VAULT && !aZombie->mIsEating && static_cast<std::int64_t>(mBoard->mLevelTimeNs) - aZombie->mShotFlashEndTimeNs > 5'000'000'000LL)
		{
			aZombie->PickRandomSpeed(static_cast<std::int64_t>(mBoard->mLevelTimeNs));
		}
	}

	if (BoardState::zombies.Size() != 0 || mBoard->mSunMoney >= 50 || mBoard->HasLevelAwardDropped())
		return;

	// 1073 counts both idle and in-flight sun once. The balance can be negative.
	int sun = mBoard->mSunMoney;
	Pickup* pickup = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::pickups.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::pickups.IsAllocated(poolSlot))
			continue;
		pickup = &BoardState::pickups[poolSlot];
		if (pickup->IsSun())
		{
			sun += pickup->GetSunValue();
			if (sun >= 50)
				return;
		}
	}

	Plant* plant = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::plants.IsAllocated(poolSlot))
			continue;
		plant = &BoardState::plants[poolSlot];
		if (mBoard->IsPlantDeadAt(poolSlot)) continue;
		const PlantState state = plant->mState;
		if (state == STATE_SQUASH_FALLING || state == STATE_SQUASH_DONE_FALLING ||
			state == STATE_CHOMPER_BITING || state == STATE_CHOMPER_BITING_GOT_ONE)
			return;
	}

	TodParticleCluster* particle = nullptr;
	for (const auto poolSlot : Effects::particles->mClusterSlots)
	{
		particle = &Effects::particles->mClusters[poolSlot];
		if (particle->mEffectType == PARTICLE_POTATO_MINE)
			return;
	}

	for (unsigned poolSlot = 0; poolSlot < BoardState::pickups.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::pickups.IsAllocated(poolSlot))
			continue;
		pickup = &BoardState::pickups[poolSlot];
		if (pickup->IsMoney())
			mBoard->FreePickup(poolSlot);
	}
	mBoard->ZombiesWon(nullptr);
}

//0x42B530
int Challenge::IsZombieSeedType(SeedType theSeedType)
{
	return
		theSeedType == SEED_ZOMBIQUARIUM_SNORKLE ||
		theSeedType == SEED_ZOMBIQUARIUM_TROPHY ||
		theSeedType == SEED_ZOMBIE_NORMAL ||
		theSeedType == SEED_ZOMBIE_TRAFFIC_CONE ||
		theSeedType == SEED_ZOMBIE_POLEVAULTER ||
		theSeedType == SEED_ZOMBIE_PAIL ||
		theSeedType == SEED_ZOMBIE_LADDER ||
		theSeedType == SEED_ZOMBIE_DIGGER ||
		theSeedType == SEED_ZOMBIE_BUNGEE ||
		theSeedType == SEED_ZOMBIE_FOOTBALL ||
		theSeedType == SEED_ZOMBIE_BALLOON ||
		theSeedType == SEED_ZOMBIE_SCREEN_DOOR ||
		// SEED_ZOMBONI / SEED_ZOMBIE_POGO 已删（不可达：I,Zombie 全关卡不投放）
		theSeedType == SEED_ZOMBIE_DANCER ||
		theSeedType == SEED_ZOMBIE_GARGANTUAR ||
		theSeedType == SEED_ZOMBIE_IMP;
}

//0x42B590
// GOTY @Patoke: 0x42E280
void Challenge::IZombieSetPlantFilterEffect(Plant* thePlant, FilterEffect theFilterEffect)
{
	Reanimation* aBodyReanim = Effects::ReanimationTryToGet(thePlant->mBodyReanimID);
	Reanimation* aHeadReanim = Effects::ReanimationTryToGet(thePlant->HeadID(0));
	Reanimation* aHeadReanim2 = Effects::ReanimationTryToGet(thePlant->HeadID(1));
	Reanimation* aHeadReanim3 = Effects::ReanimationTryToGet(thePlant->HeadID(2));
	if (aBodyReanim)	aBodyReanim->mFilterEffect = theFilterEffect;
	if (aHeadReanim)	aHeadReanim->mFilterEffect = theFilterEffect;
	if (aHeadReanim2)	aHeadReanim2->mFilterEffect = theFilterEffect;
	if (aHeadReanim3)	aHeadReanim3->mFilterEffect = theFilterEffect;
}

//0x42B690
// GOTY @Patoke: 0x42E3D4
void Challenge::IZombieDrawPlant(Graphics* g, Plant* thePlant)
{
	Reanimation* aReanim = Effects::ReanimationTryToGet(thePlant->mBodyReanimID);
	if (aReanim)
	{
		IZombieSetPlantFilterEffect(thePlant, FILTER_EFFECT_WHITE);
		g->mColorizeImages = true;

		float aOffsetX = g->mTransX, aOffsetY = g->mTransY;
		g->mTransX = aOffsetX + 4;
		g->mTransY = aOffsetY + 4;
		g->mColor = Color(122, 86, 58);
		Plant::DrawBody(g, *aReanim);

		g->mTransX = aOffsetX + 2;
		g->mTransY = aOffsetY + 2;
		g->mColor = Color(171, 135, 107);
		Plant::DrawBody(g, *aReanim);

		g->mTransX = aOffsetX - 2;
		g->mTransY = aOffsetY - 2;
		g->mColor = Color(171, 135, 107);
		Plant::DrawBody(g, *aReanim);

		g->mTransX = aOffsetX;
		g->mTransY = aOffsetY;
		g->mColor = Color(255, 201, 160);
		IZombieSetPlantFilterEffect(thePlant, FILTER_EFFECT_NONE);
		Plant::DrawBody(g, *aReanim);

		IZombieSetPlantFilterEffect(thePlant, FILTER_EFFECT_NONE);
		g->mDrawMode = Graphics::DRAWMODE_NORMAL;
		g->mColorizeImages = false;
	}
}

//0x42B810
GridItem* Challenge::IZombieGetBrainTarget(Zombie* theZombie)
{
	if (theZombie->mZombieType == ZOMBIE_BUNGEE || theZombie->IsWalkingBackwards())
		return nullptr;

	Rect aZombieRect = theZombie->GetHorizontalAttackRect();
	if (theZombie->mZombiePhase == PHASE_POLEVAULTER_PRE_VAULT)
	{
		aZombieRect = Rect(50 + (theZombie->mX), 0, 20, 115);
	}
	if (theZombie->mZombieType == ZOMBIE_BALLOON)
	{
		aZombieRect.mX += 25;
	}

	if (aZombieRect.mX > 20)
		return nullptr;

	GridItem* aBrain = mBoard->GetGridItemAt(GRIDITEM_IZOMBIE_BRAIN, 0, theZombie->mRow);
	return (aBrain && aBrain->mGridItemState != GRIDITEM_STATE_BRAIN_SQUISHED) ? aBrain : nullptr;
}

//0x42B8B0
void Challenge::IZombieScoreBrain(int row, float x, float y, std::int64_t birthNs)
{
	mBoard->mChallenge->mChallengeScore++;
	mBoard->mProgressMeterWidth = TodAnimateCurve(0, I_ZOMBIE_WINNING_SCORE, mBoard->mChallenge->mChallengeScore, 0, PROGRESS_METER_COUNTER, Curves::Linear);

	if (mBoard->mChallenge->mChallengeScore == I_ZOMBIE_WINNING_SCORE)
	{
		if (Lawn::IsEndlessIZombie(Lawn::gameMode))
		{
			PuzzlePhaseComplete(0, row, birthNs);
		}
		else
		{
			mBoard->mChallenge->SpawnLevelAward(0, row, birthNs);
		}
	}

	if (mBoard->mChallenge->mChallengeScore != I_ZOMBIE_WINNING_SCORE || !PuzzleIsAwardStage())
	{
		mBoard->DropLootPiece(x + 40, y - 50, 12, birthNs);
	}
}

//0x42B970
int Challenge::IZombieEatBrain(Zombie* theZombie)
{
	GridItem* aBrain = IZombieGetBrainTarget(theZombie);
	if (aBrain == nullptr)
		return false;

	theZombie->StartEating(static_cast<std::int64_t>(mBoard->mLevelTimeNs));
	--aBrain->mBrainHealth;
	if (aBrain->mBrainHealth <= 0)
	{
		Lawn::PlaySample(Sexy::SOUND_GULP);
        const int row = aBrain->mGridY;
        const float x = aBrain->mPosX, y = aBrain->mPosY;
        mBoard->FreeGridItem(BoardState::gridItems.IndexOf(aBrain));
        IZombieScoreBrain(row, x, y);
	}
	return true;
}

//0x42B9D0
static int RemainingSun(int health)
{
	return health > 0 ? health / 40 + 1 : 0;
}

void Challenge::IZombiePlantDropRemainingSun(Plant* thePlant, int healthAfter, std::int64_t birthNs)
{
	if (thePlant->mSeedType != SEED_SUNFLOWER)
		return;
	const int count = RemainingSun(thePlant->mPlantHealth) - RemainingSun(healthAfter);
	for (int i = 0; i < count; ++i)
		mBoard->AddPickup(thePlant->mX + 5 * i, thePlant->mY, PICKUP_SUN, PICKUP_MOTION_FROM_PLANT, birthNs);
}

//0x42BA30
void Challenge::IZombieSquishBrain(GridItem* theBrain, std::int64_t birthNs)
{
	if (birthNs < 0)
		birthNs = static_cast<std::int64_t>(mBoard->mLevelTimeNs);
	theBrain->mGridItemState = GRIDITEM_STATE_BRAIN_SQUISHED;
	theBrain->mStateEndTimeNs = Sexy::Deadline::Add(birthNs, 5'000'000'000);
	Lawn::PlayFoley(FOLEY_SQUISH);
	IZombieScoreBrain(theBrain->mGridY, theBrain->mPosX, theBrain->mPosY, birthNs);
}

static bool IsUncaughtSquirrel(const GridItem& item)
{
	return item.mGridItemType == GRIDITEM_SQUIRREL &&
		item.mGridItemState != GRIDITEM_STATE_SQUIRREL_CAUGHT &&
		item.mGridItemState != GRIDITEM_STATE_SQUIRREL_ZOMBIE;
}

//0x42BAC0
// GOTY 1073: 0042E820
int Challenge::SquirrelCountUncaught()
{
	int aCount = 0;

	GridItem* aGridItem = nullptr;
	for (unsigned gridSlot = 0; gridSlot < BoardState::gridItems.AllocationEnd(); ++gridSlot)
	{
		if (!BoardState::gridItems.IsAllocated(gridSlot))
			continue;
		aGridItem = &BoardState::gridItems[gridSlot];
		if (IsUncaughtSquirrel(*aGridItem))
		{
			aCount++;
		}
	}

	return aCount;
}

//0x42BB10
// GOTY 1073: 0042E870
void Challenge::SquirrelStart()
{
	int aPicksCount = 0;
	TodWeightedGridArray aPicks[MAX_GRID_SIZE_X * (MAX_GRID_SIZE_Y - 1)];
	for (int aCol = 0; aCol < MAX_GRID_SIZE_X; aCol++)
	{
		for (int aRow = 0; aRow < MAX_GRID_SIZE_Y - 1; aRow++)
		{
			aPicks[aPicksCount].mX = aCol;
			aPicks[aPicksCount].mY = aRow;
			aPicks[aPicksCount].mWeight = 1;
			aPicksCount++;
		}
	}

	for (int aCount = MAX_SQUIRRELS; aCount > 0; aCount--)
	{
		TodWeightedGridArray* aGrid = TodPickFromWeightedGridArray(aPicks, aPicksCount);
		aGrid->mWeight = 0;

		GridItem* aSquirrel = mBoard->AddGridItem(GRIDITEM_SQUIRREL, aGrid->mX, aGrid->mY);
		aSquirrel->mGridItemState = GRIDITEM_STATE_SQUIRREL_WAITING;
		aSquirrel->mStateEndTimeNs = static_cast<std::int64_t>(mBoard->mLevelTimeNs)+static_cast<std::int64_t>(RandRangeInt(100, 500))*10'000'000;
	}

	for (int i = 0; i < aPicksCount; i++)
	{
		if (aPicks[i].mX < 4)
		{
			aPicks[i].mWeight = 0;
		}
	}

	TodWeightedGridArray* aGrid = TodPickFromWeightedGridArray(aPicks, aPicksCount);
	GridItem* aSquirrel = mBoard->AddGridItem(GRIDITEM_SQUIRREL, aGrid->mX, aGrid->mY);
	aSquirrel->mGridItemState = GRIDITEM_STATE_SQUIRREL_ZOMBIE;
}

//0x42BCB0
// GOTY 1073: 0042E9B0
void Challenge::SquirrelChew(GridItem* theSquirrel)
{
	const auto chewNs = ScheduledTimeNs(mBoard->mLevelTimeNs, theSquirrel->mStateEndTimeNs);
	theSquirrel->mStateEndTimeNs = Sexy::Deadline::Add(chewNs, Sexy::TicksToNs(RandRangeInt(100, 500)));

	Plant* aPlant = mBoard->GetTopPlantAt(theSquirrel->mGridX, theSquirrel->mGridY, TOPPLANT_EATING_ORDER);
	if (aPlant)
	{
		float aPosX = mBoard->GridToPixelX(theSquirrel->mGridX, theSquirrel->mGridY);
		float aPosY = mBoard->GridToPixelY(theSquirrel->mGridX, theSquirrel->mGridY);
		Effects::AddTodParticle(aPosX + 40, aPosY + 40, aPlant->DrawPlacement().Shifted(1), PARTICLE_WALLNUT_EAT_SMALL, chewNs);

		aPlant->mEatenFlashEndTimeNs = std::max(aPlant->mEatenFlashEndTimeNs, Sexy::Deadline::Add(chewNs, 250'000'000));
	}
}

namespace
{
	// SquirrelFound 四向格步进表（0=左 1=右 2=上 3=下，{dX, dY}）：原四 case
	// 同构增量运算 -> 数据表（i 循环域 0..3 直下标，原 switch 无 default）。
	constexpr int kSquirrelStep[4][2] = {
		{-1, 0},  // 0 左
		{1, 0},   // 1 右
		{0, -1},  // 2 上
		{0, 1},   // 3 下
	};
	static_assert(sizeof(kSquirrelStep) / sizeof(kSquirrelStep[0]) == 4,
		"kSquirrelStep 槽位须与四向同步");
}

//0x42BE10
// GOTY 1073: 0042EB10
bool Challenge::SquirrelFound(GridItem* theSquirrel)
{
	if (theSquirrel->mGridItemState == GRIDITEM_STATE_SQUIRREL_ZOMBIE)
	{
		Zombie* aZombie = mBoard->AddZombieInRow(ZOMBIE_NORMAL, theSquirrel->mGridY, 0);
		if (!aZombie) return false;
		{ aZombie->mX = (mBoard->GridToPixelX(theSquirrel->mGridX, theSquirrel->mGridY)); aZombie->mRootBindingGeneration = 0; }
		mBoard->DisplayAdvice(gStr.ADVICE_SQUIRREL_ZOMBIE, MESSAGE_STYLE_HINT_FAST, ADVICE_NONE);
        return true;
	}
	else
	{
		TodWeightedGridArray aPicks[4];
		int aPickCount = 0;
		for (int i = 0; i < 4; i++)
		{
			// B 形态 -> 常量表（上方 kSquirrelStep）：i 循环域 0..3 直下标
			//（左/右/上/下格子增量）。
			const int* aStep = kSquirrelStep[i];
			int aGridX = theSquirrel->mGridX + aStep[0];
			int aGridY = theSquirrel->mGridY + aStep[1];

			if (!mBoard->GetGridItemAt(GRIDITEM_SQUIRREL, aGridX, aGridY) && mBoard->GetTopPlantAt(aGridX, aGridY, TOPPLANT_EATING_ORDER))
			{
				aPicks[aPickCount].mX = aGridX;
				aPicks[aPickCount].mY = aGridY;
				aPicks[aPickCount].mWeight = 1;
				aPickCount++;
			}
		}

		if (aPickCount > 0)
		{
			TodWeightedGridArray* aGrid = TodPickFromWeightedGridArray(aPicks, aPickCount);

			theSquirrel->mGridItemState =
				aGrid->mX < theSquirrel->mGridX ? GRIDITEM_STATE_SQUIRREL_RUNNING_LEFT :
				aGrid->mX > theSquirrel->mGridX ? GRIDITEM_STATE_SQUIRREL_RUNNING_RIGHT :
				aGrid->mY < theSquirrel->mGridY ? GRIDITEM_STATE_SQUIRREL_RUNNING_UP : GRIDITEM_STATE_SQUIRREL_RUNNING_DOWN;

			theSquirrel->mStateEndTimeNs = static_cast<std::int64_t>(mBoard->mLevelTimeNs)+500'000'000;
			mBoard->MoveGridItem(*theSquirrel, aGrid->mX, aGrid->mY);
		}
		else
		{
			theSquirrel->mGridItemState = GRIDITEM_STATE_SQUIRREL_CAUGHT;
			theSquirrel->mStateEndTimeNs = static_cast<std::int64_t>(mBoard->mLevelTimeNs)+1'000'000'000;

			int aSquirrelsRemaining = SquirrelCountUncaught();
			if (aSquirrelsRemaining)
			{
				SexyString aMessage = Lawn::Pluralize(aSquirrelsRemaining, gStr.ADVICE_SQUIRRELS_ONE_LEFT.c_str(), gStr.ADVICE_SQUIRRELS_LEFT.c_str());
				mBoard->DisplayAdvice(aMessage, MESSAGE_STYLE_HINT_FAST, ADVICE_NONE);
			}
			else
			{
				mBoard->ClearAdvice(ADVICE_NONE);
				SpawnLevelAward(theSquirrel->mGridX, theSquirrel->mGridY);
			}
		}
	}
    return false;
}

//0x42C1B0
bool Challenge::SquirrelUpdateOne(GridItem* theSquirrel)
{
	auto& aCounter = theSquirrel->mStateEndTimeNs;
    const auto nowNs=static_cast<std::int64_t>(mBoard->mLevelTimeNs);

	GridItemState& aState = theSquirrel->mGridItemState;
	if (aState == GRIDITEM_STATE_SQUIRREL_WAITING || aState == GRIDITEM_STATE_SQUIRREL_ZOMBIE)
	{
		if (!mBoard->GetTopPlantAt(theSquirrel->mGridX, theSquirrel->mGridY, TOPPLANT_EATING_ORDER))
		{
            if (SquirrelFound(theSquirrel)) return true;
		}
		if (aCounter <= nowNs)
		{
			if (Rand(2) && aState != GRIDITEM_STATE_SQUIRREL_ZOMBIE)
			{
				aCounter = Sexy::Deadline::Add(ScheduledTimeNs(nowNs, aCounter), 500'000'000);
				theSquirrel->mGridItemState = GRIDITEM_STATE_SQUIRREL_PEEKING;
			}
			else
			{
				SquirrelChew(theSquirrel);
			}
		}
	}

	if (aState >= GRIDITEM_STATE_SQUIRREL_PEEKING && aState <= GRIDITEM_STATE_SQUIRREL_RUNNING_RIGHT && aCounter <= nowNs)
	{
		aState = GRIDITEM_STATE_SQUIRREL_WAITING;
		aCounter = Sexy::Deadline::Add(ScheduledTimeNs(nowNs, aCounter), Sexy::TicksToNs(RandRangeInt(100, 500)));
	}
    return aState == GRIDITEM_STATE_SQUIRREL_CAUGHT && aCounter <= nowNs;
}

//0x42C2C0
void Challenge::SquirrelUpdate()
{
	int remaining = 0;
	GridItem* aGridItem = nullptr;
	for (unsigned gridSlot = 0; gridSlot < BoardState::gridItems.AllocationEnd(); ++gridSlot)
	{
		if (!BoardState::gridItems.IsAllocated(gridSlot))
			continue;
		aGridItem = &BoardState::gridItems[gridSlot];
		if (aGridItem->mGridItemType == GRIDITEM_SQUIRREL)
		{
            if (SquirrelUpdateOne(aGridItem))
                mBoard->FreeGridItem(gridSlot);
            else if (IsUncaughtSquirrel(*aGridItem))
				++remaining;
		}
	}

	mChallengeScore = MAX_SQUIRRELS - remaining;
	mBoard->mProgressMeterWidth = TodAnimateCurve(0, MAX_SQUIRRELS, mChallengeScore, 0, PROGRESS_METER_COUNTER, Curves::Linear);
}

//0x42C340
void Challenge::UpdateRain()
{
	mWeatherTimeNs = Sexy::Deadline::Add(mWeatherTimeNs, Sexy::gUpdateIntervalNs);
	if (mRainCounter.mEndNs < mWeatherTimeNs && !mBoard->mCutScene->IsBeforePreloading())
	{
		const auto dueNs = ScheduledTimeNs(mWeatherTimeNs, mRainCounter.mEndNs);
		const auto birthNs = Effects::animations->mVisualTimeNs - (mWeatherTimeNs - dueNs);
		float aPosX = RandRangeFloat(40.0f, 740.0f);
		float aPosY = RandRangeFloat(90.0f, 240.0f);
		Reanimation* aSplashReanim = Effects::NewReanimationPtr(aPosX, aPosY, BoardDrawPlacement::GroundRow(0, 0), REANIM_RAIN_SPLASH, birthNs);
		aSplashReanim->mReanimationHolder->InsertIndependent(Effects::ReanimationGetID(aSplashReanim));
        // HD impact textures already include 100/255 opacity. Keep the original RNG sequence.
        (void)RandRangeInt(100, 200);
		float aScale = RandRangeFloat(0.7f, 1.2f);
		aSplashReanim->mOverlayMatrix.m00 = aScale;
		aSplashReanim->mOverlayMatrix.m11 = aScale;

		aPosX = RandRangeFloat(40.0f, 740.0f);
		aPosY = RandRangeFloat(290.0f, 410.0f);
		Effects::animations->InsertIndependent(
		    Effects::NewReanimation(aPosX, aPosY, BoardDrawPlacement::GroundRow(0, 0), REANIM_RAIN_CIRCLE, birthNs));
		(void)RandRangeInt(50, 150);
		aScale = RandRangeFloat(0.7f, 1.1f);
		aSplashReanim->mOverlayMatrix.m00 = aScale;
		aSplashReanim->mOverlayMatrix.m11 = aScale;

		aPosX = RandRangeFloat(40.0f, 740.0f);
		aPosY = RandRangeFloat(450.0f, 580.0f);
		Effects::animations->InsertIndependent(
		    Effects::NewReanimation(aPosX, aPosY, BoardDrawPlacement::GroundRow(0, 0), REANIM_RAIN_SPLASH, birthNs));
		const int alpha = RandRangeInt(100, 200);
        if (App::resolution.height == 600)
            aSplashReanim->mColorOverride = Color(255, 255, 255, alpha);
		aScale = RandRangeFloat(0.7f, 1.2f);
		aSplashReanim->mOverlayMatrix.m00 = aScale;
		aSplashReanim->mOverlayMatrix.m11 = aScale;

        mRainCounter.Arm(dueNs, RandRangeInt(10, 20));
	}
}

//0x42C5C0
void Challenge::LastStandUpdate()
{
	if (mBoard->mNextSurvivalStageCounter.Due(mBoard->mEndSequenceTimeNs) && mChallengeState == STATECHALLENGE_NORMAL && mBoard->mStoreButton->mBtnNoDraw)
	{
		GameButton* aButton = mBoard->mStoreButton;
		aButton->mBtnNoDraw = false;
		aButton->mDisabled = false;

		if (mSurvivalStage == 0)
		{
			aButton->mLabel = gStr.START_ONSLAUGHT;
			aButton->mX = 300;
			aButton->mY = 559;
			aButton->mWidth = 210;
			aButton->mHeight = 46;
		}
		else
		{
			aButton->mLabel = gStr.CONTINUE_ONSLAUGHT;
			aButton->mX = 270;
			aButton->mY = 559;
			aButton->mWidth = 257;
			aButton->mHeight = 46;
		}
	}

	if (mChallengeState == STATECHALLENGE_LAST_STAND_ONSLAUGHT && Lawn::gameScene == SCENE_PLAYING)
		mChallengeStateCounter.mEndNs = Sexy::Deadline::Add(mChallengeStateCounter.mEndNs, Sexy::gUpdateIntervalNs);
}

//0x42C6F0
void Challenge::LastStandCompletedStage()
{
	Lawn::PlaySample(Sexy::SOUND_HUGE_WAVE);
	mChallengeState = STATECHALLENGE_NORMAL;
	mBoard->mSeedBank->RefreshAllPackets();

	Plant* aPlant = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::plants.IsAllocated(poolSlot))
			continue;
		aPlant = &BoardState::plants[poolSlot];
		if (mBoard->IsPlantDeadAt(poolSlot)) continue;
		if (aPlant->mState == STATE_CHOMPER_DIGESTING || aPlant->mState == STATE_COBCANNON_ARMING ||
			aPlant->mState == STATE_MAGNETSHROOM_SUCKING || aPlant->mState == STATE_MAGNETSHROOM_CHARGING)
		{
			if (aPlant->mStateCountdown.Remaining(mBoard->mLevelTimeNs) > 2'000'000'000)
                aPlant->mStateCountdown.Arm(mBoard->mLevelTimeNs, 200);
		}
	}

	SexyString aFlagStr = Lawn::Pluralize(mBoard->GetSurvivalFlagsCompleted(), gStr.ONE_FLAG.c_str(), gStr.COUNT_FLAGS.c_str());
	SexyString aMsg = TodReplaceString(gStr.SUCCESSFULLY_DEFENDED, UiTextPlaceholder::Flags, aFlagStr);
	mBoard->DisplayAdvice(aMsg, MESSAGE_STYLE_BIG_MIDDLE_FAST, ADVICE_NONE);

	mSurvivalStage++;
	mBoard->mLevelComplete = false;
	mBoard->InitZombieWaves();
}

//0x42C9B0
void Challenge::WhackAZombieUpdate()
{
	if (mBoard->mSunMoney > 0 && mBoard->mTutorialState == TUTORIAL_OFF)
	{
		mBoard->SetTutorialState(TUTORIAL_WHACK_A_ZOMBIE_BEFORE_PICK_SEED);
		mBoard->mTutorialTimer.Arm(mBoard->mBoardUiTimeNs, 1500);
	}
	if (mBoard->mTutorialState == TUTORIAL_WHACK_A_ZOMBIE_BEFORE_PICK_SEED && mBoard->mTutorialTimer.Due(mBoard->mBoardUiTimeNs))
	{
		mBoard->SetTutorialState(TUTORIAL_WHACK_A_ZOMBIE_PICK_SEED);
		mBoard->mTutorialTimer.Arm(mBoard->mBoardUiTimeNs, 400);
	}
	if (mBoard->mTutorialState == TUTORIAL_WHACK_A_ZOMBIE_PICK_SEED && mBoard->mTutorialTimer.Due(mBoard->mBoardUiTimeNs))
	{
		mBoard->SetTutorialState(TUTORIAL_WHACK_A_ZOMBIE_COMPLETED);
	}
}

int Challenge::TreeOfWisdomMouseOn(int theX, int theY)
{
	HitResult aHitResult;
	mBoard->MouseHitTest(theX, theY, &aHitResult);
	return (aHitResult.mObjectType == OBJECT_TYPE_TREE_OF_WISDOM && mBoard->mCursorObject->mCursorType == CURSOR_TYPE_TREE_FOOD);
}

int Challenge::TreeOfWisdomGetSize()
{
	return Lawn::playerInfo->mChallengeRecords[Lawn::GetCurrentChallengeIndex()];
}

//0x42CA30
void Challenge::TreeOfWisdomDraw(Graphics* g)
{
	int aMouseOn = TreeOfWisdomMouseOn(App::widgetManager->mLastMouseX - mBoard->mX, App::widgetManager->mLastMouseY - mBoard->mY);

	Reanimation* aReanimTree = Effects::ReanimationGet(mReanimChallenge);
	aReanimTree->mEnableExtraOverlayDraw = false;
	const Rect& view = App::screenBounds;
	// Ultra uses this same gradient sky; only the backdrop fills the viewport.
	g->DrawImage(Sexy::IMAGE_REANIM_TREE_BG,
		Rect(view.mX - mBoard->mX, view.mY - mBoard->mY, view.mWidth, view.mHeight),
		Rect(0, 0, Sexy::IMAGE_REANIM_TREE_BG->mWidth, Sexy::IMAGE_REANIM_TREE_BG->mHeight));
	for (int i = 0; i < 6; i++)
	{
		Effects::ReanimationGet(mReanimClouds[i])->Draw(g);
	}

	int aHeight = TreeOfWisdomGetSize();
	if (aMouseOn)
	{
		aReanimTree->mExtraOverlayColor = Color(255, 255, 255, aHeight < 18 ? 128 : 48);
		aReanimTree->mEnableExtraOverlayDraw = true;
	}
	else
	{
		aReanimTree->mEnableExtraOverlayDraw = false;
	}
	aReanimTree->DrawRanges(g, ReanimRanges::treeofWisdom::Trunk);  // 绘制树干

	aReanimTree->mEnableExtraOverlayDraw = false;
	aReanimTree->DrawRanges(g, ReanimRanges::treeofWisdom::Soil);  // 绘制土地

	if (aMouseOn)
	{
		aReanimTree->mExtraOverlayColor = Color(255, 255, 255, 32);
		aReanimTree->mEnableExtraOverlayDraw = true;
	}
	else
	{
		aReanimTree->mEnableExtraOverlayDraw = false;
	}
	aReanimTree->DrawRanges(g, ReanimRanges::treeofWisdom::Roots);  // 绘制根部

	if (mChallengeState == STATECHALLENGE_TREE_GIVE_WISDOM || mChallengeState == STATECHALLENGE_TREE_BABBLING)
	{
		int aPosX, aPosY;
		if (aHeight < 7)
		{
			aPosX = 400;
			aPosY = 152;
		}
		else if (aHeight < 12)
		{
			aPosX = 395;
			aPosY = 60;
		}
		else
		{
			aPosX = 390;
			aPosY = 52;
		}

		ReanimSprites::SpeechBubble2.Draw(g, aPosX, aPosY);
		SexyString aText = EntityTreeOfWisdomText(mTreeOfWisdomTalkIndex);
		TodDrawStringWrapped(g, aText, Rect(aPosX + 25, aPosY + 6, 233, 144), Sexy::FONT_BRIANNETOD16, Color::Black, DS_ALIGN_CENTER_VERTICAL_MIDDLE);
	}

	int aCurSize = aHeight;
	float aScale = 1.0f;
	if (mChallengeState == STATECHALLENGE_TREE_JUST_GREW)
	{
		if (mChallengeStateCounter.Remaining(mStateTimeNs) > Sexy::TicksToNs(30))
		{
			aCurSize--;
		}
		aScale = TodAnimateCurveNs(550'000'000, 200'000'000, mChallengeStateCounter.Remaining(mStateTimeNs), 1.0f, 1.2f, Curves::Bounce);
	}
	if (aCurSize >= 50)
	{
		SexyString aSizeStr = TodReplaceNumberString(gStr.TREE_OF_WISDOM_HIEGHT, UiTextPlaceholder::Height, aCurSize);
		float aStrWidth = Sexy::FONT_HOUSEOFTERROR16->StringWidth(aSizeStr) * aScale;
		float aStrHeight = Sexy::FONT_HOUSEOFTERROR16->mAscent * aScale;

		SexyTransform2D aMatrix;
		TodScaleTransformMatrix(aMatrix, 400.0f - aStrWidth * 0.5f, 20.0f + aStrHeight * 0.5f, aScale, aScale);
		aMatrix.m02 += g->mTransX;
		aMatrix.m12 += g->mTransY;
		TodDrawStringMatrix(g, Sexy::FONT_HOUSEOFTERROR16, aMatrix, aSizeStr, Color(255, 255, 255));
	}
}

//0x42CEE0
void Challenge::TreeOfWisdomInit()
{
	ReanimatorEnsureDefinitionLoaded(REANIM_TREEOFWISDOM, true);
	Reanimation* aReanimTree = Effects::NewReanimationPtr(0.5f, 0.5f, BoardDrawPlacement::BeforeBackdrop(), REANIM_TREEOFWISDOM, static_cast<std::int64_t>(mBoard->mLevelTimeNs));
	aReanimTree->SetTruncateDisappearingFramesAll( false);
	mReanimChallenge = Effects::ReanimationGetID(aReanimTree);

	int aTreeSize = ClampInt(TreeOfWisdomGetSize(), 1, 50);
	aReanimTree->PlayReanim(aGrowLayers[aTreeSize - 1], REANIM_PLAY_ONCE_AND_HOLD, 0ms, 18.0f);
	// The original clamped size cannot enter its size-zero introduction branch.
	// Returning to the garden displays the completed tree; food plays growth.
	aReanimTree->Seek(990);

	for (int i = 0; i < 6; i++)
	{
		static constexpr ReanimAction aCloudLayers[] = {
			ReanimActions::TreeOfWisdomClouds::Cloud1, ReanimActions::TreeOfWisdomClouds::Cloud2, ReanimActions::TreeOfWisdomClouds::Cloud3,
			ReanimActions::TreeOfWisdomClouds::Cloud4, ReanimActions::TreeOfWisdomClouds::Cloud5, ReanimActions::TreeOfWisdomClouds::Cloud6};
		Reanimation* aReanimCloud = Effects::NewReanimationPtr(0, 0, BoardDrawPlacement::BeforeBackdrop(), REANIM_TREEOFWISDOM_CLOUDS, static_cast<std::int64_t>(mBoard->mLevelTimeNs));
		aReanimCloud->PlayReanim(aCloudLayers[i], REANIM_PLAY_ONCE_AND_HOLD, 0ms, 0);
		mReanimClouds[i] = Effects::ReanimationGetID(aReanimCloud);

		int aCloudCounter = RandRangeInt(-6000, 2000);
		mCloudsCounter[i].Arm(mWeatherTimeNs, aCloudCounter);
		if (aCloudCounter < 0)
		{
			aReanimCloud->Seek(-aCloudCounter, 6000);
			aReanimCloud->ApplyRate(0.4f); // 1073: pool update plus explicit cloud update.
			mCloudsCounter[i].Arm(mWeatherTimeNs, 0);
		}
		else
		{
			aReanimCloud->ApplyRate(0.0f);
		}
	}

	mChallengeState = STATECHALLENGE_TREE_WAITING_TO_BABBLE;
	mChallengeStateCounter.Arm(mStateTimeNs, RandRangeInt(700, 1500));
}

//0x42D1F0
// GOTY @Patoke: 0x42FF00
void Challenge::TreeOfWisdomGrow()
{
	const auto nowNs = static_cast<std::int64_t>(mBoard->mLevelTimeNs);
	Reanimation* aTree = Effects::ReanimationGet(mReanimChallenge);
	aTree->PrepareTimeAt(nowNs);
	Lawn::playerInfo->mChallengeRecords[Lawn::GetCurrentChallengeIndex()]++;
	int aTreeSize = TreeOfWisdomGetSize();
	aTree->PlayReanim(aGrowLayers[ClampInt(aTreeSize, 1, 51) - 1], REANIM_PLAY_ONCE_AND_HOLD, 0ms, 8.0f);
	Lawn::PlayFoley(FOLEY_PLANTGROW);

	if (aTreeSize > 1)
	{
		mChallengeState = STATECHALLENGE_TREE_JUST_GREW;
		mChallengeStateCounter.Arm(mStateTimeNs, 120);
	}
	else
	{
		mChallengeState = STATECHALLENGE_NORMAL;
	}

	if (aTreeSize == 100) // @Patoke: add achievement
		ReportAchievement::GiveAchievement(ToweringWisdom, true);
}

//0x42D360
void Challenge::TreeOfWisdomFertilize()
{
	GridItem* aTreeFood = mBoard->AddGridItem(GRIDITEM_ZEN_TOOL, 0, 0);
	aTreeFood->mPosX = 340.0f;
	aTreeFood->mPosY = 300.0f;
	Reanimation* aReanim = Effects::NewReanimationPtr(340.0f, 300.0f, BoardDrawPlacement::BeforeBackdrop(), REANIM_TREEOFWISDOM_TREEFOOD, Effects::animations->mVisualTimeNs);
	// Tree food is a GridItem too: retail advances it in both the effect
	// pool and GridItem::Update. Encode those two passes in its playback rate.
	aReanim->ApplyRate(aReanim->mAnimRate * 2.0f);
	aReanim->ChangeLoopType(REANIM_PLAY_ONCE_AND_HOLD);
	aTreeFood->mGridItemReanimID = Effects::ReanimationGetID(aReanim);
	aReanim->mReanimationHolder->InsertIndependent(aTreeFood->mGridItemReanimID);
	aTreeFood->mGridItemState = GRIDITEM_STATE_ZEN_TOOL_FERTILIZER;

	Lawn::PlayFoley(FOLEY_FERTILIZER);
	Lawn::playerInfo->mPurchases[STORE_ITEM_TREE_FOOD]--;
	mChallengeState = STATECHALLENGE_NORMAL;
	mBoard->ClearCursor();
}

//0x42D480
void Challenge::TreeOfWisdomBabble()
{
	mChallengeState = STATECHALLENGE_TREE_BABBLING;
	mChallengeStateCounter.Arm(mStateTimeNs, 400);

	int aTreeSize = TreeOfWisdomGetSize();
	int aBabbleHit = RandRangeInt(0, 2);
	if (aTreeSize <= 1)
	{
		mTreeOfWisdomTalkIndex = 600;
	}
	else if (aBabbleHit == 0 && aTreeSize >= 5)
	{
		mTreeOfWisdomTalkIndex = 500;
	}
	else if (aBabbleHit == 1)
	{
		mTreeOfWisdomTalkIndex = RandRangeInt(101, 110);
	}
	else
	{
		mTreeOfWisdomTalkIndex = Rand(5) + (aTreeSize < 12 ? 201 : aTreeSize < 50 ? 301 : 401);
	}
}

namespace
{
// 树高里程碑→智慧串索引表（B 形态；精确匹配支逐值入表）：
// 命中 → kTreeWisdomMilestoneTalk；超过最大里程碑 → 1100；其余 → ClampInt(树高-1, 1, 49)
// （后两者为原表外/else 支，见调用点）。
constexpr int kTreeWisdomMilestoneSize[3] = { 100, 500, 1000 };
constexpr int kTreeWisdomMilestoneTalk[3] = { 800, 900, 1000 };
static_assert(sizeof(kTreeWisdomMilestoneSize) / sizeof(kTreeWisdomMilestoneSize[0]) == 3 &&
	sizeof(kTreeWisdomMilestoneTalk) / sizeof(kTreeWisdomMilestoneTalk[0]) == 3,
	"树高里程碑表须为 3 槽（100/500/1000）");
}  // namespace

//0x42D530
void Challenge::TreeOfWisdomGiveWisdom()
{
	mChallengeState = STATECHALLENGE_TREE_GIVE_WISDOM;
	mChallengeStateCounter.Arm(mStateTimeNs, 1000);

	int aTreeSize = TreeOfWisdomGetSize();
	// B 形态 -> 里程碑表（上方 kTreeWisdomMilestoneSize/kTreeWisdomMilestoneTalk）；
	// 超里程碑（>1000 → 1100）与常规支（ClampInt）表外保留
	mTreeOfWisdomTalkIndex = -1;
	for (int i = 0; i < 3; i++)
	{
		if (aTreeSize == kTreeWisdomMilestoneSize[i])
		{
			mTreeOfWisdomTalkIndex = kTreeWisdomMilestoneTalk[i];
			break;
		}
	}
	if (mTreeOfWisdomTalkIndex == -1)
	{
		mTreeOfWisdomTalkIndex = aTreeSize > kTreeWisdomMilestoneSize[2] ? 1100 : ClampInt(aTreeSize - 1, 1, 49);
	}
}

//0x42D5C0
void Challenge::TreeOfWisdomSayRepeat()
{
	int aTreeSize = TreeOfWisdomGetSize();
	if (aTreeSize >= 100 && Rand(47) == 0)
	{
		mTreeOfWisdomTalkIndex = 800;
	}
	else if (aTreeSize >= 500 && Rand(47) == 0)
	{
		mTreeOfWisdomTalkIndex = 900;
	}
	else if (aTreeSize >= 1000 && Rand(47) == 0)
	{
		mTreeOfWisdomTalkIndex = 1000;
	}
	else
	{
		mTreeOfWisdomTalkIndex = RandRangeInt(2, ClampInt(aTreeSize, 3, 49) - 1);
	}

	mChallengeStateCounter.Arm(mStateTimeNs, 600);
}

void Challenge::TreeOfWisdomToolUpdate(GridItem* theZenTool)
{
	Reanimation* aReanim = Effects::ReanimationTryToGet(theZenTool->mGridItemReanimID);
	if (aReanim && aReanim->mLoopCount > 0)
	{
		TreeOfWisdomGrow();
		mBoard->FreeGridItem(BoardState::gridItems.IndexOf(theZenTool));
	}
}

//0x42D680
void Challenge::TreeOfWisdomUpdate()
{
	const auto nowNs = static_cast<std::int64_t>(mBoard->mLevelTimeNs);
	Reanimation* aTree = Effects::ReanimationGet(mReanimChallenge);
	aTree->PrepareTimeAt(nowNs);
	GridItem* aGridItem = nullptr;
	for (unsigned gridSlot = 0; gridSlot < BoardState::gridItems.AllocationEnd(); ++gridSlot)
	{
		if (!BoardState::gridItems.IsAllocated(gridSlot))
			continue;
		aGridItem = &BoardState::gridItems[gridSlot];
		TreeOfWisdomToolUpdate(aGridItem);
	}

	if (Lawn::gameScene == SCENE_PLAYING && mChallengeStateCounter.Pending(mStateTimeNs))
	{
		mStateTimeNs = Sexy::Deadline::Add(mStateTimeNs, Sexy::gUpdateIntervalNs);
	}
	if (mChallengeStateCounter.Due(mStateTimeNs))
	{
		if (mChallengeState == STATECHALLENGE_TREE_JUST_GREW)
		{
			TreeOfWisdomGiveWisdom();
		}
		else if (mChallengeState == STATECHALLENGE_TREE_WAITING_TO_BABBLE)
		{
			TreeOfWisdomBabble();
		}
		else if (mChallengeState == STATECHALLENGE_TREE_BABBLING || mChallengeState == STATECHALLENGE_TREE_GIVE_WISDOM)
		{
			if (mTreeOfWisdomTalkIndex == 500)
			{
				TreeOfWisdomSayRepeat();
			}
			else
			{
				mChallengeState = STATECHALLENGE_TREE_WAITING_TO_BABBLE;
				mChallengeStateCounter.Arm(mStateTimeNs, RandRangeInt(700, 1000));
			}
		}
	}

	mWeatherTimeNs = Sexy::Deadline::Add(mWeatherTimeNs, Sexy::gUpdateIntervalNs);
	for (int i = 5; i >= 0; i--) // Off by one error!
	{
		Reanimation* aReanimCloud = Effects::ReanimationGet(mReanimClouds[i]);
		aReanimCloud->PrepareTimeAt(nowNs);
		if (mCloudsCounter[i].mEndNs > 0)
		{
			if (mCloudsCounter[i].Due(mWeatherTimeNs))
			{
				mCloudsCounter[i].mEndNs = 0;
				aReanimCloud->mLoopCount = 0;
				aReanimCloud->Seek(0);
				aReanimCloud->ApplyRate(0.4f); // 1073: pool update plus explicit cloud update.
			}
		}
		else if (aReanimCloud->mLoopCount > 0)
		{
			mCloudsCounter[i].Arm(mWeatherTimeNs, RandRangeInt(2000, 4000));
		}

		if (aReanimCloud->UpdateAt(nowNs, Sexy::gUpdateIntervalNs))
			Effects::ReleaseOwnedReanimation(mReanimClouds[i]);
	}
}

//0x42D7E0
void Challenge::TreeOfWisdomLeave()
{
	GridItem* aGridItem = nullptr;
	for (unsigned gridSlot = 0; gridSlot < BoardState::gridItems.AllocationEnd(); ++gridSlot)
	{
		if (!BoardState::gridItems.IsAllocated(gridSlot))
			continue;
		aGridItem = &BoardState::gridItems[gridSlot];
		if (aGridItem->mGridItemType == GRIDITEM_ZEN_TOOL)
		{
			TreeOfWisdomGrow();
			mBoard->FreeGridItem(gridSlot);
		}
	}
}

//0x42D830
void Challenge::TreeOfWisdomNextGarden()
{
	TreeOfWisdomLeave();
	Lawn::KillBoard();
	Lawn::PreNewGame(GAMEMODE_LIMBO_ZEN_GARDEN, false);
}

//0x42D8C0
void Challenge::TreeOfWisdomOpenStore()
{
	TreeOfWisdomLeave();
	StoreScreen* aStore = UI::ShowStoreScreen();
	aStore->mBackButton->mLabel = gStr.STORE_BACK_TO_GAME;
	aStore->mPage = STORE_PAGE_ZEN2;
	aStore->WaitForResult(true);
	Lawn::music->MakeSureMusicIsPlaying(MUSIC_TUNE_ZEN_GARDEN);
}

//0x42D9A0
void Challenge::TreeOfWisdomTool(int theMouseX, int theMouseY)
{
	if (TreeOfWisdomMouseOn(theMouseX, theMouseY))
	{
		TreeOfWisdomFertilize();
	}

	mBoard->ClearCursor();
}

//0x42D9E0
int Challenge::TreeOfWisdomHitTest(int theX, int theY, HitResult* theHitResult)
{
	Rect aTreeRect;
	int aTreeSize = TreeOfWisdomGetSize();
	// GOTY 1073 (00430710): x, y, width, height; y and width were transposed.
	if (aTreeSize <= 1)			aTreeRect = Rect(310, 275, 175, 175);
	else if (aTreeSize < 7)		aTreeRect = Rect(290, 255, 205, 195);
	else if (aTreeSize < 12)	aTreeRect = Rect(290, 215, 205, 225);
	else						aTreeRect = Rect(280, 155, 225, 305);

	if (aTreeRect.Contains(theX, theY))
	{
		theHitResult->mObject = nullptr;
		theHitResult->mObjectType = OBJECT_TYPE_TREE_OF_WISDOM;
		return true;
	}
	else
	{
		theHitResult->mObject = nullptr;
		theHitResult->mObjectType = OBJECT_TYPE_NONE;
		return false;
	}
}

//0x42DA90
int Challenge::TreeOfWisdomCanFeed()
{
	if (mChallengeState == STATECHALLENGE_TREE_JUST_GREW)
		return false;

	GridItem* aGridItem = nullptr;
	for (unsigned gridSlot = 0; gridSlot < BoardState::gridItems.AllocationEnd(); ++gridSlot)
	{
		if (!BoardState::gridItems.IsAllocated(gridSlot))
			continue;
		aGridItem = &BoardState::gridItems[gridSlot];
		if (aGridItem->mGridItemType == GRIDITEM_ZEN_TOOL)
		{
			return false;
		}
	}

	return true;
}
