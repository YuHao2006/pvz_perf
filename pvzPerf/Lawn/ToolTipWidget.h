#pragma once

#include "misc/SimulationTime.h"
#include "misc/Rect.h"
#include "SexyAppFramework/Common.h"
#include <array>
#include <cstdint>
#include <memory>
#include <string_view>

namespace Sexy
{
    class Graphics;
}

class ToolTipWidget
{
public:
    int mX = 0;
    int mY = 0;
    int mWidth = 0;
    int mHeight = 0;
    int mMinLeft = 0;
    int mMaxBottom;
    bool mVisible = false;
    bool mCenter = false;
    bool mWarningDark = false;

    ToolTipWidget();

    void Draw(Sexy::Graphics* g);
    // Explicit bounds share the caller's graphics coordinate frame.
    void Draw(Sexy::Graphics* g, const Sexy::Rect& theLocalBounds);
    void Show(std::string_view label, std::string_view title = {}, std::string_view warning = {});
    void Hide();
    void FlashWarning(std::int64_t now)
    {
        mWarningFlash.Arm(now, 70);
        mWarningDark = false;
    }
    void UpdateWarning(std::int64_t nowNs)
    {
        if (!mWarningFlash.mEndNs) return;
        const auto remaining = mWarningFlash.Remaining(nowNs);
        const auto before = mWarningFlash.Remaining(nowNs - static_cast<std::int64_t>(Sexy::gUpdateIntervalNs));
        constexpr auto period = Sexy::TicksToNs(20);
        const bool crossed = before > 0 && (before - 1) / period != (remaining - 1) / period;
        mWarningDark = remaining > 0 && (crossed || remaining % period < period / 2);
        if (!remaining) mWarningFlash.mEndNs = 0;
    }

private:
    template<class Index>
    struct Line
    {
        Index mStart;
        Index mLength;
        int mOffsetX;
    };

    using ShortLine = Line<std::uint16_t>;
    using WideLine = Line<std::size_t>;
    static_assert(sizeof(ShortLine) == 8);

    std::uint32_t mLineCount = 0;
    Sexy::Deadline mWarningFlash{};
    SexyString mText;
    // Rows 0 and 1 always describe the title and warning, even when empty.
    std::array<ShortLine, 8> mLines{};
    std::unique_ptr<WideLine[]> mLongLines;

    void DrawAt(Sexy::Graphics* g, int x, int y);
};
