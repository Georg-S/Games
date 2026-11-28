#include "Stats/StatsRepository.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <system_error>

#include "CommonUtility.hpp"
#include "Lobby/RoomManager.hpp"

FileStatsRepository::FileStatsRepository(std::filesystem::path filePath)
	: m_filePath(std::move(filePath))
{
	loadFromDisk();
}

bool FileStatsRepository::isHumanSeat(const std::string& seatName)
{
	return !seatName.empty() && seatName != RoomManager::kAiSeatLabel;
}

void FileStatsRepository::applyOutcome(WinLossDraw& counts, int seatIndex, int8_t winnerSeat)
{
	if (winnerSeat < 0)
		++counts.draws;
	else if (winnerSeat == seatIndex)
		++counts.wins;
	else
		++counts.losses;
}

bool FileStatsRepository::recordMatch(const CompletedMatch& match)
{
	bool anyHuman = false;

	for (int i = 0; i < static_cast<int>(match.seats.size()); ++i)
	{
		const std::string& player = match.seats[static_cast<size_t>(i)];
		if (!isHumanSeat(player))
			continue;

		anyHuman = true;
		const std::string userKey = Games::toLower(player);

		const OverallKey overallKey{
			userKey,
			match.gameType,
			match.mode,
			static_cast<uint8_t>(match.opponentKind)
		};
		auto& overallRec = m_overall[overallKey];
		if (overallRec.canonicalUser.empty())
			overallRec.canonicalUser = player;
		applyOutcome(overallRec.counts, i, match.winnerSeat);

		if (match.opponentKind == Games::OpponentKind::Human)
		{
			for (int j = 0; j < static_cast<int>(match.seats.size()); ++j)
			{
				if (j == i)
					continue;

				const std::string& opponent = match.seats[static_cast<size_t>(j)];
				if (!isHumanSeat(opponent))
					continue;

				const std::string oppKey = Games::toLower(opponent);
				const HeadToHeadKey h2hKey{ userKey, oppKey, match.gameType, match.mode };
				auto& h2hRec = m_headToHead[h2hKey];
				if (h2hRec.canonicalUser.empty())
					h2hRec.canonicalUser = player;
				if (h2hRec.canonicalOpponent.empty())
					h2hRec.canonicalOpponent = opponent;
				applyOutcome(h2hRec.counts, i, match.winnerSeat);
			}
		}
	}

	if (!anyHuman)
		return true;

	return saveToDisk();
}

Games::StatsMsg FileStatsRepository::getStats(
	const std::string& username,
	const std::string& opponentFilter) const
{
	Games::StatsMsg msg;
	msg.username = username;

	const std::string userKey = Games::toLower(username);
	const std::string filterKey = Games::toLower(Games::trim(opponentFilter));

	for (const auto& [key, rec] : m_overall)
	{
		if (std::get<0>(key) != userKey)
			continue;

		Games::StatsEntry entry;
		entry.gameType = std::get<1>(key);
		entry.mode = std::get<2>(key);
		entry.opponentKind = static_cast<Games::OpponentKind>(std::get<3>(key));
		entry.wins = rec.counts.wins;
		entry.losses = rec.counts.losses;
		entry.draws = rec.counts.draws;
		msg.overall.push_back(entry);
	}

	for (const auto& [key, rec] : m_headToHead)
	{
		if (std::get<0>(key) != userKey)
			continue;

		if (!filterKey.empty() && std::get<1>(key).find(filterKey) == std::string::npos)
			continue;

		Games::HeadToHeadEntry entry;
		entry.opponentUsername = rec.canonicalOpponent;
		entry.gameType = std::get<2>(key);
		entry.mode = std::get<3>(key);
		entry.wins = rec.counts.wins;
		entry.losses = rec.counts.losses;
		entry.draws = rec.counts.draws;
		msg.headToHead.push_back(std::move(entry));
	}

	return msg;
}

