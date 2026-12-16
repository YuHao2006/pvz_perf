#pragma once
#include "misc/TimeCounter.h"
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
enum class CoinDrawPhase : std::uint8_t
{
    FieldCard, Bank, AboveUi, RewardSpread, CollectedSun, Count
};

constexpr BoardDrawPlacement CoinPlacement(CoinDrawPhase phase)
{
    switch (phase)
    {
    case CoinDrawPhase::FieldCard: return BoardDrawPlacement::OnScreen(ScreenDrawPass::Fog, 2);
    case CoinDrawPhase::AboveUi: return BoardDrawPlacement::OnScreen(ScreenDrawPass::AboveUi);
    case CoinDrawPhase::RewardSpread: return BoardDrawPlacement::OnScreen(ScreenDrawPass::AboveUi, 1);
    case CoinDrawPhase::CollectedSun: return BoardDrawPlacement::OnScreen(ScreenDrawPass::AboveUi, 2);
    case CoinDrawPhase::Bank: return BoardDrawPlacement::OnScreen(ScreenDrawPass::CoinBank, 1);
    case CoinDrawPhase::Count: break;
    }
    return BoardDrawPlacement::OnScreen(ScreenDrawPass::CoinBank, 1);
}

constexpr int CoinLegacyDrawOrder(CoinDrawPhase phase)
{
    return CoinPlacement(phase).LegacyOrder();
}

class Coin : public GameObject
{
public:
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
        PottedPlant*        mGift;
    };
    float                   mPosX;
    float                   mPosY;
    float                   mVelX;
    float                   mVelY;
    float                   mScale;
    int                     mGroundY;
    CoinType                mType = COIN_NONE;
    CoinMotion              mCoinMotion;
    AttachmentID            mAttachmentID = AttachmentID::ATTACHMENTID_NULL;
    float                   mCollectionDistance;
    CoinDrawPhase           mDrawPhase = CoinDrawPhase::Bank;
    bool                    mDead;
    bool                    mIsBeingCollected;
    bool                    mNeedsBouncyArrow;
    bool                    mHasBouncyArrow;
    bool                    mHitGround;

    Coin(const Coin&) = delete;
    Coin& operator=(const Coin&) = delete;
    static bool HasGift(CoinType type) { return type == COIN_PRESENT_PLANT || type == COIN_AWARD_PRESENT; }
    void ResetTypeState(CoinType type)
    {
        PottedPlant* gift = HasGift(type) ? new PottedPlant{} : nullptr;
        if (HasGift(mType))
            delete mGift;
        mType = type;
        if (gift)
            mGift = gift;
        else if (type == COIN_USABLE_SEED_PACKET)
            mCard = {SEED_NONE, 0};
        else
            mOrigin = {};
    }

    Coin();
    ~Coin();

    void                    CoinInitialize(int theX, int theY, CoinType theCoinType, CoinMotion theCoinMotion);
    void                    SetDrawPhase(CoinDrawPhase thePhase);
    void                    MouseDown(int x, int y, int theClickCount);
    bool                    MouseHitTest(int theX, int theY, HitResult* theHitResult);
    bool                    TouchHitTest(int fromX, int fromY, int toX, int toY);
    void                    Die();
    void                    Update();
    void                    Draw(Graphics* g);
    void                    Collect();
    inline int              GetSunValue()
    {
        return mType == CoinType::COIN_SUN ? 25 : mType == CoinType::COIN_SMALLSUN ? 15 : mType == CoinType::COIN_LARGESUN ? 50 : 0;
    }
    static inline int       GetCoinValue(CoinType theCoinType)
    {
        // B 形态 -> 常量表 kCoinValueRows（原 4 支三目链合并；行序 = CoinType 枚举序
        // 0..27，count_last=末值 PRESENT_SURVIVAL_MODE 锚定；0 槽 = 原默认支）
        static constexpr int kCoinValueRows[(int)CoinType::COIN_PRESENT_SURVIVAL_MODE + 1] = {
            0,    // 0 COIN_NONE（原默认支）
            1,    // 1 COIN_SILVER
            5,    // 2 COIN_GOLD
            100,  // 3 COIN_DIAMOND
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 4..27 其余（原默认支）
        };
        static_assert(sizeof(kCoinValueRows) / sizeof(kCoinValueRows[0]) == (int)CoinType::COIN_PRESENT_SURVIVAL_MODE + 1,
            "kCoinValueRows 槽位须与 CoinType 枚举同步");

        return (unsigned)theCoinType < sizeof(kCoinValueRows) / sizeof(kCoinValueRows[0]) ?
            kCoinValueRows[(int)theCoinType] : 0;
    }
    void                    UpdateFade();
    void                    UpdateFall();
    void                    ScoreCoin();
    void                    UpdateCollected();
    Color                   GetColor();
    /*inline*/ bool         IsMoney();
    /*inline*/ bool         IsSun();
    inline float            GetSunScale()
    {
        return mType == CoinType::COIN_SMALLSUN ? 0.5f : mType == CoinType::COIN_LARGESUN ? 2.0f : 1.0f;
    }
    inline bool             IsOnGround() { return false; }
    SeedType                GetFinalSeedPacketType();
    bool                    IsLevelAward();
    bool                    CoinGetsBouncyArrow();
    void                    FanOutCoins(CoinType theCoinType, int theNumCoins);
    int                     GetDisappearTime();
    void                    DroppedUsableSeed();
    void                    PlayCollectSound();
    void                    TryAutoCollectAfterLevelAward();
    bool                    IsPresentWithAdvice();
    void                    PlayLaunchSound();
    void                    PlayGroundSound();

    static /*inline*/ bool  IsMoney(CoinType theType);
};

