#include "Sexy.TodLib/generated/EntityStrings.h"  // 动态键实体表（阶段 3）
#include "Sexy.TodLib/generated/ReanimVariantOptions.h"
#include "GameButton.h"
#include "CreditScreen.h"
#include "CreditsScroll.h"
#include "LawnApp.h"
#include "graphics/DDInterface.h"
#include "Resources.h"
#include "Lawn/System/Music.h"
#include "GameConstants.h"
#include "Lawn/System/PoolEffect.h"
#include "Sexy.TodLib/TodFoley.h"
#include "Sexy.TodLib/Attachment.h"
#include "Sexy.TodLib/Reanimator.h"
#include "Sexy.TodLib/TodParticle.h"
#include "widget/Dialog.h"
#include "graphics/Image.h"
#include "misc/SexyMatrix.h"
#include "widget/WidgetLifetimeHold.h"
#include "Sexy.TodLib/EffectSystem.h"
#include "Sexy.TodLib/TodStringFile.h"
#include <algorithm>
#include <cmath>
#include <iterator>

#include "CreditsPlayback.h"
#include "ActorDemo.h"
#include "misc/FastMath.h"
#include "Sexy.TodLib/generated/ReanimSprites.h"

namespace
{
struct PlantMark
{
    unsigned shadowsBefore;
    SeedType seed;
    ReanimAction action;
    float x, y, scale, skew = 0;
};
struct ShadowMark { float x, y, scale; };
constexpr PlantMark plants[] = {
    {1, SEED_WALLNUT, ReanimActions::Wallnut::anim_idle, 436.4f, 80.0f, 1.001f},
    {2, SEED_WALLNUT, ReanimActions::Wallnut::anim_idle, 436.4f, 180.0f, 1.001f},
    {3, SEED_WALLNUT, ReanimActions::Wallnut::anim_idle, 438.4f, 280.0f, 1.001f},
    {4, SEED_WALLNUT, ReanimActions::Wallnut::anim_idle, 438.4f, 380.0f, 1.001f},
    {5, SEED_WALLNUT, ReanimActions::Wallnut::anim_idle, 438.4f, 480.0f, 1.001f},
    {22, SEED_FUMESHROOM, ReanimActions::FumeShroom::anim_idle, 350.4f, 80.0f, 1.001f},
    {22, SEED_FUMESHROOM, ReanimActions::FumeShroom::anim_idle, 272.0f, 180.0f, 1.001f},
    {22, SEED_FUMESHROOM, ReanimActions::FumeShroom::anim_idle, 112.4f, 279.7f, 1.001f, 0.6f},
    {22, SEED_FUMESHROOM, ReanimActions::FumeShroom::anim_idle, 272.0f, 480.0f, 1.001f},
    {22, SEED_PUFFSHROOM, ReanimActions::PuffShroom::anim_idle, 274.4f, 89.4f, 1.0f},
    {22, SEED_PUFFSHROOM, ReanimActions::PuffShroom::anim_idle, 192.4f, 89.4f, 1.0f},
    {22, SEED_PUFFSHROOM, ReanimActions::PuffShroom::anim_idle, 272.4f, 289.4f, 1.0f},
    {22, SEED_PUFFSHROOM, ReanimActions::PuffShroom::anim_idle, 192.4f, 188.4f, 1.0f},
    {22, SEED_PUFFSHROOM, ReanimActions::PuffShroom::anim_idle, 112.3f, 89.4f, 1.0f},
    {22, SEED_PUFFSHROOM, ReanimActions::PuffShroom::anim_idle, 192.3f, 389.4f, 1.0f},
    {22, SEED_PUFFSHROOM, ReanimActions::PuffShroom::anim_idle, 272.3f, 388.4f, 1.0f},
    {22, SEED_PUFFSHROOM, ReanimActions::PuffShroom::anim_idle, 112.3f, 488.4f, 1.0f},
    {22, SEED_SUNSHROOM, ReanimActions::SunShroom::anim_idle, 31.4f, 87.4f, 1.0f},
    {22, SEED_SUNSHROOM, ReanimActions::SunShroom::anim_idle, 31.4f, 187.4f, 1.0f},
    {22, SEED_SUNSHROOM, ReanimActions::SunShroom::anim_idle, 31.4f, 287.4f, 1.0f},
    {22, SEED_SUNSHROOM, ReanimActions::SunShroom::anim_idle, 31.4f, 386.4f, 1.0f},
    {22, SEED_SUNSHROOM, ReanimActions::SunShroom::anim_idle, 30.4f, 487.4f, 1.0f},
    {23, SEED_TALLNUT, ReanimActions::Tallnut::anim_idle, 436.4f, 80.0f, 1.001f},
    {24, SEED_TALLNUT, ReanimActions::Tallnut::anim_idle, 436.4f, 180.0f, 1.001f},
    {25, SEED_TALLNUT, ReanimActions::Tallnut::anim_idle, 438.4f, 280.0f, 1.001f},
    {26, SEED_TALLNUT, ReanimActions::Tallnut::anim_idle, 438.4f, 380.0f, 1.001f},
    {27, SEED_TALLNUT, ReanimActions::Tallnut::anim_idle, 438.4f, 480.0f, 1.001f},
    {44, SEED_SNOWPEA, ReanimActions::SnowPea::anim_full_idle, 352.0f, 80.0f, 1.001f},
    {44, SEED_SNOWPEA, ReanimActions::SnowPea::anim_full_idle, 273.0f, 180.0f, 1.001f},
    {44, SEED_SNOWPEA, ReanimActions::SnowPea::anim_full_idle, 112.0f, 280.0f, 1.001f},
    {44, SEED_SNOWPEA, ReanimActions::SnowPea::anim_full_idle, 272.0f, 480.0f, 1.001f},
    {44, SEED_REPEATER, ReanimActions::PeaShooter::anim_full_idle, 273.4f, 80.0f, 1.001f},
    {44, SEED_REPEATER, ReanimActions::PeaShooter::anim_full_idle, 193.4f, 80.0f, 1.001f},
    {44, SEED_REPEATER, ReanimActions::PeaShooter::anim_full_idle, 112.4f, 80.0f, 1.001f},
    {44, SEED_REPEATER, ReanimActions::PeaShooter::anim_full_idle, 192.0f, 180.0f, 1.001f},
    {44, SEED_REPEATER, ReanimActions::PeaShooter::anim_full_idle, 272.0f, 280.0f, 1.001f},
    {44, SEED_REPEATER, ReanimActions::PeaShooter::anim_full_idle, 274.0f, 380.0f, 1.001f},
    {44, SEED_REPEATER, ReanimActions::PeaShooter::anim_full_idle, 192.0f, 380.0f, 1.001f},
    {44, SEED_REPEATER, ReanimActions::PeaShooter::anim_full_idle, 113.0f, 480.0f, 1.001f},
    {44, SEED_KERNELPULT, ReanimActions::Cornpult::anim_full_idle, 30.4f, 80.0f, 1.001f},
    {44, SEED_KERNELPULT, ReanimActions::Cornpult::anim_full_idle, 32.0f, 180.0f, 1.001f},
    {44, SEED_KERNELPULT, ReanimActions::Cornpult::anim_full_idle, 32.0f, 280.0f, 1.001f},
    {44, SEED_KERNELPULT, ReanimActions::Cornpult::anim_full_idle, 32.0f, 380.0f, 1.001f},
    {44, SEED_KERNELPULT, ReanimActions::Cornpult::anim_full_idle, 32.0f, 480.0f, 1.001f},
};
constexpr ShadowMark shadows[] = {
    {434.3f, 130.0f, 1.0f},
    {433.4f, 229.6f, 1.0f},
    {435.4f, 329.6f, 1.0f},
    {435.4f, 429.6f, 1.0f},
    {435.4f, 529.6f, 1.0f},
    {347.0f, 129.2f, 1.046f},
    {290.0f, 138.8f, 0.512f},
    {213.0f, 140.1f, 0.442f},
    {130.0f, 138.8f, 0.512f},
    {50.5f, 139.0f, 0.5f},
    {266.0f, 228.8f, 1.07f},
    {211.0f, 239.2f, 0.489f},
    {50.5f, 239.0f, 0.5f},
    {290.5f, 339.0f, 0.5f},
    {106.0f, 328.8f, 1.07f},
    {50.5f, 339.0f, 0.5f},
    {291.0f, 439.2f, 0.489f},
    {208.1f, 438.0f, 0.556f},
    {50.5f, 439.0f, 0.5f},
    {265.0f, 528.3f, 1.093f},
    {130.5f, 539.0f, 0.5f},
    {50.5f, 539.0f, 0.5f},
    {425.7f, 130.0f, 1.2f},
    {424.8f, 230.0f, 1.2f},
    {426.8f, 330.0f, 1.2f},
    {426.8f, 430.0f, 1.2f},
    {426.8f, 530.0f, 1.2f},
    {349.0f, 132.0f, 1.0f},
    {269.0f, 132.0f, 1.0f},
    {189.0f, 132.0f, 1.0f},
    {109.0f, 132.0f, 1.0f},
    {29.0f, 129.0f, 1.0f},
    {269.0f, 232.0f, 1.0f},
    {189.0f, 232.0f, 1.0f},
    {29.0f, 229.0f, 1.0f},
    {269.0f, 332.0f, 1.0f},
    {109.0f, 332.0f, 1.0f},
    {29.0f, 329.0f, 1.0f},
    {269.0f, 432.0f, 1.0f},
    {189.0f, 432.0f, 1.0f},
    {29.0f, 429.0f, 1.0f},
    {269.0f, 532.0f, 1.0f},
    {109.0f, 532.0f, 1.0f},
    {29.0f, 529.0f, 1.0f},
};
}

// Both original stage passes show this same cast. The background and shadows
// use the current pan, while each plant samples the parent before it moves.
struct CreditScreen::SunsetCast
{
    static constexpr unsigned nightCount = 22;
    static_assert(std::size(plants) == std::size(shadows) && std::size(plants) == 2 * nightCount);

    static_assert(std::size(plants) < Lawn::PlantDemoPool::SlotCount);
    std::array<Lawn::PlantDemoHandle, std::size(plants)> actors;
    std::array<SexyTransform2D, std::size(plants)> localPose;
    SexyTransform2D pan;
    std::int64_t start;
    int dayAlpha = 255;
    bool nightVisible = false;

    explicit SunsetCast(std::int64_t now) : start(now)
    {
        pan.LoadIdentity();
    }

    void Update(std::int64_t now, std::uint64_t delta)
    {
        const auto period = ReanimClock::PeriodFromRate(30, 7.0f) / 29;
        const auto elapsed = now - start;
        const int frame = int(elapsed / period);
        const float fraction = float(double(elapsed % period) / period);
        nightVisible = frame >= 15;
        const bool dayVisible = elapsed <= 19 * period;
        dayAlpha = ClampInt(FloatRoundToInt((19 - frame - fraction) * 0.25f * 255), 0, 255);
        for (unsigned i = 0; i < actors.size(); ++i)
        {
            auto& demo = actors[i];
            const bool day = i >= nightCount;
            if (!(day ? dayVisible : nightVisible))
            {
                demo.reset();
                continue;
            }
            if (!demo)
            {
                const auto& plant = plants[i];
                demo.emplace(plant.seed, now, plant.action);
                Reanimation::MatrixFromTransform({plant.x, plant.y, plant.skew, plant.skew,
                    plant.scale, plant.scale}, localPose[i]);
            }
            auto& body = demo->UpdateCredits(now, delta);
            SexyMatrix3Multiply(body.mOverlayMatrix, pan, localPose[i]);
            body.mColorOverride.mAlpha = day ? dayAlpha : 255;
        }
    }

    void Draw(Graphics& g) const
    {
        // Match the sprite transform's rounding at trimmed edges.
        float sine, cosine;
        FastSinCos(0, sine, cosine);
        const auto image = [&](TextureSource source, const TextureRegion& region,
            float x, float y, float scale, int alpha)
        {
            if (!alpha) return;
            SexyMatrix3 m;
            m.LoadIdentity();
            m.m00 = pan.m00 * scale;
            m.m11 = pan.m11 * scale;
            m.m02 = pan.m00 * x + pan.m02;
            m.m12 = pan.m11 * y + pan.m12;
            SexyMatrix3Translation(m, g.mTransX - 0.5f, g.mTransY - 0.5f);
            TodBltMatrix(&g, source, m, g.mClipRect, Color(255, 255, 255, alpha), g.mDrawMode, region, false);
        };
        const TextureRegion background{0, 0, 1, 1, 1400, 600};
        if (nightVisible)
            image({IMAGE_BACKGROUND2->mTexture, 0}, background, -219.8f, 0, cosine, 255);
        image({IMAGE_BACKGROUND1->mTexture, 0}, background, -219.8f, 0, cosine, dayAlpha);

        // Nuts alternate with their own shadows. The other rows share one
        // shadow pass before the first plant of the row is drawn.
        unsigned next = 0;
        for (unsigned i = 0; i < actors.size(); ++i)
        {
            const bool day = i >= nightCount;
            const auto sprite = day ? ReanimSprites::PlantShadow : ReanimSprites::PlantShadow2;
            while (next < plants[i].shadowsBefore)
            {
                const auto& shadow = shadows[next++];
                if (!actors[i]) continue;
                const auto& r = sprite.Region();
                const float scale = cosine * shadow.scale;
                image(sprite.Texture(), r, shadow.x + r.mOffsetX * scale, shadow.y + r.mOffsetY * scale,
                    scale, day ? dayAlpha : 255);
            }
            if (actors[i]) actors[i]->DrawCredits(g);
        }
    }
};

void CreditScreen::UpdateSunset(Reanimation& movie, std::int64_t now, std::uint64_t delta)
{
    ReanimatorFrameTime frame;
    movie.GetFrameTime(&frame);
    if (frame.mAnimFrameBeforeInt < 352)
    {
        mSunset.reset();
        return;
    }
    if (!mSunset) mSunset = std::make_unique<SunsetCast>(now);
    mSunset->Update(now, delta);
    ReanimatorTransform anchor;
    movie.GetTransformAtTime(ReanimTracks::Credits_Main2::WindowLeftShadow, &anchor, &frame);
    Reanimation::MatrixFromTransform(anchor, mSunset->pan);
}


