#pragma once

#include <cstdint>
#include <optional>

#include "GameCore/BinaryIO.hpp"

namespace GameCore
{
	/// Describes how a game ended.
	enum class EndReason : uint8_t
	{
		Normal = 0,
		Resign,
		Timeout,
		Disconnect,
		DrawAgreed
	};

	/// Outcome of a finished game (winning seat or draw, plus the reason it ended).
	struct GameResult
	{
		std::optional<int> winnerSeat; // nullopt = draw
		EndReason reason = EndReason::Normal;

		bool isDraw() const { return !winnerSeat.has_value(); }

		static GameResult win(int seat, EndReason reason = EndReason::Normal)
		{
			return GameResult{ seat, reason };
		}

		static GameResult draw(EndReason reason = EndReason::Normal)
		{
			return GameResult{ std::nullopt, reason };
		}

		bool operator==(const GameResult& other) const
		{
			return winnerSeat == other.winnerSeat && reason == other.reason;
		}

		bool operator!=(const GameResult& other) const
		{
			return !(*this == other);
		}
	};

	void writeOptionalResult(const std::optional<GameResult>& res, BinaryWriter& out);
	bool readOptionalResult(BinaryReader& in, std::optional<GameResult>& out);
} // namespace GameCore
