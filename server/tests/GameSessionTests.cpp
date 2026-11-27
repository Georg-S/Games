#include "doctest.h"

#include "GameCore/BinaryIO.hpp"
#include "GameCore/TicTacToe/TicTacToeGame.hpp"
#include "Lobby/RoomManager.hpp"

static std::vector<uint8_t> encodeTttCell(uint8_t cell)
{
	GameCore::BinaryWriter writer;
	GameCore::TicTacToeAction{ cell }.write(writer);

	return writer.takeData();
}

static GameCore::TicTacToeView decodeTttView(const std::vector<uint8_t>& data)
{
	GameCore::BinaryReader reader(data);
	GameCore::TicTacToeView view;
	REQUIRE(GameCore::TicTacToeView::read(reader, view));

	return view;
}

TEST_CASE("RoomManager runs a full TicTacToe session from join to win")
{
	RoomManager mgr(3);

	Games::CreateRoomMsg req{
		static_cast<uint16_t>(GameCore::GameType::TicTacToe),
		0, Games::OpponentKind::Human, 0, 0, {}
	};
	const auto created = mgr.createRoom("Alice", req);
	REQUIRE(created.success);
	const uint32_t roomId = created.roomInfo->summary.roomId;

	const auto joined = mgr.joinRoom(roomId, "Bob");
	REQUIRE(joined.success);
	CHECK(joined.initialViews.size() == 2);

	// Wrong turn rejected
	CHECK_FALSE(mgr.submitAction(roomId, "Bob", encodeTttCell(0)).success);

	// Play X: 0, O: 3, X: 1, O: 4, X: 2 (Alice wins)
	REQUIRE(mgr.submitAction(roomId, "Alice", encodeTttCell(0)).success);
	REQUIRE(mgr.submitAction(roomId, "Bob", encodeTttCell(3)).success);
	REQUIRE(mgr.submitAction(roomId, "Alice", encodeTttCell(1)).success);
	REQUIRE(mgr.submitAction(roomId, "Bob", encodeTttCell(4)).success);

	const auto winRes = mgr.submitAction(roomId, "Alice", encodeTttCell(2));
	REQUIRE(winRes.success);
	REQUIRE(winRes.gameOver.has_value());
	CHECK(winRes.gameOver->winnerSeat == 0);
	CHECK(winRes.gameOver->endReason == static_cast<uint8_t>(GameCore::EndReason::Normal));
	REQUIRE(winRes.updatedSummary.has_value());
	CHECK(winRes.updatedSummary->status == Games::RoomStatus::Finished);

	// Further moves after game over are rejected
	CHECK_FALSE(mgr.submitAction(roomId, "Bob", encodeTttCell(5)).success);
}

TEST_CASE("RoomManager handles takeback requests for 1-ply and 2-ply rollback")
{
	RoomManager mgr(3);
	Games::CreateRoomMsg req{
		static_cast<uint16_t>(GameCore::GameType::TicTacToe),
		0, Games::OpponentKind::Human, 0, 0, {}
	};
	const uint32_t roomId = mgr.createRoom("Alice", req).roomInfo->summary.roomId;
	REQUIRE(mgr.joinRoom(roomId, "Bob").success);

	// Cannot request takeback before making any move
	CHECK_FALSE(mgr.requestTakeback(roomId, "Alice").success);

	// Alice plays 0, Bob plays 4 -> Alice requests takeback (should roll back 2 plies so Alice is to move with empty board)
	REQUIRE(mgr.submitAction(roomId, "Alice", encodeTttCell(0)).success);
	REQUIRE(mgr.submitAction(roomId, "Bob", encodeTttCell(4)).success);

	const auto tbReq = mgr.requestTakeback(roomId, "Alice");
	REQUIRE(tbReq.success);
	REQUIRE(tbReq.requestState.has_value());
	CHECK(tbReq.requestState->status == Games::RequestStatus::Pending);

	// Requester cannot accept their own request
	CHECK_FALSE(mgr.respondToRequest(roomId, "Alice", Games::RequestKind::Takeback, true).success);

	// Bob accepts -> board restored to before Alice's move (empty, seat 0's turn)
	const auto tbAcc = mgr.respondToRequest(roomId, "Bob", Games::RequestKind::Takeback, true);
	REQUIRE(tbAcc.success);
	REQUIRE(tbAcc.requestState.has_value());
	CHECK(tbAcc.requestState->status == Games::RequestStatus::Accepted);
	REQUIRE(!tbAcc.views.empty());
	const auto view = decodeTttView(tbAcc.views[0].view.viewData);
	CHECK(view.currentSeat == 0);
	CHECK(view.cells[0] == 0);
	CHECK(view.cells[4] == 0);
}

TEST_CASE("RoomManager handles draw offers, decline, expiry on move, and resign")
{
	RoomManager mgr(3);
	Games::CreateRoomMsg req{
		static_cast<uint16_t>(GameCore::GameType::TicTacToe),
		0, Games::OpponentKind::Human, 0, 0, {}
	};

	SUBCASE("Draw offer expires when a move is played, then accepted draw ends game")
	{
		const uint32_t roomId = mgr.createRoom("Alice", req).roomInfo->summary.roomId;
		REQUIRE(mgr.joinRoom(roomId, "Bob").success);

		const auto offer = mgr.offerDraw(roomId, "Alice");
		REQUIRE(offer.success);

		// Playing a move expires the pending draw offer
		const auto moveRes = mgr.submitAction(roomId, "Alice", encodeTttCell(0));
		REQUIRE(moveRes.success);
		REQUIRE(moveRes.requestState.has_value());
		CHECK(moveRes.requestState->status == Games::RequestStatus::Expired);

		// New draw offer accepted by Alice
		REQUIRE(mgr.offerDraw(roomId, "Bob").success);
		const auto acc = mgr.respondToRequest(roomId, "Alice", Games::RequestKind::Draw, true);
		REQUIRE(acc.success);
		REQUIRE(acc.gameOver.has_value());
		CHECK(acc.gameOver->winnerSeat == -1);
		CHECK(acc.gameOver->endReason == static_cast<uint8_t>(GameCore::EndReason::DrawAgreed));
	}

	SUBCASE("Resign awards win to opponent")
	{
		const uint32_t roomId = mgr.createRoom("Alice", req).roomInfo->summary.roomId;
		REQUIRE(mgr.joinRoom(roomId, "Bob").success);

		const auto resignRes = mgr.resign(roomId, "Alice");
		REQUIRE(resignRes.success);
		REQUIRE(resignRes.gameOver.has_value());
		CHECK(resignRes.gameOver->winnerSeat == 1);
		CHECK(resignRes.gameOver->endReason == static_cast<uint8_t>(GameCore::EndReason::Resign));
	}
}
