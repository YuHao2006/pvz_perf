#pragma once
#include <cstdint>
class Reanimation;
namespace CreditsPlayback
{
    void Update(Reanimation& animation, std::int64_t nowNs, std::uint64_t deltaNs);
}
