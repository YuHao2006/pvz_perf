#include <new>
#include "Sexy.TodLib/generated/ReanimSprites.h"
#include "platform/ApplicationHost.h"
#include <thread>
#include <utility>
#include <chrono>
#include <time.h>
#include <cstdlib>
#include "LawnApp.h"
#include "Lawn/System/PendingSaveRecovery.h"
#include "Sexy.TodLib/generated/ReanimVariantOptions.h"
#include "misc/StableTime.h"
#include "Lawn/Board.h"
#include "Lawn/Plant.h"
#include "Lawn/Projectile.h"
#include "Sexy.TodLib/generated/EntityStrings.h"  // 动态键实体表（阶段 3）
#include "Lawn/Zombie.h"
#include "Lawn/Cutscene.h"
#include "GameConstants.h"
#include "Lawn/Challenge.h"
#include "Lawn/ZenGarden.h"
#include "Lawn/System/Music.h"
#include "Lawn/System/SaveGame.h"
#include "Sexy.TodLib/TodDebug.h"
#include "Sexy.TodLib/TodFoley.h"
#include "Sexy.TodLib/Attachment.h"
#include "Lawn/System/PlayerInfo.h"
#include "Lawn/System/PoolEffect.h"
#include "Lawn/System/ProfileMgr.h"
#include "Lawn/System/PopDRMComm.h"
#include "Lawn/Widget/GameButton.h"
#include "Sexy.TodLib/Reanimator.h"
#include "Lawn/Widget/UserDialog.h"
#include "Lawn/System/TypingCheck.h"
#include "Sexy.TodLib/TodParticle.h"
#include "Lawn/Widget/AwardScreen.h"
#include "Lawn/Widget/TitleScreen.h"
#include "Lawn/Widget/StoreScreen.h"
#include "Lawn/Widget/CheatDialog.h"
#include "Lawn/Widget/GameSelector.h"
#include "Sexy.TodLib/generated/SceneAtlasData.h"
#include "Lawn/Widget/CreditScreen.h"
#include "Sexy.TodLib/EffectSystem.h"
#include "Sexy.TodLib/FilterEffect.h"
#include "graphics/Graphics.h"
#include "graphics/Font.h"
#include "Sexy.TodLib/TodStringFile.h"
#include "Sexy.TodLib/NumericTextControls.h"
#include "Lawn/Widget/Almanac.h"
#include "Lawn/Widget/NewUserDialog.h"
#include "Lawn/Widget/ContinueDialog.h"
#include "Lawn/System/ReanimationLawn.h"
#include "Lawn/Widget/ChallengeScreen.h"
#include "Lawn/Widget/NewOptionsDialog.h"
#include "Lawn/Widget/SeedChooserScreen.h"
#include "widget/WidgetManager.h"
#include "misc/ResourceManager.h"
#include "misc/AutoCrit.h"
#include "SexyAppFramework/graphics/DDInterface.h"
#include "SexyAppFramework/graphics/Image.h"
#include "SexyAppFramework/graphics/RenderInterface.h"
#include "SexyAppFramework/graphics/GameViewport.h"
#include "Resources.h"

#include "widget/Checkbox.h"
#include "sound/BassMusicInterface.h"
#include "widget/Dialog.h"
#include "SexyAppFramework/resource.h"

using namespace std::chrono_literals;

bool gIsPartnerBuild = false; // GOTY @Patoke: 0x729659
static bool gSlowMo = false;  //0x6A9EAA
static bool gFastMo = false;  //0x6A9EAB
namespace Lawn
{
    GameMode gameMode = GAMEMODE_ADVENTURE;
    GameScenes gameScene = SCENE_LOADING;
    BoardResult boardResult = BOARDRESULT_NONE;
    std::uint64_t dancerClockNs = 0;
    bool easyPlantingCheat = false;
    bool muteSoundsForCutscene = false;
    PlayerInfo* playerInfo = nullptr;
    TodFoley* soundSystem = nullptr;
    Music* music = nullptr;
    ZenGarden* zenGarden = nullptr;
    PoolEffect* poolEffect = nullptr;
    ReanimatorCache* reanimatorCache = nullptr;
}

LawnApp* gLawnApp = nullptr;  //0x6A9EC0
namespace UI
{
    Board* board{};
    TitleScreen* titleScreen{};
    GameSelector* gameSelector{};
    SeedChooserScreen* seedChooserScreen{};
    AwardScreen* awardScreen{};
    CreditScreen* creditScreen{};
    ChallengeScreen* challengeScreen{};
    bool firstTimeGameSelector{};
    std::uint64_t boardRevision{};
}

namespace Cheats
{
    bool todCheatKeys{};
    TypingCheck* konamiCheck{};
    TypingCheck* mustacheCheck{};
    TypingCheck* moustacheCheck{};
    TypingCheck* superMowerCheck{};
    TypingCheck* superMowerCheck2{};
    TypingCheck* futureCheck{};
    TypingCheck* pinataCheck{};
    TypingCheck* danceCheck{};
    TypingCheck* daisyCheck{};
    TypingCheck* sukhbirCheck{};
    bool mustacheMode{};
    bool superMowerMode{};
    bool futureMode{};
    bool pinataMode{};
    bool danceMode{};
    bool daisyMode{};
    bool sukhbirMode{};
}

namespace Effects
{
    std::optional<Effects::Session> sessionStorage{};
}

namespace Lawn
{
    bool cacheFramesPrebuilt{};
    std::atomic<bool> closeRequest{};
    int randomSeed{};
    PopDRMComm* drm{};
    TrialType trialType{};
    bool debugTrialLocked{};
}

namespace Profiles
{
    ProfileMgr* manager{};
    LevelStats lastLevelStats{};
    int playTimeActiveSession{};
    int playTimeInactiveSession{};
    bool sawYeti{};
}

namespace CrazyDave
{
    ReanimationID reanimID{};
    CrazyDaveState state{};
    std::int64_t timeNs{};
    Sexy::Deadline blinkCounter{};
    ReanimationID blinkReanimID{};
    int messageIndex{};
    SexyString messageText{};
    DaveDialogueMetadata dialogueMetadata{};
}

static int gSlowMoCounter = 0;  //0x6A9EC4

namespace
{
void RefreshGameViewport(LawnApp& app)
{
	const int width = app.mScreenBounds.mWidth;
	auto view=Sexy::GameViewport::Fit(width,BOARD_HEIGHT);
	const bool battle = UI::board && UI::board->mBackground >= BACKGROUND_1_DAY &&
		UI::board->mBackground <= BACKGROUND_6_BOSS &&
		(Lawn::gameScene == SCENE_PLAYING || Lawn::gameScene == SCENE_LEVEL_INTRO ||
		 Lawn::gameScene == SCENE_ZOMBIES_WON);
	if (battle && !app.GetDialog(DIALOG_STORE) && !app.GetDialog(DIALOG_ALMANAC))
		view=Sexy::SelectGameViewport(width,BOARD_HEIGHT,app.mLandscapeUIActive);
	// Preserve the chosen UI expansion. Fit the world behind it to the complete
	// native backdrop, including after loading a save made at another width.
	// Window HUD anchors subtract this Board translation independently.
	if (battle && Lawn::gameScene == SCENE_PLAYING && UI::board->mShakeCounter.Due(UI::board->mBoardUiTimeNs))
	{
		const auto world=view.WithinWorld(-BOARD_OFFSET,BOARD_IMAGE_WIDTH_OFFSET);
		const int restX=view.left-world.left;
		if (UI::board->mX != restX || UI::board->mY != 0)UI::board->Move(restX,0);
	}
	if (app.mScreenBounds.mX == view.left &&
		app.mWidgetManager->mMouseDestRect.mX == view.left &&
		app.mWidgetManager->mMouseDestRect.mWidth == width)
		return;
	const int delta = view.left - app.mWidgetManager->mMouseDestRect.mX;
	app.mScreenBounds.mX = view.left;
	app.mWidgetManager->mMouseDestRect = app.mScreenBounds;
	app.mWidgetManager->mLastMouseX += delta;
	app.mWidgetManager->MarkAllDirty();
	app.mWidgetManager->RehupMouse();
}
}

//0x44E8A0
bool LawnGetCloseRequest()
{
	if (gLawnApp == nullptr)
		return false;

	return Lawn::closeRequest;
}

//0x44EAA0
// GOTY @Patoke: 0x451D70
LawnApp::LawnApp()
{
    UI::board = nullptr;
    UI::boardRevision = 0;
    Lawn::cacheFramesPrebuilt = false;
    CrazyDave::timeNs = 0;
    CrazyDave::dialogueMetadata = {};
    CrazyDave::messageText.clear();

	UI::gameSelector = nullptr;
	UI::challengeScreen = nullptr;
	UI::seedChooserScreen = nullptr;
	UI::awardScreen = nullptr;
	UI::creditScreen = nullptr;
	UI::titleScreen = nullptr;
	Lawn::soundSystem = nullptr;
	Lawn::music = nullptr;
	Cheats::konamiCheck = nullptr;
	Cheats::mustacheCheck = nullptr;
	Cheats::moustacheCheck = nullptr;
	Cheats::superMowerCheck = nullptr;
	Cheats::superMowerCheck2 = nullptr;
	Cheats::futureCheck = nullptr;
	Cheats::pinataCheck = nullptr;
	Cheats::danceCheck = nullptr;
	Cheats::daisyCheck = nullptr;
	Cheats::sukhbirCheck = nullptr;
	Cheats::mustacheMode = false;
	Cheats::superMowerMode = false;
	Cheats::futureMode = false;
	Cheats::pinataMode = false;
	Cheats::danceMode = false;
	Cheats::daisyMode = false;
	Cheats::sukhbirMode = false;
	Lawn::gameScene = GameScenes::SCENE_LOADING;
	Lawn::poolEffect = nullptr;
	Lawn::zenGarden = nullptr;
	Lawn::reanimatorCache = nullptr;
	Lawn::closeRequest = false;
	mWidth = BOARD_WIDTH;
	mHeight = BOARD_HEIGHT;
	mFullscreenBits = 32;
	Lawn::dancerClockNs = 0;
	Lawn::randomSeed = std::time(nullptr);
	Lawn::trialType = TrialType::TRIALTYPE_NONE;
	Lawn::debugTrialLocked = false;
	Lawn::muteSoundsForCutscene = false;
	mMusicVolume = 0.85;
	mSfxVolume = 0.5525;
	mAutoStartLoadingThread = false;
	mDebugKeysEnabled = false;
	mFullCompanyName = "PopCap Games";
	mProdName = "PopCap\\PlantsVsZombies";
    mProductVersion = "5.0";
	std::string aTitleName = "pvz_perf";
#ifdef _DEBUG
	aTitleName += " BETA ";
	aTitleName += mProductVersion;
#endif
	mTitle = StringToSexyStringFast(aTitleName);
	mCustomCursorsEnabled = false;
	Lawn::playerInfo = nullptr;
	Profiles::lastLevelStats = {};
	UI::firstTimeGameSelector = true;
	Lawn::gameMode = GameMode::GAMEMODE_ADVENTURE;
	Lawn::boardResult = BOARDRESULT_NONE;
	Lawn::easyPlantingCheat = false;
	mCompletedLoadingThreadTasks = 0;
	Profiles::manager = new ProfileMgr();
	Cheats::todCheatKeys = false;
	CrazyDave::reanimID = ReanimationID::REANIMATIONID_NULL;
	CrazyDave::state = CrazyDaveState::CRAZY_DAVE_OFF;
	CrazyDave::blinkCounter.Arm(CrazyDave::timeNs, 0);
	CrazyDave::blinkReanimID = ReanimationID::REANIMATIONID_NULL;
	CrazyDave::messageIndex = -1;
	Lawn::drm = nullptr;
}

//0x44EDD0、0x44EDF0
LawnApp::~LawnApp()
{
	// The derived destructor also touches resources owned by the loader.
	if (mLoadingThreadStarted && !mLoadingThreadCompleted)
	{
		mLoadingFailed = true;
		Lawn::closeRequest = true;
	}
	WaitForLoadingThread();
	if (UI::board && UI::board->mApp == this)
	{
		WriteCurrentUserConfig();
		Lawn::boardResult = BoardResult::BOARDRESULT_QUIT_APP;
		UI::board->TryToSaveGame();
		BoardState::Release(*this, BoardState::ReleaseMode::Shutdown);
	}

	if (UI::titleScreen)
	{
		mWidgetManager->RemoveWidget(UI::titleScreen);
		delete UI::titleScreen;
	}

	delete Lawn::soundSystem;
	Lawn::soundSystem = nullptr;
	delete Lawn::music;
	Lawn::music = nullptr;

	if (Cheats::konamiCheck)
	{
		delete Cheats::konamiCheck;
	}
	if (Cheats::mustacheCheck)
	{
		delete Cheats::mustacheCheck;
	}
	if (Cheats::moustacheCheck)
	{
		delete Cheats::moustacheCheck;
	}
	if (Cheats::superMowerCheck)
	{
		delete Cheats::superMowerCheck;
	}
	if (Cheats::superMowerCheck2)
	{
		delete Cheats::superMowerCheck2;
	}
	if (Cheats::futureCheck)
	{
		delete Cheats::futureCheck;
	}
	if (Cheats::pinataCheck)
	{
		delete Cheats::pinataCheck;
	}
	if (Cheats::danceCheck)
	{
		delete Cheats::danceCheck;
	}
	if (Cheats::daisyCheck)
	{
		delete Cheats::daisyCheck;
	}
	if (Cheats::sukhbirCheck)
	{
		delete Cheats::sukhbirCheck;
	}

	if (UI::gameSelector)
	{
		mWidgetManager->RemoveWidget(UI::gameSelector);
		delete UI::gameSelector;
	}
	if (UI::challengeScreen)
	{
		mWidgetManager->RemoveWidget(UI::challengeScreen);
		delete UI::challengeScreen;
	}
	if (UI::seedChooserScreen)
	{
		mWidgetManager->RemoveWidget(UI::seedChooserScreen);
		delete UI::seedChooserScreen;
	}
	if (UI::awardScreen)
	{
		mWidgetManager->RemoveWidget(UI::awardScreen);
		delete UI::awardScreen;
	}
	if (UI::creditScreen)
	{
		mWidgetManager->RemoveWidget(UI::creditScreen);
		delete UI::creditScreen;
	}

	Lawn::playerInfo = nullptr;
	delete Profiles::manager;
	Profiles::manager = nullptr;

	TodWarmDispose();
	mResourceManager->DeleteResources();
	Effects::sessionStorage.reset();
	/*
#ifdef _DEBUG
	BetaSubmit(true);
#endif
	*/
}

//0x44F200
void LawnApp::Shutdown()
{
	if (mLoadingThreadStarted && !mLoadingThreadCompleted)
	{
		mLoadingFailed = true;
		return;
	}

	// Completion publishes resources; joining also waits for thread-exit cleanup.
	WaitForLoadingThread();
	if (!mShutdown)
	{
		for (int i = 0; i < Dialogs::NUM_DIALOGS; i++)
		{
			KillDialog(i);
		}

		if (UI::board)
		{
			Lawn::boardResult = BoardResult::BOARDRESULT_QUIT_APP;
			UI::board->TryToSaveGame();
			KillBoard();
			WriteCurrentUserConfig();
		}

		ProcessSafeDeleteList();

		if (Lawn::poolEffect)
		{
			delete Lawn::poolEffect;
			Lawn::poolEffect = nullptr;
		}

		if (Lawn::zenGarden)
		{
			delete Lawn::zenGarden;
			Lawn::zenGarden = nullptr;
		}

		Effects::sessionStorage.reset();

		if (Lawn::reanimatorCache)
		{
			delete Lawn::reanimatorCache;
			Lawn::reanimatorCache = nullptr;
		}

		TodParticleFreeDefinitions();
		ReanimatorFreeDefinitions();
		ProjectileFreeResources();
		FreeSceneAtlases();
		DefinitionFreeAtlasImages();
		TodWarmDispose();
		SexyAppBase::Shutdown();

		if (Lawn::drm)
		{
			delete Lawn::drm;
		}
		Lawn::drm = nullptr;
	}
}

//0x44F380
// GOTY @Patoke : 0x452640
void LawnApp::KillBoard()
{
	if (UI::board)
	{
		++UI::boardRevision;
	}
	FinishModelessDialogs();
	KillSeedChooserScreen();
	if (UI::board)
	{
/*
#ifdef _DEBUG
		BetaRecordLevelStats();
#endif
*/
		BoardState::Release(*this, BoardState::ReleaseMode::Switch);
	}

	RefreshGameViewport(*this);
	SetCursor(CURSOR_POINTER);
}

