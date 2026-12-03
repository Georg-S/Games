#include "doctest.h"

#include "GameCore/Chess/ChessGame.hpp"
#include "GameCore/ConnectFour/ConnectFourGame.hpp"
#include "GameCore/GameCatalog.hpp"
#include "GameCore/TicTacToe/TicTacToeGame.hpp"

using namespace GameCore;

TEST_CASE("GameCatalog registers TicTacToe, ConnectFour, and all Chess modes")
{
	const auto& catalog = GameCatalog::instance();
	CHECK(catalog.modes().size() == 9);

	const auto* tttInfo = catalog.findMode(kTicTacToeClassicMode);
	REQUIRE(tttInfo != nullptr);
	CHECK(tttInfo->gameName == "Tic-Tac-Toe");
	CHECK(tttInfo->seatCount == 2);
	CHECK(tttInfo->supportsAi);
	CHECK_FALSE(tttInfo->supportsClock);

	const auto* cn4Info = catalog.findMode(kConnectFourClassicMode);
	REQUIRE(cn4Info != nullptr);
	CHECK(cn4Info->gameName == "Connect Four");
	CHECK(cn4Info->supportsAi);
	CHECK_FALSE(cn4Info->supportsClock);

	const auto* chessNormal = catalog.findMode(kChessNormalMode);
	REQUIRE(chessNormal != nullptr);
	CHECK(chessNormal->gameName == "Chess");
	CHECK(chessNormal->modeName == "Normal");
	CHECK(chessNormal->supportsAi);
	CHECK(chessNormal->supportsClock);

	for (const GameModeId variant : {
		kChessSwapMode, kChessTrapMode, kChessFogOfWarMode, kChessDarkChessMode,
		kChessBlindfoldMode, kChessBlindfoldForgivingMode })
	{
		const auto* info = catalog.findMode(variant);
		REQUIRE(info != nullptr);
		CHECK(info->gameName == "Chess");
		CHECK_FALSE(info->supportsAi);
		CHECK(info->supportsClock);
	}

	CHECK(catalog.findMode(GameModeId{ GameType::TicTacToe, 999 }) == nullptr);
}

TEST_CASE("GameCatalog creates games and AIs for registered modes")
{
	const auto& catalog = GameCatalog::instance();

	for (const auto& info : catalog.modes())
	{
		auto game = catalog.createGame(info.id);
		REQUIRE(game != nullptr);
		CHECK(game->modeId() == info.id);

		auto ai = catalog.createAi(info.id, 2);
		if (info.supportsAi)
			CHECK(ai != nullptr);
		else
			CHECK(ai == nullptr);
	}

	CHECK(catalog.createGame(GameModeId{ GameType::Chess, 999 }) == nullptr);
	CHECK(catalog.createAi(GameModeId{ GameType::Chess, 999 }) == nullptr);
}
