#include "Sexy.TodLib/generated/ReanimSprites.h"
#include "EffectSystem.h"
#include "Sexy.TodLib/generated/EntityStrings.h"
#include "Sexy.TodLib/generated/ReanimVariantOptions.h"
#include "Lawn/LawnCommon.h"
#include "Lawn/Board.h"
#include "GameButton.h"
#include "StoreScreen.h"
#include "Lawn/ZenGarden.h"
#include "GameSelector.h"
#include "LawnApp.h"
#include "Almanac.h"
#include "Resources.h"
#include "Lawn/System/Music.h"
#include "Lawn/ToolTipWidget.h"
#include "Lawn/System/SaveGame.h"
#include "GameConstants.h"
#include "Lawn/System/PlayerInfo.h"
#include "Lawn/System/ProfileMgr.h"
#include "Lawn/System/TypingCheck.h"
#include "Sexy.TodLib/TodFoley.h"
#include "Sexy.TodLib/TodDebug.h"
#include "graphics/Font.h"
#include "Sexy.TodLib/Reanimator.h"
#include "Sexy.TodLib/TodParticle.h"
#include "widget/Dialog.h"
#include "widget/WidgetManager.h"
#include "LawnDialog.h"
#include "Sexy.TodLib/TodStringFile.h"
#include "widget/WidgetLifetimeHold.h"
#include <chrono>

using namespace std::chrono_literals;

namespace
{
class SelectorModalSession
{
    WidgetLifetimeHold mCaller;
    GameSelector& mSelector;
    LawnApp& mApp;
    PlayerInfo* mPlayer;
    unsigned int mPlayerId;
    unsigned int mPlayerUseSeq;
    Board* mBoard;
    std::uint64_t mBoardRevision;
    std::uint64_t mProfileRevision;
    bool mStarting;
    bool SameSession() const
    {
        return !mApp.mShutdown && !Lawn::closeRequest && Lawn::gameScene == SCENE_MENU &&
            Lawn::playerInfo == mPlayer && mPlayer && mPlayer->mId == mPlayerId &&
            mPlayer->mUseSeq == mPlayerUseSeq && UI::board == mBoard &&
            UI::boardRevision == mBoardRevision && mSelector.mProfileRevision == mProfileRevision &&
            mSelector.mStartingGame == mStarting;
    }
public:
    explicit SelectorModalSession(GameSelector& selector)
        : mCaller(selector), mSelector(selector), mApp(*selector.mApp), mPlayer(Lawn::playerInfo),
          mPlayerId(mPlayer ? mPlayer->mId : 0), mPlayerUseSeq(mPlayer ? mPlayer->mUseSeq : 0),
          mBoard(UI::board), mBoardRevision(UI::boardRevision),
          mProfileRevision(selector.mProfileRevision), mStarting(selector.mStartingGame) {}
    bool IsCurrent() const
    {
        return SameSession() && UI::gameSelector == &mSelector && mSelector.mWidgetManager;
    }
    bool IsRetiredTransition() const
    {
        // 1073 removes the selector before waiting in the 3-5 taco shop.
        // That deliberate handoff is valid only while no successor scene
        // or user has taken its place.
        return SameSession() && !UI::gameSelector && !mSelector.mWidgetManager;
    }
};
}

int GameSelector::WaitForSelectorDialog(Dialog* dialog)
{
    WidgetLifetimeHold callerLifetime(*this);
    struct PendingWait
    {
        GameSelector& owner;
        Dialog* child;
        WidgetLifetimeHold childLifetime;
        PendingWait(GameSelector& selector, Dialog* dialog)
            : owner(selector), child(dialog), childLifetime(*dialog) { owner.mWaitingDialog = child; }
        ~PendingWait()
        {
            owner.mApp->SexyAppBase::KillDialog(child);
            owner.mWaitingDialog = nullptr;
        }
    } pending(*this, dialog);
    return dialog->WaitForResult(true);
}

int GameSelector::SelectorMessageBox(int id, const SexyChar* header, const SexyChar* lines,
    const SexyChar* yes, const SexyChar* no, int buttons)
{
    auto* dialog = static_cast<LawnDialog*>(mApp->DoDialog(id, true, header, lines, yes, buttons));
    // Match LawnMessageBox's visible buttons and modal-stack focus restoration,
    // while recording which child this selector owns during the wait.
    dialog->mRestoreFocusFromModalStack = true;
    if (dialog->mYesButton) dialog->mYesButton->mLabel = yes ? yes : "";
    if (dialog->mNoButton) dialog->mNoButton->mLabel = no ? no : "";
    mApp->mWidgetManager->SetFocus(dialog);
    return WaitForSelectorDialog(dialog);
}

static constexpr float SELECTOR_MAIN_PAGE_X = 800.0f;
static constexpr float SELECTOR_LEFT_ART_EXTENSION = 300.0f;
static constexpr float gFlowerCenter[3][2] = {
	{ 1565.0f, 483.0f }, { 1463.0f, 455.0f }, { 1501.0f, 439.0f }
};  // GOTY 1.2.0.1073: 0x6E3328

//0x448C80
void GameSelectorOverlay::Draw(Graphics* g)
{ 
	mParent->DrawOverlay(g);
}

GameSelectorOverlay::GameSelectorOverlay(GameSelector* theGameSelector)
{
	mParent = theGameSelector;
	mMouseVisible = false;
	mHasAlpha = true;
}

