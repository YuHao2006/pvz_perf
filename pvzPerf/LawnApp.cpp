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
    ReanimationID reanimID = REANIMATIONID_NULL;
    CrazyDaveState state{};
    std::int64_t timeNs{};
    Sexy::Deadline blinkCounter{};
    ReanimationID blinkReanimID = REANIMATIONID_NULL;
    int messageIndex{};
    SexyString messageText{};
    DaveDialogueMetadata dialogueMetadata{};
}

static int gSlowMoCounter = 0;  //0x6A9EC4

namespace
{
void RefreshGameViewport()
{
	const int width = App::screenBounds.mWidth;
	auto view=Sexy::GameViewport::Fit(width,BOARD_HEIGHT);
	const bool battle = UI::board && UI::board->mBackground >= BACKGROUND_1_DAY &&
		UI::board->mBackground <= BACKGROUND_6_BOSS &&
		(Lawn::gameScene == SCENE_PLAYING || Lawn::gameScene == SCENE_LEVEL_INTRO ||
		 Lawn::gameScene == SCENE_ZOMBIES_WON);
	if (battle && !App::GetDialog(DIALOG_STORE) && !App::GetDialog(DIALOG_ALMANAC))
		view=Sexy::SelectGameViewport(width,BOARD_HEIGHT,App::landscapeUIActive);
	// Preserve the chosen UI expansion. Fit the world behind it to the complete
	// native backdrop, including after loading a save made at another width.
	// Window HUD anchors subtract this Board translation independently.
	if (battle && Lawn::gameScene == SCENE_PLAYING && UI::board->mShakeCounter.Due(UI::board->mBoardUiTimeNs))
	{
		const auto world=view.WithinWorld(-BOARD_OFFSET,BOARD_IMAGE_WIDTH_OFFSET);
		const int restX=view.left-world.left;
		if (UI::board->mX != restX || UI::board->mY != 0)UI::board->Move(restX,0);
	}
	if (App::screenBounds.mX == view.left &&
		App::widgetManager->mMouseDestRect.mX == view.left &&
		App::widgetManager->mMouseDestRect.mWidth == width)
		return;
	const int delta = view.left - App::widgetManager->mMouseDestRect.mX;
	App::screenBounds.mX = view.left;
	App::widgetManager->mMouseDestRect = App::screenBounds;
	App::widgetManager->mLastMouseX += delta;
	App::widgetManager->MarkAllDirty();
	App::widgetManager->RehupMouse();
}
}

//0x44EAA0
// GOTY @Patoke: 0x451D70
void Lawn::Initialize()
{
    App::Initialize();
    gSlowMo = false;
    gFastMo = false;
    gSlowMoCounter = 0;
    Profiles::playTimeActiveSession = 0;
    Profiles::playTimeInactiveSession = 0;
    Profiles::sawYeti = false;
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
	App::closeRequested = false;
	App::width = BOARD_WIDTH;
	App::height = BOARD_HEIGHT;
	App::fullscreenBits = 32;
	Lawn::dancerClockNs = 0;
	Lawn::randomSeed = std::time(nullptr);
	Lawn::trialType = TrialType::TRIALTYPE_NONE;
	Lawn::debugTrialLocked = false;
	Lawn::muteSoundsForCutscene = false;
	App::musicVolume = 0.85;
	App::sfxVolume = 0.5525;
	App::autoStartLoadingThread = false;
	App::debugKeysEnabled = false;
	App::fullCompanyName = "PopCap Games";
	App::prodName = "PopCap\\PlantsVsZombies";
    App::productVersion = "6.0.2";
	std::string aTitleName = "pvz_perf";
#ifdef _DEBUG
	aTitleName += " BETA ";
	aTitleName += App::productVersion;
#endif
	App::title = StringToSexyStringFast(aTitleName);
	App::customCursorsEnabled = false;
	Lawn::playerInfo = nullptr;
	Profiles::lastLevelStats = {};
	UI::firstTimeGameSelector = true;
	Lawn::gameMode = GameMode::GAMEMODE_ADVENTURE;
	Lawn::boardResult = BOARDRESULT_NONE;
	Lawn::easyPlantingCheat = false;
	App::completedLoadingThreadTasks = 0;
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
void Lawn::Release()
{
	if (!App::sessionOpen)
		return;

	SurvivalCheckpoint::Finish();
	// Join the loader before releasing its screens, pools and images.
	if (App::loadingThreadStarted && !App::loadingThreadCompleted)
	{
		App::loadingFailed = true;
		App::closeRequested = true;
	}
	App::WaitForLoadingThread();
	if (App::initialized && !App::shuttingDown)
		Lawn::Shutdown();
	if (UI::board)
	{
		Profiles::WriteCurrentUserConfig();
		Lawn::boardResult = BoardResult::BOARDRESULT_QUIT_APP;
		UI::board->TryToSaveGame();
		BoardState::Release(BoardState::ReleaseMode::Shutdown);
	}

	if (UI::titleScreen)
	{
		App::widgetManager->RemoveWidget(UI::titleScreen);
		delete std::exchange(UI::titleScreen, nullptr);
	}

	// Shutdown can run inside a modal callback. Once the loop has unwound,
	// detach the remaining screens and let them return their animation and
	// particle slots before releasing the pools and their definitions.
	UI::KillGameSelector();
	UI::KillChallengeScreen();
	UI::KillSeedChooserScreen();
	UI::KillAwardScreen();
	UI::KillCreditScreen();
	App::ProcessSafeDeleteList();

	if (App::initialized)
	{
		delete std::exchange(Lawn::poolEffect, nullptr);
		delete std::exchange(Lawn::zenGarden, nullptr);
		Effects::sessionStorage.reset();
		delete std::exchange(Lawn::reanimatorCache, nullptr);

		TodParticleFreeDefinitions();
		ReanimatorFreeDefinitions();
		ProjectileFreeResources();
		FreeSceneAtlases();
		DefinitionFreeAtlasImages();
		delete std::exchange(Lawn::drm, nullptr);
	}

	delete std::exchange(Lawn::soundSystem, nullptr);
	delete std::exchange(Lawn::music, nullptr);

	delete std::exchange(Cheats::konamiCheck, nullptr);
	delete std::exchange(Cheats::mustacheCheck, nullptr);
	delete std::exchange(Cheats::moustacheCheck, nullptr);
	delete std::exchange(Cheats::superMowerCheck, nullptr);
	delete std::exchange(Cheats::superMowerCheck2, nullptr);
	delete std::exchange(Cheats::futureCheck, nullptr);
	delete std::exchange(Cheats::pinataCheck, nullptr);
	delete std::exchange(Cheats::danceCheck, nullptr);
	delete std::exchange(Cheats::daisyCheck, nullptr);
	delete std::exchange(Cheats::sukhbirCheck, nullptr);

	Lawn::playerInfo = nullptr;
	delete std::exchange(Profiles::manager, nullptr);

	TodWarmDispose();
	if (App::resourceManager)
		App::resourceManager->DeleteResources();
	App::Release();
}

//0x44F200
void Lawn::Shutdown()
{
	if (App::loadingThreadStarted && !App::loadingThreadCompleted)
	{
		App::closeRequested = true;
		App::loadingFailed = true;
		return;
	}

	// Completion publishes resources; joining also waits for thread-exit cleanup.
	App::WaitForLoadingThread();
	if (!App::shuttingDown)
	{
		for (int i = 0; i < Dialogs::NUM_DIALOGS; i++)
		{
			UI::KillDialog(i);
		}

		if (UI::board)
		{
			Lawn::boardResult = BoardResult::BOARDRESULT_QUIT_APP;
			UI::board->TryToSaveGame(Board::SaveReason::LeaveBoard);
			Lawn::KillBoard();
			// Normal shutdown calls Profiles::WriteToRegistry(), which also saves the player.
			if (!App::readFromRegistry || CurrentNativeThreadIdentity() != App::primaryThreadId ||
				App::recordingDemoBuffer || App::playingDemoBuffer)
				Profiles::WriteCurrentUserConfig();
		}

		App::ProcessSafeDeleteList();
		App::Shutdown();
	}
}

//0x44F380
// GOTY @Patoke : 0x452640
void Lawn::KillBoard()
{
	SurvivalCheckpoint::Finish();
	if (UI::board)
	{
		++UI::boardRevision;
	}
	UI::FinishModelessDialogs();
	UI::KillSeedChooserScreen();
	if (UI::board)
	{
/*
#ifdef _DEBUG
		BetaRecordLevelStats();
#endif
*/
		BoardState::Release(BoardState::ReleaseMode::Switch);
	}

	RefreshGameViewport();
	App::SetCursor(CURSOR_POINTER);
}

//0x44F410
bool Lawn::CanPauseNow()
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

	return App::GetDialogCount() <= 0;  // 不存在对话
}

//0x44F460
void UI::LostFocus()
{
	if (!Cheats::todCheatKeys && Lawn::CanPauseNow())
	{
		UI::DoPauseDialog();
	}
}

//0x44F480
void Profiles::WriteToRegistry()
{
	if (Lawn::playerInfo)
	{
		App::RegistryWriteString("CurUser", SexyStringToStringFast(Lawn::playerInfo->mName));
		Lawn::playerInfo->SaveDetails();
	}

	App::WriteToRegistry();
}

//0x44F530
void Profiles::ReadFromRegistry()
{
	App::ReadFromRegistry();
	// Always start windowed. Fullscreen is an explicit in-game choice.
	App::isWindowed = true;
	App::forceFullscreen = false;
}

//0x44F540
// GOTY @Patoke: 0x452800
bool Profiles::WriteCurrentUserConfig()
{
	return !Lawn::playerInfo || Lawn::playerInfo->SaveDetails();
}