//0x44F410
bool LawnApp::CanPauseNow()
{
	if (UI::board == nullptr)  // 不在关卡内
		return false;

	if (UI::seedChooserScreen && UI::seedChooserScreen->mMouseVisible)  // 处于选卡界面
		return false;

	if (UI::board->mBoardFadeOutCounter.mEndNs >= 0)  // 退出关卡过程中
		return false;

	if (CrazyDave::state != CrazyDaveState::CRAZY_DAVE_OFF)  // 存在戴夫
		return false;

	if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN || Lawn::gameMode == GameMode::GAMEMODE_TREE_OF_WISDOM)  // 处于禅境花园或智慧树
		return false;

	return GetDialogCount() <= 0;  // 不存在对话
}

void LawnApp::GotFocus()
{
}

//0x44F460
void LawnApp::LostFocus()
{
	if (!Cheats::todCheatKeys && CanPauseNow())
	{
		DoPauseDialog();
	}
}

//0x44F480
void LawnApp::WriteToRegistry()
{
	if (Lawn::playerInfo)
	{
		RegistryWriteString("CurUser", SexyStringToStringFast(Lawn::playerInfo->mName));
		Lawn::playerInfo->SaveDetails();
	}

	SexyAppBase::WriteToRegistry();
}

//0x44F530
void LawnApp::ReadFromRegistry()
{
	SexyAppBase::ReadFromRegistry();
	// Always start windowed. Fullscreen is an explicit in-game choice.
	mIsWindowed = true;
	mForceFullscreen = false;
}

//0x44F540
// GOTY @Patoke: 0x452800
bool LawnApp::WriteCurrentUserConfig()
{
	return !Lawn::playerInfo || Lawn::playerInfo->SaveDetails();
}

//0x44F560
// GOTY @Patoke: 0x452820
void LawnApp::PreNewGame(GameMode theGameMode, bool theLookForSavedGame)
{
	Lawn::gameMode = theGameMode;
	if (theLookForSavedGame && TryLoadGame())
		return;

	std::string aFileName = GetSavedGameName(Lawn::gameMode, Lawn::playerInfo->mId);
	// Keep an unreadable interruption file intact for diagnosis and manual
	// recovery.  The old path erased a valid 1073 file immediately after any
	// x64 layout mismatch, making a failed compatibility test destructive.
	if (!theLookForSavedGame)
		EraseFile(aFileName);
	NewGame();
}

//0x44F5F0
// GOTY @Patoke: 0x4528B0
void LawnApp::MakeNewBoard()
{
	KillBoard();
	BoardState::Initialize(*this);
	UI::board->Resize(0, 0, mWidth, mHeight);
	mWidgetManager->AddWidget(UI::board);
	mWidgetManager->BringToBack(UI::board);
	mWidgetManager->SetFocus(UI::board);
}

//0x44F6B0
// GOTY @Patoke: 0x452970
void LawnApp::StartPlaying()
{
	KillSeedChooserScreen();
	UI::board->StartLevel();
	// 关卡放行门（2026-10-09 用户规格"加载界面卡住不放行，首绘路径不得
	// 存在"）：进游玩前把预热队列排干+全表清扫到位——此后的任何绘制不
	// 允许触发新物化。
	TodWarmDrainAll();
	Lawn::gameScene = GameScenes::SCENE_PLAYING;
}

//0x44F700
bool LawnApp::SaveFileExists()
{
	std::string aFileName = GetSavedGameName(GameMode::GAMEMODE_ADVENTURE, Lawn::playerInfo->mId);
	return this->FileExists(aFileName);
}

//0x44F7A0
// GOTY @Patoke: 0x452A50
bool LawnApp::TryLoadGame()
{
	std::string aSaveName = GetSavedGameName(Lawn::gameMode, Lawn::playerInfo->mId);
    if (PendingSaves::Unavailable(aSaveName))
        throw SaveGameLoadRejected("Cannot recover the saved game: " + aSaveName);
	Lawn::music->StopAllMusic();

	if (this->FileExists(aSaveName))
	{
		MakeNewBoard();
		bool aLoaded = false;
		try
		{
			aLoaded = UI::board->LoadGame(aSaveName);
		}
		catch (const SaveGameUpgradeRequired&)
		{
			// Only discard a recognized incompatible level snapshot at its managed path.
			KillBoard();
			if (!EraseFile(aSaveName) && FileExists(aSaveName))
				throw SaveGameLoadRejected("Cannot remove obsolete level save: " + aSaveName);
			return false;
		}
		if (aLoaded)
		{
			UI::firstTimeGameSelector = false;
			RefreshGameViewport(*this);
			DoContinueDialog();
			return true;
		}

		KillBoard();
		// 存档在而 LoadGame 失败：以前静默回落开新局，新局过关存档会覆盖坏档，
		// 是"无尽档丢失"事故的帮凶。现弹错并拒绝进入（退出而非开新局），
		// 让用户知道是档坏了而不是没档；坏档保留在磁盘上可诊断/修复，
		// 具体拒绝原因见日志中 DAT64_*_REJECT 行。
		throw SaveGameLoadRejected(StrFormat(
			"Failed to load saved game:\n%s\n\n"
			"The save file exists but is damaged (see the log's DAT64_*_REJECT lines\n"
			"for the reason). The file is kept on disk for recovery.\n"
			"Refusing to start a new game that would overwrite it.",
			aSaveName.c_str()));
	}

	return false;
}

//0x44F890
// GOTY @Patoke: 0x452B30
void LawnApp::NewGame()
{
	UI::firstTimeGameSelector = false;

	MakeNewBoard();
	UI::board->InitLevel();
	Lawn::boardResult = BoardResult::BOARDRESULT_NONE;
	Lawn::gameScene = GameScenes::SCENE_LEVEL_INTRO;

	RefreshGameViewport(*this);
	ShowSeedChooserScreen();
	UI::board->mCutScene->StartLevelIntro();
}

//0x44F8E0
// GOTY @Patoke: 0x452B80
void LawnApp::ShowGameSelector()
{
	KillBoard();
	Sexy::ReleaseTitleScreenResource(mResourceManager);
	if (UI::gameSelector)
	{
		mWidgetManager->RemoveWidget(UI::gameSelector);
		SafeDeleteWidget(UI::gameSelector);
	}

	Lawn::gameScene = GameScenes::SCENE_MENU;
	UI::gameSelector = new GameSelector(this);
	// GOTY 1.2.0.1073 keeps all selector pages on one 2400 x 3000 canvas.
	UI::gameSelector->Resize(0, 0, 2400, 3000);
	mWidgetManager->AddWidget(UI::gameSelector);
	mWidgetManager->BringToBack(UI::gameSelector);
	mWidgetManager->SetFocus(UI::gameSelector);

}

//0x44F9E0
// GOTY @Patoke: 0x452C70
void LawnApp::KillGameSelector()
{
	if (UI::gameSelector)
	{
		mWidgetManager->RemoveWidget(UI::gameSelector);
		SafeDeleteWidget(UI::gameSelector);
		UI::gameSelector = nullptr;
	}
}

//0x44FA20
// GOTY @Patoke: 0x452CB0
void LawnApp::ShowAwardScreen(AwardType theAwardType, bool theShowAchievements)
{
	if (UI::awardScreen)  // 防御：现有调用点都先 Kill，此处兜底未来重入路径泄漏整棵 Widget 树
		KillAwardScreen();
	Lawn::gameScene = GameScenes::SCENE_AWARD;
	UI::awardScreen = new AwardScreen(this, theAwardType, theShowAchievements);
	UI::awardScreen->Resize(0, 0, mWidth, mHeight);
	mWidgetManager->AddWidget(UI::awardScreen);
	mWidgetManager->BringToBack(UI::awardScreen);
	mWidgetManager->SetFocus(UI::awardScreen);
}

//0x44FAF0
// GOTY @Patoke: 0x452D80
void LawnApp::KillAwardScreen()
{
	if (UI::awardScreen)
	{
		mWidgetManager->RemoveWidget(UI::awardScreen);
		SafeDeleteWidget(UI::awardScreen);
		UI::awardScreen = nullptr;
	}
}

//0x44FB30
// GOTY @Patoke: 0x452DC0
void LawnApp::ShowCreditScreen()
{
	if (UI::creditScreen)  // 防御重入：泄漏整棵 Widget 树且残留 WidgetManager 注册
		KillCreditScreen();
	Lawn::gameScene = GameScenes::SCENE_CREDIT;
	UI::creditScreen = new CreditScreen(this);
	UI::creditScreen->Resize(0, 0, mWidth, mHeight);
	mWidgetManager->AddWidget(UI::creditScreen);
	mWidgetManager->BringToBack(UI::creditScreen);
	mWidgetManager->SetFocus(UI::creditScreen);
}

//0x44FBF0
void LawnApp::KillCreditScreen()
{
	if (UI::creditScreen)
	{
		mWidgetManager->RemoveWidget(UI::creditScreen);
		SafeDeleteWidget(UI::creditScreen);
		UI::creditScreen = nullptr;
	}
}

//0x44FC30
// GOTY @Patoke: 0x452EC0
void LawnApp::ShowChallengeScreen(ChallengePage thePage)
{
	if (UI::challengeScreen)  // 防御重入：泄漏整棵 Widget 树且残留 WidgetManager 注册
		KillChallengeScreen();
	Lawn::gameScene = GameScenes::SCENE_CHALLENGE;
	UI::challengeScreen = new ChallengeScreen(this, thePage);
	UI::challengeScreen->Resize(0, 0, mWidth, mHeight);
	mWidgetManager->AddWidget(UI::challengeScreen);
	mWidgetManager->BringToBack(UI::challengeScreen);
	mWidgetManager->SetFocus(UI::challengeScreen);
}

//0x44FD00
void LawnApp::KillChallengeScreen()
{
	if (UI::challengeScreen)
	{
		mWidgetManager->RemoveWidget(UI::challengeScreen);
		SafeDeleteWidget(UI::challengeScreen);
		UI::challengeScreen = nullptr;
	}
}

//0x44FD40
// GOTY @Patoke: 0x452FD0
StoreScreen* LawnApp::ShowStoreScreen()
{
	//FinishModelessDialogs();
	TOD_ASSERT(!GetDialog((int)Dialogs::DIALOG_STORE));

	StoreScreen* aStoreScreen = new StoreScreen(this);
	AddDialog(aStoreScreen);
	mWidgetManager->SetFocus(aStoreScreen);

	return aStoreScreen;
}

void LawnApp::KillStoreScreen()
{
	if (GetDialog(Dialogs::DIALOG_STORE))
	{
		KillDialog(Dialogs::DIALOG_STORE);
		ClearUpdateBacklog(false);
	}
}

//0x44FDC0
// GOTY @Patoke: 0x453050
void LawnApp::ShowSeedChooserScreen()
{
	TOD_ASSERT(UI::seedChooserScreen == nullptr);

	UI::seedChooserScreen = new SeedChooserScreen();
	UI::seedChooserScreen->Resize(0, 0, mWidth, mHeight);
	mWidgetManager->AddWidget(UI::seedChooserScreen);
	mWidgetManager->BringToBack(UI::seedChooserScreen);
}

//0x44FE70
void LawnApp::KillSeedChooserScreen()
{
    if (UI::seedChooserScreen)
    {
        // End chooser-owned waits before disposing their page/Board. A shop
        // opened elsewhere has no active chooser and is not affected here.
        KillDialog(Dialogs::DIALOG_CHOOSER_WARNING);
        KillStoreScreen();
        mWidgetManager->RemoveWidget(UI::seedChooserScreen);
		SafeDeleteWidget(UI::seedChooserScreen);
		UI::seedChooserScreen = nullptr;
	}
}

void LawnApp::EndLevel()
{
	KillBoard();
	if (Lawn::IsAdventureMode())
	{
		NewGame();
	}

	UI::firstTimeGameSelector = true;

	MakeNewBoard();
	UI::board->InitLevel();
	Lawn::boardResult = BoardResult::BOARDRESULT_NONE;
	Lawn::gameScene = GameScenes::SCENE_LEVEL_INTRO;
	ShowSeedChooserScreen();
	UI::board->mCutScene->StartLevelIntro();
}

//0x44FEB0
void LawnApp::DoBackToMain()
{
	Lawn::music->StopAllMusic();
	Lawn::soundSystem->CancelPausedFoley();
	WriteCurrentUserConfig();
	KillNewOptionsDialog();
	KillBoard();
	ShowGameSelector();
}

//0x44FF00
void LawnApp::DoConfirmBackToMain()
{
	LawnDialog* aDialog = (LawnDialog*)DoDialog(
		Dialogs::DIALOG_CONFIRM_BACK_TO_MAIN, 
		true, 
		("Leave Game?"/*"[LEAVE_GAME]"*/),
		("Do you want to return\nto the main menu?\n\nYour game will be saved."/*"[LEAVE_GAME_HEADER]"*/), 
		"", 
		Dialog::BUTTONS_YES_NO
	);

	aDialog->mYesButton->mLabel = EntityTranslate(gStr.LEAVE_BUTTON);
	aDialog->mNoButton->mLabel = EntityTranslate(gStr.DIALOG_BUTTON_CANCEL);
	//aDialog->CalcSize(0, 0);
}

//0x4500D0
// GOTY @Patoke: 0x453360
void LawnApp::DoNewOptions(bool theFromGameSelector)
{
	//FinishModelessDialogs();

	NewOptionsDialog* aDialog = new NewOptionsDialog(this, theFromGameSelector);
	CenterDialog(aDialog, IMAGE_OPTIONS_MENUBACK->mWidth, IMAGE_OPTIONS_MENUBACK->mHeight);
	AddDialog(Dialogs::DIALOG_NEWOPTIONS, aDialog);
	mWidgetManager->SetFocus(aDialog);
}

//0x450180
// GOTY @Patoke: 0x453410
AlmanacDialog* LawnApp::DoAlmanacDialog(SeedType theSeedType, ZombieType theZombieType)
{
	//FinishModelessDialogs();

	AlmanacDialog* aDialog = new AlmanacDialog(this);
	AddDialog(Dialogs::DIALOG_ALMANAC, aDialog);
	mWidgetManager->SetFocus(aDialog);

	if (theSeedType != SeedType::SEED_NONE)
	{
		aDialog->ShowPlant(theSeedType);
	}
	else if (theZombieType != ZombieType::ZOMBIE_INVALID)
	{
		aDialog->ShowZombie(theZombieType);
	}

	return aDialog;
}

//0x450220
// GOTY @Patoke: 0x453590
void LawnApp::DoContinueDialog()
{
	ContinueDialog* aDialog = new ContinueDialog(this);
	CenterDialog(aDialog, aDialog->mWidth, aDialog->mHeight);
	AddDialog(Dialogs::DIALOG_CONTINUE, aDialog);
}

//0x4502C0
void LawnApp::DoPauseDialog()
{
	UI::board->Pause(true);
	//FinishModelessDialogs();

	LawnDialog* aDialog = (LawnDialog*)DoDialog(
		Dialogs::DIALOG_PAUSED,
		true,
		("GAME PAUSED"),
		("Click to resume game"), 
		("Resume Game"),
		Dialog::BUTTONS_FOOTER
	);

	aDialog->mReanimation->SetAnimation(72.0f, 42.0f, ReanimationType::REANIM_ZOMBIE_NEWSPAPER);
	aDialog->mSpaceAfterHeader = 155;
	aDialog->CalcSize(0, 10);
	CenterDialog(aDialog, aDialog->mWidth, aDialog->mHeight);
}

//0x4504B0
// GOTY @Patoke: 0x4538A0
int LawnApp::LawnMessageBox(int theDialogId, const SexyChar* theHeaderName, const SexyChar* theLinesName, const SexyChar* theButton1Name, const SexyChar* theButton2Name, int theButtonMode)
{
	LawnDialog* aDialog = (LawnDialog*)DoDialog(theDialogId, true, theHeaderName, theLinesName, theButton1Name, theButtonMode);
	// The modal stack clears references to removed widgets and respects newer
	// dialogs. A second raw focus snapshot here bypassed both protections.
	aDialog->mRestoreFocusFromModalStack = true;
	// LawnDialog owns its visible buttons separately from Sexy::Dialog.
	// Writing the base-class mYesButton/mNoButton here is a no-op because
	// LawnDialog constructs those as BUTTONS_NONE; the visible controls are
	// mYesButton and mNoButton.
	if (aDialog->mYesButton)
	{
		aDialog->mYesButton->mLabel = EntityTranslate(theButton1Name);
	}
	if (aDialog->mNoButton)
	{
		aDialog->mNoButton->mLabel = EntityTranslate(theButton2Name);
	}
	//aDialog->CalcSize(0, 0);

	mWidgetManager->SetFocus(aDialog);
	int aResult = aDialog->WaitForResult(true);

	return aResult;
}

