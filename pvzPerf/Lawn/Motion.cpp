#include "Motion.h"
#include "misc/SimulationTime.h"
#include "Sexy.TodLib/ReanimClock.h"

#include <cmath>
#include <limits>
#include <stdexcept>

std::uint64_t MotionStepNs(std::int64_t nowNs, std::int64_t birthNs, std::uint64_t stepNs)
{
    // In 1073 the projectile/pickup pass already takes one step on the firing
    // tick. Only the part after that event belongs to the delayed update.
    const auto ageNs = static_cast<std::uint64_t>(nowNs) - static_cast<std::uint64_t>(birthNs);
    return ageNs < stepNs ? ageNs + Sexy::LegacyTickDurationNs : stepNs;
}

float CheckedPosition(double value)
{
    if (!std::isfinite(value) || std::fabs(value) > std::numeric_limits<float>::max())
        throw std::overflow_error("actor position exceeds float range");
    return static_cast<float>(value);
}

static double VelocityDelta(const TimedLinearMotion& motion, std::int64_t nowNs)
{
    const auto elapsedNs = ReanimClock::Subtract(nowNs, motion.startTimeNs);
    return static_cast<double>(motion.rate) * static_cast<double>(elapsedNs) / 10'000'000.0;
}

static std::int64_t SegmentStart(std::int64_t nowNs, std::uint64_t deltaNs)
{
    return ReanimClock::Subtract(nowNs, static_cast<std::int64_t>(deltaNs));
}

void AdvanceVelocity(float& position, float rate, std::uint64_t deltaNs, std::int64_t nowNs,
    TimedLinearMotion& motion)
{
    if (deltaNs > INT64_MAX)
        throw std::overflow_error("actor movement interval exceeds clock range");
    if (!std::isfinite(position) || !std::isfinite(rate))
        throw std::overflow_error("nonfinite actor movement input");
    if (!motion.bound || motion.rate != rate)
        motion = {position, SegmentStart(nowNs, deltaNs), rate, true};
    position = CheckedPosition(motion.origin + VelocityDelta(motion, nowNs));
}

float AdvanceRootVelocity(double root, float rate, std::uint64_t deltaNs, std::int64_t nowNs,
    TimedLinearMotion& motion)
{
    if (deltaNs > INT64_MAX)
        throw std::overflow_error("actor movement interval exceeds clock range");
    if (!std::isfinite(rate))
        throw std::overflow_error("nonfinite actor movement input");
    if (!motion.bound || motion.rate != rate)
    {
        const auto start = SegmentStart(nowNs, deltaNs);
        // A rate change anchors the old offset at its original float precision.
        const float offset = motion.bound ? CheckedPosition(motion.origin + VelocityDelta(motion, start)) : 0.0f;
        motion = {offset, start, rate, true};
    }

    const double delta = VelocityDelta(motion, nowNs);
    CheckedPosition(motion.origin + delta);
    // Preserve the world-space addition order, including subpixel movement.
    return CheckedPosition(root + motion.origin + delta);
}
