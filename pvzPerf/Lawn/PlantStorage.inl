#pragma once

inline ParticleClusterID& Plant::AttachedParticleID() noexcept
{
    return mParticleID;
}

inline ParticleClusterID Plant::AttachedParticleID() const noexcept
{
    return mParticleID;
}

inline Plant::AbilityData& Plant::Ability() noexcept
{
    return mAbility;
}

inline const Plant::AbilityData& Plant::Ability() const noexcept
{
    return mAbility;
}

inline Plant::AppearanceData& Plant::Appearance() noexcept
{
    return mAppearance;
}

inline const Plant::AppearanceData& Plant::Appearance() const noexcept
{
    return mAppearance;
}

inline Sexy::Deadline& Plant::StateCountdown() noexcept
{
    return mStateCountdown;
}

inline const Sexy::Deadline& Plant::StateCountdown() const noexcept
{
    return mStateCountdown;
}

inline std::int64_t& Plant::ShootingEndTimeNs() noexcept
{
    return mShootingEndTimeNs;
}

inline std::int64_t Plant::ShootingEndTimeNs() const noexcept
{
    return mShootingEndTimeNs;
}

inline std::int64_t& Plant::NextLaunchTimeNs() noexcept
{
    return mNextLaunchTimeNs;
}

inline std::int64_t Plant::NextLaunchTimeNs() const noexcept
{
    return mNextLaunchTimeNs;
}

inline std::int64_t& Plant::LaunchWindowStartNs() noexcept
{
    return mLaunchWindowStartNs;
}

inline std::int64_t Plant::LaunchWindowStartNs() const noexcept
{
    return mLaunchWindowStartNs;
}

inline std::int64_t& Plant::NextBlinkTimeNs() noexcept
{
    return mNextBlinkTimeNs;
}

inline std::int64_t Plant::NextBlinkTimeNs() const noexcept
{
    return mNextBlinkTimeNs;
}

inline std::int64_t& Plant::SpecialEndTimeNs() noexcept
{
    return mSpecialEndTimeNs;
}

inline std::int64_t Plant::SpecialEndTimeNs() const noexcept
{
    return mSpecialEndTimeNs;
}

inline bool& Plant::LaunchClockActive() noexcept
{
    return mLaunchActive;
}

inline bool Plant::LaunchClockActive() const noexcept
{
    return mLaunchActive;
}
