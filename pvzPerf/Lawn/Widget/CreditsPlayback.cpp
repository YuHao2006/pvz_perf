#include "CreditsPlayback.h"
#include "LawnApp.h"
#include "GameConstants.h"
#include "Resources.h"
#include "Sexy.TodLib/EffectSystem.h"
#include "Sexy.TodLib/Reanimator.h"
#include "Sexy.TodLib/TodCommon.h"
#include "graphics/Image.h"
#include <algorithm>
#include <chrono>
#include <memory>
#include <span>

using namespace std::chrono_literals;
using namespace Sexy;

namespace CreditsPlayback
{
namespace
{
struct Position
{
    float x = 0, y = 0, sx = 1, sy = 1, skew = 0, alpha = 1;
};

struct Motion
{
    Position initial;
    std::span<const float> pan{};
    std::span<const Position> keys{};

    Position Sample(int first, const ReanimatorFrameTime& time) const
    {
        const auto tick = unsigned(time.mAnimFrameBeforeInt - first);
        const float t = time.mFraction;
        if (!pan.empty())
        {
            auto p = initial;
            const auto next = std::min<size_t>(tick + 1, pan.size() - 1);
            p.x = FloatLerp(pan[tick], pan[next], t);
            return p;
        }
        if (keys.empty()) return initial;
        if (tick + 1 >= keys.size()) return keys.back();
        const auto& a = keys[tick];
        const auto& b = keys[tick + 1];
        return {FloatLerp(a.x, b.x, t), FloatLerp(a.y, b.y, t),
            FloatLerp(a.sx, b.sx, t), FloatLerp(a.sy, b.sy, t),
            FloatLerp(a.skew, b.skew, t), FloatLerp(a.alpha, b.alpha, t)};
    }
};

struct Action
{
    ReanimationType type;
    ReanimAction frames{};
    float rate = 12;
    ReanimLoopType loop = REANIM_LOOP;
    bool hideTongue = false;
};

struct Role
{
    int first, end;
    Action action;
    Motion motion;
};

struct Entry
{
    Layer layer;
    std::uint8_t before;
    Role lead;
    std::span<const Role> chorus{};
    std::uint8_t passes = 1;
    std::uint8_t localFrames = 0; // Timed group with no animated parent.

};

struct Backdrop
{
    int layer, first, end;
    Image* const* image;
    Motion motion;
};

#include "CreditsPaths.inl"
#include "CreditsChoreography.inl"

constexpr bool ValidScript(std::span<const Entry> script)
{
    const auto valid = [](const auto& cue) {
        return cue.first >= 0 && cue.end > cue.first &&
            (cue.motion.pan.empty() || cue.motion.pan.size() == size_t(cue.end - cue.first));
    };
    for (const auto& entry : script)
    {
        if (!valid(entry.lead) || !entry.passes || entry.localFrames == 1) return false;
        if (entry.lead.action.type == REANIM_NONE && entry.chorus.empty()) return false;
        for (const auto& part : entry.chorus)
            if (!valid(part)) return false;
    }
    return true;
}
static_assert(ValidScript(Opening) && ValidScript(Moonlight) && ValidScript(Finale));

std::span<const Entry> Script(ReanimationType movie)
{
    switch (movie)
    {
    case REANIM_CREDITS_MAIN: return Opening;
    case REANIM_CREDITS_MAIN2: return Moonlight;
    case REANIM_CREDITS_MAIN3: return Finale;
    default: return {};
    }
}

// An outgoing key stops contributing as soon as interpolation into the
// hidden key starts. The exact last whole frame is still visible.
bool Visible(int first, int end, const ReanimatorFrameTime& time)
{
    return first <= time.mAnimFrameBeforeInt && time.mAnimFrameBeforeInt < end &&
        (time.mAnimFrameAfterInt < end || time.mFraction == 0);
}

SexyTransform2D Placement(const Position& p)
{
    SexyTransform2D local;
    Reanimation::MatrixFromTransform({p.x, p.y, p.skew, 0, p.sx, p.sy}, local);
    return local;
}

int Opacity(float alpha, int parent)
{
    return ClampInt(FloatRoundToInt(alpha * parent), 0, 255);
}

Reanimation& Advance(ReanimationID& id, const Action& action, std::int64_t now,
    std::uint64_t delta, int alpha)
{
    const bool start = id == REANIMATIONID_NULL;
    if (start)
    {
        id = Effects::NewReanimation(0, 0, BoardDrawPlacement::BeforeBackdrop(), action.type, now);

    }
    auto& clip = *Effects::ReanimationGet(id);
    if (start)
    {
        clip.ChangeLoopType(action.loop);
        clip.ApplyRate(action.rate);
        if (action.hideTongue) clip.ApplyLook(ReanimLook::NoTongue);
    }
    clip.PrepareTimeAt(now);
    if (action.frames.Valid())
    {
        if (!clip.IsAnimPlaying(action.frames))
        {
            clip.StartBlend(200ms);
            clip.SetFramesForLayer(action.frames);
        }
        clip.ApplyRate(action.rate);
        clip.ChangeLoopType(action.loop);
    }
    clip.mColorOverride.mAlpha = alpha;
    clip.UpdateAt(now, delta, /*propagateColor=*/true);
    return clip;
}

void DrawMap(Graphics& g, const Map& map, int parentAlpha)
{
    if (!map.image) return;
    const int alpha = Opacity(map.alpha, parentAlpha);
    if (!alpha) return;
    SexyTransform2D matrix = Placement({map.x, map.y});
    SexyMatrix3Translation(matrix, g.mTransX - 0.5f, g.mTransY - 0.5f);
    const TextureRegion source{0, 0, 1, 1, 1400, 600};
    TodBltMatrix(&g, {map.image->mTexture, 0}, matrix, g.mClipRect, Color(255, 255, 255, alpha),
        g.mDrawMode, source, false);
}
}

Scenery SampleScenery(Reanimation& movie)
{
    std::span<const Backdrop> maps;
    switch (movie.mReanimationType)
    {
    case REANIM_CREDITS_MAIN: maps = OpeningMaps; break;
    case REANIM_CREDITS_MAIN2: maps = MoonlightMaps; break;
    case REANIM_CREDITS_MAIN3: maps = FinaleMaps; break;
    default: return {};
    }
    ReanimatorFrameTime frame;
    movie.GetFrameTime(&frame);
    Scenery result;
    for (const auto& cue : maps)
    {
        if (!Visible(cue.first, cue.end, frame)) continue;
        const auto p = cue.motion.Sample(cue.first, frame);
        auto& map = cue.layer ? result.front : result.back;
        map = {*cue.image, p.x, p.y, p.alpha};
    }
    return result;
}

void Scenery::Draw(Graphics& g, int alpha) const
{
    DrawMap(g, back, alpha);
    DrawMap(g, front, alpha);
}

struct Cast::Actor
{
    struct Chorus
    {
        std::int64_t birth;
        SexyTransform2D previous;
        std::vector<ReanimationID> members;

