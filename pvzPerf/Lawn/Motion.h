#pragma once
#include "Sexy.TodLib/Reanimator.h"
#include <cstdint>

struct TimedLinearMotion
{
    double origin = 0;
    std::int64_t startTimeNs = 0; // Absolute beginning of the current constant-rate segment.
    float rate = 0;
    bool bound = false;
};

// For actors created by an earlier pass of the same update.
std::uint64_t MotionStepNs(std::int64_t nowNs, std::int64_t birthNs, std::uint64_t stepNs);

float CheckedPosition(double value);

// Rebase when an input changes; constant velocity is sampled from total integer
// elapsed time, without feeding a rounded float position back into integration.
void AdvanceVelocity(float& position, float rate, std::uint64_t deltaNs, std::int64_t nowNs,
    TimedLinearMotion& motion);

float AdvanceRootVelocity(double root, float rate, std::uint64_t deltaNs, std::int64_t nowNs,
    TimedLinearMotion& motion);

template<class Actor>
inline void AdvanceRoot(Actor& actor, const Reanimation& animation,
    float signedScale, std::int64_t offsetNs, const ReanimatorRootMotion* track = nullptr)
{
    auto& motion = actor.mBowling;
    if (!track)
        track = animation.RootTrack();
    const auto sample = [&](std::int64_t offset) {
        return track ? animation.SampleRootMotion(*track, signedScale, offset) : 0.0;
    };
    const auto root = sample(offsetNs);
    if (!motion.mRootBindingGeneration ||
        motion.mRootBindingGeneration != animation.mPlaybackGeneration ||
        motion.mRootScale != signedScale)
    {
        motion.mRootOriginX = actor.mX - (offsetNs == 0 ? root : sample(0));
        motion.mRootBindingGeneration = animation.mPlaybackGeneration;
        motion.mRootScale = signedScale;
    }
    actor.mX = CheckedPosition(motion.mRootOriginX + root);
}
