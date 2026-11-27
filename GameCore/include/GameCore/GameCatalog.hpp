#pragma once

#include <memory>
#include <string>
#include <vector>

#include "GameCore/IGame.hpp"

namespace GameCore
{
	/// Metadata describing a playable game mode (sent to the lobby client to populate the create-game UI).
	struct GameModeInfo
	{
		GameModeId id;
		std::string gameName;
		std::string modeName;
		std::string description;
		int seatCount = 2;
		bool supportsAi = false;
		bool supportsClock = false;
		std::vector<std::string> seatLabels;
		std::vector<std::string> aiDifficultyLabels; // 1-based difficulty tiers (empty when supportsAi == false)
	};

	/// Central registry of all supported game modes and factory for IGame / IAiPlayer instances.
	class GameCatalog
	{
	public:
		static const GameCatalog& instance();

		const std::vector<GameModeInfo>& modes() const;
		const GameModeInfo* findMode(GameModeId id) const;

		std::unique_ptr<IGame> createGame(GameModeId id) const;
		std::unique_ptr<IAiPlayer> createAi(GameModeId id, int difficulty = 0) const;

	private:
		GameCatalog();

		std::vector<GameModeInfo> m_modes;
	};
} // namespace GameCore