        Chorus(std::int64_t now, size_t count) : birth(now), members(count, REANIMATIONID_NULL)
        {
            previous.LoadIdentity();
        }
        ~Chorus()
        {
            for (auto& id : members) Effects::ReleaseOwnedReanimation(id);
        }
    };

    ReanimationID body = REANIMATIONID_NULL;
    std::unique_ptr<Chorus> chorus;

    void Release()
    {
        chorus.reset();
        Effects::ReleaseOwnedReanimation(body);
    }

    void Update(const Entry& entry, const ReanimatorFrameTime& frame, std::int64_t now, std::uint64_t delta)
    {
        const auto& lead = entry.lead;
        if (!Visible(lead.first, lead.end, frame))
        {
            if (body != REANIMATIONID_NULL || chorus) Release();
            return;
        }
        const Position p = lead.motion.Sample(lead.first, frame);
        const auto placement = Placement(p);
        const int alpha = Opacity(p.alpha, 255);
        ReanimatorFrameTime local{};
        if (lead.action.type != REANIM_NONE)
        {
            auto& clip = Advance(body, lead.action, now, delta, alpha);
            clip.mOverlayMatrix = placement;
            if (entry.chorus.empty()) return;
            clip.GetFrameTime(&local);
        }

        if (!chorus) chorus = std::make_unique<Chorus>(now, entry.chorus.size());
        if (entry.localFrames)
        {
            const int last = entry.localFrames - 1;
            const auto period = ReanimClock::PeriodFromRate(entry.localFrames, lead.action.rate) / last;
            const auto elapsed = now - chorus->birth;
            local.mAnimFrameBeforeInt = std::min(last, int(elapsed / period));
            local.mAnimFrameAfterInt = std::min(last, local.mAnimFrameBeforeInt + 1);
            local.mFraction = float(double(elapsed % period) / period);
        }
        // Nested performers sampled the previous placement before their
        // parent moved. Preserve that single update of lag during a pan.
        for (size_t j = 0; j < entry.chorus.size(); ++j)
        {
            const auto& role = entry.chorus[j];
            auto& id = chorus->members[j];
            if (!Visible(role.first, role.end, local))
            {
                Effects::ReleaseOwnedReanimation(id);
                continue;
            }
            const auto position = role.motion.Sample(role.first, local);
            auto& child = Advance(id, role.action, now, delta, Opacity(position.alpha, alpha));
            child.mOverlayMatrix = chorus->previous * Placement(position);
        }
        chorus->previous = placement;
    }

