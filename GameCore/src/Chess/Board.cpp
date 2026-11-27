#include "GameCore/Chess/Board.hpp"

#include <algorithm>
#include <cassert>
#include <cctype>

#include "GameCore/Chess/Pieces/Pieces.hpp"

namespace GameCore::chess
{
	Board::Board(const std::string& fenString)
	{
		loadBoardStateFromFenString(fenString);
	}

	Board::Board(const Board& other)
		: m_castlingPossible(other.m_castlingPossible)
		, m_enPassantPossible(other.m_enPassantPossible)
	{
		for (int x = 0; x < kBoardWidth; ++x)
		{
			for (int y = 0; y < kBoardHeight; ++y)
			{
				if (other.m_board[x][y])
					m_board[x][y] = other.m_board[x][y]->getDeepCopy();
			}
		}
	}

	Board& Board::operator=(const Board& other)
	{
		if (this != &other)
		{
			Board copy(other);
			*this = std::move(copy);
		}

		return *this;
	}

	void Board::loadBoardStateFromFenString(const std::string& fenString)
	{
		for (int x = 0; x < kBoardWidth; ++x)
		{
			for (int y = 0; y < kBoardHeight; ++y)
			{
				m_board[x][y].reset();
				m_castlingPossible[x][y] = false;
				m_enPassantPossible[x][y] = false;
			}
		}

		const auto splitted = stringSplit(fenString, " ");
		if (splitted.empty())
			return;

		setPiecesFromFenString(splitted[0]);
		if (splitted.size() >= 3)
			setCastlingFromFenString(splitted[2]);
		if (splitted.size() >= 4)
			setEnPassantFromFenString(splitted[3]);
	}

	void Board::movePiece(const Move& move)
	{
		auto& piece = m_board[move.from.x][move.from.y];
		if (!piece)
		{
			assert(!"Piece not found");

			return;
		}

		if (move.from == move.to)
			return;

		m_board[move.to.x][move.to.y] = std::move(piece);
	}

	std::string Board::getFenString(PieceColor currentPlayer) const
	{
		const std::string playerString = (currentPlayer == PieceColor::WHITE) ? "w" : "b";

		return getPiecesFenString() + " " + playerString + " " + getCastlingFenString() + " " + getEnPassantFenString();
	}

	const Piece* Board::operator[](const Position& pos) const
	{
		return m_board[pos.x][pos.y].get();
	}

	bool Board::hasSameColor(PieceColor color, const Position& pos) const
	{
		const Piece* piece = (*this)[pos];
		if (!piece)
			return false;

		return color == piece->getColor();
	}

	bool Board::enPassantPossible(const Position& position) const
	{
		return m_enPassantPossible[position.x][position.y];
	}

	bool Board::castlingPossible(const Position& position) const
	{
		return m_castlingPossible[position.x][position.y];
	}

	bool Board::isOccupied(const Position& position) const
	{
		return m_board[position.x][position.y] != nullptr;
	}

	Board Board::getDeepCopy() const
	{
		return Board(*this);
	}

	void Board::resetCastlingPossibility(const Move& move)
	{
		resetCastlingPossibility(move.from);
		resetCastlingPossibility(move.to);
	}

	void Board::resetCastlingPossibility(const Position& position)
	{
		m_castlingPossible[position.x][position.y] = false;
	}

	void Board::resetEnPassantPossibility()
	{
		for (int x = 0; x < kBoardWidth; ++x)
			m_enPassantPossible[x].fill(false);
	}

	void Board::setEnPassantPossibility(const Position& position)
	{
		m_enPassantPossible[position.x][position.y] = true;
	}

	void Board::removePiece(const Position& position)
	{
		m_board[position.x][position.y] = nullptr;
	}

	void Board::replacePiece(const Position& position, char fenCharacter)
	{
		assert(m_board[position.x][position.y]);
		m_board[position.x][position.y] = createPieceFromFenCharacter(fenCharacter);
	}