//0x450770
Dialog* LawnApp::DoDialog(int theDialogId, bool isModal, const SexyString& theDialogHeader, const SexyString& theDialogLines, const SexyString& theDialogFooter, int theButtonMode)
{
	SexyString aHeader = EntityTranslate(theDialogHeader);
	SexyString aLines = EntityTranslate(theDialogLines);
	SexyString aFooter = EntityTranslate(theDialogFooter);

	Dialog* aDialog = SexyAppBase::DoDialog(theDialogId, isModal, aHeader, aLines, aFooter, theButtonMode);
	if (mWidgetManager->mFocusWidget == nullptr)
	{
		mWidgetManager->mFocusWidget = aDialog;
	}

	return aDialog;
}

Dialog* LawnApp::DoDialogDelay(int theDialogId, bool isModal, const SexyString& theDialogHeader, const SexyString& theDialogLines, const SexyString& theDialogFooter, int theButtonMode)
{
	LawnDialog* aDialog = (LawnDialog*)SexyAppBase::DoDialog(theDialogId, isModal, theDialogHeader, theDialogLines, theDialogFooter, theButtonMode);
	aDialog->SetButtonDelay(30);
	return aDialog;
}

//0x450880
// GOTY @Patoke: 0x453C60
void LawnApp::DoUserDialog()
{
	KillDialog(Dialogs::DIALOG_USERDIALOG);

	UserDialog* aDialog = new UserDialog(this);
	CenterDialog(aDialog, aDialog->mWidth, aDialog->mHeight);
	AddDialog(Dialogs::DIALOG_USERDIALOG, aDialog);
	mWidgetManager->SetFocus(aDialog);
}

//0x450930
void LawnApp::FinishUserDialog(bool isYes)
{
	UserDialog* aUserDialog = (UserDialog*)GetDialog(Dialogs::DIALOG_USERDIALOG);
	if (aUserDialog)
	{
		if (isYes)
		{
			PlayerInfo* aProfile = Profiles::manager->GetProfile(StringToSexyStringFast(aUserDialog->GetSelName()));
			if (aProfile)
			{
				if (!Profiles::manager->Save()) return;
				Lawn::playerInfo = aProfile;
				RegistryWriteString("CurUser", SexyStringToStringFast(aProfile->mName));
				mWidgetManager->MarkAllDirty();

				if (UI::gameSelector)
				{
					UI::gameSelector->SyncProfile(true);
				}
			}
			else
			{
				DoDialog(Dialogs::DIALOG_CREATEUSERERROR, true, "Cannot load player",
					"This player's progress could not be read. Restore its save from a backup or select another player.",
					"OK", Dialog::BUTTONS_FOOTER);
				return;
			}
		}

		KillDialog(Dialogs::DIALOG_USERDIALOG);
	}
}

//0x450A10
// GOTY @Patoke: 0x453DE0
void LawnApp::DoCreateUserDialog()
{
	KillDialog(Dialogs::DIALOG_CREATEUSER);

	NewUserDialog* aDialog = new NewUserDialog(this, false);
	CenterDialog(aDialog, aDialog->mWidth, aDialog->mHeight);
	AddDialog(Dialogs::DIALOG_CREATEUSER, aDialog);
}

//0x450AC0
void LawnApp::FinishCreateUserDialog(bool isYes)
{
	NewUserDialog* aNewUserDialog = (NewUserDialog*)GetDialog(Dialogs::DIALOG_CREATEUSER);
	if (aNewUserDialog == nullptr)
		return;

	SexyString aName = aNewUserDialog->GetName();

	if (isYes && aName.empty())
	{
		DoDialog(
			Dialogs::DIALOG_CREATEUSERERROR,
			true,
			("Enter Your Name"),
			("Please enter your name to create a new user profile for storing high score data and game progress"),
			("OK"),
			Dialog::BUTTONS_FOOTER
		);
	}
	else if (Lawn::playerInfo == nullptr && (!isYes || aName.empty()))
	{
		DoDialog(
			Dialogs::DIALOG_CREATEUSERERROR,
			true,
			("Enter Your Name"/*"[ENTER_YOUR_NAME]"*/),
			("Please enter your name to create a new user profile for storing high score data and game progress"/*"[ENTER_NEW_USER]"*/),
			("OK"/*"[DIALOG_BUTTON_OK]"*/),
			Dialog::BUTTONS_FOOTER
		);
	}
	else if (!isYes)
	{
		KillDialog(Dialogs::DIALOG_CREATEUSER);
	}
	else
	{
		PlayerInfo* aProfile = Profiles::manager->AddProfile(aName);
		if (aProfile == nullptr)
		{
			if (!Profiles::manager->mProfileMap.contains(aName)) return;
			DoDialog(
				Dialogs::DIALOG_CREATEUSERERROR,
				true,
				("Name Conflict"/*"[NAME_CONFLICT]"*/),
				("The name you entered is already being used.  Please enter a unique player name"/*"[ENTER_UNIQUE_PLAYER_NAME]"*/),
				("OK"/*"[DIALOG_BUTTON_OK]"*/),
				Dialog::BUTTONS_FOOTER
			);
		}
		else
		{
			Lawn::playerInfo = aProfile;
			RegistryWriteString("CurUser", SexyStringToStringFast(aProfile->mName));

			KillDialog(Dialogs::DIALOG_USERDIALOG);
			KillDialog(Dialogs::DIALOG_CREATEUSER);
			mWidgetManager->MarkAllDirty();

			if (UI::gameSelector)
			{
				UI::gameSelector->SyncProfile(true);
			}
		}
	}
}

//0x450E20
// GOTY @Patoke: 0x4541F0
void LawnApp::DoConfirmDeleteUserDialog(const SexyString& theName)
{
	KillDialog(Dialogs::DIALOG_CONFIRMDELETEUSER);
	DoDialog(
		Dialogs::DIALOG_CONFIRMDELETEUSER, 
		true, 
		("Are You Sure"/*"[ARE_YOU_SURE]"*/), 
		// StrFormat(EntityTranslate(gStr.DELETE_USER_WARNING).c_str(), StringToSexyStringFast(theName))
		// @Patoke: didn't access this as 'const char*'
		StrFormat(("This will permanently remove '%s' from the player roster!")/**/, theName.c_str()),
		(""), 
		Dialog::BUTTONS_YES_NO
	);
}

//0x450F40
void LawnApp::FinishConfirmDeleteUserDialog(bool isYes)
{
	KillDialog(Dialogs::DIALOG_CONFIRMDELETEUSER);
	UserDialog* aUserDialog = (UserDialog*)GetDialog(Dialogs::DIALOG_USERDIALOG);
	if (aUserDialog == nullptr)
		return;

	mWidgetManager->SetFocus(aUserDialog);

	if (!isYes)
		return;

	SexyString aCurName = Lawn::playerInfo ? Lawn::playerInfo->mName : ("");
	SexyString aName = aUserDialog->GetSelName();
	if (aName == aCurName)
	{
		Lawn::playerInfo = nullptr;
	}

	Profiles::manager->DeleteProfile(aName);
	aUserDialog->FinishDeleteUser();
	if (Lawn::playerInfo == nullptr)
	{
		Lawn::playerInfo = Profiles::manager->GetProfile(aUserDialog->GetSelName());
		if (Lawn::playerInfo == nullptr)
		{
			Lawn::playerInfo = Profiles::manager->GetAnyProfile();
		}
	}

	Profiles::manager->Save();
	if (Lawn::playerInfo == nullptr)
	{
		DoCreateUserDialog();
	}

	mWidgetManager->MarkAllDirty();
	if (UI::gameSelector != nullptr)
	{
		UI::gameSelector->SyncProfile(true);
	}
}

//0x451180
// GOTY @Patoke: 0x454560
void LawnApp::DoRenameUserDialog(const SexyString& theName)
{
	KillDialog(Dialogs::DIALOG_RENAMEUSER);

	NewUserDialog* aDialog = new NewUserDialog(this, true);
	CenterDialog(aDialog, aDialog->mWidth, aDialog->mHeight);
	aDialog->SetName(theName);
	AddDialog(Dialogs::DIALOG_RENAMEUSER, aDialog);
}

//0x451260
void LawnApp::FinishRenameUserDialog(bool isYes)
{
	UserDialog* aUserDialog = (UserDialog*)GetDialog(Dialogs::DIALOG_USERDIALOG);
	if (!isYes)
	{
		KillDialog(Dialogs::DIALOG_RENAMEUSER);
		mWidgetManager->SetFocus(aUserDialog);
		return;
	}

	NewUserDialog* aNewUserDialog = (NewUserDialog*)GetDialog(Dialogs::DIALOG_RENAMEUSER);
	if (aUserDialog == nullptr || aNewUserDialog == nullptr)
		return;

	SexyString anOldName = aUserDialog->GetSelName();
	SexyString aNewName = aNewUserDialog->GetName();
	if (aNewName.empty())
		return;
	
	auto oldUser = Profiles::manager->mProfileMap.find(anOldName);
	bool isCurrentUser = oldUser != Profiles::manager->mProfileMap.end() && &oldUser->second == Lawn::playerInfo;
	if (!Profiles::manager->RenameProfile(anOldName, aNewName))
	{
		DoDialog(
			Dialogs::DIALOG_RENAMEUSERERROR,
			true,
			("Name Conflict"/*"[NAME_CONFLICT]"*/),
			("The name you entered is already being used.  Please enter a unique player name"/*"[ENTER_UNIQUE_PLAYER_NAME]"*/),
			("OK"/*"[DIALOG_BUTTON_OK]"*/),
			Dialog::BUTTONS_FOOTER
		);
		return;
	}

	Profiles::manager->Save();
	if (isCurrentUser)
	{
		Lawn::playerInfo = Profiles::manager->GetProfile(aNewName);
	}

	aUserDialog->FinishRenameUser(aNewName);
	mWidgetManager->MarkAllDirty();
	KillDialog(Dialogs::DIALOG_RENAMEUSER);
	mWidgetManager->SetFocus(aUserDialog);
}

//0x451490
void LawnApp::FinishNameError(int theId)
{
	KillDialog(theId);

	NewUserDialog* aNewUserDialog = (NewUserDialog*)GetDialog(theId == Dialogs::DIALOG_CREATEUSERERROR ? Dialogs::DIALOG_CREATEUSER : Dialogs::DIALOG_RENAMEUSER);
	if (aNewUserDialog)
	{
		mWidgetManager->SetFocus(aNewUserDialog->mNameEditWidget);
	}
}

//0x4514D0
void LawnApp::FinishRestartConfirmDialog()
{
	Profiles::sawYeti = UI::board->mKilledYeti;

	KillDialog(Dialogs::DIALOG_CONTINUE);
	KillDialog(Dialogs::DIALOG_RESTARTCONFIRM);
	KillBoard();

	PreNewGame(Lawn::gameMode, false);
}

void LawnApp::DoCheatDialog()
{
	KillDialog(Dialogs::DIALOG_CHEAT);

	CheatDialog* aDialog = new CheatDialog(this);
	CenterDialog(aDialog, aDialog->mWidth, aDialog->mHeight);
	AddDialog(Dialogs::DIALOG_CHEAT, aDialog);
}

void LawnApp::FinishCheatDialog(bool isYes)
{
	CheatDialog* aCheatDialog = (CheatDialog*)GetDialog(Dialogs::DIALOG_CHEAT);
	if (aCheatDialog == nullptr)
		return;

	if (isYes && !aCheatDialog->ApplyCheat())
		return;

	KillDialog(Dialogs::DIALOG_CHEAT);
	if (isYes)
	{
		Lawn::music->StopAllMusic();
		Lawn::boardResult = BoardResult::BOARDRESULT_CHEAT;
		PreNewGame(Lawn::gameMode, false);
	}
}

void LawnApp::FinishTimesUpDialog()
{
	KillDialog(Dialogs::DIALOG_TIMESUP);
}

// Auxiliary API. 1073 0x5282E0 is ZenGarden's complete sale transaction,
// which creates the LawnDialog without touching its unused base buttons.
void LawnApp::DoConfirmSellDialog(const SexyString& theMessage)
{
	// LawnDialog supplies child buttons through Dialog's shared Yes/No fields.
	DoDialog(Dialogs::DIALOG_ZEN_SELL, true, gStr.ZEN_SELL_HEADER, theMessage, (""), Dialog::BUTTONS_YES_NO);
}

//0x451580
Dialog* LawnApp::NewDialog(int theDialogId, bool isModal, const SexyString& theDialogHeader, const SexyString& theDialogLines, const SexyString& theDialogFooter, int theButtonMode)
{
	LawnDialog* aDialog = new LawnDialog(
		this, 
		theDialogId, 
		isModal, 
		SexyStringToStringFast(theDialogHeader), 
		SexyStringToStringFast(theDialogLines), 
		SexyStringToStringFast(theDialogFooter), 
		theButtonMode
	);

	CenterDialog(aDialog, aDialog->mWidth, aDialog->mHeight);
	return aDialog;
}

//0x451630
bool LawnApp::KillNewOptionsDialog()
{
	NewOptionsDialog* aNewOptionsDialog = (NewOptionsDialog*)GetDialog(Dialogs::DIALOG_NEWOPTIONS);
	if (aNewOptionsDialog == nullptr)
		return false;

#if defined(__ANDROID__) || defined(PVZ_IOS)
    const bool wantWindowed = mIsWindowed;
#else
	const bool wantWindowed = !aNewOptionsDialog->mFullscreenCheckbox->mChecked;
#endif

	// Modal/widget focus restoration must finish before the shared display
	// request performs its final HWND focus and cursor-clip reconciliation.
	KillDialog(Dialogs::DIALOG_NEWOPTIONS);
	RequestScreenMode(wantWindowed);
	return true;
}

//0x4516C0
bool LawnApp::KillAlmanacDialog()
{
	if (GetDialog(Dialogs::DIALOG_ALMANAC))
	{
		KillDialog(Dialogs::DIALOG_ALMANAC);
		ClearUpdateBacklog(false);
		return true;
	}

	return false;
}

//0x4516F0
bool LawnApp::NeedPauseGame()
{
	if (mDialogList.size() == 0)
		return false;

	if (mDialogList.size() == 1 && mDialogList.front()->mId != Dialogs::DIALOG_NEW_GAME)
	{
		int anId = mDialogList.front()->mId;
		if (anId == Dialogs::DIALOG_CHOOSER_WARNING || anId == Dialogs::DIALOG_PURCHASE_PACKET_SLOT || anId == Dialogs::DIALOG_IMITATER)
		{
			return false;
		}
	}

	return (UI::board == nullptr || Lawn::gameMode != GameMode::GAMEMODE_LIMBO_ZEN_GARDEN) && (UI::board == nullptr || Lawn::gameMode != GameMode::GAMEMODE_TREE_OF_WISDOM);
}

//0x451780
void LawnApp::ModalOpen()
{
	if (UI::board && NeedPauseGame())
	{
		UI::board->Pause(true);
	}
}

void LawnApp::ModalClose()
{
	if (UI::board && !NeedPauseGame())
	{
	UI::board->Pause(false);
	}
}

//0x451800
bool LawnApp::KillDialog(int theDialogId)
{
	const Dialog* aClosingDialog = GetDialog(theDialogId);
	const bool aKeepModalFocus = aClosingDialog && aClosingDialog->mRestoreFocusFromModalStack;
	if (SexyAppBase::KillDialog(theDialogId))
	{
		if (mDialogMap.size() == 0 && !aKeepModalFocus)
		{
			// While choosing seeds, Board remains alive behind the chooser. Wheel
			// input belongs to the chooser, including after Menu/Almanac/Store.
			if (UI::seedChooserScreen && UI::seedChooserScreen->mWidgetManager == mWidgetManager)
			{
				mWidgetManager->SetFocus(UI::seedChooserScreen);
			}
			else if (UI::board)
			{
				mWidgetManager->SetFocus(UI::board);
			}
			else if (UI::gameSelector)
			{
				mWidgetManager->SetFocus(UI::gameSelector);
			}
		}

		if (UI::board && !NeedPauseGame())
		{
			UI::board->Pause(false);
		}

		return true;
	}

	return false;
}

//0x451870
void LawnApp::ShowResourceError(bool doExit)
{
	SexyAppBase::ShowResourceError(doExit);
}

/*
static void BetaSubmitFunc()
{
	if (gLawnApp)
	{
		gLawnApp->BetaSubmit(false);
	}
}
*/

