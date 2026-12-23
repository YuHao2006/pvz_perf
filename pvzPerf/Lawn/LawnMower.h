#pragma once
#include "misc/SimulationTime.h"
#include "ConstEnums.h"
#include "misc/Rect.h"

class LawnApp;
class Board;
class Zombie;
namespace Sexy
{
    class Graphics;
};
using namespace Sexy;

class LawnMower
{
public:
    LawnApp*            mApp;                   //+0x0
    Board*              mBoard;                 //+0x4
    float               mPosX;                  //+0x8
    float               mPosY;                  //+0xC
    int                 mRow;                   //+0x14
    ReanimationID       mReanimID = REANIMATIONID_NULL;              //+0x1C
    LawnMowerState      mMowerState;            //+0x2C
    LawnMowerType       mMowerType;             //+0x34
    float               mAltitude;              //+0x38
    MowerHeight         mMowerHeight;           //+0x3C
    int                 mLastPortalX;           //+0x40
    bool                mVisible;               //+0x31

    std::int64_t                      mChompEndTimeNs;          //+0x20
    std::int64_t                      mRollingInStartTimeNs;      //+0x24
    std::int64_t                      mSquishEndTimeNs;       //+0x28


private:
    void Initialize(Board& board, int row);

public:
    LawnMower() = default;
    LawnMower(Board& board, int row);
    void                LawnMowerInitialize(int theRow);
    void                StartMower();
    [[nodiscard]] bool Update();
    void                Draw(Graphics* g);
    Rect                GetLawnMowerAttackRect();
    void                UpdatePool();
    void                MowZombie(Zombie* theZombie);
    void                SquishMower();
    /*inline*/ void     EnableSuperMower(bool theEnable);
};

