#include "ReanimClock.h"
#include <array>
#include <chrono>
#include <string_view>
#include <limits>
#include "Sexy.TodLib/generated/EntityStrings.h"
#include "Board.h"
#include "Challenge.h"
#include "SeedPacket.h"
#include "LawnApp.h"
#include "Resources.h"
#include "MessageWidget.h"
#include "Sexy.TodLib/EffectSystem.h"
#include "graphics/Font.h"
#include "Sexy.TodLib/TodCommon.h"
#include "Sexy.TodLib/Reanimator.h"
#include "Sexy.TodLib/TodStringFile.h"
#include <cstdlib>
#include <cstring>

using namespace std::chrono_literals;

namespace
{
void CopyMessageLabel(SexyChar (&theDestination)[MAX_MESSAGE_LENGTH], const SexyString& theLabel)
{
	size_t aLineCount = 1;
	for (SexyChar aChar : theLabel)
	{
		if (aChar == ('\n'))
			++aLineCount;
	}

	if (theLabel.size() >= MAX_MESSAGE_LENGTH || aLineCount > MAX_REANIM_LINES)
	{
		TodAssertFailed(
			"message label fits its fixed storage",
			__FILE__,
			__LINE__,
			"translated message has %zu bytes and %zu lines (limits: %d bytes, %d lines)",
			theLabel.size(),
			aLineCount,
			MAX_MESSAGE_LENGTH - 1,
			MAX_REANIM_LINES);
		std::abort();
	}

	// DAT64 stores the whole buffer, including the tail of a shorter replacement.
	std::memcpy(theDestination, theLabel.data(), theLabel.size());
	std::fill(theDestination + theLabel.size(), std::end(theDestination), SexyChar{});
}
}

namespace
{
// A loaded message can bypass SetLabel. Key the shared drawing cache by
// content and font so none of the derived glyph positions enter the save.
struct MessageLayout
{
	SexyString text;
	_Font* waveFont = nullptr;
	std::array<float, MAX_MESSAGE_LENGTH> x{};

	void Prepare(const SexyChar* label, _Font* font)
	{
		if (waveFont == font && text == label)
			return;
		text = label;
		waveFont = font;
		if (!font)
			return;

		const std::string_view lines(text);
		for (size_t start = 0; start < lines.size();)
		{
			const auto end = std::min(lines.find('\n', start), lines.size());
			float cursor = -0.5f * font->StringWidth(lines.substr(start, end - start));
			for (size_t i = start; i < end; ++i)
			{
				x[i] = cursor;
				cursor += font->CharWidth(lines[i]);
			}
			start = end + 1;
		}
	}
};

MessageLayout gMessageLayout;
}

//(0x4081F1)
MessageWidget::MessageWidget(LawnApp* theApp) : mLabel{}, mLabelNext{}
{
	mApp = theApp;
	mEndTimeNs = 0;
	mDisplayDurationNs = 0;
	mMessageStyle = MessageStyle::MESSAGE_STYLE_OFF;
	mMessageStyleNext = MessageStyle::MESSAGE_STYLE_OFF;
	mSlideDurationNs = 1'000'000'000LL;
	mReanimType = ReanimationType::REANIM_NONE;
	mTextReanimID = REANIMATIONID_NULL;
}

//0x458FC0
void MessageWidget::ClearReanim()
{
	if (mTextReanimID != REANIMATIONID_NULL)
	{
		Effects::RemoveReanimation(mTextReanimID);
		mTextReanimID = REANIMATIONID_NULL;
	}
	mReanimType = REANIM_NONE;
}

