#include "Lawn/Plant.h"
#include "Lawn/Board.h"
#include "GameButton.h"
#include "Lawn/SeedPacket.h"
#include "LawnApp.h"
#include "ImitaterDialog.h"
#include "SeedChooserScreen.h"
#include "Lawn/ToolTipWidget.h"
#include "GameConstants.h"
#include "widget/WidgetManager.h"

namespace
{
	constexpr int kCardColumns = 8;
	constexpr int kCardPitchX = SEED_PACKET_WIDTH + 1;
	constexpr int kCardPitchY = SEED_PACKET_HEIGHT + 1;
	constexpr int kCardTop = 112;

	constexpr int CardLeft(int dialogWidth)
	{
		return dialogWidth / 2 - 210;
	}
}

//0x482B00
ImitaterDialog::ImitaterDialog() : 
	LawnDialog(gLawnApp, Dialogs::DIALOG_IMITATER, true, gStr.CHOOSE_SEED_TO_COPY, (""), gStr.DIALOG_BUTTON_OK, Dialog::BUTTONS_YES_NO)
{
	CalcSize(IMITATER_DIALOG_WIDTH - mWidth, IMITATER_DIALOG_HEIGHT - mHeight);
	mToolTip = new ToolTipWidget();
	mClip = false;
	mToolTipSeed = SeedType::SEED_NONE;
	mYesButton->mBtnNoDraw = true;
	mYesButton->mMouseVisible = false;
	mNoButton->mBtnNoDraw = true;
	mNoButton->mMouseVisible = false;
}

//0x482CE0
ImitaterDialog::~ImitaterDialog()
{
	delete mToolTip;
}

//0x482D30
SeedType ImitaterDialog::SeedHitTest(int x, int y)
{
	const int left = CardLeft(mWidth);
	if (x < left || x >= left + kCardColumns * kCardPitchX || y < kCardTop)
		return SEED_NONE;

	const int dx = x - left;
	const int dy = y - kCardTop;
	const int index = (dy / kCardPitchY) * kCardColumns + dx / kCardPitchX;
	if (index >= SEED_GATLINGPEA || dx % kCardPitchX >= SEED_PACKET_WIDTH || dy % kCardPitchY >= SEED_PACKET_HEIGHT)
		return SEED_NONE;

	const auto seed = static_cast<SeedType>(index);
	return mApp->SeedTypeAvailable(seed) ? seed : SEED_NONE;
}

//0x482DD0
void ImitaterDialog::UpdateCursor(SeedType aSeedType)
{
	if (aSeedType != SeedType::SEED_NONE && !mApp->mSeedChooserScreen->SeedNotAllowedToPick(aSeedType))
	{
		mApp->SetCursor(CURSOR_HAND);
	}
	else
	{
		mApp->SetCursor(CURSOR_POINTER);
	}
}

//0x482E50
void ImitaterDialog::Update()
{
	LawnDialog::Update();
	const SeedType aSeedType = SeedHitTest(mApp->mWidgetManager->mLastMouseX - mX, mApp->mWidgetManager->mLastMouseY - mY);
	ShowToolTip(aSeedType);
	UpdateCursor(aSeedType);
}

//0x482E70
void ImitaterDialog::GetSeedPosition(int theIndex, int& x, int& y)
{
	x = CardLeft(mWidth) + (theIndex % kCardColumns) * kCardPitchX;
	y = kCardTop + (theIndex / kCardColumns) * kCardPitchY;
}

//0x482EC0
void ImitaterDialog::Draw(Graphics* g)
{
	LawnDialog::Draw(g);
	std::optional<bool> coffeePicked;
	for (SeedType aSeedType = (SeedType)0; aSeedType < SeedType::SEED_GATLINGPEA; aSeedType = (SeedType)(aSeedType + 1))
	{
		if (mApp->SeedTypeAvailable(aSeedType))
		{
			int aSeedX, aSeedY;
			GetSeedPosition(aSeedType, aSeedX, aSeedY);
			bool aGrayed = mApp->mSeedChooserScreen->SeedNotAllowedToPick(aSeedType) || mApp->mSeedChooserScreen->SeedNotRecommendedToPick(aSeedType, coffeePicked);
			DrawSeedPacket(g, aSeedX, aSeedY, SeedType::SEED_IMITATER, aSeedType, 0, aGrayed ? 115 : 255, true, false);
		}
	}
	mToolTip->Draw(g);
}

//0x483030
void ImitaterDialog::ShowToolTip(SeedType aSeedType)
{
	if (!mApp->mWidgetManager->mMouseIn || !mApp->mActive)
	{
		mToolTip->Hide();
		mToolTipSeed = SeedType::SEED_NONE;
		return;
	}
	
	if (aSeedType == SeedType::SEED_NONE)
	{
		mToolTip->Hide();
		mToolTipSeed = SeedType::SEED_NONE;
	}
	else if (aSeedType != mToolTipSeed)
	{
		std::string_view warning;
		if (mApp->mSeedChooserScreen->SeedNotAllowedToPick(aSeedType))  // �������Я��
		{
			warning = gStr.NOT_ALLOWED_ON_THIS_LEVEL;
		}
		else if (const auto aRecFlags = mApp->mSeedChooserScreen->SeedNotRecommendedToPick(aSeedType))  // ������Ƽ�Я��
		{
			if (TestBit(aRecFlags, NotRecommend::NOT_RECOMMENDED_NOCTURNAL))
			{
				warning = gStr.NOCTURNAL_WARNING;
			}
			else
			{
				warning = gStr.NOT_RECOMMENDED_FOR_LEVEL;
			}
		}
		mToolTip->Show(Plant::GetToolTip(aSeedType), Plant::GetNameString(SeedType::SEED_IMITATER, aSeedType), warning);

		int aSeedX, aSeedY;
		GetSeedPosition(aSeedType, aSeedX, aSeedY);
		mToolTip->mX = ((SEED_PACKET_WIDTH) - mToolTip->mWidth) / 2 + aSeedX;
		mToolTip->mY = (SEED_PACKET_HEIGHT) + aSeedY;
		mToolTipSeed = aSeedType;
	}
}

//0x483270
void ImitaterDialog::MouseDown(int x, int y, int theClickCount)
{
	SeedType aSeedType = SeedHitTest(x, y);
	if (aSeedType != SeedType::SEED_NONE)
	{
		SeedChooserScreen* aSeedChooser = mApp->mSeedChooserScreen;
		if (!aSeedChooser->SeedNotAllowedToPick(aSeedType))
		{
			ChosenSeed& aImitater = aSeedChooser->mChosenSeeds[SeedType::SEED_IMITATER];
			aImitater.mSeedState = ChosenSeedState::SEED_IN_CHOOSER;
			aImitater.mImitaterType = aSeedType;
			aImitater.mX = aSeedChooser->mImitaterButton->mX;
			aImitater.mY = aSeedChooser->mImitaterButton->mY;
			aSeedChooser->ClickedSeedInChooser(aImitater);
			aSeedChooser->UpdateImitaterButton();
			mApp->KillDialog(mId);
		}
	}
	else
	{
		Widget::MouseDown(x, y, theClickCount);
	}
}

void ImitaterDialog::MouseUp(int,int,int) {}
