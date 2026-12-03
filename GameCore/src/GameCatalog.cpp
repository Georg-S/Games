#include "GameCore/GameCatalog.hpp"

#include <algorithm>

#include "GameCore/Chess/ChessAi.hpp"
#include "GameCore/Chess/ChessGame.hpp"
#include "GameCore/ConnectFour/ConnectFourGame.hpp"
#include "GameCore/TicTacToe/TicTacToeGame.hpp"

namespace GameCore
{
	GameCatalog::GameCatalog()
	{
		m_modes.push_back(GameModeInfo{
			kTicTacToeClassicMode,
			"Tic-Tac-Toe",
			"Classic",
			"Classic 3x3 Tic-Tac-Toe. First player to get three in a row wins.",
			2,
			true,
			false,
			{ "X", "O" },
			{ "Optimal" }
		});

		m_modes.push_back(GameModeInfo{
			kConnectFourClassicMode,
			"Connect Four",
			"Classic",
			"Drop discs into a 7x6 grid. First player to connect four in a row wins.",
			2,
			true,
			false,
			{ "Yellow", "Red" },
			{ "Easy", "Normal", "Hard" }
		});

		m_modes.push_back(GameModeInfo{
			kChessNormalMode,
			"Chess",
			"Normal",
			"Standard chess rules.",
			2,
			true,
			true,
			{ "White", "Black" },
			{ "Easy", "Normal", "Hard" }
		});

		m_modes.push_back(GameModeInfo{
			kChessSwapMode,
			"Chess",
			"Swap",
			"Standard chess rules, plus you may swap any two of your own pieces as a move.",
			2,
			false,
			true,
			{ "White", "Black" },
			{}
		});

		m_modes.push_back(GameModeInfo{
			kChessTrapMode,
			"Chess",
			"Trap",
			"Each player secretly places 3 bombs on their own pieces before play. Capturing a bombed piece destroys both pieces; losing your king loses the game.",
			2,
			false,
			true,
			{ "White", "Black" },
			{}
		});

		m_modes.push_back(GameModeInfo{
			kChessFogOfWarMode,
			"Chess",
			"Fog of War",
			"You can only see squares within a 1-square radius of your pieces. Capture the enemy king to win.",
			2,
			false,
			true,
			{ "White", "Black" },
			{}
		});

		m_modes.push_back(GameModeInfo{
			kChessDarkChessMode,
			"Chess",
			"Fog of War (Move Vision)",
			"You can only see your own pieces and the squares they can move to or capture on. Check is ignored; capture the enemy king to win.",
			2,
			false,
			true,
			{ "White", "Black" },
			{}
		});

		m_modes.push_back(GameModeInfo{
			kChessBlindfoldMode,
			"Chess",
			"Blindfold",
			"All pieces are hidden. Illegal moves are rejected so you can retry. You can request a board peek until the next move.",
			2,
			false,
			true,
			{ "White", "Black" },
			{}
		});

		m_modes.push_back(GameModeInfo{
			kChessBlindfoldForgivingMode,
			"Chess",
			"Blindfold (Forgiving)",
			"All pieces are hidden. Illegal moves are discarded and pass the turn; check is ignored and capturing the enemy king wins. You can request a board peek until the next move.",
			2,
			false,
			true,
			{ "White", "Black" },
			{}
		});
	}

	const GameCatalog& GameCatalog::instance()
	{
		static const GameCatalog catalog;

		return catalog;
	}

	const std::vector<GameModeInfo>& GameCatalog::modes() const
	{
		return m_modes;
	}

	const GameModeInfo* GameCatalog::findMode(GameModeId id) const
	{
		for (const auto& info : m_modes)
		{
			if (info.id == id)
				return &info;
		}

		return nullptr;
	}

	std::unique_ptr<IGame> GameCatalog::createGame(GameModeId id) const
	{
		if (id == kTicTacToeClassicMode)
			return std::make_unique<TicTacToeGame>();
		if (id == kConnectFourClassicMode)
			return std::make_unique<ConnectFourGame>();
		if (id == kChessNormalMode)
			return std::make_unique<ChessGame>(ChessMode::Normal);
		if (id == kChessSwapMode)
			return std::make_unique<ChessGame>(ChessMode::Swap);
		if (id == kChessTrapMode)
			return std::make_unique<ChessGame>(ChessMode::Trap);
		if (id == kChessFogOfWarMode)
			return std::make_unique<ChessGame>(ChessMode::FogOfWar);
		if (id == kChessDarkChessMode)
			return std::make_unique<ChessGame>(ChessMode::DarkChess);
		if (id == kChessBlindfoldMode)
			return std::make_unique<ChessGame>(ChessMode::Blindfold);
		if (id == kChessBlindfoldForgivingMode)
			return std::make_unique<ChessGame>(ChessMode::BlindfoldForgiving);

		return nullptr;
	}

	std::unique_ptr<IAiPlayer> GameCatalog::createAi(GameModeId id, int difficulty) const
	{
		if (id == kTicTacToeClassicMode)
			return std::make_unique<TicTacToeAi>();
		if (id == kConnectFourClassicMode)
		{
			// Difficulty tiers: 1 = Easy, 2 (or 0/default) = Normal, 3 = Hard (Pi-friendly depths)
			int depth = 4;
			if (difficulty == 1)
				depth = 2;
			else if (difficulty >= 3)
				depth = 5;

			return std::make_unique<ConnectFourAi>(depth);
		}
		if (id == kChessNormalMode)
		{
			// Keep search depths shallow so a Raspberry Pi server stays responsive
			int depth = 2;
			if (difficulty == 1)
				depth = 1;
			else if (difficulty >= 3)
				depth = 3;

			return std::make_unique<ChessAi>(depth);
		}

		return nullptr;
	}
} // namespace GameCore
