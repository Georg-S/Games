#include "GameCore/TicTacToe/TicTacToeGame.hpp"

namespace GameCore
{
	void TicTacToeAction::write(BinaryWriter& out) const
	{
		out.write(cell);
	}

	bool TicTacToeAction::read(BinaryReader& in, TicTacToeAction& out)
	{
		return in.read(out.cell) && in.atEnd();
	}

	void TicTacToeView::write(BinaryWriter& out) const
	{
		out.writeBytes(cells.data(), cells.size());
		out.write(currentSeat);
		out.write(lastMove);
		writeOptionalResult(result, out);
	}

	bool TicTacToeView::read(BinaryReader& in, TicTacToeView& out)
	{
		return in.readBytes(out.cells.data(), out.cells.size())
			&& in.read(out.currentSeat)
			&& in.read(out.lastMove)
			&& readOptionalResult(in, out.result);
	}

	GameModeId TicTacToeGame::modeId() const
	{
		return kTicTacToeClassicMode;
	}

	std::unique_ptr<IGame> TicTacToeGame::clone() const
	{
		return std::make_unique<TicTacToeGame>(*this);
	}

	int TicTacToeGame::seatCount() const
	{
		return 2;
	}

	std::optional<GameResult> TicTacToeGame::result() const
	{
		return m_result;
	}

	const ttt::Board& TicTacToeGame::board() const
	{
		return m_board;
	}

	int TicTacToeGame::currentSeat() const
	{
		return m_result.has_value() ? kNoSeat : m_currentSeat;
	}

	ttt::PlayerColor TicTacToeGame::seatToColor(int seat)
	{
		return (seat == 0) ? ttt::PlayerColor::CROSS : ttt::PlayerColor::DOT;
	}

	bool TicTacToeGame::applyAction(int seat, BinaryReader& action)
	{
		if (m_result.has_value() || seat != m_currentSeat)
			return false;

		TicTacToeAction act;
		if (!TicTacToeAction::read(action, act))
			return false;

		const int pos = static_cast<int>(act.cell);
		if (!m_board.isMovePossible(pos))
			return false;

		const ttt::PlayerColor color = seatToColor(seat);
		m_board.makeMove(pos, color);
		m_lastMove = static_cast<int8_t>(pos);

		if (ttt::playerWon(m_board, color))
			m_result = GameResult::win(seat, EndReason::Normal);
		else if (m_board.isBoardFull())
			m_result = GameResult::draw(EndReason::Normal);
		else
			m_currentSeat = 1 - m_currentSeat;

		return true;
	}

	void TicTacToeGame::writeView(Perspective /*who*/, BinaryWriter& out) const
	{
		TicTacToeView view;
		for (int i = 0; i < 9; ++i)
			view.cells[i] = static_cast<uint8_t>(m_board.at(i));
		view.currentSeat = static_cast<int8_t>(currentSeat());
		view.lastMove = m_lastMove;
		view.result = m_result;
		view.write(out);
	}

	void TicTacToeGame::forfeit(int seat, EndReason reason)
	{
		if (m_result.has_value() || (seat != 0 && seat != 1))
			return;
		m_result = GameResult::win(1 - seat, reason);
	}

	void TicTacToeGame::agreeDraw()
	{
		if (m_result.has_value())
			return;
		m_result = GameResult::draw(EndReason::DrawAgreed);
	}

	std::vector<uint8_t> TicTacToeAi::chooseAction(const IGame& game, int seat)
	{
		const auto* tttGame = dynamic_cast<const TicTacToeGame*>(&game);
		if (!tttGame || tttGame->result().has_value() || tttGame->currentSeat() != seat)
			return {};

		const ttt::Move move = m_ai.chooseMove(tttGame->board(), TicTacToeGame::seatToColor(seat));
		TicTacToeAction act{ static_cast<uint8_t>(move.raw()) };
		BinaryWriter writer;
		act.write(writer);

		return writer.takeData();
	}
} // namespace GameCore
