#include "GameCore/TicTacToe/GameLogic.hpp"

namespace GameCore::ttt
{
	Move::Move(int x, int y)
		: x(x)
		, y(y)
	{
	}

	Move::Move(int rawMove)
		: x(rawMove % 3)
		, y(rawMove / 3)
	{
	}

	int Move::raw() const
	{
		return y * 3 + x;
	}

	bool Move::operator==(const Move& other) const
	{
		return x == other.x && y == other.y;
	}

	bool Move::operator!=(const Move& other) const
	{
		return !(*this == other);
	}

	Board::Board(const std::string& str)
	{
		assert(str.size() == 9);
		for (int i = 0; i < 9; ++i)
		{
			if (str[i] == 'X')
				GameCore::setBit(m_crosses, i);
			else if (str[i] == 'O')
				GameCore::setBit(m_dots, i);
		}
		m_occupied = m_crosses | m_dots;
	}

	void Board::makeMove(int pos, PlayerColor color)
	{
		assert(pos >= 0 && pos < 9);
		assert(color != PlayerColor::NONE);

		if (color == PlayerColor::CROSS)
			GameCore::setBit(m_crosses, pos);
		else
			GameCore::setBit(m_dots, pos);

		m_occupied = m_crosses | m_dots;
	}

	void Board::makeMove(const Move& move, PlayerColor color)
	{
		makeMove(move.raw(), color);
	}

	bool Board::isBoardFull() const
	{
		return m_occupied == kFullBoard;
	}

	bool Board::isMovePossible(int pos) const
	{
		if (pos < 0 || pos >= 9)
			return false;

		return !GameCore::isBitSet(m_occupied, pos);
	}

	bool Board::isMovePossible(const Move& move) const
	{
		if (move.x < 0 || move.x >= 3 || move.y < 0 || move.y >= 3)
			return false;

		return isMovePossible(move.raw());
	}

	PlayerColor Board::at(int x, int y) const
	{
		assert(x >= 0 && x < 3 && y >= 0 && y < 3);

		return at(x + y * 3);
	}

	PlayerColor Board::at(int pos) const
	{
		assert(pos >= 0 && pos < 9);
		if (!GameCore::isBitSet(m_occupied, pos))
			return PlayerColor::NONE;
		if (GameCore::isBitSet(m_crosses, pos))
			return PlayerColor::CROSS;

		return PlayerColor::DOT;
	}

	uint32_t Board::getPieces(PlayerColor color) const
	{
		assert(color != PlayerColor::NONE);

		return (color == PlayerColor::DOT) ? m_dots : m_crosses;
	}

	uint32_t Board::occupied() const
	{
		return m_occupied;
	}

	std::string Board::toString() const
	{
		std::string result(9, '-');
		for (int i = 0; i < 9; ++i)
		{
			if (GameCore::isBitSet(m_crosses, i))
				result[i] = 'X';
			else if (GameCore::isBitSet(m_dots, i))
				result[i] = 'O';
		}

		return result;
	}

	bool operator<(const Board& lhs, const Board& rhs)
	{
		if (lhs.m_crosses == rhs.m_crosses)
			return lhs.m_dots < rhs.m_dots;

		return lhs.m_crosses < rhs.m_crosses;
	}

	bool operator==(const Board& lhs, const Board& rhs)
	{
		return lhs.m_crosses == rhs.m_crosses && lhs.m_dots == rhs.m_dots;
	}

	bool isGameOver(const Board& board)
	{
		return board.isBoardFull()
			|| playerWon(board, PlayerColor::CROSS)
			|| playerWon(board, PlayerColor::DOT);
	}

	bool playerWon(const Board& board, PlayerColor color)
	{
		const uint32_t pieces = board.getPieces(color);

		return horizontalThreeInARow(pieces)
			|| verticalThreeInARow(pieces)
			|| diagonalThreeInARow(pieces);
	}

	bool horizontalThreeInARow(uint32_t pieces)
	{
		constexpr uint32_t kFirstColumnZeroMask = 438u;
		constexpr uint32_t kFirstAndSecondColumnZeroMask = 292u;

		return (pieces & ((pieces << 1) & kFirstColumnZeroMask) & ((pieces << 2) & kFirstAndSecondColumnZeroMask)) != 0;
	}

	bool verticalThreeInARow(uint32_t pieces)
	{
		return (pieces & (pieces << 3) & (pieces << 6)) != 0;
	}

	bool diagonalThreeInARow(uint32_t pieces)
	{
		constexpr uint32_t kDiagonalDownMask = 273u;
		constexpr uint32_t kDiagonalUpMask = 84u;

		return ((pieces & kDiagonalDownMask) == kDiagonalDownMask)
			|| ((pieces & kDiagonalUpMask) == kDiagonalUpMask);
	}

	PlayerColor getNextPlayer(PlayerColor color)
	{
		assert(color != PlayerColor::NONE);

		return (color == PlayerColor::CROSS) ? PlayerColor::DOT : PlayerColor::CROSS;
	}
} // namespace GameCore::ttt
