#pragma once
#include "misc/SimulationTime.h"
#include "ConstEnums.h"
#include "Lawn/System/PlayerInfo.h"
#include "Lawn/Pickup.h"
#include "Sexy.TodLib/Reanimator.h"
#include <optional>
#include "widget/Dialog.h"
//using namespace std;
using namespace Sexy;

#define MAX_PAGE_SPOTS 8
#define MAX_PURCHASES 80

class NewLawnButton;
class LawnDialog;

// The shop has no Board slot. The reward owns its body for its entire flight.
struct StorePickup
{
    Pickup item;
    PickupBodyReanimation body;

    StorePickup();
    bool Update();
    void Draw(Graphics* g);
};

class StoreScreen : public Dialog
{
private:
    struct GardenStock
    {
        bool full;
        int today;
    };
    bool IsItemSoldOut(StoreItem item, std::optional<GardenStock>& stock);
    void DrawItem(Graphics* g, int position, StoreItem item, std::optional<GardenStock>& stock);

    enum
    {
        StoreScreen_Back = 100,
        StoreScreen_Prev = 101,
        StoreScreen_Next = 102
    };

public:
	NewLawnButton*				mBackButton;                    //+0x154
	NewLawnButton*				mPrevButton;                    //+0x158
	NewLawnButton*				mNextButton;                    //+0x15C
    Widget*                     mOverlayWidget;                 //+0x160
	std::int64_t                         mStoreTimeNs;                     //+0x164
	std::string                      mBubbleText;                    //+0x168
    std::int64_t mBubbleTimeNs = 0;
    std::int64_t mAmbientTimeNs = 0;
    std::int64_t mHatchTimeNs = 0;
    Sexy::Deadline                         mBubbleCountDown;               //+0x184
    bool                        mBubbleClickToContinue;         //+0x188
    Sexy::Deadline                         mAmbientSpeechCountDown;        //+0x18C
    int                         mPreviousAmbientSpeechIndex;    //+0x190
    StorePages                  mPage;                          //+0x194
    StoreItem                   mMouseOverItem;                 //+0x198
    Sexy::Deadline                         mHatchTimer;                    //+0x19C
    bool                        mHatchOpen;                     //+0x1A0
    int                         mShakeX;                        //+0x1A4
    int                         mShakeY;                        //+0x1A8
    int                         mStartDialog;                   //+0x1AC
    bool                        mEasyBuyingCheat;               //+0x1B0
    bool                        mWaitForDialog;                 //+0x1B1
    PottedPlant                 mPottedPlantSpecs;              //+0x1B8
    std::optional<StorePickup>         mTacoDiamond;
    bool                        mDrawnOnce;                     //+0x22C
    bool                        mGoToTreeNow;                   //+0x22D
    bool                        mPurchasedFullVersion;          //+0x22E
    bool                        mTrialLockedWhenStoreOpened;    //+0x22F
    // 1073 StoreScreen+0x248: delayed entry into the all-plants dialogue.
    // Runtime UI state only; not a PlayerInfo/dat64 field.
    bool                        mPurchaseDialoguePending = false;
    // Borrowed only while a purchase dialog's WaitForResult is on the stack.
    Dialog*                     mPurchaseDialog = nullptr;

private:
    void                        RefreshLayout();
    LawnDialog*                 ShowPurchaseDialog(int id, const SexyString& header,
                                    const SexyString& lines, const SexyString& footer, int buttons);
    int                         WaitForPurchaseDialog(Dialog* dialog);

public:
    StoreScreen();
    virtual ~StoreScreen();

    /*inline*/ StoreItem        GetStoreItemType(int theSpotIndex);
    bool                        IsFullVersionOnly(StoreItem theStoreItem);
    static /*inline*/ bool      IsPottedPlant(StoreItem theStoreItem);
    bool                        IsComingSoon(StoreItem theStoreItem);
    bool                        IsItemSoldOut(StoreItem theStoreItem);
    bool                        IsItemUnavailable(StoreItem theStoreItem);
    static /*inline*/ void      GetStorePosition(int theSpotIndex, int& thePosX, int& thePosY);
    void                        DrawItemIcon(Graphics* g, int theItemPosition, StoreItem theItemType, bool theIsForHighlight);
    void                        DrawItem(Graphics* g, int theItemPosition, StoreItem theItemType);
    virtual void                Draw(Graphics* g);
    virtual void                DrawOverlay(Graphics* g);
    /*inline*/ void             SetBubbleText(int theCrazyDaveMessage, int theTime, bool theClickToContinue);
    void                        UpdateMouse();
    void                        StorePreload();
    /*inline*/ bool             CanInteractWithButtons();
    virtual void                Update();
    virtual void                AddedToManager(WidgetManager* theWidgetManager);
    virtual void                RemovedFromManager(WidgetManager* theWidgetManager);
    virtual void                ButtonPress(int theId);
    /*inline*/ bool             IsPageShown(StorePages thePage);
    virtual void                ButtonDepress(int theId);
    virtual void                KeyChar(char theChar);
    static /*inline*/ int		GetItemCost(StoreItem theStoreItem);
    /*inline*/ bool             CanAffordItem(StoreItem theStoreItem);
    void                        PurchaseItem(StoreItem theStoreItem);
    void                        AdvanceCrazyDaveDialog();
    virtual void                MouseDown(int x, int y, int theClickCount);
    /*inline*/ void             EnableButtons(bool theEnable);
    void                        SetupForIntro(int theDialogIndex);
};

class StoreScreenOverlay : public Widget
{
public:
    StoreScreen*                mParent;

public:
    StoreScreenOverlay(StoreScreen* theParent);
    virtual void                Draw(Graphics* g);
};


