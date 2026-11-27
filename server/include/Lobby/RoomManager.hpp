#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "Protocol.hpp"

/// Outcome of a room creation, join, spectate, or leave request.
struct RoomActionResult
{
	bool success = false;
	std::string errorMessage;
	std::optional<Games::RoomInfoMsg> roomInfo;
	std::optional<Games::RoomSummary> updatedSummary;
	std::optional<uint32_t> removedRoomId;
};

/// Server-side room state tracked by the lobby (game engine instance is attached in Step 6).
struct LobbyRoom
{
	uint32_t roomId = 0;
	uint16_t gameType = 0;
	uint16_t mode = 0;
	std::string hostUsername;
	std::vector<std::string> seats; // empty = open, "AI" = server bot, else canonical username
	uint8_t maxSeats = 2;
	std::set<std::string> spectators; // normalized lowercase usernames
	Games::RoomStatus status = Games::RoomStatus::Waiting;
	Games::OpponentKind opponentKind = Games::OpponentKind::Human;
	uint8_t aiDifficulty = 0;
	Games::TimeControl timeControl;

	Games::RoomSummary toSummary() const;
};

/// Manages active lobby rooms, membership, validation against GameCatalog, and per-user room limits.
class RoomManager
{
public:
	static constexpr size_t kDefaultMaxRoomsPerUser = 3;
	static constexpr const char* kAiSeatLabel = "AI";

	explicit RoomManager(size_t maxRoomsPerUser = kDefaultMaxRoomsPerUser);

	static Games::CatalogMsg buildCatalogMessage();
	Games::RoomListMsg buildRoomListMessage() const;

	RoomActionResult createRoom(const std::string& hostUsername, const Games::CreateRoomMsg& req);
	RoomActionResult joinRoom(uint32_t roomId, const std::string& username);
	RoomActionResult spectateRoom(uint32_t roomId, const std::string& username);
	RoomActionResult leaveRoom(uint32_t roomId, const std::string& username);

	/// Cleans up waiting rooms hosted by `username` and removes them from spectator lists on disconnect.
	/// Returns summaries of updated rooms and IDs of removed rooms for lobby broadcast.
	struct DisconnectCleanup
	{
		std::vector<Games::RoomSummary> updatedRooms;
		std::vector<uint32_t> removedRoomIds;
	};
	DisconnectCleanup handleUserDisconnected(const std::string& username);

	size_t roomCount() const { return m_rooms.size(); }

private:
	size_t countActiveRoomsForUser(const std::string& userKey) const;
	bool isUserInRoom(const LobbyRoom& room, const std::string& userKey) const;
	int findUserSeat(const LobbyRoom& room, const std::string& userKey) const;
	bool hasAnyHumanParticipant(const LobbyRoom& room) const;

	size_t m_maxRoomsPerUser = kDefaultMaxRoomsPerUser;
	uint32_t m_nextRoomId = 1;
	std::map<uint32_t, LobbyRoom> m_rooms;
};
