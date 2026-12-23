#pragma once
#include "misc/SimulationTime.h"
#include "misc/KeyCodes.h"
#include "Zombie.h"
#include <vector>

using namespace Sexy;
class LawnApp;
class Board;
class ChallengeScreen;

class CutScene
{
public:
    std::vector<ParticleClusterID> mVisualParticleIDs; // Cutscene-owned effects; never part of the level save.
    LawnApp*                    mApp;                             //+0x0
    Board*                      mBoard;                           //+0x4
    float                       mCameraOffsetX = 0;
    std::int64_t                         mCutsceneTimeNs;                    //+0x8
    int                         mSodTime;                         //+0xC
    int                         mReadySetPlantTime;               //+0x14
    int                         mFogTime;                         //+0x18
    int                         mBossTime;                        //+0x1C
    int                         mCrazyDaveTime;                   //+0x20
    int                         mLawnMowerTime;                   //+0x24
    int                         mCrazyDaveDialogStart;            //+0x28
    bool                        mSeedChoosing;                    //+0x2C
    ReanimationID               mZombiesWonReanimID = REANIMATIONID_NULL;              //+0x30
    bool                        mPreloaded;                       //+0x34
    bool                        mPlacedZombies;                   //+0x35
    bool                        mPlacedLawnItems;                 //+0x36
    int                         mCrazyDaveLastTalkIndex;          //+0x3C �����������Ļ��ı�š�
    bool                        mUpsellHideBoard;                 //+0x40 ���������عؿ����桿
    ChallengeScreen*            mUpsellChallengeScreen;           //+0x44 �����������С��Ϸ���桿
    bool                        mPreUpdatingBoard;                //+0x48 ���������ý׶εĹؿ�Ԥ���¡�

public:
    CutScene();
    ~CutScene();

    void                        StartLevelIntro();
    void                        CancelIntro();
    void                        Update();
    TodParticleCluster*           AddVisualParticle(float x, float y, BoardDrawPlacement thePlacement, ParticleEffect effect);
    void                        UpdateVisualParticles(std::int64_t nowNs, std::uint64_t clockDeltaNs, bool simulate);
    void                        AnimateBoard(std::int64_t previousNs);
    void                        UpdateSeedChooserCamera();
    /*inline*/ void             StartSeedChooser();
    /*inline*/ void             EndSeedChooser();
    float CalcPosition(std::int64_t theStartNs, std::int64_t theEndNs, float thePositionStart, float thePositionEnd);
    void                        PlaceStreetZombies();
    void                        PlaceAZombie(ZombieType theZombieType, int theGridX, int theGridY);
    bool                        CanZombieGoInGridSpot(ZombieType theZombieType, int theGridX, int theGridY, bool theZombieGrid[5][5]);
    /*inline*/ bool             IsSurvivalRepick();
    /*inline*/ bool             IsAfterSeedChooser();
    void                        AddFlowerPots();
    void                        UpdateZombiesWon(std::int64_t previousNs);
    void                        StartZombiesWon();
    /*inline*/ bool             ShowZombieWalking();
    /*inline*/ bool             IsCutSceneOver();
    void                        ZombieWonClick();
    void                        MouseDown(int theX, int theY);
    void                        KeyDown(KeyCode theKey);
    /*inline*/ void             AdvanceCrazyDaveDialog(bool theJustSkipping);
    void                        ShowShovel();
    bool                        CanGetPacketUpgrade();
    bool                        CanGetPacketUpgrade(int theIndex);
    void                        FindPlaceForStreetZombies(ZombieType theZombieType, bool theZombieGrid[5][5], int& thePosX, int& thePosY);
    void                        FindAndPlaceZombie(ZombieType theZombieType, bool theZombieGrid[5][5]);
    static /*inline*/ bool      Is2x2Zombie(ZombieType theZombieType);
    void                        PreloadResources();
    /*inline*/ bool             IsBeforePreloading();
    /*inline*/ bool             IsShowingCrazyDave();
    bool                        IsNonScrollingCutscene();
    bool                        IsScrolledLeftAtStart();
    /*inline*/ bool             IsInShovelTutorial();
    void                        PlaceLawnItems();
    bool                        CanGetSecondPacketUpgrade();
    int                         ParseDelayTimeFromMessage();
    int                         ParseTalkTimeFromMessage();
    void                        ClearUpsellBoard();
    void                        LoadIntroBoard();
    /*inline*/ void             AddUpsellZombie(ZombieType theZombieType, int thePixelX, int theGridY);
    void                        LoadUpsellBoardPool();
    void                        LoadUpsellBoardFog();
    void                        LoadUpsellChallengeScreen();
    void                        LoadUpsellBoardRoof();
    void                        DrawUpsell(Graphics* g);
    void                        UpdateIntro(std::int64_t previousNs);
    void                        DrawIntro(Graphics* g);
    /*inline*/ bool             ShouldRunUpsellBoard();
};

