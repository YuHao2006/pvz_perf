#pragma once
#include <bitset>
#include <span>
#include <cstdint>
#include "misc/SimulationTime.h"
#include "ConstEnums.h"
#include "graphics/Graphics.h"
#include "GameConstants.h"
#include "SlotMachineMotion.h"

using namespace Sexy;
class Board;

constexpr const int CONVEYOR_SPEED = 4;

// One instance per seed bank draw. Only an upgrade reaching the cost and
// cooldown checks needs to inspect the lawn.
class UpgradeBases
{
    std::bitset<SEEDBANK_MAX> found;
    bool scanned = false;

public:
    bool Met(Board& board, int slot, SeedType seed);
};

class HitResult;
class SeedPacket
{
public:
    float mX = 0;
    float mY = 0;
    int mWidth = 0;
    int mHeight = 0;
    int mRow = -1;

    SeedType            mPacketType;                                //+0x34
    SeedType            mImitaterType;                              //+0x38
    int                 mIndex;                                     //+0x2C
    int                 mOffsetX;                                   //+0x30
    bool                mActive;                                    //+0x48
    bool                mRefreshing;                                //+0x49
    int                 mTimesUsed;                                 //+0x4C
    std::int64_t                      mRefreshStartTimeNs;                            //+0x24
    long long                 mCooldownDurationNs;                               //+0x28

    std::int64_t                      mSlotMachineEndTimeNs;                      //+0x3C
    float               mSlotMachiningPosition;
    SeedType            mSlotMachiningNextSeed;                     //+0x40

public:
    SeedPacket();

    void                Update();
    float               ConveyorDrawOffset() const;
    SeedType            EffectiveSeed() const
    {
        return mPacketType == SEED_IMITATER && mImitaterType != SEED_NONE ? mImitaterType : mPacketType;
    }
    void                Draw(Graphics* g, UpgradeBases* bases = nullptr);
    void                MouseDown(int x, int y, int theClickCount);
    bool                MouseHitTest(int theX, int theY, HitResult* theHitResult);
    void                Activate();
    /*inline*/ void     SetActivate(bool theActivate);
    void                PickNextSlotMachineSeed();
    void                WasPlanted();
    /*inline*/ void     SlotMachineStart();
    void                FlashIfReady();
    bool                CanPickUp();
    void                SetPacketType(SeedType theSeedType, SeedType theImitaterType = SeedType::SEED_NONE);
};

namespace BoardState::SeedPackets
{
    void Update(std::span<SeedPacket> packets);
}

class SeedBank
{
public:
    float mX = 0;
    float mY = 0;
    int mWidth = 0;
    int mHeight = 0;
    int mRow = -1;

    int				    mNumPackets;                    //+0x24
    SeedPacket		    mSeedPackets[SEEDBANK_MAX];     //+0x28
    int				    mCutSceneDarken;                //+0x348
    std::int64_t				    mBeltPhaseNs;           //+0x34C

public:
    SeedBank();
    void DrawSun(Graphics* g);

    void			    Draw(Graphics* g);
    bool			    MouseHitTest(int x, int y, HitResult* theHitResult);
    bool			    ContainsPoint(int theX, int theY);
    void			    AddSeed(SeedType theSeedType, bool thePlaceOnLeft = false, std::int64_t birthNs = -1);
    void			    RemoveSeed(int theIndex);
    int				    GetNumSeedsOnConveyorBelt();
    /*inline*/ int		CountOfTypeOnConveyorBelt(SeedType theSeedType);
    void			    UpdateConveyorBelt();
    void			    UpdateWidth();
    void			    RefreshAllPackets();
};

void				    DrawSeedPacket(Graphics* g, float x, float y, SeedType theSeedType, SeedType theImitaterType, float thePercentDark, int theGrayness, bool theDrawCost, bool theUseCurrentCost);

