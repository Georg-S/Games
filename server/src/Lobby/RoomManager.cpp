#include "Lobby/RoomManager.hpp"

#include "CommonUtility.hpp"
#include "GameCore/GameCatalog.hpp"

Games::RoomSummary LobbyRoom::toSummary() const
{
	Games::RoomSummary summary;
	summary.roomId = roomId;
	summary.gameType = gameType;
	summary.mode = mode;
	summary.hostUsername = hostUsername;
	summary.seats = seats;
	summary.maxSeats = maxSeats;
	summary.spectatorCount = static_cast<uint16_t>(spectators.size());
	summary.status = status;
	summary.opponentKind = opponentKind;
	summary.timeControl = timeControl;

	return summary;
}

RoomManager::RoomManager(size_t maxRoomsPerUser)
	: m_maxRoomsPerUser(maxRoomsPerUser)
{
}

Games::CatalogMsg RoomManager::buildCatalogMessage()
{
	Games::CatalogMsg msg;
	const auto& modes = GameCore::GameCatalog::instance().modes();
	msg.entries.reserve(modes.size());

	for (const auto& info : modes)
	{
		Games::CatalogEntry entry;
		entry.gameType = static_cast<uint16_t>(info.id.type);
		entry.mode = info.id.mode;
		entry.gameName = info.gameName;
		entry.modeName = info.modeName;
		entry.description = info.description;
		entry.seatCount = static_cast<uint8_t>(info.seatCount);
		entry.supportsAi = info.supportsAi;
		entry.supportsClock = info.supportsClock;
		entry.seatLabels = info.seatLabels;
		msg.entries.push_back(std::move(entry));
	}

	return msg;
}

Games::RoomListMsg RoomManager::buildRoomListMessage() const
{
	Games::RoomListMsg msg;
	msg.rooms.reserve(m_rooms.size());
	for (const auto& [id, room] : m_rooms)
		msg.rooms.push_back(room.toSummary());

	return msg;
}

RoomActionResult RoomManager::createRoom(const std::string& hostUsername, const Games::CreateRoomMsg& req)
{
	const GameCore::GameModeId modeId{ static_cast<GameCore::GameType>(req.gameType), req.mode };
	const GameCore::GameModeInfo* modeInfo = GameCore::GameCatalog::instance().findMode(modeId);
	if (!modeInfo)
		return { false, "Unknown game or mode.", std::nullopt, std::nullopt, std::nullopt };

	if (req.opponentKind == Games::OpponentKind::Ai && !modeInfo->supportsAi)
		return { false, "AI opponent is not supported for this game mode.", std::nullopt, std::nullopt, std::nullopt };

	const std::string userKey = Games::toLower(hostUsername);
	if (countActiveRoomsForUser(userKey) >= m_maxRoomsPerUser)
	{
		return {
			false,
			"You can only participate in up to " + std::to_string(m_maxRoomsPerUser) + " active rooms at once.",
			std::nullopt,
			std::nullopt,
			std::nullopt
		};
	}

	int hostSeat = 0;
	if (req.preferredSeat >= 0 && req.preferredSeat < modeInfo->seatCount)
		hostSeat = req.preferredSeat;

	LobbyRoom room;
	room.roomId = m_nextRoomId++;
	room.gameType = req.gameType;
	room.mode = req.mode;
	room.hostUsername = hostUsername;
	room.maxSeats = static_cast<uint8_t>(modeInfo->seatCount);
	room.seats.assign(modeInfo->seatCount, std::string{});
	room.seats[hostSeat] = hostUsername;
	room.opponentKind = req.opponentKind;
	room.aiDifficulty = req.aiDifficulty;
	room.timeControl = modeInfo->supportsClock ? req.timeControl : Games::TimeControl{};

	if (req.opponentKind == Games::OpponentKind::Ai)
	{
		for (int i = 0; i < modeInfo->seatCount; ++i)
		{
			if (i != hostSeat)
				room.seats[i] = kAiSeatLabel;
		}
		room.status = Games::RoomStatus::Playing;
	}
	else
	{
		room.status = Games::RoomStatus::Waiting;
	}

	const Games::RoomSummary summary = room.toSummary();
	m_rooms.emplace(room.roomId, std::move(room));

	RoomActionResult res;
	res.success = true;
	res.roomInfo = Games::RoomInfoMsg{ summary, static_cast<int8_t>(hostSeat), false };
	res.updatedSummary = summary;

	return res;
}

