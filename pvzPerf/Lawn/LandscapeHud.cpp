#include "LandscapeHud.h"
#include "Board.h"
#include "Widget/SeedChooserScreen.h"
#include "graphics/DDInterface.h"
#include "widget/WidgetManager.h"
#include "SeedPacket.h"
#include "graphics/Image.h"
#include "misc/SexyMatrix.h"
#include "LawnApp.h"
#include "Resources.h"
#include "graphics/Graphics.h"
#include <algorithm>

using namespace Sexy;
namespace {
constexpr int InnerSlots = 8;
constexpr int Border = 8;
constexpr int Gap = 1; // Same as the desktop ten-card bank.
constexpr int Pitch = SEED_PACKET_HEIGHT + Gap;
constexpr int WoodHeight(int slots) {
    return 2 * Border + slots * Pitch - Gap;
}
constexpr int InnerX = 78; // End of the sun panel in SeedBank.png
constexpr int Rail = 8;    // Original vertical divider at [70,78)
constexpr int OuterX = InnerX - Rail - SEED_PACKET_WIDTH;
constexpr int RollerFrameHeight = 16;
constexpr int BeltWidth = SEED_PACKET_WIDTH + 2 * Border;
constexpr int RollerInset = 7; // PC backdrop is 86 px tall, roller occupies [63,79).
constexpr int BankHeight = WoodHeight(InnerSlots);
static_assert(BankHeight <= BOARD_HEIGHT);
constexpr int OuterTop = Border + (InnerSlots - (SEEDBANK_MAX - InnerSlots)) * Pitch;
}
namespace LandscapeHud {
bool Enabled(const LawnApp& app) {
    return app.mLandscapeUIActive && Lawn::gameMode != GAMEMODE_MINIGAME_SLOT_MACHINE &&
        Lawn::gameMode != GAMEMODE_LIMBO_ZEN_GARDEN && Lawn::gameMode != GAMEMODE_TREE_OF_WISDOM;
}

void SetPreference(LawnApp& app, bool requested) {
    app.mLandscapeUI = requested;
    const int width = app.mDDInterface->mDisplayWidth;
    const int height = app.mDDInterface->mDisplayHeight;
#if defined(__ANDROID__) || defined(PVZ_IOS)
    constexpr bool mobile = true;
#else
    constexpr bool mobile = false;
#endif
    const bool active = SelectLandscapeUI(requested, mobile, width, height);
    if (active == app.mLandscapeUIActive) return;
    app.mLandscapeUIActive = active;
    if (app.mBoard && app.mBoard->mLandscapeHud != Enabled(app)) {
        app.mBoard->mLandscapeHud = Enabled(app);
        if (app.mSeedChooserScreen) app.mSeedChooserScreen->RefreshHudLayout();
    }
    // Let the normal window event loop resize the canvas outside the checkbox callback.
    if (width > 0 && height > 0 && GameViewport::Fit(width,height).width < GameViewport::LandscapeMinimumWidth) {
        app.mNativeResizePending = true;
    }
    app.mWidgetManager->MarkAllDirty();
}

static float BankSlide(const Board& board) {
    return std::clamp(board.mSeedBank->mY,-87.0f,0.0f)*SidebarWidth/87;
}
Rect BankBounds(const Board& board) {
    // Reuse the existing intro progress, changing its presentation axis only.
    const int slide=static_cast<int>(BankSlide(board));
    return {board.mApp->mScreenBounds.mX-board.mX+slide,-board.mY,SidebarWidth,BankHeight};
}
// Project the canonical horizontal bank onto two upward-moving lanes.
// A card belongs to the overflow lane only while it occupies slot 9 or 10.
static constexpr int PacketX(int index) {
    return index < InnerSlots ? InnerX : OuterX;
}

Rect ConveyorClip(const Rect& bank, int index) {
    const int top = index < InnerSlots ? Border : OuterTop;
    return {bank.mX + PacketX(index) - Border, bank.mY + top, BeltWidth, BankHeight - Border - top};
}

static float PacketY(const SeedBank& bank, int index, bool conveyor) {
    const int restingY = index < InnerSlots ? Border + index * Pitch : OuterTop + (index - InnerSlots) * Pitch;
    if (!conveyor) return float(restingY);
    const auto& packet = bank.mSeedPackets[index];
    const float offset = packet.mX - (91 + index * SEED_PACKET_WIDTH) + packet.ConveyorDrawOffset();
    return restingY + offset * Pitch / (SEED_PACKET_WIDTH + 1);
}

Rect PacketBounds(const Board& board, int index) {
    return PacketBounds(*board.mSeedBank, BankBounds(board), index, board.HasConveyorBeltSeedBank());
}
Rect PacketBounds(const SeedBank& bank, const Rect& bounds, int index, bool conveyor) {
    return {bounds.mX + PacketX(index), bounds.mY + FloatRoundToInt(PacketY(bank,index,conveyor)),
        SEED_PACKET_WIDTH, SEED_PACKET_HEIGHT};
}
Rect SunBounds(const Board& board) {
    const auto bank=BankBounds(board);
    return {bank.mX,bank.mY,IMAGE_SUNBANK->mWidth,IMAGE_SUNBANK->mHeight};
}
Rect ShovelBounds(const Board& board) {
    return {board.mApp->mScreenBounds.mX - board.mX, IMAGE_SUNBANK->mHeight - board.mY, IMAGE_SHOVELBANK->mWidth, IMAGE_SHOVELBANK->mHeight};
}
// Keep the end caps and sample the straight part of each PC wood strip
// between them. Both outside edges use the right edge of SeedBank.png.
static void DrawWoodStrip(Graphics& g, int x, int y, int height, int sourceX, int width, bool mirror, int trimShadow = 0) {
    auto* wood = IMAGE_SEEDBANK;
    const auto strip = [&](int dy, int h, int sy, int sh, int trim = 0) {
        g.DrawImageMirror(wood, Rect(x,y+dy,width,h), Rect(sourceX+trim,sy,width-trim,sh), mirror);
    };
    strip(0, Border, 0, Border);
    strip(Border, height-2*Border, Border, wood->mHeight-2*Border, trimShadow);
    strip(height-Border, Border, wood->mHeight-Border, Border);
}

static void DrawWood(Graphics& g, const Rect& bank, int count) {
    if (count <= 0) return;
    constexpr int lane = SEED_PACKET_WIDTH + Rail;
    const int source = IMAGE_SEEDBANK->mWidth - lane;
    const int height = WoodHeight(std::min(count, InnerSlots));
    DrawWoodStrip(g,bank.mX+InnerX,bank.mY,height,source,lane,false);

    // The shadow on the first column of the divider would cut across both
    // horizontal joints. Use one uninterrupted strip of the lit face instead.
    constexpr int divider = InnerX - Rail;
    DrawWoodStrip(g,bank.mX+divider,bank.mY,height,divider,Rail,false,1);
    if (count > InnerSlots) {
        const int outerHeight = WoodHeight(count-InnerSlots);
        DrawWoodStrip(g,bank.mX+OuterX-Rail,bank.mY+OuterTop-Border,outerHeight,source,lane,true);
    }
}

// Rotate an unscaled crop. Source X always runs down the screen, so both
// lanes advance upwards with the same animation phase.
static void DrawBeltCrop(Graphics& g, Image* image, const Rect& src, int left, int top) {
    SexyMatrix3 matrix;
    matrix.LoadIdentity();
    matrix.m00 = matrix.m11 = 0;
    matrix.m01 = -1.0f;
    matrix.m10 = 1.0f;
    g.DrawImageMatrix(image, matrix, src, left + src.mHeight * 0.5f, top + src.mWidth * 0.5f);
}

static void DrawVerticalBelt(Graphics& g, const Rect& bank, int frame, bool outer) {
    const int length = outer ? WoodHeight(SEEDBANK_MAX - InnerSlots) : BankHeight;
    const int top = bank.mY + BankHeight - length;
    const int left = bank.mX + (outer ? OuterX : InnerX) - Border;
    const int rollerX = left + RollerInset;
    auto* base = IMAGE_CONVEYORBELT_BACKDROP;

    // Cut out the stripe through the two centre rivets on the end plates.
    // The short lane shares its right edge with the long lane.
    const auto plate = [&](int dst, int src, int size) {
        constexpr int half = BeltWidth / 2;
        const int trim = outer ? Rail : 0;
        DrawBeltCrop(g,base,Rect(src,base->mHeight-half,size,half),left,top+dst);
        DrawBeltCrop(g,base,Rect(src,trim,size,half-trim),left+half,top+dst);
    };
    if (outer) {
        constexpr int end = 40;
        plate(0,0,end);
        plate(end,226,length-2*end);
        plate(length-end,base->mWidth-end,end);
    } else {
        constexpr int splice = 100;
        const int extra = length - base->mWidth;
        plate(0,0,splice);
        plate(splice,splice-extra,extra);
        plate(splice+extra,splice,base->mWidth-splice);
    }

    // The HD roller art repeats every 18 logical pixels. Avoid the faded
    // ends of the source sheet and restart on the same phase at each join.
    constexpr int tile = 27 * 18;
    const int run = length - 2*RollerInset;
    for (int offset=0; offset<run; offset+=tile) {
        const Rect crop(8,frame*RollerFrameHeight,std::min(tile,run-offset),RollerFrameHeight);
        DrawBeltCrop(g,IMAGE_CONVEYORBELT,crop,rollerX,top+RollerInset+offset);
    }
}

void DrawBank(SeedBank& bank,Graphics* graphics) {
    auto& board=*bank.mBoard;
    Graphics g(*graphics);
    const float slide=BankSlide(board);
    g.TranslateF(-bank.mX + (slide-static_cast<int>(slide)), -bank.mY);
    const auto bounds=BankBounds(board);
    g.ClipRect(bounds);
    const bool conveyor = board.HasConveyorBeltSeedBank();
    if (conveyor) {
        const int frame = int(Sexy::NsToTicks(bank.mBeltPhaseNs) / 4 % 6);
        DrawVerticalBelt(g, bounds, frame, false);
        if (bank.mNumPackets > InnerSlots && bank.mSeedPackets[InnerSlots].mPacketType != SEED_NONE)
            DrawVerticalBelt(g, bounds, frame, true);
    } else {
        Graphics sun(*graphics);
        sun.mTransX += slide-static_cast<int>(slide);
        bank.DrawSun(&sun);
        DrawWood(g, bounds, bank.mNumPackets);
    }
    UpgradeBases bases;
    for (int i=0; i<bank.mNumPackets; ++i) {
        auto& packet=bank.mSeedPackets[i];
        if(packet.mPacketType==SEED_NONE||!packet.mVisible) continue;
        Graphics card(g);
        if (conveyor) card.ClipRect(ConveyorClip(bounds, i));
        card.mTransX += bounds.mX + PacketX(i);
        card.mTransY += bounds.mY + PacketY(bank,i,conveyor);
        packet.Draw(&card, &bases);
    }
}
}