//0x448CB0
// GOTY @Patoke: 0x44B8D0
GameSelector::GameSelector(LawnApp* theApp)
{
	unsigned int aCtorStart = SexyGetTickCount();
	unsigned int aAfterResources = SexyGetTickCount();

	mApp = theApp;
    mClip = false; // The background art extends outside the original menu page.
	mLevel = 1;
	mLoading = false;
	mHasTrophy = false;
	mToolTip = new ToolTipWidget();

	mAdventureButton = MakeNewButton(
		GameSelector::GameSelector_Adventure, 
		this, 
		"", 
		nullptr, 
		Sexy::IMAGE_REANIM_SELECTORSCREEN_ADVENTURE_BUTTON, 
		Sexy::IMAGE_REANIM_SELECTORSCREEN_ADVENTURE_HIGHLIGHT, 
		Sexy::IMAGE_REANIM_SELECTORSCREEN_ADVENTURE_HIGHLIGHT
	);
	
	mAdventureButton->Resize(0, 0, Sexy::IMAGE_REANIM_SELECTORSCREEN_ADVENTURE_BUTTON->mWidth, 125);
	mAdventureButton->mClip = false;
	mAdventureButton->mBtnNoDraw = true;
	mAdventureButton->mMouseVisible = false;
	mAdventureButton->mPolygonShape[0] = SexyVector2(7.0f, 1.0f);
	mAdventureButton->mPolygonShape[1] = SexyVector2(328.0f, 30.0f);
	mAdventureButton->mPolygonShape[2] = SexyVector2(314.0f, 125.0f);
	mAdventureButton->mPolygonShape[3] = SexyVector2(1.0f, 78.0f);
	mAdventureButton->mUsePolygonShape = true;

	mMinigameButton = MakeNewButton(
		GameSelector::GameSelector_Minigame, 
		this, 
		"", 
		nullptr, 
		nullptr,
		Sexy::IMAGE_REANIM_SELECTORSCREEN_MINIGAMES_HIGHLIGHT,
		Sexy::IMAGE_REANIM_SELECTORSCREEN_MINIGAMES_HIGHLIGHT,
		&ReanimSprites::Minigames
	);
	mMinigameButton->Resize(0, 0, mMinigameButton->mWidth, 130);
	mMinigameButton->mClip = false;
	mMinigameButton->mBtnNoDraw = true;
	mMinigameButton->mMouseVisible = false;
	mMinigameButton->mPolygonShape[0] = SexyVector2(4.0f, 2.0f);
	mMinigameButton->mPolygonShape[1] = SexyVector2(312.0f, 51.0f);
	mMinigameButton->mPolygonShape[2] = SexyVector2(296.0f, 130.0f);
	mMinigameButton->mPolygonShape[3] = SexyVector2(7.0f, 77.0f);
	mMinigameButton->mUsePolygonShape = true;

	mPuzzleButton = MakeNewButton(
		GameSelector::GameSelector_Puzzle, 
		this, 
		"", 
		nullptr, 
		nullptr,
		Sexy::IMAGE_REANIM_SELECTORSCREEN_PUZZLE_HIGHLIGHT,
		Sexy::IMAGE_REANIM_SELECTORSCREEN_PUZZLE_HIGHLIGHT,
		&ReanimSprites::Puzzle
	);
	mPuzzleButton->Resize(0, 0, mPuzzleButton->mWidth, 121);
	mPuzzleButton->mClip = false;
	mPuzzleButton->mBtnNoDraw = true;
	mPuzzleButton->mMouseVisible = false;
	mPuzzleButton->mPolygonShape[0] = SexyVector2(2.0f, 0.0f);
	mPuzzleButton->mPolygonShape[1] = SexyVector2(281.0f, 55.0f);
	mPuzzleButton->mPolygonShape[2] = SexyVector2(268.0f, 121.0f);
	mPuzzleButton->mPolygonShape[3] = SexyVector2(3.0f, 60.0f);
	mPuzzleButton->mUsePolygonShape = true;

	mSurvivalButton = MakeNewButton(
		GameSelector::GameSelector_Survival,
		this, 
		"", 
		nullptr, 
		nullptr,
		Sexy::IMAGE_REANIM_SELECTORSCREEN_SURVIVAL_HIGHLIGHT,
		Sexy::IMAGE_REANIM_SELECTORSCREEN_SURVIVAL_HIGHLIGHT,
		&ReanimSprites::Survival
	);
	mSurvivalButton->Resize(0, 0, mSurvivalButton->mWidth, 124);
	mSurvivalButton->mClip = false;
	mSurvivalButton->mBtnNoDraw = true;
	mSurvivalButton->mMouseVisible = false;
	mSurvivalButton->mPolygonShape[0] = SexyVector2(7.0f, 1.0f);
	mSurvivalButton->mPolygonShape[1] = SexyVector2(267.0f, 62.0f);
	mSurvivalButton->mPolygonShape[2] = SexyVector2(257.0f, 124.0f);
	mSurvivalButton->mPolygonShape[3] = SexyVector2(7.0f, 57.0f);
	mSurvivalButton->mUsePolygonShape = true;

	// @Patoke: add these button defs
	mAchievementsButton = MakeNewButton(
		GameSelector::GameSelector_Achievements,
		this,
		"",
		nullptr,
		Sexy::IMAGE_SELECTORSCREEN_ACHIEVEMENTS_PEDESTAL,
		Sexy::IMAGE_SELECTORSCREEN_ACHIEVEMENTS_PEDESTAL_PRESS,
		Sexy::IMAGE_SELECTORSCREEN_ACHIEVEMENTS_PEDESTAL_PRESS
	);
	mAchievementsButton->Resize(20, mApp->mHeight - Sexy::IMAGE_SELECTORSCREEN_ACHIEVEMENTS_PEDESTAL->mHeight - 35, Sexy::IMAGE_SELECTORSCREEN_ACHIEVEMENTS_PEDESTAL->mWidth, Sexy::IMAGE_SELECTORSCREEN_ACHIEVEMENTS_PEDESTAL->mHeight);
	mAchievementsButton->mClip = false;
	mAchievementsButton->mBtnNoDraw = false;
	mAchievementsButton->mMouseVisible = false;

	mZenGardenButton = MakeNewButton(
		GameSelector::GameSelector_ZenGarden, 
		this, 
		"", 
		nullptr, 
		Sexy::IMAGE_SELECTORSCREEN_ZENGARDEN, 
		Sexy::IMAGE_SELECTORSCREEN_ZENGARDENHIGHLIGHT, 
		Sexy::IMAGE_SELECTORSCREEN_ZENGARDENHIGHLIGHT
	);
	mZenGardenButton->Resize(0, 0, 130, 130);
	mZenGardenButton->mMouseVisible = false;
	mZenGardenButton->mClip = false;

	mOptionsButton = MakeNewButton(
		GameSelector::GameSelector_Options, 
		this, 
		"", 
		nullptr, 
		Sexy::IMAGE_SELECTORSCREEN_OPTIONS1, 
		Sexy::IMAGE_SELECTORSCREEN_OPTIONS2, 
		Sexy::IMAGE_SELECTORSCREEN_OPTIONS2
	);
	mOptionsButton->Resize(0, 0, Sexy::IMAGE_SELECTORSCREEN_OPTIONS1->mWidth, Sexy::IMAGE_SELECTORSCREEN_OPTIONS1->mHeight + 23);
	mOptionsButton->mClip = false; // @Patoke: not in original but fixes stuff
	mOptionsButton->mBtnNoDraw = true;
	mOptionsButton->mMouseVisible = false;
	mOptionsButton->mButtonOffsetY = 15;

	mHelpButton = MakeNewButton(
		GameSelector::GameSelector_Help, 
		this, 
		"", 
		nullptr, 
		Sexy::IMAGE_SELECTORSCREEN_HELP1, 
		Sexy::IMAGE_SELECTORSCREEN_HELP2, 
		Sexy::IMAGE_SELECTORSCREEN_HELP2
	);
	mHelpButton->Resize(0, 0, Sexy::IMAGE_SELECTORSCREEN_HELP1->mWidth, Sexy::IMAGE_SELECTORSCREEN_HELP1->mHeight + 33);
	mHelpButton->mClip = false; // @Patoke: not in original but fixes stuff
	mHelpButton->mBtnNoDraw = true;
	mHelpButton->mMouseVisible = false;
	mHelpButton->mButtonOffsetY = 30;

	mQuitButton = MakeNewButton(
		GameSelector::GameSelector_Quit, 
		this, 
		"", 
		nullptr, 
		Sexy::IMAGE_SELECTORSCREEN_QUIT1, 
		Sexy::IMAGE_SELECTORSCREEN_QUIT2, 
		Sexy::IMAGE_SELECTORSCREEN_QUIT2
	);
	mQuitButton->Resize(0, 0, Sexy::IMAGE_SELECTORSCREEN_QUIT1->mWidth + 10, Sexy::IMAGE_SELECTORSCREEN_QUIT1->mHeight + 10);
	mQuitButton->mClip = false; // @Patoke: not in original but fixes stuff
	mQuitButton->mBtnNoDraw = true;
	mQuitButton->mMouseVisible = false;
	mQuitButton->mButtonOffsetX = 5;
	mQuitButton->mButtonOffsetY = 5;

	mChangeUserButton = MakeNewButton(
		GameSelector::GameSelector_ChangeUser, 
		this, 
		"", 
		nullptr, 
		Sexy::IMAGE_BLANK, 
		Sexy::IMAGE_BLANK, 
		Sexy::IMAGE_BLANK
	);
	mChangeUserButton->Resize(0, 0, 250, 30);
	mChangeUserButton->mBtnNoDraw = true;
	mChangeUserButton->mMouseVisible = false;

	mOverlayWidget = new GameSelectorOverlay(this);
	mOverlayWidget->Resize((int)SELECTOR_MAIN_PAGE_X, 0, BOARD_WIDTH, BOARD_HEIGHT);

	mStoreButton = MakeNewButton(
		GameSelector::GameSelector_Store, 
		this, 
		"", 
		nullptr, 
		Sexy::IMAGE_SELECTORSCREEN_STORE, 
		Sexy::IMAGE_SELECTORSCREEN_STOREHIGHLIGHT, 
		Sexy::IMAGE_SELECTORSCREEN_STOREHIGHLIGHT
	);
	mStoreButton->Resize(405, 484, Sexy::IMAGE_SELECTORSCREEN_STORE->mWidth, Sexy::IMAGE_SELECTORSCREEN_STORE->mHeight);
	mStoreButton->mClip = false; // @Patoke: not in original but fixes stuff
	mStoreButton->mMouseVisible = false;
	
	mAlmanacButton = MakeNewButton(
		GameSelector::GameSelector_Almanac, 
		this, 
		"", 
		nullptr, 
		Sexy::IMAGE_SELECTORSCREEN_ALMANAC, 
		Sexy::IMAGE_SELECTORSCREEN_ALMANACHIGHLIGHT, 
		Sexy::IMAGE_SELECTORSCREEN_ALMANACHIGHLIGHT
	);
	mAlmanacButton->Resize(327, 428, Sexy::IMAGE_SELECTORSCREEN_ALMANAC->mWidth, Sexy::IMAGE_SELECTORSCREEN_ALMANAC->mHeight);
	mAlmanacButton->mClip = false; // @Patoke: not in original but fixes stuff
	mAlmanacButton->mMouseVisible = false;

	Lawn::music->MakeSureMusicIsPlaying(MusicTune::MUSIC_TUNE_TITLE_CRAZY_DAVE_MAIN_THEME);

	mStartingGame = false;
	mStartGameEndNs = 0;
	mMinigamesLocked = false;
	mPuzzleLocked = false;
	mSurvivalLocked = false;
	mUnlockSelectorCheat = false;
	mTrophyParticleID = ParticleClusterID::PARTICLECLUSTERID_NULL;
	mShowStartButton = false;

	Reanimation* aSelectorReanim = Effects::NewReanimationPtr(0.5f, 0.5f, BoardDrawPlacement::BeforeBackdrop(), ReanimationType::REANIM_SELECTOR_SCREEN, Effects::animations->mVisualTimeNs);
	aSelectorReanim->PlayReanim(ReanimActions::SelectorScreen::anim_open, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 30.0f);
	aSelectorReanim->ApplyLook(ReanimLook::Selector);
	mSelectorReanimID = Effects::ReanimationGetID(aSelectorReanim);
	aSelectorReanim->mReanimationHolder->InsertIndependent(mSelectorReanimID);
	mSelectorState = SelectorAnimState::SELECTOR_OPEN;
	constexpr auto sign = ReanimActions::SelectorScreen::anim_sign;
	aSelectorReanim->mFrameBasePose = sign.start + sign.count - 1;

	for (int i = 0; i < 6; i++)
	{
		Reanimation* aCloudReanim = Effects::NewReanimationPtr(0.5f, 0.5f, BoardDrawPlacement::BeforeBackdrop(), ReanimationType::REANIM_SELECTOR_SCREEN, Effects::animations->mVisualTimeNs);
		static constexpr ReanimAction aCloudLayers[] = {
			ReanimActions::SelectorScreen::anim_cloud1, ReanimActions::SelectorScreen::anim_cloud2, ReanimActions::SelectorScreen::anim_cloud4,
			ReanimActions::SelectorScreen::anim_cloud5, ReanimActions::SelectorScreen::anim_cloud6, ReanimActions::SelectorScreen::anim_cloud7};
		aCloudReanim->PlayReanim(aCloudLayers[i], ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 0.0f);
		mCloudReanimID[i] = Effects::ReanimationGetID(aCloudReanim);
		aCloudReanim->mReanimationHolder->InsertIndependent(mCloudReanimID[i]);
		const int start = RandRangeInt(-6000, 2000);
		mCloudCounter[i].Arm(mWidgetTimeNs, start);
		if (start < 0)
		{
			aCloudReanim->Seek(-start, 6000);
			aCloudReanim->ApplyRate(0.5f);
			mCloudCounter[i].Arm(mWidgetTimeNs, 0);
		}
		else
			aCloudReanim->ApplyRate(0.0f);
	}

	for (int i = 0; i < 3; i++)
	{
		Reanimation* aFlowerReanim = Effects::NewReanimationPtr(0.5f, 0.5f, BoardDrawPlacement::BeforeBackdrop(), ReanimationType::REANIM_SELECTOR_SCREEN, Effects::animations->mVisualTimeNs);
		static constexpr ReanimAction aFlowerLayers[] = {
			ReanimActions::SelectorScreen::anim_flower1, ReanimActions::SelectorScreen::anim_flower2, ReanimActions::SelectorScreen::anim_flower3};
		aFlowerReanim->PlayReanim(aFlowerLayers[i], ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 0.0f);
		aFlowerReanim->ApplyRate(0.0f);
		if (!aFlowerReanim->AttachToAnotherReanimation(aSelectorReanim, ReanimTracks::SelectorScreen::SelectorScreen_BG_Right))
			continue;
		mFlowerReanimID[i] = Effects::ReanimationGetID(aFlowerReanim);
	}

	Reanimation* aLeafReanim = Effects::NewReanimationPtr(0.5f, 0.5f, BoardDrawPlacement::BeforeBackdrop(), ReanimationType::REANIM_SELECTOR_SCREEN, Effects::animations->mVisualTimeNs);
	aLeafReanim->PlayReanim(ReanimActions::SelectorScreen::anim_grass, ReanimLoopType::REANIM_LOOP, 0ms, 6.0f);
	aLeafReanim->ApplyRate(0.0f);
	mLeafReanimID = Effects::ReanimationGetID(aLeafReanim);
	aLeafReanim->mReanimationHolder->InsertIndependent(mLeafReanimID);
	mLeafCounter.Arm(mWidgetTimeNs, 50);

	SyncProfile(false);
	mApp->PlaySample(Sexy::SOUND_ROLL_IN);

	// @Patoke: add new var init
	mSlideCounter.Arm(mWidgetTimeNs, 0);
	mStartX = 0;
	mStartY = 0;
	mDestX = 0;
	mDestY = 0;
	mAchievementsWidget = new AchievementsWidget(this->mApp);
	mAchievementsWidget->Move((int)SELECTOR_MAIN_PAGE_X, mApp->mHeight);
	unsigned int aAfterWidgets = SexyGetTickCount();

	this->AddWidget(mAdventureButton);
	this->AddWidget(mMinigameButton);
	this->AddWidget(mPuzzleButton);
	this->AddWidget(mOptionsButton);
	this->AddWidget(mQuitButton);
	this->AddWidget(mHelpButton);
	this->AddWidget(mStoreButton);
	this->AddWidget(mAlmanacButton);
	this->AddWidget(mSurvivalButton);
	this->AddWidget(mZenGardenButton);
	this->AddWidget(mChangeUserButton);
	this->AddWidget(mAchievementsButton);
	this->AddWidget(mAchievementsWidget);
	// 1073 adds the overlay last so the hand, leaf, flowers, trophy and tooltip
	// draw above every selector button.
	this->AddWidget(mOverlayWidget);

}

