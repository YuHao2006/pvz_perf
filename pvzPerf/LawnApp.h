#pragma once
#include "misc/SimulationTime.h"
#include "ResourceGroupId.h"
#include "ConstEnums.h"
#include "SexyAppFramework/SexyAppBase.h"
#include "Sexy.TodLib/TodFoley.h"
#include "Sexy.TodLib/EffectPools.h"
#include "Sexy.TodLib/generated/DaveDialogueMetadata.h"
#include <atomic>
#include <optional>
#include <cstdint>

class Board;
struct BoardDrawPlacement;
class GameSelector;
class ChallengeDefinition;
class SeedChooserScreen;
class AwardScreen;
class CreditScreen;
class TodFoley;
class PoolEffect;
class ZenGarden;
class PottedPlant;
class TodParticleCluster;
class Reanimation;
class ReanimatorCache;
class ProfileMgr;
class PlayerInfo;
class Music;
class TitleScreen;
class PopDRMComm;
class ChallengeScreen;
class StoreScreen;
class AlmanacDialog;
class TypingCheck;

namespace Sexy
{
	class Dialog;
	class Graphics;
	class ButtonWidget;
};

enum FoleyType;

using namespace Sexy;

struct LevelStats
{
    int mUnusedLawnMowers = 0;
};

namespace Lawn
{
    extern TodFoley* soundSystem;
    extern GameMode gameMode;
    extern GameScenes gameScene;
    extern bool easyPlantingCheat;
    extern PoolEffect* poolEffect;
    extern ZenGarden* zenGarden;
    extern ReanimatorCache* reanimatorCache;
    extern PlayerInfo* playerInfo;
    extern std::uint64_t dancerClockNs;
    extern Music* music;
    extern BoardResult boardResult;
    extern bool muteSoundsForCutscene;
    bool IsAdventureMode();
    bool IsSurvivalMode();
    bool IsContinuousChallenge();
    bool IsArtChallenge();
    void PlayFoley(FoleyType theFoleyType);
    void PlayFoleyPitch(FoleyType theFoleyType, float thePitch);
    ChallengeDefinition& GetCurrentChallengeDef();
    bool IsChallengeWithoutSeedBank();
    bool IsShovelLevel();
    bool IsWallnutBowlingLevel();
    bool IsMiniBossLevel();
    bool IsSlotMachineLevel();
    bool IsLittleTroubleLevel();
    bool IsStormyNightLevel();
    bool IsFinalBossLevel();
    bool IsBungeeBlitzLevel();
    bool HasBeatenChallenge(GameMode theGameMode);
    PottedPlant* GetPottedPlantByIndex(int thePottedPlantIndex);
    bool IsSurvivalNormal(GameMode theGameMode);
    bool IsSurvivalHard(GameMode theGameMode);
    bool IsSurvivalEndless(GameMode theGameMode);
    bool HasFinishedAdventure();
    bool IsFirstTimeAdventureMode();
    bool CanSpawnYetis();
    bool IsScaryPotterLevel();
    bool IsEndlessScaryPotter(GameMode theGameMode);
    bool IsSquirrelLevel();
    bool IsIZombieLevel();
    bool IsWhackAZombieLevel();
    bool IsPuzzleMode();
    bool IsChallengeMode();
    bool IsEndlessIZombie(GameMode theGameMode);
    int GetCurrentChallengeIndex();
}

namespace Effects
{
    [[nodiscard]] ReanimationID NewReanimation(float x, float y, BoardDrawPlacement placement, ReanimationType type, std::int64_t nowNs);
    [[nodiscard]] Reanimation* NewReanimationPtr(float x, float y, BoardDrawPlacement placement, ReanimationType type, std::int64_t nowNs);
    ParticleClusterID AddTodParticle(float theX, float theY, BoardDrawPlacement thePlacement, ParticleEffect theEffect, std::int64_t nowNs, std::uint32_t theVariant = 0, ParticleOwner owner = ParticleOwner::Scene);
    TodParticleCluster* ParticleGet(ParticleClusterID theParticleID);
    TodParticleCluster* ParticleTryToGet(ParticleClusterID theParticleID);
    ReanimationID ReanimationGetID(Reanimation* theReanimation);
    Reanimation* ReanimationGet(ReanimationID theReanimationID);
    Reanimation* ReanimationTryToGet(ReanimationID theReanimationID);
    void ReleaseOwnedReanimation(ReanimationID& id);
    void RemoveReanimation(ReanimationID theReanimationID);
    void RemoveParticle(ParticleClusterID& id);
}

