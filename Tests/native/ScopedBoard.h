#pragma once
#include "Lawn/Board.h"

// Stack fixtures bypass the widget manager but use the real level lifetime.
class ScopedBoard : public Board
{
public:
    ScopedBoard() { BoardState::Initialize(*this); }
    ~ScopedBoard() override { BoardState::Release(*this); }
    ScopedBoard(const ScopedBoard&) = delete;
    ScopedBoard& operator=(const ScopedBoard&) = delete;
};