RoomActionResult RoomManager::joinRoom(uint32_t roomId, const std::string& username)
{
	const auto it = m_rooms.find(roomId);
	if (it == m_rooms.end())
		return { false, "Room not found.", std::nullopt, std::nullopt, std::nullopt };

	LobbyRoom& room = it->second;
	if (room.status != Games::RoomStatus::Waiting)
		return { false, "Room is not open for joining.", std::nullopt, std::nullopt, std::nullopt };

	const std::string userKey = Games::toLower(username);
	if (isUserInRoom(room, userKey))
		return { false, "You are already in this room.", std::nullopt, std::nullopt, std::nullopt };

	if (countActiveRoomsForUser(userKey) >= m_maxRoomsPerUser)
	{
		return {
			false,
			"You can only participate in up to " + std::to_string(m_maxRoomsPerUser) + " active rooms at once.",
			std::nullopt,
			std::nullopt,
			std::nullopt
		};
	}

	int openSeat = -1;
	for (int i = 0; i < static_cast<int>(room.seats.size()); ++i)
	{
		if (room.seats[i].empty())
		{
			openSeat = i;
			break;
		}
	}
	if (openSeat < 0)
		return { false, "Room is already full.", std::nullopt, std::nullopt, std::nullopt };

	room.seats[openSeat] = username;

	bool allFilled = true;
	for (const auto& seat : room.seats)
	{
		if (seat.empty())
		{
			allFilled = false;
			break;
		}
	}
	if (allFilled)
		room.status = Games::RoomStatus::Playing;

	const Games::RoomSummary summary = room.toSummary();
	RoomActionResult res;
	res.success = true;
	res.roomInfo = Games::RoomInfoMsg{ summary, static_cast<int8_t>(openSeat), false };
	res.updatedSummary = summary;

	return res;
}

RoomActionResult RoomManager::spectateRoom(uint32_t roomId, const std::string& username)
{
	const auto it = m_rooms.find(roomId);
	if (it == m_rooms.end())
		return { false, "Room not found.", std::nullopt, std::nullopt, std::nullopt };

	LobbyRoom& room = it->second;
	const std::string userKey = Games::toLower(username);
	if (isUserInRoom(room, userKey))
		return { false, "You are already in this room.", std::nullopt, std::nullopt, std::nullopt };

	room.spectators.insert(userKey);

	const Games::RoomSummary summary = room.toSummary();
	RoomActionResult res;
	res.success = true;
	res.roomInfo = Games::RoomInfoMsg{ summary, -1, true };
	res.updatedSummary = summary;

	return res;
}

RoomActionResult RoomManager::leaveRoom(uint32_t roomId, const std::string& username)
{
	const auto it = m_rooms.find(roomId);
	if (it == m_rooms.end())
		return { false, "Room not found.", std::nullopt, std::nullopt, std::nullopt };

	LobbyRoom& room = it->second;
	const std::string userKey = Games::toLower(username);

	// Spectator leaving
	if (room.spectators.erase(userKey) > 0)
	{
		RoomActionResult res;
		res.success = true;
		res.updatedSummary = room.toSummary();

		return res;
	}

	const int seat = findUserSeat(room, userKey);
	if (seat < 0)
		return { false, "You are not in this room.", std::nullopt, std::nullopt, std::nullopt };

	const bool hostLeavingBeforeStart =
		room.status == Games::RoomStatus::Waiting
		&& Games::toLower(room.hostUsername) == userKey;

	room.seats[seat].clear();

	if (hostLeavingBeforeStart || !hasAnyHumanParticipant(room))
	{
		m_rooms.erase(it);
		RoomActionResult res;
		res.success = true;
		res.removedRoomId = roomId;

		return res;
	}

	RoomActionResult res;
	res.success = true;
	res.updatedSummary = room.toSummary();

	return res;
}

RoomManager::DisconnectCleanup RoomManager::handleUserDisconnected(const std::string& username)
{
	DisconnectCleanup cleanup;
	const std::string userKey = Games::toLower(username);

	for (auto it = m_rooms.begin(); it != m_rooms.end(); )
	{
		LobbyRoom& room = it->second;
		bool changed = false;

		if (room.spectators.erase(userKey) > 0)
			changed = true;

		const int seat = findUserSeat(room, userKey);
		if (seat >= 0 && room.status == Games::RoomStatus::Waiting)
		{
			const bool isHost = (Games::toLower(room.hostUsername) == userKey);
			room.seats[seat].clear();
			if (isHost || !hasAnyHumanParticipant(room))
			{
				cleanup.removedRoomIds.push_back(room.roomId);
				it = m_rooms.erase(it);
				continue;
			}
			changed = true;
		}

		if (changed)
			cleanup.updatedRooms.push_back(room.toSummary());

		++it;
	}

	return cleanup;
}

size_t RoomManager::countActiveRoomsForUser(const std::string& userKey) const
{
	size_t count = 0;
	for (const auto& [id, room] : m_rooms)
	{
		if (room.status != Games::RoomStatus::Finished && findUserSeat(room, userKey) >= 0)
			++count;
	}

	return count;
}

bool RoomManager::isUserInRoom(const LobbyRoom& room, const std::string& userKey) const
{
	if (findUserSeat(room, userKey) >= 0)
		return true;

	return room.spectators.find(userKey) != room.spectators.end();
}

int RoomManager::findUserSeat(const LobbyRoom& room, const std::string& userKey) const
{
	for (int i = 0; i < static_cast<int>(room.seats.size()); ++i)
	{
		if (!room.seats[i].empty()
			&& room.seats[i] != kAiSeatLabel
			&& Games::toLower(room.seats[i]) == userKey)
		{
			return i;
		}
	}

	return -1;
}

bool RoomManager::hasAnyHumanParticipant(const LobbyRoom& room) const
{
	for (const auto& seat : room.seats)
	{
		if (!seat.empty() && seat != kAiSeatLabel)
			return true;
	}

	return false;
}
