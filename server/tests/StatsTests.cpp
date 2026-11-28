#include "doctest.h"

#include <chrono>
#include <filesystem>
#include <string>

#include "GameCore/IGame.hpp"
#include "Lobby/RoomManager.hpp"
#include "Stats/StatsRepository.hpp"

static std::filesystem::path makeTempStatsPath(const std::string& tag)
{
	const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
	const auto dir = std::filesystem::temp_directory_path() / ("games_stats_test_" + tag + "_" + std::to_string(stamp));
	std::filesystem::create_directories(dir);

	return dir / "stats.dat";
}

TEST_CASE("FileStatsRepository records human, AI, and head-to-head results and persists across reload")
{
	const auto path = makeTempStatsPath("persist");

	{
		FileStatsRepository repo(path);

		// Alice beats Bob at TicTacToe (Normal)
		CompletedMatch m1;
		m1.gameType = static_cast<uint16_t>(GameCore::GameType::TicTacToe);
		m1.mode = 0;
		m1.opponentKind = Games::OpponentKind::Human;
		m1.seats = { "Alice", "Bob" };
		m1.winnerSeat = 0;
		REQUIRE(repo.recordMatch(m1));

		// Alice and Bob draw at TicTacToe (Normal)
		CompletedMatch m2 = m1;
		m2.winnerSeat = -1;
		m2.endReason = GameCore::EndReason::DrawAgreed;
		REQUIRE(repo.recordMatch(m2));

		// Alice loses to Charlie at Chess (Swap)
		CompletedMatch m3;
		m3.gameType = static_cast<uint16_t>(GameCore::GameType::Chess);
		m3.mode = 1;
		m3.opponentKind = Games::OpponentKind::Human;
		m3.seats = { "Alice", "Charlie" };
		m3.winnerSeat = 1;
		m3.endReason = GameCore::EndReason::Resign;
		REQUIRE(repo.recordMatch(m3));

		// Alice beats AI at Chess (Normal) — must NOT create a head-to-head entry
		CompletedMatch m4;
		m4.gameType = static_cast<uint16_t>(GameCore::GameType::Chess);
		m4.mode = 0;
		m4.opponentKind = Games::OpponentKind::Ai;
		m4.seats = { "Alice", RoomManager::kAiSeatLabel };
		m4.winnerSeat = 0;
		REQUIRE(repo.recordMatch(m4));
	}

	// Reload from disk and verify all records
	FileStatsRepository reloaded(path);

	const Games::StatsMsg aliceStats = reloaded.getStats("alice");
	REQUIRE(aliceStats.overall.size() == 3);
	// Sorted by (gameType, mode, opponentKind): TicTacToe(0,0,Human), Chess(2,0,Ai), Chess(2,1,Human)
	CHECK(aliceStats.overall[0].gameType == static_cast<uint16_t>(GameCore::GameType::TicTacToe));
	CHECK(aliceStats.overall[0].opponentKind == Games::OpponentKind::Human);
	CHECK(aliceStats.overall[0].wins == 1);
	CHECK(aliceStats.overall[0].losses == 0);
	CHECK(aliceStats.overall[0].draws == 1);

	CHECK(aliceStats.overall[1].gameType == static_cast<uint16_t>(GameCore::GameType::Chess));
	CHECK(aliceStats.overall[1].mode == 0);
	CHECK(aliceStats.overall[1].opponentKind == Games::OpponentKind::Ai);
	CHECK(aliceStats.overall[1].wins == 1);
	CHECK(aliceStats.overall[1].losses == 0);
	CHECK(aliceStats.overall[1].draws == 0);

	CHECK(aliceStats.overall[2].gameType == static_cast<uint16_t>(GameCore::GameType::Chess));
	CHECK(aliceStats.overall[2].mode == 1);
	CHECK(aliceStats.overall[2].opponentKind == Games::OpponentKind::Human);
	CHECK(aliceStats.overall[2].wins == 0);
	CHECK(aliceStats.overall[2].losses == 1);
	CHECK(aliceStats.overall[2].draws == 0);

	// Head-to-head has Bob and Charlie, not AI
	REQUIRE(aliceStats.headToHead.size() == 2);
	CHECK(aliceStats.headToHead[0].opponentUsername == "Bob");
	CHECK(aliceStats.headToHead[0].wins == 1);
	CHECK(aliceStats.headToHead[0].losses == 0);
	CHECK(aliceStats.headToHead[0].draws == 1);

	CHECK(aliceStats.headToHead[1].opponentUsername == "Charlie");
	CHECK(aliceStats.headToHead[1].wins == 0);
	CHECK(aliceStats.headToHead[1].losses == 1);
	CHECK(aliceStats.headToHead[1].draws == 0);

	// Opponent filter works case-insensitively
	const Games::StatsMsg filtered = reloaded.getStats("Alice", "char");
	REQUIRE(filtered.headToHead.size() == 1);
	CHECK(filtered.headToHead[0].opponentUsername == "Charlie");

	// Bob's perspective mirrors Alice's
	const Games::StatsMsg bobStats = reloaded.getStats("Bob");
	REQUIRE(bobStats.headToHead.size() == 1);
	CHECK(bobStats.headToHead[0].opponentUsername == "Alice");
	CHECK(bobStats.headToHead[0].wins == 0);
	CHECK(bobStats.headToHead[0].losses == 1);
	CHECK(bobStats.headToHead[0].draws == 1);

	std::error_code ec;
	std::filesystem::remove_all(path.parent_path(), ec);
}