//0x451880
// GOTY @Patoke: 0x454C60
void LawnApp::Init()
{
	DoParseCmdLine();
	if (!Cheats::todCheatKeys)
	{
		mOnlyAllowOneCopyToRun = true;
	}

	Profiles::playTimeActiveSession = 0;
	Profiles::playTimeInactiveSession = 0;
	Lawn::boardResult = BoardResult::BOARDRESULT_NONE;
	Profiles::sawYeti = false;

	SexyAppBase::Init();
	// @Patoke: horrible debug checks, breaks the whole exe in release mode
//#ifdef _DEBUG
	TodAssertInitForApp();

//#endif

	if (!mResourceManager->ParseResourcesFile("compiled/resources.compiled"))
	{
		ShowResourceError(true);
		return;
	}

	if (!TodLoadResources(ResourceGroupId::Init))
	{
		return;
	}

	Profiles::manager->Load();

	std::string aCurUser;
	if (Lawn::playerInfo == nullptr && RegistryReadString("CurUser", &aCurUser))
	{
		Lawn::playerInfo = Profiles::manager->GetProfile(StringToSexyStringFast(aCurUser));
	}
	if (Lawn::playerInfo == nullptr)
	{
		Lawn::playerInfo = Profiles::manager->GetAnyProfile();
	}

	UI::titleScreen = new TitleScreen(this);
	UI::titleScreen->Resize(0, 0, mWidth, mHeight);
	mWidgetManager->AddWidget(UI::titleScreen);
	mWidgetManager->SetFocus(UI::titleScreen);

	Lawn::music = new Music();
	Lawn::soundSystem = new TodFoley();
	Effects::sessionStorage.emplace();

	Cheats::konamiCheck = new TypingCheck();
	Cheats::konamiCheck->AddKeyCode(KeyCode::KEYCODE_UP);
	Cheats::konamiCheck->AddKeyCode(KeyCode::KEYCODE_UP);
	Cheats::konamiCheck->AddKeyCode(KeyCode::KEYCODE_DOWN);
	Cheats::konamiCheck->AddKeyCode(KeyCode::KEYCODE_DOWN);
	Cheats::konamiCheck->AddKeyCode(KeyCode::KEYCODE_LEFT);
	Cheats::konamiCheck->AddKeyCode(KeyCode::KEYCODE_RIGHT);
	Cheats::konamiCheck->AddKeyCode(KeyCode::KEYCODE_LEFT);
	Cheats::konamiCheck->AddKeyCode(KeyCode::KEYCODE_RIGHT);
	Cheats::konamiCheck->AddKeyCode(static_cast<KeyCode>(0x42));
	Cheats::konamiCheck->AddKeyCode(static_cast<KeyCode>(0x41));
	Cheats::mustacheCheck = new TypingCheck({0x4D, 0x55, 0x53, 0x54, 0x41, 0x43, 0x48, 0x45});
	Cheats::moustacheCheck = new TypingCheck({0x4D, 0x4F, 0x55, 0x53, 0x54, 0x41, 0x43, 0x48, 0x45});
	Cheats::superMowerCheck = new TypingCheck({0x54, 0x52, 0x49, 0x43, 0x4B, 0x45, 0x44, 0x4F, 0x55, 0x54});
	Cheats::superMowerCheck2 = new TypingCheck({0x54, 0x52, 0x49, 0x43, 0x4B, 0x45, 0x44, 0x20, 0x4F, 0x55, 0x54});
	Cheats::futureCheck = new TypingCheck({0x46, 0x55, 0x54, 0x55, 0x52, 0x45});
	Cheats::pinataCheck = new TypingCheck({0x50, 0x49, 0x4E, 0x41, 0x54, 0x41});
	Cheats::danceCheck = new TypingCheck({0x44, 0x41, 0x4E, 0x43, 0x45});
	Cheats::daisyCheck = new TypingCheck({0x44, 0x41, 0x49, 0x53, 0x49, 0x45, 0x53});
	Cheats::sukhbirCheck = new TypingCheck({0x53, 0x55, 0x4B, 0x48, 0x42, 0x49, 0x52});

	ReanimatorLoadDefinitions(gLawnReanimationArray, ReanimationType::NUM_REANIMS);
	// Preload the loader-bar definitions before the loading thread starts.
	ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_SODROLL, true);
	ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_LOADBAR_SPROUT, true);
	ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_LOADBAR_ZOMBIEHEAD, true);
}

//0x4522A0
bool LawnApp::ChangeDirHook(const char* /*theIntendedPath*/)
{
	return false;
}

//0x4522B0
void LawnApp::Start()
{
	if (mLoadingFailed)
		return;

	SexyAppBase::Start();
}

//0x4522C0
bool LawnApp::DebugKeyDown(int theKey)
{
	return SexyAppBase::DebugKeyDown(theKey);
}

//0x4522E0
void LawnApp::HandleCmdLineParam(const std::string& theParamName, const std::string& theParamValue)
{
	if (theParamName == "-tod")
	{
#ifdef _DEBUG
		Cheats::todCheatKeys = true;
		mDebugKeysEnabled = true;
#endif
	}
	else
	{
		SexyAppBase::HandleCmdLineParam(theParamName, theParamValue);
	}
}

//0x452310
// GOTY @Patoke: 0x41E420
bool LawnApp::UpdatePlayerProfileForFinishingLevel()
{
	bool aUnlockedNewChallenge = false;

	if (Lawn::IsAdventureMode())
	{
		if (UI::board->mLevel == FINAL_LEVEL)
		{
			Lawn::playerInfo->mLevel = 1;  // 存档回到第 1-1 关
			Lawn::playerInfo->mFinishedAdventure++;  // 完成冒险模式周目数增加 1 次
			if (Lawn::playerInfo->mFinishedAdventure == 1)
			{
				Lawn::playerInfo->mNeedsMessageOnGameSelector = 1;
			}
		}
		else
		{
			Lawn::playerInfo->mLevel = UI::board->mLevel + 1;  // 存档进入下一关
		}

		if (!Lawn::HasFinishedAdventure() && UI::board->mLevel == 34)
		{
			Lawn::playerInfo->mNeedsMagicTacoReward = 1;
		}
	}
	else if (Lawn::IsSurvivalMode())
	{
		if (UI::board->IsFinalSurvivalStage())
		{
			aUnlockedNewChallenge = !Lawn::HasBeatenChallenge(Lawn::gameMode);
			UI::board->SurvivalSaveScore();

			if (aUnlockedNewChallenge && Lawn::HasFinishedAdventure())
			{
				int aNumTrophies = GetNumTrophies(ChallengePage::CHALLENGE_PAGE_SURVIVAL);
				if (aNumTrophies != 8 && aNumTrophies != 9)
				{
					Lawn::playerInfo->mHasNewSurvival = true;
				}
			}
		}
	}
	else if (Lawn::IsPuzzleMode())
	{
		aUnlockedNewChallenge = !Lawn::HasBeatenChallenge(Lawn::gameMode);
		Lawn::playerInfo->mChallengeRecords[Lawn::GetCurrentChallengeIndex()]++;

		if (!Lawn::HasFinishedAdventure() && (Lawn::gameMode == GameMode::GAMEMODE_SCARY_POTTER_3 || Lawn::gameMode == GameMode::GAMEMODE_PUZZLE_I_ZOMBIE_3))
		{
			aUnlockedNewChallenge = false;
		}

		if (aUnlockedNewChallenge)
		{
			if (Lawn::IsScaryPotterLevel())
			{
				Lawn::playerInfo->mHasNewScaryPotter = 1;
			}
			else
			{
				Lawn::playerInfo->mHasNewIZombie = 1;
			}
		}
	}
	else
	{
		aUnlockedNewChallenge = !Lawn::HasBeatenChallenge(Lawn::gameMode);
		Lawn::playerInfo->mChallengeRecords[Lawn::GetCurrentChallengeIndex()]++;

		if (aUnlockedNewChallenge && Lawn::HasFinishedAdventure())
		{
			int aNumTrophies = GetNumTrophies(ChallengePage::CHALLENGE_PAGE_CHALLENGE);
			if (aNumTrophies <= 17)
			{
				Lawn::playerInfo->mHasNewMiniGame = 1;
			}
		}
	}

	WriteCurrentUserConfig();

	return aUnlockedNewChallenge;
}

//0x4524F0
// GOTY @Patoke: 0x4558E0
void LawnApp::CheckForGameEnd()
{
	if (UI::board == nullptr || !UI::board->mLevelComplete)
		return;

	bool aGotPostGameAchievements = UI::board->CheckForPostGameAchievements();
	bool aUnlockedNewChallenge = UpdatePlayerProfileForFinishingLevel();

	if (Lawn::IsAdventureMode())
	{
		int aLevel = UI::board->mLevel;
		KillBoard();

		if (Lawn::IsFirstTimeAdventureMode() && aLevel < 50)
		{
			ShowAwardScreen(AwardType::AWARD_FORLEVEL, aGotPostGameAchievements);
		}
		else if (aLevel == FINAL_LEVEL)
		{
			if (Lawn::playerInfo->mFinishedAdventure == 1)
			{
				ShowAwardScreen(AwardType::AWARD_FORLEVEL, aGotPostGameAchievements);
			}
			else
			{
				ShowAwardScreen(AwardType::AWARD_CREDITS_ZOMBIENOTE, aGotPostGameAchievements);
			}
		}
		else if (aLevel == 9 || aLevel == 19 || aLevel == 29 || aLevel == 39 || aLevel == 49)
		{
			ShowAwardScreen(AwardType::AWARD_FORLEVEL, aGotPostGameAchievements);
		}
		else if (aGotPostGameAchievements)
		{
			// 1073: only achievements granted by this completion, not every
			// historical unshown flag in the profile.
			ShowAwardScreen(AwardType::AWARD_ACHIEVEMENTONLY, true);
		}
		else
		{
			PreNewGame(Lawn::gameMode, false);
		}
	}
	else if (Lawn::IsSurvivalMode())
	{
		if (UI::board->IsFinalSurvivalStage())
		{
			KillBoard();

			if (aUnlockedNewChallenge && Lawn::HasFinishedAdventure())
			{
				ShowAwardScreen(AwardType::AWARD_FORLEVEL, aGotPostGameAchievements);
			}
			else
			{
				ShowChallengeScreen(ChallengePage::CHALLENGE_PAGE_SURVIVAL);
			}
		}
		else
		{
			UI::board->mChallenge->mSurvivalStage++;
			KillGameSelector();
			UI::board->InitSurvivalStage();
		}
	}
	else if (Lawn::IsPuzzleMode())
	{
		KillBoard();

		if (aUnlockedNewChallenge)
		{
			ShowAwardScreen(AwardType::AWARD_FORLEVEL, aGotPostGameAchievements);
		}
		else
		{
			ShowChallengeScreen(ChallengePage::CHALLENGE_PAGE_PUZZLE);
		}
	}
	else
	{
		KillBoard();

		if (aUnlockedNewChallenge && Lawn::HasFinishedAdventure())
		{
			ShowAwardScreen(AwardType::AWARD_FORLEVEL, aGotPostGameAchievements);
		}
		else if (aGotPostGameAchievements)
		{
			// 1073 00455A95: replayed minigames can still grant a new achievement.
			ShowAwardScreen(AwardType::AWARD_ACHIEVEMENTONLY, true);
		}
		else
		{
			ShowChallengeScreen(ChallengePage::CHALLENGE_PAGE_CHALLENGE);
		}
	}
}

void LawnApp::UpdatePlayTimeStats()
{
	static int aLastTime = -1;

	int aTickCount = SexyGetTickCount();
	int aSession = (aTickCount - aLastTime) / 1000;

	if (Lawn::playerInfo && !Lawn::playerInfo->mHasUsedCheatKeys && !mDebugKeysEnabled && Cheats::todCheatKeys)
	{
		Lawn::playerInfo->mHasUsedCheatKeys = 1;
	}

	if (aLastTime == -1)
	{
		aLastTime = aTickCount;
		return;
	}

	if (aSession > 0)
	{
		aLastTime = aTickCount;

		if ((UI::board == nullptr || !UI::board->mPaused) && mHasFocus && mLastTimerTime - mLastUserInputTick <= 10000)
		{
			Profiles::playTimeActiveSession += aSession;

			if (UI::board)
			{
				UI::board->mPlayTimeActiveNs += static_cast<std::int64_t>(aSession) * 1'000'000'000;
			}

			if (Lawn::playerInfo)
			{
				Lawn::playerInfo->mPlayTimeActivePlayer += aSession;
			}
		}
		else
		{
			Profiles::playTimeInactiveSession += aSession;

			if (UI::board)
			{
				UI::board->mPlayTimeInactiveNs += static_cast<std::int64_t>(aSession) * 1'000'000'000;
			}

			if (Lawn::playerInfo)
			{
				Lawn::playerInfo->mPlayTimeInactivePlayer += aSession;
			}
		}
	}
}

//0x452650
void LawnApp::UpdateFrames()
{
	RefreshGameViewport(*this);
	if ((!mActive || mMinimized) && UI::board)
	{
		UI::board->ResetFPSStats();
	}

#ifdef _DEBUG
	UpdatePlayTimeStats();
#endif

	int aUpdateCount = 1;
	if (gSlowMo)
	{
		++gSlowMoCounter;
		if (gSlowMoCounter < 4)
		{
			aUpdateCount = 0;
		}
		else
		{
			gSlowMoCounter = 0;
		}
	}
	else if (gFastMo)
	{
		aUpdateCount = 20;
	}

	for (int i = 0; i < aUpdateCount; i++)
	{
		Sexy::BeginTimedUpdate();
		// Retire cross-phase owners before any object can sample the next tick.
		if (UI::board)
			UI::board->ProcessDeleteQueue();
        const auto previousVisualNowNs = Effects::animations ? Effects::animations->mVisualTimeNs : 0;
		// Store dialogue and Almanac previews keep their UI clock while the
		// modal pauses the battle. Ordinary board pauses still freeze Visual.
		if (Effects::animations && !UI::creditScreen &&
            (!UI::board || !UI::board->mPaused || GetDialog(Dialogs::DIALOG_STORE) || GetDialog(Dialogs::DIALOG_ALMANAC)))
		{
			if (Sexy::gUpdateIntervalNs > INT64_MAX)
				throw std::overflow_error("visual animation update exceeds clock range");
			auto& clock = Effects::animations->mVisualTimeNs;
			clock = ReanimClock::Add(clock, static_cast<std::int64_t>(Sexy::gUpdateIntervalNs));
		}
		// Store dialogue advances the visual clock while the board is paused.
		// Freeze particle origins without simulation, spawning or random draws.
		if (Effects::animations && UI::board && UI::board->mPaused)
		{
            const auto now = Effects::animations->mVisualTimeNs;
            UI::board->mCutScene->UpdateVisualParticles(now, static_cast<std::uint64_t>(now-previousVisualNowNs), false);
		}
		Sexy::AdvanceLegacyClock(Lawn::dancerClockNs, Sexy::gUpdateIntervalNs);
		
		SexyAppBase::UpdateFrames();

		{
			Lawn::music->MusicUpdate(mApplicationTimeNs, Sexy::gUpdateIntervalNs);
		}
		CheckForGameEnd();
	}
}

void LawnApp::ToggleSlowMo()
{
	gSlowMoCounter = 0;
	gSlowMo = !gSlowMo;
	gFastMo = false;
}

void LawnApp::ToggleFastMo()
{
	gSlowMo = false;
	gFastMo = !gFastMo;
}

//0x452740
void LawnApp::LoadGroup(ResourceGroupId theGroup, int theGroupAveMsToLoad)
{
	mResourceManager->StartLoadResources(theGroup);
	while (!mShutdown && !Lawn::closeRequest && !mLoadingFailed && TodLoadNextResource())
	{
		mCompletedLoadingThreadTasks += theGroupAveMsToLoad;
	}

	if (mShutdown || Lawn::closeRequest)
		return;

	if (mResourceManager->HadError() || !mResourceManager->FinishLoadResources(theGroup))
	{
		ShowResourceError();
		mLoadingFailed = true;
	}

}

