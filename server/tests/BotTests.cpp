#include "doctest.h"

#include <chrono>
#include <thread>

#include "Bots/BotWorker.hpp"
#include "GameCore/BinaryIO.hpp"
#include "GameCore/Chess/ChessGame.hpp"
#include "GameCore/ConnectFour/ConnectFourGame.hpp"
#include "GameCore/TicTacToe/TicTacToeGame.hpp"
#include "Lobby/RoomManager.hpp"

static std::vector<BotResult> waitForBotResults(BotWorker& worker, std::chrono::milliseconds timeout = std::chrono::seconds(5))
{
	const auto deadline = std::chrono::steady_clock::now() + timeout;
	while (std::chrono::steady_clock::now() < deadline)
	{
		auto results = worker.pollResults();
		if (!results.empty())
			return results;
		std::this_thread::sleep_for(std::chrono::milliseconds(5));
	}

	return {};
}

static std::vector<uint8_t> encodeTttMove(uint8_t cell)
{
	GameCore::BinaryWriter writer;
	GameCore::TicTacToeAction{ cell }.write(writer);

	return writer.takeData();
}

TEST_CASE("BotWorker computes legal moves asynchronously for TicTacToe, ConnectFour, and Chess")
{
	BotWorker worker(2);
	worker.start();

	RoomManager mgr(5);
	const std::vector<Games::CreateRoomMsg> requests = {
		{ static_cast<uint16_t>(GameCore::GameType::TicTacToe), 0, Games::OpponentKind::Ai, 1, 0, {} },
		{ static_cast<uint16_t>(GameCore::GameType::ConnectFour), 0, Games::OpponentKind::Ai, 1, 2, {} },
		{ static_cast<uint16_t>(GameCore::GameType::Chess), static_cast<uint16_t>(GameCore::ChessMode::Normal), Games::OpponentKind::Ai, 1, 2, {} }
	};

	for (const auto& req : requests)
	{
		const auto created = mgr.createRoom("Alice", req);
		REQUIRE(created.success);
		CHECK(created.roomInfo->assignedSeat == 1); // Human is seat 1, so AI (seat 0) moves first

		auto jobs = mgr.collectDueBotJobs();
		REQUIRE(jobs.size() == 1);
		worker.enqueue(std::move(jobs[0]));

		// While job is in flight, collectDueBotJobs must not duplicate it
		CHECK(mgr.collectDueBotJobs().empty());

		const auto results = waitForBotResults(worker);
		REQUIRE(results.size() == 1);

		const auto applied = mgr.applyBotAction(results[0]);
		REQUIRE(applied.success);
		CHECK(!applied.views.empty());
	}

	worker.stop();
}

TEST_CASE("RoomManager discards stale BotResults and applies AI takeback/draw policy")
{
	RoomManager mgr(3);
	const Games::CreateRoomMsg req{
		static_cast<uint16_t>(GameCore::GameType::TicTacToe),
		0, Games::OpponentKind::Ai, 0, 0, {}
	};
	const uint32_t roomId = mgr.createRoom("Alice", req).roomInfo->summary.roomId;

	// Human (seat 0) plays cell 4 -> now AI's turn (seat 1)
	REQUIRE(mgr.submitAction(roomId, "Alice", encodeTttMove(4)).success);

	auto jobs = mgr.collectDueBotJobs();
	REQUIRE(jobs.size() == 1);
	const uint64_t staleGen = jobs[0].generation;

	// Draw offer against AI is declined immediately
	const auto drawRes = mgr.offerDraw(roomId, "Alice");
	REQUIRE(drawRes.success);
	REQUIRE(drawRes.requestState.has_value());
	CHECK(drawRes.requestState->status == Games::RequestStatus::Declined);

	// Takeback against AI is accepted immediately and increments stateGeneration
	const auto tbRes = mgr.requestTakeback(roomId, "Alice");
	REQUIRE(tbRes.success);
	REQUIRE(tbRes.requestState.has_value());
	CHECK(tbRes.requestState->status == Games::RequestStatus::Accepted);

	// Stale AI result from before the takeback must be rejected
	const BotResult staleResult{ roomId, staleGen, 1, encodeTttMove(0) };
	CHECK_FALSE(mgr.applyBotAction(staleResult).success);

	// Human can play again cleanly on seat 0
	CHECK(mgr.submitAction(roomId, "Alice", encodeTttMove(0)).success);
}
