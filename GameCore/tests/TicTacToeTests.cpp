#include "doctest.h"

#include <cstdint>
#include <vector>

#include "GameCore/TicTacToe/TicTacToeGame.hpp"

using namespace GameCore;

namespace
{
	bool playCell(IGame& game, int seat, uint8_t cell)
	{
		BinaryWriter writer;
		TicTacToeAction{ cell }.write(writer);
		BinaryReader reader(writer.data());

		return game.applyAction(seat, reader);
	}
} // namespace

TEST_CASE("TicTacToe detects horizontal, vertical, and diagonal wins")
{
	SUBCASE("Horizontal win for seat 0")
	{
		TicTacToeGame game;
		REQUIRE(playCell(game, 0, 0));
		REQUIRE(playCell(game, 1, 3));
		REQUIRE(playCell(game, 0, 1));
		REQUIRE(playCell(game, 1, 4));
		REQUIRE(playCell(game, 0, 2));

		REQUIRE(game.result().has_value());
		CHECK(*game.result() == GameResult::win(0, EndReason::Normal));
		CHECK(game.currentSeat() == kNoSeat);
	}

	SUBCASE("Vertical win for seat 1")
	{
		TicTacToeGame game;
		REQUIRE(playCell(game, 0, 0));
		REQUIRE(playCell(game, 1, 1));
		REQUIRE(playCell(game, 0, 2));
		REQUIRE(playCell(game, 1, 4));
		REQUIRE(playCell(game, 0, 6));
		REQUIRE(playCell(game, 1, 7));

		REQUIRE(game.result().has_value());
		CHECK(*game.result() == GameResult::win(1, EndReason::Normal));
	}

	SUBCASE("Diagonal win for seat 0")
	{
		TicTacToeGame game;
		REQUIRE(playCell(game, 0, 0));
		REQUIRE(playCell(game, 1, 1));
		REQUIRE(playCell(game, 0, 4));
		REQUIRE(playCell(game, 1, 2));
		REQUIRE(playCell(game, 0, 8));

		REQUIRE(game.result().has_value());
		CHECK(*game.result() == GameResult::win(0, EndReason::Normal));
	}
}

TEST_CASE("TicTacToe detects draw on full board")
{
	// X O X
	// X O O
	// O X X
	TicTacToeGame game;
	const std::vector<uint8_t> moves = { 0, 1, 2, 4, 3, 5, 7, 6, 8 };
	for (size_t i = 0; i < moves.size(); ++i)
		REQUIRE(playCell(game, static_cast<int>(i % 2), moves[i]));

	REQUIRE(game.result().has_value());
	CHECK(game.result()->isDraw());
	CHECK(game.result()->reason == EndReason::Normal);
}

TEST_CASE("TicTacToe rejects illegal actions")
{
	TicTacToeGame game;

	// Wrong turn
	CHECK_FALSE(playCell(game, 1, 0));

	// Out-of-bounds cell
	CHECK_FALSE(playCell(game, 0, 9));
	CHECK_FALSE(playCell(game, 0, 255));

	// Trailing garbage bytes
	{
		BinaryWriter writer;
		writer.write(uint8_t{ 0 });
		writer.write(uint8_t{ 99 });
		BinaryReader reader(writer.data());
		CHECK_FALSE(game.applyAction(0, reader));
	}

	// Valid move, then occupied cell
	REQUIRE(playCell(game, 0, 4));
	CHECK_FALSE(playCell(game, 1, 4));

	// Move after game over is rejected
	game.forfeit(1, EndReason::Resign);
	REQUIRE(game.result().has_value());
	CHECK(*game.result() == GameResult::win(0, EndReason::Resign));
	CHECK_FALSE(playCell(game, 1, 0));
}

TEST_CASE("TicTacToe clone is independent and view round-trips")
{
	TicTacToeGame game;
	REQUIRE(playCell(game, 0, 4));

	auto copy = game.clone();
	REQUIRE(playCell(*copy, 1, 0));

	// Original must remain unchanged
	CHECK(game.currentSeat() == 1);
	CHECK(game.board().at(0) == ttt::PlayerColor::NONE);

	// Serialize and deserialize view from copy
	BinaryWriter writer;
	copy->writeView(Perspective::seat(0), writer);
	BinaryReader reader(writer.data());

	TicTacToeView view;
	REQUIRE(TicTacToeView::read(reader, view));
	CHECK(reader.atEnd());
	CHECK(view.cells[4] == static_cast<uint8_t>(ttt::PlayerColor::CROSS));
	CHECK(view.cells[0] == static_cast<uint8_t>(ttt::PlayerColor::DOT));
	CHECK(view.currentSeat == 0);
	CHECK(view.lastMove == 0);
	CHECK_FALSE(view.result.has_value());
}

TEST_CASE("TicTacToe agreeDraw sets DrawAgreed result")
{
	TicTacToeGame game;
	game.agreeDraw();
	REQUIRE(game.result().has_value());
	CHECK(*game.result() == GameResult::draw(EndReason::DrawAgreed));
}

TEST_CASE("TicTacToe AI takes immediate win and blocks opponent win")
{
	TicTacToeAi ai;

	SUBCASE("Takes immediate winning move")
	{
		// X at 0, 1; O at 3, 4 -> X must play 2 to win immediately
		TicTacToeGame game;
		REQUIRE(playCell(game, 0, 0));
		REQUIRE(playCell(game, 1, 3));
		REQUIRE(playCell(game, 0, 1));
		REQUIRE(playCell(game, 1, 4));

		const auto actionBytes = ai.chooseAction(game, 0);
		REQUIRE(!actionBytes.empty());
		BinaryReader reader(actionBytes);
		REQUIRE(game.applyAction(0, reader));
		REQUIRE(game.result().has_value());
		CHECK(*game.result() == GameResult::win(0, EndReason::Normal));
	}

	SUBCASE("Blocks immediate opponent threat")
	{
		// X at 0, 1; O at 4 -> O must block at 2
		TicTacToeGame game;
		REQUIRE(playCell(game, 0, 0));
		REQUIRE(playCell(game, 1, 4));
		REQUIRE(playCell(game, 0, 1));

		const auto actionBytes = ai.chooseAction(game, 1);
		REQUIRE(!actionBytes.empty());
		BinaryReader checkReader(actionBytes);
		TicTacToeAction act;
		REQUIRE(TicTacToeAction::read(checkReader, act));
		CHECK(act.cell == 2);
	}

	SUBCASE("AI vs AI always ends in a draw")
	{
		TicTacToeGame game;
		while (!game.result().has_value())
		{
			const int seat = game.currentSeat();
			const auto bytes = ai.chooseAction(game, seat);
			REQUIRE(!bytes.empty());
			BinaryReader reader(bytes);
			REQUIRE(game.applyAction(seat, reader));
		}
		CHECK(game.result()->isDraw());
	}
}
