#include "GameCore/Chess/Pieces/Pieces.hpp"

#include <cassert>
#include <cctype>

#include "GameCore/Chess/Board.hpp"
#include "GameCore/Chess/GameLogic.hpp"

namespace GameCore::chess
{
	namespace
	{
		void resetCastlingPossibilityForColor(Board* board, PieceColor color)
		{
			Position rookPos1 = { 7, 7 };
			Position rookPos2 = { 0, 7 };
			if (color == PieceColor::BLACK)
			{
				rookPos1 = { 0, 0 };
				rookPos2 = { 7, 0 };
			}

			board->resetCastlingPossibility(rookPos1);
			board->resetCastlingPossibility(rookPos2);
		}
	} // namespace

	// --- Piece ---

	Piece::Piece(PieceColor color)
		: m_pieceColor(color)
	{
	}

	void Piece::makeMove(Board* inOutBoard, const Move& move) const
	{
		inOutBoard->movePiece(move);
		inOutBoard->resetEnPassantPossibility();
		inOutBoard->resetCastlingPossibility(move);
	}

	PieceColor Piece::getColor() const
	{
		return m_pieceColor;
	}

	char Piece::getFenPieceCharacter(char character) const
	{
		const unsigned char uc = static_cast<unsigned char>(character);
		if (m_pieceColor == PieceColor::WHITE)
			return static_cast<char>(std::toupper(uc));
		if (m_pieceColor == PieceColor::BLACK)
			return static_cast<char>(std::tolower(uc));

		assert(!"Function called on piece with unspecified color");

		return '?';
	}

	// --- Pawn ---

	Pawn::Pawn(PieceColor color)
		: Piece(color)
	{
	}

	char Pawn::getFenCharacter() const
	{
		return getFenPieceCharacter('p');
	}

	bool Pawn::movePossible(const Board& board, const Move& move) const
	{
		if (m_pieceColor == PieceColor::BLACK)
			return movePossible(board, move, 1, 1);

		return movePossible(board, move, -1, 6);
	}

	std::unique_ptr<Piece> Pawn::getDeepCopy() const
	{
		return std::make_unique<Pawn>(m_pieceColor);
	}

	void Pawn::makeMove(Board* inOutBoard, const Move& move) const
	{
		const bool isEnPassantMove = inOutBoard->enPassantPossible(move.to);
		inOutBoard->resetCastlingPossibility(move);
		inOutBoard->resetEnPassantPossibility();

		const auto diff = move.to - move.from;
		const auto absDiff = abs(diff);

		inOutBoard->movePiece(move);

		Position moveDirection = { 0, -1 };
		if (diff.y > 0)
			moveDirection.y = 1;

		if (!isEnPassantMove)
		{
			if (absDiff.y == 2)
				inOutBoard->setEnPassantPossibility(move.to - moveDirection);

			return;
		}

		inOutBoard->removePiece(move.to - moveDirection);
	}

	bool Pawn::movePossible(const Board& board, const Move& move, int allowedYDirection, int twoMovesRow) const
	{
		const auto diff = move.to - move.from;
		const auto absDiff = abs(diff);

		if ((allowedYDirection < 0) != (diff.y < 0))
			return false;

		if (absDiff.y == 0 || absDiff.y > 2)
			return false;

		if (absDiff.x > 1)
			return false;

		if (absDiff.x == 1)
		{
			if (absDiff.y != 1)
				return false;

			const Piece* target = board[move.to];
			if (target)
				return target->getColor() != m_pieceColor;

			return board.enPassantPossible(move.to);
		}

		const Position direction = { 0, allowedYDirection };
		if (board.isOccupied(move.from + direction))
			return false;

		if (absDiff.y == 2)
		{
			if (move.from.y != twoMovesRow)
				return false;

			if (board.isOccupied(move.from + 2 * direction))
				return false;
		}

		return true;
	}

	// --- Rook ---

	Rook::Rook(PieceColor color)
		: Piece(color)
	{
	}

	char Rook::getFenCharacter() const
	{
		return getFenPieceCharacter('r');
	}

	bool Rook::movePossible(const Board& board, const Move& move) const
	{
		if ((move.from.x != move.to.x) && (move.from.y != move.to.y))
			return false;

		return directMovePossible(board, move);
	}

	std::unique_ptr<Piece> Rook::getDeepCopy() const
	{
		return std::make_unique<Rook>(m_pieceColor);
	}

	// --- Knight ---

	Knight::Knight(PieceColor color)
		: Piece(color)
	{
	}

	char Knight::getFenCharacter() const
	{
		return getFenPieceCharacter('n');
	}

	bool Knight::movePossible(const Board& /*board*/, const Move& move) const
	{
		const auto absDif = abs(move.from - move.to);
		if (absDif.x + absDif.y != 3)
			return false;

		if (absDif.x == 0 || absDif.y == 0)
			return false;

		return true;
	}

	std::unique_ptr<Piece> Knight::getDeepCopy() const
	{
		return std::make_unique<Knight>(m_pieceColor);
	}

	// --- Bishop ---

	Bishop::Bishop(PieceColor color)
		: Piece(color)
	{
	}

	char Bishop::getFenCharacter() const
	{
		return getFenPieceCharacter('b');
	}

	bool Bishop::movePossible(const Board& board, const Move& move) const
	{
		const auto direction = move.to - move.from;
		if (std::abs(direction.x) != std::abs(direction.y))
			return false;

		return directMovePossible(board, move);
	}

	std::unique_ptr<Piece> Bishop::getDeepCopy() const
	{
		return std::make_unique<Bishop>(m_pieceColor);
	}

	// --- Queen ---

	Queen::Queen(PieceColor color)
		: Piece(color)
	{
	}

	char Queen::getFenCharacter() const
	{
		return getFenPieceCharacter('q');
	}

	bool Queen::movePossible(const Board& board, const Move& move) const
	{
		return directMovePossible(board, move);
	}

	std::unique_ptr<Piece> Queen::getDeepCopy() const
	{
		return std::make_unique<Queen>(m_pieceColor);
	}

	// --- King ---

	King::King(PieceColor color)
		: Piece(color)
	{
	}

	char King::getFenCharacter() const
	{
		return getFenPieceCharacter('k');
	}

	bool King::movePossible(const Board& board, const Move& move) const
	{
		const auto absDiff = abs(move.to - move.from);
		if (absDiff.x <= 1 && absDiff.y <= 1)
			return true;

		return isCastlingPossible(board, move, true);
	}

	std::unique_ptr<Piece> King::getDeepCopy() const
	{
		return std::make_unique<King>(m_pieceColor);
	}

	void King::makeMove(Board* inOutBoard, const Move& move) const
	{
		inOutBoard->resetEnPassantPossibility();
		resetCastlingPossibilityForColor(inOutBoard, m_pieceColor);

		const auto absDiff = abs(move.to - move.from);
		inOutBoard->movePiece(move);

		if (absDiff.x < 2)
			return;

		// Perform rook move for castling
		const auto rookMove = getCastlingTowerMove(move);
		inOutBoard->movePiece(rookMove);
	}
} // namespace GameCore::chess