void FileStatsRepository::loadFromDisk()
{
	m_overall.clear();
	m_headToHead.clear();

	std::ifstream file(m_filePath);
	if (!file.is_open())
		return;

	std::string line;
	while (std::getline(file, line))
	{
		line = Games::trim(std::move(line));
		if (line.empty() || line[0] == '#')
			continue;

		std::vector<std::string> parts;
		std::stringstream ss(line);
		std::string part;
		while (std::getline(ss, part, ':'))
			parts.push_back(part);

		try
		{
			if (parts.size() == 8 && parts[0] == "O")
			{
				const std::string& user = parts[1];
				const uint16_t gameType = static_cast<uint16_t>(std::stoul(parts[2]));
				const uint16_t mode = static_cast<uint16_t>(std::stoul(parts[3]));
				const uint8_t oppKind = static_cast<uint8_t>(std::stoul(parts[4]));
				const uint32_t wins = static_cast<uint32_t>(std::stoul(parts[5]));
				const uint32_t losses = static_cast<uint32_t>(std::stoul(parts[6]));
				const uint32_t draws = static_cast<uint32_t>(std::stoul(parts[7]));

				if (!user.empty())
				{
					const OverallKey key{ Games::toLower(user), gameType, mode, oppKind };
					m_overall[key] = OverallRecord{ user, WinLossDraw{ wins, losses, draws } };
				}
			}
			else if (parts.size() == 8 && parts[0] == "H")
			{
				const std::string& user = parts[1];
				const std::string& opponent = parts[2];
				const uint16_t gameType = static_cast<uint16_t>(std::stoul(parts[3]));
				const uint16_t mode = static_cast<uint16_t>(std::stoul(parts[4]));
				const uint32_t wins = static_cast<uint32_t>(std::stoul(parts[5]));
				const uint32_t losses = static_cast<uint32_t>(std::stoul(parts[6]));
				const uint32_t draws = static_cast<uint32_t>(std::stoul(parts[7]));

				if (!user.empty() && !opponent.empty())
				{
					const HeadToHeadKey key{ Games::toLower(user), Games::toLower(opponent), gameType, mode };
					m_headToHead[key] = HeadToHeadRecord{ user, opponent, WinLossDraw{ wins, losses, draws } };
				}
			}
		}
		catch (const std::exception&)
		{
			continue;
		}
	}
}

bool FileStatsRepository::saveToDisk() const
{
	std::error_code ec;
	if (m_filePath.has_parent_path())
		std::filesystem::create_directories(m_filePath.parent_path(), ec);

	const std::filesystem::path tempPath = m_filePath.string() + ".tmp";
	{
		std::ofstream out(tempPath, std::ios::trunc);
		if (!out.is_open())
			return false;

		out << "# GamesServer stats\n";
		out << "# O:username:gameType:mode:opponentKind:wins:losses:draws\n";
		for (const auto& [key, rec] : m_overall)
		{
			out << "O:"
				<< rec.canonicalUser << ':'
				<< std::get<1>(key) << ':'
				<< std::get<2>(key) << ':'
				<< static_cast<unsigned>(std::get<3>(key)) << ':'
				<< rec.counts.wins << ':'
				<< rec.counts.losses << ':'
				<< rec.counts.draws << '\n';
		}

		out << "# H:username:opponent:gameType:mode:wins:losses:draws\n";
		for (const auto& [key, rec] : m_headToHead)
		{
			out << "H:"
				<< rec.canonicalUser << ':'
				<< rec.canonicalOpponent << ':'
				<< std::get<2>(key) << ':'
				<< std::get<3>(key) << ':'
				<< rec.counts.wins << ':'
				<< rec.counts.losses << ':'
				<< rec.counts.draws << '\n';
		}

		out.flush();
		if (!out.good())
			return false;
	}

	std::filesystem::rename(tempPath, m_filePath, ec);
	if (ec)
	{
		std::error_code removeEc;
		std::filesystem::remove(m_filePath, removeEc);
		ec.clear();
		std::filesystem::rename(tempPath, m_filePath, ec);
	}

	return !ec;
}
