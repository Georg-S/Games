#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <tuple>
#include <vector>

#include "GameCore/Result.hpp"
#include "Protocol.hpp"

/// Snapshot of a finished match used to update overall and head-to-head statistics.
struct CompletedMatch
{
	uint16_t gameType = 0;
	uint16_t mode = 0;
	Games::OpponentKind opponentKind = Games::OpponentKind::Human;
	std::vector<std::string> seats; // canonical usernames or "AI"
	int8_t winnerSeat = -1; // -1 for draw
	GameCore::EndReason endReason = GameCore::EndReason::Normal;
};

/// Abstract persistence interface for player statistics (allows swapping file storage for a database later).
class IStatsRepository
{
public:
	virtual ~IStatsRepository() = default;

	/// Records a completed match for all human participants (both overall and head-to-head).
	virtual bool recordMatch(const CompletedMatch& match) = 0;

	/// Queries overall and head-to-head statistics for `username`.
	/// If `opponentFilter` is non-empty, only head-to-head entries matching that opponent (case-insensitive) are returned.
	virtual Games::StatsMsg getStats(
		const std::string& username,
		const std::string& opponentFilter = {}) const = 0;
};

/// Plain-file implementation of IStatsRepository backed by `data/stats.dat`.
/// Loaded once on construction; writes atomically via a temporary file before replacing the target.
class FileStatsRepository : public IStatsRepository
{
public:
	explicit FileStatsRepository(std::filesystem::path filePath);

	bool recordMatch(const CompletedMatch& match) override;
	Games::StatsMsg getStats(
		const std::string& username,
		const std::string& opponentFilter = {}) const override;

private:
	struct WinLossDraw
	{
		uint32_t wins = 0;
		uint32_t losses = 0;
		uint32_t draws = 0;
	};

	struct OverallRecord
	{
		std::string canonicalUser;
		WinLossDraw counts;
	};

	struct HeadToHeadRecord
	{
		std::string canonicalUser;
		std::string canonicalOpponent;
		WinLossDraw counts;
	};

	using OverallKey = std::tuple<std::string, uint16_t, uint16_t, uint8_t>;
	using HeadToHeadKey = std::tuple<std::string, std::string, uint16_t, uint16_t>;

	static bool isHumanSeat(const std::string& seatName);
	static void applyOutcome(WinLossDraw& counts, int seatIndex, int8_t winnerSeat);

	void loadFromDisk();
	bool saveToDisk() const;

	std::filesystem::path m_filePath;
	std::map<OverallKey, OverallRecord> m_overall;
	std::map<HeadToHeadKey, HeadToHeadRecord> m_headToHead;
};
