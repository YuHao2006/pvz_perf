#include "Resources.h"
#include "ToolTipWidget.h"
#include "ToolTipLayout.h"
#include "GameConstants.h"
#include "graphics/Font.h"
#include "graphics/Graphics.h"
#include <algorithm>
#include <limits>

using namespace Sexy;

ToolTipWidget::ToolTipWidget() : mMaxBottom(BOARD_HEIGHT)
{
}

// 1051: 0x51A530; 1073: 0x524C20. Break only after a complete word.
// Keep a trailing space when the last word still fits, as in 1073.
static void WrapLabel(std::string_view label, int wrapWidth, auto&& emit)
{
	std::size_t start = 0;
	std::size_t end = 0;
	int width = 0;
	while (start < label.size())
	{
		while (end < label.size() && label[end] != ' ' && label[end] != '\n')
			width += FONT_PICO129->CharWidth(label[end++]);

		if (end < label.size() && width < wrapWidth && label[end] != '\n')
		{
			width += FONT_PICO129->CharWidth(label[end++]);
			continue;
		}

		emit(start, end - start);
		if (end < label.size() && label[end] == '\n')
			++end;
		while (end < label.size() && label[end] == ' ')
			++end;
		start = end;
		width = 0;
	}
}

void ToolTipWidget::Show(std::string_view label, std::string_view title, std::string_view warning)
{
	const auto labelStart = title.size() + warning.size();
	const auto total = labelStart + label.size();
	if (mVisible && mText.size() == total &&
		(mLongLines ? mLongLines[0].mLength : mLines[0].mLength) == title.size() &&
		(mLongLines ? mLongLines[1].mLength : mLines[1].mLength) == warning.size())
	{
		const std::string_view text = mText;
		if (text.substr(0, title.size()) == title && text.substr(title.size(), warning.size()) == warning &&
			text.substr(labelStart) == label)
			return;
	}

	mText.reserve(total);
	mText.assign(title).append(warning).append(label);
	const int titleWidth = FONT_TINYBOLD->StringWidth(title);
	const int warningWidth = FONT_PICO129->StringWidth(warning);
	int widest = std::max(titleWidth, warningWidth);
	const int wrapWidth = std::max(widest - 30, 100);

	// A long translation can outgrow either the inline rows or their byte offsets.
	// Count any overflow on the first pass so the fallback needs one allocation.
	const bool fitsOffsets = total <= std::numeric_limits<std::uint16_t>::max();
	mLineCount = 2;
	WrapLabel(label, wrapWidth, [&](std::size_t start, std::size_t length)
	{
		if (fitsOffsets && mLineCount < mLines.size())
			mLines[mLineCount] = {std::uint16_t(labelStart + start), std::uint16_t(length), 0};
		++mLineCount;
	});

	// 1073 reserves a title-height row for a warning, but draws it in PICO129.
	mHeight = 4 + (!title.empty() + !warning.empty()) * (FONT_TINYBOLD->mAscent + 2)
		+ int(mLineCount - 2) * (FONT_PICO129->mAscent + 2);

	auto center = [&](auto* lines)
	{
		const std::string_view text = mText;
		for (std::size_t i = 2; i < mLineCount; ++i)
		{
			auto& line = lines[i];
			line.mOffsetX = FONT_PICO129->StringWidth(text.substr(line.mStart, line.mLength));
			widest = std::max(widest, line.mOffsetX);
		}
		mWidth = widest + 10;
		for (std::size_t i = 0; i < mLineCount; ++i)
			lines[i].mOffsetX = (mWidth - lines[i].mOffsetX) / 2;
	};

	if (fitsOffsets && mLineCount <= mLines.size())
	{
		mLongLines.reset();
		mLines[0] = {0, std::uint16_t(title.size()), titleWidth};
		mLines[1] = {std::uint16_t(title.size()), std::uint16_t(warning.size()), warningWidth};
		center(mLines.data());
	}
	else
	{
		mLongLines = std::make_unique_for_overwrite<WideLine[]>(mLineCount);
		mLongLines[0] = {0, title.size(), titleWidth};
		mLongLines[1] = {title.size(), warning.size(), warningWidth};
		std::size_t i = 2;
		WrapLabel(label, wrapWidth, [&](std::size_t start, std::size_t length)
		{
			mLongLines[i++] = {labelStart + start, length, 0};
		});
		center(mLongLines.get());
	}
	mVisible = true;
}

void ToolTipWidget::Hide()
{
	if (!mVisible)
		return;

	mVisible = false;
	mText.clear();
	mLineCount = 0;
	mLongLines.reset();
	mWidth = 0;
	mHeight = 0;
}

//0x51AA50
void ToolTipWidget::Draw(Graphics* g)
{
	if (!mVisible)
		return;
	const int x = ToolTipLayout::LegacyX(mX, mWidth, mCenter, mMinLeft, BOARD_WIDTH, g->mTransX);
	const int y = ToolTipLayout::LegacyY(mY, mHeight, mMaxBottom, g->mTransY);
	DrawAt(g, x, y);
}

void ToolTipWidget::Draw(Graphics* g, const Rect& theLocalBounds)
{
	if (!mVisible)
		return;

	const int x = ToolTipLayout::Position(mX, mWidth, mCenter,
		theLocalBounds.mX, theLocalBounds.mX + theLocalBounds.mWidth);
	const int y = ToolTipLayout::Position(mY, mHeight, false,
		theLocalBounds.mY, theLocalBounds.mY + theLocalBounds.mHeight);
	DrawAt(g, x, y);
}

void ToolTipWidget::DrawAt(Graphics* g, int aPosX, int aPosY)
{
	g->mColor = Color(255, 255, 200, 255);
	g->FillRect(aPosX, aPosY, mWidth, mHeight);
	g->mColor = Color::Black;
	g->DrawRect(aPosX, aPosY, mWidth - 1, mHeight - 1);
	aPosY++;

	const std::string_view text = mText;
	auto draw = [&](const auto* lines)
	{
		auto drawLine = [&](const auto& line)
		{
			g->DrawString(text.substr(line.mStart, line.mLength), aPosX + line.mOffsetX, aPosY + g->mFont->mAscent);
			aPosY += g->mFont->mAscent + 2;
		};
		if (lines[0].mLength)
		{
			g->mFont = FONT_TINYBOLD;
			drawLine(lines[0]);
		}
		g->mFont = FONT_PICO129;
		if (lines[1].mLength)
		{
			g->mColor = mWarningDark ? Color::Black : Color(255, 0, 0);
			drawLine(lines[1]);
			g->mColor = Color::Black;
		}
		for (std::size_t i = 2; i < mLineCount; ++i)
			drawLine(lines[i]);
	};

	if (mLongLines)
		draw(mLongLines.get());
	else
		draw(mLines.data());
}
