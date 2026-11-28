#include "doctest.h"

#include "GameCore/Chess/ChessGame.hpp"
#include "GameCore/ConnectFour/ConnectFourGame.hpp"
#include "GameCore/TicTacToe/TicTacToeGame.hpp"
#include "Lobby/RoomManager.hpp"

TEST_CASE("RoomManager builds catalog from GameCatalog")
{
	const auto catalog = RoomManager::buildCatalogMessage();
	CHECK(catalog.entries.size() == 8);
}

TEST_CASE("RoomManager creates human and AI rooms and validates modes")
{
	RoomManager mgr(3);

	// Unknown mode rejected
	Games::CreateRoomMsg badMode{ 99, 0, Games::OpponentKind::Human, -1, 0, {} };
	CHECK_FALSE(mgr.createRoom("Alice", badMode).success);

	// AI rejected for mode without AI support (Fog of War Chess)
	Games::CreateRoomMsg badAi{
		static_cast<uint16_t>(GameCore::GameType::Chess),
		static_cast<uint16_t>(GameCore::ChessMode::FogOfWar),
		Games::OpponentKind::Ai, -1, 0, {}
	};
	CHECK_FALSE(mgr.createRoom("Alice", badAi).success);

	// Valid human room starts in Waiting
	Games::CreateRoomMsg humanReq{
		static_cast<uint16_t>(GameCore::GameType::TicTacToe),
		0, Games::OpponentKind::Human, 0, 0, {}
	};
	const auto createdHuman = mgr.createRoom("Alice", humanReq);
	REQUIRE(createdHuman.success);
	REQUIRE(createdHuman.roomInfo.has_value());
	CHECK(createdHuman.roomInfo->assignedSeat == 0);
	CHECK(createdHuman.roomInfo->summary.status == Games::RoomStatus::Waiting);
	CHECK(mgr.roomCount() == 1);

	// Valid AI room starts immediately in Playing with preferred seat respected
	Games::CreateRoomMsg aiReq{
		static_cast<uint16_t>(GameCore::GameType::Chess),
		static_cast<uint16_t>(GameCore::ChessMode::Normal),
		Games::OpponentKind::Ai, 1, 3, { 300, 2 }
	};
	const auto createdAi = mgr.createRoom("Alice", aiReq);
	REQUIRE(createdAi.success);
	REQUIRE(createdAi.roomInfo.has_value());
	CHECK(createdAi.roomInfo->assignedSeat == 1);
	CHECK(createdAi.roomInfo->summary.status == Games::RoomStatus::Playing);
	CHECK(createdAi.roomInfo->summary.seats[0] == RoomManager::kAiSeatLabel);
	CHECK(createdAi.roomInfo->summary.seats[1] == "Alice");
}

TEST_CASE("RoomManager handles join, spectate, leave, and per-user room limit")
{
	RoomManager mgr(2);

	Games::CreateRoomMsg req{
		static_cast<uint16_t>(GameCore::GameType::ConnectFour),
		0, Games::OpponentKind::Human, -1, 0, {}
	};
	const auto r1 = mgr.createRoom("Alice", req);
	REQUIRE(r1.success);
	const uint32_t roomId = r1.roomInfo->summary.roomId;

	// Host cannot join own room twice
	CHECK_FALSE(mgr.joinRoom(roomId, "Alice").success);

	// Bob joins -> room transitions to Playing
	const auto joined = mgr.joinRoom(roomId, "Bob");
	REQUIRE(joined.success);
	CHECK(joined.roomInfo->assignedSeat == 1);
	CHECK(joined.roomInfo->summary.status == Games::RoomStatus::Playing);

	// Charlie cannot join full room, but can spectate
	CHECK_FALSE(mgr.joinRoom(roomId, "Charlie").success);
	const auto spec = mgr.spectateRoom(roomId, "Charlie");
	REQUIRE(spec.success);
	CHECK(spec.roomInfo->isSpectator);
	CHECK(spec.roomInfo->summary.spectatorCount == 1);

	// Charlie leaving decrements spectator count without removing room
	const auto specLeave = mgr.leaveRoom(roomId, "Charlie");
	REQUIRE(specLeave.success);
	REQUIRE(specLeave.updatedSummary.has_value());
	CHECK(specLeave.updatedSummary->spectatorCount == 0);
	CHECK_FALSE(specLeave.removedRoomId.has_value());

	// Per-user room limit (2): Alice can create a second room, but not a third
	const auto r2 = mgr.createRoom("Alice", req);
	REQUIRE(r2.success);
	CHECK_FALSE(mgr.createRoom("Alice", req).success);

	// Host leaving a waiting room deletes it
	const auto hostLeave = mgr.leaveRoom(r2.roomInfo->summary.roomId, "Alice");
	REQUIRE(hostLeave.success);
	REQUIRE(hostLeave.removedRoomId.has_value());
	CHECK(*hostLeave.removedRoomId == r2.roomInfo->summary.roomId);
	CHECK(mgr.roomCount() == 1);
}

TEST_CASE("RoomManager cleans up waiting rooms and spectators on disconnect")
{
	RoomManager mgr(3);

	Games::CreateRoomMsg req{
		static_cast<uint16_t>(GameCore::GameType::TicTacToe),
		0, Games::OpponentKind::Human, -1, 0, {}
	};
	const auto aliceRoom = mgr.createRoom("Alice", req);
	const auto bobRoom = mgr.createRoom("Bob", req);
	REQUIRE(aliceRoom.success);
	REQUIRE(bobRoom.success);
	REQUIRE(mgr.spectateRoom(bobRoom.roomInfo->summary.roomId, "Alice").success);

	const auto cleanup = mgr.handleUserDisconnected("Alice");
	REQUIRE(cleanup.removedRoomIds.size() == 1);
	CHECK(cleanup.removedRoomIds[0] == aliceRoom.roomInfo->summary.roomId);
	REQUIRE(cleanup.updatedRooms.size() == 1);
	CHECK(cleanup.updatedRooms[0].roomId == bobRoom.roomInfo->summary.roomId);
	CHECK(cleanup.updatedRooms[0].spectatorCount == 0);
}
