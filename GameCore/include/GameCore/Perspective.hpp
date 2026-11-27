#pragma once

#include <optional>

namespace GameCore
{
	/// Identifies whose viewpoint a serialized game view should be filtered for (a player seat or an omniscient spectator).
	struct Perspective
	{
		std::optional<int> seatIndex; // nullopt = omniscient spectator ("see all")

		static Perspective seat(int s);
		static Perspective omniscient();

		bool isOmniscient() const;

		bool operator==(const Perspective& other) const;
		bool operator!=(const Perspective& other) const;
	};
} // namespace GameCore
