#include "GameCore/ConnectFour/ConnectFourGame.hpp"

namespace GameCore
{
	void ConnectFourAction::write(BinaryWriter& out) const
	{
		out.write(column);
	}

	bool ConnectFourAction::read(BinaryReader& in, ConnectFourAction& out)
	{
		return in.read(out.column) && in.atEnd();
	}

	void ConnectFourView::write(BinaryWriter& out) const
	{
		out.writeBytes(cells.data(), cells.size());
		out.write(currentSeat);
		out.write(lastColumn);
		out.write(lastRow);
		writeOptionalResult(result, out);
	}

	bool ConnectFourView::read(BinaryReader& in, ConnectFourView& out)
	{
		return in.readBytes(out.cells.data(), out.cells.size())
			&& in.read(out.currentSeat)
			&& in.read(out.lastColumn)
			&& in.read(out.lastRow)
			&& readOptionalResult(in, out.result);
	}

	GameModeId ConnectFourGame::modeId() const
	{
		return kConnectFourClassicMode;
	}

	std::unique_ptr<IGame> ConnectFourGame::clone() const
	{
		return std::make_unique<ConnectFourGame>(*this);
	}

	int ConnectFourGame::seatCount() const
	{
		return 2;
	}

	std::optional<GameResult> ConnectFourGame::result() const
	{
		return m_result;
	}

	const cn4::Board& ConnectFourGame::board() const
	{
		return m_board;
	}

	int ConnectFourGame::currentSeat() const
	{
		return m_result.has_value() ? kNoSeat : m_currentSeat;
	}

	cn4::PlayerColor ConnectFourGame::seatToColor(int seat)
	{
		return (seat == 0) ? cn4::PlayerColor::YELLOW : cn4::PlayerColor::RED;
	}

	bool ConnectFourGame::applyAction(int seat, BinaryReader& action)
	{
		if (m_result.has_value() || seat != m_currentSeat)
			return false;

		ConnectFourAction act;
		if (!ConnectFourAction::read(action, act))
			return false;

		const int col = static_cast<int>(act.column);
		if (!cn4::isMovePossible(m_board, col))
			return false;

		const int placedRow = m_board.columnHeight(col);
		const cn4::PlayerColor color = seatToColor(seat);
		m_board.makeMove(col, color);
		m_lastColumn = static_cast<int8_t>(col);
		m_lastRow = static_cast<int8_t>(placedRow);

		if (cn4::getPlayerWon(m_board) == color)
			m_result = GameResult::win(seat, EndReason::Normal);
		else if (m_board.isFull())
			m_result = GameResult::draw(EndReason::Normal);
		else
			m_currentSeat = 1 - m_currentSeat;

		return true;
	}

	void ConnectFourGame::writeView(Perspective /*who*/, BinaryWriter& out) const
	{
		ConnectFourView view;
		for (int row = 0; row < cn4::kBoardHeight; ++row)
		{
			for (int col = 0; col < cn4::kBoardWidth; ++col)
			{
				view.cells[row * cn4::kBoardWidth + col] = static_cast<uint8_t>(m_board.at(col, row));
			}
		}
		view.currentSeat = static_cast<int8_t>(currentSeat());
		view.lastColumn = m_lastColumn;
		view.lastRow = m_lastRow;
		view.result = m_result;
		view.write(out);
	}

	void ConnectFourGame::forfeit(int seat, EndReason reason)
	{
		if (m_result.has_value() || (seat != 0 && seat != 1))
			return;
		m_result = GameResult::win(1 - seat, reason);
	}

	void ConnectFourGame::agreeDraw()
	{
		if (m_result.has_value())
			return;
		m_result = GameResult::draw(EndReason::DrawAgreed);
	}

	ConnectFourAi::ConnectFourAi(int depth)
		: m_ai(depth)
	{
	}

	std::vector<uint8_t> ConnectFourAi::chooseAction(const IGame& game, int seat)
	{
		const auto* cn4Game = dynamic_cast<const ConnectFourGame*>(&game);
		if (!cn4Game || cn4Game->result().has_value() || cn4Game->currentSeat() != seat)
			return {};

		const int col = m_ai.chooseMove(cn4Game->board(), ConnectFourGame::seatToColor(seat));
		ConnectFourAction act{ static_cast<uint8_t>(col) };
		BinaryWriter writer;
		act.write(writer);

		return writer.takeData();
	}
} // namespace GameCore
