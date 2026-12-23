#pragma once
#include "SexyAppFramework/misc/Rect.h"
#include "SexyAppFramework/graphics/GameViewport.h"
#include "GameConstants.h"
class Board;
class LawnApp;
class SeedBank;
namespace Sexy { class Graphics; }
namespace LandscapeHud {
inline constexpr int SidebarWidth = 150;
inline constexpr int CoinBankShift = Sexy::GameViewport::LandscapeMinimumWidth - BOARD_WIDTH;
bool Enabled(const LawnApp& app);
void SetPreference(LawnApp& app, bool requested);
// All HUD rectangles are Board-local window anchors, independent of the world camera.
Sexy::Rect BankBounds(const Board& board);
Sexy::Rect ConveyorClip(const Sexy::Rect& bank, int index);
Sexy::Rect PacketBounds(const Board& board, int index);
Sexy::Rect PacketBounds(const SeedBank& bank, const Sexy::Rect& bounds, int index, bool conveyor);
Sexy::Rect SunBounds(const Board& board);
Sexy::Rect ShovelBounds(const Board& board);
void DrawBank(SeedBank& bank, Sexy::Graphics* graphics);

}