//0x4528E0
void LawnApp::LoadingThreadProc()
{
	if (!TodLoadResources(ResourceGroupId::LoaderBar))
		return;


	// LawnStrings 装载已退役（删除验证阶段 4）：字符串全部来自编译期烘焙的
	// generated/LawnStrings.h gStr 与 generated/EntityStrings.h 实体表。

	if (UI::titleScreen)
	{
		UI::titleScreen->mLoaderScreenIsLoaded = true;
	}

	// All definition data is already resident. Decode the generated atlas PNG
	// bindings here; the primary thread uploads them after loading completes.
	// The loading-screen atlases were bound earlier in Init.
	ReanimatorLoadAllDefinitionData();
	ProjectileLoadResources();
	LoadSceneAtlases();


	static constexpr ResourceGroupId groups[] = { ResourceGroupId::LoadingFonts, ResourceGroupId::LoadingImages, ResourceGroupId::LoadingSounds };
	static constexpr int group_ave_ms_to_load[] = { 54, 9, 54 };
	for (int i = 0; i < 3; i++)
	{
		mNumLoadingThreadTasks += mResourceManager->GetNumResources(groups[i]) * group_ave_ms_to_load[i];
	}
	mNumLoadingThreadTasks += 636;
	mNumLoadingThreadTasks += GetNumPreloadingTasks();
	mNumLoadingThreadTasks += Lawn::music->GetNumLoadingTasks();



	LoadGroup(ResourceGroupId::LoadingImages, 9);

	LoadGroup(ResourceGroupId::LoadingFonts, 54);

	if (mLoadingFailed || mShutdown || Lawn::closeRequest)
		return;


	Lawn::music->MusicInit();


	// Lawn::poolEffect 构造已移至 LoadingCompleted（主线程）：装载线程构造会经
	// InstallCausticsCompute 直接触碰 Vulkan，与主线程传输并发成竞态
	Lawn::zenGarden = new ZenGarden();
	Lawn::reanimatorCache = new ReanimatorCache();
	Lawn::reanimatorCache->ReanimatorCacheInitialize();

	TodFoleyInitialize(gLawnFoleyParamArray, LENGTH(gLawnFoleyParamArray));



	TodParticleLoadDefinitions(gLawnParticleArray, LENGTH(gLawnParticleArray));


	if (mLoadingFailed || mShutdown || Lawn::closeRequest)
		return;


	GetNumPreloadingTasks();
	LoadGroup(ResourceGroupId::LoadingSounds, 54);

	// 2026-10-07 用户架构"全部启动时装载"：全部 DelayLoad_* 组提前到
	// 装载屏（以 Resources.cpp 有效分发表为准——TreeOfWisdom 在表中
	// 被禁用（新版本组占位，走 dispatch 尾部 return false = 空弹窗退出，
	// 实机教训），故不在此列）。原调用点的 TodLoadResources 全部退化为
	// IsGroupLoaded 即时命中。装载屏期间主线程预热泵并行流式上传纹理
	// （UpdateApp），位图上传即弃。
		for (ResourceGroupId aGroup : {
			ResourceGroupId::DelayLoad_Background1, ResourceGroupId::DelayLoad_Background2, ResourceGroupId::DelayLoad_Background3,
			ResourceGroupId::DelayLoad_Background4, ResourceGroupId::DelayLoad_Background5, ResourceGroupId::DelayLoad_Background6,
			ResourceGroupId::DelayLoad_BackgroundUnsodded, ResourceGroupId::DelayLoad_Almanac, ResourceGroupId::DelayLoad_AwardScreen,
			ResourceGroupId::DelayLoad_ChallengeScreen, ResourceGroupId::DelayLoad_Credits, ResourceGroupId::DelayLoad_Store,
			ResourceGroupId::DelayLoad_Zombiquarium,
			ResourceGroupId::DelayLoad_MushroomGarden, ResourceGroupId::DelayLoad_GreenHouseGarden, ResourceGroupId::DelayLoad_GreenHouseOverlay,
			ResourceGroupId::DelayLoad_ZombieNote, ResourceGroupId::DelayLoad_ZombieNote1, ResourceGroupId::DelayLoad_ZombieNote2,
			ResourceGroupId::DelayLoad_ZombieNote3, ResourceGroupId::DelayLoad_ZombieNote4, ResourceGroupId::DelayLoad_ZombieNoteHelp,
			ResourceGroupId::DelayLoad_ZombieFinalNote})
	{
		if (mLoadingFailed || mShutdown || Lawn::closeRequest)
			return;
		TodLoadResources(aGroup);
	}

	// 硬保证（双条件）：装载条完成 = 全部解码且全部纹理已上 GPU。装载
	// 线程在此等"队列空 && 主线程清扫净"——装载屏仍在 tick（驱动主线程
	// 泵+清扫），无死锁；快进玩家也不会再撞首盘懒建尖峰。清扫在主线程
	// UpdateApp 执行（Vulkan 上传严禁跨线程，焦散案同型竞态教训）。
    DefinitionPublishImageResources();
    HostFinishResourcePrewarm(*this, Lawn::closeRequest);


}

//0x452C60
void LawnApp::FastLoad(GameMode theGameMode)
{
	if (!mShutdown)
	{
		mWidgetManager->RemoveWidget(UI::titleScreen);
		SafeDeleteWidget(UI::titleScreen);
		UI::titleScreen = nullptr;

		PreNewGame(theGameMode, false);
	}
}

void LawnApp::LoadingThreadCompleted()
{
	Lawn::reanimatorCache->PrebuildCacheFrames();
	// Cached-frame draws must finish before compute-owned pool resources are created.
	mDDInterface->mRenderInterface->Flush();
	Lawn::cacheFramesPrebuilt = true;

	// This callback runs on the GPU owner before the title releases Start.
	if (Lawn::poolEffect == nullptr)
	{
		Lawn::poolEffect = new PoolEffect();
		Lawn::poolEffect->PoolEffectInitialize();
	}
}

//0x452CB0
// GOTY @Patoke: 0x456150
void LawnApp::LoadingCompleted()
{
	mWidgetManager->RemoveWidget(UI::titleScreen);
	SafeDeleteWidget(UI::titleScreen);	UI::titleScreen = nullptr;

	ShowGameSelector();
}

//0x452D80
//0x453040
// GOTY @Patoke: 0x4564F0
void LawnApp::ConfirmQuit()
{
	SexyString aBody = EntityTranslate(gStr.QUIT_MESSAGE);
	SexyString aHeader = EntityTranslate(gStr.QUIT_HEADER);
	LawnDialog* aDialog = (LawnDialog*)DoDialog(Dialogs::DIALOG_QUIT, true, aHeader, aBody, (""), Dialog::BUTTONS_OK_CANCEL);
	aDialog->mYesButton->mLabel = EntityTranslate(gStr.QUIT_BUTTON);
	CenterDialog(aDialog, aDialog->mWidth, aDialog->mHeight);
}


_Font* LawnApp::GetDebugFont()
{
	if (FONT_TINYBOLD == nullptr) throw FontNotConfigured{};
	return FONT_TINYBOLD;
}


void LawnApp::ButtonPress(int) {}
void LawnApp::ButtonDownTick(int) {}
void LawnApp::ButtonMouseEnter(int) {}
void LawnApp::ButtonMouseLeave(int) {}
void LawnApp::ButtonMouseMove(int, int, int) {}

//0x4531E0
// GOTY @Patoke: 0x456690
void LawnApp::ButtonDepress(int theId)
{
	if (theId % 10000 >= 2000 && theId % 10000 < 3000)  // 按钮编号 theId ∈ [2000, 3000) 时，表示按下 theId - 2000 编号的对话中的“是”按钮
	{
		switch (theId - 2000)
		{
		case Dialogs::DIALOG_NEW_GAME:
			KillDialog(Dialogs::DIALOG_NEW_GAME);
			ShowGameSelector();
			return;

		case Dialogs::DIALOG_NEWOPTIONS:
			KillNewOptionsDialog();
			return;

		case Dialogs::DIALOG_RESERVED_5:
			KillDialog(Dialogs::DIALOG_RESERVED_5);
			return;

		case Dialogs::DIALOG_LOAD_GAME:
			return;

		case Dialogs::DIALOG_RESERVED_7:
			KillDialog(Dialogs::DIALOG_RESERVED_7);
			return;

		case Dialogs::DIALOG_QUIT:
			KillDialog(Dialogs::DIALOG_QUIT);
			RequestNativeClose();
			return;

		case Dialogs::DIALOG_RESERVED_15:
			KillDialog(Dialogs::DIALOG_RESERVED_15);
			return;

		case Dialogs::DIALOG_INFO:
			KillDialog(Dialogs::DIALOG_INFO);
			return;

		case Dialogs::DIALOG_PAUSED:
			KillDialog(Dialogs::DIALOG_PAUSED);
			return;

		case Dialogs::DIALOG_NO_MORE_MONEY:
			KillDialog(Dialogs::DIALOG_NO_MORE_MONEY);
			UI::board->AddSunMoney(100);
			return;

		case Dialogs::DIALOG_BONUS:
			KillDialog(Dialogs::DIALOG_BONUS);
			return;

		case Dialogs::DIALOG_CONFIRM_BACK_TO_MAIN:
			KillDialog(Dialogs::DIALOG_CONFIRM_BACK_TO_MAIN);
			Lawn::boardResult = BoardResult::BOARDRESULT_QUIT;
			UI::board->TryToSaveGame();
			DoBackToMain();
			return;

		case Dialogs::DIALOG_USERDIALOG:
			FinishUserDialog(true);
			return;

		case Dialogs::DIALOG_CREATEUSER:
			FinishCreateUserDialog(true);
			return;

		case Dialogs::DIALOG_CONFIRMDELETEUSER:
			FinishConfirmDeleteUserDialog(true);
			return;

		case Dialogs::DIALOG_RENAMEUSER:
			FinishRenameUserDialog(true);
			return;

		case Dialogs::DIALOG_CREATEUSERERROR:
		case Dialogs::DIALOG_RENAMEUSERERROR:
			FinishNameError(theId - 2000);
			return;

		case Dialogs::DIALOG_CHEAT:
			FinishCheatDialog(true);
			return;

		case Dialogs::DIALOG_RESTARTCONFIRM:
			FinishRestartConfirmDialog();
			return;

		case Dialogs::DIALOG_TIMESUP:
			FinishTimesUpDialog();
			return;

		default:
			KillDialog(theId - 2000);
			return;
		}
	}

	if (theId % 10000 >= 3000 && theId < 4000)  // 按钮编号 theId ∈ [3000, 4000) 时，表示按下 theId - 3000 编号的对话中的“否”按钮
	{
		switch (theId - 3000)
		{
		case Dialogs::DIALOG_RESERVED_5:
			KillDialog(Dialogs::DIALOG_RESERVED_5);
			Shutdown();
			return;

		case Dialogs::DIALOG_LOAD_GAME:
			KillDialog(Dialogs::DIALOG_LOAD_GAME);
			return;

		case Dialogs::DIALOG_USERDIALOG:
			FinishUserDialog(false);
			return;

		case Dialogs::DIALOG_CREATEUSER:
			FinishCreateUserDialog(false);
			return;

		case Dialogs::DIALOG_CONFIRMDELETEUSER:
			FinishConfirmDeleteUserDialog(false);
			return;

		case Dialogs::DIALOG_RENAMEUSER:
			FinishRenameUserDialog(false);
			return;

		case Dialogs::DIALOG_CHEAT:
			FinishCheatDialog(false);
			return;

		case Dialogs::DIALOG_TIMESUP:
			FinishTimesUpDialog();
			return;

		default:
			KillDialog(theId - 3000);
			return;
		}
	}
}

// GOTY @Patoke: 0x4535CD
void LawnApp::CenterDialog(Dialog* theDialog, int theWidth, int theHeight)
{
	theDialog->Resize((BOARD_WIDTH - theWidth) / 2, (BOARD_HEIGHT - theHeight) / 2, theWidth, theHeight);
}

//0x453630
// GOTY @Patoke: 0x456B00
void Lawn::PlayFoley(FoleyType theFoleyType)
{
	if (!Lawn::muteSoundsForCutscene)
	{
		Lawn::soundSystem->PlayFoley(theFoleyType);
	}
}

//0x453650
void Lawn::PlayFoleyPitch(FoleyType theFoleyType, float thePitch)
{
	if (!Lawn::muteSoundsForCutscene)
	{
		Lawn::soundSystem->PlayFoleyPitch(theFoleyType, thePitch);
	}
}

//0x453670
SexyString LawnApp::GetStageString(int theLevel)
{
	int aArea = ClampInt((theLevel - 1) / LEVELS_PER_AREA + 1, 1, ADVENTURE_AREAS + 1);
	int aSub = theLevel - (aArea - 1) * LEVELS_PER_AREA;
	return StrFormat("%d-%d", aArea, aSub);
}

bool Lawn::IsAdventureMode()
{
	return Lawn::gameMode == GameMode::GAMEMODE_ADVENTURE;
}

//0x4536D0
bool Lawn::IsSurvivalMode()
{
	return GameModeFamilyOf(Lawn::gameMode) == GameModeFamily::Survival;
}

//0x4536F0
bool Lawn::IsPuzzleMode()
{
	return
		GameModeFamilyOf(Lawn::gameMode) == GameModeFamily::ScaryPotter ||
		GameModeFamilyOf(Lawn::gameMode) == GameModeFamily::Puzzle;
}

//0x453710
bool Lawn::IsChallengeMode()
{
	return !Lawn::IsAdventureMode() && !Lawn::IsPuzzleMode() && !Lawn::IsSurvivalMode();
}

bool Lawn::IsSurvivalNormal(GameMode theGameMode)
{
	int aLevel = theGameMode - GameMode::GAMEMODE_SURVIVAL_NORMAL_STAGE_1;
	return aLevel >= 0 && aLevel <= 4;
}

bool Lawn::IsSurvivalHard(GameMode theGameMode)
{
	int aLevel = theGameMode - GameMode::GAMEMODE_SURVIVAL_HARD_STAGE_1;
	return aLevel >= 0 && aLevel <= 4;
}

bool Lawn::IsSurvivalEndless(GameMode theGameMode)
{
	int aLevel = theGameMode - GameMode::GAMEMODE_SURVIVAL_ENDLESS_STAGE_1;
	return aLevel >= 0 && aLevel <= 4;
}

bool Lawn::IsEndlessScaryPotter(GameMode theGameMode)
{
	return theGameMode == GameMode::GAMEMODE_SCARY_POTTER_ENDLESS;
}

bool Lawn::IsEndlessIZombie(GameMode theGameMode)
{
	return theGameMode == GameMode::GAMEMODE_PUZZLE_I_ZOMBIE_ENDLESS;
}

//0x453740
bool Lawn::IsContinuousChallenge()
{
	return 
		Lawn::IsArtChallenge() ||
		Lawn::IsSlotMachineLevel() ||
		Lawn::IsFinalBossLevel() ||
		Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_BEGHOULED ||
		Lawn::gameMode == GameMode::GAMEMODE_INTRO ||
		Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_BEGHOULED_TWIST;
}

bool Lawn::IsArtChallenge()
{
	if (!gLawnApp || !UI::board)
		return false;

	return 
		Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ART_CHALLENGE_WALLNUT ||
		Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ART_CHALLENGE_SUNFLOWER ||
		Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_SEEING_STARS;
}

//0x4537B0
bool Lawn::IsSquirrelLevel()
{
	return gLawnApp && UI::board && Lawn::gameMode == GameMode::GAMEMODE_LIMBO_SQUIRREL;
}

//0x4537D0
bool Lawn::IsIZombieLevel()
{
	if (!gLawnApp || !UI::board)
		return false;

	return
		Lawn::gameMode == GameMode::GAMEMODE_PUZZLE_I_ZOMBIE_1 ||
		Lawn::gameMode == GameMode::GAMEMODE_PUZZLE_I_ZOMBIE_2 ||
		Lawn::gameMode == GameMode::GAMEMODE_PUZZLE_I_ZOMBIE_3 ||
		Lawn::gameMode == GameMode::GAMEMODE_PUZZLE_I_ZOMBIE_4 ||
		Lawn::gameMode == GameMode::GAMEMODE_PUZZLE_I_ZOMBIE_5 ||
		Lawn::gameMode == GameMode::GAMEMODE_PUZZLE_I_ZOMBIE_6 ||
		Lawn::gameMode == GameMode::GAMEMODE_PUZZLE_I_ZOMBIE_7 ||
		Lawn::gameMode == GameMode::GAMEMODE_PUZZLE_I_ZOMBIE_8 ||
		Lawn::gameMode == GameMode::GAMEMODE_PUZZLE_I_ZOMBIE_9 ||
		Lawn::gameMode == GameMode::GAMEMODE_PUZZLE_I_ZOMBIE_ENDLESS;
}

//0x453820
bool Lawn::IsShovelLevel()
{
	return gLawnApp && UI::board && Lawn::gameMode == GameMode::GAMEMODE_LIMBO_SHOVEL;
}

//0x453840
// GOTY @Patoke: 0x456D10
bool Lawn::IsWallnutBowlingLevel()
{
	if (!gLawnApp || !UI::board)
		return false;

	if (Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_WALLNUT_BOWLING || Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_WALLNUT_BOWLING_2)
		return true;

	return Lawn::IsAdventureMode() && Lawn::playerInfo->mLevel == 5;
}

//0x453870
bool Lawn::IsSlotMachineLevel()
{
	return (gLawnApp && UI::board && Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_SLOT_MACHINE);
}

//0x453890
bool Lawn::IsWhackAZombieLevel()
{
	if (!gLawnApp || !UI::board)
		return false;

	if (Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_WHACK_A_ZOMBIE)
		return true;

	return Lawn::IsAdventureMode() && Lawn::playerInfo->mLevel == 15;
}

//0x4538C0
bool Lawn::IsLittleTroubleLevel()
{
	return (gLawnApp && UI::board && (Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_LITTLE_TROUBLE || (Lawn::gameMode == GameMode::GAMEMODE_ADVENTURE && Lawn::playerInfo->mLevel == 25)));
}

//0x4538F0
bool Lawn::IsScaryPotterLevel()
{
	// 1073 0x456DC0 includes mode 60 (endless), not just the nine puzzles.
	if (GameModeFamilyOf(Lawn::gameMode) == GameModeFamily::ScaryPotter)
		return true;

	return Lawn::IsAdventureMode() && Lawn::playerInfo->mLevel == 35;
}