    void Draw(Graphics& g) const
    {
        if (chorus)
            for (const auto id : chorus->members)
                if (id != REANIMATIONID_NULL) Effects::ReanimationGet(id)->Draw(&g);
        if (body != REANIMATIONID_NULL) Effects::ReanimationGet(body)->Draw(&g);
    }
};

Cast::Cast() = default;
Cast::~Cast() { Clear(); }

void Cast::Clear()
{
    for (auto& actor : mActors) actor.Release();
    mActors.clear();
}

Reanimation* Cast::Find(ReanimationType type) const
{
    for (const auto& actor : mActors)
    {
        if (actor.body != REANIMATIONID_NULL)
        {
            auto* body = Effects::ReanimationGet(actor.body);
            if (body->mReanimationType == type) return body;
        }
        if (!actor.chorus) continue;
        for (const auto id : actor.chorus->members)
        {
            if (id == REANIMATIONID_NULL) continue;
            auto* body = Effects::ReanimationGet(id);
            if (body->mReanimationType == type) return body;
        }
    }
    return nullptr;
}

bool Cast::Update(Reanimation& movie, std::int64_t now, std::uint64_t delta)
{
    if (movie.UpdateAt(now, delta))
    {
        Clear();
        return true;
    }
    const auto script = Script(movie.mReanimationType);
    if (mActors.empty()) mActors.resize(script.size());
    ReanimatorFrameTime frame;
    movie.GetFrameTime(&frame);
    for (size_t i = 0; i < script.size(); ++i)
        mActors[i].Update(script[i], frame, now, delta);
    return false;
}

void Cast::Draw(Graphics& g, Reanimation& movie, Layer layer, std::span<const ReanimRange> pictures) const
{
    const auto script = Script(movie.mReanimationType);
    const auto range = pictures.empty() ? ReanimRange{} : pictures.front();
    auto begin = range.begin;
    const auto drawTo = [&](std::uint8_t end) {
        if (begin >= end) return;
        const ReanimRange part[] = {{begin, end}};
        movie.DrawRanges(&g, part);
        begin = end;
    };
    for (size_t i = 0; i < mActors.size(); ++i)
    {
        const auto& entry = script[i];
        const auto& actor = mActors[i];
        if (entry.layer != layer || (actor.body == REANIMATIONID_NULL && !actor.chorus)) continue;
        if (!pictures.empty()) drawTo(entry.before);
        for (int pass = 0; pass < entry.passes; ++pass)
            actor.Draw(g);
    }
    drawTo(range.end);
}
}
