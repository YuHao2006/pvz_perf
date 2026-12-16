#pragma once
#include "misc/TimeCounter.h"
#include "ConstEnums.h"

#define NUM_MOTION_TRAIL_FRAMES 12

class LawnApp;
class Board;
class Zombie;
namespace Sexy
{
	class Graphics;
};

class MotionTrailFrame
{
public:
	float					mPosX;
	float					mPosY;
	std::int64_t			mAnimClock;
};

class GridItem
{
public:
    struct PotContents
    {
        ZombieType zombie;
        SeedType seed;
        ScaryPotType type;
        int sunCount;
    };
    struct SnailTrail
    {
        MotionTrailFrame frames[NUM_MOTION_TRAIL_FRAMES];
        int count;
    };

    LawnApp* mApp;
    Board* mBoard;
    union
    {
        PotContents mPot;
        SnailTrail* mTrail;
    };
    union
    {
        std::int64_t mStateStartTimeNs; // Grave appearance / aquarium-brain age.
        std::int64_t mStateEndTimeNs;
        int mBrainHealth;
    };
    std::int64_t mTransparencyTimeNs;
    double mRootWorldX = 0;
    double mRootSample = 0;
    std::int64_t mRootPeriodNs = 0;
    GridItemType mGridItemType = GRIDITEM_NONE;
    GridItemState mGridItemState;
    int mGridX;
    int mGridY;
    float mPosX;
    float mPosY;
    float mGoalX;
    float mGoalY;
    ReanimationID mGridItemReanimID;
    ParticleClusterID mGridItemParticleID;
    ReanimationID mRootReanimID = ReanimationID::REANIMATIONID_NULL;
    std::uint32_t mRootGeneration = 0;
    std::int32_t mRootDirection = 0;
    float mRootLastOutputX = 0;
    bool mRootChocolate = false;
    bool mDead;
    bool mHighlighted;
    bool mTransparencyIncreasing;

    GridItem(const GridItem&) = delete;
    GridItem& operator=(const GridItem&) = delete;
    ~GridItem()
    {
        if (mGridItemType == GRIDITEM_STINKY)
            delete mTrail;
    }
    void ResetTypeState(GridItemType type)
    {
        auto* trail = type == GRIDITEM_STINKY ? new SnailTrail{} : nullptr;
        if (mGridItemType == GRIDITEM_STINKY)
            delete mTrail;
        mGridItemType = type;
        if (trail)
            mTrail = trail;
        else
            mPot = {ZOMBIE_INVALID, SEED_NONE, SCARYPOT_NONE, 0};
    }

	GridItem();

	void					DrawLadder(Sexy::Graphics* g);
	void					DrawCrater(Sexy::Graphics* g);
	void					DrawGraveStone(Sexy::Graphics* g);
	void					GridItemDie();
	void					AddGraveStoneParticles();
	void					DrawGridItem(Sexy::Graphics* g);
	void					DrawChocolateHint(Sexy::Graphics* g);
	void					OpenPortal();
	void					Update();
	void					ClosePortal();
	void					DrawScaryPot(Sexy::Graphics* g);
	void					UpdateScaryPot();
	void					UpdatePortal();
	void					DrawSquirrel(Sexy::Graphics* g);
	void					UpdateRake();
	Zombie*					RakeFindZombie();
	void					DrawIZombieBrain(Sexy::Graphics* g);
	void					UpdateBrain();
	void					DrawStinky(Sexy::Graphics* g);
	/*inline*/ bool			IsOpenPortal();
};