//0x453920
bool Lawn::IsStormyNightLevel()
{
	if (!gLawnApp || !UI::board)
		return false;

	if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_STORMY_NIGHT)
		return true;

	return Lawn::IsAdventureMode() && Lawn::playerInfo->mLevel == 40;
}

//0x453950
bool Lawn::IsBungeeBlitzLevel()
{
	if (!gLawnApp || !UI::board)
		return false;

	if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_BUNGEE_BLITZ)
		return true;

	return Lawn::IsAdventureMode() && Lawn::playerInfo->mLevel == 45;
}

//0x453980
bool Lawn::IsMiniBossLevel()
{
	if (!gLawnApp || !UI::board)
		return false;

	return
		(Lawn::IsAdventureMode() && Lawn::playerInfo->mLevel == 10) ||
		(Lawn::IsAdventureMode() && Lawn::playerInfo->mLevel == 20) ||
		(Lawn::IsAdventureMode() && Lawn::playerInfo->mLevel == 30);
}

//0x4539D0
bool Lawn::IsFinalBossLevel()
{
	if (!gLawnApp || !UI::board)
		return false;

	if (Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_FINAL_BOSS)
		return true;

	return Lawn::IsAdventureMode() && Lawn::playerInfo->mLevel == 50;
}

//0x453A00
bool Lawn::IsChallengeWithoutSeedBank()
{
	return 
		Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_RAINING_SEEDS ||
		Lawn::gameMode == GameMode::GAMEMODE_INTRO ||
		Lawn::IsWhackAZombieLevel() ||
		Lawn::IsSquirrelLevel() ||
		Lawn::IsScaryPotterLevel() ||
		Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN ||
		Lawn::gameMode == GameMode::GAMEMODE_TREE_OF_WISDOM;
}

bool LawnApp::IsNight()
{
	if (IsIceDemo() || Lawn::playerInfo == nullptr)
		return false;

	return (Lawn::playerInfo->mLevel >= 11 && Lawn::playerInfo->mLevel <= 20) || (Lawn::playerInfo->mLevel >= 31 && Lawn::playerInfo->mLevel <= 40) || Lawn::playerInfo->mLevel == 50;
}

int Lawn::GetCurrentChallengeIndex()
{
	return (int)Lawn::gameMode;  // v3 直下标（存档 v13 起）
}

ChallengeDefinition& Lawn::GetCurrentChallengeDef()
{
	// 定义表行序=原版挑战页序（v1 枚举序），模式值不能当行号用——按模式
	// 直查行内字段（v3 下生存白天=66 曾错取第 66 行=I,Zombie 6 的定义，
	// 关卡名/过场字幕/弹窗头全盘错乱）。
	return GetChallengeDefinitionByMode(Lawn::gameMode);
}

PottedPlant* Lawn::GetPottedPlantByIndex(int thePottedPlantIndex)
{
	TOD_ASSERT(thePottedPlantIndex >= 0 && thePottedPlantIndex < Lawn::playerInfo->mNumPottedPlants);
	return &Lawn::playerInfo->mPottedPlant[thePottedPlantIndex];
}

//0x453A50
bool LawnApp::UpdateApp()
{
	if (Lawn::closeRequest)
	{
		Shutdown();
		return false;
	}

	// GPU 纹理预热泵（流式上传+即弃位图）：12ms 预算对齐菜单/装载屏档
	// ——装载期 yield 退役后主线程全速，旧装载屏 25ms 预算会把帧压到
	// ~30fps（装载屏动画卡顿，2026-10-07 实机定罪）；12ms 帧约 20ms≈50fps，
	// 上传排空由装载线程的等待保证完成后再放行菜单。棋盘期小预算兜底
	//（单张大图上传可超支一拍，游戏帧不可大手笔）
	// 装载期预算 100ms：每帧固定支付一次 staging 提交+GPU 等待（Adreno
	// ~12ms），12ms 预算会被它吃光导致每帧仅 1 张（2400 张=40 秒实测定罪）；
	// 100ms 把同步成本摊到数十张，装载屏帧率下降是可接受代价。
	TodWarmPump(UI::board != nullptr ? 2 : 100);
	// 装载期硬保证（主线程侧）：队列排干后全表清扫，净了才放行装载线程
	//（TodWarmDrained 双条件）。清扫严禁装载线程调用（Vulkan 非线程安全）。
	// 全量定义就绪后核对源图上传，净了才置清扫完成标志。
	if (UI::board == nullptr && mLoadingThreadStarted && !mLoadingThreadCompleted
		&& TodWarmQueueEmpty()) {
		if (TodWarmFinalSweep() == 0) {
			if (ReanimatorUploadAllTexturesToGPU()>=0)
				TodWarmMarkSweepClean();
		}
		}

	//if (mLoadingThreadCompleted)
	//{
	//	LoadingThreadCompleted();
	//}

	return SexyAppBase::UpdateApp();
}

//0x453A70
void LawnApp::CloseRequestAsync()
{
#ifdef _WIN32
	mDeferredMessages.clear();
#endif
	mExitToTop = true;
	Lawn::closeRequest = true;
}

//0x453A90
SeedType LawnApp::GetAwardSeedForLevel(int theLevel)
{
	int aArea = (theLevel - 1) / LEVELS_PER_AREA + 1;
	int aSub = (theLevel - 1) % LEVELS_PER_AREA + 1;
	int aSeedsHasGot = (aArea - 1) * 8 + aSub;  // 一般来说，每大关可以获得 8 种植物，每小关可以获得 1 种植物
	if (aSub >= 10)
	{
		aSeedsHasGot -= 2;  // 到达第 10 小关时，本大关中有 2 小关的奖励不是新植物
	}
	else if (aSub >= 5)
	{
		aSeedsHasGot -= 1;  // 到达第 5 小关时，本大关中有 1 小关的奖励不是新植物
	}
	if (aSeedsHasGot > 40)
	{
		aSeedsHasGot = 40;
	}
	
	return (SeedType)aSeedsHasGot;
}

//0x453AC0
int LawnApp::GetSeedsAvailable()
{
	int aLevel = Lawn::playerInfo->mLevel;
	if (Lawn::HasFinishedAdventure() || aLevel > 50)
	{
		return 49;
	}

	SeedType aSeedTypeMax = GetAwardSeedForLevel(aLevel);
	return std::min(NUM_SEEDS_IN_CHOOSER, aSeedTypeMax);
}

//0x453B20
// GOTY @Patoke: 0x456FE0
bool LawnApp::HasSeedType(SeedType theSeedType)
{
	if (IsTrialStageLocked() && theSeedType >= SeedType::SEED_JALAPENO)
		return false;

	/*  优化
	if (theSeedType >= SeedType::SEED_TWINSUNFLOWER && theSeedType <= SeedType::SEED_IMITATER)
		return Lawn::playerInfo->mPurchases[theSeedType - SeedType::SEED_GATLINGPEA];
	*/

	if (theSeedType == SeedType::SEED_TWINSUNFLOWER)
	{
		return Lawn::playerInfo->mPurchases[(int)StoreItem::STORE_ITEM_PLANT_TWINSUNFLOWER] > 0;
	}
	if (theSeedType == SeedType::SEED_GLOOMSHROOM)
	{
		return Lawn::playerInfo->mPurchases[(int)StoreItem::STORE_ITEM_PLANT_GLOOMSHROOM] > 0;
	}
	if (theSeedType == SeedType::SEED_CATTAIL)
	{
		return Lawn::playerInfo->mPurchases[(int)StoreItem::STORE_ITEM_PLANT_CATTAIL] > 0;
	}
	if (theSeedType == SeedType::SEED_WINTERMELON)
	{
		return Lawn::playerInfo->mPurchases[(int)StoreItem::STORE_ITEM_PLANT_WINTERMELON] > 0;
	}
	if (theSeedType == SeedType::SEED_GOLD_MAGNET)
	{
		return Lawn::playerInfo->mPurchases[(int)StoreItem::STORE_ITEM_PLANT_GOLD_MAGNET] > 0;
	}
	if (theSeedType == SeedType::SEED_SPIKEROCK)
	{
		return Lawn::playerInfo->mPurchases[(int)StoreItem::STORE_ITEM_PLANT_SPIKEROCK] > 0;
	}
	if (theSeedType == SeedType::SEED_COBCANNON)
	{
		return Lawn::playerInfo->mPurchases[(int)StoreItem::STORE_ITEM_PLANT_COBCANNON] > 0;
	}
	if (theSeedType == SeedType::SEED_IMITATER)
	{
		return Lawn::playerInfo->mPurchases[(int)StoreItem::STORE_ITEM_PLANT_IMITATER] > 0;
	}

	return theSeedType < GetSeedsAvailable();
}

bool LawnApp::SeedTypeAvailable(SeedType theSeedType)
{
	// 1073 chooser/store callers special-case Gatling before HasSeedType:
	// an unpurchased upgrade must not fall through to the adventure seed count.
	if (theSeedType == SeedType::SEED_GATLINGPEA)
		return Lawn::playerInfo->mPurchases[StoreItem::STORE_ITEM_PLANT_GATLINGPEA] > 0;
	return HasSeedType(theSeedType);
}

ReanimationID Effects::NewReanimation(float x, float y, BoardDrawPlacement placement, ReanimationType type,
    std::int64_t nowNs)
{
    return Effects::animations->TryAllocReanimation(x, y, placement, type, nowNs);
}

Reanimation* Effects::NewReanimationPtr(float x, float y, BoardDrawPlacement placement, ReanimationType type,
    std::int64_t nowNs)
{
    auto* animation = Effects::ReanimationTryToGet(Effects::NewReanimation(x, y, placement, type, nowNs));
    if (!animation)
        throw std::bad_alloc();
    return animation;
}

//0x453C80
ParticleClusterID Effects::AddTodParticle(float theX, float theY, BoardDrawPlacement thePlacement, ParticleEffect theEffect, std::int64_t nowNs, std::uint32_t theVariant, ParticleOwner owner)
{
	return Effects::particles->AllocParticleCluster(theX, theY, thePlacement, theEffect, nowNs, theVariant, owner);
}

ReanimationID Effects::ReanimationGetID(Reanimation* theReanimation)
{
	return (ReanimationID)Effects::animations->IDOf(theReanimation);
}

TodParticleCluster* Effects::ParticleGet(ParticleClusterID theParticleID)
{
	return Effects::particles->FindCluster(theParticleID);
}

TodParticleCluster* Effects::ParticleTryToGet(ParticleClusterID theParticleID)
{
	return Effects::particles->FindCluster(theParticleID);
}

// GOTY @Patoke: 0x464B0F
Reanimation* Effects::ReanimationGet(ReanimationID theReanimationID)
{
	return Effects::animations->Find((unsigned int)theReanimationID);
}

//0x453CB0
Reanimation* Effects::ReanimationTryToGet(ReanimationID theReanimationID)
{
	return Effects::animations->Find((unsigned int)theReanimationID);
}

void Effects::ReleaseOwnedReanimation(ReanimationID& id)
{
    if (id == REANIMATIONID_NULL)
        return;
    const auto slot = id;
    id = REANIMATIONID_NULL;
    Effects::animations->ReleaseOwned(slot);
}

//0x453CF0
void Effects::RemoveReanimation(ReanimationID theReanimationID)
{
    if (theReanimationID != REANIMATIONID_NULL)
        Effects::animations->Release(theReanimationID);
}

void Effects::RemoveParticle(ParticleClusterID& id)
{
    Effects::particles->ReleaseOwned(id);
}

//0x453D20
bool LawnApp::AdvanceCrazyDaveText()
{
	if (!EntityCrazyDaveHasMessage(CrazyDave::messageIndex + 1))
	{
		return false;
	}

	CrazyDaveTalkIndex(CrazyDave::messageIndex + 1);
	return true;
}

//0x453DC0
SexyString LawnApp::GetCrazyDaveText(int theMessageIndex)
{
	SexyString message = EntityCrazyDaveText(theMessageIndex);
	if (message.find(kUiTextPlaceholderMarker) == SexyString::npos)
		return message;

	auto pos = message.find(UiTextPlaceholderToken(UiTextPlaceholder::PlayerName));
	if (pos != SexyString::npos)
		message.replace(pos, kUiTextControlSize, EntityTranslate(Lawn::playerInfo->mName));

	pos = message.find(UiTextPlaceholderToken(UiTextPlaceholder::Money));
	if (pos != SexyString::npos)
		message.replace(pos, kUiTextControlSize, GetMoneyString(Lawn::playerInfo->mCoins));

	pos = message.find(UiTextPlaceholderToken(UiTextPlaceholder::UpgradeCost));
	if (pos != SexyString::npos)
	{
		const int cost = StoreScreen::GetItemCost(StoreItem::STORE_ITEM_PACKET_UPGRADE);
		message.replace(pos, kUiTextControlSize, GetMoneyString(cost));
	}
	return message;
}

//0x454070
bool LawnApp::CanShowAlmanac()
{
	if (IsIceDemo())
		return false;

	if (Lawn::playerInfo == nullptr)
		return false;

	return Lawn::HasFinishedAdventure() || Lawn::playerInfo->mLevel >= 15;
}

//0x454090
bool LawnApp::CanShowStore()
{
	if (IsIceDemo())
		return false;

	if (Lawn::playerInfo == nullptr)
		return false;

	return Lawn::HasFinishedAdventure() || Lawn::playerInfo->mHasSeenUpsell || Lawn::playerInfo->mLevel >= 25;
}

//0x4540C0
bool LawnApp::CanShowZenGarden()
{
	if (Lawn::playerInfo == nullptr)
		return false;

	if (IsTrialStageLocked())
		return false;

	return Lawn::HasFinishedAdventure() || Lawn::playerInfo->mLevel >= 45;
}

bool Lawn::CanSpawnYetis()
{
	const ZombieDefinition& aZombieDef = GetZombieDefinition(ZombieType::ZOMBIE_YETI);
	return Lawn::HasFinishedAdventure() && (Lawn::playerInfo->mFinishedAdventure >= 2 || Lawn::playerInfo->mLevel >= aZombieDef.mStartingLevel);
}

//0x454120
bool Lawn::HasBeatenChallenge(GameMode theGameMode)
{
	if (Lawn::playerInfo == nullptr)
		return false;

	int aChallengeIndex = (int)theGameMode;  // v3 直下标：槽=枚举值（存档 v13 起）
	TOD_ASSERT(aChallengeIndex >= 0 && aChallengeIndex < 100);
	if (Lawn::IsSurvivalNormal(theGameMode))
	{
		return Lawn::playerInfo->mChallengeRecords[aChallengeIndex] >= SURVIVAL_NORMAL_FLAGS;
	}
	if (Lawn::IsSurvivalHard(theGameMode))
	{
		return Lawn::playerInfo->mChallengeRecords[aChallengeIndex] >= SURVIVAL_HARD_FLAGS;
	}
	if (Lawn::IsSurvivalEndless(theGameMode) || Lawn::IsEndlessScaryPotter(theGameMode) || Lawn::IsEndlessIZombie(theGameMode))
	{
		return false;
	}
	return Lawn::playerInfo->mChallengeRecords[aChallengeIndex] > 0;
}

//0x454170
bool Lawn::HasFinishedAdventure()
{
	return Lawn::playerInfo && Lawn::playerInfo->mFinishedAdventure > 0;
}

//0x454190
bool Lawn::IsFirstTimeAdventureMode()
{
	return Lawn::IsAdventureMode() && !Lawn::HasFinishedAdventure();
}

//0x4541B0
void LawnApp::CrazyDaveEnter()
{
	TOD_ASSERT(CrazyDave::state == CRAZY_DAVE_OFF);
	TOD_ASSERT(!Effects::ReanimationTryToGet(CrazyDave::reanimID));

	Reanimation* aCrazyDaveReanim = Effects::NewReanimationPtr(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(), ReanimationType::REANIM_CRAZY_DAVE, Effects::animations->mVisualTimeNs);
	aCrazyDaveReanim->SetBasePoseFromAnim(ReanimActions::CrazyDave::anim_idle_handing);
	CrazyDave::reanimID = Effects::ReanimationGetID(aCrazyDaveReanim);
	aCrazyDaveReanim->PlayReanim(ReanimActions::CrazyDave::anim_enter, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 24.0f);

	CrazyDave::state = CrazyDaveState::CRAZY_DAVE_ENTERING;
	CrazyDave::messageIndex = -1;
	CrazyDave::messageText.clear();
	CrazyDave::dialogueMetadata = {};
	CrazyDave::blinkCounter.Arm(CrazyDave::timeNs, RandRangeInt(400, 800));

	if (Lawn::gameScene == GameScenes::SCENE_LEVEL_INTRO && Lawn::IsStormyNightLevel())
	{
		aCrazyDaveReanim->mColorOverride = Color(64, 64, 64);
	}
}