namespace UI
{
    extern Board* board;
    extern TitleScreen* titleScreen;
    extern GameSelector* gameSelector;
    extern SeedChooserScreen* seedChooserScreen;
    extern AwardScreen* awardScreen;
    extern CreditScreen* creditScreen;
    extern ChallengeScreen* challengeScreen;
    extern bool firstTimeGameSelector;
    // Invalidate pending modal actions when the board is replaced.
    extern std::uint64_t boardRevision;
}

namespace Cheats
{
    extern bool todCheatKeys;
    extern TypingCheck* konamiCheck;
    extern TypingCheck* mustacheCheck;
    extern TypingCheck* moustacheCheck;
    extern TypingCheck* superMowerCheck;
    extern TypingCheck* superMowerCheck2;
    extern TypingCheck* futureCheck;
    extern TypingCheck* pinataCheck;
    extern TypingCheck* danceCheck;
    extern TypingCheck* daisyCheck;
    extern TypingCheck* sukhbirCheck;
    extern bool mustacheMode;
    extern bool superMowerMode;
    extern bool futureMode;
    extern bool pinataMode;
    extern bool danceMode;
    extern bool daisyMode;
    extern bool sukhbirMode;
}

namespace Effects
{
    extern std::optional<Effects::Session> sessionStorage;
}

namespace Lawn
{
    extern bool cacheFramesPrebuilt;
    extern std::atomic<bool> closeRequest;
    extern int randomSeed;
    extern PopDRMComm* drm;
    extern TrialType trialType;
    extern bool debugTrialLocked;
}

namespace Profiles
{
    extern ProfileMgr* manager;
    extern LevelStats lastLevelStats;
    extern int playTimeActiveSession;
    extern int playTimeInactiveSession;
    extern bool sawYeti;
}

namespace CrazyDave
{
    extern ReanimationID reanimID;
    extern CrazyDaveState state;
    extern std::int64_t timeNs;
    extern Sexy::Deadline blinkCounter;
    extern ReanimationID blinkReanimID;
    extern int messageIndex;
    extern SexyString messageText;
    extern DaveDialogueMetadata dialogueMetadata;
}

class LawnApp : public SexyAppBase
{
public:
	_Font* GetDebugFont() override;
	LawnApp();
	virtual ~LawnApp();

	bool							KillNewOptionsDialog();
	virtual void					GotFocus();
	virtual void					LostFocus();
	virtual void					InitHook();
	virtual void					WriteToRegistry();
	virtual void					ReadFromRegistry();
	virtual void					LoadingThreadProc();
	virtual void					LoadingCompleted();
	virtual void					LoadingThreadCompleted();
	virtual bool					DebugKeyDown(int theKey);
	virtual void					HandleCmdLineParam(const std::string& theParamName, const std::string& theParamValue);
	void							ConfirmQuit();
	void							DoUserDialog();
	void							FinishUserDialog(bool isYes);
	void							DoCreateUserDialog();
	void							DoCheatDialog();
	void							FinishCheatDialog(bool isYes);
	void							FinishCreateUserDialog(bool isYes);
	void							DoConfirmDeleteUserDialog(const SexyString& theName);
	void							FinishConfirmDeleteUserDialog(bool isYes);
	void							DoRenameUserDialog(const SexyString& theName);
	void							FinishRenameUserDialog(bool isYes);
	void							FinishNameError(int theId);
	void							FinishRestartConfirmDialog();
	void							DoConfirmSellDialog(const SexyString& theMessage);
	void							FinishTimesUpDialog();
	void							KillBoard();
	void							MakeNewBoard();
	void							StartPlaying();
	bool							TryLoadGame();
	void							NewGame();
	void							PreNewGame(GameMode theGameMode, bool theLookForSavedGame);
	void							ShowGameSelector();
	void							KillGameSelector();
	void							ShowAwardScreen(AwardType theAwardType, bool theShowAchievements); // @Patoke: add argument
	void							KillAwardScreen();
	void							ShowSeedChooserScreen();
	void							KillSeedChooserScreen();
	void							DoHighScoreDialog();
	void							DoBackToMain();
	void							DoConfirmBackToMain();
	void							DoNewOptions(bool theFromGameSelector);
	/*inline*/ bool					WriteCurrentUserConfig();
	void							DoContinueDialog();
	void							DoPauseDialog();
	void							FinishModelessDialogs();
	virtual Dialog*					DoDialog(int theDialogId, bool isModal, const SexyString& theDialogHeader, const SexyString& theDialogLines, const SexyString& theDialogFooter, int theButtonMode);
	virtual Dialog*					DoDialogDelay(int theDialogId, bool isModal, const SexyString& theDialogHeader, const SexyString& theDialogLines, const SexyString& theDialogFooter, int theButtonMode);
	virtual void					Shutdown();
	virtual void					Init();
	virtual void					Start();
	virtual Dialog*					NewDialog(int theDialogId, bool isModal, const SexyString& theDialogHeader, const SexyString& theDialogLines, const SexyString& theDialogFooter, int theButtonMode);
	virtual bool					KillDialog(int theDialogId);
	virtual void					ModalOpen();
	virtual void					ModalClose();

