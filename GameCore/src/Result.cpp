#include "GameCore/Result.hpp"

#include "GameCore/IGame.hpp"
#include "GameCore/Perspective.hpp"

namespace GameCore
{
	Perspective Perspective::seat(int s)
	{
		return Perspective{ s };
	}

	Perspective Perspective::omniscient()
	{
		return Perspective{ std::nullopt };
	}

	bool Perspective::isOmniscient() const
	{
		return !seatIndex.has_value();
	}

	bool Perspective::operator==(const Perspective& other) const
	{
		return seatIndex == other.seatIndex;
	}

	bool Perspective::operator!=(const Perspective& other) const
	{
		return !(*this == other);
	}

	bool GameModeId::operator==(const GameModeId& other) const
	{
		return type == other.type && mode == other.mode;
	}

	bool GameModeId::operator!=(const GameModeId& other) const
	{
		return !(*this == other);
	}

	bool GameModeId::operator<(const GameModeId& other) const
	{
		return std::tie(type, mode) < std::tie(other.type, other.mode);
	}

	bool IGame::isMetaAction(const std::vector<uint8_t>& /*actionData*/) const
	{
		return false;
	}

	bool GameResult::isDraw() const
	{
		return !winnerSeat.has_value();
	}

	GameResult GameResult::win(int seat, EndReason reason)
	{
		return GameResult{ seat, reason };
	}

	GameResult GameResult::draw(EndReason reason)
	{
		return GameResult{ std::nullopt, reason };
	}

	bool GameResult::operator==(const GameResult& other) const
	{
		return winnerSeat == other.winnerSeat && reason == other.reason;
	}

	bool GameResult::operator!=(const GameResult& other) const
	{
		return !(*this == other);
	}

	void writeOptionalResult(const std::optional<GameResult>& res, BinaryWriter& out)
	{
		const uint8_t hasResult = res.has_value() ? 1u : 0u;
		out.write(hasResult);
		if (res.has_value())
		{
			const int8_t winner = res->winnerSeat.has_value() ? static_cast<int8_t>(*res->winnerSeat) : int8_t{ -1 };
			out.write(winner);
			out.write(static_cast<uint8_t>(res->reason));
		}
	}

	bool readOptionalResult(BinaryReader& in, std::optional<GameResult>& out)
	{
		uint8_t hasResult = 0;
		if (!in.read(hasResult))
			return false;

		if (hasResult == 0)
		{
			out = std::nullopt;

			return true;
		}

		int8_t winner = -1;
		uint8_t reason = 0;
		if (!in.read(winner) || !in.read(reason))
			return false;

		GameResult res;
		if (winner >= 0)
			res.winnerSeat = static_cast<int>(winner);
		res.reason = static_cast<EndReason>(reason);
		out = res;

		return true;
	}
} // namespace GameCore
