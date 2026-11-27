#include "GameCore/GameCatalog.hpp"

#include <algorithm>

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
			{ "X", "O" }
		});

		m_modes.push_back(GameModeInfo{
			kConnectFourClassicMode,
			"Connect Four",
			"Classic",
			"Drop discs into a 7x6 grid. First player to connect four in a row wins.",
			2,
			true,
			false,
			{ "Yellow", "Red" }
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

		return nullptr;
	}

	std::unique_ptr<IAiPlayer> GameCatalog::createAi(GameModeId id, int difficulty) const
	{
		if (id == kTicTacToeClassicMode)
			return std::make_unique<TicTacToeAi>();
		if (id == kConnectFourClassicMode)
		{
			const int depth = (difficulty > 0) ? std::clamp(difficulty, 1, 8) : 5;

			return std::make_unique<ConnectFourAi>(depth);
		}

		return nullptr;
	}
} // namespace GameCore
