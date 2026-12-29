#pragma once
#include "misc/SimulationTime.h"
#include "ConstEnums.h"
#include "GameConstants.h"
#include "Sexy.TodLib/FilterEffect.h"
#include "graphics/Graphics.h"
#include <array>
#include <optional>

#define BEGHOULED_MAX_GRIDSIZEX 8
#define BEGHOULED_MAX_GRIDSIZEY 5
#define ART_CHALLEGE_SIZE_X MAX_GRID_SIZE_X
#define MAX_PICK_GRID_SIZE 50

constexpr const int BEGHOULED_WINNING_SCORE = 75;
constexpr const int SLOT_MACHINE_WINNING_SCORE = 2000;
constexpr const int ZOMBIQUARIUM_WINNING_SCORE = 1000;
constexpr const int I_ZOMBIE_WINNING_SCORE = 5;
constexpr const int MAX_PORTALS = 4;
constexpr const int MAX_SQUIRRELS = 7;
constexpr const int MAX_SCARY_POTS = 54;
constexpr const int STORM_FLASH_TIME = 150;

using namespace Sexy;

class Board;
class Plant;
class Reanimation;
class Zombie;
class GridItem;
class SeedPacket;
class HitResult;
struct TodWeightedGridArray;

enum class ZombieSpawningUpdateResult
{
    USE_BOARD_WAVE_SCHEDULER,
    HANDLED_BY_CHALLENGE
};

enum BeghouledUpgrade
{
    BEGHOULED_UPGRADE_REPEATER,
    BEGHOULED_UPGRADE_FUMESHROOM,
    BEGHOULED_UPGRADE_TALLNUT,
    NUM_BEGHOULED_UPGRADES
};

struct BeghouledBoardState
{
	SeedType		        mSeedType[9][6];
};

class Challenge
{
public:
	using MouseDownFn = int (*)(Challenge&, int, int, int, HitResult&);

	Board*					mBoard;                                             //+0x4
	// Independent update phases can stop during dialogs, intros or repicks.
	std::int64_t mStateTimeNs = 0;
	std::int64_t mBeltTimeNs = 0;
	std::int64_t mWeatherTimeNs = 0;
    Sexy::Deadline                     mChallengeStateCounter;                             //+0x58
    Sexy::Deadline                     mConveyorBeltCounter;                               //+0x5C
    ChallengeState          mChallengeState;                                    //+0x54
    int                     mChallengeScore;                                    //+0x60
    int                    mShowBowlingLine;                                   //+0x64
    SeedType                mLastConveyorSeedType;                              //+0x68
    int                     mSurvivalStage;                                     //+0x6C
    int                     mSlotMachineRollCount;                              //+0x70
    ReanimationID           mReanimChallenge = REANIMATIONID_NULL;                                   //+0x74
    int                     mChallengeGridX;                                    //+0xA8
    int                     mChallengeGridY;                                    //+0xAC
    int                     mScaryPotterPots;                                   //+0xB0
    int                     mTreeOfWisdomTalkIndex;                             //+0xB8

    Sexy::Deadline                     mRainCounter;                                       //+0xB4
    ReanimationID           mReanimClouds[6] = {REANIMATIONID_NULL, REANIMATIONID_NULL, REANIMATIONID_NULL, REANIMATIONID_NULL, REANIMATIONID_NULL, REANIMATIONID_NULL};                                   //+0x78
    Sexy::Deadline                     mCloudsCounter[6];                                  //+0x90
    bool                    mStormDarkFramePending = false;

	int					mBeghouledMouseCapture;                             //+0x8
    int                     mBeghouledMouseDownX;                               //+0xC
    int                     mBeghouledMouseDownY;                               //+0x10
    int                     mBeghouledMatchesThisMove;                          //+0x50
    bool                    mBeghouledEated[9][6];                              //+0x14
    bool                    mBeghouledPurcasedUpgrade[NUM_BEGHOULED_UPGRADES];  //+0x4A

public:
    Challenge();

