#pragma once
#include <array>

namespace GardenHudLayout {

struct Frame {
    int left;
    int right;
    int top;
};

constexpr Frame ViewportInBoard(int viewportLeft, int viewportWidth, int boardX, int boardY) {
    return {viewportLeft - boardX, viewportLeft + viewportWidth - boardX, -boardY};
}

constexpr int RightButtonX(int originalX, const Frame& frame) {
    return frame.right - (800 - originalX);
}

constexpr int NextGardenX(const Frame& frame, int buttonWidth) {
    return RightButtonX(628, frame) - buttonWidth;
}

constexpr int CursorInBoard(int mouseWorld, int boardOrigin, int grabOffset) {
    return mouseWorld - boardOrigin - grabOffset;
}

// Slots follow WATERING_CAN..NEXT_GARDEN; tree food does not affect the
// ordinary garden's fully unlocked bank alignment.
struct ToolButtons {
    std::array<int, 10> x;
    int y;
};

// A hit test can stop at the first matching slot. Drawing consumes all positions.
template<class Visit>
constexpr void VisitToolPositions(const std::array<bool, 10>& available,
    const Frame& frame, bool treeOfWisdom, int arrowButtonWidth, Visit visit) {
    int x = frame.left;
    for (int slot = 0; slot < 10; ++slot) {
        if (slot != 8 && !available[slot]) {
            x += 30;
            break;
        }
    }
    for (int slot = 0; slot < 9; ++slot) {
        const int left = treeOfWisdom && slot == 8 ? frame.left + 30 : x;
        if (!visit(slot, left))
            return;
        if (available[slot])
            x += 70;
    }
    visit(9, NextGardenX(frame, arrowButtonWidth));
}

constexpr ToolButtons LayoutTools(const std::array<bool, 10>& available,
    const Frame& frame, bool treeOfWisdom, int fadeOffset, int arrowButtonWidth) {
    ToolButtons positions{{}, frame.top + fadeOffset};
    VisitToolPositions(available, frame, treeOfWisdom, arrowButtonWidth, [&](int slot, int x) {
        positions.x[slot] = x;
        return true;
    });
    return positions;
}

}
