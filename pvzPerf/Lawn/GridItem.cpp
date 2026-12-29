#include "Sexy.TodLib/generated/ReanimSprites.h"
#include "EffectSystem.h"
#include "Board.h"
#include "GridItem.h"
#include "Challenge.h"
#include "ZenGarden.h"
#include "LawnApp.h"
#include "SeedPacket.h"
#include "CursorObject.h"
#include "Resources.h"
#include "MessageWidget.h"
#include "System/ReanimationLawn.h"
#include "Sexy.TodLib/TodFoley.h"
#include "Sexy.TodLib/Reanimator.h"
#include "Sexy.TodLib/TodParticle.h"
#include "widget/WidgetManager.h"
#include "graphics/AtlasDraw.h"
#include "Sexy.TodLib/generated/SceneAtlasData.h"
#include <chrono>

using namespace std::chrono_literals;
using namespace Sexy;

void GridItem::ResetTypeState(GridItemType type)
{
    mGridItemType = type;
    if (type == GRIDITEM_PORTAL_CIRCLE || type == GRIDITEM_PORTAL_SQUARE)
        mPartnerPortalID = UINT16_MAX;
    else
        mPot = {ZOMBIE_INVALID, SEED_NONE, SCARYPOT_NONE, 0};
}

//0x44CFA0
GridItem::GridItem() = default;

GridItem::GridItem(Board& board, GridItemType type, int x, int y)
    : mGridX(x), mGridY(y)
{
    if (type == GRIDITEM_STINKY)
    {
        if (!Lawn::zenGarden)
            throw std::logic_error("Missing garden for Stinky");
        Lawn::zenGarden->mSnailTrail = {};
    }
    ResetTypeState(type);
}

//0x44D000
void GridItem::ReleaseEffects()
{
    Effects::ReleaseOwnedReanimation(mGridItemReanimID);
    Effects::RemoveParticle(mGridItemParticleID);
}

void GridItem::DrawChocolateHint(Graphics* g)
{
    g->DrawImage(IMAGE_PLANTSPEECHBUBBLE, mPosX + 50.0f, mPosY - 36.0f);
    TodDrawImageScaledF(g, IMAGE_CHOCOLATE, mPosX + 63.0f, mPosY - 28.0f, 0.44f, 0.44f);
}

//0x44D140
void GridItem::DrawGridItem(Board& board, Graphics* g)
{
    // 原版 switch 保留（对拍 2026-10-03：成员函数指针表 +14~19% 回归——
    // 双重间接调用且阻断内联，13 case 直接调用可被内联折叠；间接调用惩罚
    // 边界又一实证，见账本裁剪函数行）。
    switch (mGridItemType)
    {
    case GridItemType::GRIDITEM_GRAVESTONE:         DrawGraveStone(board, g);                              break;
    case GridItemType::GRIDITEM_CRATER:             DrawCrater(board, g);                                  break;
    case GridItemType::GRIDITEM_LADDER:             DrawLadder(board, g);                                  break;
    case GridItemType::GRIDITEM_PORTAL_CIRCLE:                                                      break;
    case GridItemType::GRIDITEM_PORTAL_SQUARE:                                                      break;
    case GridItemType::GRIDITEM_ZEN_TOOL:                                                           break;
    case GridItemType::GRIDITEM_RAKE:                                                               break;
    case GridItemType::GRIDITEM_BRAIN:              g->DrawImageF(IMAGE_BRAIN, mPosX, mPosY);       break;
    case GridItemType::GRIDITEM_SCARY_POT:          DrawScaryPot(board, g);                                break;
    // 1073 004503F0 has no squirrel sprite draw; keep the gameplay object invisible.
    case GridItemType::GRIDITEM_SQUIRREL:                                                          break;
    case GridItemType::GRIDITEM_STINKY:             DrawStinky(board, g);                                  break;
    case GridItemType::GRIDITEM_IZOMBIE_BRAIN:      DrawIZombieBrain(board, g);                            break;
    default:                                        TOD_ASSERT(false);                                   break;
    }

    Reanimation* aGridItemReanim = Effects::ReanimationTryToGet(mGridItemReanimID);
    if (aGridItemReanim && mGridItemType != GridItemType::GRIDITEM_SCARY_POT)
    {
        aGridItemReanim->Draw(g);
    }

    TodParticleCluster* aGridItemParticle = Effects::ParticleTryToGet(mGridItemParticleID);
    if (aGridItemParticle)
    {
        aGridItemParticle->Draw(g, static_cast<std::int64_t>(board.mLevelTimeNs));
    }
}

