#include "GameCore/Chess/Utility.hpp"

#include <cctype>

namespace GameCore::chess
{
	bool Move::operator==(const Move& other) const
	{
		return from == other.from && to == other.to;
	}

	bool Move::operator!=(const Move& other) const
	{
		return !(*this == other);
	}

	std::string toChessPositionString(const Position& pos)
	{
		const int rank = 8 - pos.y;
		const char file = static_cast<char>('a' + pos.x);

		return file + std::to_string(rank);
	}

	std::optional<Position> toPositionFromChessString(const std::string& str)
	{
		Position result = { -1, -1 };
		for (char c : str)
		{
			const char lower = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
			if (lower >= 'a' && lower <= 'h')
				result.x = lower - 'a';
			if (lower >= '1' && lower <= '8')
				result.y = '8' - lower;
		}

		if (result.x == -1 || result.y == -1)
			return std::nullopt;

		return result;
	}

	std::vector<std::string> stringSplit(std::string str, const std::string& delimiter)
	{
		std::vector<std::string> result;
		size_t pos = 0;
		while ((pos = str.find(delimiter)) != std::string::npos)
		{
			result.emplace_back(str.substr(0, pos));
			str.erase(0, pos + delimiter.length());
		}
		result.emplace_back(std::move(str));

		return result;
	}
} // namespace GameCore::chess
