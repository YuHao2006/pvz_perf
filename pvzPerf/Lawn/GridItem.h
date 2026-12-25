#pragma once
#include "misc/SimulationTime.h"
#include "ConstEnums.h"

#define NUM_MOTION_TRAIL_FRAMES 12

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
        int count = 0;
        int head = 0;

        MotionTrailFrame& Push()
        {
            head = head ? head - 1 : NUM_MOTION_TRAIL_FRAMES - 1;
            if (count < NUM_MOTION_TRAIL_FRAMES)
                ++count;
            return frames[head];
        }

        const MotionTrailFrame& At(unsigned age) const
        {
            return frames[(head + age) % NUM_MOTION_TRAIL_FRAMES];
        }
    };

    GridItemType mGridItemType = GRIDITEM_NONE;
    GridItemState mGridItemState = GRIDITEM_STATE_NORMAL;
    int mGridX = 0;
    int mGridY = 0;
    float mPosX = 0;
    float mPosY = 0;
    ReanimationID mGridItemReanimID = ReanimationID::REANIMATIONID_NULL;
    ParticleClusterID mGridItemParticleID = ParticleClusterID::PARTICLECLUSTERID_NULL;
    union
    {
        std::int64_t mStateStartTimeNs; // Grave appearance / aquarium-brain age.
        std::int64_t mStateEndTimeNs = 0;
        int mBrainHealth;
    };
    std::int64_t mTransparencyTimeNs = 0;

    union
    {
        PotContents mPot = {ZOMBIE_INVALID, SEED_NONE, SCARYPOT_NONE, 0};
        std::uint16_t mPartnerPortalID; // Derived from live grid-item slots, never serialized.
    };
    float mGoalX = 0;
    float mGoalY = 0;
    bool mHighlighted = false;
    bool mTransparencyIncreasing = false;
    bool mRootChocolate = false;

    double mRootWorldX = 0;
    double mRootSample = 0;
    std::int64_t mRootPeriodNs = 0;
    ReanimationID mRootReanimID = ReanimationID::REANIMATIONID_NULL;
    std::uint32_t mRootGeneration = 0;
    std::int32_t mRootDirection = 0;
    float mRootLastOutputX = 0;

    GridItem(const GridItem&) = delete;
    GridItem& operator=(const GridItem&) = delete;
    void ResetTypeState(GridItemType type);

	GridItem();
	GridItem(Board& board, GridItemType type, int x, int y);

	void					DrawLadder(Board& board, Sexy::Graphics* g);
	void					DrawCrater(Board& board, Sexy::Graphics* g);
	void					DrawGraveStone(Board& board, Sexy::Graphics* g);
	void                    ReleaseEffects();
	void					AddGraveStoneParticles(Board& board, std::int64_t birthNs);
	void					DrawGridItem(Board& board, Sexy::Graphics* g);
	void					DrawChocolateHint(Sexy::Graphics* g);
	void					OpenPortal(Board& board, std::int64_t birthNs = -1);
	[[nodiscard]] bool Update(Board& board);
	void					ClosePortal(Board& board, std::int64_t birthNs = -1);
	void					DrawScaryPot(Board& board, Sexy::Graphics* g);
	void					UpdateScaryPot(Board& board);
	[[nodiscard]] bool UpdatePortal(Board& board);
	void					DrawSquirrel(Board& board, Sexy::Graphics* g);
    static constexpr int RakeWidth = 63;
    bool RakeWaiting() const
    {
        return mGridItemState == GRIDITEM_STATE_RAKE_ATTRACTING || mGridItemState == GRIDITEM_STATE_RAKE_WAITING;
    }
    void TriggerRake(Board& board);
    [[nodiscard]] bool UpdateRake(Board& board);
	Zombie*					RakeFindZombie(Board& board);
	void					DrawIZombieBrain(Board& board, Sexy::Graphics* g);
	void					DrawStinky(Board& board, Sexy::Graphics* g);
	/*inline*/ bool			IsOpenPortal();
};