//0x44D250
void GridItem::DrawIZombieBrain(Board& board, Graphics* g)
{
    const auto nowNs=static_cast<std::int64_t>(board.mLevelTimeNs);
    const auto transparencyNs=mTransparencyIncreasing
        ? std::clamp<std::int64_t>(nowNs-mTransparencyTimeNs,0,500'000'000)
        : std::max<std::int64_t>(0,mTransparencyTimeNs-nowNs);
    if (mGridItemState == GridItemState::GRIDITEM_STATE_BRAIN_SQUISHED)
    {
        TodDrawImageScaledF(g, IMAGE_BRAIN, mPosX, mPosY + 20.0f, 1.0f, 0.25f);
        return;
    }

    if (board.mAdvice->mEndTimeNs > static_cast<std::int64_t>(board.mLevelTimeNs) && board.mHelpIndex == AdviceType::ADVICE_I_ZOMBIE_EAT_ALL_BRAINS)
    {
        Color aFlashingColor = GetFlashingColorNs(board.mLevelTimeNs, 750'000'000);
        g->mColorizeImages = true;
        g->mColor = aFlashingColor;
    }

    g->DrawImageF(IMAGE_BRAIN, mPosX, mPosY);
    if (transparencyNs > 0)
    {
        g->mDrawMode = Graphics::DRAWMODE_ADDITIVE;
        g->mColorizeImages = true;
        g->mColor = Color(255, 255, 255, ClampInt(static_cast<int>(transparencyNs * 3 / 10'000'000), 0, 255));
        g->DrawImageF(IMAGE_BRAIN, mPosX, mPosY);
        g->mDrawMode = Graphics::DRAWMODE_NORMAL;
        g->mColorizeImages = false;
    }

    g->mColorizeImages = false;
}

