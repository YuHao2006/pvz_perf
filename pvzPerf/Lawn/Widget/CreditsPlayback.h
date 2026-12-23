#pragma once
#include <cstdint>
class Reanimation;
namespace CreditsPlayback
{
    bool Update(Reanimation& animation, std::int64_t nowNs, std::uint64_t deltaNs);
}
