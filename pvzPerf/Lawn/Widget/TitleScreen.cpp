#include "Sexy.TodLib/generated/EntityStrings.h"
#include "TitleScreen.h"
#include "widget/HyperlinkWidget.h"
#include "widget/WidgetManager.h"
#include "LawnApp.h"
#include "Resources.h"
#include "Sexy.TodLib/TodCommon.h"
#include "misc/SexyMatrix.h"
#include "Sexy.TodLib/TodStringFile.h"
#include "Sexy.TodLib/EffectSystem.h"
#include "Sexy.TodLib/TodDebug.h"
#include "Sexy.TodLib/Reanimator.h"
#include "GameConstants.h"
#include "Lawn/System/Music.h"

//0x48D4B0
// GOTY @Patoke: 0x498220
TitleScreen::TitleScreen(LawnApp* theApp)
{
	mCurBarWidth = 0.0f;
	mTotalBarWidth = 314.0f;
	mBarVel = 0.2f;
	mBarStartProgress = 0.0f;
	mPrevLoadingPercent = 0.0f;
	mApp = theApp;
    mClip = false;
	mTitleAge = 0;
	mRegisterClicked = false;
	mNeedShowRegisterBox = false;
	mLoadingThreadComplete = false;
	mDrawnYet = false;
	mNeedToInit = true;
	mQuickLoadKey = KeyCode::KEYCODE_UNKNOWN;
	mDisplayPartnerLogo = false;
	mTitleState = TitleState::TITLESTATE_WAITING_FOR_FIRST_DRAW;
	mTitleStateDuration = 0;
	mTitleStateCounter.Arm(mTitleAge.mNanoseconds, 0);
	mLoaderScreenIsLoaded = false;

	mStartButton = new Sexy::HyperlinkWidget(0, this);
	mStartButton->mColor = Sexy::Color(218, 184, 33);
	mStartButton->mOverColor = Sexy::Color(250, 90, 15);
	mStartButton->mUnderlineSize = 0;
	mStartButton->mDisabled = true;
	mStartButton->mVisible = false;
}

//0x48D6B0��0x48D6D0
TitleScreen::~TitleScreen()
{
	if (mStartButton)
	{
		delete mStartButton;
	}
}

void TitleScreen::DrawToPreload(Graphics* g)
{
	g->DrawImageF(IMAGE_PLANTSHADOW, 1000.0f, 0.0f);
}

