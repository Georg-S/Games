#include "GameCore/TicTacToe/MiniMaxAi.hpp"

#include <algorithm>
#include <climits>
#include <vector>

namespace GameCore::ttt
{
	Move MiniMaxAi::chooseMove(const Board& board, PlayerColor aiColor) const
	{
		assert(aiColor != PlayerColor::NONE);
		const PlayerColor opponentColor = getNextPlayer(aiColor);

		const std::vector<Move> possibleMoves = getAllPossibleMoves<Move>(board);
		assert(!possibleMoves.empty());

		std::vector<int> values;
		values.reserve(possibleMoves.size());
		for (const auto& move : possibleMoves)
		{
			Board copyBoard = board;
			copyBoard.makeMove(move, aiColor);
			values.push_back(evaluateBoard(copyBoard, opponentColor, aiColor, opponentColor, false, 1, INT_MIN, INT_MAX));
		}

		const std::vector<Move> bestMoves = GameCore::getHighestValueElements(possibleMoves, values);

		return GameCore::randomElement(bestMoves);
	}

	int MiniMaxAi::evaluateBoard(
		const Board& board,
		PlayerColor currentPlayer,
		PlayerColor aiColor,
		PlayerColor opponentColor,
		bool maximizingPlayer,
		int depth,
		int alpha,
		int beta) const
	{
		if (playerWon(board, aiColor))
			return 10 - depth;
		if (playerWon(board, opponentColor))
			return depth - 10;
		if (board.isBoardFull())
			return 0;

		const PlayerColor nextPlayer = getNextPlayer(currentPlayer);
		int boardValue = maximizingPlayer ? -100 : 100;
		const std::vector<Move> allPossibleMoves = getAllPossibleMoves<Move>(board);

		for (const auto& move : allPossibleMoves)
		{
			Board copyBoard = board;
			copyBoard.makeMove(move, currentPlayer);
			const int moveValue = evaluateBoard(copyBoard, nextPlayer, aiColor, opponentColor, !maximizingPlayer, depth + 1, alpha, beta);

			if (maximizingPlayer)
			{
				boardValue = std::max(moveValue, boardValue);
				alpha = std::max(boardValue, alpha);
			}
			else
			{
				boardValue = std::min(moveValue, boardValue);
				beta = std::min(boardValue, beta);
			}
			if (beta <= alpha)
				break;
		}

		return boardValue;
	}
} // namespace GameCore::ttt