//0x44F560
// GOTY @Patoke: 0x452820
void Lawn::PreNewGame(GameMode theGameMode, bool theLookForSavedGame)
{
	Lawn::gameMode = theGameMode;
	if (theLookForSavedGame && Lawn::TryLoadGame())
		return;

	std::string aFileName = GetSavedGameName(Lawn::gameMode, Lawn::playerInfo->mId);
	// Keep an unreadable interruption file intact for diagnosis and manual
	// recovery.  The old path erased a valid 1073 file immediately after any
	// x64 layout mismatch, making a failed compatibility test destructive.
	if (!theLookForSavedGame)
	{
		SurvivalCheckpoint::Finish();
		App::EraseFile(aFileName);
	}
	Lawn::NewGame();
}

//0x44F5F0
// GOTY @Patoke: 0x4528B0
void Lawn::MakeNewBoard()
{
	Lawn::KillBoard();
	BoardState::Initialize();
	UI::board->Resize(0, 0, App::width, App::height);
	App::widgetManager->AddWidget(UI::board);
	App::widgetManager->BringToBack(UI::board);
	App::widgetManager->SetFocus(UI::board);
}

//0x44F6B0
// GOTY @Patoke: 0x452970
void Lawn::StartPlaying()
{
	UI::KillSeedChooserScreen();
	UI::board->StartLevel();
	// 关卡放行门（2026-10-09 用户规格"加载界面卡住不放行，首绘路径不得
	// 存在"）：进游玩前把预热队列排干+全表清扫到位——此后的任何绘制不
	// 允许触发新物化。
	TodWarmDrainAll();
	Lawn::gameScene = GameScenes::SCENE_PLAYING;
}

//0x44F700
bool Lawn::SaveFileExists()
{
	std::string aFileName = GetSavedGameName(GameMode::GAMEMODE_ADVENTURE, Lawn::playerInfo->mId);
	return App::FileExists(aFileName);
}

