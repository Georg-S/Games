#pragma once

#include <cassert>
#include <cstdint>
#include <string>
#include <vector>

#include "GameCore/BitUtility.hpp"

namespace GameCore::cn4
{
	inline constexpr int kBoardWidth = 7;
	inline constexpr int kBoardHeight = 6;
	inline constexpr uint64_t kRightTwoColumnsZeroMask = 1073538912159ull;
	inline constexpr uint64_t kRightColumnZeroMask = 2181708111807ull;
	inline constexpr uint64_t kLeftColumnZeroMask = 4363416223614ull;
	inline constexpr uint64_t kLeftTwoColumnsZeroMask = 4294155648636ull;
	inline constexpr uint64_t kFullBoardMask = 4398046511103ull;

	enum class PlayerColor : uint8_t
	{
		NONE = 0,
		YELLOW = 1,
		RED = 2
	};

	/// Bitboard representation of a 7x6 Connect Four board (row 0 = bottom).
	class Board
	{
	public:
		Board() = default;
		explicit Board(const std::string& str);

		bool isFull() const;
		uint64_t occupied() const;
		uint64_t yellowPieces() const;
		uint64_t redPieces() const;
		int columnHeight(int column) const;
		void makeMove(int column, PlayerColor color);
		PlayerColor at(int column, int row) const;
		std::string toString() const;

		friend bool operator<(const Board& lhs, const Board& rhs);
		friend bool operator==(const Board& lhs, const Board& rhs);

	private:
		uint64_t m_yellowPieces = 0;
		uint64_t m_redPieces = 0;
		uint64_t m_occupied = 0;
		int m_occupiedColumnSize[kBoardWidth] = {};
	};

	PlayerColor getPlayerWon(const Board& board);
	bool isGameOver(const Board& board);
	PlayerColor getNextPlayer(PlayerColor color);
	bool hasPlayerWon(uint64_t playerPieces);
	bool verticalFourInARow(uint64_t pieces);
	bool horizontalFourInARow(uint64_t pieces);
	bool diagonalFourInARow(uint64_t pieces);
	bool diagonalDownFourInARow(uint64_t pieces);
	bool diagonalUpFourInARow(uint64_t pieces);
	bool isMovePossible(const Board& board, int column);
	std::vector<int> getAllPossibleMoves(const Board& board);
} // namespace GameCore::cn4