    void                    StartLevel();
    void                    BeghouledPopulateBoard();
    void                    LoadBeghouledBoardState(BeghouledBoardState* theState);
    SeedType                BeghouledPickSeed(int theGridX, int theGridY, BeghouledBoardState* theBoardState, int theAllowMatches);
    int                    BeghouledBoardHasMatch(BeghouledBoardState* theBoardState);
    /*inline*/ SeedType     BeghouledGetPlantAt(int theGridX, int theGridY, BeghouledBoardState* theBoardState);
    int                     BeghouledVerticalMatchLength(int theGridX, int theGridY, BeghouledBoardState* theBoardState);
    int                     BeghouledHorizontalMatchLength(int theGridX, int theGridY, BeghouledBoardState* theBoardState);
    /*inline*/ void         BeghouledDragStart(int x, int y);
    void                    BeghouledDragUpdate(int x, int y);
    int                    MouseMove(int x, int y);
    int                    MouseDown(int x, int y, int theClickCount, HitResult* theHitResult);
    int                    MouseUp(int x, int y);
    void                    ClearCursor();
    void                    BeghouledRemoveHorizontalMatch(int theGridX, int theGridY, BeghouledBoardState* theBoardState);
    void                    BeghouledRemoveVerticalMatch(int theGridX, int theGridY, BeghouledBoardState* theBoardState);
    void                    BeghouledRemoveMatches(BeghouledBoardState* theBoardState);
    void                    Update(std::uint64_t theLevelDeltaNs);
    void                    UpdateBeghouled();
    void                   UpdateBeghouledPlant(Plant* thePlant, std::optional<float>& maxStep);
    void                    BeghouledFallIntoSquare(int theGridX, int theGridY, BeghouledBoardState* theBoardState);
    void                    BeghouledMakePlantsFall(BeghouledBoardState* theBoardState);
    void                    ZombieAtePlant(int col, int row);
    void                    DrawBackdrop(Graphics* g);
    void                    DrawArtChallenge(Graphics* g);
    void                    CheckForCompleteArtChallenge(int theGridX, int theGridY);
    /*inline*/ SeedType     GetArtChallengeSeed(int theGridX, int theGridY);
    void                    PlantAdded(Plant* thePlant);
    PlantingReason          CanPlantAt(int theGridX, int theGridY, SeedType theSeedType);
    void                    DrawBeghouled(Graphics* g);
    int                    BeghouledIsValidMove(int theFromX, int theFromY, int theToX, int theToY, BeghouledBoardState* theBoardState);
    int                    BeghouledCheckForPossibleMoves(BeghouledBoardState* theBoardState);
    void                    BeghouledCheckStuckState();
    void                    InitZombieWavesSurvival();
    /*inline*/ void         InitZombieWavesFromList(ZombieType* theZombieList, int theListLength);
    void                    InitZombieWaves();
    /*inline*/ Rect         SlotMachineGetHandleRect();
    void                    UpdateSlotMachine();
    void                    DrawSlotMachine(Graphics* g);
    int                    UpdateToolTip(const HitResult& hit);
    void                    WhackAZombieSpawning();
    [[nodiscard]] ZombieSpawningUpdateResult UpdateZombieSpawning();
    void                    BeghouledClearCrater(int theCount);
    void                    MouseDownWhackAZombie(int theX, int theY);
    void                    DrawStormNight(Graphics* g);
    void                    UpdateStormyNight();
    void                    InitLevel();
    void                    SpawnZombieWave(std::int64_t spawnNs);
    void                    GraveDangerSpawnRandomGrave(std::int64_t birthNs = -1);
    void                    GraveDangerSpawnGraveAt(int theGridX, int theGridY, std::int64_t birthNs = -1);
    void                    SpawnLevelAward(int theGridX, int theGridY, std::int64_t birthNs = -1);
    void                    BeghouledScore(int theGridX, int theGridY, int theNumPlants, int theIsHorizontal);
    void                    DrawStormFlash(Graphics* g, std::int64_t theTimeNs, int theMaxAmount);
    void                    UpdateRainingSeeds();
    /*inline*/ void         PlayBossEnter();
    void                    UpdateConveyorBelt();
    void                    PortalStart();
    void                    UpdatePortalCombat();
    GridItem*               GetOtherPortal(GridItem* thePortal);
    void                    UpdatePortal(GridItem* thePortal);
    float                   PortalCombatRowSpawnWeight(int theGridY);
    // Local to one plant query. Extend the route only when a target misses the known segments.
    struct PortalTargetPath
    {
        struct Segment { int row, left, right; };
        std::array<Segment, 3> segments;
        std::size_t count = 0;
        GridItem* entrance = nullptr;
    };
    int                     CanTargetZombieWithPortals(Plant* thePlant, Zombie* theZombie);
    bool                    CanTargetZombieWithPortals(const Plant& plant, const Zombie& zombie, PortalTargetPath& path);
    GridItem*               GetPortalToRight(int theGridX, int theGridY);
    GridItem*               GetPortalAt(int theGridX, int theGridY);
    void                    MoveAPortal(std::int64_t birthNs);
    int                     GetPortalDistanceToMower(int theGridY);
    GridItem*               GetPortalToLeft(int theGridX, int theGridY);
    void                    BeghouledPacketClicked(SeedPacket* theSeedPacket);
    void                    BeghouledShuffle();
    /*inline*/ int         BeghouledCanClearCrater();
    void                    BeghouledUpdateCraters();
    Zombie*                 ZombiquariumSpawnSnorkle();
    void                    ZombiquariumPacketClicked(SeedPacket* theSeedPacket);
    void                    ZombiquariumMouseDown(int x, int y);
    void                    ZombiquariumDropBrain(int x, int y);
    void                    ZombiquariumUpdate();
    /*inline*/ void         ShovelAddWallnuts();
    void                    ScaryPotterPlacePot(ScaryPotType theScaryPotType, ZombieType theZombieType, SeedType theSeedType, int theCount, TodWeightedGridArray* theGridArray, int theGridArrayCount);
    void                    ScaryPotterStart();
    void                    ScaryPotterUpdate();
    void                    ScaryPotterOpenPot(unsigned slot, std::int64_t birthNs = -1);
    void                    ScaryPotterJackExplode(int thePosX, int thePosY, std::int64_t birthNs);
    int                    ScaryPotterIsCompleted();
    void                    ScaryPotterChangePotType(GridItemState thePotType, int theCount);
    void                    ScaryPotterPopulate();
    /*inline*/ void         ScaryPotterDontPlaceInCol(int theCol, TodWeightedGridArray* theGridArray, int theGridArrayCount);
    void                    ScaryPotterFillColumnWithPlant(int theCol, SeedType theSeedType, TodWeightedGridArray* theGridArray, int theGridArrayCount);
    void                    PuzzleNextStageClear();
    void                    ScaryPotterMalletPot(GridItem* theScaryPot);
    static ZombieType       IZombieSeedTypeToZombieType(SeedType theSeedType);
    static /*inline*/ int  IsZombieSeedType(SeedType theSeedType);
    void                    IZombieMouseDownWithZombie(int theX, int theY, int theClickCount);
    void                    IZombieStart();
    void                    IZombiePlacePlants(SeedType theSeedType, int theCount, int theGridY = -1);
    void                    IZombieUpdate();
    void                    IZombieDrawPlant(Graphics* g, Plant* thePlant, Reanimation& body);
    void                    IZombieSetPlantFilterEffect(Plant* thePlant, Reanimation& body, FilterEffect theFilterEffect);
    int                     ScaryPotterCountPots();
    void                    IZombieInitLevel();
    void                    DrawRain(Graphics* g);
    void                    DrawWeather(Graphics* g);
    void                    SquirrelUpdate();
    /*inline*/ int          SquirrelCountUncaught();
    void                    SquirrelStart();
    bool                    SquirrelFound(GridItem* theSquirrel, unsigned slot);
    void                    SquirrelChew(GridItem* theSquirrel);
    bool                    SquirrelUpdateOne(GridItem* theSquirrel, unsigned slot);
    void                    IZombieSetupPlant(Plant* thePlant);
    void                    UpdateRain();
    int                    IZombieEatBrain(Zombie* theZombie);
    unsigned                IZombieBrainSlot(Zombie* theZombie);
    GridItem*               IZombieGetBrainTarget(Zombie* theZombie);
    /*inline*/ void         IZombiePlacePlantInSquare(SeedType theSeedType, int theGridX, int theGridY = -1);
    void                    AdvanceCrazyDaveDialog();
    void                    BeghouledFlashPlant(int theFlashX, int theFlashY, int theFromX, int theFromY, int theToX, int theToY);
    void                    BeghouledFlashAMatch();
    int                    BeghouledFlashFromBoardState(BeghouledBoardState* theBoardState, int theFromX, int theFromY, int theToX, int theToY);
    void                    IZombiePlantDropRemainingSun(Plant* thePlant, int healthAfter = 0, std::int64_t birthNs = -1);
    void                    IZombieSquishBrain(GridItem* theBrain, std::int64_t birthNs = -1);
    void                    IZombieScoreBrain(int row, float x, float y, std::int64_t birthNs = -1);
    void                    LastStandUpdate();
    void                    WhackAZombiePlaceGraves(int theGraveCount, std::int64_t birthNs = -1);
    int                    BeghouledTwistSquareFromMouse(int theX, int theY, int& theGridX, int& theGridY);
    int                    BeghouledTwistValidMove(int theGridX, int theGridY, BeghouledBoardState* theBoardState);
    void                    BeghouledTwistMouseDown(int x, int y);
    int                    BeghouledTwistMoveCausesMatch(int theGridX, int theGridY, BeghouledBoardState* theBoardState);
    int                    BeghouledTwistFlashMatch(BeghouledBoardState* theBoardState, int theGridX, int theGridY);
    /*inline*/ void         BeghouledCancelMatchFlashing();
    void                    BeghouledStartFalling(ChallengeState theState);
    void                    BeghouledFillHoles(BeghouledBoardState* theBoardState, int theAllowMatches);
    /*inline*/ void         BeghouledMakeStartBoard();
    void                    BeghouledCreatePlants(BeghouledBoardState* theOldBoardState, BeghouledBoardState* theNewBoardState);
    void                    PuzzlePhaseComplete(int theGridX, int theGridY, std::int64_t birthNs = -1);
    /*inline*/ int         PuzzleIsAwardStage();
    void                    IZombiePlaceZombie(ZombieType theZombieType, int theGridX, int theGridY);
    void                    WhackAZombieUpdate();
    void                    LastStandCompletedStage();
    void                    TreeOfWisdomUpdate();
    void                    TreeOfWisdomFertilize();
    void                    TreeOfWisdomInit();
    /*inline*/ int         TreeOfWisdomMouseOn(int theX, int theY);
    /*inline*/ int          TreeOfWisdomGetSize();
    void                    TreeOfWisdomDraw(Graphics* g);
    /*inline*/ void         TreeOfWisdomNextGarden();
    /*inline*/ void         TreeOfWisdomToolUpdate(GridItem* theZenTool, unsigned slot);
    void                    TreeOfWisdomOpenStore();
    void                    TreeOfWisdomLeave();
    void                    TreeOfWisdomGrow();
    /*inline*/ void         TreeOfWisdomTool(int theMouseX, int theMouseY);
    int                    TreeOfWisdomHitTest(int theX, int theY, HitResult* theHitResult);
    void                    TreeOfWisdomBabble();
    void                    TreeOfWisdomGiveWisdom();
    void                    TreeOfWisdomSayRepeat();
    int                    TreeOfWisdomCanFeed();

    GridItem*               GetPortalLeftRight(int theGridX, int theGridY, int theToLeft = true);
};


class ZombieAllowedLevels
{
public:
    ZombieType                      mZombieType;
    int                             mAllowedOnLevel[50];
};
extern int gZombieWaves[NUM_LEVELS]; //0x6A34E8
extern ZombieAllowedLevels gZombieAllowedLevels[NUM_ZOMBIE_TYPES];  //0x6A35B0

