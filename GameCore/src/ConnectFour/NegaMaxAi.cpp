#include "GameCore/ConnectFour/NegaMaxAi.hpp"

#include <algorithm>
#include <cstdlib>

namespace GameCore::cn4
{
	namespace
	{
		int getCountOfPossibleConnectFours(
			uint64_t pieces,
			int countConnected,
			int shiftValue,
			uint64_t occupied,
			uint64_t additionalMask)
		{
			int connectedShifts = countConnected - 1;
			int occupationShifts = 4 - countConnected;

			uint64_t buf = pieces;
			while (connectedShifts--)
			{
				buf &= pieces & (pieces << shiftValue);
				buf &= (buf << shiftValue);
				buf &= additionalMask;
			}

			const uint64_t invertedOccupied = ~occupied;
			while (occupationShifts--)
			{
				buf = (buf << shiftValue) & invertedOccupied;
				buf &= additionalMask;
			}

			int count = 0;
			while (buf)
			{
				GameCore::resetLowestBit(buf);
				++count;
			}

			return count;
		}

		int getScore(const Board& board, int shift, uint64_t additionalMask)
		{
			constexpr int kThreeConnectedWeight = 3;
			constexpr int kTwoConnectedWeight = 2;

			const int yellowThree = getCountOfPossibleConnectFours(board.yellowPieces(), 3, shift, board.occupied(), additionalMask);
			const int redThree = getCountOfPossibleConnectFours(board.redPieces(), 3, shift, board.occupied(), additionalMask);
			const int yellowTwo = getCountOfPossibleConnectFours(board.yellowPieces(), 2, shift, board.occupied(), additionalMask);
			const int redTwo = getCountOfPossibleConnectFours(board.redPieces(), 2, shift, board.occupied(), additionalMask);

			const int yellowScore = (kThreeConnectedWeight * yellowThree) + (kTwoConnectedWeight * yellowTwo);
			const int redScore = (kThreeConnectedWeight * redThree) + (kTwoConnectedWeight * redTwo);

			return yellowScore - redScore;
		}
	} // namespace

	NegaMaxAi::NegaMaxAi(int depth)
		: m_depth(depth)
	{
	}

	int NegaMaxAi::chooseMove(const Board& board, PlayerColor aiColor) const
	{
		assert(aiColor != PlayerColor::NONE);

		std::vector<int> possibleMoves = getAllPossibleMoves(board);
		assert(!possibleMoves.empty());
		orderMoves(possibleMoves);

		std::vector<int> values;
		values.reserve(possibleMoves.size());
		for (int move : possibleMoves)
		{
			Board copyBoard = board;
			copyBoard.makeMove(move, aiColor);
			const int value = negamax(copyBoard, m_depth, getNextPlayer(aiColor), kMinValue, kMaxValue);
			values.push_back(value);
		}

		const std::vector<int> bestMoves = GameCore::getHighestValueElements(possibleMoves, values);

		return GameCore::randomElement(bestMoves);
	}

	int NegaMaxAi::negamax(const Board& board, int depth, PlayerColor currentPlayer, int alpha, int beta) const
	{
		const PlayerColor nextPlayer = getNextPlayer(currentPlayer);
		const PlayerColor winner = getPlayerWon(board);

		if (winner != PlayerColor::NONE)
			return -(kLoseValue - depth);
		if (board.isFull())
			return 0;
		if (depth == 0)
			return -staticBoardEvaluation(board, currentPlayer);

		int boardValue = kMinValue;
		std::vector<int> possibleMoves = getAllPossibleMoves(board);
		orderMoves(possibleMoves);

		for (int move : possibleMoves)
		{
			Board copyBoard = board;
			copyBoard.makeMove(move, currentPlayer);
			const int moveValue = negamax(copyBoard, depth - 1, nextPlayer, -beta, -alpha);
			boardValue = std::max(moveValue, boardValue);
			alpha = std::max(alpha, boardValue);

			if (alpha >= beta)
				break;
		}

		return -boardValue;
	}

	void NegaMaxAi::orderMoves(std::vector<int>& moves) const
	{
		std::sort(moves.begin(), moves.end(), [](int a, int b)
		{
			constexpr int kMiddle = 3;

			return std::abs(kMiddle - a) < std::abs(kMiddle - b);
		});
	}

	int NegaMaxAi::staticBoardEvaluation(const Board& board, PlayerColor currentPlayer) const
	{
		const int horizontalScore = getScore(board, 1, kLeftColumnZeroMask);
		const int verticalScore = getScore(board, kBoardWidth, kFullBoardMask);
		const int diagonalUpScore = getScore(board, kBoardWidth + 1, kLeftColumnZeroMask);
		const int diagonalDownScore = getScore(board, kBoardWidth - 1, kRightColumnZeroMask);

		int score = horizontalScore + verticalScore + diagonalUpScore + diagonalDownScore;
		if (currentPlayer == PlayerColor::RED)
			score = -score;

		return score;
	}
} // namespace GameCore::cn4
