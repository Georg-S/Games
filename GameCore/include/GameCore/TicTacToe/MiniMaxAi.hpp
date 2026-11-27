#pragma once

#include "GameCore/TicTacToe/GameLogic.hpp"

namespace GameCore::ttt
{
	/// Alpha-beta MiniMax AI that plays optimal Tic-Tac-Toe and prefers faster wins.
	class MiniMaxAi
	{
	public:
		MiniMaxAi() = default;

		Move chooseMove(const Board& board, PlayerColor aiColor) const;

	private:
		int evaluateBoard(
			const Board& board,
			PlayerColor currentPlayer,
			PlayerColor aiColor,
			PlayerColor opponentColor,
			bool maximizingPlayer,
			int depth,
			int alpha,
			int beta) const;
	};
} // namespace GameCore::ttt
