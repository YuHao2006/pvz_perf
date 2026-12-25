#include "Lawn/Board.h"
#include "Lawn/Zombie.h"
#include "Lawn/System/LevelSaveFormat.h"
#include "Sexy.TodLib/Reanimator.h"
#include <cstddef>
#include <cstdio>

int main()
{
    const auto state = offsetof(Board, mPaused);
    std::printf("{\"boardSize\":%zu,\"stateOffset\":%zu,\"boardSymbol\":\"UI::board\"",
        sizeof(Board), state);
#define FIELD(member) std::printf(",\"" #member "\":%zu", offsetof(Board, member) - state)
    FIELD(mPaused);
    FIELD(mLevel);
    FIELD(mBackground);
    FIELD(mSunMoney);
    FIELD(mNumWaves);
    // Keep the historical inspector's key while using the current native field.
    std::printf(",\"mMainCounter\":%zu", offsetof(Board, mLevelTimeNs) - state);
    FIELD(mCurrentWave);
    FIELD(mTotalSpawnedWaves);
    FIELD(mTutorialState);
    FIELD(mTutorialTimer);
    FIELD(mZombieHealthToNextWave);
    FIELD(mZombieHealthWaveStart);
    FIELD(mNextZombieWaveTimeNs);
    FIELD(mZombieWaveCountdownDurationNs);
    FIELD(mHugeWaveCueLimitNs);
    FIELD(mLevelComplete);
    FIELD(mBoardFadeOutCounter);
    FIELD(mNextSurvivalStageCounter);
    FIELD(mLevelAwardSpawned);
    FIELD(mTimeStopEnd);
    FIELD(mZombiesInWave);
#undef FIELD
    std::printf(",\"zombieSize\":%zu,\"zombieSlotSize\":%zu,\"zombieFields\":{",
        sizeof(Zombie), sizeof(decltype(BoardState::zombies)::value_type));
    // Native clocks are absolute. Retired slots are tracked outside the actors.
    std::printf("\"mX\":%zu,\"mY\":%zu,\"mVelX\":%zu,\"mBirthTimeNs\":%zu,"
        "\"mZombiePhase\":%zu,\"mFromWave\":%zu,\"mBodyHealth\":%zu,\"mVisible\":%zu,"
        "\"mBodyReanimID\":%zu,\"mIceTrapEndTimeNs\":%zu,\"mButteredEndTimeNs\":%zu,"
        "\"mYuckyFace\":%zu,\"mYuckyFaceStartTimeNs\":%zu,\"mOriginalAnimRate\":%zu,"
        "\"mScaleZombie\":%zu,\"mIsEating\":%zu},\"reanimFields\":{",
        offsetof(Zombie, mX), offsetof(Zombie, mY), offsetof(Zombie, mVelX),
        offsetof(Zombie, mBirthTimeNs), offsetof(Zombie, mZombiePhase),
        offsetof(Zombie, mFromWave), offsetof(Zombie, mBodyHealth),
        // The historical DAT64 v1 record stores the animation ID here.
        offsetof(Zombie, mVisible), std::size_t{292},
        offsetof(Zombie, mIceTrapEndTimeNs), offsetof(Zombie, mButteredEndTimeNs),
        offsetof(Zombie, mYuckyFace), offsetof(Zombie, mYuckyFaceStartTimeNs),
        offsetof(Zombie, mOriginalAnimRate), offsetof(Zombie, mScaleZombie),
        offsetof(Zombie, mIsEating));
    std::printf("\"mStartTimeNs\":%zu,\"mAnimRate\":%zu,\"mLoopType\":%zu,\"mLoopCount\":%zu,"
        "\"mFrameStart\":%zu,\"mFrameCount\":%zu,\"mFrameAgeNs\":%zu},\"poolLayouts\":[",
        offsetof(Reanimation, mStartTimeNs), offsetof(Reanimation, mAnimRate),
        offsetof(Reanimation, mLoopType), offsetof(Reanimation, mLoopCount),
        offsetof(Reanimation, mFrameStart), offsetof(Reanimation, mFrameCount),
        offsetof(Reanimation, mFrameAgeNs));
    for (int i = 0; i < 11; ++i) {
        const auto& item = LevelSaveFormat::RECORD_LAYOUTS[i];
        std::printf("%s{\"size\":%u,\"slot\":%u}", i ? "," : "", item.mDat64Size, item.mDat64ArraySlotSize);
    }
    std::puts("]}");
}