namespace
{
struct MovieLayers
{
    std::span<const ReanimRange> background, stage, actors, foreground;
};

constexpr MovieLayers LayersForMovie(ReanimationType type)
{
    using namespace ReanimRanges;
    switch (type)
    {
    case REANIM_CREDITS_MAIN:
        return {{}, Credits_Main::Stage, {}, Credits_Main::Foreground};
    case REANIM_CREDITS_MAIN2:
        return {Credits_Main2::Background, Credits_Main2::Stage, Credits_Main2::Actors, Credits_Main2::Foreground};
    case REANIM_CREDITS_MAIN3:
        return {Credits_Main3::Background, Credits_Main3::Stage, Credits_Main3::Actors, Credits_Main3::Foreground};
    default:
        return {};
    }
}
}

static CreditsTiming gCreditsTiming[] = {  //0x6A1AD8
    {  128.5f,      CreditWordType::WORD_AW ,         0,     CreditBrainType::BRAIN_OFF       },
    {  133.0f,      CreditWordType::WORD_OH ,         0,     CreditBrainType::BRAIN_OFF       },
    {  136.5f,      CreditWordType::WORD_EE ,         0,     CreditBrainType::BRAIN_OFF       },
    {  140.0f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_OFF       },
    {  141.0f,      CreditWordType::WORD_AW ,       214,     CreditBrainType::BRAIN_NEXT_WORD },
    {  143.0f,      CreditWordType::WORD_AW ,       297,     CreditBrainType::BRAIN_NEXT_WORD },
    {  145.0f,      CreditWordType::WORD_AW ,       348,     CreditBrainType::BRAIN_NEXT_WORD },
    {  149.0f,      CreditWordType::WORD_EE ,       400,     CreditBrainType::BRAIN_NEXT_WORD },
    {  153.0f,      CreditWordType::WORD_AW ,       455,     CreditBrainType::BRAIN_NEXT_WORD },
    {  155.0f,      CreditWordType::WORD_OH ,       523,     CreditBrainType::BRAIN_NEXT_WORD },
    {  159.0f,      CreditWordType::WORD_AW ,       593,     CreditBrainType::BRAIN_NEXT_WORD },
    {  163.0f,      CreditWordType::WORD_AW ,       619,     CreditBrainType::BRAIN_NEXT_WORD },
    {  171.0f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_FLY_OFF   },
    {  172.0f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_OFF       },
    {  173.0f,      CreditWordType::WORD_AW ,       214,     CreditBrainType::BRAIN_FAST_ON   },
    {  175.0f,      CreditWordType::WORD_AW ,       297,     CreditBrainType::BRAIN_NEXT_WORD },
    {  177.0f,      CreditWordType::WORD_AW ,       348,     CreditBrainType::BRAIN_NEXT_WORD },
    {  181.0f,      CreditWordType::WORD_EE ,       400,     CreditBrainType::BRAIN_NEXT_WORD },
    {  185.0f,      CreditWordType::WORD_AW ,       455,     CreditBrainType::BRAIN_NEXT_WORD },
    {  187.0f,      CreditWordType::WORD_OH ,       523,     CreditBrainType::BRAIN_NEXT_WORD },
    {  191.0f,      CreditWordType::WORD_AW ,       593,     CreditBrainType::BRAIN_NEXT_WORD },
    {  193.0f,      CreditWordType::WORD_AW ,       619,     CreditBrainType::BRAIN_NEXT_WORD },
    {  199.0f,      CreditWordType::WORD_AA ,         0,     CreditBrainType::BRAIN_FLY_OFF   },
    {  203.0f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_OFF       },
    {  205.0f,      CreditWordType::WORD_AW ,       214,     CreditBrainType::BRAIN_FLY_ON    },
    {  207.0f,      CreditWordType::WORD_AW ,       297,     CreditBrainType::BRAIN_NEXT_WORD },
    {  209.0f,      CreditWordType::WORD_AW ,       348,     CreditBrainType::BRAIN_NEXT_WORD },
    {  213.0f,      CreditWordType::WORD_EE ,       400,     CreditBrainType::BRAIN_NEXT_WORD },
    {  217.0f,      CreditWordType::WORD_AW ,       455,     CreditBrainType::BRAIN_NEXT_WORD },
    {  219.0f,      CreditWordType::WORD_OH ,       523,     CreditBrainType::BRAIN_NEXT_WORD },
    {  223.0f,      CreditWordType::WORD_AW ,       593,     CreditBrainType::BRAIN_NEXT_WORD },
    {  227.0f,      CreditWordType::WORD_AW ,       619,     CreditBrainType::BRAIN_NEXT_WORD },
    {  231.0f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_FLY_OFF   },
    {  234.0f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_OFF       },
    {  235.0f,      CreditWordType::WORD_EE ,       150,     CreditBrainType::BRAIN_FAST_ON   },
    {  237.0f,      CreditWordType::WORD_OH ,       220,     CreditBrainType::BRAIN_NEXT_WORD },
    {  239.0f,      CreditWordType::WORD_AW ,       307,     CreditBrainType::BRAIN_NEXT_WORD },
    {  241.0f,      CreditWordType::WORD_AW ,       390,     CreditBrainType::BRAIN_NEXT_WORD },
    {  245.0f,      CreditWordType::WORD_EE ,       452,     CreditBrainType::BRAIN_NEXT_WORD },
    {  249.0f,      CreditWordType::WORD_AW ,       512,     CreditBrainType::BRAIN_NEXT_WORD },
    {  251.0f,      CreditWordType::WORD_AW ,       573,     CreditBrainType::BRAIN_NEXT_WORD },
    {  255.0f,      CreditWordType::WORD_AW ,       630,     CreditBrainType::BRAIN_NEXT_WORD },
    {  257.0f,      CreditWordType::WORD_AW ,       656,     CreditBrainType::BRAIN_NEXT_WORD },
    {  261.0f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_FLY_OFF   },
    {  262.0f,      CreditWordType::WORD_AA ,         0,     CreditBrainType::BRAIN_OFF       },
    {  266.0f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_OFF       },
    {  266.5f,      CreditWordType::WORD_AW ,        96,     CreditBrainType::BRAIN_FAST_ON   },
    {  268.5f,      CreditWordType::WORD_OH ,       154,     CreditBrainType::BRAIN_NEXT_WORD },
    {  270.5f,      CreditWordType::WORD_OH ,       244,     CreditBrainType::BRAIN_NEXT_WORD },
    {  272.5f,      CreditWordType::WORD_AW ,       329,     CreditBrainType::BRAIN_NEXT_WORD },
    {  276.5f,      CreditWordType::WORD_AW ,       419,     CreditBrainType::BRAIN_NEXT_WORD },
    {  279.5f,      CreditWordType::WORD_AW ,       506,     CreditBrainType::BRAIN_NEXT_WORD },
    {  281.5f,      CreditWordType::WORD_AW ,       597,     CreditBrainType::BRAIN_NEXT_WORD },
    {  284.5f,      CreditWordType::WORD_AW ,       671,     CreditBrainType::BRAIN_NEXT_WORD },
    {  286.5f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_FLY_OFF   },
    {  287.0f,      CreditWordType::WORD_OH ,        48,     CreditBrainType::BRAIN_FAST_ON   },
    {  288.0f,      CreditWordType::WORD_AW ,       125,     CreditBrainType::BRAIN_NEXT_WORD },
    {  290.0f,      CreditWordType::WORD_OH ,       193,     CreditBrainType::BRAIN_NEXT_WORD },
    {  291.0f,      CreditWordType::WORD_EE ,       254,     CreditBrainType::BRAIN_NEXT_WORD },
    {  294.5f,      CreditWordType::WORD_AW ,       318,     CreditBrainType::BRAIN_NEXT_WORD },
    {  295.0f,      CreditWordType::WORD_AW ,       375,     CreditBrainType::BRAIN_NEXT_WORD },
    {  296.0f,      CreditWordType::WORD_AW ,       438,     CreditBrainType::BRAIN_NEXT_WORD },
    {  297.0f,      CreditWordType::WORD_AW ,       480,     CreditBrainType::BRAIN_NEXT_WORD },
    {  299.0f,      CreditWordType::WORD_AW ,       556,     CreditBrainType::BRAIN_NEXT_WORD },
    {  301.0f,      CreditWordType::WORD_AW ,       619,     CreditBrainType::BRAIN_NEXT_WORD },
    {  303.0f,      CreditWordType::WORD_AW ,       675,     CreditBrainType::BRAIN_NEXT_WORD },
    {  305.0f,      CreditWordType::WORD_AW ,       744,     CreditBrainType::BRAIN_NEXT_WORD },
    {  307.0f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_FLY_OFF   },
    {  309.5f,      CreditWordType::WORD_OFF,       207,     CreditBrainType::BRAIN_FLY_ON    },
    {  310.5f,      CreditWordType::WORD_OFF,       287,     CreditBrainType::BRAIN_NEXT_WORD },
    {  311.5f,      CreditWordType::WORD_OFF,       365,     CreditBrainType::BRAIN_NEXT_WORD },
    {  313.5f,      CreditWordType::WORD_OFF,       435,     CreditBrainType::BRAIN_NEXT_WORD },
    {  315.5f,      CreditWordType::WORD_OFF,       518,     CreditBrainType::BRAIN_NEXT_WORD },
    {  317.5f,      CreditWordType::WORD_OFF,       603,     CreditBrainType::BRAIN_NEXT_WORD },
    {  318.5f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_FAST_OFF  },
    {  319.5f,      CreditWordType::WORD_OFF,       198,     CreditBrainType::BRAIN_FAST_ON   },
    {  320.5f,      CreditWordType::WORD_OFF,       264,     CreditBrainType::BRAIN_NEXT_WORD },
    {  322.5f,      CreditWordType::WORD_OFF,       335,     CreditBrainType::BRAIN_NEXT_WORD },
    {  323.5f,      CreditWordType::WORD_OFF,       411,     CreditBrainType::BRAIN_NEXT_WORD },
    {  324.5f,      CreditWordType::WORD_OFF,       474,     CreditBrainType::BRAIN_NEXT_WORD },
    {  326.5f,      CreditWordType::WORD_OFF,       527,     CreditBrainType::BRAIN_NEXT_WORD },
    {  328.5f,      CreditWordType::WORD_OFF,       595,     CreditBrainType::BRAIN_NEXT_WORD },
    {  332.5f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_FLY_OFF   },
    {  337.5f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_OFF       },
    {  339.5f,      CreditWordType::WORD_AW ,       190,     CreditBrainType::BRAIN_FLY_ON    },
    {  340.5f,      CreditWordType::WORD_AW ,       260,     CreditBrainType::BRAIN_NEXT_WORD },
    {  342.5f,      CreditWordType::WORD_AA ,       314,     CreditBrainType::BRAIN_NEXT_WORD },
    {  344.5f,      CreditWordType::WORD_AW ,       364,     CreditBrainType::BRAIN_NEXT_WORD },
    {  347.5f,      CreditWordType::WORD_AW ,       426,     CreditBrainType::BRAIN_NEXT_WORD },
    {  349.5f,      CreditWordType::WORD_OH ,       474,     CreditBrainType::BRAIN_NEXT_WORD },
    {  350.5f,      CreditWordType::WORD_AW ,       538,     CreditBrainType::BRAIN_NEXT_WORD },
    {  352.5f,      CreditWordType::WORD_EE ,       606,     CreditBrainType::BRAIN_NEXT_WORD },
    {  353.5f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_FAST_OFF  },
    {  354.5f,      CreditWordType::WORD_EE ,       187,     CreditBrainType::BRAIN_FAST_ON   },
    {  356.5f,      CreditWordType::WORD_AW ,       242,     CreditBrainType::BRAIN_NEXT_WORD },
    {  358.5f,      CreditWordType::WORD_OH ,       280,     CreditBrainType::BRAIN_NEXT_WORD },
    {  359.5f,      CreditWordType::WORD_AW ,       340,     CreditBrainType::BRAIN_NEXT_WORD },
    {  360.5f,      CreditWordType::WORD_AW ,       394,     CreditBrainType::BRAIN_NEXT_WORD },
    {  361.5f,      CreditWordType::WORD_EE ,       439,     CreditBrainType::BRAIN_NEXT_WORD },
    {  363.5f,      CreditWordType::WORD_AW ,       500,     CreditBrainType::BRAIN_NEXT_WORD },
    {  364.5f,      CreditWordType::WORD_AW ,       550,     CreditBrainType::BRAIN_NEXT_WORD },
    {  366.5f,      CreditWordType::WORD_EE ,       606,     CreditBrainType::BRAIN_NEXT_WORD },
    {  369.5f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_FLY_OFF   },
    {  371.5f,      CreditWordType::WORD_OFF,       200,     CreditBrainType::BRAIN_FLY_ON    },
    {  372.5f,      CreditWordType::WORD_OH ,       258,     CreditBrainType::BRAIN_NEXT_WORD },
    {  374.5f,      CreditWordType::WORD_OFF,       332,     CreditBrainType::BRAIN_NEXT_WORD },
    {  376.5f,      CreditWordType::WORD_OFF,       416,     CreditBrainType::BRAIN_NEXT_WORD },
    {  378.5f,      CreditWordType::WORD_OFF,       494,     CreditBrainType::BRAIN_NEXT_WORD },
    {  380.5f,      CreditWordType::WORD_OFF,       576,     CreditBrainType::BRAIN_NEXT_WORD },
    {  381.5f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_FAST_OFF  },
    {  382.5f,      CreditWordType::WORD_OFF,       255,     CreditBrainType::BRAIN_FAST_ON   },
    {  384.5f,      CreditWordType::WORD_OFF,       322,     CreditBrainType::BRAIN_NEXT_WORD },
    {  386.5f,      CreditWordType::WORD_OFF,       400,     CreditBrainType::BRAIN_NEXT_WORD },
    {  388.5f,      CreditWordType::WORD_OFF,       474,     CreditBrainType::BRAIN_NEXT_WORD },
    {  390.5f,      CreditWordType::WORD_OFF,       533,     CreditBrainType::BRAIN_NEXT_WORD },
    {  394.5f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_FLY_OFF   },
    {  522.0f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_OFF       },
    {  523.0f,      CreditWordType::WORD_AW ,       214,     CreditBrainType::BRAIN_FAST_ON   },
    {  525.0f,      CreditWordType::WORD_AW ,       297,     CreditBrainType::BRAIN_NEXT_WORD },
    {  527.0f,      CreditWordType::WORD_AW ,       348,     CreditBrainType::BRAIN_NEXT_WORD },
    {  531.0f,      CreditWordType::WORD_EE ,       400,     CreditBrainType::BRAIN_NEXT_WORD },
    {  535.0f,      CreditWordType::WORD_AW ,       455,     CreditBrainType::BRAIN_NEXT_WORD },
    {  537.0f,      CreditWordType::WORD_OH ,       523,     CreditBrainType::BRAIN_NEXT_WORD },
    {  541.0f,      CreditWordType::WORD_AW ,       593,     CreditBrainType::BRAIN_NEXT_WORD },
    {  545.0f,      CreditWordType::WORD_AW ,       619,     CreditBrainType::BRAIN_NEXT_WORD },
    {  549.0f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_FLY_OFF   },
    {  554.0f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_OFF       },
    {  555.0f,      CreditWordType::WORD_AW ,       214,     CreditBrainType::BRAIN_FAST_ON   },
    {  557.0f,      CreditWordType::WORD_AW ,       297,     CreditBrainType::BRAIN_NEXT_WORD },
    {  559.0f,      CreditWordType::WORD_AW ,       348,     CreditBrainType::BRAIN_NEXT_WORD },
    {  563.0f,      CreditWordType::WORD_EE ,       400,     CreditBrainType::BRAIN_NEXT_WORD },
    {  567.0f,      CreditWordType::WORD_AW ,       455,     CreditBrainType::BRAIN_NEXT_WORD },
    {  569.0f,      CreditWordType::WORD_OH ,       523,     CreditBrainType::BRAIN_NEXT_WORD },
    {  573.0f,      CreditWordType::WORD_AW ,       593,     CreditBrainType::BRAIN_NEXT_WORD },
    {  575.0f,      CreditWordType::WORD_AW ,       619,     CreditBrainType::BRAIN_NEXT_WORD },
    {  581.0f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_FLY_OFF   },
    {  582.0f,      CreditWordType::WORD_AA ,         0,     CreditBrainType::BRAIN_OFF       },
    {  586.0f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_OFF       },
    {  587.0f,      CreditWordType::WORD_AW ,       214,     CreditBrainType::BRAIN_FAST_ON   },
    {  589.0f,      CreditWordType::WORD_AW ,       297,     CreditBrainType::BRAIN_NEXT_WORD },
    {  591.0f,      CreditWordType::WORD_AW ,       348,     CreditBrainType::BRAIN_NEXT_WORD },
    {  595.0f,      CreditWordType::WORD_EE ,       400,     CreditBrainType::BRAIN_NEXT_WORD },
    {  599.0f,      CreditWordType::WORD_AW ,       455,     CreditBrainType::BRAIN_NEXT_WORD },
    {  601.0f,      CreditWordType::WORD_OH ,       523,     CreditBrainType::BRAIN_NEXT_WORD },
    {  605.0f,      CreditWordType::WORD_AW ,       593,     CreditBrainType::BRAIN_NEXT_WORD },
    {  609.0f,      CreditWordType::WORD_AW ,       619,     CreditBrainType::BRAIN_NEXT_WORD },
    {  613.0f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_FLY_OFF   },
    {  616.0f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_OFF       },
    {  617.0f,      CreditWordType::WORD_EE ,       150,     CreditBrainType::BRAIN_FAST_ON   },
    {  619.0f,      CreditWordType::WORD_OH ,       220,     CreditBrainType::BRAIN_NEXT_WORD },
    {  621.0f,      CreditWordType::WORD_AW ,       307,     CreditBrainType::BRAIN_NEXT_WORD },
    {  623.0f,      CreditWordType::WORD_AW ,       390,     CreditBrainType::BRAIN_NEXT_WORD },
    {  627.0f,      CreditWordType::WORD_EE ,       452,     CreditBrainType::BRAIN_NEXT_WORD },
    {  631.0f,      CreditWordType::WORD_AW ,       512,     CreditBrainType::BRAIN_NEXT_WORD },
    {  633.0f,      CreditWordType::WORD_AW ,       573,     CreditBrainType::BRAIN_NEXT_WORD },
    {  637.0f,      CreditWordType::WORD_AW ,       630,     CreditBrainType::BRAIN_NEXT_WORD },
    {  639.0f,      CreditWordType::WORD_AW ,       656,     CreditBrainType::BRAIN_NEXT_WORD },
    {  643.0f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_FLY_OFF   },
    {  644.0f,      CreditWordType::WORD_AA ,         0,     CreditBrainType::BRAIN_OFF       },
    {  648.0f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_OFF       },
    {  649.0f,      CreditWordType::WORD_AA ,       196,     CreditBrainType::BRAIN_FAST_ON   },
    {  651.0f,      CreditWordType::WORD_EE ,       247,     CreditBrainType::BRAIN_NEXT_WORD },
    {  653.0f,      CreditWordType::WORD_AW ,       299,     CreditBrainType::BRAIN_NEXT_WORD },
    {  655.0f,      CreditWordType::WORD_AW ,       371,     CreditBrainType::BRAIN_NEXT_WORD },
    {  658.0f,      CreditWordType::WORD_OH ,       443,     CreditBrainType::BRAIN_NEXT_WORD },
    {  659.0f,      CreditWordType::WORD_EE ,       475,     CreditBrainType::BRAIN_NEXT_WORD },
    {  661.0f,      CreditWordType::WORD_AW ,       512,     CreditBrainType::BRAIN_NEXT_WORD },
    {  662.0f,      CreditWordType::WORD_AA ,       544,     CreditBrainType::BRAIN_NEXT_WORD },
    {  664.0f,      CreditWordType::WORD_OH ,       573,     CreditBrainType::BRAIN_NEXT_WORD },
    {  667.0f,      CreditWordType::WORD_AA ,       610,     CreditBrainType::BRAIN_NEXT_WORD },
    {  669.0f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_FAST_OFF  },
    {  670.0f,      CreditWordType::WORD_OFF,        48,     CreditBrainType::BRAIN_FAST_ON   },
    {  671.0f,      CreditWordType::WORD_OFF,       110,     CreditBrainType::BRAIN_NEXT_WORD },
    {  673.0f,      CreditWordType::WORD_OFF,       185,     CreditBrainType::BRAIN_NEXT_WORD },
    {  674.0f,      CreditWordType::WORD_OFF,       262,     CreditBrainType::BRAIN_NEXT_WORD },
    {  676.0f,      CreditWordType::WORD_OFF,       317,     CreditBrainType::BRAIN_NEXT_WORD },
    {  677.0f,      CreditWordType::WORD_OFF,       357,     CreditBrainType::BRAIN_NEXT_WORD },
    {  678.0f,      CreditWordType::WORD_OFF,       417,     CreditBrainType::BRAIN_NEXT_WORD },
    {  679.0f,      CreditWordType::WORD_OFF,       491,     CreditBrainType::BRAIN_NEXT_WORD },
    {  682.0f,      CreditWordType::WORD_OFF,       558,     CreditBrainType::BRAIN_NEXT_WORD },
    {  685.0f,      CreditWordType::WORD_OFF,       628,     CreditBrainType::BRAIN_NEXT_WORD },
    {  687.0f,      CreditWordType::WORD_OFF,       720,     CreditBrainType::BRAIN_NEXT_WORD },
    {  689.0f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_FLY_OFF   },
    {  690.0f,      CreditWordType::WORD_OFF,       172,     CreditBrainType::BRAIN_FAST_ON   },
    {  692.0f,      CreditWordType::WORD_OFF,       263,     CreditBrainType::BRAIN_NEXT_WORD },
    {  694.0f,      CreditWordType::WORD_OFF,       346,     CreditBrainType::BRAIN_NEXT_WORD },
    {  696.0f,      CreditWordType::WORD_OFF,       423,     CreditBrainType::BRAIN_NEXT_WORD },
    {  698.0f,      CreditWordType::WORD_OFF,       480,     CreditBrainType::BRAIN_NEXT_WORD },
    {  700.0f,      CreditWordType::WORD_OFF,       536,     CreditBrainType::BRAIN_NEXT_WORD },
    {  702.0f,      CreditWordType::WORD_OFF,       583,     CreditBrainType::BRAIN_NEXT_WORD },
    {  705.0f,      CreditWordType::WORD_OFF,       633,     CreditBrainType::BRAIN_NEXT_WORD },
    {  708.0f,      CreditWordType::WORD_OFF,       668,     CreditBrainType::BRAIN_NEXT_WORD },
    {  712.0f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_FLY_OFF   },
    {  719.0f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_OFF       },
    {  720.0f,      CreditWordType::WORD_OFF,       182,     CreditBrainType::BRAIN_FAST_ON   },
    {  722.0f,      CreditWordType::WORD_OFF,       267,     CreditBrainType::BRAIN_NEXT_WORD },
    {  724.0f,      CreditWordType::WORD_OFF,       331,     CreditBrainType::BRAIN_NEXT_WORD },
    {  726.0f,      CreditWordType::WORD_OFF,       371,     CreditBrainType::BRAIN_NEXT_WORD },
    {  729.0f,      CreditWordType::WORD_OFF,       434,     CreditBrainType::BRAIN_NEXT_WORD },
    {  731.0f,      CreditWordType::WORD_OFF,       486,     CreditBrainType::BRAIN_NEXT_WORD },
    {  732.0f,      CreditWordType::WORD_OFF,       562,     CreditBrainType::BRAIN_NEXT_WORD },
    {  734.0f,      CreditWordType::WORD_OFF,       617,     CreditBrainType::BRAIN_NEXT_WORD },
    {  735.0f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_FAST_OFF  },
    {  736.0f,      CreditWordType::WORD_AW ,       148,     CreditBrainType::BRAIN_FAST_ON   },
    {  738.0f,      CreditWordType::WORD_AW ,       211,     CreditBrainType::BRAIN_NEXT_WORD },
    {  740.0f,      CreditWordType::WORD_EE ,       298,     CreditBrainType::BRAIN_NEXT_WORD },
    {  742.0f,      CreditWordType::WORD_OH ,       367,     CreditBrainType::BRAIN_NEXT_WORD },
    {  744.0f,      CreditWordType::WORD_AW ,       440,     CreditBrainType::BRAIN_NEXT_WORD },
    {  746.0f,      CreditWordType::WORD_OH ,       506,     CreditBrainType::BRAIN_NEXT_WORD },
    {  747.0f,      CreditWordType::WORD_AW ,       533,     CreditBrainType::BRAIN_NEXT_WORD },
    {  748.0f,      CreditWordType::WORD_AW ,       601,     CreditBrainType::BRAIN_NEXT_WORD },
    {  749.0f,      CreditWordType::WORD_AW ,       645,     CreditBrainType::BRAIN_NEXT_WORD },
    {  750.0f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_FAST_OFF  },
    {  753.0f,      CreditWordType::WORD_OFF,       123,     CreditBrainType::BRAIN_FLY_ON    },
    {  755.0f,      CreditWordType::WORD_OFF,       195,     CreditBrainType::BRAIN_NEXT_WORD },
    {  757.0f,      CreditWordType::WORD_OFF,       255,     CreditBrainType::BRAIN_NEXT_WORD },
    {  759.0f,      CreditWordType::WORD_OFF,       312,     CreditBrainType::BRAIN_NEXT_WORD },
    {  761.0f,      CreditWordType::WORD_OFF,       378,     CreditBrainType::BRAIN_NEXT_WORD },
    {  763.0f,      CreditWordType::WORD_OFF,       443,     CreditBrainType::BRAIN_NEXT_WORD },
    {  765.0f,      CreditWordType::WORD_OFF,       516,     CreditBrainType::BRAIN_NEXT_WORD },
    {  767.0f,      CreditWordType::WORD_OFF,       563,     CreditBrainType::BRAIN_NEXT_WORD },
    {  770.0f,      CreditWordType::WORD_OFF,       588,     CreditBrainType::BRAIN_NEXT_WORD },
    {  773.0f,      CreditWordType::WORD_OFF,       657,     CreditBrainType::BRAIN_NEXT_WORD },
    {  777.0f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_FLY_OFF   },
    {  907.0f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_OFF       },
    {  908.0f,      CreditWordType::WORD_AW ,       214,     CreditBrainType::BRAIN_FAST_ON   },
    {  910.0f,      CreditWordType::WORD_AW ,       297,     CreditBrainType::BRAIN_NEXT_WORD },
    {  912.0f,      CreditWordType::WORD_AW ,       348,     CreditBrainType::BRAIN_NEXT_WORD },
    {  916.0f,      CreditWordType::WORD_EE ,       400,     CreditBrainType::BRAIN_NEXT_WORD },
    {  920.0f,      CreditWordType::WORD_AW ,       455,     CreditBrainType::BRAIN_NEXT_WORD },
    {  922.0f,      CreditWordType::WORD_OH ,       523,     CreditBrainType::BRAIN_NEXT_WORD },
    {  926.0f,      CreditWordType::WORD_AW ,       593,     CreditBrainType::BRAIN_NEXT_WORD },
    {  930.0f,      CreditWordType::WORD_AW ,       616,     CreditBrainType::BRAIN_NEXT_WORD },
    {  934.0f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_FLY_OFF   },
    {  939.0f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_OFF       },
    {  940.0f,      CreditWordType::WORD_AW ,       214,     CreditBrainType::BRAIN_FAST_ON   },
    {  942.0f,      CreditWordType::WORD_AW ,       297,     CreditBrainType::BRAIN_NEXT_WORD },
    {  944.0f,      CreditWordType::WORD_AW ,       348,     CreditBrainType::BRAIN_NEXT_WORD },
    {  948.0f,      CreditWordType::WORD_EE ,       400,     CreditBrainType::BRAIN_NEXT_WORD },
    {  952.0f,      CreditWordType::WORD_AW ,       455,     CreditBrainType::BRAIN_NEXT_WORD },
    {  954.0f,      CreditWordType::WORD_OH ,       523,     CreditBrainType::BRAIN_NEXT_WORD },
    {  958.0f,      CreditWordType::WORD_AW ,       593,     CreditBrainType::BRAIN_NEXT_WORD },
    {  960.0f,      CreditWordType::WORD_AW ,       616,     CreditBrainType::BRAIN_NEXT_WORD },
    {  966.0f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_FLY_OFF   },
    {  967.0f,      CreditWordType::WORD_AA ,         0,     CreditBrainType::BRAIN_OFF       },
    {  971.0f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_OFF       },
    {  972.0f,      CreditWordType::WORD_AW ,       214,     CreditBrainType::BRAIN_FAST_ON   },
    {  974.0f,      CreditWordType::WORD_AW ,       297,     CreditBrainType::BRAIN_NEXT_WORD },
    {  976.0f,      CreditWordType::WORD_AW ,       348,     CreditBrainType::BRAIN_NEXT_WORD },
    {  980.0f,      CreditWordType::WORD_EE ,       400,     CreditBrainType::BRAIN_NEXT_WORD },
    {  984.0f,      CreditWordType::WORD_AW ,       455,     CreditBrainType::BRAIN_NEXT_WORD },
    {  986.0f,      CreditWordType::WORD_OH ,       523,     CreditBrainType::BRAIN_NEXT_WORD },
    {  990.0f,      CreditWordType::WORD_AW ,       593,     CreditBrainType::BRAIN_NEXT_WORD },
    {  994.0f,      CreditWordType::WORD_AW ,       616,     CreditBrainType::BRAIN_NEXT_WORD },
    {  998.0f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_FLY_OFF   },
    { 1001.0f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_OFF       },
    { 1002.0f,      CreditWordType::WORD_EE ,       150,     CreditBrainType::BRAIN_FAST_ON   },
    { 1004.0f,      CreditWordType::WORD_OH ,       220,     CreditBrainType::BRAIN_NEXT_WORD },
    { 1006.0f,      CreditWordType::WORD_AW ,       307,     CreditBrainType::BRAIN_NEXT_WORD },
    { 1008.0f,      CreditWordType::WORD_AW ,       390,     CreditBrainType::BRAIN_NEXT_WORD },
    { 1012.0f,      CreditWordType::WORD_EE ,       452,     CreditBrainType::BRAIN_NEXT_WORD },
    { 1016.0f,      CreditWordType::WORD_AW ,       512,     CreditBrainType::BRAIN_NEXT_WORD },
    { 1018.0f,      CreditWordType::WORD_AW ,       573,     CreditBrainType::BRAIN_NEXT_WORD },
    { 1022.0f,      CreditWordType::WORD_AW ,       630,     CreditBrainType::BRAIN_NEXT_WORD },
    { 1024.0f,      CreditWordType::WORD_AW ,       656,     CreditBrainType::BRAIN_NEXT_WORD },
    { 1028.0f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_FLY_OFF   },
    { 1029.0f,      CreditWordType::WORD_AA ,         0,     CreditBrainType::BRAIN_OFF       },
    { 1033.0f,      CreditWordType::WORD_OFF,         0,     CreditBrainType::BRAIN_OFF       }
};
static int gCreditsTimingCount = LENGTH(gCreditsTiming);  //0x6A2B98

