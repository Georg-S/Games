#include "doctest.h"

#include <cstdint>
#include <vector>

#include "GameCore/ConnectFour/ConnectFourGame.hpp"

using namespace GameCore;

namespace
{
	bool dropColumn(IGame& game, int seat, uint8_t column)
	{
		BinaryWriter writer;
		ConnectFourAction{ column }.write(writer);
		BinaryReader reader(writer.data());

		return game.applyAction(seat, reader);
	}
} // namespace

TEST_CASE("ConnectFour detects vertical, horizontal, and diagonal wins")
{
	SUBCASE("Vertical win for seat 0")
	{
		ConnectFourGame game;
		for (int i = 0; i < 3; ++i)
		{
			REQUIRE(dropColumn(game, 0, 3));
			REQUIRE(dropColumn(game, 1, 4));
		}
		REQUIRE(dropColumn(game, 0, 3));

		REQUIRE(game.result().has_value());
		CHECK(*game.result() == GameResult::win(0, EndReason::Normal));
		CHECK(game.currentSeat() == kNoSeat);
	}

	SUBCASE("Horizontal win for seat 1")
	{
		ConnectFourGame game;
		REQUIRE(dropColumn(game, 0, 6));
		REQUIRE(dropColumn(game, 1, 0));
		REQUIRE(dropColumn(game, 0, 6));
		REQUIRE(dropColumn(game, 1, 1));
		REQUIRE(dropColumn(game, 0, 6));
		REQUIRE(dropColumn(game, 1, 2));
		REQUIRE(dropColumn(game, 0, 5));
		REQUIRE(dropColumn(game, 1, 3));

		REQUIRE(game.result().has_value());
		CHECK(*game.result() == GameResult::win(1, EndReason::Normal));
	}

	SUBCASE("Diagonal-up win for seat 0")
	{
		// Build diagonal (0,0), (1,1), (2,2), (3,3) for seat 0
		ConnectFourGame game;
		REQUIRE(dropColumn(game, 0, 0)); // (0,0) Y
		REQUIRE(dropColumn(game, 1, 1)); // (1,0) R
		REQUIRE(dropColumn(game, 0, 1)); // (1,1) Y
		REQUIRE(dropColumn(game, 1, 2)); // (2,0) R
		REQUIRE(dropColumn(game, 0, 3)); // (3,0) Y
		REQUIRE(dropColumn(game, 1, 2)); // (2,1) R
		REQUIRE(dropColumn(game, 0, 2)); // (2,2) Y
		REQUIRE(dropColumn(game, 1, 3)); // (3,1) R
		REQUIRE(dropColumn(game, 0, 5)); // filler
		REQUIRE(dropColumn(game, 1, 3)); // (3,2) R
		REQUIRE(dropColumn(game, 0, 3)); // (3,3) Y -> win

		REQUIRE(game.result().has_value());
		CHECK(*game.result() == GameResult::win(0, EndReason::Normal));
	}

	SUBCASE("Diagonal-down win for seat 0")
	{
		// Build diagonal (3,0), (2,1), (1,2), (0,3) for seat 0
		ConnectFourGame game;
		REQUIRE(dropColumn(game, 0, 3)); // (3,0) Y
		REQUIRE(dropColumn(game, 1, 2)); // (2,0) R
		REQUIRE(dropColumn(game, 0, 2)); // (2,1) Y
		REQUIRE(dropColumn(game, 1, 1)); // (1,0) R
		REQUIRE(dropColumn(game, 0, 0)); // (0,0) Y
		REQUIRE(dropColumn(game, 1, 1)); // (1,1) R
		REQUIRE(dropColumn(game, 0, 1)); // (1,2) Y
		REQUIRE(dropColumn(game, 1, 0)); // (0,1) R
		REQUIRE(dropColumn(game, 0, 5)); // filler
		REQUIRE(dropColumn(game, 1, 0)); // (0,2) R
		REQUIRE(dropColumn(game, 0, 0)); // (0,3) Y -> win

		REQUIRE(game.result().has_value());
		CHECK(*game.result() == GameResult::win(0, EndReason::Normal));
	}
}