TEST_CASE("RoomManager emits CompletedMatch on resign, agreed draw, and leave forfeit")
{
	RoomManager mgr;

	Games::CreateRoomMsg req;
	req.gameType = static_cast<uint16_t>(GameCore::GameType::TicTacToe);
	req.mode = 0;
	req.opponentKind = Games::OpponentKind::Human;
	req.preferredSeat = 0;

	SUBCASE("Resign emits CompletedMatch with opponent as winner")
	{
		const auto created = mgr.createRoom("Alice", req);
		REQUIRE(created.success);
		const uint32_t roomId = created.roomInfo->summary.roomId;
		REQUIRE(mgr.joinRoom(roomId, "Bob").success);

		const auto res = mgr.resign(roomId, "Alice");
		REQUIRE(res.success);
		REQUIRE(res.completedMatch.has_value());
		CHECK(res.completedMatch->winnerSeat == 1);
		CHECK(res.completedMatch->endReason == GameCore::EndReason::Resign);
		REQUIRE(res.completedMatch->seats.size() == 2);
		CHECK(res.completedMatch->seats[0] == "Alice");
		CHECK(res.completedMatch->seats[1] == "Bob");
	}

	SUBCASE("Agreed draw emits CompletedMatch with winnerSeat == -1")
	{
		const auto created = mgr.createRoom("Alice", req);
		REQUIRE(created.success);
		const uint32_t roomId = created.roomInfo->summary.roomId;
		REQUIRE(mgr.joinRoom(roomId, "Bob").success);

		REQUIRE(mgr.offerDraw(roomId, "Alice").success);
		const auto res = mgr.respondToRequest(roomId, "Bob", Games::RequestKind::Draw, true);
		REQUIRE(res.success);
		REQUIRE(res.completedMatch.has_value());
		CHECK(res.completedMatch->winnerSeat == -1);
		CHECK(res.completedMatch->endReason == GameCore::EndReason::DrawAgreed);
	}

	SUBCASE("Leaving an active game emits CompletedMatch before clearing the seat")
	{
		const auto created = mgr.createRoom("Alice", req);
		REQUIRE(created.success);
		const uint32_t roomId = created.roomInfo->summary.roomId;
		REQUIRE(mgr.joinRoom(roomId, "Bob").success);

		const auto res = mgr.leaveRoom(roomId, "Bob");
		REQUIRE(res.success);
		REQUIRE(res.completedMatch.has_value());
		CHECK(res.completedMatch->winnerSeat == 0);
		REQUIRE(res.completedMatch->seats.size() == 2);
		CHECK(res.completedMatch->seats[0] == "Alice");
		CHECK(res.completedMatch->seats[1] == "Bob");
	}
}