//0x4542F0
void LawnApp::CrazyDaveDie()
{
	Reanimation* aCrazyDaveReanim = Effects::ReanimationTryToGet(CrazyDave::reanimID);
	if (aCrazyDaveReanim)
	{
		Effects::RemoveReanimation(CrazyDave::reanimID);
	}

	CrazyDave::state = CrazyDaveState::CRAZY_DAVE_OFF;
	CrazyDave::reanimID = ReanimationID::REANIMATIONID_NULL;
	CrazyDave::blinkReanimID = ReanimationID::REANIMATIONID_NULL;
	CrazyDave::messageIndex = -1;
	CrazyDave::messageText.clear();
	CrazyDave::dialogueMetadata = {};
	CrazyDaveStopSound();
}

//0x454350
void LawnApp::CrazyDaveLeave()
{
	Reanimation* aCrazyDaveReanim = Effects::ReanimationTryToGet(CrazyDave::reanimID);
	if (aCrazyDaveReanim)
	{
		if (CrazyDave::state == CrazyDaveState::CRAZY_DAVE_HANDING_TALKING || CrazyDave::state == CrazyDaveState::CRAZY_DAVE_HANDING_IDLING)
		{
			CrazyDaveDoneHanding();
		}

		aCrazyDaveReanim->PlayReanim(ReanimActions::CrazyDave::anim_leave, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 24.0f);
		aCrazyDaveReanim->SetVariantOptionAt(ReanimTracks::CrazyDave::Dave_mouths, 0);

		CrazyDave::state = CrazyDaveState::CRAZY_DAVE_LEAVING;
		CrazyDave::messageIndex = -1;
		CrazyDave::messageText.clear();
		CrazyDave::dialogueMetadata = {};

		CrazyDaveStopSound();
	}
}

//0x454430
void LawnApp::CrazyDaveTalkIndex(int theMessageIndex)
{
	CrazyDave::messageIndex = theMessageIndex;
	CrazyDaveTalkMessage(GetCrazyDaveText(theMessageIndex), GetDaveDialogueMetadata(theMessageIndex));
}

//0x4544A0
void LawnApp::CrazyDaveDoneHanding()
{
	Reanimation* aCrazyDaveReanim = Effects::ReanimationGet(CrazyDave::reanimID);
	ReanimatorTrackInstance* aHandTrackInstance = &aCrazyDaveReanim->Tracks()[ReanimTracks::CrazyDave::Dave_handinghand];
	AttachmentDie(aHandTrackInstance->mAttachmentID);
}

//0x454520
void LawnApp::CrazyDaveStopSound()
{
	Lawn::soundSystem->StopFoley(FoleyType::FOLEY_CRAZY_DAVE_SHORT);
	Lawn::soundSystem->StopFoley(FoleyType::FOLEY_CRAZY_DAVE_LONG);
	Lawn::soundSystem->StopFoley(FoleyType::FOLEY_CRAZY_DAVE_EXTRA_LONG);
	Lawn::soundSystem->StopFoley(FoleyType::FOLEY_CRAZY_DAVE_CRAZY);
}

//0x454570
void LawnApp::CrazyDaveTalkMessage(const SexyString& theMessage)
{
	CrazyDaveTalkMessage(theMessage, DaveDialogueMetadata{});
}

void LawnApp::CrazyDaveTalkMessage(SexyString theMessage, const DaveDialogueMetadata& theMetadata)
{
	Reanimation* aCrazyDaveReanim = Effects::ReanimationGet(CrazyDave::reanimID);
	CrazyDave::dialogueMetadata = theMetadata;

	const bool doHanding = theMetadata.talkAction == DaveTalkAction::Handing;
	if ((CrazyDave::state == CrazyDaveState::CRAZY_DAVE_HANDING_TALKING || CrazyDave::state == CrazyDaveState::CRAZY_DAVE_HANDING_IDLING) && !doHanding)
	{
		CrazyDaveDoneHanding();
	}

	const bool doSound = theMetadata.soundChoice != DaveSoundChoice::None;
	if (doSound)
	{
		CrazyDaveStopSound();
	}

	aCrazyDaveReanim->SetVariantOptionAt(ReanimTracks::CrazyDave::Dave_mouths, 0);

	if (CrazyDave::state != CrazyDaveState::CRAZY_DAVE_TALKING || doSound)
	{
		if (doHanding)
		{
			aCrazyDaveReanim->PlayReanim(ReanimActions::CrazyDave::anim_talk_handing, ReanimLoopType::REANIM_LOOP, 500ms, 12.0f);

			if (doSound)
			{
				if (theMetadata.soundChoice == DaveSoundChoice::Short)
				{
					Lawn::PlayFoley(FoleyType::FOLEY_CRAZY_DAVE_SHORT);
				}
				else if (theMetadata.soundChoice == DaveSoundChoice::Scream)
				{
					Lawn::PlayFoley(FoleyType::FOLEY_CRAZY_DAVE_SCREAM);
				}
				else
				{
					Lawn::PlayFoley(FoleyType::FOLEY_CRAZY_DAVE_LONG);
				}
			}
			
			CrazyDave::state = CrazyDaveState::CRAZY_DAVE_HANDING_TALKING;
		}
		else if (theMetadata.talkAction == DaveTalkAction::Shake)
		{
			aCrazyDaveReanim->PlayReanim(ReanimActions::CrazyDave::anim_crazy, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 500ms, 12.0f);

			if (doSound)
			{
				Lawn::PlayFoley(FoleyType::FOLEY_CRAZY_DAVE_CRAZY);
			}

			CrazyDave::state = CrazyDaveState::CRAZY_DAVE_TALKING;
		}
		else if (theMetadata.talkAction == DaveTalkAction::Scream)
		{
			aCrazyDaveReanim->PlayReanim(ReanimActions::CrazyDave::anim_smalltalk, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 500ms, 12.0f);

			if (doSound)
			{
				Lawn::PlayFoley(FoleyType::FOLEY_CRAZY_DAVE_SCREAM);
			}

			CrazyDave::state = CrazyDaveState::CRAZY_DAVE_TALKING;
		}
		else if (theMetadata.talkAction == DaveTalkAction::Scream2)
		{
			aCrazyDaveReanim->PlayReanim(ReanimActions::CrazyDave::anim_mediumtalk, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 500ms, 12.0f);

			if (doSound)
			{
				Lawn::PlayFoley(FoleyType::FOLEY_CRAZY_DAVE_SCREAM_2);
			}

			CrazyDave::state = CrazyDaveState::CRAZY_DAVE_TALKING;
		}
		else if (theMetadata.showItem == DaveShowItem::Wallnut)
		{
			aCrazyDaveReanim->PlayReanim(ReanimActions::CrazyDave::anim_talk_handing, ReanimLoopType::REANIM_LOOP, 500ms, 12.0f);

			Reanimation* aWallnutReanim = Effects::NewReanimationPtr(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(), ReanimationType::REANIM_WALLNUT, Effects::animations->mVisualTimeNs);
			aWallnutReanim->PlayReanim(ReanimActions::Wallnut::anim_idle, ReanimLoopType::REANIM_LOOP, 0ms, 12.0f);

			AttachEffect* aAttachEffect = aCrazyDaveReanim->AttachReanimToTrackIndex(ReanimTracks::CrazyDave::Dave_handinghand, aWallnutReanim, 100.0f, 393.0f);
			if (aAttachEffect)
			{
				aAttachEffect->mOffset.m00 = 1.2f;
				aAttachEffect->mOffset.m11 = 1.2f;
			}

			if (aCrazyDaveReanim->UpdateAt(Effects::animations->mVisualTimeNs, Sexy::gUpdateIntervalNs))
			{
				CrazyDaveDie();
				return;
			}

			if (doSound)
			{
				Lawn::PlayFoley(FoleyType::FOLEY_CRAZY_DAVE_SCREAM_2);
			}

			CrazyDave::state = CrazyDaveState::CRAZY_DAVE_HANDING_TALKING;
		}
		else if (theMetadata.showItem == DaveShowItem::Hammer)
		{
			aCrazyDaveReanim->PlayReanim(ReanimActions::CrazyDave::anim_talk_handing, ReanimLoopType::REANIM_LOOP, 500ms, 12.0f);

			Reanimation* aHammerReanim = Effects::NewReanimationPtr(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(), ReanimationType::REANIM_HAMMER, Effects::animations->mVisualTimeNs);
			aHammerReanim->PlayReanim(ReanimActions::Hammer::anim_whack_zombie, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 24.0f);
			aHammerReanim->Seek(1000);

			AttachEffect* aAttachEffect = aCrazyDaveReanim->AttachReanimToTrackIndex(ReanimTracks::CrazyDave::Dave_handinghand, aHammerReanim, 62.0f, 445.0f);
			if (aAttachEffect)
			{
				aAttachEffect->mOffset.m00 = 1.5f;
				aAttachEffect->mOffset.m11 = 1.5f;
			}

			if (aCrazyDaveReanim->UpdateAt(Effects::animations->mVisualTimeNs, Sexy::gUpdateIntervalNs))
			{
				CrazyDaveDie();
				return;
			}

			if (doSound)
			{
				Lawn::PlayFoley(FoleyType::FOLEY_CRAZY_DAVE_LONG);
			}

			CrazyDave::state = CrazyDaveState::CRAZY_DAVE_HANDING_TALKING;
		}
		else if (theMetadata.showItem == DaveShowItem::Fertilizer)
		{
			aCrazyDaveReanim->PlayReanim(ReanimActions::CrazyDave::anim_talk_handing, ReanimLoopType::REANIM_LOOP, 500ms, 12.0f);

			Reanimation* aFertilizerReanim = Effects::NewReanimationPtr(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(), ReanimationType::REANIM_ZENGARDEN_FERTILIZER, Effects::animations->mVisualTimeNs);
			aFertilizerReanim->PlayReanim(ReanimActions::ZenGarden_fertilizer::bag, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 24.0f);
			aFertilizerReanim->ApplyRate(0.0f);

			aCrazyDaveReanim->AttachReanimToTrackIndex(ReanimTracks::CrazyDave::Dave_handinghand, aFertilizerReanim, 102.0f, 412.0f);
			if (aCrazyDaveReanim->UpdateAt(Effects::animations->mVisualTimeNs, Sexy::gUpdateIntervalNs))
			{
				CrazyDaveDie();
				return;
			}

			if (doSound)
			{
				Lawn::PlayFoley(FoleyType::FOLEY_CRAZY_DAVE_LONG);
			}

			CrazyDave::state = CrazyDaveState::CRAZY_DAVE_HANDING_TALKING;
		}
		else if (theMetadata.showItem == DaveShowItem::TreeFood)
		{
			aCrazyDaveReanim->PlayReanim(ReanimActions::CrazyDave::anim_talk_handing, ReanimLoopType::REANIM_LOOP, 500ms, 12.0f);

			Reanimation* aTreeFoodReanim = Effects::NewReanimationPtr(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(), ReanimationType::REANIM_TREEOFWISDOM_TREEFOOD, Effects::animations->mVisualTimeNs);
			aTreeFoodReanim->PlayReanim(ReanimActions::TreeFood::bag, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 24.0f);
			aTreeFoodReanim->ApplyRate(0.0f);

			aCrazyDaveReanim->AttachReanimToTrackIndex(ReanimTracks::CrazyDave::Dave_handinghand, aTreeFoodReanim, 102.0f, 412.0f);
			if (aCrazyDaveReanim->UpdateAt(Effects::animations->mVisualTimeNs, Sexy::gUpdateIntervalNs))
			{
				CrazyDaveDie();
				return;
			}

			if (doSound)
			{
				Lawn::PlayFoley(FoleyType::FOLEY_CRAZY_DAVE_LONG);
			}

			CrazyDave::state = CrazyDaveState::CRAZY_DAVE_HANDING_TALKING;
		}
		else if (theMetadata.showItem == DaveShowItem::Moneybag)
		{
			aCrazyDaveReanim->PlayReanim(ReanimActions::CrazyDave::anim_talk_handing, ReanimLoopType::REANIM_LOOP, 500ms, 12.0f);

			Reanimation* aMoneyBagReanim = Effects::NewReanimationPtr(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(), ReanimationType::REANIM_ZENGARDEN_FERTILIZER, Effects::animations->mVisualTimeNs);
			aMoneyBagReanim->PlayReanim(ReanimActions::ZenGarden_fertilizer::bag, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 24.0f);
			aMoneyBagReanim->ApplyRate(0.0f);
			aMoneyBagReanim->SetVariantOption(ReanimTrackId::bag, ReanimOptions::ZenGarden_fertilizer::bag::MONEYBAG);

			aCrazyDaveReanim->AttachReanimToTrackIndex(ReanimTracks::CrazyDave::Dave_handinghand, aMoneyBagReanim, 90.0f, 405.0f);
			if (aCrazyDaveReanim->UpdateAt(Effects::animations->mVisualTimeNs, Sexy::gUpdateIntervalNs))
			{
				CrazyDaveDie();
				return;
			}
			/*
			v16 = Reanimation::GetTrackInstanceByName(v3, "Dave_handinghand");
			theAnimRate = 405.0;
			v17 = 90.0;
			*/
			if (doSound)
			{
				Lawn::PlayFoley(FoleyType::FOLEY_CRAZY_DAVE_LONG);
			}

			CrazyDave::state = CrazyDaveState::CRAZY_DAVE_HANDING_TALKING;
		}
		else
		{
			const auto aWordsCount = UiTextVisibleLength(theMessage);
			if (aWordsCount < 23)
			{
				aCrazyDaveReanim->PlayReanim(ReanimActions::CrazyDave::anim_smalltalk, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 500ms, 12.0f);

				if (doSound)
				{
					Lawn::PlayFoley(FoleyType::FOLEY_CRAZY_DAVE_SHORT);
				}

				CrazyDave::state = CrazyDaveState::CRAZY_DAVE_TALKING;
			}
			else if (aWordsCount < 52)
			{
				aCrazyDaveReanim->PlayReanim(ReanimActions::CrazyDave::anim_mediumtalk, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 500ms, 12.0f);

				if (doSound)
				{
					Lawn::PlayFoley(FoleyType::FOLEY_CRAZY_DAVE_LONG);
				}

				CrazyDave::state = CrazyDaveState::CRAZY_DAVE_TALKING;
			}
			else
			{
				aCrazyDaveReanim->PlayReanim(ReanimActions::CrazyDave::anim_blahblah, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 500ms, 12.0f);

				if (doSound)
				{
					Lawn::PlayFoley(FoleyType::FOLEY_CRAZY_DAVE_EXTRA_LONG);
				}

				CrazyDave::state = CrazyDaveState::CRAZY_DAVE_TALKING;
			}
		}
	}

	CrazyDave::messageText = std::move(theMessage);
}

//0x454ED0
void LawnApp::CrazyDaveStopTalking()
{
	bool aDoneHanding = true;
	if (aDoneHanding && CrazyDave::state == CrazyDaveState::CRAZY_DAVE_HANDING_TALKING)
	{
		CrazyDaveDoneHanding();
	}

	Reanimation* aCrazyDaveReanim = Effects::ReanimationGet(CrazyDave::reanimID);
	aCrazyDaveReanim->SetVariantOptionAt(ReanimTracks::CrazyDave::Dave_mouths, 0);
	if (CrazyDave::state == CrazyDaveState::CRAZY_DAVE_HANDING_TALKING && !aDoneHanding)
	{
		aCrazyDaveReanim->PlayReanim(ReanimActions::CrazyDave::anim_idle_handing, ReanimLoopType::REANIM_LOOP, 200ms, 12.0f);
		CrazyDave::state = CrazyDaveState::CRAZY_DAVE_HANDING_IDLING;
	}
	else if (CrazyDave::state == CrazyDaveState::CRAZY_DAVE_TALKING || CrazyDave::state == CrazyDaveState::CRAZY_DAVE_HANDING_TALKING)
	{
		aCrazyDaveReanim->PlayReanim(ReanimActions::CrazyDave::anim_idle, ReanimLoopType::REANIM_LOOP, 200ms, 12.0f);
		CrazyDave::state = CrazyDaveState::CRAZY_DAVE_IDLING;
	}

	CrazyDave::messageIndex = -1;
	CrazyDave::messageText.clear();
	CrazyDave::dialogueMetadata = {};
	CrazyDaveStopSound();
}

