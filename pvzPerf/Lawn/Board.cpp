#include <time.h>
#include <type_traits>
#include <functional>
#include <optional>
#include <memory>
#include <stdexcept>
#include <bit>
#include <initializer_list>
#include <ranges>
#include "ZenGarden.h"
#include "LandscapeHud.h"
#include "Sexy.TodLib/generated/SceneAtlasData.h"
#include "GardenHudLayout.h"
#include "BoardInclude.h"
#include "graphics/DDInterface.h"
#include "graphics/GameViewport.h"
#include "graphics/Image.h"
#include "PlantFlags.h"
#include "ZombieFlags.h"
#include "LawnCommon.h"
#include "System/Music.h"
#include "System/SaveGame.h"
#include "Widget/LawnDialog.h"
#include "System/PlayerInfo.h"
#include "System/PoolEffect.h"
#include "System/PopDRMComm.h"
#include "Sexy.TodLib/generated/EntityStrings.h"  // 动态键实体表（阶段 3）
#include "System/TypingCheck.h"
#include "Widget/StoreScreen.h"
#include "Widget/AwardScreen.h"
#include "Widget/ChallengeScreen.h"
#include "Sexy.TodLib/TodDebug.h"
#include "Sexy.TodLib/TodFoley.h"
#include "Widget/SeedChooserScreen.h"
#include "Widget/SeedChooserLayout.h"
#include "Sexy.TodLib/Attachment.h"
#include "Sexy.TodLib/Reanimator.h"
#include "widget/Dialog.h"
#include "misc/MTRand.h"
#include "misc/FrameCounterMath.h"
#include "Sexy.TodLib/TodParticle.h"
#include "Sexy.TodLib/EffectSystem.h"
#include "Sexy.TodLib/TodStringFile.h"
#include "graphics/ImageFont.h"
#include "sound/BassLoader.h"
#include "sound/SoundManager.h"
#include "widget/ButtonWidget.h"
#include "widget/WidgetManager.h"
#include "sound/SoundInstance.h"

#include "Widget/AchievementsWidget.h"
#include <chrono>
#include <vector>

// 命名污染审计：BoardIntervalFps 仅本 TU 使用，自 misc/FrameCounterMath.h 下沉（内部链接）。
namespace Sexy::FrameCounterMath
{
// 1073 0041D859: FILD frame delta; FMUL 1000.0; FADD 500.0; FIDIV elapsed;
// FSTP float. The caller retains the original signed elapsed > 10000 gate.
static constexpr float BoardIntervalFps(std::int32_t draws, std::int32_t elapsed) {
    return static_cast<float>((static_cast<double>(draws) * 1000.0 + 500.0) / elapsed);
}
}


//#define SEXY_MEMTRACE


namespace
{
// Only slot allocation is optional. Initialization failures still unwind
// the reserved actor and propagate to the level owner.
unsigned TryAllocateActor(auto& pool)
{
    try
    {
        return pool.Alloc();
    }
    catch (const std::bad_alloc&)
    {
        return pool.InvalidID;
    }
}

namespace MeterText
{
	int tag = -1;
	int score = 0;
	SexyString label;
}

namespace LevelText
{
	GameMode mode = GameMode::NUM_GAME_MODES;
	int level = 0;
	int progress = 0;
	SexyString label;
}
}

namespace BoardState
{
    std::array<Zombie::ZomBossState, ZOMBOSS_CAPACITY> zomBossStates;
    Plant::MagnetPool magnetItems;
    ObjectPool<GARDEN_GIFT_CAPACITY, Objects<PottedPlant>::Column> giftPlants;
    ActorPool<Plant, PLANT_POOL_CAPACITY> plants;
    ActorPool<Zombie, ZOMBIE_POOL_CAPACITY> zombies;
    ObjectPool<PROJECTILE_POOL_CAPACITY, Objects<Projectile>::Column> projectiles;
    PickupPool pickups;
    GridItemPool gridItems;
    ObjectPool<LAWNMOWER_POOL_CAPACITY, Objects<LawnMower>::Column> lawnMowers;
    std::uint16_t zombiesOnScreen;
    int sunBeingCollected;
    std::array<int, SEEDBANK_MAX> upgradePrices;
    bool upgradePricesValid;

    static unsigned actorActionDepth = 0;

    ActorAction::ActorAction() noexcept
    {
        ++actorActionDepth;
    }

    void ActorAction::FinishActor(bool ownerDied) const
    {
        if (actorActionDepth != 1 || (!ownerDied && !plants.HasPending() && !zombies.HasPending()))
            return;

        ReleaseDeadPlants(*UI::board);
        ReleaseDeadZombies(*UI::board);
    }

    ActorAction::~ActorAction()
    {
        FinishActor();
        --actorActionDepth;
    }

    void Initialize()
    {
        auto board = std::unique_ptr<Board>(new Board());
        Initialize(*board);
        board.release();
    }

    void Initialize(Board& board)
    {
        if (UI::board)
            throw std::logic_error("A level is already active");

        UI::board = &board;
        try
        {
            MeterText::tag = -1;
            LevelText::mode = GameMode::NUM_GAME_MODES;
            board.RebuildPlantCellBucket();
            board.RebuildZombieRowBucket();
            board.ResetGridItemIndexes();
            Effects::FreeAll();
            Effects::animations->mPlantBodies = &plants.bodies;
            Effects::animations->mZombieBodies = &zombies.bodies;
            Effects::animations->mPickupBodies = &pickups.bodies;
            board.InitializeLevel();
        }
        catch (...)
        {
            Release(board);
            throw;
        }
    }

    void Release(Board& board)
    {
        if (UI::board && UI::board != &board)
            return;
        if (board.mWidgetManager)
            board.mWidgetManager->CancelTouches(&board);
        board.DisposeTouchState();
        board.ClearSceneAnimationReferences();
        if (board.mCutScene)
            board.mCutScene->mVisualParticleIDs.clear();

        board.ClearPickups();
        zombies.Clear();
        plants.Clear();
        if (Effects::animations)
        {
            Effects::animations->mPlantBodies = nullptr;
            Effects::animations->mZombieBodies = nullptr;
            Effects::animations->mPickupBodies = nullptr;
        }
        board.ClearProjectiles();
        board.ClearLawnMowers();
        board.ClearGridItems();
        for (auto& slots : pickups.mDrawSlots)
            slots.clear();
        while (giftPlants.Size())
            giftPlants.Free(giftPlants.AllocationEnd() - 1);
        while (magnetItems.Size())
            magnetItems.Free(magnetItems.AllocationEnd() - 1);
        zomBossStates = {};
        upgradePrices = {};
        upgradePricesValid = false;
        zombiesOnScreen = 0;
        UI::board = nullptr;
    }

    void Release(ReleaseMode mode)
    {
        auto* board = UI::board;
        if (!board)
            return;
        if (mode == ReleaseMode::Switch)
            board->DisposeBoard();

        // The widget can outlive the level when a nested dialog holds it.
        Release(*board);
        if (mode == ReleaseMode::Switch)
            Effects::FreeAll();
        App::widgetManager->RemoveWidget(board);
        if (mode == ReleaseMode::Switch)
            App::SafeDeleteWidget(board);
        else
            delete board;
    }
}

//0x407B50
// GOTY @Patoke: 0x40A3C0
Board::Board() = default;

void Board::InitializeLevel()
{
    mPoolIntroVisual = true;
    mLandscapeHud = LandscapeHud::Enabled();
	mBoardRandSeed = Lawn::randomSeed;
	if (Lawn::IsSurvivalMode())
	{
		mBoardRandSeed = Rand();
	}
	mCoinBankFadeCount.Arm(mBoardUiTimeNs, 0);
	mLevel = 0;
	mCursorObject = new CursorObject();
	mCursorPreview = new CursorPreview();
	mSeedBank = new SeedBank();
	mCutScene = new CutScene();
	mSpecialGraveStoneX = -1;
	mSpecialGraveStoneY = -1;
	for (int i = 0; i < MAX_GRID_SIZE_X; i++)
	{
		for (int j = 0; j < MAX_GRID_SIZE_Y; j++)
		{
			mGridSquareType[i][j] = GridSquareType::GRIDSQUARE_GRASS;
			mGridCelLook[i][j] = Rand(20);
			mGridCelOffset[i][j][0] = Rand(10) - 5;
			mGridCelOffset[i][j][1] = Rand(10) - 5;
		}

		for (int k = 0; k < MAX_GRID_SIZE_Y + 1; k++)
		{
			mGridCelFog[i][k] = 0;
		}
	}
	mFogOffset = 0.0f;
	mSunCountDown.Arm(mFieldTimeNs, 0);
	mShakeCounter.Arm(mBoardUiTimeNs, 0);
	mShakeAmountX = 0;
	mShakeAmountY = 0;
	mPaused = false;
	mLevelAwardSpawned = false;
	mFlagRaiseCounter.Arm(mFieldTimeNs, 0);
	mIceTrapCounter.Arm(mFieldTimeNs, 0);
	mLevelComplete = false;
	mBoardFadeOutCounter.Arm(mEndSequenceTimeNs, -1);
	mNextSurvivalStageCounter.Arm(mEndSequenceTimeNs, 0);
	mScoreNextMowerCounter.Arm(mEndSequenceTimeNs, 0);
	mProgressMeterWidth = 0;
	mPoolSparklyParticleID = ParticleClusterID::PARTICLECLUSTERID_NULL;
    std::fill_n(mIceParticleID, MAX_GRID_SIZE_Y, PARTICLECLUSTERID_NULL);
	mFogBlownCountDown.Arm(mFieldTimeNs, 0);
	mFwooshCountDown.Arm(mFieldTimeNs, 0);
	mTimeStopEnd.mEndNs = 0;
	mCobCannonCursorEndTimeNs = 0;
	mCobCannonMouseX = 0;
	mCobCannonMouseY = 0;
	mDroppedFirstCoin = false;
	mBonusLawnMowersRemaining = 0;
	mEnableGraveStones = false;
	mHelpIndex = AdviceType::ADVICE_NONE;
	mEffectTimeNs = 0;
	mDrawCount = 0;
	mRiseFromGraveCounter.Arm(mFieldTimeNs, 0);
	mFinalWaveSoundCounter.Arm(mFieldTimeNs, 0);
	mKilledYeti = false;
	mTriggeredLawnMowers = 0;
	mPlayTimeActiveNs = 0;
	mPlayTimeInactiveNs = 0;
	mStartDrawTimeNs = 0;
	mIntervalDrawTimeNs = 0;
	mIntervalDrawCountStart = 0;
	mPreloadTimeNs = 0;
	mGameID = std::time(nullptr);
	mMinFPS = 1000.0f;
	mGravesCleared = 0;
	mPlantsEaten = 0;
	mPlantsShoveled = 0;
	mCoinsCollected = 0;
	mDiamondsCollected = 0;
	mPottedPlantsCollected = 0;
	mChocolateCollected = 0;
	mPeaShooterUsed = false; // @Patoke: added construct
	mCatapultPlantsUsed = false; // @Patoke: added construct
	mLevelCoinsCollected = 0;
	mGargantuarsKillsByCornCob = 0;
	mMushroomAndCoffeeBeansOnly = true; // @Patoke: added construct
	mMushroomsUsed = false; // @Patoke: added construct
	for (int y = 0; y < MAX_GRID_SIZE_Y; y++)
	{
		for (int x = 0; x < 12; x++)
		{
			mFwooshID[y][x] = ReanimationID::REANIMATIONID_NULL;
		}
	}
	mFinalBossKilled = false;
	mPrevMouseX = -1;
	mPrevMouseY = -1;
	mMustacheMode = Cheats::mustacheMode;
	mSuperMowerMode = Cheats::superMowerMode;
	mFutureMode = Cheats::futureMode;
	mPinataMode = Cheats::pinataMode;
	mDanceMode = Cheats::danceMode;
	mDaisyMode = Cheats::daisyMode;
	mSukhbirMode = Cheats::sukhbirMode;
	mShowShovel = false;
	mToolTip = new ToolTipWidget();
	mDebugFont = UI::GetDebugFont()->Duplicate();
	mAdvice = new MessageWidget();
	mBackground = BackgroundType::BACKGROUND_1_DAY;
	mLevelTimeNs = 0;
	mTutorialState = TutorialState::TUTORIAL_OFF;
	mTutorialTimer.Arm(mBoardUiTimeNs, -1);
	mTutorialParticleID = ParticleClusterID::PARTICLECLUSTERID_NULL;
	mChallenge = new Challenge();
	mClip = false;
	mDebugTextMode = DebugTextMode::DEBUG_TEXT_NONE;
	mMenuButton = new GameButton(0);
	mMenuButton->mDrawStoneButton = true;
	mStoreButton = nullptr;
	mIgnoreMouseUp = false;

	if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN || Lawn::gameMode == GameMode::GAMEMODE_TREE_OF_WISDOM)
	{
		mMenuButton->mLabel = gStr.MAIN_MENU_BUTTON;
		mMenuButton->mParentWidget = this;
		mMenuButton->mX = 628;
		mMenuButton->mY = -10;
		mMenuButton->mWidth = 163;
		mMenuButton->mHeight = 46;

		mStoreButton = new GameButton(1);
		mStoreButton->mButtonImage = IMAGE_ZENSHOPBUTTON;
		mStoreButton->mOverImage = IMAGE_ZENSHOPBUTTON_HIGHLIGHT;
		mStoreButton->mDownImage = IMAGE_ZENSHOPBUTTON_HIGHLIGHT;
		mStoreButton->mParentWidget = this;
		mStoreButton->mX = 678;
		mStoreButton->mY = 33;
		mStoreButton->mWidth = IMAGE_ZENSHOPBUTTON->mWidth;
		mStoreButton->mHeight = 40;
	}
	else
	{
		mMenuButton->mLabel = gStr.MENU_BUTTON;
		mMenuButton->mX = 681;
		mMenuButton->mY = -10;
		mMenuButton->mWidth = 117;
		mMenuButton->mHeight = 46;
	}

	if (Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_LAST_STAND)
	{
		mStoreButton = new GameButton(1);
		mStoreButton->mDrawStoneButton = true;
		mStoreButton->mBtnNoDraw = true;
		mStoreButton->mDisabled = true;
	}

	RefreshHudLayout();
}

//0x408670、0x408690
Board::~Board()
{
	delete mAdvice;
	delete mCursorObject;
	delete mCursorPreview;
	delete mSeedBank;
	if (mMenuButton)
	{
		delete mMenuButton;
	}
	if (mStoreButton)
	{
		delete mStoreButton;
	}
	if (mToolTip)
	{
		delete mToolTip;
	}
	if (mDebugFont)
	{
		delete mDebugFont;
	}
	delete mCutScene;
	delete mChallenge;
}

//0x408A70
// GOTY @Patoke: 0x40B320
void Board::DisposeBoard()
{
	if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN)
		Lawn::zenGarden->LeaveGarden();
	if (Lawn::gameMode == GameMode::GAMEMODE_TREE_OF_WISDOM)
		mChallenge->TreeOfWisdomLeave();

	Lawn::soundSystem->StopFoley(FoleyType::FOLEY_RAIN);
	Lawn::zenGarden->mBoard = nullptr;
	CrazyDave::Die();
}

// A scene can release its animations while the board or its widgets survive.
// Forget every non-actor slot before the next scene can reuse it.
void Board::ClearSceneAnimationReferences()
{
    if (mAdvice) mAdvice->ClearReanim();
    if (mCursorObject) mCursorObject->Die();
    if (mCutScene) mCutScene->mZombiesWonReanimID = REANIMATIONID_NULL;
    if (mChallenge)
    {
        mChallenge->mReanimChallenge = REANIMATIONID_NULL;
        std::ranges::fill(mChallenge->mReanimClouds, REANIMATIONID_NULL);
    }
    for (auto& row : mFwooshID)
        std::ranges::fill(row, REANIMATIONID_NULL);
    mFwooshCountDown.mEndNs = 0;
}

//0x408B00
bool Board::AreEnemyZombiesOnScreen()
{
	Zombie* aZombie = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::zombies.IsAllocated(poolSlot))
			continue;
		aZombie = &BoardState::zombies[poolSlot];
		if (IsZombieDeadAt(poolSlot)) continue;
		if (aZombie->mHasHead && !aZombie->IsDeadOrDying() && !aZombie->mMindControlled)
		{
			return true;
		}
	}
	return false;
}

// 1073 0x40B4A0. Row membership alone includes headless and dying zombies.
static bool CountsOnScreen(Zombie& zombie)
{
	return zombie.mHasHead && !zombie.mMindControlled && !zombie.IsDeadOrDying() && zombie.IsOnBoard();
}

// Call before losing the head, changing sides or entering a terminal state.
// The old state prevents a later death from decrementing the count twice.
void Board::ExcludeFromScreenCount(Zombie& zombie)
{
	if (CountsOnScreen(zombie) && BoardState::zombies.IndexOf(&zombie) < ZOMBIE_POOL_CAPACITY)
	{
		TOD_ASSERT(BoardState::zombiesOnScreen > 0);
		--BoardState::zombiesOnScreen;
	}
}

//0x408BF0
int Board::CountUntriggerLawnMowers()
{
	int aCount = 0;
	LawnMower* aLawnMower = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::lawnMowers.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::lawnMowers.IsAllocated(poolSlot))
			continue;
		aLawnMower = &BoardState::lawnMowers[poolSlot];
		if (aLawnMower->mMowerState != LawnMowerState::MOWER_TRIGGERED && aLawnMower->mMowerState != LawnMowerState::MOWER_SQUISHED)
		{
			aCount++;
		}
	}
	return aCount;
}

//0x408C30
void Board::TryToSaveGame()
{
	std::string aFileName = GetSavedGameName(Lawn::gameMode, Lawn::playerInfo->mId);

	if (NeedSaveGame())
	{
		if (mBoardFadeOutCounter.Pending(mEndSequenceTimeNs))
		{
			CompleteEndLevelSequenceForSaving();
			return;
		}

		MkDir(GetAppDataFolder());
		Lawn::music->GameMusicPause(true);
		LawnSaveGame(this, aFileName);
		App::ClearUpdateBacklog();
		SurvivalSaveScore();
	}
}

//0x408DA0
bool Board::NeedSaveGame()
{
	return
		Lawn::gameMode != GameMode::GAMEMODE_LIMBO_ICE &&
		Lawn::gameMode != GameMode::GAMEMODE_INTRO &&
		Lawn::gameMode != GameMode::GAMEMODE_LIMBO_ZEN_GARDEN &&
		Lawn::gameMode != GameMode::GAMEMODE_TREE_OF_WISDOM &&
		Lawn::gameScene == GameScenes::SCENE_PLAYING;
}

void Board::SaveGame(const std::string& theFileName)
{
	LawnSaveGame(this, theFileName);
}

// GOTY @Patoke: 0x40B739
void Board::ResetFPSStats()
{
	unsigned int aTickCount = SexyGetTickCount();
	mStartDrawTimeNs = std::uint64_t(static_cast<std::uint32_t>(aTickCount)) * 1'000'000;
	mIntervalDrawTimeNs = std::uint64_t(static_cast<std::uint32_t>(aTickCount)) * 1'000'000;
	mDrawCount = 1;
	mIntervalDrawCountStart = 1;
}

//0x408DE0
// GOTY @Patoke: 0x40B710
bool Board::LoadGame(const std::string& theFileName)
{
	if (!LawnLoadGame(this, theFileName))
		return false;

	LoadBackgroundImages();
	App::ClearUpdateBacklog();
	ResetFPSStats();
	UpdateLayers();
	return true;
}

namespace
{
bool IsIndexedGridItemCell(int x, int y)
{
	return static_cast<unsigned>(x) < GRID_ITEM_COLUMNS && static_cast<unsigned>(y) < MAX_GRID_SIZE_Y;
}
}

GridItem* Board::FindGridItemInCell(GridItemType theType, int theGridX, int theGridY)
{
	for (auto aSlot = BoardState::gridItems.mCellHeads[theGridY][theGridX]; aSlot >= 0; aSlot = BoardState::gridItems.mCellNext[aSlot])
	{
		auto& aGridItem = BoardState::gridItems[aSlot];
		if (aGridItem.mGridItemType == theType)
			return &aGridItem;
	}
	return nullptr;
}

GridItem* Board::OpenPortalAt(int col, int row, int afterSlot)
{
    if (IsIndexedGridItemCell(col, row))
    {
        for (auto slot = BoardState::gridItems.mCellHeads[row][col]; slot >= 0; slot = BoardState::gridItems.mCellNext[slot])
        {
            auto& item = BoardState::gridItems[slot];
            if (slot > afterSlot && item.IsOpenPortal())
                return &item;
        }
        return nullptr;
    }
    GridItem* item = nullptr;
    for (unsigned gridSlot = 0; gridSlot < BoardState::gridItems.AllocationEnd(); ++gridSlot)
    {
        if (!BoardState::gridItems.IsAllocated(gridSlot))
            continue;
        item = &BoardState::gridItems[gridSlot];
        if (item->mGridX == col && item->mGridY == row && item->IsOpenPortal() &&
            static_cast<int>(gridSlot) > afterSlot)
            return item;
    }
    return nullptr;
}

GridItem* Board::GridItemAtSlot(unsigned slot)
{
    return BoardState::gridItems.IsAllocated(slot) ? &BoardState::gridItems[slot] : nullptr;
}

void Board::SetGridItemCell(unsigned id, bool thePresent)
{
	auto* item = GridItemAtSlot(id);
	if (!item)
		return;
	const auto& theItem = *item;
	if (!IsIndexedGridItemCell(theItem.mGridX, theItem.mGridY))
		return;
	const auto aSlot = static_cast<std::int16_t>(id);
	auto* aLink = &BoardState::gridItems.mCellHeads[theItem.mGridY][theItem.mGridX];
	// Keep the first matching item identical to an ascending pool scan.
	while (*aLink >= 0 && *aLink < aSlot)
		aLink = &BoardState::gridItems.mCellNext[*aLink];
	if (thePresent)
	{
		BoardState::gridItems.mColumns[theItem.mGridY] |= 1u << theItem.mGridX;
		if (*aLink != aSlot)
		{
			BoardState::gridItems.mCellNext[aSlot] = *aLink;
			*aLink = aSlot;
		}
	}
	else if (*aLink == aSlot)
	{
		*aLink = BoardState::gridItems.mCellNext[aSlot];
		if (BoardState::gridItems.mCellHeads[theItem.mGridY][theItem.mGridX] < 0)
			BoardState::gridItems.mColumns[theItem.mGridY] &= ~(1u << theItem.mGridX);
		BoardState::gridItems.mCellNext[aSlot] = -1;
	}
}

GridItem* Board::AddGridItem(GridItemType theType, int theGridX, int theGridY)
{
    if (BoardState::gridItems.Size() == GRID_ITEM_POOL_CAPACITY)
        return nullptr;
	const auto id = BoardState::gridItems.Alloc(*this, theType, theGridX, theGridY);
	auto* aGridItem = GridItemAtSlot(id);
	if (aGridItem)
	{
		if (theType == GRIDITEM_PORTAL_CIRCLE || theType == GRIDITEM_PORTAL_SQUARE)
		{
			// A relocated gate may reuse a lower slot than either existing gate.
			GridItem* gate = nullptr;
			for (unsigned gridSlot = 0; gridSlot < BoardState::gridItems.AllocationEnd(); ++gridSlot)
			{
				if (!BoardState::gridItems.IsAllocated(gridSlot))
					continue;
				gate = &BoardState::gridItems[gridSlot];
				if (gate->mGridItemType == theType)
					gate->mPartnerPortalID = BoardState::gridItems.InvalidID;
			}
		}
		SetGridItemCell(id, true);
	}
	return aGridItem;
}

void Board::MoveGridItem(GridItem& theItem, int theGridX, int theGridY)
{
	const auto id = BoardState::gridItems.IndexOf(&theItem);
	SetGridItemCell(id, false);
	theItem.mGridX = theGridX;
	theItem.mGridY = theGridY;
	SetGridItemCell(id, true);
}

void Board::ResetGridItemIndexes()
{
	for (auto& aRow : BoardState::gridItems.mCellHeads)
		aRow.fill(-1);
	BoardState::gridItems.mCellNext.fill(-1);
	BoardState::gridItems.mColumns = {};
}

//0x408E40
GridItem* Board::GetGridItemAt(GridItemType theGridItemType, int theGridX, int theGridY)
{
	if (IsIndexedGridItemCell(theGridX, theGridY))
	{
		return FindGridItemInCell(theGridItemType, theGridX, theGridY);
	}

	// Some modes and saves can place grid items beyond the lawn.
	GridItem* aGridItem = nullptr;
	for (unsigned gridSlot = 0; gridSlot < BoardState::gridItems.AllocationEnd(); ++gridSlot)
	{
		if (!BoardState::gridItems.IsAllocated(gridSlot))
			continue;
		aGridItem = &BoardState::gridItems[gridSlot];
		if (aGridItem->mGridX == theGridX && aGridItem->mGridY == theGridY && aGridItem->mGridItemType == theGridItemType)
		{
			return aGridItem;
		}
	}
	return nullptr;
}

//0x408E90
GridItem* Board::GetRake()
{
	GridItem* aGridItem = nullptr;
	for (unsigned gridSlot = 0; gridSlot < BoardState::gridItems.AllocationEnd(); ++gridSlot)
	{
		if (!BoardState::gridItems.IsAllocated(gridSlot))
			continue;
		aGridItem = &BoardState::gridItems[gridSlot];
		if (aGridItem->mGridItemType == GridItemType::GRIDITEM_RAKE)
		{
			return aGridItem;
		}
	}
	return nullptr;
}

GridItem* Board::GetCraterAt(int theGridX, int theGridY)
{
	return GetGridItemAt(GridItemType::GRIDITEM_CRATER, theGridX, theGridY);
}

GridItem* Board::GetGraveStoneAt(int theGridX, int theGridY)
{
	return GetGridItemAt(GridItemType::GRIDITEM_GRAVESTONE, theGridX, theGridY);
}

GridItem* Board::NearestLadder(int col, int row)
{
    GridItem* best = nullptr;
    int bestRank = INT_MAX;
    const auto consider = [&](GridItem* ladder)
    {
        const int dy = std::abs(ladder->mGridY - row);
        const int distance = std::max(std::abs(ladder->mGridX - col), dy);
        // The old weight was distance + dy * 0.05. Pool order breaks ties.
        if (distance > 2)
            return;
        const int rank = distance * 20 + dy;
        if (rank < bestRank || (rank == bestRank &&
            BoardState::gridItems.IndexOf(ladder) < BoardState::gridItems.IndexOf(best)))
        {
            best = ladder;
            bestRank = rank;
        }
    };
    // Sparse pools and windows straddling the lawn edge include non-cell items.
    if (BoardState::gridItems.Size() < 25 || !IsIndexedGridItemCell(col - 2, row - 2) ||
        !IsIndexedGridItemCell(col + 2, row + 2))
    {
        GridItem* item = nullptr;
        for (unsigned gridSlot = 0; gridSlot < BoardState::gridItems.AllocationEnd(); ++gridSlot)
        {
            if (!BoardState::gridItems.IsAllocated(gridSlot))
                continue;
            item = &BoardState::gridItems[gridSlot];
            if (item->mGridItemType == GRIDITEM_LADDER)
                consider(item);
        }
    }
    else
    {
        for (int y = row - 2; y <= row + 2; ++y)
            for (int x = col - 2; x <= col + 2; ++x)
                if (auto* ladder = GetLadderAt(x, y))
                    consider(ladder);
    }
    return best;
}

GridItem* Board::GetLadderAt(int theGridX, int theGridY)
{
	return GetGridItemAt(GridItemType::GRIDITEM_LADDER, theGridX, theGridY);
}

bool Board::HasLadderAt(int theGridX, int theGridY)
{
	return GetLadderAt(theGridX, theGridY) != nullptr;
}

GridItem* Board::GetScaryPotAt(int theGridX, int theGridY)
{
	return GetGridItemAt(GridItemType::GRIDITEM_SCARY_POT, theGridX, theGridY);
}

/*
GridItem* Board::GetSquirrelAt(int theGridX, int theGridY)
{
	return GetGridItemAt(GridItemType::GRIDITEM_SQUIRREL, theGridX, theGridY);
}
*/

GridItem* Board::GetZenToolAt(int theGridX, int theGridY)
{
	return GetGridItemAt(GridItemType::GRIDITEM_ZEN_TOOL, theGridX, theGridY);
}

//0x408ED0
bool Board::CanAddGraveStoneAt(int theGridX, int theGridY)
{
	if (mGridSquareType[theGridX][theGridY] != GridSquareType::GRIDSQUARE_GRASS && mGridSquareType[theGridX][theGridY] != GridSquareType::GRIDSQUARE_HIGH_GROUND)
	{
		return false;
	}

	for (auto aSlot = BoardState::gridItems.mCellHeads[theGridY][theGridX]; aSlot >= 0; aSlot = BoardState::gridItems.mCellNext[aSlot])
	{
		const auto& aGridItem = BoardState::gridItems[aSlot];
		if ((aGridItem.mGridItemType == GRIDITEM_GRAVESTONE ||
			 aGridItem.mGridItemType == GRIDITEM_CRATER ||
			 aGridItem.mGridItemType == GRIDITEM_LADDER))
			return false;
	}
	return true;
}

//0x408F40
GridItem* Board::AddALadder(int theGridX, int theGridY)
{
	GridItem* aLadder = AddGridItem(GridItemType::GRIDITEM_LADDER, theGridX, theGridY);
	return aLadder;
}

//0x408F80
GridItem* Board::AddACrater(int theGridX, int theGridY)
{
	GridItem* aCrater = AddGridItem(GridItemType::GRIDITEM_CRATER, theGridX, theGridY);
	return aCrater;
}

GridItem* Board::AddAGraveStone(int theGridX, int theGridY, std::int64_t birthNs)
{
	GridItem* aGraveStone = AddGridItem(GridItemType::GRIDITEM_GRAVESTONE, theGridX, theGridY);
	if (!aGraveStone)
		return nullptr;
	if (birthNs < 0)
		birthNs = static_cast<std::int64_t>(mLevelTimeNs);
	aGraveStone->mStateStartTimeNs = Sexy::Deadline::Add(birthNs, Sexy::TicksToNs(Rand(50)));
	// Before the intro enables runtime graves, scenery is already fully risen.
	// Keep the random draw above so later gameplay RNG is unchanged.
	if (!mEnableGraveStones)
		aGraveStone->mStateStartTimeNs = birthNs - 1'000'000'000;
	return aGraveStone;
}

//0x408FC0
void Board::AddGraveStones(int theGridX, int theCount, MTRand& theLevelRNG)
{
	TOD_ASSERT(theCount <= MAX_GRID_SIZE_Y);

	// 这里姑且加一个原版没有的、对于本列能否生成墓碑的判断
	// 如果没有这个判断，当本列不存在足够多的格子可以放置墓碑时，游戏会卡死
	//GridItem* aGridItem = nullptr;
	//bool aAllowGraveStone[MAX_GRID_SIZE_Y] = { false };
	int aGridAllowGraveStonesCount = 0;
	for (int y = 0; y < MAX_GRID_SIZE_Y; y++)
	{
		if (CanAddGraveStoneAt(theGridX, y))
		{
			aGridAllowGraveStonesCount++;
		}
	}
	theCount = std::min(theCount, aGridAllowGraveStonesCount);

	int i = 0;
	while (i < theCount)
	{
		int aGridY = theLevelRNG.Next((unsigned int)MAX_GRID_SIZE_Y);
		//if (aAllowGraveStone[aGridY])
		//{
		//	aAllowGraveStone[aGridY] = false;
		//	GridItem* aGraveStone = AddAGraveStone(theGridX, aGridY);
		//	++i;
		//}
		// 上述写法虽然效率更高，但当 AddAGraveStone() 函数被修改后，不能保证 aAllowGraveStone 仍然有效
		// 故这里仍然采用如下的原版的写法，仅在上面对 theCount 进行修正
		if (CanAddGraveStoneAt(theGridX, aGridY))
		{
			GridItem* aGraveStone = AddAGraveStone(theGridX, aGridY);
			(void)aGraveStone; // unused
			++i;
		}
	}
}

//0x409050
int Board::GetNumWavesPerFlag()
{
	return (Lawn::IsFirstTimeAdventureMode() && mNumWaves < 10) ? mNumWaves : 10;
}

//0x409080
bool Board::IsFlagWave(int theWaveNumber)
{
	if (Lawn::IsFirstTimeAdventureMode() && mLevel == 1)
		return false;

	int aWavesPerFlag = GetNumWavesPerFlag();
	return theWaveNumber % aWavesPerFlag == aWavesPerFlag - 1;
}

//0x4090F0
void ZombiePickerInitForWave(ZombiePicker* theZombiePicker)
{
	// GOTY 1073 (0040BA20): only reset this wave; 0040BAA0 resets the cumulative array.
	// PickZombieType needs earlier waves' totals for the survival red-eye limit.
	theZombiePicker->mZombieCount = 0;
	theZombiePicker->mZombiePoints = 0;
	memset(theZombiePicker->mZombieTypeCount, 0, sizeof(theZombiePicker->mZombieTypeCount));
}

//0x409170
void ZombiePickerInit(ZombiePicker* theZombiePicker)
{
	ZombiePickerInitForWave(theZombiePicker);
	memset(theZombiePicker->mAllWavesZombieTypeCount, 0, sizeof(theZombiePicker->mAllWavesZombieTypeCount));
}

//0x409240
void Board::PutZombieInWave(ZombieType theZombieType, int theWaveNumber, ZombiePicker* theZombiePicker)
{
	TOD_ASSERT(theWaveNumber < MAX_ZOMBIE_WAVES && theZombiePicker->mZombieCount < MAX_ZOMBIES_IN_WAVE);
	mZombiesInWave[theWaveNumber][theZombiePicker->mZombieCount++] = theZombieType;
	if (theZombiePicker->mZombieCount < MAX_ZOMBIES_IN_WAVE)
	{
		mZombiesInWave[theWaveNumber][theZombiePicker->mZombieCount] = ZombieType::ZOMBIE_INVALID;
	}
	theZombiePicker->mZombiePoints -= GetZombieDefinition(theZombieType).mZombieValue;
	theZombiePicker->mZombieTypeCount[theZombieType]++;
	theZombiePicker->mAllWavesZombieTypeCount[theZombieType]++;
}

//0x409290
void Board::PutInMissingZombies(int theWaveNumber, ZombiePicker* theZombiePicker)
{
	for (ZombieType aZombieType = ZombieType::ZOMBIE_NORMAL; aZombieType < ZombieType::NUM_ZOMBIE_TYPES; aZombieType = (ZombieType)((int)aZombieType + 1))
	{
		if (theZombiePicker->mZombieTypeCount[(int)aZombieType] <= 0 && aZombieType != ZombieType::ZOMBIE_YETI && CanZombieSpawnOnLevel(aZombieType, mLevel))
		{
			PutZombieInWave(aZombieType, theWaveNumber, theZombiePicker);
		}
	}
}

namespace
{
// 模式→关卡总波数表（B 形态；仅非冒险分支查表）：GameMode 直下标；40 = 原兜底 else。
// 表外：冒险 [0]（外层 gZombieWaves 关卡阶梯）、生存 [1..15] 与坚不可摧 [31]
// （= GetNumWavesPerSurvivalStage()，见调用点前置分支）。其余未列模式 = 原链落空 40。
constexpr int kNumWavesPerMode[GameMode::NUM_GAME_MODES] = {
	/* [ 0] GAMEMODE_ADVENTURE  (v2 0) */ 40,
	/* [ 1] GAMEMODE_MINIGAME_BEGHOULED  (v2 4) */ 40,
	/* [ 2] GAMEMODE_MINIGAME_BEGHOULED_TWIST  (v2 5) */ 40,
	/* [ 3] GAMEMODE_MINIGAME_BOBSLED_BONANZA  (v2 7) */ 40,
	/* [ 4] GAMEMODE_MINIGAME_COLUMN  (v2 9) */ 30,
	/* [ 5] GAMEMODE_MINIGAME_FINAL_BOSS  (v2 10) */ 40,
	/* [ 6] GAMEMODE_MINIGAME_INVISIGHOUL  (v2 14) */ 20,
	/* [ 7] GAMEMODE_MINIGAME_LAST_STAND  (v2 15) */ 40,
	/* [ 8] GAMEMODE_MINIGAME_LITTLE_TROUBLE  (v2 16) */ 30,
	/* [ 9] GAMEMODE_MINIGAME_POGO_PARTY  (v2 17) */ 30,
	/* [10] GAMEMODE_MINIGAME_PORTAL_COMBAT  (v2 18) */ 20,
	/* [11] GAMEMODE_MINIGAME_RAINING_SEEDS  (v2 19) */ 40,
	/* [12] GAMEMODE_MINIGAME_SEEING_STARS  (v2 21) */ 40,
	/* [13] GAMEMODE_MINIGAME_SLOT_MACHINE  (v2 23) */ 40,
	/* [14] GAMEMODE_MINIGAME_SPEED  (v2 24) */ 40,
	/* [15] GAMEMODE_MINIGAME_WALLNUT_BOWLING  (v2 28) */ 20,
	/* [16] GAMEMODE_MINIGAME_WALLNUT_BOWLING_2  (v2 29) */ 30,
	/* [17] GAMEMODE_MINIGAME_WAR_AND_PEAS  (v2 30) */ 20,
	/* [18] GAMEMODE_MINIGAME_WAR_AND_PEAS_2  (v2 31) */ 30,
	/* [19] GAMEMODE_MINIGAME_WHACK_A_ZOMBIE  (v2 32) */ 12,
	/* [20] GAMEMODE_MINIGAME_ZOMBIQUARIUM  (v2 34) */ 40,
	/* [21] GAMEMODE_LIMBO_AIR_RAID  (v2 1) */ 20,
	/* [22] GAMEMODE_LIMBO_ART_CHALLENGE_SUNFLOWER  (v2 2) */ 40,
	/* [23] GAMEMODE_LIMBO_ART_CHALLENGE_WALLNUT  (v2 3) */ 40,
	/* [24] GAMEMODE_LIMBO_BIG_TIME  (v2 6) */ 40,
	/* [25] GAMEMODE_LIMBO_BUNGEE_BLITZ  (v2 8) */ 30,
	/* [26] GAMEMODE_LIMBO_GRAVE_DANGER  (v2 11) */ 20,
	/* [27] GAMEMODE_LIMBO_HIGH_GRAVITY  (v2 12) */ 20,
	/* [28] GAMEMODE_LIMBO_ICE  (v2 13) */ 40,
	/* [29] GAMEMODE_LIMBO_RESODDED  (v2 20) */ 40,
	/* [30] GAMEMODE_LIMBO_SHOVEL  (v2 22) */ 30,
	/* [31] GAMEMODE_LIMBO_SQUIRREL  (v2 25) */ 0,
	/* [32] GAMEMODE_LIMBO_STORMY_NIGHT  (v2 26) */ 30,
	/* [33] GAMEMODE_LIMBO_SUNNY_DAY  (v2 27) */ 40,
	/* [34] GAMEMODE_LIMBO_ZEN_GARDEN  (v2 33) */ 0,
	/* [35] GAMEMODE_INTRO  (v2 35) */ 40,
	/* [36] GAMEMODE_PUZZLE_I_ZOMBIE_1  (v2 36) */ 40,
	/* [37] GAMEMODE_PUZZLE_I_ZOMBIE_2  (v2 37) */ 40,
	/* [38] GAMEMODE_PUZZLE_I_ZOMBIE_3  (v2 38) */ 40,
	/* [39] GAMEMODE_PUZZLE_I_ZOMBIE_4  (v2 39) */ 40,
	/* [40] GAMEMODE_PUZZLE_I_ZOMBIE_5  (v2 40) */ 40,
	/* [41] GAMEMODE_PUZZLE_I_ZOMBIE_6  (v2 41) */ 40,
	/* [42] GAMEMODE_PUZZLE_I_ZOMBIE_7  (v2 42) */ 40,
	/* [43] GAMEMODE_PUZZLE_I_ZOMBIE_8  (v2 43) */ 40,
	/* [44] GAMEMODE_PUZZLE_I_ZOMBIE_9  (v2 44) */ 40,
	/* [45] GAMEMODE_PUZZLE_I_ZOMBIE_ENDLESS  (v2 45) */ 40,
	/* [46] GAMEMODE_SCARY_POTTER_1  (v2 46) */ 40,
	/* [47] GAMEMODE_SCARY_POTTER_2  (v2 47) */ 40,
	/* [48] GAMEMODE_SCARY_POTTER_3  (v2 48) */ 40,
	/* [49] GAMEMODE_SCARY_POTTER_4  (v2 49) */ 40,
	/* [50] GAMEMODE_SCARY_POTTER_5  (v2 50) */ 40,
	/* [51] GAMEMODE_SCARY_POTTER_6  (v2 51) */ 40,
	/* [52] GAMEMODE_SCARY_POTTER_7  (v2 52) */ 40,
	/* [53] GAMEMODE_SCARY_POTTER_8  (v2 53) */ 40,
	/* [54] GAMEMODE_SCARY_POTTER_9  (v2 54) */ 40,
	/* [55] GAMEMODE_SCARY_POTTER_ENDLESS  (v2 55) */ 40,
	/* [56] GAMEMODE_SURVIVAL_ENDLESS_STAGE_1  (v2 56) */ 40,
	/* [57] GAMEMODE_SURVIVAL_ENDLESS_STAGE_2  (v2 57) */ 40,
	/* [58] GAMEMODE_SURVIVAL_ENDLESS_STAGE_3  (v2 58) */ 40,
	/* [59] GAMEMODE_SURVIVAL_ENDLESS_STAGE_4  (v2 59) */ 40,
	/* [60] GAMEMODE_SURVIVAL_ENDLESS_STAGE_5  (v2 60) */ 40,
	/* [61] GAMEMODE_SURVIVAL_HARD_STAGE_1  (v2 61) */ 40,
	/* [62] GAMEMODE_SURVIVAL_HARD_STAGE_2  (v2 62) */ 40,
	/* [63] GAMEMODE_SURVIVAL_HARD_STAGE_3  (v2 63) */ 40,
	/* [64] GAMEMODE_SURVIVAL_HARD_STAGE_4  (v2 64) */ 40,
	/* [65] GAMEMODE_SURVIVAL_HARD_STAGE_5  (v2 65) */ 40,
	/* [66] GAMEMODE_SURVIVAL_NORMAL_STAGE_1  (v2 66) */ 40,
	/* [67] GAMEMODE_SURVIVAL_NORMAL_STAGE_2  (v2 67) */ 40,
	/* [68] GAMEMODE_SURVIVAL_NORMAL_STAGE_3  (v2 68) */ 40,
	/* [69] GAMEMODE_SURVIVAL_NORMAL_STAGE_4  (v2 69) */ 40,
	/* [70] GAMEMODE_SURVIVAL_NORMAL_STAGE_5  (v2 70) */ 40,
	/* [71] GAMEMODE_TREE_OF_WISDOM  (v2 71) */ 0,
	/* [72] GAMEMODE_CUSTOM_LEVEL（哨兵；策略层覆写）*/ 10,
};
static_assert(sizeof(kNumWavesPerMode) / sizeof(kNumWavesPerMode[0]) == (int)GameMode::NUM_GAME_MODES,
	"总波数表槽位须与 GameMode 枚举尾同步");

// 模式→波点数倍率表（B 形态；仅非冒险分支查表）：GameMode 直下标；1 = 无倍率（原链落空）。
// 表外：冒险 [0] 的关卡重定向倍率（LittleTrouble/WallnutBowling 4、MiniBoss/StormyNight 3、
// BungeeBlitz 2）次序敏感，保留 if 链（见调用点）。
constexpr int kWavePointsMultPerMode[GameMode::NUM_GAME_MODES] = {
	/* [ 0] GAMEMODE_ADVENTURE  (v2 0) */ 1,
	/* [ 1] GAMEMODE_MINIGAME_BEGHOULED  (v2 4) */ 1,
	/* [ 2] GAMEMODE_MINIGAME_BEGHOULED_TWIST  (v2 5) */ 1,
	/* [ 3] GAMEMODE_MINIGAME_BOBSLED_BONANZA  (v2 7) */ 1,
	/* [ 4] GAMEMODE_MINIGAME_COLUMN  (v2 9) */ 6,
	/* [ 5] GAMEMODE_MINIGAME_FINAL_BOSS  (v2 10) */ 1,
	/* [ 6] GAMEMODE_MINIGAME_INVISIGHOUL  (v2 14) */ 2,
	/* [ 7] GAMEMODE_MINIGAME_LAST_STAND  (v2 15) */ 1,
	/* [ 8] GAMEMODE_MINIGAME_LITTLE_TROUBLE  (v2 16) */ 4,
	/* [ 9] GAMEMODE_MINIGAME_POGO_PARTY  (v2 17) */ 1,
	/* [10] GAMEMODE_MINIGAME_PORTAL_COMBAT  (v2 18) */ 2,
	/* [11] GAMEMODE_MINIGAME_RAINING_SEEDS  (v2 19) */ 1,
	/* [12] GAMEMODE_MINIGAME_SEEING_STARS  (v2 21) */ 1,
	/* [13] GAMEMODE_MINIGAME_SLOT_MACHINE  (v2 23) */ 1,
	/* [14] GAMEMODE_MINIGAME_SPEED  (v2 24) */ 1,
	/* [15] GAMEMODE_MINIGAME_WALLNUT_BOWLING  (v2 28) */ 4,
	/* [16] GAMEMODE_MINIGAME_WALLNUT_BOWLING_2  (v2 29) */ 4,
	/* [17] GAMEMODE_MINIGAME_WAR_AND_PEAS  (v2 30) */ 1,
	/* [18] GAMEMODE_MINIGAME_WAR_AND_PEAS_2  (v2 31) */ 1,
	/* [19] GAMEMODE_MINIGAME_WHACK_A_ZOMBIE  (v2 32) */ 1,
	/* [20] GAMEMODE_MINIGAME_ZOMBIQUARIUM  (v2 34) */ 1,
	/* [21] GAMEMODE_LIMBO_AIR_RAID  (v2 1) */ 1,
	/* [22] GAMEMODE_LIMBO_ART_CHALLENGE_SUNFLOWER  (v2 2) */ 1,
	/* [23] GAMEMODE_LIMBO_ART_CHALLENGE_WALLNUT  (v2 3) */ 1,
	/* [24] GAMEMODE_LIMBO_BIG_TIME  (v2 6) */ 1,
	/* [25] GAMEMODE_LIMBO_BUNGEE_BLITZ  (v2 8) */ 2,
	/* [26] GAMEMODE_LIMBO_GRAVE_DANGER  (v2 11) */ 1,
	/* [27] GAMEMODE_LIMBO_HIGH_GRAVITY  (v2 12) */ 1,
	/* [28] GAMEMODE_LIMBO_ICE  (v2 13) */ 1,
	/* [29] GAMEMODE_LIMBO_RESODDED  (v2 20) */ 1,
	/* [30] GAMEMODE_LIMBO_SHOVEL  (v2 22) */ 2,
	/* [31] GAMEMODE_LIMBO_SQUIRREL  (v2 25) */ 1,
	/* [32] GAMEMODE_LIMBO_STORMY_NIGHT  (v2 26) */ 1,
	/* [33] GAMEMODE_LIMBO_SUNNY_DAY  (v2 27) */ 1,
	/* [34] GAMEMODE_LIMBO_ZEN_GARDEN  (v2 33) */ 1,
	/* [35] GAMEMODE_INTRO  (v2 35) */ 1,
	/* [36] GAMEMODE_PUZZLE_I_ZOMBIE_1  (v2 36) */ 1,
	/* [37] GAMEMODE_PUZZLE_I_ZOMBIE_2  (v2 37) */ 1,
	/* [38] GAMEMODE_PUZZLE_I_ZOMBIE_3  (v2 38) */ 1,
	/* [39] GAMEMODE_PUZZLE_I_ZOMBIE_4  (v2 39) */ 1,
	/* [40] GAMEMODE_PUZZLE_I_ZOMBIE_5  (v2 40) */ 1,
	/* [41] GAMEMODE_PUZZLE_I_ZOMBIE_6  (v2 41) */ 1,
	/* [42] GAMEMODE_PUZZLE_I_ZOMBIE_7  (v2 42) */ 1,
	/* [43] GAMEMODE_PUZZLE_I_ZOMBIE_8  (v2 43) */ 1,
	/* [44] GAMEMODE_PUZZLE_I_ZOMBIE_9  (v2 44) */ 1,
	/* [45] GAMEMODE_PUZZLE_I_ZOMBIE_ENDLESS  (v2 45) */ 1,
	/* [46] GAMEMODE_SCARY_POTTER_1  (v2 46) */ 1,
	/* [47] GAMEMODE_SCARY_POTTER_2  (v2 47) */ 1,
	/* [48] GAMEMODE_SCARY_POTTER_3  (v2 48) */ 1,
	/* [49] GAMEMODE_SCARY_POTTER_4  (v2 49) */ 1,
	/* [50] GAMEMODE_SCARY_POTTER_5  (v2 50) */ 1,
	/* [51] GAMEMODE_SCARY_POTTER_6  (v2 51) */ 1,
	/* [52] GAMEMODE_SCARY_POTTER_7  (v2 52) */ 1,
	/* [53] GAMEMODE_SCARY_POTTER_8  (v2 53) */ 1,
	/* [54] GAMEMODE_SCARY_POTTER_9  (v2 54) */ 1,
	/* [55] GAMEMODE_SCARY_POTTER_ENDLESS  (v2 55) */ 1,
	/* [56] GAMEMODE_SURVIVAL_ENDLESS_STAGE_1  (v2 56) */ 1,
	/* [57] GAMEMODE_SURVIVAL_ENDLESS_STAGE_2  (v2 57) */ 1,
	/* [58] GAMEMODE_SURVIVAL_ENDLESS_STAGE_3  (v2 58) */ 1,
	/* [59] GAMEMODE_SURVIVAL_ENDLESS_STAGE_4  (v2 59) */ 1,
	/* [60] GAMEMODE_SURVIVAL_ENDLESS_STAGE_5  (v2 60) */ 1,
	/* [61] GAMEMODE_SURVIVAL_HARD_STAGE_1  (v2 61) */ 1,
	/* [62] GAMEMODE_SURVIVAL_HARD_STAGE_2  (v2 62) */ 1,
	/* [63] GAMEMODE_SURVIVAL_HARD_STAGE_3  (v2 63) */ 1,
	/* [64] GAMEMODE_SURVIVAL_HARD_STAGE_4  (v2 64) */ 1,
	/* [65] GAMEMODE_SURVIVAL_HARD_STAGE_5  (v2 65) */ 1,
	/* [66] GAMEMODE_SURVIVAL_NORMAL_STAGE_1  (v2 66) */ 1,
	/* [67] GAMEMODE_SURVIVAL_NORMAL_STAGE_2  (v2 67) */ 1,
	/* [68] GAMEMODE_SURVIVAL_NORMAL_STAGE_3  (v2 68) */ 1,
	/* [69] GAMEMODE_SURVIVAL_NORMAL_STAGE_4  (v2 69) */ 1,
	/* [70] GAMEMODE_SURVIVAL_NORMAL_STAGE_5  (v2 70) */ 1,
	/* [71] GAMEMODE_TREE_OF_WISDOM  (v2 71) */ 1,
	/* [72] GAMEMODE_CUSTOM_LEVEL（哨兵；策略层覆写）*/ 1,
};
static_assert(sizeof(kWavePointsMultPerMode) / sizeof(kWavePointsMultPerMode[0]) == (int)GameMode::NUM_GAME_MODES,
	"波点数倍率表槽位须与 GameMode 枚举尾同步");
}  // namespace

// Flags and mode are fixed while building a roster. Counts and the point
// budget change after every pick, including the scripted spawns.
static auto MakeZombieTypePicker(Board& board)
{
	const GameMode mode = Lawn::gameMode;
	const bool survival = Lawn::IsSurvivalMode();
	const bool endless = Lawn::IsSurvivalEndless(mode);
	const bool unrestricted = mode == GAMEMODE_MINIGAME_POGO_PARTY ||
		mode == GAMEMODE_MINIGAME_BOBSLED_BONANZA || mode == GAMEMODE_LIMBO_AIR_RAID;
	const int flags = survival || endless ? board.GetSurvivalFlagsCompleted() : 0;
	const int advance = endless ? TodAnimateCurve(18, 50, flags, 0, 15, Curves::Linear) : 0;
	const int heavyLimit = survival ? TodAnimateCurve(10, 50, flags, 2, 50, Curves::Linear) : 0;
	const int redEyeFlagLimit = survival ? TodAnimateCurve(14, 100, flags, 1, 50, Curves::Linear) : 0;
	const int redEyeTotalLimit = survival ? TodAnimateCurve(10, 110, flags, 1, 50, Curves::Linear) : 0;
	const auto reducedWeight = [flags](ZombieType type, int divisor) {
		const int weight = GetZombieDefinition(type).mPickWeight;
		return TodAnimateCurve(10, 50, flags, weight, weight / divisor, Curves::Linear);
	};
	const int normalWeight = survival ? reducedWeight(ZOMBIE_NORMAL, 10) : 0;
	const int coneWeight = survival ? reducedWeight(ZOMBIE_TRAFFIC_CONE, 4) : 0;

	return [=, &board](int points, int wave, bool flagWave, const ZombiePicker& picker) {
		TodWeightedArray candidates[NUM_ZOMBIE_TYPES];
		int count = 0;
		for (int i = ZOMBIE_NORMAL; i < NUM_ZOMBIE_TYPES; ++i)
		{
			if (!board.mZombieAllowed[i])
				continue;

			const auto type = static_cast<ZombieType>(i);
			const auto& def = GetZombieDefinition(type);
			// Endless bungees bypass the usual wave and point restrictions.
			if (endless && type == ZOMBIE_BUNGEE)
			{
				if (!flagWave)
					continue;
			}
			else if (!unrestricted)
			{
				const int firstWave = endless ? std::max(def.mFirstAllowedWave - advance, 1) : def.mFirstAllowedWave;
				if (wave + 1 < firstWave || points < def.mZombieValue)
					continue;
			}

			int weight = def.mPickWeight;
			if (survival)
			{
				if ((type == ZOMBIE_GARGANTUAR || type == ZOMBIE_ZAMBONI) && picker.mZombieTypeCount[i] >= heavyLimit)
					continue;
				if (type == ZOMBIE_REDEYE_GARGANTUAR)
				{
					if (flagWave ? picker.mZombieTypeCount[i] >= redEyeFlagLimit :
						picker.mAllWavesZombieTypeCount[i] >= redEyeTotalLimit)
						continue;
					if (!flagWave)
						weight = 1000;
				}
				else if (type == ZOMBIE_NORMAL)
					weight = normalWeight;
				else if (type == ZOMBIE_TRAFFIC_CONE)
					weight = coneWeight;
			}
			candidates[count].mItem = i;
			candidates[count].mWeight = weight;
			++count;
		}
		return static_cast<ZombieType>(TodPickFromWeightedArray(candidates, count));
	};
}

//0x40D8A0
ZombieType Board::PickZombieType(int theZombiePoints, int theWaveIndex, ZombiePicker* theZombiePicker)
{
	return MakeZombieTypePicker(*this)(theZombiePoints, theWaveIndex, IsFlagWave(theWaveIndex), *theZombiePicker);
}

//0x4092E0
void Board::PickZombieWaves()
{
	// ====================================================================================================
	// ▲ 设定关卡总波数
	// ====================================================================================================
	if (Lawn::IsAdventureMode())
	{
		if (Lawn::IsWhackAZombieLevel())
		{
			mNumWaves = 8;
		}
		else
		{
			mNumWaves = gZombieWaves[ClampInt(mLevel - 1, 0, 49)];
			if (!Lawn::IsFirstTimeAdventureMode() && !Lawn::IsMiniBossLevel())
			{
				mNumWaves = mNumWaves < 10 ? 20 : mNumWaves + 10;
			}
		}
	}
	else
	{
		// B 形态 -> 常量表（上方 kNumWavesPerMode，GameMode 直下标；40 = 原兜底 else）；
		// 生存/坚不可摧 = GetNumWavesPerSurvivalStage()，异构调用表外前置
		if (Lawn::IsSurvivalMode() || Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_LAST_STAND)
			mNumWaves = GetNumWavesPerSurvivalStage();
		else
			mNumWaves = kNumWavesPerMode[(int)Lawn::gameMode];
	}

	// ====================================================================================================
	// ▲ 一些准备工作
	// ====================================================================================================
	const auto pickZombie = MakeZombieTypePicker(*this);
	ZombiePicker aZombiePicker;
	ZombiePickerInit(&aZombiePicker);
	ZombieType aIntroZombieType = GetIntroducedZombieType();
	TOD_ASSERT(mNumWaves <= MAX_ZOMBIE_WAVES);

	// ====================================================================================================
	// ▲ 遍历每一波并填充每波的出怪列表
	// ====================================================================================================
	for (int aWave = 0; aWave < mNumWaves; aWave++)
	{
		ZombiePickerInitForWave(&aZombiePicker);
		mZombiesInWave[aWave][0] = ZombieType::ZOMBIE_INVALID;

		bool aIsFlagWave = IsFlagWave(aWave);
		bool aIsFinalWave = aWave == mNumWaves - 1;

		if (Lawn::IsBungeeBlitzLevel() && aIsFlagWave)
		{
			// 蹦极闪电战关卡的每大波固定刷出 5 只蹦极僵尸
			for (int _i = 0; _i < 5; _i++)
				PutZombieInWave(ZombieType::ZOMBIE_BUNGEE, aWave, &aZombiePicker);

			if (!aIsFinalWave)
				continue;
		}

		// ------------------------------------------------------------------------------------------------
		// △ 计算该波的僵尸总点数
		// ------------------------------------------------------------------------------------------------
		int& aZombiePoints = aZombiePicker.mZombiePoints;
		// 根据关卡计算本波的基础僵尸点数
		if (Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_LAST_STAND)
		{
			aZombiePoints = (mChallenge->mSurvivalStage * GetNumWavesPerSurvivalStage() + aWave + 10) * 2 / 5 + 1;
		}
		else if (Lawn::IsSurvivalMode() && mChallenge->mSurvivalStage > 0)
		{
			aZombiePoints = (mChallenge->mSurvivalStage * GetNumWavesPerSurvivalStage() + aWave) * 2 / 5 + 1;
		}
		else if (Lawn::IsAdventureMode() && Lawn::HasFinishedAdventure() && mLevel != 5)
		{
			aZombiePoints = aWave * 2 / 5 + 1;
		}
		else
		{
			aZombiePoints = aWave / 3 + 1;
		}

		// 旗帜波的特殊调整
		if (aIsFlagWave)
		{
			int aPlainZombiesNum = std::min(aZombiePoints, 8);
			aZombiePoints *= 2.5f;

			if (Lawn::gameMode != GameMode::GAMEMODE_MINIGAME_WAR_AND_PEAS && Lawn::gameMode != GameMode::GAMEMODE_MINIGAME_WAR_AND_PEAS_2)
			{
				for (int _i = 0; _i < aPlainZombiesNum; _i++)
				{
					PutZombieInWave(ZombieType::ZOMBIE_NORMAL, aWave, &aZombiePicker);
				}
				PutZombieInWave(ZombieType::ZOMBIE_FLAG, aWave, &aZombiePicker);
			}
		}

		// 部分关卡的多倍出怪
		// B 形态 -> 常量表（上方 kWavePointsMultPerMode，GameMode 直下标；1 = 原链落空）；
		// 冒险模式的关卡重定向倍率次序敏感（25/5 级 4 倍 → 小 boss 3 倍 → 40 级 3 倍 → 45 级 2 倍），表外保留 if 链
		if (Lawn::IsAdventureMode())
		{
			if (Lawn::IsLittleTroubleLevel() || Lawn::IsWallnutBowlingLevel())
			{
				aZombiePoints *= 4;
			}
			else if (Lawn::IsMiniBossLevel())
			{
				aZombiePoints *= 3;
			}
			else if (Lawn::IsStormyNightLevel())
			{
				aZombiePoints *= 3;
			}
			else if (Lawn::IsBungeeBlitzLevel())
			{
				aZombiePoints *= 2;
			}
		}
		else
		{
			int aWaveMult = kWavePointsMultPerMode[(int)Lawn::gameMode];
			if (aWaveMult != 1)
			{
				aZombiePoints *= aWaveMult;
			}
		}

		// ------------------------------------------------------------------------------------------------
		// △ 向出怪列表中加入固定刷出的僵尸
		// ------------------------------------------------------------------------------------------------
		// 部分新出现的僵尸会在特定波固定刷出
		if (aIntroZombieType != ZombieType::ZOMBIE_INVALID && aIntroZombieType != ZombieType::ZOMBIE_DUCKY_TUBE)
		{
			bool aSpawnIntro = false;
			if ((aIntroZombieType == ZombieType::ZOMBIE_DIGGER || aIntroZombieType == ZombieType::ZOMBIE_BALLOON))
			{
				if (aWave + 1== 7 || aIsFinalWave)
				{
					aSpawnIntro = true;
				}
			}
			else if (aIntroZombieType == ZombieType::ZOMBIE_YETI)
			{
				if (aWave == mNumWaves / 2 && !Profiles::sawYeti)
				{
					aSpawnIntro = true;
				}
			}
			else if (aWave == mNumWaves / 2 || aIsFinalWave)
			{
				aSpawnIntro = true;
			}

			if (aSpawnIntro)
			{
				PutZombieInWave(aIntroZombieType, aWave, &aZombiePicker);
			}
		}

		// 5-10 关卡的最后一波加入一只伽刚特尔
		if (mLevel == 50 && aIsFinalWave)
		{
			PutZombieInWave(ZombieType::ZOMBIE_GARGANTUAR, aWave, &aZombiePicker);
		}
		// 冒险模式关卡的最后一波会出现本关卡可能出现的所有僵尸
		if (Lawn::IsAdventureMode() && aIsFinalWave)
		{
			PutInMissingZombies(aWave, &aZombiePicker);
		}
		// 柱子关卡的特殊出怪
		if (Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_COLUMN)
		{
			// 每大波的第 5 小波，固定出现 10 只扶梯僵尸
			if (aWave % 10 == 5)
			{
				for (int _i = 0; _i < 10; _i++)
				{
					PutZombieInWave(ZombieType::ZOMBIE_LADDER, aWave, &aZombiePicker);
				}
			}

			// 每大波的第 8 小波，固定出现 10 只玩偶匣僵尸
			if (aWave % 10 == 8)
			{
				for (int _i = 0; _i < 10; _i++)
				{
					PutZombieInWave(ZombieType::ZOMBIE_JACK_IN_THE_BOX, aWave, &aZombiePicker);
				}
			}

			// 第 19/29 小波，固定出现 3/5 只伽刚特尔
			if (aWave == 19)
			{
				for (int _i = 0; _i < 3; _i++)
				{
					PutZombieInWave(ZombieType::ZOMBIE_GARGANTUAR, aWave, &aZombiePicker);
				}
			}
			if (aWave == 29)
			{
				for (int _i = 0; _i < 5; _i++)
				{
					PutZombieInWave(ZombieType::ZOMBIE_GARGANTUAR, aWave, &aZombiePicker);
				}
			}
		}

		// ------------------------------------------------------------------------------------------------
		// △ 剩余的僵尸点数用于向列表中补充随机僵尸
		// ------------------------------------------------------------------------------------------------
		while (aZombiePoints > 0 && aZombiePicker.mZombieCount < MAX_ZOMBIES_IN_WAVE)
		{
			ZombieType aZombieType = pickZombie(aZombiePoints, aWave, aIsFlagWave, aZombiePicker);
			PutZombieInWave(aZombieType, aWave, &aZombiePicker);
		}
	}
}

//0x40A110
int Board::GetLevelRandSeed()
{
	std::uint32_t aRndSeed = static_cast<std::uint32_t>(Lawn::playerInfo->mId) + mBoardRandSeed;
	if (Lawn::IsAdventureMode())
	{
		aRndSeed += Lawn::playerInfo->mFinishedAdventure * 101 + mLevel;
	}
	else
	{
		// 1051 (0x40A110) uses mode IDs 11..15 for endless, before the v3 reorder.
		static_assert(kGameModeRemapV1ToV3[11] == GAMEMODE_SURVIVAL_ENDLESS_STAGE_1 &&
			kGameModeRemapV1ToV3[15] == GAMEMODE_SURVIVAL_ENDLESS_STAGE_5);
		const auto mode = Lawn::gameMode;
		const int seedMode = Lawn::IsSurvivalEndless(mode)
			? 11 + (mode - GAMEMODE_SURVIVAL_ENDLESS_STAGE_1) : static_cast<int>(mode);
		aRndSeed += static_cast<std::uint32_t>(mChallenge->mSurvivalStage) * 101U + seedMode;
	}
	return aRndSeed;
}

//0x40A160
// GOTY @Patoke: 0x40C9F0
namespace
{
// ============================================================================
// 背景信息合并表（用户方案：ECS 平行表→OOP 结构体，一次 cache line 拿全部）
// 消费点：DrawBackdrop（贴图）、InitLevel（行型）、LoadBackgroundImages（资源组）
// 模式→背景映射（kBackgroundPerMode）为独立关注点，不并入（键是 GameMode 非本表键）
// ============================================================================
struct BackgroundInfo
{
	Image* const* mTopImage;               // DrawBackdrop 直取（运行期装载全局地址）
	PlantRowType mRows[MAX_GRID_SIZE_Y];   // 行型
	ResourceGroupId mMainResource;          // 装载资源组
	ResourceGroupId mOverlayResource;       // 叠加装载组（Invalid = 无）
};
constexpr BackgroundInfo kBackgrounds[] = {
	/* BACKGROUND_1_DAY           */ { &Sexy::IMAGE_BACKGROUND1,    { PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_DIRT }, ResourceGroupId::DelayLoad_Background1, ResourceGroupId::Invalid },
	/* BACKGROUND_2_NIGHT         */ { &Sexy::IMAGE_BACKGROUND2,    { PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_DIRT }, ResourceGroupId::DelayLoad_Background2, ResourceGroupId::Invalid },
	/* BACKGROUND_3_POOL          */ { &Sexy::IMAGE_BACKGROUND3,    { PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_POOL,   PlantRowType::PLANTROW_POOL,   PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_NORMAL }, ResourceGroupId::DelayLoad_Background3, ResourceGroupId::Invalid },
	/* BACKGROUND_4_FOG           */ { &Sexy::IMAGE_BACKGROUND4,    { PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_POOL,   PlantRowType::PLANTROW_POOL,   PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_NORMAL }, ResourceGroupId::DelayLoad_Background4, ResourceGroupId::Invalid },
	/* BACKGROUND_5_ROOF          */ { &Sexy::IMAGE_BACKGROUND5,    { PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_DIRT }, ResourceGroupId::DelayLoad_Background5, ResourceGroupId::Invalid },
	/* BACKGROUND_6_BOSS          */ { &Sexy::IMAGE_BACKGROUND6BOSS,{ PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_DIRT }, ResourceGroupId::DelayLoad_Background6, ResourceGroupId::Invalid },
	/* BACKGROUND_MUSHROOM_GARDEN */ { &Sexy::IMAGE_BACKGROUND_MUSHROOMGARDEN, { PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_DIRT }, ResourceGroupId::DelayLoad_MushroomGarden, ResourceGroupId::Invalid },
	/* BACKGROUND_GREENHOUSE      */ { &Sexy::IMAGE_BACKGROUND_GREENHOUSE,     { PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_DIRT }, ResourceGroupId::DelayLoad_GreenHouseGarden, ResourceGroupId::DelayLoad_GreenHouseOverlay },
	/* BACKGROUND_ZOMBIQUARIUM    */ { &Sexy::IMAGE_AQUARIUM1,      { PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_POOL,   PlantRowType::PLANTROW_POOL,   PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_NORMAL }, ResourceGroupId::DelayLoad_Zombiquarium, ResourceGroupId::DelayLoad_GreenHouseOverlay },
	/* BACKGROUND_TREEOFWISDOM    */ { nullptr,                      { PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_NORMAL, PlantRowType::PLANTROW_DIRT }, ResourceGroupId::Invalid, ResourceGroupId::Invalid },
};
static_assert(sizeof(kBackgrounds) / sizeof(kBackgrounds[0]) == (int)BackgroundType::BACKGROUND_TREEOFWISDOM + 1,
	"背景信息表槽位须与 BackgroundType 枚举尾同步");
}  // namespace

//（已并入 kBackgrounds）


void Board::LoadBackgroundImages()
{
	int aBackground = (int)mBackground;
	if ((unsigned)aBackground >= (unsigned)(sizeof(kBackgrounds) / sizeof(kBackgrounds[0])))
	{
		TOD_ASSERT(false);
		return;
	}
	const auto& aRow = kBackgrounds[aBackground];
	if (aRow.mMainResource != ResourceGroupId::Invalid)
	{
		TodLoadResources(aRow.mMainResource);
		if (aRow.mOverlayResource != ResourceGroupId::Invalid)
		{
			TodLoadResources(aRow.mOverlayResource);
		}
	}
	else
	{
		ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_TREEOFWISDOM, true);
	}
	if (mBackground == BackgroundType::BACKGROUND_1_DAY &&
		((Lawn::IsAdventureMode() && mLevel <= 4) || Lawn::gameMode == GameMode::GAMEMODE_LIMBO_RESODDED))
	{
		TodLoadResources(ResourceGroupId::DelayLoad_BackgroundUnsodded);
	}
}

//0x40A550
namespace
{
// 模式→背景表（B 形态）：73 模式除冒险（关卡阶梯，表外 if 链）外全覆盖，
// 行由脚本从原 switch 落空组解析生成（tools/gen_pickbackground_rows.txt 流程），
// 枚举真值剥块注释后按序下标。kBackgroundInvalid = 表外/非法（等价原 default 断言，
// Release 下 mBackground 保持不变）。
constexpr BackgroundType kBackgroundInvalid = (BackgroundType)-1;
constexpr BackgroundType kBackgroundPerMode[GameMode::NUM_GAME_MODES] = {
	/* [ 0] GAMEMODE_ADVENTURE  (v1 0) */ kBackgroundInvalid,
	/* [ 1] GAMEMODE_MINIGAME_BEGHOULED  (v1 20) */ BackgroundType::BACKGROUND_2_NIGHT,
	/* [ 2] GAMEMODE_MINIGAME_BEGHOULED_TWIST  (v1 24) */ BackgroundType::BACKGROUND_2_NIGHT,
	/* [ 3] GAMEMODE_MINIGAME_BOBSLED_BONANZA  (v1 28) */ BackgroundType::BACKGROUND_3_POOL,
	/* [ 4] GAMEMODE_MINIGAME_COLUMN  (v1 27) */ BackgroundType::BACKGROUND_5_ROOF,
	/* [ 5] GAMEMODE_MINIGAME_FINAL_BOSS  (v1 35) */ BackgroundType::BACKGROUND_6_BOSS,
	/* [ 6] GAMEMODE_MINIGAME_INVISIGHOUL  (v1 21) */ BackgroundType::BACKGROUND_4_FOG,
	/* [ 7] GAMEMODE_MINIGAME_LAST_STAND  (v1 31) */ BackgroundType::BACKGROUND_3_POOL,
	/* [ 8] GAMEMODE_MINIGAME_LITTLE_TROUBLE  (v1 25) */ BackgroundType::BACKGROUND_3_POOL,
	/* [ 9] GAMEMODE_MINIGAME_POGO_PARTY  (v1 34) */ BackgroundType::BACKGROUND_5_ROOF,
	/* [10] GAMEMODE_MINIGAME_PORTAL_COMBAT  (v1 26) */ BackgroundType::BACKGROUND_2_NIGHT,
	/* [11] GAMEMODE_MINIGAME_RAINING_SEEDS  (v1 19) */ BackgroundType::BACKGROUND_4_FOG,
	/* [12] GAMEMODE_MINIGAME_SEEING_STARS  (v1 22) */ BackgroundType::BACKGROUND_1_DAY,
	/* [13] GAMEMODE_MINIGAME_SLOT_MACHINE  (v1 18) */ BackgroundType::BACKGROUND_1_DAY,
	/* [14] GAMEMODE_MINIGAME_SPEED  (v1 29) */ BackgroundType::BACKGROUND_3_POOL,
	/* [15] GAMEMODE_MINIGAME_WALLNUT_BOWLING  (v1 17) */ BackgroundType::BACKGROUND_1_DAY,
	/* [16] GAMEMODE_MINIGAME_WALLNUT_BOWLING_2  (v1 33) */ BackgroundType::BACKGROUND_1_DAY,
	/* [17] GAMEMODE_MINIGAME_WAR_AND_PEAS  (v1 16) */ BackgroundType::BACKGROUND_1_DAY,
	/* [18] GAMEMODE_MINIGAME_WAR_AND_PEAS_2  (v1 32) */ BackgroundType::BACKGROUND_3_POOL,
	/* [19] GAMEMODE_MINIGAME_WHACK_A_ZOMBIE  (v1 30) */ BackgroundType::BACKGROUND_2_NIGHT,
	/* [20] GAMEMODE_MINIGAME_ZOMBIQUARIUM  (v1 23) */ BackgroundType::BACKGROUND_ZOMBIQUARIUM,
	/* [21] GAMEMODE_LIMBO_AIR_RAID  (v1 41) */ BackgroundType::BACKGROUND_4_FOG,
	/* [22] GAMEMODE_LIMBO_ART_CHALLENGE_SUNFLOWER  (v1 40) */ BackgroundType::BACKGROUND_1_DAY,
	/* [23] GAMEMODE_LIMBO_ART_CHALLENGE_WALLNUT  (v1 36) */ BackgroundType::BACKGROUND_1_DAY,
	/* [24] GAMEMODE_LIMBO_BIG_TIME  (v1 39) */ BackgroundType::BACKGROUND_1_DAY,
	/* [25] GAMEMODE_LIMBO_BUNGEE_BLITZ  (v1 48) */ BackgroundType::BACKGROUND_5_ROOF,
	/* [26] GAMEMODE_LIMBO_GRAVE_DANGER  (v1 45) */ BackgroundType::BACKGROUND_2_NIGHT,
	/* [27] GAMEMODE_LIMBO_HIGH_GRAVITY  (v1 44) */ BackgroundType::BACKGROUND_5_ROOF,
	/* [28] GAMEMODE_LIMBO_ICE  (v1 42) */ BackgroundType::BACKGROUND_1_DAY,
	/* [29] GAMEMODE_LIMBO_RESODDED  (v1 38) */ BackgroundType::BACKGROUND_1_DAY,
	/* [30] GAMEMODE_LIMBO_SHOVEL  (v1 46) */ BackgroundType::BACKGROUND_1_DAY,
	/* [31] GAMEMODE_LIMBO_SQUIRREL  (v1 49) */ BackgroundType::BACKGROUND_1_DAY,
	/* [32] GAMEMODE_LIMBO_STORMY_NIGHT  (v1 47) */ BackgroundType::BACKGROUND_4_FOG,
	/* [33] GAMEMODE_LIMBO_SUNNY_DAY  (v1 37) */ BackgroundType::BACKGROUND_1_DAY,
	/* [34] GAMEMODE_LIMBO_ZEN_GARDEN  (v1 43) */ BackgroundType::BACKGROUND_GREENHOUSE,
	/* [35] GAMEMODE_INTRO  (v1 71) */ BackgroundType::BACKGROUND_3_POOL,
	/* [36] GAMEMODE_PUZZLE_I_ZOMBIE_1  (v1 61) */ BackgroundType::BACKGROUND_2_NIGHT,
	/* [37] GAMEMODE_PUZZLE_I_ZOMBIE_2  (v1 62) */ BackgroundType::BACKGROUND_2_NIGHT,
	/* [38] GAMEMODE_PUZZLE_I_ZOMBIE_3  (v1 63) */ BackgroundType::BACKGROUND_2_NIGHT,
	/* [39] GAMEMODE_PUZZLE_I_ZOMBIE_4  (v1 64) */ BackgroundType::BACKGROUND_2_NIGHT,
	/* [40] GAMEMODE_PUZZLE_I_ZOMBIE_5  (v1 65) */ BackgroundType::BACKGROUND_2_NIGHT,
	/* [41] GAMEMODE_PUZZLE_I_ZOMBIE_6  (v1 66) */ BackgroundType::BACKGROUND_2_NIGHT,
	/* [42] GAMEMODE_PUZZLE_I_ZOMBIE_7  (v1 67) */ BackgroundType::BACKGROUND_2_NIGHT,
	/* [43] GAMEMODE_PUZZLE_I_ZOMBIE_8  (v1 68) */ BackgroundType::BACKGROUND_2_NIGHT,
	/* [44] GAMEMODE_PUZZLE_I_ZOMBIE_9  (v1 69) */ BackgroundType::BACKGROUND_2_NIGHT,
	/* [45] GAMEMODE_PUZZLE_I_ZOMBIE_ENDLESS  (v1 70) */ BackgroundType::BACKGROUND_2_NIGHT,
	/* [46] GAMEMODE_SCARY_POTTER_1  (v1 51) */ BackgroundType::BACKGROUND_2_NIGHT,
	/* [47] GAMEMODE_SCARY_POTTER_2  (v1 52) */ BackgroundType::BACKGROUND_2_NIGHT,
	/* [48] GAMEMODE_SCARY_POTTER_3  (v1 53) */ BackgroundType::BACKGROUND_2_NIGHT,
	/* [49] GAMEMODE_SCARY_POTTER_4  (v1 54) */ BackgroundType::BACKGROUND_2_NIGHT,
	/* [50] GAMEMODE_SCARY_POTTER_5  (v1 55) */ BackgroundType::BACKGROUND_2_NIGHT,
	/* [51] GAMEMODE_SCARY_POTTER_6  (v1 56) */ BackgroundType::BACKGROUND_2_NIGHT,
	/* [52] GAMEMODE_SCARY_POTTER_7  (v1 57) */ BackgroundType::BACKGROUND_2_NIGHT,
	/* [53] GAMEMODE_SCARY_POTTER_8  (v1 58) */ BackgroundType::BACKGROUND_2_NIGHT,
	/* [54] GAMEMODE_SCARY_POTTER_9  (v1 59) */ BackgroundType::BACKGROUND_2_NIGHT,
	/* [55] GAMEMODE_SCARY_POTTER_ENDLESS  (v1 60) */ BackgroundType::BACKGROUND_2_NIGHT,
	/* [56] GAMEMODE_SURVIVAL_ENDLESS_STAGE_1  (v1 11) */ BackgroundType::BACKGROUND_1_DAY,
	/* [57] GAMEMODE_SURVIVAL_ENDLESS_STAGE_2  (v1 12) */ BackgroundType::BACKGROUND_2_NIGHT,
	/* [58] GAMEMODE_SURVIVAL_ENDLESS_STAGE_3  (v1 13) */ BackgroundType::BACKGROUND_3_POOL,
	/* [59] GAMEMODE_SURVIVAL_ENDLESS_STAGE_4  (v1 14) */ BackgroundType::BACKGROUND_4_FOG,
	/* [60] GAMEMODE_SURVIVAL_ENDLESS_STAGE_5  (v1 15) */ BackgroundType::BACKGROUND_5_ROOF,
	/* [61] GAMEMODE_SURVIVAL_HARD_STAGE_1  (v1 6) */ BackgroundType::BACKGROUND_1_DAY,
	/* [62] GAMEMODE_SURVIVAL_HARD_STAGE_2  (v1 7) */ BackgroundType::BACKGROUND_2_NIGHT,
	/* [63] GAMEMODE_SURVIVAL_HARD_STAGE_3  (v1 8) */ BackgroundType::BACKGROUND_3_POOL,
	/* [64] GAMEMODE_SURVIVAL_HARD_STAGE_4  (v1 9) */ BackgroundType::BACKGROUND_4_FOG,
	/* [65] GAMEMODE_SURVIVAL_HARD_STAGE_5  (v1 10) */ BackgroundType::BACKGROUND_5_ROOF,
	/* [66] GAMEMODE_SURVIVAL_NORMAL_STAGE_1  (v1 1) */ BackgroundType::BACKGROUND_1_DAY,
	/* [67] GAMEMODE_SURVIVAL_NORMAL_STAGE_2  (v1 2) */ BackgroundType::BACKGROUND_2_NIGHT,
	/* [68] GAMEMODE_SURVIVAL_NORMAL_STAGE_3  (v1 3) */ BackgroundType::BACKGROUND_3_POOL,
	/* [69] GAMEMODE_SURVIVAL_NORMAL_STAGE_4  (v1 4) */ BackgroundType::BACKGROUND_4_FOG,
	/* [70] GAMEMODE_SURVIVAL_NORMAL_STAGE_5  (v1 5) */ BackgroundType::BACKGROUND_5_ROOF,
	/* [71] GAMEMODE_TREE_OF_WISDOM  (v1 50) */ BackgroundType::BACKGROUND_TREEOFWISDOM,
	/* [72] GAMEMODE_CUSTOM_LEVEL（哨兵；策略层覆写）*/ BackgroundType::BACKGROUND_1_DAY,
};
static_assert(sizeof(kBackgroundPerMode) / sizeof(kBackgroundPerMode[0]) == (int)GameMode::NUM_GAME_MODES,
	"模式→背景槽位须与 GameMode 枚举尾同步");

// 冒险关卡→背景表（B 形态）：原区间支（<=1/2/3/4*LEVELS_PER_AREA、<FINAL_LEVEL、==FINAL_LEVEL）
// 逐槽展开为 mLevel-1 直下标；35 槽 = IsScaryPotterLevel 冒险 35 级重定向（夜）；越界（<=0 / >50）表外 = 原末支 else。
constexpr BackgroundType kBackgroundPerLevel[FINAL_LEVEL] = {
	/* [1..10]  1 区白天                                                       */ BackgroundType::BACKGROUND_1_DAY, BackgroundType::BACKGROUND_1_DAY, BackgroundType::BACKGROUND_1_DAY, BackgroundType::BACKGROUND_1_DAY, BackgroundType::BACKGROUND_1_DAY, BackgroundType::BACKGROUND_1_DAY, BackgroundType::BACKGROUND_1_DAY, BackgroundType::BACKGROUND_1_DAY, BackgroundType::BACKGROUND_1_DAY, BackgroundType::BACKGROUND_1_DAY,
	/* [11..20] 2 区夜晚                                                       */ BackgroundType::BACKGROUND_2_NIGHT, BackgroundType::BACKGROUND_2_NIGHT, BackgroundType::BACKGROUND_2_NIGHT, BackgroundType::BACKGROUND_2_NIGHT, BackgroundType::BACKGROUND_2_NIGHT, BackgroundType::BACKGROUND_2_NIGHT, BackgroundType::BACKGROUND_2_NIGHT, BackgroundType::BACKGROUND_2_NIGHT, BackgroundType::BACKGROUND_2_NIGHT, BackgroundType::BACKGROUND_2_NIGHT,
	/* [21..30] 3 区泳池                                                       */ BackgroundType::BACKGROUND_3_POOL, BackgroundType::BACKGROUND_3_POOL, BackgroundType::BACKGROUND_3_POOL, BackgroundType::BACKGROUND_3_POOL, BackgroundType::BACKGROUND_3_POOL, BackgroundType::BACKGROUND_3_POOL, BackgroundType::BACKGROUND_3_POOL, BackgroundType::BACKGROUND_3_POOL, BackgroundType::BACKGROUND_3_POOL, BackgroundType::BACKGROUND_3_POOL,
	/* [31..34] 4 区迷雾                                                       */ BackgroundType::BACKGROUND_4_FOG, BackgroundType::BACKGROUND_4_FOG, BackgroundType::BACKGROUND_4_FOG, BackgroundType::BACKGROUND_4_FOG,
	/* [35]     35 级砸罐子重定向（原 IsScaryPotterLevel 分支先于 <=4 区判定）  */ BackgroundType::BACKGROUND_2_NIGHT,
	/* [36..40] 4 区迷雾（续）                                                  */ BackgroundType::BACKGROUND_4_FOG, BackgroundType::BACKGROUND_4_FOG, BackgroundType::BACKGROUND_4_FOG, BackgroundType::BACKGROUND_4_FOG, BackgroundType::BACKGROUND_4_FOG,
	/* [41..49] 5 区屋顶                                                       */ BackgroundType::BACKGROUND_5_ROOF, BackgroundType::BACKGROUND_5_ROOF, BackgroundType::BACKGROUND_5_ROOF, BackgroundType::BACKGROUND_5_ROOF, BackgroundType::BACKGROUND_5_ROOF, BackgroundType::BACKGROUND_5_ROOF, BackgroundType::BACKGROUND_5_ROOF, BackgroundType::BACKGROUND_5_ROOF, BackgroundType::BACKGROUND_5_ROOF,
	/* [50]     最终关                                                        */ BackgroundType::BACKGROUND_6_BOSS,
};
static_assert(sizeof(kBackgroundPerLevel) / sizeof(kBackgroundPerLevel[0]) == FINAL_LEVEL,
	"冒险关卡→背景槽位须与 FINAL_LEVEL 同步");
}  // namespace

namespace
{
	// 夜晚关墓石布局表（B 形态）：每行 = 一种布局对 3..8 六列的墓石数（0 = 该列不放）。
	// 行序即原链支序：0 = 生存普通支、1 = 非冒险支、2..5 = 冒险 11..13 / 14,16 / 17..19 / >=20 支。
	// 调用序保持列号升序、跳过 0 列，与原逐句 AddGraveStones 调用序一致（RNG 消耗序不变）。
	constexpr int kNightGravesPerColumn[6][6] = {
		/* [0] 生存普通（5,1 6,1 7,1 8,2）                                    */ { 0, 0, 1, 1, 1, 2 },
		/* [1] 非冒险（4,1 5,1 6,2 7,2 8,3）                                  */ { 0, 1, 1, 2, 2, 3 },
		/* [2] 冒险 11..13（6,1 7,1 8,2）                                     */ { 0, 0, 0, 1, 1, 2 },
		/* [3] 冒险 14,16（5,1 6,1 7,2 8,3）                                  */ { 0, 0, 1, 1, 2, 3 },
		/* [4] 冒险 17..19（4,1 5,2 6,2 7,3 8,3）                             */ { 0, 1, 2, 2, 3, 3 },
		/* [5] 冒险 >=20（3,1 4,2 5,2 6,2 7,3 8,3）                           */ { 1, 2, 2, 2, 3, 3 },
	};

	// 冒险夜晚关→墓石布局表（B 形态）：mLevel-1 直下标（1..50）；kNightGravePatternNone =
	// 原链落空 else TOD_ASSERT(false)（1..10 与 15 槽：15 关打地鼠在外层 IsWhackAZombieLevel
	// 支已被截走，仍按原链字面语义保留落空断言；>=20 支按字面语义展开为 20..50 全 P5）。
	constexpr int kNightGravePatternNone = -1;
	constexpr int kNightGravePatternPerLevel[FINAL_LEVEL] = {
		/* [1..10]  白天区（原链落空）                                          */
		kNightGravePatternNone, kNightGravePatternNone, kNightGravePatternNone, kNightGravePatternNone, kNightGravePatternNone,
		kNightGravePatternNone, kNightGravePatternNone, kNightGravePatternNone, kNightGravePatternNone, kNightGravePatternNone,
		/* [11..13] 夜晚区首段（原 11||12||13 支）                              */ 2, 2, 2,
		/* [14]     原 14||16 支                                                */ 3,
		/* [15]     打地鼠关（外层支截走，原链字面落空）                          */ kNightGravePatternNone,
		/* [16]     原 14||16 支                                                */ 3,
		/* [17..19] 夜晚区尾段（原 17||18||19 支）                              */ 4, 4, 4,
		/* [20..50] 原链 mLevel>=20 末支（字面语义：仅 31..40 夜背景可达）       */
		5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
	};
	static_assert(sizeof(kNightGravePatternPerLevel) / sizeof(kNightGravePatternPerLevel[0]) == FINAL_LEVEL,
		"冒险夜晚关→墓石布局表槽位须与 FINAL_LEVEL 同步");
	static_assert(kNightGravePatternPerLevel[11 - 1] == 2 && kNightGravePatternPerLevel[16 - 1] == 3 &&
		kNightGravePatternPerLevel[17 - 1] == 4 && kNightGravePatternPerLevel[20 - 1] == 5 &&
		kNightGravePatternPerLevel[40 - 1] == 5 && kNightGravePatternPerLevel[15 - 1] == kNightGravePatternNone,
		"冒险夜晚关→墓石布局表关键槽锚（11/16/17/20/40 布局与 15 落空）须与原链一致");
}  // namespace

void Board::PickBackground()
{
	if (Lawn::gameMode == GameMode::GAMEMODE_ADVENTURE)
	{
		// 冒险模式按关卡阶梯选背景（B 形态 -> 常量表 上方 kBackgroundPerLevel，mLevel-1 直下标；
		// 区间支已逐槽展开，35 槽为砸罐子重定向特例；越界走表外 else = 原末支）
		if (mLevel >= 1 && mLevel <= FINAL_LEVEL)
		{
			mBackground = kBackgroundPerLevel[mLevel - 1];
		}
		else
		{
			mBackground = BackgroundType::BACKGROUND_1_DAY;
		}
	}
	else
	{
		int aMode = (int)Lawn::gameMode;
		if ((unsigned)aMode < (unsigned)(sizeof(kBackgroundPerMode) / sizeof(kBackgroundPerMode[0])) &&
			kBackgroundPerMode[aMode] != kBackgroundInvalid)
		{
			mBackground = kBackgroundPerMode[aMode];
		}
		else
		{
			TOD_ASSERT(false);
		}
	}
	LoadBackgroundImages();

	// 背景行型表：背景 → 六行种植行类型（原四组 if 链落为直下标整行拷贝）。
	// 蘑菇园背景无模式映射（原版 default 断言），守卫保持语义；首次冒险铺草皮
	// 与重铺草皮的行覆写为异构条件，表外保留（仅作用于第一组行型）。
	//（已并入 kBackgrounds）

	if (mBackground == BackgroundType::BACKGROUND_MUSHROOM_GARDEN)
	{
		TOD_ASSERT(false);  // 原版 default：无模式映射到蘑菇园背景
	}
	else
	{
		for (int y = 0; y < MAX_GRID_SIZE_Y; y++)
		{
			mPlantRow[y] = kBackgrounds[(int)mBackground].mRows[y];
		}
	}

	if (mBackground == BackgroundType::BACKGROUND_1_DAY || mBackground == BackgroundType::BACKGROUND_GREENHOUSE || mBackground == BackgroundType::BACKGROUND_TREEOFWISDOM)
	{
		if (Lawn::IsAdventureMode() && Lawn::IsFirstTimeAdventureMode())
		{
			if (mLevel == 1)
			{
				mPlantRow[0] = PlantRowType::PLANTROW_DIRT;
				mPlantRow[1] = PlantRowType::PLANTROW_DIRT;
				mPlantRow[3] = PlantRowType::PLANTROW_DIRT;
				mPlantRow[4] = PlantRowType::PLANTROW_DIRT;
			}
			else if (mLevel == 2 || mLevel == 3)
			{
				mPlantRow[0] = PlantRowType::PLANTROW_DIRT;
				mPlantRow[4] = PlantRowType::PLANTROW_DIRT;
			}
		}
		else if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_RESODDED)
		{
			mPlantRow[0] = PlantRowType::PLANTROW_DIRT;
			mPlantRow[4] = PlantRowType::PLANTROW_DIRT;
		}
	}

	for (int x = 0; x < MAX_GRID_SIZE_X; x++)
	{
		for (int y = 0; y < MAX_GRID_SIZE_Y; y++)
		{
			if (mPlantRow[y] == PlantRowType::PLANTROW_DIRT)
			{
				mGridSquareType[x][y] = GridSquareType::GRIDSQUARE_DIRT;
			}
			else if (mPlantRow[y] == PlantRowType::PLANTROW_POOL && x >= 0 && x <= 8)
			{
				mGridSquareType[x][y] = GridSquareType::GRIDSQUARE_POOL;
			}
			else if (mPlantRow[y] == PlantRowType::PLANTROW_HIGH_GROUND && x >= 4 && x <= 8)
			{
				mGridSquareType[x][y] = GridSquareType::GRIDSQUARE_HIGH_GROUND;
			}
		}
	}

	MTRand aLevelRNG(GetLevelRandSeed());
	if (StageHasGraveStones())
	{
		if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_GRAVE_DANGER)
		{
			AddGraveStones(6, RandRangeInt(1, 2), aLevelRNG);
			AddGraveStones(7, RandRangeInt(1, 3), aLevelRNG);
			AddGraveStones(8, RandRangeInt(2, 3), aLevelRNG);
		}
		else if (Lawn::IsWhackAZombieLevel())
		{
			mChallenge->WhackAZombiePlaceGraves(9);
		}
		else if (mBackground == BackgroundType::BACKGROUND_2_NIGHT)
		{
			// B 形态 -> 常量表（上方 kNightGravesPerColumn / kNightGravePatternPerLevel）：
			// 前 2 支模式谓词（IsSurvivalNormal / 非冒险）判别式异源，守卫表外前置定行号；
			// 冒险支按 mLevel-1 直下标，kNightGravePatternNone = 原链落空 else TOD_ASSERT(false)。
			// 列循环升序跳 0，AddGraveStones 调用序与原逐句一致（RNG 消耗序不变）。
			int aGravePattern = kNightGravePatternNone;
			if (Lawn::IsSurvivalNormal(Lawn::gameMode))
			{
				aGravePattern = 0;
			}
			else if (!Lawn::IsAdventureMode())
			{
				aGravePattern = 1;
			}
			else
			{
				int aLevelIndex = mLevel - 1;
				if ((unsigned)aLevelIndex < (unsigned)(sizeof(kNightGravePatternPerLevel) / sizeof(kNightGravePatternPerLevel[0])))
				{
					aGravePattern = kNightGravePatternPerLevel[aLevelIndex];
				}
				TOD_ASSERT(aGravePattern != kNightGravePatternNone);
			}
			if (aGravePattern != kNightGravePatternNone)
			{
				for (int aColumn = 3; aColumn <= 8; aColumn++)
				{
					int aCount = kNightGravesPerColumn[aGravePattern][aColumn - 3];
					if (aCount > 0)
					{
						AddGraveStones(aColumn, aCount, aLevelRNG);
					}
				}
			}
		}
	}
	PickSpecialGraveStone();
}

//0x40AB10
void Board::InitZombieWavesForLevel(int theForLevel)
{
	if (Lawn::IsWhackAZombieLevel() || (Lawn::IsWallnutBowlingLevel() && !Lawn::IsFirstTimeAdventureMode()))
	{
		mChallenge->InitZombieWaves();
		return;
	}

	for (int aZombieType = ZombieType::ZOMBIE_NORMAL; aZombieType < ZombieType::NUM_ZOMBIE_TYPES; aZombieType++)
	{
		mZombieAllowed[aZombieType] = CanZombieSpawnOnLevel((ZombieType)aZombieType, theForLevel);
	}

	// 进场预载：本关允许的僵尸类型在此（加载屏时段）完成定义装载与 atlas 构建，
	// 消除首例生成时主线程同步"读记录+合成图集"的进场掉帧（credits 入口同款手法）。
	for (int aZombieType = ZombieType::ZOMBIE_NORMAL; aZombieType < ZombieType::NUM_ZOMBIE_TYPES; aZombieType++)
	{
		if (mZombieAllowed[aZombieType])
			ReanimationPreload(GetZombieDefinition((ZombieType)aZombieType).mReanimationType);
	}
}

bool Board::IsZombieWaveDistributionOk()
{
	if (!Lawn::IsAdventureMode())
		return true;

	int aZombieTypeCount[(int)ZombieType::NUM_ZOMBIE_TYPES] = { 0 };
	for (int aWave = 0; aWave < mNumWaves; aWave++)
	{
		for (int aIndex = 0; aIndex < MAX_ZOMBIES_IN_WAVE; aIndex++)
		{
			ZombieType aZombieType = mZombiesInWave[aWave][aIndex];
			if (aZombieType == ZombieType::ZOMBIE_INVALID)
			{
				break;
			}

			TOD_ASSERT(aZombieType >= 0 && aZombieType < ZombieType::NUM_ZOMBIE_TYPES);
			aZombieTypeCount[(int)aZombieType]++;
		}
	}

	for (ZombieType aZombieType = ZombieType::ZOMBIE_NORMAL; aZombieType < ZombieType::NUM_ZOMBIE_TYPES; aZombieType = (ZombieType)((int)aZombieType + 1))
	{
		if (aZombieType != ZombieType::ZOMBIE_YETI && CanZombieSpawnOnLevel(aZombieType, mLevel) && aZombieTypeCount[(int)aZombieType] == 0)
		{
			TodTraceAndLog("Didn't spawn required zombie %s, level %d", EntityZombieName(aZombieType).c_str(), mLevel);
			return false;
		}
	}
	return true;
}

//0x40ABB0
void Board::InitZombieWaves()
{
	memset(mZombieAllowed, false, sizeof(mZombieAllowed));
	if (Lawn::IsAdventureMode())
	{
		InitZombieWavesForLevel(mLevel);
	}
	else
	{
		mChallenge->InitZombieWaves();
	}
	PickZombieWaves();
	TOD_ASSERT(IsZombieWaveDistributionOk());

	mCurrentWave = 0;
	mTotalSpawnedWaves = 0;
	Profiles::sawYeti = false;
	if (Lawn::IsFirstTimeAdventureMode() && mLevel == 2)
	{
		mNextZombieWaveTimeNs = static_cast<long long>(mLevelTimeNs) + (ZOMBIE_COUNTDOWN * 2) * 10'000'000LL;
	}
	else if (Lawn::IsSurvivalMode() && mChallenge->mSurvivalStage > 0)
	{
		mNextZombieWaveTimeNs = static_cast<long long>(mLevelTimeNs) + (ZOMBIE_COUNTDOWN_RANGE) * 10'000'000LL;
	}
	else
	{
		mNextZombieWaveTimeNs = static_cast<long long>(mLevelTimeNs) + (ZOMBIE_COUNTDOWN_FIRST_WAVE) * 10'000'000LL;
	}

	mZombieHealthWaveStart = 0;
	mLastBungeeWave = 0;
	mProgressMeterWidth = 0;
	mProgressMeterRemainder = 0;
	mHugeWaveCueLimitNs = 0;
	mLevelAwardSpawned = false;
	mZombieWaveCountdownDurationNs = mNextZombieWaveTimeNs - static_cast<long long>(mLevelTimeNs);
	mZombieHealthToNextWave = -1;
}

//0x40ACB0
void Board::FreezeEffectsForCutscene(bool theFreeze)
{
	TodParticleCluster* aParticle = nullptr;
	for (const auto poolSlot : Effects::particles->mClusters.mLiveSlots)
	{
		aParticle = &Effects::particles->mClusters[poolSlot];
		if (aParticle->mEffectType == ParticleEffect::PARTICLE_GRAVE_BUSTER)
		{
			aParticle->mDontUpdate = theFreeze;
		}
		else if (aParticle->mEffectType == ParticleEffect::PARTICLE_POOL_SPARKLY && mIceTrapCounter.Due(mFieldTimeNs))
		{
            aParticle->mDontUpdate = theFreeze &&
                !(mPoolIntroVisual && Lawn::gameScene == SCENE_LEVEL_INTRO && !mCutScene->IsSurvivalRepick());
		}
	}

	auto& animations = *Effects::animations;
	Reanimation* aReanim = nullptr;
	for (unsigned poolSlot = 0; poolSlot < animations.AllocationEnd(); ++poolSlot)
	{
		if (!animations.IsAllocated(poolSlot))
			continue;
		aReanim = &animations[poolSlot];
		if (aReanim->mReanimationType == ReanimationType::REANIM_SLEEPING)
		{
			aReanim->ApplyRate(theFreeze ? 0.0f : RandRangeFloat(6, 8));
		}
	}
}

//0x40AD60
void Board::InitSurvivalStage()
{
	RefreshSeedPacketFromCursor();
	Lawn::soundSystem->GamePause(true);
	FreezeEffectsForCutscene(true);
	mLevelComplete = false;
	InitZombieWaves();
	Lawn::gameScene = GameScenes::SCENE_LEVEL_INTRO;
	UI::ShowSeedChooserScreen();
	mCutScene->StartLevelIntro();
	mSeedBank->UpdateWidth();
	BoardState::upgradePricesValid = false;

	for (int i = 0; i < SEEDBANK_MAX; i++)
	{
		SeedPacket* aPacket = &mSeedBank->mSeedPackets[i];
		aPacket->mX = GetSeedPacketPositionX(i);
		aPacket->mPacketType = SeedType::SEED_NONE;
	}

	if (StageHasFog())
	{
		mFogBlownCountDown.Arm(mFieldTimeNs, FOG_BLOW_RETURN_TIME);
	}
	for (int j = 0; j < MAX_GRID_SIZE_Y; j++)
	{
		mWaveRowGotLawnMowered[j] = -100;
	}
}

//0x40AE70
Rect Board::GetShovelButtonRect()
{
    if (mLandscapeHud) return LandscapeHud::ShovelBounds(*this);
	// GOTY 1073 (0040D720): the shovel/tool bank is 70 x 72, not the 87-high seed bank.
	Rect aRect(GetSeedBankExtraWidth() + 456, 0, Sexy::IMAGE_SHOVELBANK->mWidth, Sexy::IMAGE_SHOVELBANK->mHeight);
	if (Lawn::IsSlotMachineLevel() || Lawn::IsSquirrelLevel())
	{
		aRect.mX = 600;
	}
	aRect.mX += App::screenBounds.mX-mX;
    aRect.mY-=mY;
	return aRect;
}

namespace
{
using ZenToolAvailability = std::array<bool, OBJECT_TYPE_NEXT_GARDEN - OBJECT_TYPE_WATERING_CAN + 1>;

ZenToolAvailability AvailableZenTools(const Board& board)
{
	ZenToolAvailability tools{};
	const auto mode = Lawn::gameMode;
	if (mode == GAMEMODE_TREE_OF_WISDOM)
	{
		tools[OBJECT_TYPE_TREE_FOOD - OBJECT_TYPE_WATERING_CAN] = true;
		tools[OBJECT_TYPE_NEXT_GARDEN - OBJECT_TYPE_WATERING_CAN] = true;
		return tools;
	}
	if (mode != GAMEMODE_LIMBO_ZEN_GARDEN)
		return tools;

	tools[0] = true; // Watering can
	const auto* player = Lawn::playerInfo;
	if (!player)
		return tools;
	const auto& purchases = player->mPurchases;
	tools[OBJECT_TYPE_FERTILIZER - OBJECT_TYPE_WATERING_CAN] = purchases[STORE_ITEM_FERTILIZER] > 0;
	tools[OBJECT_TYPE_BUG_SPRAY - OBJECT_TYPE_WATERING_CAN] = purchases[STORE_ITEM_BUG_SPRAY] > 0;
	tools[OBJECT_TYPE_PHONOGRAPH - OBJECT_TYPE_WATERING_CAN] = purchases[STORE_ITEM_PHONOGRAPH] > 0;
	tools[OBJECT_TYPE_CHOCOLATE - OBJECT_TYPE_WATERING_CAN] = purchases[STORE_ITEM_CHOCOLATE] > 0;
	tools[OBJECT_TYPE_GLOVE - OBJECT_TYPE_WATERING_CAN] = purchases[STORE_ITEM_GARDENING_GLOVE] > 0;
	tools[OBJECT_TYPE_MONEY_SIGN - OBJECT_TYPE_WATERING_CAN] = Lawn::HasFinishedAdventure();
	tools[OBJECT_TYPE_WHEELBARROW - OBJECT_TYPE_WATERING_CAN] = purchases[STORE_ITEM_WHEEL_BARROW] > 0;
	tools[OBJECT_TYPE_NEXT_GARDEN - OBJECT_TYPE_WATERING_CAN] =
		purchases[STORE_ITEM_MUSHROOM_GARDEN] || purchases[STORE_ITEM_AQUARIUM_GARDEN] || purchases[STORE_ITEM_TREE_OF_WISDOM];
	return tools;
}

struct ZenToolbar
{
	ZenToolAvailability available;
	GardenHudLayout::ToolButtons positions;
};

GardenHudLayout::Frame ZenToolbarFrame(const Board& board)
{
	const auto& screen = App::screenBounds;
	auto frame = GardenHudLayout::ViewportInBoard(screen.mX, screen.mWidth, board.mX, board.mY);
	if (Lawn::gameMode == GAMEMODE_LIMBO_ZEN_GARDEN && board.mChallenge->mChallengeState == STATECHALLENGE_ZEN_FADING)
		frame.top += TodAnimateCurveNs(500'000'000, 0, board.mChallenge->mChallengeStateCounter.Remaining(board.mChallenge->mStateTimeNs), 0, -72, Curves::EaseInOut);
	return frame;
}

ZenToolbar LayoutZenTools(Board& board, const GardenHudLayout::Frame& frame)
{
	ZenToolbar tools;
	tools.available = AvailableZenTools(board);

	const int nextWidth = tools.available.back() ? IMAGE_ZEN_NEXTGARDEN->mWidth + 2 : 0;
	tools.positions = GardenHudLayout::LayoutTools(tools.available, frame,
		Lawn::gameMode == GAMEMODE_TREE_OF_WISDOM, 0, nextWidth);
	return tools;
}
}

//0x40AF00
void Board::GetZenButtonRect(GameObjectType theObjectType, Rect& theRect)
{
	const auto frame = ZenToolbarFrame(*this);
	theRect.mY = frame.top;
	if (theObjectType == OBJECT_TYPE_NEXT_GARDEN)
	{
		// The cursor can request the next-garden rectangle before the button is available.
		theRect.mWidth = IMAGE_ZEN_NEXTGARDEN->mWidth + 2;
		theRect.mX = GardenHudLayout::NextGardenX(frame, theRect.mWidth);
	}
	else if (theObjectType >= OBJECT_TYPE_WATERING_CAN && theObjectType < OBJECT_TYPE_NEXT_GARDEN &&
		(Lawn::gameMode != GAMEMODE_TREE_OF_WISDOM || theObjectType == OBJECT_TYPE_TREE_FOOD))
	{
		theRect.mX = LayoutZenTools(*this, frame).positions.x[theObjectType - OBJECT_TYPE_WATERING_CAN];
	}
}

GameObjectType Board::ZenToolAt(int x, int y)
{
	const auto frame = ZenToolbarFrame(*this);
	if (y < frame.top || y >= frame.top + IMAGE_SHOVELBANK->mHeight)
		return OBJECT_TYPE_NONE;

	const auto available = AvailableZenTools(*this);
	const int nextWidth = available.back() ? IMAGE_ZEN_NEXTGARDEN->mWidth + 2 : 0;
	GameObjectType hit = OBJECT_TYPE_NONE;
	GardenHudLayout::VisitToolPositions(available, frame, Lawn::gameMode == GAMEMODE_TREE_OF_WISDOM,
		nextWidth, [&](int slot, int left) {
			if (!available[slot])
				return true;
			const auto tool = GameObjectType(OBJECT_TYPE_WATERING_CAN + slot);
			const int width = tool == OBJECT_TYPE_NEXT_GARDEN ? nextWidth : IMAGE_SHOVELBANK->mWidth;
			if (x < left || x >= left + width || (tool == OBJECT_TYPE_TREE_FOOD && !mChallenge->TreeOfWisdomCanFeed()))
				return true;
			hit = tool;
			return false;
		});
	return hit;
}

namespace
{
// 各模式固定卡牌表（B 形态；GameMode 直下标，{} = 该模式无固定卡牌 = 原链落空）。
// mCount 同时为原分支 TOD_ASSERT 的期望值；mAssert=false 仅 ZOMBIQUARIUM（原分支无断言）。
// 表外保留：冒险 35 级（IsScaryPotterLevel）/15 级（IsWhackAZombieLevel）重定向、
// Whack 第 3 槽冒险=樱桃炸弹特例、ChooseSeeds/传送带兜底分支（见调用点）。
struct InitLevelSeedRow
{
    const SeedType* mSeeds;
    int mCount;
    bool mAssert;
};
constexpr SeedType kInitLevelSeeds[] = {
	// [18] GAMEMODE_MINIGAME_SLOT_MACHINE
	SEED_SUNFLOWER, SEED_PEASHOOTER, SEED_SNOWPEA,
	// [23] GAMEMODE_MINIGAME_ZOMBIQUARIUM（1073 InitLevel installs the purchase/trophy
	// packets, not ordinary seeds；原分支无 TOD_ASSERT）
	SEED_ZOMBIQUARIUM_SNORKLE, SEED_ZOMBIQUARIUM_TROPHY,
	// [30] GAMEMODE_MINIGAME_WHACK_A_ZOMBIE（第 3 槽表外按冒险修正为樱桃炸弹）
	SEED_POTATOMINE, SEED_GRAVEBUSTER, SEED_ICESHROOM,
	// [42] GAMEMODE_LIMBO_ICE
	SEED_PEASHOOTER, SEED_CHERRYBOMB, SEED_WALLNUT, SEED_REPEATER, SEED_SNOWPEA, SEED_CHOMPER,
	// [51..60] GAMEMODE_SCARY_POTTER_1..ENDLESS（共体分支，同值填多槽）
	SEED_CHERRYBOMB,
	// [61] GAMEMODE_PUZZLE_I_ZOMBIE_1
	SEED_ZOMBIE_NORMAL, SEED_ZOMBIE_PAIL, SEED_ZOMBIE_FOOTBALL,
	// [62] GAMEMODE_PUZZLE_I_ZOMBIE_2
	SEED_ZOMBIE_NORMAL, SEED_ZOMBIE_SCREEN_DOOR, SEED_ZOMBIE_PAIL,
	// [63] GAMEMODE_PUZZLE_I_ZOMBIE_3
	SEED_ZOMBIE_NORMAL, SEED_ZOMBIE_PAIL, SEED_ZOMBIE_DIGGER,
	// [64] GAMEMODE_PUZZLE_I_ZOMBIE_4
	SEED_ZOMBIE_NORMAL, SEED_ZOMBIE_PAIL, SEED_ZOMBIE_LADDER,
	// [65] GAMEMODE_PUZZLE_I_ZOMBIE_5
	SEED_ZOMBIE_NORMAL, SEED_ZOMBIE_PAIL, SEED_ZOMBIE_BUNGEE, SEED_ZOMBIE_BALLOON,
	// [66] GAMEMODE_PUZZLE_I_ZOMBIE_6
	SEED_ZOMBIE_NORMAL, SEED_ZOMBIE_POLEVAULTER, SEED_ZOMBIE_PAIL, SEED_ZOMBIE_GARGANTUAR,
	// [67] GAMEMODE_PUZZLE_I_ZOMBIE_7
	SEED_ZOMBIE_NORMAL, SEED_ZOMBIE_POLEVAULTER, SEED_ZOMBIE_PAIL, SEED_ZOMBIE_DANCER,
	// [68] GAMEMODE_PUZZLE_I_ZOMBIE_8
	SEED_ZOMBIE_IMP, SEED_ZOMBIE_TRAFFIC_CONE, SEED_ZOMBIE_PAIL, SEED_ZOMBIE_BUNGEE, SEED_ZOMBIE_DIGGER, SEED_ZOMBIE_LADDER,
	// [69] GAMEMODE_PUZZLE_I_ZOMBIE_9
	SEED_ZOMBIE_IMP, SEED_ZOMBIE_TRAFFIC_CONE, SEED_ZOMBIE_POLEVAULTER, SEED_ZOMBIE_PAIL, SEED_ZOMBIE_BUNGEE, SEED_ZOMBIE_DIGGER, SEED_ZOMBIE_LADDER, SEED_ZOMBIE_FOOTBALL,
	// [70] GAMEMODE_PUZZLE_I_ZOMBIE_ENDLESS
	SEED_ZOMBIE_IMP, SEED_ZOMBIE_TRAFFIC_CONE, SEED_ZOMBIE_POLEVAULTER, SEED_ZOMBIE_PAIL, SEED_ZOMBIE_BUNGEE, SEED_ZOMBIE_DIGGER, SEED_ZOMBIE_LADDER, SEED_ZOMBIE_FOOTBALL, SEED_ZOMBIE_DANCER,
};
constexpr InitLevelSeedRow kInitLevelSeedRows[GameMode::NUM_GAME_MODES] = {
	/* [ 0] GAMEMODE_ADVENTURE  (v1 0) */ {},
	/* [ 1] GAMEMODE_MINIGAME_BEGHOULED  (v1 20) */ {},
	/* [ 2] GAMEMODE_MINIGAME_BEGHOULED_TWIST  (v1 24) */ {},
	/* [ 3] GAMEMODE_MINIGAME_BOBSLED_BONANZA  (v1 28) */ {},
	/* [ 4] GAMEMODE_MINIGAME_COLUMN  (v1 27) */ {},
	/* [ 5] GAMEMODE_MINIGAME_FINAL_BOSS  (v1 35) */ {},
	/* [ 6] GAMEMODE_MINIGAME_INVISIGHOUL  (v1 21) */ {},
	/* [ 7] GAMEMODE_MINIGAME_LAST_STAND  (v1 31) */ {},
	/* [ 8] GAMEMODE_MINIGAME_LITTLE_TROUBLE  (v1 25) */ {},
	/* [ 9] GAMEMODE_MINIGAME_POGO_PARTY  (v1 34) */ {},
	/* [10] GAMEMODE_MINIGAME_PORTAL_COMBAT  (v1 26) */ {},
	/* [11] GAMEMODE_MINIGAME_RAINING_SEEDS  (v1 19) */ {},
	/* [12] GAMEMODE_MINIGAME_SEEING_STARS  (v1 22) */ {},
	/* [13] GAMEMODE_MINIGAME_SLOT_MACHINE  (v1 18) */ { &kInitLevelSeeds[0], 3, true },
	/* [14] GAMEMODE_MINIGAME_SPEED  (v1 29) */ {},
	/* [15] GAMEMODE_MINIGAME_WALLNUT_BOWLING  (v1 17) */ {},
	/* [16] GAMEMODE_MINIGAME_WALLNUT_BOWLING_2  (v1 33) */ {},
	/* [17] GAMEMODE_MINIGAME_WAR_AND_PEAS  (v1 16) */ {},
	/* [18] GAMEMODE_MINIGAME_WAR_AND_PEAS_2  (v1 32) */ {},
	/* [19] GAMEMODE_MINIGAME_WHACK_A_ZOMBIE  (v1 30) */ { &kInitLevelSeeds[5], 3, true },
	/* [20] GAMEMODE_MINIGAME_ZOMBIQUARIUM  (v1 23) */ { &kInitLevelSeeds[3], 2, false },
	/* [21] GAMEMODE_LIMBO_AIR_RAID  (v1 41) */ {},
	/* [22] GAMEMODE_LIMBO_ART_CHALLENGE_SUNFLOWER  (v1 40) */ {},
	/* [23] GAMEMODE_LIMBO_ART_CHALLENGE_WALLNUT  (v1 36) */ {},
	/* [24] GAMEMODE_LIMBO_BIG_TIME  (v1 39) */ {},
	/* [25] GAMEMODE_LIMBO_BUNGEE_BLITZ  (v1 48) */ {},
	/* [26] GAMEMODE_LIMBO_GRAVE_DANGER  (v1 45) */ {},
	/* [27] GAMEMODE_LIMBO_HIGH_GRAVITY  (v1 44) */ {},
	/* [28] GAMEMODE_LIMBO_ICE  (v1 42) */ { &kInitLevelSeeds[8], 6, true },
	/* [29] GAMEMODE_LIMBO_RESODDED  (v1 38) */ {},
	/* [30] GAMEMODE_LIMBO_SHOVEL  (v1 46) */ {},
	/* [31] GAMEMODE_LIMBO_SQUIRREL  (v1 49) */ {},
	/* [32] GAMEMODE_LIMBO_STORMY_NIGHT  (v1 47) */ {},
	/* [33] GAMEMODE_LIMBO_SUNNY_DAY  (v1 37) */ {},
	/* [34] GAMEMODE_LIMBO_ZEN_GARDEN  (v1 43) */ {},
	/* [35] GAMEMODE_INTRO  (v1 71) */ {},
	/* [36] GAMEMODE_PUZZLE_I_ZOMBIE_1  (v1 61) */ { &kInitLevelSeeds[15], 3, true },
	/* [37] GAMEMODE_PUZZLE_I_ZOMBIE_2  (v1 62) */ { &kInitLevelSeeds[18], 3, true },
	/* [38] GAMEMODE_PUZZLE_I_ZOMBIE_3  (v1 63) */ { &kInitLevelSeeds[21], 3, true },
	/* [39] GAMEMODE_PUZZLE_I_ZOMBIE_4  (v1 64) */ { &kInitLevelSeeds[24], 3, true },
	/* [40] GAMEMODE_PUZZLE_I_ZOMBIE_5  (v1 65) */ { &kInitLevelSeeds[27], 4, true },
	/* [41] GAMEMODE_PUZZLE_I_ZOMBIE_6  (v1 66) */ { &kInitLevelSeeds[31], 4, true },
	/* [42] GAMEMODE_PUZZLE_I_ZOMBIE_7  (v1 67) */ { &kInitLevelSeeds[35], 4, true },
	/* [43] GAMEMODE_PUZZLE_I_ZOMBIE_8  (v1 68) */ { &kInitLevelSeeds[39], 6, true },
	/* [44] GAMEMODE_PUZZLE_I_ZOMBIE_9  (v1 69) */ { &kInitLevelSeeds[45], 8, true },
	/* [45] GAMEMODE_PUZZLE_I_ZOMBIE_ENDLESS  (v1 70) */ { &kInitLevelSeeds[53], 9, true },
	/* [46] GAMEMODE_SCARY_POTTER_1  (v1 51) */ { &kInitLevelSeeds[14], 1, true },
	/* [47] GAMEMODE_SCARY_POTTER_2  (v1 52) */ { &kInitLevelSeeds[14], 1, true },
	/* [48] GAMEMODE_SCARY_POTTER_3  (v1 53) */ { &kInitLevelSeeds[14], 1, true },
	/* [49] GAMEMODE_SCARY_POTTER_4  (v1 54) */ { &kInitLevelSeeds[14], 1, true },
	/* [50] GAMEMODE_SCARY_POTTER_5  (v1 55) */ { &kInitLevelSeeds[14], 1, true },
	/* [51] GAMEMODE_SCARY_POTTER_6  (v1 56) */ { &kInitLevelSeeds[14], 1, true },
	/* [52] GAMEMODE_SCARY_POTTER_7  (v1 57) */ { &kInitLevelSeeds[14], 1, true },
	/* [53] GAMEMODE_SCARY_POTTER_8  (v1 58) */ { &kInitLevelSeeds[14], 1, true },
	/* [54] GAMEMODE_SCARY_POTTER_9  (v1 59) */ { &kInitLevelSeeds[14], 1, true },
	/* [55] GAMEMODE_SCARY_POTTER_ENDLESS  (v1 60) */ { &kInitLevelSeeds[14], 1, true },
	/* [56] GAMEMODE_SURVIVAL_ENDLESS_STAGE_1  (v1 11) */ {},
	/* [57] GAMEMODE_SURVIVAL_ENDLESS_STAGE_2  (v1 12) */ {},
	/* [58] GAMEMODE_SURVIVAL_ENDLESS_STAGE_3  (v1 13) */ {},
	/* [59] GAMEMODE_SURVIVAL_ENDLESS_STAGE_4  (v1 14) */ {},
	/* [60] GAMEMODE_SURVIVAL_ENDLESS_STAGE_5  (v1 15) */ {},
	/* [61] GAMEMODE_SURVIVAL_HARD_STAGE_1  (v1 6) */ {},
	/* [62] GAMEMODE_SURVIVAL_HARD_STAGE_2  (v1 7) */ {},
	/* [63] GAMEMODE_SURVIVAL_HARD_STAGE_3  (v1 8) */ {},
	/* [64] GAMEMODE_SURVIVAL_HARD_STAGE_4  (v1 9) */ {},
	/* [65] GAMEMODE_SURVIVAL_HARD_STAGE_5  (v1 10) */ {},
	/* [66] GAMEMODE_SURVIVAL_NORMAL_STAGE_1  (v1 1) */ {},
	/* [67] GAMEMODE_SURVIVAL_NORMAL_STAGE_2  (v1 2) */ {},
	/* [68] GAMEMODE_SURVIVAL_NORMAL_STAGE_3  (v1 3) */ {},
	/* [69] GAMEMODE_SURVIVAL_NORMAL_STAGE_4  (v1 4) */ {},
	/* [70] GAMEMODE_SURVIVAL_NORMAL_STAGE_5  (v1 5) */ {},
	/* [71] GAMEMODE_TREE_OF_WISDOM  (v1 50) */ {},
	/* [72] GAMEMODE_CUSTOM_LEVEL（哨兵；策略层覆写）*/ {},
};
static_assert(sizeof(kInitLevelSeedRows) / sizeof(kInitLevelSeedRows[0]) == (int)GameMode::NUM_GAME_MODES,
	"固定卡牌表槽位须与 GameMode 枚举尾同步");
static_assert(sizeof(kInitLevelSeeds) / sizeof(kInitLevelSeeds[0]) == 62,
	"固定卡牌扁平段须与 kInitLevelSeedRows 各段界同步（0+3+2+3+6+1+3*4+4*3+6+8+9）");
}  // namespace

//0x40AF90
// GOTY @Patoke: 0x40D840
void Board::InitLevel()
{
	mLevelTimeNs = 0;
	mEnableGraveStones = false;
	mSodPosition = 0;
	mPrevBoardResult = Lawn::boardResult;

	GameMode aGameMode = Lawn::gameMode;
	if (aGameMode != GameMode::GAMEMODE_TREE_OF_WISDOM && aGameMode != GameMode::GAMEMODE_LIMBO_ZEN_GARDEN)
	{
		Lawn::music->StopAllMusic();
	}
	// 赋值当前关卡
	mLevel = Lawn::IsAdventureMode() ? Lawn::playerInfo->mLevel : 0;
	// 设定关卡背景
	PickBackground();
	// 设定关卡出怪
	InitZombieWaves();
	// 设定关卡初始阳光数量
	if (aGameMode == GameMode::GAMEMODE_MINIGAME_BEGHOULED || aGameMode == GameMode::GAMEMODE_MINIGAME_BEGHOULED_TWIST ||
		Lawn::IsScaryPotterLevel() || Lawn::IsWhackAZombieLevel())
	{
		mSunMoney = 0;
	}
	else if (aGameMode == GameMode::GAMEMODE_MINIGAME_LAST_STAND)
	{
		mSunMoney = 5000;
	}
	else if (Lawn::IsIZombieLevel())
	{
		mSunMoney = 150;
	}
	else if (Lawn::IsFirstTimeAdventureMode() && mLevel == 1)
	{
		mSunMoney = 150;
	}
	else
	{
		mSunMoney = 50;
	}

	// 初始化行选择数组
	memset(mRowPickingArray, 0, sizeof(mRowPickingArray));
	// 初始化每行的基础数据
	for (int aRow = 0; aRow < MAX_GRID_SIZE_Y; aRow++)
	{
		mWaveRowGotLawnMowered[aRow] = -100;
		mIceMinX[aRow] = BOARD_ICE_START;
		mIceTimer[aRow].Arm(mFieldTimeNs, 0);
		mIceParticleID[aRow] = ParticleClusterID::PARTICLECLUSTERID_NULL;
		mRowPickingArray[aRow].mItem = aRow;
	}
	// 初始化阳光掉落
	mNumSunsFallen = 0;
	if (!StageIsNight())
	{
		mSunCountDown.Arm(mFieldTimeNs, RandRangeInt(425, 700));
	}
	// 初始化字幕播放记录
	memset(mHelpDisplayed, 0, sizeof(mHelpDisplayed));
	// 初始化卡槽及卡牌
	BoardState::upgradePricesValid = false;
	mSeedBank->mNumPackets = GetNumSeedsInBank();
	mSeedBank->UpdateWidth();
	for (int i = 0; i < SEEDBANK_MAX; i++)
	{
		SeedPacket* aPacket = &mSeedBank->mSeedPackets[i];
		aPacket->mIndex = i;
		aPacket->mX = GetSeedPacketPositionX(i);
		aPacket->mY = 8;
		aPacket->mPacketType = SeedType::SEED_NONE;
	}
	// 设定固定卡牌
	// B 形态 -> 常量表（上方 kInitLevelSeedRows，GameMode 直下标；{} = 无固定卡牌 = 原链落空）；
	// 冒险模式 0 号槽为空，35/15 级由 IsScaryPotterLevel/IsWhackAZombieLevel 重定向取行（表外特例）
	const InitLevelSeedRow* aFixedRow = nullptr;
	if (aGameMode != GameMode::GAMEMODE_ADVENTURE)
	{
		aFixedRow = &kInitLevelSeedRows[(int)aGameMode];
		if (aFixedRow->mSeeds == nullptr)
		{
			aFixedRow = nullptr;
		}
	}
	else if (Lawn::IsScaryPotterLevel())  // 冒险 35 级重定向
	{
		aFixedRow = &kInitLevelSeedRows[(int)GameMode::GAMEMODE_SCARY_POTTER_1];
	}
	else if (Lawn::IsWhackAZombieLevel())  // 冒险 15 级重定向
	{
		aFixedRow = &kInitLevelSeedRows[(int)GameMode::GAMEMODE_MINIGAME_WHACK_A_ZOMBIE];
	}

	if (aFixedRow != nullptr)
	{
		if (aFixedRow->mAssert)
		{
			TOD_ASSERT(mSeedBank->mNumPackets == aFixedRow->mCount);
		}
		for (int i = 0; i < aFixedRow->mCount; i++)
		{
			mSeedBank->mSeedPackets[i].SetPacketType(aFixedRow->mSeeds[i]);
		}
		// 冒险 15 级砸僵尸重定向：第 3 槽为樱桃炸弹（挑战模式为寒冰菇，表外特例）
		if (aGameMode == GameMode::GAMEMODE_ADVENTURE && Lawn::IsWhackAZombieLevel())
		{
			mSeedBank->mSeedPackets[2].SetPacketType(SeedType::SEED_CHERRYBOMB);
		}
	}
	else if (!ChooseSeedsOnCurrentLevel() && !HasConveyorBeltSeedBank())
	{
		mSeedBank->mNumPackets = GetNumSeedsInBank();
		// 卡槽错误的关卡，依次填充所有卡牌
		for (int i = 0; i < mSeedBank->mNumPackets; i++)
		{
			mSeedBank->mSeedPackets[i].SetPacketType((SeedType)i);
		}
	}
	// 将所有子控件标记为已变动
	MarkAllDirty();

	mPaused = false;
	mOutOfMoneyEndTimeNs = 0;
	if (StageHasFog())
	{
		mFogBlownCountDown.Arm(mFieldTimeNs, 200);
		mFogOffset = 1065 - LeftFogColumn() * 80;
	}
	// 关卡玩法相关的初始化
	mChallenge->InitLevel();
}

Reanimation* Board::CreateRakeReanim(float theRakeX, float theRakeY)
{
	Reanimation* aReanim = Effects::NewReanimationPtr(theRakeX + 20, theRakeY, BoardDrawPlacement::BeforeBackdrop(), REANIM_RAKE, static_cast<std::int64_t>(mLevelTimeNs));
	aReanim->ApplyRate(0.0f);
	aReanim->ChangeLoopType(ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD);
	return aReanim;
}

//0x40B9C0
void Board::PlaceRake()
{
	if (!Lawn::playerInfo->mPurchases[(int)StoreItem::STORE_ITEM_RAKE])
		return;

	int aGridX = 7;
	if (Lawn::IsScaryPotterLevel())
	{
		GridItem* aGridItem = nullptr;
		for (unsigned gridSlot = 0; gridSlot < BoardState::gridItems.AllocationEnd(); ++gridSlot)
		{
			if (!BoardState::gridItems.IsAllocated(gridSlot))
				continue;
			aGridItem = &BoardState::gridItems[gridSlot];
			if (aGridItem->mGridItemType == GridItemType::GRIDITEM_SCARY_POT && aGridItem->mGridX <= aGridX && aGridItem->mGridX > 0)
			{
				aGridX = aGridItem->mGridX - 1;
			}
		}
	}
	else
	{
		if (!StageHasZombieWalkInFromRight() || Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_BEGHOULED ||
			Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_BEGHOULED_TWIST || Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_BOBSLED_BONANZA)
			return;
	}

	int aPickCount = 0;
	TodWeightedArray aPickArray[MAX_GRID_SIZE_Y];
	for (int aRow = 0; aRow < MAX_GRID_SIZE_Y; aRow++)
	{
		if (aRow != 5 && mPlantRow[aRow] == PlantRowType::PLANTROW_NORMAL)
		{
			aPickArray[aPickCount].mWeight = 1;
			aPickArray[aPickCount].mItem = aRow;
			aPickCount++;
		}
	}
	if (aPickCount == 0)
		return;

	int aGridY = TodPickFromWeightedArray(aPickArray, aPickCount);
	Lawn::playerInfo->mPurchases[(int)StoreItem::STORE_ITEM_RAKE]--;
	GridItem* aRake = AddGridItem(GridItemType::GRIDITEM_RAKE, aGridX, aGridY);
	aRake->mPosX = GridToPixelX(aGridX, aGridY);
	aRake->mPosY = GridToPixelY(aGridX, aGridY);
	aRake->mGridItemReanimID = Effects::ReanimationGetID(CreateRakeReanim(aRake->mPosX, aRake->mPosY));
	aRake->mGridItemState = GridItemState::GRIDITEM_STATE_RAKE_ATTRACTING;
}

//0x40BC70
void Board::InitLawnMowers()
{
	GameMode aGameMode = Lawn::gameMode;
	// 这里优化一下原版的代码，事先列举一些不创建小推车的关卡
	if (aGameMode == GameMode::GAMEMODE_MINIGAME_BEGHOULED || aGameMode == GameMode::GAMEMODE_MINIGAME_BEGHOULED_TWIST ||
		aGameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN || aGameMode == GameMode::GAMEMODE_TREE_OF_WISDOM ||
		aGameMode == GameMode::GAMEMODE_MINIGAME_LAST_STAND || aGameMode == GameMode::GAMEMODE_MINIGAME_ZOMBIQUARIUM ||
		Lawn::IsSquirrelLevel() || Lawn::IsIZombieLevel() || (StageHasRoof() && !Lawn::playerInfo->mPurchases[StoreItem::STORE_ITEM_ROOF_CLEANER]))
		return;

	for (int aRow = 0; aRow < MAX_GRID_SIZE_Y; aRow++)
	{
		if ((aGameMode == GameMode::GAMEMODE_LIMBO_RESODDED && aRow <= 4) ||
			(Lawn::IsAdventureMode() && mLevel == 35) ||   // 这里原版没有对于行的判断，故冒险模式 4-5 关卡有 6 行小推车
			(!Lawn::IsScaryPotterLevel() && mPlantRow[aRow] != PlantRowType::PLANTROW_DIRT))  // 除冒险模式 4-5 关卡外的破罐者模式关卡无小推车
		{
			if (BoardState::lawnMowers.Size() == LAWNMOWER_POOL_CAPACITY)
			    return;
			const auto id = BoardState::lawnMowers.Alloc(*this, aRow);
			BoardState::lawnMowers[id].mVisible = false;
		}
	}
}

//0x40BD30
bool Board::ChooseSeedsOnCurrentLevel()
{
	if (Lawn::IsChallengeWithoutSeedBank() || HasConveyorBeltSeedBank())
		return false;

	if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ICE ||
		Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_BEGHOULED ||
		Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_BEGHOULED_TWIST ||
		Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_ZOMBIQUARIUM)
		return false;

	if (Lawn::IsIZombieLevel() || Lawn::IsSlotMachineLevel())
		return false;

	return (!Lawn::IsFirstTimeAdventureMode() || mLevel > 7);
}

//0x40BE00
// GOTY @Patoke: 0x40E6A0
void Board::StartLevel()
{
	mCoinBankFadeCount.Arm(mBoardUiTimeNs, 0);
	Profiles::lastLevelStats.mUnusedLawnMowers = 0;
	mChallenge->StartLevel();

	if (Lawn::gameMode == GameMode::GAMEMODE_SURVIVAL_ENDLESS_STAGE_1 ||
		Lawn::gameMode == GameMode::GAMEMODE_SURVIVAL_ENDLESS_STAGE_2 ||
		Lawn::gameMode == GameMode::GAMEMODE_SURVIVAL_ENDLESS_STAGE_3 ||
		Lawn::gameMode == GameMode::GAMEMODE_SURVIVAL_ENDLESS_STAGE_4 ||
		Lawn::gameMode == GameMode::GAMEMODE_SURVIVAL_ENDLESS_STAGE_5)
	{
		if (GetSurvivalFlagsCompleted() >= 20) {
			if (Lawn::playerInfo && !Lawn::playerInfo->mEarnedAchievements[Immortal])
			{
				ReportAchievement::GiveAchievement(Immortal, true);
			}
		}
	}

	if (Lawn::IsSurvivalMode() && mChallenge->mSurvivalStage > 0)
	{
		App::EraseFile(GetSavedGameName(Lawn::gameMode, Lawn::playerInfo->mId));
		FreezeEffectsForCutscene(false);
		Lawn::soundSystem->GamePause(false);
	}

	if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ICE ||
		Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN ||
		Lawn::gameMode == GameMode::GAMEMODE_TREE_OF_WISDOM ||
		Lawn::gameMode == GameMode::GAMEMODE_INTRO ||
		Lawn::IsFinalBossLevel())
		return;

	Lawn::music->StartGameMusic();
}

//0x40BF10
unsigned Board::GetBottomLawnMowerSlot()
{
	LawnMower* aLawnMower = nullptr;
	unsigned bottom = BoardState::lawnMowers.InvalidID;
	for (unsigned poolSlot = 0; poolSlot < BoardState::lawnMowers.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::lawnMowers.IsAllocated(poolSlot))
			continue;
		aLawnMower = &BoardState::lawnMowers[poolSlot];
		if (aLawnMower->mMowerState == LawnMowerState::MOWER_TRIGGERED || aLawnMower->mMowerState == LawnMowerState::MOWER_SQUISHED)
			continue;

		if (bottom == BoardState::lawnMowers.InvalidID || BoardState::lawnMowers[bottom].mRow < aLawnMower->mRow)
		{
			bottom = poolSlot;
		}
	}
	return bottom;
}

//0x40BF60
// GOTY @Patoke: 0x40E860
void Board::UpdateLevelEndSequence()
{
    const auto previous = mEndSequenceTimeNs;
    const auto next = Sexy::Deadline::Add(previous, Sexy::gUpdateIntervalNs);
	if (mNextSurvivalStageCounter.Pending(mEndSequenceTimeNs))
	{
		if (!IsScaryPotterDaveTalking())
		{
			// Combat has already run for this step. Persist the legacy one-tick
			// repick marker even when a long native update crossed the deadline.
			if (Lawn::IsSurvivalMode() && mNextSurvivalStageCounter.Due(next))
			{
				const auto deadline = mNextSurvivalStageCounter;
				mNextSurvivalStageCounter.Arm(mEndSequenceTimeNs, 1);
				TryToSaveGame();
				mNextSurvivalStageCounter = deadline;
			}
			mEndSequenceTimeNs = next;
			if (Lawn::IsAdventureMode() && Lawn::IsScaryPotterLevel() && mNextSurvivalStageCounter.Crossed(mEndSequenceTimeNs, 300))
			{
				CrazyDave::Enter();
				CrazyDave::TalkIndex(mChallenge->mSurvivalStage == 0 ? 2700 : 2800);
				mChallenge->PuzzleNextStageClear();
				mNextSurvivalStageCounter.Arm(mEndSequenceTimeNs, 100);
			}
		}

		if (mNextSurvivalStageCounter.Due(mEndSequenceTimeNs))
		{
			if (Lawn::IsScaryPotterLevel())
			{
				if (Lawn::IsAdventureMode())
					return;

				if (!IsFinalScaryPotterStage())
				{
					mChallenge->PuzzleNextStageClear();
					mChallenge->ScaryPotterPopulate();
				}
			}
			else if (Lawn::IsEndlessIZombie(Lawn::gameMode))
			{
				mChallenge->PuzzleNextStageClear();
				mChallenge->IZombieInitLevel();
			}
			else if (Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_LAST_STAND)
			{
				ClearAdvice(AdviceType::ADVICE_NONE);
			}
			else
			{
				CompleteSurvivalStage();
			}
			return;
		}
	}

	if (mBoardFadeOutCounter.mEndNs < 0)
		return;

	if (mBoardFadeOutCounter.Due(mEndSequenceTimeNs))
	{
		mLevelComplete = true;
		return;
	}
    mEndSequenceTimeNs = std::min(next, mBoardFadeOutCounter.mEndNs);
    if (mBoardFadeOutCounter.mEndNs - mEndSequenceTimeNs <= Sexy::TicksToNs(300) &&
        mBoardFadeOutCounter.mEndNs - previous > Sexy::TicksToNs(300))
	{
		if (!IsSurvivalStageWithRepick() && !(mLevel == 9 || mLevel == 19 || mLevel == 29 || mLevel == 39 || mLevel == 49))
		{
			Lawn::PlaySample(Sexy::SOUND_LIGHTFILL);
		}
	}

	if (CanDropLoot() && !IsSurvivalStageWithRepick())
	{
		// Preserve the scheduled spacing, including overshoot. Only consume
		// events up to the fade deadline; the board is retired immediately
		// afterwards, so a large final step must settle all preceding mowers.
		while (mScoreNextMowerCounter.Due(mEndSequenceTimeNs))
		{
			const auto slot = GetBottomLawnMowerSlot();
			if (slot == BoardState::lawnMowers.InvalidID)
			{
				mScoreNextMowerCounter.Arm(mEndSequenceTimeNs, 40);
				break;
			}
			// End-sequence time stops at the fade boundary, but battle time
			// has already consumed the whole update through next.
			const auto birthNs = static_cast<std::int64_t>(mLevelTimeNs) - (next - mScoreNextMowerCounter.mEndNs);
			mScoreNextMowerCounter.mEndNs = Sexy::Deadline::Add(mScoreNextMowerCounter.mEndNs, 400'000'000);
			auto* aLawnMower = &BoardState::lawnMowers[slot];
			AddPickup(aLawnMower->mPosX + 40, aLawnMower->mPosY + 40, PICKUP_GOLD, PICKUP_MOTION_LAWNMOWER_COIN, birthNs);
			SoundInstance* aSoundInstance = AcquireSoundWithFoleyCleanup(*App::soundManager, Lawn::soundSystem, Sexy::SOUND_POINTS);
			if (aSoundInstance)
			{
				aSoundInstance->Play(false, true);
				float aPitch = ClampFloat(6 - CountUntriggerLawnMowers(), 0.0f, 6.0f);
				aSoundInstance->AdjustPitch(aPitch);
			}
			FreeLawnMower(slot);
		}
	}
	if (mBoardFadeOutCounter.Due(mEndSequenceTimeNs))
	{
		// LAWNMOWER_COIN begins collection immediately. Coins created by
		// this terminal interval will have no subsequent Pickup::Update before
		// CheckForGameEnd destroys the board, so bank pending collections now.
		Pickup* aPickup = nullptr;
		for (unsigned poolSlot = 0; poolSlot < BoardState::pickups.AllocationEnd(); ++poolSlot)
		{
			if (!BoardState::pickups.IsAllocated(poolSlot))
				continue;
			aPickup = &BoardState::pickups[poolSlot];
			if (!aPickup->mIsBeingCollected) continue;
			aPickup->ScorePickup(this);
			FreePickup(poolSlot);
		}
		mLevelComplete = true;
	}
}

//0x40C2C0
void Board::CompleteEndLevelSequenceForSaving()
{
	if (CanDropLoot())
	{
		LawnMower* aLawnMower = nullptr;
		for (unsigned poolSlot = 0; poolSlot < BoardState::lawnMowers.AllocationEnd(); ++poolSlot)
		{
			if (!BoardState::lawnMowers.IsAllocated(poolSlot))
				continue;
			aLawnMower = &BoardState::lawnMowers[poolSlot];
			if (aLawnMower->mMowerState != LawnMowerState::MOWER_TRIGGERED && aLawnMower->mMowerState != LawnMowerState::MOWER_SQUISHED)
			{
				int aCoinValue = Pickup::GetCoinValue(PickupType::PICKUP_GOLD);
				Lawn::playerInfo->AddCoins(aCoinValue);
				mCoinsCollected += aCoinValue;
			}
		}
	}

	Pickup* aPickup = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::pickups.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::pickups.IsAllocated(poolSlot))
			continue;
		aPickup = &BoardState::pickups[poolSlot];
		if (aPickup->mIsBeingCollected)
            aPickup->ScorePickup(this);
        FreePickup(poolSlot);
	}

	Profiles::UpdatePlayerProfileForFinishingLevel();
}

//0x40C3E0
void Board::FadeOutLevel()
{
	if (Lawn::gameScene != GameScenes::SCENE_PLAYING)
	{
		RefreshSeedPacketFromCursor();
		Profiles::lastLevelStats.mUnusedLawnMowers = 0;
		mLevelComplete = true;
	}

	bool aNeedSoundEffect = true;
	if (Lawn::IsScaryPotterLevel() && !IsFinalScaryPotterStage())
	{
		aNeedSoundEffect = false;
	}
	else if (IsSurvivalStageWithRepick() || IsLastStandStageWithRepick() || Lawn::IsEndlessIZombie(Lawn::gameMode))
	{
		aNeedSoundEffect = false;
	}
	if (aNeedSoundEffect)
	{
		Lawn::music->StopAllMusic();
		if (Lawn::IsAdventureMode() && mLevel == 50)
		{
			Lawn::PlayFoley(FoleyType::FOLEY_FINAL_FANFARE);
		}
		else if (Lawn::TrophiesNeedForGoldSunflower() == 1)
		{
			Lawn::PlayFoley(FoleyType::FOLEY_FINAL_FANFARE);
		}
		else
		{
			Lawn::PlayFoley(FoleyType::FOLEY_WINMUSIC);
		}
	}

	if (Lawn::IsScaryPotterLevel() && !IsFinalScaryPotterStage())
	{
		mNextSurvivalStageCounter.Arm(mEndSequenceTimeNs, 500);
		if (Lawn::IsAdventureMode())
		{
			ClearAdvice(AdviceType::ADVICE_NONE);
		}
		else
		{
			mLevelAwardSpawned = true;
			SexyString aStreakStr = Lawn::IsEndlessScaryPotter(Lawn::gameMode) ? gStr.ADVICE_MORE_SCARY_POTS : gStr.ADVICE_3_IN_A_ROW;
			SexyString aMessage = TodReplaceNumberString(aStreakStr, UiTextPlaceholder::Streak, mChallenge->mSurvivalStage + 1);
			PuzzleSaveStreak();
			ClearAdvice(AdviceType::ADVICE_NONE);
			DisplayAdvice(aMessage, MessageStyle::MESSAGE_STYLE_BIG_MIDDLE, AdviceType::ADVICE_NONE);
		}
		return;
	}

	if (Lawn::IsEndlessIZombie(Lawn::gameMode))
	{
		mNextSurvivalStageCounter.Arm(mEndSequenceTimeNs, 500);
		SexyString aMessage = TodReplaceNumberString(gStr.ADVICE_MORE_IZOMBIE, UiTextPlaceholder::Streak, mChallenge->mSurvivalStage + 1);
		PuzzleSaveStreak();
		ClearAdvice(AdviceType::ADVICE_NONE);
		DisplayAdvice(aMessage, MessageStyle::MESSAGE_STYLE_BIG_MIDDLE, AdviceType::ADVICE_NONE);
		return;
	}

	if (IsLastStandStageWithRepick())
	{
		mNextSurvivalStageCounter.Arm(mEndSequenceTimeNs, 500);
		mChallenge->LastStandCompletedStage();
		return;
	}

	if (!IsSurvivalStageWithRepick())
	{
		RefreshSeedPacketFromCursor();
		Profiles::lastLevelStats.mUnusedLawnMowers = CountUntriggerLawnMowers();

		mBoardFadeOutCounter.Arm(mEndSequenceTimeNs, 600);
		if (mLevel == 9 || mLevel == 19 || mLevel == 29 || mLevel == 39 || mLevel == 49)
		{
			mBoardFadeOutCounter.Arm(mEndSequenceTimeNs, 500);
		}

		if (CanDropLoot())
		{
			mScoreNextMowerCounter.Arm(mEndSequenceTimeNs, 200);
		}

		Pickup* aPickup = nullptr;
		for (unsigned poolSlot = 0; poolSlot < BoardState::pickups.AllocationEnd(); ++poolSlot)
		{
			if (!BoardState::pickups.IsAllocated(poolSlot))
				continue;
			aPickup = &BoardState::pickups[poolSlot];
			aPickup->TryAutoCollectAfterLevelAward(this, poolSlot);
		}
	}
	else
	{
		TOD_ASSERT(Lawn::IsSurvivalMode());
		mNextSurvivalStageCounter.Arm(mEndSequenceTimeNs, 500);
		DisplayAdvice(gStr.ADVICE_MORE_ZOMBIES, MessageStyle::MESSAGE_STYLE_BIG_MIDDLE, AdviceType::ADVICE_NONE);
		Lawn::music->FadeOut(500);
		Lawn::PlaySample(Sexy::SOUND_HUGE_WAVE);
		for (int aRow = 0; aRow < MAX_GRID_SIZE_Y; aRow++)
		{
			mIceTimer[aRow].Arm(mFieldTimeNs, 500);
		}
	}

	App::SetCursor(CURSOR_POINTER);
}

void Board::DisplayAdvice(const SexyString& theAdvice, MessageStyle theMessageStyle, AdviceType theHelpIndex)
{
	if (theHelpIndex != AdviceType::ADVICE_NONE)
	{
		if (mHelpDisplayed[theHelpIndex])
			return;

		mHelpDisplayed[theHelpIndex] = true;
	}

	mAdvice->SetLabel(theAdvice, theMessageStyle);
	mHelpIndex = theHelpIndex;
}

//0x40CA10
void Board::DisplayAdviceAgain(const SexyString& theAdvice, MessageStyle theMessageStyle, AdviceType theHelpIndex)
{
	if (theHelpIndex != AdviceType::ADVICE_NONE)
	{
		mHelpDisplayed[theHelpIndex] = false;
	}
	DisplayAdvice(theAdvice, theMessageStyle, theHelpIndex);
}

//0x40CA50
void Board::ClearAdviceImmediately()
{
	ClearAdvice(AdviceType::ADVICE_NONE);
	mAdvice->mEndTimeNs = 0;
	mAdvice->ClearReanim();
}

//0x40CAB0
void Board::ClearAdvice(AdviceType theHelpIndex)
{
	if (theHelpIndex == AdviceType::ADVICE_NONE || theHelpIndex == mHelpIndex)
	{
		mAdvice->ClearLabel();
		mHelpIndex = AdviceType::ADVICE_NONE;
	}
}

static unsigned PickupDrawIndex(PickupDrawPhase thePhase)
{
	const auto anIndex = static_cast<unsigned>(thePhase);
	return anIndex < static_cast<unsigned>(PickupDrawPhase::Count) ?
		anIndex : static_cast<unsigned>(PickupDrawPhase::Bank);
}

Pickup* Board::PickupAtSlot(unsigned slot)
{
    return BoardState::pickups.IsAllocated(slot) ? &BoardState::pickups[slot] : nullptr;
}

void Board::FreePickup(unsigned slot)
{
    if (!BoardState::pickups.IsAllocated(slot))
        return;
    auto& pickup = BoardState::pickups[slot];
    SetPickupDrawSlot(slot, false);
    if (pickup.mType == PICKUP_USABLE_SEED_PACKET)
        DetachFieldCard(slot);
    else if (pickup.mIsBeingCollected && pickup.IsSun())
        BoardState::sunBeingCollected -= pickup.GetSunValue();
    if (Pickup::HasGift(pickup.mType))
        BoardState::giftPlants.Free(pickup.mGiftID);
    BoardState::pickups.bodies.Free(slot);
    BoardState::pickups.Free(slot);
}

void Board::SetPickupDrawSlot(unsigned slot, bool present)
{
    auto& slots = BoardState::pickups.mDrawSlots[PickupDrawIndex(BoardState::pickups[slot].mDrawPhase)];
    const auto position = std::lower_bound(slots.begin(), slots.end(), slot);
    const bool found = position != slots.end() && *position == slot;
    if (present && !found)
        slots.insert(position, static_cast<std::uint16_t>(slot));
    else if (!present && found)
        slots.erase(position);
}

void Board::ClearProjectiles()
{
    while (BoardState::projectiles.Size())
        BoardState::projectiles.Free(BoardState::projectiles.AllocationEnd() - 1);
}

void Board::FreeLawnMower(unsigned slot)
{
    auto& mower = BoardState::lawnMowers[slot];
    int row = mower.mRow;
    Effects::ReleaseOwnedReanimation(mower.mReanimID);
    BoardState::lawnMowers.Free(slot);
    if (mBonusLawnMowersRemaining > 0 && !HasLevelAwardDropped())
    {
        const auto id = BoardState::lawnMowers.Alloc(*this, row);
        BoardState::lawnMowers[id].mMowerState = MOWER_ROLLING_IN;
        --mBonusLawnMowersRemaining;
    }
}

void Board::ClearLawnMowers()
{
    while (BoardState::lawnMowers.Size())
    {
        const auto slot = BoardState::lawnMowers.AllocationEnd() - 1;
        Effects::ReleaseOwnedReanimation(BoardState::lawnMowers[slot].mReanimID);
        BoardState::lawnMowers.Free(slot);
    }
}

void Board::ClearPickups()
{
    while (BoardState::pickups.Size())
        FreePickup(BoardState::pickups.AllocationEnd() - 1);
    BoardState::sunBeingCollected = 0;
}

void Board::RebuildPickupDrawOrder()
{
	BoardState::sunBeingCollected = 0;
	for (auto& aSlots : BoardState::pickups.mDrawSlots)
		aSlots.clear();
	Pickup* pickup = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::pickups.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::pickups.IsAllocated(poolSlot))
			continue;
		pickup = &BoardState::pickups[poolSlot];
		if (pickup->mIsBeingCollected)
			BoardState::sunBeingCollected += pickup->GetSunValue();
		BoardState::pickups.mDrawSlots[PickupDrawIndex(pickup->mDrawPhase)].push_back(static_cast<std::uint16_t>(poolSlot));
	}
}

//0x40CB10
Pickup* Board::AddPickup(int theX, int theY, PickupType thePickupType, PickupMotion thePickupMotion, std::int64_t birthNs)
{
    if (BoardState::pickups.Size() == PICKUP_POOL_CAPACITY ||
        (Pickup::HasGift(thePickupType) && BoardState::giftPlants.Size() >= GARDEN_GIFT_CAPACITY))
        return nullptr;
    const auto id = BoardState::pickups.Alloc();
    Pickup* aPickup = &BoardState::pickups[id];
	try
	{
		aPickup->PickupInitialize(this, theX, theY, thePickupType, thePickupMotion, birthNs, id);
	}
	catch (...)
	{
		FreePickup(id);
		throw;
	}
	SetPickupDrawSlot(id, true);
	if (Lawn::IsFirstTimeAdventureMode() && mLevel == 1)
	{
		DisplayAdvice(gStr.ADVICE_CLICK_ON_SUN, MessageStyle::MESSAGE_STYLE_TUTORIAL_LEVEL1_STAY, AdviceType::ADVICE_CLICK_ON_SUN);
	}
	return aPickup;
}

static bool IsPlantCursor(CursorType type)
{
	return
		type == CursorType::CURSOR_TYPE_PLANT_FROM_BANK ||
		type == CursorType::CURSOR_TYPE_PLANT_FROM_PICKUP ||
		type == CursorType::CURSOR_TYPE_PLANT_FROM_GLOVE ||
		type == CursorType::CURSOR_TYPE_PLANT_FROM_DUPLICATOR ||
		type == CursorType::CURSOR_TYPE_PLANT_FROM_WHEEL_BARROW;
}

//0x40CCE0
bool Board::IsPlantInCursor()
{
	return IsPlantCursor(mCursorObject->mCursorType);
}

//0x40CD10
// GOTY @Patoke: 0x40F600
SeedType Board::GetSeedTypeInCursor()
{
	return GetSeedTypeInCursor(*mCursorObject);
}

SeedType Board::GetSeedTypeInCursor(const CursorObject& cursor)
{
	if (cursor.mCursorType == CursorType::CURSOR_TYPE_WHEEELBARROW)
	{
		PottedPlant* aPottedPlant = Lawn::zenGarden->GetPottedPlantInWheelbarrow();
		if (aPottedPlant)
		{
			return aPottedPlant->mSeedType;
		}
	}

	if (!IsPlantCursor(cursor.mCursorType))
	{
		return SeedType::SEED_NONE;
	}
	return cursor.mType == SeedType::SEED_IMITATER ? cursor.mImitaterType : cursor.mType;
}

//0x40CD80
void Board::RefreshSeedPacketFromCursor()
{
	if (mCursorObject->mCursorType == CursorType::CURSOR_TYPE_PLANT_FROM_PICKUP)
	{
		PickupAtSlot(mCursorObject->mPickupID)->DroppedUsableSeed();
	}
	else if (mCursorObject->mCursorType == CursorType::CURSOR_TYPE_PLANT_FROM_BANK)
	{
		TOD_ASSERT(mCursorObject->mSeedBankIndex >= 0 && mCursorObject->mSeedBankIndex < mSeedBank->mNumPackets);
		mSeedBank->mSeedPackets[mCursorObject->mSeedBankIndex].Activate();
	}
	ClearCursor();
}

//0x40CE00
bool Board::IsPoolSquare(int theGridX, int theGridY)
{
	if (theGridX >= 0 && theGridY >= 0)
	{
		TOD_ASSERT(theGridX < MAX_GRID_SIZE_X && theGridY < MAX_GRID_SIZE_Y);
		return mGridSquareType[theGridX][theGridY] == GridSquareType::GRIDSQUARE_POOL;
	}
	return false;
}

//0x40CE20
Plant* Board::NewPlant(int theGridX, int theGridY, SeedType theSeedType, SeedType theImitaterType, std::int64_t birthNs)
{
	const auto seed = theSeedType == SEED_IMITATER ? theImitaterType : theSeedType;
	if (!PlantFitsColumns(theGridX, seed))
		return nullptr;
	theGridY = std::clamp(theGridY, 0, MAX_GRID_SIZE_Y - 1);
	const auto nowNs = static_cast<std::int64_t>(mLevelTimeNs);
	if (birthNs < 0) birthNs = nowNs;
	const auto visualBirthNs = ReanimClock::Subtract(Effects::animations->mVisualTimeNs, nowNs - birthNs);
	const auto id = TryAllocateActor(BoardState::plants);
	Plant* aPlant = BoardState::plants.Find(id);
	if (!aPlant)
	    return nullptr;
	try
	{
		aPlant->mIsOnBoard = true;
		aPlant->PlantInitialize(birthNs, visualBirthNs, birthNs, theGridX, theGridY, theSeedType, theImitaterType, &BoardState::magnetItems);
	}
	catch (...)
	{
		BoardState::plants.Free(id);
		throw;
	}
	RegisterPlantCellBucket(static_cast<PlantID>(id));
	if (BoardState::upgradePricesValid && !IsPlantDeadAt(BoardState::plants.SlotOf(id)))
		AdjustUpgradePrices(aPlant->mSeedType, kUpgradePriceStep);
	return aPlant;
}

//0x40CE60
// 格桶第二批审计（2026-10-03）：本函数无植物池扫描（种植特效只发
// 音效/粒子，不同格找植物）——桶化名单所列"种植特效找同格植物"形态
// 不存在，无改造对象。AddPlant 内 NewPlant 先注册进链再调本函数的
// 时序问题随之不适用。
void Board::DoPlantingEffects(int theGridX, int theGridY, Plant* thePlant, std::int64_t birthNs)
{
	if (birthNs < 0) birthNs = static_cast<std::int64_t>(mLevelTimeNs);
	int aXPos = GridToPixelX(theGridX, theGridY) + 41;
	int aYPos = GridToPixelY(theGridX, theGridY) + 74;
	if (thePlant)
	{
		if (thePlant->mSeedType == SeedType::SEED_LILYPAD)
		{
			aYPos += 15;
		}
		else if (thePlant->mSeedType == SeedType::SEED_FLOWERPOT)
		{
			aYPos += 30;
		}
	}

	if (mBackground == BackgroundType::BACKGROUND_GREENHOUSE)
	{
		Lawn::PlayFoley(FoleyType::FOLEY_CERAMIC);
		return;
	}
	if (mBackground == BackgroundType::BACKGROUND_ZOMBIQUARIUM)
	{
		Lawn::PlayFoley(FoleyType::FOLEY_PLANT_WATER);
		return;
	}
	if (Plant::IsFlying(thePlant->mSeedType))
	{
		Lawn::PlayFoley(FoleyType::FOLEY_PLANT);
		return;
	}

	if (IsPoolSquare(theGridX, theGridY))
	{
		Lawn::PlayFoley(FoleyType::FOLEY_PLANT_WATER);
		Effects::AddTodParticle(aXPos, aYPos, BoardDrawPlacement::OnScreen(ScreenDrawPass::LawnTop, 1), ParticleEffect::PARTICLE_PLANTING_POOL, birthNs);
	}
	else
	{
		Lawn::PlayFoley(FoleyType::FOLEY_PLANT);
		Effects::AddTodParticle(aXPos, aYPos, BoardDrawPlacement::OnScreen(ScreenDrawPass::LawnTop, 1), ParticleEffect::PARTICLE_PLANTING, birthNs);
	}
}

//0x40D120
// GOTY @Patoke: 0x40FA10
Plant* Board::AddPlant(int theGridX, int theGridY, SeedType theSeedType, SeedType theImitaterType, std::int64_t birthNs)
{
	Plant* aPlant = NewPlant(theGridX, theGridY, theSeedType, theImitaterType, birthNs);
	if (!aPlant)
		return nullptr;
	DoPlantingEffects(theGridX, aPlant->mRow, aPlant, birthNs);
	mChallenge->PlantAdded(aPlant);

	// 1073 0x40FADF records the copied seed even before the imitater transforms.
	const auto plantedSeed = theSeedType == SEED_IMITATER ? theImitaterType : theSeedType;
	if (plantedSeed == SeedType::SEED_PEASHOOTER ||
		plantedSeed == SeedType::SEED_SNOWPEA ||
		plantedSeed == SeedType::SEED_REPEATER ||
		plantedSeed == SeedType::SEED_THREEPEATER ||
		plantedSeed == SeedType::SEED_SPLITPEA ||
		plantedSeed == SeedType::SEED_GATLINGPEA)
	{
		mPeaShooterUsed = true;
	}
	if (plantedSeed == SeedType::SEED_CABBAGEPULT ||
		plantedSeed == SeedType::SEED_KERNELPULT ||
		plantedSeed == SeedType::SEED_MELONPULT ||
		plantedSeed == SeedType::SEED_WINTERMELON)
	{
		mCatapultPlantsUsed = true;
	}

	if (Plant::IsFungus(plantedSeed))
		mMushroomsUsed = true;
	else if (plantedSeed != SEED_INSTANT_COFFEE)
		mMushroomAndCoffeeBeansOnly = false;

	return aPlant;
}

//0x40D1A0
// GOTY @Patoke: 0x40FBA0
Plant* Board::GetPumpkinAt(int theGridX, int theGridY)
{
	// O(1) 桶读（南瓜层）：mSeedType==SEED_PUMPKINSHELL 判定保留——
	// 模仿者南瓜解析进南瓜层，但原全池扫按裸类型不认它，语义逐字保持。
	Plant* aPlant = GetCellPlant(theGridY, theGridX, 2 /* PLANT_CELL_PUMPKIN */);
	if (aPlant != nullptr && !aPlant->NotOnGround() && aPlant->mSeedType == SeedType::SEED_PUMPKINSHELL)
	{
		return aPlant;
	}
	return nullptr;
}

//0x40D220
Plant* Board::GetFlowerPotAt(int theGridX, int theGridY)
{
	if (static_cast<unsigned int>(theGridX) < MAX_GRID_SIZE_X &&
		static_cast<unsigned int>(theGridY) < MAX_GRID_SIZE_Y)
	{
		for (Plant* plant = FirstCellAnchor(theGridY, theGridX, PLANT_CELL_UNDER);
			plant != nullptr; plant = NextCellAnchor(plant))
		{
			if (plant->mSeedType == SeedType::SEED_FLOWERPOT && !plant->IsDead() && !plant->NotOnGround())
				return plant;
		}
		return nullptr;
	}

	// Plants outside the board's indexed cells have no cell chain.
	Plant* aPlant = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::plants.IsAllocated(poolSlot))
			continue;
		aPlant = &BoardState::plants[poolSlot];
		if (IsPlantDeadAt(poolSlot)) continue;
		if (aPlant->mPlantCol == theGridX && aPlant->mRow == theGridY && !aPlant->NotOnGround() && aPlant->mSeedType == SeedType::SEED_FLOWERPOT)
		{
			return aPlant;
		}
	}
	return nullptr;
}

//0x40D2A0
namespace
{
// These indexes are shared by the active board. Construction and loading
// both rebuild them from the board's own pools.
// Each plant belongs to one ascending anchor chain. A cob cannon covers the
// next column logically, without sharing its link with a second stack.
constexpr uint16_t PLANT_CELL_NEXT_NONE = 0xFFFF;
// 桶表尺寸统一走 Board.h 的 PLANT_POOL_CAPACITY（改版扩容单点改）
constexpr int PLANT_POOL_SLOTS = PLANT_POOL_CAPACITY;
static_assert(MAX_GRID_SIZE_X * PLANT_CELL_COUNT <= 64);

constexpr uint64_t PlantDrawCellBit(int theCol, int theLayer)
{
	return uint64_t{1} << ((MAX_GRID_SIZE_X - 1 - theCol) * PLANT_CELL_COUNT + theLayer);
}

template<typename T>
static void UpdateOrderedDrawList(std::vector<T>& theEntries, const T& theValue, bool theVisible)
{
    const auto aPosition = std::lower_bound(theEntries.begin(), theEntries.end(), theValue);
    const bool aFound = aPosition != theEntries.end() && !(theValue < *aPosition);
    if (theVisible && !aFound)
        theEntries.insert(aPosition, theValue);
    else if (!theVisible && aFound)
        theEntries.erase(aPosition);
}

namespace PlantIndex
{
	uint16_t cells[MAX_GRID_SIZE_Y][MAX_GRID_SIZE_X][PLANT_CELL_COUNT];
	uint16_t next[PLANT_POOL_SLOTS];
	uint64_t occupied[MAX_GRID_SIZE_Y];
	// The golden watering can reach four plants and their four pots.
	constexpr std::uint8_t kPotHighlight = 255;
	std::array<unsigned int, 8> highlightIds{};
	uint64_t planternCoverage = 0;
	uint16_t fogLights[MAX_GRID_SIZE_X][MAX_GRID_SIZE_Y + 1]{};
	int fogShift = 0;
	bool lightDirty = true;
	std::uint8_t highlightCount = 0;

	// A pot is exclusive with plant highlights. The first entry holds its grid item slot.
	void TrackPotHighlight(unsigned int id)
	{
		highlightIds[0] = id;
		highlightCount = kPotHighlight;
	}

	void TrackHighlight(PlantID id)
	{
		if (highlightCount < highlightIds.size())
			highlightIds[highlightCount++] = id;
		else if (highlightCount == highlightIds.size())
			++highlightCount; // Overflow: clear the whole pool on the next pointer update.
	}

	void Clear()
	{
		std::memset(cells, 0xFF, sizeof(cells));
		std::memset(next, 0xFF, sizeof(next));
		std::fill_n(occupied, MAX_GRID_SIZE_Y, uint64_t{0});
		highlightCount = 0;
		lightDirty = true;
	}
}

void HighlightPlant(Board& theBoard, Plant& thePlant)
{
	if (thePlant.mHighlighted)
		return;
	PlantIndex::TrackHighlight(static_cast<PlantID>(BoardState::plants.IDOf(&thePlant)));
	thePlant.mHighlighted = true;
}


// Cell layer classification for bucket registration; the seed type has
// already been resolved for imitater plants.
int ResolvePlantCellLayer(SeedType theSeedType, GameMode theGameMode)
{
	if (Plant::IsFlying(theSeedType))
	{
		return PLANT_CELL_FLYING;
	}
	if (theSeedType == SeedType::SEED_FLOWERPOT || (theSeedType == SeedType::SEED_LILYPAD && theGameMode != GameMode::GAMEMODE_LIMBO_ZEN_GARDEN))
	{
		return PLANT_CELL_UNDER;
	}
	if (theSeedType == SeedType::SEED_PUMPKINSHELL)
	{
		return PLANT_CELL_PUMPKIN;
	}
	return PLANT_CELL_NORMAL;
}

SeedType ResolvePlantSeedType(const Plant* thePlant)
{
	if (thePlant->mSeedType == SeedType::SEED_IMITATER && thePlant->mImitaterType != SeedType::SEED_NONE)
	{
		return thePlant->mImitaterType;
	}
	return thePlant->mSeedType;
}

// A physical cell can also contain a cannon anchored one column to its left.
template<class Visit>
void VisitCoveredPlants(Board& board, int row, int col, int layer, Visit visit)
{
	for (auto slot = PlantIndex::cells[row][col][layer]; slot != PLANT_CELL_NEXT_NONE; slot = PlantIndex::next[slot])
		visit(slot, board.PlantAtSlot(slot));

	if (layer != PLANT_CELL_NORMAL || col == 0)
		return;
	for (auto slot = PlantIndex::cells[row][col - 1][layer]; slot != PLANT_CELL_NEXT_NONE; slot = PlantIndex::next[slot])
	{
		auto* plant = board.PlantAtSlot(slot);
		if (ResolvePlantSeedType(plant) == SEED_COBCANNON)
			visit(slot, plant);
	}
}

Plant* HighestCellPlant(Board& board, int row, int col, int layer, bool groundedOnly, unsigned before = PLANT_POOL_CAPACITY)
{
	Plant* result = nullptr;
	int best = -1;
	VisitCoveredPlants(board, row, col, layer, [&](int slot, Plant* candidate) {
		if (slot > best && static_cast<unsigned>(slot) < before && (!groundedOnly || !candidate->NotOnGround()))
		{
			best = slot;
			result = candidate;
		}
	});
	return result;
}

// Rows and cross-row bosses use the same fixed-capacity, slot-ordered storage.
constexpr uint16_t ZOMBIE_ROWSEG_NONE = 0xFFFF;
namespace ZombieIndex
{
	// First dimension is mMindControlled. Street previews only use specialDraws.
	uint16_t rows[2][MAX_GRID_SIZE_Y][ZOMBIE_POOL_CAPACITY];
	uint16_t rowCount[2][MAX_GRID_SIZE_Y];
	uint16_t bossCount;
	uint16_t bosses[ZOMBOSS_CAPACITY];
	std::vector<std::uint16_t> specialDraws;
	// Position within the row or boss list, indexed by zombie slot.
	uint16_t position[ZOMBIE_POOL_CAPACITY];

	void Clear()
	{
		std::memset(rowCount, 0, sizeof(rowCount));
		bossCount = 0;
		specialDraws.clear();
		std::memset(position, 0xFF, sizeof(position));
	}
}

// Rendering consumes both ordered streams without staging a combined row.
template<class Visit>
void VisitZombieRow(int row, Visit visit)
{
	const auto* normal = ZombieIndex::rows[false][row];
	const auto* charmed = ZombieIndex::rows[true][row];
	const auto* normalEnd = normal + ZombieIndex::rowCount[false][row];
	const auto* charmedEnd = charmed + ZombieIndex::rowCount[true][row];
	while (normal != normalEnd && charmed != charmedEnd)
		visit(*normal < *charmed ? *normal++ : *charmed++);
	while (normal != normalEnd)
		visit(*normal++);
	while (charmed != charmedEnd)
		visit(*charmed++);
}

// 升序插入/删除：搬移同步回写反向指针；定位用反向指针 O(1)
template<size_t Capacity>
void RowSegInsert(uint16_t (&theArr)[Capacity], uint16_t& theCount, uint16_t theSlot)
{
	TOD_ASSERT(theCount < Capacity);
	uint16_t aPos = theCount;
	while (aPos > 0 && theArr[aPos - 1] > theSlot)
	{
		theArr[aPos] = theArr[aPos - 1];
		ZombieIndex::position[theArr[aPos]] = aPos;
		aPos--;
	}
	theArr[aPos] = theSlot;
	ZombieIndex::position[theSlot] = aPos;
	theCount++;
}

void RowSegRemove(uint16_t* theArr, uint16_t& theCount, uint16_t theSlot)
{
	const uint16_t aPos = ZombieIndex::position[theSlot];
	TOD_ASSERT(aPos != ZOMBIE_ROWSEG_NONE && aPos < theCount && theArr[aPos] == theSlot);
	for (uint16_t i = (uint16_t)(aPos + 1); i < theCount; i++)
	{
		theArr[i - 1] = theArr[i];
		ZombieIndex::position[theArr[i - 1]] = (uint16_t)(i - 1);
	}
	theCount--;
	ZombieIndex::position[theSlot] = ZOMBIE_ROWSEG_NONE;
}

}  // namespace

void Board::GetPlantsOnLawn(int theGridX, int theGridY, PlantsOnLawn* thePlantOnLawn)
{
	thePlantOnLawn->mUnderPlant = nullptr;
	thePlantOnLawn->mPumpkinPlant = nullptr;
	thePlantOnLawn->mFlyingPlant = nullptr;
	thePlantOnLawn->mNormalPlant = nullptr;

	if (theGridX < 0 || theGridX >= MAX_GRID_SIZE_X || theGridY < 0 || theGridY >= MAX_GRID_SIZE_Y)
		return;

	if (Lawn::IsWallnutBowlingLevel() && !mCutScene->IsInShovelTutorial())
		return;

	// Select the highest grounded slot across the anchor and any left-hand cannon.
	for (int aLayer = 0; aLayer < PLANT_CELL_COUNT; aLayer++)
	{
		Plant* aPlant = HighestCellPlant(*this, theGridY, theGridX, aLayer, true);
		if (aPlant == nullptr)
			continue;
		switch (aLayer)
		{
		case PLANT_CELL_UNDER: thePlantOnLawn->mUnderPlant = aPlant; break;
		case PLANT_CELL_PUMPKIN: thePlantOnLawn->mPumpkinPlant = aPlant; break;
		case PLANT_CELL_FLYING: thePlantOnLawn->mFlyingPlant = aPlant; break;
		default: thePlantOnLawn->mNormalPlant = aPlant; break;
		}
	}
}

// 桶维护：注册/注销/重建。调用点 = NewPlant（注册）、ReleaseDeadPlants
// （注销）、Beghouled 交换与禅园搬盆（先注销后改坐标再注册）、池
// FreeAll/装载后（Clear+Rebuild）。
std::uint64_t Board::OccupiedPlantCells(int row, int firstCol) const
{
	if (static_cast<unsigned>(row) >= MAX_GRID_SIZE_Y || static_cast<unsigned>(firstCol) >= MAX_GRID_SIZE_X)
		return 0;
	const auto highest = PlantDrawCellBit(firstCol, PLANT_CELL_COUNT - 1);
	return PlantIndex::occupied[row] & ((highest << 1) - 1);
}

Plant* Board::FirstCellAnchor(int row, int col, int layer)
{
	if (static_cast<unsigned>(row) >= MAX_GRID_SIZE_Y || static_cast<unsigned>(col) >= MAX_GRID_SIZE_X ||
		static_cast<unsigned>(layer) >= PLANT_CELL_COUNT)
		return nullptr;
	return PlantAtSlot(PlantIndex::cells[row][col][layer]);
}

// Destructive operations visit the top slot first. Re-read the cell after
// each callback, including cannons anchored in the neighbouring column.
Plant* Board::PreviousCellPlant(int row, int col, int layer, unsigned& before)
{
	if (!before || static_cast<unsigned>(row) >= MAX_GRID_SIZE_Y || static_cast<unsigned>(col) >= MAX_GRID_SIZE_X ||
		static_cast<unsigned>(layer) >= PLANT_CELL_COUNT)
		return nullptr;
	auto* plant = HighestCellPlant(*this, row, col, layer, false, before);
	before = plant ? PlantSlotOf(plant) : 0;
	return plant;
}

Plant* Board::GetCellPlant(int row, int col, int layer)
{
	if (static_cast<unsigned>(row) >= MAX_GRID_SIZE_Y || static_cast<unsigned>(col) >= MAX_GRID_SIZE_X ||
		static_cast<unsigned>(layer) >= PLANT_CELL_COUNT)
		return nullptr;
	return HighestCellPlant(*this, row, col, layer, false);
}

Plant* Board::PlantAtSlot(unsigned int theSlot)
{
	if (!BoardState::plants.IsAllocated(theSlot))
		return nullptr;
	return &BoardState::plants[theSlot];
}

unsigned int Board::PlantSlotOf(const Plant* thePlant)
{
	TOD_ASSERT(BoardState::plants.IndexOf(thePlant) == thePlant->mActorSlot);
	return thePlant->mActorSlot;
}

Plant* Board::NextCellAnchor(const Plant* thePlant)
{
	const uint16_t aNext = PlantIndex::next[PlantSlotOf(thePlant)];
	return aNext == PLANT_CELL_NEXT_NONE ? nullptr : PlantAtSlot(aNext);
}


static void InsertPlantSlot(uint16_t& theHead, unsigned int theSlot)
{
	auto* aLink = &theHead;
	while (*aLink != PLANT_CELL_NEXT_NONE && *aLink < theSlot)
		aLink = &PlantIndex::next[*aLink];
	if (*aLink == theSlot)
		return;
	PlantIndex::next[theSlot] = *aLink;
	*aLink = static_cast<uint16_t>(theSlot);
}

static void RemovePlantSlot(uint16_t& theHead, unsigned int theSlot)
{
	auto* aLink = &theHead;
	while (*aLink != PLANT_CELL_NEXT_NONE && *aLink != theSlot)
		aLink = &PlantIndex::next[*aLink];
	if (*aLink == theSlot)
	{
		*aLink = PlantIndex::next[theSlot];
		PlantIndex::next[theSlot] = PLANT_CELL_NEXT_NONE;
	}
}

void Board::RegisterPlantCellBucket(PlantID id)
{
	auto* thePlant = BoardState::plants.Find(id);
	if (!thePlant || static_cast<unsigned>(thePlant->mRow) >= MAX_GRID_SIZE_Y ||
		static_cast<unsigned>(thePlant->mPlantCol) >= MAX_GRID_SIZE_X)
		return;
	const unsigned aSlot = BoardState::plants.SlotOf(id);
	const int aLayer = ResolvePlantCellLayer(ResolvePlantSeedType(thePlant), Lawn::gameMode);
	InsertPlantSlot(PlantIndex::cells[thePlant->mRow][thePlant->mPlantCol][aLayer], aSlot);
	const auto cell = PlantDrawCellBit(thePlant->mPlantCol, aLayer);
	PlantIndex::occupied[thePlant->mRow] |= cell;
	InvalidateLightCoverage(thePlant->mSeedType);
}

void Board::UnregisterPlantCellBucket(Plant* thePlant, int theRow, int theOldCol)
{
	if (!thePlant || static_cast<unsigned>(theRow) >= MAX_GRID_SIZE_Y ||
		static_cast<unsigned>(theOldCol) >= MAX_GRID_SIZE_X)
		return;
	const int layer = ResolvePlantCellLayer(ResolvePlantSeedType(thePlant), Lawn::gameMode);
	auto& head = PlantIndex::cells[theRow][theOldCol][layer];
	RemovePlantSlot(head, PlantSlotOf(thePlant));
	InvalidateLightCoverage(thePlant->mSeedType);
	if (head == PLANT_CELL_NEXT_NONE)
		PlantIndex::occupied[theRow] &= ~PlantDrawCellBit(theOldCol, layer);
}

void Board::MovePlantCellBucket(Plant* thePlant, int theOldRow, int theOldCol)
{
	// 移动点专用（坐标字段已改写后调用）：层归属不随移动变，先从旧格
	// 链摘除，再注册进新格
	if (!thePlant)
		return;
	UnregisterPlantCellBucket(thePlant, theOldRow, theOldCol);
	RegisterPlantCellBucket(static_cast<PlantID>(BoardState::plants.IDOf(thePlant)));
}

void Board::RebuildPlantCellBucket()
{
	BoardState::upgradePricesValid = false;
	PlantIndex::Clear();
	// Derived state is reconstructed from generation-checked IDs after loading.
	Zombie* zombie = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::zombies.IsAllocated(poolSlot))
			continue;
		zombie = &BoardState::zombies[poolSlot];
		zombie->mGrabbedByKelp = false;
	}
	Plant* aPlant = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::plants.IsAllocated(poolSlot))
			continue;
		aPlant = &BoardState::plants[poolSlot];
		if (IsPlantDeadAt(poolSlot)) continue;
		const auto id = BoardState::plants.IDOf(aPlant);
		RegisterPlantCellBucket(static_cast<PlantID>(id));
		if (aPlant->mSeedType == SEED_TANGLEKELP)
		{
			if (auto* target = ZombieTryToGet(aPlant->mKelpTarget))
				target->mGrabbedByKelp = true;
		}
		// Older saves can contain active highlights. Track them until the next pointer update.
		if (aPlant->mHighlighted)
			PlantIndex::TrackHighlight(static_cast<PlantID>(id));
	}
}

void Board::FreeGridItem(unsigned slot)
{
    if (!BoardState::gridItems.IsAllocated(slot))
        return;
    UnregisterGridItem(slot);
    BoardState::gridItems[slot].ReleaseEffects();
    BoardState::gridItems.Free(slot);
}

void Board::UnregisterGridItem(unsigned id)
{
	SetGridItemCell(id, false);
	if (BoardState::gridItems[id].mGridItemType == GRIDITEM_SCARY_POT)
	{
		if (PlantIndex::highlightCount == PlantIndex::kPotHighlight && PlantIndex::highlightIds[0] == id)
			PlantIndex::highlightCount = 0;
	}
}

void Board::ClearGridItems()
{
	ResetGridItemIndexes();
	if (PlantIndex::highlightCount == PlantIndex::kPotHighlight)
		PlantIndex::highlightCount = 0;
	while (BoardState::gridItems.Size())
		BoardState::gridItems.Free(BoardState::gridItems.AllocationEnd() - 1);
}

void Board::RebuildGridItemCells()
{
	ResetGridItemIndexes();
	if (PlantIndex::highlightCount == PlantIndex::kPotHighlight)
		PlantIndex::highlightCount = 0;
	GridItem* aGridItem = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::gridItems.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::gridItems.IsAllocated(poolSlot))
			continue;
		aGridItem = &BoardState::gridItems[poolSlot];
		SetGridItemCell(poolSlot, true);
		if (aGridItem->mGridItemType == GRIDITEM_SCARY_POT && aGridItem->mHighlighted)
		{
			if (PlantIndex::highlightCount == 0)
				PlantIndex::TrackPotHighlight(poolSlot);
			else
				aGridItem->mHighlighted = false;
		}
	}
}

// ── 僵尸行段桶读写口（2026-10-04 用户方案）──
Zombie* Board::ZombieAtSlot(unsigned int theSlot)
{
	if (!BoardState::zombies.IsAllocated(theSlot))
		return nullptr;
	return &BoardState::zombies[theSlot];
}

std::uint64_t PlantCollisionPass::PlantCells(Board& owner, int row, const Rect& attack, int minOverlap)
{
	if (static_cast<unsigned>(row) >= MAX_GRID_SIZE_Y)
		return 0;
	const auto occupied = PlantIndex::occupied[row];
	if (!active || &active->board != &owner || !active->plantsReady || (active->displacedRows & (1u << row)))
		return occupied;

	int first, last;
	if (minOverlap)
	{
		if (attack.mWidth < minOverlap)
			return 0;
		// Only anchors whose widest possible body overlaps by the required
		// amount can win. Column() returns a one-based column.
		const auto bounds = active->bodyBounds[row];
		first = Column(attack.mX + minOverlap - bounds.right - 1);
		last = Column(attack.mX + attack.mWidth - minOverlap - bounds.left) - 1;
		last = std::min(last, MAX_GRID_SIZE_X - 1);
		if (last < first)
			return 0;
	}
	else
	{
		// Attack boxes, torchwood and circular damage use different extents.
		first = std::max(0, Column(attack.mX) - 2);
		last = std::min(MAX_GRID_SIZE_X - 1, Column(attack.mX + attack.mWidth));
	}
	const auto low = PlantDrawCellBit(last, 0);
	const auto high = PlantDrawCellBit(first, PLANT_CELL_COUNT - 1);
	return occupied & ((high << 1) - low);
}

// Torchwood and both spike plants share the normal layer in every column.
constexpr uint64_t PlantLayerCells(int layer)
{
	uint64_t cells = 0;
	for (int col = 0; col < MAX_GRID_SIZE_X; ++col)
		cells |= PlantDrawCellBit(col, layer);
	return cells;
}

constexpr uint64_t kNormalPlantCells = PlantLayerCells(PLANT_CELL_NORMAL);

// Anchor chains are sorted by slot. Keep the earliest match across cells and rows.
template<class Accept>
static unsigned FirstMatchingSlot(Board& board, int row, uint64_t mask, unsigned best, const Accept& accept)
{
	for (; mask; mask &= mask - 1)
	{
		const int cell = std::countr_zero(mask);
		const int col = MAX_GRID_SIZE_X - 1 - cell / PLANT_CELL_COUNT;
		for (auto slot = PlantIndex::cells[row][col][cell % PLANT_CELL_COUNT]; slot < best; slot = PlantIndex::next[slot])
		{
			if (accept(&BoardState::plants[slot]))
				best = slot;
		}
	}
	return best;
}

template<class Accept>
static Plant* FirstMatchingPlant(Board& board, int row, const Rect& attack, Accept accept, uint64_t allowedCells = UINT64_MAX, int minOverlap = 0)
{
	const auto mask = allowedCells & PlantCollisionPass::PlantCells(board, row, attack, minOverlap);
	return board.PlantAtSlot(FirstMatchingSlot(board, row, mask, PLANT_POOL_CAPACITY, accept));
}

Plant* Board::FindAttackPlant(Zombie& attacker, ZombieAttackType attackType, bool squish)
{
	const Rect attack = attacker.GetHorizontalAttackRect();
	return FirstMatchingPlant(*this, attacker.mRow, attack, [&](Plant* plant) {
		return GetRectOverlap(attack, plant->GetPlantRect()) >= 20 &&
			(!squish || !plant->IsSpiky()) && attacker.CanTargetPlant(plant, attackType);
	}, UINT64_MAX, 20);
}

Plant* Board::FindSpikeweed(Zombie& zombie)
{
	if (static_cast<unsigned>(zombie.mRow) >= MAX_GRID_SIZE_Y)
		return nullptr;
	const Rect hit = zombie.GetHorizontalZombieRect();
	return FirstMatchingPlant(*this, zombie.mRow, hit, [&](Plant* plant) {
		return plant->IsSpiky() && !plant->NotOnGround() && (!zombie.mOnHighGround || plant->IsOnHighGround()) &&
			GetRectOverlap(plant->GetPlantAttackRect(), hit) > 0;
	}, kNormalPlantCells);
}

Plant* Board::FindProjectilePlant(int row, const Rect& attack, bool pea)
{
	if (static_cast<unsigned>(row) >= MAX_GRID_SIZE_Y)
		return nullptr;
	const auto eligible = [&](Plant* plant) {
		return !plant->IsDead() && (!pea || !(PlantFlagsOf(plant->mSeedType) & PlantFlags::Short)) &&
			GetRectOverlap(attack, plant->GetPlantRect()) > 8;
	};
	Plant* best = FirstMatchingPlant(*this, row, attack, eligible, UINT64_MAX, 9);
	if (!best)
		return nullptr;
	return GetTopPlantAt(best->mPlantCol, row, pea ? TOPPLANT_EATING_ORDER : TOPPLANT_CATAPULT_ORDER);
}

void PlantCollisionPass::ActivateTorchwood(Plant& plant)
{
    if (static_cast<unsigned>(plant.mRow) >= MAX_GRID_SIZE_Y)
        return;
    const unsigned slot = board.PlantSlotOf(&plant);
    torchActivated[slot / 64] |= std::uint64_t{1} << (slot % 64);
    nextPlantSlot = static_cast<std::uint16_t>(slot + 1);
}

void PlantCollisionPass::ForgetTorchwood(Board& owner, unsigned slot)
{
    // The slot can be reused by a later imitater in the same plant pass.
    for (auto* pass = active; pass; pass = pass->previous)
        if (&pass->board == &owner)
            pass->torchActivated[slot / 64] &= ~(std::uint64_t{1} << (slot % 64));
}

Plant* PlantCollisionPass::NextTorchwood(int row, const Rect& box, unsigned first, int lastCol) const
{
    if (first >= nextPlantSlot)
        return nullptr;
    return FirstMatchingPlant(board, row, box, [&](Plant* plant) {
        const auto slot = board.PlantSlotOf(plant);
        return slot >= first && (torchActivated[slot / 64] & (std::uint64_t{1} << (slot % 64))) &&
            plant->mSeedType == SEED_TORCHWOOD && plant->mPlantCol != lastCol &&
            GetRectOverlap(plant->GetPlantAttackRect(), box) >= 10;
    }, kNormalPlantCells);
}

bool Board::PeaOverlapsTorchwood(int row, int lastColumn, const Rect& projectile)
{
	Rect ahead = projectile;
	ahead.mX += 40;
	for (auto mask = kNormalPlantCells & PlantCollisionPass::PlantCells(*this, row, ahead); mask; mask &= mask - 1)
	{
		const int cell = std::countr_zero(mask);
		const int col = MAX_GRID_SIZE_X - 1 - cell / PLANT_CELL_COUNT;
		if (col == lastColumn)
			continue;
		for (auto slot = PlantIndex::cells[row][col][cell % PLANT_CELL_COUNT];
			slot != PLANT_CELL_NEXT_NONE; slot = PlantIndex::next[slot])
		{
			auto* plant = PlantAtSlot(slot);
			if (plant->mSeedType == SEED_TORCHWOOD && !plant->NotOnGround() &&
				GetRectOverlap(plant->GetPlantAttackRect(WEAPON_PRIMARY), ahead) > 10)
				return true;
		}
	}
	return false;
}

void Board::RegisterCharmedZombie(Zombie* zombie)
{
	if (zombie->mMindControlled)
		return;
	const int row = zombie->mRow;
	const auto slot = static_cast<uint16_t>(ZombieSlotOf(zombie));
	if (static_cast<unsigned>(row) < MAX_GRID_SIZE_Y &&
		!(ZombieFlagsOf(zombie->mZombieType) & ZombieFlags::Boss) &&
		ZombieIndex::position[slot] != ZOMBIE_ROWSEG_NONE)
	{
		RowSegRemove(ZombieIndex::rows[false][row], ZombieIndex::rowCount[false][row], slot);
		RowSegInsert(ZombieIndex::rows[true][row], ZombieIndex::rowCount[true][row], slot);
	}
	ExcludeFromScreenCount(*zombie);
	zombie->mMindControlled = true;
}

bool Board::HasCharmedTarget(int row) const
{
	if (static_cast<unsigned>(row) < MAX_GRID_SIZE_Y && ZombieIndex::rowCount[true][row])
		return true;
	// Bosses live outside the row segments. Melee uses their actual row.
	for (const auto poolSlot : BossZombieSlots())
	{
		const auto& boss = BoardState::zombies[poolSlot];
		if (boss.mRow == row && boss.mMindControlled)
			return true;
	}
	return false;
}

bool Board::TryGetTargetRow(int row, std::span<const uint16_t>& slots, bool targetCharmed) const
{
	if (ZombieIndex::bossCount != 0 || static_cast<unsigned>(row) >= MAX_GRID_SIZE_Y)
		return false;

	slots = {ZombieIndex::rows[targetCharmed][row], ZombieIndex::rowCount[targetCharmed][row]};
	return true;
}

unsigned int Board::ZombieSlotOf(const Zombie* theZombie)
{
	TOD_ASSERT(BoardState::zombies.IndexOf(theZombie) == theZombie->mActorSlot);
	return theZombie->mActorSlot;
}

// One segment needs only a forward cursor. If its previous entry moved,
// resume at the first unvisited slot in the current list.
template<class Slot>
static unsigned TakeSlot(const Slot* slots, unsigned count, unsigned& pos, unsigned& nextSlot)
{
	if (nextSlot && (!pos || pos > count || slots[pos - 1] + 1u != nextSlot))
		pos = static_cast<unsigned>(std::lower_bound(slots, slots + count, nextSlot) - slots);
	if (pos >= count)
		return ZOMBIE_ROWSEG_NONE;
	const unsigned slot = slots[pos++];
	nextSlot = slot + 1;
	return slot;
}

Zombie* Board::NextDamageTarget(int row, int range, ZombieSide side, ZombieRowCursor& cursor)
{
	TOD_ASSERT(side != ZombieSide::Both);
	Zombie* zombie = nullptr;
	while (IterateZombiesInRowRange(row - range, row + range, cursor, zombie, side))
	{
		TOD_ASSERT(cursor.nextSlot && &BoardState::zombies[cursor.nextSlot - 1] == zombie);
		if (!IsZombieDeadAt(cursor.nextSlot - 1) && zombie->mMindControlled == (side == ZombieSide::Charmed))
			return zombie;
	}
	return nullptr;
}

bool Board::IterateZombiesInRow(int row, ZombieRowCursor& cursor, Zombie*& zombie, ZombieSide side)
{
	if (static_cast<unsigned>(row) >= MAX_GRID_SIZE_Y)
	{
		zombie = nullptr;
		return false;
	}
	return IterateZombiesInRowRange(row, row, cursor, zombie, side);
}

std::span<const uint16_t> Board::ZombieSlotsInRow(int row, bool charmed) const
{
	if (static_cast<unsigned>(row) >= MAX_GRID_SIZE_Y)
		return {};
	return {ZombieIndex::rows[charmed][row], ZombieIndex::rowCount[charmed][row]};
}

std::span<const uint16_t> Board::BossZombieSlots() const
{
	return {ZombieIndex::bosses, ZombieIndex::bossCount};
}

bool Board::HasZombieNearScaredyShroom(int row, int x, int y)
{
	const auto nearby = [&](const uint16_t* slots, unsigned count)
	{
		for (const auto poolSlot : std::span(slots, count))
		{
			auto& zombie = BoardState::zombies[poolSlot];
			if (zombie.MayOverlapX(x - 120, x + 120) && !zombie.mMindControlled &&
				!zombie.IsDeadOrDying() && GetCircleRectOverlap(x, y, 120, zombie.GetZombieRect()))
				return true;
		}
		return false;
	};

	for (int r = std::max(0, row - 1); r <= std::min(MAX_GRID_SIZE_Y - 1, row + 1); ++r)
		if (nearby(ZombieIndex::rows[false][r], ZombieIndex::rowCount[false][r]))
			return true;
	// Bosses can scare a mushroom in any row.
	return nearby(ZombieIndex::bosses, ZombieIndex::bossCount);
}

int Board::ZombieRowRangeSize(int first, int last, ZombieSide side) const
{
	int count = ZombieIndex::bossCount;
	for (int row = std::max(0, first); row <= std::min(last, MAX_GRID_SIZE_Y - 1); ++row)
	{
		if (side != ZombieSide::Charmed)
			count += ZombieIndex::rowCount[false][row];
		if (side != ZombieSide::Normal)
			count += ZombieIndex::rowCount[true][row];
	}
	return count;
}

// Multi-row attacks visit rows in order, then every boss exactly once.
bool Board::ResumeZombieRowRange(int first, int last, ZombieRowCursor& cursor, Zombie*& zombie, ZombieSide side)
{
	zombie = nullptr;
	if (first > last)
		return false;
	first = std::max(first, 0);
	last = std::min(last, MAX_GRID_SIZE_Y - 1);
	while (first + cursor.rowOffset <= last)
	{
		const int row = first + cursor.rowOffset;
		const bool charmed = side == ZombieSide::Charmed || cursor.visitingCharmed;
		cursor.slots = ZombieIndex::rows[charmed][row];
		cursor.count = &ZombieIndex::rowCount[charmed][row];
		const auto slot = TakeSlot(cursor.slots, *cursor.count, cursor.primary, cursor.nextSlot);
		if (slot != ZOMBIE_ROWSEG_NONE)
		{
			zombie = &BoardState::zombies[slot];
			return true;
		}
		cursor.count = nullptr;
		cursor.primary = cursor.nextSlot = 0;
		cursor.visitingCharmed = side == ZombieSide::Both && !charmed;
		if (!cursor.visitingCharmed)
			++cursor.rowOffset;
	}
	zombie = ZombieAtSlot(TakeSlot(ZombieIndex::bosses, ZombieIndex::bossCount, cursor.primary, cursor.nextSlot));
	return zombie != nullptr;
}

void Board::RefreshZombieSpecialDraw(const Zombie& theZombie)
{
	// Whack mods may introduce hitboxes outside the stock three-row window.
	// Keep those slots in the existing exception list. Rendering skips its
	// ordinary row members, so this does not draw them twice.
	const auto type = theZombie.mZombieType;
	const bool whackException = type != ZOMBIE_NORMAL && type != ZOMBIE_TRAFFIC_CONE &&
		type != ZOMBIE_PAIL && Lawn::IsWhackAZombieLevel();
	const bool needsSpecialDraw = (ZombieFlagsOf(type) & ZombieFlags::Boss) == 0 &&
		(theZombie.mZombieType == ZOMBIE_BUNGEE || theZombie.mSceneDrawSlot != ZombieSceneDrawSlot::None ||
		 static_cast<unsigned>(theZombie.mRow) >= MAX_GRID_SIZE_Y || whackException);
	auto& list = ZombieIndex::specialDraws;
	if (needsSpecialDraw || !list.empty())
		UpdateOrderedDrawList(list, static_cast<uint16_t>(ZombieSlotOf(&theZombie)), needsSpecialDraw);
}

int Board::GetLiveGargantuarCount()
{
    int count = 0;
    Zombie* giant = nullptr;
    for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
    {
        if (!BoardState::zombies.IsAllocated(poolSlot))
            continue;
        giant = &BoardState::zombies[poolSlot];
        if (IsZombieDeadAt(poolSlot)) continue;
        if ((giant->mZombieType == ZOMBIE_GARGANTUAR || giant->mZombieType == ZOMBIE_REDEYE_GARGANTUAR) &&
            giant->mHasHead && !giant->IsDeadOrDying() && giant->IsOnBoard())
            ++count;
    }
    return count;
}

bool Board::RegisterZombieRowBucket(ZombieID id)
{
	auto* theZombie = BoardState::zombies.Find(id);
	if (!theZombie)
		return false;
	const unsigned aSlot = BoardState::zombies.SlotOf(id);
	RefreshZombieSpecialDraw(*theZombie);
	// A street preview keeps logical row zero for placement, but belongs
	// to neither combat faction, including after a restore or row change.
	if (!theZombie->IsOnBoard())
		return true;
	if (ZombieIndex::position[aSlot] != ZOMBIE_ROWSEG_NONE)
		return true;  // 幂等（Rebuild 与初始化尾重叠场景）
	if ((ZombieFlagsOf(theZombie->mZombieType) & ZombieFlags::Boss) != 0)
	{
		if (ZombieIndex::bossCount >= std::size(ZombieIndex::bosses))
			return false;
		RowSegInsert(ZombieIndex::bosses, ZombieIndex::bossCount, static_cast<uint16_t>(aSlot));
	}
	else if ((unsigned)theZombie->mRow < MAX_GRID_SIZE_Y)
	{
		const bool side = theZombie->mMindControlled;
		RowSegInsert(ZombieIndex::rows[side][theZombie->mRow], ZombieIndex::rowCount[side][theZombie->mRow], static_cast<uint16_t>(aSlot));
	}
	// 越界行不入场（非 Boss）：原池扫 row==查询行 亦不可见，等价
	return true;
}

void Board::RemoveZombieRowBucket(Zombie* theZombie)
{
	if (theZombie == nullptr)
		return;
	const unsigned aSlot = ZombieSlotOf(theZombie);
	if (aSlot >= ZOMBIE_POOL_CAPACITY)
		return;
	const auto slot = static_cast<std::uint16_t>(aSlot);
	if (!ZombieIndex::specialDraws.empty())
		UpdateOrderedDrawList(ZombieIndex::specialDraws, slot, false);
	if (ZombieIndex::position[aSlot] == ZOMBIE_ROWSEG_NONE)
		return;
	if ((ZombieFlagsOf(theZombie->mZombieType) & ZombieFlags::Boss) != 0)
	{
		RowSegRemove(ZombieIndex::bosses, ZombieIndex::bossCount, static_cast<uint16_t>(aSlot));
	}
	else
	{
		TOD_ASSERT((unsigned)theZombie->mRow < MAX_GRID_SIZE_Y);
		const bool side = theZombie->mMindControlled;
		RowSegRemove(ZombieIndex::rows[side][theZombie->mRow], ZombieIndex::rowCount[side][theZombie->mRow], static_cast<uint16_t>(aSlot));
	}
}

void Board::MoveZombieRowBucket(Zombie* theZombie, int theOldRow)
{
	if (theZombie == nullptr)
		return;
	const unsigned aSlot = ZombieSlotOf(theZombie);
	if (aSlot >= ZOMBIE_POOL_CAPACITY)
		return;
	if ((ZombieFlagsOf(theZombie->mZombieType) & ZombieFlags::Boss) != 0)
		return;  // Boss 只在侧数组，与行无关
	RefreshZombieSpecialDraw(*theZombie);
	if (!theZombie->IsOnBoard())
		return;
	if (ZombieIndex::position[aSlot] != ZOMBIE_ROWSEG_NONE)
	{
		TOD_ASSERT((unsigned)theOldRow < MAX_GRID_SIZE_Y);
		const bool side = theZombie->mMindControlled;
		RowSegRemove(ZombieIndex::rows[side][theOldRow], ZombieIndex::rowCount[side][theOldRow], static_cast<uint16_t>(aSlot));
	}
	// 未注册（越界行折返/异常路径）时此处即首次入场
	if ((unsigned)theZombie->mRow < MAX_GRID_SIZE_Y)
	{
		const bool side = theZombie->mMindControlled;
		RowSegInsert(ZombieIndex::rows[side][theZombie->mRow], ZombieIndex::rowCount[side][theZombie->mRow], static_cast<uint16_t>(aSlot));
	}
}

bool Board::RebuildZombieRowBucket()
{
	ZombieIndex::Clear();
	BoardState::zombiesOnScreen = 0;
	Zombie* aZombie = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::zombies.IsAllocated(poolSlot))
			continue;
		aZombie = &BoardState::zombies[poolSlot];
		if (IsZombieDeadAt(poolSlot)) continue;
		BoardState::zombiesOnScreen += CountsOnScreen(*aZombie);
		if (!RegisterZombieRowBucket(ZombieGetID(aZombie)))
			return false;
	}
	return true;
}

Plant* Board::GetTopPlantAt(int theGridX, int theGridY, PlantPriority thePriority)
{
	if (theGridX < 0 || theGridX >= MAX_GRID_SIZE_X || theGridY < 0 || theGridY >= MAX_GRID_SIZE_Y)
		return nullptr;

	if (Lawn::IsWallnutBowlingLevel() && !mCutScene->IsInShovelTutorial())
		return nullptr;

	// Query layers in priority order and stop at the first grounded match.
	static constexpr int8_t kTopPlantLayerOrder[][4] = {
		/* TOPPLANT_EATING_ORDER         */ { 2, 1, 0, -1 },  // 南瓜壳→普通→底座
		/* TOPPLANT_DIGGING_ORDER        */ { 1, 0, -1, -1 }, // 普通→底座
		/* TOPPLANT_BUNGEE_ORDER         */ { 3, 1, 2, 0 },   // 飞行→普通→南瓜壳→底座
		/* TOPPLANT_CATAPULT_ORDER       */ { 3, 1, 2, 0 },
		/* TOPPLANT_ZEN_TOOL_ORDER       */ { 3, 2, 1, 0 },   // 飞行→南瓜壳→普通→底座
		/* TOPPLANT_ANY                  */ { 3, 1, 2, 0 },
		/* TOPPLANT_ONLY_NORMAL_POSITION */ { 1, -1, -1, -1 },
		/* TOPPLANT_ONLY_FLYING          */ { 3, -1, -1, -1 },
		/* TOPPLANT_ONLY_PUMPKIN         */ { 2, -1, -1, -1 },
		/* TOPPLANT_ONLY_UNDER_PLANT     */ { 0, -1, -1, -1 },
	};
	static_assert(sizeof(kTopPlantLayerOrder) / sizeof(kTopPlantLayerOrder[0]) == PlantPriority::TOPPLANT_ONLY_UNDER_PLANT + 1,
		"层序槽位须与 PlantPriority 枚举同步");
	if ((unsigned)thePriority < sizeof(kTopPlantLayerOrder) / sizeof(kTopPlantLayerOrder[0]))
	{
		for (int8_t aLayer : kTopPlantLayerOrder[thePriority])
		{
			if (aLayer < 0)
				break;
			if (Plant* aPlant = HighestCellPlant(*this, theGridY, theGridX, aLayer, true))
				return aPlant;
		}
		return nullptr;
	}
	TOD_ASSERT(false);
	return nullptr;
}

//0x40D3A0
int Board::CountSunFlowers()
{
	int aCount = 0;
	Plant* aPlant = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::plants.IsAllocated(poolSlot))
			continue;
		aPlant = &BoardState::plants[poolSlot];
		if (IsPlantDeadAt(poolSlot)) continue;
		if (aPlant->MakesSun())
		{
			aCount++;
		}
	}
	return aCount;
}

//0x40D3F0
int Board::CountPlantByType(SeedType theSeedType)
{
	int aCount = 0;
	Plant* aPlant = nullptr;
	// A nested death callback can query the count before its row is unlinked.
	for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::plants.IsAllocated(poolSlot))
			continue;
		aPlant = &BoardState::plants[poolSlot];
		if (!IsPlantDeadAt(poolSlot) && aPlant->mSeedType == theSeedType)
		{
			aCount++;
		}
	}
	return aCount;
}

bool Board::Met(SeedType theSeedType)
{
	if (theSeedType == SEED_CATTAIL)
		return CountEmptyPotsOrLilies(SEED_LILYPAD) != 0;
	if (theSeedType == SEED_COBCANNON)
		return HasValidCobCannonSpot();

	const SeedType base = Plant::UpgradeBase(theSeedType);
	return base == SEED_NONE || CountPlantByType(base) != 0;
}

//0x40D430
int Board::CountEmptyPotsOrLilies(SeedType theSeedType)
{
	int aCount = 0;
	Plant* aPlant = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::plants.IsAllocated(poolSlot))
			continue;
		aPlant = &BoardState::plants[poolSlot];
		if (IsPlantDeadAt(poolSlot)) continue;
		if (aPlant->mSeedType == theSeedType && !GetTopPlantAt(aPlant->mPlantCol, aPlant->mRow, PlantPriority::TOPPLANT_ONLY_NORMAL_POSITION))
		{
			aCount++;
		}
	}
	return aCount;
}

//0x40D4F0
bool Board::IsValidCobCannonSpotHelper(int theGridX, int theGridY)
{
	PlantsOnLawn aPlantOnLawn;
	GetPlantsOnLawn(theGridX, theGridY, &aPlantOnLawn);
	if (aPlantOnLawn.mPumpkinPlant)
		return false;

	if (aPlantOnLawn.mNormalPlant && aPlantOnLawn.mNormalPlant->mSeedType == SeedType::SEED_KERNELPULT)
		return true;

	return Lawn::easyPlantingCheat && CanPlantAt(theGridX, theGridY, SeedType::SEED_KERNELPULT) == PlantingReason::PLANTING_OK;
}

//0x40D550
bool Board::IsValidCobCannonSpot(int theGridX, int theGridY)
{
	if (!PlantFitsColumns(theGridX, SEED_COBCANNON) || !IsValidCobCannonSpotHelper(theGridX, theGridY) || !IsValidCobCannonSpotHelper(theGridX + 1, theGridY))
		return false;

	return !GetFlowerPotAt(theGridX, theGridY) == !GetFlowerPotAt(theGridX + 1, theGridY);
}

//0x40D5C0
bool Board::HasValidCobCannonSpot()
{
	Plant* aPlant = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::plants.IsAllocated(poolSlot))
			continue;
		aPlant = &BoardState::plants[poolSlot];
		if (IsPlantDeadAt(poolSlot)) continue;
		if (aPlant->mSeedType == SeedType::SEED_KERNELPULT && IsValidCobCannonSpot(aPlant->mPlantCol, aPlant->mRow))
		{
			return true;
		}
	}
	return false;
}

//0x40D620
Projectile* Board::AddProjectile(int theX, int theY, BoardDrawPlacement thePlacement, int theRow, ProjectileType theProjectileType, std::int64_t birthNs)
{
    if (BoardState::projectiles.Size() == PROJECTILE_POOL_CAPACITY)
        return nullptr;
    const auto id = BoardState::projectiles.Alloc(theX, theY, thePlacement, theRow, theProjectileType, birthNs);
    return &BoardState::projectiles[id];
}

void Board::AppendProjectileBodySlot(ProjectileDrawPlacement thePlacement, std::uint16_t theSlot)
{
    switch (thePlacement.mPhase)
    {
    case ProjectileDrawPhase::Flight:
        mProjectileFlightSlots[thePlacement.mRowOrScreenPass].push_back(theSlot);
        break;
    case ProjectileDrawPhase::ZombieForeground:
        UpdateOrderedDrawList(mZombieForegroundProjectileSlots[thePlacement.mRowOrScreenPass],
            ZombieForegroundDraw{static_cast<std::uint16_t>(thePlacement.mPosition), theSlot}, true);
        break;
    case ProjectileDrawPhase::Ground:
        UpdateOrderedDrawList(mGroundProjectiles[thePlacement.mRowOrScreenPass],
            GroundDraw{static_cast<std::uint16_t>(thePlacement.mPosition), theSlot}, true);
        break;
    case ProjectileDrawPhase::LawnApproach:
        UpdateOrderedDrawList(mApproachProjectileSlots[thePlacement.mRowOrScreenPass],
            LawnApproachDraw{static_cast<std::uint16_t>(thePlacement.mPosition), theSlot}, true);
        break;
    case ProjectileDrawPhase::PlantLaunch:
        UpdateOrderedDrawList(mPlantLaunchProjectileSlots[thePlacement.mRowOrScreenPass],
            PlantForegroundDraw{static_cast<std::uint16_t>(thePlacement.mPosition), theSlot}, true);
        break;
    case ProjectileDrawPhase::PostFlight:
        UpdateOrderedDrawList(mPostFlightProjectileSlots[thePlacement.mRowOrScreenPass],
            PostFlightForegroundDraw{static_cast<std::uint16_t>(thePlacement.mPosition), theSlot}, true);
        break;
    case ProjectileDrawPhase::ScreenForeground:
        UpdateOrderedDrawList(mScreenProjectileSlots[thePlacement.mRowOrScreenPass],
            ScreenForegroundDraw{thePlacement.mPosition, theSlot}, true);
        break;
    case ProjectileDrawPhase::Boundary:
        UpdateOrderedDrawList(mBoundaryProjectiles[thePlacement.mRowOrScreenPass],
            BoundaryDraw{thePlacement.mPosition, theSlot}, true);
        break;
    }
}

void Board::AppendProjectileShadowSlot(int theRow, std::uint16_t theSlot)
{
    if (static_cast<unsigned>(theRow) < MAX_GRID_SIZE_Y)
        mProjectileShadowSlots[theRow].push_back(theSlot);
    else
        UpdateOrderedDrawList(mIrregularProjectileShadows,
            IrregularProjectileShadow{theSlot, BoardDrawPlacement::GroundShadow(theRow)}, true);
}

void Board::CollectProjectileDraws()
{
    mIrregularProjectileShadows.clear();
    for (auto& aPass : mBoundaryProjectiles)
        aPass.clear();
    for (auto& aPass : mGroundProjectiles)
        aPass.clear();
    for (auto& aPass : mScreenProjectileSlots)
        aPass.clear();
    for (int aRow = 0; aRow < MAX_GRID_SIZE_Y; ++aRow)
    {
        mProjectileShadowSlots[aRow].clear();
        mProjectileFlightSlots[aRow].clear();
        mPostFlightProjectileSlots[aRow].clear();
        mZombieForegroundProjectileSlots[aRow].clear();
        mApproachProjectileSlots[aRow].clear();
        mPlantLaunchProjectileSlots[aRow].clear();
    }

    Projectile* aProjectile = nullptr;
    for (unsigned poolSlot = 0; poolSlot < BoardState::projectiles.AllocationEnd(); ++poolSlot)
    {
        if (!BoardState::projectiles.IsAllocated(poolSlot))
            continue;
        aProjectile = &BoardState::projectiles[poolSlot];
        const auto aSlot = static_cast<std::uint16_t>(poolSlot);
        AppendProjectileBodySlot(aProjectile->mDrawPlacement, aSlot);
        AppendProjectileShadowSlot(aProjectile->mRow, aSlot);
    }
}

//0x40D660
bool Board::CanZombieSpawnOnLevel(ZombieType theZombieType, int theLevel)
{
	const ZombieDefinition& aZombieDef = GetZombieDefinition(theZombieType);
	if (theZombieType == ZombieType::ZOMBIE_YETI)
	{
		return Lawn::CanSpawnYetis();
	}

	if (theLevel < aZombieDef.mStartingLevel || aZombieDef.mPickWeight == 0)
	{
		return false;
	}

	TOD_ASSERT(gZombieAllowedLevels[theZombieType].mZombieType == theZombieType);
	return gZombieAllowedLevels[theZombieType].mAllowedOnLevel[ClampInt(theLevel - 1, 0, 49)];
}

//0x40D6F0
ZombieType Board::GetIntroducedZombieType()
{
	if (!Lawn::IsAdventureMode() || mLevel == 1)
	{
		return ZombieType::ZOMBIE_INVALID;
	}

	for (ZombieType aZombieType = ZombieType::ZOMBIE_NORMAL; aZombieType < ZombieType::NUM_ZOMBIE_TYPES; aZombieType = (ZombieType)((int)aZombieType + 1))
	{
		const ZombieDefinition& aZombieDef = GetZombieDefinition(aZombieType);
		if ((aZombieType != ZombieType::ZOMBIE_YETI || Lawn::CanSpawnYetis()) && aZombieDef.mStartingLevel == mLevel)
		{
			return aZombieType;
		}
	}
	return ZombieType::ZOMBIE_INVALID;
}

//0x40D770
ZombieType Board::PickGraveRisingZombieType()
{
	TodWeightedArray aZombieWeightArray[(int)ZombieType::NUM_ZOMBIE_TYPES];
	int aCount = 2;
	aZombieWeightArray[0].mItem = ZombieType::ZOMBIE_NORMAL;
	aZombieWeightArray[0].mWeight = GetZombieDefinition(ZombieType::ZOMBIE_NORMAL).mPickWeight;
	aZombieWeightArray[1].mItem = ZombieType::ZOMBIE_TRAFFIC_CONE;
	aZombieWeightArray[1].mWeight = GetZombieDefinition(ZombieType::ZOMBIE_TRAFFIC_CONE).mPickWeight;
	if (!StageHasGraveStones())
	{
		aZombieWeightArray[2].mItem = ZombieType::ZOMBIE_PAIL;
		aZombieWeightArray[2].mWeight = GetZombieDefinition(ZombieType::ZOMBIE_PAIL).mPickWeight;
		aCount++;
	}

	for (int i = 0; i < aCount; i++)
	{
		ZombieType aZombieType = (ZombieType)aZombieWeightArray[i].mItem;
		const ZombieDefinition& aZombieDef = GetZombieDefinition(aZombieType);
		if ((Lawn::IsFirstTimeAdventureMode() && mLevel < aZombieDef.mStartingLevel) || (!mZombieAllowed[aZombieType] && aZombieType != ZombieType::ZOMBIE_NORMAL))
		{
			aZombieWeightArray[i].mWeight = 0;
		}
	}

	return (ZombieType)TodPickFromWeightedArray(aZombieWeightArray, aCount);
}

bool Board::IsZombieTypePoolOnly(ZombieType theZombieType)
{
	return (theZombieType == ZombieType::ZOMBIE_SNORKEL || theZombieType == ZombieType::ZOMBIE_DOLPHIN_RIDER);
}

//0x40DB20
bool Board::RowCanHaveZombieType(int theRow, ZombieType theZombieType)
{
	if (!RowCanHaveZombies(theRow))
	{
		return false;
	}

	if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_RESODDED && mPlantRow[theRow] == PlantRowType::PLANTROW_DIRT && mCurrentWave < 5)
	{
		return false;  // 无草皮之地关卡，无草皮的行在前 5 波不刷出僵尸
	}
	if (mPlantRow[theRow] == PlantRowType::PLANTROW_POOL && !Zombie::ZombieTypeCanGoInPool(theZombieType) && theZombieType != ZombieType::ZOMBIE_BALLOON)
	{
		return false;  // 水路不会刷出不能进入泳池的僵尸
	}
	if (mPlantRow[theRow] == PlantRowType::PLANTROW_HIGH_GROUND && !Zombie::ZombieTypeCanGoOnHighGround(theZombieType))
	{
		return false;  // 高地不会刷出不能走上高地的僵尸
	}

	// 非水路不能刷出水路僵尸；前 5 小波，水面仅刷出潜水僵尸或海豚骑士僵尸
	if (mPlantRow[theRow] == PlantRowType::PLANTROW_POOL)
	{
		int aCurrentWave = mCurrentWave;
		if (Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_LAST_STAND)
		{
			aCurrentWave += mChallenge->mSurvivalStage * GetNumWavesPerSurvivalStage();
		}
		if (aCurrentWave < 5 && !IsZombieTypePoolOnly(theZombieType))
		{
			return false;
		}
	}
	else if (IsZombieTypePoolOnly(theZombieType))
	{
		return false;
	}
	// 雪橇僵尸小队仅能在有冰道的行刷出
	if (theZombieType == ZOMBIE_BOBSLED && mIceTimer[theRow].Due(mFieldTimeNs))
	{
		return false;
	}
	// “自古一路无巨人”（生存模式除外）
	if (theRow == 0 &&
		(theZombieType == ZombieType::ZOMBIE_GARGANTUAR || theZombieType == ZombieType::ZOMBIE_REDEYE_GARGANTUAR) &&
		!Lawn::IsSurvivalMode())
	{
		return false;
	}
	// 非舞王僵尸或当前为泳池关卡，则可以刷出该僵尸
	if (theZombieType != ZombieType::ZOMBIE_DANCER || StageHasPool())
	{
		return true;
	}
	// 舞王僵尸在非泳池关卡中，为保证能召唤伴舞僵尸，仅在中间三行刷出
	return RowCanHaveZombies(theRow - 1) && RowCanHaveZombies(theRow + 1);
}

//0x40DC50
int Board::PickRowForNewZombie(ZombieType theZombieType)
{
	// ====================================================================================================
	// ▲ 当存在正在寻找目标僵尸的钉耙，且僵尸可以出现在钉耙所在行时，优先出现在钉耙所在行
	// ====================================================================================================
	GridItem* aRake = GetRake();
	if (aRake && aRake->mGridItemState == GridItemState::GRIDITEM_STATE_RAKE_ATTRACTING && RowCanHaveZombieType(aRake->mGridY, theZombieType))
	{
		aRake->mGridItemState = GridItemState::GRIDITEM_STATE_RAKE_WAITING;
		TodUpdateSmoothArrayPick(mRowPickingArray, MAX_GRID_SIZE_Y, aRake->mGridY);
		return aRake->mGridY;
	}

	// ====================================================================================================
	// ▲ 遍历每一行，将所有能允许该僵尸出现的行及其对应权重写入挑选数组中
	// ====================================================================================================
	for (int aRow = 0; aRow < MAX_GRID_SIZE_Y; aRow++)
	{
		// 如果本行不能出现目标僵尸，则将本行权重置零，并继续下一行
		if (!RowCanHaveZombieType(aRow, theZombieType))
		{
			mRowPickingArray[aRow].mWeight = 0;
		}
		// 保护传送门关卡中，每行的出怪概率受传送门位置影响
		else if (Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_PORTAL_COMBAT)
		{
			mRowPickingArray[aRow].mWeight = mChallenge->PortalCombatRowSpawnWeight(aRow);
		}
		// 隐形食脑者关卡中，前 3 波第六路不出怪
		else if (Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_INVISIGHOUL && mCurrentWave <= 3 && aRow == 5)
		{
			mRowPickingArray[aRow].mWeight = 0;
		}
		// 丢车保护
		else
		{
			int aWavesMowered = mCurrentWave - mWaveRowGotLawnMowered[aRow];
			if (Lawn::IsContinuousChallenge() && mCurrentWave == mNumWaves - 1)
			{
				aWavesMowered = 100;
			}

			if (aWavesMowered <= 1)
			{
				mRowPickingArray[aRow].mWeight = 0.01f;
			}
			else if (aWavesMowered <= 2)
			{
				mRowPickingArray[aRow].mWeight = 0.5f;
			}
			else
			{
				mRowPickingArray[aRow].mWeight = 1.0f;
			}
		}
	}
	return TodPickFromSmoothArray(mRowPickingArray, MAX_GRID_SIZE_Y);
}

//0x40DD90
bool Board::CanAddBobSled()
{
	for (int aRow = 0; aRow < MAX_GRID_SIZE_Y; aRow++)
	{
		if (mIceTimer[aRow].Pending(mFieldTimeNs) && mIceMinX[aRow] < 700)
		{
			return true;
		}
	}
	return false;
}

//0x40DDC0
// GOTY @Patoke: 0x410700
Zombie* Board::AddZombieInRow(ZombieType theZombieType, int theRow, int theFromWave)
{
	return AddZombieInRow(theZombieType, theRow, theFromWave, mLevelTimeNs);
}

Zombie* Board::AddZombieInRow(ZombieType theZombieType, int theRow, int theFromWave, std::int64_t spawnNs)
{
	if (ZombieFlagsOf(theZombieType) & ZombieFlags::Boss)
	{
		if (ZombieIndex::bossCount >= std::size(ZombieIndex::bosses))
			return nullptr;
	}
	const bool preview = theFromWave == Zombie::ZOMBIE_WAVE_CUTSCENE || theFromWave == Zombie::ZOMBIE_WAVE_UI;
	const bool sledTeam = theZombieType == ZOMBIE_BOBSLED && !preview;
	const unsigned required = sledTeam ? MAX_ZOMBIE_FOLLOWERS : 1;
	if (BoardState::zombies.Size() + required > BoardState::zombies.MaxSize())
	{
		TodTrace("Too many zombies!!");
		return nullptr;
	}

	// @Patoke: implemented
	if (theZombieType == ZombieType::ZOMBIE_YETI) {
		if (Lawn::IsAdventureMode() && mLevel == 40 && theFromWave >= 0)
			ReportAchievement::GiveAchievement(Zombologist, true);
	}

	bool aVariant = !Rand(5);
	const auto visualNowNs = Effects::animations->mVisualTimeNs;
	const auto ownerNowNs = preview ? visualNowNs : spawnNs;
	const auto animationNowNs = ownerNowNs;
	const auto id = TryAllocateActor(BoardState::zombies);
	Zombie* aZombie = BoardState::zombies.Find(id);
	if (!aZombie)
	    return nullptr;
	// A targetless bungee can die while its constructor is still using the slot.
	const BoardState::ActorAction spawning;
	if (!preview)
		++BoardState::zombiesOnScreen;
	try
	{
		aZombie->ZombieInitialize(ownerNowNs, visualNowNs, animationNowNs, theRow, theZombieType, aVariant, nullptr, theFromWave, BoardState::zomBossStates);
	}
	catch (...)
	{
		BoardState::zombies.Free(id);
		RebuildZombieRowBucket();
		throw;
	}

	if (aZombie->IsDead())
		return nullptr;

	// 行段桶入场（2026-10-04 用户方案）：注册在池分配漏斗（池成员资格有
	// 保证——烟测夹具的栈上僵尸直调 ZombieInitialize 不入桶；存档整池
	// 镜像装载亦不走此，由装载侧 RebuildZombieRowBucket 兜底）
	RegisterZombieRowBucket(static_cast<ZombieID>(id));
	if (sledTeam)
	{
		for (unsigned i = 1; i < required; ++i)
		{
			const auto followerID = TryAllocateActor(BoardState::zombies);
			Zombie* aFollower = BoardState::zombies.Find(followerID);
			if (!aFollower)
			    break;
			aFollower->ZombieInitialize(ownerNowNs, visualNowNs, animationNowNs, theRow, ZombieType::ZOMBIE_BOBSLED, false, aZombie, theFromWave);

			++BoardState::zombiesOnScreen;
			RegisterZombieRowBucket(static_cast<ZombieID>(followerID));
		}
	}
	return aZombie;
}

Zombie* Board::AddZombie(ZombieType theZombieType, int theFromWave)
{
	return AddZombie(theZombieType, theFromWave, mLevelTimeNs);
}

Zombie* Board::AddZombie(ZombieType theZombieType, int theFromWave, std::int64_t spawnNs)
{
	return AddZombieInRow(theZombieType, PickRowForNewZombie(theZombieType), theFromWave, spawnNs);
}

//0x40DEA0
void Board::RemoveAllZombies()
{
	const auto visualNowNs = Effects::animations->mVisualTimeNs;
	Zombie* aZombie = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::zombies.IsAllocated(poolSlot))
			continue;
		aZombie = &BoardState::zombies[poolSlot];
		if (IsZombieDeadAt(poolSlot)) continue;
		if (!aZombie->IsDeadOrDying())
		{
			const bool onBoard = aZombie->IsOnBoard();
			aZombie->DieNoLoot(onBoard ? static_cast<std::int64_t>(mLevelTimeNs) : visualNowNs,
				visualNowNs, onBoard ? static_cast<std::int64_t>(mLevelTimeNs) : visualNowNs);
		}
	}
}

//0x40DF00
void Board::CompleteSurvivalStage()
{
	mLevelComplete = true;
	Zombie* aZombie = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::zombies.IsAllocated(poolSlot))
			continue;
		aZombie = &BoardState::zombies[poolSlot];
		if (IsZombieDeadAt(poolSlot)) continue;
		if (!aZombie->IsDeadOrDying() && aZombie->mMindControlled && (aZombie->mX) > 720)
		{
			aZombie->DieNoLoot(static_cast<std::int64_t>(mLevelTimeNs), Effects::animations->mVisualTimeNs, static_cast<std::int64_t>(mLevelTimeNs));
		}
	}
}

//0x40DF70
void Board::RemoveCutsceneZombies()
{
	const auto visualNowNs = Effects::animations->mVisualTimeNs;
	Zombie* aZombie = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::zombies.IsAllocated(poolSlot))
			continue;
		aZombie = &BoardState::zombies[poolSlot];
		if (IsZombieDeadAt(poolSlot)) continue;
		if (aZombie->mFromWave == Zombie::ZOMBIE_WAVE_CUTSCENE)
		{
			aZombie->DieNoLoot(visualNowNs, visualNowNs, visualNowNs);
		}
	}
}

//0x40DFC0
bool Board::IsIceAt(int theGridX, int theGridY)
{
	TOD_ASSERT(theGridY >= 0 && theGridY < MAX_GRID_SIZE_Y);
	if (mIceTimer[theGridY].Due(mFieldTimeNs) || mIceMinX[theGridY] > 750)
		return false;

	return theGridX >= PixelToGridXKeepOnBoard(mIceMinX[theGridY] + 12, 0);
}

//0x40E020
PlantingReason Board::CanPlantAt(int theGridX, int theGridY, SeedType theSeedType)
{
	// 目标位置不在场地内，则返回“不能种在那里”
	if (!PlantFitsColumns(theGridX, theSeedType) || static_cast<unsigned>(theGridY) >= MAX_GRID_SIZE_Y)
	{
		return PlantingReason::PLANTING_NOT_HERE;
	}

	// 从关卡玩法上，判断能否种植
	PlantingReason aReason = mChallenge->CanPlantAt(theGridX, theGridY, theSeedType);
	if (aReason != PlantingReason::PLANTING_OK || Challenge::IsZombieSeedType(theSeedType))
	{
		return aReason;
	}

	PlantsOnLawn aPlantOnLawn;
	GetPlantsOnLawn(theGridX, theGridY, &aPlantOnLawn);
	if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN)
	{
		if (aPlantOnLawn.mUnderPlant || aPlantOnLawn.mPumpkinPlant || aPlantOnLawn.mFlyingPlant || aPlantOnLawn.mNormalPlant)
		{
			return PlantingReason::PLANTING_NOT_HERE;
		}
		if (Lawn::zenGarden->mGardenType == GARDEN_AQUARIUM && !Plant::IsAquatic(theSeedType))
		{
			return PlantingReason::PLANTING_NOT_ON_WATER;
		}

		return PlantingReason::PLANTING_OK;
	}

	// 墓碑吞噬者只能种植在墓碑上
	bool aHasGrave = GetGraveStoneAt(theGridX, theGridY);
	if (theSeedType == SeedType::SEED_GRAVEBUSTER)
	{
		if (aPlantOnLawn.mNormalPlant)
		{
			return PlantingReason::PLANTING_NOT_HERE;
		}

		return aHasGrave ? PlantingReason::PLANTING_OK : PlantingReason::PLANTING_ONLY_ON_GRAVES;
	}
	if (theSeedType == SeedType::SEED_INSTANT_COFFEE)
	{
		if (aPlantOnLawn.mFlyingPlant)
		{
			return PlantingReason::PLANTING_NOT_HERE;
		}

		if (!aPlantOnLawn.mNormalPlant || !aPlantOnLawn.mNormalPlant->mIsAsleep || aPlantOnLawn.mNormalPlant->mWakeUpEndTimeNs > static_cast<std::int64_t>(mLevelTimeNs) ||
			aPlantOnLawn.mNormalPlant->mOnBungeeState == PlantOnBungeeState::GETTING_GRABBED_BY_BUNGEE)
		{
			return PlantingReason::PLANTING_NEEDS_SLEEPING;
		}

		return PlantingReason::PLANTING_OK;
	}
	// 非墓碑吞噬者且非飞行植物，则不能种在墓碑上
	if (aHasGrave)
	{
		return Plant::IsFlying(theSeedType) ? PlantingReason::PLANTING_OK : PlantingReason::PLANTING_NOT_ON_GRAVE;
	}

	Plant* aUnderPlant = aPlantOnLawn.mUnderPlant;
	bool aHasLilypad, aHasFlowerPot;
	if (!aUnderPlant || aUnderPlant->mOnBungeeState == PlantOnBungeeState::GETTING_GRABBED_BY_BUNGEE)
	{
		aHasLilypad = false;
		aHasFlowerPot = false;
	}
	else
	{
		aHasLilypad = aUnderPlant->mSeedType == SeedType::SEED_LILYPAD;
		aHasFlowerPot = aUnderPlant->mSeedType == SeedType::SEED_FLOWERPOT;
	}
	// 部分情况下的格子中不能种植植物
	if (GetCraterAt(theGridX, theGridY))
	{
		return PlantingReason::PLANTING_NOT_ON_CRATER;
	}
	if (GetScaryPotAt(theGridX, theGridY) || IsIceAt(theGridX, theGridY))
	{
		return PlantingReason::PLANTING_NOT_HERE;
	}
	GridSquareType aGridSquare = mGridSquareType[theGridX][theGridY];
	if (aGridSquare == GridSquareType::GRIDSQUARE_DIRT || aGridSquare == GridSquareType::GRIDSQUARE_NONE)
	{
		return PlantingReason::PLANTING_NOT_HERE;
	}
	// 水生植物只能种在水上
	Plant* aNormalPlant = aPlantOnLawn.mNormalPlant;
	if (theSeedType == SeedType::SEED_LILYPAD || theSeedType == SeedType::SEED_TANGLEKELP || theSeedType == SeedType::SEED_SEASHROOM)
	{
		if (!IsPoolSquare(theGridX, theGridY))
		{
			return PlantingReason::PLANTING_ONLY_IN_POOL;
		}

		return (aNormalPlant || aUnderPlant) ? PlantingReason::PLANTING_NOT_HERE : PlantingReason::PLANTING_OK;
	}
	if (Plant::IsFlying(theSeedType))
	{
		return aPlantOnLawn.mFlyingPlant ? PlantingReason::PLANTING_NOT_HERE : PlantingReason::PLANTING_OK;
	}
	// 地刺/地刺王只能种在坚固的地面
	if (theSeedType == SeedType::SEED_SPIKEWEED || theSeedType == SeedType::SEED_SPIKEROCK)
	{
		if (aGridSquare == GridSquareType::GRIDSQUARE_POOL || StageHasRoof() || aUnderPlant)
		{
			return PlantingReason::PLANTING_NEEDS_GROUND;
		}
	}
	// 非水生植物不能种在水面上（南瓜头可以种在香蒲上）
	Plant* aPumpkinPlant = aPlantOnLawn.mPumpkinPlant;
	if (aGridSquare == GridSquareType::GRIDSQUARE_POOL && !aHasLilypad && theSeedType != SeedType::SEED_CATTAIL)
	{
		if (!aNormalPlant || aNormalPlant->mSeedType != SeedType::SEED_CATTAIL || theSeedType != SeedType::SEED_PUMPKINSHELL)
		{
			return PlantingReason::PLANTING_NOT_ON_WATER;
		}
	}
	// 花盆的种植条件
	if (theSeedType == SeedType::SEED_FLOWERPOT)
	{
		return (aNormalPlant || aUnderPlant || aPumpkinPlant) ? PlantingReason::PLANTING_NOT_HERE : PlantingReason::PLANTING_OK;
	}
	// 屋顶种植需要花盆
	if (StageHasRoof() && !aHasFlowerPot)
	{
		return PlantingReason::PLANTING_NEEDS_POT;
	}
	// 南瓜头的种植条件
	bool aAidPurchased = Lawn::playerInfo->mPurchases[StoreItem::STORE_ITEM_FIRSTAID] > 0;
	if (theSeedType == SeedType::SEED_PUMPKINSHELL)
	{
		// 不可种植在玉米加农炮上
		if (aNormalPlant && aNormalPlant->mSeedType == SeedType::SEED_COBCANNON)
		{
			return PlantingReason::PLANTING_NOT_HERE;
		}
		// 无南瓜头时，可以种植南瓜头
		if (!aPumpkinPlant)
		{
			return PlantingReason::PLANTING_OK;
		}
		// 南瓜头的坚果包扎术
		if (aAidPurchased && aPumpkinPlant->mPlantHealth < aPumpkinPlant->mPlantMaxHealth * 2 / 3 &&
			aPumpkinPlant->mSeedType == SeedType::SEED_PUMPKINSHELL && aPumpkinPlant->mOnBungeeState != PlantOnBungeeState::GETTING_GRABBED_BY_BUNGEE)
		{
			return PlantingReason::PLANTING_OK;
		}

		return PlantingReason::PLANTING_NOT_HERE;
	}
	// 土豆地雷只能种在陆地上
	if (aHasLilypad && theSeedType == SeedType::SEED_POTATOMINE)
	{
		return PlantingReason::PLANTING_ONLY_ON_GROUND;
	}

	if (aUnderPlant)
	{
		// 香蒲对底端植物的紫卡升级
		if (theSeedType == SeedType::SEED_CATTAIL)
		{
			if (aNormalPlant)
			{
				return PlantingReason::PLANTING_NOT_HERE;
			}
			if (aUnderPlant->IsUpgradableTo(theSeedType) && aUnderPlant->mOnBungeeState != PlantOnBungeeState::GETTING_GRABBED_BY_BUNGEE)
			{
				return PlantingReason::PLANTING_OK;
			}
			if (Plant::IsUpgrade(theSeedType))
			{
				return PlantingReason::PLANTING_NEEDS_UPGRADE;
			}
		}
		else
		{
			// 模仿中的模仿者不可作为花盆或睡莲
			if (aUnderPlant->mSeedType == SeedType::SEED_IMITATER)
			{
				return PlantingReason::PLANTING_NOT_HERE;
			}
		}
	}

	// 一般紫卡植物的更迭判断
	if (aNormalPlant)
	{
		// 紫卡植物的升级
		if (aNormalPlant->IsUpgradableTo(theSeedType) && aNormalPlant->mOnBungeeState != PlantOnBungeeState::GETTING_GRABBED_BY_BUNGEE)
		{
			return PlantingReason::PLANTING_OK;
		}
		if (Plant::IsUpgrade(theSeedType))
		{
			return PlantingReason::PLANTING_NEEDS_UPGRADE;
		}

		// 坚果包扎术
		if ((theSeedType == SeedType::SEED_WALLNUT || theSeedType == SeedType::SEED_TALLNUT) && aAidPurchased)
		{
			if (aNormalPlant->mPlantHealth < aNormalPlant->mPlantMaxHealth * 2 / 3 &&
				aNormalPlant->mSeedType == theSeedType && aNormalPlant->mOnBungeeState != PlantOnBungeeState::GETTING_GRABBED_BY_BUNGEE)
			{
				return PlantingReason::PLANTING_OK;
			}
		}

		return PlantingReason::PLANTING_NOT_HERE;
	}

	// 免费种植模式下紫卡的额外判断
	if (!Lawn::easyPlantingCheat && Plant::IsUpgrade(theSeedType))
	{
		return PlantingReason::PLANTING_NEEDS_UPGRADE;
	}
	if (theSeedType == SeedType::SEED_COBCANNON && !IsValidCobCannonSpot(theGridX, theGridY))
	{
		return PlantingReason::PLANTING_NEEDS_UPGRADE;
	}
	else if (theSeedType == SeedType::SEED_CATTAIL && aGridSquare != GridSquareType::GRIDSQUARE_POOL)
	{
		return PlantingReason::PLANTING_NOT_HERE;
	}

	return PlantingReason::PLANTING_OK;
}

// One query per input event. A miss is reusable too, but only for this cursor and position.
struct Board::PointerQuery
{
	Board& board;
	const int x;
	const int y;
	HitResult hit{};
	bool queried = false;

	explicit PointerQuery(Board& owner)
		: PointerQuery(owner, App::widgetManager->mLastMouseX - owner.mX,
			App::widgetManager->mLastMouseY - owner.mY) {}

	PointerQuery(Board& owner, int mouseX, int mouseY)
		: board(owner), x(mouseX), y(mouseY) {}

	HitResult& Get()
	{
		if (!queried)
		{
			board.MouseHitTest(x, y, &hit);
			queried = true;
		}
		return hit;
	}

	Plant* ToolPlant()
	{
		const HitResult& result = Get();
		if (result.mObjectType != GameObjectType::OBJECT_TYPE_PLANT)
			return nullptr;

		auto* plant = static_cast<Plant*>(result.mObject);
		if (plant->mSeedType == SEED_GRAVEBUSTER && Lawn::gameMode != GAMEMODE_LIMBO_ZEN_GARDEN)
			return nullptr;
		return plant;
	}
};

//0x40E520
void Board::UpdateCursor()
{
	PointerQuery query(*this);
	UpdateCursor(query);
}

void Board::UpdateCursor(PointerQuery& query)
{
	const int aMouseX = query.x;
	const int aMouseY = query.y;
	bool aShowFinger = false;
	bool aShowDrag = false;
	bool aHideCursor = false;

	if (UI::seedChooserScreen && UI::seedChooserScreen->Contains(aMouseX + mX, aMouseY + mY))
		return;

	if (App::GetDialogCount() > 0)
		return;

	if (mPaused || mBoardFadeOutCounter.mEndNs >= 0 || mTimeStopEnd.Pending(mBoardUiTimeNs) || Lawn::gameScene == GameScenes::SCENE_ZOMBIES_WON)
	{
		App::SetCursor(Sexy::CURSOR_POINTER);
		return;
	}

	const HitResult& aHitResult = query.Get();
	// 手形光标类型集：命中即显示手指（原 18 连落空 case）。位掩码锚枚举名，
	// GameObjectType 全 22 值 < 64 位；成员判定一次移位与运算取代跳转表。
	static constexpr unsigned long long kFingerCursorMask =
		(1ull << (int)GameObjectType::OBJECT_TYPE_MENU_BUTTON) |
		(1ull << (int)GameObjectType::OBJECT_TYPE_STORE_BUTTON) |
		(1ull << (int)GameObjectType::OBJECT_TYPE_SHOVEL) |
		(1ull << (int)GameObjectType::OBJECT_TYPE_WATERING_CAN) |
		(1ull << (int)GameObjectType::OBJECT_TYPE_FERTILIZER) |
		(1ull << (int)GameObjectType::OBJECT_TYPE_BUG_SPRAY) |
		(1ull << (int)GameObjectType::OBJECT_TYPE_PHONOGRAPH) |
		(1ull << (int)GameObjectType::OBJECT_TYPE_CHOCOLATE) |
		(1ull << (int)GameObjectType::OBJECT_TYPE_GLOVE) |
		(1ull << (int)GameObjectType::OBJECT_TYPE_MONEY_SIGN) |
		(1ull << (int)GameObjectType::OBJECT_TYPE_NEXT_GARDEN) |
		(1ull << (int)GameObjectType::OBJECT_TYPE_WHEELBARROW) |
		(1ull << (int)GameObjectType::OBJECT_TYPE_SLOT_MACHINE_HANDLE) |
		(1ull << (int)GameObjectType::OBJECT_TYPE_TREE_FOOD) |
		(1ull << (int)GameObjectType::OBJECT_TYPE_STINKY) |
		(1ull << (int)GameObjectType::OBJECT_TYPE_TREE_OF_WISDOM) |
		(1ull << (int)GameObjectType::OBJECT_TYPE_PICKUP) |
		(1ull << (int)GameObjectType::OBJECT_TYPE_PROJECTILE);
	static_assert((int)GameObjectType::OBJECT_TYPE_TREE_OF_WISDOM < 64, "光标位掩码须覆盖全部对象类型");
	GameObjectType aObjectType = aHitResult.mObjectType;
	if ((unsigned)aObjectType < 64 && (kFingerCursorMask >> (unsigned)aObjectType) & 1ull)
	{
		aShowFinger = true;
	}
	else
	{
		switch (aObjectType)
		{
		case GameObjectType::OBJECT_TYPE_SEEDPACKET:
			aShowFinger = ((SeedPacket*)aHitResult.mObject)->CanPickUp();
			break;

		case GameObjectType::OBJECT_TYPE_SCARY_POT:
			if (mCursorObject->mCursorType == CursorType::CURSOR_TYPE_NORMAL)
			{
				aShowFinger = true;
			}
			else if (mCursorObject->mCursorType == CursorType::CURSOR_TYPE_HAMMER)
			{
				aHideCursor = true;
			}
			break;

		case GameObjectType::OBJECT_TYPE_PLANT:
			if ((Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_BEGHOULED || Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_BEGHOULED_TWIST) && !HasLevelAwardDropped())
			{
				aShowFinger = true;
			}
			if (((Plant*)aHitResult.mObject)->mState == PlantState::STATE_COBCANNON_READY)
			{
				aShowFinger = true;
			}
			break;

		default:
			if (mCursorObject->mCursorType == CursorType::CURSOR_TYPE_HAMMER)
			{
				aHideCursor = true;
			}
			break;
		}
	}

	if (mChallenge->mBeghouledMouseCapture || aShowDrag)
	{
		App::SetCursor(Sexy::CURSOR_DRAGGING);
	}
	else if (aShowFinger)
	{
		App::SetCursor(Sexy::CURSOR_HAND);
	}
	else if (aHideCursor)
	{
		App::SetCursor(Sexy::CURSOR_NONE);
	}
	else
	{
		App::SetCursor(Sexy::CURSOR_POINTER);
	}
}

//0x40E760
void Board::MouseMove(int x, int y)
{
	Widget::MouseMove(x, y);
	mChallenge->MouseMove(x, y);
}

//0x40E760
void Board::MouseDrag(int x, int y)
{
	Widget::MouseDrag(x, y);
	mChallenge->MouseMove(x, y);
}

Zombie* Board::FindWhackTarget(int x, int y)
{
	constexpr int radius = 45;
	const int centerY = y - 20;
	const auto hit = [&](Zombie& zombie)
	{
		if (zombie.IsDeadOrDying() || !zombie.MayOverlapX(x - radius, x + radius))
			return false;
		auto rect = zombie.GetZombieRect();
		// 1073 0x4246DF trims the bottom even for a signed emergence height.
		rect.mHeight -= 50;
		return GetCircleRectOverlap(x, centerY, radius, rect);
	};

	// At 100px per row the 200px emergence displacement plus the 90px
	// hammer diameter spans at most three row origins. Clamp after computing
	// both ends so a click below the lawn cannot expand the window.
	constexpr int firstTop = LAWN_YMIN - 30;
	const int bottom = (centerY + radius - firstTop) / 100;
	const int lastRow = std::min(MAX_GRID_SIZE_Y - 1, bottom);
	const int firstRow = std::max(0, bottom - 2);
	// Bosses and special draws do not follow the ordinary row order.
	Zombie* special = nullptr;
	BoardDrawPlacement specialLayer{};
	const auto consider = [&](Zombie& zombie, BoardDrawPlacement layer)
	{
		if (hit(zombie) && (!special || specialLayer < layer ||
			(!(layer < specialLayer) && ZombieSlotOf(&zombie) > ZombieSlotOf(special))))
		{
			special = &zombie;
			specialLayer = layer;
		}
	};
	for (const auto poolSlot : BossZombieSlots())
	{
		auto& boss = BoardState::zombies[poolSlot];
		consider(boss, BoardDrawPlacement::LawnRow(4, BoardDrawPlacement::kZombie + ZombieForegroundPosition::kBossBody));
	}
	const auto drawsInRow = [](const Zombie& zombie)
	{
		return zombie.mZombieType != ZOMBIE_BUNGEE && zombie.mSceneDrawSlot == ZombieSceneDrawSlot::None;
	};
	for (const auto poolSlot : ZombieIndex::specialDraws)
	{
		auto& zombie = BoardState::zombies[poolSlot];
		if (!drawsInRow(zombie))
			consider(zombie, zombie.DrawPlacement());
		else if (zombie.mRow < firstRow || zombie.mRow > lastRow)
			consider(zombie, BoardDrawPlacement::LawnRow(zombie.mRow, BoardDrawPlacement::kZombie));
	}

	// Reverse the row and slot order used by DrawGameObjects / VisitZombieRow.
	for (int row = lastRow; row >= firstRow; --row)
	{
		if (special && !(specialLayer < BoardDrawPlacement::LawnRow(row, BoardDrawPlacement::kZombie)))
			return special;
		Zombie* best = nullptr;
		for (const bool charmed : {false, true})
		{
			const std::span<const uint16_t> slots(ZombieIndex::rows[charmed][row], ZombieIndex::rowCount[charmed][row]);
			for (const auto slot : slots | std::views::reverse)
			{
				if (best && slot <= ZombieSlotOf(best))
					break;
				auto& zombie = BoardState::zombies[slot];
				if (drawsInRow(zombie) && hit(zombie))
				{
					best = &zombie;
					break;
				}
			}
		}
		if (best)
			return best;
	}
	return special;
}

//0x40E780
Zombie* Board::ZombieHitTest(int theMouseX, int theMouseY)
{
	Zombie* aZombie = nullptr;
	Zombie* aRecord = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::zombies.IsAllocated(poolSlot))
			continue;
		aZombie = &BoardState::zombies[poolSlot];
		if (IsZombieDeadAt(poolSlot)) continue;
		// 排除已死亡的僵尸
		if (aZombie->IsDeadOrDying())
			continue;

		// 排除关卡引入阶段及选卡界面的植物僵尸
		if (Lawn::gameScene == GameScenes::SCENE_LEVEL_INTRO && Zombie::IsZombotany(aZombie->mZombieType))
			continue;

		// 范围判定
		if (aZombie->GetZombieRect().Contains(theMouseX, theMouseY))
		{
			if (aRecord == nullptr || (aZombie->mY) > (aRecord->mY))
			{
				aRecord = aZombie;
			}
		}
	}

	return aRecord;
}

static bool InGoldWateringArea(int mouseX, int mouseY, float x, float y)
{
	return x + 40 >= mouseX - 70 && x + 40 < mouseX + 90 && y + 40 >= mouseY - 80 && y + 40 < mouseY + 80;
}

//0x40E880
bool Board::IsPlantInGoldWateringCanRange(int theMouseX, int theMouseY, Plant* thePlant)
{
	return InGoldWateringArea(theMouseX, theMouseY, thePlant->mX, thePlant->mY) &&
		GetTopPlantAt(thePlant->mPlantCol, thePlant->mRow, TOPPLANT_ZEN_TOOL_ORDER) == thePlant;
}

//0x40E940
void Board::HighlightPlantsForMouse(PointerQuery& query)
{
	if (mCursorObject->mCursorType == CURSOR_TYPE_WATERING_CAN && Lawn::playerInfo->mPurchases[STORE_ITEM_GOLD_WATERINGCAN])
	{
		for (const auto& cell : Lawn::zenGarden->GetSpecialGridPlacements())
		{
			if (!InGoldWateringArea(query.x, query.y, cell.mPixelX, cell.mPixelY))
				continue;
			auto* plant = GetTopPlantAt(cell.mGridX, cell.mGridY, TOPPLANT_ZEN_TOOL_ORDER);
			if (!plant || plant->IsDead())
				continue;
			HighlightPlant(*this, *plant);
			if (auto* pot = GetTopPlantAt(cell.mGridX, cell.mGridY, TOPPLANT_ONLY_UNDER_PLANT))
				HighlightPlant(*this, *pot);
		}
	}
	else
	{
		Plant* aPlant = query.ToolPlant();
		if (aPlant)
		{
			HighlightPlant(*this, *aPlant);
			if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN)
			{
				Plant* aFlowerPot = GetTopPlantAt(aPlant->mPlantCol, aPlant->mRow, PlantPriority::TOPPLANT_ONLY_UNDER_PLANT);
				if (aFlowerPot)
				{
					HighlightPlant(*this, *aFlowerPot);
				}
			}
		}
	}
}

//0x40EAB0
void Board::UpdateMousePosition()
{
	PointerQuery query(*this);
	UpdateCursor(query);
	UpdateToolTip(query);
	if (!UpdateTouchHighlights())
		UpdatePointerHighlights(query);
}

void Board::UpdatePointerHighlights(int x, int y)
{
	PointerQuery query(*this, x, y);
	UpdatePointerHighlights(query);
}

void Board::UpdatePointerHighlights(PointerQuery& query)
{
	const int aMouseX = query.x;
	const int aMouseY = query.y;
	if (PlantIndex::highlightCount == PlantIndex::kPotHighlight)
	{
		if (auto* pot = GridItemAtSlot(PlantIndex::highlightIds[0]);
			pot && pot->mGridItemType == GRIDITEM_SCARY_POT)
			pot->mHighlighted = false;
	}
	else if (PlantIndex::highlightCount > PlantIndex::highlightIds.size())
	{
		Plant* plant = nullptr;
		for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
		{
			if (!BoardState::plants.IsAllocated(poolSlot))
				continue;
			plant = &BoardState::plants[poolSlot];
			if (IsPlantDeadAt(poolSlot)) continue;
			plant->mHighlighted = false;
		}
	}
	else
	{
		for (unsigned i = 0; i < PlantIndex::highlightCount; ++i)
		{
			Plant* plant = BoardState::plants.Find(PlantIndex::highlightIds[i]);
			if (plant && !IsPlantDeadAt(BoardState::plants.SlotOf(PlantIndex::highlightIds[i])))
				plant->mHighlighted = false;
		}
	}
	PlantIndex::highlightCount = 0;

	if (mCursorObject->mCursorType == CURSOR_TYPE_NORMAL && Lawn::IsScaryPotterLevel())
	{
		const HitResult& aHitResult = query.Get();
		if (aHitResult.mObjectType == GameObjectType::OBJECT_TYPE_SCARY_POT)
		{
			GridItem* aScaryPot = (GridItem*)aHitResult.mObject;
			PlantIndex::TrackPotHighlight(BoardState::gridItems.IndexOf(aScaryPot));
			aScaryPot->mHighlighted = true;
			return;
		}
	}

	// 禅境花园，设定蜗牛的高亮与否
	if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN)
	{
		GridItem* aStinky = Lawn::zenGarden->GetStinky();
		if (aStinky)
		{
			const HitResult& aHitResult = query.Get();
			aStinky->mHighlighted = aHitResult.mObjectType == GameObjectType::OBJECT_TYPE_STINKY;
		}
	}

	// 手持铲子或花园工具时，令作用的植物高亮
	if (mCursorObject->mCursorType == CursorType::CURSOR_TYPE_SHOVEL ||
		mCursorObject->mCursorType == CursorType::CURSOR_TYPE_WATERING_CAN ||
		mCursorObject->mCursorType == CursorType::CURSOR_TYPE_FERTILIZER ||
		mCursorObject->mCursorType == CursorType::CURSOR_TYPE_BUG_SPRAY ||
		mCursorObject->mCursorType == CursorType::CURSOR_TYPE_PHONOGRAPH ||
		mCursorObject->mCursorType == CursorType::CURSOR_TYPE_CHOCOLATE ||
		mCursorObject->mCursorType == CursorType::CURSOR_TYPE_GLOVE ||
		mCursorObject->mCursorType == CursorType::CURSOR_TYPE_MONEY_SIGN ||
		(mCursorObject->mCursorType == CursorType::CURSOR_TYPE_WHEEELBARROW && !Lawn::zenGarden->GetPottedPlantInWheelbarrow()))
	{
		HighlightPlantsForMouse(query);
		return;
	}

	// 咖啡豆及坚果包扎术
	const SeedType aCursorSeedType = GetSeedTypeInCursor();
	if (aCursorSeedType == SeedType::SEED_INSTANT_COFFEE)
	{
		const auto [aGridX, aGridY] = PlantingPixelToGrid(aMouseX, aMouseY, aCursorSeedType);

		Plant* aPlant = GetTopPlantAt(aGridX, aGridY, PlantPriority::TOPPLANT_ONLY_NORMAL_POSITION);
		if (aPlant && aPlant->mIsAsleep && CanPlantAt(aGridX, aGridY, SeedType::SEED_INSTANT_COFFEE) == PlantingReason::PLANTING_OK)
		{
			HighlightPlant(*this, *aPlant);
		}
	}
	else if (aCursorSeedType == SEED_WALLNUT || aCursorSeedType == SEED_TALLNUT || aCursorSeedType == SEED_PUMPKINSHELL)
	{
		const auto [aGridX, aGridY] = PlantingPixelToGrid(aMouseX, aMouseY, aCursorSeedType);
		const auto layer = aCursorSeedType == SEED_PUMPKINSHELL ? TOPPLANT_ONLY_PUMPKIN : TOPPLANT_ONLY_NORMAL_POSITION;
		Plant* aPlant = GetTopPlantAt(aGridX, aGridY, layer);
		if (aPlant && aPlant->mSeedType == aCursorSeedType && CanPlantAt(aGridX, aGridY, aCursorSeedType) == PLANTING_OK)
			HighlightPlant(*this, *aPlant);
	}
}

namespace
{
// Beghouled 卡牌→提示串表（B 形态；SeedType 直下标 0..55，nullptr = 无提示 = 原链落空，
// 标签保持函数开头已重置的空串）。gStr 为全局结构体实例，成员地址编译期可取。
// 2026-10-04 子代理审计抓获：曾少一行 nullptr 致 SHUFFLE/CRATER 错位一格
// （洗牌钮显示陨石坑文案）；**无尺寸声明**让计数锚同时抓少行/多行——
// 显式宽声明的长度锚只校验维度不校验初始化器个数，编译器不报错。
constexpr const std::string* kBeghouledSeedToolTip[] = {
	/* [0..6]                                                                     */ nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
	/* [7]  SEED_REPEATER                                                         */ &gStr.BEGHOULED_REPEATER_UPGRADE_TOOLTIP,
	/* [8..9]                                                                     */ nullptr, nullptr,
	/* [10] SEED_FUMESHROOM                                                       */ &gStr.BEGHOULED_FUMESHROOM_UPGRADE_TOOLTIP,
	/* [11..22]                                                                   */ nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
	/* [23] SEED_TALLNUT                                                          */ &gStr.BEGHOULED_TALLNUT_UPGRADE_TOOLTIP,
	/* [24..53]                                                                   */ nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
	/* [54] SEED_BEGHOULED_BUTTON_SHUFFLE                                         */ &gStr.BEGHOULED_SHUFFLE_TOOLTIP,
	/* [55] SEED_BEGHOULED_BUTTON_CRATER                                          */ &gStr.BEGHOULED_CRATER_TOOLTIP,
};
static_assert(sizeof(kBeghouledSeedToolTip) / sizeof(kBeghouledSeedToolTip[0]) ==
	(int)SeedType::SEED_BEGHOULED_BUTTON_CRATER + 1,
	"Beghouled 提示表初始化器数须恰为 SEED_BEGHOULED_BUTTON_CRATER+1（少行/多行皆编译期炸）");
static_assert(kBeghouledSeedToolTip[(int)SeedType::SEED_BEGHOULED_BUTTON_SHUFFLE] == &gStr.BEGHOULED_SHUFFLE_TOOLTIP &&
	kBeghouledSeedToolTip[(int)SeedType::SEED_BEGHOULED_BUTTON_CRATER] == &gStr.BEGHOULED_CRATER_TOOLTIP,
	"Beghouled 提示表关键槽锚");

// 扩展卡牌→提示串表（B 形态；SeedType 直下标 0..74，nullptr = 走默认 Plant::GetNameString；
// 注意 NUM_SEED_TYPES=53 位于枚举中部，故以 SEED_ZOMBIE_IMP 为尾锚 count_last）。
// 2026-10-04 子代理审计+用户实机抓获：头部曾少一行 nullptr 致 56..73 全段错位
// 一格、SEED_ZOMBIE_IMP(74) 槽落 nullptr——悬停 IMP 卡（I,Zombie 第 8/9 关与
// 无尽种子栏）落兜底 GetNameString(74)→gPlantDefs[74]（53 宽）越界读垃圾
// mPlantName → std::string 构造 memcpy(69B) ucrtbase 崩溃。**无尺寸声明**：
// 计数锚同时抓少行/多行（显式宽声明只校验维度不校验初始化器个数）。
constexpr const std::string* kSeedToolTip[] = {
	/* [0..55]（基础/升级/_beghouled 卡不在本表：Beghouled 模式之外走默认）         */
	nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
	nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
	nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
	nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
	nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
	nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
	/* [56] SEED_SLOT_MACHINE_SUN                                                 */ &gStr.SLOT_MACHINE_SUN_TOOLTIP,
	/* [57] SEED_SLOT_MACHINE_DIAMOND                                             */ &gStr.SLOT_MACHINE_DIAMOND_TOOLTIP,
	/* [58] SEED_ZOMBIQUARIUM_SNORKLE                                             */ &gStr.ZOMBIQUARIUM_SNORKEL_TOOLTIP,
	/* [59] SEED_ZOMBIQUARIUM_TROPHY                                              */ &gStr.ZOMBIQUARIUM_TROPHY_TOOLTIP,
	/* [60] SEED_ZOMBIE_NORMAL                                                    */ &gStr.ZOMBIE,
	/* [61] SEED_ZOMBIE_TRAFFIC_CONE                                              */ &gStr.CONEHEAD_ZOMBIE,
	/* [62] SEED_ZOMBIE_POLEVAULTER                                               */ &gStr.POLE_VAULTING_ZOMBIE,
	/* [63] SEED_ZOMBIE_PAIL                                                      */ &gStr.BUCKETHEAD_ZOMBIE,
	/* [64] SEED_ZOMBIE_LADDER                                                    */ &gStr.LADDER_ZOMBIE,
	/* [65] SEED_ZOMBIE_DIGGER                                                    */ &gStr.DIGGER_ZOMBIE,
	/* [66] SEED_ZOMBIE_BUNGEE                                                    */ &gStr.BUNGEE_ZOMBIE,
	/* [67] SEED_ZOMBIE_FOOTBALL                                                  */ &gStr.FOOTBALL_ZOMBIE,
	/* [68] SEED_ZOMBIE_BALLOON                                                   */ &gStr.BALLOON_ZOMBIE,
	/* [69] SEED_ZOMBIE_SCREEN_DOOR                                               */ &gStr.SCREEN_DOOR_ZOMBIE,
	/* [70] SEED_ZOMBONI（不可达：全关卡不投放，原链无此支）                      */ nullptr,
	/* [71] SEED_ZOMBIE_POGO（不可达：同上）                                      */ nullptr,
	/* [72] SEED_ZOMBIE_DANCER                                                    */ &gStr.DANCING_ZOMBIE,
	/* [73] SEED_ZOMBIE_GARGANTUAR                                                */ &gStr.GARGANTUAR,
	/* [74] SEED_ZOMBIE_IMP                                                       */ &gStr.IMP,
};
static_assert(sizeof(kSeedToolTip) / sizeof(kSeedToolTip[0]) == (int)SeedType::SEED_ZOMBIE_IMP + 1,
	"卡牌提示表初始化器数须恰为 SEED_ZOMBIE_IMP+1（少行/多行皆编译期炸）");
static_assert(kSeedToolTip[(int)SeedType::SEED_SLOT_MACHINE_SUN] == &gStr.SLOT_MACHINE_SUN_TOOLTIP &&
	kSeedToolTip[(int)SeedType::SEED_ZOMBIE_NORMAL] == &gStr.ZOMBIE &&
	kSeedToolTip[(int)SeedType::SEED_ZOMBIE_IMP] == &gStr.IMP,
	"卡牌提示表关键槽锚（尾段头/僵尸段头/尾行）");

// 禅境花园工具→提示串表（B 形态；GameObjectType 直下标 0..21，本链覆盖 6..14 九种工具；
// nullptr = 原链落空（SHOVEL [5] / NEXT_GARDEN [15] 等其余类型在 UpdateToolTip 另有专支））。
constexpr const std::string* kZenToolToolTip[GameObjectType::OBJECT_TYPE_TREE_OF_WISDOM + 1] = {
	/* [0..5]  NONE/PLANT/PROJECTILE/COIN/SEEDPACKET/SHOVEL（SHOVEL 另有专支）    */
	nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
	/* [6]  OBJECT_TYPE_WATERING_CAN（原内链第 1 支）                          */ &gStr.WATERING_CAN_TOOLTIP,
	/* [7]  OBJECT_TYPE_FERTILIZER                                            */ &gStr.FERTILIZER_TOOLTIP,
	/* [8]  OBJECT_TYPE_BUG_SPRAY                                            */ &gStr.BUG_SPRAY_TOOLTIP,
	/* [9]  OBJECT_TYPE_PHONOGRAPH                                           */ &gStr.PHONOGRAPH_TOOLTIP,
	/* [10] OBJECT_TYPE_CHOCOLATE                                            */ &gStr.CHOCOLATE_TOOLTIP,
	/* [11] OBJECT_TYPE_GLOVE                                                */ &gStr.GLOVE_TOOLTIP,
	/* [12] OBJECT_TYPE_MONEY_SIGN                                           */ &gStr.MONEY_SIGN_TOOLTIP,
	/* [13] OBJECT_TYPE_WHEELBARROW                                          */ &gStr.WHEELBARROW_TOOLTIP,
	/* [14] OBJECT_TYPE_TREE_FOOD（原内链末支）                               */ &gStr.TREE_FERTILIZER_TOOLTIP,
	/* [15..21] NEXT_GARDEN（另有专支）/MENU/STORE/SLOT_HANDLE/SCARY_POT/STINKY/TREE */
	nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
};
static_assert(sizeof(kZenToolToolTip) / sizeof(kZenToolToolTip[0]) == GameObjectType::OBJECT_TYPE_TREE_OF_WISDOM + 1,
	"禅境花园工具提示表槽位须覆盖 OBJECT_TYPE_TREE_OF_WISDOM");
static_assert(kZenToolToolTip[GameObjectType::OBJECT_TYPE_WATERING_CAN] == &gStr.WATERING_CAN_TOOLTIP &&
	kZenToolToolTip[GameObjectType::OBJECT_TYPE_TREE_FOOD] == &gStr.TREE_FERTILIZER_TOOLTIP &&
	kZenToolToolTip[GameObjectType::OBJECT_TYPE_SHOVEL] == nullptr,
	"禅境花园工具提示表关键槽锚（首末工具与 SHOVEL 落空）须与原链一致");
}  // namespace

//0x40EF00
void Board::UpdateToolTip()
{
	PointerQuery query(*this);
	UpdateToolTip(query);
}

void Board::UpdateToolTip(PointerQuery& query)
{
	if (!App::widgetManager->mMouseIn || !App::active || mTimeStopEnd.Pending(mBoardUiTimeNs) || App::GetDialogCount() > 0 || Lawn::gameScene == GameScenes::SCENE_ZOMBIES_WON)
	{
		mToolTip->Hide();
		return;
	}

	const int aMouseX = query.x;
	const int aMouseY = query.y;

	if (Lawn::gameScene == GameScenes::SCENE_LEVEL_INTRO)
	{
		if (!mCutScene->mSeedChoosing)
		{
			mToolTip->Hide();
			return;
		}

		if (mSeedBank->ContainsPoint(mWidgetManager->mLastMouseX-mX,
			mWidgetManager->mLastMouseY-mY) ||
			UI::seedChooserScreen->mAlmanacButton->IsMouseOver() ||
			UI::seedChooserScreen->mStoreButton->IsMouseOver() ||
			UI::seedChooserScreen->mImitaterButton->IsMouseOver())
		{
			mToolTip->Hide();
			return;
		}

		Zombie* aZombie = ZombieHitTest(aMouseX, aMouseY);
		if (aZombie == nullptr || aZombie->mFromWave != Zombie::ZOMBIE_WAVE_CUTSCENE)
		{
			mToolTip->Hide();
			return;
		}

		// GOTY 1073 (00411890): only the red-eye variant (32) lacks an almanac entry.
		std::string_view label;
		if (Lawn::CanShowAlmanac() && aZombie->mZombieType != ZombieType::ZOMBIE_REDEYE_GARGANTUAR)
			label = gStr.CLICK_TO_VIEW;
		mToolTip->Show(label, EntityZombieName(aZombie->mZombieType));

		Rect aRect = aZombie->GetZombieRect();
		mToolTip->mX = aRect.mWidth / 2 + aRect.mX + 5;
		mToolTip->mY = aRect.mHeight + aRect.mY - 10;
		if (aZombie->mZombieType == ZombieType::ZOMBIE_BUNGEE)
		{
			mToolTip->mY = (aZombie->mY);
		}

		mToolTip->mCenter = true;

		// The chooser draws this overlay in Board's frame, including camera pan.
		mToolTip->mMinLeft = SeedChooserLayout::RebaseX(DesktopUIAtlas::Images[size_t(DesktopUIAtlas::Sprite::SEEDCHOOSER_BACKGROUND)].mWidth,
			UI::seedChooserScreen->mX, mX);
		if (UI::seedChooserScreen->mAlmanacButton->mBtnNoDraw && UI::seedChooserScreen->mStoreButton->mBtnNoDraw)
		{
			mToolTip->mMaxBottom = 600;
		}
		else
		{
			mToolTip->mMaxBottom = 570;
		}
		if (!UI::seedChooserScreen->mImitaterButton->mBtnNoDraw)
		{
			if (mX + mToolTip->mX - mToolTip->mWidth / 2 < UI::seedChooserScreen->mX + 524)
			{
				mToolTip->mMaxBottom = 503;
			}
		}

		return;
	}

	if (!CanInteractWithBoardButtons())
	{
		mToolTip->Hide();
		return;
	}

	mToolTip->mMinLeft = App::screenBounds.mX;
	mToolTip->mMaxBottom = BOARD_HEIGHT;
	mToolTip->mCenter = false;
	const HitResult& aHitResult = query.Get();
	if (mChallenge->UpdateToolTip(aHitResult))
		return;

	if (aHitResult.mObjectType == GameObjectType::OBJECT_TYPE_SHOVEL)
	{
		mToolTip->Show(gStr.SHOVEL_TOOLTIP);
		Rect aShovelButtonRect = GetShovelButtonRect();
		mToolTip->mX = aShovelButtonRect.mX + 35;
		mToolTip->mY = aShovelButtonRect.mY + 72;
		mToolTip->mCenter = true;
		return;
	}

	if (aHitResult.mObjectType == GameObjectType::OBJECT_TYPE_NEXT_GARDEN)
	{
		mToolTip->Show(gStr.NEXT_GARDEN_TOOLTIP);
		Rect aButtonRect = GetShovelButtonRect();
		GetZenButtonRect(GameObjectType::OBJECT_TYPE_NEXT_GARDEN, aButtonRect);
		mToolTip->mX = aButtonRect.mX + 35;
		mToolTip->mY = aButtonRect.mY + 52;
		mToolTip->mCenter = true;
		return;
	}

	// B 形态 -> 常量表（上方 kZenToolToolTip）：GameObjectType 直下标，一次查表合并
	// 原 9 类型 OR 门外支与 9 支内链（nullptr = 落空，走后续 SEEDPACKET 分支）。
	const std::string* aZenToolToolTip = nullptr;
	if ((unsigned)aHitResult.mObjectType < (unsigned)(sizeof(kZenToolToolTip) / sizeof(kZenToolToolTip[0])))
	{
		aZenToolToolTip = kZenToolToolTip[aHitResult.mObjectType];
	}
	if (aZenToolToolTip != nullptr)
	{
		mToolTip->Show(*aZenToolToolTip);

		Rect aButtonRect = GetShovelButtonRect();
		GetZenButtonRect(aHitResult.mObjectType, aButtonRect);
		this->mToolTip->mX = aButtonRect.mX + 35;
		this->mToolTip->mY = aButtonRect.mY + 72;
		this->mToolTip->mCenter = true;
		return;
	}

	if (mLandscapeHud || aHitResult.mObjectType != GameObjectType::OBJECT_TYPE_SEEDPACKET)
	{
		mToolTip->Hide();
		return;
	}

	SeedPacket* aSeedPacket = (SeedPacket*)aHitResult.mObject;
	SeedType aUseSeedType = aSeedPacket->mPacketType;
	if (aSeedPacket->mPacketType == SeedType::SEED_IMITATER && aSeedPacket->mImitaterType != SeedType::SEED_NONE)
	{
		aUseSeedType = aSeedPacket->mImitaterType;
	}

	std::string_view label;
	SexyString imitaterName;
	if (Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_BEGHOULED || Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_BEGHOULED_TWIST)
	{
		if ((unsigned)aUseSeedType < std::size(kBeghouledSeedToolTip) && kBeghouledSeedToolTip[(int)aUseSeedType])
			label = *kBeghouledSeedToolTip[(int)aUseSeedType];
	}
	else if ((unsigned)aUseSeedType < std::size(kSeedToolTip) && kSeedToolTip[(int)aUseSeedType])
	{
		label = *kSeedToolTip[(int)aUseSeedType];
	}
	else if (aSeedPacket->mPacketType == SeedType::SEED_IMITATER && aSeedPacket->mImitaterType != SeedType::SEED_NONE)
	{
		// 1073 004120DB preserves both the packet identity and its Imitater target.
		imitaterName = Plant::GetNameString(aSeedPacket->mPacketType, aSeedPacket->mImitaterType);
		label = imitaterName;
	}
	else
	{
		label = EntityPlantName(aSeedPacket->mPacketType);
	}

	std::string_view warning;
	int aPlantCost = GetCurrentPlantCost(aSeedPacket->mPacketType, aSeedPacket->mImitaterType);
	if (Lawn::easyPlantingCheat)
	{
		warning = "FREE_PLANTING_CHEAT";
	}
	else if (!aSeedPacket->mActive && (Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_BEGHOULED || Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_BEGHOULED_TWIST))
	{
		if (aSeedPacket->mPacketType == SeedType::SEED_BEGHOULED_BUTTON_CRATER)
		{
			warning = gStr.BEGHOULED_NO_CRATERS;
		}
		else
		{
			warning = gStr.BEGHOULED_SEED_ALREADY_PURCHASED;
		}
	}
	else if (!aSeedPacket->mActive)
	{
		warning = gStr.WAITING_FOR_SEED;
	}
	else if (!CanTakeSunMoney(aPlantCost) && !HasConveyorBeltSeedBank() && !Lawn::IsSlotMachineLevel())
	{
		warning = gStr.NOT_ENOUGH_SUN;
	}
	else if (aUseSeedType == SeedType::SEED_GATLINGPEA)
	{
		if (!Met(SeedType::SEED_GATLINGPEA))
		{
			warning = gStr.REQUIRES_REPEATER;
		}
	}
	else if (aUseSeedType == SeedType::SEED_WINTERMELON)
	{
		if (!Met(SeedType::SEED_WINTERMELON))
		{
			warning = gStr.REQUIRES_MELONPULT;
		}
	}
	else if (aUseSeedType == SeedType::SEED_TWINSUNFLOWER)
	{
		if (!Met(SeedType::SEED_TWINSUNFLOWER))
		{
			warning = gStr.REQUIRES_SUNFLOWER;
		}
	}
	else if (aUseSeedType == SeedType::SEED_SPIKEROCK)
	{
		if (!Met(SeedType::SEED_SPIKEROCK))
		{
			warning = gStr.REQUIRES_SPIKEWEED;
		}
	}
	else if (aUseSeedType == SeedType::SEED_COBCANNON)
	{
		if (!Met(SeedType::SEED_COBCANNON))
		{
			warning = gStr.REQUIRES_KERNELPULTS;
		}
	}
	else if (aUseSeedType == SeedType::SEED_GOLD_MAGNET)
	{
		if (!Met(SeedType::SEED_GOLD_MAGNET))
		{
			warning = gStr.REQUIRES_MAGNETSHROOM;
		}
	}
	else if (aUseSeedType == SeedType::SEED_GLOOMSHROOM)
	{
		if (!Met(SeedType::SEED_GLOOMSHROOM))
		{
			warning = gStr.REQUIRES_FUMESHROOM;
		}
	}
	else if (aUseSeedType == SeedType::SEED_CATTAIL)
	{
		if (!Met(SeedType::SEED_CATTAIL))
		{
			warning = gStr.REQUIRES_LILY_PAD;
		}
	}

	mToolTip->Show(label, {}, warning);
	mToolTip->mX = (SEED_PACKET_WIDTH - mToolTip->mWidth) / 2 + mSeedBank->mX + aSeedPacket->mOffsetX + aSeedPacket->mX + App::screenBounds.mX;
	mToolTip->mY = mSeedBank->mY + aSeedPacket->mY + 70;
}

//0x40FC70
void Board::MouseDownCobcannonFire(int x, int y, int theClickCount)
{
	if (theClickCount >= 0 && y >= 80)
	{
		if (static_cast<long long>(mLevelTimeNs) < mCobCannonCursorEndTimeNs && Distance2D(x, y, mCobCannonMouseX, mCobCannonMouseY) < 100.0f)
		{
			return;  // 误点检测：点击加农炮后的 30cs 内，点击的位置和准心位置之间的距离小于 100 时，将被判定为误点
		}

		if (mCursorObject->mCursorType != CursorType::CURSOR_TYPE_PLANT_FROM_DUPLICATOR)
		{
			Plant* aCobcannon = BoardState::plants.Find(mCursorObject->mCobCannonPlantID);
			if (aCobcannon && !aCobcannon->IsDead() && aCobcannon->mState == PlantState::STATE_COBCANNON_READY)
			{
				aCobcannon->CobCannonFire(static_cast<std::int64_t>(mLevelTimeNs), x, y);
			}
		}
	}
	ClearCursor();
}

namespace
{
// 紫卡（升级种子段 40..47）种植建议查询（2026-10-04 用户裁决改窄表）：
// 段外（含 I,Zombie 僵尸卡 60..74）一律"无建议"= 原 if-else 链 default；
// 8 宽段表收进函数域 constexpr static——曾为 53 宽全域直下标，僵尸卡
// 越界读相邻静态数据当 std::string* 解引用（B 树实机 ucrtbase 崩溃，
// memcpy ~74B 垃圾指针），改窄表+段守卫根绝。gStr 为全局结构体实例，
// 成员地址编译期可取；AdviceType 各值显式列（枚举非连续）。
struct UpgradeAdviceEntry
{
    const std::string* mStr;
    AdviceType mType;
};

bool TryGetUpgradeAdvice(SeedType theSeedType, const std::string*& theStr, AdviceType& theType)
{
    static constexpr UpgradeAdviceEntry kUpgradeAdvice[] = {
        { &gStr.ADVICE_ONLY_ON_REPEATERS,    AdviceType::ADVICE_PLANT_ONLY_ON_REPEATERS },    // 40 SEED_GATLINGPEA
        { &gStr.ADVICE_ONLY_ON_SUNFLOWER,    AdviceType::ADVICE_PLANT_ONLY_ON_SUNFLOWER },    // 41 SEED_TWINSUNFLOWER
        { &gStr.ADVICE_ONLY_ON_FUMESHROOM,   AdviceType::ADVICE_PLANT_ONLY_ON_FUMESHROOM },   // 42 SEED_GLOOMSHROOM
        { &gStr.ADVICE_ONLY_ON_LILYPAD,      AdviceType::ADVICE_PLANT_ONLY_ON_LILYPAD },      // 43 SEED_CATTAIL
        { &gStr.ADVICE_ONLY_ON_MELONPULT,    AdviceType::ADVICE_PLANT_ONLY_ON_MELONPULT },    // 44 SEED_WINTERMELON
        { &gStr.ADVICE_ONLY_ON_MAGNETSHROOM, AdviceType::ADVICE_PLANT_ONLY_ON_MAGNETSHROOM }, // 45 SEED_GOLD_MAGNET
        { &gStr.ADVICE_ONLY_ON_SPIKEWEED,    AdviceType::ADVICE_PLANT_ONLY_ON_SPIKEWEED },    // 46 SEED_SPIKEROCK
        { &gStr.ADVICE_ONLY_ON_KERNELPULT,   AdviceType::ADVICE_PLANT_ONLY_ON_KERNELPULT },   // 47 SEED_COBCANNON
    };
    static_assert(sizeof(kUpgradeAdvice) / sizeof(kUpgradeAdvice[0]) ==
        (int)SeedType::SEED_COBCANNON - (int)SeedType::SEED_GATLINGPEA + 1,
        "升级建议段表槽位须与紫卡枚举段同步");
    const int anIndex = (int)theSeedType - (int)SeedType::SEED_GATLINGPEA;
    if ((unsigned)anIndex >= sizeof(kUpgradeAdvice) / sizeof(kUpgradeAdvice[0]))
        return false;
    theStr = kUpgradeAdvice[anIndex].mStr;
    theType = kUpgradeAdvice[anIndex].mType;
    return true;
}
}  // namespace

//0x40FD30
// GOTY @Patoke: 0x4126F0
void Board::MouseDownWithPlant(int x, int y, int theClickCount)
{
	// 右击鼠标：放下卡牌
	if (theClickCount < 0)
	{
		RefreshSeedPacketFromCursor();
		Lawn::PlayFoley(FoleyType::FOLEY_DROP);
		return;
	}

	// 我是僵尸模式中，交由 Challenge 处理
	if (Lawn::IsIZombieLevel())
	{
		mChallenge->IZombieMouseDownWithZombie(x, y, theClickCount);
		return;
	}

	SeedType aPlantingSeedType = GetSeedTypeInCursor();
	const auto [aGridX, aGridY] = PlantingPixelToGrid(x, y, aPlantingSeedType);

	// 不在场地内的点击：放下卡牌
	if (aGridX < 0 || aGridX >= MAX_GRID_SIZE_X || aGridY < 0 || aGridY > MAX_GRID_SIZE_Y)
	{
		RefreshSeedPacketFromCursor();
		Lawn::PlayFoley(FoleyType::FOLEY_DROP);
		return;
	}

	PlantingReason aReason = CanPlantAt(aGridX, aGridY, aPlantingSeedType);
	if (aReason != PlantingReason::PLANTING_OK)
	{
		// 根据不同的种植原因播放相应的提示字幕
		if (aReason == PlantingReason::PLANTING_ONLY_ON_GRAVES)
		{
			DisplayAdvice(gStr.ADVICE_GRAVEBUSTERS_ON_GRAVES, MessageStyle::MESSAGE_STYLE_HINT_FAST, AdviceType::ADVICE_PLANT_GRAVEBUSTERS_ON_GRAVES);
		}
		else if (aPlantingSeedType == SeedType::SEED_LILYPAD)
		{
			if (aReason == PlantingReason::PLANTING_ONLY_IN_POOL)
			{
				DisplayAdvice(gStr.ADVICE_LILYPAD_ON_WATER, MessageStyle::MESSAGE_STYLE_HINT_FAST, AdviceType::ADVICE_PLANT_LILYPAD_ON_WATER);
			}
		}
		else if (aPlantingSeedType == SeedType::SEED_TANGLEKELP)
		{
			if (aReason == PlantingReason::PLANTING_ONLY_IN_POOL)
			{
				DisplayAdvice(gStr.ADVICE_TANGLEKELP_ON_WATER, MessageStyle::MESSAGE_STYLE_HINT_FAST, AdviceType::ADVICE_PLANT_TANGLEKELP_ON_WATER);
			}
		}
		else if (aPlantingSeedType == SeedType::SEED_SEASHROOM)
		{
			if (aReason == PlantingReason::PLANTING_ONLY_IN_POOL)
			{
				DisplayAdvice(gStr.ADVICE_SEASHROOM_ON_WATER, MessageStyle::MESSAGE_STYLE_HINT_FAST, AdviceType::ADVICE_PLANT_SEASHROOM_ON_WATER);
			}
		}
		else if (aReason == PlantingReason::PLANTING_ONLY_ON_GROUND)
		{
			DisplayAdvice(gStr.ADVICE_POTATO_MINE_ON_LILY, MessageStyle::MESSAGE_STYLE_HINT_FAST, AdviceType::ADVICE_PLANT_POTATOE_MINE_ON_LILY);
		}
		else if (aReason == PlantingReason::PLANTING_NOT_PASSED_LINE)
		{
			DisplayAdvice(gStr.ADVICE_NOT_PASSED_LINE, MessageStyle::MESSAGE_STYLE_HINT_FAST, AdviceType::ADVICE_PLANT_NOT_PASSED_LINE);
		}
		else if (aReason == PlantingReason::PLANTING_NEEDS_UPGRADE)
		{
			// 段表查询（上方 TryGetUpgradeAdvice）：紫卡段外（含僵尸卡）无建议
			const std::string* anAdviceStr = nullptr;
			AdviceType anAdviceType = AdviceType::ADVICE_NONE;
			if (TryGetUpgradeAdvice(aPlantingSeedType, anAdviceStr, anAdviceType))
			{
				DisplayAdvice(*anAdviceStr, MessageStyle::MESSAGE_STYLE_HINT_FAST, anAdviceType);
			}
		}
		else if (aReason == PlantingReason::PLANTING_NOT_ON_ART)
		{
			SexyString aSeedName = Plant::GetNameString(mChallenge->GetArtChallengeSeed(aGridX, aGridY), SeedType::SEED_NONE);
			SexyString aMessage = TodReplaceString(gStr.ADVICE_WRONG_ART_TYPE, UiTextPlaceholder::Seed, aSeedName);
			DisplayAdvice(aMessage, MessageStyle::MESSAGE_STYLE_HINT_FAST, AdviceType::ADVICE_PLANT_WRONG_ART_TYPE);
		}
		else if (aReason == PlantingReason::PLANTING_NEEDS_POT)
		{
			if (Lawn::IsFirstTimeAdventureMode() && mLevel == 41)
			{
				DisplayAdvice(gStr.ADVICE_PLANT_NEED_POT1, MessageStyle::MESSAGE_STYLE_HINT_FAST, AdviceType::ADVICE_PLANT_NEED_POT);
			}
			else
			{
				DisplayAdvice(gStr.ADVICE_PLANT_NEED_POT2, MessageStyle::MESSAGE_STYLE_HINT_FAST, AdviceType::ADVICE_PLANT_NEED_POT);
			}
		}
		else if (aReason == PlantingReason::PLANTING_NOT_ON_GRAVE)
		{
			DisplayAdvice(gStr.ADVICE_PLANT_NOT_ON_GRAVE, MessageStyle::MESSAGE_STYLE_HINT_FAST, AdviceType::ADVICE_PLANT_NOT_ON_GRAVE);
		}
		else if (aReason == PlantingReason::PLANTING_NOT_ON_CRATER)
		{
			if (IsPoolSquare(aGridX, aGridY))
			{
				DisplayAdvice(gStr.ADVICE_CANT_PLANT_THERE, MessageStyle::MESSAGE_STYLE_HINT_FAST, AdviceType::ADVICE_CANT_PLANT_THERE);
			}
			else
			{
				DisplayAdvice(gStr.ADVICE_PLANT_NOT_ON_CRATER, MessageStyle::MESSAGE_STYLE_HINT_FAST, AdviceType::ADVICE_PLANT_NOT_ON_CRATER);
			}
		}
		else if (aReason == PlantingReason::PLANTING_NOT_ON_WATER)
		{
			if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN && Lawn::zenGarden->mGardenType == GardenType::GARDEN_AQUARIUM)
			{
				DisplayAdvice(gStr.ZEN_ONLY_AQUATIC_PLANTS, MessageStyle::MESSAGE_STYLE_HINT_FAST, AdviceType::ADVICE_NONE);
			}
			else if (aPlantingSeedType == SeedType::SEED_POTATOMINE)
			{
				DisplayAdvice(gStr.ADVICE_POTATO_MINE_ON_LILY, MessageStyle::MESSAGE_STYLE_HINT_FAST, AdviceType::ADVICE_PLANT_POTATOE_MINE_ON_LILY);
			}
			else
			{
				DisplayAdvice(gStr.ADVICE_PLANT_NOT_ON_WATER, MessageStyle::MESSAGE_STYLE_HINT_FAST, AdviceType::ADVICE_PLANT_NOT_ON_WATER);
			}
		}
		else if (aReason == PlantingReason::PLANTING_NEEDS_GROUND)
		{
			DisplayAdvice(gStr.ADVICE_PLANTING_NEEDS_GROUND, MessageStyle::MESSAGE_STYLE_HINT_FAST, AdviceType::ADVICE_PLANTING_NEEDS_GROUND);
		}
		else if (aReason == PlantingReason::PLANTING_NEEDS_SLEEPING)
		{
			DisplayAdvice(gStr.ADVICE_PLANTING_NEED_SLEEPING, MessageStyle::MESSAGE_STYLE_HINT_FAST, AdviceType::ADVICE_PLANTING_NEED_SLEEPING);
		}

		// 特定情况下，放下原有手持的植物
		if (mCursorObject->mCursorType == CursorType::CURSOR_TYPE_PLANT_FROM_GLOVE || Lawn::IsWhackAZombieLevel())
		{
			RefreshSeedPacketFromCursor();
			Lawn::PlayFoley(FoleyType::FOLEY_DROP);
		}
		// 不可种植的情况至此结束，直接跳转至返回
		return;
	}

	/* 以下为植物类型可以种植的情况 */
	// 清除种植相关的提示字幕
	ClearAdvice(AdviceType::ADVICE_PLANTING_NEED_SLEEPING);
	ClearAdvice(AdviceType::ADVICE_CANT_PLANT_THERE);
	ClearAdvice(AdviceType::ADVICE_PLANTING_NEEDS_GROUND);
	ClearAdvice(AdviceType::ADVICE_PLANT_NOT_ON_WATER);
	ClearAdvice(AdviceType::ADVICE_PLANT_NOT_ON_CRATER);
	ClearAdvice(AdviceType::ADVICE_PLANT_NOT_ON_GRAVE);
	ClearAdvice(AdviceType::ADVICE_PLANT_NEED_POT);
	ClearAdvice(AdviceType::ADVICE_PLANT_WRONG_ART_TYPE);
	ClearAdvice(AdviceType::ADVICE_PLANT_ONLY_ON_LILYPAD);
	ClearAdvice(AdviceType::ADVICE_PLANT_ONLY_ON_MAGNETSHROOM);
	ClearAdvice(AdviceType::ADVICE_PLANT_ONLY_ON_FUMESHROOM);
	ClearAdvice(AdviceType::ADVICE_PLANT_ONLY_ON_KERNELPULT);
	ClearAdvice(AdviceType::ADVICE_PLANT_ONLY_ON_SUNFLOWER);
	ClearAdvice(AdviceType::ADVICE_PLANT_ONLY_ON_SPIKEWEED);
	ClearAdvice(AdviceType::ADVICE_PLANT_ONLY_ON_MELONPULT);
	ClearAdvice(AdviceType::ADVICE_PLANT_ONLY_ON_REPEATERS);
	ClearAdvice(AdviceType::ADVICE_PLANT_NOT_PASSED_LINE);
	ClearAdvice(AdviceType::ADVICE_PLANT_GRAVEBUSTERS_ON_GRAVES);
	ClearAdvice(AdviceType::ADVICE_PLANT_LILYPAD_ON_WATER);
	ClearAdvice(AdviceType::ADVICE_PLANT_TANGLEKELP_ON_WATER);
	ClearAdvice(AdviceType::ADVICE_PLANT_SEASHROOM_ON_WATER);
	ClearAdvice(AdviceType::ADVICE_PLANT_POTATOE_MINE_ON_LILY);
	ClearAdvice(AdviceType::ADVICE_SURVIVE_FLAGS);

	// 无免费种植、非传送带关卡的卡槽植物，判断阳光是否充足：充足则扣除阳光，不足则退出
	if (!Lawn::easyPlantingCheat && mCursorObject->mCursorType == CursorType::CURSOR_TYPE_PLANT_FROM_BANK && !HasConveyorBeltSeedBank())
	{
		if (!TakeSunMoney(GetCurrentPlantCost(aPlantingSeedType, SeedType::SEED_NONE)))
		{
			return;
		}
	}

	// 升级种植或坚果包扎术等情况时，先将原植物销毁
	bool aIsAwake = false;
	std::int64_t aWakeUpEndTimeNs = 0;
	PlantsOnLawn aPlantOnLawn;
	GetPlantsOnLawn(aGridX, aGridY, &aPlantOnLawn);
	Plant* aNormalPlant = aPlantOnLawn.mNormalPlant;
	Plant* aPumpkinPlant = aPlantOnLawn.mPumpkinPlant;
	if (aNormalPlant && aNormalPlant->IsUpgradableTo(aPlantingSeedType))
	{
		if (aPlantingSeedType == SeedType::SEED_GLOOMSHROOM)
		{
			aIsAwake = !aNormalPlant->mIsAsleep;
			aWakeUpEndTimeNs = aNormalPlant->mWakeUpEndTimeNs;
		}
		aNormalPlant->Die(static_cast<std::int64_t>(mLevelTimeNs), Effects::animations->mVisualTimeNs, static_cast<std::int64_t>(mLevelTimeNs));
		aNormalPlant = nullptr;
	}
	if ((aPlantingSeedType == SeedType::SEED_WALLNUT || aPlantingSeedType == SeedType::SEED_TALLNUT) && aNormalPlant)
	{
		if (aNormalPlant->mSeedType == aPlantingSeedType)
		{
			aNormalPlant->Die(static_cast<std::int64_t>(mLevelTimeNs), Effects::animations->mVisualTimeNs, static_cast<std::int64_t>(mLevelTimeNs));
		}
	}
	if (aPlantingSeedType == SeedType::SEED_PUMPKINSHELL && aPumpkinPlant)
	{
		if (aPumpkinPlant->mSeedType == SeedType::SEED_PUMPKINSHELL)
		{
			aPumpkinPlant->Die(static_cast<std::int64_t>(mLevelTimeNs), Effects::animations->mVisualTimeNs, static_cast<std::int64_t>(mLevelTimeNs));
		}
	}
	if (aPlantingSeedType == SeedType::SEED_COBCANNON)
	{
		Plant* aRightPlant = GetTopPlantAt(aGridX + 1, aGridY, PlantPriority::TOPPLANT_ONLY_NORMAL_POSITION);
		if (aRightPlant)
		{
			aRightPlant->Die(static_cast<std::int64_t>(mLevelTimeNs), Effects::animations->mVisualTimeNs, static_cast<std::int64_t>(mLevelTimeNs));
		}
	}
	if (aPlantingSeedType == SeedType::SEED_CATTAIL)
	{
		if (aPlantOnLawn.mUnderPlant)
		{
			aPlantOnLawn.mUnderPlant->Die(static_cast<std::int64_t>(mLevelTimeNs), Effects::animations->mVisualTimeNs, static_cast<std::int64_t>(mLevelTimeNs));
		}
		if (aNormalPlant)
		{
			aNormalPlant->Die(static_cast<std::int64_t>(mLevelTimeNs), Effects::animations->mVisualTimeNs, static_cast<std::int64_t>(mLevelTimeNs));
		}
	}

	switch (mCursorObject->mCursorType)
	{
	case CursorType::CURSOR_TYPE_PLANT_FROM_BANK: {
	    Plant* aPlant = AddPlant(aGridX, aGridY, mCursorObject->mType, mCursorObject->mImitaterType);
	    if (aIsAwake)
	    {
	        aPlant->SetSleeping(static_cast<std::int64_t>(mLevelTimeNs), static_cast<std::int64_t>(mLevelTimeNs), false);
	    }
	    else
	    {
	        aPlant->mWakeUpEndTimeNs = aWakeUpEndTimeNs;
	    }

	    mSeedBank->mSeedPackets[mCursorObject->mSeedBankIndex].WasPlanted();
	    break;
	}
	case CursorType::CURSOR_TYPE_PLANT_FROM_PICKUP: {
	    AddPlant(aGridX, aGridY, mCursorObject->mType, mCursorObject->mImitaterType);
	    const auto slot = mCursorObject->mPickupID;
        mCursorObject->mPickupID = PICKUPID_NULL;
        FreePickup(slot);
	    break;
	}
	case CursorType::CURSOR_TYPE_PLANT_FROM_GLOVE:
	    Lawn::zenGarden->MovePlant(BoardState::plants.Find(mCursorObject->mGlovePlantID), aGridX, aGridY);
	    break;
	case CursorType::CURSOR_TYPE_PLANT_FROM_WHEEL_BARROW:
	    Lawn::zenGarden->MouseDownWithFullWheelBarrow(x, y);
	    break;
	default:
	    TOD_ASSERT(false);
	    break;
	}
	// 柱子关卡中，一列种植
	// 已知原版 bug（2026-10-04 用户裁决不修，留改版）：紫卡升级列内他行不
	// 生效——升级目标格 CanPlantAt 返回 NEEDS_UPGRADE 被 continue 跳过，且
	// 循环内仅坚果包扎/南瓜壳两支 Die 特例，缺单格路径的 IsUpgradableTo
	// 支（AddPlant 前处理）。1073 原样保留，叠种已另行支持。
	if (Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_COLUMN)
	{
		for (int aRow = 0; aRow < MAX_GRID_SIZE_Y; aRow++)
		{
			if (aRow == aGridY || CanPlantAt(aGridX, aRow, aPlantingSeedType) != PlantingReason::PLANTING_OK)
				continue;

			if (aPlantingSeedType == SeedType::SEED_WALLNUT || aPlantingSeedType == SeedType::SEED_TALLNUT)
			{
				aNormalPlant = GetTopPlantAt(aGridX, aRow, PlantPriority::TOPPLANT_ONLY_NORMAL_POSITION);
				if (aNormalPlant && aNormalPlant->mSeedType == aPlantingSeedType)
				{
					aNormalPlant->Die(static_cast<std::int64_t>(mLevelTimeNs), Effects::animations->mVisualTimeNs, static_cast<std::int64_t>(mLevelTimeNs));
				}
			}
			if (aPlantingSeedType == SeedType::SEED_PUMPKINSHELL)
			{
				aPumpkinPlant = GetTopPlantAt(aGridX, aRow, PlantPriority::TOPPLANT_ONLY_PUMPKIN);
				if (aPumpkinPlant && aPumpkinPlant->mSeedType == SeedType::SEED_PUMPKINSHELL)
				{
					aPumpkinPlant->Die(static_cast<std::int64_t>(mLevelTimeNs), Effects::animations->mVisualTimeNs, static_cast<std::int64_t>(mLevelTimeNs));
				}
			}
			AddPlant(aGridX, aRow, mCursorObject->mType, mCursorObject->mImitaterType);
		}
	}

	// 设置教程状态相关
	// A successful commit is authoritative even when a retained touch selection
	// or a restored save still carries PICK_UP/REFRESH. Do not require the card's
	// visual cooldown callback to have advanced teaching before counting plants.
	if (mTutorialState >= TutorialState::TUTORIAL_LEVEL_1_PICK_UP_PEASHOOTER &&
        mTutorialState <= TutorialState::TUTORIAL_LEVEL_1_REFRESH_PEASHOOTER)
	{
		SetTutorialState(BoardState::plants.Size() >= 2 ? TutorialState::TUTORIAL_LEVEL_1_COMPLETED : TutorialState::TUTORIAL_LEVEL_1_REFRESH_PEASHOOTER);
	}
	else if (mTutorialState >= TutorialState::TUTORIAL_LEVEL_2_PICK_UP_SUNFLOWER &&
             mTutorialState <= TutorialState::TUTORIAL_LEVEL_2_REFRESH_SUNFLOWER)
	{
		int aSunFlowersCount = CountSunFlowers();
		if (aPlantingSeedType == SeedType::SEED_SUNFLOWER && aSunFlowersCount == 2)
		{
			DisplayAdvice(gStr.ADVICE_MORE_SUNFLOWERS, MessageStyle::MESSAGE_STYLE_TUTORIAL_LEVEL2, AdviceType::ADVICE_NONE);
			if (!mSeedBank->mSeedPackets[1].CanPickUp())
			{
				SetTutorialState(TutorialState::TUTORIAL_LEVEL_2_REFRESH_SUNFLOWER);
			}
			else
			{
				SetTutorialState(TutorialState::TUTORIAL_LEVEL_2_PICK_UP_SUNFLOWER);
			}
		}
		else if (aSunFlowersCount >= 3)
		{
			SetTutorialState(TutorialState::TUTORIAL_LEVEL_2_COMPLETED);
		}
		else if (!mSeedBank->mSeedPackets[1].CanPickUp())
		{
			SetTutorialState(TutorialState::TUTORIAL_LEVEL_2_REFRESH_SUNFLOWER);
		}
		else
		{
			SetTutorialState(TutorialState::TUTORIAL_LEVEL_2_PICK_UP_SUNFLOWER);
		}
	}
	else if (mTutorialState == TutorialState::TUTORIAL_MORESUN_PLANT_SUNFLOWER)
	{
		if (CountSunFlowers() >= 3)
		{
			SetTutorialState(TutorialState::TUTORIAL_MORESUN_COMPLETED);
			DisplayAdvice(gStr.ADVICE_PLANT_SUNFLOWER5, MessageStyle::MESSAGE_STYLE_TUTORIAL_LATER, AdviceType::ADVICE_PLANT_SUNFLOWER5);
			mTutorialTimer.Arm(mBoardUiTimeNs, -1);
		}
		else if (!mSeedBank->mSeedPackets[1].CanPickUp())
		{
			SetTutorialState(TutorialState::TUTORIAL_MORESUN_REFRESH_SUNFLOWER);
		}
		else
		{
			SetTutorialState(TutorialState::TUTORIAL_MORESUN_PICK_UP_SUNFLOWER);
		}
	}

	// 保龄球关卡，播放保龄球滚动的音效
	if (Lawn::IsWallnutBowlingLevel())
	{
		Lawn::PlaySample(Sexy::SOUND_BOWLING);
	}

	// 重置鼠标
	ClearCursor();
}

//0x410F70
Plant* Board::ToolHitTest(int theX, int theY)
{
	return PointerQuery(*this, theX, theY).ToolPlant();
}

//0x410FA0
void Board::TutorialArrowShow(int theX, int theY)
{
	TutorialArrowRemove();
	mTutorialParticleID = Effects::AddTodParticle(theX, theY, BoardDrawPlacement::OnScreen(ScreenDrawPass::LawnTop, 1),
        ParticleEffect::PARTICLE_SEED_PACKET_PICK, static_cast<std::int64_t>(mLevelTimeNs), 0, ParticleOwner::Board);
}

//0x411020
void Board::TutorialArrowRemove()
{
	Effects::RemoveParticle(mTutorialParticleID);
}

//0x411060
void Board::MouseDownWithTool(int x, int y, int theClickCount, CursorType theCursorType)
{
	if (theClickCount < 0)
	{
		ClearCursor();
		Lawn::PlayFoley(FoleyType::FOLEY_DROP);
		return;
	}

	if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN)
	{
		Lawn::zenGarden->MouseDownWithTool(x, y, theCursorType);
		return;
	}
	if (Lawn::gameMode == GameMode::GAMEMODE_TREE_OF_WISDOM)
	{
		mChallenge->TreeOfWisdomTool(x, y);
		return;
	}

	Plant* aPlant = ToolHitTest(x, y);
	if (aPlant == nullptr)
	{
		Lawn::PlayFoley(FoleyType::FOLEY_DROP);
	}
	else if (theCursorType == CursorType::CURSOR_TYPE_SHOVEL)
	{
		Lawn::PlayFoley(FoleyType::FOLEY_USE_SHOVEL);
		mPlantsShoveled++;
		const bool wasCattail = aPlant->mSeedType == SeedType::SEED_CATTAIL;
		const int col = aPlant->mPlantCol;
		const int row = aPlant->mRow;
		aPlant->Die(static_cast<std::int64_t>(mLevelTimeNs), Effects::animations->mVisualTimeNs, static_cast<std::int64_t>(mLevelTimeNs));

		if (wasCattail && GetTopPlantAt(col, row, PlantPriority::TOPPLANT_ONLY_PUMPKIN))
		{
			NewPlant(col, row, SeedType::SEED_LILYPAD, SeedType::SEED_NONE);
		}
		if (mTutorialState == TutorialState::TUTORIAL_SHOVEL_DIG || mTutorialState == TutorialState::TUTORIAL_SHOVEL_KEEP_DIGGING)
		{
			SetTutorialState(CountPlantByType(SeedType::SEED_PEASHOOTER) == 0 ? TutorialState::TUTORIAL_SHOVEL_COMPLETED : TutorialState::TUTORIAL_SHOVEL_KEEP_DIGGING);
		}
	}

	ClearCursor();
}

//0x411280
Plant* Board::SpecialPlantHitTest(int x, int y)
{
	const auto hit = [&](Plant* plant) {
		if (plant->IsDead())
			return false;
		const float dx = plant->mX + 40 - x;
		if (plant->mSeedType == SEED_PUMPKINSHELL)
		{
			if (y <= plant->mY + 25)
				return false;
			const float dy = plant->mY + 40 - y;
			const float distanceSq = dx * dx + dy * dy;
			return distanceSq <= 50 * 50 && (distanceSq >= 25 * 25 ||
				!GetTopPlantAt(plant->mPlantCol, plant->mRow, TOPPLANT_ONLY_NORMAL_POSITION));
		}
		const float dy = plant->mY - y;
		return Plant::IsFlying(plant->mSeedType) && dx * dx + dy * dy < 15 * 15;
	};

	unsigned best = PLANT_POOL_CAPACITY;
	const auto mode = Lawn::gameMode;
	if (mode == GAMEMODE_LIMBO_ZEN_GARDEN || mode == GAMEMODE_MINIGAME_BEGHOULED || mode == GAMEMODE_MINIGAME_BEGHOULED_TWIST)
	{
		// Irregular garden positions and moving puzzle pieces need their actual coordinates.
		constexpr auto layers = PlantLayerCells(PLANT_CELL_PUMPKIN) | PlantLayerCells(PLANT_CELL_FLYING);
		for (int row = 0; row < MAX_GRID_SIZE_Y && best; ++row)
			best = FirstMatchingSlot(*this, row, PlantIndex::occupied[row] & layers, best, hit);
		return PlantAtSlot(best);
	}

	// A radius of 50 can reach only the two column centers bracketing x.
	constexpr int cellWidth = 80;
	constexpr int firstCenter = LAWN_XMIN + cellWidth / 2;
	const int left = std::clamp((std::max(0, x) - firstCenter) / cellWidth, 0, MAX_GRID_SIZE_X - 2);
	const int rowHeight = StageHasRoof() || StageHasPool() ? 85 : 100;
	for (int col = left; col <= left + 1; ++col)
	{
		// Coffee reaches 15 px above its anchor, shells 90 px below. Roof heights vary by column.
		const int top = GridToPixelY(col, 0);
		const int lower = std::clamp((std::max(0, y) - top + 15) / rowHeight, 0, MAX_GRID_SIZE_Y - 1);
		for (int row = std::max(0, lower - 1); row <= lower; ++row)
		{
			const auto& cell = PlantIndex::cells[row][col];
			for (const auto layer : {PLANT_CELL_PUMPKIN, PLANT_CELL_FLYING})
			{
				for (auto slot = cell[layer]; slot < best; slot = PlantIndex::next[slot])
				{
					if (hit(&BoardState::plants[slot]))
					{
						best = slot;
						break;
					}
				}
			}
		}
	}
	return PlantAtSlot(best);
}

//0x411470
bool Board::MouseHitTestPlant(int x, int y, HitResult* theHitResult)
{
	if (mCursorObject->mCursorType == CursorType::CURSOR_TYPE_COBCANNON_TARGET || mCursorObject->mCursorType == CursorType::CURSOR_TYPE_HAMMER)
		return false;

	Plant* aPlant;
	aPlant = SpecialPlantHitTest(x, y);
	if (aPlant)
	{
		theHitResult->mObject = aPlant;
		theHitResult->mObjectType = GameObjectType::OBJECT_TYPE_PLANT;
		return true;
	}

	const auto [aGridX, aGridY] = PixelToGrid(x, y);
	if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN)
	{
		aPlant = GetTopPlantAt(aGridX, aGridY, PlantPriority::TOPPLANT_ZEN_TOOL_ORDER);
		if (mCursorObject->mCursorType == CursorType::CURSOR_TYPE_WATERING_CAN && (!aPlant || !Lawn::zenGarden->PlantCanBeWatered(aPlant)))
		{
			const auto [col, row] = PixelToGrid(x - 30, y - 20);
			Plant* aTopPlant = GetTopPlantAt(col, row, PlantPriority::TOPPLANT_ZEN_TOOL_ORDER);
			if (aTopPlant && Lawn::zenGarden->PlantCanBeWatered(aTopPlant))
			{
				aPlant = aTopPlant;
			}
		}
	}
	else
	{
		aPlant = GetTopPlantAt(aGridX, aGridY, PlantPriority::TOPPLANT_DIGGING_ORDER);
		if (aPlant && (aPlant->mSeedType == SeedType::SEED_LILYPAD || aPlant->mSeedType == SeedType::SEED_FLOWERPOT))
		{
			if (GetTopPlantAt(aGridX, aGridY, PlantPriority::TOPPLANT_ONLY_PUMPKIN))
			{
				return false;
			}
		}
	}

	// 植物不存在，或者手持巧克力但植物不需要巧克力时，返回“否”
	if (aPlant == nullptr)
	{
		return false;
	}
	if (mCursorObject->mCursorType == CursorType::CURSOR_TYPE_CHOCOLATE && !Lawn::zenGarden->PlantCanHaveChocolate(aPlant))
	{
		theHitResult->mObject = nullptr;
		theHitResult->mObjectType = GameObjectType::OBJECT_TYPE_NONE;
		return false;
	}

	theHitResult->mObject = aPlant;
	theHitResult->mObjectType = GameObjectType::OBJECT_TYPE_PLANT;
	return true;
}

//0x411730
bool Board::MouseHitTest(int x, int y, HitResult* theHitResult)
{
	RefreshHudLayout();
	if (mBoardFadeOutCounter.mEndNs >= 0 || IsScaryPotterDaveTalking())
	{
		theHitResult->mObject = nullptr;
		theHitResult->mObjectType = GameObjectType::OBJECT_TYPE_NONE;
		return false;
	}

	if (mMenuButton->HitTest(x, y, this) && CanInteractWithBoardButtons())
	{
		theHitResult->mObjectType = GameObjectType::OBJECT_TYPE_MENU_BUTTON;
		return true;
	}
	else if (mStoreButton && mStoreButton->HitTest(x, y, this) && CanInteractWithBoardButtons())
	{
		theHitResult->mObjectType = GameObjectType::OBJECT_TYPE_STORE_BUTTON;
		return true;
	}

	if (mSeedBank->MouseHitTest(x, y, theHitResult))
	{
		if (mCursorObject->mCursorType == CursorType::CURSOR_TYPE_NORMAL ||
			mCursorObject->mCursorType == CursorType::CURSOR_TYPE_COBCANNON_TARGET ||
			mCursorObject->mCursorType == CursorType::CURSOR_TYPE_HAMMER)
			return true;
	}
	if (mShowShovel && GetShovelButtonRect().Contains(x, y) && CanInteractWithBoardButtons())
	{
		theHitResult->mObjectType = GameObjectType::OBJECT_TYPE_SHOVEL;
		return true;
	}

	if (mCursorObject->mCursorType == CursorType::CURSOR_TYPE_NORMAL || mCursorObject->mCursorType == CursorType::CURSOR_TYPE_HAMMER)
	{
		HitResult hit;
		const auto id = TopPickupMatching([&](Pickup& pickup) { return pickup.MouseHitTest(this, x, y, &hit); });
        if (id != PICKUPID_NULL)
		{
			*theHitResult = hit;
            theHitResult->mPickupID = id;
			return true;
		}
	}

	if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN)
	{
		bool canClick = false;
		if (mCursorObject->mCursorType == CursorType::CURSOR_TYPE_CHOCOLATE && !Lawn::zenGarden->IsStinkyHighOnChocolate())
		{
			canClick = true;
		}
		else if (mCursorObject->mCursorType == CursorType::CURSOR_TYPE_NORMAL && Lawn::zenGarden->IsStinkySleeping())
		{
			canClick = true;
		}

		GridItem* aStinky = Lawn::zenGarden->GetStinky();
		if (canClick && aStinky)
		{
			Rect aStinkyRect(aStinky->mPosX - 6, aStinky->mPosY - 10, 84, 90);
			if (aStinkyRect.Contains(x, y))
			{
				theHitResult->mObjectType = GameObjectType::OBJECT_TYPE_STINKY;
				return true;
			}
		}
	}
	if (Lawn::gameMode == GameMode::GAMEMODE_TREE_OF_WISDOM)
	{
		if (mCursorObject->mCursorType == CursorType::CURSOR_TYPE_TREE_FOOD && mChallenge->TreeOfWisdomHitTest(x, y, theHitResult))
		{
			return true;
		}
	}
	if ((Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN || Lawn::gameMode == GameMode::GAMEMODE_TREE_OF_WISDOM) && CanInteractWithBoardButtons())
	{
		const auto tool = ZenToolAt(x, y);
		if (tool != OBJECT_TYPE_NONE)
		{
			theHitResult->mObjectType = tool;
			return true;
		}
	}

	if (MouseHitTestPlant(x, y, theHitResult))
		return true;

	if (Lawn::IsScaryPotterLevel() &&
		mCursorObject->mCursorType == CursorType::CURSOR_TYPE_NORMAL &&
		mChallenge->mChallengeState != ChallengeState::STATECHALLENGE_SCARY_POTTER_MALLETING &&
		Lawn::gameScene == GameScenes::SCENE_PLAYING &&
		App::GetDialog(Dialogs::DIALOG_GAME_OVER) == nullptr &&
		App::GetDialog(Dialogs::DIALOG_CONTINUE) == nullptr)
	{
		const auto [col, row] = PixelToGrid(x, y);
		GridItem* aScaryPot = GetGridItemAt(GridItemType::GRIDITEM_SCARY_POT, col, row);
		if (aScaryPot)
		{
			theHitResult->mObject = aScaryPot;
			theHitResult->mObjectType = GameObjectType::OBJECT_TYPE_SCARY_POT;
			return true;
		}
	}

	if (Lawn::IsSlotMachineLevel())
	{
		Rect aSlotMachineHandleRect = mChallenge->SlotMachineGetHandleRect();
		if (aSlotMachineHandleRect.Contains(x, y) && mChallenge->mChallengeState == ChallengeState::STATECHALLENGE_NORMAL && !HasLevelAwardDropped())
		{
			theHitResult->mObjectType = GameObjectType::OBJECT_TYPE_SLOT_MACHINE_HANDLE;
			return true;
		}
	}

	theHitResult->mObject = nullptr;
	theHitResult->mObjectType = GameObjectType::OBJECT_TYPE_NONE;
	return false;
}

//0x411C10
void Board::PickUpTool(GameObjectType theObjectType)
{
	if (mPaused || (Lawn::gameScene != GameScenes::SCENE_PLAYING && !mCutScene->IsInShovelTutorial()))
		return;

	switch (theObjectType)
	{
	case GameObjectType::OBJECT_TYPE_SHOVEL: {
	    if (this->mTutorialState == TutorialState::TUTORIAL_SHOVEL_PICKUP)
	    {
	        this->SetTutorialState(TutorialState::TUTORIAL_SHOVEL_DIG);
	    }
	    this->mCursorObject->mCursorType = CursorType::CURSOR_TYPE_SHOVEL;
	    Lawn::PlayFoley(FoleyType::FOLEY_SHOVEL);
	    break;
	}
	case GameObjectType::OBJECT_TYPE_WATERING_CAN: {
	    if (this->mTutorialState == TutorialState::TUTORIAL_ZEN_GARDEN_PICKUP_WATER)
	    {
	        this->mTutorialState = TutorialState::TUTORIAL_ZEN_GARDEN_WATER_PLANT;
	        this->DisplayAdvice(gStr.ADVICE_ZEN_GARDEN_WATER_PLANT, MessageStyle::MESSAGE_STYLE_ZEN_GARDEN_LONG,
	                            AdviceType::ADVICE_NONE);
	        this->TutorialArrowRemove();
	    }
	    this->mCursorObject->mCursorType = CursorType::CURSOR_TYPE_WATERING_CAN;
	    Lawn::PlayFoley(FoleyType::FOLEY_DROP);
	    break;
	}
	case GameObjectType::OBJECT_TYPE_FERTILIZER: {
	    if (Lawn::playerInfo->mPurchases[(int)StoreItem::STORE_ITEM_FERTILIZER] > PURCHASE_COUNT_OFFSET)
	    {
	        this->mCursorObject->mCursorType = CursorType::CURSOR_TYPE_FERTILIZER;
	        Lawn::PlayFoley(FoleyType::FOLEY_DROP);
	    }
	    else
	    {
	        Lawn::PlaySample(Sexy::SOUND_BUZZER);
	    }
	    break;
	}
	case GameObjectType::OBJECT_TYPE_BUG_SPRAY: {
	    if (Lawn::playerInfo->mPurchases[(int)StoreItem::STORE_ITEM_BUG_SPRAY] > PURCHASE_COUNT_OFFSET)
	    {
	        this->mCursorObject->mCursorType = CursorType::CURSOR_TYPE_BUG_SPRAY;
	        Lawn::PlayFoley(FoleyType::FOLEY_DROP);
	    }
	    else
	    {
	        Lawn::PlaySample(Sexy::SOUND_BUZZER);
	    }
	    break;
	}
	case GameObjectType::OBJECT_TYPE_PHONOGRAPH: {
	    this->mCursorObject->mCursorType = CursorType::CURSOR_TYPE_PHONOGRAPH;
	    Lawn::PlayFoley(FoleyType::FOLEY_DROP);
	    break;
	}
	case GameObjectType::OBJECT_TYPE_CHOCOLATE: {
	    if (Lawn::playerInfo->mPurchases[(int)StoreItem::STORE_ITEM_CHOCOLATE] > PURCHASE_COUNT_OFFSET)
	    {
	        this->mCursorObject->mCursorType = CursorType::CURSOR_TYPE_CHOCOLATE;
	        Lawn::PlayFoley(FoleyType::FOLEY_DROP);
	    }
	    else
	    {
	        Lawn::PlaySample(Sexy::SOUND_BUZZER);
	    }
	    break;
	}
	case GameObjectType::OBJECT_TYPE_GLOVE: {
	    this->mCursorObject->mCursorType = CursorType::CURSOR_TYPE_GLOVE;
	    Lawn::PlayFoley(FoleyType::FOLEY_DROP);
	    break;
	}
	case GameObjectType::OBJECT_TYPE_MONEY_SIGN: {
	    this->mCursorObject->mCursorType = CursorType::CURSOR_TYPE_MONEY_SIGN;
	    Lawn::PlayFoley(FoleyType::FOLEY_DROP);
	    break;
	}
	case GameObjectType::OBJECT_TYPE_WHEELBARROW: {
	    this->mCursorObject->mCursorType = CursorType::CURSOR_TYPE_WHEEELBARROW;
	    Lawn::PlayFoley(FoleyType::FOLEY_DROP);
	    break;
	}
	case GameObjectType::OBJECT_TYPE_TREE_FOOD: {
	    if (this->mChallenge->TreeOfWisdomCanFeed())
	    {
	        if (Lawn::playerInfo->mPurchases[(int)StoreItem::STORE_ITEM_TREE_FOOD] > PURCHASE_COUNT_OFFSET)
	        {
	            this->mCursorObject->mCursorType = CursorType::CURSOR_TYPE_TREE_FOOD;
	            Lawn::PlayFoley(FoleyType::FOLEY_DROP);
	        }
	        else
	        {
	            Lawn::PlaySample(Sexy::SOUND_BUZZER);
	        }
	    }
	    break;
	}
	default:
	    TOD_ASSERT(false);
	    break;
	}

	mCursorObject->mType = SeedType::SEED_NONE;
}

//0x411F20
void Board::MouseDown(int x, int y, int theClickCount)
{
	PrepareMouseSelection();
	RefreshHudLayout();
	// Move and click may arrive between updates; feeding tools use highlights.
	PointerQuery query(*this, x, y);
	UpdatePointerHighlights(query);
	Widget::MouseDown(x, y, theClickCount);
	mIgnoreMouseUp = !CanInteractWithBoardButtons();
	if (mTimeStopEnd.Pending(mBoardUiTimeNs))
		return;

	HitResult& aHitResult = query.Get();
	if (mChallenge->MouseDown(x, y, theClickCount, &aHitResult))
		return;

	if (mMenuButton->HitTest(x, y, this) && CanInteractWithBoardButtons() && theClickCount > 0)
	{
		Lawn::PlaySample(Sexy::SOUND_GRAVEBUTTON);
	}
	else if (mStoreButton && mStoreButton->HitTest(x, y, this) && CanInteractWithBoardButtons() && theClickCount > 0)
	{
		if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN || Lawn::gameMode == GameMode::GAMEMODE_TREE_OF_WISDOM)
		{
			Lawn::PlaySample(Sexy::SOUND_TAP);
		}
		else if (Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_LAST_STAND)
		{
			Lawn::PlaySample(Sexy::SOUND_GRAVEBUTTON);
		}
	}

	if (Lawn::gameScene == GameScenes::SCENE_LEVEL_INTRO && UI::seedChooserScreen)
	{
		UI::seedChooserScreen->CancelLawnView();
	}
	if (Lawn::gameScene == GameScenes::SCENE_ZOMBIES_WON)
	{
		mCutScene->ZombieWonClick();
		return;
	}
	if (Lawn::gameScene == GameScenes::SCENE_LEVEL_INTRO)
	{
		mCutScene->MouseDown(x, y);
	}

	if (Cheats::todCheatKeys && !Lawn::IsScaryPotterLevel() && mNextSurvivalStageCounter.Pending(mEndSequenceTimeNs))
	{
		mNextSurvivalStageCounter.Arm(mEndSequenceTimeNs, 2);
		for (int i = 0; i < MAX_GRID_SIZE_Y; i++)
		{
			if (mIceTimer[i].Remaining(mFieldTimeNs) > Sexy::TicksToNs(2))
			{
				mIceTimer[i].Arm(mFieldTimeNs, 2);
			}
		}
	}

	CursorType aCursor = mCursorObject->mCursorType;
	if (aHitResult.mObjectType == GameObjectType::OBJECT_TYPE_NONE)
	{
		if (aCursor == CURSOR_TYPE_COBCANNON_TARGET)
		{
			MouseDownCobcannonFire(x, y, theClickCount);
			UpdateCursor();
			return;
		}
	}
	else if (aHitResult.mObjectType == GameObjectType::OBJECT_TYPE_PICKUP && theClickCount >= 0)
	{
		Pickup* aPickup = (Pickup*)aHitResult.mObject;
		aPickup->MouseDown(this, x, y, theClickCount, aHitResult.mPickupID);
		UpdateCursor();
		return;
	}

	if (aCursor == CursorType::CURSOR_TYPE_SHOVEL ||
		aCursor == CursorType::CURSOR_TYPE_WATERING_CAN ||
		aCursor == CursorType::CURSOR_TYPE_FERTILIZER ||
		aCursor == CursorType::CURSOR_TYPE_BUG_SPRAY ||
		aCursor == CursorType::CURSOR_TYPE_PHONOGRAPH ||
		aCursor == CursorType::CURSOR_TYPE_CHOCOLATE ||
		aCursor == CursorType::CURSOR_TYPE_GLOVE ||
		aCursor == CursorType::CURSOR_TYPE_MONEY_SIGN ||
		aCursor == CursorType::CURSOR_TYPE_WHEEELBARROW ||
		aCursor == CursorType::CURSOR_TYPE_TREE_FOOD)
	{
		MouseDownWithTool(x, y, theClickCount, aCursor);
	}
	else if (IsPlantInCursor())
	{
		MouseDownWithPlant(x, y, theClickCount);
	}
	else if (aHitResult.mObjectType == GameObjectType::OBJECT_TYPE_SEEDPACKET)
	{
		if (!mPaused)
		{
			((SeedPacket*)aHitResult.mObject)->MouseDown(x, y, theClickCount);
		}
	}
	else if (aHitResult.mObjectType == GameObjectType::OBJECT_TYPE_NEXT_GARDEN)
	{
		if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN)
		{
			Lawn::zenGarden->GotoNextGarden();
		}
		else if (Lawn::gameMode == GameMode::GAMEMODE_TREE_OF_WISDOM)
		{
			mChallenge->TreeOfWisdomNextGarden();
		}
		Lawn::PlaySample(Sexy::SOUND_TAP);
	}
	else if (aHitResult.mObjectType == GameObjectType::OBJECT_TYPE_SHOVEL ||
		aHitResult.mObjectType == GameObjectType::OBJECT_TYPE_WATERING_CAN ||
		aHitResult.mObjectType == GameObjectType::OBJECT_TYPE_FERTILIZER ||
		aHitResult.mObjectType == GameObjectType::OBJECT_TYPE_BUG_SPRAY ||
		aHitResult.mObjectType == GameObjectType::OBJECT_TYPE_PHONOGRAPH ||
		aHitResult.mObjectType == GameObjectType::OBJECT_TYPE_CHOCOLATE ||
		aHitResult.mObjectType == GameObjectType::OBJECT_TYPE_GLOVE ||
		aHitResult.mObjectType == GameObjectType::OBJECT_TYPE_MONEY_SIGN ||
		aHitResult.mObjectType == GameObjectType::OBJECT_TYPE_WHEELBARROW ||
		aHitResult.mObjectType == GameObjectType::OBJECT_TYPE_TREE_FOOD)
	{
		PickUpTool(aHitResult.mObjectType);
	}
	else if (aHitResult.mObjectType == GameObjectType::OBJECT_TYPE_PLANT)
	{
		((Plant*)aHitResult.mObject)->MouseDown(x, y, theClickCount);
	}

	UpdateCursor();
}

namespace
{
// 教程态回退表（B 形态）：mTutorialState 直下标（0..16）；哨兵 kTutorialReturnNone = 无转换 = 原链落空。
// mNextReady/mNextNotReady = 卡槽 1 CanPickUp() 真/假时的目标态（无条件转换两栏相同）。
constexpr TutorialState kTutorialReturnNone = (TutorialState)-1;
struct TutorialReturnRow
{
	TutorialState mNextReady;
	TutorialState mNextNotReady;
};
constexpr TutorialReturnRow kTutorialReturn[TutorialState::TUTORIAL_SHOVEL_DIG + 1] = {
	/* [0]  TUTORIAL_OFF                                                       */ { kTutorialReturnNone, kTutorialReturnNone },
	/* [1]  TUTORIAL_LEVEL_1_PICK_UP_PEASHOOTER                                */ { kTutorialReturnNone, kTutorialReturnNone },
	/* [2]  TUTORIAL_LEVEL_1_PLANT_PEASHOOTER（无条件回退）                     */ { TutorialState::TUTORIAL_LEVEL_1_PICK_UP_PEASHOOTER, TutorialState::TUTORIAL_LEVEL_1_PICK_UP_PEASHOOTER },
	/* [3]  TUTORIAL_LEVEL_1_REFRESH_PEASHOOTER                                */ { kTutorialReturnNone, kTutorialReturnNone },
	/* [4]  TUTORIAL_LEVEL_1_COMPLETED                                         */ { kTutorialReturnNone, kTutorialReturnNone },
	/* [5]  TUTORIAL_LEVEL_2_PICK_UP_SUNFLOWER                                 */ { kTutorialReturnNone, kTutorialReturnNone },
	/* [6]  TUTORIAL_LEVEL_2_PLANT_SUNFLOWER                                   */ { TutorialState::TUTORIAL_LEVEL_2_PICK_UP_SUNFLOWER, TutorialState::TUTORIAL_LEVEL_2_REFRESH_SUNFLOWER },
	/* [7]  TUTORIAL_LEVEL_2_REFRESH_SUNFLOWER                                 */ { TutorialState::TUTORIAL_LEVEL_2_PICK_UP_SUNFLOWER, TutorialState::TUTORIAL_LEVEL_2_REFRESH_SUNFLOWER },
	/* [8]  TUTORIAL_LEVEL_2_COMPLETED                                         */ { kTutorialReturnNone, kTutorialReturnNone },
	/* [9]  TUTORIAL_MORESUN_PICK_UP_SUNFLOWER                                 */ { kTutorialReturnNone, kTutorialReturnNone },
	/* [10] TUTORIAL_MORESUN_PLANT_SUNFLOWER                                   */ { TutorialState::TUTORIAL_MORESUN_PICK_UP_SUNFLOWER, TutorialState::TUTORIAL_MORESUN_REFRESH_SUNFLOWER },
	/* [11] TUTORIAL_MORESUN_REFRESH_SUNFLOWER                                 */ { TutorialState::TUTORIAL_MORESUN_PICK_UP_SUNFLOWER, TutorialState::TUTORIAL_MORESUN_REFRESH_SUNFLOWER },
	/* [12] TUTORIAL_MORESUN_COMPLETED                                         */ { kTutorialReturnNone, kTutorialReturnNone },
	/* [13] TUTORIAL_SLOT_MACHINE_PULL                                         */ { kTutorialReturnNone, kTutorialReturnNone },
	/* [14] TUTORIAL_SLOT_MACHINE_COMPLETED                                    */ { kTutorialReturnNone, kTutorialReturnNone },
	/* [15] TUTORIAL_SHOVEL_PICKUP                                             */ { kTutorialReturnNone, kTutorialReturnNone },
	/* [16] TUTORIAL_SHOVEL_DIG（无条件回退）                                   */ { TutorialState::TUTORIAL_SHOVEL_PICKUP, TutorialState::TUTORIAL_SHOVEL_PICKUP },
};
static_assert(sizeof(kTutorialReturn) / sizeof(kTutorialReturn[0]) == TutorialState::TUTORIAL_SHOVEL_DIG + 1,
	"教程回退表槽位须锚定 TUTORIAL_SHOVEL_DIG");
}  // namespace

//0x412330
void Board::ClearCursor()
{
	if (mAdvice->mEndTimeNs != 0)
	{
		if (mHelpIndex == AdviceType::ADVICE_PLANT_GRAVEBUSTERS_ON_GRAVES ||
			mHelpIndex == AdviceType::ADVICE_PLANT_LILYPAD_ON_WATER ||
			mHelpIndex == AdviceType::ADVICE_PLANT_TANGLEKELP_ON_WATER ||
			mHelpIndex == AdviceType::ADVICE_PLANT_SEASHROOM_ON_WATER ||
			mHelpIndex == AdviceType::ADVICE_PLANT_POTATOE_MINE_ON_LILY ||
			mHelpIndex == AdviceType::ADVICE_PLANT_WRONG_ART_TYPE ||
			mHelpIndex == AdviceType::ADVICE_PLANT_NEED_POT ||
			mHelpIndex == AdviceType::ADVICE_PLANT_NOT_PASSED_LINE ||
			mHelpIndex == AdviceType::ADVICE_PLANT_ONLY_ON_REPEATERS ||
			mHelpIndex == AdviceType::ADVICE_PLANT_ONLY_ON_MELONPULT ||
			mHelpIndex == AdviceType::ADVICE_PLANT_ONLY_ON_SUNFLOWER ||
			mHelpIndex == AdviceType::ADVICE_PLANT_ONLY_ON_SPIKEWEED ||
			mHelpIndex == AdviceType::ADVICE_PLANT_ONLY_ON_KERNELPULT)
		{
			ClearAdvice(mHelpIndex);
		}
	}

	mCursorObject->mType = SeedType::SEED_NONE;
	mCursorObject->mCursorType = CursorType::CURSOR_TYPE_NORMAL;
	mCursorObject->mSeedBankIndex = -1;
	mCursorObject->mPickupID = PickupID::PICKUPID_NULL;
	mCursorObject->mDuplicatorPlantID = PlantID::PLANTID_NULL;
	mCursorObject->mCobCannonPlantID = PlantID::PLANTID_NULL;
	mCursorObject->mGlovePlantID = PlantID::PLANTID_NULL;
	App::SetCursor(CURSOR_POINTER);
	mChallenge->ClearCursor();

	// 教程态回退（B 形态 -> 常量表 上方 kTutorialReturn，mTutorialState 直下标；
	// 哨兵 = 无转换 = 原链落空；两栏相同的无条件转换不评估 CanPickUp）
	if ((unsigned)mTutorialState < sizeof(kTutorialReturn) / sizeof(kTutorialReturn[0]))
	{
		const TutorialReturnRow& aReturn = kTutorialReturn[mTutorialState];
		if (aReturn.mNextReady != kTutorialReturnNone)
		{
			SetTutorialState(aReturn.mNextReady == aReturn.mNextNotReady || mSeedBank->mSeedPackets[1].CanPickUp()
				? aReturn.mNextReady
				: aReturn.mNextNotReady);
		}
	}
}

//0x412490
bool Board::CanInteractWithBoardButtons()
{
	if (mBoardFadeOutCounter.mEndNs >= 0)
		return false;

	if (mPaused || App::GetDialogCount() > 0)
		return false;

	if (mCursorObject->mCursorType != CursorType::CURSOR_TYPE_NORMAL &&
		mCursorObject->mCursorType != CursorType::CURSOR_TYPE_HAMMER &&
		mCursorObject->mCursorType != CursorType::CURSOR_TYPE_COBCANNON_TARGET)
		return false;

	if (mChallenge->mChallengeState == ChallengeState::STATECHALLENGE_ZEN_FADING)
		return false;

	return CrazyDave::state == CrazyDaveState::CRAZY_DAVE_OFF;
}

namespace
{
enum class StoreButtonAction
{
	None,
	OpenZenStore,   // 禅境花园：清提示并开商店
	OpenTreeStore,  // 智慧树：开商店
	StartLastStand, // 坚不可摧：进入激战并隐藏按钮
};
constexpr StoreButtonAction kStoreButtonAction[GameMode::NUM_GAME_MODES] = {
	/* [ 0] GAMEMODE_ADVENTURE  (v1 0) */ StoreButtonAction::None,
	/* [ 1] GAMEMODE_MINIGAME_BEGHOULED  (v1 20) */ StoreButtonAction::None,
	/* [ 2] GAMEMODE_MINIGAME_BEGHOULED_TWIST  (v1 24) */ StoreButtonAction::None,
	/* [ 3] GAMEMODE_MINIGAME_BOBSLED_BONANZA  (v1 28) */ StoreButtonAction::None,
	/* [ 4] GAMEMODE_MINIGAME_COLUMN  (v1 27) */ StoreButtonAction::None,
	/* [ 5] GAMEMODE_MINIGAME_FINAL_BOSS  (v1 35) */ StoreButtonAction::None,
	/* [ 6] GAMEMODE_MINIGAME_INVISIGHOUL  (v1 21) */ StoreButtonAction::None,
	/* [ 7] GAMEMODE_MINIGAME_LAST_STAND  (v1 31) */ StoreButtonAction::StartLastStand,
	/* [ 8] GAMEMODE_MINIGAME_LITTLE_TROUBLE  (v1 25) */ StoreButtonAction::None,
	/* [ 9] GAMEMODE_MINIGAME_POGO_PARTY  (v1 34) */ StoreButtonAction::None,
	/* [10] GAMEMODE_MINIGAME_PORTAL_COMBAT  (v1 26) */ StoreButtonAction::None,
	/* [11] GAMEMODE_MINIGAME_RAINING_SEEDS  (v1 19) */ StoreButtonAction::None,
	/* [12] GAMEMODE_MINIGAME_SEEING_STARS  (v1 22) */ StoreButtonAction::None,
	/* [13] GAMEMODE_MINIGAME_SLOT_MACHINE  (v1 18) */ StoreButtonAction::None,
	/* [14] GAMEMODE_MINIGAME_SPEED  (v1 29) */ StoreButtonAction::None,
	/* [15] GAMEMODE_MINIGAME_WALLNUT_BOWLING  (v1 17) */ StoreButtonAction::None,
	/* [16] GAMEMODE_MINIGAME_WALLNUT_BOWLING_2  (v1 33) */ StoreButtonAction::None,
	/* [17] GAMEMODE_MINIGAME_WAR_AND_PEAS  (v1 16) */ StoreButtonAction::None,
	/* [18] GAMEMODE_MINIGAME_WAR_AND_PEAS_2  (v1 32) */ StoreButtonAction::None,
	/* [19] GAMEMODE_MINIGAME_WHACK_A_ZOMBIE  (v1 30) */ StoreButtonAction::None,
	/* [20] GAMEMODE_MINIGAME_ZOMBIQUARIUM  (v1 23) */ StoreButtonAction::None,
	/* [21] GAMEMODE_LIMBO_AIR_RAID  (v1 41) */ StoreButtonAction::None,
	/* [22] GAMEMODE_LIMBO_ART_CHALLENGE_SUNFLOWER  (v1 40) */ StoreButtonAction::None,
	/* [23] GAMEMODE_LIMBO_ART_CHALLENGE_WALLNUT  (v1 36) */ StoreButtonAction::None,
	/* [24] GAMEMODE_LIMBO_BIG_TIME  (v1 39) */ StoreButtonAction::None,
	/* [25] GAMEMODE_LIMBO_BUNGEE_BLITZ  (v1 48) */ StoreButtonAction::None,
	/* [26] GAMEMODE_LIMBO_GRAVE_DANGER  (v1 45) */ StoreButtonAction::None,
	/* [27] GAMEMODE_LIMBO_HIGH_GRAVITY  (v1 44) */ StoreButtonAction::None,
	/* [28] GAMEMODE_LIMBO_ICE  (v1 42) */ StoreButtonAction::None,
	/* [29] GAMEMODE_LIMBO_RESODDED  (v1 38) */ StoreButtonAction::None,
	/* [30] GAMEMODE_LIMBO_SHOVEL  (v1 46) */ StoreButtonAction::None,
	/* [31] GAMEMODE_LIMBO_SQUIRREL  (v1 49) */ StoreButtonAction::None,
	/* [32] GAMEMODE_LIMBO_STORMY_NIGHT  (v1 47) */ StoreButtonAction::None,
	/* [33] GAMEMODE_LIMBO_SUNNY_DAY  (v1 37) */ StoreButtonAction::None,
	/* [34] GAMEMODE_LIMBO_ZEN_GARDEN  (v1 43) */ StoreButtonAction::OpenZenStore,
	/* [35] GAMEMODE_INTRO  (v1 71) */ StoreButtonAction::None,
	/* [36] GAMEMODE_PUZZLE_I_ZOMBIE_1  (v1 61) */ StoreButtonAction::None,
	/* [37] GAMEMODE_PUZZLE_I_ZOMBIE_2  (v1 62) */ StoreButtonAction::None,
	/* [38] GAMEMODE_PUZZLE_I_ZOMBIE_3  (v1 63) */ StoreButtonAction::None,
	/* [39] GAMEMODE_PUZZLE_I_ZOMBIE_4  (v1 64) */ StoreButtonAction::None,
	/* [40] GAMEMODE_PUZZLE_I_ZOMBIE_5  (v1 65) */ StoreButtonAction::None,
	/* [41] GAMEMODE_PUZZLE_I_ZOMBIE_6  (v1 66) */ StoreButtonAction::None,
	/* [42] GAMEMODE_PUZZLE_I_ZOMBIE_7  (v1 67) */ StoreButtonAction::None,
	/* [43] GAMEMODE_PUZZLE_I_ZOMBIE_8  (v1 68) */ StoreButtonAction::None,
	/* [44] GAMEMODE_PUZZLE_I_ZOMBIE_9  (v1 69) */ StoreButtonAction::None,
	/* [45] GAMEMODE_PUZZLE_I_ZOMBIE_ENDLESS  (v1 70) */ StoreButtonAction::None,
	/* [46] GAMEMODE_SCARY_POTTER_1  (v1 51) */ StoreButtonAction::None,
	/* [47] GAMEMODE_SCARY_POTTER_2  (v1 52) */ StoreButtonAction::None,
	/* [48] GAMEMODE_SCARY_POTTER_3  (v1 53) */ StoreButtonAction::None,
	/* [49] GAMEMODE_SCARY_POTTER_4  (v1 54) */ StoreButtonAction::None,
	/* [50] GAMEMODE_SCARY_POTTER_5  (v1 55) */ StoreButtonAction::None,
	/* [51] GAMEMODE_SCARY_POTTER_6  (v1 56) */ StoreButtonAction::None,
	/* [52] GAMEMODE_SCARY_POTTER_7  (v1 57) */ StoreButtonAction::None,
	/* [53] GAMEMODE_SCARY_POTTER_8  (v1 58) */ StoreButtonAction::None,
	/* [54] GAMEMODE_SCARY_POTTER_9  (v1 59) */ StoreButtonAction::None,
	/* [55] GAMEMODE_SCARY_POTTER_ENDLESS  (v1 60) */ StoreButtonAction::None,
	/* [56] GAMEMODE_SURVIVAL_ENDLESS_STAGE_1  (v1 11) */ StoreButtonAction::None,
	/* [57] GAMEMODE_SURVIVAL_ENDLESS_STAGE_2  (v1 12) */ StoreButtonAction::None,
	/* [58] GAMEMODE_SURVIVAL_ENDLESS_STAGE_3  (v1 13) */ StoreButtonAction::None,
	/* [59] GAMEMODE_SURVIVAL_ENDLESS_STAGE_4  (v1 14) */ StoreButtonAction::None,
	/* [60] GAMEMODE_SURVIVAL_ENDLESS_STAGE_5  (v1 15) */ StoreButtonAction::None,
	/* [61] GAMEMODE_SURVIVAL_HARD_STAGE_1  (v1 6) */ StoreButtonAction::None,
	/* [62] GAMEMODE_SURVIVAL_HARD_STAGE_2  (v1 7) */ StoreButtonAction::None,
	/* [63] GAMEMODE_SURVIVAL_HARD_STAGE_3  (v1 8) */ StoreButtonAction::None,
	/* [64] GAMEMODE_SURVIVAL_HARD_STAGE_4  (v1 9) */ StoreButtonAction::None,
	/* [65] GAMEMODE_SURVIVAL_HARD_STAGE_5  (v1 10) */ StoreButtonAction::None,
	/* [66] GAMEMODE_SURVIVAL_NORMAL_STAGE_1  (v1 1) */ StoreButtonAction::None,
	/* [67] GAMEMODE_SURVIVAL_NORMAL_STAGE_2  (v1 2) */ StoreButtonAction::None,
	/* [68] GAMEMODE_SURVIVAL_NORMAL_STAGE_3  (v1 3) */ StoreButtonAction::None,
	/* [69] GAMEMODE_SURVIVAL_NORMAL_STAGE_4  (v1 4) */ StoreButtonAction::None,
	/* [70] GAMEMODE_SURVIVAL_NORMAL_STAGE_5  (v1 5) */ StoreButtonAction::None,
	/* [71] GAMEMODE_TREE_OF_WISDOM  (v1 50) */ StoreButtonAction::OpenTreeStore,
	/* [72] GAMEMODE_CUSTOM_LEVEL（哨兵；策略层覆写）*/ StoreButtonAction::None,
};
static_assert(sizeof(kStoreButtonAction) / sizeof(kStoreButtonAction[0]) == (int)GameMode::NUM_GAME_MODES,
	"商店按钮动作表槽位须与 GameMode 枚举尾同步");
// 关键槽锚（2026-10-04 B 树实机抓获禅园商店按钮无响应：曾把禅园排进 [23]=
// 水族箱槽——真实枚举值 43；GameSelector ButtonDepress 槽位错位同款事故，
// 当时立的"关键槽锚"规矩在此表漏执行）
static_assert(kStoreButtonAction[(int)GameMode::GAMEMODE_ADVENTURE] == StoreButtonAction::None &&
	kStoreButtonAction[(int)GameMode::GAMEMODE_LIMBO_ZEN_GARDEN] == StoreButtonAction::OpenZenStore &&
	kStoreButtonAction[(int)GameMode::GAMEMODE_MINIGAME_LAST_STAND] == StoreButtonAction::StartLastStand &&
	kStoreButtonAction[(int)GameMode::GAMEMODE_TREE_OF_WISDOM] == StoreButtonAction::OpenTreeStore &&
	kStoreButtonAction[(int)GameMode::GAMEMODE_MINIGAME_ZOMBIQUARIUM] == StoreButtonAction::None,
	"kStoreButtonAction 关键槽位错位");
}  // namespace

//0x412540
void Board::MouseUp(int x, int y, int theClickCount)
{
	RefreshHudLayout();
	Widget::MouseUp(x, y, theClickCount);
	if (mIgnoreMouseUp)
	{
		mIgnoreMouseUp = false;
		return;
	}

	if (Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_BEGHOULED && mChallenge->MouseUp(x, y) && theClickCount > 0)
		return;

	if (CanInteractWithBoardButtons() && theClickCount > 0)
	{
		if (mMenuButton->HitTest(x, y, this) && !App::GetDialog(Dialogs::DIALOG_GAME_OVER) && !App::GetDialog(Dialogs::DIALOG_LEVEL_COMPLETE))
		{
			mMenuButton->mIsOver = false;
			mMenuButton->mIsDown = false;
			UpdateCursor();
			ClearCursor();
			if (mTutorialState == TutorialState::TUTORIAL_ZEN_GARDEN_COMPLETED)
			{
				Lawn::FinishZenGardenToturial();
			}
			else if (Lawn::gameMode != GAMEMODE_LIMBO_ZEN_GARDEN && Lawn::gameMode != GAMEMODE_TREE_OF_WISDOM)
			{
				Lawn::PlaySample(Sexy::SOUND_PAUSE);
				UI::DoNewOptions(false);
			}
			else
			{
				Lawn::boardResult = BoardResult::BOARDRESULT_QUIT;
				UI::DoBackToMain();
			}
		}
		else if(mStoreButton && mStoreButton->HitTest(x, y, this))
		{
			// B 形态 -> 动作枚举表（上方 kStoreButtonAction，GameMode 直下标）；
			// 异构动作体保留 switch；原 UPSELL 死分支（else if (false)）随表移除（见上表注）
			switch (kStoreButtonAction[(int)Lawn::gameMode])
			{
			case StoreButtonAction::OpenZenStore:
				ClearAdviceImmediately();
				Lawn::zenGarden->OpenStore();
				break;
			case StoreButtonAction::OpenTreeStore:
				mChallenge->TreeOfWisdomOpenStore();
				break;
			case StoreButtonAction::StartLastStand:
				mChallenge->mChallengeState = ChallengeState::STATECHALLENGE_LAST_STAND_ONSLAUGHT;
				mStoreButton->mBtnNoDraw = true;
				mStoreButton->mDisabled = true;
				mNextZombieWaveTimeNs = static_cast<long long>(mLevelTimeNs) + 100'000'000LL;
				mZombieWaveCountdownDurationNs = 100'000'000LL;
				break;
			case StoreButtonAction::None:
			default:
				break;
			}
		}
	}
}

//0x4127A0
void Board::Pause(bool thePause)
{
	if (mPaused == thePause)
		return;
    if (thePause && mWidgetManager) mWidgetManager->CancelTouches(this);

	mPaused = thePause;
	if (thePause && Lawn::playerInfo->mCoins > 0)
	{
		mCoinBankFadeCount.Arm(mBoardUiTimeNs, 1000);
	}

	if (!thePause || Lawn::gameScene != GameScenes::SCENE_LEVEL_INTRO)
	{
		Lawn::soundSystem->GamePause(thePause);
		Lawn::music->GameMusicPause(thePause);
	}
}

//0x412850
int Board::GetGraveStonesCount()
{
	int aCount = 0;

	GridItem* aGridItem = nullptr;
	for (unsigned gridSlot = 0; gridSlot < BoardState::gridItems.AllocationEnd(); ++gridSlot)
	{
		if (!BoardState::gridItems.IsAllocated(gridSlot))
			continue;
		aGridItem = &BoardState::gridItems[gridSlot];
		if (aGridItem->mGridItemType == GridItemType::GRIDITEM_GRAVESTONE)
		{
			aCount++;
		}
	}

	return aCount;
}

//0x412890
void Board::PickSpecialGraveStone()
{
	GridItem* aGridItem = nullptr;
	GridItem* aPicks[MAX_GRAVE_STONES];
	int aPickCount = 0;
	for (unsigned gridSlot = 0; gridSlot < BoardState::gridItems.AllocationEnd(); ++gridSlot)
	{
		if (!BoardState::gridItems.IsAllocated(gridSlot))
			continue;
		aGridItem = &BoardState::gridItems[gridSlot];
		if (aGridItem->mGridItemType == GridItemType::GRIDITEM_GRAVESTONE)
		{
			TOD_ASSERT(aPickCount < MAX_GRAVE_STONES);
			aPicks[aPickCount] = aGridItem;
			aPickCount++;
		}
	}

	if (aPickCount > 0)
	{
		TodPickFromArray(aPicks, aPickCount)->mGridItemState = GridItemState::GRIDITEM_STATE_GRAVESTONE_SPECIAL;
	}
}

//0x4128F0
void Board::SpawnZombiesFromPool(std::int64_t spawnNs)
{
	if (mIceTrapCounter.Pending(mFieldTimeNs))
		return;

	const int aCount = (mLevel == 21 || mLevel == 22 || mLevel == 31 || mLevel == 32) ? 2 : 3;
	int aGridArrayCount = 0;
	TodWeightedGridArray aGridArray[MAX_POOL_GRID_SIZE];
	for (int aGridX = 5; aGridX < MAX_GRID_SIZE_X; aGridX++)
	{
		for (int aGridY = 2; aGridY <= 3; aGridY++)
		{
			aGridArray[aGridArrayCount].mX = aGridX;
			aGridArray[aGridArrayCount].mY = aGridY;
			aGridArray[aGridArrayCount].mWeight = 10000;
			aGridArrayCount++;
			TOD_ASSERT(aGridArrayCount <= MAX_POOL_GRID_SIZE);
		}
	}

	for (int i = 0; i < aCount; i++)
	{
		TodWeightedGridArray* aGrid = TodPickFromWeightedGridArray(aGridArray, aGridArrayCount);
		aGrid->mWeight = 0;

		ZombieType aZombieType = PickGraveRisingZombieType();
		Zombie* aZombie = AddZombieInRow(aZombieType, aGrid->mY, mCurrentWave, spawnNs);
		if (aZombie == nullptr)
		{
			return;
		}

		aZombie->RiseFromGrave(spawnNs, Effects::animations->mVisualTimeNs, spawnNs, aGrid->mX, aGrid->mY);
	}
}

//0x412A90
void Board::SetupBungeeDrop(BungeeDropGrid* theBungeeDropGrid)
{
	theBungeeDropGrid->mGridArrayCount = 0;
	for (int aGridX = 4; aGridX < MAX_GRID_SIZE_X; aGridX++)
	{
		for (int aGridY = 0; aGridY <= 4; aGridY++)
		{
			int aCount = theBungeeDropGrid->mGridArrayCount;
			theBungeeDropGrid->mGridArray[aCount].mX = aGridX;
			theBungeeDropGrid->mGridArray[aCount].mY = aGridY;
			theBungeeDropGrid->mGridArray[aCount].mWeight = 10000;
			theBungeeDropGrid->mGridArrayCount++;
			TOD_ASSERT((size_t)theBungeeDropGrid->mGridArrayCount <= LENGTH(theBungeeDropGrid->mGridArray));
		}
	}
}

//0x412B60
void Board::BungeeDropZombie(BungeeDropGrid* theBungeeDropGrid, ZombieType theZombieType, std::int64_t spawnNs)
{
	const unsigned passengers = theZombieType == ZOMBIE_BOBSLED ? MAX_ZOMBIE_FOLLOWERS : 1;
	if (BoardState::zombies.Size() + 1 + passengers > BoardState::zombies.MaxSize())
		return;

	TodWeightedGridArray* aGrid = TodPickFromWeightedGridArray(theBungeeDropGrid->mGridArray, theBungeeDropGrid->mGridArrayCount);
	aGrid->mWeight = 1;

	Zombie* aBungeeZombie = AddZombie(ZombieType::ZOMBIE_BUNGEE, mCurrentWave, spawnNs);
	if (!aBungeeZombie)
		return;
	Zombie* aZombie = AddZombie(theZombieType, mCurrentWave, spawnNs);
	if (!aZombie)
	{
		aBungeeZombie->DieNoLoot(mLevelTimeNs, Effects::animations->mVisualTimeNs, mLevelTimeNs);
		return;
	}

	aBungeeZombie->BungeeDropZombie(spawnNs, aZombie, aGrid->mX, aGrid->mY);
}

//0x412C30
void Board::SpawnZombiesFromSky(std::int64_t spawnNs)
{
	if (mIceTrapCounter.Pending(mFieldTimeNs))
		return;

	BungeeDropGrid aBungeeDropGrid;
	SetupBungeeDrop(&aBungeeDropGrid);
	const int aCount = std::min((mLevel == 41 || mLevel == 42) ? 2 : 3, aBungeeDropGrid.mGridArrayCount);
	for (int i = 0; i < aCount; i++)
	{
		ZombieType aZombieType = PickGraveRisingZombieType();
		BungeeDropZombie(&aBungeeDropGrid, aZombieType, spawnNs);
	}
}

//0x412CE0
void Board::SpawnZombiesFromGraves(std::int64_t spawnNs)
{
	if (Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_WAR_AND_PEAS || Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_WAR_AND_PEAS_2)
		return;

	if (StageHasRoof())
	{
		SpawnZombiesFromSky(spawnNs);
	}
	else if (StageHasPool())
	{
		SpawnZombiesFromPool(spawnNs);
		return;
	}

	GridItem* aGridItem = nullptr;
	for (unsigned gridSlot = 0; gridSlot < BoardState::gridItems.AllocationEnd(); ++gridSlot)
	{
		if (!BoardState::gridItems.IsAllocated(gridSlot))
			continue;
		aGridItem = &BoardState::gridItems[gridSlot];
		if (aGridItem->mGridItemType != GridItemType::GRIDITEM_GRAVESTONE || spawnNs - aGridItem->mStateStartTimeNs < 1'000'000'000)
		{
			continue;
		}
		if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_GRAVE_DANGER && Rand(mNumWaves) > mCurrentWave)
		{
			continue;
		}

		ZombieType aZombieType = PickGraveRisingZombieType();
		Zombie* aZombie = AddZombie(aZombieType, mCurrentWave, spawnNs);
		if (aZombie == nullptr)
		{
			return;
		}

		aZombie->RiseFromGrave(spawnNs, Effects::animations->mVisualTimeNs, spawnNs, aGridItem->mGridX, aGridItem->mGridY);
	}
}

//0x412E30
int Board::TotalZombiesHealthInWave(int theWaveIndex)
{
	int aTotalHealth = 0;
	Zombie* aZombie = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::zombies.IsAllocated(poolSlot))
			continue;
		aZombie = &BoardState::zombies[poolSlot];
		if (IsZombieDeadAt(poolSlot)) continue;
		if (aZombie->mFromWave == theWaveIndex && !aZombie->mMindControlled && !aZombie->IsDeadOrDying() &&
			aZombie->mZombieType != ZombieType::ZOMBIE_BUNGEE && aZombie->mRelatedZombieID == ZombieID::ZOMBIEID_NULL)
		{
			aTotalHealth += aZombie->mBodyHealth + aZombie->mHelmHealth + aZombie->mShieldHealth * 0.2f + aZombie->mFlyingHealth;
		}
	}
	return aTotalHealth;
}

//0x412EE0
void Board::SpawnZombieWave(std::int64_t spawnNs)
{
	// Whack-a-Zombie owns its countdown, wave index, and grave-bound spawns.
	// Reaching the ordinary wave builder here means the dispatch contract was violated.
	TOD_ASSERT(!Lawn::IsWhackAZombieLevel());

	mChallenge->SpawnZombieWave(spawnNs);
	if (Lawn::IsBungeeBlitzLevel())
	{
		BungeeDropGrid aBungeeDropGrid;
		SetupBungeeDrop(&aBungeeDropGrid);
		for (int i = 0; i < MAX_ZOMBIES_IN_WAVE; i++)
		{
			ZombieType aZombieType = mZombiesInWave[mCurrentWave][i];
			if (aZombieType == ZombieType::ZOMBIE_INVALID)
				break;

			if (aZombieType == ZombieType::ZOMBIE_BUNGEE || aZombieType == ZombieType::ZOMBIE_ZAMBONI)
			{
				AddZombie(aZombieType, mCurrentWave, spawnNs);
			}
			else
			{
				BungeeDropZombie(&aBungeeDropGrid, aZombieType, spawnNs);
			}
		}
	}
	else
	{
		TOD_ASSERT(mCurrentWave >= 0 && mCurrentWave < MAX_ZOMBIE_WAVES && mCurrentWave < mNumWaves);
		for (int i = 0; i < MAX_ZOMBIES_IN_WAVE; i++)
		{
			ZombieType aZombieType = mZombiesInWave[mCurrentWave][i];
			if (aZombieType == ZombieType::ZOMBIE_INVALID)
				break;

			if (aZombieType == ZombieType::ZOMBIE_BOBSLED && !CanAddBobSled())
			{
				for (int i = 0; i < MAX_ZOMBIE_FOLLOWERS; i++)
				{
					AddZombie(ZombieType::ZOMBIE_NORMAL, mCurrentWave, spawnNs);  // 生成 4 只普通僵尸以代替雪橇僵尸小队
				}
			}
			else
			{
				AddZombie(aZombieType, mCurrentWave, spawnNs);
			}
		}
	}

	const auto lateNs = static_cast<std::int64_t>(mLevelTimeNs) - spawnNs;
	const auto fieldSpawnNs = mFieldTimeNs - std::min(mFieldTimeNs, lateNs);
	if (mCurrentWave == mNumWaves - 1 && !Lawn::IsContinuousChallenge())
	{
		// GOTY 1.2.0.1073 Board::SpawnZombieWave @ 0x00415870.
		mRiseFromGraveCounter.Arm(fieldSpawnNs, 200);
	}
	if (IsFlagWave(mCurrentWave))
	{
		mFlagRaiseCounter.Arm(fieldSpawnNs, FLAG_RAISE_TIME);
	}
	mCurrentWave++;
	mTotalSpawnedWaves++;
}

//0x4130D0
bool Board::IsBattleClockRunning() const
{
	// GOTY 1073 stops normal battle time on entering LEVEL_INTRO, including
	// the stationary interval before the repick camera starts moving.
	return Lawn::gameScene == GameScenes::SCENE_PLAYING || mCutScene->ShouldRunUpsellBoard();
}

void Board::UpdateGameObjects(std::uint64_t theLevelDeltaNs)
{
    // Release between actors, after the last borrowed target or index span
    // has gone out of scope. Newly allocated higher slots still run this step.
    const BoardState::ActorAction updates;
	const auto ownerNowNs = static_cast<std::int64_t>(mLevelTimeNs);
	const auto visualNowNs = Effects::animations->mVisualTimeNs;
	// Repick freezes retained actors, not the intro's UI/camera effects.
	const bool survivalRepick = Lawn::IsSurvivalMode() && Lawn::gameScene == GameScenes::SCENE_LEVEL_INTRO;
	Plant* aPlant = nullptr;
	if (Lawn::gameScene == GameScenes::SCENE_ZOMBIES_WON)
	{
		// Battle time and every other world actor remain frozen. The sole
		// intruder is now a cutscene actor; both its movement and animation
		// need the advancing visual timestamp, supplied by this owner.
		Zombie* winner = nullptr;
		for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
		{
			if (!BoardState::zombies.IsAllocated(poolSlot))
				continue;
			winner = &BoardState::zombies[poolSlot];
			if (!IsZombieDeadAt(poolSlot) && winner->mFromWave == Zombie::ZOMBIE_WAVE_WINNER)
			{
				winner->PrepareAnimationsAt(visualNowNs, visualNowNs);
				updates.FinishActor(winner->Update(visualNowNs, visualNowNs, visualNowNs, Sexy::gUpdateIntervalNs));
			}
		}
		return;
	}
	PlantCollisionPass plantPass(*this);
	const PlantHighlight highlight(*this);
	for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::plants.IsAllocated(poolSlot))
			continue;
		aPlant = &BoardState::plants[poolSlot];
		if (!IsPlantDeadAt(poolSlot))
		{
			const bool died = aPlant->Update(ownerNowNs, visualNowNs, ownerNowNs, theLevelDeltaNs, &highlight);
			if (!died)
				plantPass.TrackPlant(*aPlant);
			updates.FinishActor(died);
		}
	}
	plantPass.FinishPlants();

	Zombie* aZombie = nullptr;
	// Re-read the allocation frontier so new higher slots run in this tick.
	for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::zombies.IsAllocated(poolSlot))
			continue;
		aZombie = &BoardState::zombies[poolSlot];
		if (!IsZombieDeadAt(poolSlot))
		{
			const bool onBoard = aZombie->IsOnBoard();
			const auto nowNs = onBoard ? ownerNowNs : visualNowNs;
			const auto delta = onBoard ? theLevelDeltaNs : Sexy::gUpdateIntervalNs;
			updates.FinishActor(aZombie->Update(nowNs, visualNowNs, nowNs, delta));
		}
	}

    Projectile* aProjectile = nullptr;
    for (unsigned poolSlot = 0; !survivalRepick && poolSlot < BoardState::projectiles.AllocationEnd(); ++poolSlot)
    {
        if (!BoardState::projectiles.IsAllocated(poolSlot))
            continue;
        aProjectile = &BoardState::projectiles[poolSlot];
        if (aProjectile->Update())
        {
            BoardState::projectiles.Free(poolSlot);
            updates.FinishActor();
        }
    }

	Pickup* aPickup = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::pickups.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::pickups.IsAllocated(poolSlot))
			continue;
		aPickup = &BoardState::pickups[poolSlot];
		if (aPickup->Update(this, poolSlot))
            FreePickup(poolSlot);
	}


	LawnMower* aLawnMower = nullptr;
	for (unsigned poolSlot = 0; !survivalRepick && poolSlot < BoardState::lawnMowers.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::lawnMowers.IsAllocated(poolSlot))
			continue;
		aLawnMower = &BoardState::lawnMowers[poolSlot];
		if (aLawnMower->Update())
            FreeLawnMower(poolSlot);
        updates.FinishActor();
	}

	mCursorPreview->Update();
	mCursorObject->Update();
    UpdateTouchCursors();

	for (int i = 0; !survivalRepick && i < mSeedBank->mNumPackets; i++)
	{
		mSeedBank->mSeedPackets[i].Update();
	}
}

//0x413220
void Board::StopAllZombieSounds()
{
	Zombie* aZombie = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::zombies.IsAllocated(poolSlot))
			continue;
		aZombie = &BoardState::zombies[poolSlot];
		if (IsZombieDeadAt(poolSlot)) continue;
		aZombie->StopZombieSound();
	}
}

//0x413260
// GOTY @Patoke: 0x415BD0
int Board::GetSurvivalFlagsCompleted()
{
	int aWavesPerFlag = GetNumWavesPerFlag();
	int aFlagsCompleted = mChallenge->mSurvivalStage * GetNumWavesPerSurvivalStage() / aWavesPerFlag;
	int aCurrentWave = mCurrentWave;
	if (IsFlagWave(aCurrentWave - 1) && mBoardFadeOutCounter.mEndNs < 0 && mNextSurvivalStageCounter.Due(mEndSequenceTimeNs))
	{
		aCurrentWave -= 1;
	}
	return aCurrentWave / aWavesPerFlag + aFlagsCompleted;
}

//0x413320
void Board::SurvivalSaveScore()
{
	if (!Lawn::IsSurvivalMode())
		return;

	int aFlagsCompleted = GetSurvivalFlagsCompleted();
	int& aFlagsRecord = Lawn::playerInfo->mChallengeRecords[Lawn::GetCurrentChallengeIndex()];
	if (aFlagsCompleted > aFlagsRecord)
	{
		aFlagsRecord = aFlagsCompleted;
		Profiles::WriteCurrentUserConfig();
	}
}

//0x413390
void Board::PuzzleSaveStreak()
{
	if (!Lawn::IsEndlessIZombie(Lawn::gameMode) && !Lawn::IsEndlessScaryPotter(Lawn::gameMode))
		return;

	int aStreak = mChallenge->mSurvivalStage + 1;
	int& aRecord = Lawn::playerInfo->mChallengeRecords[Lawn::GetCurrentChallengeIndex()];
	if (aStreak > aRecord)
	{
		aRecord = aStreak;
		Profiles::WriteCurrentUserConfig();
	}
}

namespace
{
enum class ZombiesWonKind
{
	Cutscene,
	ZombiquariumMsg,
	LastStandMsg,
	EndlessPuzzleMsg,
	IZombieMsg,
};
constexpr ZombiesWonKind kZombiesWonKind[GameMode::NUM_GAME_MODES] = {
	/* [ 0] GAMEMODE_ADVENTURE  (v1 0) */ ZombiesWonKind::Cutscene,
	/* [ 1] GAMEMODE_MINIGAME_BEGHOULED  (v1 20) */ ZombiesWonKind::Cutscene,
	/* [ 2] GAMEMODE_MINIGAME_BEGHOULED_TWIST  (v1 24) */ ZombiesWonKind::Cutscene,
	/* [ 3] GAMEMODE_MINIGAME_BOBSLED_BONANZA  (v1 28) */ ZombiesWonKind::Cutscene,
	/* [ 4] GAMEMODE_MINIGAME_COLUMN  (v1 27) */ ZombiesWonKind::Cutscene,
	/* [ 5] GAMEMODE_MINIGAME_FINAL_BOSS  (v1 35) */ ZombiesWonKind::Cutscene,
	/* [ 6] GAMEMODE_MINIGAME_INVISIGHOUL  (v1 21) */ ZombiesWonKind::Cutscene,
	/* [ 7] GAMEMODE_MINIGAME_LAST_STAND  (v1 31) */ ZombiesWonKind::LastStandMsg,
	/* [ 8] GAMEMODE_MINIGAME_LITTLE_TROUBLE  (v1 25) */ ZombiesWonKind::Cutscene,
	/* [ 9] GAMEMODE_MINIGAME_POGO_PARTY  (v1 34) */ ZombiesWonKind::Cutscene,
	/* [10] GAMEMODE_MINIGAME_PORTAL_COMBAT  (v1 26) */ ZombiesWonKind::Cutscene,
	/* [11] GAMEMODE_MINIGAME_RAINING_SEEDS  (v1 19) */ ZombiesWonKind::Cutscene,
	/* [12] GAMEMODE_MINIGAME_SEEING_STARS  (v1 22) */ ZombiesWonKind::Cutscene,
	/* [13] GAMEMODE_MINIGAME_SLOT_MACHINE  (v1 18) */ ZombiesWonKind::Cutscene,
	/* [14] GAMEMODE_MINIGAME_SPEED  (v1 29) */ ZombiesWonKind::Cutscene,
	/* [15] GAMEMODE_MINIGAME_WALLNUT_BOWLING  (v1 17) */ ZombiesWonKind::Cutscene,
	/* [16] GAMEMODE_MINIGAME_WALLNUT_BOWLING_2  (v1 33) */ ZombiesWonKind::Cutscene,
	/* [17] GAMEMODE_MINIGAME_WAR_AND_PEAS  (v1 16) */ ZombiesWonKind::Cutscene,
	/* [18] GAMEMODE_MINIGAME_WAR_AND_PEAS_2  (v1 32) */ ZombiesWonKind::Cutscene,
	/* [19] GAMEMODE_MINIGAME_WHACK_A_ZOMBIE  (v1 30) */ ZombiesWonKind::Cutscene,
	/* [20] GAMEMODE_MINIGAME_ZOMBIQUARIUM  (v1 23) */ ZombiesWonKind::ZombiquariumMsg,
	/* [21] GAMEMODE_LIMBO_AIR_RAID  (v1 41) */ ZombiesWonKind::Cutscene,
	/* [22] GAMEMODE_LIMBO_ART_CHALLENGE_SUNFLOWER  (v1 40) */ ZombiesWonKind::Cutscene,
	/* [23] GAMEMODE_LIMBO_ART_CHALLENGE_WALLNUT  (v1 36) */ ZombiesWonKind::Cutscene,
	/* [24] GAMEMODE_LIMBO_BIG_TIME  (v1 39) */ ZombiesWonKind::Cutscene,
	/* [25] GAMEMODE_LIMBO_BUNGEE_BLITZ  (v1 48) */ ZombiesWonKind::Cutscene,
	/* [26] GAMEMODE_LIMBO_GRAVE_DANGER  (v1 45) */ ZombiesWonKind::Cutscene,
	/* [27] GAMEMODE_LIMBO_HIGH_GRAVITY  (v1 44) */ ZombiesWonKind::Cutscene,
	/* [28] GAMEMODE_LIMBO_ICE  (v1 42) */ ZombiesWonKind::Cutscene,
	/* [29] GAMEMODE_LIMBO_RESODDED  (v1 38) */ ZombiesWonKind::Cutscene,
	/* [30] GAMEMODE_LIMBO_SHOVEL  (v1 46) */ ZombiesWonKind::Cutscene,
	/* [31] GAMEMODE_LIMBO_SQUIRREL  (v1 49) */ ZombiesWonKind::Cutscene,
	/* [32] GAMEMODE_LIMBO_STORMY_NIGHT  (v1 47) */ ZombiesWonKind::Cutscene,
	/* [33] GAMEMODE_LIMBO_SUNNY_DAY  (v1 37) */ ZombiesWonKind::Cutscene,
	/* [34] GAMEMODE_LIMBO_ZEN_GARDEN  (v1 43) */ ZombiesWonKind::Cutscene,
	/* [35] GAMEMODE_INTRO  (v1 71) */ ZombiesWonKind::Cutscene,
	/* [36] GAMEMODE_PUZZLE_I_ZOMBIE_1  (v1 61) */ ZombiesWonKind::IZombieMsg,
	/* [37] GAMEMODE_PUZZLE_I_ZOMBIE_2  (v1 62) */ ZombiesWonKind::IZombieMsg,
	/* [38] GAMEMODE_PUZZLE_I_ZOMBIE_3  (v1 63) */ ZombiesWonKind::IZombieMsg,
	/* [39] GAMEMODE_PUZZLE_I_ZOMBIE_4  (v1 64) */ ZombiesWonKind::IZombieMsg,
	/* [40] GAMEMODE_PUZZLE_I_ZOMBIE_5  (v1 65) */ ZombiesWonKind::IZombieMsg,
	/* [41] GAMEMODE_PUZZLE_I_ZOMBIE_6  (v1 66) */ ZombiesWonKind::IZombieMsg,
	/* [42] GAMEMODE_PUZZLE_I_ZOMBIE_7  (v1 67) */ ZombiesWonKind::IZombieMsg,
	/* [43] GAMEMODE_PUZZLE_I_ZOMBIE_8  (v1 68) */ ZombiesWonKind::IZombieMsg,
	/* [44] GAMEMODE_PUZZLE_I_ZOMBIE_9  (v1 69) */ ZombiesWonKind::IZombieMsg,
	/* [45] GAMEMODE_PUZZLE_I_ZOMBIE_ENDLESS  (v1 70) */ ZombiesWonKind::EndlessPuzzleMsg,
	/* [46] GAMEMODE_SCARY_POTTER_1  (v1 51) */ ZombiesWonKind::Cutscene,
	/* [47] GAMEMODE_SCARY_POTTER_2  (v1 52) */ ZombiesWonKind::Cutscene,
	/* [48] GAMEMODE_SCARY_POTTER_3  (v1 53) */ ZombiesWonKind::Cutscene,
	/* [49] GAMEMODE_SCARY_POTTER_4  (v1 54) */ ZombiesWonKind::Cutscene,
	/* [50] GAMEMODE_SCARY_POTTER_5  (v1 55) */ ZombiesWonKind::Cutscene,
	/* [51] GAMEMODE_SCARY_POTTER_6  (v1 56) */ ZombiesWonKind::Cutscene,
	/* [52] GAMEMODE_SCARY_POTTER_7  (v1 57) */ ZombiesWonKind::Cutscene,
	/* [53] GAMEMODE_SCARY_POTTER_8  (v1 58) */ ZombiesWonKind::Cutscene,
	/* [54] GAMEMODE_SCARY_POTTER_9  (v1 59) */ ZombiesWonKind::Cutscene,
	/* [55] GAMEMODE_SCARY_POTTER_ENDLESS  (v1 60) */ ZombiesWonKind::EndlessPuzzleMsg,
	/* [56] GAMEMODE_SURVIVAL_ENDLESS_STAGE_1  (v1 11) */ ZombiesWonKind::Cutscene,
	/* [57] GAMEMODE_SURVIVAL_ENDLESS_STAGE_2  (v1 12) */ ZombiesWonKind::Cutscene,
	/* [58] GAMEMODE_SURVIVAL_ENDLESS_STAGE_3  (v1 13) */ ZombiesWonKind::Cutscene,
	/* [59] GAMEMODE_SURVIVAL_ENDLESS_STAGE_4  (v1 14) */ ZombiesWonKind::Cutscene,
	/* [60] GAMEMODE_SURVIVAL_ENDLESS_STAGE_5  (v1 15) */ ZombiesWonKind::Cutscene,
	/* [61] GAMEMODE_SURVIVAL_HARD_STAGE_1  (v1 6) */ ZombiesWonKind::Cutscene,
	/* [62] GAMEMODE_SURVIVAL_HARD_STAGE_2  (v1 7) */ ZombiesWonKind::Cutscene,
	/* [63] GAMEMODE_SURVIVAL_HARD_STAGE_3  (v1 8) */ ZombiesWonKind::Cutscene,
	/* [64] GAMEMODE_SURVIVAL_HARD_STAGE_4  (v1 9) */ ZombiesWonKind::Cutscene,
	/* [65] GAMEMODE_SURVIVAL_HARD_STAGE_5  (v1 10) */ ZombiesWonKind::Cutscene,
	/* [66] GAMEMODE_SURVIVAL_NORMAL_STAGE_1  (v1 1) */ ZombiesWonKind::Cutscene,
	/* [67] GAMEMODE_SURVIVAL_NORMAL_STAGE_2  (v1 2) */ ZombiesWonKind::Cutscene,
	/* [68] GAMEMODE_SURVIVAL_NORMAL_STAGE_3  (v1 3) */ ZombiesWonKind::Cutscene,
	/* [69] GAMEMODE_SURVIVAL_NORMAL_STAGE_4  (v1 4) */ ZombiesWonKind::Cutscene,
	/* [70] GAMEMODE_SURVIVAL_NORMAL_STAGE_5  (v1 5) */ ZombiesWonKind::Cutscene,
	/* [71] GAMEMODE_TREE_OF_WISDOM  (v1 50) */ ZombiesWonKind::Cutscene,
	/* [72] GAMEMODE_CUSTOM_LEVEL（哨兵；策略层覆写）*/ ZombiesWonKind::Cutscene,
};
static_assert(sizeof(kZombiesWonKind) / sizeof(kZombiesWonKind[0]) == (int)GameMode::NUM_GAME_MODES,
	"僵尸进屋结算类型表槽位须与 GameMode 枚举尾同步");
}  // namespace

//0x413400
void Board::ZombiesWon(Zombie* theZombie)
{
	if (Lawn::gameScene == GameScenes::SCENE_ZOMBIES_WON)
		return;

	ClearAdvice(AdviceType::ADVICE_NONE);
	Lawn::boardResult = BoardResult::BOARDRESULT_LOST;

	Zombie* aZombie = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::zombies.IsAllocated(poolSlot))
			continue;
		aZombie = &BoardState::zombies[poolSlot];
		if (IsZombieDeadAt(poolSlot)) continue;
		if (aZombie == theZombie)
			continue;

		if (aZombie->GetHorizontalZombieRect().mX < -50 ||
			aZombie->mZombiePhase == ZombiePhase::PHASE_RISING_FROM_GRAVE ||
			aZombie->mZombiePhase == ZombiePhase::PHASE_DANCER_RISING)
		{
			if ((aZombie->mZombieType == ZombieType::ZOMBIE_GARGANTUAR || aZombie->mZombieType == ZombieType::ZOMBIE_REDEYE_GARGANTUAR) &&
				aZombie->IsDeadOrDying() && (aZombie->mX) < 140)
			{
				aZombie->DieNoLoot(static_cast<std::int64_t>(mLevelTimeNs), Effects::animations->mVisualTimeNs, static_cast<std::int64_t>(mLevelTimeNs));
			}
		}
	}
	SurvivalSaveScore();

	SexyString aGameOverMsg;
	// B 形态 -> 类型枚举表（上方 kZombiesWonKind，GameMode 直下标）；异构消息体/过场体保留 switch
	switch (kZombiesWonKind[(int)Lawn::gameMode])
	{
	case ZombiesWonKind::ZombiquariumMsg:
		aGameOverMsg = gStr.ZOMBIQUARIUM_DEATH_MESSAGE;
		break;
	case ZombiesWonKind::LastStandMsg:
	{
		SexyString aFlagStr = Lawn::Pluralize(GetSurvivalFlagsCompleted(), gStr.ONE_FLAG.c_str(), gStr.COUNT_FLAGS.c_str());
		aGameOverMsg = TodReplaceString(gStr.LAST_STAND_DEATH_MESSAGE, UiTextPlaceholder::Flags, aFlagStr);
		break;
	}
	case ZombiesWonKind::EndlessPuzzleMsg:
		aGameOverMsg = TodReplaceNumberString(gStr.ENDLESS_PUZZLE_DEATH_MESSAGE, UiTextPlaceholder::Streak, mChallenge->mSurvivalStage);
		break;
	case ZombiesWonKind::IZombieMsg:
		aGameOverMsg = gStr.I_ZOMBIE_DEATH_MESSAGE;
		break;
	case ZombiesWonKind::Cutscene:
	default:
	{
		Lawn::gameScene = GameScenes::SCENE_ZOMBIES_WON;
		if (theZombie)  // 原版此处没有对 theZombie 进行空指针判断，但加上判断后便允许绕过僵尸而直接调用游戏失败
		{
			theZombie->WalkIntoHouse(static_cast<std::int64_t>(mLevelTimeNs));
			theZombie->mRootBindingGeneration = 0;
			theZombie->mVelocityX = {};
			theZombie->mVelocityY = {};
		}

		ClearAdvice(AdviceType::ADVICE_NONE);
		mCutScene->StartZombiesWon();
		FreezeEffectsForCutscene(true);
		TutorialArrowRemove();
		UpdateCursor();
		return;
	}
	}

	GameOverDialog* aGameOverDialog = new GameOverDialog(aGameOverMsg, true);
	App::AddDialog(Dialogs::DIALOG_GAME_OVER, aGameOverDialog);

	Lawn::music->StopAllMusic();
	StopAllZombieSounds();
	Lawn::PlaySample(Sexy::SOUND_LOSEMUSIC);

	ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_ZOMBIES_WON, true);
	Reanimation* aReanim = Effects::NewReanimationPtr(-BOARD_OFFSET, 0, BoardDrawPlacement::OnScreen(ScreenDrawPass::AfterFade), ReanimationType::REANIM_ZOMBIES_WON, Effects::animations->mVisualTimeNs);
	aReanim->mReanimationHolder->InsertIndependent(Effects::ReanimationGetID(aReanim));
	aReanim->ChangeLoopType(ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD);
	aReanim->SetTrackColor(ReanimTracks::ZombiesWon::fullscreen, Color::Black);
	aReanim->SetFramesForLayer(ReanimActions::ZombiesWon::anim_screen);
}

//0x4138D0
bool Board::IsFinalScaryPotterStage()
{
	if (!Lawn::IsScaryPotterLevel())
		return false;

	if (Lawn::IsAdventureMode())
	{
		return mChallenge->mSurvivalStage == 2;
	}

	return !Lawn::IsEndlessScaryPotter(Lawn::gameMode);
}

//0x413920
bool Board::IsFinalSurvivalStage()
{
	if (!Lawn::IsSurvivalMode())
		return false;

	int aFlags = GetNumWavesPerSurvivalStage() * (mChallenge->mSurvivalStage + 1) / GetNumWavesPerFlag();
	if (Lawn::IsSurvivalNormal(Lawn::gameMode))
	{
		return aFlags >= 5;
	}
	if (Lawn::IsSurvivalHard(Lawn::gameMode))
	{
		return aFlags >= 10;
	}

	return false;
}

bool Board::IsLastStandFinalStage()
{
	return Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_LAST_STAND && mChallenge->mSurvivalStage == LAST_STAND_FLAGS - 1;
}

//0x4139E0
bool Board::IsSurvivalStageWithRepick()
{
	return Lawn::IsSurvivalMode() && !IsFinalSurvivalStage();
}

//0x413A10
bool Board::IsLastStandStageWithRepick()
{
	return Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_LAST_STAND && !IsLastStandFinalStage();
}

//0x413A40
bool Board::HasLevelAwardDropped()
{
	return mLevelAwardSpawned || mNextSurvivalStageCounter.Pending(mEndSequenceTimeNs) || mBoardFadeOutCounter.mEndNs >= 0;
}

//0x413A70
void Board::UpdateSunSpawning()
{
	if (StageIsNight() ||
		HasLevelAwardDropped() ||
		Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_RAINING_SEEDS ||
		Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ICE ||
		Lawn::gameMode == GameMode::GAMEMODE_INTRO ||
		Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_ZOMBIQUARIUM ||
		Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN ||
		Lawn::gameMode == GameMode::GAMEMODE_TREE_OF_WISDOM ||
		Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_LAST_STAND ||
		Lawn::IsIZombieLevel() ||
		Lawn::IsScaryPotterLevel() ||
		Lawn::IsSquirrelLevel() ||
		HasConveyorBeltSeedBank())
		return;

    if (mTutorialState == TutorialState::TUTORIAL_SLOT_MACHINE_PULL ||
        (BoardState::plants.Size() == 0 && (mTutorialState == TutorialState::TUTORIAL_LEVEL_1_PICK_UP_PEASHOOTER ||
            mTutorialState == TutorialState::TUTORIAL_LEVEL_1_PLANT_PEASHOOTER)))
    {
        mSunCountDown.Pause(mFieldTimeNs, Sexy::gUpdateIntervalNs);
        return;
    }

	if (mSunCountDown.Pending(mFieldTimeNs))
		return;

	const auto dueNs = ScheduledTimeNs(mFieldTimeNs, mSunCountDown.mEndNs);
	++mNumSunsFallen;
	const int interval = std::min(SUN_COUNTDOWN_MAX, SUN_COUNTDOWN + mNumSunsFallen * 10) + Rand(SUN_COUNTDOWN_RANGE);
	mSunCountDown.Arm(dueNs, interval);
	const auto birthNs = static_cast<std::int64_t>(mLevelTimeNs) - (mFieldTimeNs - dueNs);
	const auto sun = Lawn::gameMode == GAMEMODE_LIMBO_SUNNY_DAY ? PICKUP_LARGESUN : PICKUP_SUN;
	AddPickup(RandRangeInt(100, 649), 60, sun, PICKUP_MOTION_FROM_SKY, birthNs);
}

//0x413C00
void Board::NextWaveComing()
{
	if (mCurrentWave + 1 == mNumWaves)
	{
		if (!IsSurvivalStageWithRepick() && Lawn::gameMode != GameMode::GAMEMODE_MINIGAME_LAST_STAND && !Lawn::IsContinuousChallenge())
		{
			// The authored animation is centered in the original 800px board.
			// Battle viewports can extend asymmetrically, so use their actual center.
			const auto& aBounds = App::screenBounds;
			const float aBannerX = aBounds.mX - mX + (aBounds.mWidth - BOARD_WIDTH) * 0.5f;
			Effects::animations->InsertIndependent(
			    Effects::NewReanimation(aBannerX, 30, BoardDrawPlacement::OnScreen(ScreenDrawPass::AboveUi), ReanimationType::REANIM_FINAL_WAVE, Effects::animations->mVisualTimeNs));
			mFinalWaveSoundCounter.Arm(mFieldTimeNs, 60);
		}
	}

	if (mCurrentWave == 0)
	{
		Lawn::PlaySample(Sexy::SOUND_AWOOGA);
	}
	else if (Lawn::IsWhackAZombieLevel())
	{
		if (mCurrentWave == mNumWaves - 1)
		{
			Lawn::PlaySample(Sexy::SOUND_SIREN);
		}
	}
	else if (IsFlagWave(mCurrentWave))
	{
		Lawn::PlaySample(Sexy::SOUND_SIREN);
	}
}

//0x413D00
std::optional<int> Board::UpdateZombieSpawning()
{
	if (Lawn::gameMode == GameMode::GAMEMODE_INTRO)
		return std::nullopt;

	if (mFinalWaveSoundCounter.mEndNs > 0 && mFinalWaveSoundCounter.Due(mFieldTimeNs))
	{
		mFinalWaveSoundCounter.mEndNs = 0;
		Lawn::PlaySample(Sexy::SOUND_FINALWAVE);
	}

	if (mTutorialState == TutorialState::TUTORIAL_LEVEL_1_PICK_UP_PEASHOOTER ||
		mTutorialState == TutorialState::TUTORIAL_LEVEL_1_PLANT_PEASHOOTER ||
		mTutorialState == TutorialState::TUTORIAL_LEVEL_1_REFRESH_PEASHOOTER ||
		mTutorialState == TutorialState::TUTORIAL_SLOT_MACHINE_PULL)
		return std::nullopt;

	if (HasLevelAwardDropped())
		return std::nullopt;

	if (mRiseFromGraveCounter.mEndNs > 0 && mRiseFromGraveCounter.Due(mFieldTimeNs))
	{
		const auto lateNs = mFieldTimeNs - ScheduledTimeNs(mFieldTimeNs, mRiseFromGraveCounter.mEndNs);
		mRiseFromGraveCounter.mEndNs = 0;
		SpawnZombiesFromGraves(static_cast<std::int64_t>(mLevelTimeNs) - lateNs);
	}

	bool aHugeWaveReady = false;
	if (mHugeWaveCueLimitNs > 0)
	{
        // Only the spawn deadline advances. Consume cue thresholds once, even
        // when the scheduler is called repeatedly at the same board timestamp.
        const auto remaining = mNextZombieWaveTimeNs - static_cast<std::int64_t>(mLevelTimeNs);
        if (mHugeWaveCueLimitNs > 7'250'000'000LL && remaining <= 7'250'000'000LL)
        {
            mHugeWaveCueLimitNs = 7'250'000'000LL;
            Lawn::PlaySample(Sexy::SOUND_HUGE_WAVE);
        }
		const auto aTune = Lawn::music->mCurMusicTune;
		const auto aBurstThresholdNs = aTune == MusicTune::MUSIC_TUNE_NIGHT_MOONGRAINS
			? 7'000'000'000LL :
			(aTune == MusicTune::MUSIC_TUNE_DAY_GRASSWALK ||
			 aTune == MusicTune::MUSIC_TUNE_POOL_WATERYGRAVES ||
			 aTune == MusicTune::MUSIC_TUNE_FOG_RIGORMORMIST ||
			 aTune == MusicTune::MUSIC_TUNE_ROOF_GRAZETHEROOF) ? 4'000'000'000LL : 0LL;
        if (aBurstThresholdNs && mHugeWaveCueLimitNs > aBurstThresholdNs && remaining <= aBurstThresholdNs)
        {
            mHugeWaveCueLimitNs = aBurstThresholdNs;
            Lawn::music->StartBurst();
        }
        if (remaining <= 0)
        {
            mHugeWaveCueLimitNs = 0;
            ClearAdvice(AdviceType::ADVICE_HUGE_WAVE);
            NextWaveComing();
            aHugeWaveReady = true;
		}
		else
		{
            // The old voice-cue fallthrough consumed a second countdown and
            // could spawn early, then overwrite the final-wave repick timeout.
            // Never run the ordinary scheduler before this deadline.
			return std::nullopt;
		}
	}

	const ZombieSpawningUpdateResult aChallengeResult = mChallenge->UpdateZombieSpawning();
	if (aChallengeResult == ZombieSpawningUpdateResult::HANDLED_BY_CHALLENGE)
		return std::nullopt;

	return UpdateZombieWaveScheduler(aHugeWaveReady);
}

std::optional<int> Board::UpdateZombieWaveScheduler(bool theHugeWaveReady)
{
	if (mCurrentWave == mNumWaves)
	{
		if (IsFinalSurvivalStage())
		{
			return std::nullopt;
		}
		if (Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_LAST_STAND)
		{
			return std::nullopt;
		}
		if (!Lawn::IsSurvivalMode() && !Lawn::IsContinuousChallenge())
		{
			return std::nullopt;
		}
	}

	const auto now = static_cast<long long>(mLevelTimeNs);
	const auto remaining = mNextZombieWaveTimeNs - now;
	if (mCurrentWave == mNumWaves && Lawn::IsSurvivalMode())
	{
		if (now >= mNextZombieWaveTimeNs)
		{
			FadeOutLevel();
		}
		return std::nullopt;
	}

	// 1073 checks elapsed ticks > 400 after decrementing the countdown.
	constexpr auto firstHealthCheckNs = 401LL * 10'000'000;
	if (remaining > 2'000'000'000LL && mZombieWaveCountdownDurationNs - remaining >= firstHealthCheckNs)
	{
		const int health = TotalZombiesHealthInWave(mCurrentWave - 1);
		if (health <= mZombieHealthToNextWave)
			mNextZombieWaveTimeNs = now + 2'000'000'000LL;
		// Even a shortened deadline is still well before the 50 ms warning.
		return health;
	}
	const auto warningNs = mNextZombieWaveTimeNs - 50'000'000LL;
	if (!theHugeWaveReady && now >= warningNs && now - static_cast<long long>(Sexy::gUpdateIntervalNs) < warningNs)
	{
		if (IsFlagWave(mCurrentWave))
		{
			ClearAdviceImmediately();
			DisplayAdviceAgain(gStr.ADVICE_HUGE_WAVE, MessageStyle::MESSAGE_STYLE_HUGE_WAVE, AdviceType::ADVICE_HUGE_WAVE);
			mHugeWaveCueLimitNs = 7'500'000'000LL;
			mNextZombieWaveTimeNs = warningNs + mHugeWaveCueLimitNs;
			return std::nullopt;
		}
		NextWaveComing();
	}
	if (now >= mNextZombieWaveTimeNs)
	{
		const auto spawnNs = ScheduledTimeNs(now, mNextZombieWaveTimeNs);
		SpawnZombieWave(spawnNs);
		mZombieHealthWaveStart = TotalZombiesHealthInWave(mCurrentWave - 1);

		if (mCurrentWave == mNumWaves && Lawn::IsSurvivalMode())
		{
			mZombieHealthToNextWave = 0;
			mNextZombieWaveTimeNs = spawnNs + (ZOMBIE_COUNTDOWN_BEFORE_REPICK + 1LL) * 10'000'000LL;
		}
		else if (IsFlagWave(mCurrentWave) && !(Lawn::IsWallnutBowlingLevel() || Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_LAST_STAND))
		{
			mZombieHealthToNextWave = 0;
			mNextZombieWaveTimeNs = spawnNs + (ZOMBIE_COUNTDOWN_BEFORE_FLAG) * 10'000'000LL;
		}
		else
		{
			mZombieHealthToNextWave = RandRangeFloat(0.5f, 0.65f) * mZombieHealthWaveStart;
			if (Lawn::IsLittleTroubleLevel() || Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_COLUMN || Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_LAST_STAND)
			{
				mNextZombieWaveTimeNs = spawnNs + 7'500'000'000LL;
			}
			else
			{
				mNextZombieWaveTimeNs = spawnNs + (ZOMBIE_COUNTDOWN + Rand(ZOMBIE_COUNTDOWN_RANGE)) * 10'000'000LL;
			}
		}
		mZombieWaveCountdownDurationNs = mNextZombieWaveTimeNs - spawnNs;
		return mZombieHealthWaveStart;
	}
	return std::nullopt;
}

//0x414100
void Board::UpdateIce()
{
	for (int aRow = 0; aRow < MAX_GRID_SIZE_Y; aRow++)
	{
		if (mIceTimer[aRow].mEndNs > 0)
		{
			TodParticleCluster* aParticleIce = Effects::ParticleTryToGet(mIceParticleID[aRow]);
			if (mIceTimer[aRow].Due(mFieldTimeNs))
			{
				mIceTimer[aRow].mEndNs = 0;
				mIceMinX[aRow] = BOARD_ICE_START;
				Effects::RemoveParticle(mIceParticleID[aRow]);
				continue;
			}
			else
			{
				float aPosX = mIceMinX[aRow];
				float aPosY = GridToPixelY(8, aRow);
				if (aParticleIce)
				{
					aParticleIce->SystemMove(aPosX, aPosY);
				}
				else
				{
					auto aPlacement = BoardDrawPlacement::GroundRow(aRow, GroundDrawPosition::kShadow);
					mIceParticleID[aRow] = Effects::AddTodParticle(aPosX, aPosY, aPlacement, ParticleEffect::PARTICLE_ICE_SPARKLE,
                        static_cast<std::int64_t>(mLevelTimeNs), 0, ParticleOwner::Board);
                    aParticleIce = Effects::ParticleTryToGet(mIceParticleID[aRow]);
                    if (!aParticleIce)
                        continue;
				}
			}

			int anAlpha = ClampInt(mIceTimer[aRow].Ticks(mFieldTimeNs) / 10, 0, 255);
			aParticleIce->OverrideColor(Color(255, 255, 255, anAlpha));
		}
	}
}

//0x414270
void Board::UpdateProgressMeter(std::uint64_t theDeltaNs, std::optional<int> waveHealth)
{
	if (Lawn::IsFinalBossLevel())
	{
		Zombie* aBoss = GetBossZombie();
		if (aBoss && !aBoss->IsDeadOrDying())
		{
			mProgressMeterWidth = 150 * (aBoss->mBodyMaxHealth - aBoss->mBodyHealth) / aBoss->mBodyMaxHealth;
		}
		else
		{
			mProgressMeterWidth = 150;
		}
	}
	else if (mCurrentWave != 0 && mNumWaves > 1 && theDeltaNs && mProgressMeterWidth < 150)
	{
		int aTotalWidth = 150;  // 可用于平均分配给每一小波的进度条总长度
		int aNumWavesPerFlag = GetNumWavesPerFlag();  // 本关卡中每相邻两个旗帜波之前的小波数量
		bool aHasFlags = ProgressMeterHasFlags();  // 进度条标注旗帜时，旗帜波占用更长的进度条
		if (aHasFlags)
		{
			aTotalWidth -= 12 * mNumWaves / aNumWavesPerFlag;  // 从每个旗帜波分割出 12 单位的长度
		}

		int aWaveLength = aTotalWidth / (mNumWaves - 1);  // 每一小波占用的进度条长度
		int aCurrentWaveLength = (mCurrentWave - 1) * aTotalWidth / (mNumWaves - 1);  // 当前波开始时的进度条长度
		int aNextWaveLength = mCurrentWave * aTotalWidth / (mNumWaves - 1);  // 下一波开始时的进度条长度
		if (aHasFlags)
		{
			int anExtraLength = mCurrentWave / aNumWavesPerFlag * 12;  // 归还已刷新的旗帜波分割的长度
			aCurrentWaveLength += anExtraLength;
			aNextWaveLength += anExtraLength;
		}

		// 根据倒计时初步计算当前波已经过的比例
		float aFraction = (mZombieWaveCountdownDurationNs - (mNextZombieWaveTimeNs - static_cast<long long>(mLevelTimeNs))) / (float)std::max(1LL, mZombieWaveCountdownDurationNs);
		if (mZombieHealthToNextWave != -1)
		{
			// 取得本波僵尸的当前血量
			const int aHealthCurrent = waveHealth ? *waveHealth : TotalZombiesHealthInWave(mCurrentWave - 1);
			// 取得（本波开始时的僵尸总血量 - 下一波刷新时的僵尸总血量），即：本波刷新需要对僵尸造成的伤害
			int aDamageTarget = mZombieHealthWaveStart - mZombieHealthToNextWave;  //开始时的血量 - 刷新时的血量
			if (aDamageTarget < 1)
			{
				aDamageTarget = 1;  // 需要的伤害至少为 1
			}
			// 再次以刷新血量计算一次当前波已经过的比例
			// 血量比例 = [目标伤害 - (当前血量 - 刷新血量)] / 目标伤害 = (目标伤害 - 仍需造成的伤害) / 目标伤害 = 当前伤害 / 目标伤害
			float aHealthFraction = (aDamageTarget - aHealthCurrent + mZombieHealthToNextWave) / (float)aDamageTarget;
			// 最终比例取上述二者的较大值
			aFraction = std::max(aHealthFraction, aFraction);
		}

		// 计算当前应当的进度条长度，并将长度的范围限定在 [1, 150] 之间
		int aLength = ClampInt(aCurrentWaveLength + FloatRoundToInt((aNextWaveLength - aCurrentWaveLength) * aFraction), 1, 150);
		if (aLength <= mProgressMeterWidth)
			return;

		// Move at 20 units/s until within one wave, then 5 units/s. A long tick
		// can cross both regions, so spend only the time needed at the fast rate.
		const std::uint64_t unit = kMeterUnitsPerStep;
		const auto gap = (aLength - mProgressMeterWidth) * unit - mProgressMeterRemainder;
		const auto slowRange = aWaveLength * unit;
		const auto fastNs = gap > slowRange ? std::min(theDeltaNs, (gap - slowRange) / 4) : 0;
		const auto advance = fastNs * 4 + std::min(theDeltaNs - fastNs, gap - fastNs * 4);
		const auto progress = mProgressMeterRemainder + advance;
		mProgressMeterWidth += static_cast<int>(progress / unit);
		mProgressMeterRemainder = static_cast<unsigned>(progress % unit);
	}
}

//0x4144E0
void Board::UpdateTutorial()
{
	mBoardUiTimeNs = Sexy::Deadline::Add(mBoardUiTimeNs, Sexy::gUpdateIntervalNs);

	if (mTutorialState == TutorialState::TUTORIAL_LEVEL_1_PICK_UP_PEASHOOTER && mTutorialTimer.Due(mBoardUiTimeNs))
	{
		DisplayAdvice(gStr.ADVICE_CLICK_PEASHOOTER, MessageStyle::MESSAGE_STYLE_TUTORIAL_LEVEL1_STAY, AdviceType::ADVICE_NONE);
		// 1073 00416FB7/00416FBD read the first packet's position.
		const auto card = LandscapeHud::PacketBounds(*this,0);
        TutorialArrowShow(mLandscapeHud ? card.mX-App::screenBounds.mX : mSeedBank->mX+mSeedBank->mSeedPackets[0].mX,
                          mLandscapeHud ? card.mY : mSeedBank->mY+mSeedBank->mSeedPackets[0].mY);
		mTutorialTimer.Arm(mBoardUiTimeNs, -1);
	}
	else if (mTutorialState == TutorialState::TUTORIAL_LEVEL_2_PICK_UP_SUNFLOWER ||
		mTutorialState == TutorialState::TUTORIAL_LEVEL_2_PLANT_SUNFLOWER ||
		mTutorialState == TutorialState::TUTORIAL_LEVEL_2_REFRESH_SUNFLOWER)
	{
		if (mTutorialTimer.Due(mBoardUiTimeNs))
		{
			DisplayAdvice(gStr.ADVICE_PLANT_SUNFLOWER2, MessageStyle::MESSAGE_STYLE_TUTORIAL_LEVEL2, AdviceType::ADVICE_NONE);
			mTutorialTimer.Arm(mBoardUiTimeNs, -1);
		}
		else if (mCurrentWave == 0 && static_cast<long long>(mLevelTimeNs) >= mNextZombieWaveTimeNs - 7'500'000'000LL &&
			static_cast<long long>(mLevelTimeNs) - static_cast<long long>(Sexy::gUpdateIntervalNs) < mNextZombieWaveTimeNs - 7'500'000'000LL)
		{
			DisplayAdvice(gStr.ADVICE_PLANT_SUNFLOWER3, MessageStyle::MESSAGE_STYLE_TUTORIAL_LEVEL2, AdviceType::ADVICE_NONE);
		}
	}
	else if (mTutorialState == TutorialState::TUTORIAL_MORESUN_PICK_UP_SUNFLOWER ||
		mTutorialState == TutorialState::TUTORIAL_MORESUN_PLANT_SUNFLOWER ||
		mTutorialState == TutorialState::TUTORIAL_MORESUN_REFRESH_SUNFLOWER)
	{
		if (mTutorialTimer.Due(mBoardUiTimeNs))
		{
			DisplayAdvice(gStr.ADVICE_PLANT_SUNFLOWER5, MessageStyle::MESSAGE_STYLE_TUTORIAL_LATER, AdviceType::ADVICE_PLANT_SUNFLOWER5);
			mTutorialTimer.Arm(mBoardUiTimeNs, -1);
		}
	}

	// 冒险模式初期关卡，检测到向日葵数量小于 3 时，进入“更多向日葵”的教程
	if (Lawn::IsFirstTimeAdventureMode() && mLevel >= 3 && mLevel != 5 && mLevel <= 7 && mTutorialState == TutorialState::TUTORIAL_OFF &&
		mCurrentWave >= 5 && !sShownMoreSunTutorial && mSeedBank->mSeedPackets[1].CanPickUp() && CountPlantByType(SeedType::SEED_SUNFLOWER) < 3)
	{
		TOD_ASSERT(!ChooseSeedsOnCurrentLevel());
		DisplayAdvice(gStr.ADVICE_PLANT_SUNFLOWER4, MessageStyle::MESSAGE_STYLE_TUTORIAL_LATER_STAY, AdviceType::ADVICE_NONE);
		sShownMoreSunTutorial = true;
		SetTutorialState(TutorialState::TUTORIAL_MORESUN_PICK_UP_SUNFLOWER);
		mTutorialTimer.Arm(mBoardUiTimeNs, 500);
	}
}

namespace
{

void TutorialCaseTutorialLevel2PickUpSunflower(Board& b)
{
		const auto card = LandscapeHud::PacketBounds(b,1);
            b.TutorialArrowShow(b.mLandscapeHud ? card.mX-App::screenBounds.mX : b.mSeedBank->mX+b.mSeedBank->mSeedPackets[1].mX,
                                b.mLandscapeHud ? card.mY : b.mSeedBank->mY+b.mSeedBank->mSeedPackets[1].mY);
}

void TutorialCaseTutorialLevel2PlantSunflower(Board& b)
{
    		b.TutorialArrowRemove();
}

}  // namespace

//0x414CB0
void Board::SetTutorialState(TutorialState theTutorialState)
{
	switch (theTutorialState)
	{
	case TutorialState::TUTORIAL_LEVEL_1_PICK_UP_PEASHOOTER: {
	    if (BoardState::plants.Size() == 0)
	    {
	        float aPosX = this->mSeedBank->mX + this->mSeedBank->mSeedPackets[0].mX;
	        float aPosY = this->mSeedBank->mY + this->mSeedBank->mSeedPackets[0].mY;
	        if (this->mLandscapeHud)
	        {
	            const auto card = LandscapeHud::PacketBounds(*this, 0);
	            aPosX = card.mX - App::screenBounds.mX;
	            aPosY = card.mY;
	        }
	        this->TutorialArrowShow(aPosX, aPosY);
	        this->DisplayAdvice(gStr.ADVICE_CLICK_SEED_PACKET, MessageStyle::MESSAGE_STYLE_TUTORIAL_LEVEL1_STAY,
	                            AdviceType::ADVICE_NONE);
	    }
	    else
	    {
	        this->DisplayAdvice(gStr.ADVICE_ENOUGH_SUN, MessageStyle::MESSAGE_STYLE_TUTORIAL_LEVEL1_STAY, AdviceType::ADVICE_NONE);
	        this->mTutorialTimer.Arm(this->mBoardUiTimeNs, 400);
	    }
	    break;
	}
	case TutorialState::TUTORIAL_LEVEL_1_PLANT_PEASHOOTER: {
	    this->mTutorialTimer.Arm(this->mBoardUiTimeNs, -1);
	    this->TutorialArrowRemove();
	    if (BoardState::plants.Size() == 0)
	    {
	        this->DisplayAdvice(gStr.ADVICE_CLICK_ON_GRASS, MessageStyle::MESSAGE_STYLE_TUTORIAL_LEVEL1_STAY, AdviceType::ADVICE_NONE);
	    }
	    else
	    {
	        this->ClearAdvice(AdviceType::ADVICE_NONE);
	    }
	    break;
	}
	case TutorialState::TUTORIAL_LEVEL_1_REFRESH_PEASHOOTER: {
	    this->DisplayAdvice(gStr.ADVICE_PLANTED_PEASHOOTER, MessageStyle::MESSAGE_STYLE_TUTORIAL_LEVEL1_STAY, AdviceType::ADVICE_NONE);
	    this->mSunCountDown.Arm(this->mFieldTimeNs, 400);
	    break;
	}
	case TutorialState::TUTORIAL_LEVEL_1_COMPLETED: {
	    this->DisplayAdvice(gStr.ADVICE_ZOMBIE_ONSLAUGHT, MessageStyle::MESSAGE_STYLE_TUTORIAL_LEVEL1, AdviceType::ADVICE_NONE);
	    this->mNextZombieWaveTimeNs = static_cast<long long>(this->mLevelTimeNs) + 990'000'000LL;
	    this->mZombieWaveCountdownDurationNs = this->mNextZombieWaveTimeNs - static_cast<long long>(this->mLevelTimeNs);
	    break;
	}
	case TutorialState::TUTORIAL_LEVEL_2_PICK_UP_SUNFLOWER:
	case TutorialState::TUTORIAL_MORESUN_PICK_UP_SUNFLOWER:
	    TutorialCaseTutorialLevel2PickUpSunflower(*this);
	    break;
	case TutorialState::TUTORIAL_LEVEL_2_PLANT_SUNFLOWER:
	case TutorialState::TUTORIAL_LEVEL_2_REFRESH_SUNFLOWER:
	case TutorialState::TUTORIAL_MORESUN_PLANT_SUNFLOWER:
	case TutorialState::TUTORIAL_MORESUN_REFRESH_SUNFLOWER:
	    TutorialCaseTutorialLevel2PlantSunflower(*this);
	    break;
	case TutorialState::TUTORIAL_LEVEL_2_COMPLETED: {
	    if (this->mCurrentWave == 0)
	    {
	        this->mNextZombieWaveTimeNs = static_cast<long long>(this->mLevelTimeNs) + 9'990'000'000LL;
	        this->mZombieWaveCountdownDurationNs = this->mNextZombieWaveTimeNs - static_cast<long long>(this->mLevelTimeNs);
	    }
	    break;
	}
	case TutorialState::TUTORIAL_SLOT_MACHINE_PULL:
	    this->DisplayAdvice(gStr.ADVICE_SLOT_MACHINE_PULL, MessageStyle::MESSAGE_STYLE_SLOT_MACHINE,
	                        AdviceType::ADVICE_SLOT_MACHINE_PULL);
	    break;
	case TutorialState::TUTORIAL_SLOT_MACHINE_COMPLETED: {
	    this->ClearAdvice(AdviceType::ADVICE_SLOT_MACHINE_PULL);
	    // SetTutorialState runs this entry handler even when the state did not
	    // change: every successful handle pull also reports COMPLETED. Only the
	    // first PULL -> COMPLETED transition releases the held spawn interval.
	    // Re-arming it on every roll lets frequent pulls postpone waves forever.
	    if (this->mTutorialState == TutorialState::TUTORIAL_SLOT_MACHINE_PULL)
	        this->mNextZombieWaveTimeNs = static_cast<long long>(this->mLevelTimeNs) + this->mZombieWaveCountdownDurationNs;
	    break;
	}
	case TutorialState::TUTORIAL_SHOVEL_PICKUP: {
	    this->DisplayAdvice(gStr.ADVICE_CLICK_SHOVEL, MessageStyle::MESSAGE_STYLE_HINT_STAY, AdviceType::ADVICE_NONE);
	    Rect aShovelButtonRect = this->GetShovelButtonRect();
	    int aPosX = aShovelButtonRect.mX - App::screenBounds.mX + aShovelButtonRect.mWidth / 2 - 25;
	    int aPosY = aShovelButtonRect.mY + aShovelButtonRect.mHeight - 65;
	    this->TutorialArrowShow(aPosX, aPosY);
	    break;
	}
	case TutorialState::TUTORIAL_SHOVEL_DIG: {
	    this->DisplayAdvice(gStr.ADVICE_CLICK_PLANT, MessageStyle::MESSAGE_STYLE_HINT_STAY, AdviceType::ADVICE_NONE);
	    this->TutorialArrowRemove();
	    break;
	}
	case TutorialState::TUTORIAL_SHOVEL_KEEP_DIGGING:
	    this->DisplayAdvice(gStr.ADVICE_KEEP_DIGGING, MessageStyle::MESSAGE_STYLE_HINT_STAY, AdviceType::ADVICE_NONE);
	    break;
	case TutorialState::TUTORIAL_SHOVEL_COMPLETED: {
	    this->ClearAdvice(AdviceType::ADVICE_NONE);
	    this->mCutScene->mCutsceneTimeNs = 1'500'000'000;
	    this->mCutScene->mCrazyDaveDialogStart = 2410;
	    break;
	}
	default:
	    break;
	}

	mTutorialState = theTutorialState;
}

//0x415920
void Board::UpdateGame(std::uint64_t theDeltaNs)
{
	UpdateGameObjects(theDeltaNs);
	if (StageHasFog() && mFogBlownCountDown.Pending(mFieldTimeNs))
	{
		float aMaxFogOffset = 1065.0f - LeftFogColumn() * 80.0f;
		if (Lawn::gameScene == GameScenes::SCENE_LEVEL_INTRO)
		{
			mFogOffset = TodAnimateCurveNs(2'000'000'000, 0, mFogBlownCountDown.Remaining(mFieldTimeNs), aMaxFogOffset, 0.0f, Curves::EaseOut);
		}
		else if (mFogBlownCountDown.Remaining(mFieldTimeNs) < Sexy::TicksToNs(2000))
		{
			mFogOffset = TodAnimateCurveNs(20'000'000'000LL, 0, mFogBlownCountDown.Remaining(mFieldTimeNs), aMaxFogOffset, 0.0f, Curves::EaseOut);
		}
		else if (mFogOffset < aMaxFogOffset)
		{
			mFogOffset = TodAnimateCurveFloat(-5, aMaxFogOffset, mFogOffset * (1.0f + static_cast<float>(Sexy::gUpdateIntervalNs * 1.0e-8)), 0, aMaxFogOffset, Curves::Linear);
		}
	}

	if (Lawn::gameScene != GameScenes::SCENE_PLAYING && !mCutScene->ShouldRunUpsellBoard())
		return;

	mFieldTimeNs = Sexy::Deadline::Add(mFieldTimeNs, Sexy::gUpdateIntervalNs);
	UpdateSunSpawning();
	const auto waveHealth = UpdateZombieSpawning();
	UpdateIce();
	if (mIceTrapCounter.mEndNs > 0 && mIceTrapCounter.Due(mFieldTimeNs))
	{
		mIceTrapCounter.mEndNs = 0;
		TodParticleCluster* aPoolSparklyParticle = Effects::ParticleTryToGet(mPoolSparklyParticleID);
		if (aPoolSparklyParticle)
		{
			aPoolSparklyParticle->mDontUpdate = false;
		}
	}


	// Start on the first positive battle time, independent of update length.
	// The existing tutorial state consumes this one-shot trigger, including across saves.
	if (mLevelTimeNs > 0 && mTutorialState == TutorialState::TUTORIAL_OFF &&
		Lawn::IsFirstTimeAdventureMode())
	{
		if (mLevel == 1)
		{
			SetTutorialState(TutorialState::TUTORIAL_LEVEL_1_PICK_UP_PEASHOOTER);
		}
		else if (mLevel == 2)
		{
			SetTutorialState(TutorialState::TUTORIAL_LEVEL_2_PICK_UP_SUNFLOWER);
			DisplayAdvice(gStr.ADVICE_PLANT_SUNFLOWER1, MessageStyle::MESSAGE_STYLE_TUTORIAL_LEVEL2, AdviceType::ADVICE_NONE);
			mTutorialTimer.Arm(mBoardUiTimeNs, 500);
		}
	}

	UpdateProgressMeter(theDeltaNs, waveHealth);
}

void Board::UpdateScreenShake()
{
    // Shake around the current viewport's settled background position, never
    // assume that a widened or externally restored canvas is centered on x=0.
    int originX=0;
    if(Lawn::gameScene==SCENE_PLAYING&&mBackground>=BACKGROUND_1_DAY&&mBackground<=BACKGROUND_6_BOSS) {
        const auto& bounds=App::screenBounds;
        const Sexy::GameViewport canvas{bounds.mWidth,BOARD_HEIGHT,bounds.mX};
        originX=canvas.left-canvas.WithinWorld(-BOARD_OFFSET,BOARD_IMAGE_WIDTH_OFFSET).left;
    }
    if (mShakeCounter.Due(mBoardUiTimeNs)) { mShakeCounter.mEndNs = 0; mX = originX; mY = 0; return; }
    if(Sexy::UpdateChance(3))mShakeAmountX=-mShakeAmountX;
    mX=originX+TodAnimateCurveNs(120'000'000,0,mShakeCounter.Remaining(mBoardUiTimeNs),0,mShakeAmountX,Curves::Bounce);
    mY=TodAnimateCurveNs(120'000'000,0,mShakeCounter.Remaining(mBoardUiTimeNs),0,mShakeAmountY,Curves::Bounce);
}


//0x415D40
void Board::Update()
{


	RefreshHudLayout();
	Widget::Update();
	MarkDirty();

    const auto aVisualNowNs = Effects::animations->mVisualTimeNs;
    const auto waterNowNs = mPoolIntroVisual && Lawn::gameScene == SCENE_LEVEL_INTRO &&
        !mCutScene->IsSurvivalRepick() ? aVisualNowNs : static_cast<std::int64_t>(mLevelTimeNs);
	const bool aSpawnedPoolSparkle = mBackground == BACKGROUND_3_POOL &&
		mPoolSparklyParticleID == PARTICLECLUSTERID_NULL;
	if (aSpawnedPoolSparkle)
	{
		const auto aPlacement = BoardDrawPlacement::GroundRow(kPoolSparkleRow, 0);
		mPoolSparklyParticleID = Effects::AddTodParticle(450, 295, aPlacement, ParticleEffect::PARTICLE_POOL_SPARKLY,
            waterNowNs, 0, ParticleOwner::Board);
	}

	mCutScene->Update();
    // Keep the first intro's visual age, then apply the first Battle delta.
    if (mPoolIntroVisual && Lawn::gameScene == SCENE_PLAYING)
    {
        if (auto* sparkle = Effects::ParticleTryToGet(mPoolSparklyParticleID))
        {
            // The scene may already be playing on entry. A retained sparkle still owns the last water sample.
            const auto aPreviousSample = aSpawnedPoolSparkle ? waterNowNs : Lawn::poolEffect->mSampleTimeNs;
            sparkle->RebaseClock(aPreviousSample, static_cast<std::int64_t>(mLevelTimeNs));
        }
        if (StageHasPool() && Lawn::poolEffect)
            Lawn::poolEffect->RebaseClock(static_cast<long long>(mLevelTimeNs));
        mPoolIntroVisual = false;
    }
	UpdateMousePosition();
	if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN)
	{
		Lawn::zenGarden->ZenGardenUpdate();
	}
	if (IsScaryPotterDaveTalking())
	{
		CrazyDave::Update();
	}

	if (mPaused)
	{
        // Store/Almanac may move Visual while the intro itself is paused.
        // Water owns both effects and already retains its rendered sample;
        // translate both origins together, without another per-system clock.
        if (mPoolIntroVisual && Lawn::gameScene == SCENE_LEVEL_INTRO &&
            !mCutScene->IsSurvivalRepick() && StageHasPool())
        {
            if (auto* sparkle = Effects::ParticleTryToGet(mPoolSparklyParticleID))
                sparkle->RebaseClock(Lawn::poolEffect->mSampleTimeNs, aVisualNowNs);
            Lawn::poolEffect->RebaseClock(aVisualNowNs);
        }
		mChallenge->Update(0);
		mCursorPreview->mVisible = false;
		mCursorObject->mVisible = false;
		return;
	}

	// Publish the current action timestamp before effects, grid items and
	// actors sample it. Visual effects have their separately published clock.
	const std::uint64_t aLevelDeltaNs =
		!mTimeStopEnd.Pending(mBoardUiTimeNs) &&
		IsBattleClockRunning()
		? Sexy::gUpdateIntervalNs : 0;
	if (mLevelTimeNs > std::uint64_t(INT64_MAX) ||
		aLevelDeltaNs > std::uint64_t(INT64_MAX) - mLevelTimeNs)
		throw std::overflow_error("battle animation timestamp exceeds clock range");
	mLevelTimeNs += aLevelDeltaNs;
	Effects::animations->mBattleTimeNs =
		static_cast<std::int64_t>(mLevelTimeNs);

	bool aDisabled = !CanInteractWithBoardButtons() || mIgnoreMouseUp;
	if (!mMenuButton->mBtnNoDraw)
	{
		mMenuButton->mDisabled = aDisabled;
	}
	mMenuButton->Update();
	if (mStoreButton)
	{
		mStoreButton->mDisabled = aDisabled;
		mStoreButton->Update();
	}

    const bool waterUsesVisual = mPoolIntroVisual && Lawn::gameScene == SCENE_LEVEL_INTRO &&
        !mCutScene->IsSurvivalRepick();
    const auto waterSampleNs = waterUsesVisual ? aVisualNowNs : static_cast<std::int64_t>(mLevelTimeNs);
    const auto waterDeltaNs = waterUsesVisual ? Sexy::gUpdateIntervalNs : aLevelDeltaNs;
    auto& particles = *Effects::particles;
    if (mPoolSparklyParticleID != PARTICLECLUSTERID_NULL)
        particles.UpdateOwned(mPoolSparklyParticleID, waterSampleNs, waterDeltaNs);
    if (mTutorialParticleID != PARTICLECLUSTERID_NULL)
        particles.UpdateOwned(mTutorialParticleID, mLevelTimeNs, aLevelDeltaNs);
    for (auto& ice : mIceParticleID)
        if (ice != PARTICLECLUSTERID_NULL)
            particles.UpdateOwned(ice, mLevelTimeNs, aLevelDeltaNs);
    Effects::UpdateAt(aVisualNowNs, static_cast<std::int64_t>(mLevelTimeNs), waterSampleNs,
        Sexy::gUpdateIntervalNs, aLevelDeltaNs, waterDeltaNs);
	// The opening title starts during the intro, before the battle clock runs.
	mAdvice->Update(mAdvice->mMessageStyle == MessageStyle::MESSAGE_STYLE_HOUSE_NAME
		? aVisualNowNs : static_cast<std::int64_t>(mLevelTimeNs));
	UpdateTutorial();

    if (mShakeCounter.mEndNs > 0) UpdateScreenShake();
	if (mCoinBankFadeCount.mEndNs > 0 && App::GetDialog(Dialogs::DIALOG_PURCHASE_PACKET_SLOT))
	{
		mCoinBankFadeCount.Pause(mBoardUiTimeNs, Sexy::gUpdateIntervalNs);
	}
	UpdateLayers();

	if (mTimeStopEnd.Pending(mBoardUiTimeNs))
		return;

	Sexy::AdvanceLegacyClock(mEffectTimeNs, Sexy::gUpdateIntervalNs);
	if (StageHasPool() && mIceTrapCounter.Due(mFieldTimeNs) && Lawn::gameScene != GameScenes::SCENE_ZOMBIES_WON && !mCutScene->IsSurvivalRepick())
	{
        // First intro uses Visual; combat and retained/reloaded boards use Board.
        Lawn::poolEffect->PoolEffectUpdate(waterSampleNs, waterDeltaNs);
	}

	if (!(Lawn::IsSurvivalMode() && Lawn::gameScene == GameScenes::SCENE_LEVEL_INTRO))
	{
		UpdateGridItems();

		UpdateFwoosh();
	}
	UpdateGame(aLevelDeltaNs);
	UpdateFog();
	mChallenge->Update(aLevelDeltaNs);
	UpdateLevelEndSequence();
	mPrevMouseX = App::widgetManager->mLastMouseX;
	mPrevMouseY = App::widgetManager->mLastMouseY;
}

//0x416080
// GOTY @Patoke: 0x418940
void Board::UpdateLayers()
{
	if (mWidgetManager)
	{
		mWidgetManager->MarkAllDirty();

		for (DialogList::iterator anIter = App::dialogList.begin(); anIter != App::dialogList.end(); ++anIter)
		{
			Dialog* aDialog = *anIter;
			mWidgetManager->BringToFront(aDialog);
			aDialog->MarkDirty();
		}
	}
}

//0x416110
bool Board::RowCanHaveZombies(int theRow)
{
	if (theRow < 0 || theRow >= MAX_GRID_SIZE_Y)
		return false;

	return (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_RESODDED && theRow <= 4) || mPlantRow[theRow] != PlantRowType::PLANTROW_DIRT;
}

//0x416140
void Board::DrawIce(Graphics* g, int theGridY)
{
	// Survival repick also starts timers on empty rows; their sentinel is not an ice cap.
	if (mIceTimer[theGridY].Due(mFieldTimeNs) || mIceMinX[theGridY] == BOARD_ICE_START)
		return;

	int aPosY = GridToPixelY(8, theGridY) + 20;
	int aHeight = Sexy::IMAGE_ICE->mHeight;
	int aWidth = Sexy::IMAGE_ICE->mWidth;
	int anAlpha = ClampInt(255 * mIceTimer[theGridY].Ticks(mFieldTimeNs) / 10, 0, 255);
	if (anAlpha < 255)
	{
		g->mColorizeImages = true;
		g->mColor = Color(255, 255, 255, anAlpha);
	}

	int aBeginningX = mIceMinX[theGridY] + 13, aDeltaX;
	for (int aPosX = aBeginningX; aPosX < BOARD_WIDTH; aPosX += aDeltaX)
	{
		if (aPosX == aBeginningX)
		{
			aDeltaX = (BOARD_WIDTH - aBeginningX) % aWidth;
			if (!aDeltaX) aDeltaX = aWidth;
		}
		else aDeltaX = aWidth;
		Rect aRepeatSrcRect(aWidth - aDeltaX, 0, aDeltaX, aHeight);
		Rect aRepeatDstRect(aPosX, aPosY, aDeltaX, aHeight);
		g->DrawImage(Sexy::IMAGE_ICE, aRepeatDstRect, aRepeatSrcRect);
	}
	g->DrawImage(Sexy::IMAGE_ICE_CAP, mIceMinX[theGridY], aPosY);
	g->mColorizeImages = false;
}

//0x416290
// 背景贴图表（每帧热路径）：BackgroundType → 运行期装载全局地址（Image* const*），
//（已并入 kBackgrounds）


void Board::DrawBackdrop(Graphics* g)
{
	Image* aBgImage = nullptr;
	int aBgType = (int)mBackground;
	if ((unsigned)aBgType < (unsigned)(sizeof(kBackgrounds) / sizeof(kBackgrounds[0])))
	{
		aBgImage = kBackgrounds[aBgType].mTopImage ? *kBackgrounds[aBgType].mTopImage : nullptr;
	}
	else
	{
		TOD_ASSERT(false);
	}

	if (App::screenBounds.mWidth > BOARD_WIDTH)
	{
		const Rect& aBounds = App::screenBounds;
		const int aLeft = aBounds.mX - mX;
		const int aTop = aBounds.mY - mY;
		const bool aUnsodded =
			(mLevel >= 1 && mLevel <= 4 && Lawn::IsFirstTimeAdventureMode()) ||
			Lawn::gameMode == GameMode::GAMEMODE_LIMBO_RESODDED;
		Image* aBaseImage = aUnsodded ? Sexy::IMAGE_BACKGROUND1UNSODDED : aBgImage;
		const bool aGarden = aBaseImage &&
			(aBaseImage == Sexy::IMAGE_BACKGROUND_MUSHROOMGARDEN ||
			 aBaseImage == Sexy::IMAGE_BACKGROUND_GREENHOUSE ||
			 aBaseImage == Sexy::IMAGE_AQUARIUM1);
		const int aBaseX = aGarden ? (BOARD_WIDTH - aBaseImage->mWidth) / 2 : -BOARD_OFFSET;
		const Image* aBaseMemory = aBaseImage;
		// Skip the full-screen underlay only when an already committed, opaque
		// backdrop overwrites it completely. Unknown alpha and camera gaps retain it.
		const bool aCovered = aBaseMemory && !aBaseMemory->mBitsChanged &&
			!aBaseMemory->mPendingDecoded && !aBaseMemory->mHasAlpha && !aBaseMemory->mHasTrans &&
			g->mDrawMode == Graphics::DRAWMODE_NORMAL &&
			(!g->mColorizeImages || g->mColor.mAlpha == 255) &&
			g->mScaleX == 1.0f && g->mScaleY == 1.0f &&
			aLeft >= aBaseX && aLeft + aBounds.mWidth <= aBaseX + aBaseImage->mWidth &&
			aTop >= 0 && aTop + aBounds.mHeight <= aBaseImage->mHeight;
		if (!aCovered)
		{
			Graphics background(*g);
			background.mColor = Color::Black;
			background.FillRect(aLeft, aTop, aBounds.mWidth, aBounds.mHeight);
		}
	}

	if (mLevel == 1 && Lawn::IsFirstTimeAdventureMode())
	{
		g->DrawImage(Sexy::IMAGE_BACKGROUND1UNSODDED, -BOARD_OFFSET, 0);
		int aWidth = TodAnimateCurve(0, 1000, mSodPosition, 0, Sexy::IMAGE_SOD1ROW->mWidth, Curves::Linear);
		Rect aSrcRect(0, 0, aWidth, Sexy::IMAGE_SOD1ROW->mHeight);
		g->DrawImage(Sexy::IMAGE_SOD1ROW, 239 - BOARD_OFFSET, 265, aSrcRect);
	}
	else if (((mLevel == 2 || mLevel == 3) && Lawn::IsFirstTimeAdventureMode()) || Lawn::gameMode == GameMode::GAMEMODE_LIMBO_RESODDED)
	{
		g->DrawImage(Sexy::IMAGE_BACKGROUND1UNSODDED, -BOARD_OFFSET, 0);
		g->DrawImage(Sexy::IMAGE_SOD1ROW, 239 - BOARD_OFFSET, 265);
		int aWidth = TodAnimateCurve(0, 1000, mSodPosition, 0, Sexy::IMAGE_SOD3ROW->mWidth, Curves::Linear);
		Rect aSrcRect(0, 0, aWidth, Sexy::IMAGE_SOD3ROW->mHeight);
		g->DrawImage(Sexy::IMAGE_SOD3ROW, 235 - BOARD_OFFSET, 149, aSrcRect);
	}
	else if (mLevel == 4 && Lawn::IsFirstTimeAdventureMode())
	{
		g->DrawImage(Sexy::IMAGE_BACKGROUND1UNSODDED, -BOARD_OFFSET, 0);
		g->DrawImage(Sexy::IMAGE_SOD3ROW, 235 - BOARD_OFFSET, 149);
		int aWidth = TodAnimateCurve(0, 1000, mSodPosition, 0, 773, Curves::Linear);
		Rect aSrcRect(232, 0, aWidth, Sexy::IMAGE_BACKGROUND1->mHeight);
		g->DrawImage(Sexy::IMAGE_BACKGROUND1, 232 - BOARD_OFFSET, 0, aSrcRect);
	}
	else if (aBgImage)
	{
		if (aBgImage == Sexy::IMAGE_BACKGROUND_MUSHROOMGARDEN || aBgImage == Sexy::IMAGE_BACKGROUND_GREENHOUSE || aBgImage == Sexy::IMAGE_AQUARIUM1)
		{
			// Centered extensions retain the original garden's 800-pixel core.
			g->DrawImage(aBgImage, (BOARD_WIDTH - aBgImage->mWidth) / 2, 0);
		}
		else
		{
			g->DrawImage(aBgImage, -BOARD_OFFSET, 0);
		}
	}

	if (Lawn::gameScene == GameScenes::SCENE_ZOMBIES_WON)
	{
		DrawHouseDoorBottom(g);
	}
	if (StageHasPool())
	{
		Lawn::poolEffect->PoolEffectDraw(g, StageIsNight());
	}
	if (mTutorialState == TutorialState::TUTORIAL_LEVEL_1_PLANT_PEASHOOTER)
	{
		Graphics aClipG(*g);
		aClipG.mColorizeImages = true;
		aClipG.mColor = GetFlashingColorNs(mLevelTimeNs, 750'000'000);
		aClipG.DrawImage(Sexy::IMAGE_SOD1ROW, 239 - BOARD_OFFSET, 265);
		aClipG.mColorizeImages = false;
	}
	mChallenge->DrawBackdrop(g);
	if (Lawn::gameScene == GameScenes::SCENE_LEVEL_INTRO && StageHasGraveStones())
	{
		g->DrawImage(Sexy::IMAGE_NIGHT_GRAVE_GRAPHIC, 1092, 40);
	}
}

struct BossLegDrawRows
{
	int mBack = 1;
	int mFront = 3;
};

static BossLegDrawRows GetBossLegDrawRows(Zombie& theBoss)
{
	BossLegDrawRows aRows;
	if (!theBoss.IsDeadOrDying() && theBoss.mZombiePhase == PHASE_BOSS_STOMPING)
	{
		const auto* aReanim = theBoss.BodyReanim();
		const auto aPhaseNs = aReanim->SamplePlayback().phaseNs;
		if (aPhaseNs > aReanim->mPeriodNs / 4 && aPhaseNs < aReanim->mPeriodNs - aReanim->mPeriodNs / 4)
		{
			if (theBoss.mBoss->mTargetRow == 1)
				aRows.mBack = 2;
			else if (theBoss.mBoss->mTargetRow == 3)
				aRows.mFront = 4;
		}
	}
	return aRows;
}

static void DrawBoardPlant(Plant& thePlant, Graphics* g, std::int64_t theNow, Plant* backShell)
{
	if (thePlant.mVisible)
	{
		ActorDrawScope translation(*g, thePlant.mX, thePlant.mY);
		thePlant.DrawInCell(theNow, g, backShell);
	}
}

static void DrawBoardZombie(Board& theBoard, Zombie& theZombie, Graphics* g)
{
	const auto aNow = theZombie.IsOnBoard() ? static_cast<std::int64_t>(theBoard.mLevelTimeNs) :
		Effects::animations->mVisualTimeNs;
	if (theZombie.mVisible)
	{
		ActorDrawScope translation(*g, theZombie.mX, theZombie.mY);
		theZombie.Draw(aNow, g);
	}
}

static void DrawBoardBossPart(Zombie& theBoss, Graphics* g, std::int64_t theNow, BossPart thePart)
{
	if (theBoss.mVisible)
	{
		ActorDrawScope translation(*g, theBoss.mX, theBoss.mY);
		theBoss.DrawBossPart(theNow, g, thePart);
	}
}

static void DrawBoardBossBody(Zombie& theBoss, Graphics* g, std::int64_t theNow)
{
	if (!theBoss.mVisible)
		return;

	ActorDrawScope translation(*g, theBoss.mX, theBoss.mY);
	theBoss.DrawBossPart(theNow, g, BOSS_PART_BACK_LEG);
	if (theBoss.IsDeadOrDying())
		theBoss.DrawBossPart(theNow, g, BOSS_PART_BACK_ARM);
	theBoss.DrawBossPart(theNow, g, BOSS_PART_FRONT_LEG);
	theBoss.DrawBossPart(theNow, g, BOSS_PART_MAIN);
	if (!theBoss.IsDeadOrDying())
		theBoss.DrawBossPart(theNow, g, BOSS_PART_BACK_ARM);
}

static void DrawBoardZombieShadow(Zombie& theZombie, Graphics* g)
{
	if (theZombie.mVisible)
	{
		ActorDrawScope translation(*g, theZombie.mX, theZombie.mY);
		theZombie.DrawShadow(g);
	}
}

static void DrawBoardSeedBankParticle(Board& theBoard, TodParticleCluster& theParticle, Graphics* g, std::int64_t theNow)
{
	Graphics aBankGraphics(*g);
	aBankGraphics.Translate(App::screenBounds.mX, 0);
	theParticle.Draw(&aBankGraphics, theNow);
}

static void DrawBoardPickup(Board& board, Pickup& thePickup, unsigned slot, Graphics* g)
{
    if (thePickup.mVisible)
        thePickup.Draw(&board, g, slot);
}

static void DrawBoardParticle(Board& theBoard, TodParticleCluster& theParticle, Graphics* g)
{
	const auto aEffect = theParticle.mEffectType;
	const bool aUseVisualClock = theParticle.mIsAttachment ||
		(aEffect == PARTICLE_POOL_SPARKLY && theBoard.mPoolIntroVisual &&
		 Lawn::gameScene == SCENE_LEVEL_INTRO && !theBoard.mCutScene->IsSurvivalRepick());
	const auto aNow = aUseVisualClock ? Effects::animations->mVisualTimeNs :
		static_cast<std::int64_t>(theBoard.mLevelTimeNs);
	const bool aBankArrow = aEffect == PARTICLE_SEED_PACKET_PICK &&
		Lawn::gameMode != GAMEMODE_LIMBO_ZEN_GARDEN &&
		Lawn::gameMode != GAMEMODE_TREE_OF_WISDOM;
	if (aEffect == PARTICLE_SEED_PACKET_FLASH || aBankArrow)
		DrawBoardSeedBankParticle(theBoard, theParticle, g, aNow);
	else
		theParticle.Draw(g, aNow);
}

template <std::size_t InlineCapacity>
struct BoardDrawSlotStack
{
	std::array<std::uint16_t, InlineCapacity> slots;
	std::uint16_t size = 0;

	void Push(unsigned slot, std::vector<std::uint16_t>& overflow)
	{
		if (size < slots.size())
			slots[size] = static_cast<std::uint16_t>(slot);
		else
		{
			if (size == slots.size())
			{
				if (overflow.capacity() < slots.size() * 2)
					overflow.reserve(slots.size() * 2);
				overflow.assign(slots.begin(), slots.end());
			}
			overflow.push_back(static_cast<std::uint16_t>(slot));
		}
		++size;
	}

	void Append(std::span<const std::uint16_t> source, std::vector<std::uint16_t>& overflow)
	{
		if (source.empty())
			return;
		const auto newSize = size + source.size();
		if (newSize <= slots.size())
			std::copy(source.begin(), source.end(), slots.begin() + size);
		else
		{
			if (size <= slots.size())
			{
				if (overflow.capacity() < newSize)
					overflow.reserve(std::max(newSize, slots.size() * 2));
				overflow.assign(slots.begin(), slots.begin() + size);
			}
			overflow.insert(overflow.end(), source.begin(), source.end());
		}
		size = static_cast<std::uint16_t>(newSize);
	}

	std::span<std::uint16_t> View(std::vector<std::uint16_t>& overflow)
	{
		return {size <= slots.size() ? slots.data() : overflow.data(), size};
	}
};

//0x416880
void Board::DrawGameObjects(Graphics* g)
{
    // Frame-local render commands only. Simulation never indexes projectile slots.
    CollectProjectileDraws();
	constexpr int kCursorTopPosition = 1;
	constexpr int kBossMouthPosition = 2;
	constexpr int kBossBurstPosition = 7;
	const auto& aParticleHolder = *Effects::particles;
	auto& aClusters = aParticleHolder.mClusters;
	auto& aAnimationHolder = *Effects::animations;
	auto& aAnimationPool = aAnimationHolder;
	BoardDrawSlotStack<16> aPendingUmbrellas;
	BoardDrawSlotStack<8> aRaisedArmor;
	BoardDrawSlotStack<16> aDelayedDraws;
	BoardDrawSlotStack<4> aOffLawnCarriers;
	std::optional<std::uint16_t> anUmbrellaStart;
	std::optional<std::uint16_t> aBungeeStart;
	static_assert(PLANT_POOL_CAPACITY + ZOMBIE_POOL_CAPACITY + PARTICLE_EMITTER_CAPACITY <= UINT16_MAX);
	static_assert(GRID_ITEM_POOL_CAPACITY <= 65536);
	struct PlantNeedDraw
	{
		std::uint16_t mSlot;
		PottedPlantNeed mNeed;
	};
	std::array<PlantNeedDraw, PLANT_POOL_CAPACITY> aPlantNeedSlots;
	std::size_t aPlantNeedCount = 0;
	const bool aZenGarden = Lawn::gameMode == GAMEMODE_LIMBO_ZEN_GARDEN;
	const bool aBowlingLevel = Lawn::IsWallnutBowlingLevel();
	const bool aUsePlantCells = !aZenGarden && !aBowlingLevel;
	// Bowling collects reflectors before the row pass, in pool order.
	if (aBowlingLevel)
		for (auto& row : mLooseUmbrellas)
			row.clear();
	struct ForegroundCollectState { std::size_t mCount; bool mChanged; };
	std::array<std::array<ForegroundCollectState, PLANT_FOREGROUND_CACHED_SOURCES>, MAX_GRID_SIZE_Y> aForegroundState;
	std::array<unsigned, MAX_GRID_SIZE_Y> aForegroundUsed{};
	const auto collectOrderedForeground = [](auto& theCaches, auto& theStates, unsigned& theUsed,
		ForegroundSource theSource, auto theDraw)
	{
		const auto aSource = static_cast<unsigned>(theSource);
		const auto aBit = 1u << aSource;
		auto& aState = theStates[aSource];
		if (!(theUsed & aBit))
		{
			aState = {};
			theUsed |= aBit;
		}
		theCaches[aSource].Collect(aState.mCount, aState.mChanged, theDraw);
	};
	const auto collectPlantForeground = [&](ForegroundSource theSource, PlantForegroundPosition thePosition, unsigned theSlot)
	{
		if (!thePosition.IsValid())
			return false;
		const auto aRow = thePosition.mRow;
		collectOrderedForeground(mPlantForegroundDraws[aRow], aForegroundState[aRow], aForegroundUsed[aRow],
			theSource, PlantForegroundDraw{static_cast<std::uint16_t>(thePosition.mPosition), static_cast<std::uint16_t>(theSlot)});
		return true;
	};
	std::array<std::array<ForegroundCollectState, SCREEN_FOREGROUND_CACHED_SOURCES>, kScreenDrawPassCount> aScreenState;
	std::array<unsigned, kScreenDrawPassCount> aScreenUsed{};
	const auto collectScreenForeground = [&](ForegroundSource theSource, ScreenBoardPosition thePosition, unsigned theSlot)
	{
		if (!thePosition.IsValid())
			return false;
		const auto aPass = static_cast<unsigned>(thePosition.mPass);
		collectOrderedForeground(mScreenForegroundDraws[aPass], aScreenState[aPass], aScreenUsed[aPass],
			theSource, ScreenForegroundDraw{thePosition.mPosition, static_cast<std::uint16_t>(theSlot)});
		return true;
	};
	std::array<std::array<ForegroundCollectState, SCREEN_FOREGROUND_CACHED_SOURCES>, MAX_GRID_SIZE_Y> aPostFlightState;
	std::array<unsigned, MAX_GRID_SIZE_Y> aPostFlightUsed{};
	const auto collectPostFlight = [&](ForegroundSource theSource, PostFlightDrawPosition thePosition, unsigned theSlot)
	{
		if (!thePosition.IsValid())
			return false;
		const auto aRow = thePosition.mRow;
		collectOrderedForeground(mPostFlightDraws[aRow], aPostFlightState[aRow], aPostFlightUsed[aRow],
			theSource, PostFlightForegroundDraw{static_cast<std::uint16_t>(thePosition.mPosition), static_cast<std::uint16_t>(theSlot)});
		return true;
	};
	std::array<std::array<ForegroundCollectState, SCREEN_FOREGROUND_CACHED_SOURCES>, MAX_GRID_SIZE_Y> aZombieForegroundState;
	std::array<unsigned, MAX_GRID_SIZE_Y> aZombieForegroundUsed{};
	const auto collectZombieForeground = [&](ForegroundSource theSource, ZombieForegroundPosition thePosition, unsigned theSlot)
	{
		if (!thePosition.IsValid())
			return false;
		const auto aRow = thePosition.mRow;
		collectOrderedForeground(mZombieForegroundDraws[aRow], aZombieForegroundState[aRow], aZombieForegroundUsed[aRow],
			theSource, ZombieForegroundDraw{static_cast<std::uint16_t>(thePosition.mPosition), static_cast<std::uint16_t>(theSlot)});
		return true;
	};
	std::array<std::array<ForegroundCollectState, SCREEN_FOREGROUND_CACHED_SOURCES>, MAX_GRID_SIZE_Y> anApproachState;
	std::array<unsigned, MAX_GRID_SIZE_Y> anApproachUsed{};
	const auto collectApproach = [&](ForegroundSource theSource, LawnApproachPosition thePosition, unsigned theSlot)
	{
		if (!thePosition.IsValid())
			return false;
		const auto aRow = thePosition.mRow;
		collectOrderedForeground(mApproachDraws[aRow], anApproachState[aRow], anApproachUsed[aRow], theSource,
			LawnApproachDraw{static_cast<std::uint16_t>(thePosition.mPosition), static_cast<std::uint16_t>(theSlot)});
		return true;
	};
	std::array<std::array<ForegroundCollectState, SCREEN_FOREGROUND_CACHED_SOURCES>, GroundDrawPosition::kPassCount> aGroundState;
	std::array<unsigned, GroundDrawPosition::kPassCount> aGroundUsed{};
	const auto collectGround = [&](ForegroundSource theSource, GroundDrawPosition thePosition, unsigned theSlot)
	{
		if (!thePosition.IsValid())
			return false;
		const auto aPass = thePosition.mPass;
		collectOrderedForeground(mGroundDraws[aPass], aGroundState[aPass], aGroundUsed[aPass], theSource,
			GroundDraw{static_cast<std::uint16_t>(thePosition.mPosition), static_cast<std::uint16_t>(theSlot)});
		return true;
	};
	std::array<std::array<ForegroundCollectState, SCREEN_FOREGROUND_CACHED_SOURCES>, kBoardBoundaryPassCount> aBoundaryState;
	std::array<unsigned, kBoardBoundaryPassCount> aBoundaryUsed{};
	const auto collectBoundary = [&](ForegroundSource theSource, BoardBoundaryPosition thePosition, unsigned theSlot)
	{
		const auto aPass = static_cast<unsigned>(thePosition.mPass);
		collectOrderedForeground(mBoundaryDraws[aPass], aBoundaryState[aPass], aBoundaryUsed[aPass], theSource,
			BoundaryDraw{thePosition.mPosition, static_cast<std::uint16_t>(theSlot)});
	};
	const auto collectForeground = [&](ForegroundSource theSource, const BoardDrawPlacement& thePlacement, unsigned theSlot)
	{
		using Stage = BoardDrawPlacement::Stage;
		const auto aPass = thePlacement.mPass;
		const auto aPosition = static_cast<unsigned>(thePlacement.mPosition);
		switch (thePlacement.mStage)
		{
		case Stage::Boundary:
			collectBoundary(theSource, {static_cast<BoardBoundaryPass>(aPass), thePlacement.mPosition}, theSlot);
			break;
		case Stage::Ground: collectGround(theSource, {aPass, aPosition}, theSlot); break;
		case Stage::Approach: collectApproach(theSource, {aPass, aPosition}, theSlot); break;
		case Stage::Plant: collectPlantForeground(theSource, {aPass, aPosition}, theSlot); break;
		case Stage::Zombie: collectZombieForeground(theSource, {aPass, aPosition}, theSlot); break;
		case Stage::PostFlight: collectPostFlight(theSource, {aPass, aPosition}, theSlot); break;
		case Stage::Screen:
			collectScreenForeground(theSource, {static_cast<ScreenDrawPass>(aPass), thePlacement.mPosition}, theSlot);
			break;
		}
	};
	const auto collectAnimation = [&](unsigned aSlot, ForegroundSource source, ForegroundSource impactSource)
	{
		const auto* aReanimation = &aAnimationPool[aSlot];
		const auto aRow = aReanimation->mBoardDrawRowOrScreenPass;
		switch (aReanimation->mBoardDrawPhase)
		{
		case ReanimationDrawPhase::Ground:
			collectGround(source, {aRow, static_cast<unsigned>(aReanimation->mDrawPosition)}, aSlot);
			break;
		case ReanimationDrawPhase::ScreenForeground:
			collectScreenForeground(source,
				{static_cast<ScreenDrawPass>(aRow), aReanimation->mDrawPosition}, aSlot);
			break;
		case ReanimationDrawPhase::ProjectileImpact:
			collectPostFlight(impactSource, {aRow, 1}, aSlot);
			break;
		case ReanimationDrawPhase::PostFlight:
			collectPostFlight(source,
				{aRow, static_cast<unsigned>(aReanimation->mDrawPosition)}, aSlot);
			break;
		case ReanimationDrawPhase::LawnApproach:
			collectApproach(source,
				{aRow, static_cast<unsigned>(aReanimation->mDrawPosition)}, aSlot);
			break;
		case ReanimationDrawPhase::PlantForeground:
			collectPlantForeground(source,
				{aRow, static_cast<unsigned>(aReanimation->mDrawPosition)}, aSlot);
			break;
		case ReanimationDrawPhase::Boundary:
			collectBoundary(source,
				{static_cast<BoardBoundaryPass>(aRow), aReanimation->mDrawPosition}, aSlot);
			break;
		case ReanimationDrawPhase::ZombieForeground:
		{
			const auto aPosition = static_cast<unsigned>(aReanimation->mDrawPosition);
			const auto aSource = aPosition > ZombieForegroundPosition::kDrop && aPosition <= ZombieForegroundPosition::kLastFixedEffect ?
				impactSource : source;
			collectZombieForeground(aSource, {aRow, aPosition}, aSlot);
			break;
		}
		}
	};
	const auto collectOffLawnZombie = [&](unsigned thePosition, unsigned theSlot)
	{
		collectBoundary(ForegroundSource::Zombie,
			{BoardBoundaryPass::OffLawnBeforeOverlay, static_cast<int>(thePosition)}, theSlot);
	};
	for (const auto& aShadow : mIrregularProjectileShadows)
		collectForeground(ForegroundSource::ProjectileShadow, aShadow.mPlacement, aShadow.mSlot);
	const auto queueRaisedArmor = [&](Plant& thePlant, std::uint16_t theSlot)
	{
		if ((PlantFlagsOf(thePlant.mSeedType) & PlantFlags::RaisedItems) &&
			thePlant.mIsOnBoard && thePlant.DrawMagnetItemsOnTop())
		{
			aRaisedArmor.Push(theSlot, mRaisedArmorOverflow);
			const auto aSlots = aRaisedArmor.View(mRaisedArmorOverflow);
			const auto aTail = aSlots.end() - 1;
			// Cells are visited by row and column. Lawn-top ties still use pool-slot order.
			const auto aPosition = std::lower_bound(aSlots.begin(), aTail, theSlot);
			std::move_backward(aPosition, aTail, aSlots.end());
			*aPosition = theSlot;
		}
	};
	const auto plantIsInAir = [](const Plant& thePlant)
	{
		return thePlant.mState == STATE_SQUASH_RISING || thePlant.mState == STATE_SQUASH_FALLING ||
			thePlant.mState == STATE_SQUASH_DONE_FALLING;
	};
	const auto zombieDrawsInRow = [](const Zombie& theZombie)
	{
		return static_cast<unsigned>(theZombie.mRow) < MAX_GRID_SIZE_Y &&
			theZombie.mZombieType != ZOMBIE_BUNGEE && theZombie.mZombieType != ZOMBIE_BOSS &&
			theZombie.mSceneDrawSlot == ZombieSceneDrawSlot::None;
	};

	{
		Plant* aPlant = nullptr;
		for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
		{
			if (!BoardState::plants.IsAllocated(poolSlot))
				continue;
			aPlant = &BoardState::plants[poolSlot];
			if (IsPlantDeadAt(poolSlot)) continue;
			if (aPlant->mOnBungeeState != NOT_ON_BUNGEE)
				continue;
			if (aPlant->mSleepingReanimID != REANIMATIONID_NULL)
			{
				// Sleeping animations are attachments. Keep their ordering separate from free effects.
				auto* sleep = Effects::ReanimationTryToGet(aPlant->mSleepingReanimID);
				if (sleep)
					collectAnimation(aAnimationPool.IndexOf(sleep), ForegroundSource::Sleep, ForegroundSource::Sleep);
			}
			// Airborne squash and reflecting umbrellas in ordinary cells are handled in the row pass.
			if (!aPlant->mVisible || (aUsePlantCells && !aPlant->IsSquished()))
				continue;
			const auto aSlot = static_cast<std::uint16_t>(PlantSlotOf(aPlant));
			queueRaisedArmor(*aPlant, aSlot);
			const unsigned aDrawRow = aPlant->mRow;
			if (aPlant->IsSquished() && aDrawRow < MAX_GRID_SIZE_Y)
			{
				collectApproach(ForegroundSource::Plant, {aDrawRow, LawnApproachPosition::kSquishedPlant}, aSlot);
			}
			else if (aBowlingLevel && !aZenGarden && aDrawRow < MAX_GRID_SIZE_Y && aPlant->mState == STATE_UMBRELLA_REFLECTING)
			{
				mLooseUmbrellas[aDrawRow].push_back(aSlot);
			}
			else if (aDrawRow < MAX_GRID_SIZE_Y && plantIsInAir(*aPlant))
			{
				collectPostFlight(ForegroundSource::Plant, {aDrawRow, PostFlightDrawPosition::kRowEffect}, aSlot);
			}
			else
			{
				collectForeground(ForegroundSource::Plant, aPlant->DrawPlacement(), aSlot);
			}
			if (aZenGarden && aPlant->mPottedPlantIndex != -1)
			{
				auto& aGarden = *Lawn::zenGarden;
				const auto aNeed = aGarden.GetPlantsNeed(aGarden.PottedPlantFromIndex(aPlant->mPottedPlantIndex));
				if (aNeed != PLANTNEED_NONE)
				{
					collectForeground(ForegroundSource::PlantNeed,
						BoardDrawPlacement::LawnRow(0, BoardDrawPlacement::kRowEffect + mY), static_cast<unsigned>(aPlantNeedCount));
					aPlantNeedSlots[aPlantNeedCount++] = {aSlot, aNeed};
				}
			}
		}
	}
	unsigned aVisibleBossCount = 0;
	if (ZombieIndex::bossCount > 1)
	{
		for (const auto poolSlot : BossZombieSlots())
		{
			const auto& aBoss = BoardState::zombies[poolSlot];
			if (aBoss.mVisible && !IsZombieDeadAt(poolSlot) && ++aVisibleBossCount == 2)
				break;
		}
	}
	const bool aLayerBossBodies = aVisibleBossCount > 1;
	for (unsigned i = 0; i < ZombieIndex::bossCount; ++i)
	{
		const auto aSlot = ZombieIndex::bosses[i];
		auto* aZombie = ZombieAtSlot(aSlot);
		if (IsZombieDeadAt(aSlot))
			continue;
		using Position = ZombieForegroundPosition;
		// Concurrent bosses share the main-body pass. Slot order places each
		// complete body over the preceding one, even across different poses.
		if (!aLayerBossBodies)
		{
			const auto aLegRows = GetBossLegDrawRows(*aZombie);
			collectZombieForeground(ForegroundSource::BossBackLeg, {static_cast<unsigned>(aLegRows.mBack), Position::kBossBody}, aSlot);
			collectZombieForeground(ForegroundSource::BossFrontLeg, {static_cast<unsigned>(aLegRows.mFront), Position::kBossBody}, aSlot);
			collectZombieForeground(ForegroundSource::BossBackArm, {aZombie->IsDeadOrDying() ? 1u : 4u, Position::kBossBackArm}, aSlot);
		}
		collectZombieForeground(ForegroundSource::BossMain, {4, Position::kBossBody}, aSlot);
		if (const auto* aBall = Effects::ReanimationTryToGet(aZombie->mBoss->mBossFireBallReanimID))
		{
			if (aBall->mLoopType == REANIM_LOOP)
			{
				collectPostFlight(ForegroundSource::RollingBossBall,
					{static_cast<unsigned>(aZombie->mBoss->mFireballRow), PostFlightDrawPosition::kRowEffect}, aSlot);
			}
			else if (static_cast<unsigned>(aZombie->mRow) <= MAX_GRID_SIZE_Y)
				collectScreenForeground(ForegroundSource::FormingBossBall,
					{ScreenDrawPass::LawnTop, aZombie->mRow * RENDER_LAYER_ROW_OFFSET + kBossMouthPosition}, aSlot);
		}
	}
	for (const auto aSlot : ZombieIndex::specialDraws)
	{
		auto* aZombie = ZombieAtSlot(aSlot);
		if (IsZombieDeadAt(aSlot) || zombieDrawsInRow(*aZombie))
			continue;
		const auto aRow = static_cast<unsigned>(aZombie->mRow);
		if (aRow <= GroundDrawPosition::kTail && aZombie->HasShadow())
			collectGround(ForegroundSource::ZombieShadow, {aRow, GroundDrawPosition::kShadow}, aSlot);
		if (aZombie->mZombieType == ZOMBIE_BUNGEE && aRow <= MAX_GRID_SIZE_Y)
		{
			if (aRow < MAX_GRID_SIZE_Y && aZombie->HasBungeeTarget())
				collectPostFlight(ForegroundSource::BungeeTarget, {aRow, 1}, aSlot);
			switch (aZombie->mBungee.mBungeeDrawPhase)
			{
			case BungeeDrawPhase::StreetPreview:
				collectGround(ForegroundSource::Zombie, {0, 0}, aSlot);
				break;
			case BungeeDrawPhase::Grave:
				if (aRow == MAX_GRID_SIZE_Y)
					collectOffLawnZombie(LawnApproachPosition::kBungee, aSlot);
				else
					collectApproach(ForegroundSource::Zombie, {aRow, LawnApproachPosition::kBungee}, aSlot);
				break;
			case BungeeDrawPhase::Drop:
				if (aRow == MAX_GRID_SIZE_Y)
					collectOffLawnZombie(RENDER_LAYER_ZOMBIE - RENDER_LAYER_LAWN + ZombieForegroundPosition::kDrop, aSlot);
				else
					collectZombieForeground(ForegroundSource::Zombie, {aRow, ZombieForegroundPosition::kDrop}, aSlot);
				break;
			case BungeeDrawPhase::CarryingPlant:
				if (aRow == MAX_GRID_SIZE_Y && aZombie->mVisible)
					aOffLawnCarriers.Push(aSlot, mOffLawnCarrierOverflow);
				// Zombies inside the lawn are collected during their row traversal.
				break;
			case BungeeDrawPhase::Repelled:
				collectScreenForeground(ForegroundSource::Zombie, {ScreenDrawPass::LawnTop, kBossMouthPosition}, aSlot);
				break;
			}
		}
		else if (aZombie->mSceneDrawSlot == ZombieSceneDrawSlot::HouseEntrance)
			collectZombieForeground(ForegroundSource::Zombie, {kZombieHouseEntranceRow, 0}, aSlot);
		else if (aZombie->mSceneDrawSlot <= ZombieSceneDrawSlot::StreetLast)
			collectApproach(ForegroundSource::Zombie, {0, 2 * static_cast<unsigned>(aZombie->mSceneDrawSlot)}, aSlot);
		else if (aZombie->mSceneDrawSlot == ZombieSceneDrawSlot::StreetBobsled)
			collectApproach(ForegroundSource::Zombie, {0, LawnApproachPosition::kGrave}, aSlot);
		else if (aZombie->mSceneDrawSlot == ZombieSceneDrawSlot::Chimney)
			collectApproach(ForegroundSource::Zombie, {0, LawnApproachPosition::kChimney}, aSlot);
		else if (aRow == MAX_GRID_SIZE_Y)
			collectOffLawnZombie(RENDER_LAYER_ZOMBIE - RENDER_LAYER_LAWN + ZombieForegroundPosition::kDrop, aSlot);
	}
	{
		LawnMower* aMower = nullptr;
		for (unsigned poolSlot = 0; poolSlot < BoardState::lawnMowers.AllocationEnd(); ++poolSlot)
		{
			if (!BoardState::lawnMowers.IsAllocated(poolSlot))
				continue;
			aMower = &BoardState::lawnMowers[poolSlot];
			const auto slot = poolSlot;
			// The intro moves a READY mower. Spare mowers use ROLLING_IN during play.
			if (mLandscapeHud && (aMower->mMowerState == MOWER_ROLLING_IN ||
				(aMower->mMowerState == MOWER_READY && Lawn::gameScene == SCENE_LEVEL_INTRO)))
			{
				collectBoundary(ForegroundSource::LawnMower, {BoardBoundaryPass::BeforeBottomUi, 0}, slot);
				continue;
			}
			const auto aRow = static_cast<unsigned>(aMower->mRow);
			collectPostFlight(ForegroundSource::LawnMower, {aRow, PostFlightDrawPosition::kMower}, slot);
		}
	}
	{
		for (const auto aSlot : aParticleHolder.BoardDrawSlots())
		{
			auto* aParticle = &aClusters[aSlot];
			const auto aRow = aParticle->mBoardDrawRowOrScreenPass;
			const auto aPhase = aParticle->mBoardDrawPhase;
			switch (aPhase)
			{
			case ParticleDrawPhase::Ground:
				collectGround(ForegroundSource::Particle, {aRow, static_cast<unsigned>(aParticle->mDrawPosition)}, aSlot);
				break;
			case ParticleDrawPhase::NutCrumbs:
				if (aParticle->mIsAttachment)
					collectPostFlight(ForegroundSource::Particle, {aRow, 0}, aSlot);
				break;
			case ParticleDrawPhase::ProjectileImpact:
				collectPostFlight(aParticle->mIsAttachment ? ForegroundSource::Particle : ForegroundSource::ImpactParticle,
					{aRow, 1}, aSlot);
				break;
			case ParticleDrawPhase::BossSpitBurst:
				collectScreenForeground(aParticle->mIsAttachment ? ForegroundSource::Particle : ForegroundSource::BossSpitBurst,
					{ScreenDrawPass::LawnTop, aRow * RENDER_LAYER_ROW_OFFSET + kBossBurstPosition}, aSlot);
				break;
			case ParticleDrawPhase::PostFlight:
				collectPostFlight(ForegroundSource::Particle,
					{aRow, static_cast<unsigned>(aParticle->mDrawPosition)}, aSlot);
				break;
			case ParticleDrawPhase::ScreenForeground:
				collectScreenForeground(ForegroundSource::Particle,
					{static_cast<ScreenDrawPass>(aRow), aParticle->mDrawPosition}, aSlot);
				break;
			case ParticleDrawPhase::LawnApproach:
				collectApproach(ForegroundSource::Particle,
					{aRow, static_cast<unsigned>(aParticle->mDrawPosition)}, aSlot);
				break;
			case ParticleDrawPhase::PlantForeground:
				collectPlantForeground(ForegroundSource::Particle,
					{aRow, static_cast<unsigned>(aParticle->mDrawPosition)}, aSlot);
				break;
			case ParticleDrawPhase::Boundary:
				collectBoundary(ForegroundSource::Particle,
					{static_cast<BoardBoundaryPass>(aRow), aParticle->mDrawPosition}, aSlot);
				break;
			case ParticleDrawPhase::ZombieForeground:
			{
				const auto aPosition = static_cast<unsigned>(aParticle->mDrawPosition);
				const bool aFixedEffect = !aParticle->mIsAttachment && aPosition > ZombieForegroundPosition::kDrop &&
					aPosition <= ZombieForegroundPosition::kLastFixedEffect;
				const auto aSource = aFixedEffect ? ForegroundSource::ImpactParticle : ForegroundSource::Particle;
				collectZombieForeground(aSource, {aRow, aPosition}, aSlot);
				break;
			}
			}
		}
	}
	aAnimationHolder.ForEachIndependent([&](unsigned aSlot, Reanimation&) {
		collectAnimation(aSlot, ForegroundSource::Animation, ForegroundSource::ImpactAnimation);
	});
	const bool aShowStinkyHint = aZenGarden && mCursorObject->mCursorType == CURSOR_TYPE_CHOCOLATE &&
		!Lawn::zenGarden->IsStinkyHighOnChocolate();
	{
		for (unsigned aSlot = 0; aSlot < BoardState::gridItems.AllocationEnd(); ++aSlot)
		{
			if (!BoardState::gridItems.IsAllocated(aSlot))
				continue;
			auto* aGridItem = &BoardState::gridItems[aSlot];
			const auto aRow = static_cast<unsigned>(aGridItem->mGridY);
			switch (aGridItem->mGridItemType)
			{
			case GRIDITEM_CRATER:
				if (aRow < MAX_GRID_SIZE_Y)
					collectGround(ForegroundSource::GridItem, {aRow, GroundDrawPosition::kCrater}, aSlot);
				break;
			case GRIDITEM_GRAVESTONE:
				if (aRow < MAX_GRID_SIZE_Y)
					collectApproach(ForegroundSource::GridItem, {aRow, LawnApproachPosition::kTombstone}, aSlot);
				break;
			case GRIDITEM_RAKE:
				if (aRow < MAX_GRID_SIZE_Y)
					collectApproach(ForegroundSource::GridItem, {aRow, LawnApproachPosition::kRake}, aSlot);
				break;
			case GRIDITEM_SCARY_POT:
				if (aRow < MAX_GRID_SIZE_Y)
					collectPlantForeground(ForegroundSource::GridItem, {aRow, 0}, aSlot);
				break;
			case GRIDITEM_IZOMBIE_BRAIN:
				if (aRow < MAX_GRID_SIZE_Y)
				{
					if (aGridItem->mGridItemState == GRIDITEM_STATE_BRAIN_SQUISHED)
						collectApproach(ForegroundSource::GridItem, {aRow, LawnApproachPosition::kGrave}, aSlot);
					else
						collectPlantForeground(ForegroundSource::GridItem, {aRow, 0}, aSlot);
				}
				break;
			case GRIDITEM_LADDER:
				if (aRow < MAX_GRID_SIZE_Y)
					collectPlantForeground(ForegroundSource::GridItem, {aRow, kLadderDrawOffset}, aSlot);
				break;
			case GRIDITEM_PORTAL_CIRCLE:
			case GRIDITEM_PORTAL_SQUARE:
				collectPostFlight(ForegroundSource::GridItem, {aRow, PostFlightDrawPosition::kRowEffect}, aSlot);
				break;
			case GRIDITEM_ZEN_TOOL:
				collectScreenForeground(ForegroundSource::GridItem, {ScreenDrawPass::AboveUi, 0}, aSlot);
				break;
			case GRIDITEM_BRAIN:
				collectScreenForeground(ForegroundSource::GridItem, {ScreenDrawPass::LawnTop, kCursorTopPosition}, aSlot);
				break;
			case GRIDITEM_SQUIRREL:
				// A squirrel has no sprite. Only an attached animation or particle can draw.
				if (aRow < MAX_GRID_SIZE_Y && (aGridItem->mGridItemReanimID != REANIMATIONID_NULL ||
					aGridItem->mGridItemParticleID != PARTICLECLUSTERID_NULL))
					collectApproach(ForegroundSource::GridItem, {aRow, LawnApproachPosition::kSquirrel}, aSlot);
				break;
			case GRIDITEM_STINKY:
			{
				const int aRowPosition = static_cast<int>(aGridItem->mPosY - 30.0f);
				collectForeground(ForegroundSource::GridItem,
					BoardDrawPlacement::LawnRow(0, BoardDrawPlacement::kPlant + aRowPosition), aSlot);
				if (aShowStinkyHint)
					collectForeground(ForegroundSource::StinkyHint,
						BoardDrawPlacement::LawnRow(0, BoardDrawPlacement::kRowEffect + aRowPosition), aSlot);
				break;
			}
			case GRIDITEM_NONE:
				break;
			}
		}
	}
	const bool aBottomUIOverlaysLawn = mTimeStopEnd.Pending(mBoardUiTimeNs) ||
        !(Lawn::gameScene == SCENE_PLAYING || Lawn::gameScene == SCENE_ZOMBIES_WON ||
          mCutScene->IsAfterSeedChooser() || mCutScene->IsInShovelTutorial() ||
          mHelpIndex == ADVICE_CLICK_TO_CONTINUE);
    if (Lawn::gameScene == SCENE_ZOMBIES_WON)
    {
        const bool aRoof = StageHasRoof();
        collectApproach(ForegroundSource::HouseDoorMask,
            {aRoof ? 0u : 3u, aRoof ? LawnApproachPosition::kDoorMaskRoof : LawnApproachPosition::kDoorMaskFlat}, 0);
    }
    const bool aDrawWeather = Lawn::IsStormyNightLevel() || Lawn::gameMode == GAMEMODE_MINIGAME_RAINING_SEEDS;
    const auto drawProjectile = [g](unsigned slot, bool theShadow)
    {
        auto& theProjectile = BoardState::projectiles[slot];
        if (theProjectile.mVisible)
        {
            ActorDrawScope translation(*g, theProjectile.mX, theProjectile.mY);
            if (theShadow)
                theProjectile.DrawShadow(g);
            else
                theProjectile.Draw(g);
        }
    };
    const auto drawProjectileRow = [&](int theRow, bool theShadow)
    {
        const auto& aRows = theShadow ? mProjectileShadowSlots : mProjectileFlightSlots;
        for (const auto poolSlot : aRows[theRow])
        {
            drawProjectile(poolSlot, theShadow);
        }
    };
	if (mCursorPreview)
		collectScreenForeground(ForegroundSource::CursorPreview, {ScreenDrawPass::LawnTop, kCursorTopPosition}, 0);
	const auto finalizeForeground = [](auto& theDraws, const auto& theStates, unsigned theUsed, unsigned& theSources)
	{
		for (auto aMask = theUsed | theSources; aMask; aMask &= aMask - 1)
		{
			const auto aSource = std::countr_zero(aMask);
			auto& aDraws = theDraws[aSource];
			if (!(theUsed & (1u << aSource)))
			{
				aDraws.Rebuild(0);
				continue;
			}
			const auto& aState = theStates[aSource];
			if (aState.mChanged || aState.mCount != aDraws.mSorted.size())
				aDraws.Rebuild(aState.mCount);
		}
		theSources = theUsed;
	};
	for (unsigned aRow = 0; aRow < MAX_GRID_SIZE_Y; ++aRow)
	{
		finalizeForeground(mApproachDraws[aRow], anApproachState[aRow], anApproachUsed[aRow], mApproachSources[aRow]);
		finalizeForeground(mPlantForegroundDraws[aRow], aForegroundState[aRow],
			aForegroundUsed[aRow], mPlantForegroundSources[aRow]);
		finalizeForeground(mZombieForegroundDraws[aRow], aZombieForegroundState[aRow],
			aZombieForegroundUsed[aRow], mZombieForegroundSources[aRow]);
	}
	for (unsigned aPass = 0; aPass < GroundDrawPosition::kPassCount; ++aPass)
	{
		if (aPass < MAX_GRID_SIZE_Y)
		{
			if (mIceTimer[aPass].Pending(mFieldTimeNs))
				collectGround(ForegroundSource::GroundIce, {aPass, GroundDrawPosition::kIce}, aPass);
			if (ZombieIndex::rowCount[false][aPass] || ZombieIndex::rowCount[true][aPass] || !mProjectileShadowSlots[aPass].empty())
				collectGround(ForegroundSource::GroundShadows, {aPass, GroundDrawPosition::kShadow}, aPass);
		}
		finalizeForeground(mGroundDraws[aPass], aGroundState[aPass], aGroundUsed[aPass], mGroundSources[aPass]);
	}
	for (unsigned aPass = 0; aPass < mScreenForegroundDraws.size(); ++aPass)
	{
		finalizeForeground(mScreenForegroundDraws[aPass], aScreenState[aPass], aScreenUsed[aPass], mScreenForegroundSources[aPass]);
	}
	for (unsigned aPass = 0; aPass < kBoardBoundaryPassCount; ++aPass)
	{
		finalizeForeground(mBoundaryDraws[aPass], aBoundaryState[aPass], aBoundaryUsed[aPass], mBoundarySources[aPass]);
	}
	const auto drawPlantNeed = [&](const PlantNeedDraw& theDraw)
	{
		auto* aPlant = PlantAtSlot(theDraw.mSlot);
		if (aPlant->mVisible)
		{
			ActorDrawScope translation(*g, aPlant->mX, aPlant->mY);
			ZenGarden::DrawPlantOverlay(g, theDraw.mNeed);
		}
	};
	const auto aNow = static_cast<std::int64_t>(mLevelTimeNs);
	const auto queueOverlayCandidates = [&](int theRow)
	{
		aDelayedDraws.Append(aParticleHolder.NutCrumbDrawSlots(theRow), mDelayedDrawOverflow);
		if (aPendingUmbrellas.size)
		{
			anUmbrellaStart = aDelayedDraws.size;
			aDelayedDraws.Append(aPendingUmbrellas.View(mPendingUmbrellaOverflow), mDelayedDrawOverflow);
			aPendingUmbrellas.size = 0;
		}
	};
	const auto drawOverlays = [&]
	{
		auto aSlots = aDelayedDraws.View(mDelayedDrawOverflow);
		if (aBungeeStart)
		{
			for (const auto poolSlot : aSlots.subspan(*aBungeeStart))
			{
				auto& aZombie = BoardState::zombies[poolSlot];
				DrawBoardZombie(*this, aZombie, g);
			}
			aSlots = aSlots.first(*aBungeeStart);
			aBungeeStart.reset();
		}
		if (anUmbrellaStart)
		{
			for (const auto poolSlot : aSlots.subspan(*anUmbrellaStart))
			{
				auto& aPlant = BoardState::plants[poolSlot];
				DrawBoardPlant(aPlant, g, aNow, aPlant.BackShellForDraw());
			}
			aSlots = aSlots.first(*anUmbrellaStart);
			anUmbrellaStart.reset();
		}
		for (const auto aSlot : aSlots)
			DrawBoardParticle(*this, aClusters[aSlot], g);
		aDelayedDraws.size = 0;
	};
	const auto drawGridItem = [&](GridItem& theGridItem) { theGridItem.DrawGridItem(*this, g); };
	const auto drawOrderedForeground = [&]<bool IncludeRaisedArmor = false, typename Draw>(
		const auto& theDraws, unsigned aSources, const std::vector<Draw>& aShots,
		std::span<const std::uint16_t> aArmor = {})
	{
		using Source = ForegroundSource;
		constexpr auto aSourceCount = static_cast<unsigned>(Source::Count);
		constexpr auto aProjectileSource = static_cast<unsigned>(Source::Projectile);
		constexpr auto anArmorSource = static_cast<unsigned>(Source::RaisedArmor);
		if (aSources == 0 && aShots.empty() && (!IncludeRaisedArmor || aArmor.empty()))
			return;
		std::array<std::span<const Draw>, aSourceCount> aEntries;
		for (auto aMask = aSources; aMask; aMask &= aMask - 1)
		{
			const auto aSource = std::countr_zero(aMask);
			aEntries[aSource] = theDraws[aSource].mSorted;
		}
		if (!aShots.empty())
		{
			aEntries[aProjectileSource] = aShots;
			aSources |= 1u << aProjectileSource;
		}

		const auto object = [&](unsigned theSource, std::uint16_t theSlot) -> const void*
		{
			switch (static_cast<Source>(theSource))
			{
			case Source::Plant:
			case Source::RaisedArmor: return PlantAtSlot(theSlot);
			case Source::PlantNeed: return PlantAtSlot(aPlantNeedSlots[theSlot].mSlot);
			case Source::GridItem:
			case Source::StinkyHint: return &BoardState::gridItems[theSlot];
			case Source::Particle:
			case Source::ImpactParticle:
			case Source::BossSpitBurst: return &aClusters[theSlot];
			case Source::Zombie:
			case Source::FormingBossBall:
			case Source::RollingBossBall:
			case Source::BungeeTarget:
			case Source::ZombieShadow:
			case Source::BossBackLeg:
			case Source::BossFrontLeg:
			case Source::BossMain:
			case Source::BossBackArm: return ZombieAtSlot(theSlot);
			case Source::LawnMower: return &BoardState::lawnMowers[theSlot];
			case Source::CursorPreview: return mCursorPreview;
			case Source::Animation:
			case Source::ImpactAnimation:
			case Source::Sleep: return &aAnimationPool[theSlot];
			case Source::Pickup: return &BoardState::pickups[theSlot];
			case Source::ProjectileShadow:
			case Source::Projectile: return &BoardState::projectiles[theSlot];
			case Source::GroundIce:
			case Source::GroundShadows:
			case Source::HouseDoorMask:
			case Source::Count: return nullptr;
			}
			return nullptr;
		};
		const auto priorityAtPosition = [](unsigned theSource)
		{
			switch (static_cast<Source>(theSource))
			{
			case Source::GroundIce:
			case Source::GroundShadows:
			case Source::HouseDoorMask:
			case Source::BossBackLeg:
			case Source::BungeeTarget: return 0;
			case Source::BossFrontLeg:
			case Source::FormingBossBall:
			case Source::BossSpitBurst:
			case Source::RollingBossBall:
			case Source::ImpactParticle:
			case Source::ImpactAnimation: return 1;
			case Source::BossMain:
			case Source::BossBackArm: return 2;
			default: return 3;
			}
		};
		const auto comesBefore = [&](unsigned theLeftSource, const Draw& theLeft, unsigned theRightSource, const Draw& aRight)
		{
			if (theLeft.mPosition != aRight.mPosition)
				return theLeft.mPosition < aRight.mPosition;
			if constexpr (Draw::kHasPriority)
			{
				const int aLeftPriority = priorityAtPosition(theLeftSource);
				const int aRightPriority = priorityAtPosition(theRightSource);
				if (aLeftPriority != aRightPriority)
					return aLeftPriority < aRightPriority;
			}
			const auto* aLeftObject = object(theLeftSource, theLeft.mSlot);
			const auto* aRightObject = object(theRightSource, aRight.mSlot);
			if (aLeftObject == aRightObject)
			{
				if (theLeftSource == aProjectileSource)
					return theRightSource == static_cast<unsigned>(Source::ProjectileShadow);
				return theLeftSource == static_cast<unsigned>(Source::RaisedArmor);
			}
			return std::less<const void*>{}(aLeftObject, aRightObject);
		};
		while (aSources || (IncludeRaisedArmor && !aArmor.empty()))
		{
			unsigned aFirst = aSourceCount, aSecond = aSourceCount;
			for (auto aMask = aSources; aMask; aMask &= aMask - 1)
			{
				const auto aSource = static_cast<unsigned>(std::countr_zero(aMask));
				if (aFirst == aSourceCount || comesBefore(aSource, aEntries[aSource].front(), aFirst, aEntries[aFirst].front()))
				{
					aSecond = aFirst;
					aFirst = aSource;
				}
				else if (aSecond == aSourceCount || comesBefore(aSource, aEntries[aSource].front(), aSecond, aEntries[aSecond].front()))
					aSecond = aSource;
			}

			if constexpr (IncludeRaisedArmor)
			{
				while (!aArmor.empty() && (aFirst == aSourceCount ||
					comesBefore(anArmorSource, Draw{0, aArmor.front()}, aFirst, aEntries[aFirst].front())))
				{
					auto* aPlant = PlantAtSlot(aArmor.front());
					if (aPlant->mVisible)
					{
						ActorDrawScope translation(*g, aPlant->mX, aPlant->mY);
						aPlant->DrawMagnetItems(aNow, g);
					}
					aArmor = aArmor.subspan(1);
				}
				if (aFirst == aSourceCount)
					break;
			}

			auto& aRun = aEntries[aFirst];
			const auto aSourceEntries = aRun;
			if (aSecond == aSourceCount && (!IncludeRaisedArmor || aArmor.empty()))
				aRun = {};
			else
			{
				do
				{
					aRun = aRun.subspan(1);
				}
				while (!aRun.empty() &&
					(aSecond == aSourceCount || comesBefore(aFirst, aRun.front(), aSecond, aEntries[aSecond].front())) &&
					(!IncludeRaisedArmor || aArmor.empty() || comesBefore(aFirst, aRun.front(), anArmorSource, Draw{0, aArmor.front()})));
			}
			if (aRun.empty())
				aSources &= ~(1u << aFirst);

			const auto aSlots = aSourceEntries.first(aSourceEntries.size() - aRun.size()) |
				std::views::transform(&Draw::mSlot);
			switch (static_cast<Source>(aFirst))
			{
			case Source::Plant:
				for (const auto poolSlot : aSlots)
				{
					auto& aPlant = BoardState::plants[poolSlot];
					DrawBoardPlant(aPlant, g, aNow, aPlant.BackShellForDraw());
				}
				break;
			case Source::PlantNeed:
				for (const auto aSlot : aSlots)
					drawPlantNeed(aPlantNeedSlots[aSlot]);
				break;
			case Source::GridItem:
				for (const auto poolSlot : aSlots)
				{
					auto& aGridItem = BoardState::gridItems[poolSlot];
					drawGridItem(aGridItem);
				}
				break;
			case Source::StinkyHint:
				for (const auto poolSlot : aSlots)
				{
					auto& aGridItem = BoardState::gridItems[poolSlot];
					aGridItem.DrawChocolateHint(g);
				}
				break;
			case Source::Particle:
			case Source::ImpactParticle:
			case Source::BossSpitBurst:
				for (const auto aSlot : aSlots)
					DrawBoardParticle(*this, aClusters[aSlot], g);
				break;
			case Source::Animation:
			case Source::ImpactAnimation:
			case Source::Sleep:
				for (const auto poolSlot : aSlots)
				{
					auto& anAnimation = aAnimationPool[poolSlot];
					anAnimation.Draw(g);
				}
				break;
			case Source::Pickup:
				for (const auto poolSlot : aSlots)
				{
					auto& aPickup = BoardState::pickups[poolSlot];
					DrawBoardPickup(*this, aPickup, poolSlot, g);
				}
				break;
			case Source::Zombie:
				for (const auto poolSlot : aSlots)
				{
					auto& aZombie = BoardState::zombies[poolSlot];
					DrawBoardZombie(*this, aZombie, g);
				}
				break;
			case Source::FormingBossBall:
			case Source::RollingBossBall:
				for (const auto poolSlot : aSlots)
				{
					auto& aZombie = BoardState::zombies[poolSlot];
					DrawBoardBossPart(aZombie, g, aNow, BOSS_PART_FIREBALL);
				}
				break;
			case Source::BossBackLeg:
			case Source::BossFrontLeg:
			case Source::BossMain:
			case Source::BossBackArm:
			{
				constexpr BossPart kParts[] = {BOSS_PART_BACK_LEG, BOSS_PART_FRONT_LEG, BOSS_PART_MAIN, BOSS_PART_BACK_ARM};
				const auto aPart = kParts[aFirst - static_cast<unsigned>(Source::BossBackLeg)];
				if (aLayerBossBodies && aPart == BOSS_PART_MAIN)
				{
					for (const auto poolSlot : aSlots)
					{
						auto& aZombie = BoardState::zombies[poolSlot];
						DrawBoardBossBody(aZombie, g, aNow);
					}
				}
				else
				{
					for (const auto poolSlot : aSlots)
					{
						auto& aZombie = BoardState::zombies[poolSlot];
						DrawBoardBossPart(aZombie, g, aNow, aPart);
					}
				}
				break;
			}
			case Source::BungeeTarget:
				for (const auto poolSlot : aSlots)
				{
					auto& aZombie = BoardState::zombies[poolSlot];
					aZombie.DrawBungeeTarget(g);
				}
				break;
			case Source::LawnMower:
				for (const auto poolSlot : aSlots)
				{
					auto& aMower = BoardState::lawnMowers[poolSlot];
					aMower.Draw(g);
				}
				break;
			case Source::CursorPreview:
			{
				if (mCursorPreview->mVisible)
				{
					ActorDrawScope translation(*g, mCursorPreview->mX, mCursorPreview->mY);
					mCursorPreview->Draw(g);
				}
				DrawTouchPreviews(g);
				break;
			}
			case Source::Projectile:
				for (const auto poolSlot : aSlots)
				{
					drawProjectile(poolSlot, false);
				}
				break;
			case Source::GroundIce:
				for (const auto aRow : aSlots)
					DrawIce(g, aRow);
				break;
			case Source::GroundShadows:
				for (const auto aRow : aSlots)
				{
					VisitZombieRow(aRow, [&](uint16_t slot) {
						auto* aZombie = ZombieAtSlot(slot);
						if (!IsZombieDeadAt(slot) && zombieDrawsInRow(*aZombie) && aZombie->HasShadow())
							DrawBoardZombieShadow(*aZombie, g);
					});
					drawProjectileRow(aRow, true);
				}
				break;
			case Source::ZombieShadow:
				for (const auto poolSlot : aSlots)
				{
					auto& aZombie = BoardState::zombies[poolSlot];
					DrawBoardZombieShadow(aZombie, g);
				}
				break;
			case Source::ProjectileShadow:
				for (const auto poolSlot : aSlots)
				{
					drawProjectile(poolSlot, true);
				}
				break;
			case Source::HouseDoorMask:
				DrawHouseDoorTop(g);
				break;
			case Source::RaisedArmor:
			case Source::Count:
				break;
			}
		}
	};
	const auto drawBoundaryPass = [&](BoardBoundaryPass thePass)
	{
		const auto aPass = static_cast<unsigned>(thePass);
		drawOrderedForeground(mBoundaryDraws[aPass], mBoundarySources[aPass], mBoundaryProjectiles[aPass]);
	};
	// Widget coordinates stay integral for input. Only the lawn follows the subpixel pan.
	const float screenX = g->mTransX;
	const float lawnX = screenX + (Lawn::gameScene == GameScenes::SCENE_LEVEL_INTRO && mCutScene
		? mCutScene->mCameraOffsetX : 0.0f);
	g->mTransX = lawnX;
	drawBoundaryPass(BoardBoundaryPass::BeforeBackdrop);
	DrawBackdrop(g);
	drawBoundaryPass(BoardBoundaryPass::BeforeBottomUi);
	if (!aBottomUIOverlaysLawn)
	{
		g->mTransX = screenX;
		DrawUIBottom(g);
		g->mTransX = lawnX;
	}
	drawBoundaryPass(BoardBoundaryPass::BeforeGround);
	for (unsigned aPass = 0; aPass < GroundDrawPosition::kPassCount; ++aPass)
		drawOrderedForeground(mGroundDraws[aPass], mGroundSources[aPass], mGroundProjectiles[aPass]);
	for (int aRow = 0; aRow < MAX_GRID_SIZE_Y; ++aRow)
	{
		drawOrderedForeground(mApproachDraws[aRow], mApproachSources[aRow], mApproachProjectileSlots[aRow]);
		// Open only nonempty source ranges. Reflectors found below are for the next pass.
		queueOverlayCandidates(aRow);
		if (aBowlingLevel)
			aPendingUmbrellas.Append(mLooseUmbrellas[aRow], mPendingUmbrellaOverflow);
		if (aUsePlantCells)
		{
			// Layer order is support, contents, shell, flying plant. Resolve the
			// split only once per occupied shell, including two-cell cob cannons.
			Plant* shell = nullptr;
			Plant* inner = nullptr;
			int shellColumn = -1;
			for (auto aMask = PlantIndex::occupied[aRow]; aMask; aMask &= aMask - 1)
			{
				const int aCell = std::countr_zero(aMask);
				const int aCol = MAX_GRID_SIZE_X - 1 - aCell / PLANT_CELL_COUNT;
				const int aLayer = aCell % PLANT_CELL_COUNT;
				if (aCol != shellColumn && (aLayer == PLANT_CELL_NORMAL || aLayer == PLANT_CELL_PUMPKIN))
				{
					shellColumn = aCol;
					shell = PlantIndex::cells[aRow][aCol][PLANT_CELL_PUMPKIN] == PLANT_CELL_NEXT_NONE
						? nullptr : GetPumpkinAt(aCol, aRow);
					inner = shell ? shell->PumpkinContents() : nullptr;
				}
				for (auto aSlot = PlantIndex::cells[aRow][aCol][aLayer]; aSlot != PLANT_CELL_NEXT_NONE;
					aSlot = PlantIndex::next[aSlot])
				{
					auto& aPlant = BoardState::plants[aSlot];
					if (IsPlantDeadAt(aSlot) || !aPlant.mVisible || aPlant.IsSquished() || aPlant.mOnBungeeState != NOT_ON_BUNGEE)
						continue;
					queueRaisedArmor(aPlant, aSlot);
					if (plantIsInAir(aPlant))
						collectPostFlight(ForegroundSource::Plant, {static_cast<unsigned>(aRow), PostFlightDrawPosition::kRowEffect}, aSlot);
					else if (aPlant.mState == STATE_UMBRELLA_REFLECTING)
						aPendingUmbrellas.Push(aSlot, mPendingUmbrellaOverflow);
					else
					{
						Plant* back = nullptr;
						if (aLayer == PLANT_CELL_NORMAL && inner == &aPlant)
							back = shell;
						else if (aLayer == PLANT_CELL_PUMPKIN && !inner && aPlant.mSeedType == SEED_PUMPKINSHELL)
							back = shell ? shell : &aPlant;
						DrawBoardPlant(aPlant, g, aNow, back);
					}
				}
			}
		}
		drawOrderedForeground(mPlantForegroundDraws[aRow], mPlantForegroundSources[aRow], mPlantLaunchProjectileSlots[aRow]);
		VisitZombieRow(aRow, [&](uint16_t aSlot) {
			auto* aZombie = ZombieAtSlot(aSlot);
			if (IsZombieDeadAt(aSlot))
				return;
			if (aZombie->mZombieType == ZOMBIE_BUNGEE)
			{
				if (aZombie->mVisible && aZombie->mBungee.mBungeeDrawPhase == BungeeDrawPhase::CarryingPlant)
				{
					if (!aBungeeStart)
						aBungeeStart = aDelayedDraws.size;
					aDelayedDraws.Push(aSlot, mDelayedDrawOverflow);
				}
			}
			else if (zombieDrawsInRow(*aZombie))
				DrawBoardZombie(*this, *aZombie, g);
		});
		drawOrderedForeground(mZombieForegroundDraws[aRow], mZombieForegroundSources[aRow], mZombieForegroundProjectileSlots[aRow]);
		drawProjectileRow(aRow, false);
		if (aDelayedDraws.size)
			drawOverlays();
		finalizeForeground(mPostFlightDraws[aRow], aPostFlightState[aRow], aPostFlightUsed[aRow], mPostFlightSources[aRow]);
		drawOrderedForeground(mPostFlightDraws[aRow], mPostFlightSources[aRow], mPostFlightProjectileSlots[aRow]);
	}
	drawBoundaryPass(BoardBoundaryPass::OffLawnBeforeOverlay);
	// A reflecting plant in the last lane can enter the pass just beyond the lawn.
	queueOverlayCandidates(MAX_GRID_SIZE_Y);
	if (aOffLawnCarriers.size)
	{
		aBungeeStart = aDelayedDraws.size;
		aDelayedDraws.Append(aOffLawnCarriers.View(mOffLawnCarrierOverflow), mDelayedDrawOverflow);
	}
	if (aDelayedDraws.size)
		drawOverlays();
	drawBoundaryPass(BoardBoundaryPass::OffLawnAfterOverlay);
	const auto drawScreenPass = [&](ScreenDrawPass thePass, std::initializer_list<PickupDrawPhase> thePickupPhases = {})
	{
		const auto aPass = static_cast<unsigned>(thePass);
		auto aSources = mScreenForegroundSources[aPass];
		const auto& aShots = mScreenProjectileSlots[aPass];
		auto& aDraws = mScreenForegroundDraws[aPass];
		if (aSources == 0 && aShots.empty())
		{
			for (const auto aPhase : thePickupPhases)
				for (const auto poolSlot : BoardState::pickups.mDrawSlots[static_cast<unsigned>(aPhase)])
				{
					auto& aPickup = BoardState::pickups[poolSlot];
					DrawBoardPickup(*this, aPickup, poolSlot, g);
				}
			return;
		}
		if (thePickupPhases.size() != 0)
		{
			constexpr auto aPickupSource = static_cast<unsigned>(ForegroundSource::Pickup);
			auto& aCoins = aDraws[aPickupSource].mSorted;
			aCoins.clear();
			// The caller gives phases in draw order. Each bucket is already in slot order.
			for (const auto aPhase : thePickupPhases)
			{
				const auto aPosition = PickupPlacement(aPhase).mPosition;
				for (const auto aSlot : BoardState::pickups.mDrawSlots[static_cast<unsigned>(aPhase)])
					aCoins.push_back({aPosition, aSlot});
			}
			if (!aCoins.empty())
				aSources |= 1u << aPickupSource;
		}
		drawOrderedForeground(aDraws, aSources, aShots);
	};
	const auto aLawnTop = static_cast<unsigned>(ScreenDrawPass::LawnTop);
	drawOrderedForeground.template operator()<true>(mScreenForegroundDraws[aLawnTop],
		mScreenForegroundSources[aLawnTop], mScreenProjectileSlots[aLawnTop], aRaisedArmor.View(mRaisedArmorOverflow));
	if (StageHasFog())
		DrawFog(g);
	drawScreenPass(ScreenDrawPass::Fog, {PickupDrawPhase::FieldCard});
	if (aDrawWeather)
		mChallenge->DrawWeather(g);
	drawScreenPass(ScreenDrawPass::Weather);
	g->mTransX = screenX;
	DrawUICoinBank(g);
	drawScreenPass(ScreenDrawPass::CoinBank, {PickupDrawPhase::Bank});
	DrawUITop(g);
	drawScreenPass(ScreenDrawPass::UiTop);
	if (aBottomUIOverlaysLawn)
		DrawUIBottom(g);
	drawScreenPass(ScreenDrawPass::AboveUi, {PickupDrawPhase::AboveUi, PickupDrawPhase::RewardSpread, PickupDrawPhase::CollectedSun});
	DrawFadeOut(g);
	drawScreenPass(ScreenDrawPass::AfterFade);

}

//0x4173C0
bool Board::HasProgressMeter()
{
	if (Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_BEGHOULED ||
		Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_BEGHOULED_TWIST ||
		Lawn::IsFinalBossLevel() ||
		Lawn::IsSlotMachineLevel() ||
		Lawn::IsSquirrelLevel() ||
		Lawn::IsIZombieLevel())
		return true;

	if (mProgressMeterWidth == 0)
		return false;

	if (Lawn::IsContinuousChallenge() ||
		Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN ||
		Lawn::gameMode == GameMode::GAMEMODE_TREE_OF_WISDOM ||
		Lawn::IsScaryPotterLevel())
		return false;

	return true;
}

//0x417450
bool Board::ProgressMeterHasFlags()
{
	if (Lawn::IsFirstTimeAdventureMode() && mLevel == 1)
		return false;

	if (Lawn::IsWhackAZombieLevel() ||
		Lawn::IsFinalBossLevel() ||
		Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_BEGHOULED ||
		Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_BEGHOULED_TWIST ||
		Lawn::IsSlotMachineLevel() ||
		Lawn::IsSquirrelLevel() ||
		Lawn::IsIZombieLevel())
		return false;

	return true;
}

namespace
{
// 进度条文字配置表（B 形态）：kProgressMeterTag 为 GameMode 直下标的分支标记
// （-1 = 无文字，走旗帜绘制 = 原链落空）；kProgressMeterText 按标记直下标。
struct ProgressMeterTextRow
{
	int mMax;                   // %d/%d 分母（亦即分子上限）
	const std::string* mLabel;  // 单位串
	bool mUseSunMoney;          // 分子源：真 = ClampInt(mSunMoney, 0, mMax)，假 = mChallengeScore
};
constexpr ProgressMeterTextRow kProgressMeterText[5] = {
	{ 75,   &gStr.MATCHES,   false },  // 0 Beghouled / BeghouledTwist
	{ 7,    &gStr.SQUIRRELS, false },  // 1 Squirrel
	{ 2000, &gStr.SUN,       true  },  // 2 SlotMachine
	{ 1000, &gStr.SUN,       true  },  // 3 Zombiquarium
	{ 5,    &gStr.BRAINS,    false },  // 4 IZombie
};
constexpr int kProgressMeterTagInvalid = -1;
constexpr int kProgressMeterTag[GameMode::NUM_GAME_MODES] = {
	/* [ 0] GAMEMODE_ADVENTURE  (v1 0) */ -1,
	/* [ 1] GAMEMODE_MINIGAME_BEGHOULED  (v1 20) */ 0,
	/* [ 2] GAMEMODE_MINIGAME_BEGHOULED_TWIST  (v1 24) */ 0,
	/* [ 3] GAMEMODE_MINIGAME_BOBSLED_BONANZA  (v1 28) */ -1,
	/* [ 4] GAMEMODE_MINIGAME_COLUMN  (v1 27) */ -1,
	/* [ 5] GAMEMODE_MINIGAME_FINAL_BOSS  (v1 35) */ -1,
	/* [ 6] GAMEMODE_MINIGAME_INVISIGHOUL  (v1 21) */ -1,
	/* [ 7] GAMEMODE_MINIGAME_LAST_STAND  (v1 31) */ -1,
	/* [ 8] GAMEMODE_MINIGAME_LITTLE_TROUBLE  (v1 25) */ -1,
	/* [ 9] GAMEMODE_MINIGAME_POGO_PARTY  (v1 34) */ -1,
	/* [10] GAMEMODE_MINIGAME_PORTAL_COMBAT  (v1 26) */ -1,
	/* [11] GAMEMODE_MINIGAME_RAINING_SEEDS  (v1 19) */ -1,
	/* [12] GAMEMODE_MINIGAME_SEEING_STARS  (v1 22) */ -1,
	/* [13] GAMEMODE_MINIGAME_SLOT_MACHINE  (v1 18) */ 2,
	/* [14] GAMEMODE_MINIGAME_SPEED  (v1 29) */ -1,
	/* [15] GAMEMODE_MINIGAME_WALLNUT_BOWLING  (v1 17) */ -1,
	/* [16] GAMEMODE_MINIGAME_WALLNUT_BOWLING_2  (v1 33) */ -1,
	/* [17] GAMEMODE_MINIGAME_WAR_AND_PEAS  (v1 16) */ -1,
	/* [18] GAMEMODE_MINIGAME_WAR_AND_PEAS_2  (v1 32) */ -1,
	/* [19] GAMEMODE_MINIGAME_WHACK_A_ZOMBIE  (v1 30) */ -1,
	/* [20] GAMEMODE_MINIGAME_ZOMBIQUARIUM  (v1 23) */ 3,
	/* [21] GAMEMODE_LIMBO_AIR_RAID  (v1 41) */ -1,
	/* [22] GAMEMODE_LIMBO_ART_CHALLENGE_SUNFLOWER  (v1 40) */ -1,
	/* [23] GAMEMODE_LIMBO_ART_CHALLENGE_WALLNUT  (v1 36) */ -1,
	/* [24] GAMEMODE_LIMBO_BIG_TIME  (v1 39) */ -1,
	/* [25] GAMEMODE_LIMBO_BUNGEE_BLITZ  (v1 48) */ -1,
	/* [26] GAMEMODE_LIMBO_GRAVE_DANGER  (v1 45) */ -1,
	/* [27] GAMEMODE_LIMBO_HIGH_GRAVITY  (v1 44) */ -1,
	/* [28] GAMEMODE_LIMBO_ICE  (v1 42) */ -1,
	/* [29] GAMEMODE_LIMBO_RESODDED  (v1 38) */ -1,
	/* [30] GAMEMODE_LIMBO_SHOVEL  (v1 46) */ -1,
	/* [31] GAMEMODE_LIMBO_SQUIRREL  (v1 49) */ 1,
	/* [32] GAMEMODE_LIMBO_STORMY_NIGHT  (v1 47) */ -1,
	/* [33] GAMEMODE_LIMBO_SUNNY_DAY  (v1 37) */ -1,
	/* [34] GAMEMODE_LIMBO_ZEN_GARDEN  (v1 43) */ -1,
	/* [35] GAMEMODE_INTRO  (v1 71) */ -1,
	/* [36] GAMEMODE_PUZZLE_I_ZOMBIE_1  (v1 61) */ 4,
	/* [37] GAMEMODE_PUZZLE_I_ZOMBIE_2  (v1 62) */ 4,
	/* [38] GAMEMODE_PUZZLE_I_ZOMBIE_3  (v1 63) */ 4,
	/* [39] GAMEMODE_PUZZLE_I_ZOMBIE_4  (v1 64) */ 4,
	/* [40] GAMEMODE_PUZZLE_I_ZOMBIE_5  (v1 65) */ 4,
	/* [41] GAMEMODE_PUZZLE_I_ZOMBIE_6  (v1 66) */ 4,
	/* [42] GAMEMODE_PUZZLE_I_ZOMBIE_7  (v1 67) */ 4,
	/* [43] GAMEMODE_PUZZLE_I_ZOMBIE_8  (v1 68) */ 4,
	/* [44] GAMEMODE_PUZZLE_I_ZOMBIE_9  (v1 69) */ 4,
	/* [45] GAMEMODE_PUZZLE_I_ZOMBIE_ENDLESS  (v1 70) */ 4,
	/* [46] GAMEMODE_SCARY_POTTER_1  (v1 51) */ -1,
	/* [47] GAMEMODE_SCARY_POTTER_2  (v1 52) */ -1,
	/* [48] GAMEMODE_SCARY_POTTER_3  (v1 53) */ -1,
	/* [49] GAMEMODE_SCARY_POTTER_4  (v1 54) */ -1,
	/* [50] GAMEMODE_SCARY_POTTER_5  (v1 55) */ -1,
	/* [51] GAMEMODE_SCARY_POTTER_6  (v1 56) */ -1,
	/* [52] GAMEMODE_SCARY_POTTER_7  (v1 57) */ -1,
	/* [53] GAMEMODE_SCARY_POTTER_8  (v1 58) */ -1,
	/* [54] GAMEMODE_SCARY_POTTER_9  (v1 59) */ -1,
	/* [55] GAMEMODE_SCARY_POTTER_ENDLESS  (v1 60) */ -1,
	/* [56] GAMEMODE_SURVIVAL_ENDLESS_STAGE_1  (v1 11) */ -1,
	/* [57] GAMEMODE_SURVIVAL_ENDLESS_STAGE_2  (v1 12) */ -1,
	/* [58] GAMEMODE_SURVIVAL_ENDLESS_STAGE_3  (v1 13) */ -1,
	/* [59] GAMEMODE_SURVIVAL_ENDLESS_STAGE_4  (v1 14) */ -1,
	/* [60] GAMEMODE_SURVIVAL_ENDLESS_STAGE_5  (v1 15) */ -1,
	/* [61] GAMEMODE_SURVIVAL_HARD_STAGE_1  (v1 6) */ -1,
	/* [62] GAMEMODE_SURVIVAL_HARD_STAGE_2  (v1 7) */ -1,
	/* [63] GAMEMODE_SURVIVAL_HARD_STAGE_3  (v1 8) */ -1,
	/* [64] GAMEMODE_SURVIVAL_HARD_STAGE_4  (v1 9) */ -1,
	/* [65] GAMEMODE_SURVIVAL_HARD_STAGE_5  (v1 10) */ -1,
	/* [66] GAMEMODE_SURVIVAL_NORMAL_STAGE_1  (v1 1) */ -1,
	/* [67] GAMEMODE_SURVIVAL_NORMAL_STAGE_2  (v1 2) */ -1,
	/* [68] GAMEMODE_SURVIVAL_NORMAL_STAGE_3  (v1 3) */ -1,
	/* [69] GAMEMODE_SURVIVAL_NORMAL_STAGE_4  (v1 4) */ -1,
	/* [70] GAMEMODE_SURVIVAL_NORMAL_STAGE_5  (v1 5) */ -1,
	/* [71] GAMEMODE_TREE_OF_WISDOM  (v1 50) */ -1,
	/* [72] GAMEMODE_CUSTOM_LEVEL（哨兵；策略层覆写）*/ 0,
};

static_assert(sizeof(kProgressMeterTag) / sizeof(kProgressMeterTag[0]) == (int)GameMode::NUM_GAME_MODES,
	"进度条标记表槽位须与 GameMode 枚举尾同步");
static_assert(sizeof(kProgressMeterText) / sizeof(kProgressMeterText[0]) == 5,
	"进度条文字配置槽位须与标记值域 0..4 同步");
}  // namespace

//0x417500
// GOTY @Patoke: 0x419E30
void Board::DrawProgressMeter(Graphics* g)
{
	if (!HasProgressMeter())
		return;

    Graphics aHudGraphics(*g);
    g = &aHudGraphics;
	g->Translate(App::screenBounds.mX + App::screenBounds.mWidth - BOARD_WIDTH-mX, -mY);
	// ====================================================================================================
	// ▲ 绘制进度条进度部分的贴图
	// ====================================================================================================
	g->DrawImage(Sexy::IMAGE_FLAGMETER, 600, 575, Rect(0, 0, 158, 27));
	constexpr int aCelWidth = 158;
	constexpr int aCelHeight = 27;
	const float progress = mProgressMeterWidth + float(mProgressMeterRemainder) / kMeterUnitsPerStep;
	int aClipWidth = FloatRoundToInt(TodAnimateCurveFloat(0, PROGRESS_METER_COUNTER, progress, 0, 143, Curves::Linear));
	Rect aSrcRect(aCelWidth - aClipWidth - 7, aCelHeight, aClipWidth, aCelHeight);
	Rect aDstRect(aCelWidth - aClipWidth + 593, 575, aClipWidth, aCelHeight);
	g->DrawImage(Sexy::IMAGE_FLAGMETER, aDstRect, aSrcRect);

	// ====================================================================================================
	// ▲ 根据不同关卡，绘制进度条上的文字或旗帜
	// ====================================================================================================
	int aPosX = aCelWidth / 2 + 600;
	Color aColor(224, 187, 98);
	// @Patoke: updated these
	// C++23 第一批·条目4：挑战分值串按 (分支标记, 分值) 缓存，值变才重建（含 %s 实体键，保留 StrFormat；输出逐字节等价）
	// B 形态 -> 常量表（上方 kProgressMeterTag/kProgressMeterText，GameMode 直下标；-1 = 原链落空）
	int aMeterTag = kProgressMeterTag[(int)Lawn::gameMode];
	int aMeterScore = 0;
	if (aMeterTag != kProgressMeterTagInvalid)
	{
		const ProgressMeterTextRow& aMeterRow = kProgressMeterText[aMeterTag];
		aMeterScore = aMeterRow.mUseSunMoney ? ClampInt(mSunMoney, 0, aMeterRow.mMax) : mChallenge->mChallengeScore;
	}

	if (aMeterTag >= 0)
	{
		if (aMeterTag != MeterText::tag || aMeterScore != MeterText::score)
		{
			MeterText::tag = aMeterTag;
			MeterText::score = aMeterScore;
			// B 形态 -> 常量表（上方 kProgressMeterText，标记直下标；五行 case 合一）
			const ProgressMeterTextRow& aMeterRow = kProgressMeterText[aMeterTag];
			MeterText::label = StrFormat(("%d/%d %s"), aMeterScore, aMeterRow.mMax, EntityTranslate(*aMeterRow.mLabel).c_str());
		}
		TodDrawString(g, MeterText::label, aPosX, 589, Sexy::FONT_DWARVENTODCRAFT12, aColor, DrawStringJustification::DS_ALIGN_CENTER);
	}
	else if (ProgressMeterHasFlags())
	{
		int aNumWavesPerFlag = GetNumWavesPerFlag();
		int aNumFlagWaves = mNumWaves / aNumWavesPerFlag;
		int aFlagsPosEnd = 590 + aCelWidth;  // 旗帜区域的右界横坐标
		for (int aFlagWave = 1; aFlagWave <= aNumFlagWaves; aFlagWave++)
		{
			// 取得旗帜升起时的高度偏移
			int aHeight = 0;
			int aTotalWavesAtFlag = aFlagWave * aNumWavesPerFlag;
			if (aTotalWavesAtFlag < mCurrentWave)
			{
				aHeight = 14;
			}
			else if (aTotalWavesAtFlag == mCurrentWave)
			{
				aHeight = TodAnimateCurveNs(1'000'000'000, 0, mFlagRaiseCounter.Remaining(mFieldTimeNs), 0, 14, Curves::Linear);
			}
			// 计算旗帜的横坐标
			int aPosX = TodAnimateCurve(0, mNumWaves, aTotalWavesAtFlag, aFlagsPosEnd, 606, Curves::Linear);
			// 绘制旗杆
			g->DrawImage(Sexy::IMAGE_FLAGMETERPARTS, aPosX, 571, Rect(25, 0, 25, 25));
			// 绘制旗帜
			g->DrawImage(Sexy::IMAGE_FLAGMETERPARTS, aPosX, 572 - aHeight, Rect(50, 0, 25, 25));
		}
	}

	// ====================================================================================================
	// ▲ 绘制进度条的额外部分
	// ====================================================================================================
	// 绘制“关卡进程”的小牌子
	g->DrawImage(Sexy::IMAGE_FLAGMETERLEVELPROGRESS, 638, 589);
	// 判断是否需要绘制进度条当前位置处的小僵尸头，不需要则直接返回
	if (Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_BEGHOULED ||
		Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_BEGHOULED_TWIST ||
		Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_ZOMBIQUARIUM ||
		Lawn::IsSquirrelLevel() ||
		Lawn::IsSlotMachineLevel() ||
		Lawn::IsIZombieLevel() ||
		Lawn::IsFinalBossLevel())
		return;
	// 绘制僵尸头
	const float aHeadProgress = TodAnimateCurveFloat(0, PROGRESS_METER_COUNTER, progress, 0, 135, Curves::Linear);
	g->DrawImageF(Sexy::IMAGE_FLAGMETERPARTS, aCelWidth - aHeadProgress + 580, 572, Rect(0, 0, 25, 25));
}

namespace
{
// 结算门贴图表（手工生成；BackgroundType 直下标 0..6，槽=7；无 case 背景行
// = nullptr 不绘；static_assert 锚首尾枚举）。
struct DoorImageEntry
{
    Image* const* mImage;
    int mX;
    int mY;
};
constexpr DoorImageEntry kDoorBottom[7] = {
    { &Sexy::IMAGE_BACKGROUND1_GAMEOVER_INTERIOR_OVERLAY, -126, 225 },  // 0 BACKGROUND_1_DAY
    { &Sexy::IMAGE_BACKGROUND2_GAMEOVER_INTERIOR_OVERLAY, -125, 196 },  // 1 BACKGROUND_2_NIGHT
    { &Sexy::IMAGE_BACKGROUND3_GAMEOVER_INTERIOR_OVERLAY, -171, 241 },  // 2 BACKGROUND_3_POOL
    { &Sexy::IMAGE_BACKGROUND4_GAMEOVER_INTERIOR_OVERLAY, -172, 246 },  // 3 BACKGROUND_4_FOG
    { nullptr, 0, 0 },                                                   // 4 BACKGROUND_5_ROOF
    { nullptr, 0, 0 },                                                   // 5 BACKGROUND_6_BOSS
    { nullptr, 0, 0 },                                                   // 6 MUSHROOM_GARDEN（原 default）
};
constexpr DoorImageEntry kDoorTop[7] = {
    { &Sexy::IMAGE_BACKGROUND1_GAMEOVER_MASK, -130, 202 },  // 0 BACKGROUND_1_DAY
    { &Sexy::IMAGE_BACKGROUND2_GAMEOVER_MASK, -128, 207 },  // 1 BACKGROUND_2_NIGHT
    { &Sexy::IMAGE_BACKGROUND3_GAMEOVER_MASK, -172, 234 },  // 2 BACKGROUND_3_POOL
    { &Sexy::IMAGE_BACKGROUND4_GAMEOVER_MASK, -173, 133 },  // 3 BACKGROUND_4_FOG
    { &Sexy::IMAGE_BACKGROUND5_GAMEOVER_MASK, -220, 81 },   // 4 BACKGROUND_5_ROOF
    { &Sexy::IMAGE_BACKGROUND6_GAMEOVER_MASK, -220, 81 },   // 5 BACKGROUND_6_BOSS
    { nullptr, 0, 0 },                                      // 6 MUSHROOM_GARDEN（原 default）
};
static_assert(sizeof(kDoorBottom) / sizeof(kDoorBottom[0]) == 7 &&
    kDoorBottom[0].mImage == &Sexy::IMAGE_BACKGROUND1_GAMEOVER_INTERIOR_OVERLAY &&
    kDoorBottom[3].mImage == &Sexy::IMAGE_BACKGROUND4_GAMEOVER_INTERIOR_OVERLAY, "门底表锚点");
static_assert(sizeof(kDoorTop) / sizeof(kDoorTop[0]) == 7 &&
    kDoorTop[0].mImage == &Sexy::IMAGE_BACKGROUND1_GAMEOVER_MASK &&
    kDoorTop[5].mImage == &Sexy::IMAGE_BACKGROUND6_GAMEOVER_MASK, "门顶表锚点");
}  // namespace

//0x417C80
void Board::DrawHouseDoorBottom(Graphics* g)
{
	// B 形态 -> 常量表（见上 kDoorBottom）；无 case 背景/越界 = nullptr 不绘。
	if (static_cast<unsigned>(mBackground) < 7 && kDoorBottom[(int)mBackground].mImage != nullptr)
	{
		g->DrawImage(*kDoorBottom[(int)mBackground].mImage, kDoorBottom[(int)mBackground].mX, kDoorBottom[(int)mBackground].mY);
	}
}

//0x417CF0
void Board::DrawHouseDoorTop(Graphics* g)
{
	// B 形态 -> 常量表（见上 kDoorTop）；无 case 背景/越界 = nullptr 不绘。
	if (static_cast<unsigned>(mBackground) < 7 && kDoorTop[(int)mBackground].mImage != nullptr)
	{
		g->DrawImage(*kDoorTop[(int)mBackground].mImage, kDoorTop[(int)mBackground].mX, kDoorTop[(int)mBackground].mY);
	}
}

//0x417DA0
// GOTY @Patoke: 0x41A700
void Board::DrawLevel(Graphics* g)
{
    Graphics aHudGraphics(*g);
    g = &aHudGraphics;
	g->Translate(App::screenBounds.mX + App::screenBounds.mWidth - BOARD_WIDTH-mX, -mY);
	// ====================================================================================================
	// ▲ 获取完整的关卡名称的字符串
	// C++23 第一批·条目3：值变才重建（键=mLevel+mGameMode+生存旗数/连击段），输出逐字节等价
	// ====================================================================================================
	int aAuxKey;
	if (Lawn::IsAdventureMode())
	{
		aAuxKey = -1;
	}
	else if (Lawn::IsSurvivalMode() || Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_LAST_STAND)
	{
		aAuxKey = GetSurvivalFlagsCompleted();
	}
	else if (Lawn::IsEndlessIZombie(Lawn::gameMode) || Lawn::IsEndlessScaryPotter(Lawn::gameMode))
	{
		aAuxKey = mChallenge->mSurvivalStage + (mNextSurvivalStageCounter.Pending(mEndSequenceTimeNs) ? 1 : 0);
	}
	else
	{
		aAuxKey = -1;
	}

	if (mLevel != LevelText::level || Lawn::gameMode != LevelText::mode || aAuxKey != LevelText::progress)
	{
		LevelText::level = mLevel;
		LevelText::mode = Lawn::gameMode;
		LevelText::progress = aAuxKey;

		SexyString& aLevelStr = LevelText::label;
		if (Lawn::IsAdventureMode())
		{
			aLevelStr = EntityTranslate(gStr.LEVEL) + (" ") + Lawn::GetStageString(mLevel);
		}
		else
		{
			aLevelStr = Lawn::GetCurrentChallengeDef().mChallengeName;
			if (Lawn::IsSurvivalMode() || Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_LAST_STAND)
			{
				int aFlags = GetSurvivalFlagsCompleted();
				if (aFlags > 0)
				{
					SexyString aFlagStr = Lawn::Pluralize(aFlags, gStr.ONE_FLAG.c_str(), gStr.COUNT_FLAGS.c_str());
					SexyString aCompletedStr = TodReplaceString(gStr.FLAGS_COMPLETED, UiTextPlaceholder::Flags, aFlagStr);
					aLevelStr = StrFormat(("%s - %s"), EntityTranslate(aLevelStr).c_str(), aCompletedStr.c_str());
				}
			}
			else if (Lawn::IsEndlessIZombie(Lawn::gameMode) || Lawn::IsEndlessScaryPotter(Lawn::gameMode))
			{
				int aStreak = mChallenge->mSurvivalStage;
				if (mNextSurvivalStageCounter.Pending(mEndSequenceTimeNs))
				{
					aStreak++;
				}
				if (aStreak > 0)
				{
					SexyString aStreakStr = TodReplaceNumberString(gStr.ENDLESS_STREAK, UiTextPlaceholder::Streak, aStreak);
					aLevelStr = StrFormat(("%s - %s"), EntityTranslate(aLevelStr).c_str(), aStreakStr.c_str());
				}
			}
		}
	}

	// ====================================================================================================
	// ▲ 正式开始绘制关卡名称字符串
	// ====================================================================================================
	int aPosX = 780;
	int aPosY = 595;
	if (HasProgressMeter())
	{
		aPosX = 593;
	}
	if (mChallenge->mChallengeState == ChallengeState::STATECHALLENGE_ZEN_FADING)
	{
		aPosY += TodAnimateCurveNs(500'000'000, 0, mChallenge->mChallengeStateCounter.Remaining(mChallenge->mStateTimeNs), 0, 50, Curves::EaseInOut);
	}
	TodDrawString(g, LevelText::label, aPosX, aPosY, Sexy::FONT_HOUSEOFTERROR16, Color(224, 187, 98), DrawStringJustification::DS_ALIGN_RIGHT);
}

//0x4182D0
void Board::DrawZenWheelBarrowButton(Graphics* g, const Rect& aButtonRect, int theOffsetY)
{
	PottedPlant* aPlant = Lawn::zenGarden->GetPottedPlantInWheelbarrow();
	if (aPlant && mCursorObject->mCursorType != CursorType::CURSOR_TYPE_PLANT_FROM_WHEEL_BARROW)
	{
		if (mChallenge->mChallengeState == ChallengeState::STATECHALLENGE_ZEN_FADING)
		{
			g->DrawImage(Sexy::IMAGE_ZEN_WHEELBARROW, aButtonRect.mX - 7, aButtonRect.mY + theOffsetY - 3);
		}
		else
		{
			g->DrawImage(Sexy::IMAGE_ZEN_WHEELBARROW, aButtonRect.mX - 7, aButtonRect.mY + theOffsetY + 4);
		}

		if (aPlant->mPlantAge == PottedPlantAge::PLANTAGE_SMALL)
		{
			Lawn::zenGarden->DrawPottedPlant(Effects::animations->mVisualTimeNs, g, aButtonRect.mX + 23, aButtonRect.mY + theOffsetY - 8, aPlant, 0.6f, true);
		}
		else if (aPlant->mPlantAge == PottedPlantAge::PLANTAGE_MEDIUM)
		{
			Lawn::zenGarden->DrawPottedPlant(Effects::animations->mVisualTimeNs, g, aButtonRect.mX + 28, aButtonRect.mY + theOffsetY + 2, aPlant, 0.5f, true);
		}
		else
		{
			Lawn::zenGarden->DrawPottedPlant(Effects::animations->mVisualTimeNs, g, aButtonRect.mX + 34, aButtonRect.mY + theOffsetY + 12, aPlant, 0.4f, true);
		}
	}
	else
	{
		g->DrawImage(Sexy::IMAGE_ZEN_WHEELBARROW, aButtonRect.mX - 7, aButtonRect.mY + theOffsetY - 3);
	}
}


//0x418500
void Board::DrawZenButtons(Graphics* g)
{
	const auto& [available, positions] = LayoutZenTools(*this, ZenToolbarFrame(*this));
	Rect aButtonRect(0, positions.y, IMAGE_SHOVELBANK->mWidth, IMAGE_SHOVELBANK->mHeight);
	for (GameObjectType aTool = GameObjectType::OBJECT_TYPE_WATERING_CAN; aTool <= GameObjectType::OBJECT_TYPE_NEXT_GARDEN; aTool = (GameObjectType)(aTool + 1))
	{
		const int slot = aTool - OBJECT_TYPE_WATERING_CAN;
		if (!available[slot])
			continue;

		aButtonRect.mX = positions.x[slot];
		if (aTool == GameObjectType::OBJECT_TYPE_NEXT_GARDEN)
		{
			if (!mMenuButton->mBtnNoDraw)
			{
				g->DrawImage(Sexy::IMAGE_ZEN_NEXTGARDEN, aButtonRect.mX + 2, aButtonRect.mY);
			}
		}
		else
		{
			g->DrawImage(Sexy::IMAGE_SHOVELBANK, aButtonRect.mX, aButtonRect.mY);
			if ((int)mCursorObject->mCursorType == (int)CursorType::CURSOR_TYPE_WATERING_CAN + (int)aTool - 6)
			{
				continue;  // 如果工具正在被手持，则跳过绘制
			}

			switch (aTool)
			{
			case GameObjectType::OBJECT_TYPE_WATERING_CAN: {
			    if (Lawn::playerInfo->mPurchases[(int)StoreItem::STORE_ITEM_GOLD_WATERINGCAN])
			    {
			        g->DrawImage(Sexy::IMAGE_WATERINGCANGOLD, aButtonRect.mX - 2, aButtonRect.mY - 6);
			    }
			    else
			    {
			        g->DrawImage(Sexy::IMAGE_WATERINGCAN, aButtonRect.mX - 2, aButtonRect.mY - 6);
			    }
			    break;
			}
			case GameObjectType::OBJECT_TYPE_FERTILIZER: {
			    int aCharges = Lawn::playerInfo->mPurchases[(int)StoreItem::STORE_ITEM_FERTILIZER] - PURCHASE_COUNT_OFFSET;
			    if (aCharges == 0)
			    {
			        g->mColorizeImages = true;
			        g->mColor = Color(96, 96, 96);
			    }
			    else if (this->mTutorialState == TutorialState::TUTORIAL_ZEN_GARDEN_FERTILIZE_PLANTS)
			    {
			        g->mColorizeImages = true;
			        g->mColor = GetFlashingColorNs(this->mLevelTimeNs, 750'000'000);
			    }
			    g->DrawImage(Sexy::IMAGE_FERTILIZER, aButtonRect.mX - 6, aButtonRect.mY - 7);
			    g->mColorizeImages = false;

			    char aChargeBuf[16];
			    SexyString aChargeString(1, ('x'));
			    aChargeString += FormatInt(aChargeBuf, aCharges);
			    TodDrawString(g, aChargeString, aButtonRect.mX + 64, aButtonRect.mY + 65, Sexy::FONT_HOUSEOFTERROR16, Color::White,
			                  DS_ALIGN_RIGHT);
			    break;
			}
			case GameObjectType::OBJECT_TYPE_BUG_SPRAY: {
			    int aCharges = Lawn::playerInfo->mPurchases[(int)StoreItem::STORE_ITEM_BUG_SPRAY] - PURCHASE_COUNT_OFFSET;
			    if (aCharges == 0)
			    {
			        g->mColorizeImages = true;
			        g->mColor = Color(128, 128, 128);
			    }
			    g->DrawImage(Sexy::IMAGE_BUG_SPRAY, aButtonRect.mX, aButtonRect.mY - 1);
			    g->mColorizeImages = false;

			    char aChargeBuf[16];
			    SexyString aChargeString(1, ('x'));
			    aChargeString += FormatInt(aChargeBuf, aCharges);
			    TodDrawString(g, aChargeString, aButtonRect.mX + 64, aButtonRect.mY + 65, Sexy::FONT_HOUSEOFTERROR16, Color::White,
			                  DS_ALIGN_RIGHT);
			    break;
			}
			case GameObjectType::OBJECT_TYPE_PHONOGRAPH:
			    g->DrawImage(Sexy::IMAGE_PHONOGRAPH, aButtonRect.mX + 2, aButtonRect.mY + 2);
			    break;
			case GameObjectType::OBJECT_TYPE_CHOCOLATE: {
			    int aCharges = Lawn::playerInfo->mPurchases[(int)StoreItem::STORE_ITEM_CHOCOLATE] - PURCHASE_COUNT_OFFSET;
			    if (aCharges == 0)
			    {
			        g->mColorizeImages = true;
			        g->mColor = Color(128, 128, 128);
			    }
			    g->DrawImage(Sexy::IMAGE_CHOCOLATE, aButtonRect.mX + 6, aButtonRect.mY + 4);
			    g->mColorizeImages = false;

			    char aChargeBuf[16];
			    SexyString aChargeString(1, ('x'));
			    aChargeString += FormatInt(aChargeBuf, aCharges);
			    TodDrawString(g, aChargeString, aButtonRect.mX + 64, aButtonRect.mY + 65, Sexy::FONT_HOUSEOFTERROR16, Color::White,
			                  DS_ALIGN_RIGHT);
			    break;
			}
			case GameObjectType::OBJECT_TYPE_GLOVE:
			    if (this->mCursorObject->mCursorType != CursorType::CURSOR_TYPE_PLANT_FROM_GLOVE &&
			        this->mCursorObject->mCursorType != CursorType::CURSOR_TYPE_PLANT_FROM_WHEEL_BARROW)
			    {
			        g->DrawImage(Sexy::IMAGE_ZEN_GARDENGLOVE, aButtonRect.mX - 6, aButtonRect.mY - 4);
			    }
			    break;
			case GameObjectType::OBJECT_TYPE_MONEY_SIGN:
			    g->DrawImage(Sexy::IMAGE_ZEN_MONEYSIGN, aButtonRect.mX - 5, aButtonRect.mY - 4);
			    break;
			case GameObjectType::OBJECT_TYPE_WHEELBARROW:
			    this->DrawZenWheelBarrowButton(g, aButtonRect, 0);
			    break;
			case GameObjectType::OBJECT_TYPE_TREE_FOOD: {
			    int aCharges = Lawn::playerInfo->mPurchases[(int)StoreItem::STORE_ITEM_TREE_FOOD] - PURCHASE_COUNT_OFFSET;
			    if (aCharges <= 0)
			    {
			        g->mColorizeImages = true;
			        g->mColor = Color(128, 128, 128);
			        aCharges = 0;
			    }
			    if (!this->mChallenge->TreeOfWisdomCanFeed())
			    {
			        g->mColorizeImages = true;
			        g->mColor = Color(128, 128, 128);
			    }
			    g->DrawImage(Sexy::IMAGE_TREEFOOD, aButtonRect.mX - 6, aButtonRect.mY - 7);
			    g->mColorizeImages = false;

			    char aChargeBuf[16];
			    SexyString aChargeString(1, ('x'));
			    aChargeString += FormatInt(aChargeBuf, aCharges);
			    TodDrawString(g, aChargeString, aButtonRect.mX + 64, aButtonRect.mY + 65, Sexy::FONT_HOUSEOFTERROR16, Color::White,
			                  DS_ALIGN_RIGHT);
			    break;
			}
			default:
			    break;
			}
		}
	}
}

//0x418B70
void Board::DrawShovel(Graphics* g)
{
	if (Lawn::gameMode != GameMode::GAMEMODE_LIMBO_ZEN_GARDEN && Lawn::gameMode != GameMode::GAMEMODE_TREE_OF_WISDOM)
	{
		if (mShowShovel)
		{
			Rect aShovelRect = GetShovelButtonRect();
			g->DrawImage(Sexy::IMAGE_SHOVELBANK, aShovelRect.mX, aShovelRect.mY);

			if (mCursorObject->mCursorType != CursorType::CURSOR_TYPE_SHOVEL)
			{
				if (mChallenge->mChallengeState == (ChallengeState)15)
				{
					g->mColorizeImages = true;
					g->mColor = GetFlashingColorNs(mLevelTimeNs, 750'000'000);
				}
				g->DrawImage(Sexy::IMAGE_SHOVEL, aShovelRect.mX - 7, aShovelRect.mY - 3);
				g->mColorizeImages = false;
			}
		}
	}

	if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN || Lawn::gameMode == GameMode::GAMEMODE_TREE_OF_WISDOM)
	{
		DrawZenButtons(g);
	}
}

//0x418C70
void Board::DrawDebugText(Graphics* g)
{
	SexyString aText;

	switch (mDebugTextMode)
	{
	case DebugTextMode::DEBUG_TEXT_NONE:

	    break;
	case DebugTextMode::DEBUG_TEXT_ZOMBIE_SPAWN: {
	    const auto remaining = this->mNextZombieWaveTimeNs - static_cast<long long>(this->mLevelTimeNs);
	    const auto elapsed = this->mZombieWaveCountdownDurationNs - remaining;
	    const auto aTime = elapsed;
	    float aCountDownFraction = (float)aTime / (float)std::max(1LL, this->mZombieWaveCountdownDurationNs);

	    aText += StrFormat(("ZOMBIE SPAWNING DEBUG\n"));
	    aText += StrFormat(("CurrentWave: %d of %d\n"), this->mCurrentWave, this->mNumWaves);
	    aText += StrFormat(("TimeSinceLastSpawnNs: %lld %s\n"), aTime, aTime > 4'000'000'000LL ? ("") : ("(too soon)"));
	    aText +=
	        StrFormat(("ZombieRemainingNs: %lld/%lld(%.0f%%)\n"), remaining, this->mZombieWaveCountdownDurationNs, aCountDownFraction);

	    if (this->mZombieHealthToNextWave != -1)
	    {
	        int aTotalHealth = this->TotalZombiesHealthInWave(this->mCurrentWave - 1);
	        int aHealthRange = std::max(this->mZombieHealthWaveStart - this->mZombieHealthToNextWave, 1);
	        float aHealthFraction = (float)(this->mZombieHealthToNextWave - aTotalHealth + aHealthRange) / (float)aHealthRange;
	        aText += StrFormat(("ZombieHealth: CurZombieHealth %d trigger %d(%.0f%%)\n"), aTotalHealth, this->mZombieHealthToNextWave,
	                           aHealthFraction * 100);
	    }
	    else
	    {
	        aText += StrFormat(("ZombieHealth: before first wave\n"));
	    }

	    if (this->mHugeWaveCueLimitNs > 0)
	    {
	        aText += StrFormat(("HugeWaveCountDown: %d\n"), Sexy::NsToTicks(mNextZombieWaveTimeNs - static_cast<std::int64_t>(mLevelTimeNs)));
	    }

	    Zombie* aBossZombie = this->GetBossZombie();
	    if (aBossZombie)
	    {
	        aText += StrFormat(("\nSpawn: %d\n"), static_cast<int>(aBossZombie->mSummonCounter.Ticks(aBossZombie->ImmobilizedUntil(mLevelTimeNs))));
	        aText += StrFormat(("Stomp: %d\n"), static_cast<int>(aBossZombie->mBoss->mBossStompCounter.Ticks(aBossZombie->ImmobilizedUntil(mLevelTimeNs))));
	        aText += StrFormat(("Bungee: %d\n"), static_cast<int>(aBossZombie->mBoss->mBossBungeeCounter.Ticks(aBossZombie->ImmobilizedUntil(mLevelTimeNs))));
	        aText += StrFormat(("Head: %d\n"), static_cast<int>(aBossZombie->mBoss->mBossHeadCounter.Ticks(aBossZombie->ImmobilizedUntil(mLevelTimeNs))));
	        aText += StrFormat(("Health: %d of %d\n"), aBossZombie->mBodyHealth, aBossZombie->mBodyMaxHealth);
	    }
	    break;
	}
	case DebugTextMode::DEBUG_TEXT_MUSIC: {
	    aText += StrFormat(("MUSIC DEBUG\n"));
	    aText += StrFormat(("CurrentWave: %d of %d\n"), this->mCurrentWave, this->mNumWaves);

	    if (Lawn::music->mCurMusicFileMain == MusicFile::MUSIC_FILE_NONE)
	    {
	        aText += StrFormat(("No music"));
	    }
	    else
	    {
	        aText += StrFormat(("Music Burst: "));

	        const Music& music = *Lawn::music;
	        switch (music.mMusicBurstState)
	        {
	        case MusicBurstState::MUSIC_BURST_OFF:
	            aText += StrFormat(("Off"));
	            break;
	        case MusicBurstState::MUSIC_BURST_STARTING:
	            aText += StrFormat(
	                ("Starting %dms/%dms"),
	                static_cast<int>(std::max<std::int64_t>(0, music.mBurstEndTimeNs - App::applicationTimeNs) / 1'000'000), 4000);
	            break;
	        case MusicBurstState::MUSIC_BURST_ON:
	            aText += StrFormat(
	                ("On at least until %dms/%dms"),
	                static_cast<int>(std::max<std::int64_t>(0, music.mBurstEndTimeNs - App::applicationTimeNs) / 1'000'000), 8000);
	            break;
	        case MusicBurstState::MUSIC_BURST_FINISHING:
	            aText += StrFormat(
	                ("Finishing %dms/%dms"),
	                static_cast<int>(std::max<std::int64_t>(0, music.mBurstEndTimeNs - App::applicationTimeNs) / 1'000'000), 4000);
	            break;
	        default:
	            break;
	        }
	        switch (music.mMusicDrumsState)
	        {
	        case MusicDrumsState::MUSIC_DRUMS_OFF:
	            aText += StrFormat((", Drums off"));
	            break;
	        case MusicDrumsState::MUSIC_DRUMS_ON_QUEUED:
	            aText += StrFormat((", Drums queued on"));
	            break;
	        case MusicDrumsState::MUSIC_DRUMS_ON:
	            aText += StrFormat((", Drums on"));
	            break;
	        case MusicDrumsState::MUSIC_DRUMS_OFF_QUEUED:
	            aText += StrFormat((", Drums queued off"));
	            break;
	        case MusicDrumsState::MUSIC_DRUMS_FADING:
	            aText += StrFormat(
	                (", Drums fading off %dms/%dms"),
	                static_cast<int>(std::max<std::int64_t>(0, music.mDrumsEndTimeNs - App::applicationTimeNs) / 1'000'000), 500);
	            break;
	        default:
	            break;
	        }
	        aText += StrFormat(("\n"));

	        int aPackedOrderMain = Lawn::music->GetMusicOrder(Lawn::music->mCurMusicFileMain);
	        int aCurrentOrder = LOWORD(aPackedOrderMain);
	        aText += StrFormat(("Music order %02d row %02d\n"), LOWORD(aPackedOrderMain), HIWORD(aPackedOrderMain) / 4);
	        if (Lawn::music->mCurMusicTune == MusicTune::MUSIC_TUNE_DAY_GRASSWALK ||
	            Lawn::music->mCurMusicTune == MusicTune::MUSIC_TUNE_POOL_WATERYGRAVES ||
	            Lawn::music->mCurMusicTune == MusicTune::MUSIC_TUNE_FOG_RIGORMORMIST ||
	            Lawn::music->mCurMusicTune == MusicTune::MUSIC_TUNE_ROOF_GRAZETHEROOF)
	        {
	            int aPackedOrderHihats = Lawn::music->GetMusicOrder(Lawn::music->mCurMusicFileHihats);
	            int aPackedOrderDrums = Lawn::music->GetMusicOrder(Lawn::music->mCurMusicFileDrums);
	            if (aCurrentOrder == LOWORD(aPackedOrderHihats) && aCurrentOrder == LOWORD(aPackedOrderDrums))
	            {
	                int aDiffHihats = HIWORD(aPackedOrderHihats) - HIWORD(aPackedOrderMain);
	                int aDiffDrums = HIWORD(aPackedOrderDrums) - HIWORD(aPackedOrderMain);
	                if (abs(aDiffHihats) > 1 || abs(aDiffDrums) > 1)
	                {
	                    aText += StrFormat(("Music unsynced hihats %d drums %d\n"), aDiffHihats, aDiffDrums);
	                }
	            }

	            HMUSIC aMusicHandle1 = Lawn::music->GetBassMusicHandle(Lawn::music->mCurMusicFileMain);
	            HMUSIC aMusicHandle2 = Lawn::music->GetBassMusicHandle(Lawn::music->mCurMusicFileHihats);
	            HMUSIC aMusicHandle3 = Lawn::music->GetBassMusicHandle(Lawn::music->mCurMusicFileDrums);
	            float bpm1;
	            float bpm2;
	            float bpm3;
	            gBass->BASS_ChannelGetAttribute(aMusicHandle1, BASS_ATTRIB_MUSIC_BPM, &bpm1);
	            gBass->BASS_ChannelGetAttribute(aMusicHandle2, BASS_ATTRIB_MUSIC_BPM, &bpm2);
	            gBass->BASS_ChannelGetAttribute(aMusicHandle3, BASS_ATTRIB_MUSIC_BPM, &bpm3);
	            aText += StrFormat(("bpm1 %f bmp2 %f bpm3 %f\n"), bpm1, bpm2, bpm3);
	        }
	        else if (Lawn::music->mCurMusicTune == MusicTune::MUSIC_TUNE_NIGHT_MOONGRAINS)
	        {
	            int aPackedOrderDrums = Lawn::music->GetMusicOrder(Lawn::music->mCurMusicFileDrums);
	            aText += StrFormat(("Drum order %02d row %02d\n"), LOWORD(aPackedOrderDrums), HIWORD(aPackedOrderDrums) / 4);
	            int aDiffDrums = HIWORD(aPackedOrderDrums) - HIWORD(aPackedOrderMain);
	            if (abs(aDiffDrums) > 0 && abs(aDiffDrums) <= 128)
	            {
	                aText += StrFormat(("Drums unsynced %d"), aDiffDrums);
	            }
	        }
	    }
	    break;
	}
	case DebugTextMode::DEBUG_TEXT_MEMORY: {
	    aText += StrFormat(("MEMORY DEBUG\n"));
	    aText += StrFormat("attached animations %u clusters %u\n", Effects::animations->mAttached.Size(),
            Effects::particles->AttachedClusterCount());
	    aText += StrFormat(("emitters %d\n"), Effects::particles->mEmitters.Size());
	    const auto& holder = *Effects::particles;
	    aText += StrFormat("particles %u peak %u\n", holder.mData->mLiveParticles, holder.mData->mPeakParticles);
	    aText += StrFormat("particle slots %u/%u peak %u\n", holder.mParticles.Size(), holder.mParticles.MaxSize(),
	        holder.mData->mPeakParticleSlots);
	    aText += StrFormat(("particle clusters %d\n"), static_cast<int>(holder.mClusters.mLiveSlots.size()));
	    aText += StrFormat(("reanimation %d\n"), Effects::animations->Size());
	    aText += StrFormat(("zombies %d\n"), BoardState::zombies.Size());
	    aText += StrFormat(("plants %d\n"), BoardState::plants.Size());
	    aText += StrFormat(("projectiles %d\n"), BoardState::projectiles.Size());
	    aText += StrFormat(("coins %d\n"), BoardState::pickups.Size());
	    aText += StrFormat(("lawn mowers %d\n"), BoardState::lawnMowers.Size());
	    aText += StrFormat(("grid items %d\n"), BoardState::gridItems.Size());
	    break;
	}
	case DebugTextMode::DEBUG_TEXT_COLLISION:
	    aText += StrFormat(("COLLISION DEBUG\n"));
	    break;
	default:
	    TOD_ASSERT(false);
	    break;
	}


	g->mFont = mDebugFont;
	g->mColor = Color::Black;
	g->DrawStringWordWrapped(aText, 10, 89);
	g->DrawStringWordWrapped(aText, 11, 91);
	g->DrawStringWordWrapped(aText, 9, 90);
	g->DrawStringWordWrapped(aText, 11, 90);
	g->mColor = Color(255, 255, 255);
	g->DrawStringWordWrapped(aText, 10, 90);
}

//0x419AE0
void Board::DrawDebugObjectRects(Graphics* g)
{
	if (mDebugTextMode != DebugTextMode::DEBUG_TEXT_COLLISION)
		return;

	{
		Plant* aPlant = nullptr;
		for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
		{
			if (!BoardState::plants.IsAllocated(poolSlot))
				continue;
			aPlant = &BoardState::plants[poolSlot];
			if (IsPlantDeadAt(poolSlot)) continue;
			Rect aRect = aPlant->GetPlantRect();
			g->mColor = Color(0, 255, 0);
			g->DrawRect(aRect);

			Rect aAttackRect = aPlant->GetPlantAttackRect(PlantWeapon::WEAPON_PRIMARY);
			if (aAttackRect.mWidth < BOARD_WIDTH)
			{
				g->mColor = Color(255, 0, 0);
				g->DrawRect(aAttackRect);
			}

			Rect aSecondaryRect = aPlant->GetPlantAttackRect(PlantWeapon::WEAPON_SECONDARY);
			if (aSecondaryRect.mWidth < BOARD_WIDTH)
			{
				g->mColor = Color(255, 0, 128);
				g->DrawRect(aSecondaryRect);
			}
		}
	}
	{
		Zombie* aZombie = nullptr;
		for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
		{
			if (!BoardState::zombies.IsAllocated(poolSlot))
				continue;
			aZombie = &BoardState::zombies[poolSlot];
			if (IsZombieDeadAt(poolSlot)) continue;
			if (!aZombie->IsDeadOrDying())
			{
				Rect aRect = aZombie->GetZombieRect();
				g->mColor = Color(0, 255, 0);
				g->DrawRect(aRect);

				Rect aAttackRect = aZombie->GetZombieAttackRect();
				g->mColor = Color(255, 0, 0);
				g->DrawRect(aAttackRect);
			}
		}
	}
	{
		LawnMower* aLawnMower = nullptr;
		for (unsigned poolSlot = 0; poolSlot < BoardState::lawnMowers.AllocationEnd(); ++poolSlot)
		{
			if (!BoardState::lawnMowers.IsAllocated(poolSlot))
				continue;
			aLawnMower = &BoardState::lawnMowers[poolSlot];
			Rect aAttackRect = aLawnMower->GetLawnMowerAttackRect();
			g->mColor = Color(255, 0, 0);
			g->DrawRect(aAttackRect);
		}
	}
	{
		Projectile* aProjectile = nullptr;
		for (unsigned poolSlot = 0; poolSlot < BoardState::projectiles.AllocationEnd(); ++poolSlot)
		{
			if (!BoardState::projectiles.IsAllocated(poolSlot))
				continue;
			aProjectile = &BoardState::projectiles[poolSlot];
			g->mColor = Color(255, 0, 0);
			Rect aDamageRect = aProjectile->GetProjectileRect();
			g->DrawRect(aDamageRect);
		}
	}
}

//0x419EB0
void Board::DrawFadeOut(Graphics* g)
{
	if (mBoardFadeOutCounter.mEndNs < 0 || IsSurvivalStageWithRepick())
		return;

	int anAlpha = TodAnimateCurveNs(2'000'000'000, 0, mBoardFadeOutCounter.Remaining(mEndSequenceTimeNs), 0, 255, Curves::Linear);
	if (mLevel == 9 || mLevel == 19 || mLevel == 29 || mLevel == 39 || mLevel == 49)
	{
		g->mColor = Color(0, 0, 0, anAlpha);
	}
	else
	{
		g->mColor = Color(255, 255, 255, anAlpha);
	}
	Rect aScreenRect = App::screenBounds;
	aScreenRect.Offset(-mX, -mY);
	g->FillRect(aScreenRect);
}

void Board::RefreshHudLayout()
{
	const Rect& aBounds = App::screenBounds;
	const int aRightDelta = aBounds.mX + aBounds.mWidth - BOARD_WIDTH;
	const bool aZenMenu = Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN ||
		Lawn::gameMode == GameMode::GAMEMODE_TREE_OF_WISDOM;
	mMenuButton->mX = (aZenMenu ? 628 : 681) + aRightDelta;
    if(!aZenMenu) {
        mMenuButton->mX-=mX;mMenuButton->mY=-10-mY;
    }
	if (aZenMenu)
	{
		const auto frame = GardenHudLayout::ViewportInBoard(
			aBounds.mX, aBounds.mWidth, mX, mY);
		const bool fading = Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN &&
			mChallenge->mChallengeState == ChallengeState::STATECHALLENGE_ZEN_FADING;
		mMenuButton->mX = GardenHudLayout::RightButtonX(628, frame);
		mMenuButton->mY = frame.top + (fading ?
			TodAnimateCurveNs(500'000'000, 0, mChallenge->mChallengeStateCounter.Remaining(mChallenge->mStateTimeNs), -10, -50, Curves::EaseInOut) : -10);
		if (mStoreButton)
		{
			const int start = GardenHudLayout::RightButtonX(678, frame);
			mStoreButton->mX = fading ?
				TodAnimateCurveNs(500'000'000, 0, mChallenge->mChallengeStateCounter.Remaining(mChallenge->mStateTimeNs), start, frame.right, Curves::EaseInOut) : start;
			mStoreButton->mY = frame.top + 33;
		}
		mMouseInsets.mTop = aBounds.mY - mY;
		mMouseInsets.mBottom = mY + mHeight - aBounds.mY - aBounds.mHeight;
	}
	// Negative insets admit HUD input in the margins without widening the world.
	mMouseInsets.mLeft = std::min(0, aBounds.mX - mX);
	mMouseInsets.mRight = std::min(0, mX - aRightDelta);
}

//0x419F60
void Board::DrawTopRightUI(Graphics* g)
{
	RefreshHudLayout();

	if (mTutorialState == TutorialState::TUTORIAL_ZEN_GARDEN_COMPLETED)
	{
		g->mColorizeImages = true;
		g->mColor = GetFlashingColorNs(mLevelTimeNs, 750'000'000);
	}
	mMenuButton->Draw(g);
	g->mColorizeImages = false;

	if (mStoreButton && Lawn::gameMode != GameMode::GAMEMODE_MINIGAME_LAST_STAND)
	{
		if (mTutorialState == TutorialState::TUTORIAL_ZEN_GARDEN_VISIT_STORE)
		{
			g->mColorizeImages = true;
			g->mColor = GetFlashingColorNs(mLevelTimeNs, 750'000'000);
		}
		mStoreButton->Draw(g);
		g->mColorizeImages = false;
	}
}

//0x41A0A0
void Board::DrawUIBottom(Graphics* g)
{
	if (mBackground == BackgroundType::BACKGROUND_ZOMBIQUARIUM)
	{
		int aWaveTime = std::abs(static_cast<int>((mLevelTimeNs / 80'000'000) % 22) - 11);
		// HD uses only the approved full-width native line; omit the old low-res side sheet.
		TOD_ASSERT(Sexy::IMAGE_WAVECENTER->mWidth == BOARD_WIDTH);
		// The native HD water material is baked offline as one complete line.
		// Its transparent row margins were cropped; compensate by position,
		// preserving the original cadence and avoiding shader work per frame.
		constexpr int waveHeight = 20;
		constexpr int waveY = 42;
		const int sourceY = aWaveTime * waveHeight;
		g->mDrawMode = Graphics::DRAWMODE_NORMAL;
		g->DrawImage(Sexy::IMAGE_WAVECENTER, 0, waveY,
			Rect(0, sourceY, BOARD_WIDTH, waveHeight));
		if (App::screenBounds.mWidth > BOARD_WIDTH)
		{
			const int left = std::min(0, App::screenBounds.mX - mX);
			const int right = std::max(BOARD_WIDTH,
				App::screenBounds.mX + App::screenBounds.mWidth - mX);
			if (left < 0)
				g->DrawImage(Sexy::IMAGE_WAVECENTER,
					Rect(left, waveY, -left, waveHeight), Rect(0, sourceY, 1, waveHeight));
			if (right > BOARD_WIDTH)
				g->DrawImage(Sexy::IMAGE_WAVECENTER,
					Rect(BOARD_WIDTH, waveY, right - BOARD_WIDTH, waveHeight),
					Rect(BOARD_WIDTH - 1, sourceY, 1, waveHeight));
		}
		g->mDrawMode = Graphics::DRAWMODE_NORMAL;
	}

	if (mBackground == BackgroundType::BACKGROUND_GREENHOUSE || mBackground == BackgroundType::BACKGROUND_ZOMBIQUARIUM)
	{
		g->mDrawMode = Graphics::DRAWMODE_ADDITIVE;
		g->DrawImage(
			IMAGE_BACKGROUND_GREENHOUSE_OVERLAY,
			Rect(0, 0, BOARD_WIDTH, BOARD_HEIGHT),
			Rect(0, 0, IMAGE_BACKGROUND_GREENHOUSE_OVERLAY->mWidth, IMAGE_BACKGROUND_GREENHOUSE_OVERLAY->mHeight)
		);
		if (App::screenBounds.mWidth > BOARD_WIDTH)
		{
			// Reflect only the margins, retaining the existing central light mask and scale.
			const int left = std::min(0, App::screenBounds.mX - mX);
			const int right = std::max(BOARD_WIDTH,
				App::screenBounds.mX + App::screenBounds.mWidth - mX);
			const Rect aSource(0, 0, IMAGE_BACKGROUND_GREENHOUSE_OVERLAY->mWidth,
				IMAGE_BACKGROUND_GREENHOUSE_OVERLAY->mHeight);
			if (left < 0)
			{
				Graphics aLeftLight(*g);
				aLeftLight.ClipRect(left, 0, -left, BOARD_HEIGHT);
				aLeftLight.DrawImageMirror(IMAGE_BACKGROUND_GREENHOUSE_OVERLAY,
					Rect(-BOARD_WIDTH, 0, BOARD_WIDTH, BOARD_HEIGHT), aSource);
			}
			if (right > BOARD_WIDTH)
			{
				Graphics aRightLight(*g);
				aRightLight.ClipRect(BOARD_WIDTH, 0, right - BOARD_WIDTH, BOARD_HEIGHT);
				aRightLight.DrawImageMirror(IMAGE_BACKGROUND_GREENHOUSE_OVERLAY,
					Rect(BOARD_WIDTH, 0, BOARD_WIDTH, BOARD_HEIGHT), aSource);
			}
		}
		g->mDrawMode = Graphics::DRAWMODE_NORMAL;
	}

    // Both layouts follow the PC queue: during opening dialogue BOTTOM_UI is
    // raised to ABOVE_UI, so the shovel draws over Dave and his speech bubble.
    // During normal play it returns to the ordinary PC HUD layer.
    DrawCardHud(g);
	if (!StageHasFog())
	{
		DrawTopRightUI(g);
	}
}

void Board::DrawCardHud(Graphics* g)
{
	if (Lawn::gameScene != GameScenes::SCENE_ZOMBIES_WON)
	{
		if (mSeedBank->mVisible)
		{
			ActorDrawScope translation(*g, mSeedBank->mX, mSeedBank->mY);
			mSeedBank->Draw(g);
		}

		if (mAdvice->mMessageStyle == MessageStyle::MESSAGE_STYLE_SLOT_MACHINE)
		{
			mAdvice->Draw(g);
		}
	}

	DrawShovel(g);
    // Cards, tools and selection corners always share the selected HUD layer.
    DrawTouchSelection(g);
}

//0x41A2A0
void Board::DrawUICoinBank(Graphics* g)
{
	if (Lawn::gameScene != GameScenes::SCENE_PLAYING && CrazyDave::state == CrazyDaveState::CRAZY_DAVE_OFF)
		return;

	if (mCoinBankFadeCount.Due(mBoardUiTimeNs))
		return;

	int aPosX = 57 + App::screenBounds.mX + (mLandscapeHud ? LandscapeHud::CoinBankShift : 0);
	int aPosY = 599 - Sexy::IMAGE_COINBANK->mHeight;
	if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN || CrazyDave::state != CrazyDaveState::CRAZY_DAVE_OFF)
	{
		aPosX = 450 - mX;
	}

	g->mColorizeImages = true;
	int anAlpha = ClampInt(255 * mCoinBankFadeCount.Ticks(mBoardUiTimeNs) / 15, 0, 255);
	g->mColor = Color(255, 255, 255, anAlpha);
	g->DrawImage(Sexy::IMAGE_COINBANK, aPosX, aPosY);

	g->mColor = Color(180, 255, 90, anAlpha);
	g->mFont = Sexy::FONT_CONTINUUMBOLD14;
	SexyString aCoinLabel = Lawn::GetMoneyString(Lawn::playerInfo->mCoins);
	g->DrawString(aCoinLabel, aPosX + 116 - Sexy::FONT_CONTINUUMBOLD14->StringWidth(aCoinLabel), aPosY + 24);
	g->mColorizeImages = false;
}

//0x41A430
void Board::InvalidateLightCoverage(SeedType seed)
{
	if (seed == SEED_PLANTERN || seed == SEED_TORCHWOOD)
		PlantIndex::lightDirty = true;
}

// Recompute once after a batch of changes. Overlapping lights stack for fog,
// while vases only need a yes/no answer from nearby Planterns.
static void RefreshLightCoverage(Board& board, int shift)
{
	static_assert(GRID_ITEM_COLUMNS * MAX_GRID_SIZE_Y <= 64);
	PlantIndex::planternCoverage = 0;
	std::memset(PlantIndex::fogLights, 0, sizeof(PlantIndex::fogLights));
	PlantIndex::fogShift = shift;
	PlantIndex::lightDirty = false;
	Plant* plant = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::plants.IsAllocated(poolSlot))
			continue;
		plant = &BoardState::plants[poolSlot];
		if (board.IsPlantDeadAt(poolSlot)) continue;
		const bool lamp = plant->mSeedType == SEED_PLANTERN;
		if ((!lamp && plant->mSeedType != SEED_TORCHWOOD) || plant->NotOnGround())
			continue;
		const int col = plant->mPlantCol;
		const int row = plant->mRow;
		if (lamp)
		{
			for (int y = std::max(0, row - 1); y <= std::min(MAX_GRID_SIZE_Y - 1, row + 1); ++y)
				for (int x = std::max(0, col - 1); x <= std::min(GRID_ITEM_COLUMNS - 1, col + 1); ++x)
					PlantIndex::planternCoverage |= uint64_t{1} << (y * GRID_ITEM_COLUMNS + x);
		}

		const int center = col - shift;
		const int radius = lamp ? 3 : 1;
		for (int x = std::max(0, center - radius); x <= std::min(MAX_GRID_SIZE_X - 1, center + radius); ++x)
		{
			const int dx = std::abs(x - center);
			const int dy = lamp ? std::min(2, 4 - dx) : 1 - dx;
			for (int y = std::max(0, row - dy); y <= std::min(MAX_GRID_SIZE_Y, row + dy); ++y)
				++PlantIndex::fogLights[x][y];
		}
	}
}

static Plant* FindNearbyPlant(Board& board, int theGridX, int theGridY, SeedType type)
{
	unsigned aBestSlot = PLANT_POOL_CAPACITY;
	const auto consider = [&](Plant& thePlant)
	{
		if (thePlant.mSeedType == type && !thePlant.NotOnGround())
			aBestSlot = std::min(aBestSlot, board.PlantSlotOf(&thePlant));
	};

	for (int y = std::max(0, theGridY - 1); y <= std::min(MAX_GRID_SIZE_Y - 1, theGridY + 1); ++y)
		for (int x = std::max(0, theGridX - 1); x <= std::min(MAX_GRID_SIZE_X - 1, theGridX + 1); ++x)
			for (auto* aPlant = board.FirstCellAnchor(y, x, PLANT_CELL_NORMAL); aPlant; aPlant = board.NextCellAnchor(aPlant))
				consider(*aPlant);

	return board.PlantAtSlot(aBestSlot);
}

bool Board::HasPlanternNearPot(int col, int row)
{
	if (static_cast<unsigned>(col) >= GRID_ITEM_COLUMNS || static_cast<unsigned>(row) >= MAX_GRID_SIZE_Y)
		return false;
	if (PlantIndex::lightDirty)
		RefreshLightCoverage(*this, static_cast<int>((mFogOffset + 50) / 100));
	return (PlantIndex::planternCoverage >> (row * GRID_ITEM_COLUMNS + col)) & 1;
}

//0x41A5D0
void Board::UpdateFog()
{
	if (!StageHasFog())
		return;

	const int shift = static_cast<int>((mFogOffset + 50) / 100);
	if (PlantIndex::lightDirty || shift != PlantIndex::fogShift)
		RefreshLightCoverage(*this, shift);

	const int fade = mFogBlownCountDown.Due(mFieldTimeNs) ? 3 : mFogBlownCountDown.Remaining(mFieldTimeNs) < Sexy::TicksToNs(2000) ? 1 : 20;
	const int left = LeftFogColumn();
	for (int x = left; x < MAX_GRID_SIZE_X; ++x)
	{
		const int limit = x == left ? 200 : 255;
		for (int y = 0; y <= MAX_GRID_SIZE_Y; ++y)
		{
			const int fog = std::min(mGridCelFog[x][y] + fade, limit);
			mGridCelFog[x][y] = std::max(0, fog - 2 * fade * PlantIndex::fogLights[x][y]);
		}
	}
}

//0x41A730
void Board::DrawFog(Graphics* g)
{
	Image* aImageFog = Sexy::IMAGE_FOG;
	const Rect aFogFrame(0, 0, 210, 190);
	for (int x = 0; x < MAX_GRID_SIZE_X; x++)
	{
		for (int y = 0; y < MAX_GRID_SIZE_Y + 1; y++)
		{
			int aFadeAmount = mGridCelFog[x][y];
			if (aFadeAmount == 0)
				continue;

			// 取得格子内的雾的形状（第 6 行的雾的形状采用与第 0 行相同）
			// { sub eax,edx } 向前 [y / 6] 列，但 y 超出上限 y - 5 行，故相当于列不变，行 = y % 6；
			int aCelLook = mGridCelLook[x][y % MAX_GRID_SIZE_Y];
			int aCelCol = aCelLook % 8;
			// 本格浓雾横坐标 = 列 * 80 + 浓雾偏移 - 15，纵坐标 = 行 * 85 + 20
			float aPosX = x * 80 + mFogOffset - 15;
			float aPosY = y * 85 + 20;
			// 900 帧和 500 帧两个周期的最小公倍数为 4500；先取模可避免长时间运行后 float 丢失相位精度。
			constexpr std::uint64_t FOG_ANIMATION_PERIOD_NS = 45'000'000'000;
			float aTime = static_cast<float>(double(mLevelTimeNs % FOG_ANIMATION_PERIOD_NS) /
				10'000'000.0) * PI * 2;
			// 与行、列有关的初始相位
			float aPhaseX = 6 * PI * x / MAX_GRID_SIZE_X;
			float aPhaseY = 6 * PI * y / (MAX_GRID_SIZE_Y + 1);
			// 根据初相和时间计算当前相位
			float aMotion = 13 + 4 * sin(aTime / 900 + aPhaseY) + 8 * sin(aTime / 500 + aPhaseX);

			int aColorVariant = 255 - aCelLook * 1.5 - aMotion * 1.5;
			int aLightnessVariant = 255 - aCelLook - aMotion;
			g->mColorizeImages = true;
			g->mColor = Color(aColorVariant, aColorVariant, aLightnessVariant, aFadeAmount);
			const Rect aFogSource(aCelCol * aFogFrame.mWidth, 0, aFogFrame.mWidth, aFogFrame.mHeight);
			g->DrawImage(aImageFog, aPosX, aPosY, aFogSource);

			if (x == MAX_GRID_SIZE_X - 1)
			{
				g->DrawImage(aImageFog, aPosX + 80, aPosY, aFogSource);
			}
			g->mColorizeImages = false;
		}
	}
}

//0x41AA00
bool Board::IsScaryPotterDaveTalking()
{
	return Lawn::IsScaryPotterLevel() && mNextSurvivalStageCounter.Pending(mEndSequenceTimeNs) && CrazyDave::state != CrazyDaveState::CRAZY_DAVE_OFF;
}

//0x41AA40
void Board::DrawUITop(Graphics* g)
{
	Rect aScreenRect = App::screenBounds;
	aScreenRect.Offset(-mX, -mY);

	if (StageHasFog())
	{
		DrawTopRightUI(g);
	}

	if (mTimeStopEnd.Pending(mBoardUiTimeNs))
	{
		g->mColor = Color(200, 200, 200, 210);
		g->FillRect(aScreenRect);
	}

	if (Lawn::gameScene == GameScenes::SCENE_PLAYING || Lawn::gameMode == GameMode::GAMEMODE_TREE_OF_WISDOM)
	{
		DrawProgressMeter(g);
		DrawLevel(g);
	}
	if (mStoreButton && Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_LAST_STAND)
	{
		mStoreButton->Draw(g);
	}

	if (Lawn::gameMode == GameMode::GAMEMODE_INTRO && mCutScene->mUpsellHideBoard)
	{
		g->mColor = Color(0, 0, 0);
		g->FillRect(aScreenRect);
	}

	if (Lawn::gameMode == GameMode::GAMEMODE_INTRO)
	{
		mCutScene->DrawIntro(g);
	}

	if (Lawn::gameScene == GameScenes::SCENE_LEVEL_INTRO ||
		Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN ||
		Lawn::gameMode == GameMode::GAMEMODE_TREE_OF_WISDOM ||
		IsScaryPotterDaveTalking())
	{
		Graphics aScreenSpace(*g);
		aScreenSpace.mTransX -= mX;
		aScreenSpace.mTransY -= mY;
		CrazyDave::Draw(&aScreenSpace);
	}

	if (mAdvice->mMessageStyle != MessageStyle::MESSAGE_STYLE_SLOT_MACHINE)
	{
		mAdvice->Draw(g);
	}

    DrawTouchCursors(g);
	if (!mTimeStopEnd.Pending(mBoardUiTimeNs) && mCursorObject->mVisible)
	{
		ActorDrawScope translation(*g, mCursorObject->mX, mCursorObject->mY);
		mCursorObject->Draw(g);
	}

	if (Lawn::gameScene == GameScenes::SCENE_LEVEL_INTRO && UI::seedChooserScreen &&
		mCutScene->mSeedChoosing)
		UI::seedChooserScreen->DrawZombieToolTip(g);
	else if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN ||
		Lawn::gameMode == GameMode::GAMEMODE_TREE_OF_WISDOM)
		mToolTip->Draw(g, Rect(App::screenBounds.mX - mX, -mY,
			App::screenBounds.mWidth, std::min(BOARD_HEIGHT, mToolTip->mMaxBottom)));
	else
		mToolTip->Draw(g);
	DrawDebugText(g);
	DrawDebugObjectRects(g);
}

//0x41ACF0
void Board::Draw(Graphics* g)
{
	if (App::GetDialog(Dialogs::DIALOG_STORE) || App::GetDialog(Dialogs::DIALOG_ALMANAC))
		return;


	if (mDrawCount && mCutScene->mPreloaded)
	{
		static const unsigned int aTickCount = SexyGetTickCount();
		const int aIntervalDraws = Sexy::FrameCounterMath::SignedDelta32(
			static_cast<uint32_t>(mDrawCount), static_cast<uint32_t>(mIntervalDrawCountStart));
		const int aInterval = Sexy::FrameCounterMath::SignedDelta32(aTickCount, static_cast<std::uint32_t>(mIntervalDrawTimeNs / 1'000'000));
		if (aInterval > 10000)
		{
			const float aIntervalFPS = Sexy::FrameCounterMath::BoardIntervalFps(aIntervalDraws, aInterval);
			if (mMinFPS > aIntervalFPS)
			{
				mMinFPS = aIntervalFPS;
			}
			mIntervalDrawCountStart = mDrawCount;
			mIntervalDrawTimeNs = std::uint64_t(static_cast<std::uint32_t>(aTickCount)) * 1'000'000;
		}
	}
	else
	{
		ResetFPSStats();
	}

	mDrawCount = Sexy::FrameCounterMath::IncrementSigned32(mDrawCount);
	DrawGameObjects(g);
}

//0x41AE60
// GOTY @Patoke: 0x41D910
void Board::SetMustacheMode(bool theEnableMustache)
{
	Lawn::PlayFoley(FoleyType::FOLEY_POLEVAULT);
	mMustacheMode = theEnableMustache;
	Cheats::mustacheMode = theEnableMustache;
	// 1073 SetMustacheMode (0x41D910) grants the immediate in-level popup here.
	ReportAchievement::GiveAchievement(MustacheMode, true);

	Zombie* aZombie = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::zombies.IsAllocated(poolSlot))
			continue;
		aZombie = &BoardState::zombies[poolSlot];
		if (IsZombieDeadAt(poolSlot)) continue;
		aZombie->EnableMustache(theEnableMustache);
	}
}

//0x41AF00
void Board::SetFutureMode(bool theEnableFuture)
{
	Lawn::PlaySample(Sexy::SOUND_BOING);
	mFutureMode = theEnableFuture;
	Cheats::futureMode = theEnableFuture;

	Zombie* aZombie = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::zombies.IsAllocated(poolSlot))
			continue;
		aZombie = &BoardState::zombies[poolSlot];
		if (IsZombieDeadAt(poolSlot)) continue;
		aZombie->EnableFuture(theEnableFuture);
	}
}

//0x41AF60
void Board::SetPinataMode(bool theEnablePinata)
{
	Lawn::PlayFoley(FoleyType::FOLEY_JUICY);
	mPinataMode = theEnablePinata;
	Cheats::pinataMode = theEnablePinata;
}

//0x41AFD0
void Board::SetDanceMode(bool theEnableDance)
{
	Lawn::PlayFoley(FoleyType::FOLEY_DANCER);
	mDanceMode = theEnableDance;
	Cheats::danceMode = theEnableDance;

	Zombie* aZombie = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::zombies.IsAllocated(poolSlot))
			continue;
		aZombie = &BoardState::zombies[poolSlot];
		if (!IsZombieDeadAt(poolSlot))
			aZombie->EnableDance(static_cast<std::int64_t>(mLevelTimeNs));
	}
}

//0x41B0D0
void Board::SetSuperMowerMode(bool theEnableSuperMower)
{
	Lawn::PlayFoley(FoleyType::FOLEY_ZAMBONI);
	mSuperMowerMode = theEnableSuperMower;
	Cheats::superMowerMode = theEnableSuperMower;

	LawnMower* aLawnMower = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::lawnMowers.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::lawnMowers.IsAllocated(poolSlot))
			continue;
		aLawnMower = &BoardState::lawnMowers[poolSlot];
		aLawnMower->EnableSuperMower(theEnableSuperMower);
	}
}

void Board::SetDaisyMode(bool theEnableDaisy)
{
	Lawn::PlaySample(SOUND_LOADINGBAR_FLOWER);
	mDaisyMode = theEnableDaisy;
	Cheats::daisyMode = theEnableDaisy;
}

void Board::SetSukhbirMode(bool theEnableSukhbir)
{
	Lawn::PlaySample(Sexy::SOUND_SUKHBIR);
	mSukhbirMode = theEnableSukhbir;
	Cheats::sukhbirMode = theEnableSukhbir;
}

//0x41B1D0
void Board::DoTypingCheck(KeyCode theKey)
{
	if (Cheats::konamiCheck->Check(theKey))
	{
		Lawn::PlayFoley(FoleyType::FOLEY_DROP);
		return;
	}
	if (Cheats::mustacheCheck->Check(theKey) || Cheats::moustacheCheck->Check(theKey))
	{
		SetMustacheMode(!mMustacheMode);
		return;
	}
	if (Cheats::superMowerCheck->Check(theKey) || Cheats::superMowerCheck2->Check(theKey))
	{
		SetSuperMowerMode(!mSuperMowerMode);
		return;
	}
	if (Cheats::futureCheck->Check(theKey))
	{
		SetFutureMode(!mFutureMode);
		return;
	}
	if (Cheats::pinataCheck->Check(theKey))
	{
		if (Cheats::CanDoPinataMode())
		{
			SetPinataMode(!mPinataMode);
			return;
		}
		else
		{
			if (Lawn::gameScene == GameScenes::SCENE_PLAYING)
			{
				DisplayAdvice(gStr.CANT_USE_CODE, MessageStyle::MESSAGE_STYLE_BIG_MIDDLE_FAST, AdviceType::ADVICE_NONE);
			}
			Lawn::PlaySample(Sexy::SOUND_BUZZER);
			return;
		}
	}
	if (Cheats::danceCheck->Check(theKey))
	{
		if (Cheats::CanDoDanceMode())
		{
			SetDanceMode(!mDanceMode);
			return;
		}
		else
		{
			if (Lawn::gameScene == GameScenes::SCENE_PLAYING)
			{
				DisplayAdvice(gStr.CANT_USE_CODE, MessageStyle::MESSAGE_STYLE_BIG_MIDDLE_FAST, AdviceType::ADVICE_NONE);
			}
			Lawn::PlaySample(Sexy::SOUND_BUZZER);
			return;
		}
	}
	if (Cheats::daisyCheck->Check(theKey))
	{
		if (Cheats::CanDoDaisyMode())
		{
			SetDaisyMode(!mDaisyMode);
			return;
		}
		else
		{
			if (Lawn::gameScene == GameScenes::SCENE_PLAYING)
			{
				DisplayAdvice(gStr.CANT_USE_CODE, MessageStyle::MESSAGE_STYLE_BIG_MIDDLE_FAST, AdviceType::ADVICE_NONE);
			}
			Lawn::PlaySample(Sexy::SOUND_BUZZER);
			return;
		}
	}
	if (Cheats::sukhbirCheck->Check(theKey))
	{
		SetSukhbirMode(!mSukhbirMode);
		return;
	}
}

//0x41B820
void Board::KeyDown(KeyCode theKey)
{
	DoTypingCheck(theKey);

	if (Lawn::gameScene == GameScenes::SCENE_LEVEL_INTRO &&
		Lawn::gameMode != GameMode::GAMEMODE_LIMBO_ZEN_GARDEN &&
		Lawn::gameMode != GameMode::GAMEMODE_TREE_OF_WISDOM)
	{
		mCutScene->KeyDown(theKey);
	}
	else if (theKey == KeyCode::KEYCODE_RETURN || theKey == KeyCode::KEYCODE_SPACE)
	{
		if (IsScaryPotterDaveTalking() && CrazyDave::messageIndex != -1)
		{
			mChallenge->AdvanceCrazyDaveDialog();
		}
		else if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN || Lawn::gameMode == GameMode::GAMEMODE_TREE_OF_WISDOM)
		{
			Lawn::zenGarden->AdvanceCrazyDaveDialog();
		}
		else if (theKey == KeyCode::KEYCODE_SPACE && Lawn::CanPauseNow())
		{
			Lawn::PlaySample(Sexy::SOUND_PAUSE);
			UI::DoPauseDialog();
		}
	}
	else if (theKey == KeyCode::KEYCODE_ESCAPE)
	{
		if (mCursorObject->mCursorType != CursorType::CURSOR_TYPE_NORMAL)
		{
			RefreshSeedPacketFromCursor();
		}
		else if (CanInteractWithBoardButtons() && Lawn::gameScene != GameScenes::SCENE_ZOMBIES_WON)
		{
			UI::DoNewOptions(false);
		}
	}
}

static void TodCrash()
{
	TOD_ASSERT(false, "Crash%s", "!!!!");
}

namespace
{
// 智慧树作弊数字键 '0'-'8' → mChallengeRecords 记录值表（B 形态；平移下标 theChar-'0'）。
constexpr int kTreeWisdomCheatRecord[9] = { 0, 9, 19, 29, 39, 49, 98, 498, 998 };
static_assert(sizeof(kTreeWisdomCheatRecord) / sizeof(kTreeWisdomCheatRecord[0]) == 9,
	"智慧树作弊键表槽位须覆盖 '0'..'8'");
}  // namespace

//0x41B950（原版中废弃）
void Board::KeyChar(SexyChar theChar)
{
	if (!App::debugKeysEnabled)
		return;

	TodTraceAndLog("Board cheat key '%c'", theChar);

	if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN)
	{
		if (theChar == ('m'))
		{
			if (!Lawn::zenGarden->IsZenGardenFull(true))
			{
				PottedPlant aPottedPlant;
				aPottedPlant.InitializePottedPlant(SeedType::SEED_MARIGOLD);
				aPottedPlant.mDrawVariation = (DrawVariation)RandRangeInt((int)DrawVariation::VARIATION_MARIGOLD_WHITE, (int)DrawVariation::VARIATION_MARIGOLD_LIGHT_GREEN);
				Lawn::zenGarden->AddPottedPlant(&aPottedPlant);
			}
			return;
		}

		if (theChar == ('+'))
		{
			if (!Lawn::zenGarden->IsZenGardenFull(true))
			{
				PottedPlant aPottedPlant;
				aPottedPlant.InitializePottedPlant(Lawn::zenGarden->PickRandomSeedType());
				Lawn::zenGarden->AddPottedPlant(&aPottedPlant);
			}
			return;
		}

		if (theChar == ('a'))
		{
			if (!Lawn::zenGarden->IsZenGardenFull(true))
			{
				PottedPlant aPottedPlant;
				aPottedPlant.InitializePottedPlant(Lawn::zenGarden->PickRandomSeedType());
				aPottedPlant.mPlantAge = PottedPlantAge::PLANTAGE_FULL;
				Lawn::zenGarden->AddPottedPlant(&aPottedPlant);
			}
			return;
		}

		if (theChar == ('f'))
		{
			Plant* aPlant = nullptr;
			for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
			{
				if (!BoardState::plants.IsAllocated(poolSlot))
					continue;
				aPlant = &BoardState::plants[poolSlot];
				if (IsPlantDeadAt(poolSlot)) continue;
				if (GetZenToolAt(aPlant->mPlantCol, aPlant->mRow) == nullptr && aPlant->mPottedPlantIndex >= 0)
				{
					PottedPlant* aPottedPlant = Lawn::zenGarden->PottedPlantFromIndex(aPlant->mPottedPlantIndex);
					PottedPlantNeed aNeed = Lawn::zenGarden->GetPlantsNeed(aPottedPlant);
					if (aNeed == PottedPlantNeed::PLANTNEED_WATER)
					{
						HighlightPlant(*this, *aPlant);
						Lawn::zenGarden->MouseDownWithFeedingTool((aPlant->mX), (aPlant->mY), CursorType::CURSOR_TYPE_WATERING_CAN);
						return;
					}
					else if (aNeed == PottedPlantNeed::PLANTNEED_FERTILIZER)
					{
						HighlightPlant(*this, *aPlant);
						if (Lawn::playerInfo->mPurchases[(int)StoreItem::STORE_ITEM_FERTILIZER] <= PURCHASE_COUNT_OFFSET)
						{
							Lawn::playerInfo->mPurchases[(int)StoreItem::STORE_ITEM_FERTILIZER] = PURCHASE_COUNT_OFFSET + 1;
						}
						Lawn::zenGarden->MouseDownWithFeedingTool((aPlant->mX), (aPlant->mY), CursorType::CURSOR_TYPE_FERTILIZER);
						return;
					}
					else if (aNeed == PottedPlantNeed::PLANTNEED_BUGSPRAY)
					{
						HighlightPlant(*this, *aPlant);
						if (Lawn::playerInfo->mPurchases[(int)StoreItem::STORE_ITEM_BUG_SPRAY] <= PURCHASE_COUNT_OFFSET)
						{
							Lawn::playerInfo->mPurchases[(int)StoreItem::STORE_ITEM_BUG_SPRAY] = PURCHASE_COUNT_OFFSET + 1;
						}
						Lawn::zenGarden->MouseDownWithFeedingTool((aPlant->mX), (aPlant->mY), CursorType::CURSOR_TYPE_BUG_SPRAY);
						return;
					}
					else if (aNeed == PottedPlantNeed::PLANTNEED_PHONOGRAPH)
					{
						HighlightPlant(*this, *aPlant);
						Lawn::zenGarden->MouseDownWithFeedingTool((aPlant->mX), (aPlant->mY), CursorType::CURSOR_TYPE_PHONOGRAPH);
						return;
					}
				}
			}
			return;
		}

		if (theChar == ('r'))
		{
			Plant* aPlant = nullptr;
			for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
			{
				if (!BoardState::plants.IsAllocated(poolSlot))
					continue;
				aPlant = &BoardState::plants[poolSlot];
				if (IsPlantDeadAt(poolSlot)) continue;
				if (aPlant->mPottedPlantIndex >= 0)
				{
					TOD_ASSERT(aPlant->mPottedPlantIndex < Lawn::playerInfo->mNumPottedPlants);
					PottedPlant* aPottedPlant = &Lawn::playerInfo->mPottedPlant[aPlant->mPottedPlantIndex];
					aPottedPlant->mLastWateredTime = 0;
					aPottedPlant->mLastNeedFulfilledTime = 0;
					aPottedPlant->mLastFertilizedTime = 0;
					aPottedPlant->mLastChocolateTime = 0;
				}
			}
			return;
		}

		if (theChar == ('s'))
		{
			if (Lawn::zenGarden->IsStinkySleeping())
			{
				Lawn::zenGarden->WakeStinky();
			}
			else
			{
				Lawn::zenGarden->ResetStinkyTimers();
			}
			return;
		}

		if (theChar == ('c'))
		{
			if (Lawn::playerInfo->mPurchases[(int)StoreItem::STORE_ITEM_CHOCOLATE] < PURCHASE_COUNT_OFFSET)
			{
				Lawn::playerInfo->mPurchases[(int)StoreItem::STORE_ITEM_CHOCOLATE] = PURCHASE_COUNT_OFFSET + 1;
			}
			else
			{
				Lawn::playerInfo->mPurchases[(int)StoreItem::STORE_ITEM_CHOCOLATE]++;
			}
			return;
		}

		if (theChar == (']'))
		{
			PottedPlant* aPottedPlant = Lawn::zenGarden->GetPottedPlantInWheelbarrow();
			if (aPottedPlant)
			{
				aPottedPlant->mSeedType = (SeedType)((int)aPottedPlant->mSeedType + 1);
				if (aPottedPlant->mSeedType == SeedType::SEED_GATLINGPEA)
				{
					aPottedPlant->mSeedType = SeedType::SEED_PEASHOOTER;
				}
				if (aPottedPlant->mSeedType == SeedType::SEED_FLOWERPOT)
				{
					aPottedPlant->mSeedType = SeedType::SEED_KERNELPULT;
				}
			}
			return;
		}
	}

	if (Lawn::gameMode == GameMode::GAMEMODE_TREE_OF_WISDOM)
	{
		if (theChar == ('f'))
		{
			if (Lawn::playerInfo->mPurchases[(int)StoreItem::STORE_ITEM_TREE_FOOD] <= PURCHASE_COUNT_OFFSET)
			{
				Lawn::playerInfo->mPurchases[(int)StoreItem::STORE_ITEM_TREE_FOOD] = PURCHASE_COUNT_OFFSET + 1;
			}
			mChallenge->TreeOfWisdomFertilize();
		}
		else if (theChar == ('g'))
		{
			mChallenge->TreeOfWisdomGrow();
		}
		else if (theChar == ('b'))
		{
			mChallenge->mChallengeStateCounter.Arm(mChallenge->mStateTimeNs, 1);
		}
		else if (theChar >= ('0') && theChar <= ('8'))
		{
			// B 形态 -> 常量表（上方 kTreeWisdomCheatRecord，theChar-'0' 平移下标）
			Lawn::playerInfo->mChallengeRecords[Lawn::GetCurrentChallengeIndex()] = kTreeWisdomCheatRecord[theChar - ('0')];
			mChallenge->TreeOfWisdomGrow();
		}

		return;
	}

	if (theChar == ('<'))
	{
		UI::DoNewOptions(false);
	}
	else if (theChar == ('l'))
	{
		UI::DoCheatDialog();
	}
	else if (theChar == ('#'))
	{
		if (Lawn::IsSurvivalMode())
		{
			if (Lawn::gameScene == GameScenes::SCENE_LEVEL_INTRO)
			{
				return;
			}

			mCurrentWave = mNumWaves;
			mChallenge->mSurvivalStage += 5;
			RemoveAllZombies();
			FadeOutLevel();
		}
	}
	else if (theChar == ('!'))
	{
		Lawn::boardResult = BoardResult::BOARDRESULT_CHEAT;
		if (IsLastStandStageWithRepick())
		{
			if (mNextSurvivalStageCounter.Due(mEndSequenceTimeNs))
			{
				mCurrentWave = mNumWaves;
				RemoveAllZombies();
				FadeOutLevel();
			}
		}
		else if ((Lawn::IsScaryPotterLevel() && !IsFinalScaryPotterStage()) || Lawn::IsEndlessIZombie(Lawn::gameMode))
		{
			if (mNextSurvivalStageCounter.Due(mEndSequenceTimeNs))
			{
				RemoveAllZombies();
				FadeOutLevel();
			}
		}
		else if (Lawn::IsSurvivalMode())
		{
			if (Lawn::gameScene == GameScenes::SCENE_LEVEL_INTRO)
			{
				return;
			}

			mCurrentWave = mNumWaves;
			//if (!IsSurvivalStageWithRepick())
			//{
				RemoveAllZombies();
			//}
			FadeOutLevel();
		}
		else
		{
			RemoveAllZombies();
			FadeOutLevel();
			mBoardFadeOutCounter.Arm(mEndSequenceTimeNs, 200);
		}
	}
	else if (theChar == ('+'))
	{
		Lawn::boardResult = BoardResult::BOARDRESULT_CHEAT;
		if (IsLastStandStageWithRepick())
		{
			if (mNextSurvivalStageCounter.Due(mEndSequenceTimeNs))
			{
				mCurrentWave = mNumWaves;
				RemoveAllZombies();
				FadeOutLevel();
			}
		}
		else if ((Lawn::IsScaryPotterLevel() && !IsFinalScaryPotterStage()) || Lawn::IsEndlessIZombie(Lawn::gameMode))
		{
			if (mNextSurvivalStageCounter.Due(mEndSequenceTimeNs))
			{
				RemoveAllZombies();
				FadeOutLevel();
			}
		}
		else if (Lawn::IsSurvivalEndless(Lawn::gameMode))
		{
			if (Lawn::gameScene == GameScenes::SCENE_LEVEL_INTRO)
			{
				return;
			}

			mCurrentWave = mNumWaves;
			RemoveAllZombies();
			FadeOutLevel();
		}
		else if (Lawn::IsSurvivalMode())
		{
			mChallenge->mSurvivalStage = 5;
			RemoveAllZombies();
			FadeOutLevel();
			mBoardFadeOutCounter.Arm(mEndSequenceTimeNs, 200);
		}
		else
		{
			RemoveAllZombies();
			FadeOutLevel();
			mBoardFadeOutCounter.Arm(mEndSequenceTimeNs, 200);
		}
	}
	else
	{
		switch (theChar)
		{
		case '8':
			Lawn::easyPlantingCheat = !Lawn::easyPlantingCheat;
			break;
		case '7':
			Cheats::ToggleSlowMo();
			break;
		case '6':
			Cheats::ToggleFastMo();
			break;
		case 'z':
			mDebugTextMode = static_cast<DebugTextMode>(static_cast<int>(mDebugTextMode) + 1);
			if (mDebugTextMode > DebugTextMode::DEBUG_TEXT_COLLISION)
				mDebugTextMode = DebugTextMode::DEBUG_TEXT_NONE;
			break;
		}
	}

	if (Lawn::gameScene != GameScenes::SCENE_PLAYING)
	{
		return;
	}

	Zombie* aBossZombie = GetBossZombie();
	if (aBossZombie && !aBossZombie->IsDeadOrDying())
	{
		if (theChar == ('b'))
		{
			aBossZombie->mBoss->mBossBungeeCounter.Arm(aBossZombie->ImmobilizedUntil(mLevelTimeNs), 0);
			return;
		}
		if (theChar == ('u'))
		{
			aBossZombie->mSummonCounter.Arm(aBossZombie->ImmobilizedUntil(mLevelTimeNs), 0);
			return;
		}
		if (theChar == ('s'))
		{
			aBossZombie->mBoss->mBossStompCounter.Arm(aBossZombie->ImmobilizedUntil(mLevelTimeNs), 0);
			return;
		}
		if (theChar == ('r'))
		{
			aBossZombie->BossRVAttack(static_cast<std::int64_t>(mLevelTimeNs));
			return;
		}
		if (theChar == ('h'))
		{
			aBossZombie->mBoss->mBossHeadCounter.Arm(aBossZombie->ImmobilizedUntil(mLevelTimeNs), 0);
			return;
		}
		if (theChar == ('d'))
		{
			aBossZombie->TakeDamage(static_cast<std::int64_t>(mLevelTimeNs), Effects::animations->mVisualTimeNs, static_cast<std::int64_t>(mLevelTimeNs), 10000, 0U);
			return;
		}
	}

	if (Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_WAR_AND_PEAS || Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_WAR_AND_PEAS_2)
	{
		if (theChar == ('w'))
		{
			AddZombie(ZombieType::ZOMBIE_WALLNUT_HEAD, Zombie::ZOMBIE_WAVE_DEBUG);
			return;
		}
		if (theChar == ('t'))
		{
			AddZombie(ZombieType::ZOMBIE_TALLNUT_HEAD, Zombie::ZOMBIE_WAVE_DEBUG);
			return;
		}
		if (theChar == ('j'))
		{
			AddZombie(ZombieType::ZOMBIE_JALAPENO_HEAD, Zombie::ZOMBIE_WAVE_DEBUG);
			return;
		}
		if (theChar == ('g'))
		{
			AddZombie(ZombieType::ZOMBIE_GATLING_HEAD, Zombie::ZOMBIE_WAVE_DEBUG);
			return;
		}
		if (theChar == ('s'))
		{
			AddZombie(ZombieType::ZOMBIE_SQUASH_HEAD, Zombie::ZOMBIE_WAVE_DEBUG);
			return;
		}
	}

	if (theChar == ('q'))
	{
		if (Lawn::IsSurvivalEndless(Lawn::gameMode))
		{
			Lawn::easyPlantingCheat = true;
			for (int y = 0; y < MAX_GRID_SIZE_X; y++)
			{
				for (int x = 0; x < MAX_GRID_SIZE_Y; x++)
				{
					if (CanPlantAt(x, y, SeedType::SEED_LILYPAD) == PlantingReason::PLANTING_OK)
					{
						AddPlant(x, y, SeedType::SEED_LILYPAD, SeedType::SEED_NONE);
					}
					if (CanPlantAt(x, y, SeedType::SEED_PUMPKINSHELL) == PlantingReason::PLANTING_OK)
					{
						if (x <= 6 || IsPoolSquare(x, y))
						{
							AddPlant(x, y, SeedType::SEED_PUMPKINSHELL, SeedType::SEED_NONE);
						}
					}
					if (CanPlantAt(x, y, SeedType::SEED_GATLINGPEA) == PlantingReason::PLANTING_OK)
					{
						if (x < 5)
						{
							AddPlant(x, y, SeedType::SEED_GATLINGPEA, SeedType::SEED_NONE);
						}
						else if (x == 5)
						{
							AddPlant(x, y, SeedType::SEED_TORCHWOOD, SeedType::SEED_NONE);
						}
						else if (x == 6)
						{
							AddPlant(x, y, SeedType::SEED_SPLITPEA, SeedType::SEED_NONE);
						}
						else if (y == 2 || y == 3)
						{
							AddPlant(x, y, SeedType::SEED_GLOOMSHROOM, SeedType::SEED_NONE);
							if (CanPlantAt(x, y, SeedType::SEED_INSTANT_COFFEE) == PlantingReason::PLANTING_OK)
							{
								AddPlant(x, y, SeedType::SEED_INSTANT_COFFEE, SeedType::SEED_NONE);
							}
						}
					}
				}
			}
		}
		else if (Lawn::IsIZombieLevel())
		{
			Lawn::easyPlantingCheat = true;
			for (int i = 0; i < 5; i++)
			{
				mChallenge->IZombiePlaceZombie(ZombieType::ZOMBIE_FOOTBALL, 6, i);
			}
		}
		else
		{
			Lawn::easyPlantingCheat = true;
			for (int y = 0; y < MAX_GRID_SIZE_Y; ++y)
			{
				for (int x = 0; x < MAX_GRID_SIZE_X; ++x)
				{
					if (StageHasRoof() && CanPlantAt(x, y, SeedType::SEED_FLOWERPOT) == PlantingReason::PLANTING_OK)
					{
						AddPlant(x, y, SeedType::SEED_FLOWERPOT, SeedType::SEED_NONE);
					}
					if (CanPlantAt(x, y, SeedType::SEED_LILYPAD) == PlantingReason::PLANTING_OK)
					{
						AddPlant(x, y, SeedType::SEED_LILYPAD, SeedType::SEED_NONE);
					}
					if (CanPlantAt(x, y, SeedType::SEED_THREEPEATER) == PlantingReason::PLANTING_OK)
					{
						AddPlant(x, y, SeedType::SEED_THREEPEATER, SeedType::SEED_NONE);
					}
				}
			}

			const ZombieSpawningUpdateResult aChallengeResult = mChallenge->UpdateZombieSpawning();
			if (aChallengeResult == ZombieSpawningUpdateResult::USE_BOARD_WAVE_SCHEDULER)
			{
				int aWavesRemaining = std::min(mNumWaves - mCurrentWave, 20);
				while (aWavesRemaining)
				{
					SpawnZombieWave(mLevelTimeNs);
					aWavesRemaining--;
				}
			}

			if (Lawn::IsScaryPotterLevel())
			{
				GridItem* aGridItem = nullptr;
				for (unsigned gridSlot = 0; gridSlot < BoardState::gridItems.AllocationEnd(); ++gridSlot)
				{
					if (!BoardState::gridItems.IsAllocated(gridSlot))
						continue;
					aGridItem = &BoardState::gridItems[gridSlot];
					if (aGridItem->mGridItemType == GridItemType::GRIDITEM_SCARY_POT)
					{
						mChallenge->ScaryPotterOpenPot(aGridItem);
					}
				}
			}
		}

		return;
	}

	if (theChar == ('O'))
	{
		Lawn::easyPlantingCheat = true;
		for (int y = 0; y < MAX_GRID_SIZE_Y; y++)
		{
			for (int x = 0; x < 3; x++)
			{
				if (CanPlantAt(x, y, SeedType::SEED_FLOWERPOT) == PlantingReason::PLANTING_OK)
				{
					AddPlant(x, y, SeedType::SEED_FLOWERPOT, SeedType::SEED_NONE);
				}
			}
		}
		return;
	}

	if (theChar == ('b'))
	{
		AddZombie(ZombieType::ZOMBIE_BUNGEE, Zombie::ZOMBIE_WAVE_DEBUG);
		return;
	}
	if (theChar == ('o'))
	{
		AddZombie(ZombieType::ZOMBIE_FOOTBALL, Zombie::ZOMBIE_WAVE_DEBUG);
		return;
	}
	if (theChar == ('s'))
	{
		AddZombie(ZombieType::ZOMBIE_DOOR, Zombie::ZOMBIE_WAVE_DEBUG);
		return;
	}
	if (theChar == ('L'))
	{
		AddZombie(ZombieType::ZOMBIE_LADDER, Zombie::ZOMBIE_WAVE_DEBUG);
		return;
	}
	if (theChar == ('y'))
	{
		AddZombie(ZombieType::ZOMBIE_YETI, Zombie::ZOMBIE_WAVE_DEBUG);
		return;
	}
	if (theChar == ('a'))
	{
		AddZombie(ZombieType::ZOMBIE_FLAG, Zombie::ZOMBIE_WAVE_DEBUG);
		return;
	}
	if (theChar == ('w'))
	{
		AddZombie(ZombieType::ZOMBIE_NEWSPAPER, Zombie::ZOMBIE_WAVE_DEBUG);
		return;
	}
	if (theChar == ('F'))
	{
		AddZombie(ZombieType::ZOMBIE_BALLOON, Zombie::ZOMBIE_WAVE_DEBUG);
		return;
	}
	if (theChar == ('n'))
	{
		if (StageHasPool())
		{
			AddZombie(ZombieType::ZOMBIE_SNORKEL, Zombie::ZOMBIE_WAVE_DEBUG);
		}
	}
	if (theChar == ('c'))
	{
		AddZombie(ZombieType::ZOMBIE_TRAFFIC_CONE, Zombie::ZOMBIE_WAVE_DEBUG);
		return;
	}
	if (theChar == ('m'))
	{
		AddZombie(ZombieType::ZOMBIE_DANCER, Zombie::ZOMBIE_WAVE_DEBUG);
		return;
	}
	if (theChar == ('h'))
	{
		AddZombie(ZombieType::ZOMBIE_PAIL, Zombie::ZOMBIE_WAVE_DEBUG);
		return;
	}
	//if (theChar == ('H')
	//{
	//	AddZombie(ZombieType::ZOMBIE_PAIL, Zombie::ZOMBIE_WAVE_DEBUG);
	//	AddZombie(ZombieType::ZOMBIE_PAIL, Zombie::ZOMBIE_WAVE_DEBUG);
	//	AddZombie(ZombieType::ZOMBIE_PAIL, Zombie::ZOMBIE_WAVE_DEBUG);
	//	AddZombie(ZombieType::ZOMBIE_PAIL, Zombie::ZOMBIE_WAVE_DEBUG);
	//	AddZombie(ZombieType::ZOMBIE_PAIL, Zombie::ZOMBIE_WAVE_DEBUG);
	//	return;
	//}
	if (theChar == ('D'))
	{
		AddZombie(ZombieType::ZOMBIE_DIGGER, Zombie::ZOMBIE_WAVE_DEBUG);
		return;
	}
	if (theChar == ('p'))
	{
		AddZombie(ZombieType::ZOMBIE_POLEVAULTER, Zombie::ZOMBIE_WAVE_DEBUG);
		return;
	}
	if (theChar == ('P'))
	{
		AddZombie(ZombieType::ZOMBIE_POGO, Zombie::ZOMBIE_WAVE_DEBUG);
		return;
	}
	if (theChar == ('R'))
	{
		if (StageHasPool())
		{
			AddZombie(ZombieType::ZOMBIE_DOLPHIN_RIDER, Zombie::ZOMBIE_WAVE_DEBUG);
		}
		return;
	}
	else if(theChar == ('j'))
	{
		AddZombie(ZombieType::ZOMBIE_JACK_IN_THE_BOX, Zombie::ZOMBIE_WAVE_DEBUG);
		return;
	}
	if (theChar == ('g'))
	{
		AddZombie(ZombieType::ZOMBIE_GARGANTUAR, Zombie::ZOMBIE_WAVE_DEBUG);
		return;
	}
	if (theChar == ('G'))
	{
		AddZombie(ZombieType::ZOMBIE_REDEYE_GARGANTUAR, Zombie::ZOMBIE_WAVE_DEBUG);
		return;
	}
	if (theChar == ('i'))
	{
		AddZombie(ZombieType::ZOMBIE_ZAMBONI, Zombie::ZOMBIE_WAVE_DEBUG);
		return;
	}
	if (theChar == ('C'))
	{
		AddZombie(ZombieType::ZOMBIE_CATAPULT, Zombie::ZOMBIE_WAVE_DEBUG);
		return;
	}
	if (theChar == ('1'))
	{
		Plant* aPlant = GetTopPlantAt(0, 0, PlantPriority::TOPPLANT_ANY);
		if (aPlant)
		{
			const int col = aPlant->mPlantCol;
			const int row = aPlant->mRow;
			aPlant->Die(static_cast<std::int64_t>(mLevelTimeNs), Effects::animations->mVisualTimeNs, static_cast<std::int64_t>(mLevelTimeNs));
			mChallenge->ZombieAtePlant(col, row);
			return;
		}
	}
	if (theChar == ('B'))
	{
		mFogBlownCountDown.Arm(mFieldTimeNs, 2200);
		return;
	}
	if (theChar == ('t'))
	{
		if (!CanAddBobSled())
		{
			int aRow = Rand(5);
			int aPos = 400;
			if (StageHasPool())
			{
				aRow = Rand(2);
			}
			else if (StageHasRoof())
			{
				aPos = 500;
			}
			mIceTimer[aRow].Arm(mFieldTimeNs, 3000);
			mIceMinX[aRow] = aPos;
		}

		AddZombie(ZombieType::ZOMBIE_BOBSLED, Zombie::ZOMBIE_WAVE_DEBUG);
		return;
	}
	if (theChar == ('r'))
	{
		SpawnZombiesFromGraves(mLevelTimeNs);
		return;
	}
	if (theChar == ('0'))
	{
		AddSunMoney(100);
		Lawn::PlaySample(SOUND_BUTTONCLICK);
		return;
	}
	if (theChar == ('9'))
	{
		AddSunMoney(999999);
		Lawn::PlaySample(SOUND_BUTTONCLICK);
		return;
	}
	if (theChar == ('$'))
	{
		Lawn::playerInfo->AddCoins(100);
		Lawn::PlaySample(SOUND_BUTTONCLICK);
		mCoinBankFadeCount.Arm(mBoardUiTimeNs, 1000);
		return;
	}
	if (theChar == ('-'))
	{
		mSunMoney -= 100;
		if (mSunMoney < 0)
		{
			mSunMoney = 0;
		}
		return;
	}
	if (theChar == ('M'))
	{
		Lawn::music->mBurstOverride -= 2 - (Lawn::music->mBurstOverride != 1);
		return;
	}

	if (theChar == ('\3') && App::ctrlDown && Cheats::todCheatKeys)
	{
		TodCrash();
	}
}

//0x41B960
// GOTY @Patoke: 0x41E6E0
void Board::AddSunMoney(int theAmount)
{
	mSunMoney += theAmount;
	if (mSunMoney > 9990)
	{
		mSunMoney = 9990;
	}
	if (mSunMoney >= 8000)
	{
		if (Lawn::playerInfo && !Lawn::playerInfo->mEarnedAchievements[SunnyDays])
		{
			ReportAchievement::GiveAchievement(SunnyDays, true);
		}
	}
}

//0x41B9F0
int Board::CountCoinsBeingCollected()
{
	int aCount = 0;
	Pickup* aPickup = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::pickups.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::pickups.IsAllocated(poolSlot))
			continue;
		aPickup = &BoardState::pickups[poolSlot];
		if (aPickup->mIsBeingCollected && aPickup->IsMoney())
		{
			aCount += aPickup->GetCoinValue(aPickup->mType);
		}
	}
	return aCount;
}

//0x41BA60
bool Board::TakeSunMoney(int theAmount)
{
	if (CanTakeSunMoney(theAmount))
	{
		mSunMoney -= theAmount;
		return true;
	}

	Lawn::PlaySample(Sexy::SOUND_BUZZER);
	mOutOfMoneyEndTimeNs = static_cast<long long>(mLevelTimeNs) + 700'000'000LL;
	return false;
}

//0x41BAB0
bool Board::CanTakeSunMoney(int theAmount)
{
	return theAmount <= AvailableSun();
}

namespace BoardState
{
    template<class T, unsigned Capacity>
    bool ActorPool<T, Capacity>::HasPending() const noexcept
    {
        return pending.size() != 0;
    }

    template<class T, unsigned Capacity>
    bool ActorPool<T, Capacity>::IsPending(unsigned slot) const noexcept
    {
        return pending.contains(slot);
    }

    template<class T, unsigned Capacity>
    void ActorPool<T, Capacity>::Retire(const T& actor)
    {
        const auto slot = actor.mActorSlot;
        if (!this->IsAllocated(slot) || &(*this)[slot] != &actor)
            return;
        pending.set(slot, true);
    }

    template<class T, unsigned Capacity>
    bool ActorPool<T, Capacity>::Free(unsigned id)
    {
        if (!Base::Free(id))
            return false;
        const auto slot = Base::SlotOf(id);
        this->bodies.Free(slot);
        if constexpr (std::is_same_v<T, Plant>)
            this->poses[slot] = PlantPose::Normal;
        return true;
    }

    template<class T, unsigned Capacity>
    void ActorPool<T, Capacity>::Clear()
    {
        pending.clear();
        while (this->Size())
            Free(this->PackedID(this->AllocationEnd() - 1));
    }

    template<class T, unsigned Capacity>
    void ActorPool<T, Capacity>::Collect(Board& board)
    {
        for (const auto slot : pending)
        {
            auto& actor = (*this)[slot];
            if constexpr (std::is_same_v<T, Plant>)
            {
                if (actor.mSeedType == SEED_TORCHWOOD)
                    PlantCollisionPass::ForgetTorchwood(board, slot);
                board.UnregisterPlantCellBucket(&actor, actor.mRow, actor.mPlantCol);
            }
            else
                board.RemoveZombieRowBucket(&actor);
            Free(this->PackedID(slot));
        }
        pending.clear();
    }

    template class ActorPool<Plant, PLANT_POOL_CAPACITY>;
    template class ActorPool<Zombie, ZOMBIE_POOL_CAPACITY>;
}

void Board::RetirePlant(const Plant& plant)
{
    BoardState::plants.Retire(plant);
}

void Board::RetireZombie(const Zombie& zombie)
{
    BoardState::zombies.Retire(zombie);
}

void Board::ClearPlantPool()
{
    BoardState::plants.Clear();
}

void Board::ClearZombiePool()
{
    BoardState::zombies.Clear();
}

void BoardState::ReleaseDeadPlants(Board& board)
{
    plants.Collect(board);
}

void BoardState::ReleaseDeadZombies(Board& board)
{
    zombies.Collect(board);
}

//0x41BE50
// GOTY @Patoke: 0x41EC10
bool Board::HasConveyorBeltSeedBank() const
{
	return
		Lawn::IsFinalBossLevel() ||
		Lawn::IsMiniBossLevel() ||
		Lawn::IsShovelLevel() ||
		Lawn::IsWallnutBowlingLevel() ||
		Lawn::IsLittleTroubleLevel() ||
		Lawn::IsStormyNightLevel() ||
		Lawn::IsBungeeBlitzLevel() ||
		Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_PORTAL_COMBAT ||
		Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_COLUMN ||
		Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_INVISIGHOUL;
}

//0x41BEE0
int Board::GetNumSeedsInBank()
{
	if (Lawn::IsScaryPotterLevel())
	{
		return 1;
	}
	if (Lawn::IsWhackAZombieLevel())
	{
		return 3;
	}
	if (Lawn::IsChallengeWithoutSeedBank())
	{
		return 0;
	}
	if (HasConveyorBeltSeedBank())
	{
		return 10;
	}
	if (Lawn::IsSlotMachineLevel())
	{
		return 3;
	}
	if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ICE)
	{
		return 6;
	}
	if (Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_BEGHOULED || Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_BEGHOULED_TWIST)
	{
		return 0;
	}
	if (Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_ZOMBIQUARIUM)
	{
		return 2;
	}
	if (Lawn::gameMode == GameMode::GAMEMODE_PUZZLE_I_ZOMBIE_1 || Lawn::gameMode == GameMode::GAMEMODE_PUZZLE_I_ZOMBIE_2 ||
		Lawn::gameMode == GameMode::GAMEMODE_PUZZLE_I_ZOMBIE_3 || Lawn::gameMode == GameMode::GAMEMODE_PUZZLE_I_ZOMBIE_4)
	{
		return 3;
	}
	if (Lawn::gameMode == GameMode::GAMEMODE_PUZZLE_I_ZOMBIE_5 || Lawn::gameMode == GameMode::GAMEMODE_PUZZLE_I_ZOMBIE_6 ||
		Lawn::gameMode == GameMode::GAMEMODE_PUZZLE_I_ZOMBIE_7)
	{
		return 4;
	}
	if (Lawn::gameMode == GameMode::GAMEMODE_PUZZLE_I_ZOMBIE_8)
	{
		return 6;
	}
	if (Lawn::gameMode == GameMode::GAMEMODE_PUZZLE_I_ZOMBIE_9)
	{
		return 8;
	}
	if (Lawn::gameMode == GameMode::GAMEMODE_PUZZLE_I_ZOMBIE_ENDLESS)
	{
		return 9;
	}

	int aNumSeeds = Lawn::playerInfo->mPurchases[(int)StoreItem::STORE_ITEM_PACKET_UPGRADE] + 6;
	int aSeedsAvailable = Lawn::GetSeedsAvailable();
	return std::min(aNumSeeds, aSeedsAvailable);
}

//0x41C010
bool Board::StageIsNight()
{
	return
		mBackground == BackgroundType::BACKGROUND_2_NIGHT ||
		mBackground == BackgroundType::BACKGROUND_4_FOG ||
		mBackground == BackgroundType::BACKGROUND_6_BOSS ||
		mBackground == BackgroundType::BACKGROUND_MUSHROOM_GARDEN ||
		mBackground == BackgroundType::BACKGROUND_ZOMBIQUARIUM;
}

//0x41C040
bool Board::StageHasGraveStones()
{
	if (Lawn::IsWallnutBowlingLevel() ||
		Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_POGO_PARTY ||
		Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_BEGHOULED ||
		Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_BEGHOULED_TWIST ||
		Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_PORTAL_COMBAT ||
		Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_LAST_STAND ||
		Lawn::IsIZombieLevel() ||
		Lawn::IsScaryPotterLevel())
		return false;

	return mBackground == BackgroundType::BACKGROUND_2_NIGHT;
}

//0x41C0B0
bool Board::StageHasRoof()
{
	return (mBackground == BackgroundType::BACKGROUND_5_ROOF || mBackground == BackgroundType::BACKGROUND_6_BOSS);
}

//0x41C0D0
bool Board::StageHasPool()
{
	return (mBackground == BackgroundType::BACKGROUND_3_POOL || mBackground == BackgroundType::BACKGROUND_4_FOG);
}

bool Board::StageHas6Rows()
{
	return (mBackground == BackgroundType::BACKGROUND_3_POOL || mBackground == BackgroundType::BACKGROUND_4_FOG);
}

//0x41C0F0
bool Board::StageHasZombieWalkInFromRight()
{
	if (Lawn::IsWhackAZombieLevel() ||
		Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ICE ||
		Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN ||
		Lawn::gameMode == GameMode::GAMEMODE_TREE_OF_WISDOM ||
		Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_ZOMBIQUARIUM ||
		Lawn::IsFinalBossLevel() ||
		Lawn::IsIZombieLevel() ||
		Lawn::IsSquirrelLevel() ||
		Lawn::IsScaryPotterLevel())
		return false;

	return true;
}

//0x41C170
bool Board::StageHasFog()
{
	return !Lawn::IsStormyNightLevel() && Lawn::gameMode != GameMode::GAMEMODE_MINIGAME_INVISIGHOUL && mBackground == BackgroundType::BACKGROUND_4_FOG;
}

// GOTY @Patoke: inlined 0x41E669
bool Board::StageIsDayWithoutPool() {
	return mBackground == BackgroundType::BACKGROUND_1_DAY;
}

// GOTY @Patoke: inlined 0x41E5E6
bool Board::StageIsDayWithPool() {
	return mBackground == BackgroundType::BACKGROUND_3_POOL;
}

//0x41C1C0
int Board::LeftFogColumn()
{
	if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_AIR_RAID)		return 6;
	if (!Lawn::IsAdventureMode())										return 5;
	if (mLevel == 31)													return 6;
	if (mLevel >= 32 && mLevel <= 36)									return 5;
	if (mLevel >= 37 && mLevel <= 40)									return 4;
	TOD_ASSERT(false);

	return 5;
}

//0x41C210
int Board::GetSeedPacketPositionX(int theIndex)
{
	if (Lawn::IsSlotMachineLevel())			return theIndex * 59 + 247;
	if (HasConveyorBeltSeedBank())			return theIndex * 50 + 91;

	if (mSeedBank->mNumPackets <= 7)		return theIndex * 59 + 85;
	else if (mSeedBank->mNumPackets == 8)	return theIndex * 54 + 81;
	else if (mSeedBank->mNumPackets == 9)	return theIndex * 52 + 80;
	else									return theIndex * 51 + 79;
}

//0x41C290
int Board::GetSeedBankExtraWidth()
{
	int aNumPackets = mSeedBank->mNumPackets;
	return aNumPackets <= 6 ? 0 : aNumPackets == 7 ? 60 : aNumPackets == 8 ? 76 : aNumPackets == 9 ? 112 : 153;
}

void Board::OffsetYForPlanting(int& theY, SeedType theSeedType)
{
	if (Plant::IsFlying(theSeedType) || theSeedType == SeedType::SEED_GRAVEBUSTER)
	{
		theY += 15;
	}
	if (theSeedType == SeedType::SEED_SPIKEWEED || theSeedType == SeedType::SEED_SPIKEROCK)
	{
		theY -= 15;
	}
	if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN && mBackground == BackgroundType::BACKGROUND_GREENHOUSE)
	{
		theY -= 25;
	}
}

//0x41C2D0
int Board::PlantingPixelToGridX(int theX, int theY, SeedType theSeedType)
{
	OffsetYForPlanting(theY, theSeedType);
	return PixelToGridX(theX, theY);
}

//0x41C320
int Board::PlantingPixelToGridY(int theX, int theY, SeedType theSeedType)
{
	return PlantingPixelToGrid(theX, theY, theSeedType).mY;
}

Sexy::Point Board::PlantingPixelToGrid(int theX, int theY, SeedType theSeedType)
{
	OffsetYForPlanting(theY, theSeedType);

	const auto [aGridX, aGridY] = PixelToGrid(theX, theY);
	if (theSeedType == SeedType::SEED_INSTANT_COFFEE)
	{
		Plant* aPlant = GetTopPlantAt(aGridX, aGridY, PlantPriority::TOPPLANT_ONLY_NORMAL_POSITION);
		if (aPlant && aPlant->mIsAsleep)
		{
			return {aGridX, aGridY};
		}

		int aGridYDown = PixelToGridY(theX, theY + 30);
		if (aGridYDown != aGridY)
		{
			Plant* aPlantDown = GetTopPlantAt(aGridX, aGridYDown, PlantPriority::TOPPLANT_ONLY_NORMAL_POSITION);
			if (aPlantDown && aPlantDown->mIsAsleep)
			{
				return {aGridX, aGridYDown};
			}
		}

		int aGridYUp = PixelToGridY(theX, theY - 50);
		if (aGridYUp != aGridY)
		{
			Plant* aPlantUp = GetTopPlantAt(aGridX, aGridYUp, PlantPriority::TOPPLANT_ONLY_NORMAL_POSITION);
			if (aPlantUp && aPlantUp->mIsAsleep)
			{
				return {aGridX, aGridYUp};
			}
		}
	}
	return {aGridX, aGridY};
}

static bool UsesGardenGrid(const Board& board)
{
	return Lawn::gameMode == GAMEMODE_LIMBO_ZEN_GARDEN &&
		(board.mBackground == BACKGROUND_GREENHOUSE || board.mBackground == BACKGROUND_MUSHROOM_GARDEN ||
		 board.mBackground == BACKGROUND_ZOMBIQUARIUM);
}

static int LawnColumn(int x)
{
	return x < LAWN_XMIN ? -1 : ClampInt((x - LAWN_XMIN) / 80, 0, MAX_GRID_SIZE_X - 1);
}

//0x41C4C0
int Board::PixelToGridX(int theX, int theY)
{
	return UsesGardenGrid(*this) ? Lawn::zenGarden->PixelToGridX(theX, theY) : LawnColumn(theX);
}

//0x41C530
int Board::PixelToGridXKeepOnBoard(int theX, int theY)
{
	int aGridX = PixelToGridX(theX, theY);
	return std::max(aGridX, 0);
}

//0x41C550
int Board::PixelToGridY(int theX, int theY)
{
	return PixelToGrid(theX, theY).mY;
}

Sexy::Point Board::PixelToGrid(int x, int y)
{
	if (UsesGardenGrid(*this))
		return Lawn::zenGarden->PixelToGrid(x, y);

	const int col = LawnColumn(x);
	if (col == -1 || y < LAWN_YMIN)
		return {col, -1};
	if (StageHasRoof())
	{
		if (col < 5)
			y -= (4 - col) * 20;
		return {col, ClampInt((y - LAWN_YMIN) / 85, 0, MAX_GRID_SIZE_Y - 2)};
	}
	if (StageHasPool())
		return {col, ClampInt((y - LAWN_YMIN) / 85, 0, MAX_GRID_SIZE_Y - 1)};
	return {col, ClampInt((y - LAWN_YMIN) / 100, 0, MAX_GRID_SIZE_Y - 2)};
}

//0x41C650
int Board::PixelToGridYKeepOnBoard(int theX, int theY)
{
	int aGridY = PixelToGridY(std::max(theX, 80), theY);
	return std::max(aGridY, 0);
}

//0x41C680
int Board::GridToPixelX(int theGridX, int theGridY)
{
	TOD_ASSERT(theGridX >= 0 && theGridX < MAX_GRID_SIZE_X);
	TOD_ASSERT(theGridY >= 0 && theGridY < MAX_GRID_SIZE_Y);
	if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN)
	{
		if (mBackground == BackgroundType::BACKGROUND_GREENHOUSE ||
			mBackground == BackgroundType::BACKGROUND_MUSHROOM_GARDEN ||
			mBackground == BackgroundType::BACKGROUND_ZOMBIQUARIUM)
		{
			return Lawn::zenGarden->GridToPixelX(theGridX, theGridY);
		}
	}

	return theGridX * 80 + LAWN_XMIN;
}

//0x41C6C0
float Board::GetPosYBasedOnRow(float thePosX, int theRow)
{
	if (StageHasRoof())
	{
		float aSlopeOffset = 0.0f;
		if (thePosX < 440.0f)
		{
			aSlopeOffset = (440.0f - thePosX) * 0.25f;
		}

		return GridToPixelY(8, theRow) + aSlopeOffset;
	}

	return GridToPixelY(0, theRow);
}

//0x41C740
int Board::GridToPixelY(int theGridX, int theGridY)
{
	TOD_ASSERT(theGridX >= 0 && theGridX < MAX_GRID_SIZE_X);
	TOD_ASSERT(theGridY >= 0 && theGridY < MAX_GRID_SIZE_Y);
	if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN)
	{
		if (mBackground == BackgroundType::BACKGROUND_GREENHOUSE ||
			mBackground == BackgroundType::BACKGROUND_MUSHROOM_GARDEN ||
			mBackground == BackgroundType::BACKGROUND_ZOMBIQUARIUM)
		{
			return Lawn::zenGarden->GridToPixelY(theGridX, theGridY);
		}
	}

	int aY;
	if (StageHasRoof())
	{
		int aSlopeOffset;
		if (theGridX < 5)
		{
			aSlopeOffset = (5 - theGridX) * 20;
		}
		else
		{
			aSlopeOffset = 0;
		}
		aY = theGridY * 85 + aSlopeOffset + LAWN_YMIN - 10;
	}
	else if (StageHasPool())
	{
		aY = theGridY * 85 + LAWN_YMIN;
	}
	else
	{
		aY = theGridY * 100 + LAWN_YMIN;
	}

	if (theGridX != -1 && mGridSquareType[theGridX][theGridY] == GridSquareType::GRIDSQUARE_HIGH_GROUND)
	{
		aY -= HIGH_GROUND_HEIGHT;
	}

	return aY;
}

ZombieID Board::ZombieGetID(Zombie* theZombie)
{
	return (ZombieID)BoardState::zombies.IDOf(theZombie);
}

Zombie* Board::ZombieGet(ZombieID theZombieID)
{
	return BoardState::zombies.Find((unsigned int)theZombieID);
}

//0x41C7F0
Zombie* Board::ZombieTryToGet(ZombieID theZombieID)
{
	return BoardState::zombies.Find((unsigned int)theZombieID);
}

//0x41C820
int GetRectOverlap(const Rect& rect1, const Rect& rect2)
{
	int xmax, rmin, rmax;

	if (rect1.mX < rect2.mX)
	{
		rmin = rect1.mX + rect1.mWidth;
		rmax = rect2.mX + rect2.mWidth;
		xmax = rect2.mX;
	}
	else
	{
		rmin = rect2.mX + rect2.mWidth;
		rmax = rect1.mX + rect1.mWidth;
		xmax = rect1.mX;
	}

	if (rmin > xmax && rmin > rmax)
	{
		rmin = rmax;
	}

	return rmin - xmax;
}

//0x41C850
bool GetCircleRectOverlap(int theCircleX, int theCircleY, int theRadius, const Rect& theRect)
{
	int dx = 0;  // 圆心与矩形较近一条纵边的横向距离
	int dy = 0;  // 圆心与矩形较近一条横边的纵向距离
	bool xOut = false;  // 圆心横坐标是否不在矩形范围内
	bool yOut = false;  // 圆心纵坐标是否不在矩形范围内

	if (theCircleX < theRect.mX)
	{
		xOut = true;
		dx = theRect.mX - theCircleX;
	}
	else if (theCircleX > theRect.mX + theRect.mWidth)
	{
		xOut = true;
		dx = theCircleX - theRect.mX - theRect.mWidth;
	}
	if (theCircleY < theRect.mY)
	{
		yOut = true;
		dy = theRect.mY - theCircleY;
	}
	else if (theCircleY > theRect.mY + theRect.mHeight)
	{
		yOut = true;
		dy = theCircleY - theRect.mY - theRect.mHeight;
	}

	if (!xOut && !yOut)  // 如果圆心在矩形内
	{
		return true;
	}
	else if (xOut && yOut)
	{
		return dx * dx + dy * dy <= theRadius * theRadius;
	}
	else if (xOut)
	{
		return dx <= theRadius;
	}
	else
	{
		return dy <= theRadius;
	}
}

//0x41CBF0
void Board::ClearPlantsForGrave(int col, int row)
{
    // Both halves affect placement odds, but only plants anchored here die.
    const auto cells = OccupiedPlantCells(row, col) & ~OccupiedPlantCells(row, col + 1);
    if (!cells)
        return;

    const auto battleNow = static_cast<std::int64_t>(mLevelTimeNs);
    const auto visualNow = Effects::animations->mVisualTimeNs;
    const auto animationNow = battleNow;
    // Preserve the anchor chain until its final NextCellAnchor call.
    const BoardState::ActorAction clearing;
    for (int layer = 0; layer < PLANT_CELL_COUNT; ++layer)
    {
        for (auto* plant = FirstCellAnchor(row, col, layer); plant; plant = NextCellAnchor(plant))
            if (!plant->IsDead())
                plant->Die(battleNow, visualNow, animationNow);
    }
}

void Board::SquishPlantArea(int row, int firstCol, int lastCol, std::int64_t now,
                            std::int64_t visual, std::int64_t animation)
{
    // Interleaved rows must retain pool order through chained explosions.
    Plant* plant = nullptr;
    for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
    {
        if (!BoardState::plants.IsAllocated(poolSlot))
            continue;
        plant = &BoardState::plants[poolSlot];
        if (IsPlantDeadAt(poolSlot)) continue;
        if (plant->mRow >= row && plant->mRow <= row + 1 &&
            plant->mPlantCol >= firstCol && plant->mPlantCol <= lastCol)
            plant->Squish(now, visual, animation);
    }
}

void Board::KillAllPlantsInRadius(int theX, int theY, int theRadius)
{
	Plant* aPlant = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::plants.IsAllocated(poolSlot))
			continue;
		aPlant = &BoardState::plants[poolSlot];
		if (IsPlantDeadAt(poolSlot)) continue;
		if (static_cast<unsigned>(aPlant->mRow) >= MAX_GRID_SIZE_Y ||
			static_cast<unsigned>(aPlant->mPlantCol) >= MAX_GRID_SIZE_X)
			continue;
		if (GetCircleRectOverlap(theX, theY, theRadius, aPlant->GetPlantRect()))
		{
			mPlantsEaten++;
			aPlant->Die(static_cast<std::int64_t>(mLevelTimeNs), Effects::animations->mVisualTimeNs, static_cast<std::int64_t>(mLevelTimeNs));
		}
	}
}

//0x41CC60
unsigned int Board::SeedNotRecommendedForLevel(SeedType theSeedType)
{
	unsigned int aNotRec = 0;
	if (Plant::IsNocturnal(theSeedType) && !StageIsNight())
	{
		SetBit(aNotRec, NotRecommend::NOT_RECOMMENDED_NOCTURNAL, true);
	}
	if (theSeedType == SeedType::SEED_INSTANT_COFFEE && StageIsNight())
	{
		SetBit(aNotRec, NotRecommend::NOT_RECOMMENDED_AT_NIGHT, true);
	}
	if (theSeedType == SeedType::SEED_GRAVEBUSTER && !StageHasGraveStones())
	{
		SetBit(aNotRec, NotRecommend::NOT_RECOMMENDED_NEEDS_GRAVES, true);
	}
	if (theSeedType == SeedType::SEED_PLANTERN && !StageHasFog())
	{
		SetBit(aNotRec, NotRecommend::NOT_RECOMMENDED_NEEDS_FOG, true);
	}
	if (theSeedType == SeedType::SEED_FLOWERPOT && !StageHasRoof())
	{
		SetBit(aNotRec, NotRecommend::NOT_RECOMMENDED_NEEDS_ROOF, true);
	}
	if ((theSeedType == SeedType::SEED_SPIKEWEED || theSeedType == SeedType::SEED_SPIKEROCK) && StageHasRoof())
	{
		SetBit(aNotRec, NotRecommend::NOT_RECOMMENDED_ON_ROOF, true);
	}
	if (Plant::IsAquatic(theSeedType) && !StageHasPool())
	{
		SetBit(aNotRec, NotRecommend::NOT_RECOMMENDED_NEEDS_POOL, true);
	}
	return aNotRec;
}

//0x41CD70
int Board::CountPickupByType(PickupType thePickupType)
{
	int aCount = 0;

	Pickup* aPickup = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::pickups.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::pickups.IsAllocated(poolSlot))
			continue;
		aPickup = &BoardState::pickups[poolSlot];
		if (aPickup->mType == thePickupType)
		{
			aCount++;
		}
	}

	return aCount;
}

int Board::GetGraveStoneCount()
{
	int aCount = 0;

	GridItem* aGridItem = nullptr;
	for (unsigned gridSlot = 0; gridSlot < BoardState::gridItems.AllocationEnd(); ++gridSlot)
	{
		if (!BoardState::gridItems.IsAllocated(gridSlot))
			continue;
		aGridItem = &BoardState::gridItems[gridSlot];
		if (aGridItem->mGridItemType == GridItemType::GRIDITEM_GRAVESTONE)
		{
			aCount++;
		}
	}

	return aCount;
}

namespace
{
struct LootWeights
{
	int plant;
	int chocolate;

	constexpr int Total() const { return plant + chocolate; }
};

constexpr LootWeights kAdventureReplayLoot{24, 72};
constexpr LootWeights kEndlessLoot{3, 9};
constexpr LootWeights kDefaultLoot{12, 36};
constexpr int kMaxGiftWeight = std::max({kAdventureReplayLoot.Total(), kEndlessLoot.Total(), kDefaultLoot.Total()});
// Exclusive upper bounds for the three fixed currency tiers.
constexpr int kDiamondEnd = 14;
constexpr int kGoldEnd = 250;
constexpr int kSilverEnd = 2500;

LootWeights GetLootWeights()
{
	if (Lawn::IsAdventureMode() && !Lawn::IsFirstTimeAdventureMode())
		return kAdventureReplayLoot;
	return Lawn::IsSurvivalEndless(Lawn::gameMode) ? kEndlessLoot : kDefaultLoot;
}

PickupType PickGift(int hit, int factor, int range)
{
	const auto weights = GetLootWeights();
	const int plantBegin = range - weights.Total() * factor;
	if (hit < plantBegin)
		return PICKUP_NONE;

	const int chocolateBegin = range - weights.chocolate * factor;
	const int silverEnd = kSilverEnd * factor;
	// A long sun interval can leave only part of the gift range above silver.
	// Use that space first if chocolate is unavailable.
	const bool partialRoom = plantBegin < silverEnd && silverEnd < range;
	const bool chocolateRoll = hit >= chocolateBegin;
	const bool chocolateAllowed = (chocolateRoll || partialRoom) && Lawn::zenGarden->CanDropChocolate();
	if (chocolateRoll && chocolateAllowed)
		return PICKUP_CHOCOLATE;

	const int plantEnd = partialRoom && !chocolateAllowed ? range : chocolateBegin;
	if (hit < plantEnd && hit >= plantEnd - weights.plant * factor && Lawn::zenGarden->CanDropPottedPlantLoot())
		return PICKUP_PRESENT_PLANT;
	return PICKUP_NONE;
}

PickupType PickLoot(int hit, int factor, int range)
{
	if (hit >= range - kMaxGiftWeight * factor)
	{
		const PickupType gift = PickGift(hit, factor, range);
		if (gift != PICKUP_NONE)
			return gift;
	}

	if (hit >= kSilverEnd * factor)
		return PICKUP_NONE;
	if (hit >= kGoldEnd * factor)
		return PICKUP_SILVER;
	if (hit >= kDiamondEnd * factor || Lawn::playerInfo->mPurchases[STORE_ITEM_PACKET_UPGRADE] < 1)
		return PICKUP_GOLD;
	return PICKUP_DIAMOND;
}
}  // namespace

// 0x41CDB0, GOTY 1073 0x41FB70.
void Board::DropLootPiece(int thePosX, int thePosY, int theDropFactor, std::int64_t birthNs)
{
	const bool firstAdventure = Lawn::IsFirstTimeAdventureMode();
	if (firstAdventure)
	{
		if (mLevel == 22 && mCurrentWave > 5 && !Lawn::playerInfo->mHasUnlockedMinigames && CountPickupByType(PickupType::PICKUP_PRESENT_MINIGAMES) == 0)
		{
			Lawn::PlayFoley(FoleyType::FOLEY_ART_CHALLENGE);
			AddPickup(thePosX, thePosY, PickupType::PICKUP_PRESENT_MINIGAMES, PickupMotion::PICKUP_MOTION_TOSS, birthNs);
			return;
		}
		if (mLevel == 36 && mCurrentWave > 5 && !Lawn::playerInfo->mHasUnlockedPuzzleMode && CountPickupByType(PickupType::PICKUP_PRESENT_PUZZLE_MODE) == 0)
		{
			Lawn::PlayFoley(FoleyType::FOLEY_ART_CHALLENGE);
			AddPickup(thePosX, thePosY, PickupType::PICKUP_PRESENT_PUZZLE_MODE, PickupMotion::PICKUP_MOTION_TOSS, birthNs);
			return;
		}
	}

	const int range = Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_COLUMN ? 150000 : 30000;
	int aDropHit = Rand(range);
	if (firstAdventure && mLevel == 11 && !mDroppedFirstCoin && mCurrentWave > 5)
		aDropHit = 1000;

	// Keep the 1073 sun rolls fixed and count gifts backwards over the remaining rolls.
	int lootRange = range;
	const int sunBegin = kSilverEnd * theDropFactor;
	if (sunBegin < range && Lawn::IsWhackAZombieLevel())
	{
		const int sunLimit = mSunMoney > 500 ? 2800 : mSunMoney > 350 ? 3100 : mSunMoney > 200 ? 3700 : 5000;
		const int sunEnd = std::min(range, sunLimit * theDropFactor);
		if (aDropHit >= sunBegin && aDropHit < sunEnd)
		{
			Lawn::PlayFoley(FoleyType::FOLEY_SPAWN_SUN);
			AddPickup(thePosX - 20, thePosY, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_TOSS, birthNs);
			AddPickup(thePosX - 40, thePosY, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_TOSS, birthNs);
			AddPickup(thePosX - 60, thePosY, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_TOSS, birthNs);
			return;
		}

		const int sunCount = sunEnd - sunBegin;
		lootRange -= sunCount;
		if (aDropHit >= sunEnd)
			aDropHit -= sunCount;
	}

	if (mTotalSpawnedWaves > 70)
		return;

	const PickupType aPickupType = PickLoot(aDropHit, theDropFactor, lootRange);
	if (aPickupType == PICKUP_NONE)
		return;

	if (Lawn::IsWallnutBowlingLevel() && Pickup::IsMoney(aPickupType))
		return;

	if (firstAdventure && mLevel == 11)
	{
		int aMoney = Pickup::GetCoinValue(PickupType::PICKUP_GOLD) * BoardState::lawnMowers.Size();
		int aCost = StoreScreen::GetItemCost(StoreItem::STORE_ITEM_PACKET_UPGRADE);
		aMoney += Lawn::playerInfo->mCoins + CountCoinsBeingCollected();
		if (Pickup::GetCoinValue(aPickupType) + aMoney >= aCost)
		{
			return;
		}
	}

	Lawn::PlayFoley(FoleyType::FOLEY_SPAWN_SUN);
	AddPickup(thePosX - 40, thePosY, aPickupType, PickupMotion::PICKUP_MOTION_TOSS, birthNs);
	mDroppedFirstCoin = true;
}

//0x41D2C0
bool Board::CanDropLoot()
{
	return !mCutScene->ShouldRunUpsellBoard() && (!Lawn::IsFirstTimeAdventureMode() || mLevel >= 11);
}

//0x41D320
int Board::CollectBungeeTargets(std::array<std::uint16_t, MAX_GRID_SIZE_Y>& theTargetColumns)
{
	static_assert(MAX_GRID_SIZE_X <= 16);
	theTargetColumns.fill(0);
	int aTargetedSunFlowers = 0;
	// The special-draw roster includes every bungee, regardless of its current phase.
	for (const auto poolSlot : ZombieIndex::specialDraws)
	{
		auto& aZombie = BoardState::zombies[poolSlot];
		if (aZombie.mZombieType != ZOMBIE_BUNGEE || !aZombie.IsOnBoard() || aZombie.IsDeadOrDying() ||
			static_cast<unsigned>(aZombie.mRow) >= MAX_GRID_SIZE_Y ||
			static_cast<unsigned>(aZombie.mBungee.mTargetCol) >= MAX_GRID_SIZE_X)
			continue;
		theTargetColumns[aZombie.mRow] |= static_cast<std::uint16_t>(1u << aZombie.mBungee.mTargetCol);
		auto* aPlant = GetTopPlantAt(aZombie.mBungee.mTargetCol, aZombie.mRow, PlantPriority::TOPPLANT_BUNGEE_ORDER);
		if (aPlant && aPlant->MakesSun())
			++aTargetedSunFlowers;
	}
	return aTargetedSunFlowers;
}

//0x41D390
Zombie* Board::GetBossZombie()
{
	for (const auto poolSlot : BossZombieSlots())
	{
		auto& boss = BoardState::zombies[poolSlot];
		if (!IsZombieDeadAt(poolSlot))
			return &boss;
	}
	return nullptr;
}

Zombie* Board::FindBossBungeeOwner(ZombieID theBungeeId)
{
	for (const auto poolSlot : BossZombieSlots())
	{
		auto& boss = BoardState::zombies[poolSlot];
		if (IsZombieDeadAt(poolSlot))
			continue;
		const auto followers = std::span(boss.mBoss->mFollowerZombieID).first<NUM_BOSS_BUNGEES>();
		if (std::find(followers.begin(), followers.end(), theBungeeId) != followers.end())
			return &boss;
	}
	return nullptr;
}

//0x41D3D0
Plant* Board::FindUmbrellaPlant(int theGridX, int theGridY)
{
	return FindNearbyPlant(*this, theGridX, theGridY, SEED_UMBRELLA);
}

//0x41D450
void Board::DoFwoosh(int theRow, std::int64_t birthNs)
{
	const auto lateNs = static_cast<std::int64_t>(mLevelTimeNs) - birthNs;
	const auto visualBirthNs = ReanimClock::Subtract(Effects::animations->mVisualTimeNs, lateNs);
	auto aPlacement = BoardDrawPlacement::LawnRow(theRow, BoardDrawPlacement::kRowEffect + 1);
	for (int i = 0; i < 12; i++)
	{
		Effects::ReleaseOwnedReanimation(mFwooshID[theRow][i]);

		float aPosX = 750.0f * i / 11.0f + 10.0f;
		float aPosY = GetPosYBasedOnRow(aPosX + 10.0f, theRow) - 10.0f;
		Reanimation* aFwoosh = Effects::NewReanimationPtr(aPosX, aPosY, aPlacement, ReanimationType::REANIM_JALAPENO_FIRE, visualBirthNs);
		aFwoosh->SetFramesForLayer(ReanimActions::fire::anim_flame);
		aFwoosh->ChangeLoopType(ReanimLoopType::REANIM_LOOP_FULL_LAST_FRAME);
		aFwoosh->ApplyRate(aFwoosh->mAnimRate * RandRangeFloat(0.7f, 1.3f));

		float aScale = RandRangeFloat(0.9f, 1.1f);
		float aFlip = Rand(2) ? 1.0f : -1.0f;
		aFwoosh->mOverlayMatrix.m00 = aScale * aFlip;
		aFwoosh->mOverlayMatrix.m11 = 1;

		mFwooshID[theRow][i] = Effects::ReanimationGetID(aFwoosh);
		aFwoosh->mReanimationHolder->InsertIndependent(mFwooshID[theRow][i]);
	}
	// UpdateGame advances the field clock after the actors.
	const auto fieldNowNs = Sexy::Deadline::Add(mFieldTimeNs, Sexy::gUpdateIntervalNs);
	mFwooshCountDown.Arm(fieldNowNs - lateNs, 100);
}

//0x41D630
void Board::UpdateFwoosh()
{
	if (mFwooshCountDown.mEndNs == 0)
		return;

    const auto next = Sexy::Deadline::Add(mFieldTimeNs, Sexy::gUpdateIntervalNs);
    if (mFwooshCountDown.Due(next))
        mFwooshCountDown.mEndNs = 0;
	int aFwooshRemaining = TodAnimateCurveNs(500'000'000, 0, mFwooshCountDown.Remaining(next), 12, 0, Curves::Linear);
	for (int aRow = 0; aRow < MAX_GRID_SIZE_Y; aRow++)
	{
		for (int i = 0; i < 12 - aFwooshRemaining; i++)
		{
			Reanimation* aFwoosh = Effects::ReanimationTryToGet(mFwooshID[aRow][i]);
			if (aFwoosh)
			{
				aFwoosh->SetFramesForLayer(ReanimActions::fire::anim_done);
				aFwoosh->ApplyRate(15.0f);
				aFwoosh->ChangeLoopType(ReanimLoopType::REANIM_PLAY_ONCE_FULL_LAST_FRAME);
			}
			mFwooshID[aRow][i] = ReanimationID::REANIMATIONID_NULL;
		}
	}
}

//0x41D730
// A rake occupies [LAWN_XMIN + 80*c, LAWN_XMIN + 80*c + RakeWidth].
// 1073 0x451A33 accepts contact at either endpoint.
static constexpr unsigned RakeColumns(int left, int width)
{
	const int first = std::clamp((left - LAWN_XMIN - GridItem::RakeWidth + 79) / 80, 0, GRID_ITEM_COLUMNS);
	const int end = PlantCollisionPass::Column(left + width);
	return (1u << end) - (1u << first);
}

void Board::UpdateGridItems()
{
	unsigned waitingRows = 0;
	unsigned waitingCount = 0;
	GridItem* aGridItem = nullptr;
	for (unsigned gridSlot = 0; gridSlot < BoardState::gridItems.AllocationEnd(); ++gridSlot)
	{
		if (!BoardState::gridItems.IsAllocated(gridSlot))
			continue;
		aGridItem = &BoardState::gridItems[gridSlot];
		if (aGridItem->Update(*this))
		{
			FreeGridItem(gridSlot);
			continue;
		}
		if (aGridItem->mGridItemType == GRIDITEM_RAKE && aGridItem->RakeWaiting() &&
			static_cast<unsigned>(aGridItem->mGridY) < MAX_GRID_SIZE_Y)
		{
			waitingRows |= 1u << aGridItem->mGridY;
			++waitingCount;
		}
	}

	// Trigger before movement. The impact animation selects its own target later.
	for (; waitingRows; waitingRows &= waitingRows - 1)
	{
		const int row = std::countr_zero(waitingRows);
		for (const auto poolSlot : NormalZombieSlotsInRow(row))
		{
			auto& zombie = BoardState::zombies[poolSlot];
			const auto hit = zombie.GetHorizontalZombieRect();
			unsigned cells = RakeColumns(hit.mX, hit.mWidth) & OccupiedGridItemColumns(row);
			if (!cells || zombie.IsBobsledTeamWithSled() || !zombie.EffectedByDamage(1U, hit.mX))
				continue;
			for (; cells; cells &= cells - 1)
			{
				const int col = std::countr_zero(cells);
				for (auto slot = BoardState::gridItems.mCellHeads[row][col]; slot >= 0; slot = BoardState::gridItems.mCellNext[slot])
				{
					auto& rake = BoardState::gridItems[slot];
					if (rake.mGridItemType == GRIDITEM_RAKE && rake.RakeWaiting())
					{
						rake.TriggerRake(*this);
						if (--waitingCount == 0)
							return;
					}
				}
			}
		}
	}
}

//0x41D7D0（基座检查迁至 Board.h 的 PlantingBasisReqs；PlantingRequirementsMet 分派层删除——
// 静态已知处直呼命名函数，运行期类型经 PlantingBasisReqs::For 绑定一次）

//0x41D8A0
// GOTY @Patoke: 0x420670
int Board::KillAllZombiesInRadius(int theRow, int theX, int theY, int theRadius, int theRowRange, bool theBurn, int theDamageRangeFlags)
{
	const BoardState::ActorAction explosion;
	int aKilledZombies = 0;
	ZombieRowCursor cursor;
	while (auto* zombie = NextDamageTarget(theRow, theRowRange, DamageSide(theDamageRangeFlags), cursor))
	{
		if (!zombie->EffectedByDamage(theDamageRangeFlags) ||
			!GetCircleRectOverlap(theX, theY, theRadius, zombie->GetZombieRect()))
			continue;

		const auto battleNow = static_cast<std::int64_t>(mLevelTimeNs);
		const auto visualNow = Effects::animations->mVisualTimeNs;
		const auto animationNow = battleNow;
		if (theBurn)
			zombie->ApplyBurn(battleNow, visualNow, animationNow);
		else
			zombie->TakeDamage(battleNow, visualNow, animationNow, 1800, 18U);
		++aKilledZombies;
	}

	int aGridX = PixelToGridXKeepOnBoard(theX, theY);
	int aGridY = PixelToGridYKeepOnBoard(theX, theY);
	GridItem* aGridItem = nullptr;
	for (unsigned gridSlot = 0; gridSlot < BoardState::gridItems.AllocationEnd(); ++gridSlot)
	{
		if (!BoardState::gridItems.IsAllocated(gridSlot))
			continue;
		aGridItem = &BoardState::gridItems[gridSlot];
		if (aGridItem->mGridItemType == GridItemType::GRIDITEM_LADDER)
		{
			if (GridInRange(aGridItem->mGridX, aGridItem->mGridY, aGridX, aGridY, theRowRange, theRowRange))
			{
				FreeGridItem(gridSlot);
			}
		}
	}

	return aKilledZombies;
}

//0x41DA10
int Board::GetNumWavesPerSurvivalStage()
{
	if (Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_LAST_STAND || Lawn::IsSurvivalNormal(Lawn::gameMode))
	{
		return 10;
	}
	else if (Lawn::IsSurvivalHard(Lawn::gameMode) || Lawn::IsSurvivalEndless(Lawn::gameMode))
	{
		return 20;
	}

	TOD_ASSERT(false);

	return 0;
}

//0x41DA50
void Board::RemoveParticleByType(ParticleEffect theEffectType)
{
    auto& holder = *Effects::particles;
    holder.ForEachCluster([&](TodParticleCluster& group) {
        if (!group.mIsAttachment && !group.mUpdatedByOwner && group.mEffectType == theEffectType)
            holder.FreeParticleCluster(group.ID());
    });
}

//0x41DA90
bool Board::PlantUsesAcceleratedPricing(SeedType theSeedType)
{
	return Plant::IsUpgrade(theSeedType) && Lawn::IsSurvivalEndless(Lawn::gameMode);
}

void Board::AdjustUpgradePrices(SeedType type, int delta)
{
	if (!Plant::IsUpgrade(type))
		return;
	for (int i = 0; i < mSeedBank->mNumPackets; ++i)
		if (mSeedBank->mSeedPackets[i].mPacketType == type)
			BoardState::upgradePrices[i] += delta;
}

//0x41DAE0
int Board::GetCurrentPlantCost(SeedType theSeedType, SeedType theImitaterType)
{
	if (!PlantUsesAcceleratedPricing(theSeedType))
		return Plant::GetCost(theSeedType, theImitaterType);

	// A round can replace several packets at once. Recount once after selection or load.
	if (!BoardState::upgradePricesValid)
	{
		for (int i = 0; i < mSeedBank->mNumPackets; ++i)
		{
			const auto& packet = mSeedBank->mSeedPackets[i];
			if (Plant::IsUpgrade(packet.mPacketType))
				BoardState::upgradePrices[i] = Plant::GetCost(packet.mPacketType, packet.mImitaterType);
		}
		Plant* plant = nullptr;
		for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
		{
			if (!BoardState::plants.IsAllocated(poolSlot))
				continue;
			plant = &BoardState::plants[poolSlot];
			if (IsPlantDeadAt(poolSlot)) continue;
			AdjustUpgradePrices(plant->mSeedType, kUpgradePriceStep);
		}
		BoardState::upgradePricesValid = true;
	}
	for (int i = 0; i < mSeedBank->mNumPackets; ++i)
		if (mSeedBank->mSeedPackets[i].mPacketType == theSeedType)
			return BoardState::upgradePrices[i];

	// Scripts can request the price of an upgrade outside the bank.
	return Plant::GetCost(theSeedType, theImitaterType) + CountPlantByType(theSeedType) * kUpgradePriceStep;
}

//0x41DB40
bool Board::CanUseGameObject(GameObjectType theGameObject)
{
	if (theGameObject < OBJECT_TYPE_WATERING_CAN || theGameObject > OBJECT_TYPE_NEXT_GARDEN)
		return false;
	return AvailableZenTools(*this)[theGameObject - OBJECT_TYPE_WATERING_CAN];
}

LawnMower* Board::FindLawnMowerInRow(int theRow)
{
	LawnMower* aLawnMower = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::lawnMowers.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::lawnMowers.IsAllocated(poolSlot))
			continue;
		aLawnMower = &BoardState::lawnMowers[poolSlot];
		if (aLawnMower->mRow == theRow)
		{
			return aLawnMower;
		}
	}
	return nullptr;
}

Zombie* Board::GetWinningZombie()
{
	Zombie* aZombie = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::zombies.IsAllocated(poolSlot))
			continue;
		aZombie = &BoardState::zombies[poolSlot];
		if (IsZombieDeadAt(poolSlot)) continue;
		if (aZombie->mFromWave == Zombie::ZOMBIE_WAVE_WINNER)
		{
			return aZombie;
		}
	}
	return nullptr;
}

int Board::CountZombieByType(ZombieType theZombieType)
{
	int aCount = 0;

	Zombie* aZombie = nullptr;
	for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
	{
		if (!BoardState::zombies.IsAllocated(poolSlot))
			continue;
		aZombie = &BoardState::zombies[poolSlot];
		if (IsZombieDeadAt(poolSlot)) continue;
		if (aZombie->mZombieType == theZombieType)
		{
			aCount++;
		}
	}

	return aCount;
}

int Board::NumberZombiesInWave(int theWaveIndex)
{
	TOD_ASSERT(theWaveIndex >= 0 && theWaveIndex < MAX_ZOMBIE_WAVES && theWaveIndex < mNumWaves);

	for (int i = 0; i < MAX_ZOMBIES_IN_WAVE; i++)
	{
		if (mZombiesInWave[theWaveIndex][i] == ZombieType::ZOMBIE_INVALID)
		{
			return i;
		}
	}

	TOD_ASSERT(false);
	return 0;
}

bool Board::IsZombieTypeSpawnedOnly(ZombieType theZombieType)
{
	return (theZombieType == ZombieType::ZOMBIE_BACKUP_DANCER || theZombieType == ZombieType::ZOMBIE_BOBSLED || theZombieType == ZombieType::ZOMBIE_IMP);
}

bool Board::CheckForPostGameAchievements()
{
	bool aUnlockedNewChallenge = false;

	// @Patoke: implemented
	if (!Lawn::IsAdventureMode() && !Lawn::IsSurvivalMode() && !Lawn::IsPuzzleMode())
	{
		// 2026-10-08 GameMode v3 改名聚簇：GAMEMODE_MINIGAME_* 区间即槽位
		//（用户裁决：关卡层面 limbo 同属挑战大类、存档层面不进小游戏成就
		// 账本——两簇分立、区间即语义）。转换器按 kGameModeRemapV2ToV3 的
		// 槽序换算旧档 mMiniGamesCompleted。
		if ((unsigned)(Lawn::gameMode - GameMode::GAMEMODE_MINIGAME_BEGHOULED) <=
			(unsigned)(GameMode::GAMEMODE_MINIGAME_ZOMBIQUARIUM - GameMode::GAMEMODE_MINIGAME_BEGHOULED))
		{
			Lawn::playerInfo->mMiniGamesCompleted[
				(int)Lawn::gameMode - (int)GameMode::GAMEMODE_MINIGAME_BEGHOULED] = true;
		}

		bool aHasCompletedAllMinigames = true;
		for (int i = 0; i < 20; i++)
		{
			if (!Lawn::playerInfo->mMiniGamesCompleted[i])
			{
				aHasCompletedAllMinigames = false;
				break;
			}
		}

		if (aHasCompletedAllMinigames)
		{
			if (ReportAchievement::GiveAchievement(BeyondTheGrave, false))
			{
				aUnlockedNewChallenge = true;
			}
		}
	}

	if (Lawn::IsWhackAZombieLevel() || Lawn::IsScaryPotterLevel() || Lawn::IsWallnutBowlingLevel())
	{
		return aUnlockedNewChallenge;
	}

	if (!Lawn::IsAdventureMode() && !Lawn::IsSurvivalMode() && !Lawn::IsPuzzleMode())
	{
		return aUnlockedNewChallenge;
	}
	else if (Lawn::IsAdventureMode() && mLevel == FINAL_LEVEL)
	{
		if (ReportAchievement::GiveAchievement(HomeSecurity, false))
		{
			aUnlockedNewChallenge = true;
		}
	}

	if (StageIsDayWithPool() && !mPeaShooterUsed)
	{
		if (ReportAchievement::GiveAchievement(DontPea, false))
		{
			aUnlockedNewChallenge = true;
		}
	}
	if (StageHasRoof() && !HasConveyorBeltSeedBank() && !mCatapultPlantsUsed)
	{
		if (ReportAchievement::GiveAchievement(Grounded, false))
		{
			aUnlockedNewChallenge = true;
		}
	}
	if (StageIsNight())
	{
		if (!mMushroomsUsed && ReportAchievement::GiveAchievement(NoFungusAmongUs, false))
		{
			aUnlockedNewChallenge = true;
		}
	}
	// 1073 0041E64C..0041E6B0: the opposite branch of the night-map test,
	// not just BACKGROUND_1_DAY. Pool/roof daytime maps are eligible too.
	else if (mMushroomAndCoffeeBeansOnly)
	{
		if (ReportAchievement::GiveAchievement(GoodMorning, false))
		{
			aUnlockedNewChallenge = true;
		}
	}

	return aUnlockedNewChallenge;
}
