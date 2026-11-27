#include "GameCore/Chess/GameLogic.hpp"

#include <cassert>
#include <cctype>

namespace GameCore::chess
{
	bool isKing(const Piece* piece)
	{
		return piece != nullptr && std::tolower(static_cast<unsigned char>(piece->getFenCharacter())) == 'k';
	}

	bool isPawn(const Piece* piece)
	{
		return piece != nullptr && std::tolower(static_cast<unsigned char>(piece->getFenCharacter())) == 'p';
	}

	bool isIndexInsideBoardBoundaries(const Position& position)
	{
		if (position.x < 0 || position.x >= kBoardWidth)
			return false;
		if (position.y < 0 || position.y >= kBoardHeight)
			return false;

		return true;
	}

	PieceColor getNextPlayer(PieceColor player)
	{
		assert(player != PieceColor::NONE);
		if (player == PieceColor::WHITE)
			return PieceColor::BLACK;
		if (player == PieceColor::BLACK)
			return PieceColor::WHITE;

		return PieceColor::NONE;
	}

	void makeMove(Board* inOutBoard, const Move& move)
	{
		const Piece* piece = (*inOutBoard)[move.from];
		if (!piece)
		{
			assert(!"Invalid field selected");

			return;
		}

		piece->makeMove(inOutBoard, move);
	}

	bool isCheck(const Board& board, PieceColor color)
	{
		const auto kingPos = getKingPosition(board, color);
		if (!kingPos)
			return false;

		return isCheck(board, *kingPos);
	}

	bool isCheck(const Board& board, const Position& kingPos)
	{
		const Piece* king = board[kingPos];
		if (!king)
			return false;

		const PieceColor color = king->getColor();
		Position pos = {};
		for (pos.x = 0; pos.x < kBoardWidth; ++pos.x)
		{
			for (pos.y = 0; pos.y < kBoardHeight; ++pos.y)
			{
				const Piece* piece = board[pos];
				if (!piece || color == piece->getColor())
					continue;

				const Move move = { pos, kingPos };
				if (piece->movePossible(board, move))
					return true;
			}
		}

		return false;
	}

	bool directMovePossible(const Board& board, const Move& move)
	{
		if (board[move.to] && (board[move.from]->getColor() == board[move.to]->getColor()))
			return false;

		auto direction = move.to - move.from;
		const auto absDirection = abs(direction);

		if (direction.x && direction.y)
		{
			if (absDirection.x != absDirection.y)
				return false;
		}

		if (direction.x)
			direction.x /= absDirection.x;
		if (direction.y)
			direction.y /= absDirection.y;

		Position currentPos = move.from + direction;
		while (currentPos != move.to)
		{
			if (board[currentPos])
				return false;

			currentPos += direction;
		}

		return true;
	}

	bool isMoveInBoardRange(const Move& move)
	{
		return isIndexInsideBoardBoundaries(move.from) && isIndexInsideBoardBoundaries(move.to);
	}

	bool isMovePossible(const Board& board, const Move& move)
	{
		if (!isMoveInBoardRange(move))
			return false;

		if (move.from == move.to)
			return false;

		const Piece* piece = board[move.from];
		if (!piece)
			return false;

		const PieceColor playerColor = piece->getColor();
		if (board.hasSameColor(playerColor, move.to))
			return false;

		if (!piece->movePossible(board, move))
			return false;

		Board copyBoard = board.getDeepCopy();
		makeMove(&copyBoard, move);

		return !isCheck(copyBoard, playerColor);
	}

	bool isGameOver(const Board& board, PieceColor color)
	{
		return getAllPossibleMoves(board, color).empty();
	}

	bool isCheckMate(const Board& board, PieceColor color)
	{
		return isGameOver(board, color) && isCheck(board, color);
	}

	bool isStaleMate(const Board& board, PieceColor color)
	{
		return isGameOver(board, color) && !isCheck(board, color);
	}

