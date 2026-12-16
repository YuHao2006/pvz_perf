#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <type_traits>

namespace Sexy
{
inline double gUpdateTicks = 1.0;
inline double gStepsPerLegacyTick = 1.0;
inline unsigned long long gUpdateIntervalNs = 10'000'000ULL;
inline unsigned long long gLegacyTickPhaseNs = 0;
inline int gWholeLegacyTicks = 1;
inline void BeginTimedUpdate()
{
    gLegacyTickPhaseNs += gUpdateIntervalNs;
    gWholeLegacyTicks = static_cast<int>(gLegacyTickPhaseNs / 10'000'000ULL);
    gLegacyTickPhaseNs %= 10'000'000ULL;
}
inline float UpdateDelta(float value) { return value * static_cast<float>(gUpdateTicks); }


inline constexpr std::int64_t LegacyTickDurationNs = 10'000'000;

// Convert authored 100 Hz values at the boundary. All event clocks use nanoseconds.
template<class T> requires std::is_arithmetic_v<T>
constexpr std::int64_t TicksToNs(T ticks)
{
    if constexpr (std::is_integral_v<T>)
    {
        if (ticks > INT64_MAX / LegacyTickDurationNs) return INT64_MAX;
        if constexpr (std::is_signed_v<T>)
            if (ticks < INT64_MIN / LegacyTickDurationNs) return INT64_MIN;
        return static_cast<std::int64_t>(ticks) * LegacyTickDurationNs;
    }
    else
    {
        const auto ns = std::round(static_cast<long double>(ticks) * LegacyTickDurationNs);
        if (ns >= static_cast<long double>(INT64_MAX)) return INT64_MAX;
        if (ns <= static_cast<long double>(INT64_MIN)) return INT64_MIN;
        return static_cast<std::int64_t>(ns);
    }
}

constexpr int NsToTicks(std::int64_t ns)
{
    const auto remainder = ns % LegacyTickDurationNs;
    const auto rounded = ns / LegacyTickDurationNs + (remainder >= LegacyTickDurationNs / 2)
        - (remainder <= -LegacyTickDurationNs / 2);
    return static_cast<int>(std::clamp<std::int64_t>(rounded, INT32_MIN, INT32_MAX));
}

// Keep the original unsigned tick wrap for rain and dancer animation.
inline void AdvanceLegacyClock(std::uint64_t& nowNs, std::uint64_t stepNs)
{
    constexpr auto period = (std::uint64_t{1} << 32) * LegacyTickDurationNs;
    if (stepNs >= period) stepNs %= period;
    if (nowNs >= period) nowNs %= period;
    nowNs += stepNs;
    if (nowNs >= period) nowNs -= period;
}

constexpr bool CrossedTimeNs(std::int64_t fromNs, std::int64_t toNs, std::int64_t eventNs)
{
    return fromNs < eventNs && eventNs <= toNs;
}

// A timestamp on the caller's timeline. Zero is ready, negative values
// are disabled. Only the remaining duration crosses the save boundary.
struct Deadline
{
    using Nanoseconds = std::int64_t;
    Nanoseconds mEndNs;

    static Nanoseconds Add(Nanoseconds now, Nanoseconds delay)
    {
        if (delay > 0 && now > INT64_MAX - delay)
            throw std::overflow_error("deadline overflow");
        return now + delay;
    }

    void Bind(Nanoseconds now)
    {
        if (mEndNs > 0) mEndNs = Add(now, mEndNs);
    }
    template<class T> void Arm(Nanoseconds now, T ticks)
    {
        mEndNs = TicksToNs(ticks);
        Bind(now);
    }
    bool Due(Nanoseconds now) const { return mEndNs >= 0 && mEndNs <= now; }
    bool Pending(Nanoseconds now) const { return mEndNs > now; }
    Nanoseconds Remaining(Nanoseconds now) const
    {
        if (mEndNs <= 0) return mEndNs;
        return mEndNs > now ? mEndNs - now : 0;
    }
    int Ticks(Nanoseconds now) const
    {
        return NsToTicks(Remaining(now));
    }
    bool Crossed(Nanoseconds now, int ticks = 0) const
    {
        const auto offset = TicksToNs(ticks);
        if (mEndNs <= offset) return false;
        const auto event = mEndNs - offset;
        return event <= now && event > now - static_cast<Nanoseconds>(gUpdateIntervalNs);
    }
    void Rebase(Nanoseconds from, Nanoseconds to)
    {
        if (mEndNs > 0)
            mEndNs = mEndNs > from ? Add(to, mEndNs - from) : 0;
    }
    void Pause(Nanoseconds now, Nanoseconds step)
    {
        Rebase(now - step, now);
    }
};
static_assert(sizeof(Deadline) == 8);
}
