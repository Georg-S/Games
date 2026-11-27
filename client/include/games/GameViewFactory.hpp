#pragma once

#include <cstdint>

#include "games/GameView.hpp"

/// Creates the appropriate GameView subclass for a given GameType.
GameView* createGameView(uint16_t gameType, QWidget* parent = nullptr);
