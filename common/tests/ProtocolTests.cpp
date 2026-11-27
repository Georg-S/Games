#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <cstdint>
#include <string>
#include <vector>

#include "Protocol.hpp"

using namespace Games;

template <typename T>
static bool roundTrip(const T& in, T& out)
{
	net::DataBuffer buf;
	serialize(in, buf);

	return deserialize(buf, out);
}

TEST_CASE("Auth messages round-trip cleanly")
{
	SUBCASE("AuthRequestMsg")
	{
		const AuthRequestMsg in{ kProtocolVersion, true, "alice", "s3cr3t!" };
		AuthRequestMsg out;
		REQUIRE(roundTrip(in, out));
		CHECK(out.protocolVersion == in.protocolVersion);
		CHECK(out.isRegister == in.isRegister);
		CHECK(out.username == in.username);
		CHECK(out.password == in.password);
	}

	SUBCASE("AuthResultMsg")
	{
		const AuthResultMsg in{ true, "alice", "" };
		AuthResultMsg out;
		REQUIRE(roundTrip(in, out));
		CHECK(out.success == in.success);
		CHECK(out.username == in.username);
		CHECK(out.errorMessage == in.errorMessage);
	}

	SUBCASE("KickedMsg")
	{
		const KickedMsg in{ "Logged in from another device." };
		KickedMsg out;
		REQUIRE(roundTrip(in, out));
		CHECK(out.reason == in.reason);
	}

	SUBCASE("ChangePasswordMsg and ChangePasswordResultMsg")
	{
		const ChangePasswordMsg reqIn{ "oldpass", "newpass123" };
		ChangePasswordMsg reqOut;
		REQUIRE(roundTrip(reqIn, reqOut));
		CHECK(reqOut.currentPassword == reqIn.currentPassword);
		CHECK(reqOut.newPassword == reqIn.newPassword);

		const ChangePasswordResultMsg resIn{ true, "" };
		ChangePasswordResultMsg resOut;
		REQUIRE(roundTrip(resIn, resOut));
		CHECK(resOut.success);
		CHECK(resOut.errorMessage.empty());
	}
}

TEST_CASE("Lobby messages round-trip cleanly")
{
	SUBCASE("CatalogMsg")
	{
		CatalogMsg in;
		in.entries.push_back(CatalogEntry{
			2, 3, "Chess", "Fog of War", "1-square vision radius", 2, false, true, { "White", "Black" }, {}
		});
		in.entries.push_back(CatalogEntry{
			2, 0, "Chess", "Normal", "Standard", 2, true, true, { "White", "Black" }, { "Easy", "Normal", "Hard" }
		});
		CatalogMsg out;
		REQUIRE(roundTrip(in, out));
		REQUIRE(out.entries.size() == 2);
		CHECK(out.entries[0].gameType == 2);
		CHECK(out.entries[0].mode == 3);
		CHECK(out.entries[0].gameName == "Chess");
		CHECK(out.entries[0].modeName == "Fog of War");
		CHECK(out.entries[0].supportsClock);
		CHECK_FALSE(out.entries[0].supportsAi);
		CHECK(out.entries[0].seatLabels == std::vector<std::string>{ "White", "Black" });
		CHECK(out.entries[0].aiDifficultyLabels.empty());
		CHECK(out.entries[1].aiDifficultyLabels == std::vector<std::string>{ "Easy", "Normal", "Hard" });
	}

	SUBCASE("RoomListMsg and RoomInfoMsg")
	{
		RoomSummary summary{
			42, 2, 0, "alice", { "alice", "" }, 2, 3, RoomStatus::Waiting, OpponentKind::Human, TimeControl{ 300, 2 }
		};

		RoomListMsg listIn{ { summary } };
		RoomListMsg listOut;
		REQUIRE(roundTrip(listIn, listOut));
		REQUIRE(listOut.rooms.size() == 1);
		CHECK(listOut.rooms[0].roomId == 42);
		CHECK(listOut.rooms[0].hostUsername == "alice");
		CHECK(listOut.rooms[0].spectatorCount == 3);
		CHECK(listOut.rooms[0].timeControl == TimeControl{ 300, 2 });

		RoomInfoMsg infoIn{ summary, 0, false };
		RoomInfoMsg infoOut;
		REQUIRE(roundTrip(infoIn, infoOut));
		CHECK(infoOut.summary.roomId == 42);
		CHECK(infoOut.assignedSeat == 0);
		CHECK_FALSE(infoOut.isSpectator);
	}

	SUBCASE("CreateRoomMsg, RoomIdMsg, SetPerspectiveMsg, RoomRemovedMsg, RoomErrorMsg")
	{
		const CreateRoomMsg createIn{ 2, 0, OpponentKind::Ai, 1, 3, TimeControl{ 600, 5 } };
		CreateRoomMsg createOut;
		REQUIRE(roundTrip(createIn, createOut));
		CHECK(createOut.gameType == 2);
		CHECK(createOut.opponentKind == OpponentKind::Ai);
		CHECK(createOut.preferredSeat == 1);
		CHECK(createOut.aiDifficulty == 3);
		CHECK(createOut.timeControl == TimeControl{ 600, 5 });

		const RoomIdMsg idIn{ 77 };
		RoomIdMsg idOut;
		REQUIRE(roundTrip(idIn, idOut));
		CHECK(idOut.roomId == 77);

		const SetPerspectiveMsg perspIn{ 77, -1 };
		SetPerspectiveMsg perspOut;
		REQUIRE(roundTrip(perspIn, perspOut));
		CHECK(perspOut.roomId == 77);
		CHECK(perspOut.seatIndex == -1);

		const RoomRemovedMsg remIn{ 77 };
		RoomRemovedMsg remOut;
		REQUIRE(roundTrip(remIn, remOut));
		CHECK(remOut.roomId == 77);

		const RoomErrorMsg errIn{ 77, "Room is full" };
		RoomErrorMsg errOut;
		REQUIRE(roundTrip(errIn, errOut));
		CHECK(errOut.roomId == 77);
		CHECK(errOut.errorMessage == "Room is full");
	}
}