//0x449D00、0x449D20
GameSelector::~GameSelector()
{
	ReleaseEffects();
	// The selector owns these widgets. Remove their parent links before their
	// destructors run; WidgetContainer verifies that invariant in debug builds.
	RemoveAllWidgets(false);

	if (mAdventureButton)
		delete mAdventureButton;
	if (mMinigameButton)
		delete mMinigameButton;
	if (mPuzzleButton)
		delete mPuzzleButton;
	if (mOptionsButton)
		delete mOptionsButton;
	if (mQuitButton)
		delete mQuitButton;
	if (mHelpButton)
		delete mHelpButton;
	if (mOverlayWidget)
		delete mOverlayWidget;
	if (mStoreButton)
		delete mStoreButton;
	if (mAlmanacButton)
		delete mAlmanacButton;
	if (mZenGardenButton)
		delete mZenGardenButton;
	if (mSurvivalButton)
		delete mSurvivalButton;
	if (mChangeUserButton)
		delete mChangeUserButton;
	// @Patoke: new widgets
	if (mAchievementsButton)
		delete mAchievementsButton;
	if (mAchievementsWidget)
		delete mAchievementsWidget;

	delete mToolTip;
}

//0x449E60
// GOTY @Patoke: 0x44CDD0
void GameSelector::SyncButtons()
{
	bool aAlmanacAvailable = mApp->CanShowAlmanac() || mUnlockSelectorCheat;
	bool aStoreOpen = mApp->CanShowStore() || mUnlockSelectorCheat;
	bool aZenGardenOpen = mApp->CanShowZenGarden() || mUnlockSelectorCheat;

	mAlmanacButton->mDisabled = !aAlmanacAvailable;
	mAlmanacButton->mVisible = aAlmanacAvailable;
	mStoreButton->mDisabled = !aStoreOpen;
	mStoreButton->mVisible = aStoreOpen;

	Reanimation* aSelectorReanim = Effects::ReanimationGet(mSelectorReanimID);
	if (aAlmanacAvailable)
	{
		aSelectorReanim->ApplyLook(ReanimLook::KeyShadow);
		if (aStoreOpen)
			aSelectorReanim->SetVariantOptionAt(ReanimTracks::SelectorScreen::almanac_key_shadow, 0);
		else
			aSelectorReanim->SetVariantOptionAt(ReanimTracks::SelectorScreen::almanac_key_shadow, ReanimOptions::SelectorScreen::almanac_key_shadow::SELECTORSCREEN_ALMANAC_SHADOW);
	}
	else if (aStoreOpen)
	{
		aSelectorReanim->ApplyLook(ReanimLook::KeyShadow);
		aSelectorReanim->SetVariantOptionAt(ReanimTracks::SelectorScreen::almanac_key_shadow, ReanimOptions::SelectorScreen::almanac_key_shadow::SELECTORSCREEN_KEY_SHADOW);
	}
	else
		aSelectorReanim->ApplyLook(ReanimLook::NoKeyShadow);

	mZenGardenButton->mDisabled = !aZenGardenOpen;
	mZenGardenButton->mVisible = aZenGardenOpen;

	// @Patoke: all of these are already assigned in the constructor, why assign them here? (this fixes the hover highlight)
	if (mMinigamesLocked)
	{
		//mMinigameButton->mOverImage = Sexy::IMAGE_REANIM_SELECTORSCREEN_MINIGAMES_HIGHLIGHT;
		//mMinigameButton->mDownImage = Sexy::IMAGE_REANIM_SELECTORSCREEN_MINIGAMES_HIGHLIGHT;
		mMinigameButton->SetColor(ButtonWidget::COLOR_BKG, Color(128, 128, 128));
	}
	else
	{
		//mMinigameButton->mOverImage = Sexy::IMAGE_REANIM_SELECTORSCREEN_MINIGAMES_HIGHLIGHT;
		//mMinigameButton->mDownImage = Sexy::IMAGE_REANIM_SELECTORSCREEN_MINIGAMES_HIGHLIGHT;
		mMinigameButton->SetColor(ButtonWidget::COLOR_BKG, Color::White);
	}
	if (mPuzzleLocked)
	{
		//mPuzzleButton->mOverImage = Sexy::IMAGE_REANIM_SELECTORSCREEN_PUZZLE_HIGHLIGHT;
		//mPuzzleButton->mDownImage = Sexy::IMAGE_REANIM_SELECTORSCREEN_PUZZLE_HIGHLIGHT;
		mPuzzleButton->SetColor(ButtonWidget::COLOR_BKG, Color(128, 128, 128));
	}
	else
	{
		//mPuzzleButton->mOverImage = Sexy::IMAGE_REANIM_SELECTORSCREEN_PUZZLE_HIGHLIGHT;
		//mPuzzleButton->mDownImage = Sexy::IMAGE_REANIM_SELECTORSCREEN_PUZZLE_HIGHLIGHT;
		mPuzzleButton->SetColor(ButtonWidget::COLOR_BKG, Color::White);
	}
	if (mSurvivalLocked)
	{
		//mSurvivalButton->mOverImage = Sexy::IMAGE_REANIM_SELECTORSCREEN_SURVIVAL_HIGHLIGHT;
		//mSurvivalButton->mDownImage = Sexy::IMAGE_REANIM_SELECTORSCREEN_SURVIVAL_HIGHLIGHT;
		mSurvivalButton->SetColor(ButtonWidget::COLOR_BKG, Color(128, 128, 128));
	}
	else
	{
		//mSurvivalButton->mOverImage = Sexy::IMAGE_REANIM_SELECTORSCREEN_SURVIVAL_HIGHLIGHT;
		//mSurvivalButton->mDownImage = Sexy::IMAGE_REANIM_SELECTORSCREEN_SURVIVAL_HIGHLIGHT;
		mSurvivalButton->SetColor(ButtonWidget::COLOR_BKG, Color::White);
	}

	ReanimatorTrackInstance* aMinigameTrack = &aSelectorReanim->Tracks()[ReanimTracks::SelectorScreen::SelectorScreen_Survival_button];
	ReanimatorTrackInstance* aPuzzleTrack = &aSelectorReanim->Tracks()[ReanimTracks::SelectorScreen::SelectorScreen_Challenges_button];
	ReanimatorTrackInstance* aSurvivalTrack = &aSelectorReanim->Tracks()[ReanimTracks::SelectorScreen::SelectorScreen_ZenGarden_button];
	aMinigameTrack->mTrackColor = mMinigameButton->GetColor(ButtonWidget::COLOR_BKG);
	aPuzzleTrack->mTrackColor = mPuzzleButton->GetColor(ButtonWidget::COLOR_BKG);
	aSurvivalTrack->mTrackColor = mSurvivalButton->GetColor(ButtonWidget::COLOR_BKG);

	if (mShowStartButton)
	{
		// The Adventure/StartAdventure shadow tracks use the same image and are
		// never touched; only swap which button track is visible.
		aSelectorReanim->ApplyLook(ReanimLook::StartButton);
		mAdventureButton->mNormalSprite = &ReanimSprites::StartAdventure;
		mAdventureButton->mOverImage = Sexy::IMAGE_REANIM_SELECTORSCREEN_STARTADVENTURE_HIGHLIGHT;
		mAdventureButton->mDownImage = Sexy::IMAGE_REANIM_SELECTORSCREEN_STARTADVENTURE_HIGHLIGHT;
	}
	else
	{
		aSelectorReanim->ApplyLook(ReanimLook::ContinueButton);
		mAdventureButton->mNormalSprite = nullptr;
		mAdventureButton->mOverImage = Sexy::IMAGE_REANIM_SELECTORSCREEN_ADVENTURE_HIGHLIGHT;
		mAdventureButton->mDownImage = Sexy::IMAGE_REANIM_SELECTORSCREEN_ADVENTURE_HIGHLIGHT;
	}
	mAdventureButton->MarkDirty();
}

//0x44A2E0
// GOTY @Patoke: 0x44D230
void GameSelector::AddTrophySparkle()
{
	TOD_ASSERT(mTrophyParticleID == PARTICLECLUSTERID_NULL);
	mTrophyParticleID = Effects::AddTodParticle(85.0f, 380.0f, BoardDrawPlacement::OnScreen(ScreenDrawPass::LawnTop, 1), ParticleEffect::PARTICLE_TROPHY_SPARKLE, Effects::animations->mVisualTimeNs, 0, ParticleOwner::Object);
}

