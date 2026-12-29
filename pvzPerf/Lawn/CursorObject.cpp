#include "Board.h"
#include "Cutscene.h"
#include "ZenGarden.h"
#include "LawnApp.h"
#include "CursorObject.h"
#include "GardenHudLayout.h"
#include "Resources.h"
#include "Sexy.TodLib/Reanimator.h"
#include "Sexy.TodLib/EffectSystem.h"
#include "widget/WidgetManager.h"
#include <chrono>

using namespace std::chrono_literals;

//0x438640
CursorObject::CursorObject()
{
    mType = SeedType::SEED_NONE;
    mImitaterType = SeedType::SEED_NONE;
    mSeedBankIndex = -1;
    mX = 0;
    mY = 0;
    mCursorType = CursorType::CURSOR_TYPE_NORMAL;
    mPickupID = PickupID::PICKUPID_NULL;
    mDuplicatorPlantID = PlantID::PLANTID_NULL;
    mCobCannonPlantID = PlantID::PLANTID_NULL;
    mGlovePlantID = PlantID::PLANTID_NULL;
    mReanimCursorID = ReanimationID::REANIMATIONID_NULL;
    mHammerEnd.mEndNs = 0;
    
    if (Lawn::IsWhackAZombieLevel()) EnsureHammerAnimation();

    mWidth = 80;
    mHeight = 80;
}

Reanimation& CursorObject::EnsureHammerAnimation()
{
    if (auto* animation = Effects::ReanimationTryToGet(mReanimCursorID))
        return *animation;

    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_HAMMER, true);
    const auto animationID = Effects::NewReanimation(-25.0f, 16.0f, BoardDrawPlacement::BeforeBackdrop(),
        ReanimationType::REANIM_HAMMER, Effects::animations->mVisualTimeNs);
    Reanimation* animation = Effects::ReanimationGet(animationID);
    animation->PlayReanim(ReanimActions::Hammer::anim_whack_zombie, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 24.0f);
    animation->Seek(1000);
    mReanimCursorID = animationID;
    return *animation;
}

//0x438780
void CursorObject::Update()
{
    if (!App::widgetManager->mMouseIn)
    {
        mVisible = false;
        return;
    }
    Update(App::widgetManager->mLastMouseX - UI::board->mX,
        App::widgetManager->mLastMouseY - UI::board->mY);
}

void CursorObject::Update(int x, int y)
{
    if (Lawn::gameScene != GameScenes::SCENE_PLAYING && !UI::board->mCutScene->IsInShovelTutorial())
    {
        mVisible = false;
        return;
    }

    // Canceling a held card can restore the hammer during an active touch.
    Reanimation* aCursorReanim = mCursorType == CURSOR_TYPE_HAMMER
        ? &EnsureHammerAnimation() : Effects::ReanimationTryToGet(mReanimCursorID);
    if (aCursorReanim)
    {
        if (aCursorReanim->UpdateAt(Effects::animations->mVisualTimeNs, Sexy::gUpdateIntervalNs))
            Effects::ReleaseOwnedReanimation(mReanimCursorID);
    }

    mVisible = true;
    // BeginDraw inherits Board's origin; the input position is already local.
    mX = x - 25;
    mY = y - 35;
}

void CursorObject::Die()
{
    Effects::RemoveReanimation(mReanimCursorID);
    mReanimCursorID = ReanimationID::REANIMATIONID_NULL;
}


//0x438820
void CursorObject::Draw(Graphics* g)
{
    Draw(g, App::widgetManager->mLastMouseX - UI::board->mX,
        App::widgetManager->mLastMouseY - UI::board->mY);
}