CreditsOverlay::CreditsOverlay(CreditScreen* theCreditScreen)
{
	mParent = theCreditScreen;
	mMouseVisible = false;
	mHasAlpha = true;
    mClip = false;
}

void CreditsOverlay::Draw(Graphics* g)
{
	mParent->DrawOverlay(g);
}

//0x433A70
// GOTY @Patoke: 0x4367F0
CreditScreen::CreditScreen()
{
	mClip = false;
	mCreditsReanimID = ReanimationID::REANIMATIONID_NULL;
	mFogParticleID = ParticleClusterID::PARTICLECLUSTERID_NULL;
	mUpdateCount = 0;
	mDrawCount = 0;
    mLastDrawCount = 0;
	mBlinkCountdown.Arm(mBlinkTimeNs, 700);
	mDontSync = false;
	mCreditsPaused = false;
	mPreloaded = false;

	Effects::FreeAll();
	Lawn::music->StopAllMusic();
	TodLoadResources(ResourceGroupId::DelayLoad_Credits);

    mBrainPosX = 0.0f;
    mBrainPosY = 0.0f;
    mCreditsPhase = CreditsPhase::CREDITS_MAIN1;
    mCreditsEndStartNs = 0;
    mDrawBrain = false;

	mMainMenuButton = MakeButton(CreditScreen::Credits_Button_MainMenu, this, gStr.CREDITS_MAIN_MENU_BUTTON);
	mMainMenuButton->Resize(298, 554, 209, 46);
	mMainMenuButton->SetVisible(false);

	mReplayButton = MakeNewButton(CreditScreen::Credits_Button_Replay, this, gStr.CREDITS_REPLAY_BUTTON, FONT_HOUSEOFTERROR16, IMAGE_CREDITS_PLAYBUTTON, nullptr, nullptr);
	mReplayButton->mTextDownOffsetX = 1;
	mReplayButton->mTextDownOffsetY = 1;
	mReplayButton->mColors[ButtonWidget::COLOR_LABEL] = Color(255, 255, 255);
	mReplayButton->mColors[ButtonWidget::COLOR_LABEL_HILITE] = Color(213, 159, 43);
	mReplayButton->Resize(App::screenBounds.mX - mX + 10, 530, 125, 65);
    mReplayButton->SetVisible(false);
	mReplayButton->mTextOffsetX = 33;
	mReplayButton->mTextOffsetY = -5;

	mOverlayWidget = new CreditsOverlay(this);
	mOverlayWidget->Resize(0, 0, BOARD_WIDTH, BOARD_HEIGHT);
	
	mOriginalMusicVolume = App::musicVolume;
	if (App::musicVolume < 0.1)
	{
		App::SetMusicVolume(0.85);
	}

	// GOTY 1073 004367F0 reads numbered role/name pairs, not the two
	// static columns used by 1051. '^' denotes a heading/spacer.
	// CREDITS_ROLES/NAMES 是完整 1..11 连续族：直接按索引取生成数组，
	// 不再逐节拼键探测存在性。
	for (int aSection = 1; aSection <= gCreditsRoleCount; ++aSection)
	{
		CreditSection aEntry{
			SexyString(gCreditsRoles[aSection]),
			SexyString(gCreditsNames[aSection])};
		if (aEntry.mRoles == "-") aEntry.mRoles = " ";
		if (aEntry.mNames == "-") aEntry.mNames = " ";
		mCreditSections.push_back(std::move(aEntry));
	}
	mCreditsContentHeight = DrawCreditsContent(nullptr, 0, false);
	mCreditsScrollPosition = static_cast<float>(mMainMenuButton->mY - 50);
}

