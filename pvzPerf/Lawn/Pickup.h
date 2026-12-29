#pragma once
#include "misc/SimulationTime.h"
#include "ConstEnums.h"
#include "graphics/Graphics.h"
#include "GameConstants.h"
#include "System/PlayerInfo.h"

class Board;
class Reanimation;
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
class Pickup
{
public:
    float mX = 0;
    float mY = 0;
    std::uint16_t           mWidth = 0;
    std::uint16_t           mHeight = 0;
    PickupType              mType = PICKUP_NONE;
    PickupMotion            mPickupMotion{};
    PickupDrawPhase         mDrawPhase = PickupDrawPhase::Bank;
    bool                    mIsBeingCollected : 1 = false;
    bool                    mNeedsBouncyArrow : 1 = false;
    bool                    mHasBouncyArrow : 1 = false;
    bool                    mHitGround : 1 = false;

    // Once collection starts only the flight origin is needed. A held seed
    // can be dropped again, so it keeps its velocity throughout.
    struct Velocity { float x, y; };
    struct CollectionOrigin { float x, y; };
    union
    {
        Velocity            mVelocity = {};
        CollectionOrigin    mOrigin;
    };
    float                   mScale{};
    int                     mGroundY{};
    SingleAttachment        mAttachments;

    // Cards and garden gifts have their own collection paths, neither of
    // which computes the distance to the bank.
    struct DroppedCard
    {
        SeedType seed : 16;
        unsigned timesDropped : 16;
    };
    static_assert(sizeof(DroppedCard) == 4 && NUM_SEED_TYPES <= INT16_MAX);
    union
    {
        float               mCollectionDistance = 0;
        DroppedCard         mCard;
        std::uint16_t       mGiftID;
    };
    std::int64_t            mFadeEndTimeNs{};
    std::int64_t            mBirthTimeNs{};
    std::int64_t            mDisappearStartTimeNs{};

    Pickup(const Pickup&) = delete;
    Pickup& operator=(const Pickup&) = delete;
    static bool HasGift(PickupType type) { return type == PICKUP_PRESENT_PLANT || type == PICKUP_AWARD_PRESENT; }
    PottedPlant* GiftPlant(Board* board) const;
    void ResetTypeState(Board* board, PickupType type);

    Pickup();
    ~Pickup();

    void                    PickupInitialize(Board* board, int theX, int theY, PickupType thePickupType, PickupMotion thePickupMotion, std::int64_t birthNs = -1, unsigned slot = UINT32_MAX,
                                             Reanimation* standaloneBody = nullptr);
    void                    SetDrawPhase(Board* board, PickupDrawPhase thePhase, unsigned slot);
    void                    MouseDown(Board* board, int x, int y, int theClickCount, unsigned slot);
    bool                    MouseHitTest(Board* board, int theX, int theY, HitResult* theHitResult);
    bool                    TouchHitTest(Board* board, int fromX, int fromY, int toX, int toY);
    // Returns true when the owner should retire this pickup.
    [[nodiscard]] bool Update(Board* board, unsigned slot, bool advance, Reanimation* standaloneBody = nullptr);
    void                    Draw(Board* board, Graphics* g, unsigned slot, Reanimation* standaloneBody = nullptr);
    void                    Collect(Board* board, unsigned slot);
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
    bool                    UpdateFade(std::int64_t nowNs);
    void                    UpdateFall(Board* board, unsigned slot = UINT32_MAX);
    void                    ScorePickup(Board* board);
    bool                    UpdateCollected(Board* board);
    Color                   GetColor(std::int64_t nowNs);
    void                    ApplyAttachmentAppearance(const Color& color, unsigned slot = UINT32_MAX, Reanimation* standaloneBody = nullptr);
    /*inline*/ bool         IsMoney();
    /*inline*/ bool         IsSun();
    inline float            GetSunScale()
    {
        return mType == PickupType::PICKUP_SMALLSUN ? 0.5f : mType == PickupType::PICKUP_LARGESUN ? 2.0f : 1.0f;
    }
    inline bool             IsOnGround() { return false; }
    SeedType                GetFinalSeedPacketType(Board* board);
    bool                    IsLevelAward();
    bool                    PickupGetsBouncyArrow(Board* board);
    void                    FanOutCoins(Board* board, PickupType thePickupType, int theNumCoins);
    int                     GetDisappearTime();
    void                    DroppedUsableSeed(std::int64_t nowNs);
    void                    PlayCollectSound();
    void                    TryAutoCollectAfterLevelAward(Board* board, unsigned slot);
    bool                    IsPresentWithAdvice();
    void                    PlayLaunchSound();
    void                    PlayGroundSound();

    static /*inline*/ bool  IsMoney(PickupType theType);
};
