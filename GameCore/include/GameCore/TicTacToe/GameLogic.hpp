#pragma once

#include <cassert>
#include <cstdint>
#include <string>
#include <vector>

#include "GameCore/BitUtility.hpp"

namespace GameCore::ttt
{
	/// 3x3 board coordinates for a Tic-Tac-Toe move.
	struct Move
	{
		Move() = default;
		Move(int x, int y) : x(x), y(y) {}
		explicit Move(int rawMove)
			: x(rawMove % 3)
			, y(rawMove / 3)
		{
		}

		int raw() const { return y * 3 + x; }

		bool operator==(const Move& other) const { return x == other.x && y == other.y; }
		bool operator!=(const Move& other) const { return !(*this == other); }

		int x = 0;
		int y = 0;
	};

	enum class PlayerColor : uint8_t
	{
		NONE = 0,
		CROSS = 1,
		DOT = 2
	};

	/// Bitboard representation of a 3x3 Tic-Tac-Toe board.
	class Board
	{
	public:
		Board() = default;
		explicit Board(const std::string& str);

		void makeMove(int pos, PlayerColor color);
		void makeMove(const Move& move, PlayerColor color);
		bool isBoardFull() const;
		bool isMovePossible(int pos) const;
		bool isMovePossible(const Move& move) const;
		PlayerColor at(int x, int y) const;
		PlayerColor at(int pos) const;
		uint32_t getPieces(PlayerColor color) const;
		uint32_t occupied() const;
		std::string toString() const;

		friend bool operator<(const Board& lhs, const Board& rhs);
		friend bool operator==(const Board& lhs, const Board& rhs);

		static constexpr uint32_t kFullBoard = 511u;

	private:
		uint32_t m_crosses = 0;
		uint32_t m_dots = 0;
		uint32_t m_occupied = 0;
	};

	bool isGameOver(const Board& board);
	bool playerWon(const Board& board, PlayerColor color);
	bool horizontalThreeInARow(uint32_t pieces);
	bool verticalThreeInARow(uint32_t pieces);
	bool diagonalThreeInARow(uint32_t pieces);
	PlayerColor getNextPlayer(PlayerColor color);

	template <typename T>
	std::vector<T> getAllPossibleMoves(const Board& board)
	{
		std::vector<T> moves;
		uint32_t remaining = (~board.occupied()) & Board::kFullBoard;
		while (remaining)
		{
			const int move = GameCore::lowestBitIndex(remaining);
			moves.emplace_back(move);
			GameCore::resetLowestBit(remaining);
		}

		return moves;
	}
} // namespace GameCore::ttt