//0x433E20、0x433E40
CreditScreen::~CreditScreen()
{
    Effects::RemoveParticle(mFogParticleID);
    StopPoolSparkles();
	App::SetMusicVolume(mOriginalMusicVolume);
	delete mReplayButton;
	delete mMainMenuButton;
	delete mOverlayWidget;
}

//0x433EE0
void CreditScreen::AddedToManager(WidgetManager* theWidgetManager)
{
	Widget::AddedToManager(theWidgetManager);
	AddWidget(mMainMenuButton);
	AddWidget(mReplayButton);
	AddWidget(mOverlayWidget);
}

//0x433F30
void CreditScreen::RemovedFromManager(WidgetManager* theWidgetManager)
{
    mCast.Clear();
    mSunset.reset();
	Widget::RemovedFromManager(theWidgetManager);
	RemoveWidget(mMainMenuButton);
	RemoveWidget(mReplayButton);
	RemoveWidget(mOverlayWidget);
}

//0x433F80
void CreditScreen::PreLoadCredits()
{
    mPreloaded = true;
	TodLoadResources(ResourceGroupId::DelayLoad_Background1);
	TodLoadResources(ResourceGroupId::DelayLoad_Background2);
	TodLoadResources(ResourceGroupId::DelayLoad_Background3);
	TodLoadResources(ResourceGroupId::DelayLoad_Background4);
	TodLoadResources(ResourceGroupId::DelayLoad_Background5);
	TodLoadResources(ResourceGroupId::DelayLoad_Background6);

    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_CREDITS_MAIN, true);
    ReanimationPreload(ReanimationType::REANIM_CREDITS_MAIN);
    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_CREDITS_MAIN2, true);
    ReanimationPreload(ReanimationType::REANIM_CREDITS_MAIN2);
    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_CREDITS_MAIN3, true);
    ReanimationPreload(ReanimationType::REANIM_CREDITS_MAIN3);
    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_ZOMBIE_CREDITS_DANCE, true);
    ReanimationPreload(ReanimationType::REANIM_ZOMBIE_CREDITS_DANCE);
    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_CREDITS_BIGBRAIN, true);
    ReanimationPreload(ReanimationType::REANIM_CREDITS_BIGBRAIN);
    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_CREDITS_FLOWER_PETALS, true);
    ReanimationPreload(ReanimationType::REANIM_CREDITS_FLOWER_PETALS);
    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_CREDITS_STAGE, true);
    ReanimationPreload(ReanimationType::REANIM_CREDITS_STAGE);
    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_CREDITS_THROAT, true);
    ReanimationPreload(ReanimationType::REANIM_CREDITS_THROAT);
    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_SUNFLOWER, true);
    ReanimationPreload(ReanimationType::REANIM_SUNFLOWER);
    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_SUN, true);
    ReanimationPreload(ReanimationType::REANIM_SUN);
    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_CREDITS_CRAZYDAVE, true);
    ReanimationPreload(ReanimationType::REANIM_CREDITS_CRAZYDAVE);
    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_ZOMBIE, true);
    ReanimationPreload(ReanimationType::REANIM_ZOMBIE);
    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_DIGGER, true);
    ReanimationPreload(ReanimationType::REANIM_DIGGER);
    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_ZOMBIE_FOOTBALL, true);
    ReanimationPreload(ReanimationType::REANIM_ZOMBIE_FOOTBALL);
    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_ZOMBIE_CREDITS_CONEHEAD, true);
    ReanimationPreload(ReanimationType::REANIM_ZOMBIE_CREDITS_CONEHEAD);
    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_ZOMBIE_CREDITS_SCREEN_DOOR, true);
    ReanimationPreload(ReanimationType::REANIM_ZOMBIE_CREDITS_SCREEN_DOOR);
    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_CREDITS_TOMBSTONES, true);
    ReanimationPreload(ReanimationType::REANIM_CREDITS_TOMBSTONES);
    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_CREDITS_SOLARPOWER, true);
    ReanimationPreload(ReanimationType::REANIM_CREDITS_SOLARPOWER);
    ReanimationPreload(REANIM_PLANT_SHADOWS);
    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_CREDITS_WEARETHEUNDEAD, true);
    ReanimationPreload(ReanimationType::REANIM_CREDITS_WEARETHEUNDEAD);
    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_CREDITS_DISCOLIGHTS, true);
    ReanimationPreload(ReanimationType::REANIM_CREDITS_DISCOLIGHTS);
    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_CREDITS_BOSSDANCE, true);
    ReanimationPreload(ReanimationType::REANIM_CREDITS_BOSSDANCE);
    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_TALLNUT, true);
    ReanimationPreload(ReanimationType::REANIM_TALLNUT);
    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_SNOWPEA, true);
    ReanimationPreload(ReanimationType::REANIM_SNOWPEA);
    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_PEASHOOTER, true);
    ReanimationPreload(ReanimationType::REANIM_PEASHOOTER);
    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_REPEATER, true);
    ReanimationPreload(ReanimationType::REANIM_REPEATER);
    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_KERNELPULT, true);
    ReanimationPreload(ReanimationType::REANIM_KERNELPULT);
    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_WALLNUT, true);
    ReanimationPreload(ReanimationType::REANIM_WALLNUT);
    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_FUMESHROOM, true);
    ReanimationPreload(ReanimationType::REANIM_FUMESHROOM);
    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_PUFFSHROOM, true);
    ReanimationPreload(ReanimationType::REANIM_PUFFSHROOM);
    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_SUNSHROOM, true);
    ReanimationPreload(ReanimationType::REANIM_SUNSHROOM);

    // MAIN2 and MAIN3 each have their own Words tracks. Their leading
    // captions use the black font even when a specific cell has no text.
    for (const auto type : {REANIM_CREDITS_MAIN2, REANIM_CREDITS_MAIN3})
    {
        const auto& timeline = GeneratedDefinitions::Reanimations[type].mTracks;
        for (int i = 0; i < timeline.count; ++i)
        {
            const auto& track = timeline.tracks[i];
            if (!track.mText || (track.mTrackId != ReanimTrackId::Words && track.mTrackId != ReanimTrackId::Words2))
                continue;
            for (int f = 0; f < std::min(124, timeline.frameCount); ++f)
                track.mText[f].mFont = FONT_BRIANNETOD32BLACK;
        }
    }
    const auto& undead = GeneratedDefinitions::Reanimations[REANIM_CREDITS_WEARETHEUNDEAD].mTracks;
    for (int i = 0; i < undead.count; ++i)
    {
        auto* text = undead.tracks[i].mText;
        if (text)
            for (int f = 0; f < undead.frameCount; ++f)
                if (text[f].mFont)
                    text[f].mFont = FONT_BRIANNETOD32BLACK;
    }
}

//0x434C70
void CreditScreen::GetTiming(float frame, CreditsTiming** theBeforeTiming, CreditsTiming** theAfterTiming, float* theFraction)
{
    if (mCreditsPhase == CreditsPhase::CREDITS_MAIN1)
    {
        frame += 2.0f;
    }
    else if (mCreditsPhase == CreditsPhase::CREDITS_MAIN2)
    {
        frame += 400.0f;
    }
    else if (mCreditsPhase == CreditsPhase::CREDITS_MAIN3)
    {
        frame += 785.0f;
    }
    else
    {
        *theBeforeTiming = nullptr;
        *theAfterTiming = nullptr;
        *theFraction = 0.0f;
        return;
    }

    if (frame < gCreditsTiming[0].mFrame)
    {
        *theBeforeTiming = nullptr;
        *theAfterTiming = &gCreditsTiming[0];
        *theFraction = frame / gCreditsTiming[0].mFrame;
    }
    else
    {
        for (int i = 0; i < gCreditsTimingCount - 1; i++)
        {
            CreditsTiming* aTiming1 = &gCreditsTiming[i];
            CreditsTiming* aTiming2 = &gCreditsTiming[i + 1];
            TOD_ASSERT(aTiming1->mFrame < aTiming2->mFrame);

            if (aTiming2->mFrame > frame)
            {
                *theBeforeTiming = aTiming1;
                *theAfterTiming = aTiming2;
                *theFraction = (frame - aTiming1->mFrame) / (aTiming2->mFrame - aTiming1->mFrame);
                return;
            }
        }

        *theBeforeTiming = &gCreditsTiming[gCreditsTimingCount - 1];
        *theAfterTiming = nullptr;
        *theFraction = 0.0f;
    }
}

