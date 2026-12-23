#pragma once
#include "misc/SimulationTime.h"
#include "GameObject.h"
#include "GameConstants.h"
#include "System/PlayerInfo.h"

class HitResult;
namespace Sexy
{
    class Graphics;
}
using namespace Sexy;

// The order of these phases is also the hit-test priority.
enum class PickupDrawPhase : std::uint8_t
{
    FieldCard, Bank, AboveUi, RewardSpread, CollectedSun, Count
};

constexpr BoardDrawPlacement PickupPlacement(PickupDrawPhase phase)
{
    switch (phase)
    {
    case PickupDrawPhase::FieldCard: return BoardDrawPlacement::OnScreen(ScreenDrawPass::Fog, 2);
    case PickupDrawPhase::AboveUi: return BoardDrawPlacement::OnScreen(ScreenDrawPass::AboveUi);
    case PickupDrawPhase::RewardSpread: return BoardDrawPlacement::OnScreen(ScreenDrawPass::AboveUi, 1);
    case PickupDrawPhase::CollectedSun: return BoardDrawPlacement::OnScreen(ScreenDrawPass::AboveUi, 2);
    case PickupDrawPhase::Bank: return BoardDrawPlacement::OnScreen(ScreenDrawPass::CoinBank, 1);
    case PickupDrawPhase::Count: break;
    }
    return BoardDrawPlacement::OnScreen(ScreenDrawPass::CoinBank, 1);
}

constexpr int PickupLegacyDrawOrder(PickupDrawPhase phase)
{
    return PickupPlacement(phase).LegacyOrder();
}

// Pickups draw in board coordinates and do not apply a second local translation.
class Pickup : public GameObjectPosition
{
public:
    std::uint16_t           mWidth = 0;
    std::uint16_t           mHeight = 0;
    PickupType              mType = PICKUP_NONE;
    PickupMotion            mPickupMotion;
    PickupDrawPhase         mDrawPhase = PickupDrawPhase::Bank;
    bool                    mVisible : 1 = true;
    bool                    mIsBeingCollected : 1 = false;
    bool                    mNeedsBouncyArrow : 1 = false;
    bool                    mHasBouncyArrow : 1 = false;
    bool                    mHitGround : 1 = false;

    float                   mVelX;
    float                   mVelY;
    float                   mScale;
    int                     mGroundY;
    AttachmentID            mAttachmentID = AttachmentID::ATTACHMENTID_NULL;
    float                   mCollectionDistance;
    std::int64_t            mFadeEndTimeNs;
    std::int64_t            mBirthTimeNs;
    std::int64_t            mDisappearStartTimeNs;

    // The pickup flight, a playable card and a garden gift are mutually exclusive.
    struct CollectionOrigin { float x, y; };
    struct DroppedCard { SeedType seed; int timesDropped; };
    union
    {
        CollectionOrigin    mOrigin = {};
        DroppedCard         mCard;
        std::uint32_t       mGiftID;
    };

    bool IsDead() const;

    Pickup(const Pickup&) = delete;
    Pickup& operator=(const Pickup&) = delete;
    static bool HasGift(PickupType type) { return type == PICKUP_PRESENT_PLANT || type == PICKUP_AWARD_PRESENT; }
    PottedPlant* GiftPlant() const;
    void ResetTypeState(PickupType type);

    Pickup();
    explicit Pickup(Board& board);
    ~Pickup();

    void                    PickupInitialize(int theX, int theY, PickupType thePickupType, PickupMotion thePickupMotion);
    void                    SetDrawPhase(PickupDrawPhase thePhase);
    void                    MouseDown(int x, int y, int theClickCount);
    bool                    MouseHitTest(int theX, int theY, HitResult* theHitResult);
    bool                    TouchHitTest(int fromX, int fromY, int toX, int toY);
    void                    Die();
    // False when this update finished the pickup. Inline owners can now destroy it.
    bool                    Update();
    void                    Draw(Graphics* g);
    void                    Collect();
    inline int              GetSunValue()
    {
        return mType == PickupType::PICKUP_SUN ? 25 : mType == PickupType::PICKUP_SMALLSUN ? 15 : mType == PickupType::PICKUP_LARGESUN ? 50 : 0;
    }
    static inline int       GetCoinValue(PickupType thePickupType)
    {
        // B 形态 -> 常量表 kCoinValueRows（原 4 支三目链合并；行序 = PickupType 枚举序
        // 0..27，count_last=末值 PRESENT_SURVIVAL_MODE 锚定；0 槽 = 原默认支）
        static constexpr int kCoinValueRows[(int)PickupType::PICKUP_PRESENT_SURVIVAL_MODE + 1] = {
            0,    // 0 PICKUP_NONE（原默认支）
            1,    // 1 PICKUP_SILVER
            5,    // 2 PICKUP_GOLD
            100,  // 3 PICKUP_DIAMOND
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 4..27 其余（原默认支）
        };
        static_assert(sizeof(kCoinValueRows) / sizeof(kCoinValueRows[0]) == (int)PickupType::PICKUP_PRESENT_SURVIVAL_MODE + 1,
            "kCoinValueRows 槽位须与 PickupType 枚举同步");

        return (unsigned)thePickupType < sizeof(kCoinValueRows) / sizeof(kCoinValueRows[0]) ?
            kCoinValueRows[(int)thePickupType] : 0;
    }
    bool                    UpdateFade();
    void                    UpdateFall();
    void                    ScorePickup();
    bool                    UpdateCollected();
    Color                   GetColor();
    void                    ApplyAttachmentAppearance(const Color& color);
    /*inline*/ bool         IsMoney();
    /*inline*/ bool         IsSun();
    inline float            GetSunScale()
    {
        return mType == PickupType::PICKUP_SMALLSUN ? 0.5f : mType == PickupType::PICKUP_LARGESUN ? 2.0f : 1.0f;
    }
    inline bool             IsOnGround() { return false; }
    SeedType                GetFinalSeedPacketType();
    bool                    IsLevelAward();
    bool                    PickupGetsBouncyArrow();
    void                    FanOutCoins(PickupType thePickupType, int theNumCoins);
    int                     GetDisappearTime();
    void                    DroppedUsableSeed();
    void                    PlayCollectSound();
    void                    TryAutoCollectAfterLevelAward();
    bool                    IsPresentWithAdvice();
    void                    PlayLaunchSound();
    void                    PlayGroundSound();

    static /*inline*/ bool  IsMoney(PickupType theType);
};
