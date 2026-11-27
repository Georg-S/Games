#pragma once

#include <vector>

#include "GameCore/ConnectFour/GameLogic.hpp"

namespace GameCore::cn4
{
	/// Alpha-beta NegaMax AI with center-first move ordering for Connect Four.
	class NegaMaxAi
	{
	public:
		explicit NegaMaxAi(int depth = 5);

		int chooseMove(const Board& board, PlayerColor aiColor) const;

	private:
		int negamax(const Board& board, int depth, PlayerColor currentPlayer, int alpha, int beta) const;
		void orderMoves(std::vector<int>& moves) const;
		int staticBoardEvaluation(const Board& board, PlayerColor currentPlayer) const;

		int m_depth = 5;
		static constexpr int kMaxValue = 10000;
		static constexpr int kMinValue = -10000;
		static constexpr int kLoseValue = -3000;
	};
} // namespace GameCore::cn4
