#pragma once

#include <optional>

namespace GameCore
{
	/// Identifies whose viewpoint a serialized game view should be filtered for (a player seat or an omniscient spectator).
	struct Perspective
	{
		std::optional<int> seatIndex; // nullopt = omniscient spectator ("see all")

		static Perspective seat(int s) { return Perspective{ s }; }
		static Perspective omniscient() { return Perspective{ std::nullopt }; }

		bool isOmniscient() const { return !seatIndex.has_value(); }

		bool operator==(const Perspective& other) const { return seatIndex == other.seatIndex; }
		bool operator!=(const Perspective& other) const { return !(*this == other); }
	};
} // namespace GameCore