//0x434D60
Reanimation* CreditScreen::PlayReanim(int aIndex)
{
    Effects::RemoveParticle(mFogParticleID);
    StopPoolSparkles();
    mCast.Clear();
    mSunset.reset();
    Effects::ReleaseOwnedReanimation(mCreditsReanimID);
    Reanimation* aCreditsReanim = nullptr;

    if (aIndex == 1)
    {
        mCreditsReanimID = Effects::NewReanimation(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(), ReanimationType::REANIM_CREDITS_MAIN, Effects::animations->mVisualTimeNs);
        aCreditsReanim = Effects::ReanimationGet(mCreditsReanimID);
    }
    else if (aIndex == 2)
    {
        mCreditsReanimID = Effects::NewReanimation(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(), ReanimationType::REANIM_CREDITS_MAIN2, Effects::animations->mVisualTimeNs);
        aCreditsReanim = Effects::ReanimationGet(mCreditsReanimID);
    }
    else if (aIndex == 3)
    {
        mCreditsReanimID = Effects::NewReanimation(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(), ReanimationType::REANIM_CREDITS_MAIN3, Effects::animations->mVisualTimeNs);
        aCreditsReanim = Effects::ReanimationGet(mCreditsReanimID);
    }
    else
    {
        TOD_ASSERT(false);
        return nullptr;
    }

    aCreditsReanim->ChangeLoopType(ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD);
	return aCreditsReanim;
}

//0x434F20
static void DrawDisco(Graphics* g, float aCenterX, float aCenterY, float theTime)
{
    // Opposite corners are negatives about the centre. Use the two edge
    // vectors as matrix columns so the lights follow the normal sprite path.
    auto* image = IMAGE_REANIM_CREDITS_DISCOLIGHTS;
    const float cosine = std::cos(theTime);
    const float sine = std::sin(theTime);
    SexyMatrix3 transform;
    transform.LoadIdentity();
    transform.m00 = -600.0f * (sine + cosine) / image->mWidth;
    transform.m10 =  200.0f * (cosine - sine) / image->mWidth;
    transform.m01 =  600.0f * (sine - cosine) / image->mHeight;
    transform.m11 = -200.0f * (sine + cosine) / image->mHeight;

    Graphics lights(*g);
    lights.mColorizeImages = true;
    lights.mColor = Color(255, 255, 255, 128);
    lights.DrawImageMatrix(image, transform, aCenterX, aCenterY);
}

// The authored iris has opaque black edges, but its image is only 801x801.
// Extend those edges instead of stretching the transparent circular opening.
static void DrawIrisBorder(Graphics* g, Reanimation* movie)
{
    const int index=ReanimTracks::Credits_Main3::Iris;
    ReanimatorTransform transform;
    movie->GetCurrentTransform(index,&transform);
    if(transform.mFrame<0 || transform.mImageSlot==0 || transform.mAlpha<=0) return;
    const auto canvas = movie->TrackCanvas(transform.mImageSlot);
    SexyTransform2D matrix;
    movie->GetTrackMatrix(index,matrix);
    const float halfWidth=(std::abs(matrix.m00)*canvas.width+std::abs(matrix.m01)*canvas.height)*0.5f;
    const float halfHeight=(std::abs(matrix.m10)*canvas.width+std::abs(matrix.m11)*canvas.height)*0.5f;
    const auto& clip=g->mClipRect;
    const int left=std::clamp(int(std::ceil(matrix.m02+g->mTransX-halfWidth)),clip.mX,clip.mX+clip.mWidth);
    const int right=std::clamp(int(std::floor(matrix.m02+g->mTransX+halfWidth)),left,clip.mX+clip.mWidth);
    const int top=std::clamp(int(std::ceil(matrix.m12+g->mTransY-halfHeight)),clip.mY,clip.mY+clip.mHeight);
    const int bottom=std::clamp(int(std::floor(matrix.m12+g->mTransY+halfHeight)),top,clip.mY+clip.mHeight);
    Graphics border(*g);
    border.mTransX=border.mTransY=0;
    border.mColor=Color(0,0,0,ClampInt(FloatRoundToInt(transform.mAlpha*movie->mColorOverride.mAlpha),0,255));
    border.FillRect(clip.mX,clip.mY,left-clip.mX,clip.mHeight);
    border.FillRect(right,clip.mY,clip.mX+clip.mWidth-right,clip.mHeight);
    border.FillRect(left,clip.mY,right-left,top-clip.mY);
    border.FillRect(left,bottom,right-left,clip.mY+clip.mHeight-bottom);
}

//0x4351E0
void CreditScreen::DrawFogEffect(Graphics* g, float theTime)
{
    Reanimation* aCreditsReanim = Effects::ReanimationGet(mCreditsReanimID);
    Image* aFogImage = IMAGE_FOG;
    const Rect aFogFrame(0, 0, 210, 190);
    int aFadeAmount = theTime * 255.0f;

    for (int x = 0; x < 14; x++)
    {
        for (int y = 0; y < 7; y++)
        {
            // 取得格子内的雾的形状
            int aCelLook = x + (x + 17) * y;
            int aCelCol = aCelLook % 8;
            // 本格浓雾横坐标 = 列 * 80 + 浓雾偏移 - 15
            float aPosX = x * 80 - 15.0f;
            // 本格浓雾纵坐标 = 行 * 85 + 200
            float aPosY = y * 85 + 200.0f;
            // 开始计算周期变化的颜色，aAnimTime 为 MV 动画播放至当前时刻需要的时间（秒数）
            float aAnimTime = aCreditsReanim->Definition()->mTracks.frameCount * (static_cast<double>(aCreditsReanim->SamplePlayback().phaseNs) / aCreditsReanim->mPeriodNs) / (aCreditsReanim->mAnimRate * SECONDS_PER_UPDATE);
            float aTime = aAnimTime * PI * 2;
            // 与行、列有关的初始相位
            float aPhaseX = 6 * PI * x / 14;
            float aPhaseY = 6 * PI * y / 7;
            // 根据初相和时间计算当前相位
            float aMotion = 13 + 4 * sin(aTime / 900 + aPhaseY) + 8 * sin(aTime / 500 + aPhaseX);

            int aColorVariant = 255 - (aCelLook % 20) * 1.5f - aMotion * 1.5f;
            int aLightnessVariant = 255 - (aCelLook % 20) - aMotion;
            g->mColorizeImages = true;
            g->mColor = Color(aColorVariant, aColorVariant, aLightnessVariant, aFadeAmount);
            const Rect aFogRect(aCelCol * aFogFrame.mWidth, 0, aFogFrame.mWidth, aFogFrame.mHeight);
            g->DrawImage(aFogImage, aPosX, aPosY, aFogRect);
            g->mColorizeImages = false;
        }
    }
}