//0x44A320
// GOTY @Patoke: 0x44D270
void GameSelector::SyncProfile(bool theShowLoading)
{
    ++mProfileRevision;
    if (mWaitingDialog)
        mApp->SexyAppBase::KillDialog(mWaitingDialog);
	if (theShowLoading)
	{
		mLoading = true;

		mApp->DoDialog(Dialogs::DIALOG_MESSAGE, true, ("Loading..."), (""), (""), Dialog::BUTTONS_NONE);
		mApp->DrawDirtyStuff();
		mApp->PreloadForUser();
		mApp->KillDialog(Dialogs::DIALOG_MESSAGE);

		mLoading = false;
	}

	TodParticleCluster* aTrophyParticle = Effects::ParticleTryToGet(mTrophyParticleID);
	if (aTrophyParticle)
	{
		Effects::RemoveParticle(mTrophyParticleID);
	}

	mLevel = 1;
	if (Lawn::playerInfo)
		mLevel = Lawn::playerInfo->mLevel;
	mShowStartButton = true;
	mMinigamesLocked = true;
	mPuzzleLocked = true;
	mSurvivalLocked = true;
	if (Lawn::playerInfo && !mApp->IsIceDemo())
	{
		if (mLevel >= 2)
			mShowStartButton = false;

		if (Lawn::HasFinishedAdventure())
		{
			mMinigamesLocked = false;
			mSurvivalLocked = false;
			mPuzzleLocked = false;
			mShowStartButton = false;
		}

		if (Lawn::playerInfo->mHasUnlockedMinigames)
			mMinigamesLocked = false;
		if (Lawn::playerInfo->mHasUnlockedPuzzleMode)
			mPuzzleLocked = false;
		if (Lawn::playerInfo->mHasUnlockedSurvivalMode)
			mSurvivalLocked = false;

		if (mApp->IsTrialStageLocked())
		{
			mPuzzleLocked = true;
			mSurvivalLocked = true;
		}
	}

	// Resolve once when refreshing the menu; profile unlock flags stay untouched.
	if (mApp->mUnlockAllLevels)
		mMinigamesLocked = mPuzzleLocked = mSurvivalLocked = false;

	if (Lawn::HasFinishedAdventure() && !mApp->IsTrialStageLocked())
		mHasTrophy = true;
	else
		mHasTrophy = false;
	if (mHasTrophy && mSelectorState != SelectorAnimState::SELECTOR_OPEN)
		AddTrophySparkle();

	SyncButtons();
	AlmanacInitForPlayer();
	Board::sShownMoreSunTutorial = false;
	ReportAchievement::AchievementInitForPlayer(this); // @Patoke: add call
}

//0x44A650
// GOTY @Patoke: 0x44D700
void GameSelector::Draw(Graphics* g)
{
	if (mApp->GetDialog(Dialogs::DIALOG_STORE) || mApp->GetDialog(Dialogs::DIALOG_ALMANAC))
		return;

    Graphics sky(*g);
    sky.TranslateF(-mX - mDrawOffsetX, 0);
    sky.ClipRect(-int(SELECTOR_LEFT_ART_EXTENSION), 0,
        BOARD_WIDTH + int(SELECTOR_LEFT_ART_EXTENSION * 2), BOARD_HEIGHT);
    Effects::ReanimationGet(mSelectorReanimID)->DrawRanges(&sky, ReanimRanges::SelectorScreen::Sky);
    for (auto cloud : mCloudReanimID)
        Effects::ReanimationGet(cloud)->Draw(&sky);


    Graphics menu(*g);
    menu.ClipRect(int(SELECTOR_MAIN_PAGE_X - SELECTOR_LEFT_ART_EXTENSION), 0,
        BOARD_WIDTH + int(SELECTOR_LEFT_ART_EXTENSION * 2), BOARD_HEIGHT);
    // DrawAll still visits the visible page's children after this returns.
    // Avoid walking all menu animation tracks when the page is fully offscreen.
    if (menu.mClipRect.mWidth <= 0 || menu.mClipRect.mHeight <= 0)
        return;
    g = &menu;
    Reanimation* aSelectorReanim = Effects::ReanimationGet(mSelectorReanimID);
	// The original 1073 does not paint a black backdrop here. At rest the page
	// artwork fully covers the viewport, so the fill only exposes black through
	// any hole; it was only masking slide ghosting in earlier port builds.
	// Keep the page opaque and let the artwork do the clearing, like the
	// original.
	// {
	// 	GraphicsAutoState aState(g);
	// 	g->SetColor(Color::Black);
	// 	g->FillRect(-mX, -mY, mApp->mWidth, mApp->mHeight);
	// }

	// @Patoke: decided to manually inline these methods as i cannot be arsed to figure out what the name of the 2 functions called in here are
	// GOTY @Patoke: 0x44FD20
	const float aMenuTransX = g->mTransX;
	g->mTransX = aMenuTransX + 800;

	aSelectorReanim->DrawRanges(g, ReanimRanges::SelectorScreen::Menu);

	g->mTransX = aMenuTransX;
	if (mSelectorState == SelectorAnimState::SELECTOR_OPEN)
	{
		int aBGIdx = ReanimTracks::SelectorScreen::SelectorScreen_BG_Right;
		ReanimatorTransform aTransform;
		aSelectorReanim->GetCurrentTransform(aBGIdx, &aTransform);
		float aFractionalOffsetX = fmod(aTransform.mTransX, 1.0f);
		float aFractionalOffsetY = fmod(aTransform.mTransY, 1.0f);
		g->DrawImageF(
			mOptionsButton->mButtonImage,
			mOptionsButton->mX + mOptionsButton->mButtonOffsetX + aFractionalOffsetX,
			mOptionsButton->mY + mOptionsButton->mButtonOffsetY + aFractionalOffsetY
		);
		g->DrawImageF(
			mQuitButton->mButtonImage,
			mQuitButton->mX + mQuitButton->mButtonOffsetX + aFractionalOffsetX,
			mQuitButton->mY + mQuitButton->mButtonOffsetY + aFractionalOffsetY
		);
		g->DrawImageF(
			mHelpButton->mButtonImage, 
			mHelpButton->mX + mHelpButton->mButtonOffsetX + aFractionalOffsetX, 
			mHelpButton->mY + mHelpButton->mButtonOffsetY + aFractionalOffsetY
		);
	}

	if (Lawn::playerInfo && Lawn::playerInfo->mName.size() &&
		mSelectorState != SelectorAnimState::SELECTOR_OPEN && mSelectorState != SelectorAnimState::SELECTOR_NEW_USER)
	{
		SexyString aWelcomeStr = Lawn::playerInfo->mName + ('!');

		int aSignIdx = ReanimTracks::SelectorScreen::woodsign1;
		SexyTransform2D aOverlayMatrix;
		aSelectorReanim->GetAttachmentOverlayMatrix(aSignIdx, aOverlayMatrix);
		float aStringWidth = Sexy::FONT_BRIANNETOD16->StringWidth(aWelcomeStr);
		SexyTransform2D aOffsetMatrix;
		aOffsetMatrix.Translate(
			SELECTOR_MAIN_PAGE_X + 170.5f - (int)(aStringWidth * 0.5f) + mX,
			102.5f + mY);
        SexyTransform2D aWelcomeMatrix = aOverlayMatrix * aOffsetMatrix;
        aWelcomeMatrix.m02 += g->mTransX - mX;
        aWelcomeMatrix.m12 += g->mTransY - mY;
		TodDrawStringMatrix(g, Sexy::FONT_BRIANNETOD16, aWelcomeMatrix, aWelcomeStr, Color(255, 245, 200));

	}

}

