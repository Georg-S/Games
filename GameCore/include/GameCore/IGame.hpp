#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <tuple>
#include <vector>

#include "GameCore/BinaryIO.hpp"
#include "GameCore/Perspective.hpp"
#include "GameCore/Result.hpp"

namespace GameCore
{
	/// Top-level game families supported by GameCore.
	enum class GameType : uint16_t
	{
		TicTacToe = 0,
		ConnectFour = 1,
		Chess = 2
	};

	/// Uniquely identifies a playable game and mode (e.g. Chess + FogOfWar).
	struct GameModeId
	{
		GameType type = GameType::TicTacToe;
		uint16_t mode = 0;

		bool operator==(const GameModeId& other) const;
		bool operator!=(const GameModeId& other) const;
		bool operator<(const GameModeId& other) const;
	};

	/// Special return values for IGame::currentSeat()
	inline constexpr int kAnySeat = -1; // Simultaneous phase (e.g. Trap Chess bomb setup)
	inline constexpr int kNoSeat = -2;  // Game is already over

	/// Authoritative, UI-free game state interface implemented by every game and mode.
	/// Actions and views are exchanged as opaque binary payloads so the server and protocol stay game-agnostic.
	class IGame
	{
	public:
		virtual ~IGame() = default;

		virtual GameModeId modeId() const = 0;
		/// Returns a deep copy of the game state (used for takeback history and background AI evaluation).
		virtual std::unique_ptr<IGame> clone() const = 0;
		virtual int seatCount() const = 0;
		/// Seat index whose turn it is, kAnySeat during simultaneous phases, or kNoSeat once the game is over.
		virtual int currentSeat() const = 0;
		/// Validates and applies a serialized action from `seat`. Returns false if the action is illegal or malformed.
		virtual bool applyAction(int seat, BinaryReader& action) = 0;
		/// Returns true if `actionData` is a non-turn meta-action (e.g. a mode-specific UI request)
		/// that should not consume clock time or push onto the takeback history stack.
		virtual bool isMetaAction(const std::vector<uint8_t>& actionData) const;
		/// Serializes the game state filtered for the requested perspective (hiding secret info such as fog or traps).
		virtual void writeView(Perspective who, BinaryWriter& out) const = 0;
		virtual std::optional<GameResult> result() const = 0;
		/// Ends the game immediately with `seat` losing (e.g. resign, timeout, or disconnect).
		virtual void forfeit(int seat, EndReason reason = EndReason::Resign) = 0;
		/// Ends the game immediately as an agreed draw.
		virtual void agreeDraw() = 0;
	};

	/// Generic AI opponent interface; produces serialized action bytes suitable for IGame::applyAction().
	class IAiPlayer
	{
	public:
		virtual ~IAiPlayer() = default;

		/// Computes an action for `seat` on the given game state and returns its serialized bytes.
		/// Returns an empty vector if no legal action exists (e.g. game is over or wrong seat).
		virtual std::vector<uint8_t> chooseAction(const IGame& game, int seat) = 0;
	};
} // namespace GameCore