TEST_CASE("ConnectFour detects draw on full board")
{
	// Construct a known 7x6 draw pattern (no 4 in a row):
	// Cols 0,1,2,4,5,6 alternate in pairs of 3 rows; col 3 offset.
	// Row 0..5 for each column:
	// c0: Y R Y R Y R
	// c1: Y R Y R Y R
	// c2: R Y R Y R Y
	// c3: Y R Y R Y R
	// c4: Y R Y R Y R
	// c5: R Y R Y R Y
	// c6: R Y R Y R Y
	// Play columns in pairs so turns alternate cleanly:
	ConnectFourGame game;
	const std::vector<uint8_t> moves = {
		// Row 0 & 1 for cols 0,1,2,3,4,5,6
		0, 2,  1, 5,  3, 6,  4, 0,
		2, 1,  5, 3,  6, 4,
		// Row 2 & 3
		0, 2,  1, 5,  3, 6,  4, 0,
		2, 1,  5, 3,  6, 4,
		// Row 4 & 5
		0, 2,  1, 5,  3, 6,  4, 0,
		2, 1,  5, 3,  6, 4
	};
	REQUIRE(moves.size() == 42);
	for (size_t i = 0; i < moves.size(); ++i)
		REQUIRE(dropColumn(game, static_cast<int>(i % 2), moves[i]));

	REQUIRE(game.result().has_value());
	CHECK(game.result()->isDraw());
	CHECK(game.result()->reason == EndReason::Normal);
}

TEST_CASE("ConnectFour rejects illegal actions")
{
	ConnectFourGame game;

	// Wrong seat
	CHECK_FALSE(dropColumn(game, 1, 3));

	// Out-of-bounds column
	CHECK_FALSE(dropColumn(game, 0, 7));
	CHECK_FALSE(dropColumn(game, 0, 255));

	// Fill column 0 (6 discs: alternating Y, R, Y, R, Y, R)
	for (int i = 0; i < cn4::kBoardHeight; ++i)
		REQUIRE(dropColumn(game, i % 2, 0));

	// 7th disc in column 0 must be rejected
	CHECK_FALSE(dropColumn(game, 0, 0));

	// Forfeit ends game and blocks further moves
	game.forfeit(0, EndReason::Disconnect);
	REQUIRE(game.result().has_value());
	CHECK(*game.result() == GameResult::win(1, EndReason::Disconnect));
	CHECK_FALSE(dropColumn(game, 0, 1));
}

TEST_CASE("ConnectFour clone is independent and view round-trips")
{
	ConnectFourGame game;
	REQUIRE(dropColumn(game, 0, 3));

	auto copy = game.clone();
	REQUIRE(dropColumn(*copy, 1, 3));

	CHECK(game.board().columnHeight(3) == 1);
	CHECK(game.currentSeat() == 1);

	BinaryWriter writer;
	copy->writeView(Perspective::omniscient(), writer);
	BinaryReader reader(writer.data());

	ConnectFourView view;
	REQUIRE(ConnectFourView::read(reader, view));
	CHECK(reader.atEnd());
	CHECK(view.cells[0 * cn4::kBoardWidth + 3] == static_cast<uint8_t>(cn4::PlayerColor::YELLOW));
	CHECK(view.cells[1 * cn4::kBoardWidth + 3] == static_cast<uint8_t>(cn4::PlayerColor::RED));
	CHECK(view.lastColumn == 3);
	CHECK(view.lastRow == 1);
	CHECK(view.currentSeat == 0);
	CHECK_FALSE(view.result.has_value());
}

TEST_CASE("ConnectFour AI takes immediate win and blocks opponent win")
{
	ConnectFourAi ai(4);

	SUBCASE("Takes immediate winning move")
	{
		ConnectFourGame game;
		REQUIRE(dropColumn(game, 0, 2));
		REQUIRE(dropColumn(game, 1, 0));
		REQUIRE(dropColumn(game, 0, 2));
		REQUIRE(dropColumn(game, 1, 0));
		REQUIRE(dropColumn(game, 0, 2));
		REQUIRE(dropColumn(game, 1, 6));

		const auto actionBytes = ai.chooseAction(game, 0);
		REQUIRE(!actionBytes.empty());
		BinaryReader reader(actionBytes);
		REQUIRE(game.applyAction(0, reader));
		REQUIRE(game.result().has_value());
		CHECK(*game.result() == GameResult::win(0, EndReason::Normal));
	}

	SUBCASE("Blocks immediate vertical threat")
	{
		ConnectFourGame game;
		REQUIRE(dropColumn(game, 0, 3));
		REQUIRE(dropColumn(game, 1, 0));
		REQUIRE(dropColumn(game, 0, 3));
		REQUIRE(dropColumn(game, 1, 1));
		REQUIRE(dropColumn(game, 0, 3));

		const auto actionBytes = ai.chooseAction(game, 1);
		REQUIRE(!actionBytes.empty());
		BinaryReader checkReader(actionBytes);
		ConnectFourAction act;
		REQUIRE(ConnectFourAction::read(checkReader, act));
		CHECK(act.column == 3);
	}
}
