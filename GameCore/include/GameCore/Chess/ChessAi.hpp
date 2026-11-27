#pragma once

#include <cstdint>
#include <vector>

#include "GameCore/IGame.hpp"

namespace GameCore
{
	/// IAiPlayer for Normal Chess, bridging ChessGame's board to the ceg bitboard Negamax engine via FEN.
	class ChessAi : public IAiPlayer
	{
	public:
		explicit ChessAi(int depth = 3);

		std::vector<uint8_t> chooseAction(const IGame& game, int seat) override;

	private:
		int m_depth = 3;
	};
} // namespace GameCore
