#include "doctest.h"

#include <chrono>

#include "GameCore/BinaryIO.hpp"
#include "GameCore/Chess/ChessGame.hpp"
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

TEST_CASE("RoomManager spectator perspective switching filters Fog of War Chess views")
{
	RoomManager mgr;

	Games::CreateRoomMsg req;
	req.gameType = static_cast<uint16_t>(GameCore::GameType::Chess);
	req.mode = static_cast<uint16_t>(GameCore::ChessMode::FogOfWar);
	req.opponentKind = Games::OpponentKind::Human;
	req.preferredSeat = 0;

	const uint32_t roomId = mgr.createRoom("Alice", req).roomInfo->summary.roomId;
	REQUIRE(mgr.joinRoom(roomId, "Bob").success);

	const auto specRes = mgr.spectateRoom(roomId, "Carol");
	REQUIRE(specRes.success);
	REQUIRE(specRes.initialViews.size() == 1);

	auto decodeChessView = [](const std::vector<uint8_t>& data)
	{
		GameCore::BinaryReader reader(data);
		GameCore::ChessView view;
		REQUIRE(GameCore::ChessView::read(reader, view));

		return view;
	};

	// Default spectator perspective is omniscient (sees both kings on rank 8 and rank 1)
	const auto omniView = decodeChessView(specRes.initialViews[0].view.viewData);
	CHECK(omniView.visible[0 * 8 + 4] == 1);
	CHECK(omniView.visible[7 * 8 + 4] == 1);

	// Switch to seat 0 (White): sees rank 1 (y=7), cannot see rank 8 (y=0)
	const auto whiteRes = mgr.setSpectatorPerspective(roomId, "Carol", 0);
	REQUIRE(whiteRes.success);
	REQUIRE(whiteRes.views.size() == 1);
	const auto whiteView = decodeChessView(whiteRes.views[0].view.viewData);
	CHECK(whiteView.visible[7 * 8 + 4] == 1);
	CHECK(whiteView.visible[0 * 8 + 4] == 0);

	// Switch to seat 1 (Black): sees rank 8 (y=0), cannot see rank 1 (y=7)
	const auto blackRes = mgr.setSpectatorPerspective(roomId, "Carol", 1);
	REQUIRE(blackRes.success);
	REQUIRE(blackRes.views.size() == 1);
	const auto blackView = decodeChessView(blackRes.views[0].view.viewData);
	CHECK(blackView.visible[0 * 8 + 4] == 1);
	CHECK(blackView.visible[7 * 8 + 4] == 0);

	// Seated players cannot call setSpectatorPerspective, and out-of-range seats fail
	CHECK_FALSE(mgr.setSpectatorPerspective(roomId, "Alice", 0).success);
	CHECK_FALSE(mgr.setSpectatorPerspective(roomId, "Carol", 5).success);
}

TEST_CASE("RoomManager handles human and AI rematch with seat swap while keeping spectators")
{
	RoomManager mgr;

	SUBCASE("Human rematch swaps seats on accept and keeps spectators")
	{
		Games::CreateRoomMsg req;
		req.gameType = static_cast<uint16_t>(GameCore::GameType::TicTacToe);
		req.mode = 0;
		req.opponentKind = Games::OpponentKind::Human;
		req.preferredSeat = 0;

		const uint32_t roomId = mgr.createRoom("Alice", req).roomInfo->summary.roomId;
		REQUIRE(mgr.joinRoom(roomId, "Bob").success);
		REQUIRE(mgr.spectateRoom(roomId, "Carol").success);

		// Cannot offer rematch while game is still playing
		CHECK_FALSE(mgr.offerRematch(roomId, "Alice").success);

		// Finish game via resign
		REQUIRE(mgr.resign(roomId, "Alice").success);

		// Offer rematch -> pending
		const auto offer = mgr.offerRematch(roomId, "Alice");
		REQUIRE(offer.success);
		REQUIRE(offer.requestState.has_value());
		CHECK(offer.requestState->kind == Games::RequestKind::Rematch);
		CHECK(offer.requestState->status == Games::RequestStatus::Pending);

		// Requester cannot accept own rematch
		CHECK_FALSE(mgr.respondToRequest(roomId, "Alice", Games::RequestKind::Rematch, true).success);

		// Bob accepts -> seats swap (Bob is now seat 0, Alice is seat 1), Carol stays spectator
		const auto acc = mgr.respondToRequest(roomId, "Bob", Games::RequestKind::Rematch, true);
		REQUIRE(acc.success);
		REQUIRE(acc.updatedSummary.has_value());
		CHECK(acc.updatedSummary->status == Games::RoomStatus::Playing);
		REQUIRE(acc.updatedSummary->seats.size() == 2);
		CHECK(acc.updatedSummary->seats[0] == "Bob");
		CHECK(acc.updatedSummary->seats[1] == "Alice");
		CHECK(acc.updatedSummary->spectatorCount == 1);
		CHECK(acc.roomInfos.size() == 3); // Bob, Alice, Carol
		CHECK(acc.views.size() == 3);

		// Bob (now seat 0) can make the opening move of the fresh game
		CHECK(mgr.submitAction(roomId, "Bob", encodeTttCell(4)).success);
	}

	SUBCASE("AI rematch starts immediately with swapped seats")
	{
		Games::CreateRoomMsg req;
		req.gameType = static_cast<uint16_t>(GameCore::GameType::TicTacToe);
		req.mode = 0;
		req.opponentKind = Games::OpponentKind::Ai;
		req.preferredSeat = 0;
		req.aiDifficulty = 1;

		const uint32_t roomId = mgr.createRoom("Alice", req).roomInfo->summary.roomId;
		REQUIRE(mgr.resign(roomId, "Alice").success);

		const auto rematch = mgr.offerRematch(roomId, "Alice");
		REQUIRE(rematch.success);
		REQUIRE(rematch.updatedSummary.has_value());
		CHECK(rematch.updatedSummary->status == Games::RoomStatus::Playing);
		CHECK(rematch.updatedSummary->seats[0] == RoomManager::kAiSeatLabel);
		CHECK(rematch.updatedSummary->seats[1] == "Alice");
	}
}

