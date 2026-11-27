#pragma once

#include <optional>
#include <string>
#include <vector>

#include "GameCore/Chess/Vec2D.hpp"

namespace GameCore::chess
{
	inline constexpr const char* kDefaultStartFen = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

	/// Board square coordinate (x: 0..7 = files a..h, y: 0..7 = ranks 8..1).
	using Position = Vec2D<int>;

	/// Origin and destination squares for a chess move.
	struct Move
	{
		Position from = {};
		Position to = {};

		bool operator==(const Move& other) const { return from == other.from && to == other.to; }
		bool operator!=(const Move& other) const { return !(*this == other); }
	};

	std::string toChessPositionString(const Position& pos);
	std::optional<Position> toPositionFromChessString(const std::string& str);
	std::vector<std::string> stringSplit(std::string str, const std::string& delimiter);
} // namespace GameCore::chess
