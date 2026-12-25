#pragma once

#include <cstdint>
#include <memory>

class TodParticleData;
class TodParticleHolder;
class ReanimationHolder;

namespace Effects
{
// Borrowed by the active scene. Detached holders never replace these bindings.
extern TodParticleHolder* particles;
extern ReanimationHolder* animations;

// The application and isolated fixtures own the lifetime of the pools.
// Publish all bindings together after preparation and clear them before disposal.
class Session
{
    std::unique_ptr<ReanimationHolder> mAnimations;
    std::unique_ptr<TodParticleHolder> mParticles;
    std::unique_ptr<TodParticleData> mParticleData;

public:
    Session();
    ~Session();
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;
};

void FreeAll();
void UpdateAt(std::int64_t visualNowNs, std::int64_t battleNowNs, std::int64_t poolNowNs,
    std::uint64_t visualDeltaNs, std::uint64_t battleDeltaNs, std::uint64_t poolDeltaNs);
void RebaseIndependentBattleEffects(std::int64_t previousNowNs, std::int64_t battleNowNs);
}