//0x44AB50
// GOTY @Patoke: 0x44D750
void GameSelector::DrawOverlay(Graphics* g)
{
    Graphics menu(*g);
    menu.ClipRect(-int(SELECTOR_LEFT_ART_EXTENSION), 0,
        BOARD_WIDTH + int(SELECTOR_LEFT_ART_EXTENSION * 2), BOARD_HEIGHT);
    if (menu.mClipRect.mWidth <= 0 || menu.mClipRect.mHeight <= 0)
        return;
    g = &menu;
	if (Lawn::playerInfo == nullptr)
		return;

	if (!mApp->IsIceDemo() && !mShowStartButton)
	{
		int aOffsetX, aOffsetY;
		if (mAdventureButton->mIsDown && mAdventureButton->mIsOver)
		{
			aOffsetX = 1;
			aOffsetY = 1;
		}
		else
		{
			aOffsetX = 0;
			aOffsetY = 0;
		}

		Reanimation* aSelectorReanim = Effects::ReanimationGet(mSelectorReanimID);
		int aRightIdx = ReanimTracks::SelectorScreen::SelectorScreen_BG_Right;
		ReanimatorTransform aTransform;
		aSelectorReanim->GetCurrentTransform(aRightIdx, &aTransform);
		float aTransAreaX = aTransform.mTransX + aOffsetX;
		float aTransAreaY = aTransform.mTransY + aOffsetY;
		float aTransSubX = aTransAreaX;
		float aTransSubY = aTransAreaY;

		int aStage = ClampInt((mLevel - 1) / 10 + 1, 1, 6);  // 大关
		int aSub = mLevel - (aStage - 1) * 10;  // 小关
		if (mApp->IsTrialStageLocked() && (mLevel >= 25 || Lawn::HasFinishedAdventure()))
		{
			aStage = 3;
			aSub = 4;
		}
		else
		{
			if (aStage == 1)
			{
				aTransAreaY += 1.0f;
			}
			else if (aStage == 4)
			{
				aTransAreaX -= 1.0f;
			}
			if (aSub == 3)
			{
				aTransSubX -= 1.0f;
			}
		}

		g->mColorizeImages = true;
		g->mColor = mAdventureButton->mColors[ButtonWidget::COLOR_BKG];
		// @Patoke: changed positions for GOTY adventure icon
		TodDrawImageRectF(g, Sexy::IMAGE_SELECTORSCREEN_LEVELNUMBERS, aTransAreaX + 486.0f, aTransAreaY + 47.f, Rect(aStage * 12, 0, 12, 17));  // 绘制大关数
		if (aSub < 10)
		{
			TodDrawImageRectF(g, Sexy::IMAGE_SELECTORSCREEN_LEVELNUMBERS, aTransSubX + 509.f, aTransSubY + 50.f, Rect(aSub * 12, 0, 12, 17));
		}
		else if (aSub == 10)
		{
			TodDrawImageRectF(g, Sexy::IMAGE_SELECTORSCREEN_LEVELNUMBERS, aTransSubX + 509.f, aTransSubY + 50.f, Rect(12, 0, 12, 17));
			TodDrawImageRectF(g, Sexy::IMAGE_SELECTORSCREEN_LEVELNUMBERS, aTransSubX + 518.f, aTransSubY + 51.f, Rect(0, 0, 12, 17));
		}
		g->mColorizeImages = false;
	}

	if (mZenGardenButton->mVisible && Lawn::zenGarden->PlantsNeedWater())
	{
		// The button is positioned in selector coordinates. Draw in overlay coordinates.
		const int aButtonX = mZenGardenButton->mX - mOverlayWidget->mX;
		const int aButtonY = mZenGardenButton->mY - mOverlayWidget->mY;
		g->DrawImage(Sexy::IMAGE_PLANTSPEECHBUBBLE, aButtonX + 106, aButtonY + 36);
		g->DrawImage(Sexy::IMAGE_WATERDROP, aButtonX + 123, aButtonY + 45);
	}

	Reanimation* aHandReanim = Effects::ReanimationTryToGet(mHandReanimID);
	if (aHandReanim)
	{
		g->SetClipRect(0, 0, BOARD_WIDTH, BOARD_HEIGHT - 40);
		aHandReanim->Draw(g);
		g->ClearClipRect();
	}

    // Leaves share the selector overlay's frame, including its page slide.
	Reanimation* aLeafReanim = Effects::ReanimationTryToGet(mLeafReanimID);
	if (aLeafReanim)
	{
		aLeafReanim->Draw(g);
	}
	for (auto id : mFlowerReanimID)
		if (auto* flower = Effects::ReanimationTryToGet(id))
			flower->Draw(g);

	if (mApp->mBetaValidate)
	{
		g->mFont = Sexy::FONT_BRIANNETOD16;
		g->mColor = Color(200, 200, 200);

		if (gIsPartnerBuild)
			g->DrawString(("PRESS/PARTNER PREVIEW BUILD: DO NOT DISTRIBUTE"), 27, 594);
		else
			g->DrawString(("BETA BUILD: DO NOT DISTRIBUTE"), 27, 594);
	}

	// @Minerscale: Trophy needs to draw in the DrawOverlay
	Reanimation* aSelectorReanim = Effects::ReanimationGet(mSelectorReanimID);

	int aLeftIdx = ReanimTracks::SelectorScreen::SelectorScreen_BG_Left;
	ReanimatorTransform aTransformLeft;
	aSelectorReanim->GetCurrentTransform(aLeftIdx, &aTransformLeft);
    aTransformLeft.mTransX += SELECTOR_LEFT_ART_EXTENSION;
	if (mHasTrophy)
	{
		// @Patoke: updated pos to match GOTY
		if (mApp->EarnedGoldTrophy())
			TodDrawImageRectF(g, Sexy::IMAGE_SUNFLOWER_TROPHY, aTransformLeft.mTransX + 12.f, aTransformLeft.mTransY + 345.f, Rect(157, 0, 157, 269));
		else
			TodDrawImageRectF(g, Sexy::IMAGE_SUNFLOWER_TROPHY, aTransformLeft.mTransX + 12.f, aTransformLeft.mTransY + 345.f, Rect(0, 0, 157, 269));
		
		TodParticleCluster* aTrophyParticle = Effects::ParticleTryToGet(mTrophyParticleID);
		if (aTrophyParticle)
			aTrophyParticle->Draw(g, Effects::animations->mVisualTimeNs);
	}

	mToolTip->Draw(g);
}

//0x44B0D0
// GOTY @Patoke: 0x44DE6D
void GameSelector::TouchBegan(const TouchEvent& event)
{
    mTrophyTouchPinned=mHasTrophy && Rect(50,250,85,225).Contains(
        event.x-int(SELECTOR_MAIN_PAGE_X),event.y);
    Widget::TouchBegan(event);
}

void GameSelector::UpdateTooltip()
{
	if (!Lawn::HasFinishedAdventure() || mApp->GetDialog(Dialogs::DIALOG_MESSAGE))
	{
		mToolTip->Hide();
		return;
	}

	if (mHasTrophy)
	{
        const auto& manager=*mApp->mWidgetManager;
        const auto origin=mOverlayWidget->GetAbsPos();
        const Rect trophy(50,250,85,225);
        const bool show=mTrophyTouchPinned || (manager.mMouseHoverEnabled && trophy.Contains(
            manager.mLastMouseX-origin.mX,manager.mLastMouseY-origin.mY));
		if (show)
		{
			if (mApp->EarnedGoldTrophy())
			{
				mToolTip->Show(LawnApp::Pluralize(Lawn::playerInfo->mFinishedAdventure, gStr.GOLD_SUNFLOWER_TOOLTIP.c_str(), gStr.GOLD_SUNFLOWER_TOOLTIP_PLURAL.c_str()));
				mToolTip->mX = 32;
				mToolTip->mY = 510;
			}
			else
			{
				mToolTip->Show(gStr.SILVER_SUNFLOWER_TOOLTIP);
				mToolTip->mX = 20;
				mToolTip->mY = 495;
			}

			return;
		}
	}

	mToolTip->Hide();
}

