#include "doctest.h"

#include <chrono>

#include "GameCore/BinaryIO.hpp"
#include "GameCore/IGame.hpp"
#include "GameCore/TicTacToe/TicTacToeGame.hpp"
#include "Lobby/RoomManager.hpp"

static std::vector<uint8_t> encodeTttMove(uint8_t cell)
{
	GameCore::BinaryWriter writer;
	GameCore::TicTacToeAction{ cell }.write(writer);

	return writer.takeData();
}

TEST_CASE("RoomManager reconnect restores active room and cancels forfeit timer")
{
	RoomManager mgr(RoomManager::kDefaultMaxRoomsPerUser, std::chrono::seconds(30));

	Games::CreateRoomMsg req;
	req.gameType = static_cast<uint16_t>(GameCore::GameType::TicTacToe);
	req.mode = 0;
	req.opponentKind = Games::OpponentKind::Human;
	req.preferredSeat = 0;

	const auto created = mgr.createRoom("Alice", req);
	REQUIRE(created.success);
	const uint32_t roomId = created.roomInfo->summary.roomId;
	REQUIRE(mgr.joinRoom(roomId, "Bob").success);
	REQUIRE(mgr.submitAction(roomId, "Alice", encodeTttMove(4)).success);

	const auto t0 = std::chrono::steady_clock::now();
	mgr.handleUserDisconnected("Alice", t0);

	// Before timeout, no forfeit happens
	CHECK(mgr.checkDisconnectTimeouts(t0 + std::chrono::seconds(15)).empty());

	// Alice reconnects at t0 + 20s: gets RoomInfo + GameView and cancels the timer
	const auto snap = mgr.handleUserReconnected("Alice");
	REQUIRE(snap.rooms.size() == 1);
	CHECK(snap.rooms[0].summary.roomId == roomId);
	CHECK(snap.rooms[0].assignedSeat == 0);
	CHECK_FALSE(snap.rooms[0].isSpectator);
	REQUIRE(snap.views.size() == 1);
	CHECK(snap.views[0].roomId == roomId);

	// Even past the original deadline, Alice does NOT forfeit because she reconnected
	CHECK(mgr.checkDisconnectTimeouts(t0 + std::chrono::seconds(60)).empty());
}

TEST_CASE("RoomManager forfeits disconnected player after timeout and emits CompletedMatch")
{
	RoomManager mgr(RoomManager::kDefaultMaxRoomsPerUser, std::chrono::seconds(10));

	Games::CreateRoomMsg req;
	req.gameType = static_cast<uint16_t>(GameCore::GameType::TicTacToe);
	req.mode = 0;
	req.opponentKind = Games::OpponentKind::Human;
	req.preferredSeat = 0;

	const auto created = mgr.createRoom("Alice", req);
	REQUIRE(created.success);
	const uint32_t roomId = created.roomInfo->summary.roomId;
	REQUIRE(mgr.joinRoom(roomId, "Bob").success);

	const auto t0 = std::chrono::steady_clock::now();
	mgr.handleUserDisconnected("Bob", t0);

	// Still within grace period
	CHECK(mgr.checkDisconnectTimeouts(t0 + std::chrono::seconds(9)).empty());

	// At deadline: Bob forfeits with EndReason::Disconnect, Alice wins
	const auto expired = mgr.checkDisconnectTimeouts(t0 + std::chrono::seconds(10));
	REQUIRE(expired.size() == 1);
	REQUIRE(expired[0].gameOver.has_value());
	CHECK(expired[0].gameOver->roomId == roomId);
	CHECK(expired[0].gameOver->winnerSeat == 0);
	CHECK(expired[0].gameOver->endReason == static_cast<uint8_t>(GameCore::EndReason::Disconnect));
	REQUIRE(expired[0].completedMatch.has_value());
	CHECK(expired[0].completedMatch->winnerSeat == 0);
	CHECK(expired[0].completedMatch->endReason == GameCore::EndReason::Disconnect);

	// Subsequent timeout checks do not re-forfeit the finished room
	CHECK(mgr.checkDisconnectTimeouts(t0 + std::chrono::seconds(20)).empty());
}