void CursorObject::Draw(Graphics* g, int x, int y)
{

    static constexpr auto CursorDrawCursorTypePlantFromBank = [](CursorObject& c, Graphics* g)
    {
    float aOffsetX = -10.0f;
    float aOffsetY = PlantDrawHeightOffset(UI::board ? static_cast<std::int64_t>(UI::board->mLevelTimeNs) : Effects::animations->mVisualTimeNs, UI::board, nullptr, c.mType, -1, -1) - 10.0f;
    if (Plant::IsFlying(c.mType) || c.mType == SeedType::SEED_GRAVEBUSTER)
    {
    aOffsetY += 30.0f;
    }
    aOffsetY -= 15.0f;
    if (Lawn::IsIZombieLevel())
    {
    aOffsetX -= 55.0f;
    aOffsetY -= 70.0f;
    }

    Plant::DrawSeedType(g, c.mType, c.mImitaterType, DrawVariation::VARIATION_NORMAL, aOffsetX, aOffsetY);
    };

    auto drawCursor = [this](Graphics* target) {
        switch (mCursorType)
        {
        case CursorType::CURSOR_TYPE_NORMAL:

            break;
        case CursorType::CURSOR_TYPE_PLANT_FROM_BANK:
        case CursorType::CURSOR_TYPE_PLANT_FROM_PICKUP:
        case CursorType::CURSOR_TYPE_PLANT_FROM_DUPLICATOR:
            CursorDrawCursorTypePlantFromBank(*this, target);
            break;
        case CursorType::CURSOR_TYPE_PLANT_FROM_GLOVE: {
            Plant* aPlant = BoardState::plants.Find(mGlovePlantID);
            if (!aPlant)
                break;
            PottedPlant* aPottedPlant = &Lawn::playerInfo->mPottedPlant[aPlant->Appearance().mPottedPlantIndex];
            if (UI::board->mBackground == BackgroundType::BACKGROUND_MUSHROOM_GARDEN ||
                UI::board->mBackground == BackgroundType::BACKGROUND_ZOMBIQUARIUM)
            {
                Lawn::zenGarden->DrawPottedPlant(Effects::animations->mVisualTimeNs, target, -10.0f,
                                                        -10.0f, aPottedPlant, 1.0f, false);
            }
            else
            {
                Lawn::zenGarden->DrawPottedPlant(Effects::animations->mVisualTimeNs, target, -22.0f,
                                                        -38.0f, aPottedPlant, 1.0f, true);
            }
            break;
        }
        case CursorType::CURSOR_TYPE_PLANT_FROM_WHEEL_BARROW: {
            PottedPlant* aPottedPlant = Lawn::zenGarden->GetPottedPlantInWheelbarrow();
            if (UI::board->mBackground == BackgroundType::BACKGROUND_MUSHROOM_GARDEN ||
                UI::board->mBackground == BackgroundType::BACKGROUND_ZOMBIQUARIUM)
            {
                Lawn::zenGarden->DrawPottedPlant(Effects::animations->mVisualTimeNs, target, -10.0f,
                                                        -10.0f, aPottedPlant, 1.0f, false);
            }
            else
            {
                Lawn::zenGarden->DrawPottedPlant(Effects::animations->mVisualTimeNs, target, -22.0f,
                                                        -38.0f, aPottedPlant, 1.0f, true);
            }
            break;
        }
        case CursorType::CURSOR_TYPE_SHOVEL:
            target->DrawImage(IMAGE_SHOVEL, 10, -30);
            break;
        case CursorType::CURSOR_TYPE_HAMMER:
            if (auto* animation = Effects::ReanimationTryToGet(this->mReanimCursorID))
                animation->Draw(target);
            break;
        case CursorType::CURSOR_TYPE_COBCANNON_TARGET: {
            HitResult aHitResult;
            UI::board->MouseHitTest(this->mX + 25, this->mY + 35, &aHitResult);
            if (aHitResult.mObjectType == GameObjectType::OBJECT_TYPE_NONE && this->mY + 35 >= 80)
            {
                target->DrawImage(IMAGE_COBCANNON_TARGET, -11, 7,
                                  Rect(0, 0, IMAGE_COBCANNON_TARGET->mWidth, IMAGE_COBCANNON_TARGET->mHeight));
            }
            break;
        }
        case CursorType::CURSOR_TYPE_WATERING_CAN: {
            if (Lawn::playerInfo->mPurchases[(int)StoreItem::STORE_ITEM_GOLD_WATERINGCAN])
            {
                target->DrawImage(IMAGE_ZEN_GOLDTOOLRETICLE, -62, -37);
                target->DrawImage(IMAGE_WATERINGCANGOLD, -3, 12);
            }
            else
            {
                target->DrawImage(IMAGE_WATERINGCAN, -3, 12);
            }
            break;
        }
        case CursorType::CURSOR_TYPE_FERTILIZER:
            target->DrawImage(IMAGE_FERTILIZER, -15, 0);
            break;
        case CursorType::CURSOR_TYPE_BUG_SPRAY:
            target->DrawImage(IMAGE_BUG_SPRAY, -9, -1);
            break;
        case CursorType::CURSOR_TYPE_PHONOGRAPH:
            target->DrawImage(IMAGE_PHONOGRAPH, -17, 10);
            break;
        case CursorType::CURSOR_TYPE_CHOCOLATE:
            target->DrawImage(IMAGE_CHOCOLATE, -2, -8);
            break;
        case CursorType::CURSOR_TYPE_GLOVE:
            target->DrawImage(IMAGE_ZEN_GARDENGLOVE, -17, 15);
            break;
        case CursorType::CURSOR_TYPE_MONEY_SIGN:
            target->DrawImage(IMAGE_ZEN_MONEYSIGN, -17, -10);
            break;
        case CursorType::CURSOR_TYPE_WHEEELBARROW: {
            PottedPlant* aPottedPlant = Lawn::zenGarden->GetPottedPlantInWheelbarrow();
            if (aPottedPlant)
            {
                target->DrawImage(IMAGE_ZEN_WHEELBARROW, -20, -23);
                if (aPottedPlant->mPlantAge == PottedPlantAge::PLANTAGE_SMALL)
                {
                    Lawn::zenGarden->DrawPottedPlant(Effects::animations->mVisualTimeNs, target, 10.0f,
                                                            -35.0f, aPottedPlant, 0.6f, true);
                }
                else if (aPottedPlant->mPlantAge == PottedPlantAge::PLANTAGE_MEDIUM)
                {
                    Lawn::zenGarden->DrawPottedPlant(Effects::animations->mVisualTimeNs, target, 15.0f,
                                                            -25.0f, aPottedPlant, 0.5f, true);
                }
                else
                {
                    Lawn::zenGarden->DrawPottedPlant(Effects::animations->mVisualTimeNs, target, 21.0f,
                                                            -15.0f, aPottedPlant, 0.4f, true);
                }
            }
            else
            {
                target->DrawImage(IMAGE_ZEN_WHEELBARROW, -20, -30);
            }
            break;
        }
        case CursorType::CURSOR_TYPE_TREE_FOOD:
            target->DrawImage(IMAGE_TREEFOOD, -15, 0);
            break;
        default:
            break;
        }
    };
    const unsigned aCursorIndex = static_cast<unsigned>(mCursorType);
    if (aCursorIndex <= static_cast<unsigned>(CursorType::CURSOR_TYPE_TREE_FOOD))
    {
        if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN ||
            Lawn::gameMode == GameMode::GAMEMODE_TREE_OF_WISDOM)
        {
            // BeginDraw already applied the stored cursor origin. Refresh only
            // its presentation against this pointer, without shifting plants.
            Graphics cursor(*g);
            cursor.Translate(x - 25 - mX, y - 35 - mY);
            drawCursor(&cursor);
        }
        else
            drawCursor(g);
    }

}