//0x44B2A0
// GOTY @Patoke: 0x44E030
void GameSelector::Update()
{
	const auto previousNs = mWidgetTimeNs;
	Widget::Update();
	MarkDirty();
	UpdateTooltip();

	if (mSlideCounter.Pending(previousNs)) {
		const float aNewX = TodAnimateCurveNs(750'000'000, 0, mSlideCounter.Remaining(previousNs), float(mStartX), float(mDestX), Curves::EaseInOut);
		const float aNewY = TodAnimateCurveNs(750'000'000, 0, mSlideCounter.Remaining(previousNs), float(mStartY), float(mDestY), Curves::EaseInOut);
		MoveF(aNewX, aNewY);

        if (mSlideCounter.Due(mWidgetTimeNs)) {
            Move(mDestX, mDestY);
        }
	}

	Lawn::zenGarden->UpdatePlantNeeds();

    if (mTrophyParticleID != PARTICLECLUSTERID_NULL)
        Effects::particles->UpdateOwned(mTrophyParticleID,
            Effects::animations->mVisualTimeNs, Sexy::gUpdateIntervalNs);

	if (mStartingGame && mWaitingDialog)
		mStartGameEndNs = Sexy::Deadline::Add(mStartGameEndNs, mWidgetTimeNs - previousNs);
	if (mStartingGame && !mWaitingDialog)
	{
		if (mWidgetTimeNs > mStartGameEndNs)
		{
			SelectorModalSession aTransition(*this);
			mApp->KillGameSelector();

			if (mApp->IsIceDemo())
			{
				mApp->PreNewGame(GameMode::GAMEMODE_LIMBO_ICE, false);
				return;
			}
			if (Lawn::IsFirstTimeAdventureMode() && mLevel == 1 && !mApp->SaveFileExists())
			{
				mApp->PreNewGame(GameMode::GAMEMODE_INTRO, false);
				return;
			}
			if (Lawn::playerInfo->mNeedsMagicTacoReward && mLevel == 35)
			{
				StoreScreen* aStore = mApp->ShowStoreScreen();
				aStore->SetupForIntro(601);
				const int aResult = WaitForSelectorDialog(aStore);
				if (aTransition.IsRetiredTransition())
				{
					if (aResult == Dialog::ID_YES)
						mApp->PreNewGame(GameMode::GAMEMODE_ADVENTURE, false);
					else
						mApp->ShowGameSelector();
				}
				return;
			}
			if (ShouldDoZenTuturialBeforeAdventure())
			{
				mApp->PreNewGame(GameMode::GAMEMODE_LIMBO_ZEN_GARDEN, false);
				Lawn::zenGarden->SetupForZenTutorial();
				return;
			}
			mApp->PreNewGame(GameMode::GAMEMODE_ADVENTURE, true);
			return;
		}

		const auto startNs = mStartGameEndNs - Sexy::TicksToNs(450);
		const auto blinkNs = (mWidgetTimeNs - startNs) % Sexy::TicksToNs(20);
		mAdventureButton->SetColor(ButtonWidget::COLOR_BKG, blinkNs < Sexy::TicksToNs(10) ? Color(80, 80, 80) : Color::White);
		if (Sexy::CrossedTimeNs(previousNs, mWidgetTimeNs, startNs + Sexy::TicksToNs(125)))
			mApp->PlaySample(Sexy::SOUND_EVILLAUGH);
	}

	Reanimation* aSelectorReanim = Effects::ReanimationGet(mSelectorReanimID);
	switch (mSelectorState)
	{
	case SelectorAnimState::SELECTOR_OPEN:
		if (mWidgetManager)
			mWidgetManager->RehupMouse();
		if (aSelectorReanim->mLoopCount > 0)
		{
			aSelectorReanim->ApplyLook(ReanimLook::MenuTransition);
			mAdventureButton->mBtnNoDraw = false;
			mMinigameButton->mBtnNoDraw = false;
			mPuzzleButton->mBtnNoDraw = false;
			mSurvivalButton->mBtnNoDraw = false;
			mZenGardenButton->mBtnNoDraw = false;
			mHelpButton->mBtnNoDraw = false;
			mOptionsButton->mBtnNoDraw = false;
			mQuitButton->mBtnNoDraw = false;
			mAchievementsButton->mBtnNoDraw = false;
			mAdventureButton->mMouseVisible = true;
			mMinigameButton->mMouseVisible = true;
			mPuzzleButton->mMouseVisible = true;
			mSurvivalButton->mMouseVisible = true;
			mZenGardenButton->mMouseVisible = true;
			mHelpButton->mMouseVisible = true;
			mOptionsButton->mMouseVisible = true;
			mQuitButton->mMouseVisible = true;
			mStoreButton->mMouseVisible = true;
			mAlmanacButton->mMouseVisible = true;
			mChangeUserButton->mMouseVisible = true;
			mAchievementsButton->mMouseVisible = true;

			if (Lawn::playerInfo == nullptr)
			{
				mApp->DoCreateUserDialog();
				if (gIsPartnerBuild)
					AddPreviewProfiles();

				mSelectorState = SelectorAnimState::SELECTOR_NEW_USER;
			}
			else
			{
				aSelectorReanim->PlayReanim(ReanimActions::SelectorScreen::anim_sign, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 30.0f);
				mSelectorState = SelectorAnimState::SELECTOR_IDLE;
			}

			if (mHasTrophy)
				AddTrophySparkle();

			if (Lawn::playerInfo && Lawn::playerInfo->mNeedsMessageOnGameSelector && !mWaitingDialog)
			{
				SelectorModalSession aSession(*this);
				Lawn::playerInfo->mNeedsMessageOnGameSelector = 0;
				mApp->WriteCurrentUserConfig();
				SelectorMessageBox(
					Dialogs::DIALOG_MESSAGE, 
					gStr.ADVENTURE_COMPLETE_HEADER.c_str(), 
					gStr.ADVENTURE_COMPLETE_BODY.c_str(), 
					gStr.DIALOG_BUTTON_OK.c_str(), 
					(""), 
					Dialog::BUTTONS_FOOTER
				);
				if (!aSession.IsCurrent())
					return;
			}
		}
		break;
	case SelectorAnimState::SELECTOR_NEW_USER:
		if (mApp->GetDialog(Dialogs::DIALOG_CREATEUSER) == nullptr)
		{
			aSelectorReanim->PlayReanim(ReanimActions::SelectorScreen::anim_sign, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 30.0f);
			mSelectorState = SelectorAnimState::SELECTOR_SHOW_SIGN;
		}
		break;
	case SelectorAnimState::SELECTOR_SHOW_SIGN:
		if (aSelectorReanim->mLoopCount > 0)
			mSelectorState = SelectorAnimState::SELECTOR_IDLE;
		break;
	case SelectorAnimState::SELECTOR_IDLE:
		break;
	}

	for (int i = 0; i < 6; i++)
	{
		Reanimation* aCloudReanim = Effects::ReanimationGet(mCloudReanimID[i]);
		if (mCloudCounter[i].mEndNs > 0)
		{
			if (mCloudCounter[i].Due(mWidgetTimeNs))
			{
				mCloudCounter[i].mEndNs = 0;
				aCloudReanim->mLoopCount = 0;
				aCloudReanim->Seek(0);
				aCloudReanim->ApplyRate(0.5f);
			}
		}
		else if (aCloudReanim->mLoopCount > 0)
			mCloudCounter[i].Arm(mWidgetTimeNs, RandRangeInt(2000, 4000));
	}
	if (aSelectorReanim->UpdateAt(Effects::animations->mVisualTimeNs, Sexy::gUpdateIntervalNs))
	{
		Effects::ReleaseOwnedReanimation(mSelectorReanimID);
		return;
	}

	Reanimation* aLeafReanim = Effects::ReanimationGet(mLeafReanimID);
	if (aLeafReanim->UpdateAt(Effects::animations->mVisualTimeNs, Sexy::gUpdateIntervalNs))
	{
		Effects::ReleaseOwnedReanimation(mLeafReanimID);
		return;
	}
	int aLeafTrackIndex = ReanimTracks::SelectorScreen::SelectorScreen_BG_Right;
	ReanimatorTransform aLeafTransform;
	aSelectorReanim->GetCurrentTransform(aLeafTrackIndex, &aLeafTransform);
	aLeafReanim->mOverlayMatrix.m02 = aLeafTransform.mTransX - 71.0f;
	aLeafReanim->mOverlayMatrix.m12 = aLeafTransform.mTransY - 41.0f;
	if (mLeafCounter.Due(mWidgetTimeNs))
	{
		float aRate = RandRangeFloat(3.0f, 12.0f);
		aLeafReanim->PlayReanim(ReanimActions::SelectorScreen::anim_grass, ReanimLoopType::REANIM_LOOP, 200ms, aRate);
		mLeafCounter.Arm(mWidgetTimeNs, RandRangeInt(200, 400));
	}

	for (int i = 0; i < 6; i++)
		if (Effects::ReanimationGet(mCloudReanimID[i])->UpdateAt(Effects::animations->mVisualTimeNs, Sexy::gUpdateIntervalNs))
			Effects::ReleaseOwnedReanimation(mCloudReanimID[i]);
	Reanimation* aHandReanim = Effects::ReanimationTryToGet(mHandReanimID);
	if (aHandReanim && aHandReanim->UpdateAt(Effects::animations->mVisualTimeNs, Sexy::gUpdateIntervalNs))
		Effects::ReleaseOwnedReanimation(mHandReanimID);

	TrackButton(mAdventureButton, mShowStartButton ? ReanimTracks::SelectorScreen::SelectorScreen_StartAdventure_button : ReanimTracks::SelectorScreen::SelectorScreen_Adventure_button, SELECTOR_MAIN_PAGE_X, 0.0f);
	TrackButton(mMinigameButton, ReanimTracks::SelectorScreen::SelectorScreen_Survival_button, SELECTOR_MAIN_PAGE_X, 0.0f);
	TrackButton(mPuzzleButton, ReanimTracks::SelectorScreen::SelectorScreen_Challenges_button, SELECTOR_MAIN_PAGE_X, 0.0f);
	TrackButton(mSurvivalButton, ReanimTracks::SelectorScreen::SelectorScreen_ZenGarden_button, SELECTOR_MAIN_PAGE_X, 0.0f);
	TrackButton(mZenGardenButton, ReanimTracks::SelectorScreen::SelectorScreen_BG_Right, SELECTOR_MAIN_PAGE_X + 100.0f, 360.0f);
	TrackButton(mOptionsButton, ReanimTracks::SelectorScreen::SelectorScreen_BG_Right, SELECTOR_MAIN_PAGE_X + 494.0f, 434.0f);
	TrackButton(mQuitButton, ReanimTracks::SelectorScreen::SelectorScreen_BG_Right, SELECTOR_MAIN_PAGE_X + 644.0f, 469.0f);
	TrackButton(mHelpButton, ReanimTracks::SelectorScreen::SelectorScreen_BG_Right, SELECTOR_MAIN_PAGE_X + 576.0f, 458.0f);
	TrackButton(mAlmanacButton, ReanimTracks::SelectorScreen::SelectorScreen_BG_Right, SELECTOR_MAIN_PAGE_X + 256.0f, 387.0f);
	TrackButton(mStoreButton, ReanimTracks::SelectorScreen::SelectorScreen_BG_Right, SELECTOR_MAIN_PAGE_X + 334.0f, 441.0f);
	TrackButton(mChangeUserButton, ReanimTracks::SelectorScreen::woodsign2, SELECTOR_MAIN_PAGE_X + 24.0f, 10.0f);
	TrackButton(mAchievementsButton, ReanimTracks::SelectorScreen::SelectorScreen_BG_Left,
        SELECTOR_MAIN_PAGE_X + SELECTOR_LEFT_ART_EXTENSION + 20.0f, 480.0f);
	aSelectorReanim->SetVariantOptionAt(ReanimTracks::SelectorScreen::woodsign2, (mChangeUserButton->mIsOver || mChangeUserButton->mIsDown)
		? ReanimOptions::SelectorScreen::woodsign2::SELECTORSCREEN_WOODSIGN2_PRESS : 0);
}

//0x44BB20
// GOTY @Patoke: 0x44EA40
void GameSelector::TrackButton(DialogButton* theButton, int aTrackIndex, float theOffsetX, float theOffsetY)
{
	Reanimation* aSelectorReanim = Effects::ReanimationGet(mSelectorReanimID);
	ReanimatorTransform aTransform;
	aSelectorReanim->GetCurrentTransform(aTrackIndex, &aTransform);
	
	theButton->mX = (int)(aTransform.mTransX + theOffsetX);
	theButton->mY = (int)(aTransform.mTransY + theOffsetY);
}

//0x44BBC0
void GameSelector::AddedToManager(WidgetManager* theWidgetManager)
{
	Widget::AddedToManager(theWidgetManager);
	Move(-800, 0);
}

void GameSelector::ReleaseEffects()
{
	if (!Effects::animations)
		return;

	// The flowers belong to the right background track. The overlay only
	// borrows their slots for drawing and click handling.
	for (auto& flower : mFlowerReanimID)
		flower = REANIMATIONID_NULL;
	Effects::ReleaseOwnedReanimation(mSelectorReanimID);
	for (auto& cloud : mCloudReanimID)
		Effects::ReleaseOwnedReanimation(cloud);
	Effects::ReleaseOwnedReanimation(mLeafReanimID);
	Effects::ReleaseOwnedReanimation(mHandReanimID);
	Effects::RemoveParticle(mTrophyParticleID);
}

//0x44BCA0
void GameSelector::RemovedFromManager(WidgetManager* theWidgetManager)
{
    if (mWaitingDialog)
    {
        // WidgetRemovedHelper has already removed this selector from the
        // modal focus stack. Do not let LawnApp's ordinary last-dialog
        // fallback focus the selector again halfway through its removal.
        mWaitingDialog->mRestoreFocusFromModalStack = true;
        mApp->SexyAppBase::KillDialog(mWaitingDialog);
    }
	// SafeDeleteWidget may run after the next screen has reused these slots.
	ReleaseEffects();
	Widget::RemovedFromManager(theWidgetManager);
}

//0x44BD80
void GameSelector::OrderInManagerChanged()
{
}

