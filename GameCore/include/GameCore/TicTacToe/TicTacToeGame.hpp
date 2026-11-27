#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "GameCore/IGame.hpp"
#include "GameCore/TicTacToe/GameLogic.hpp"
#include "GameCore/TicTacToe/MiniMaxAi.hpp"

namespace GameCore
{
	inline constexpr GameModeId kTicTacToeClassicMode{ GameType::TicTacToe, 0 };

	/// Client-to-server action payload for Tic-Tac-Toe.
	struct TicTacToeAction
	{
		uint8_t cell = 0; // 0..8 (row * 3 + col)

		void write(BinaryWriter& out) const { out.write(cell); }
		static bool read(BinaryReader& in, TicTacToeAction& out)
		{
			return in.read(out.cell) && in.atEnd();
		}
	};

	/// Server-to-client state snapshot for rendering Tic-Tac-Toe.
	struct TicTacToeView
	{
		std::array<uint8_t, 9> cells = {}; // 0 = empty, 1 = cross (seat 0), 2 = dot (seat 1)
		int8_t currentSeat = 0;
		int8_t lastMove = -1;
		std::optional<GameResult> result;

		void write(BinaryWriter& out) const;
		static bool read(BinaryReader& in, TicTacToeView& out);
	};

	/// IGame implementation for classic 3x3 Tic-Tac-Toe (seat 0 = X, seat 1 = O).
	class TicTacToeGame : public IGame
	{
	public:
		TicTacToeGame() = default;

		GameModeId modeId() const override { return kTicTacToeClassicMode; }
		std::unique_ptr<IGame> clone() const override;
		int seatCount() const override { return 2; }
		int currentSeat() const override;
		bool applyAction(int seat, BinaryReader& action) override;
		void writeView(Perspective who, BinaryWriter& out) const override;
		std::optional<GameResult> result() const override { return m_result; }
		void forfeit(int seat, EndReason reason = EndReason::Resign) override;
		void agreeDraw() override;

		const ttt::Board& board() const { return m_board; }
		static ttt::PlayerColor seatToColor(int seat);

	private:
		ttt::Board m_board;
		int m_currentSeat = 0;
		int8_t m_lastMove = -1;
		std::optional<GameResult> m_result;
	};

	/// IAiPlayer adapter wrapping ttt::MiniMaxAi.
	class TicTacToeAi : public IAiPlayer
	{
	public:
		std::vector<uint8_t> chooseAction(const IGame& game, int seat) override;

	private:
		ttt::MiniMaxAi m_ai;
	};
} // namespace GameCore
