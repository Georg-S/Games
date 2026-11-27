#include "GameCore/ConnectFour/GameLogic.hpp"

#include <algorithm>

namespace GameCore::cn4
{
	namespace
	{
		void setPieces(std::string& str, uint64_t pieces, char pieceChar)
		{
			while (pieces)
			{
				const int index = GameCore::lowestBitIndex(pieces);
				str[index] = pieceChar;
				GameCore::resetLowestBit(pieces);
			}
		}

		bool fourInARow(uint64_t pieces, int oneShiftValue, uint64_t maskAfterFirstShift)
		{
			const uint64_t buf = pieces & (pieces << (2 * oneShiftValue)) & maskAfterFirstShift;

			return (buf & (buf << oneShiftValue)) != 0;
		}
	} // namespace

	Board::Board(const std::string& str)
	{
		constexpr char kYellowPiece = '1';
		constexpr char kRedPiece = '2';

		assert(str.size() == static_cast<size_t>(kBoardHeight * kBoardWidth));
		for (int i = 0; i < (kBoardHeight * kBoardWidth); ++i)
		{
			const char c = str[i];
			const int row = i / kBoardWidth;
			const int column = i - (kBoardWidth * row);

			if (c == kYellowPiece)
			{
				GameCore::setBit(m_yellowPieces, i);
				m_occupiedColumnSize[column] = std::max(m_occupiedColumnSize[column], row + 1);
			}
			else if (c == kRedPiece)
			{
				GameCore::setBit(m_redPieces, i);
				m_occupiedColumnSize[column] = std::max(m_occupiedColumnSize[column], row + 1);
			}
		}
		m_occupied = m_redPieces | m_yellowPieces;
	}

	bool Board::isFull() const
	{
		return m_occupied == kFullBoardMask;
	}

	uint64_t Board::occupied() const
	{
		return m_occupied;
	}

	uint64_t Board::yellowPieces() const
	{
		return m_yellowPieces;
	}

	uint64_t Board::redPieces() const
	{
		return m_redPieces;
	}

	int Board::columnHeight(int column) const
	{
		assert(column >= 0 && column < kBoardWidth);

		return m_occupiedColumnSize[column];
	}

	void Board::makeMove(int column, PlayerColor color)
	{
		assert(column >= 0 && column < kBoardWidth);
		assert(m_occupiedColumnSize[column] < kBoardHeight);
		assert(color != PlayerColor::NONE);

		const int bitIndex = column + (kBoardWidth * m_occupiedColumnSize[column]);
		if (color == PlayerColor::RED)
			GameCore::setBit(m_redPieces, bitIndex);
		else
			GameCore::setBit(m_yellowPieces, bitIndex);

		++m_occupiedColumnSize[column];
		m_occupied = m_redPieces | m_yellowPieces;
	}

	PlayerColor Board::at(int column, int row) const
	{
		assert(column >= 0 && column < kBoardWidth && row >= 0 && row < kBoardHeight);
		const int bitIndex = column + (row * kBoardWidth);
		if (GameCore::isBitSet(m_redPieces, bitIndex))
			return PlayerColor::RED;
		if (GameCore::isBitSet(m_yellowPieces, bitIndex))
			return PlayerColor::YELLOW;

		return PlayerColor::NONE;
	}

	std::string Board::toString() const
	{
		std::string str(kBoardHeight * kBoardWidth, '0');
		setPieces(str, m_yellowPieces, '1');
		setPieces(str, m_redPieces, '2');

		return str;
	}

	bool operator<(const Board& lhs, const Board& rhs)
	{
		if (lhs.m_yellowPieces == rhs.m_yellowPieces)
			return lhs.m_redPieces < rhs.m_redPieces;

		return lhs.m_yellowPieces < rhs.m_yellowPieces;
	}

	bool operator==(const Board& lhs, const Board& rhs)
	{
		return lhs.m_yellowPieces == rhs.m_yellowPieces && lhs.m_redPieces == rhs.m_redPieces;
	}

	PlayerColor getPlayerWon(const Board& board)
	{
		if (hasPlayerWon(board.redPieces()))
			return PlayerColor::RED;
		if (hasPlayerWon(board.yellowPieces()))
			return PlayerColor::YELLOW;

		return PlayerColor::NONE;
	}

	bool isGameOver(const Board& board)
	{
		return board.isFull()
			|| hasPlayerWon(board.yellowPieces())
			|| hasPlayerWon(board.redPieces());
	}

	PlayerColor getNextPlayer(PlayerColor color)
	{
		assert(color != PlayerColor::NONE);

		return (color == PlayerColor::RED) ? PlayerColor::YELLOW : PlayerColor::RED;
	}

	bool hasPlayerWon(uint64_t playerPieces)
	{
		return verticalFourInARow(playerPieces)
			|| horizontalFourInARow(playerPieces)
			|| diagonalFourInARow(playerPieces);
	}

	bool verticalFourInARow(uint64_t pieces)
	{
		return fourInARow(pieces, kBoardWidth, kFullBoardMask);
	}

	bool horizontalFourInARow(uint64_t pieces)
	{
		return fourInARow(pieces, 1, kLeftTwoColumnsZeroMask);
	}

	bool diagonalFourInARow(uint64_t pieces)
	{
		return diagonalDownFourInARow(pieces) || diagonalUpFourInARow(pieces);
	}

	bool diagonalDownFourInARow(uint64_t pieces)
	{
		return fourInARow(pieces, kBoardWidth - 1, kRightTwoColumnsZeroMask);
	}

	bool diagonalUpFourInARow(uint64_t pieces)
	{
		return fourInARow(pieces, kBoardWidth + 1, kLeftTwoColumnsZeroMask);
	}

	bool isMovePossible(const Board& board, int column)
	{
		if (column < 0 || column >= kBoardWidth)
			return false;
		constexpr int kUppermostRowBitShift = 35;

		return !GameCore::isBitSet(board.occupied(), kUppermostRowBitShift + column);
	}

	std::vector<int> getAllPossibleMoves(const Board& board)
	{
		std::vector<int> result;
		result.reserve(kBoardWidth);
		for (int i = 0; i < kBoardWidth; ++i)
		{
			if (isMovePossible(board, i))
				result.push_back(i);
		}

		return result;
	}
} // namespace GameCore::cn4
