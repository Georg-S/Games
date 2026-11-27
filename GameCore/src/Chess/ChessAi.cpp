#include "GameCore/Chess/ChessAi.hpp"

#include "GameCore/Chess/ChessGame.hpp"
#include "GameCore/Chess/GameLogic.hpp"
#include "Ai/ChessEngine.h"

namespace GameCore
{
	ChessAi::ChessAi(int depth)
		: m_depth(depth)
	{
	}

	std::vector<uint8_t> ChessAi::chooseAction(const IGame& game, int seat)
	{
		const auto* chessGame = dynamic_cast<const ChessGame*>(&game);
		if (!chessGame
			|| chessGame->mode() != ChessMode::Normal
			|| chessGame->result().has_value()
			|| chessGame->currentSeat() != seat)
		{
			return {};
		}

		thread_local ceg::ChessEngine engine;

		const std::string fen = chessGame->fenString();
		const auto [cegColor, bitBoard] = engine.get_player_and_board_from_fen_string(fen);
		const ceg::Move aiMove = engine.get_ai_move(bitBoard, cegColor, m_depth);

		const chess::Position from{ aiMove.from_x, aiMove.from_y };
		const chess::Position to{ aiMove.to_x, aiMove.to_y };
		const chess::Piece* movingPiece = chessGame->board()[from];
		if (!movingPiece)
			return {};

		char promo = '\0';
		if (chess::isPawn(movingPiece) && (to.y == 0 || to.y == 7))
			promo = 'q';

		const ChessAction act = ChessAction::makeMove(from.x, from.y, to.x, to.y, promo);
		BinaryWriter writer;
		act.write(writer);

		return writer.takeData();
	}
} // namespace GameCore