//0x44BE60
// GOTY @Patoke: 0x44EB11
void GameSelector::KeyDown(KeyCode theKey)
{
	if (Cheats::konamiCheck->Check(theKey))
	{
		Lawn::PlayFoley(FoleyType::FOLEY_DROP);
		return;
	}
	if (Cheats::mustacheCheck->Check(theKey) || Cheats::moustacheCheck->Check(theKey))
	{
		Lawn::PlayFoley(FoleyType::FOLEY_POLEVAULT);
		Cheats::mustacheMode = !Cheats::mustacheMode;
		ReportAchievement::GiveAchievement(mApp, MustacheMode, false);
		return;
	}
	if (Cheats::superMowerCheck->Check(theKey) || Cheats::superMowerCheck2->Check(theKey))
	{
		Lawn::PlayFoley(FoleyType::FOLEY_ZAMBONI);
		Cheats::superMowerMode = !Cheats::superMowerMode;
		return;
	}
	if (Cheats::futureCheck->Check(theKey))
	{
		mApp->PlaySample(Sexy::SOUND_BOING);
		Cheats::futureMode = !Cheats::futureMode;
		return;
	}
	if (Cheats::pinataCheck->Check(theKey))
	{
		if (mApp->CanDoPinataMode())
		{
			Lawn::PlayFoley(FoleyType::FOLEY_JUICY);
			Cheats::pinataMode = !Cheats::pinataMode;
			return;
		}
		else
		{
			mApp->PlaySample(Sexy::SOUND_BUZZER);
			return;
		}
	}
	if (Cheats::danceCheck->Check(theKey))
	{
		if (mApp->CanDoDanceMode())
		{
			Lawn::PlayFoley(FoleyType::FOLEY_DANCER);
			Cheats::danceMode = !Cheats::danceMode;
			return;
		}
		else
		{
			mApp->PlaySample(Sexy::SOUND_BUZZER);
			return;
		}
	}
	if (Cheats::daisyCheck->Check(theKey))
	{
		if (mApp->CanDoDaisyMode())
		{
			mApp->PlaySample(Sexy::SOUND_LOADINGBAR_FLOWER);
			Cheats::daisyMode = !Cheats::daisyMode;
			return;
		}
		else
		{
			mApp->PlaySample(Sexy::SOUND_BUZZER);
			return;
		}
	}
	if (Cheats::sukhbirCheck->Check(theKey))
	{
		mApp->PlaySample(Sexy::SOUND_SUKHBIR);
		Cheats::sukhbirMode = !Cheats::sukhbirMode;
		return;
	}
}

//0x44C200
// GOTY @Patoke: 0x44EEE0
void GameSelector::KeyChar(char theChar)
{
	if (mStartingGame)
		return;

	if ((gIsPartnerBuild || mApp->mDebugKeysEnabled) && theChar == 'u' && Lawn::playerInfo)
	{
		TodTraceAndLog(("Selector cheat key '%c'"), theChar);

		Lawn::playerInfo->mFinishedAdventure = 2;
		Lawn::playerInfo->AddCoins(50000);
		Lawn::playerInfo->mHasUsedCheatKeys = true;
		Lawn::playerInfo->mHasUnlockedMinigames = true;
		Lawn::playerInfo->mHasUnlockedPuzzleMode = true;
		Lawn::playerInfo->mHasUnlockedSurvivalMode = true;

		// 1073 原式 records[i-1]=20（i=1..100）在 v1 下=槽位 mode-1 全刷；v13
		// 直下标后槽位=枚举值本身，且死槽（>TREE 的 73..99）必须保持零——
		// 严格转换器会拒非零死槽。范围收至真实模式并按直下标写。
		for (int i = 1; i <= (int)GameMode::GAMEMODE_TREE_OF_WISDOM; i++)
			if (i != (int)GameMode::GAMEMODE_TREE_OF_WISDOM && i != (int)GameMode::GAMEMODE_SCARY_POTTER_ENDLESS &&
				i != (int)GameMode::GAMEMODE_PUZZLE_I_ZOMBIE_ENDLESS && i != (int)GameMode::GAMEMODE_SURVIVAL_ENDLESS_STAGE_3)
				Lawn::playerInfo->mChallengeRecords[i] = 20;
		SyncProfile(true);

		mApp->EraseFile(GetSavedGameName(GameMode::GAMEMODE_ADVENTURE, Lawn::playerInfo->mId));
	}

	if (mApp->mDebugKeysEnabled)
	{
		TodTraceAndLog(("Selector cheat key '%c'"), theChar);
		if (theChar == 'c' || theChar == 'C')
		{
			mMinigamesLocked = false;
			mPuzzleLocked = false;
			mSurvivalLocked = false;
			SyncButtons();
		}
	}
}

//0x44C360
// GOTY @Patoke: 0x44F040
void GameSelector::MouseDown(int x, int y, int theClickCount)
{
    if(!Rect(50,250,85,225).Contains(x-int(SELECTOR_MAIN_PAGE_X),y))mTrophyTouchPinned=false;
	(void)theClickCount;
	for (int i = 0; i < 3; i++)
	{
		Reanimation* aFlowerReanim = Effects::ReanimationTryToGet(mFlowerReanimID[i]);
		if (aFlowerReanim && aFlowerReanim->mAnimRate <= 0.0f && Distance2D(x, y, gFlowerCenter[i][0], gFlowerCenter[i][1]) < 20.0f)
		{
			aFlowerReanim->ApplyRate(24.0f);
			Lawn::PlayFoley(FoleyType::FOLEY_LIMBS_POP);
		}
	}

	if (Cheats::todCheatKeys && mStartingGame && mWidgetTimeNs < mStartGameEndNs)
		mStartGameEndNs = mWidgetTimeNs;
}

//0x44C4C0
// GOTY @Patoke: 0x44F1A0
void GameSelector::ButtonMouseEnter(int theId)
{
	if ((theId == GameSelector::GameSelector_Minigame && mMinigamesLocked) ||
		(theId == GameSelector::GameSelector_Puzzle && mPuzzleLocked) ||
		(theId == GameSelector::GameSelector_Survival && mSurvivalLocked))
		return;

	Lawn::PlayFoley(FoleyType::FOLEY_BLEEP);
}

//0x44C540
// GOTY @Patoke: 0x44F220
void GameSelector::ButtonPress(int theId)
{
    mTrophyTouchPinned=false;
	if (theId == GameSelector::GameSelector_Adventure || theId == GameSelector::GameSelector_Minigame ||
		theId == GameSelector::GameSelector_Puzzle || theId == GameSelector::GameSelector_Survival)
		mApp->PlaySample(Sexy::SOUND_GRAVEBUTTON);
	else
		mApp->PlaySample(Sexy::SOUND_TAP);
}

//0x44C590
// GOTY @Patoke: 0x44F270
void GameSelector::ClickedAdventure()
{
    if (mWaitingDialog)
        return;
    SelectorModalSession aSession(*this);
    if (!aSession.IsCurrent())
        return;
	if (mApp->IsTrialStageLocked() && (mLevel >= 25 || Lawn::HasFinishedAdventure()))
	{
		if (SelectorMessageBox(
			Dialogs::DIALOG_MESSAGE,
			gStr.REPLAY_LEVEL_HEADER.c_str(),
			gStr.REPLAY_LEVEL_BODY.c_str(),
			gStr.DIALOG_BUTTON_YES.c_str(),
			gStr.DIALOG_BUTTON_NO.c_str(),
			Dialog::BUTTONS_YES_NO) != Dialog::ID_YES || !aSession.IsCurrent())
			return;

		Lawn::playerInfo->mLevel = 24;
		Lawn::playerInfo->mFinishedAdventure = 0;
		mApp->EraseFile(GetSavedGameName(GameMode::GAMEMODE_ADVENTURE, Lawn::playerInfo->mId));
	}

	Lawn::music->StopAllMusic();
	mApp->PlaySample(Sexy::SOUND_LOSEMUSIC);
	mStartingGame = true;
	mStartGameEndNs = Sexy::Deadline::Add(mWidgetTimeNs, Sexy::TicksToNs(450));
	mAdventureButton->SetDisabled(true);
	mMinigameButton->SetDisabled(true);
	mPuzzleButton->SetDisabled(true);
	mOptionsButton->SetDisabled(true);
	mQuitButton->SetDisabled(true);
	mHelpButton->SetDisabled(true);
	mChangeUserButton->SetDisabled(true);
	mStoreButton->SetDisabled(true);
	mAlmanacButton->SetDisabled(true);
	mSurvivalButton->SetDisabled(true);
	mZenGardenButton->SetDisabled(true);
	mAchievementsButton->SetDisabled(true);

	Reanimation* aHandReanim = Effects::NewReanimationPtr(-70.0f, 10.0f, BoardDrawPlacement::BeforeBackdrop(), ReanimationType::REANIM_ZOMBIE_HAND, Effects::animations->mVisualTimeNs);
	aHandReanim->ChangeLoopType(ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD);
	mHandReanimID = Effects::ReanimationGetID(aHandReanim);
	aHandReanim->mReanimationHolder->InsertIndependent(mHandReanimID);
	Lawn::PlayFoley(FoleyType::FOLEY_DIRT_RISE);
    for (const auto rocks : ReanimRanges::Zombie_hand::Rocks)
        for (int i = rocks.begin; i < rocks.end; ++i)
            aHandReanim->Tracks()[i].mIgnoreClipRect = true;
}

//0x44C890
// GOTY @Patoke: 0x44F590
bool GameSelector::ShouldDoZenTuturialBeforeAdventure()
{
	return !Lawn::HasFinishedAdventure() && Lawn::playerInfo->mLevel == 45 && Lawn::playerInfo->mNumPottedPlants == 0;
}

