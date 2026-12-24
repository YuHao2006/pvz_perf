#pragma once
#include "misc/SimulationTime.h"
#include "ConstEnums.h"
#include "widget/Widget.h"
#include "widget/ButtonListener.h"
#include "AchievementsWidget.h"
#include "GameButton.h"
#include "Sexy.TodLib/ReanimTrackId.h"

#include <cstdint>

class LawnApp;
class ToolTipWidget;
namespace Sexy
{
    class DialogButton;
    class Dialog;
}

using namespace Sexy;

enum SelectorAnimState
{
    SELECTOR_OPEN,
    SELECTOR_NEW_USER,
    SELECTOR_SHOW_SIGN,
    SELECTOR_IDLE
};

class GameSelector : public Widget, public ButtonListener
{
private:
    enum
    {
        GameSelector_Adventure = 100,
        GameSelector_Minigame = 101,
        GameSelector_Puzzle = 102,
        GameSelector_Options = 103,
        GameSelector_Help = 104,
        GameSelector_Quit = 105,
        GameSelector_ChangeUser = 106,
        GameSelector_Store = 107,
        GameSelector_Almanac = 108,
        GameSelector_ZenGarden = 109,
        GameSelector_Survival = 110,
        GameSelector_AchievementsBack = 112,
        GameSelector_Achievements = 113
    };

public:
    LawnApp*                    mApp;                       //+0x8C
    NewLawnButton*              mAdventureButton;           //+0x90
    NewLawnButton*              mMinigameButton;            //+0x94
    NewLawnButton*              mPuzzleButton;              //+0x98
    NewLawnButton*              mOptionsButton;             //+0x9C
    NewLawnButton*              mQuitButton;                //+0xA0
    NewLawnButton*              mHelpButton;                //+0xA4
    NewLawnButton*              mStoreButton;               //+0xA8
    NewLawnButton*              mAlmanacButton;             //+0xAC
    NewLawnButton*              mZenGardenButton;           //+0xB0
    NewLawnButton*              mSurvivalButton;            //+0xB4
    NewLawnButton*              mChangeUserButton;          //+0xB8
    NewLawnButton*              mAchievementsButton;        //+GOTY @Patoke: 0xC4
    Widget*                     mOverlayWidget;             //+0xBC
    bool                        mStartingGame;              //+0xC0
    std::int64_t                         mStartGameEndNs;       //+0xC4
    bool                        mMinigamesLocked;           //+0xC8
    bool                        mPuzzleLocked;              //+0xC9
    bool                        mSurvivalLocked;            //+0xCA
    bool                        mShowStartButton;           //+0xCB
    ParticleClusterID            mTrophyParticleID;          //+0xCC
    ReanimationID               mSelectorReanimID = REANIMATIONID_NULL;          //+0xD0
    ReanimationID               mCloudReanimID[6] = {REANIMATIONID_NULL, REANIMATIONID_NULL, REANIMATIONID_NULL, REANIMATIONID_NULL, REANIMATIONID_NULL, REANIMATIONID_NULL};          //+0xD4
    Sexy::Deadline                         mCloudCounter[6];           //+0xEC
    ReanimationID               mFlowerReanimID[3] = {REANIMATIONID_NULL, REANIMATIONID_NULL, REANIMATIONID_NULL};         //+0x104
    ReanimationID               mLeafReanimID = REANIMATIONID_NULL;              //+0x110
    ReanimationID               mHandReanimID = REANIMATIONID_NULL;              //+0x114
    Sexy::Deadline                         mLeafCounter;               //+0x118
    SelectorAnimState           mSelectorState;             //+0x11C
    int                         mLevel;                     //+0x120
    bool                        mLoading;                   //+0x124
    ToolTipWidget*              mToolTip;                   //+0x128
    bool                        mHasTrophy;                 //+0x12C
    bool                        mUnlockSelectorCheat;       //+0x12D
    Sexy::Deadline                         mSlideCounter;              //+GOTY @Patoke: 0x154
    int                         mStartX;                    //+GOTY @Patoke: 0x158
    int                         mStartY;                    //+GOTY @Patoke: 0x15C
    int                         mDestX;                     //+GOTY @Patoke: 0x160
    int                         mDestY;                     //+GOTY @Patoke: 0x164
    AchievementsWidget*       mAchievementsWidget;        //+GOTY @Patoke: 0x16C
    // Runtime-only ownership/session state, never part of player or level saves.
    Dialog*                     mWaitingDialog = nullptr;
    std::uint64_t               mProfileRevision = 0;

private:
    void                        ReleaseEffects();
    int                         WaitForSelectorDialog(Dialog* dialog);
    int                         SelectorMessageBox(int id, const SexyChar* header, const SexyChar* lines,
                                    const SexyChar* yes, const SexyChar* no, int buttons);

public:
    GameSelector(LawnApp* theApp);
    virtual ~GameSelector();

    void                        SyncProfile(bool theShowLoading);
    virtual void                Draw(Graphics* g);
    virtual void                DrawOverlay(Graphics* g);
    virtual void                Update();
    virtual void                AddedToManager(WidgetManager* theWidgetManager);
    virtual void                RemovedFromManager(WidgetManager* theWidgetManager);
    virtual void                OrderInManagerChanged();
    virtual void                ButtonMouseEnter(int theId);
    virtual void                ButtonPress(int theId);
    virtual void                ButtonDepress(int theId);
    virtual void                ButtonDownTick(int){}
    virtual void                ButtonMouseLeave(int){}
    virtual void                ButtonMouseMove(int, int, int){}
    virtual void                KeyDown(KeyCode theKey);
    virtual void                KeyChar(char theChar);
    virtual void                MouseDown(int x, int y, int theClickCount);
    void                        TrackButton(DialogButton* theButton, int aTrackIndex, float theOffsetX, float theOffsetY);
    void                        SyncButtons();
    void                        AddTrophySparkle();
    void                        ClickedAdventure();
    bool                        mTrophyTouchPinned = false; // UI-only; not serialized.
    void                        UpdateTooltip();
    void                        TouchBegan(const TouchEvent& event) override;
    /*inline*/ bool             ShouldDoZenTuturialBeforeAdventure();
    void                        AddPreviewProfiles();
    // @Patoke: implement functions
    /*inline*/ void             SlideTo(int theX, int theY);
    void                        ShowAchievementsWidget(); // @Patoke: unofficial name
};

class GameSelectorOverlay : public Widget
{
public:
    GameSelector*               mParent;                    //+0x88

public:
    GameSelectorOverlay(GameSelector* theGameSelector);
    virtual ~GameSelectorOverlay() { }

    virtual void Draw(Graphics* g);
};