	std::vector<Move> getAllPossibleMoves(const Board& board, PieceColor color)
	{
		std::vector<Move> allPossibleMoves;

		Position pos = { 0, 0 };
		for (pos.x = 0; pos.x < kBoardWidth; ++pos.x)
		{
			for (pos.y = 0; pos.y < kBoardHeight; ++pos.y)
			{
				const Piece* piece = board[pos];
				if (!piece || piece->getColor() != color)
					continue;

				auto possibleMoves = getAllPossibleMoves(board, pos);
				allPossibleMoves.insert(
					allPossibleMoves.end(),
					std::make_move_iterator(possibleMoves.begin()),
					std::make_move_iterator(possibleMoves.end()));
			}
		}

		return allPossibleMoves;
	}

	std::vector<Move> getAllPossibleMoves(const Board& board, const Position& piecePosition)
	{
		const Piece* piece = board[piecePosition];
		if (!piece)
			return {};

		std::vector<Move> result;
		Position toPos = { 0, 0 };
		for (toPos.x = 0; toPos.x < kBoardWidth; ++toPos.x)
		{
			for (toPos.y = 0; toPos.y < kBoardHeight; ++toPos.y)
			{
				const Move move = { piecePosition, toPos };
				if (isMovePossible(board, move))
					result.emplace_back(move);
			}
		}

		return result;
	}

	std::optional<Position> getPromotionPawnPosition(const Board& board)
	{
		Position pos = { 0, 0 };
		for (pos.x = 0; pos.x < kBoardWidth; ++pos.x)
		{
			for (pos.y = 0; pos.y < kBoardHeight; pos.y += 7)
			{
				const Piece* piece = board[pos];
				if (!piece)
					continue;

				if (piece->getColor() == PieceColor::WHITE && pos.y == 7)
					continue;
				if (piece->getColor() == PieceColor::BLACK && pos.y == 0)
					continue;

				if (isPawn(piece))
					return pos;
			}
		}

		return std::nullopt;
	}

	std::optional<PieceColor> getPromotionSelectionColor(const Board& board)
	{
		const auto pos = getPromotionPawnPosition(board);
		if (pos)
			return board[*pos]->getColor();

		return std::nullopt;
	}

	std::optional<Position> getKingPosition(const Board& board, PieceColor color)
	{
		Position pos = {};
		for (pos.x = 0; pos.x < kBoardWidth; ++pos.x)
		{
			for (pos.y = 0; pos.y < kBoardHeight; ++pos.y)
			{
				const Piece* piece = board[pos];
				if (!piece || color != piece->getColor())
					continue;

				if (isKing(piece))
					return pos;
			}
		}

		return std::nullopt;
	}

	void executePromotion(Board* inOutBoard, char selectedFenCharPiece)
	{
		const auto pos = getPromotionPawnPosition(*inOutBoard);
		assert(pos.has_value());
		inOutBoard->replacePiece(*pos, selectedFenCharPiece);
	}

	Move getCastlingTowerMove(const Move& kingMove)
	{
		const auto diff = kingMove.to - kingMove.from;
		const Position direction = { (diff.x > 0) ? 1 : -1, 0 };
		const Position rookPos = { (direction.x > 0) ? 7 : 0, kingMove.from.y };

		return Move{ rookPos, kingMove.to - direction };
	}

	bool isCastlingPossible(const Board& board, const Move& move, bool checkForCheck)
	{
		if (!isKing(board[move.from]))
			return false;

		const auto diff = move.to - move.from;
		const auto absDiff = abs(diff);
		if (absDiff.x != 2 || absDiff.y != 0)
			return false;

		const Position direction = { (diff.x > 0) ? 1 : -1, 0 };
		const auto castlingRookMove = getCastlingTowerMove(move);
		if (!board.castlingPossible(castlingRookMove.from))
			return false;

		// Check all squares between king and rook are empty (queenside has 3 squares between e-file and a-file)
		for (Position sq = move.from + direction; sq != castlingRookMove.from; sq += direction)
		{
			if (board.isOccupied(sq))
				return false;
		}

		if (!checkForCheck)
			return true;

		// King must not start in check or pass through an attacked square; landing square is checked by isMovePossible
		for (Position toCheck = move.from; toCheck != move.to; toCheck += direction)
		{
			Board copyBoard = board.getDeepCopy();
			copyBoard.movePiece({ move.from, toCheck });
			if (isCheck(copyBoard, toCheck))
				return false;
		}

		return true;
	}
} // namespace GameCore::chess
