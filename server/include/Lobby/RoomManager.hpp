#pragma once

#include <chrono>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "Bots/BotWorker.hpp"
#include "GameCore/IGame.hpp"
#include "Protocol.hpp"
#include "Stats/StatsRepository.hpp"

/// A single participant's targeted view payload (sent to one user).
struct TargetedGameView
{
	std::string username;
	Games::GameViewMsg view;
};

/// A single participant's targeted RoomInfo update (e.g. after seat swap on rematch).
struct TargetedRoomInfo
{
	std::string username;
	Games::RoomInfoMsg info;
};

/// Outcome of a lobby room action (create, join, spectate, leave).
struct RoomActionResult
{
	bool success = false;
	std::string errorMessage;
	std::optional<Games::RoomInfoMsg> roomInfo;
	std::optional<Games::RoomSummary> updatedSummary;
	std::optional<uint32_t> removedRoomId;
	std::vector<TargetedGameView> initialViews;
	std::optional<Games::GameOverMsg> gameOver;
	std::optional<CompletedMatch> completedMatch;
	std::optional<Games::ClockUpdateMsg> clockUpdate;
	std::vector<std::string> notifyUsers; // participants to notify with GameOver / ClockUpdate
};

/// Outcome of an in-game action, resign, or draw/takeback request.
struct GameSessionResult
{
	bool success = false;
	std::string errorMessage;
	std::vector<std::string> participants; // canonical/normalized usernames currently in the room
	std::vector<TargetedRoomInfo> roomInfos;
	std::vector<TargetedGameView> views;
	std::optional<Games::GameOverMsg> gameOver;
	std::optional<CompletedMatch> completedMatch;
	std::optional<Games::ClockUpdateMsg> clockUpdate;
	std::optional<Games::RequestStateMsg> requestState;
	std::optional<Games::RoomSummary> updatedSummary;
};

/// Snapshot stored on the takeback stack before each accepted move.
struct GameHistoryEntry
{
	std::unique_ptr<GameCore::IGame> snapshot;
	int actingSeat = 0;
	std::vector<uint32_t> clockRemainingMs;
};

/// Active draw or takeback request awaiting the opponent's response.
struct PendingRoomRequest
{
	Games::RequestKind kind = Games::RequestKind::Draw;
	int requesterSeat = 0;
	std::string requesterUsername;
};

/// Server-side room state including the authoritative IGame instance, takeback history, and spectators.
struct LobbyRoom
{
	uint32_t roomId = 0;
	uint16_t gameType = 0;
	uint16_t mode = 0;
	std::string hostUsername;
	std::vector<std::string> seats; // empty = open, "AI" = server bot, else canonical username
	uint8_t maxSeats = 2;
	std::set<std::string> spectators; // normalized lowercase usernames
	std::map<std::string, GameCore::Perspective> spectatorPerspectives;
	Games::RoomStatus status = Games::RoomStatus::Waiting;
	Games::OpponentKind opponentKind = Games::OpponentKind::Human;
	uint8_t aiDifficulty = 0;
	Games::TimeControl timeControl;

	std::unique_ptr<GameCore::IGame> game;
	std::vector<GameHistoryEntry> history;
	std::optional<PendingRoomRequest> pendingRequest;
	uint64_t stateGeneration = 0;
	bool botJobInFlight = false;
	std::map<int, std::chrono::steady_clock::time_point> disconnectedDeadlines;
	std::vector<uint32_t> clockRemainingMs;
	std::chrono::steady_clock::time_point lastClockTimestamp{};
	bool clockRunning = false;

	bool hasClock() const;
	Games::RoomSummary toSummary() const;
};

/// Manages active lobby rooms, membership, authoritative IGame sessions, takebacks, and draw/resign requests.
class RoomManager
{
public:
	static constexpr size_t kDefaultMaxRoomsPerUser = 3;
	static constexpr std::chrono::seconds kDefaultDisconnectForfeitTimeout{ 60 };
	static constexpr const char* kAiSeatLabel = "AI";

	explicit RoomManager(
		size_t maxRoomsPerUser = kDefaultMaxRoomsPerUser,
		std::chrono::seconds disconnectForfeitTimeout = kDefaultDisconnectForfeitTimeout);

	static Games::CatalogMsg buildCatalogMessage();
	Games::RoomListMsg buildRoomListMessage() const;

	RoomActionResult createRoom(const std::string& hostUsername, const Games::CreateRoomMsg& req);
	RoomActionResult joinRoom(uint32_t roomId, const std::string& username);
	RoomActionResult spectateRoom(uint32_t roomId, const std::string& username);
	RoomActionResult leaveRoom(uint32_t roomId, const std::string& username);