//0x4354E0
void CreditScreen::DrawOverlay(Graphics* g)
{
    if (mCreditsPhase == CreditsPhase::CREDITS_END)
    {
        int aFadeAlpha = TodAnimateCurveNs(500'000'000, 1'000'000'000, Effects::animations->mVisualTimeNs - mCreditsEndStartNs, 255, 0, Curves::Linear);
        if (aFadeAlpha > 0)
        {
            g->mColor = Color(0, 0, 0, aFadeAlpha);
            Rect screen = App::screenBounds;
            screen.Offset(-mX, -mY);
            g->FillRect(screen);
        }
    }
}

// GOTY 1073: 0043B410/0043B4D0/0043B590; the same layout measures and draws.
int CreditScreen::DrawCreditsContent(Graphics* g, int theY, bool theDraw)
{
	int aY = theY;
	for (const CreditSection& aSection : mCreditSections)
	{
		if (!aSection.mRoles.empty() && aSection.mRoles.front() == '^')
		{
			if (theDraw)
				TodDrawString(g, aSection.mRoles.substr(1), 380, aY + 20,
					FONT_HOUSEOFTERROR16, Color::White, DS_ALIGN_CENTER);
			aY += 29;
		}
		else
		{
			const int aRoleHeight = TodDrawStringWrappedHelper(g, aSection.mRoles,
				Rect(0, aY, 350, 768), FONT_HOUSEOFTERROR16, Color::White, DS_ALIGN_RIGHT, theDraw);
			const int aNameHeight = TodDrawStringWrappedHelper(g, aSection.mNames,
				Rect(380, aY, 400, 768), FONT_HOUSEOFTERROR16, Color::White, DS_ALIGN_LEFT, theDraw);
			aY += std::max(aRoleHeight, aNameHeight);
		}
		aY -= 8;
	}
	return aY;
}

// GOTY 1073 00438700: clip the roll above the replay button.
void CreditScreen::DrawFinalCredits(Graphics* g)
{
	Graphics roll(*g);
	roll.ClipRect(0, 0, BOARD_WIDTH, mReplayButton->mY - 10);
	DrawCreditsContent(&roll, static_cast<int>(mCreditsScrollPosition), true);
}

//0x435A90
static void DrawReanimToPreload(Graphics* g, ReanimationType theReanimType)
{
    GeneralReanimation aReanim;
    aReanim.ApplyRate(0.3f);
    aReanim.ReanimationInitializeType(0.0f, 0.0f, theReanimType, 0);
    aReanim.Draw(g);
}

//0x435B60
void CreditScreen::Draw(Graphics* destination)
{
    Graphics movie(*destination);
    Graphics* g = &movie;
    // Authored movie positions remain relative to the centered widget. Let
    // backgrounds and effects extend into the rest of the actual viewport.
    Rect screen=App::screenBounds;
    screen.Offset(-mX,-mY);

    if (!mPreloaded)
    {
        g->mColor = Color::Black;
        g->FillRect(screen);
        mDrawCount = 1;
        return;
    }

    mDrawCount++;
    if (mDrawCount == 2)
    {
        g->DrawImage(IMAGE_BACKGROUND1, 0, 0);
        g->DrawImage(IMAGE_BACKGROUND2, 0, 0);
        g->DrawImage(IMAGE_BACKGROUND3, 0, 0);
        g->DrawImage(IMAGE_BACKGROUND4, 0, 0);
        g->DrawImage(IMAGE_BACKGROUND5, 0, 0);
        DrawReanimToPreload(g, ReanimationType::REANIM_CREDITS_BOSSDANCE);
        DrawReanimToPreload(g, ReanimationType::REANIM_CREDITS_CRAZYDAVE);
        DrawReanimToPreload(g, ReanimationType::REANIM_ZOMBIE_CREDITS_DANCE);
        DrawReanimToPreload(g, ReanimationType::REANIM_CREDITS_STAGE);
        DrawReanimToPreload(g, ReanimationType::REANIM_SUNFLOWER);
    }
    g->mColor = Color::Black;
    g->FillRect(screen);

    Reanimation* aCreditsReanim = Effects::ReanimationGet(mCreditsReanimID);
    const double aPlaybackPhase = static_cast<double>(aCreditsReanim->SamplePlayback().phaseNs) /
        aCreditsReanim->mPeriodNs;
    int aFrameCount = aCreditsReanim->Definition()->mTracks.frameCount - 1;
    float aFrameFactor = 1.0f / aFrameCount;
    const auto scenery = CreditsPlayback::SampleScenery(*aCreditsReanim);
    const Rect movieClip=g->mClipRect;
    Graphics aBackground2G(*g);

    // These crops compose independent shots inside the animated white frames.
    // They are scene masks, not the removed 800x600 viewport boundary.
    bool aDrawClippedBackgrounds1 = false;
    bool aDrawClippedBackgrounds2 = false;
    if (mCreditsPhase == CreditsPhase::CREDITS_MAIN2 && aFrameFactor * 125.0f > aPlaybackPhase)
    {
        aDrawClippedBackgrounds1 = true;
    }
    if (mCreditsPhase == CreditsPhase::CREDITS_MAIN3 && aFrameFactor * 125.0f > aPlaybackPhase)
    {
        aDrawClippedBackgrounds2 = true;
    }

    if (mCreditsPhase == CreditsPhase::CREDITS_END)
    {
        DrawFinalCredits(g);
    }
    if (aDrawClippedBackgrounds1)
    {
        namespace windows = ReanimTracks::Credits_Main2;
        ReanimatorTransform aTransformBackground2, aTransformBackground3, aTransformBackground4;
        aCreditsReanim->GetCurrentTransform(windows::WindowRight, &aTransformBackground2);
        aCreditsReanim->GetCurrentTransform(windows::WindowBottom, &aTransformBackground3);
        aCreditsReanim->GetCurrentTransform(windows::WindowLeft, &aTransformBackground4);
        if (aTransformBackground2.mFrame != -1)
        {
            const auto canvas = aCreditsReanim->TrackCanvas(aTransformBackground2.mImageSlot);
            aBackground2G.ClipRect(aTransformBackground2.mTransX, aTransformBackground2.mTransY, canvas.width - 1, canvas.height - 1);
            aBackground2G.DrawImageF(IMAGE_BACKGROUND1, aTransformBackground2.mTransX - BOARD_WIDTH / 2, aTransformBackground2.mTransY - BOARD_HEIGHT / 2);
            aBackground2G.mClipRect = movieClip;
        }
        if (aTransformBackground3.mFrame != -1)
        {
            Graphics aBackground3G(*g);
            const auto canvas = aCreditsReanim->TrackCanvas(aTransformBackground3.mImageSlot);
            aBackground3G.ClipRect(aTransformBackground3.mTransX, aTransformBackground3.mTransY, canvas.width - 1, canvas.height - 1);
            // 1073 00438CE8: this window crops a different part of the same yard.
            aBackground3G.DrawImageF(IMAGE_BACKGROUND1, aTransformBackground3.mTransX - 600.0f, aTransformBackground3.mTransY - 300.0f);
        }
        if (aTransformBackground4.mFrame != -1)
        {
            Graphics aBackground4G(*g);
            const auto canvas = aCreditsReanim->TrackCanvas(aTransformBackground4.mImageSlot);
            aBackground4G.ClipRect(aTransformBackground4.mTransX, aTransformBackground4.mTransY, canvas.width - 1, canvas.height - 1);
            aBackground4G.DrawImageF(IMAGE_BACKGROUND2, aTransformBackground4.mTransX - BOARD_WIDTH / 2, aTransformBackground4.mTransY - BOARD_HEIGHT / 2);
        }
    }
    if (aDrawClippedBackgrounds2)
    {
        namespace windows = ReanimTracks::Credits_Main3;
        ReanimatorTransform aTransformBackground1, aTransformBackground3, aTransformBackground4;
        aCreditsReanim->GetCurrentTransform(windows::WindowRight, &aTransformBackground1);
        aCreditsReanim->GetCurrentTransform(windows::WindowBottom, &aTransformBackground3);
        aCreditsReanim->GetCurrentTransform(windows::WindowLeft, &aTransformBackground4);
        if (aTransformBackground1.mFrame != -1)
        {
            Graphics aBackground1G(*g);
            const auto canvas = aCreditsReanim->TrackCanvas(aTransformBackground1.mImageSlot);
            aBackground1G.ClipRect(aTransformBackground1.mTransX, aTransformBackground1.mTransY, canvas.width - 1, canvas.height - 1);
            // 1073 00438F42/00438F61: the tricycle scene uses (-80, -360).
            aBackground1G.DrawImageF(IMAGE_BACKGROUND1, aTransformBackground1.mTransX - 80.0f, aTransformBackground1.mTransY - 360.0f);
        }
        if (aTransformBackground3.mFrame != -1)
        {
            Graphics aBackground3G(*g);
            aBackground3G.mTransX += aTransformBackground3.mTransX - 20.0f;
            aBackground3G.mTransY += aTransformBackground3.mTransY - 260.0f;
            const auto canvas = aCreditsReanim->TrackCanvas(aTransformBackground3.mImageSlot);
            aBackground3G.ClipRect(20, 260, canvas.width - 1, canvas.height - 1);
            aBackground3G.DrawImageF(IMAGE_BACKGROUND3, -220.0f, 0.0f);
            // The map already includes the static pool surface.
            DrawPoolSparkles(&aBackground3G);
        }
        if (aTransformBackground4.mFrame != -1)
        {
            Graphics aBackground4G(*g);
            const auto canvas = aCreditsReanim->TrackCanvas(aTransformBackground4.mImageSlot);
            aBackground4G.ClipRect(aTransformBackground4.mTransX, aTransformBackground4.mTransY, canvas.width - 1, canvas.height - 1);
            aBackground4G.DrawImageF(IMAGE_BACKGROUND2, aTransformBackground4.mTransX - BOARD_WIDTH / 2, aTransformBackground4.mTransY - BOARD_HEIGHT / 2);
        }
    }
    const auto layers = LayersForMovie(aCreditsReanim->mReanimationType);
    // Exactly at frame 124 the first window and the roof share a key.
    // The roof covers the right frame but passes behind the other two.
    if (aDrawClippedBackgrounds2 && scenery.front.image)
    {
        constexpr ReanimRange right[] = {{0, 1}};
        constexpr ReanimRange others[] = {{1, 3}};
        aCreditsReanim->DrawRanges(g, right);
        scenery.Draw(*g, aCreditsReanim->mColorOverride.mAlpha);
        aCreditsReanim->DrawRanges(g, others);
    }
    else
    {
        scenery.Draw(*g, aCreditsReanim->mColorOverride.mAlpha);
        aCreditsReanim->DrawRanges(g, layers.background);
    }

    bool aDrawPool = false;
    bool aDrawNightPool = false;
    bool aDrawDoorBottom = false;
    bool aDrawChimney = false;
    bool aDrawDiscoLights = false;
    bool aDrawFog = false;
    if (mCreditsPhase == CreditsPhase::CREDITS_MAIN1)
    {
        if (aPlaybackPhase > aFrameFactor * 203.0f && aPlaybackPhase < aFrameFactor * 268.0f)
        {
            aDrawPool = true;
        }
        if (aPlaybackPhase > aFrameFactor * 305.0f && aPlaybackPhase < aFrameFactor * 339.0f)
        {
            aDrawPool = true;
            aDrawDoorBottom = true;
        }
    }
    if (mCreditsPhase == CreditsPhase::CREDITS_MAIN2)
    {
        if (aPlaybackPhase > aFrameFactor * 187.0f && aPlaybackPhase < aFrameFactor * 249.0f)
        {
            aDrawPool = true;
            aDrawNightPool = true;
            if (scenery.back.image || scenery.front.image)
            {
                aDrawDiscoLights = true;
            }
        }
        if (aPlaybackPhase > aFrameFactor * 123.0f && aPlaybackPhase < aFrameFactor * 189.0f)
        {
            if (scenery.back.image)
            {
                aDrawDiscoLights = true;
            }
        }
        if (aPlaybackPhase > aFrameFactor * 189.0f && aPlaybackPhase < aFrameFactor * 249.0f)
        {
            if (scenery.front.image)
            {
                aDrawDiscoLights = true;
                aDrawFog = true;
            }
        }
    }
    if (mCreditsPhase == CreditsPhase::CREDITS_MAIN3)
    {
        if (aPlaybackPhase > aFrameFactor * 123.0f && aPlaybackPhase < aFrameFactor * 218.0f)
        {
            aDrawChimney = true;
        }
        if (aPlaybackPhase > aFrameFactor * 217.0f)
        {
            if (scenery.back.image)
            {
                aDrawDiscoLights = true;
            }
        }
    }
    if (!scenery.front.image)
    {
        aDrawDoorBottom = false;
        aDrawChimney = false;
    }
    else
    {
        aBackground2G.mTransX += scenery.front.x + 220.0f;
        if (aDrawPool || aDrawNightPool)
        {
            Lawn::poolEffect->PoolEffectDraw(&aBackground2G, aDrawNightPool);
            DrawPoolSparkles(&aBackground2G);
        }
    }
    
    if (aDrawDoorBottom)
    {
        aBackground2G.DrawImage(IMAGE_BACKGROUND3_GAMEOVER_INTERIOR_OVERLAY, -171, 241);
    }
    mCast.Draw(*g, *aCreditsReanim, CreditsPlayback::Layer::Stage, layers.stage);

    if (aDrawDoorBottom)
        g->ClipRect(48, 0, BOARD_WIDTH, BOARD_HEIGHT);
    if (aDrawDiscoLights)
    {
        float aDiscoTime = aCreditsReanim->Definition()->mTracks.frameCount * aPlaybackPhase / (aCreditsReanim->mAnimRate);
        DrawDisco(g, 600.0f, 450.0f, aDiscoTime);
        DrawDisco(g, 200.0f, 450.0f, aDiscoTime);
    }
    if (aDrawFog)
    {
        aBackground2G.DrawImage(IMAGE_REANIM_CREDITS_FOGMACHINE, 600, 200);
    }
    auto actorPictures = layers.actors;
    if (mSunset)
    {
        // The two consecutive passes use one set of plant clocks.
        aCreditsReanim->DrawRanges(g, actorPictures);
        mSunset->Draw(*g);
        mSunset->Draw(*g);
        actorPictures = {};
    }
    mCast.Draw(*g, *aCreditsReanim, CreditsPlayback::Layer::Actors, actorPictures);

    if (aDrawDoorBottom)
    {
        g->mClipRect=movieClip;
        aBackground2G.DrawImage(IMAGE_BACKGROUND3_GAMEOVER_MASK, -172, 234);
    }
    if (aDrawChimney)
    {
        aBackground2G.DrawImage(IMAGE_BACKGROUND5_GAMEOVER_MASK, -220, 81);
    }
    if (mCreditsPhase==CreditsPhase::CREDITS_MAIN3 &&
        aPlaybackPhase>=aFrameFactor*240.0f && aPlaybackPhase<aFrameFactor*300.0f)
        DrawIrisBorder(g,aCreditsReanim);
    aCreditsReanim->DrawRanges(g, layers.foreground);

    TodParticleCluster* aParticle = nullptr;
    for (const auto poolSlot : AllocatedSlots(Effects::particles->mClusters))
    {
        aParticle = &Effects::particles->mClusters[poolSlot];
        if (!aParticle->mIsAttachment)
        {
            aParticle->Draw(g, Effects::animations->mVisualTimeNs);
        }
    }

    if (aDrawFog)
    {
        float aPercent = TodAnimateCurveFloat(aFrameFactor * 189.0f, aFrameFactor * 249.0f, aPlaybackPhase, 0.0f, 1.0f, Curves::Linear);
        DrawFogEffect(&aBackground2G, aPercent);
    }
    aCreditsReanim->DrawRanges(g, layers.foreground);

    if (mDrawBrain)
    {
        g->DrawImageF(IMAGE_BRAIN, mBrainPosX, mBrainPosY);
    }
}

void CreditScreen::UpdateBlink(std::uint64_t deltaNs)
{
    mBlinkTimeNs = Sexy::Deadline::Add(mBlinkTimeNs, deltaNs);
    if (mBlinkCountdown.Pending(mBlinkTimeNs))
    {
        return;
    }

    mBlinkCountdown.Arm(mBlinkTimeNs, 700);
    Reanimation* aCreditsReanim = Effects::ReanimationGet(mCreditsReanimID);
    Reanimation* aSunFlowerReanim = mCast.Find(ReanimationType::REANIM_SUNFLOWER);
    if (aSunFlowerReanim)
    {
        if (mCreditsPhase == CreditsPhase::CREDITS_MAIN3)
        {
            int aFrameCount = aCreditsReanim->Definition()->mTracks.frameCount - 1;
            float aFrameFactor = 1.0f / aFrameCount;
            if ((static_cast<double>(aCreditsReanim->SamplePlayback().phaseNs) / aCreditsReanim->mPeriodNs) > aFrameFactor * 200.0f)
            {
                return;
            }
        }

        const auto aBlinkReanimID = Effects::NewReanimation(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(), ReanimationType::REANIM_SUNFLOWER, Effects::animations->mVisualTimeNs);
        Reanimation* aBlinkReanim = Effects::ReanimationGet(aBlinkReanimID);
        aBlinkReanim->SetFramesForLayer(ReanimActions::SunFlower::anim_blink);
        aBlinkReanim->ApplyRate(15.0f);
        aBlinkReanim->ChangeLoopType(ReanimLoopType::REANIM_PLAY_ONCE_FULL_LAST_FRAME);
        aBlinkReanim->AttachToAnotherReanimation(aSunFlowerReanim, ReanimTracks::SunFlower::anim_idle, aBlinkReanimID);
    }
}

//0x436A30
void CreditScreen::Update()
{
    const int replayX = App::screenBounds.mX - mX + 10;
    if (mReplayButton->mX != replayX)
        mReplayButton->Move(replayX, mReplayButton->mY);
    Widget::Update();
    if (!mCreditsPaused && !mMainMenuButton->mIsOver && !mReplayButton->mIsOver)
    {
        App::SetCursor(CURSOR_POINTER);
    }
    if (mDrawCount == 0 || mCreditsPaused)
    {
        return;
    }

    mUpdateCount++;
    if (mUpdateCount == 1)
    {
        PreLoadCredits();
        PlayReanim(1);
        Lawn::music->MusicCreditScreenInit();
        Lawn::music->MakeSureMusicIsPlaying(MusicTune::MUSIC_TUNE_CREDITS_ZOMBIES_ON_YOUR_LAWN);
        App::ClearUpdateBacklog(false);
        mTimerSinceStart.Start();
    }
    else if (mDontSync)
    {
        UpdateMovie();
    }
    else if (mCreditsPhase == CreditsPhase::CREDITS_END)
    {
        UpdateMovie();
        // 1073 004396F0: 0.25 logical pixels per 100 Hz update, then wrap
        // after the whole roll and a further 120 pixels have passed.
        mCreditsScrollPosition = AdvanceCreditsScroll(mCreditsScrollPhaseNs,
            mMainMenuButton->mY - 50, mCreditsContentHeight, Sexy::gUpdateIntervalNs);
    }
    else if (mUpdateCount > 1)
    {
        Reanimation* aCreditsReanim = Effects::ReanimationGet(mCreditsReanimID);
        int aDurationSinceStart = mTimerSinceStart.GetDuration();
        int aDurationReanimation = (aCreditsReanim->Definition()->mTracks.frameCount * (static_cast<double>(aCreditsReanim->SamplePlayback().phaseNs) / aCreditsReanim->mPeriodNs) / (aCreditsReanim->mAnimRate)) * 1000.0f;
        if (mCreditsPhase == CreditsPhase::CREDITS_MAIN2)
        {
            aDurationReanimation += 57142;
        }
        else if (mCreditsPhase == CreditsPhase::CREDITS_MAIN3)
        {
            aDurationReanimation += 112000;
        }

        int aUnsyncedDuration = aDurationSinceStart - aDurationReanimation;
        if (aUnsyncedDuration > 10000)
        {
            JumpToFrame((CreditsPhase)((int)mCreditsPhase + 1), 0.0f);
            aUnsyncedDuration = 0;
        }
        // Catch up the missing total once. A delayed app update can be much
        // longer than the target frame interval; reusing its whole delta for
        // every movie iteration would multiply elapsed movie time.
        auto remainingNs = static_cast<std::uint64_t>(std::max(0, aUnsyncedDuration)) * 1'000'000;
        const auto quantumNs = std::max<std::uint64_t>(1, App::frameTiming.mIntervalNs);
        while (remainingNs != 0)
        {
            const auto stepNs = std::min(remainingNs, quantumNs);
            UpdateMovie(stepNs);
            remainingNs -= stepNs;
        }
    }

    mLastDrawCount = mDrawCount;
    MarkDirty();
}

namespace
{
    // CreditScreen::UpdateMovie 向日葵唱歌头贴表（B 形态手工迁移）：aSunflowerFrame
    // 1..5 -> 头部贴图覆盖；0（初值）与越界 = 原 default 行（nullptr，无覆盖）。
    // 逐槽对照原 switch 0 差异（int 下标，非枚举驱动）。
    constexpr std::uint32_t kSunflowerHeadAppearance[6] = {
        ReanimOptions::SunFlower::anim_idle::Default,
        ReanimOptions::SunFlower::anim_idle::SUNFLOWER_HEAD_SING1,
        ReanimOptions::SunFlower::anim_idle::SUNFLOWER_HEAD_SING2,
        ReanimOptions::SunFlower::anim_idle::SUNFLOWER_HEAD_SING3,
        ReanimOptions::SunFlower::anim_idle::SUNFLOWER_HEAD_SING4,
        ReanimOptions::SunFlower::anim_idle::SUNFLOWER_HEAD_SING5,
    };
    static_assert(sizeof(kSunflowerHeadAppearance) / sizeof(kSunflowerHeadAppearance[0]) == 6,
        "kSunflowerHeadOverride 槽位须与 aSunflowerFrame 值域(0..5)同步");

}  // namespace

//0x436BE0
void CreditScreen::StopPoolSparkles()
{
    Effects::RemoveParticle(mPoolSparklyParticleID);
}

void CreditScreen::UpdatePoolSparkles(Reanimation& movie, double phase, float factor, std::uint64_t deltaNs, std::int64_t nowNs)
{
    const auto visible = [&](ReanimTrackId track) {
        ReanimatorTransform transform;
        movie.GetCurrentTransform(movie.FindTrackIndex(track), &transform);
        return transform.mFrame != -1;
    };
    bool active = false;
    if (mCreditsPhase == CreditsPhase::CREDITS_MAIN1)
        active = ((phase > factor * 203 && phase < factor * 268) ||
                  (phase > factor * 305 && phase < factor * 339)) && CreditsPlayback::SampleScenery(movie).front.image;
    else if (mCreditsPhase == CreditsPhase::CREDITS_MAIN2)
        active = (phase < factor * 125 && visible(ReanimTrackId::WindowBottom)) ||
                 (phase > factor * 187 && phase < factor * 249 && CreditsPlayback::SampleScenery(movie).front.image);
    if (!active) { StopPoolSparkles(); return; }
    auto* sparkle = Effects::ParticleTryToGet(mPoolSparklyParticleID);
    if (!sparkle)
    {
        mPoolSparklyParticleID = Effects::AddTodParticle(450, 295, BoardDrawPlacement::BeforeBackdrop(), ParticleEffect::PARTICLE_POOL_SPARKLY,
            nowNs - static_cast<std::int64_t>(deltaNs), 0, ParticleOwner::Object);
        sparkle = Effects::ParticleTryToGet(mPoolSparklyParticleID);
        if (!sparkle) return;
    }
    if (sparkle->Update(deltaNs, nowNs, nowNs - static_cast<std::int64_t>(deltaNs)))
    {
        Effects::RemoveParticle(mPoolSparklyParticleID);
    }
}

void CreditScreen::DrawPoolSparkles(Graphics* g)
{
    auto* sparkle = Effects::ParticleTryToGet(mPoolSparklyParticleID);
    if (!sparkle) return;
    Graphics water(*g);
    water.ClipRect(35, 279, 720, 159);
    sparkle->Draw(&water, Effects::animations->mVisualTimeNs);
}

void CreditScreen::UpdateMovie(std::uint64_t deltaNs)
{
    // Credits owns this clock: each catch-up iteration is a real movie step.
    // LawnApp leaves it frozen while Credits is paused or awaiting its first draw.
    if (deltaNs > INT64_MAX)
        throw std::overflow_error("credits movie update exceeds clock range");
    UpdateBlink(deltaNs);
    auto& visualNowNs = Effects::animations->mVisualTimeNs;
    visualNowNs = ReanimClock::Add(visualNowNs, static_cast<std::int64_t>(deltaNs));

    Reanimation* aCreditsReanim = Effects::ReanimationGet(mCreditsReanimID);
    const int aFrameCount = aCreditsReanim->Definition()->mTracks.frameCount - 1;
    const float aFrameFactor = 1.0f / aFrameCount;

    if (mCast.Update(*aCreditsReanim, visualNowNs, deltaNs))
    {
        mSunset.reset();
        Effects::ReleaseOwnedReanimation(mCreditsReanimID);
        return;
    }
    if (mCreditsPhase == CREDITS_MAIN2)
        UpdateSunset(*aCreditsReanim, visualNowNs, deltaNs);
    if (mFogParticleID != PARTICLECLUSTERID_NULL)
        Effects::particles->UpdateOwned(mFogParticleID, visualNowNs, deltaNs);
    Effects::UpdateAt(visualNowNs, visualNowNs, visualNowNs, deltaNs, deltaNs, deltaNs);
    const auto events = aCreditsReanim->EventsThisStep();
    const double phase = static_cast<double>(events.currentNs) / aCreditsReanim->mPeriodNs;
    UpdatePoolSparkles(*aCreditsReanim, phase, aFrameFactor, deltaNs, visualNowNs);
    Lawn::poolEffect->PoolEffectUpdate(visualNowNs, deltaNs);

    if (mCreditsPhase == CreditsPhase::CREDITS_MAIN1)
    {
        static constexpr int flashes[] = {
            128, 130, 132, 134, 136, 138, 140, 142
        };
        if (std::any_of(std::begin(flashes), std::end(flashes), [&](auto frame) {
            return events.Count(frame, aFrameCount) != 0;
        }))
        {
            Effects::AddTodParticle(BOARD_WIDTH / 2, BOARD_HEIGHT / 2, BoardDrawPlacement::OnScreen(ScreenDrawPass::LawnTop, 1), ParticleEffect::PARTICLE_CREDIT_STROBE, visualNowNs);
        }
        if (events.Crossed(aFrameFactor * 136.5f))
        {
            Effects::AddTodParticle(BOARD_WIDTH / 2, BOARD_HEIGHT / 2, BoardDrawPlacement::OnScreen(ScreenDrawPass::LawnTop, 1), ParticleEffect::PARTICLE_CREDITS_RAYSWIPE, visualNowNs);
        }
        if (events.Count(330, aFrameCount) != 0)
        {
            Lawn::PlayFoley(FoleyType::FOLEY_SCREAM);
        }
        if (events.Count(336, aFrameCount) != 0)
        {
            Lawn::soundSystem->StopFoley(FoleyType::FOLEY_SCREAM);
        }
    }
    if (mCreditsPhase == CreditsPhase::CREDITS_MAIN2 || mCreditsPhase == CreditsPhase::CREDITS_MAIN3)
    {
        const auto& color = phase < aFrameFactor * 124.0f ? Color::Black : Color::White;
        aCreditsReanim->SetTrackColor(aCreditsReanim->FindTrackIndex(ReanimTrackId::Words), color);
        aCreditsReanim->SetTrackColor(aCreditsReanim->FindTrackIndex(ReanimTrackId::Words2), color);

        Reanimation* aUndeadReanim = mCast.Find(ReanimationType::REANIM_CREDITS_WEARETHEUNDEAD);
        if (aUndeadReanim)
        {
            aUndeadReanim->SetTrackColor(ReanimTracks::Credits_WeAreTheUndead::bubbletext1, Color::Black);
            aUndeadReanim->SetTrackColor(ReanimTracks::Credits_WeAreTheUndead::bubbletext2, Color::Black);
            aUndeadReanim->SetTrackColor(ReanimTracks::Credits_WeAreTheUndead::bubbletext3, Color::Black);

            const float shake = phase > aFrameFactor * 112.0f ? 2.0f : 0.0f;
            const auto& text = aUndeadReanim->ReadTrack(ReanimTracks::Credits_WeAreTheUndead::ShakyText);
            if (text.mShakeOverride != shake)
                aUndeadReanim->SetShakeOverride(ReanimTrackId::ShakyText, shake);
        }

        if (events.Count(120, aFrameCount) != 0)
        {
            Effects::AddTodParticle(BOARD_WIDTH / 2, BOARD_HEIGHT / 2, BoardDrawPlacement::OnScreen(ScreenDrawPass::LawnTop, 1), ParticleEffect::PARTICLE_CREDITS_ZOMBIEHEADWIPE, visualNowNs);
        }
    }
    if (mCreditsPhase == CreditsPhase::CREDITS_MAIN2)
    {
        static constexpr float flashes[] = {
            111.5f, 115.5f, 119.5f, 121.5f, 123.5f, 125.5f, 127.5f, 131.5f,
            135.5f, 139.5f, 143.5f, 147.5f, 151.5f, 155.5f, 159.5f, 163.5f,
            167.5f, 171.5f, 175.5f, 179.5f, 183.5f, 187.5f, 191.5f, 195.5f,
            199.5f, 203.5f, 207.5f, 211.5f, 215.5f, 219.5f, 223.5f, 227.5f,
            231.5f, 235.5f, 239.5f, 243.5f
        };
        if (std::any_of(std::begin(flashes), std::end(flashes), [&](auto frame) {
            return events.Crossed(aFrameFactor * frame);
        }))
        {
            Effects::AddTodParticle(BOARD_WIDTH / 2, BOARD_HEIGHT / 2, BoardDrawPlacement::OnScreen(ScreenDrawPass::LawnTop, 1), ParticleEffect::PARTICLE_CREDIT_STROBE, visualNowNs);
        }
        if (events.Crossed(aFrameFactor * 332.75f))
        {
            Effects::AddTodParticle(678.0f, 352.0f, BoardDrawPlacement::OnScreen(ScreenDrawPass::LawnTop, 1), ParticleEffect::PARTICLE_MELONSPLASH, visualNowNs);
        }
        if (events.Count(336, aFrameCount) != 0)
        {
            auto& holder = *Effects::particles;
            holder.ForEachCluster([&](TodParticleCluster& group) {
                if (group.mEffectType == PARTICLE_MELONSPLASH)
                    holder.FreeParticleCluster(group.ID());
            });
        }
        if (events.Count(342, aFrameCount) != 0)
        {
            Effects::AddTodParticle(BOARD_WIDTH / 2, BOARD_HEIGHT / 2, BoardDrawPlacement::OnScreen(ScreenDrawPass::LawnTop, 1), ParticleEffect::PARTICLE_CREDIT_STROBE, visualNowNs);
        }

        const bool startFog = events.Count(188, aFrameCount) != 0;
        auto* fog = startFog || mFogParticleID == ParticleClusterID::PARTICLECLUSTERID_NULL
            ? nullptr : Effects::ParticleTryToGet(mFogParticleID);
        if (startFog || fog)
        {
            const bool stopFog = events.Count(248, aFrameCount) != 0;
            float fogX = 0.0f;
            if (startFog || !stopFog)
            {
                fogX = CreditsPlayback::SampleScenery(*aCreditsReanim).front.x + 856.0f;
            }
            // A long update can cross both cues. Create before stopping to preserve births and RNG.
            if (startFog)
            {
                Effects::RemoveParticle(mFogParticleID);
                mFogParticleID = Effects::AddTodParticle(fogX, 230.0f, BoardDrawPlacement::OnScreen(ScreenDrawPass::LawnTop, 1),
                    ParticleEffect::PARTICLE_CREDITS_FOG, visualNowNs, 0, ParticleOwner::Board);
                fog = Effects::ParticleTryToGet(mFogParticleID);
            }
            if (fog && stopFog)
            {
                Effects::RemoveParticle(mFogParticleID);
            }
            else if (fog)
                fog->SystemMove(fogX, 230.0f);
        }
    }
    if (mCreditsPhase == CreditsPhase::CREDITS_MAIN3)
    {
        if (events.Count(65, aFrameCount) != 0)
        {
            Lawn::PlayFoley(FoleyType::FOLEY_DOLPHIN_APPEARS);
        }
        static constexpr int flashes[] = {
            111, 115, 119, 121, 123, 219, 223, 227,
            231, 235, 239, 243, 247
        };
        if (std::any_of(std::begin(flashes), std::end(flashes), [&](auto frame) {
            return events.Count(frame, aFrameCount) != 0;
        }))
        {
            Effects::AddTodParticle(BOARD_WIDTH / 2, BOARD_HEIGHT / 2, BoardDrawPlacement::OnScreen(ScreenDrawPass::LawnTop, 1), ParticleEffect::PARTICLE_CREDIT_STROBE, visualNowNs);
        }
    }

    float aFraction;
    CreditsTiming* aBeforeTiming;
    CreditsTiming* aAfterTiming;
    const float frame = (aFrameCount + 1) * phase - 1.0f;
    GetTiming(frame, &aBeforeTiming, &aAfterTiming, &aFraction);

    int aSunflowerFrame = 0;
    mDrawBrain = false;
    if (aBeforeTiming && aAfterTiming)
    {
        switch (aAfterTiming->mBrainType)
        {
        case CreditBrainType::BRAIN_FLY_ON: {
            (void)aBeforeTiming;
            this->mBrainPosX = TodAnimateCurveFloat(0.0f, 1.0f, aFraction, -50.0f, aAfterTiming->mWordX - 15.0f, Curves::EaseInOut);
            this->mBrainPosY = TodAnimateCurveFloat(0.0f, 1.0f, aFraction, 505.0f, 485.0f, Curves::BounceFastMiddle);
            this->mDrawBrain = true;
            break;
        }
        case CreditBrainType::BRAIN_FAST_ON: {
            (void)aBeforeTiming;
            this->mBrainPosX =
                TodAnimateCurveFloat(0.0f, 1.0f, aFraction, aAfterTiming->mWordX - 50.0f, aAfterTiming->mWordX - 15.0f, Curves::EaseInOut);
            this->mBrainPosY = TodAnimateCurveFloat(0.0f, 1.0f, aFraction, 485.0f, 505.0f, Curves::EaseInOut);
            this->mDrawBrain = true;
            break;
        }
        case CreditBrainType::BRAIN_FAST_OFF: {
            (void)aAfterTiming;
            this->mBrainPosX = TodAnimateCurveFloat(0.0f, 1.0f, aFraction, aBeforeTiming->mWordX - 15.0f, aBeforeTiming->mWordX + 25.0f,
                                                    Curves::EaseInOut);
            this->mBrainPosY = TodAnimateCurveFloat(0.0f, 1.0f, aFraction, 505.0f, 485.0f, Curves::EaseInOut);
            this->mDrawBrain = true;
            break;
        }
        case CreditBrainType::BRAIN_FLY_OFF: {
            (void)aAfterTiming;
            this->mBrainPosX = TodAnimateCurveFloat(0.0f, 1.0f, aFraction, aBeforeTiming->mWordX - 15.0f, 850.0f, Curves::EaseInOut);
            this->mBrainPosY = TodAnimateCurveFloat(0.0f, 1.0f, aFraction, 505.0f, 485.0f, Curves::BounceFastMiddle);
            this->mDrawBrain = true;
            break;
        }
        default:
            if (aBeforeTiming->mBrainType == CreditBrainType::BRAIN_FLY_ON || aBeforeTiming->mBrainType == CreditBrainType::BRAIN_FAST_ON ||
                aBeforeTiming->mBrainType == CreditBrainType::BRAIN_NEXT_WORD)
            {
                mBrainPosX = TodAnimateCurveFloat(0.0f, 1.0f, aFraction, aBeforeTiming->mWordX - 15.0f, aAfterTiming->mWordX - 15.0f,
                                                  Curves::EaseInOut);
                mBrainPosY = TodAnimateCurveFloat(0.0f, 1.0f, aFraction, 505.0f, 485.0f, Curves::BounceFastMiddle);
                mDrawBrain = true;
            }

            break;
        }
        float aFramesForWord = aAfterTiming->mFrame - aBeforeTiming->mFrame;
        float aFramesTillEnd = (1.0f - aFraction) * aFramesForWord;

        // B 形态 -> 常量表 kWordPhonemeFrames（原 6 支链中 4 支音素映射合并；
        // 行序 = CreditWordType 枚举序 0..4，count_last=末值 WORD_OFF 锚定，
        // OFF 槽 0 = 原默认不动）。前两支时序闭口（!= WORD_OFF 且起始/收尾
        // 窗口，混排判别式）表外保留。
        static constexpr uint8_t kWordPhonemeFrames[(int)CreditWordType::WORD_OFF + 1] = {
            2,  // 0 WORD_AA
            3,  // 1 WORD_EE
            4,  // 2 WORD_AW
            5,  // 3 WORD_OH
            0,  // 4 WORD_OFF（原默认）
        };
        static_assert(sizeof(kWordPhonemeFrames) / sizeof(kWordPhonemeFrames[0]) ==
            (int)CreditWordType::WORD_OFF + 1, "kWordPhonemeFrames 槽位须与 CreditWordType 枚举同步");

        if (aBeforeTiming->mWordType != CreditWordType::WORD_OFF && aFramesForWord * aFraction < 0.2f)
        {
            aSunflowerFrame = 1;
        }
        else if (aBeforeTiming->mWordType != CreditWordType::WORD_OFF && aFramesTillEnd < 0.4f)
        {
            aSunflowerFrame = 1;
        }
        else if ((unsigned)aBeforeTiming->mWordType <= (unsigned)CreditWordType::WORD_OFF)
        {
            aSunflowerFrame = kWordPhonemeFrames[(int)aBeforeTiming->mWordType];
        }
    }

    Reanimation* aSunFlowerReanim = mCast.Find(ReanimationType::REANIM_SUNFLOWER);
    if (aSunFlowerReanim)
    {
        if (mCreditsPhase == CreditsPhase::CREDITS_MAIN3 && phase > aFrameFactor * 255.0f)
        {
            aSunFlowerReanim->SetVariantOptionAt(ReanimTracks::SunFlower::anim_idle, ReanimOptions::SunFlower::anim_idle::SUNFLOWER_HEAD_WINK);
            Reanimation* aStageReanim = mCast.Find(ReanimationType::REANIM_CREDITS_STAGE);
            if (aSunFlowerReanim->mAnimRate != 0.0f)
            {
                aSunFlowerReanim->Seek(aSunFlowerReanim->mLastFrameNs, aSunFlowerReanim->mPeriodNs);
                aSunFlowerReanim->ApplyRate(0.0f);
            }
            if (aStageReanim && aStageReanim->mAnimRate != 0.0f)
            {
                aStageReanim->Seek(aStageReanim->mLastFrameNs, aStageReanim->mPeriodNs);
                aStageReanim->ApplyRate(0.0f);
            }
        }
        else
        {
            const auto aHeadAppearance = static_cast<unsigned>(aSunflowerFrame) < 6u
                ? kSunflowerHeadAppearance[aSunflowerFrame] : 0u;
            aSunFlowerReanim->SetVariantOptionAt(ReanimTracks::SunFlower::anim_idle, aHeadAppearance);
        }
    }

    // Consume the retiring movie's whole event interval and pose first.
    // PlayReanim marks that movie and its attachments dead, so changing phase
    // earlier would discard crossed events (including sound stop/particle
    // cleanup), and mix the new movie with the old frame-count denominator.
    // Nothing below this point may use the retiring animation pointers.
    switch (mCreditsPhase)
    {
    case CreditsPhase::CREDITS_MAIN1: {
        if (aCreditsReanim->mLoopCount > 0)
        {
            aCreditsReanim = PlayReanim(2);
            mCreditsPhase = CreditsPhase::CREDITS_MAIN2;
        }
        break;
    }
    case CreditsPhase::CREDITS_MAIN2: {
        if (aCreditsReanim->mLoopCount > 0)
        {
            aCreditsReanim = PlayReanim(3);
            mCreditsPhase = CreditsPhase::CREDITS_MAIN3;
        }
        break;
    }
    case CreditsPhase::CREDITS_MAIN3: {
        if (aCreditsReanim->mLoopCount > 0)
        {
            mCreditsPhase = CreditsPhase::CREDITS_END;
            mCreditsEndStartNs = visualNowNs;
        }
        break;
    }
    case CreditsPhase::CREDITS_END: {
        const auto revealNs = Sexy::Deadline::Add(mCreditsEndStartNs, Sexy::TicksToNs(50));
        if (Sexy::CrossedTimeNs(visualNowNs - static_cast<std::int64_t>(deltaNs), visualNowNs, revealNs))
        {
            mMainMenuButton->SetVisible(true);
            mReplayButton->SetVisible(true);
        }
        break;
    }
    default:
        break;
    }
}

//0x438010
void CreditScreen::JumpToFrame(CreditsPhase thePhase, float theFrame)
{
    mMainMenuButton->SetVisible(false);
    mReplayButton->SetVisible(false);
    mCreditsEndStartNs = 0;
    mFogParticleID = mPoolSparklyParticleID = PARTICLECLUSTERID_NULL;
    mCreditsReanimID = REANIMATIONID_NULL;
    mCast.Clear();
    mSunset.reset();
    Effects::FreeAll();

    Reanimation* aReanim;
    if (thePhase == CreditsPhase::CREDITS_END)
    {
        aReanim = PlayReanim(3);
    }
    else
    {
        aReanim = PlayReanim((int)thePhase + 1);
    }

    float aFrameFactor = 1.0f / (aReanim->Definition()->mTracks.frameCount - 1);
    int aMusicOffset = theFrame * 12142.0f;
    int aJumpMilliseconds = theFrame * 1000.0f / 7.0f;

    // 原版降阈值梯保留（对拍 2026-10-03：kMusicOffsetLadder 线性配对查表
    // -31~-37% 回退；字幕影片结构固定、改版不会加新梯级，不适用"可扩展
    // 键空间保留表形态"豁免，按 >10% 回退规则恢复原链）
    if (thePhase == CreditsPhase::CREDITS_MAIN1)
    {
        if (theFrame >= 368.0f)
        {
            aMusicOffset = 12142.0f * (theFrame - 368.0f) + 4634474.0f;
        }
        else if (theFrame >= 340.0f)
        {
            aMusicOffset = 12142.0f * (theFrame - 340.0f) + 4280738.0f;
        }
        else if (theFrame >= 304.0f)
        {
            aMusicOffset = 12142.0f * (theFrame - 304.0f) + 3825710.0f;
        }
        else if (theFrame >= 272.0f)
        {
            aMusicOffset = 12142.0f * (theFrame - 272.0f) + 3421764.0f;
        }
        else if (theFrame >= 144.0f)
        {
            aMusicOffset = 12142.0f * (theFrame - 144.0f) + 1805688.0f;
        }
        else if (theFrame >= 128.0)
        {
            aMusicOffset = 12142.0f * (theFrame - 128.0f) + 1603662.0f;
        }
    }
    else if (thePhase == CreditsPhase::CREDITS_MAIN2)
    {
        if (theFrame >= 320.0f)
        {
            aMusicOffset = 12142.0f * (theFrame - 320.0f) + 9069118.0f;
            aJumpMilliseconds += 57142;
        }
        else if (theFrame >= 248.0f)
        {
            aMusicOffset = 12142.0f * (theFrame - 248.0f) + 8159850.0f;
            aJumpMilliseconds += 57142;
        }
        else if (theFrame >= 188.0f)
        {
            aMusicOffset = 12142.0f * (theFrame - 188.0f) + 7401454.0f;
            aJumpMilliseconds += 57142;
        }
        else if (theFrame >= 124.0f)
        {
            aMusicOffset = 12142.0f * (theFrame - 124.0f) + 6593548.0f;
            aJumpMilliseconds += 57142;
        }
        else
        {
            aMusicOffset = 12142.0f * theFrame + 5026370.0f;
            aJumpMilliseconds += 57142;
        }
    }
    else if (thePhase == CreditsPhase::CREDITS_MAIN3)
    {
        if (theFrame >= 240.0f)
        {
            aMusicOffset = 12142.0f * (theFrame - 240.0f) + 12897822.0f;
            aJumpMilliseconds += 112000;
        }
        else if (theFrame >= 216.0f)
        {
            aMusicOffset = 12142.0f * (theFrame - 216.0f) + 12594510.0f;
            aJumpMilliseconds += 112000;
        }
        else if (theFrame >= 124.0f)
        {
            aMusicOffset = 12142.0f * (theFrame - 124.0f) + 11434414.0f;
            aJumpMilliseconds += 112000;
        }
        else
        {
            aMusicOffset = 12142.0f * theFrame + 9864866.0f;
            aJumpMilliseconds += 112000;
        }
    }
    else if (thePhase == CreditsPhase::CREDITS_END)
    {
        aMusicOffset = 14047138;
        aJumpMilliseconds += 159142;
    }

    Lawn::music->PlayFromOffset(MusicFile::MUSIC_FILE_CREDITS_ZOMBIES_ON_YOUR_LAWN, aMusicOffset - 900, 1.0f);
    if (thePhase == CreditsPhase::CREDITS_END)
    {
        aReanim->Seek(1000);
    }
    else
    {
        aReanim->Seek(theFrame, aReanim->Definition()->mTracks.frameCount - 1);
    }

    mCreditsPhase = thePhase;
    if (thePhase == CreditsPhase::CREDITS_END)
        mCreditsEndStartNs = Effects::animations->mVisualTimeNs;
    mTimerSinceStart.SetStartTime(aJumpMilliseconds);
}

void CreditScreen::KeyChar(SexyChar theChar)
{
    if (mCreditsPaused || !App::debugKeysEnabled)
        return;

    // 原版跳帧键链保留（对拍 2026-10-03：kKeyJumpRows 配对查表 -22~-25%
    // 回退；字幕影片按键集固定、改版不会扩，按 >10% 回退规则恢复原链）
    if (theChar == ('1'))
    {
        CreditScreen::JumpToFrame(CreditsPhase::CREDITS_MAIN1, 0.0f);
    }
    else if (theChar == ('2'))
    {
        CreditScreen::JumpToFrame(CreditsPhase::CREDITS_MAIN1, 128.0f);
    }
    else if (theChar == ('3'))
    {
        CreditScreen::JumpToFrame(CreditsPhase::CREDITS_MAIN1, 144.0f);
    }
    else if (theChar == ('4'))
    {
        CreditScreen::JumpToFrame(CreditsPhase::CREDITS_MAIN1, 272.0f);
    }
    else if (theChar == ('5'))
    {
        CreditScreen::JumpToFrame(CreditsPhase::CREDITS_MAIN1, 304.0f);
    }
    else if (theChar == ('6'))
    {
        CreditScreen::JumpToFrame(CreditsPhase::CREDITS_MAIN1, 340.0f);
    }
    else if (theChar == ('7'))
    {
        CreditScreen::JumpToFrame(CreditsPhase::CREDITS_MAIN1, 368.0f);
    }
    else if (theChar == ('q'))
    {
        CreditScreen::JumpToFrame(CreditsPhase::CREDITS_MAIN2, 0.0f);
    }
    else if (theChar == ('w'))
    {
        CreditScreen::JumpToFrame(CreditsPhase::CREDITS_MAIN2, 124.0f);
    }
    else if (theChar == ('e'))
    {
        CreditScreen::JumpToFrame(CreditsPhase::CREDITS_MAIN2, 188.0f);
    }
    else if (theChar == ('r'))
    {
        CreditScreen::JumpToFrame(CreditsPhase::CREDITS_MAIN2, 248.0f);
    }
    else if (theChar == ('t'))
    {
        CreditScreen::JumpToFrame(CreditsPhase::CREDITS_MAIN2, 320.0f);
    }
    else if (theChar == ('a'))
    {
        CreditScreen::JumpToFrame(CreditsPhase::CREDITS_MAIN3, 0.0f);
    }
    else if (theChar == ('s'))
    {
        CreditScreen::JumpToFrame(CreditsPhase::CREDITS_MAIN3, 124.0f);
    }
    else if (theChar == ('d'))
    {
        CreditScreen::JumpToFrame(CreditsPhase::CREDITS_MAIN3, 216.0f);
    }
    else if (theChar == ('f'))
    {
        CreditScreen::JumpToFrame(CreditsPhase::CREDITS_MAIN3, 240.0f);
    }
    else if (theChar == ('g'))
    {
        CreditScreen::JumpToFrame(CreditsPhase::CREDITS_MAIN3, 324.0f);
    }
    else if (theChar == ('n'))
    {
        mDontSync = !mDontSync;
    }
}

//0x438430
void CreditScreen::PauseCredits()
{
    if (mCreditsPaused || UI::creditScreen != this)
        return;

    WidgetLifetimeHold aPauseLifetime(*this);
    Lawn::soundSystem->StopFoley(FoleyType::FOLEY_SCREAM);
    Lawn::PlaySample(SOUND_PAUSE);
    mCreditsPaused = true;
    int aDurationOnPause = mTimerSinceStart.GetDuration();
    Lawn::music->GameMusicPause(true);

    const int aResult = UI::LawnMessageBox(
        Dialogs::DIALOG_MESSAGE, 
        gStr.CREDITS_PAUSE_HEADER.c_str(), 
        gStr.CREDITS_PAUSE_BODY.c_str(), 
        gStr.CREDITS_RESUME_BUTTON.c_str(), 
        gStr.MAIN_MENU_BUTTON.c_str(), 
        Dialog::BUTTONS_YES_NO);

    // The modal wait pumps updates. Keep this caller alive, but never let its
    // result close a replacement credits screen or resume a new scene's music.
    if (UI::creditScreen != this)
        return;

    if (aResult == Dialog::ID_NO)
    {
        UI::KillCreditScreen();
        UI::DoBackToMain();
        return; // DoBackToMain starts the menu's own music state.
    }

    mCreditsPaused = false;
    Lawn::music->GameMusicPause(false);
    mTimerSinceStart.SetStartTime(aDurationOnPause);
}

//0x438530
void CreditScreen::KeyDown(KeyCode theKey)
{
    if (mCreditsPaused)
        return;

    if (theKey == KeyCode::KEYCODE_SPACE || theKey == KeyCode::KEYCODE_RETURN || theKey == KeyCode::KEYCODE_ESCAPE)
    {
        PauseCredits();
    }
}

//0x438560
void CreditScreen::ButtonPress(int theId)
{
    if (theId == CreditScreen::Credits_Button_MainMenu)
    {
        Lawn::PlaySample(SOUND_GRAVEBUTTON);
    }
    else if (theId == CreditScreen::Credits_Button_Replay)
    {
        Lawn::PlaySample(SOUND_TAP);
    }
}

//0x4385A0
void CreditScreen::ButtonDepress(int theId)
{
    if (theId == CreditScreen::Credits_Button_MainMenu)
    {
        UI::KillCreditScreen();
        UI::DoBackToMain();
    }
    else if (theId == CreditScreen::Credits_Button_Replay)
    {
        UI::KillCreditScreen();
        UI::ShowCreditScreen();
    }
}

void CreditScreen::MouseUp(int, int, int){}