//0x44D3A0
// GOTY @Patoke: 0x450673
void GridItem::DrawGraveStone(Board& board, Graphics* g)
{
    const auto ageNs=static_cast<std::int64_t>(board.mLevelTimeNs)-mStateStartTimeNs;
    if (ageNs <= 0)
        return;

    int aHeightPosition = TodAnimateCurveNs(0, 1'000'000'000, ageNs, 1000, 0, Curves::EaseInOut);
    int aGridCelLook = board.mGridCelLook[mGridX][mGridY];
    int aGridCelOffsetX = board.mGridCelOffset[mGridX][mGridY][0];
    int aGridCelOffsetY = board.mGridCelOffset[mGridX][mGridY][1];
    constexpr int aCelWidth = 86;
    constexpr int aCelHeight = 91;
    int aGraveCol = aGridCelLook % 5;
    int aGraveRow;
    if (mGridY == 0)
    {
        aGraveRow = 1;
    }
    else if (mGridItemState == GridItemState::GRIDITEM_STATE_GRAVESTONE_SPECIAL)
    {
        aGraveRow = 0;
    }
    else
    {
        aGraveRow = 2 + aGridCelLook % 2;
    }

    int aVisibleHeight = TodAnimateCurve(0, 1000, aHeightPosition, aCelHeight, 0, Curves::EaseInOut);
    int aExtraBottomClip = TodAnimateCurve(0, 50, aHeightPosition, 0, 14, Curves::EaseInOut);
    int aVisibleHeightDirt = TodAnimateCurve(500, 1000, aHeightPosition, aCelHeight, 0, Curves::EaseInOut);
    int aExtraTopClip = 0;
    Plant* aPlant = board.GetTopPlantAt(mGridX, mGridY, PlantPriority::TOPPLANT_ONLY_NORMAL_POSITION);
    if (aPlant && aPlant->mState == PlantState::STATE_GRAVEBUSTER_EATING)
    {
        aExtraTopClip = TodAnimateCurveNs(4'000'000'000LL, 0, aPlant->StateCountdown().Remaining(board.mLevelTimeNs), 10.0f, 40.0f, Curves::Linear);
    }

    Rect aSrcRect(aCelWidth * aGraveCol, aCelHeight * aGraveRow + aExtraTopClip, aCelWidth, aVisibleHeight - aExtraBottomClip - aExtraTopClip);
    Rect aSrcRectDirt(aCelWidth * aGraveCol, aCelHeight * aGraveRow, aCelWidth, aVisibleHeightDirt);
    int x = board.GridToPixelX(mGridX, mGridY) + aGridCelOffsetX - 4;
    int y = board.GridToPixelY(mGridX, mGridY) + aCelHeight + aGridCelOffsetY - 9;
    g->DrawImage(IMAGE_TOMBSTONES, x, y - aVisibleHeight + aExtraTopClip, aSrcRect);
    g->DrawImage(IMAGE_TOMBSTONE_MOUNDS, x, y - aVisibleHeightDirt, aSrcRectDirt);
}

//0x44D690
void GridItem::DrawStinky(Board& board, Graphics* g)
{
    Reanimation* aStinkyReanim = Effects::ReanimationGet(mGridItemReanimID);
    const auto aOriginalFrame = aStinkyReanim->mCurrentFrame;
    const auto aOriginalStart = aStinkyReanim->mStartTimeNs;
    const auto aOriginalAge = aStinkyReanim->mFrameAgeNs;
    const auto aSampleTimeNs = aOriginalStart + aOriginalAge;
    const float aOriginalTransX = g->mTransX;
    const float aOriginalTransY = g->mTransY;

    const auto& trail = Lawn::zenGarden->mSnailTrail;
    TOD_ASSERT(trail.count <= NUM_MOTION_TRAIL_FRAMES);
    for (int i = trail.count - 1; i >= 0; i--)
    {
        if (i % 2)
        {
            const MotionTrailFrame& aFrame = trail.At(i);
            float aDiffX = aFrame.mPosX - mPosX;
            float aDiffY = aFrame.mPosY - mPosY;

            int anAlpha = TodAnimateCurve(0, 11, i, 64, 16, Curves::Linear);
            g->mColor = Color(255, 255, 255, anAlpha);
            g->mColorizeImages = true;
            const auto phase = ReanimClock::SignedMulDiv(aFrame.mAnimClock,
                aStinkyReanim->mPeriodNs, aStinkyReanim->mFrameCount * ReanimClock::Frame);
            const auto q = aStinkyReanim->mFramePeriodNs;
            const auto remainder = phase % q;
            const bool reverse = aStinkyReanim->mAnimRate < 0;
            aStinkyReanim->mCurrentFrame = int(phase / q + (reverse && remainder != 0));
            const auto age = reverse && remainder != 0 ? q - remainder : remainder;
            aStinkyReanim->mStartTimeNs = ReanimClock::Subtract(aSampleTimeNs, age);
            aStinkyReanim->mFrameAgeNs = age;

            g->mTransX = aOriginalTransX + aDiffX;
            g->mTransY = aOriginalTransY + aDiffY;
            aStinkyReanim->Draw(g);

            g->mColorizeImages = false;
            // Floating-point addition/subtraction need not restore the input.
            g->mTransX = aOriginalTransX;
            g->mTransY = aOriginalTransY;
        }
    }
    aStinkyReanim->mCurrentFrame = aOriginalFrame;
    aStinkyReanim->mStartTimeNs = aOriginalStart;
    aStinkyReanim->mFrameAgeNs = aOriginalAge;

    if (mGridItemType == GridItemType::GRIDITEM_STINKY && mHighlighted)
    {
        aStinkyReanim->mEnableExtraAdditiveDraw = true;
        aStinkyReanim->mExtraAdditiveColor = Color(255, 255, 255, 196);
    }
    aStinkyReanim->Draw(g);
    aStinkyReanim->mEnableExtraAdditiveDraw = false;
}

//0x44D860
// GOTY @Patoke: 0x450B39
void GridItem::DrawCrater(Board& board, Graphics* g)
{
    const auto remainingNs=std::max<std::int64_t>(0,mStateEndTimeNs-static_cast<std::int64_t>(board.mLevelTimeNs));
    float aXPos = board.GridToPixelX(mGridX, mGridY) - 8.0f;
    float aYPos = board.GridToPixelY(mGridX, mGridY) + 40.0f;
    if (remainingNs < 250'000'000)
    {
        int anAlpha = TodAnimateCurveNs(250'000'000, 0, remainingNs, 255, 0, Curves::Linear);
        g->mColor = Color(255, 255, 255, anAlpha);
        g->mColorizeImages = true;
    }

    bool fading = remainingNs < 90'000'000'000;
    Image* aImage = IMAGE_CRATER;
    Rect aSource(0, 0, 90, 61);

    if (board.IsPoolSquare(mGridX, mGridY))
    {
        if (board.StageIsNight())
        {
            aImage = IMAGE_CRATER_WATER_NIGHT;
        }
        else
        {
            aImage = IMAGE_CRATER_WATER_DAY;
        }
        aSource = Rect(0, 0, 85, 53);

        if (fading)
        {
            aSource.mX = 85;
        }

		constexpr std::uint64_t CRATER_WAVE_PERIOD_NS = 2'000'000'000;
        float aPos = mGridY * PI + mGridX * PI * 0.25f;
		float aTime = static_cast<float>(double(board.mLevelTimeNs % CRATER_WAVE_PERIOD_NS) /
			CRATER_WAVE_PERIOD_NS) * PI * 2.0f;
        aYPos += sin(aPos + aTime) * 2.0f;
    }
    else if (board.StageHasRoof())
    {
        if (mGridX < 5)
        {
            aImage = IMAGE_CRATER_ROOF_LEFT;
            aSource = Rect(0, 0, 75, 87);
            aXPos += 16.0f;
            aYPos += -16.0f;
        }
        else
        {
            aImage = IMAGE_CRATER_ROOF_CENTER;
            aSource = Rect(0, 0, 75, 77);
            aXPos += 18.0f;
            aYPos += -9.0f;
        }

        if (fading)
        {
            aSource.mX = 75;
        }
    }
    else if (board.StageIsNight())
    {
        aSource.mX = 90;
        if (fading)
        {
            aImage = IMAGE_CRATER_FADING;
        }
    }
    else if (fading)
    {
        aImage = IMAGE_CRATER_FADING;
    }

    TodDrawImageRectF(g, aImage, aXPos, aYPos, aSource);
    g->mColorizeImages = false;
}

//0x44DB00
void GridItem::DrawScaryPot(Board& board, Graphics* g)
{
    const auto nowNs=static_cast<std::int64_t>(board.mLevelTimeNs);
    const auto transparencyNs=mTransparencyIncreasing
        ? std::clamp<std::int64_t>(nowNs-mTransparencyTimeNs,0,500'000'000)
        : std::max<std::int64_t>(0,mTransparencyTimeNs-nowNs);
    int aImageCol = (int)mGridItemState - (int)GridItemState::GRIDITEM_STATE_SCARY_POT_QUESTION;
    TOD_ASSERT(aImageCol >= 0 && aImageCol < 3);

    int aXPos = board.GridToPixelX(mGridX, mGridY) - 5;
    int aYPos = board.GridToPixelY(mGridX, mGridY) - 15;
    ReanimSprites::PlantShadow2.DrawCenterScaled(g, aXPos - 5.0f, aYPos + 72.0f, 1.3f, 1.3f);

    if (transparencyNs > 0)
    {
        g->DrawImage(IMAGE_SCARY_POT, aXPos, aYPos, Rect(aImageCol * 80, 0, 80, 101));

        Graphics aInsideGraphics(*g);
        if (mPot.type == ScaryPotType::SCARYPOT_SEED)
        {
            aInsideGraphics.mScaleX = 0.7f;
            aInsideGraphics.mScaleY = 0.7f;
            DrawSeedPacket(&aInsideGraphics, aXPos + 23.0f, aYPos + 33.0f, mPot.seed, SeedType::SEED_NONE, 0.0f, 255, false, false);
        }
        else if (mPot.type == ScaryPotType::SCARYPOT_ZOMBIE)
        {
            aInsideGraphics.mScaleX = 0.4f;
            aInsideGraphics.mScaleY = 0.4f;
            float aOffsetX = 6.0f;
            float aOffsetY = 19.0f;
            if (mPot.zombie == ZombieType::ZOMBIE_FOOTBALL)
            {
                aInsideGraphics.mScaleX = 0.4f;
                aInsideGraphics.mScaleY = 0.4f;
                aOffsetX = 1.0f;
                aOffsetY = 16.0f;
            }
            if (mPot.zombie == ZombieType::ZOMBIE_GARGANTUAR)
            {
                aInsideGraphics.mScaleX = 0.3f;
                aInsideGraphics.mScaleY = 0.3f;
                aOffsetX += 9.0f;
                aOffsetY += 7.0f;
            }
            Lawn::reanimatorCache->DrawCachedZombie(&aInsideGraphics, aXPos + aOffsetX, aYPos + aOffsetY, mPot.zombie);
        }
        else if (mPot.type == ScaryPotType::SCARYPOT_SUN)
        {
            Reanimation* sun = Effects::ReanimationTryToGet(mGridItemReanimID);
            for (int i = 0; sun && i < mPot.sunCount; i++)
            {
                float aOffsetX = 42.0f;
                float aOffsetY = 62.0f;
                switch (i)
                {
                case 1:     aOffsetX += 3.0f;       aOffsetY -= 20.0f;          break;
                case 2:     aOffsetX -= 6.0f;       aOffsetY -= 10.0f;          break;
                case 3:     aOffsetX += 6.0f;       aOffsetY -= 5.0f;           break;
                case 4:     aOffsetX += 5.0f;       aOffsetY -= 15.0f;          break;
                }

                sun->mOverlayMatrix.m02 = aXPos + aOffsetX;
                sun->mOverlayMatrix.m12 = aYPos + aOffsetY;
                sun->Draw(g);
            }
        }

        int aAlpha = TodAnimateCurveNs(0, 500'000'000, transparencyNs, 255, 58, Curves::Linear);
        g->mColorizeImages = true;
        g->mColor = Color(255, 255, 255, aAlpha);
    }

    g->DrawImage(IMAGE_SCARY_POT, aXPos, aYPos, Rect(aImageCol * 80, 101, 80, 101));
    if (mHighlighted)
    {
        g->mDrawMode = Graphics::DRAWMODE_ADDITIVE;
        g->mColorizeImages = true;
        if (transparencyNs == 0)
        {
            g->mColor = Color(255, 255, 255, 196);
        }
        g->DrawImage(IMAGE_SCARY_POT, aXPos, aYPos, Rect(aImageCol * 80, 101, 80, 101));
        g->mDrawMode = Graphics::DRAWMODE_NORMAL;
    }

    g->mColorizeImages = false;
}

//0x44DFD0
void GridItem::DrawLadder(Board& board, Graphics* g)
{
    int aXPos = board.GridToPixelX(mGridX, mGridY);
    int aYPos = board.GridToPixelY(mGridX, mGridY);
    const Sexy::TextureSource texture{MagnetAtlas::Texture, 0};
    constexpr auto sprite = size_t(MagnetAtlas::Sprite::REANIM_ZOMBIE_LADDER_5);
    const auto& crop = MagnetAtlas::Crops[sprite];
    Sexy::DrawAtlasImageScaled(g, texture, MagnetAtlas::Images[sprite],
        aXPos + 25.0f + crop.mX * 0.8f, aYPos - 4.0f + crop.mY * 0.8f, 0.8f, 0.8f);
}

/*
void GridItem::DrawSquirrel(Board& board, Graphics* g)
{
    int aXPos = board.GridToPixelX(mGridX, mGridY);
    int aYPos = board.GridToPixelY(mGridX, mGridY);
    if (mGridItemState == GridItemState::GRIDITEM_STATE_SQUIRREL_PEEKING)
    {
        aYPos += TodAnimateCurveNs(500'000'000, 0, mStateEndTimeNs-static_cast<std::int64_t>(board.mLevelTimeNs), 0, -40, Curves::BounceSlowMiddle);
    }
    else if (mGridItemState == GridItemState::GRIDITEM_STATE_SQUIRREL_RUNNING_UP)
    {
        aYPos += TodAnimateCurveNs(500'000'000, 0, mStateEndTimeNs-static_cast<std::int64_t>(board.mLevelTimeNs), 100, 0, Curves::EaseIn);
    }
    else if (mGridItemState == GridItemState::GRIDITEM_STATE_SQUIRREL_RUNNING_DOWN)
    {
        aYPos += TodAnimateCurveNs(500'000'000, 0, mStateEndTimeNs-static_cast<std::int64_t>(board.mLevelTimeNs), -100, 0, Curves::EaseIn);
    }
    else if (mGridItemState == GridItemState::GRIDITEM_STATE_SQUIRREL_RUNNING_LEFT)
    {
        aXPos += TodAnimateCurveNs(500'000'000, 0, mStateEndTimeNs-static_cast<std::int64_t>(board.mLevelTimeNs), 80, 0, Curves::EaseIn);
    }
    else if (mGridItemState == GridItemState::GRIDITEM_STATE_SQUIRREL_RUNNING_RIGHT)
    {
        aXPos += TodAnimateCurveNs(500'000'000, 0, mStateEndTimeNs-static_cast<std::int64_t>(board.mLevelTimeNs), -80, 0, Curves::EaseIn);
    }

    // @Patoke: assets, removed, perhaps add back?
    //g->DrawImage(IMAGE_SQUIRREL, aXPos, aYPos);
}
*/

//0x44E090
void GridItem::AddGraveStoneParticles(Board& board, std::int64_t birthNs)
{
    int aXOffset = board.mGridCelOffset[mGridX][mGridY][0];
    int aYOffset = board.mGridCelOffset[mGridX][mGridY][1];
    int aXPos = board.GridToPixelX(mGridX, mGridY) + 14 + aXOffset;
    int aYPos = board.GridToPixelY(mGridX, mGridY) + 78 + aYOffset;
    Effects::AddTodParticle(aXPos, aYPos, BoardDrawPlacement::LawnRow(mGridY, LawnApproachPosition::kGraveRise), ParticleEffect::PARTICLE_GRAVE_STONE_RISE, birthNs);
    Lawn::PlayFoley(FoleyType::FOLEY_DIRT_RISE);
}

//0x44E1B0
void GridItem::OpenPortal(Board& board, std::int64_t birthNs)
{
    BoardState::gridItems.mProjectilePortals.Invalidate();
    if (birthNs < 0)
        birthNs = static_cast<std::int64_t>(board.mLevelTimeNs);
    float aXPos = mGridX * 80.0f - 6.0f;
    float aYPos = board.GridToPixelY(0, mGridY) - 65.0f;
    Reanimation* aPortalReanim = Effects::ReanimationTryToGet(mGridItemReanimID);
    if (aPortalReanim == nullptr)
    {
        ReanimationType aReanimType = ReanimationType::REANIM_PORTAL_CIRCLE;
        if (mGridItemType == GridItemType::GRIDITEM_PORTAL_SQUARE)
        {
            aYPos += 25.0f;
            aXPos -= 4.0f;
            aReanimType = ReanimationType::REANIM_PORTAL_SQUARE;
        }
        mGridItemReanimID = Effects::NewReanimation(aXPos, aYPos, BoardDrawPlacement::BeforeBackdrop(), aReanimType, birthNs);
        aPortalReanim = Effects::ReanimationGet(mGridItemReanimID);

    }
    else
    {
        aPortalReanim->RebaseTime(birthNs);
        aPortalReanim->mOverlayMatrix.m02 = aXPos;
        aPortalReanim->mOverlayMatrix.m12 = aYPos;
    }

    Effects::RemoveParticle(mGridItemParticleID);

    aPortalReanim->PlayReanim(ReanimActions::Portal::anim_appear(aPortalReanim->mReanimationType), ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 12.0f);
    mStateEndTimeNs = Sexy::Deadline::Add(birthNs, aPortalReanim->mPeriodNs);
    Lawn::PlayFoley(FoleyType::FOLEY_PORTAL);
}

//0x44E360
void GridItem::ClosePortal(Board& board, std::int64_t birthNs)
{
    Reanimation* aPortalReanim = Effects::ReanimationTryToGet(mGridItemReanimID);
    if (aPortalReanim)
    {
        aPortalReanim->RebaseTime(birthNs < 0 ? static_cast<std::int64_t>(board.mLevelTimeNs) : birthNs);
        // 1073 0045167B passes "anim_dissapear"; this is a live closing track.
        aPortalReanim->PlayReanim(ReanimActions::Portal::anim_dissapear(aPortalReanim->mReanimationType), ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 12.0f);
    }

    Effects::RemoveParticle(mGridItemParticleID);

    mGridItemState = GridItemState::GRIDITEM_STATE_PORTAL_CLOSED;
    BoardState::gridItems.mProjectilePortals.Invalidate();
}

bool GridItem::IsOpenPortal()
{
	return mGridItemState != GridItemState::GRIDITEM_STATE_PORTAL_CLOSED && 
		(mGridItemType == GridItemType::GRIDITEM_PORTAL_CIRCLE || mGridItemType == GridItemType::GRIDITEM_PORTAL_SQUARE);
}

//0x44E400
static bool AdvancePortal(GridItem& item, Board& board, Reanimation& portal)
{
    if (item.mGridItemState == GRIDITEM_STATE_PORTAL_CLOSED)
        return portal.mLoopCount > 0;

    if (portal.mLoopType == ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD && portal.mLoopCount > 0)
    {
        const auto nowNs = static_cast<std::int64_t>(board.mLevelTimeNs);
        const auto pulseNs = item.mStateEndTimeNs > 0 ? std::min(item.mStateEndTimeNs, nowNs) : nowNs;
        portal.RebaseTime(pulseNs);
        portal.PlayReanim(ReanimActions::Portal::anim_pulse(portal.mReanimationType), ReanimLoopType::REANIM_LOOP, 0ms, 12.0f);

        ParticleEffect aEffect = ParticleEffect::PARTICLE_PORTAL_CIRCLE;
        float aXPos = item.mGridX * 80.0f + 13.0f;
        float aYPos = board.GridToPixelY(0, item.mGridY) - 39.0f;
        if (item.mGridItemType == GridItemType::GRIDITEM_PORTAL_SQUARE)
        {
            aEffect = ParticleEffect::PARTICLE_PORTAL_SQUARE;
            aXPos -= 8.0f;
            aYPos += 15.0f;
        }

        item.mGridItemParticleID = Effects::AddTodParticle(aXPos, aYPos, BoardDrawPlacement::BeforeBackdrop(),
            aEffect, pulseNs, 0, ParticleOwner::Board);
    }
    return false;
}

bool GridItem::UpdatePortal(Board& board)
{
    auto* portal = Effects::ReanimationGet(mGridItemReanimID);
    return portal && AdvancePortal(*this, board, *portal);
}

//0x44E520
void GridItem::UpdateScaryPot(Board& board)
{
    const bool revealed = (Cheats::todCheatKeys && App::widgetManager->mKeyDown[(int)KeyCode::KEYCODE_SHIFT]) ||
        board.HasPlanternNearPot(mGridX, mGridY);
    if(revealed!=mTransparencyIncreasing)
    {
        const auto previousNow=static_cast<std::int64_t>(board.mLevelTimeNs)-
            static_cast<std::int64_t>(Sexy::gUpdateIntervalNs);
        const auto value=mTransparencyIncreasing
            ? std::clamp<std::int64_t>(previousNow-mTransparencyTimeNs,0,500'000'000)
            : std::max<std::int64_t>(0,mTransparencyTimeNs-previousNow);
        mTransparencyTimeNs=revealed ? previousNow-value : previousNow+value;
        mTransparencyIncreasing=revealed;
    }

    // One animation per revealed sun pot. Keep it through subsequent fades
    // and let the board release it with the pot.
    if (mPot.type == SCARYPOT_SUN && mGridItemReanimID == REANIMATIONID_NULL &&
        (revealed || mTransparencyTimeNs > static_cast<std::int64_t>(board.mLevelTimeNs)))
    {
        const auto id = Effects::NewReanimation(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(),
            ReanimationType::REANIM_SUN, board.mLevelTimeNs);

        auto* sun = Effects::ReanimationGet(id);
        sun->ChangeLoopType(ReanimLoopType::REANIM_LOOP);
        sun->ApplyRate(6.0f);
        sun->mOverlayMatrix.m00 = 0.5f;
        sun->mOverlayMatrix.m11 = 0.5f;
        mGridItemReanimID = id;
    }
}

namespace
{
bool AdvanceRake(GridItem& item, Board& board, Reanimation* animation)
{
    if (item.mGridItemState != GRIDITEM_STATE_RAKE_TRIGGERED)
        return false;

    const auto now = static_cast<std::int64_t>(board.mLevelTimeNs);
    if (animation && animation->ShouldTriggerTimedEvent(0.8f))
    {
        if (auto* zombie = item.RakeFindZombie(board))
        {
            zombie->TakeDamage(now, Effects::animations->mVisualTimeNs, now, 1800, 0U);
            Lawn::PlayFoley(FoleyType::FOLEY_BONK);
        }
    }
    return now >= item.mStateEndTimeNs;
}

struct GridStep
{
    Board& board;
    const std::int64_t battleNow;
    const bool playing;
    const bool battleRunning;
    const std::uint64_t deltaNs = Sexy::gUpdateIntervalNs;

    explicit GridStep(Board& owner)
        : board(owner), battleNow(owner.mLevelTimeNs), playing(Lawn::gameScene == SCENE_PLAYING),
          battleRunning(owner.IsBattleClockRunning())
    {
    }

    bool Advance(GridItem& item) const
    {
        if (item.mGridItemParticleID != PARTICLECLUSTERID_NULL && battleRunning)
            Effects::particles->UpdateOwned(item.mGridItemParticleID, battleNow, deltaNs);
        if (item.mGridItemType == GRIDITEM_CRATER)
        {
            if (playing && battleNow >= item.mStateEndTimeNs)
                return true;
            if (!playing && item.mStateEndTimeNs != 0)
                item.mStateEndTimeNs += static_cast<std::int64_t>(deltaNs);
        }

        Reanimation* animation = nullptr;
        if (item.mGridItemReanimID != REANIMATIONID_NULL)
        {
            const auto now = item.mGridItemType == GRIDITEM_STINKY ? Effects::animations->mVisualTimeNs : battleNow;
            animation = Effects::ReanimationTryToGet(item.mGridItemReanimID);
            if (animation && animation->UpdateAt(now, deltaNs))
                return true;
        }

        switch (item.mGridItemType)
        {
        case GRIDITEM_PORTAL_CIRCLE:
        case GRIDITEM_PORTAL_SQUARE:
            return animation && AdvancePortal(item, board, *animation);
        case GRIDITEM_RAKE:
            return AdvanceRake(item, board, animation);
        case GRIDITEM_IZOMBIE_BRAIN:
            return item.mGridItemState == GRIDITEM_STATE_BRAIN_SQUISHED && battleNow >= item.mStateEndTimeNs;
        case GRIDITEM_SCARY_POT:
            item.UpdateScaryPot(board);
            break;
        default:
            break;
        }
        return false;
    }
};
}

//0x44E5E0
bool GridItem::Update(Board& board)
{
    return GridStep(board).Advance(*this);
}

//0x41D730
// A rake occupies [LAWN_XMIN + 80*c, LAWN_XMIN + 80*c + RakeWidth].
// 1073 0x451A33 accepts contact at either endpoint.
static constexpr unsigned RakeColumns(int left, int width)
{
	const int first = std::clamp((left - LAWN_XMIN - GridItem::RakeWidth + 79) / 80, 0, GRID_ITEM_COLUMNS);
	const int end = PlantCollisionPass::Column(left + width);
	return (1u << end) - (1u << first);
}

void Board::UpdateGridItems()
{
    auto& items = BoardState::gridItems;
    if (!items.Size())
        return;

    const GridStep step(*this);
    unsigned waitingCount = 0;
    for (const unsigned slot : AllocatedSlots(items))
    {
        auto& item = items[slot];
        if (step.Advance(item))
        {
            FreeGridItem(slot);
            continue;
        }
        if (item.mGridItemType == GRIDITEM_RAKE && item.RakeWaiting() &&
            static_cast<unsigned>(item.mGridY) < MAX_GRID_SIZE_Y)
            ++waitingCount;
    }

    if (!waitingCount)
        return;

    // Trigger before movement. The impact animation selects its own target later.
    for (int row = 0; row < MAX_GRID_SIZE_Y; ++row)
    {
        const unsigned occupied = OccupiedGridItemColumns(row);
        if (!occupied)
            continue;
        for (const auto poolSlot : NormalZombieSlotsInRow(row))
        {
            auto& zombie = BoardState::zombies[poolSlot];
            const auto hit = zombie.GetHorizontalZombieRect();
            unsigned cells = RakeColumns(hit.mX, hit.mWidth) & occupied;
            if (!cells || zombie.IsBobsledTeamWithSled() || !zombie.EffectedByDamage(1U, hit.mX))
                continue;
            for (; cells; cells &= cells - 1)
            {
                const int col = std::countr_zero(cells);
                for (auto slot = items.mCellHeads[row][col]; slot >= 0; slot = items.NextInCell(slot))
                {
                    auto& rake = items[slot];
                    if (rake.mGridItemType == GRIDITEM_RAKE && rake.RakeWaiting())
                    {
                        rake.TriggerRake(*this);
                        if (--waitingCount == 0)
                            return;
                    }
                }
            }
        }
    }
}

//0x44E6A0
Zombie* GridItem::RakeFindZombie(Board& board)
{
    Rect aRakeRect(mPosX, mPosY, RakeWidth, 80);

    // The rake ignores bosses and selects the earliest eligible pool slot.
    for (const auto poolSlot : board.NormalZombieSlotsInRow(mGridY))
    {
        auto& zombie = BoardState::zombies[poolSlot];
        if (!zombie.MayOverlapX(aRakeRect.mX, aRakeRect.mX + aRakeRect.mWidth) ||
            zombie.IsDeadOrDying() || zombie.IsBobsledTeamWithSled())
            continue;
        const auto hit = zombie.GetHorizontalZombieRect();
        if (GetRectOverlap(aRakeRect, hit) >= 0 && zombie.EffectedByDamage(1U, hit.mX))
            return &zombie;
    }
    return nullptr;
}

//0x44E780
void GridItem::TriggerRake(Board& board)
{
    Effects::ReanimationGet(mGridItemReanimID)->ApplyRate(20.0f);
    mStateEndTimeNs = static_cast<std::int64_t>(board.mLevelTimeNs) + 2'000'000'000;
    mGridItemState = GRIDITEM_STATE_RAKE_TRIGGERED;
    Lawn::PlayFoley(FOLEY_SWING);
}

bool GridItem::UpdateRake(Board& board)
{
    return AdvanceRake(*this, board, Effects::ReanimationTryToGet(mGridItemReanimID));
}
