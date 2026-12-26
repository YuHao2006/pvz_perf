#include "CreditsPlayback.h"
#include "Sexy.TodLib/UpdateAttachment.inl"
#include <chrono>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <cfloat>

using namespace std::chrono_literals;

namespace CreditsPlayback
{
struct Cue
{
    int first, end;
    ReanimationType type = REANIM_NONE;
    ReanimAction action{};
    float rate = 12;
    ReanimLoopType loop = REANIM_LOOP;
    int walkStart = 0;
    int walkEnd = 0;
};

// Match the walking cycle to the length of this authored stretch of the path.
static void SyncWalk(Reanimation& movie, int track, Reanimation& child, const Cue& cue, const ReanimatorRootMotion& motion)
{
    const auto& timeline = movie.Definition()->mTracks;
    const int first = std::max<int>(cue.walkStart, movie.mFrameStart);
    const int end = std::min<int>(cue.walkEnd, movie.mFrameStart + movie.mFrameCount);
    if (first < 0 || end <= first || end > timeline.frameCount || !movie.mAnimRate)
    {
        child.ApplyRate(0);
        return;
    }
    const double seconds = (end - 1 - first) / double(movie.mAnimRate);
    const double distance = double(timeline.Frame(first)[track].mTransX) - timeline.Frame(end - 1)[track].mTransX;
    const auto* root = motion.x;
    const double start = root[child.mFrameStart];
    const double stride = root[child.mFrameStart + child.mFrameCount - 1] - start;
    if (FloatApproxEqual(seconds, 0.0f) || stride < FLT_EPSILON || distance < FLT_EPSILON)
    {
        child.ApplyRate(0);
        return;
    }
    if (auto* effect = FirstReanim(movie.ReadTrack(track).mAttachments.reanim))
    {
        ReanimatorFrameTime frame;
        child.GetFrameTime(&frame);
        const double actual = FloatLerp(root[frame.mAnimFrameBeforeInt],
            root[frame.mAnimFrameAfterInt], frame.mFraction) - start;
        const double expected = stride * double(child.SamplePlayback().phaseNs) / double(child.mPeriodNs);
        effect->mOffset.m02 = static_cast<float>(expected - actual);
    }
    child.ApplyRate(static_cast<float>((distance / stride) * child.mFrameCount / seconds));
}

static void PlayTrack(Reanimation& movie, int track, ReanimatorFrameTime& frame,
    std::span<const Cue> cues)
{
    auto* instance = movie.FindTrack(track);
    ReanimatorTransform pose;
    movie.GetTransformAtTime(track, &pose, &frame);
    // A disappearing interpolated key can cut the child before the next whole frame.
    if (pose.mFrame == -1)
    {
        if (instance) AttachmentDie(instance->mAttachments);
        return;
    }
    for (const auto& cue : cues)
    {
        if (frame.mAnimFrameBeforeInt < cue.first || frame.mAnimFrameBeforeInt >= cue.end)
            continue;
        if (cue.type == REANIM_NONE)
        {
            if (instance) AttachmentDie(instance->mAttachments);
            return;
        }
        const auto now = movie.mStartTimeNs + movie.mFrameAgeNs;
        auto* child = instance ? FindReanimAttachment(instance->mAttachments.reanim) : nullptr;
        if (!child || child->mReanimationType != cue.type)
        {
            if (instance) AttachmentDie(instance->mAttachments);
            const auto childID = movie.mReanimationHolder->TryAllocAttached(0, 0,
                BoardDrawPlacement::BeforeBackdrop(), cue.type, now);
            child = movie.mReanimationHolder->Find(childID);
            if (!child) return;
            child->ChangeLoopType(cue.loop);
            child->ApplyRate(cue.rate);
            if (!movie.AttachReanimToTrackIndex(track, child, 0, 0))
                return;
            instance = movie.FindTrack(track);
            movie.mFrameBasePose = NO_BASE_POSE;
        }
        child->PrepareTimeAt(now);
        if (cue.action.Valid())
        {
            if (!child->IsAnimPlaying(cue.action))
            {
                child->StartBlend(200ms);
                child->SetFramesForLayer(cue.action);
            }
            const auto* motion = cue.walkEnd && child->mAnimRate == 12.0f ? child->RootTrack() : nullptr;
            if (motion)
                SyncWalk(movie, track, *child, cue, *motion);
            else
                child->ApplyRate(cue.rate);
            child->ChangeLoopType(cue.loop);
        }
        Color color = ColorsMultiply(movie.mColorOverride, instance->mTrackColor);
        color.mAlpha = ClampInt(FloatRoundToInt(pose.mAlpha * color.mAlpha), 0, 255);
        AttachmentPropogateColor(instance->mAttachments, color, movie.mEnableExtraAdditiveDraw,
            movie.mExtraAdditiveColor, movie.mEnableExtraOverlayDraw, movie.mExtraOverlayColor);
        return;
    }
    // A gap inherits the previous child.
}

bool Update(Reanimation& movie, std::int64_t nowNs, std::uint64_t deltaNs)
{
    if (!movie.mFrameCount) return false;
    const bool finished = movie.AdvanceAt(nowNs, deltaNs);
    const bool hadEffects = movie.mHasActiveTrackEffects;
    bool hasEffects = false;
    unsigned pos = 0;
    ReanimatorFrameTime frame;
    bool sampled = false;
    auto visit = [&](int track, std::span<const Cue> cues)
    {
        auto* state = movie.FindTrack(track);
        const bool busy = state && movie.UpdateTrackEffects(*state);
        if (!cues.empty())
        {
            if (!sampled)
            {
                movie.GetFrameTime(&frame);
                sampled = true;
            }
            PlayTrack(movie, track, frame, cues);
            state = movie.FindTrack(track);
        }
        if (state && state->mAttachments)
        {
            auto& id = state->mAttachments;
            SexyTransform2D overlay;
            movie.GetAttachmentOverlayMatrix(track, overlay);
            UpdateAttachmentEffects(id, nowNs, deltaNs, [](Reanimation& child, auto now, auto delta) {
                return Update(child, now, delta);
            });
            AttachmentSetMatrix(id, overlay);
        }
        if (busy || (state && state->mAttachments))
            hasEffects = true;
        else if (state)
            movie.ReleaseDefaultTrack(track);

        // A cue may have inserted or removed its own entry.
        if (pos < movie.mTrackCount && movie.StoredTracks()[pos].index == track)
            ++pos;
    };

    // Merge explicit cues with the sparse entries in physical track order.
    auto advanceTo = [&](int limit)
    {
        while (hadEffects && pos < movie.mTrackCount)
        {
            const int track = movie.StoredTracks()[pos].index;
            if (track >= limit)
                break;
            visit(track, {});
        }
    };
    auto play = [&](int track, std::span<const Cue> cues)
    {
        advanceTo(track);
        visit(track, cues);
    };
#include "CreditsChoreography.inl"
    advanceTo(kReanimTrackCapacity);
    movie.mHasActiveTrackEffects = hasEffects;
    return finished;
}
}