	virtual bool					ChangeDirHook(const char* theIntendedPath);
	virtual void					ButtonPress(int theId);
	virtual void					ButtonDepress(int theId);
	virtual void					ButtonDownTick(int theId);
	virtual void					ButtonMouseEnter(int theId);
	virtual void					ButtonMouseLeave(int theId);
	virtual void					ButtonMouseMove(int theId, int theX, int theY);
	virtual void					UpdateFrames();
	virtual bool					UpdateApp();
	bool							NeedPauseGame();
	virtual void					ShowResourceError(bool doExit = false);
	void							ToggleSlowMo();
	void							ToggleFastMo();
	void							PlaySample(int theSoundNum);
	void							FastLoad(GameMode theGameMode);
	static SexyString				GetStageString(int theLevel);
	/*inline*/ void					KillChallengeScreen();
	void							ShowChallengeScreen(ChallengePage thePage);
	void							CheckForGameEnd();
	virtual void					CloseRequestAsync();
	AlmanacDialog*					DoAlmanacDialog(SeedType theSeedType = SeedType::SEED_NONE, ZombieType theZombieType = ZombieType::ZOMBIE_INVALID);
	bool							KillAlmanacDialog();
	int								GetSeedsAvailable();
	StoreScreen*					ShowStoreScreen();
	void							KillStoreScreen();
	bool							HasSeedType(SeedType theSeedType);
	/*inline*/ bool					SeedTypeAvailable(SeedType theSeedType);
	/*inline*/ void					EndLevel();
	inline bool						IsIceDemo() { return false; }
	static /*inline*/ SeedType		GetAwardSeedForLevel(int theLevel);
	SexyString						GetCrazyDaveText(int theMessageIndex);
	/*inline*/ bool					CanShowAlmanac();
	/*inline*/ bool					IsNight();
	/*inline*/ bool					CanShowStore();
	void							CrazyDaveEnter();
	void							UpdateCrazyDave();
	void							CrazyDaveTalkIndex(int theMessageIndex);
	void							CrazyDaveTalkMessage(const SexyString& theMessage);
	void							CrazyDaveTalkMessage(SexyString theMessage, const DaveDialogueMetadata& theMetadata);
	void							CrazyDaveLeave();
	void							DrawCrazyDave(Graphics* g);
	void							CrazyDaveDie();
	void							CrazyDaveStopTalking();
	void							PreloadForUser();
	int								GetNumPreloadingTasks();
	int								LawnMessageBox(int theDialogId, const SexyChar* theHeaderName, const SexyChar* theLinesName, const SexyChar* theButton1Name, const SexyChar* theButton2Name, int theButtonMode);
	void							ShowCreditScreen();
	void							KillCreditScreen();
	static SexyString				Pluralize(int theCount, const SexyChar* theSingular, const SexyChar* thePlural);
	int								GetNumTrophies(ChallengePage thePage);
	/*inline*/ bool					EarnedGoldTrophy();
	inline bool						IsExpired() { return false; }
	inline bool						IsDRMConnected() { return false; }
	/*inline*/ bool					CanShowZenGarden();
	static SexyString				GetMoneyString(int theAmount);
	bool							AdvanceCrazyDaveText();
	void							UpdatePlayTimeStats();
	void							BetaAddFile(std::vector<std::string>& theUploadFileList, std::string theFileName, std::string theShortName);
	bool							CanPauseNow();
	void							CrazyDaveDoneHanding();
	inline SexyString				GetCurrentLevelName() { return ("Unknown"); }
	/*inline*/ int					TrophiesNeedForGoldSunflower();
	void							LoadGroup(const ResourceGroupId theGroup, int theGroupAveMsToLoad);
//	void							TraceLoadGroup(const ResourceGroupId theGroup, int theGroupTime, int theTotalGroupWeigth, int theTaskWeight);
	void							CrazyDaveStopSound();
	/*inline*/ bool					IsTrialStageLocked();
	/*inline*/ void					FinishZenGardenToturial();
	bool							UpdatePlayerProfileForFinishingLevel();
	bool							SaveFileExists();
	/*inline*/ bool					CanDoPinataMode();
	/*inline*/ bool					CanDoDanceMode();
	/*inline*/ bool					CanDoDaisyMode();
	static /*inline*/ void			CenterDialog(Dialog* theDialog, int theWidth, int theHeight);

protected:
	virtual void					SwitchScreenMode(bool wantWindowed, bool force);
};

bool								LawnGetCloseRequest();


extern bool gIsPartnerBuild;
extern LawnApp* gLawnApp;  //0x6A9EC0