//0x438D50
CursorPreview::CursorPreview()
{
    mX = 0;
    mY = 0;
    mGridX = 0;
    mGridY = 0;
    mVisible = false;
    mWidth = 80;
    mHeight = 80;
}

//0x438DA0
void CursorPreview::Update()
{
    Update(App::widgetManager->mLastMouseX - UI::board->mX,
        App::widgetManager->mLastMouseY - UI::board->mY);
}

void CursorPreview::Update(int x, int y)
{
    if (Lawn::gameScene != GameScenes::SCENE_PLAYING && !UI::board->mCutScene->IsInShovelTutorial())
    {
        mVisible = false;
        return;
    }

    SeedType aSeedType = UI::board->GetSeedTypeInCursor();
    const auto cell = UI::board->PlantingPixelToGrid(x, y, aSeedType);
    mGridX = cell.mX;
    mGridY = cell.mY;
    if (mGridX >= 0 && mGridX < MAX_GRID_SIZE_X && mGridY >= 0 && mGridY < MAX_GRID_SIZE_Y)
    {
        bool aShow = false;
        if (UI::board->IsPlantInCursor() && UI::board->CanPlantAt(mGridX, mGridY, aSeedType) == PlantingReason::PLANTING_OK)
        {
            aShow = true;
        }
        else if (UI::board->mCursorObject->mCursorType == CursorType::CURSOR_TYPE_WHEEELBARROW)
        {
            if (Lawn::zenGarden->GetPottedPlantInWheelbarrow() && UI::board->CanPlantAt(mGridX, mGridY, aSeedType) == PlantingReason::PLANTING_OK)
            {
                aShow = true;
            }
        }

        if (aShow)
        {
            mX = UI::board->GridToPixelX(mGridX, mGridY);
            mY = UI::board->GridToPixelY(mGridX, mGridY);
            mVisible = true;
            return;
        }
    }

    mVisible = false;
}

