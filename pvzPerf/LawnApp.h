#pragma once
#include "misc/SimulationTime.h"
#include "ResourceGroupId.h"
#include "ConstEnums.h"
#include "SexyAppFramework/SexyAppBase.h"
#include "Sexy.TodLib/TodFoley.h"
#include "Sexy.TodLib/EffectPools.h"
#include "Sexy.TodLib/generated/DaveDialogueMetadata.h"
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
    extern bool cacheFramesPrebuilt;
    extern int randomSeed;
    extern PopDRMComm* drm;
    extern TrialType trialType;
    extern bool debugTrialLocked;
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
    void Initialize();
    void Release();
    void InitializeTrial();
    void LoadingThreadProc();
    void LoadingCompleted();
    void LoadingThreadCompleted();
    void HandleCmdLineParam(const std::string& theParamName, const std::string& theParamValue);
    void KillBoard();
    void MakeNewBoard();
    void StartPlaying();
    bool TryLoadGame();
    void NewGame();
    void PreNewGame(GameMode theGameMode, bool theLookForSavedGame);
    void Shutdown();
    void Load();
    void UpdateFrames();
    bool UpdateApp();
    void PlaySample(int theSoundNum);
    void FastLoad(GameMode theGameMode);
    SexyString GetStageString(int theLevel);
    void CheckForGameEnd();
    void CloseRequestAsync();
    int GetSeedsAvailable();
    bool HasSeedType(SeedType theSeedType);
    bool SeedTypeAvailable(SeedType theSeedType);
    void EndLevel();
    bool IsIceDemo();
    SeedType GetAwardSeedForLevel(int theLevel);
    bool CanShowAlmanac();
    bool IsNight();
    bool CanShowStore();
    void PreloadForUser();
    int GetNumPreloadingTasks();
    SexyString Pluralize(int theCount, const SexyChar* theSingular, const SexyChar* thePlural);
    int GetNumTrophies(ChallengePage thePage);
    bool EarnedGoldTrophy();
    bool CanShowZenGarden();
    SexyString GetMoneyString(int theAmount);
    bool CanPauseNow();
    int TrophiesNeedForGoldSunflower();
    void LoadGroup(const ResourceGroupId theGroup, int theGroupAveMsToLoad);
    bool IsTrialStageLocked();
    void FinishZenGardenToturial();
    bool SaveFileExists();
}

namespace Effects
{
    extern std::optional<Effects::Session> sessionStorage;
    [[nodiscard]] ReanimationID NewReanimation(float x, float y, BoardDrawPlacement placement, ReanimationType type, std::int64_t nowNs);
    [[nodiscard]] Reanimation* NewAttachedReanimation(float x, float y, BoardDrawPlacement placement, ReanimationType type, std::int64_t nowNs, ReanimationID* outID = nullptr);
    [[nodiscard]] Reanimation* NewReanimationPtr(float x, float y, BoardDrawPlacement placement, ReanimationType type, std::int64_t nowNs);
    ParticleClusterID AddTodParticle(float theX, float theY, BoardDrawPlacement thePlacement, ParticleEffect theEffect,
                                    std::int64_t nowNs, std::uint32_t theVariant = 0, ParticleOwner owner = ParticleOwner::Scene,
                                    float instanceScale = 1.0f);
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
    _Font* GetDebugFont();
    bool KillNewOptionsDialog();
    void LostFocus();
    void ConfirmQuit();
    void DoUserDialog();
    void FinishUserDialog(bool isYes);
    void DoCreateUserDialog();
    void DoCheatDialog();
    void FinishCheatDialog(bool isYes);
    void FinishCreateUserDialog(bool isYes);
    void DoConfirmDeleteUserDialog(const SexyString& theName);
    void FinishConfirmDeleteUserDialog(bool isYes);
    void DoRenameUserDialog(const SexyString& theName);
    void FinishRenameUserDialog(bool isYes);
    void FinishNameError(int theId);
    void FinishRestartConfirmDialog();
    void DoConfirmSellDialog(const SexyString& theMessage);
    void FinishTimesUpDialog();
    void ShowGameSelector();
    void KillGameSelector();
    void ShowAwardScreen(AwardType theAwardType, bool theShowAchievements);
    void KillAwardScreen();
    void ShowSeedChooserScreen();
    void KillSeedChooserScreen();
    void DoBackToMain();
    void DoConfirmBackToMain();
    void DoNewOptions(bool theFromGameSelector);
    void DoContinueDialog();
    void DoPauseDialog();
    void FinishModelessDialogs();
    Dialog* DoDialog(int theDialogId, bool isModal, const SexyString& theDialogHeader, const SexyString& theDialogLines, const SexyString& theDialogFooter, int theButtonMode);
    Dialog* DoDialogDelay(int theDialogId, bool isModal, const SexyString& theDialogHeader, const SexyString& theDialogLines, const SexyString& theDialogFooter, int theButtonMode);
    Dialog* NewDialog(int theDialogId, bool isModal, const SexyString& theDialogHeader, const SexyString& theDialogLines, const SexyString& theDialogFooter, int theButtonMode);
    bool KillDialog(int theDialogId);
    void ModalOpen();
    void ModalClose();
    void DialogButtonDepress(int dialogId, int buttonId);
    bool NeedPauseGame();
    void KillChallengeScreen();
    void ShowChallengeScreen(ChallengePage thePage);
    AlmanacDialog* DoAlmanacDialog(SeedType theSeedType = SeedType::SEED_NONE, ZombieType theZombieType = ZombieType::ZOMBIE_INVALID);
    bool KillAlmanacDialog();
    StoreScreen* ShowStoreScreen();
    void KillStoreScreen();
    int LawnMessageBox(int theDialogId, const SexyChar* theHeaderName, const SexyChar* theLinesName, const SexyChar* theButton1Name, const SexyChar* theButton2Name, int theButtonMode);
    void ShowCreditScreen();
    void KillCreditScreen();
    void CenterDialog(Dialog* theDialog, int theWidth, int theHeight);
    void SwitchScreenMode(bool wantWindowed, bool force);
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
    void ToggleSlowMo();
    void ToggleFastMo();
    bool CanDoPinataMode();
    bool CanDoDanceMode();
    bool CanDoDaisyMode();
}

namespace Profiles
{
    extern ProfileMgr* manager;
    extern LevelStats lastLevelStats;
    extern int playTimeActiveSession;
    extern int playTimeInactiveSession;
    extern bool sawYeti;
    void WriteToRegistry();
    void ReadFromRegistry();
    bool WriteCurrentUserConfig();
    void UpdatePlayTimeStats();
    bool UpdatePlayerProfileForFinishingLevel();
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
    SexyString GetText(int theMessageIndex);
    void Enter();
    void Update();
    void TalkIndex(int theMessageIndex);
    void TalkMessage(const SexyString& theMessage);
    void TalkMessage(SexyString theMessage, const DaveDialogueMetadata& theMetadata);
    void Leave();
    void Draw(Graphics* g);
    void Die();
    void StopTalking();
    bool AdvanceText();
    void DoneHanding();
    void StopSound();
}

extern bool gIsPartnerBuild;