//0x455040
void LawnApp::UpdateCrazyDave()
{
	Reanimation* aCrazyDaveReanim = Effects::ReanimationTryToGet(CrazyDave::reanimID);
	if (aCrazyDaveReanim == nullptr)
		return;

	if (CrazyDave::state == CrazyDaveState::CRAZY_DAVE_ENTERING || CrazyDave::state == CrazyDaveState::CRAZY_DAVE_TALKING)
	{
		if (aCrazyDaveReanim->mLoopCount > 0)
		{
			aCrazyDaveReanim->PlayReanim(ReanimActions::CrazyDave::anim_idle, ReanimLoopType::REANIM_LOOP, 200ms, 12.0f);
			CrazyDave::state = CrazyDaveState::CRAZY_DAVE_IDLING;
		}
	}
	else if (CrazyDave::state == CrazyDaveState::CRAZY_DAVE_HANDING_TALKING)
	{
		if (aCrazyDaveReanim->mLoopCount > 0)
		{
			aCrazyDaveReanim->PlayReanim(ReanimActions::CrazyDave::anim_idle_handing, ReanimLoopType::REANIM_LOOP, 200ms, 12.0f);
			CrazyDave::state = CrazyDaveState::CRAZY_DAVE_HANDING_IDLING;
		}
	}
	else if (CrazyDave::state == CrazyDaveState::CRAZY_DAVE_LEAVING && aCrazyDaveReanim->mLoopCount > 0)
	{
		CrazyDaveDie();
	}

	if (CrazyDave::state == CrazyDaveState::CRAZY_DAVE_IDLING || CrazyDave::state == CrazyDaveState::CRAZY_DAVE_HANDING_IDLING)
	{
		if (CrazyDave::dialogueMetadata.mouth == DaveMouth::BigSmile)
		{
			aCrazyDaveReanim->SetVariantOptionAt(ReanimTracks::CrazyDave::Dave_mouths, ReanimOptions::CrazyDave::Dave_mouths::CRAZYDAVE_MOUTH1);
		}
		else if (CrazyDave::dialogueMetadata.mouth == DaveMouth::SmallSmile)
		{
			aCrazyDaveReanim->SetVariantOptionAt(ReanimTracks::CrazyDave::Dave_mouths, ReanimOptions::CrazyDave::Dave_mouths::CRAZYDAVE_MOUTH5);
		}
		else if (CrazyDave::dialogueMetadata.mouth == DaveMouth::BigOh)
		{
			aCrazyDaveReanim->SetVariantOptionAt(ReanimTracks::CrazyDave::Dave_mouths, ReanimOptions::CrazyDave::Dave_mouths::CRAZYDAVE_MOUTH4);
		}
		else if (CrazyDave::dialogueMetadata.mouth == DaveMouth::SmallOh)
		{
			aCrazyDaveReanim->SetVariantOptionAt(ReanimTracks::CrazyDave::Dave_mouths, ReanimOptions::CrazyDave::Dave_mouths::CRAZYDAVE_MOUTH6);
		}
	}

	if (CrazyDave::state == CrazyDaveState::CRAZY_DAVE_IDLING || CrazyDave::state == CrazyDaveState::CRAZY_DAVE_TALKING ||
		CrazyDave::state == CrazyDaveState::CRAZY_DAVE_HANDING_TALKING || CrazyDave::state == CrazyDaveState::CRAZY_DAVE_HANDING_IDLING)
	{
		CrazyDave::timeNs = Sexy::Deadline::Add(CrazyDave::timeNs, Sexy::gUpdateIntervalNs);
		if (CrazyDave::blinkCounter.Due(CrazyDave::timeNs))
		{
			CrazyDave::blinkCounter.Arm(CrazyDave::timeNs, RandRangeInt(400, 800));
			Reanimation* aBlinkReanim = Effects::NewReanimationPtr(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(), ReanimationType::REANIM_CRAZY_DAVE, Effects::animations->mVisualTimeNs);
			aBlinkReanim->SetFramesForLayer(ReanimActions::CrazyDave::anim_blink);
			aBlinkReanim->ChangeLoopType(ReanimLoopType::REANIM_PLAY_ONCE_FULL_LAST_FRAME_AND_HOLD);
			aBlinkReanim->ApplyRate(15.0f);
			if (!aBlinkReanim->AttachToAnotherReanimation(aCrazyDaveReanim, ReanimTrackId::Dave_head))
				return;
			aBlinkReanim->mColorOverride = aCrazyDaveReanim->mColorOverride;
			aCrazyDaveReanim->ApplyLook(ReanimLook::DaveBlink);
			CrazyDave::blinkReanimID = Effects::ReanimationGetID(aBlinkReanim);
		}
	}

	Reanimation* aBlinkReanim = Effects::ReanimationTryToGet(CrazyDave::blinkReanimID);
	if (aBlinkReanim && aBlinkReanim->mLoopCount > 0)
	{
		aCrazyDaveReanim->ApplyLook(ReanimLook::DaveEyes);
		Effects::RemoveReanimation(CrazyDave::blinkReanimID);
		CrazyDave::blinkReanimID = ReanimationID::REANIMATIONID_NULL;
	}

	if (aCrazyDaveReanim->UpdateAt(Effects::animations->mVisualTimeNs, Sexy::gUpdateIntervalNs))
	{
		CrazyDaveDie();
		return;
	}
}

//0x4552F0
void LawnApp::DrawCrazyDave(Graphics* g)
{
	Reanimation* aCrazyDaveReanim = Effects::ReanimationTryToGet(CrazyDave::reanimID);
	if (aCrazyDaveReanim == nullptr)
		return;

	if (CrazyDave::messageText.size())
	{
		auto bubble = ReanimSprites::SpeechBubble2;
		int aPosX = 285;
		int aPosY = 20;
		if (GetDialog(Dialogs::DIALOG_STORE))
		{
			bubble = ReanimSprites::SpeechBubble;
			aPosX -= 180;
			aPosY -= 78;
		}
		bubble.Draw(g, aPosX, aPosY);

		const SexyString& aBubbleText = CrazyDave::messageText;
		Rect aRect(aPosX + 25, aPosY + 6, 233, 144);
		if ((CrazyDave::dialogueMetadata.flags & DaveDialogueShake) != 0)
		{
			aRect.mX += rand() % 2;
			aRect.mY += rand() % 2;
		}

		const bool clickToContinue = !CrazyDave::dialogueMetadata.noClick;

		TodDrawStringWrapped(g, aBubbleText, aRect, FONT_BRIANNETOD16, Color::Black, DrawStringJustification::DS_ALIGN_CENTER_VERTICAL_MIDDLE);
		if (clickToContinue)
		{
			TodDrawString(g, ("click to continue"), aPosX + 139, aPosY + 140, FONT_PICO129, Color::Black, DrawStringJustification::DS_ALIGN_CENTER);
		}
	}

	aCrazyDaveReanim->Draw(g);
}

//0x455670
int LawnApp::GetNumPreloadingTasks()
{
	int aTaskCount = 10;
	if (Lawn::playerInfo)
	{
		for (SeedType i = SeedType::SEED_PEASHOOTER; i < SeedType::NUM_SEED_TYPES; i = (SeedType)((int)i + 1))
		{
			if (SeedTypeAvailable(i) || Lawn::HasFinishedAdventure())
			{
				aTaskCount++;
			}
		}

		for (ZombieType i = ZombieType::ZOMBIE_NORMAL; i < ZombieType::NUM_ZOMBIE_TYPES;i = (ZombieType)((int)i + 1))
		{
			if (Lawn::HasFinishedAdventure() || Lawn::playerInfo->mLevel >= GetZombieDefinition(i).mStartingLevel)
			{
				if (i != ZombieType::ZOMBIE_BOSS &&
					i != ZombieType::ZOMBIE_CATAPULT &&
					i != ZombieType::ZOMBIE_GARGANTUAR &&
					i != ZombieType::ZOMBIE_DIGGER &&
					i != ZombieType::ZOMBIE_ZAMBONI)
				{
					aTaskCount++;
				}
			}
		}
	}
	return aTaskCount * 68;
}

//0x455720
void LawnApp::PreloadForUser()
{
	int aNumTasks = mCompletedLoadingThreadTasks + GetNumPreloadingTasks();
	if (UI::titleScreen && UI::titleScreen->mQuickLoadKey != KeyCode::KEYCODE_UNKNOWN)
	{
		mCompletedLoadingThreadTasks = aNumTasks;
		return;
	}

	ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_PUFF, true);
	ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_LAWN_MOWERED_ZOMBIE, true);
	ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_READYSETPLANT, true);
	mCompletedLoadingThreadTasks += 68;
	ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_FINAL_WAVE, true);
	ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_SUN, true);
	ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_TEXT_FADE_ON, true);
	mCompletedLoadingThreadTasks += 68;
	ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_ZOMBIE, true);
	mCompletedLoadingThreadTasks += 68;
	ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_ZOMBIE_NEWSPAPER, true);
	mCompletedLoadingThreadTasks += 68;
	ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_SELECTOR_SCREEN, true);
	mCompletedLoadingThreadTasks += 340;
	ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_ZOMBIE_HAND, true);
	mCompletedLoadingThreadTasks += 68;

	if (Lawn::playerInfo)
	{
		for (SeedType i = SeedType::SEED_PEASHOOTER; i < SeedType::NUM_SEED_TYPES; i = (SeedType)((int)i + 1))
		{
			if (SeedTypeAvailable(i) || Lawn::HasFinishedAdventure())
			{
				Plant::PreloadPlantResources(i);
				mCompletedLoadingThreadTasks += 68;

				if (UI::titleScreen && UI::titleScreen->mQuickLoadKey != KeyCode::KEYCODE_UNKNOWN)
				{
					mCompletedLoadingThreadTasks = aNumTasks;
					return;
				}

				if (mShutdown || Lawn::closeRequest)
				{
					return;
				}
			}
		}

		for (ZombieType i = ZombieType::ZOMBIE_NORMAL; i < ZombieType::NUM_ZOMBIE_TYPES;i = (ZombieType)((int)i + 1))
		{
			if (!Lawn::HasFinishedAdventure() && Lawn::playerInfo->mLevel < GetZombieDefinition(i).mStartingLevel)
			{
				continue;
			}
			if (i == ZombieType::ZOMBIE_BOSS || i == ZombieType::ZOMBIE_CATAPULT || i == ZombieType::ZOMBIE_GARGANTUAR ||
				i == ZombieType::ZOMBIE_DIGGER || i == ZombieType::ZOMBIE_ZAMBONI)
			{
				continue;
			}

			Zombie::PreloadZombieResources(i);
			mCompletedLoadingThreadTasks += 68;

			if (UI::titleScreen && UI::titleScreen->mQuickLoadKey != KeyCode::KEYCODE_UNKNOWN)
			{
				mCompletedLoadingThreadTasks = aNumTasks;
				return;
			}

			if (mShutdown || Lawn::closeRequest)
			{
				return;
			}
		}
	}

	if (mCompletedLoadingThreadTasks != aNumTasks)
	{
		throw std::runtime_error(StrFormat("Preload task count mismatch: expected %d, completed %d",
			aNumTasks, mCompletedLoadingThreadTasks.load()));
	}
}

//0x455AA0
SexyString LawnApp::Pluralize(int theCount, const SexyChar* theSingular, const SexyChar* thePlural)
{
	if (theCount == 1)
	{
		return TodReplaceNumberString(theSingular, UiTextPlaceholder::Count, theCount);
	}

	return TodReplaceNumberString(thePlural, UiTextPlaceholder::Count, theCount);
}

//0x455BA0
int LawnApp::GetNumTrophies(ChallengePage thePage)
{
	int aNumTrophies = 0;

	for (int i = 0; i < NUM_CHALLENGE_MODES; i++)
	{
		const ChallengeDefinition& aDef = GetChallengeDefinition(i);
		if (aDef.mPage == thePage && Lawn::HasBeatenChallenge(aDef.mChallengeMode))
		{
			aNumTrophies++;
		}
	}

	return aNumTrophies;
}

//0x455C20
int LawnApp::TrophiesNeedForGoldSunflower()
{
	int remaining = 48;
	for (int i = 0; i < NUM_CHALLENGE_MODES; ++i)
	{
		const auto& def = GetChallengeDefinition(i);
		if ((def.mPage == CHALLENGE_PAGE_SURVIVAL || def.mPage == CHALLENGE_PAGE_CHALLENGE ||
			def.mPage == CHALLENGE_PAGE_PUZZLE) && Lawn::HasBeatenChallenge(def.mChallengeMode))
			--remaining;
	}
	return remaining;
}

//0x455C50
// GOTY @Patoke: 0x459190
bool LawnApp::EarnedGoldTrophy()
{
	return Lawn::HasFinishedAdventure() && TrophiesNeedForGoldSunflower() <= 0;
}

void LawnApp::FinishZenGardenToturial()
{
	Lawn::boardResult = BoardResult::BOARDRESULT_WON;
	KillBoard();
	PreNewGame(GameMode::GAMEMODE_ADVENTURE, false);
}

//0x455C90
bool LawnApp::IsTrialStageLocked()
{
	if (Lawn::debugTrialLocked)
		return true;

	if (Lawn::drm && Lawn::drm->QueryData())
		return false;

	return Lawn::trialType == TrialType::TRIALTYPE_STAGELOCKED;
}

//0x455CC0
void LawnApp::InitHook()
{
#ifdef _DEBUG
	Lawn::drm = nullptr;
#else
	Lawn::drm = new PopDRMComm();
	Lawn::drm->DoIPC();
	if (sexystricmp((""), ("StageLocked")) == 0)
	{
		Lawn::trialType = TrialType::TRIALTYPE_STAGELOCKED;
		Lawn::drm->EnableLocking();
	}
	else
	{
		Lawn::trialType = TrialType::TRIALTYPE_NONE;
	}
#endif
}

//0x455E10
SexyString LawnApp::GetMoneyString(int theAmount)
{
	int aValue = theAmount * 10;
	if (aValue > 999999)
	{
		return StrFormat(("$%d,%03d,%03d"), aValue / 1000000, (aValue - aValue / 1000000 * 1000000) / 1000, aValue - aValue / 1000 * 1000);
	}
	else if (aValue > 9999)
	{
		return StrFormat(("$%d,%03d"), aValue / 1000, aValue - aValue / 1000 * 1000);
	}
	else
	{
		return StrFormat(("$%d"), aValue);
	}
}

//0x456060
bool LawnApp::CanDoPinataMode()
{
	if (Lawn::playerInfo == nullptr)
		return false;

	return Lawn::playerInfo->mChallengeRecords[(int)GameMode::GAMEMODE_TREE_OF_WISDOM] >= 1000;
}

//0x456080
bool LawnApp::CanDoDanceMode()
{
	if (Lawn::playerInfo == nullptr)
		return false;

	return Lawn::playerInfo->mChallengeRecords[(int)GameMode::GAMEMODE_TREE_OF_WISDOM] >= 500;
}

//0x4560A0
bool LawnApp::CanDoDaisyMode()
{
	if (Lawn::playerInfo == nullptr)
		return false;

	return Lawn::playerInfo->mChallengeRecords[(int)GameMode::GAMEMODE_TREE_OF_WISDOM] >= 100;
}

//0x4560C0
void LawnApp::PlaySample(int theSoundNum)
{
    if (Lawn::muteSoundsForCutscene || !mSoundManager)
        return;
    if (auto* sound = AcquireSoundWithFoleyCleanup(*mSoundManager, Lawn::soundSystem, theSoundNum))
        sound->Play(false, true);
}

//0x4560E0
void LawnApp::SwitchScreenMode(bool wantWindowed, bool force)
{
	SexyAppBase::SwitchScreenMode(wantWindowed, force);

	NewOptionsDialog* aNewOptionsDialog = (NewOptionsDialog*)GetDialog(Dialogs::DIALOG_NEWOPTIONS);
	if (aNewOptionsDialog)
	{
		// 同步显示状态，不回调：listener 回调会在切换刚结束时反向触发
		// CheckboxChecked，叠加进尚未稳定的模式状态。
#if defined(__ANDROID__)
        aNewOptionsDialog->mFullscreenCheckbox->SetChecked(false, false);
#else
		aNewOptionsDialog->mFullscreenCheckbox->SetChecked(!mIsWindowed, false);
#endif
	}
}

/* #################################################################################################### */
/*
void LawnApp::BetaSubmit(bool theAskForComments)
{

}

void LawnApp::BetaRecordLevelStats()
{

}

void LawnApp::BetaAddFile(std::vector<std::string>& theUploadFileList, std::string theFileName, std::string theShortName)
{

}

void LawnApp::TraceLoadGroup(ResourceGroupId theGroup, int theGroupTime, int theTotalGroupWeigth, int theTaskWeight)
{

}
*/

/* #################################################################################################### */

void LawnApp::DoHighScoreDialog()
{

}

void LawnApp::FinishModelessDialogs()
{
	// These dialogs retain Board-owned objects while their modal wait pumps
	// messages. End them before KillBoard starts tearing those owners down.
	if (Lawn::zenGarden)
		Lawn::zenGarden->CancelPendingSale();
	KillDialog(Dialogs::DIALOG_CONFIRM_RESTART);
	KillDialog(Dialogs::DIALOG_CONFIRM_BACK_TO_MAIN);
	KillDialog(Dialogs::DIALOG_PURCHASE_PACKET_SLOT);
	KillDialog(Dialogs::DIALOG_PAUSED);
	KillDialog(Dialogs::DIALOG_ALMANAC);
	KillNewOptionsDialog();
}