//0x438EB0
void CursorPreview::Draw(Graphics* g)
{
    SeedType aSeedType = UI::board->GetSeedTypeInCursor();
    if (aSeedType == SeedType::SEED_NONE)
        return;

    g->mColorizeImages = true;
    g->mColor = Color(255, 255, 255, 100);

    PottedPlant* aPottedPlant = nullptr;
    if (UI::board->mCursorObject->mCursorType == CursorType::CURSOR_TYPE_WHEEELBARROW || UI::board->mCursorObject->mCursorType == CursorType::CURSOR_TYPE_PLANT_FROM_WHEEL_BARROW)
    {
        aPottedPlant = Lawn::zenGarden->GetPottedPlantInWheelbarrow();
    }
    else if (UI::board->mCursorObject->mCursorType == CursorType::CURSOR_TYPE_PLANT_FROM_GLOVE)
    {
        auto* plant = BoardState::plants.Find(UI::board->mCursorObject->mGlovePlantID);
        if (!plant)
            return;
        aPottedPlant = &Lawn::playerInfo->mPottedPlant[plant->Appearance().mPottedPlantIndex];
    }

    if (aPottedPlant)
    {
        bool aDrawPot = true;
        if (UI::board->mBackground == BackgroundType::BACKGROUND_MUSHROOM_GARDEN || UI::board->mBackground == BackgroundType::BACKGROUND_ZOMBIQUARIUM)
        {
            aDrawPot = false;
        }
        Lawn::zenGarden->DrawPottedPlant(Effects::animations->mVisualTimeNs, g, 0.0f, 0.0f, aPottedPlant, 1.0f, aDrawPot);
    }
    else
    {
        float aOffsetX, aOffsetY;
        if (Lawn::IsIZombieLevel())
        {
            float aHeight = PlantDrawHeightOffset(static_cast<std::int64_t>(UI::board->mLevelTimeNs), UI::board, nullptr, aSeedType, mGridX, mGridY);
            if (aSeedType == SeedType::SEED_ZOMBIE_GARGANTUAR)
            {
                aHeight -= 30.0f;
            }

            aOffsetY = aHeight - 78.0f;
            aOffsetX = -49.0f;
        }
        else
        {
            aOffsetY = PlantDrawHeightOffset(static_cast<std::int64_t>(UI::board->mLevelTimeNs), UI::board, nullptr, aSeedType, mGridX, mGridY);
            aOffsetX = 0.0f;
        }

        Plant::DrawSeedType(g, UI::board->mCursorObject->mType, UI::board->mCursorObject->mImitaterType, DrawVariation::VARIATION_NORMAL, aOffsetX, aOffsetY);
    }

    if (Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_COLUMN)
    {
        for (int y = 0; y < MAX_GRID_SIZE_Y; y++)
        {
            if (y != mGridY && UI::board->CanPlantAt(mGridX, y, aSeedType) == PlantingReason::PLANTING_OK)
            {
                float aOffsetY = 85.0f * (y - mGridY) + PlantDrawHeightOffset(static_cast<std::int64_t>(UI::board->mLevelTimeNs), UI::board, nullptr, aSeedType, mGridX, y);
                Plant::DrawSeedType(g, UI::board->mCursorObject->mType, UI::board->mCursorObject->mImitaterType, DrawVariation::VARIATION_NORMAL, 0.0f, aOffsetY);
            }
        }
    }

    g->mColorizeImages = false;
}