//0x44C8C0
// GOTY @Patoke: 0x44F5C0
void GameSelector::ButtonDepress(int theId)
{
    // 1073 0044F5C3: ButtonListener's this is selector+0xA0; +0xB4
    // is mSlideCounter(+0x154). SlideTo itself remains retargetable.
    if (mSlideCounter.Pending(mWidgetTimeNs) || mWaitingDialog)
        return;
    SelectorModalSession aSession(*this);
    if (!aSession.IsCurrent())
        return;
	if (theId == GameSelector::GameSelector_Minigame && mMinigamesLocked)
	{
		SelectorMessageBox(Dialogs::DIALOG_MESSAGE, gStr.MODE_LOCKED.c_str(), gStr.MINIGAME_LOCKED_MESSAGE.c_str(), gStr.DIALOG_BUTTON_OK.c_str(), (""), Dialog::BUTTONS_FOOTER);
		return;
	}
	if (theId == GameSelector::GameSelector_Puzzle && mPuzzleLocked)
	{
		SelectorMessageBox(Dialogs::DIALOG_MESSAGE, gStr.MODE_LOCKED.c_str(), gStr.PUZZLE_LOCKED_MESSAGE.c_str(), gStr.DIALOG_BUTTON_OK.c_str(), (""), Dialog::BUTTONS_FOOTER);
		return;
	}
	if (theId == GameSelector::GameSelector_Survival && mSurvivalLocked)
	{
		SelectorMessageBox(Dialogs::DIALOG_MESSAGE, gStr.MODE_LOCKED.c_str(), gStr.SURVIVAL_LOCKED_MESSAGE.c_str(), gStr.DIALOG_BUTTON_OK.c_str(), (""), Dialog::BUTTONS_FOOTER);
		return;
	}

	switch (theId)
	{
	case GameSelector_Adventure:
	    this->ClickedAdventure();
	    break;
	case GameSelector_Minigame: {
	    this->mApp->KillGameSelector();
	    this->mApp->ShowChallengeScreen(ChallengePage::CHALLENGE_PAGE_CHALLENGE);
	    break;
	}
	case GameSelector_Puzzle: {
	    this->mApp->KillGameSelector();
	    this->mApp->ShowChallengeScreen(ChallengePage::CHALLENGE_PAGE_PUZZLE);
	    break;
	}
	case GameSelector_Options:
	    this->mApp->DoNewOptions(true);
	    break;
	case GameSelector_Help: {
	    this->mApp->KillGameSelector();
	    this->mApp->ShowAwardScreen(AwardType::AWARD_HELP_ZOMBIENOTE, false);
	    break;
	}
	case GameSelector_Quit:
	    this->mApp->ConfirmQuit();
	    break;
	case GameSelector_ChangeUser:
	    this->mApp->DoUserDialog();
	    break;
	case GameSelector_Store: {
	    StoreScreen* aStore = this->mApp->ShowStoreScreen();
	    WidgetLifetimeHold aStoreLifetime(*aStore);
	    const int aResult = this->WaitForSelectorDialog(aStore);
	    if (!aSession.IsCurrent())
	    {
	        return;
	    }
	    if (aResult == Dialog::ID_YES && aStore->mGoToTreeNow)
	    {
	        this->mApp->KillGameSelector();
	        this->mApp->PreNewGame(GameMode::GAMEMODE_TREE_OF_WISDOM, false);
	    }
	    else
	        Lawn::music->MakeSureMusicIsPlaying(MusicTune::MUSIC_TUNE_TITLE_CRAZY_DAVE_MAIN_THEME);
	    break;
	}
	case GameSelector_Almanac: {
	    this->WaitForSelectorDialog(this->mApp->DoAlmanacDialog());
	    if (!aSession.IsCurrent())
	    {
	        return;
	    }
	    Lawn::music->MakeSureMusicIsPlaying(MusicTune::MUSIC_TUNE_TITLE_CRAZY_DAVE_MAIN_THEME);
	    break;
	}
	case GameSelector_ZenGarden: {
	    this->mApp->KillGameSelector();
	    this->mApp->PreNewGame(GameMode::GAMEMODE_LIMBO_ZEN_GARDEN, false);
	    if (this->ShouldDoZenTuturialBeforeAdventure())
	        Lawn::zenGarden->SetupForZenTutorial();
	    break;
	}
	case GameSelector_Survival: {
	    this->mApp->KillGameSelector();
	    this->mApp->ShowChallengeScreen(ChallengePage::CHALLENGE_PAGE_SURVIVAL);
	    break;
	}
	case GameSelector_AchievementsBack:
	    this->SlideTo(-(int)SELECTOR_MAIN_PAGE_X, 0);
	    break;
	case GameSelector_Achievements:
	    this->ShowAchievementsWidget();
	    break;
	default:
	    break;
	}
}

//0x44CB00
// GOTY @Patoke: 0x44F880
void GameSelector::AddPreviewProfiles()
{
	PlayerInfo* aProfile;

	aProfile = Profiles::manager->AddProfile(("2 Night"));
	if (aProfile)
	{
		aProfile->mLevel = 11;
		aProfile->SaveDetails();
	}

	aProfile = Profiles::manager->AddProfile(("3 Pool"));
	if (aProfile)
	{
		aProfile->mLevel = 21;
		aProfile->mHasUnlockedMinigames = 1;
		aProfile->mCoins = 400;
		aProfile->mPurchases[StoreItem::STORE_ITEM_PACKET_UPGRADE] = 1;
		aProfile->SaveDetails();
	}

	aProfile = Profiles::manager->AddProfile(("4 Fog"));
	if (aProfile)
	{
		aProfile->mLevel = 31;
		aProfile->mHasUnlockedMinigames = 1;
		aProfile->mHasUnlockedSurvivalMode = 1;
		aProfile->mPurchases[StoreItem::STORE_ITEM_PACKET_UPGRADE] = 2;
		aProfile->mPurchases[StoreItem::STORE_ITEM_POOL_CLEANER] = 1;
		aProfile->mCoins = 400;
		aProfile->SaveDetails();
	}

	aProfile = Profiles::manager->AddProfile(("5 Roof"));
	if (aProfile)
	{
		aProfile->mLevel = 41;
		aProfile->mHasUnlockedMinigames = 1;
		aProfile->mHasUnlockedPuzzleMode = 1;
		aProfile->mHasUnlockedSurvivalMode = 1;
		aProfile->mPurchases[StoreItem::STORE_ITEM_PACKET_UPGRADE] = 2;
		aProfile->mPurchases[StoreItem::STORE_ITEM_POOL_CLEANER] = 1;
		aProfile->mCoins = 500;
		aProfile->SaveDetails();
	}

	aProfile = Profiles::manager->AddProfile(("Complete"));
	if (aProfile)
	{
		aProfile->mLevel = 1;
		aProfile->mFinishedAdventure = 1;
		aProfile->mHasUnlockedMinigames = 1;
		aProfile->mHasUnlockedPuzzleMode = 1;
		aProfile->mHasUnlockedSurvivalMode = 1;
		aProfile->mPurchases[StoreItem::STORE_ITEM_PACKET_UPGRADE] = 2;
		aProfile->mPurchases[StoreItem::STORE_ITEM_POOL_CLEANER] = 1;
		aProfile->mPurchases[StoreItem::STORE_ITEM_ROOF_CLEANER] = 1;
		aProfile->mCoins = 1000;
		aProfile->SaveDetails();
	}

	aProfile = Profiles::manager->AddProfile(("Full Unlock"));
	if (aProfile)
	{
		aProfile->mLevel = 1;
		aProfile->mFinishedAdventure = 2;
		aProfile->AddCoins(50000);
		aProfile->mPurchases[StoreItem::STORE_ITEM_FERTILIZER] = PURCHASE_COUNT_OFFSET + 5;
		aProfile->mPurchases[StoreItem::STORE_ITEM_BUG_SPRAY] = PURCHASE_COUNT_OFFSET + 5;
		aProfile->mPurchases[StoreItem::STORE_ITEM_CHOCOLATE] = PURCHASE_COUNT_OFFSET + 5;
		aProfile->mPurchases[StoreItem::STORE_ITEM_TREE_FOOD] = PURCHASE_COUNT_OFFSET + 5;
		aProfile->mHasUnlockedMinigames = 1;
		aProfile->mHasUnlockedPuzzleMode = 1;
		aProfile->mPurchases[StoreItem::STORE_ITEM_PLANT_GATLINGPEA] = 1;
		aProfile->mPurchases[StoreItem::STORE_ITEM_PLANT_TWINSUNFLOWER] = 1;
		aProfile->mPurchases[StoreItem::STORE_ITEM_PLANT_GLOOMSHROOM] = 1;
		aProfile->mPurchases[StoreItem::STORE_ITEM_PLANT_CATTAIL] = 1;
		aProfile->mPurchases[StoreItem::STORE_ITEM_PLANT_WINTERMELON] = 1;
		aProfile->mPurchases[StoreItem::STORE_ITEM_PLANT_GOLD_MAGNET] = 1;
		aProfile->mPurchases[StoreItem::STORE_ITEM_PLANT_SPIKEROCK] = 1;
		aProfile->mPurchases[StoreItem::STORE_ITEM_PLANT_COBCANNON] = 1;
		aProfile->mPurchases[StoreItem::STORE_ITEM_PLANT_IMITATER] = 1;
		aProfile->mPurchases[StoreItem::STORE_ITEM_PACKET_UPGRADE] = 3;
		aProfile->mPurchases[StoreItem::STORE_ITEM_POOL_CLEANER] = 1;
		aProfile->mPurchases[StoreItem::STORE_ITEM_ROOF_CLEANER] = 1;
		aProfile->mPurchases[StoreItem::STORE_ITEM_PHONOGRAPH] = 1;
		aProfile->mPurchases[StoreItem::STORE_ITEM_GARDENING_GLOVE] = 1;
		aProfile->mPurchases[StoreItem::STORE_ITEM_MUSHROOM_GARDEN] = 1;
		aProfile->mPurchases[StoreItem::STORE_ITEM_WHEEL_BARROW] = 1;
		aProfile->mPurchases[StoreItem::STORE_ITEM_AQUARIUM_GARDEN] = 1;
		aProfile->mPurchases[StoreItem::STORE_ITEM_TREE_OF_WISDOM] = 1;

		aProfile->mChallengeRecords[(int)GameMode::GAMEMODE_TREE_OF_WISDOM] = 1;
		// 同上（'u' 作弊键）：v13 直下标 + 真实模式范围，死槽保持零。
		for (int i = 1; i <= (int)GameMode::GAMEMODE_TREE_OF_WISDOM; i++)
			if (i != (int)GameMode::GAMEMODE_TREE_OF_WISDOM && i != (int)GameMode::GAMEMODE_SCARY_POTTER_ENDLESS &&
				i != (int)GameMode::GAMEMODE_PUZZLE_I_ZOMBIE_ENDLESS && i != (int)GameMode::GAMEMODE_SURVIVAL_ENDLESS_STAGE_3)
				aProfile->mChallengeRecords[i] = 20;

		aProfile->SaveDetails();
	}
}

// @Patoke: implemented functions
// GOTY @Patoke: 0x450140
void GameSelector::SlideTo(int theX, int theY) {
	mSlideCounter.Arm(mWidgetTimeNs, 75);
	mDestX = theX;
	mDestY = theY;
	mStartX = mX;
	mStartY = mY;
}

// GOTY @Patoke: 0x450200
void GameSelector::ShowAchievementsWidget() {
	SlideTo(-(int)SELECTOR_MAIN_PAGE_X, -mApp->mHeight);
	mWidgetManager->SetFocus(mAchievementsWidget);
}