TEST_CASE("Game, request, and stats messages round-trip cleanly")
{
	SUBCASE("Game messages")
	{
		const SubmitActionMsg actIn{ 10, { 1, 2, 3, 4 } };
		SubmitActionMsg actOut;
		REQUIRE(roundTrip(actIn, actOut));
		CHECK(actOut.roomId == 10);
		CHECK(actOut.actionData == std::vector<uint8_t>{ 1, 2, 3, 4 });

		const ActionRejectedMsg rejIn{ 10, "Illegal move" };
		ActionRejectedMsg rejOut;
		REQUIRE(roundTrip(rejIn, rejOut));
		CHECK(rejOut.reason == "Illegal move");

		const GameViewMsg viewIn{ 10, 2, 1, { 9, 8, 7 } };
		GameViewMsg viewOut;
		REQUIRE(roundTrip(viewIn, viewOut));
		CHECK(viewOut.gameType == 2);
		CHECK(viewOut.mode == 1);
		CHECK(viewOut.viewData == std::vector<uint8_t>{ 9, 8, 7 });

		const GameOverMsg overIn{ 10, 1, 2 };
		GameOverMsg overOut;
		REQUIRE(roundTrip(overIn, overOut));
		CHECK(overOut.winnerSeat == 1);
		CHECK(overOut.endReason == 2);

		const ClockUpdateMsg clockIn{ 10, { 180000, 175500 }, 0 };
		ClockUpdateMsg clockOut;
		REQUIRE(roundTrip(clockIn, clockOut));
		CHECK(clockOut.remainingMs == std::vector<uint32_t>{ 180000, 175500 });
		CHECK(clockOut.activeSeat == 0);
	}

	SUBCASE("Request messages")
	{
		const RespondToRequestMsg respIn{ 12, RequestKind::Takeback, true };
		RespondToRequestMsg respOut;
		REQUIRE(roundTrip(respIn, respOut));
		CHECK(respOut.roomId == 12);
		CHECK(respOut.kind == RequestKind::Takeback);
		CHECK(respOut.accept);

		const RequestStateMsg stateIn{ 12, RequestKind::Draw, RequestStatus::Pending, "bob" };
		RequestStateMsg stateOut;
		REQUIRE(roundTrip(stateIn, stateOut));
		CHECK(stateOut.kind == RequestKind::Draw);
		CHECK(stateOut.status == RequestStatus::Pending);
		CHECK(stateOut.requesterUsername == "bob");
	}

	SUBCASE("Stats messages including head-to-head")
	{
		const GetStatsMsg reqIn{ "bob" };
		GetStatsMsg reqOut;
		REQUIRE(roundTrip(reqIn, reqOut));
		CHECK(reqOut.opponentUsername == "bob");

		StatsMsg statsIn;
		statsIn.username = "alice";
		statsIn.overall.push_back(StatsEntry{ 2, 0, OpponentKind::Human, 5, 2, 1 });
		statsIn.overall.push_back(StatsEntry{ 2, 0, OpponentKind::Ai, 3, 4, 0 });
		statsIn.headToHead.push_back(HeadToHeadEntry{ "bob", 2, 0, 2, 1, 1 });

		StatsMsg statsOut;
		REQUIRE(roundTrip(statsIn, statsOut));
		CHECK(statsOut.username == "alice");
		REQUIRE(statsOut.overall.size() == 2);
		CHECK(statsOut.overall[0].wins == 5);
		CHECK(statsOut.overall[1].opponentKind == OpponentKind::Ai);
		REQUIRE(statsOut.headToHead.size() == 1);
		CHECK(statsOut.headToHead[0].opponentUsername == "bob");
		CHECK(statsOut.headToHead[0].losses == 1);
	}
}

TEST_CASE("Malformed and truncated payloads are rejected cleanly")
{
	SUBCASE("Empty buffer fails deserialization")
	{
		net::DataBuffer empty;
		AuthRequestMsg authOut;
		CHECK_FALSE(deserialize(empty, authOut));

		RoomListMsg listOut;
		CHECK_FALSE(deserialize(empty, listOut));

		StatsMsg statsOut;
		CHECK_FALSE(deserialize(empty, statsOut));
	}

	SUBCASE("Truncated buffer fails deserialization")
	{
		net::DataBuffer partial;
		partial.addDataToBuffer(uint32_t{ 1 }); // only protocolVersion
		AuthRequestMsg authOut;
		CHECK_FALSE(deserialize(partial, authOut));
	}

	SUBCASE("Out-of-range enum or bool values are rejected")
	{
		net::DataBuffer badBool;
		badBool.addDataToBuffer(uint8_t{ 2 }); // invalid bool
		badBool.addDataToBuffer(std::string("alice"));
		badBool.addDataToBuffer(std::string(""));
		AuthResultMsg authOut;
		CHECK_FALSE(deserialize(badBool, authOut));

		net::DataBuffer badEnum;
		badEnum.addDataToBuffer(uint32_t{ 5 });
		badEnum.addDataToBuffer(uint8_t{ 99 }); // invalid RequestKind
		badEnum.addDataToBuffer(uint8_t{ 1 });
		RespondToRequestMsg reqOut;
		CHECK_FALSE(deserialize(badEnum, reqOut));
	}
}