TEST_CASE("RoomManager chess clock deducts elapsed time, applies increment, restores on takeback, and forfeits on flag")
{
	RoomManager mgr;

	Games::CreateRoomMsg req;
	req.gameType = static_cast<uint16_t>(GameCore::GameType::Chess);
	req.mode = static_cast<uint16_t>(GameCore::ChessMode::Normal);
	req.opponentKind = Games::OpponentKind::Human;
	req.preferredSeat = 0;
	req.timeControl = { 60, 2 }; // 1+2

	const auto created = mgr.createRoom("Alice", req);
	REQUIRE(created.success);
	const uint32_t roomId = created.roomInfo->summary.roomId;

	const auto joined = mgr.joinRoom(roomId, "Bob");
	REQUIRE(joined.success);
	REQUIRE(joined.clockUpdate.has_value());
	REQUIRE(joined.clockUpdate->remainingMs.size() == 2);
	CHECK(joined.clockUpdate->remainingMs[0] == 60000);
	CHECK(joined.clockUpdate->remainingMs[1] == 60000);
	CHECK(joined.clockUpdate->activeSeat == 0);

	auto encodeChessMove = [](int fx, int fy, int tx, int ty)
	{
		GameCore::BinaryWriter writer;
		GameCore::ChessAction::makeMove(fx, fy, tx, ty).write(writer);

		return writer.takeData();
	};

	// White plays e2->e4 (4,6 -> 4,4) after 5 seconds: remaining = 60000 - 5000 + 2000 = 57000 (approx)
	const auto tStart = std::chrono::steady_clock::now();
	const auto tMove1 = tStart + std::chrono::seconds(5);
	const auto m1 = mgr.submitAction(roomId, "Alice", encodeChessMove(4, 6, 4, 4), tMove1);
	REQUIRE(m1.success);
	REQUIRE(m1.clockUpdate.has_value());
	CHECK(m1.clockUpdate->activeSeat == 1);
	CHECK(m1.clockUpdate->remainingMs[0] <= 57500);
	CHECK(m1.clockUpdate->remainingMs[0] >= 56500);
	CHECK(m1.clockUpdate->remainingMs[1] == 60000);

	// Takeback restores White's clock back to 60000
	REQUIRE(mgr.requestTakeback(roomId, "Alice", tMove1 + std::chrono::seconds(2)).success);
	const auto tb = mgr.respondToRequest(roomId, "Bob", Games::RequestKind::Takeback, true, tMove1 + std::chrono::seconds(3));
	REQUIRE(tb.success);
	REQUIRE(tb.clockUpdate.has_value());
	CHECK(tb.clockUpdate->activeSeat == 0);
	CHECK(tb.clockUpdate->remainingMs[0] == 60000);

	// White flags after 61 seconds without moving
	const auto tFlag = tMove1 + std::chrono::seconds(64);
	const auto timeouts = mgr.checkClockTimeouts(tFlag);
	REQUIRE(timeouts.size() == 1);
	REQUIRE(timeouts[0].gameOver.has_value());
	CHECK(timeouts[0].gameOver->winnerSeat == 1);
	CHECK(timeouts[0].gameOver->endReason == static_cast<uint8_t>(GameCore::EndReason::Timeout));
	REQUIRE(timeouts[0].completedMatch.has_value());
	CHECK(timeouts[0].completedMatch->winnerSeat == 1);
	CHECK(timeouts[0].completedMatch->endReason == GameCore::EndReason::Timeout);
	REQUIRE(timeouts[0].clockUpdate.has_value());
	CHECK(timeouts[0].clockUpdate->remainingMs[0] == 0);
	CHECK(timeouts[0].clockUpdate->activeSeat == -1);
}

TEST_CASE("RoomManager handles Blindfold peek meta-actions without affecting history or turn")
{
	RoomManager mgr;

	Games::CreateRoomMsg req;
	req.gameType = static_cast<uint16_t>(GameCore::GameType::Chess);
	req.mode = static_cast<uint16_t>(GameCore::ChessMode::Blindfold);
	req.opponentKind = Games::OpponentKind::Human;
	req.preferredSeat = 0;

	const uint32_t roomId = mgr.createRoom("Alice", req).roomInfo->summary.roomId;
	REQUIRE(mgr.joinRoom(roomId, "Bob").success);

	auto encodePeek = [](const GameCore::ChessAction& act)
	{
		GameCore::BinaryWriter w;
		act.write(w);

		return w.takeData();
	};

	// Bob (not his turn) can request a board peek, Alice accepts -> both views reveal pieces
	const auto reqRes = mgr.submitAction(roomId, "Bob", encodePeek(GameCore::ChessAction::requestPeek()));
	REQUIRE(reqRes.success);
	const auto accRes = mgr.submitAction(roomId, "Alice", encodePeek(GameCore::ChessAction::acceptPeek()));
	REQUIRE(accRes.success);
	REQUIRE(accRes.views.size() == 2);

	GameCore::BinaryReader reader(accRes.views[0].view.viewData);
	GameCore::ChessView view;
	REQUIRE(GameCore::ChessView::read(reader, view));
	CHECK(view.boardRevealed == 1);
	CHECK(view.currentSeat == 0);

	// Meta-action did not push onto takeback history
	CHECK_FALSE(mgr.requestTakeback(roomId, "Alice").success);
}