//0x48D730
void TitleScreen::Draw(Graphics* g)
{
	g->mLinearBlend = true;

	if (mTitleState == TitleState::TITLESTATE_WAITING_FOR_FIRST_DRAW)
	{
		g->mColor = Color::Black;
		g->FillRect(mApp->mScreenBounds);

		if (!mDrawnYet)
		{
			mDrawnYet = true;
		}

		return;
	}
	
	if (mTitleState == TitleState::TITLESTATE_POPCAP_LOGO)
	{
		g->mColor = Color::Black;
		g->FillRect(mApp->mScreenBounds);

		int anAlpha = 255;
		if (mTitleStateCounter.Remaining(mTitleAge.mNanoseconds) < Sexy::TimeCounter::Encode(mTitleStateDuration - 50))
		{
			anAlpha = TodAnimateCurveNs(500'000'000, 0, mTitleStateCounter.Remaining(mTitleAge.mNanoseconds), 255, 0, Curves::Linear);
		}
		else
		{
			anAlpha = TodAnimateCurveNs(std::int64_t(mTitleStateDuration) * 10'000'000,
				(std::int64_t(mTitleStateDuration) - 50) * 10'000'000, mTitleStateCounter.Remaining(mTitleAge.mNanoseconds), 0, 255, Curves::Linear);
		}
		g->mColorizeImages = true;
		g->mColor = Color(255, 255, 255, anAlpha);
		g->DrawImage(IMAGE_POPCAP_LOGO, (mWidth - IMAGE_POPCAP_LOGO->mWidth) / 2, (mHeight - IMAGE_POPCAP_LOGO->mHeight) / 2);
		g->mColorizeImages = false;

		return;
	}

	if (!mLoaderScreenIsLoaded)
	{
		g->mColor = Color::Black;
		g->FillRect(mApp->mScreenBounds);
		return;
	}

	g->mColor = Color::Black;
	g->FillRect(mApp->mScreenBounds);
	g->DrawImage(IMAGE_TITLESCREEN, (BOARD_WIDTH - IMAGE_TITLESCREEN->mWidth) / 2, 0);
	if (mNeedToInit)
	{
		return;
	}

	int aLogoY;
	if (mTitleStateCounter.Remaining(mTitleAge.mNanoseconds) > Sexy::TimeCounter::Encode(60))
	{
		aLogoY = TodAnimateCurveNs(1'000'000'000, 600'000'000, mTitleStateCounter.Remaining(mTitleAge.mNanoseconds), -150, 10, Curves::EaseIn);
	}
	else
	{
		aLogoY = TodAnimateCurveNs(600'000'000, 500'000'000, mTitleStateCounter.Remaining(mTitleAge.mNanoseconds), 10, 15, Curves::Bounce);
	}
	g->DrawImage(IMAGE_PVZ_LOGO, mWidth / 2 - IMAGE_PVZ_LOGO->mWidth / 2, aLogoY);

	int aGrassX = mStartButton->mX;
	int aGrassY = mStartButton->mY - 17;
	g->DrawImage(IMAGE_LOADBAR_DIRT, aGrassX, aGrassY + 18);

	if (mCurBarWidth >= mTotalBarWidth)
	{
		g->DrawImage(IMAGE_LOADBAR_GRASS, aGrassX, aGrassY);

		if (mLoadingThreadComplete)
		{
			DrawToPreload(g);
		}
	}
	else
	{
		if (static_cast<int>(mCurBarWidth) > 0)
		{
			// The revealed lawn is animation geometry, independent of UI clipping.
			const int width = std::min(static_cast<int>(mCurBarWidth), IMAGE_LOADBAR_GRASS->mWidth);
			g->DrawImage(IMAGE_LOADBAR_GRASS, aGrassX, aGrassY,
				Rect(0, 0, width, IMAGE_LOADBAR_GRASS->mHeight));
		}

		float aRollLen = mCurBarWidth * 0.94f;
		float aRotation = -aRollLen / 180 * PI * 2;
		float aScale = TodAnimateCurveFloat(0, mTotalBarWidth, mCurBarWidth, 1, 0.5f, Curves::Linear);
		SexyTransform2D aTransform;
		TodScaleRotateTransformMatrix(aTransform, aGrassX + 11.0f + aRollLen, aGrassY - 3.0f - 35.0f * aScale + 35.0f, aRotation, aScale, aScale);
		Rect aSrcRect(0, 0, IMAGE_REANIM_SODROLLCAP->mWidth, IMAGE_REANIM_SODROLLCAP->mHeight);
        // This is a widget-local matrix; Graphics applies the viewport offset.
        g->DrawImageMatrix(IMAGE_REANIM_SODROLLCAP, aTransform, aSrcRect);
	}

	Reanimation* aReanim = nullptr;
	for (unsigned cursor = 0; mApp->mEffectSystem->mReanimationHolder->mReanimations.IterateNext(cursor, aReanim);)
	{
		aReanim->Draw(g);
	}
}

//0x48DCB0
// GOTY @Patoke: 0x498A20

void TitleScreen::Update()
{
	Widget::Update();
	if (mApp->mShutdown)
	{
		return;
	}

	MarkDirty();
	if (!mDrawnYet)
	{
		return;
	}

	if (mTitleState == TitleState::TITLESTATE_WAITING_FOR_FIRST_DRAW)
	{
		mApp->mMusic->MusicTitleScreenInit();
		mApp->StartLoadingThread();

		mTitleState = TitleState::TITLESTATE_POPCAP_LOGO;
		mTitleStateDuration = 200;
		
		mTitleStateCounter.Arm(mTitleAge.mNanoseconds, mTitleStateDuration);
	}

	if (mQuickLoadKey != KeyCode::KEYCODE_UNKNOWN && mTitleState != TitleState::TITLESTATE_SCREEN)
	{
		mTitleState = TitleState::TITLESTATE_SCREEN;
		mTitleStateDuration = 0;
		mTitleStateCounter.Arm(mTitleAge.mNanoseconds, 100);
	}

	mTitleAge++;

	if (mTitleState == TitleState::TITLESTATE_POPCAP_LOGO)
	{
		if (mTitleStateCounter.Due(mTitleAge.mNanoseconds))
		{
			mTitleState = TitleState::TITLESTATE_SCREEN;
			mTitleStateDuration = 100;
			mTitleStateCounter.Arm(mTitleAge.mNanoseconds, 100);
		}

		return;
	}
	if (!mLoaderScreenIsLoaded)
	{
		return;
	}

	float aCurrentProgress = mApp->GetLoadingThreadProgress();
	if (mNeedToInit)
	{
		mNeedToInit = false;

		mStartButton->mLabel = gStr.LOADING;
		mStartButton->SetFont(FONT_BRIANNETOD16);
		mStartButton->Resize(mWidth / 2 - IMAGE_LOADBAR_DIRT->mWidth / 2, 650, mTotalBarWidth, 50);
		mStartButton->mVisible = true;

		float aEstimatedTotalLoadTime;
		if (aCurrentProgress > 0.000001f)
		{
			aEstimatedTotalLoadTime = mTitleAge / aCurrentProgress;
		}
		else
		{
			aEstimatedTotalLoadTime = 3000;
		}

		float aLoadTime = aEstimatedTotalLoadTime * (1 - aCurrentProgress);
		aLoadTime = ClampFloat(aLoadTime, 100, 3000);
		mBarVel = mTotalBarWidth / aLoadTime;
		mBarStartProgress = std::min(aCurrentProgress, 0.9f);
	}

	float aLoadingPercent = (aCurrentProgress - mBarStartProgress) / (1 - mBarStartProgress);

	int aButtonY;
	if (mTitleStateCounter.Remaining(mTitleAge.mNanoseconds) > Sexy::TimeCounter::Encode(10))
	{
		aButtonY = TodAnimateCurveNs(600'000'000, 100'000'000, mTitleStateCounter.Remaining(mTitleAge.mNanoseconds), 650, 534, Curves::EaseIn);
	}
	else
	{
		aButtonY = TodAnimateCurveNs(100'000'000, 0, mTitleStateCounter.Remaining(mTitleAge.mNanoseconds), 534, 529, Curves::Bounce);
	}
	mStartButton->Resize(mStartButton->mX, aButtonY, mTotalBarWidth, mStartButton->mHeight);

	if (mTitleStateCounter.Pending(mTitleAge.mNanoseconds))
	{
		return;
	}

	mApp->mEffectSystem->UpdateAt(mApp->mEffectSystem->mReanimationHolder->mVisualTimeNs, mApp->mEffectSystem->mReanimationHolder->mVisualTimeNs, mApp->mEffectSystem->mReanimationHolder->mVisualTimeNs, Sexy::gUpdateIntervalNs, Sexy::gUpdateIntervalNs, Sexy::gUpdateIntervalNs);

	float aPrevWidth = mCurBarWidth;
	mCurBarWidth += Sexy::UpdateDelta(mBarVel);
	if (!mLoadingThreadComplete)
	{
		if (mCurBarWidth > mTotalBarWidth * 0.99f)
		{
			mCurBarWidth = mTotalBarWidth * 0.99f;
		}
	}
	else if (mCurBarWidth > mTotalBarWidth)
	{
		mStartButton->mLabel = gStr.CLICK_TO_START;
		mCurBarWidth = mTotalBarWidth;
	}

	if (aLoadingPercent > mPrevLoadingPercent + 0.01f || mLoadingThreadComplete)
	{
		float aBarWidth = TodAnimateCurveFloat(0, 1, aLoadingPercent, 0, mTotalBarWidth, Curves::EaseIn);
		float aDiff = aBarWidth - mCurBarWidth;
		float aAcceleration = TodAnimateCurveFloat(0, 1, aLoadingPercent, 0.0001f, 0.00001f, Curves::Linear);
		if (mLoadingThreadComplete)
		{
			aAcceleration = 0.0001f;
		}
		mBarVel += Sexy::UpdateDelta(aDiff * abs(aDiff) * aAcceleration);

		float aMinVelocity = TodAnimateCurveFloat(0, 1, aLoadingPercent, 0.2f, 0.01f, Curves::Linear);
		float aMaxVelocity = 2;
		if (mApp->mTodCheatKeys)
		{
			aMinVelocity = 0;
			aMaxVelocity = 100;
		}

		if (mBarVel < aMinVelocity)
		{
			mBarVel = aMinVelocity;
		}
		else if (mBarVel > aMaxVelocity)
		{
			mBarVel = aMaxVelocity;
		}

		mPrevLoadingPercent = aLoadingPercent;
	}

	if (!mLoadingThreadComplete && mApp->mLoadingThreadCompleted)
	{
		// GPU caches must finish on the owning thread before the ready UI is released.
		mApp->PreloadForUser();
		mLoadingThreadComplete = true;
		mStartButton->SetDisabled(false);

		auto* app = mApp;
		const auto openChallenge = [app](ChallengePage page)
		{
			app->LoadingCompleted();
			app->KillGameSelector();
			app->ShowChallengeScreen(page);
		};
		switch (static_cast<int>(mQuickLoadKey))
		{
		case 'C':
			openChallenge(ChallengePage::CHALLENGE_PAGE_CHALLENGE);
			break;
		case 'I':
			app->LoadingCompleted();
			app->KillGameSelector();
			app->PreNewGame(GameMode::GAMEMODE_INTRO, false);
			break;
		case 'M':
			app->LoadingCompleted();
			break;
		case 'P':
			openChallenge(ChallengePage::CHALLENGE_PAGE_PUZZLE);
			break;
		case 'R':
			app->LoadingCompleted();
			app->KillGameSelector();
			app->ShowCreditScreen();
			break;
		case 'S':
			openChallenge(ChallengePage::CHALLENGE_PAGE_SURVIVAL);
			break;
		case 'Z':
			app->FastLoad(GameMode::GAMEMODE_LIMBO_ZEN_GARDEN);
			break;
		case 'T':
			if (app->mTodCheatKeys && app->mPlayerInfo)
			{
				app->FastLoad(GameMode::GAMEMODE_ADVENTURE);
				break;
			}
			[[fallthrough]];
		default:
			mStartButton->SetVisible(true);
			break;
		}
	}

	float aTriggerPoint[] = { 
		mTotalBarWidth * 0.11f, 
		mTotalBarWidth * 0.32f, 
		mTotalBarWidth * 0.54f, 
		mTotalBarWidth * 0.72f, 
		mTotalBarWidth * 0.91f 
	};

	for (size_t i = 0; i < LENGTH(aTriggerPoint); i++)
	{
		if (aPrevWidth < aTriggerPoint[i] && mCurBarWidth >= aTriggerPoint[i])
		{
			ReanimationType aReanimType = ReanimationType::REANIM_LOADBAR_SPROUT;
			if (i == 4)
			{
				aReanimType = ReanimationType::REANIM_LOADBAR_ZOMBIEHEAD;
			}
			float aPosX = aTriggerPoint[i] + 225.0f;
			float aPosY = 511.0f;
			Reanimation* aSproutReanim = mApp->AddReanimation(aPosX, aPosY, BoardDrawPlacement::BeforeBackdrop(), aReanimType, mApp->mEffectSystem->mReanimationHolder->mVisualTimeNs, ReanimTimeDomain::Visual);
			aSproutReanim->ApplyRate(18.0f);
			aSproutReanim->ChangeLoopType(ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD);

			if (i == 1 || i == 3)
			{
				aSproutReanim->mOverlayMatrix.m00 = -1.0f;
				aSproutReanim->mOverlayMatrix.m11 = 1.0f;
			}
			else if (i == 2)
			{
				aSproutReanim->mOverlayMatrix.m02 = aPosX;
				aSproutReanim->mOverlayMatrix.m12 = aPosY - 5.0f;
				aSproutReanim->mOverlayMatrix.m00 = 1.1f;
				aSproutReanim->mOverlayMatrix.m11 = 1.3f;
			}
			else if (i == 4)
			{
				aSproutReanim->mOverlayMatrix.m02 = aPosX - 20.0f;
				aSproutReanim->mOverlayMatrix.m12 = aPosY;
			}

			if (i == 4)
			{
				mApp->PlaySample(SOUND_LOADINGBAR_FLOWER);
				mApp->PlaySample(SOUND_LOADINGBAR_ZOMBIE);
			}
			else
			{
				mApp->PlaySample(SOUND_LOADINGBAR_FLOWER);
			}
		}
	}
}

void TitleScreen::Resize(int theX, int theY, int theWidth, int theHeight)
{
	Widget::Resize(theX, theY, theWidth, theHeight);
}

//0x48E5A0
void TitleScreen::AddedToManager(Sexy::WidgetManager* theWidgetManager)
{
	Widget::AddedToManager(theWidgetManager);
	theWidgetManager->AddWidget(mStartButton);
}

//0x48E5D0
void TitleScreen::RemovedFromManager(Sexy::WidgetManager* theWidgetManager)
{
	Widget::RemovedFromManager(theWidgetManager);
	theWidgetManager->RemoveWidget(mStartButton);
}

//0x48E600
void TitleScreen::ButtonPress(int theId)
{
	(void)theId;
	mApp->PlaySample(Sexy::SOUND_BUTTONCLICK);
}

//0x48E620
void TitleScreen::ButtonDepress(int theId)
{
	switch (theId)
	{
	case TitleScreen::TitleScreen_Start:
		mApp->LoadingCompleted();
		break;

	case TitleScreen::TitleScreen_Register:
		mRegisterClicked = true;
		break;
	}
}

//0x48E650
void TitleScreen::MouseDown(int x, int y, int theClickCount)
{
	(void)x;(void)y;(void)theClickCount;
	if (mLoadingThreadComplete)
	{
		mApp->PlaySample(Sexy::SOUND_BUTTONCLICK);
		mApp->LoadingCompleted();
	}
}

//0x48E690
void TitleScreen::KeyDown(KeyCode theKey)
{
	if (mLoadingThreadComplete)
	{
		mApp->PlaySample(Sexy::SOUND_BUTTONCLICK);
		mApp->LoadingCompleted();
	}

	if (mApp->mTodCheatKeys && mApp->mPlayerInfo)
	{
		mQuickLoadKey = theKey;
	}
}