//0x44F7A0
// GOTY @Patoke: 0x452A50
bool Lawn::TryLoadGame()
{
	SurvivalCheckpoint::Finish();
	std::string aSaveName = GetSavedGameName(Lawn::gameMode, Lawn::playerInfo->mId);
    if (PendingSaves::Unavailable(aSaveName))
        throw SaveGameLoadRejected("Cannot recover the saved game: " + aSaveName);
	Lawn::music->StopAllMusic();

	// Recorded streams expect the existence check, Board creation and read in that order.
	const bool demo = App::recordingDemoBuffer || App::playingDemoBuffer;
	Buffer data;
	if (demo ? App::FileExists(aSaveName) : App::ReadBufferFromFile(aSaveName, &data))
	{
		Lawn::MakeNewBoard();
		bool aLoaded = false;
		try
		{
			aLoaded = demo ? UI::board->LoadGame(aSaveName)
			               : UI::board->LoadGame(aSaveName, std::move(data));
		}
		catch (const SaveGameUpgradeRequired&)
		{
			// Only discard a recognized incompatible level snapshot at its managed path.
			Lawn::KillBoard();
			if (!App::EraseFile(aSaveName) && App::FileExists(aSaveName))
				throw SaveGameLoadRejected("Cannot remove obsolete level save: " + aSaveName);
			return false;
		}
		if (aLoaded)
		{
			UI::firstTimeGameSelector = false;
			RefreshGameViewport();
			UI::DoContinueDialog();
			return true;
		}

		Lawn::KillBoard();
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
void Lawn::NewGame()
{
	UI::firstTimeGameSelector = false;

	Lawn::MakeNewBoard();
	UI::board->InitLevel();
	Lawn::boardResult = BoardResult::BOARDRESULT_NONE;
	Lawn::gameScene = GameScenes::SCENE_LEVEL_INTRO;

	RefreshGameViewport();
	UI::ShowSeedChooserScreen();
	UI::board->mCutScene->StartLevelIntro();
}

//0x44F8E0
// GOTY @Patoke: 0x452B80
void UI::ShowGameSelector()
{
	Lawn::KillBoard();
	Sexy::ReleaseTitleScreenResource(App::resourceManager);
	if (UI::gameSelector)
	{
		App::widgetManager->RemoveWidget(UI::gameSelector);
		App::SafeDeleteWidget(UI::gameSelector);
	}

	Lawn::gameScene = GameScenes::SCENE_MENU;
	UI::gameSelector = new GameSelector();
	// GOTY 1.2.0.1073 keeps all selector pages on one 2400 x 3000 canvas.
	UI::gameSelector->Resize(0, 0, 2400, 3000);
	App::widgetManager->AddWidget(UI::gameSelector);
	App::widgetManager->BringToBack(UI::gameSelector);
	App::widgetManager->SetFocus(UI::gameSelector);

}

//0x44F9E0
// GOTY @Patoke: 0x452C70
void UI::KillGameSelector()
{
	if (UI::gameSelector)
	{
		App::widgetManager->RemoveWidget(UI::gameSelector);
		App::SafeDeleteWidget(UI::gameSelector);
		UI::gameSelector = nullptr;
	}
}

//0x44FA20
// GOTY @Patoke: 0x452CB0
void UI::ShowAwardScreen(AwardType theAwardType, bool theShowAchievements)
{
	if (UI::awardScreen)  // 防御：现有调用点都先 Kill，此处兜底未来重入路径泄漏整棵 Widget 树
		UI::KillAwardScreen();
	Lawn::gameScene = GameScenes::SCENE_AWARD;
	UI::awardScreen = new AwardScreen(theAwardType, theShowAchievements);
	UI::awardScreen->Resize(0, 0, App::width, App::height);
	App::widgetManager->AddWidget(UI::awardScreen);
	App::widgetManager->BringToBack(UI::awardScreen);
	App::widgetManager->SetFocus(UI::awardScreen);
}

//0x44FAF0
// GOTY @Patoke: 0x452D80
void UI::KillAwardScreen()
{
	if (UI::awardScreen)
	{
		App::widgetManager->RemoveWidget(UI::awardScreen);
		App::SafeDeleteWidget(UI::awardScreen);
		UI::awardScreen = nullptr;
	}
}

//0x44FB30
// GOTY @Patoke: 0x452DC0
void UI::ShowCreditScreen()
{
	if (UI::creditScreen)  // 防御重入：泄漏整棵 Widget 树且残留 WidgetManager 注册
		UI::KillCreditScreen();
	Lawn::gameScene = GameScenes::SCENE_CREDIT;
	UI::creditScreen = new CreditScreen();
	UI::creditScreen->Resize(0, 0, App::width, App::height);
	App::widgetManager->AddWidget(UI::creditScreen);
	App::widgetManager->BringToBack(UI::creditScreen);
	App::widgetManager->SetFocus(UI::creditScreen);
}

//0x44FBF0
void UI::KillCreditScreen()
{
	if (UI::creditScreen)
	{
		App::widgetManager->RemoveWidget(UI::creditScreen);
		App::SafeDeleteWidget(UI::creditScreen);
		UI::creditScreen = nullptr;
	}
}

//0x44FC30
// GOTY @Patoke: 0x452EC0
void UI::ShowChallengeScreen(ChallengePage thePage)
{
	if (UI::challengeScreen)  // 防御重入：泄漏整棵 Widget 树且残留 WidgetManager 注册
		UI::KillChallengeScreen();
	Lawn::gameScene = GameScenes::SCENE_CHALLENGE;
	UI::challengeScreen = new ChallengeScreen(thePage);
	UI::challengeScreen->Resize(0, 0, App::width, App::height);
	App::widgetManager->AddWidget(UI::challengeScreen);
	App::widgetManager->BringToBack(UI::challengeScreen);
	App::widgetManager->SetFocus(UI::challengeScreen);
}

//0x44FD00
void UI::KillChallengeScreen()
{
	if (UI::challengeScreen)
	{
		App::widgetManager->RemoveWidget(UI::challengeScreen);
		App::SafeDeleteWidget(UI::challengeScreen);
		UI::challengeScreen = nullptr;
	}
}

//0x44FD40
// GOTY @Patoke: 0x452FD0
StoreScreen* UI::ShowStoreScreen()
{
	//UI::FinishModelessDialogs();
	TOD_ASSERT(!App::GetDialog((int)Dialogs::DIALOG_STORE));

	StoreScreen* aStoreScreen = new StoreScreen();
	App::AddDialog(aStoreScreen);
	App::widgetManager->SetFocus(aStoreScreen);

	return aStoreScreen;
}

void UI::KillStoreScreen()
{
	if (App::GetDialog(Dialogs::DIALOG_STORE))
	{
		UI::KillDialog(Dialogs::DIALOG_STORE);
		App::ClearUpdateBacklog(false);
	}
}

//0x44FDC0
// GOTY @Patoke: 0x453050
void UI::ShowSeedChooserScreen()
{
	TOD_ASSERT(UI::seedChooserScreen == nullptr);

	UI::seedChooserScreen = new SeedChooserScreen();
	UI::seedChooserScreen->Resize(0, 0, App::width, App::height);
	App::widgetManager->AddWidget(UI::seedChooserScreen);
	App::widgetManager->BringToBack(UI::seedChooserScreen);
}

//0x44FE70
void UI::KillSeedChooserScreen()
{
    if (UI::seedChooserScreen)
    {
        // End chooser-owned waits before disposing their page/Board. A shop
        // opened elsewhere has no active chooser and is not affected here.
        UI::KillDialog(Dialogs::DIALOG_CHOOSER_WARNING);
        UI::KillStoreScreen();
        App::widgetManager->RemoveWidget(UI::seedChooserScreen);
		App::SafeDeleteWidget(UI::seedChooserScreen);
		UI::seedChooserScreen = nullptr;
	}
}

void Lawn::EndLevel()
{
	Lawn::KillBoard();
	if (Lawn::IsAdventureMode())
	{
		Lawn::NewGame();
	}

	UI::firstTimeGameSelector = true;

	Lawn::MakeNewBoard();
	UI::board->InitLevel();
	Lawn::boardResult = BoardResult::BOARDRESULT_NONE;
	Lawn::gameScene = GameScenes::SCENE_LEVEL_INTRO;
	UI::ShowSeedChooserScreen();
	UI::board->mCutScene->StartLevelIntro();
}

//0x44FEB0
void UI::DoBackToMain()
{
	Lawn::music->StopAllMusic();
	Lawn::soundSystem->CancelPausedFoley();
	Profiles::WriteCurrentUserConfig();
	UI::KillNewOptionsDialog();
	Lawn::KillBoard();
	UI::ShowGameSelector();
}

//0x44FF00
void UI::DoConfirmBackToMain()
{
	LawnDialog* aDialog = (LawnDialog*)UI::DoDialog(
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
void UI::DoNewOptions(bool theFromGameSelector)
{
	//UI::FinishModelessDialogs();

	NewOptionsDialog* aDialog = new NewOptionsDialog(theFromGameSelector);
	UI::CenterDialog(aDialog, IMAGE_OPTIONS_MENUBACK->mWidth, IMAGE_OPTIONS_MENUBACK->mHeight);
	App::AddDialog(Dialogs::DIALOG_NEWOPTIONS, aDialog);
	App::widgetManager->SetFocus(aDialog);
}

//0x450180
// GOTY @Patoke: 0x453410
AlmanacDialog* UI::DoAlmanacDialog(SeedType theSeedType, ZombieType theZombieType)
{
	//UI::FinishModelessDialogs();

	AlmanacDialog* aDialog = new AlmanacDialog();
	App::AddDialog(Dialogs::DIALOG_ALMANAC, aDialog);
	App::widgetManager->SetFocus(aDialog);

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
void UI::DoContinueDialog()
{
	ContinueDialog* aDialog = new ContinueDialog();
	UI::CenterDialog(aDialog, aDialog->mWidth, aDialog->mHeight);
	App::AddDialog(Dialogs::DIALOG_CONTINUE, aDialog);
}

//0x4502C0
void UI::DoPauseDialog()
{
	UI::board->Pause(true);
	//UI::FinishModelessDialogs();

	LawnDialog* aDialog = (LawnDialog*)UI::DoDialog(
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
	UI::CenterDialog(aDialog, aDialog->mWidth, aDialog->mHeight);
}

//0x4504B0
// GOTY @Patoke: 0x4538A0
int UI::LawnMessageBox(int theDialogId, const SexyChar* theHeaderName, const SexyChar* theLinesName, const SexyChar* theButton1Name, const SexyChar* theButton2Name, int theButtonMode)
{
	LawnDialog* aDialog = (LawnDialog*)UI::DoDialog(theDialogId, true, theHeaderName, theLinesName, theButton1Name, theButtonMode);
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

	App::widgetManager->SetFocus(aDialog);
	int aResult = aDialog->WaitForResult(true);

	return aResult;
}

//0x450770
Dialog* UI::DoDialog(int theDialogId, bool isModal, const SexyString& theDialogHeader, const SexyString& theDialogLines, const SexyString& theDialogFooter, int theButtonMode)
{
	SexyString aHeader = EntityTranslate(theDialogHeader);
	SexyString aLines = EntityTranslate(theDialogLines);
	SexyString aFooter = EntityTranslate(theDialogFooter);

	Dialog* aDialog = App::OpenDialog(theDialogId, isModal, aHeader, aLines, aFooter, theButtonMode);
	if (App::widgetManager->mFocusWidget == nullptr)
	{
		App::widgetManager->mFocusWidget = aDialog;
	}

	return aDialog;
}

Dialog* UI::DoDialogDelay(int theDialogId, bool isModal, const SexyString& theDialogHeader, const SexyString& theDialogLines, const SexyString& theDialogFooter, int theButtonMode)
{
	LawnDialog* aDialog = (LawnDialog*)App::OpenDialog(theDialogId, isModal, theDialogHeader, theDialogLines, theDialogFooter, theButtonMode);
	aDialog->SetButtonDelay(30);
	return aDialog;
}

//0x450880
// GOTY @Patoke: 0x453C60
void UI::DoUserDialog()
{
	UI::KillDialog(Dialogs::DIALOG_USERDIALOG);

	UserDialog* aDialog = new UserDialog();
	UI::CenterDialog(aDialog, aDialog->mWidth, aDialog->mHeight);
	App::AddDialog(Dialogs::DIALOG_USERDIALOG, aDialog);
	App::widgetManager->SetFocus(aDialog);
}

//0x450930
void UI::FinishUserDialog(bool isYes)
{
	UserDialog* aUserDialog = (UserDialog*)App::GetDialog(Dialogs::DIALOG_USERDIALOG);
	if (aUserDialog)
	{
		if (isYes)
		{
			PlayerInfo* aProfile = Profiles::manager->GetProfile(StringToSexyStringFast(aUserDialog->GetSelName()));
			if (aProfile)
			{
				if (!Profiles::manager->Save()) return;
				Lawn::playerInfo = aProfile;
				App::RegistryWriteString("CurUser", SexyStringToStringFast(aProfile->mName));
				App::widgetManager->MarkAllDirty();

				if (UI::gameSelector)
				{
					UI::gameSelector->SyncProfile(true);
				}
			}
			else
			{
				UI::DoDialog(Dialogs::DIALOG_CREATEUSERERROR, true, "Cannot load player",
					"This player's progress could not be read. Restore its save from a backup or select another player.",
					"OK", Dialog::BUTTONS_FOOTER);
				return;
			}
		}

		UI::KillDialog(Dialogs::DIALOG_USERDIALOG);
	}
}

//0x450A10
// GOTY @Patoke: 0x453DE0
void UI::DoCreateUserDialog()
{
	UI::KillDialog(Dialogs::DIALOG_CREATEUSER);

	NewUserDialog* aDialog = new NewUserDialog(false);
	UI::CenterDialog(aDialog, aDialog->mWidth, aDialog->mHeight);
	App::AddDialog(Dialogs::DIALOG_CREATEUSER, aDialog);
}

//0x450AC0
void UI::FinishCreateUserDialog(bool isYes)
{
	NewUserDialog* aNewUserDialog = (NewUserDialog*)App::GetDialog(Dialogs::DIALOG_CREATEUSER);
	if (aNewUserDialog == nullptr)
		return;

	SexyString aName = aNewUserDialog->GetName();

	if (isYes && aName.empty())
	{
		UI::DoDialog(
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
		UI::DoDialog(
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
		UI::KillDialog(Dialogs::DIALOG_CREATEUSER);
	}
	else
	{
		PlayerInfo* aProfile = Profiles::manager->AddProfile(aName);
		if (aProfile == nullptr)
		{
			if (!Profiles::manager->mProfileMap.contains(aName)) return;
			UI::DoDialog(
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
			App::RegistryWriteString("CurUser", SexyStringToStringFast(aProfile->mName));

			UI::KillDialog(Dialogs::DIALOG_USERDIALOG);
			UI::KillDialog(Dialogs::DIALOG_CREATEUSER);
			App::widgetManager->MarkAllDirty();

			if (UI::gameSelector)
			{
				UI::gameSelector->SyncProfile(true);
			}
		}
	}
}

//0x450E20
// GOTY @Patoke: 0x4541F0
void UI::DoConfirmDeleteUserDialog(const SexyString& theName)
{
	UI::KillDialog(Dialogs::DIALOG_CONFIRMDELETEUSER);
	UI::DoDialog(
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
void UI::FinishConfirmDeleteUserDialog(bool isYes)
{
	UI::KillDialog(Dialogs::DIALOG_CONFIRMDELETEUSER);
	UserDialog* aUserDialog = (UserDialog*)App::GetDialog(Dialogs::DIALOG_USERDIALOG);
	if (aUserDialog == nullptr)
		return;

	App::widgetManager->SetFocus(aUserDialog);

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
		UI::DoCreateUserDialog();
	}

	App::widgetManager->MarkAllDirty();
	if (UI::gameSelector != nullptr)
	{
		UI::gameSelector->SyncProfile(true);
	}
}

//0x451180
// GOTY @Patoke: 0x454560
void UI::DoRenameUserDialog(const SexyString& theName)
{
	UI::KillDialog(Dialogs::DIALOG_RENAMEUSER);

	NewUserDialog* aDialog = new NewUserDialog(true);
	UI::CenterDialog(aDialog, aDialog->mWidth, aDialog->mHeight);
	aDialog->SetName(theName);
	App::AddDialog(Dialogs::DIALOG_RENAMEUSER, aDialog);
}

//0x451260
void UI::FinishRenameUserDialog(bool isYes)
{
	UserDialog* aUserDialog = (UserDialog*)App::GetDialog(Dialogs::DIALOG_USERDIALOG);
	if (!isYes)
	{
		UI::KillDialog(Dialogs::DIALOG_RENAMEUSER);
		App::widgetManager->SetFocus(aUserDialog);
		return;
	}

	NewUserDialog* aNewUserDialog = (NewUserDialog*)App::GetDialog(Dialogs::DIALOG_RENAMEUSER);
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
		UI::DoDialog(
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
	App::widgetManager->MarkAllDirty();
	UI::KillDialog(Dialogs::DIALOG_RENAMEUSER);
	App::widgetManager->SetFocus(aUserDialog);
}

//0x451490
void UI::FinishNameError(int theId)
{
	UI::KillDialog(theId);

	NewUserDialog* aNewUserDialog = (NewUserDialog*)App::GetDialog(theId == Dialogs::DIALOG_CREATEUSERERROR ? Dialogs::DIALOG_CREATEUSER : Dialogs::DIALOG_RENAMEUSER);
	if (aNewUserDialog)
	{
		App::widgetManager->SetFocus(aNewUserDialog->mNameEditWidget);
	}
}

//0x4514D0
void UI::FinishRestartConfirmDialog()
{
	Profiles::sawYeti = UI::board->mKilledYeti;

	UI::KillDialog(Dialogs::DIALOG_CONTINUE);
	UI::KillDialog(Dialogs::DIALOG_RESTARTCONFIRM);
	Lawn::KillBoard();

	Lawn::PreNewGame(Lawn::gameMode, false);
}

void UI::DoCheatDialog()
{
	UI::KillDialog(Dialogs::DIALOG_CHEAT);

	CheatDialog* aDialog = new CheatDialog();
	UI::CenterDialog(aDialog, aDialog->mWidth, aDialog->mHeight);
	App::AddDialog(Dialogs::DIALOG_CHEAT, aDialog);
}

void UI::FinishCheatDialog(bool isYes)
{
	CheatDialog* aCheatDialog = (CheatDialog*)App::GetDialog(Dialogs::DIALOG_CHEAT);
	if (aCheatDialog == nullptr)
		return;

	if (isYes && !aCheatDialog->ApplyCheat())
		return;

	UI::KillDialog(Dialogs::DIALOG_CHEAT);
	if (isYes)
	{
		Lawn::music->StopAllMusic();
		Lawn::boardResult = BoardResult::BOARDRESULT_CHEAT;
		Lawn::PreNewGame(Lawn::gameMode, false);
	}
}

void UI::FinishTimesUpDialog()
{
	UI::KillDialog(Dialogs::DIALOG_TIMESUP);
}

// Auxiliary API. 1073 0x5282E0 is ZenGarden's complete sale transaction,
// which creates the LawnDialog without touching its unused base buttons.
void UI::DoConfirmSellDialog(const SexyString& theMessage)
{
	// LawnDialog supplies child buttons through Dialog's shared Yes/No fields.
	UI::DoDialog(Dialogs::DIALOG_ZEN_SELL, true, gStr.ZEN_SELL_HEADER, theMessage, (""), Dialog::BUTTONS_YES_NO);
}

//0x451580
Dialog* UI::NewDialog(int theDialogId, bool isModal, const SexyString& theDialogHeader, const SexyString& theDialogLines, const SexyString& theDialogFooter, int theButtonMode)
{
	LawnDialog* aDialog = new LawnDialog(
		theDialogId, 
		isModal, 
		SexyStringToStringFast(theDialogHeader), 
		SexyStringToStringFast(theDialogLines), 
		SexyStringToStringFast(theDialogFooter), 
		theButtonMode
	);

	UI::CenterDialog(aDialog, aDialog->mWidth, aDialog->mHeight);
	return aDialog;
}

//0x451630
bool UI::KillNewOptionsDialog()
{
	NewOptionsDialog* aNewOptionsDialog = (NewOptionsDialog*)App::GetDialog(Dialogs::DIALOG_NEWOPTIONS);
	if (aNewOptionsDialog == nullptr)
		return false;

#if defined(__ANDROID__) || defined(PVZ_IOS)
    const bool wantWindowed = App::isWindowed;
#else
	const bool wantWindowed = !aNewOptionsDialog->mFullscreenCheckbox->mChecked;
#endif

	// Modal/widget focus restoration must finish before the shared display
	// request performs its final HWND focus and cursor-clip reconciliation.
	UI::KillDialog(Dialogs::DIALOG_NEWOPTIONS);
	App::RequestScreenMode(wantWindowed);
	return true;
}

//0x4516C0
bool UI::KillAlmanacDialog()
{
	if (App::GetDialog(Dialogs::DIALOG_ALMANAC))
	{
		UI::KillDialog(Dialogs::DIALOG_ALMANAC);
		App::ClearUpdateBacklog(false);
		return true;
	}

	return false;
}

//0x4516F0
bool UI::NeedPauseGame()
{
	if (App::dialogList.size() == 0)
		return false;

	if (App::dialogList.size() == 1 && App::dialogList.front()->mId != Dialogs::DIALOG_NEW_GAME)
	{
		int anId = App::dialogList.front()->mId;
		if (anId == Dialogs::DIALOG_CHOOSER_WARNING || anId == Dialogs::DIALOG_PURCHASE_PACKET_SLOT || anId == Dialogs::DIALOG_IMITATER)
		{
			return false;
		}
	}

	return (UI::board == nullptr || Lawn::gameMode != GameMode::GAMEMODE_LIMBO_ZEN_GARDEN) && (UI::board == nullptr || Lawn::gameMode != GameMode::GAMEMODE_TREE_OF_WISDOM);
}

//0x451780
void UI::ModalOpen()
{
	if (UI::board && UI::NeedPauseGame())
	{
		UI::board->Pause(true);
	}
}

void UI::ModalClose()
{
	if (UI::board && !UI::NeedPauseGame())
	{
	UI::board->Pause(false);
	}
}

//0x451800
bool UI::KillDialog(int theDialogId)
{
	const Dialog* aClosingDialog = App::GetDialog(theDialogId);
	const bool aKeepModalFocus = aClosingDialog && aClosingDialog->mRestoreFocusFromModalStack;
	if (App::RemoveDialog(theDialogId))
	{
		if (App::dialogMap.size() == 0 && !aKeepModalFocus)
		{
			// While choosing seeds, Board remains alive behind the chooser. Wheel
			// input belongs to the chooser, including after Menu/Almanac/Store.
			if (UI::seedChooserScreen && UI::seedChooserScreen->mWidgetManager == App::widgetManager)
			{
				App::widgetManager->SetFocus(UI::seedChooserScreen);
			}
			else if (UI::board)
			{
				App::widgetManager->SetFocus(UI::board);
			}
			else if (UI::gameSelector)
			{
				App::widgetManager->SetFocus(UI::gameSelector);
			}
		}

		if (UI::board && !UI::NeedPauseGame())
		{
			UI::board->Pause(false);
		}

		return true;
	}

	return false;
}

//0x451880
// GOTY @Patoke: 0x454C60
void Lawn::Load()
{
	if (!Cheats::todCheatKeys)
	{
		App::onlyAllowOneCopyToRun = true;
	}

	Profiles::playTimeActiveSession = 0;
	Profiles::playTimeInactiveSession = 0;
	Lawn::boardResult = BoardResult::BOARDRESULT_NONE;
	Profiles::sawYeti = false;

	App::Load();
	// @Patoke: horrible debug checks, breaks the whole exe in release mode
//#ifdef _DEBUG
	TodAssertInitForApp();

//#endif

	if (!App::resourceManager->ParseResourcesFile("compiled/resources.compiled"))
	{
		App::ShowResourceError(true);
		return;
	}

	if (!TodLoadResources(ResourceGroupId::Init))
	{
		return;
	}

	Profiles::manager->Load();

	std::string aCurUser;
	if (Lawn::playerInfo == nullptr && App::RegistryReadString("CurUser", &aCurUser))
	{
		Lawn::playerInfo = Profiles::manager->GetProfile(StringToSexyStringFast(aCurUser));
	}
	if (Lawn::playerInfo == nullptr)
	{
		Lawn::playerInfo = Profiles::manager->GetAnyProfile();
	}

	UI::titleScreen = new TitleScreen();
	UI::titleScreen->Resize(0, 0, App::width, App::height);
	App::widgetManager->AddWidget(UI::titleScreen);
	App::widgetManager->SetFocus(UI::titleScreen);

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

//0x4522E0
void Lawn::HandleCmdLineParam(const std::string& theParamName, const std::string& theParamValue)
{
	if (theParamName == "-tod")
	{
#ifdef _DEBUG
		Cheats::todCheatKeys = true;
		App::debugKeysEnabled = true;
#endif
	}
	else
	{
		App::HandleCmdLineParam(theParamName, theParamValue);
	}
}

//0x452310
// GOTY @Patoke: 0x41E420
bool Profiles::UpdatePlayerProfileForFinishingLevel()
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
			UI::board->SurvivalSaveScore(/*deferProfile=*/true);

			if (aUnlockedNewChallenge && Lawn::HasFinishedAdventure())
			{
				int aNumTrophies = Lawn::GetNumTrophies(ChallengePage::CHALLENGE_PAGE_SURVIVAL);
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
			int aNumTrophies = Lawn::GetNumTrophies(ChallengePage::CHALLENGE_PAGE_CHALLENGE);
			if (aNumTrophies <= 17)
			{
				Lawn::playerInfo->mHasNewMiniGame = 1;
			}
		}
	}

	if (UI::board->IsSurvivalStageWithRepick() && Lawn::playerInfo)
		Lawn::playerInfo->SaveDetails(/*repick=*/true);
	else
		Profiles::WriteCurrentUserConfig();

	return aUnlockedNewChallenge;
}

//0x4524F0
// GOTY @Patoke: 0x4558E0
void Lawn::CheckForGameEnd()
{
	if (UI::board == nullptr || !UI::board->mLevelComplete)
		return;

	bool aGotPostGameAchievements = UI::board->CheckForPostGameAchievements();
	bool aUnlockedNewChallenge = Profiles::UpdatePlayerProfileForFinishingLevel();

	if (Lawn::IsAdventureMode())
	{
		int aLevel = UI::board->mLevel;
		Lawn::KillBoard();

		if (Lawn::IsFirstTimeAdventureMode() && aLevel < 50)
		{
			UI::ShowAwardScreen(AwardType::AWARD_FORLEVEL, aGotPostGameAchievements);
		}
		else if (aLevel == FINAL_LEVEL)
		{
			if (Lawn::playerInfo->mFinishedAdventure == 1)
			{
				UI::ShowAwardScreen(AwardType::AWARD_FORLEVEL, aGotPostGameAchievements);
			}
			else
			{
				UI::ShowAwardScreen(AwardType::AWARD_CREDITS_ZOMBIENOTE, aGotPostGameAchievements);
			}
		}
		else if (aLevel == 9 || aLevel == 19 || aLevel == 29 || aLevel == 39 || aLevel == 49)
		{
			UI::ShowAwardScreen(AwardType::AWARD_FORLEVEL, aGotPostGameAchievements);
		}
		else if (aGotPostGameAchievements)
		{
			// 1073: only achievements granted by this completion, not every
			// historical unshown flag in the profile.
			UI::ShowAwardScreen(AwardType::AWARD_ACHIEVEMENTONLY, true);
		}
		else
		{
			Lawn::PreNewGame(Lawn::gameMode, false);
		}
	}
	else if (Lawn::IsSurvivalMode())
	{
		if (UI::board->IsFinalSurvivalStage())
		{
			Lawn::KillBoard();

			if (aUnlockedNewChallenge && Lawn::HasFinishedAdventure())
			{
				UI::ShowAwardScreen(AwardType::AWARD_FORLEVEL, aGotPostGameAchievements);
			}
			else
			{
				UI::ShowChallengeScreen(ChallengePage::CHALLENGE_PAGE_SURVIVAL);
			}
		}
		else
		{
			UI::board->mChallenge->mSurvivalStage++;
			UI::KillGameSelector();
			UI::board->InitSurvivalStage();
		}
	}
	else if (Lawn::IsPuzzleMode())
	{
		Lawn::KillBoard();

		if (aUnlockedNewChallenge)
		{
			UI::ShowAwardScreen(AwardType::AWARD_FORLEVEL, aGotPostGameAchievements);
		}
		else
		{
			UI::ShowChallengeScreen(ChallengePage::CHALLENGE_PAGE_PUZZLE);
		}
	}
	else
	{
		Lawn::KillBoard();

		if (aUnlockedNewChallenge && Lawn::HasFinishedAdventure())
		{
			UI::ShowAwardScreen(AwardType::AWARD_FORLEVEL, aGotPostGameAchievements);
		}
		else if (aGotPostGameAchievements)
		{
			// 1073 00455A95: replayed minigames can still grant a new achievement.
			UI::ShowAwardScreen(AwardType::AWARD_ACHIEVEMENTONLY, true);
		}
		else
		{
			UI::ShowChallengeScreen(ChallengePage::CHALLENGE_PAGE_CHALLENGE);
		}
	}
}

void Profiles::UpdatePlayTimeStats()
{
	static int aLastTime = -1;

	int aTickCount = SexyGetTickCount();
	int aSession = (aTickCount - aLastTime) / 1000;

	if (Lawn::playerInfo && !Lawn::playerInfo->mHasUsedCheatKeys && !App::debugKeysEnabled && Cheats::todCheatKeys)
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

		if ((UI::board == nullptr || !UI::board->mPaused) && App::hasFocus && App::lastTimerTime - App::lastUserInputTick <= 10000)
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
void Lawn::UpdateFrames()
{
	RefreshGameViewport();
	if ((!App::active || App::minimized) && UI::board)
	{
		UI::board->ResetFPSStats();
	}

#ifdef _DEBUG
	Profiles::UpdatePlayTimeStats();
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
        const auto previousVisualNowNs = Effects::animations ? Effects::animations->mVisualTimeNs : 0;
		// Store dialogue and Almanac previews keep their UI clock while the
		// modal pauses the battle. Ordinary board pauses still freeze Visual.
		if (Effects::animations && !UI::creditScreen &&
            (!UI::board || !UI::board->mPaused || App::GetDialog(Dialogs::DIALOG_STORE) || App::GetDialog(Dialogs::DIALOG_ALMANAC)))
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
		
		App::UpdateFrames();

		{
			Lawn::music->MusicUpdate(App::applicationTimeNs, Sexy::gUpdateIntervalNs);
		}
		Lawn::CheckForGameEnd();
	}
}

void Cheats::ToggleSlowMo()
{
	gSlowMoCounter = 0;
	gSlowMo = !gSlowMo;
	gFastMo = false;
}

void Cheats::ToggleFastMo()
{
	gSlowMo = false;
	gFastMo = !gFastMo;
}

//0x452740
void Lawn::LoadGroup(ResourceGroupId theGroup, int theGroupAveMsToLoad)
{
	App::resourceManager->StartLoadResources(theGroup);
	while (!App::shuttingDown && !App::closeRequested && !App::loadingFailed && TodLoadNextResource())
	{
		App::completedLoadingThreadTasks += theGroupAveMsToLoad;
	}

	if (App::shuttingDown || App::closeRequested)
		return;

	if (App::resourceManager->HadError() || !App::resourceManager->FinishLoadResources(theGroup))
	{
		App::ShowResourceError();
		App::loadingFailed = true;
	}

}

//0x4528E0
void Lawn::LoadingThreadProc()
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
		App::numLoadingThreadTasks += App::resourceManager->GetNumResources(groups[i]) * group_ave_ms_to_load[i];
	}
	App::numLoadingThreadTasks += 636;
	App::numLoadingThreadTasks += Lawn::GetNumPreloadingTasks();
	App::numLoadingThreadTasks += Lawn::music->GetNumLoadingTasks();

	Lawn::LoadGroup(ResourceGroupId::LoadingImages, 9);

	Lawn::LoadGroup(ResourceGroupId::LoadingFonts, 54);

	if (App::loadingFailed || App::shuttingDown || App::closeRequested)
		return;


	Lawn::music->MusicInit();


	// Lawn::poolEffect 构造已移至 LoadingCompleted（主线程）：装载线程构造会经
	// InstallCausticsCompute 直接触碰 Vulkan，与主线程传输并发成竞态
	Lawn::zenGarden = new ZenGarden();
	Lawn::reanimatorCache = new ReanimatorCache();
	Lawn::reanimatorCache->ReanimatorCacheInitialize();

	TodFoleyInitialize(gLawnFoleyParamArray, LENGTH(gLawnFoleyParamArray));

	TodParticleLoadDefinitions();


	if (App::loadingFailed || App::shuttingDown || App::closeRequested)
		return;


	Lawn::GetNumPreloadingTasks();
	Lawn::LoadGroup(ResourceGroupId::LoadingSounds, 54);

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
		if (App::loadingFailed || App::shuttingDown || App::closeRequested)
			return;
		TodLoadResources(aGroup);
	}

	// 硬保证（双条件）：装载条完成 = 全部解码且全部纹理已上 GPU。装载
	// 线程在此等"队列空 && 主线程清扫净"——装载屏仍在 tick（驱动主线程
	// 泵+清扫），无死锁；快进玩家也不会再撞首盘懒建尖峰。清扫在主线程
	// UpdateApp 执行（Vulkan 上传严禁跨线程，焦散案同型竞态教训）。
    HostFinishResourcePrewarm();


}

//0x452C60
void Lawn::FastLoad(GameMode theGameMode)
{
	if (!App::shuttingDown)
	{
		App::widgetManager->RemoveWidget(UI::titleScreen);
		App::SafeDeleteWidget(UI::titleScreen);
		UI::titleScreen = nullptr;

		Lawn::PreNewGame(theGameMode, false);
	}
}

void Lawn::LoadingThreadCompleted()
{
    HostLoadingThreadCompleted();
	Lawn::reanimatorCache->PrebuildCacheFrames();
	// Cached-frame draws must finish before compute-owned pool resources are created.
	App::ddInterface->mRenderInterface->Flush();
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
void Lawn::LoadingCompleted()
{
	App::widgetManager->RemoveWidget(UI::titleScreen);
	App::SafeDeleteWidget(UI::titleScreen);	UI::titleScreen = nullptr;

	UI::ShowGameSelector();
}

//0x452D80
//0x453040
// GOTY @Patoke: 0x4564F0
void UI::ConfirmQuit()
{
	SexyString aBody = EntityTranslate(gStr.QUIT_MESSAGE);
	SexyString aHeader = EntityTranslate(gStr.QUIT_HEADER);
	LawnDialog* aDialog = (LawnDialog*)UI::DoDialog(Dialogs::DIALOG_QUIT, true, aHeader, aBody, (""), Dialog::BUTTONS_OK_CANCEL);
	aDialog->mYesButton->mLabel = EntityTranslate(gStr.QUIT_BUTTON);
	UI::CenterDialog(aDialog, aDialog->mWidth, aDialog->mHeight);
}


_Font* UI::GetDebugFont()
{
	if (FONT_TINYBOLD == nullptr) throw FontNotConfigured{};
	return FONT_TINYBOLD;
}


//0x4531E0
// GOTY @Patoke: 0x456690
void UI::DialogButtonDepress(int dialogId, int buttonId)
{
	if (buttonId == Dialog::ID_YES)
	{
		switch (dialogId)
		{
		case Dialogs::DIALOG_NEW_GAME:
			UI::KillDialog(Dialogs::DIALOG_NEW_GAME);
			UI::ShowGameSelector();
			return;

		case Dialogs::DIALOG_NEWOPTIONS:
			UI::KillNewOptionsDialog();
			return;

		case Dialogs::DIALOG_RESERVED_5:
			UI::KillDialog(Dialogs::DIALOG_RESERVED_5);
			return;

		case Dialogs::DIALOG_LOAD_GAME:
			return;

		case Dialogs::DIALOG_RESERVED_7:
			UI::KillDialog(Dialogs::DIALOG_RESERVED_7);
			return;

		case Dialogs::DIALOG_QUIT:
			UI::KillDialog(Dialogs::DIALOG_QUIT);
			App::RequestNativeClose();
			return;

		case Dialogs::DIALOG_RESERVED_15:
			UI::KillDialog(Dialogs::DIALOG_RESERVED_15);
			return;

		case Dialogs::DIALOG_INFO:
			UI::KillDialog(Dialogs::DIALOG_INFO);
			return;

		case Dialogs::DIALOG_PAUSED:
			UI::KillDialog(Dialogs::DIALOG_PAUSED);
			return;

		case Dialogs::DIALOG_NO_MORE_MONEY:
			UI::KillDialog(Dialogs::DIALOG_NO_MORE_MONEY);
			UI::board->AddSunMoney(100);
			return;

		case Dialogs::DIALOG_BONUS:
			UI::KillDialog(Dialogs::DIALOG_BONUS);
			return;

		case Dialogs::DIALOG_CONFIRM_BACK_TO_MAIN:
			UI::KillDialog(Dialogs::DIALOG_CONFIRM_BACK_TO_MAIN);
			Lawn::boardResult = BoardResult::BOARDRESULT_QUIT;
			UI::board->TryToSaveGame(Board::SaveReason::LeaveBoard);
			UI::DoBackToMain();
			return;

		case Dialogs::DIALOG_USERDIALOG:
			UI::FinishUserDialog(true);
			return;

		case Dialogs::DIALOG_CREATEUSER:
			UI::FinishCreateUserDialog(true);
			return;

		case Dialogs::DIALOG_CONFIRMDELETEUSER:
			UI::FinishConfirmDeleteUserDialog(true);
			return;

		case Dialogs::DIALOG_RENAMEUSER:
			UI::FinishRenameUserDialog(true);
			return;

		case Dialogs::DIALOG_CREATEUSERERROR:
		case Dialogs::DIALOG_RENAMEUSERERROR:
			UI::FinishNameError(dialogId);
			return;

		case Dialogs::DIALOG_CHEAT:
			UI::FinishCheatDialog(true);
			return;

		case Dialogs::DIALOG_RESTARTCONFIRM:
			UI::FinishRestartConfirmDialog();
			return;

		case Dialogs::DIALOG_TIMESUP:
			UI::FinishTimesUpDialog();
			return;

		default:
			UI::KillDialog(dialogId);
			return;
		}
	}

	if (buttonId == Dialog::ID_NO)
	{
		switch (dialogId)
		{
		case Dialogs::DIALOG_RESERVED_5:
			UI::KillDialog(Dialogs::DIALOG_RESERVED_5);
			Lawn::Shutdown();
			return;

		case Dialogs::DIALOG_LOAD_GAME:
			UI::KillDialog(Dialogs::DIALOG_LOAD_GAME);
			return;

		case Dialogs::DIALOG_USERDIALOG:
			UI::FinishUserDialog(false);
			return;

		case Dialogs::DIALOG_CREATEUSER:
			UI::FinishCreateUserDialog(false);
			return;

		case Dialogs::DIALOG_CONFIRMDELETEUSER:
			UI::FinishConfirmDeleteUserDialog(false);
			return;

		case Dialogs::DIALOG_RENAMEUSER:
			UI::FinishRenameUserDialog(false);
			return;

		case Dialogs::DIALOG_CHEAT:
			UI::FinishCheatDialog(false);
			return;

		case Dialogs::DIALOG_TIMESUP:
			UI::FinishTimesUpDialog();
			return;

		default:
			UI::KillDialog(dialogId);
			return;
		}
	}
}

// GOTY @Patoke: 0x4535CD
void UI::CenterDialog(Dialog* theDialog, int theWidth, int theHeight)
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
SexyString Lawn::GetStageString(int theLevel)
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
	if (!UI::board)
		return false;

	return 
		Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ART_CHALLENGE_WALLNUT ||
		Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ART_CHALLENGE_SUNFLOWER ||
		Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_SEEING_STARS;
}

//0x4537B0
bool Lawn::IsSquirrelLevel()
{
	return UI::board && Lawn::gameMode == GameMode::GAMEMODE_LIMBO_SQUIRREL;
}

//0x4537D0
bool Lawn::IsIZombieLevel()
{
	if (!UI::board)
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
	return UI::board && Lawn::gameMode == GameMode::GAMEMODE_LIMBO_SHOVEL;
}

//0x453840
// GOTY @Patoke: 0x456D10
bool Lawn::IsWallnutBowlingLevel()
{
	if (!UI::board)
		return false;

	if (Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_WALLNUT_BOWLING || Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_WALLNUT_BOWLING_2)
		return true;

	return Lawn::IsAdventureMode() && Lawn::playerInfo->mLevel == 5;
}

//0x453870
bool Lawn::IsSlotMachineLevel()
{
	return (UI::board && Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_SLOT_MACHINE);
}

//0x453890
bool Lawn::IsWhackAZombieLevel()
{
	if (!UI::board)
		return false;

	if (Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_WHACK_A_ZOMBIE)
		return true;

	return Lawn::IsAdventureMode() && Lawn::playerInfo->mLevel == 15;
}

//0x4538C0
bool Lawn::IsLittleTroubleLevel()
{
	return (UI::board && (Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_LITTLE_TROUBLE || (Lawn::gameMode == GameMode::GAMEMODE_ADVENTURE && Lawn::playerInfo->mLevel == 25)));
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
	if (!UI::board)
		return false;

	if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_STORMY_NIGHT)
		return true;

	return Lawn::IsAdventureMode() && Lawn::playerInfo->mLevel == 40;
}

//0x453950
bool Lawn::IsBungeeBlitzLevel()
{
	if (!UI::board)
		return false;

	if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_BUNGEE_BLITZ)
		return true;

	return Lawn::IsAdventureMode() && Lawn::playerInfo->mLevel == 45;
}

//0x453980
bool Lawn::IsMiniBossLevel()
{
	if (!UI::board)
		return false;

	return
		(Lawn::IsAdventureMode() && Lawn::playerInfo->mLevel == 10) ||
		(Lawn::IsAdventureMode() && Lawn::playerInfo->mLevel == 20) ||
		(Lawn::IsAdventureMode() && Lawn::playerInfo->mLevel == 30);
}

//0x4539D0
bool Lawn::IsFinalBossLevel()
{
	if (!UI::board)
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

bool Lawn::IsIceDemo()
{
    return false;
}

bool Lawn::IsNight()
{
	if (Lawn::IsIceDemo() || Lawn::playerInfo == nullptr)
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
bool Lawn::UpdateApp()
{
	if (App::closeRequested)
	{
		Lawn::Shutdown();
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
	if (UI::board == nullptr && App::loadingThreadStarted && !App::loadingThreadCompleted
		&& TodWarmQueueEmpty()) {
		if (TodWarmFinalSweep() == 0) {
			if (ReanimatorUploadAllTexturesToGPU()>=0)
				TodWarmMarkSweepClean();
		}
		}

	//if (App::loadingThreadCompleted)
	//{
	//	Lawn::LoadingThreadCompleted();
	//}

	return App::UpdateApp();
}

//0x453A70
void Lawn::CloseRequestAsync()
{
#ifdef _WIN32
	App::deferredMessages.clear();
#endif
	App::exitToTop = true;
	App::closeRequested = true;
}

//0x453A90
SeedType Lawn::GetAwardSeedForLevel(int theLevel)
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
int Lawn::GetSeedsAvailable()
{
	int aLevel = Lawn::playerInfo->mLevel;
	if (Lawn::HasFinishedAdventure() || aLevel > 50)
	{
		return 49;
	}

	SeedType aSeedTypeMax = Lawn::GetAwardSeedForLevel(aLevel);
	return std::min(NUM_SEEDS_IN_CHOOSER, aSeedTypeMax);
}

//0x453B20
// GOTY @Patoke: 0x456FE0
bool Lawn::HasSeedType(SeedType theSeedType)
{
	if (Lawn::IsTrialStageLocked() && theSeedType >= SeedType::SEED_JALAPENO)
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

	return theSeedType < Lawn::GetSeedsAvailable();
}

bool Lawn::SeedTypeAvailable(SeedType theSeedType)
{
	// 1073 chooser/store callers special-case Gatling before HasSeedType:
	// an unpurchased upgrade must not fall through to the adventure seed count.
	if (theSeedType == SeedType::SEED_GATLINGPEA)
		return Lawn::playerInfo->mPurchases[StoreItem::STORE_ITEM_PLANT_GATLINGPEA] > 0;
	return Lawn::HasSeedType(theSeedType);
}

ReanimationID Effects::NewReanimation(float x, float y, BoardDrawPlacement placement, ReanimationType type,
    std::int64_t nowNs)
{
    return Effects::animations->AllocReanimation(x, y, placement, type, nowNs);
}

Reanimation* Effects::NewAttachedReanimation(float x, float y, BoardDrawPlacement placement,
    ReanimationType type, std::int64_t nowNs, ReanimationID* outID)
{
    const auto id = animations->AllocReanimation(x, y, placement, type, nowNs);
    auto* child = animations->Find(id);
    if (outID) *outID = id;
    return child;
}

Reanimation* Effects::NewReanimationPtr(float x, float y, BoardDrawPlacement placement, ReanimationType type,
    std::int64_t nowNs)
{
    return Effects::ReanimationGet(Effects::NewReanimation(x, y, placement, type, nowNs));
}

//0x453C80
ParticleClusterID Effects::AddTodParticle(float theX, float theY, BoardDrawPlacement thePlacement, ParticleEffect theEffect,
                                          std::int64_t nowNs, std::uint32_t theVariant, ParticleOwner owner, float instanceScale)
{
	return Effects::particles->AllocParticleCluster(theX, theY, thePlacement, theEffect, nowNs, theVariant, owner, instanceScale);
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
    const auto released = id;
    id = REANIMATIONID_NULL;
    Effects::animations->Release(released);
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
bool CrazyDave::AdvanceText()
{
	if (!EntityCrazyDaveHasMessage(CrazyDave::messageIndex + 1))
	{
		return false;
	}

	CrazyDave::TalkIndex(CrazyDave::messageIndex + 1);
	return true;
}

//0x453DC0
SexyString CrazyDave::GetText(int theMessageIndex)
{
	SexyString message = EntityCrazyDaveText(theMessageIndex);
	if (message.find(kUiTextPlaceholderMarker) == SexyString::npos)
		return message;

	auto pos = message.find(UiTextPlaceholderToken(UiTextPlaceholder::PlayerName));
	if (pos != SexyString::npos)
		message.replace(pos, kUiTextControlSize, EntityTranslate(Lawn::playerInfo->mName));

	pos = message.find(UiTextPlaceholderToken(UiTextPlaceholder::Money));
	if (pos != SexyString::npos)
		message.replace(pos, kUiTextControlSize, Lawn::GetMoneyString(Lawn::playerInfo->mCoins));

	pos = message.find(UiTextPlaceholderToken(UiTextPlaceholder::UpgradeCost));
	if (pos != SexyString::npos)
	{
		const int cost = StoreScreen::GetItemCost(StoreItem::STORE_ITEM_PACKET_UPGRADE);
		message.replace(pos, kUiTextControlSize, Lawn::GetMoneyString(cost));
	}
	return message;
}

//0x454070
bool Lawn::CanShowAlmanac()
{
	if (Lawn::IsIceDemo())
		return false;

	if (Lawn::playerInfo == nullptr)
		return false;

	return Lawn::HasFinishedAdventure() || Lawn::playerInfo->mLevel >= 15;
}

//0x454090
bool Lawn::CanShowStore()
{
	if (Lawn::IsIceDemo())
		return false;

	if (Lawn::playerInfo == nullptr)
		return false;

	return Lawn::HasFinishedAdventure() || Lawn::playerInfo->mHasSeenUpsell || Lawn::playerInfo->mLevel >= 25;
}

//0x4540C0
bool Lawn::CanShowZenGarden()
{
	if (Lawn::playerInfo == nullptr)
		return false;

	if (Lawn::IsTrialStageLocked())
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
void CrazyDave::Enter()
{
	TOD_ASSERT(CrazyDave::state == CRAZY_DAVE_OFF);
	TOD_ASSERT(!Effects::ReanimationTryToGet(CrazyDave::reanimID));

	const auto aCrazyDaveReanimID = Effects::NewReanimation(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(), ReanimationType::REANIM_CRAZY_DAVE, Effects::animations->mVisualTimeNs);
	Reanimation* aCrazyDaveReanim = Effects::ReanimationGet(aCrazyDaveReanimID);
	aCrazyDaveReanim->SetBasePoseFromAnim(ReanimActions::CrazyDave::anim_idle_handing);
	CrazyDave::reanimID = aCrazyDaveReanimID;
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
void CrazyDave::Die()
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
	CrazyDave::StopSound();
}

//0x454350
void CrazyDave::Leave()
{
	Reanimation* aCrazyDaveReanim = Effects::ReanimationTryToGet(CrazyDave::reanimID);
	if (aCrazyDaveReanim)
	{
		if (CrazyDave::state == CrazyDaveState::CRAZY_DAVE_HANDING_TALKING || CrazyDave::state == CrazyDaveState::CRAZY_DAVE_HANDING_IDLING)
		{
			CrazyDave::DoneHanding();
		}

		aCrazyDaveReanim->PlayReanim(ReanimActions::CrazyDave::anim_leave, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 24.0f);
		aCrazyDaveReanim->SetVariantOptionAt(ReanimTracks::CrazyDave::Dave_mouths, 0);

		CrazyDave::state = CrazyDaveState::CRAZY_DAVE_LEAVING;
		CrazyDave::messageIndex = -1;
		CrazyDave::messageText.clear();
		CrazyDave::dialogueMetadata = {};

		CrazyDave::StopSound();
	}
}

//0x454430
void CrazyDave::TalkIndex(int theMessageIndex)
{
	CrazyDave::messageIndex = theMessageIndex;
	CrazyDave::TalkMessage(CrazyDave::GetText(theMessageIndex), GetDaveDialogueMetadata(theMessageIndex));
}

//0x4544A0
void CrazyDave::DoneHanding()
{
	Reanimation* aCrazyDaveReanim = Effects::ReanimationGet(CrazyDave::reanimID);
    constexpr auto index = ReanimTracks::CrazyDave::Dave_handinghand;
    if (auto* state = aCrazyDaveReanim->FindTrack(index))
    {
        AttachmentDie(state->mAttachments.Get());
    }
}

//0x454520
void CrazyDave::StopSound()
{
	Lawn::soundSystem->StopFoley(FoleyType::FOLEY_CRAZY_DAVE_SHORT);
	Lawn::soundSystem->StopFoley(FoleyType::FOLEY_CRAZY_DAVE_LONG);
	Lawn::soundSystem->StopFoley(FoleyType::FOLEY_CRAZY_DAVE_EXTRA_LONG);
	Lawn::soundSystem->StopFoley(FoleyType::FOLEY_CRAZY_DAVE_CRAZY);
}

//0x454570
void CrazyDave::TalkMessage(const SexyString& theMessage)
{
	CrazyDave::TalkMessage(theMessage, DaveDialogueMetadata{});
}

void CrazyDave::TalkMessage(SexyString theMessage, const DaveDialogueMetadata& theMetadata)
{
	Reanimation* aCrazyDaveReanim = Effects::ReanimationGet(CrazyDave::reanimID);
	CrazyDave::dialogueMetadata = theMetadata;

	const bool doHanding = theMetadata.talkAction == DaveTalkAction::Handing;
	if ((CrazyDave::state == CrazyDaveState::CRAZY_DAVE_HANDING_TALKING || CrazyDave::state == CrazyDaveState::CRAZY_DAVE_HANDING_IDLING) && !doHanding)
	{
		CrazyDave::DoneHanding();
	}

	const bool doSound = theMetadata.soundChoice != DaveSoundChoice::None;
	if (doSound)
	{
		CrazyDave::StopSound();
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

			const auto aWallnutReanimID = Effects::NewReanimation(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(), ReanimationType::REANIM_WALLNUT, Effects::animations->mVisualTimeNs);
			Reanimation* aWallnutReanim = Effects::ReanimationGet(aWallnutReanimID);
			aWallnutReanim->PlayReanim(ReanimActions::Wallnut::anim_idle, ReanimLoopType::REANIM_LOOP, 0ms, 12.0f);

			auto* attachment = aCrazyDaveReanim->AttachReanimToTrackIndex(ReanimTracks::CrazyDave::Dave_handinghand, aWallnutReanimID, 100.0f, 393.0f);
			if (attachment)
			{
				attachment->mOffset.m00 = 1.2f;
				attachment->mOffset.m11 = 1.2f;
			}

			if (aCrazyDaveReanim->UpdateAt(Effects::animations->mVisualTimeNs, Sexy::gUpdateIntervalNs))
			{
				CrazyDave::Die();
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

			const auto aHammerReanimID = Effects::NewReanimation(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(), ReanimationType::REANIM_HAMMER, Effects::animations->mVisualTimeNs);
			Reanimation* aHammerReanim = Effects::ReanimationGet(aHammerReanimID);
			aHammerReanim->PlayReanim(ReanimActions::Hammer::anim_whack_zombie, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 24.0f);
			aHammerReanim->Seek(1000);

			auto* attachment = aCrazyDaveReanim->AttachReanimToTrackIndex(ReanimTracks::CrazyDave::Dave_handinghand, aHammerReanimID, 62.0f, 445.0f);
			if (attachment)
			{
				attachment->mOffset.m00 = 1.5f;
				attachment->mOffset.m11 = 1.5f;
			}

			if (aCrazyDaveReanim->UpdateAt(Effects::animations->mVisualTimeNs, Sexy::gUpdateIntervalNs))
			{
				CrazyDave::Die();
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

			const auto aFertilizerReanimID = Effects::NewReanimation(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(), ReanimationType::REANIM_ZENGARDEN_FERTILIZER, Effects::animations->mVisualTimeNs);
			Reanimation* aFertilizerReanim = Effects::ReanimationGet(aFertilizerReanimID);
			aFertilizerReanim->PlayReanim(ReanimActions::ZenGarden_fertilizer::bag, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 24.0f);
			aFertilizerReanim->ApplyRate(0.0f);

			aCrazyDaveReanim->AttachReanimToTrackIndex(ReanimTracks::CrazyDave::Dave_handinghand, aFertilizerReanimID, 102.0f, 412.0f);
			if (aCrazyDaveReanim->UpdateAt(Effects::animations->mVisualTimeNs, Sexy::gUpdateIntervalNs))
			{
				CrazyDave::Die();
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

			const auto aTreeFoodReanimID = Effects::NewReanimation(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(), ReanimationType::REANIM_TREEOFWISDOM_TREEFOOD, Effects::animations->mVisualTimeNs);
			Reanimation* aTreeFoodReanim = Effects::ReanimationGet(aTreeFoodReanimID);
			aTreeFoodReanim->PlayReanim(ReanimActions::TreeFood::bag, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 24.0f);
			aTreeFoodReanim->ApplyRate(0.0f);

			aCrazyDaveReanim->AttachReanimToTrackIndex(ReanimTracks::CrazyDave::Dave_handinghand, aTreeFoodReanimID, 102.0f, 412.0f);
			if (aCrazyDaveReanim->UpdateAt(Effects::animations->mVisualTimeNs, Sexy::gUpdateIntervalNs))
			{
				CrazyDave::Die();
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

			const auto aMoneyBagReanimID = Effects::NewReanimation(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(), ReanimationType::REANIM_ZENGARDEN_FERTILIZER, Effects::animations->mVisualTimeNs);
			Reanimation* aMoneyBagReanim = Effects::ReanimationGet(aMoneyBagReanimID);
			aMoneyBagReanim->PlayReanim(ReanimActions::ZenGarden_fertilizer::bag, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 24.0f);
			aMoneyBagReanim->ApplyRate(0.0f);
			aMoneyBagReanim->SetVariantOption(ReanimTrackId::bag, ReanimOptions::ZenGarden_fertilizer::bag::MONEYBAG);

			aCrazyDaveReanim->AttachReanimToTrackIndex(ReanimTracks::CrazyDave::Dave_handinghand, aMoneyBagReanimID, 90.0f, 405.0f);
			if (aCrazyDaveReanim->UpdateAt(Effects::animations->mVisualTimeNs, Sexy::gUpdateIntervalNs))
			{
				CrazyDave::Die();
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
void CrazyDave::StopTalking()
{
	bool aDoneHanding = true;
	if (aDoneHanding && CrazyDave::state == CrazyDaveState::CRAZY_DAVE_HANDING_TALKING)
	{
		CrazyDave::DoneHanding();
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
	CrazyDave::StopSound();
}

//0x455040
void CrazyDave::Update()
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
		CrazyDave::Die();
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
			ReanimationID blinkID;
			Reanimation* aBlinkReanim = Effects::NewAttachedReanimation(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(), ReanimationType::REANIM_CRAZY_DAVE, Effects::animations->mVisualTimeNs, &blinkID);
			aBlinkReanim->SetFramesForLayer(ReanimActions::CrazyDave::anim_blink);
			aBlinkReanim->ChangeLoopType(ReanimLoopType::REANIM_PLAY_ONCE_FULL_LAST_FRAME_AND_HOLD);
			aBlinkReanim->ApplyRate(15.0f);
			if (!aBlinkReanim->AttachToAnotherReanimation(aCrazyDaveReanim, ReanimTrackId::Dave_head, blinkID))
				return;
			aBlinkReanim->mColorOverride = aCrazyDaveReanim->mColorOverride;
			aCrazyDaveReanim->ApplyLook(ReanimLook::DaveBlink);
			CrazyDave::blinkReanimID = blinkID;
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
		CrazyDave::Die();
		return;
	}
}

//0x4552F0
void CrazyDave::Draw(Graphics* g)
{
	Reanimation* aCrazyDaveReanim = Effects::ReanimationTryToGet(CrazyDave::reanimID);
	if (aCrazyDaveReanim == nullptr)
		return;

	if (CrazyDave::messageText.size())
	{
		auto bubble = ReanimSprites::SpeechBubble2;
		int aPosX = 285;
		int aPosY = 20;
		if (App::GetDialog(Dialogs::DIALOG_STORE))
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
int Lawn::GetNumPreloadingTasks()
{
	int aTaskCount = 10;
	if (Lawn::playerInfo)
	{
		for (SeedType i = SeedType::SEED_PEASHOOTER; i < SeedType::NUM_SEED_TYPES; i = (SeedType)((int)i + 1))
		{
			if (Lawn::SeedTypeAvailable(i) || Lawn::HasFinishedAdventure())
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
void Lawn::PreloadForUser()
{
	int aNumTasks = App::completedLoadingThreadTasks + Lawn::GetNumPreloadingTasks();
	if (UI::titleScreen && UI::titleScreen->mQuickLoadKey != KeyCode::KEYCODE_UNKNOWN)
	{
		App::completedLoadingThreadTasks = aNumTasks;
		return;
	}

	ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_PUFF, true);
	ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_LAWN_MOWERED_ZOMBIE, true);
	ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_READYSETPLANT, true);
	App::completedLoadingThreadTasks += 68;
	ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_FINAL_WAVE, true);
	ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_SUN, true);
	ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_TEXT_FADE_ON, true);
	App::completedLoadingThreadTasks += 68;
	ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_ZOMBIE, true);
	App::completedLoadingThreadTasks += 68;
	ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_ZOMBIE_NEWSPAPER, true);
	App::completedLoadingThreadTasks += 68;
	ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_SELECTOR_SCREEN, true);
	App::completedLoadingThreadTasks += 340;
	ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_ZOMBIE_HAND, true);
	App::completedLoadingThreadTasks += 68;

	if (Lawn::playerInfo)
	{
		for (SeedType i = SeedType::SEED_PEASHOOTER; i < SeedType::NUM_SEED_TYPES; i = (SeedType)((int)i + 1))
		{
			if (Lawn::SeedTypeAvailable(i) || Lawn::HasFinishedAdventure())
			{
				Plant::PreloadPlantResources(i);
				App::completedLoadingThreadTasks += 68;

				if (UI::titleScreen && UI::titleScreen->mQuickLoadKey != KeyCode::KEYCODE_UNKNOWN)
				{
					App::completedLoadingThreadTasks = aNumTasks;
					return;
				}

				if (App::shuttingDown || App::closeRequested)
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
			App::completedLoadingThreadTasks += 68;

			if (UI::titleScreen && UI::titleScreen->mQuickLoadKey != KeyCode::KEYCODE_UNKNOWN)
			{
				App::completedLoadingThreadTasks = aNumTasks;
				return;
			}

			if (App::shuttingDown || App::closeRequested)
			{
				return;
			}
		}
	}

	if (App::completedLoadingThreadTasks != aNumTasks)
	{
		throw std::runtime_error(StrFormat("Preload task count mismatch: expected %d, completed %d",
			aNumTasks, App::completedLoadingThreadTasks.load()));
	}
}

//0x455AA0
SexyString Lawn::Pluralize(int theCount, const SexyChar* theSingular, const SexyChar* thePlural)
{
	if (theCount == 1)
	{
		return TodReplaceNumberString(theSingular, UiTextPlaceholder::Count, theCount);
	}

	return TodReplaceNumberString(thePlural, UiTextPlaceholder::Count, theCount);
}

//0x455BA0
int Lawn::GetNumTrophies(ChallengePage thePage)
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
int Lawn::TrophiesNeedForGoldSunflower()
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
bool Lawn::EarnedGoldTrophy()
{
	return Lawn::HasFinishedAdventure() && Lawn::TrophiesNeedForGoldSunflower() <= 0;
}

void Lawn::FinishZenGardenToturial()
{
	Lawn::boardResult = BoardResult::BOARDRESULT_WON;
	Lawn::KillBoard();
	Lawn::PreNewGame(GameMode::GAMEMODE_ADVENTURE, false);
}

//0x455C90
bool Lawn::IsTrialStageLocked()
{
	if (Lawn::debugTrialLocked)
		return true;

	if (Lawn::drm && Lawn::drm->QueryData())
		return false;

	return Lawn::trialType == TrialType::TRIALTYPE_STAGELOCKED;
}

//0x455CC0
void Lawn::InitializeTrial()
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
SexyString Lawn::GetMoneyString(int theAmount)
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
bool Cheats::CanDoPinataMode()
{
	if (Lawn::playerInfo == nullptr)
		return false;

	return Lawn::playerInfo->mChallengeRecords[(int)GameMode::GAMEMODE_TREE_OF_WISDOM] >= 1000;
}

//0x456080
bool Cheats::CanDoDanceMode()
{
	if (Lawn::playerInfo == nullptr)
		return false;

	return Lawn::playerInfo->mChallengeRecords[(int)GameMode::GAMEMODE_TREE_OF_WISDOM] >= 500;
}

//0x4560A0
bool Cheats::CanDoDaisyMode()
{
	if (Lawn::playerInfo == nullptr)
		return false;

	return Lawn::playerInfo->mChallengeRecords[(int)GameMode::GAMEMODE_TREE_OF_WISDOM] >= 100;
}

//0x4560C0
void Lawn::PlaySample(int theSoundNum)
{
    if (Lawn::muteSoundsForCutscene || !App::soundManager)
        return;
    if (auto* sound = AcquireSoundWithFoleyCleanup(*App::soundManager, Lawn::soundSystem, theSoundNum))
        sound->Play(false, true);
}

//0x4560E0
void UI::SwitchScreenMode(bool wantWindowed, bool force)
{
	App::ApplyScreenMode(wantWindowed, force);

	NewOptionsDialog* aNewOptionsDialog = (NewOptionsDialog*)App::GetDialog(Dialogs::DIALOG_NEWOPTIONS);
	if (aNewOptionsDialog)
	{
		// 同步显示状态，不回调：listener 回调会在切换刚结束时反向触发
		// CheckboxChecked，叠加进尚未稳定的模式状态。
#if defined(__ANDROID__)
        aNewOptionsDialog->mFullscreenCheckbox->SetChecked(false, false);
#else
		aNewOptionsDialog->mFullscreenCheckbox->SetChecked(!App::isWindowed, false);
#endif
	}
}

/* #################################################################################################### */

void UI::FinishModelessDialogs()
{
	// These dialogs retain Board-owned objects while their modal wait pumps
	// messages. End them before KillBoard starts tearing those owners down.
	if (Lawn::zenGarden)
		Lawn::zenGarden->CancelPendingSale();
	UI::KillDialog(Dialogs::DIALOG_CONFIRM_RESTART);
	UI::KillDialog(Dialogs::DIALOG_CONFIRM_BACK_TO_MAIN);
	UI::KillDialog(Dialogs::DIALOG_PURCHASE_PACKET_SLOT);
	UI::KillDialog(Dialogs::DIALOG_PAUSED);
	UI::KillDialog(Dialogs::DIALOG_ALMANAC);
	UI::KillNewOptionsDialog();
}

