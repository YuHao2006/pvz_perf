#pragma once

#include "ConstEnums.h"
#include <cstdint>
#include <span>
#include <vector>

class Reanimation;
struct ReanimRange;
namespace Sexy { class Graphics; class Image; }

namespace CreditsPlayback
{
    enum class Layer { Stage, Actors };

    struct Map
    {
        Sexy::Image* image = nullptr;
        float x = 0, y = 0, alpha = 1;
    };

    struct Scenery
    {
        Map back, front;
        void Draw(Sexy::Graphics& g, int alpha) const;
    };

    Scenery SampleScenery(Reanimation& movie);

    // Only the credit screen owns these performers. Their bodies are ordinary
    // animations, so an actor can keep its own blink or other gameplay effects.
    class Cast
    {
        struct Actor;
        std::vector<Actor> mActors;
    public:
        Cast();
        ~Cast();
        Cast(const Cast&) = delete;
        Cast& operator=(const Cast&) = delete;

        void Clear();
        bool Update(Reanimation& movie, std::int64_t nowNs, std::uint64_t deltaNs);
        Reanimation* Find(ReanimationType type) const;
        void Draw(Sexy::Graphics& g, Reanimation& movie, Layer layer,
            std::span<const ReanimRange> pictures) const;
    };
}
