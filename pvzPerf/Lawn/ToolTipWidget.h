#pragma once
#include "misc/SimulationTime.h"
#include "misc/Rect.h"
#include <vector>

#include "SexyAppFramework/Common.h"
namespace Sexy
{
    class Graphics;
}

class ToolTipWidget
{
public:
    SexyString			mTitle;                 //+0x0
    SexyString			mLabel;                 //+0x1C
    SexyString			mWarningText;           //+0x28
    int                 mX;                     //+0x54
    int                 mY;                     //+0x58
    int                 mWidth;                 //+0x5C
    int                 mHeight;                //+0x60
    bool                mVisible;               //+0x64
    bool                mCenter;                //+0x65
    bool                mWarningDark = false;
    int                 mMinLeft;               //+0x68
    int                 mMaxBottom;             //+0x6C
    int                 mGetsLinesWidth;        //+0x70
    Sexy::Deadline      mWarningFlash{};
    // C++23 第一批·条目7：CalculateSize 算好缓存、Draw 直接复用的行数组（非 1073 布局）
    std::vector<SexyString> mLines;

public:
    ToolTipWidget();

    void                Draw(Sexy::Graphics* g);
    // Explicit bounds share the caller's graphics coordinate frame.
    void                Draw(Sexy::Graphics* g, const Sexy::Rect& theLocalBounds);
    void                SetLabel(const SexyString& theLabel);
    void                SetTitle(const SexyString& theTitle);
    void                SetWarningText(const SexyString& theWarningText);
    void                CalculateSize();
    void                GetLines(std::vector<SexyString>& theLines);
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
    void                DrawAt(Sexy::Graphics* g, int x, int y);
};
