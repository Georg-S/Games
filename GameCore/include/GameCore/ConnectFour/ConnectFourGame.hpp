#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "GameCore/ConnectFour/GameLogic.hpp"
#include "GameCore/ConnectFour/NegaMaxAi.hpp"
#include "GameCore/IGame.hpp"

namespace GameCore
{
	inline constexpr GameModeId kConnectFourClassicMode{ GameType::ConnectFour, 0 };

	/// Client-to-server action payload for Connect Four.
	struct ConnectFourAction
	{
		uint8_t column = 0; // 0..6

		void write(BinaryWriter& out) const { out.write(column); }
		static bool read(BinaryReader& in, ConnectFourAction& out)
		{
			return in.read(out.column) && in.atEnd();
		}
	};

	/// Server-to-client state snapshot for rendering Connect Four.
	struct ConnectFourView
	{
		// Row-major: index = row * kBoardWidth + col (row 0 = bottom, row 5 = top).
		// 0 = empty, 1 = yellow (seat 0), 2 = red (seat 1).
		std::array<uint8_t, cn4::kBoardWidth * cn4::kBoardHeight> cells = {};
		int8_t currentSeat = 0;
		int8_t lastColumn = -1;
		int8_t lastRow = -1;
		std::optional<GameResult> result;

		void write(BinaryWriter& out) const;
		static bool read(BinaryReader& in, ConnectFourView& out);
	};

	/// IGame implementation for 7x6 Connect Four (seat 0 = Yellow, seat 1 = Red).
	class ConnectFourGame : public IGame
	{
	public:
		ConnectFourGame() = default;

		GameModeId modeId() const override { return kConnectFourClassicMode; }
		std::unique_ptr<IGame> clone() const override;
		int seatCount() const override { return 2; }
		int currentSeat() const override;
		bool applyAction(int seat, BinaryReader& action) override;
		void writeView(Perspective who, BinaryWriter& out) const override;
		std::optional<GameResult> result() const override { return m_result; }
		void forfeit(int seat, EndReason reason = EndReason::Resign) override;
		void agreeDraw() override;

		const cn4::Board& board() const { return m_board; }
		static cn4::PlayerColor seatToColor(int seat);

	private:
		cn4::Board m_board;
		int m_currentSeat = 0;
		int8_t m_lastColumn = -1;
		int8_t m_lastRow = -1;
		std::optional<GameResult> m_result;
	};

	/// IAiPlayer adapter wrapping cn4::NegaMaxAi.
	class ConnectFourAi : public IAiPlayer
	{
	public:
		explicit ConnectFourAi(int depth = 5);

		std::vector<uint8_t> chooseAction(const IGame& game, int seat) override;

	private:
		cn4::NegaMaxAi m_ai;
	};
} // namespace GameCore