void MessageWidget::ClearLabel()
{
	if (mReanimType != ReanimationType::REANIM_NONE)
	{
		mEndTimeNs = std::min(mEndTimeNs, ReanimClock::Add(static_cast<std::int64_t>(mApp->mBoard->mLevelTimeNs), mSlideDurationNs + 1'010'000'000));
	}
	else
	{
		mEndTimeNs = 0;
	}
}


//0x459010
// GOTY @Patoke: inlined 0x459715
void MessageWidget::SetLabel(const SexyString& theNewLabel, MessageStyle theMessageStyle)
{

	static constexpr auto MsgDurationMessageStyleHintLong = [](MessageWidget& w, int theMessageStyle)
	{
	w.mDisplayDurationNs = 15'000'000'000LL;
	};

	static constexpr auto MsgDurationMessageStyleHintFast = [](MessageWidget& w, int theMessageStyle)
	{
	w.mDisplayDurationNs = 5'000'000'000LL;
	};

	static constexpr auto MsgDurationMessageStyleHintStay = [](MessageWidget& w, int theMessageStyle)
	{
	w.mDisplayDurationNs = 100'000'000'000LL;
	};

	static constexpr auto MsgDurationDefault = [](MessageWidget& w, int theMessageStyle)
	{
	TOD_ASSERT(false);
	};

	if (mReanimType != ReanimationType::REANIM_NONE && mEndTimeNs != 0)
	{
		mMessageStyleNext = theMessageStyle;
		CopyMessageLabel(mLabelNext, theNewLabel);
		ClearLabel();
	}
	else
	{
		ClearReanim();
		CopyMessageLabel(mLabel, theNewLabel);
		mMessageStyle = theMessageStyle;

		switch (theMessageStyle)
		{
		case MessageStyle::MESSAGE_STYLE_TUTORIAL_LEVEL1:
		case MessageStyle::MESSAGE_STYLE_TUTORIAL_LEVEL2:
		case MessageStyle::MESSAGE_STYLE_TUTORIAL_LATER:
		case MessageStyle::MESSAGE_STYLE_HINT_FAST:
		case MessageStyle::MESSAGE_STYLE_HINT_TALL_FAST:
		case MessageStyle::MESSAGE_STYLE_BIG_MIDDLE_FAST:
		    MsgDurationMessageStyleHintFast(*this, (int)theMessageStyle);
		    break;
		case MessageStyle::MESSAGE_STYLE_TUTORIAL_LEVEL1_STAY:
		case MessageStyle::MESSAGE_STYLE_TUTORIAL_LATER_STAY:
		case MessageStyle::MESSAGE_STYLE_HINT_STAY:
		    MsgDurationMessageStyleHintStay(*this, (int)theMessageStyle);
		    break;
		case MessageStyle::MESSAGE_STYLE_HINT_LONG:
		case MessageStyle::MESSAGE_STYLE_HINT_TALL_LONG:
		case MessageStyle::MESSAGE_STYLE_BIG_MIDDLE:
		case MessageStyle::MESSAGE_STYLE_ZEN_GARDEN_LONG:
		    MsgDurationMessageStyleHintLong(*this, (int)theMessageStyle);
		    break;
		case MessageStyle::MESSAGE_STYLE_HINT_TALL_UNLOCKMESSAGE:
		    this->mDisplayDurationNs = 5'000'000'000LL;
		    break;
		case MessageStyle::MESSAGE_STYLE_HOUSE_NAME:
		    this->mDisplayDurationNs = 2'500'000'000LL;
		    break;
		case MessageStyle::MESSAGE_STYLE_HUGE_WAVE: {
		    this->mDisplayDurationNs = 7'500'000'000LL;
		    StartWaveAnimation();
		    break;
		}
		case MessageStyle::MESSAGE_STYLE_SLOT_MACHINE:
		    this->mDisplayDurationNs = 7'500'000'000LL;
		    break;
		case MessageStyle::MESSAGE_STYLE_ACHIEVEMENT:
		    // @Patoke: implemented
		    this->mDisplayDurationNs = 2'500'000'000LL;
		    break;
		default:
		    MsgDurationDefault(*this, (int)theMessageStyle);
		    break;
		}

		mEndTimeNs = mDisplayDurationNs >= 100'000'000'000LL ? INT64_MAX : ReanimClock::Add(
			mMessageStyle == MessageStyle::MESSAGE_STYLE_HOUSE_NAME
				? mApp->mEffectSystem->mReanimationHolder->mVisualTimeNs
				: static_cast<std::int64_t>(mApp->mBoard->mLevelTimeNs), mDisplayDurationNs);
	}
}

//0x4591E0
void MessageWidget::StartWaveAnimation()
{
	const auto length = sexystrlen(mLabel);
	if (!length)
		return;

	mSlideDurationNs = 1'000'000'000LL + std::int64_t(length) * 10'000'000LL;
	const auto id = Effects::NewReanimation(0, 0, BoardDrawPlacement::BeforeBackdrop(),
		REANIM_TEXT_FADE_ON, static_cast<std::int64_t>(mApp->mBoard->mLevelTimeNs));
	if (id == REANIMATIONID_INVALID)
		return; // Draw the whole message as plain text when the pool is full.

	mTextReanimID = id;
	mReanimType = REANIM_TEXT_FADE_ON;
	Effects::ReanimationGet(id)->PlayReanim(ReanimActions::TextFadeOn::anim_enter, REANIM_PLAY_ONCE_AND_HOLD, 0ms, 60.0f);
}

//0x4594B0
void MessageWidget::Update(std::int64_t nowNs)
{
	if (!mApp->mBoard || mApp->mBoard->mPaused || !mEndTimeNs || mEndTimeNs == INT64_MAX)
		return;

	if (nowNs >= mEndTimeNs)
	{
		mEndTimeNs = 0;
		mMessageStyle = MESSAGE_STYLE_OFF;
		ClearReanim();
		if (mMessageStyleNext != MESSAGE_STYLE_OFF)
		{
			SetLabel(mLabelNext, mMessageStyleNext);
			mMessageStyleNext = MESSAGE_STYLE_OFF;
		}
		return;
	}

	if (mTextReanimID == REANIMATIONID_NULL)
		return;
	auto* animation = Effects::ReanimationTryToGet(mTextReanimID);
	if (!animation)
	{
		ClearReanim();
		return;
	}

	const auto remainingNs = mEndTimeNs - nowNs;
	if (remainingNs <= mSlideDurationNs)
	{
		// Retail reaches full speed one tick after the transition. Use the
		// first letter's 5 ms ramp for every glyph at finer update intervals.
		const auto elapsed = mSlideDurationNs - remainingNs;
		if (!animation->IsAnimPlaying(ReanimActions::TextFadeOn::anim_leave))
			animation->PlayReanim(ReanimActions::TextFadeOn::anim_leave, REANIM_PLAY_ONCE_AND_HOLD, 0ms, 0.0f);
		animation->ApplyRate(TodAnimateCurveNs(0, 5'000'000, elapsed, 0.0f, 40.0f, Curves::Linear));
	}
	if (animation->UpdateAt(nowNs, Sexy::gUpdateIntervalNs))
		ClearReanim();
}

//0x459710
void MessageWidget::DrawReanimatedText(Graphics* g, _Font* font, const Color& color, float posY, std::int64_t remainingNs)
{
	auto* animation = Effects::ReanimationTryToGet(mTextReanimID);
	if (!animation)
		return;

	ReanimatorTransform pose;
	animation->GetCurrentTransform(ReanimTracks::TextFadeOn::locator_text, &pose);
	Color tint(color);
	tint.mAlpha = ClampInt(FloatRoundToInt(color.mAlpha * pose.mAlpha), 0, 255);
	if (!tint.mAlpha)
		return;

	const auto& bounds = mApp->mScreenBounds;
	const float centerOffset = g->mTransX - mApp->mBoard->mX + bounds.mX + bounds.mWidth * 0.5f - BOARD_WIDTH * 0.5f;
	float stretch = 0;
	if (mDisplayDurationNs - remainingNs < mSlideDurationNs)
		stretch = 1.0f - static_cast<float>(static_cast<double>(animation->SamplePlayback().phaseNs) / animation->mPeriodNs);

	SexyMatrix3 matrix;
	Reanimation::MatrixFromTransform(pose, matrix);
	float lineY = 0;
	matrix.m12 = pose.mTransY + (posY - BOARD_HEIGHT / 2);
	SexyString letter(1, ' ');
	for (size_t i = 0; i < gMessageLayout.text.size(); ++i)
	{
		if (mLabel[i] == '\n')
		{
			lineY += font->GetLineSpacing();
			matrix.m12 = pose.mTransY + (lineY + posY - BOARD_HEIGHT / 2);
			continue;
		}
		const float x = gMessageLayout.x[i];
		matrix.m02 = pose.mTransX + x + stretch * x + centerOffset;
		letter[0] = mLabel[i];
		TodDrawStringMatrix(g, font, matrix, letter, tint);
	}
}

//0x459990
// GOTY @Patoke: inlined 0x45CAEF
_Font* MessageWidget::GetFont()
{
	// 字体按 MessageStyle 槽位直查（行序 = 枚举序 0..18；FONT_* 为运行期
	// 装载全局，表存变量地址用时解引用）。OFF 行 nullptr = 断言拦截。
	static constexpr _Font* const* kStyleFonts[] = {
		nullptr,                          // MESSAGE_STYLE_OFF（不可达，断言）
		&Sexy::FONT_HOUSEOFTERROR28,      // MESSAGE_STYLE_TUTORIAL_LEVEL1
		&Sexy::FONT_HOUSEOFTERROR28,      // MESSAGE_STYLE_TUTORIAL_LEVEL1_STAY
		&Sexy::FONT_HOUSEOFTERROR28,      // MESSAGE_STYLE_TUTORIAL_LEVEL2
		&Sexy::FONT_HOUSEOFTERROR28,      // MESSAGE_STYLE_TUTORIAL_LATER
		&Sexy::FONT_HOUSEOFTERROR28,      // MESSAGE_STYLE_TUTORIAL_LATER_STAY
		&Sexy::FONT_HOUSEOFTERROR28,      // MESSAGE_STYLE_HINT_LONG
		&Sexy::FONT_HOUSEOFTERROR28,      // MESSAGE_STYLE_HINT_FAST
		&Sexy::FONT_HOUSEOFTERROR28,      // MESSAGE_STYLE_HINT_STAY
		&Sexy::FONT_HOUSEOFTERROR28,      // MESSAGE_STYLE_HINT_TALL_FAST
		&Sexy::FONT_HOUSEOFTERROR28,      // MESSAGE_STYLE_HINT_TALL_UNLOCKMESSAGE
		&Sexy::FONT_HOUSEOFTERROR28,      // MESSAGE_STYLE_HINT_TALL_LONG
		&Sexy::FONT_HOUSEOFTERROR28,      // MESSAGE_STYLE_BIG_MIDDLE
		&Sexy::FONT_HOUSEOFTERROR28,      // MESSAGE_STYLE_BIG_MIDDLE_FAST
		&Sexy::FONT_HOUSEOFTERROR28,      // MESSAGE_STYLE_HOUSE_NAME
		&Sexy::FONT_HOUSEOFTERROR28,      // MESSAGE_STYLE_HUGE_WAVE
		&Sexy::FONT_HOUSEOFTERROR16,      // MESSAGE_STYLE_SLOT_MACHINE
		&Sexy::FONT_HOUSEOFTERROR28,      // MESSAGE_STYLE_ZEN_GARDEN_LONG
		&Sexy::FONT_HOUSEOFTERROR28,      // MESSAGE_STYLE_ACHIEVEMENT
	};
	static_assert(sizeof(kStyleFonts) / sizeof(kStyleFonts[0]) == (int)MessageStyle::MESSAGE_STYLE_ACHIEVEMENT + 1,
		"字体槽位须与 MessageStyle 枚举同步");
	if (_Font* const* aFontPtr = kStyleFonts[mMessageStyle])
	{
		return *aFontPtr;
	}
	TOD_ASSERT(false);
	return Sexy::FONT_HOUSEOFTERROR16;
}

//0x4599E0
// GOTY @Patoke: 0x45D2B0
void MessageWidget::Draw(Graphics* g)
{
	const auto nowNs = mMessageStyle == MessageStyle::MESSAGE_STYLE_HOUSE_NAME
		? mApp->mEffectSystem->mReanimationHolder->mVisualTimeNs
		: static_cast<std::int64_t>(mApp->mBoard->mLevelTimeNs);
	const auto remainingNs = mEndTimeNs == INT64_MAX ? 100'000'000'000 :
		std::max<std::int64_t>(0, mEndTimeNs - nowNs);
	if (mEndTimeNs == 0 || remainingNs == 0)
		return;
	
	_Font* aFont = GetFont();
	_Font* aOutlineFont = nullptr;
	int aPosX = BOARD_WIDTH / 2;
	int aPosY = 596;
	int aTextOffsetY = 0;
	int aRectHeight = 0;
	int aMinAlpha = 255;
	Color aColor(250, 250, 0, 255);
	Color aOutlineColor(0, 0, 0, 255);
	bool aFadeOut = false;
	if (aFont == Sexy::FONT_CONTINUUMBOLD14)
	{
		aOutlineFont = Sexy::FONT_CONTINUUMBOLD14OUTLINE;
	}

	// 绘制参数按 MessageStyle 槽位直查（行序 = 枚举序 0..18）。Color 构造
	// 非 constexpr，颜色以 RGBA 整数列存表，用时构造。
	static constexpr struct
	{
		int mPosX, mPosY, mRectHeight, mTextOffsetY, mMinAlpha, mR, mG, mB, mA;
		bool mFadeOut;
	} kStyleDraw[] = {
		{ BOARD_WIDTH / 2, 596,   0,   0, 255, 250, 250,   0, 255, false },  // OFF（不可达）
		{ BOARD_WIDTH / 2, 400, 110,  -4, 192, 253, 245, 173, 255, false },  // TUTORIAL_LEVEL1
		{ BOARD_WIDTH / 2, 400, 110,  -4, 192, 253, 245, 173, 255, false },  // TUTORIAL_LEVEL1_STAY
		{ BOARD_WIDTH / 2, 476, 100,  -4, 192, 253, 245, 173, 255, false },  // TUTORIAL_LEVEL2
		{ BOARD_WIDTH / 2, 476, 100,  -4, 192, 253, 245, 173, 255, false },  // TUTORIAL_LATER
		{ BOARD_WIDTH / 2, 476, 100,  -4, 192, 253, 245, 173, 255, false },  // TUTORIAL_LATER_STAY
		{ BOARD_WIDTH / 2, 527,  55,  -4, 192, 253, 245, 173, 255, false },  // HINT_LONG
		{ BOARD_WIDTH / 2, 527,  55,  -4, 192, 253, 245, 173, 255, false },  // HINT_FAST
		{ BOARD_WIDTH / 2, 527,  55,  -4, 192, 253, 245, 173, 255, false },  // HINT_STAY
		{ BOARD_WIDTH / 2, 476, 100,  -4, 192, 253, 245, 173, 255, false },  // HINT_TALL_FAST
		{ BOARD_WIDTH / 2, 476, 100,  -4, 192, 253, 245, 173, 255, false },  // HINT_TALL_UNLOCKMESSAGE
		{ BOARD_WIDTH / 2, 476, 100,  -4, 192, 253, 245, 173, 255, false },  // HINT_TALL_LONG
		{ BOARD_WIDTH / 2, 300, 110,   0, 192, 253, 245, 173, 255, false },  // BIG_MIDDLE
		{ BOARD_WIDTH / 2, 300, 110,   0, 192, 253, 245, 173, 255, false },  // BIG_MIDDLE_FAST
		{ BOARD_WIDTH / 2, 550,   0,   0, 255, 255, 255, 255, 255, true  },  // HOUSE_NAME
		{ BOARD_WIDTH / 2, 330,   0,   0, 255, 255,   0,   0, 255, false },  // HUGE_WAVE
		{            340,   93,   0,   0,  64, 250, 250,   0, 255, false },  // SLOT_MACHINE
		{ BOARD_WIDTH / 2, 514,  55,  -4, 192, 253, 245, 173, 255, false },  // ZEN_GARDEN_LONG
		{ BOARD_WIDTH / 2, 476, 100,  -4, 192, 253, 245, 173, 255, false },  // ACHIEVEMENT
	};
	static_assert(sizeof(kStyleDraw) / sizeof(kStyleDraw[0]) == (int)MessageStyle::MESSAGE_STYLE_ACHIEVEMENT + 1,
		"绘制参数槽位须与 MessageStyle 枚举同步");
	TOD_ASSERT(mMessageStyle != MessageStyle::MESSAGE_STYLE_OFF);
	{
		const auto& aParams = kStyleDraw[mMessageStyle];
		aPosX = aParams.mPosX;
		aPosY = aParams.mPosY;
		aRectHeight = aParams.mRectHeight;
		aTextOffsetY = aParams.mTextOffsetY;
		aMinAlpha = aParams.mMinAlpha;
		aColor = Color(aParams.mR, aParams.mG, aParams.mB, aParams.mA);
		aFadeOut = aParams.mFadeOut;
	}
	if (mMessageStyle == MessageStyle::MESSAGE_STYLE_SLOT_MACHINE)
	{
		// The machine is anchored to the seed bank in viewport coordinates.
		// Keep its message on that same anchor rather than the old 800-wide origin.
		aPosX += mApp->mScreenBounds.mX + mApp->mBoard->mSeedBank->mX;
		aPosY += mApp->mScreenBounds.mY - mApp->mBoard->mY + mApp->mBoard->mSeedBank->mY;
	}

	gMessageLayout.Prepare(mLabel, mTextReanimID != REANIMATIONID_NULL ? aFont : nullptr);
	if (mTextReanimID != REANIMATIONID_NULL)
	{
		DrawReanimatedText(g, aFont, aColor, aPosY, remainingNs);
	}
	else
	{
		const SexyString& aLabelStr = gMessageLayout.text;

		if (aMinAlpha != 255)
		{
			aColor.mAlpha = TodAnimateCurveNs(750'000'000, 0,
				static_cast<std::int64_t>(mApp->mBoard->mLevelTimeNs % 750'000'000),
				aMinAlpha, 255, Curves::BounceSlowMiddle);
			aOutlineColor.mAlpha = aColor.mAlpha;
		}
		if (aFadeOut)
		{
			aColor.mAlpha = ClampInt(static_cast<int>(std::min<std::int64_t>(17, remainingNs / 10'000'000)) * 15, 0, 255);
			aOutlineColor.mAlpha = aColor.mAlpha;
		}

		if (aRectHeight > 0)
		{
			aOutlineColor = Color(0, 0, 0, 128);
			const Rect& aBounds = mApp->mScreenBounds;
			Rect aRect(aBounds.mX - mApp->mBoard->mX, aPosY, aBounds.mWidth, aRectHeight);
			g->mColor = aOutlineColor;
			g->FillRect(aRect);

			aRect.mY += aTextOffsetY;
			TodDrawStringWrapped(g, aLabelStr, aRect, aFont, aColor, DrawStringJustification::DS_ALIGN_CENTER_VERTICAL_MIDDLE);
		}
		else
		{
			Rect aRect(aPosX - mApp->mBoard->mX - BOARD_WIDTH / 2, aPosY - aFont->mAscent, BOARD_WIDTH, BOARD_HEIGHT);
			if (aOutlineFont)
			{
				TodDrawStringWrapped(g, aLabelStr, aRect, aOutlineFont, aOutlineColor, DrawStringJustification::DS_ALIGN_CENTER);
			}
			TodDrawStringWrapped(g, aLabelStr, aRect, aFont, aColor, DrawStringJustification::DS_ALIGN_CENTER);
		}

		if (mMessageStyle == MessageStyle::MESSAGE_STYLE_HOUSE_NAME)
		{
			SexyString aSubStr;
			if (Lawn::IsSurvivalMode() && mApp->mBoard->mChallenge->mSurvivalStage > 0)
			{
				int aFlags = mApp->mBoard->GetNumWavesPerSurvivalStage() * mApp->mBoard->mChallenge->mSurvivalStage / mApp->mBoard->GetNumWavesPerFlag();
				SexyString aFlagStr = mApp->Pluralize(aFlags, gStr.ONE_FLAG.c_str(), gStr.COUNT_FLAGS.c_str());
				aSubStr = TodReplaceString(gStr.FLAGS_COMPLETED, UiTextPlaceholder::Flags, aFlagStr);
			}

			if (aSubStr.size() > 0)
			{
				TodDrawString(
					g, 
					aSubStr, 
					BOARD_WIDTH / 2 - mApp->mBoard->mX, 
					aPosY + 26, 
					Sexy::FONT_HOUSEOFTERROR16, 
					Color(224, 187, 98, aColor.mAlpha),
					DrawStringJustification::DS_ALIGN_CENTER
				);
			}
		}
	}
}

MessageWidget::~MessageWidget()
{
    ClearReanim();
}

bool MessageWidget::IsBeingDisplayed()
{
    return mEndTimeNs != 0;
}
