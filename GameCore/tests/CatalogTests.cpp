#include "doctest.h"

#include "GameCore/ConnectFour/ConnectFourGame.hpp"
#include "GameCore/GameCatalog.hpp"
#include "GameCore/TicTacToe/TicTacToeGame.hpp"

using namespace GameCore;

TEST_CASE("GameCatalog registers TicTacToe and ConnectFour modes")
{
	const auto& catalog = GameCatalog::instance();
	CHECK(catalog.modes().size() >= 2);

	const auto* tttInfo = catalog.findMode(kTicTacToeClassicMode);
	REQUIRE(tttInfo != nullptr);
	CHECK(tttInfo->gameName == "Tic-Tac-Toe");
	CHECK(tttInfo->seatCount == 2);
	CHECK(tttInfo->supportsAi);
	CHECK(tttInfo->seatLabels.size() == 2);

	const auto* cn4Info = catalog.findMode(kConnectFourClassicMode);
	REQUIRE(cn4Info != nullptr);
	CHECK(cn4Info->gameName == "Connect Four");
	CHECK(cn4Info->seatCount == 2);
	CHECK(cn4Info->supportsAi);
	CHECK(cn4Info->seatLabels.size() == 2);

	CHECK(catalog.findMode(GameModeId{ GameType::TicTacToe, 999 }) == nullptr);
}

TEST_CASE("GameCatalog creates games and AIs for registered modes")
{
	const auto& catalog = GameCatalog::instance();

	auto tttGame = catalog.createGame(kTicTacToeClassicMode);
	REQUIRE(tttGame != nullptr);
	CHECK(tttGame->modeId() == kTicTacToeClassicMode);
	CHECK(catalog.createAi(kTicTacToeClassicMode) != nullptr);

	auto cn4Game = catalog.createGame(kConnectFourClassicMode);
	REQUIRE(cn4Game != nullptr);
	CHECK(cn4Game->modeId() == kConnectFourClassicMode);
	CHECK(catalog.createAi(kConnectFourClassicMode, 3) != nullptr);

	CHECK(catalog.createGame(GameModeId{ GameType::Chess, 999 }) == nullptr);
	CHECK(catalog.createAi(GameModeId{ GameType::Chess, 999 }) == nullptr);
}