	GameSessionResult submitAction(
		uint32_t roomId,
		const std::string& username,
		const std::vector<uint8_t>& actionData,
		std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());
	GameSessionResult resign(uint32_t roomId, const std::string& username);
	GameSessionResult offerDraw(uint32_t roomId, const std::string& username);
	GameSessionResult requestTakeback(
		uint32_t roomId,
		const std::string& username,
		std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());
	GameSessionResult offerRematch(
		uint32_t roomId,
		const std::string& username,
		std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());
	GameSessionResult respondToRequest(
		uint32_t roomId,
		const std::string& username,
		Games::RequestKind kind,
		bool accept,
		std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());
	GameSessionResult setSpectatorPerspective(uint32_t roomId, const std::string& username, int8_t seatIndex);

	/// Collects BotJobs for all active rooms where it is currently an AI seat's turn and no job is in flight.
	std::vector<BotJob> collectDueBotJobs();
	/// Applies a completed BotResult if its stateGeneration still matches the room; stale results are discarded.
	GameSessionResult applyBotAction(
		const BotResult& result,
		std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());

	/// Cleans up waiting rooms/spectators and starts disconnect forfeit timers for active games.
	struct DisconnectCleanup
	{
		std::vector<Games::RoomSummary> updatedRooms;
		std::vector<uint32_t> removedRoomIds;
	};
	DisconnectCleanup handleUserDisconnected(
		const std::string& username,
		std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());

	/// Active-room snapshots to resend to a user upon login/reconnection (clears any pending forfeit timer).
	struct ReconnectSnapshot
	{
		std::vector<Games::RoomInfoMsg> rooms;
		std::vector<Games::GameViewMsg> views;
		std::vector<Games::ClockUpdateMsg> clocks;
	};
	ReconnectSnapshot handleUserReconnected(
		const std::string& username,
		std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());

	/// Checks all active rooms for expired disconnect forfeit deadlines and forfeits timed-out seats.
	std::vector<GameSessionResult> checkDisconnectTimeouts(
		std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());

	/// Checks all rooms with active chess clocks and forfeits any seat whose clock has reached zero.
	std::vector<GameSessionResult> checkClockTimeouts(
		std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());

	size_t roomCount() const;

private:
	size_t countActiveRoomsForUser(const std::string& userKey) const;
	bool isUserInRoom(const LobbyRoom& room, const std::string& userKey) const;
	int findUserSeat(const LobbyRoom& room, const std::string& userKey) const;
	bool hasAnyHumanParticipant(const LobbyRoom& room) const;
	bool hasHistoryForSeat(const LobbyRoom& room, int seat) const;
	void indexUserInRoom(const std::string& userKey, uint32_t roomId);
	void unindexUserFromRoom(const std::string& userKey, uint32_t roomId);
	void unindexRoom(const LobbyRoom& room);
	void clearDisconnectTimers(LobbyRoom& room);
	void syncClockState(LobbyRoom& room, std::chrono::steady_clock::time_point now);
	void stopClock(LobbyRoom& room);
	std::optional<Games::ClockUpdateMsg> buildClockUpdate(
		const LobbyRoom& room,
		std::chrono::steady_clock::time_point now) const;
	void startGameInRoom(LobbyRoom& room, std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());
	void startRematchInRoom(LobbyRoom& room, GameSessionResult& res, std::chrono::steady_clock::time_point now);
	std::vector<std::string> collectHumanParticipants(const LobbyRoom& room) const;
	std::vector<TargetedGameView> buildAllParticipantViews(const LobbyRoom& room) const;
	Games::GameViewMsg buildViewFor(const LobbyRoom& room, GameCore::Perspective perspective) const;
	static Games::GameOverMsg buildGameOver(uint32_t roomId, const GameCore::GameResult& result);
	static CompletedMatch buildCompletedMatch(const LobbyRoom& room, const GameCore::GameResult& result);

	size_t m_maxRoomsPerUser = kDefaultMaxRoomsPerUser;
	std::chrono::seconds m_disconnectForfeitTimeout = kDefaultDisconnectForfeitTimeout;
	uint32_t m_nextRoomId = 1;
	std::map<uint32_t, LobbyRoom> m_rooms;
	std::unordered_map<std::string, std::unordered_set<uint32_t>> m_userRooms; // normalized userKey -> roomIds
	std::unordered_set<uint32_t> m_roomsWithDisconnectTimers;
	std::unordered_set<uint32_t> m_roomsWithActiveClocks;
};