	void Board::swapPieces(const Move& move)
	{
		if (!m_board[move.from.x][move.from.y] || !m_board[move.to.x][move.to.y])
			return;

		std::swap(m_board[move.from.x][move.from.y], m_board[move.to.x][move.to.y]);
	}

	std::string Board::getPiecesFenString() const
	{
		std::string result;

		for (int y = 0; y < kBoardHeight; ++y)
		{
			int emptyCount = 0;
			for (int x = 0; x < kBoardWidth; ++x)
			{
				if (m_board[x][y])
				{
					if (emptyCount > 0)
					{
						result += std::to_string(emptyCount);
						emptyCount = 0;
					}
					result += m_board[x][y]->getFenCharacter();
				}
				else
				{
					++emptyCount;
				}
			}

			if (emptyCount > 0)
				result += std::to_string(emptyCount);

			if (y < (kBoardHeight - 1))
				result += '/';
		}

		return result;
	}

	std::string Board::getCastlingFenString() const
	{
		std::string castlingString;
		if (m_castlingPossible[7][7])
			castlingString += 'K';
		if (m_castlingPossible[0][7])
			castlingString += 'Q';
		if (m_castlingPossible[7][0])
			castlingString += 'k';
		if (m_castlingPossible[0][0])
			castlingString += 'q';

		if (castlingString.empty())
			return "-";

		return castlingString;
	}

	std::string Board::getEnPassantFenString() const
	{
		for (int y = 0; y < kBoardHeight; ++y)
		{
			for (int x = 0; x < kBoardWidth; ++x)
			{
				if (m_enPassantPossible[x][y])
					return toChessPositionString({ x, y });
			}
		}

		return "-";
	}

	void Board::setPiecesFromFenString(const std::string& piecesFen)
	{
		const auto ranks = stringSplit(piecesFen, "/");
		const int rankCount = std::min(static_cast<int>(ranks.size()), kBoardHeight);

		for (int y = 0; y < rankCount; ++y)
		{
			int xIndex = 0;
			for (char c : ranks[y])
			{
				if (std::isdigit(static_cast<unsigned char>(c)))
				{
					xIndex += c - '0';
					continue;
				}

				if (xIndex < kBoardWidth)
				{
					m_board[xIndex][y] = createPieceFromFenCharacter(c);
					++xIndex;
				}
			}
		}
	}

	void Board::setCastlingFromFenString(const std::string& castlingFen)
	{
		for (char c : castlingFen)
		{
			if (c == 'k')
				m_castlingPossible[7][0] = true;
			else if (c == 'q')
				m_castlingPossible[0][0] = true;
			else if (c == 'K')
				m_castlingPossible[7][7] = true;
			else if (c == 'Q')
				m_castlingPossible[0][7] = true;
		}
	}

	void Board::setEnPassantFromFenString(const std::string& enPassantFen)
	{
		const auto enPassantPos = toPositionFromChessString(enPassantFen);
		if (enPassantPos)
			m_enPassantPossible[enPassantPos->x][enPassantPos->y] = true;
	}

	std::unique_ptr<Piece> Board::createPieceFromFenCharacter(char fenCharacter)
	{
		const unsigned char uc = static_cast<unsigned char>(fenCharacter);
		const PieceColor color = std::isupper(uc) ? PieceColor::WHITE : PieceColor::BLACK;

		switch (static_cast<char>(std::tolower(uc)))
		{
		case 'p': return std::make_unique<Pawn>(color);
		case 'r': return std::make_unique<Rook>(color);
		case 'q': return std::make_unique<Queen>(color);
		case 'k': return std::make_unique<King>(color);
		case 'b': return std::make_unique<Bishop>(color);
		case 'n': return std::make_unique<Knight>(color);
		default: break;
		}

		assert(!"Invalid FEN piece character");

		return nullptr;
	}
} // namespace GameCore::chess
