#include "GameCore/Result.hpp"

namespace GameCore
{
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
