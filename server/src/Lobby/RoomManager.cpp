#include "Lobby/RoomManager.hpp"

#include <algorithm>

#include "CommonUtility.hpp"
#include "GameCore/BinaryIO.hpp"
#include "GameCore/GameCatalog.hpp"

bool LobbyRoom::hasClock() const
{
	return timeControl.initialSeconds > 0;
}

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

RoomManager::RoomManager(size_t maxRoomsPerUser, std::chrono::seconds disconnectForfeitTimeout)
	: m_maxRoomsPerUser(maxRoomsPerUser)
	, m_disconnectForfeitTimeout(disconnectForfeitTimeout)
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
		entry.aiDifficultyLabels = info.aiDifficultyLabels;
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
		return { false, "Unknown game or mode." };

	if (req.opponentKind == Games::OpponentKind::Ai && !modeInfo->supportsAi)
		return { false, "AI opponent is not supported for this game mode." };

	const std::string userKey = Games::toLower(hostUsername);
	if (countActiveRoomsForUser(userKey) >= m_maxRoomsPerUser)
	{
		return {
			false,
			"You can only participate in up to " + std::to_string(m_maxRoomsPerUser) + " active rooms at once."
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
		startGameInRoom(room);
	}
	else
	{
		room.status = Games::RoomStatus::Waiting;
	}

	const uint32_t roomId = room.roomId;
	const Games::RoomSummary summary = room.toSummary();
	auto [it, inserted] = m_rooms.emplace(roomId, std::move(room));
	indexUserInRoom(userKey, roomId);

	RoomActionResult res;
	res.success = true;
	res.roomInfo = Games::RoomInfoMsg{ summary, static_cast<int8_t>(hostSeat), false };
	res.updatedSummary = summary;
	if (it->second.game)
	{
		res.initialViews = buildAllParticipantViews(it->second);
		res.clockUpdate = buildClockUpdate(it->second, std::chrono::steady_clock::now());
		res.notifyUsers = collectHumanParticipants(it->second);
	}

	return res;
}

RoomActionResult RoomManager::joinRoom(uint32_t roomId, const std::string& username)
{
	const auto it = m_rooms.find(roomId);
	if (it == m_rooms.end())
		return { false, "Room not found." };

	LobbyRoom& room = it->second;
	if (room.status != Games::RoomStatus::Waiting)
		return { false, "Room is not open for joining." };

	const std::string userKey = Games::toLower(username);
	if (isUserInRoom(room, userKey))
		return { false, "You are already in this room." };

	if (countActiveRoomsForUser(userKey) >= m_maxRoomsPerUser)
	{
		return {
			false,
			"You can only participate in up to " + std::to_string(m_maxRoomsPerUser) + " active rooms at once."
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
		return { false, "Room is already full." };

	room.seats[openSeat] = username;
	indexUserInRoom(userKey, roomId);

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
		startGameInRoom(room);

	const Games::RoomSummary summary = room.toSummary();
	RoomActionResult res;
	res.success = true;
	res.roomInfo = Games::RoomInfoMsg{ summary, static_cast<int8_t>(openSeat), false };
	res.updatedSummary = summary;
	if (room.game)
	{
		res.initialViews = buildAllParticipantViews(room);
		res.clockUpdate = buildClockUpdate(room, std::chrono::steady_clock::now());
		res.notifyUsers = collectHumanParticipants(room);
	}

	return res;
}

RoomActionResult RoomManager::spectateRoom(uint32_t roomId, const std::string& username)
{
	const auto it = m_rooms.find(roomId);
	if (it == m_rooms.end())
		return { false, "Room not found." };

	LobbyRoom& room = it->second;
	const std::string userKey = Games::toLower(username);
	if (isUserInRoom(room, userKey))
		return { false, "You are already in this room." };

	room.spectators.insert(userKey);
	room.spectatorPerspectives[userKey] = GameCore::Perspective::omniscient();
	indexUserInRoom(userKey, roomId);

	const Games::RoomSummary summary = room.toSummary();
	RoomActionResult res;
	res.success = true;
	res.roomInfo = Games::RoomInfoMsg{ summary, -1, true };
	res.updatedSummary = summary;
	if (room.game)
	{
		res.initialViews.push_back(TargetedGameView{
			userKey,
			buildViewFor(room, GameCore::Perspective::omniscient())
		});
		res.clockUpdate = buildClockUpdate(room, std::chrono::steady_clock::now());
		res.notifyUsers = { userKey };
	}

	return res;
}

RoomActionResult RoomManager::leaveRoom(uint32_t roomId, const std::string& username)
{
	const auto it = m_rooms.find(roomId);
	if (it == m_rooms.end())
		return { false, "Room not found." };

	LobbyRoom& room = it->second;
	const std::string userKey = Games::toLower(username);

	if (room.spectators.erase(userKey) > 0)
	{
		room.spectatorPerspectives.erase(userKey);
		unindexUserFromRoom(userKey, roomId);
		RoomActionResult res;
		res.success = true;
		res.updatedSummary = room.toSummary();

		return res;
	}

	const int seat = findUserSeat(room, userKey);
	if (seat < 0)
		return { false, "You are not in this room." };

	RoomActionResult res;
	res.success = true;

	// If leaving a game in progress, forfeit so the opponent wins cleanly
	if (room.status == Games::RoomStatus::Playing && room.game && !room.game->result().has_value())
	{
		room.game->forfeit(seat, GameCore::EndReason::Resign);
		room.status = Games::RoomStatus::Finished;
		room.pendingRequest.reset();
		clearDisconnectTimers(room);
		stopClock(room);
		++room.stateGeneration;
		room.botJobInFlight = false;
		res.gameOver = buildGameOver(roomId, *room.game->result());
		res.completedMatch = buildCompletedMatch(room, *room.game->result());
		res.clockUpdate = buildClockUpdate(room, std::chrono::steady_clock::now());
		res.notifyUsers = collectHumanParticipants(room);
		res.initialViews = buildAllParticipantViews(room);
	}

	const bool hostLeavingBeforeStart =
		room.status == Games::RoomStatus::Waiting
		&& Games::toLower(room.hostUsername) == userKey;

	room.seats[seat].clear();
	unindexUserFromRoom(userKey, roomId);
	if (room.status == Games::RoomStatus::Finished && room.pendingRequest.has_value())
		room.pendingRequest.reset();

	if (hostLeavingBeforeStart || !hasAnyHumanParticipant(room))
	{
		unindexRoom(room);
		m_rooms.erase(it);
		res.removedRoomId = roomId;

		return res;
	}

	res.updatedSummary = room.toSummary();

	return res;
}

GameSessionResult RoomManager::submitAction(
	uint32_t roomId,
	const std::string& username,
	const std::vector<uint8_t>& actionData,
	std::chrono::steady_clock::time_point now)
{
	const auto it = m_rooms.find(roomId);
	if (it == m_rooms.end())
		return { false, "Room not found." };

	LobbyRoom& room = it->second;
	if (room.status != Games::RoomStatus::Playing || !room.game)
		return { false, "Game is not currently active." };

	const int seat = findUserSeat(room, Games::toLower(username));
	if (seat < 0)
		return { false, "Only seated players can perform actions." };

	// Mode-specific meta-actions (e.g. Blindfold board peek requests) do not affect clocks or takeback history
	if (room.game->isMetaAction(actionData))
	{
		GameCore::BinaryReader reader(actionData);
		if (!room.game->applyAction(seat, reader))
			return { false, "Action not allowed right now." };

		GameSessionResult res;
		res.success = true;
		res.participants = collectHumanParticipants(room);
		res.views = buildAllParticipantViews(room);

		return res;
	}

	const int prevActiveSeat = room.game->currentSeat();
	uint64_t elapsedMs = 0;
	if (room.hasClock() && room.clockRunning && prevActiveSeat >= 0
		&& prevActiveSeat < static_cast<int>(room.clockRemainingMs.size()))
	{
		if (now > room.lastClockTimestamp)
		{
			elapsedMs = static_cast<uint64_t>(
				std::chrono::duration_cast<std::chrono::milliseconds>(now - room.lastClockTimestamp).count());
		}

		// If the active seat's clock already expired before this move arrived, forfeit on timeout
		if (prevActiveSeat == seat && elapsedMs >= room.clockRemainingMs[prevActiveSeat])
		{
			room.clockRemainingMs[prevActiveSeat] = 0;
			room.game->forfeit(prevActiveSeat, GameCore::EndReason::Timeout);
			room.status = Games::RoomStatus::Finished;
			clearDisconnectTimers(room);
			stopClock(room);
			++room.stateGeneration;
			room.botJobInFlight = false;

			GameSessionResult res;
			res.success = true;
			res.participants = collectHumanParticipants(room);
			if (const auto gameResult = room.game->result(); gameResult.has_value())
			{
				res.gameOver = buildGameOver(roomId, *gameResult);
				res.completedMatch = buildCompletedMatch(room, *gameResult);
			}
			res.clockUpdate = buildClockUpdate(room, now);
			res.updatedSummary = room.toSummary();
			res.views = buildAllParticipantViews(room);

			return res;
		}
	}

	const std::vector<uint32_t> clocksBefore = room.clockRemainingMs;
	auto snapshotBefore = room.game->clone();
	GameCore::BinaryReader reader(actionData);
	if (!room.game->applyAction(seat, reader))
		return { false, "Illegal action." };

	// Deduct elapsed time and apply Fischer increment if the acting seat had an active clock
	if (room.hasClock() && room.clockRunning && prevActiveSeat == seat
		&& seat < static_cast<int>(room.clockRemainingMs.size()))
	{
		const uint32_t rem = room.clockRemainingMs[seat];
		room.clockRemainingMs[seat] = (elapsedMs >= rem) ? 0u : static_cast<uint32_t>(rem - elapsedMs);
		if (!room.game->result().has_value())
			room.clockRemainingMs[seat] += room.timeControl.incrementSeconds * 1000u;
	}

	room.history.push_back(GameHistoryEntry{ std::move(snapshotBefore), seat, clocksBefore });
	++room.stateGeneration;
	room.botJobInFlight = false;

	GameSessionResult res;
	res.success = true;
	res.participants = collectHumanParticipants(room);

	// Any pending draw/takeback request expires once a move is played
	if (room.pendingRequest.has_value())
	{
		res.requestState = Games::RequestStateMsg{
			roomId,
			room.pendingRequest->kind,
			Games::RequestStatus::Expired,
			room.pendingRequest->requesterUsername
		};
		room.pendingRequest.reset();
	}

	if (const auto gameResult = room.game->result(); gameResult.has_value())
	{
		room.status = Games::RoomStatus::Finished;
		clearDisconnectTimers(room);
		stopClock(room);
		res.gameOver = buildGameOver(roomId, *gameResult);
		res.completedMatch = buildCompletedMatch(room, *gameResult);
		res.updatedSummary = room.toSummary();
	}
	else
	{
		syncClockState(room, now);
	}

	res.clockUpdate = buildClockUpdate(room, now);
	res.views = buildAllParticipantViews(room);

	return res;
}

GameSessionResult RoomManager::resign(uint32_t roomId, const std::string& username)
{
	const auto it = m_rooms.find(roomId);
	if (it == m_rooms.end())
		return { false, "Room not found." };

	LobbyRoom& room = it->second;
	if (room.status != Games::RoomStatus::Playing || !room.game)
		return { false, "Game is not currently active." };

	const int seat = findUserSeat(room, Games::toLower(username));
	if (seat < 0)
		return { false, "Only seated players can resign." };

	room.game->forfeit(seat, GameCore::EndReason::Resign);
	room.status = Games::RoomStatus::Finished;
	clearDisconnectTimers(room);
	stopClock(room);
	++room.stateGeneration;
	room.botJobInFlight = false;

	GameSessionResult res;
	res.success = true;
	res.participants = collectHumanParticipants(room);

	if (room.pendingRequest.has_value())
	{
		res.requestState = Games::RequestStateMsg{
			roomId,
			room.pendingRequest->kind,
			Games::RequestStatus::Expired,
			room.pendingRequest->requesterUsername
		};
		room.pendingRequest.reset();
	}

	if (const auto gameResult = room.game->result(); gameResult.has_value())
	{
		res.gameOver = buildGameOver(roomId, *gameResult);
		res.completedMatch = buildCompletedMatch(room, *gameResult);
	}

	res.clockUpdate = buildClockUpdate(room, std::chrono::steady_clock::now());
	res.updatedSummary = room.toSummary();
	res.views = buildAllParticipantViews(room);

	return res;
}

GameSessionResult RoomManager::offerDraw(uint32_t roomId, const std::string& username)
{
	const auto it = m_rooms.find(roomId);
	if (it == m_rooms.end())
		return { false, "Room not found." };

	LobbyRoom& room = it->second;
	if (room.status != Games::RoomStatus::Playing || !room.game)
		return { false, "Game is not currently active." };

	const int seat = findUserSeat(room, Games::toLower(username));
	if (seat < 0)
		return { false, "Only seated players can offer a draw." };

	if (room.pendingRequest.has_value())
		return { false, "There is already a pending request in this room." };

	// Against AI: draw offers are declined immediately
	if (room.opponentKind == Games::OpponentKind::Ai)
	{
		GameSessionResult res;
		res.success = true;
		res.participants = collectHumanParticipants(room);
		res.requestState = Games::RequestStateMsg{
			roomId,
			Games::RequestKind::Draw,
			Games::RequestStatus::Declined,
			username
		};

		return res;
	}

	room.pendingRequest = PendingRoomRequest{ Games::RequestKind::Draw, seat, username };

	GameSessionResult res;
	res.success = true;
	res.participants = collectHumanParticipants(room);
	res.requestState = Games::RequestStateMsg{
		roomId,
		Games::RequestKind::Draw,
		Games::RequestStatus::Pending,
		username
	};

	return res;
}

GameSessionResult RoomManager::requestTakeback(
	uint32_t roomId,
	const std::string& username,
	std::chrono::steady_clock::time_point now)
{
	const auto it = m_rooms.find(roomId);
	if (it == m_rooms.end())
		return { false, "Room not found." };

	LobbyRoom& room = it->second;
	if (room.status != Games::RoomStatus::Playing || !room.game)
		return { false, "Game is not currently active." };

	const int seat = findUserSeat(room, Games::toLower(username));
	if (seat < 0)
		return { false, "Only seated players can request a takeback." };

	if (room.pendingRequest.has_value())
		return { false, "There is already a pending request in this room." };

	if (!hasHistoryForSeat(room, seat))
		return { false, "No move available to take back." };

	// Against AI: takebacks are always granted immediately (and invalidate any in-flight AI job)
	if (room.opponentKind == Games::OpponentKind::Ai)
	{
		while (!room.history.empty())
		{
			auto entry = std::move(room.history.back());
			room.history.pop_back();
			if (entry.actingSeat == seat)
			{
				room.game = std::move(entry.snapshot);
				if (room.hasClock() && !entry.clockRemainingMs.empty())
					room.clockRemainingMs = std::move(entry.clockRemainingMs);
				break;
			}
		}
		++room.stateGeneration;
		room.botJobInFlight = false;
		syncClockState(room, now);

		GameSessionResult res;
		res.success = true;
		res.participants = collectHumanParticipants(room);
		res.requestState = Games::RequestStateMsg{
			roomId,
			Games::RequestKind::Takeback,
			Games::RequestStatus::Accepted,
			username
		};
		res.clockUpdate = buildClockUpdate(room, now);
		res.views = buildAllParticipantViews(room);

		return res;
	}

	room.pendingRequest = PendingRoomRequest{ Games::RequestKind::Takeback, seat, username };

	GameSessionResult res;
	res.success = true;
	res.participants = collectHumanParticipants(room);
	res.requestState = Games::RequestStateMsg{
		roomId,
		Games::RequestKind::Takeback,
		Games::RequestStatus::Pending,
		username
	};

	return res;
}

GameSessionResult RoomManager::offerRematch(
	uint32_t roomId,
	const std::string& username,
	std::chrono::steady_clock::time_point now)
{
	const auto it = m_rooms.find(roomId);
	if (it == m_rooms.end())
		return { false, "Room not found." };

	LobbyRoom& room = it->second;
	if (room.status != Games::RoomStatus::Finished)
		return { false, "Rematch can only be offered after a game has finished." };

	const int seat = findUserSeat(room, Games::toLower(username));
	if (seat < 0)
		return { false, "Only seated players can offer a rematch." };

	for (const auto& s : room.seats)
	{
		if (s.empty())
			return { false, "Cannot start a rematch because an opponent has left the room." };
	}

	if (room.pendingRequest.has_value())
		return { false, "There is already a pending request in this room." };

	GameSessionResult res;
	res.success = true;
	res.participants = collectHumanParticipants(room);

	// Against AI: rematch starts immediately with seats swapped
	if (room.opponentKind == Games::OpponentKind::Ai)
	{
		res.requestState = Games::RequestStateMsg{
			roomId,
			Games::RequestKind::Rematch,
			Games::RequestStatus::Accepted,
			username
		};
		startRematchInRoom(room, res, now);

		return res;
	}

	room.pendingRequest = PendingRoomRequest{ Games::RequestKind::Rematch, seat, username };
	res.requestState = Games::RequestStateMsg{
		roomId,
		Games::RequestKind::Rematch,
		Games::RequestStatus::Pending,
		username
	};

	return res;
}

GameSessionResult RoomManager::respondToRequest(
	uint32_t roomId,
	const std::string& username,
	Games::RequestKind kind,
	bool accept,
	std::chrono::steady_clock::time_point now)
{
	const auto it = m_rooms.find(roomId);
	if (it == m_rooms.end())
		return { false, "Room not found." };

	LobbyRoom& room = it->second;
	const bool expectedStatus = (kind == Games::RequestKind::Rematch)
		? (room.status == Games::RoomStatus::Finished)
		: (room.status == Games::RoomStatus::Playing && room.game != nullptr);
	if (!expectedStatus)
		return { false, "Game is not in a valid state for this request." };

	const int seat = findUserSeat(room, Games::toLower(username));
	if (seat < 0)
		return { false, "Only seated players can respond to requests." };

	if (!room.pendingRequest.has_value() || room.pendingRequest->kind != kind)
		return { false, "No matching pending request." };

	if (room.pendingRequest->requesterSeat == seat)
		return { false, "You cannot respond to your own request." };

	const PendingRoomRequest req = *room.pendingRequest;
	room.pendingRequest.reset();

	GameSessionResult res;
	res.success = true;
	res.participants = collectHumanParticipants(room);

	if (!accept)
	{
		res.requestState = Games::RequestStateMsg{
			roomId,
			req.kind,
			Games::RequestStatus::Declined,
			req.requesterUsername
		};

		return res;
	}

	res.requestState = Games::RequestStateMsg{
		roomId,
		req.kind,
		Games::RequestStatus::Accepted,
		req.requesterUsername
	};

	if (req.kind == Games::RequestKind::Draw)
	{
		room.game->agreeDraw();
		room.status = Games::RoomStatus::Finished;
		clearDisconnectTimers(room);
		stopClock(room);
		if (const auto gameResult = room.game->result(); gameResult.has_value())
		{
			res.gameOver = buildGameOver(roomId, *gameResult);
			res.completedMatch = buildCompletedMatch(room, *gameResult);
		}
		res.clockUpdate = buildClockUpdate(room, now);
		res.updatedSummary = room.toSummary();
		res.views = buildAllParticipantViews(room);
	}
	else if (req.kind == Games::RequestKind::Takeback)
	{
		// Pop snapshots back to the requester's most recent move so it is their turn again
		while (!room.history.empty())
		{
			auto entry = std::move(room.history.back());
			room.history.pop_back();
			if (entry.actingSeat == req.requesterSeat)
			{
				room.game = std::move(entry.snapshot);
				if (room.hasClock() && !entry.clockRemainingMs.empty())
					room.clockRemainingMs = std::move(entry.clockRemainingMs);
				break;
			}
		}
		++room.stateGeneration;
		room.botJobInFlight = false;
		syncClockState(room, now);
		res.clockUpdate = buildClockUpdate(room, now);
		res.views = buildAllParticipantViews(room);
	}
	else if (req.kind == Games::RequestKind::Rematch)
	{
		for (const auto& s : room.seats)
		{
			if (s.empty())
				return { false, "Cannot start a rematch because an opponent has left the room." };
		}
		startRematchInRoom(room, res, now);
	}

	return res;
}

GameSessionResult RoomManager::setSpectatorPerspective(
	uint32_t roomId,
	const std::string& username,
	int8_t seatIndex)
{
	const auto it = m_rooms.find(roomId);
	if (it == m_rooms.end())
		return { false, "Room not found." };

	LobbyRoom& room = it->second;
	const std::string userKey = Games::toLower(username);
	if (room.spectators.find(userKey) == room.spectators.end())
		return { false, "Only spectators can change perspective." };

	if (seatIndex < -1 || seatIndex >= static_cast<int>(room.seats.size()))
		return { false, "Invalid perspective seat." };

	const GameCore::Perspective perspective = (seatIndex < 0)
		? GameCore::Perspective::omniscient()
		: GameCore::Perspective::seat(seatIndex);
	room.spectatorPerspectives[userKey] = perspective;

	GameSessionResult res;
	res.success = true;
	res.participants = { userKey };
	if (room.game)
	{
		res.views.push_back(TargetedGameView{
			userKey,
			buildViewFor(room, perspective)
		});
	}

	return res;
}

std::vector<BotJob> RoomManager::collectDueBotJobs()
{
	std::vector<BotJob> jobs;
	for (auto& [id, room] : m_rooms)
	{
		if (room.status != Games::RoomStatus::Playing
			|| room.opponentKind != Games::OpponentKind::Ai
			|| !room.game
			|| room.game->result().has_value()
			|| room.botJobInFlight)
		{
			continue;
		}

		const int curSeat = room.game->currentSeat();
		if (curSeat < 0 || curSeat >= static_cast<int>(room.seats.size()))
			continue;

		if (room.seats[curSeat] != kAiSeatLabel)
			continue;

		room.botJobInFlight = true;
		jobs.push_back(BotJob{
			room.roomId,
			room.stateGeneration,
			room.game->modeId(),
			room.aiDifficulty,
			curSeat,
			room.game->clone()
		});
	}

	return jobs;
}

GameSessionResult RoomManager::applyBotAction(
	const BotResult& result,
	std::chrono::steady_clock::time_point now)
{
	const auto it = m_rooms.find(result.roomId);
	if (it == m_rooms.end())
		return { false, "Room no longer exists." };

	LobbyRoom& room = it->second;
	if (room.status != Games::RoomStatus::Playing || !room.game)
		return { false, "Room is not playing." };

	// Discard stale AI result (e.g. after a takeback or resign while the AI was thinking)
	if (result.generation != room.stateGeneration)
		return { false, "Stale bot result." };

	room.botJobInFlight = false;

	const std::vector<uint32_t> clocksBefore = room.clockRemainingMs;
	auto snapshotBefore = room.game->clone();
	GameCore::BinaryReader reader(result.actionData);
	if (!room.game->applyAction(result.aiSeat, reader))
		return { false, "AI produced an illegal action." };

	if (room.hasClock() && room.clockRunning && result.aiSeat >= 0
		&& result.aiSeat < static_cast<int>(room.clockRemainingMs.size()))
	{
		const uint64_t elapsedMs = (now > room.lastClockTimestamp)
			? static_cast<uint64_t>(
				std::chrono::duration_cast<std::chrono::milliseconds>(now - room.lastClockTimestamp).count())
			: 0u;
		const uint32_t rem = room.clockRemainingMs[result.aiSeat];
		room.clockRemainingMs[result.aiSeat] = (elapsedMs >= rem) ? 0u : static_cast<uint32_t>(rem - elapsedMs);
		if (!room.game->result().has_value())
			room.clockRemainingMs[result.aiSeat] += room.timeControl.incrementSeconds * 1000u;
	}

	room.history.push_back(GameHistoryEntry{ std::move(snapshotBefore), result.aiSeat, clocksBefore });
	++room.stateGeneration;

	GameSessionResult res;
	res.success = true;
	res.participants = collectHumanParticipants(room);

	if (const auto gameResult = room.game->result(); gameResult.has_value())
	{
		room.status = Games::RoomStatus::Finished;
		clearDisconnectTimers(room);
		stopClock(room);
		res.gameOver = buildGameOver(result.roomId, *gameResult);
		res.completedMatch = buildCompletedMatch(room, *gameResult);
		res.updatedSummary = room.toSummary();
	}
	else
	{
		syncClockState(room, now);
	}

	res.clockUpdate = buildClockUpdate(room, now);
	res.views = buildAllParticipantViews(room);

	return res;
}

RoomManager::DisconnectCleanup RoomManager::handleUserDisconnected(
	const std::string& username,
	std::chrono::steady_clock::time_point now)
{
	DisconnectCleanup cleanup;
	const std::string userKey = Games::toLower(username);

	const auto userIt = m_userRooms.find(userKey);
	if (userIt == m_userRooms.end())
		return cleanup;

	// Copy the user's room IDs since we may remove entries from m_userRooms / m_rooms
	const std::vector<uint32_t> roomIds(userIt->second.begin(), userIt->second.end());
	for (uint32_t roomId : roomIds)
	{
		const auto it = m_rooms.find(roomId);
		if (it == m_rooms.end())
		{
			unindexUserFromRoom(userKey, roomId);
			continue;
		}

		LobbyRoom& room = it->second;
		bool changed = false;

		if (room.spectators.erase(userKey) > 0)
		{
			room.spectatorPerspectives.erase(userKey);
			unindexUserFromRoom(userKey, roomId);
			changed = true;
		}

		const int seat = findUserSeat(room, userKey);
		if (seat >= 0 && room.status == Games::RoomStatus::Waiting)
		{
			const bool isHost = (Games::toLower(room.hostUsername) == userKey);
			room.seats[seat].clear();
			unindexUserFromRoom(userKey, roomId);
			if (isHost || !hasAnyHumanParticipant(room))
			{
				cleanup.removedRoomIds.push_back(room.roomId);
				unindexRoom(room);
				m_rooms.erase(it);
				continue;
			}
			changed = true;
		}
		else if (seat >= 0
			&& room.status == Games::RoomStatus::Playing
			&& room.game
			&& !room.game->result().has_value())
		{
			room.disconnectedDeadlines[seat] = now + m_disconnectForfeitTimeout;
			m_roomsWithDisconnectTimers.insert(room.roomId);
		}

		if (changed)
			cleanup.updatedRooms.push_back(room.toSummary());
	}

	return cleanup;
}

RoomManager::ReconnectSnapshot RoomManager::handleUserReconnected(
	const std::string& username,
	std::chrono::steady_clock::time_point now)
{
	ReconnectSnapshot snapshot;
	const std::string userKey = Games::toLower(username);

	const auto userIt = m_userRooms.find(userKey);
	if (userIt == m_userRooms.end())
		return snapshot;

	for (uint32_t roomId : userIt->second)
	{
		const auto it = m_rooms.find(roomId);
		if (it == m_rooms.end())
			continue;

		LobbyRoom& room = it->second;
		if (room.status != Games::RoomStatus::Playing || !room.game)
			continue;

		const int seat = findUserSeat(room, userKey);
		if (seat < 0)
			continue;

		room.disconnectedDeadlines.erase(seat);
		if (room.disconnectedDeadlines.empty())
			m_roomsWithDisconnectTimers.erase(room.roomId);

		snapshot.rooms.push_back(Games::RoomInfoMsg{
			room.toSummary(),
			static_cast<int8_t>(seat),
			false
		});
		snapshot.views.push_back(buildViewFor(room, GameCore::Perspective::seat(seat)));
		if (auto clk = buildClockUpdate(room, now); clk.has_value())
			snapshot.clocks.push_back(std::move(*clk));
	}

	return snapshot;
}

std::vector<GameSessionResult> RoomManager::checkDisconnectTimeouts(std::chrono::steady_clock::time_point now)
{
	std::vector<GameSessionResult> results;
	if (m_roomsWithDisconnectTimers.empty())
		return results;

	const std::vector<uint32_t> candidateRooms(
		m_roomsWithDisconnectTimers.begin(),
		m_roomsWithDisconnectTimers.end());

	for (uint32_t roomId : candidateRooms)
	{
		const auto it = m_rooms.find(roomId);
		if (it == m_rooms.end())
		{
			m_roomsWithDisconnectTimers.erase(roomId);
			continue;
		}

		LobbyRoom& room = it->second;
		if (room.status != Games::RoomStatus::Playing || !room.game || room.game->result().has_value())
		{
			clearDisconnectTimers(room);
			continue;
		}

		int timedOutSeat = -1;
		for (const auto& [seat, deadline] : room.disconnectedDeadlines)
		{
			if (now >= deadline)
			{
				timedOutSeat = seat;
				break;
			}
		}

		if (timedOutSeat < 0)
			continue;

		room.game->forfeit(timedOutSeat, GameCore::EndReason::Disconnect);
		room.status = Games::RoomStatus::Finished;
		clearDisconnectTimers(room);
		stopClock(room);
		++room.stateGeneration;
		room.botJobInFlight = false;

		GameSessionResult res;
		res.success = true;
		res.participants = collectHumanParticipants(room);

		if (room.pendingRequest.has_value())
		{
			res.requestState = Games::RequestStateMsg{
				room.roomId,
				room.pendingRequest->kind,
				Games::RequestStatus::Expired,
				room.pendingRequest->requesterUsername
			};
			room.pendingRequest.reset();
		}

		if (const auto gameResult = room.game->result(); gameResult.has_value())
		{
			res.gameOver = buildGameOver(room.roomId, *gameResult);
			res.completedMatch = buildCompletedMatch(room, *gameResult);
		}

		res.clockUpdate = buildClockUpdate(room, now);
		res.updatedSummary = room.toSummary();
		res.views = buildAllParticipantViews(room);
		results.push_back(std::move(res));
	}

	return results;
}

std::vector<GameSessionResult> RoomManager::checkClockTimeouts(std::chrono::steady_clock::time_point now)
{
	std::vector<GameSessionResult> results;
	if (m_roomsWithActiveClocks.empty())
		return results;

	const std::vector<uint32_t> candidateRooms(
		m_roomsWithActiveClocks.begin(),
		m_roomsWithActiveClocks.end());

	for (uint32_t roomId : candidateRooms)
	{
		const auto it = m_rooms.find(roomId);
		if (it == m_rooms.end())
		{
			m_roomsWithActiveClocks.erase(roomId);
			continue;
		}

		LobbyRoom& room = it->second;
		if (!room.hasClock() || !room.clockRunning || room.status != Games::RoomStatus::Playing
			|| !room.game || room.game->result().has_value())
		{
			stopClock(room);
			continue;
		}

		const int activeSeat = room.game->currentSeat();
		if (activeSeat < 0 || activeSeat >= static_cast<int>(room.clockRemainingMs.size()))
		{
			stopClock(room);
			continue;
		}

		if (now <= room.lastClockTimestamp)
			continue;

		const uint64_t elapsedMs = static_cast<uint64_t>(
			std::chrono::duration_cast<std::chrono::milliseconds>(now - room.lastClockTimestamp).count());
		if (elapsedMs < room.clockRemainingMs[activeSeat])
			continue;

		room.clockRemainingMs[activeSeat] = 0;
		room.game->forfeit(activeSeat, GameCore::EndReason::Timeout);
		room.status = Games::RoomStatus::Finished;
		clearDisconnectTimers(room);
		stopClock(room);
		++room.stateGeneration;
		room.botJobInFlight = false;

		GameSessionResult res;
		res.success = true;
		res.participants = collectHumanParticipants(room);

		if (room.pendingRequest.has_value())
		{
			res.requestState = Games::RequestStateMsg{
				room.roomId,
				room.pendingRequest->kind,
				Games::RequestStatus::Expired,
				room.pendingRequest->requesterUsername
			};
			room.pendingRequest.reset();
		}

		if (const auto gameResult = room.game->result(); gameResult.has_value())
		{
			res.gameOver = buildGameOver(room.roomId, *gameResult);
			res.completedMatch = buildCompletedMatch(room, *gameResult);
		}

		res.clockUpdate = buildClockUpdate(room, now);
		res.updatedSummary = room.toSummary();
		res.views = buildAllParticipantViews(room);
		results.push_back(std::move(res));
	}

	return results;
}

size_t RoomManager::roomCount() const
{
	return m_rooms.size();
}

size_t RoomManager::countActiveRoomsForUser(const std::string& userKey) const
{
	const auto userIt = m_userRooms.find(userKey);
	if (userIt == m_userRooms.end())
		return 0;

	size_t count = 0;
	for (uint32_t roomId : userIt->second)
	{
		const auto it = m_rooms.find(roomId);
		if (it != m_rooms.end()
			&& it->second.status != Games::RoomStatus::Finished
			&& findUserSeat(it->second, userKey) >= 0)
		{
			++count;
		}
	}

	return count;
}

void RoomManager::indexUserInRoom(const std::string& userKey, uint32_t roomId)
{
	m_userRooms[userKey].insert(roomId);
}

void RoomManager::unindexUserFromRoom(const std::string& userKey, uint32_t roomId)
{
	const auto it = m_userRooms.find(userKey);
	if (it == m_userRooms.end())
		return;

	it->second.erase(roomId);
	if (it->second.empty())
		m_userRooms.erase(it);
}

void RoomManager::unindexRoom(const LobbyRoom& room)
{
	m_roomsWithDisconnectTimers.erase(room.roomId);
	m_roomsWithActiveClocks.erase(room.roomId);
	for (const auto& seat : room.seats)
	{
		if (!seat.empty() && seat != kAiSeatLabel)
			unindexUserFromRoom(Games::toLower(seat), room.roomId);
	}
	for (const auto& specKey : room.spectators)
		unindexUserFromRoom(specKey, room.roomId);
}

void RoomManager::clearDisconnectTimers(LobbyRoom& room)
{
	room.disconnectedDeadlines.clear();
	m_roomsWithDisconnectTimers.erase(room.roomId);
}

void RoomManager::syncClockState(LobbyRoom& room, std::chrono::steady_clock::time_point now)
{
	if (!room.hasClock() || room.status != Games::RoomStatus::Playing || !room.game || room.game->result().has_value())
	{
		stopClock(room);

		return;
	}

	const int curSeat = room.game->currentSeat();
	if (curSeat >= 0 && curSeat < static_cast<int>(room.clockRemainingMs.size()))
	{
		room.lastClockTimestamp = now;
		room.clockRunning = true;
		m_roomsWithActiveClocks.insert(room.roomId);
	}
	else
	{
		// Paused during simultaneous setup phases (e.g. Trap Chess bomb placement)
		stopClock(room);
	}
}

void RoomManager::stopClock(LobbyRoom& room)
{
	room.clockRunning = false;
	m_roomsWithActiveClocks.erase(room.roomId);
}

std::optional<Games::ClockUpdateMsg> RoomManager::buildClockUpdate(
	const LobbyRoom& room,
	std::chrono::steady_clock::time_point now) const
{
	if (!room.hasClock() || room.clockRemainingMs.empty())
		return std::nullopt;

	Games::ClockUpdateMsg msg;
	msg.roomId = room.roomId;
	msg.remainingMs = room.clockRemainingMs;
	msg.activeSeat = -1;

	if (room.clockRunning && room.status == Games::RoomStatus::Playing && room.game && !room.game->result().has_value())
	{
		const int curSeat = room.game->currentSeat();
		if (curSeat >= 0 && curSeat < static_cast<int>(msg.remainingMs.size()))
		{
			msg.activeSeat = static_cast<int8_t>(curSeat);
			if (now > room.lastClockTimestamp)
			{
				const uint64_t elapsedMs = static_cast<uint64_t>(
					std::chrono::duration_cast<std::chrono::milliseconds>(now - room.lastClockTimestamp).count());
				const uint32_t rem = msg.remainingMs[curSeat];
				msg.remainingMs[curSeat] = (elapsedMs >= rem) ? 0u : static_cast<uint32_t>(rem - elapsedMs);
			}
		}
	}

	return msg;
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

bool RoomManager::hasHistoryForSeat(const LobbyRoom& room, int seat) const
{
	for (const auto& entry : room.history)
	{
		if (entry.actingSeat == seat)
			return true;
	}

	return false;
}

void RoomManager::startGameInRoom(LobbyRoom& room, std::chrono::steady_clock::time_point now)
{
	const GameCore::GameModeId modeId{ static_cast<GameCore::GameType>(room.gameType), room.mode };
	room.game = GameCore::GameCatalog::instance().createGame(modeId);
	room.history.clear();
	room.pendingRequest.reset();
	clearDisconnectTimers(room);
	++room.stateGeneration;
	room.botJobInFlight = false;
	room.status = Games::RoomStatus::Playing;

	if (room.hasClock())
		room.clockRemainingMs.assign(room.seats.size(), room.timeControl.initialSeconds * 1000u);
	else
		room.clockRemainingMs.clear();
	syncClockState(room, now);
}

void RoomManager::startRematchInRoom(
	LobbyRoom& room,
	GameSessionResult& res,
	std::chrono::steady_clock::time_point now)
{
	// Rotate seats so players alternate who goes first (for 2-player games, swaps seats 0 and 1)
	if (room.seats.size() > 1)
		std::rotate(room.seats.begin(), room.seats.begin() + 1, room.seats.end());

	startGameInRoom(room, now);

	const Games::RoomSummary summary = room.toSummary();
	for (int i = 0; i < static_cast<int>(room.seats.size()); ++i)
	{
		if (!room.seats[i].empty() && room.seats[i] != kAiSeatLabel)
		{
			res.roomInfos.push_back(TargetedRoomInfo{
				Games::toLower(room.seats[i]),
				Games::RoomInfoMsg{ summary, static_cast<int8_t>(i), false }
			});
		}
	}
	for (const auto& specKey : room.spectators)
	{
		res.roomInfos.push_back(TargetedRoomInfo{
			specKey,
			Games::RoomInfoMsg{ summary, -1, true }
		});
	}

	res.clockUpdate = buildClockUpdate(room, now);
	res.updatedSummary = summary;
	res.views = buildAllParticipantViews(room);
}

std::vector<std::string> RoomManager::collectHumanParticipants(const LobbyRoom& room) const
{
	std::vector<std::string> users;
	for (const auto& seat : room.seats)
	{
		if (!seat.empty() && seat != kAiSeatLabel)
			users.push_back(Games::toLower(seat));
	}
	for (const auto& specKey : room.spectators)
		users.push_back(specKey);

	return users;
}

std::vector<TargetedGameView> RoomManager::buildAllParticipantViews(const LobbyRoom& room) const
{
	std::vector<TargetedGameView> views;
	if (!room.game)
		return views;

	for (int i = 0; i < static_cast<int>(room.seats.size()); ++i)
	{
		if (!room.seats[i].empty() && room.seats[i] != kAiSeatLabel)
		{
			views.push_back(TargetedGameView{
				Games::toLower(room.seats[i]),
				buildViewFor(room, GameCore::Perspective::seat(i))
			});
		}
	}

	for (const auto& specKey : room.spectators)
	{
		GameCore::Perspective perspective = GameCore::Perspective::omniscient();
		const auto pIt = room.spectatorPerspectives.find(specKey);
		if (pIt != room.spectatorPerspectives.end())
			perspective = pIt->second;

		views.push_back(TargetedGameView{
			specKey,
			buildViewFor(room, perspective)
		});
	}

	return views;
}

Games::GameViewMsg RoomManager::buildViewFor(const LobbyRoom& room, GameCore::Perspective perspective) const
{
	GameCore::BinaryWriter writer;
	room.game->writeView(perspective, writer);

	return Games::GameViewMsg{
		room.roomId,
		room.gameType,
		room.mode,
		writer.takeData()
	};
}

Games::GameOverMsg RoomManager::buildGameOver(uint32_t roomId, const GameCore::GameResult& result)
{
	const int8_t winner = result.winnerSeat.has_value()
		? static_cast<int8_t>(*result.winnerSeat)
		: int8_t{ -1 };

	return Games::GameOverMsg{
		roomId,
		winner,
		static_cast<uint8_t>(result.reason)
	};
}

CompletedMatch RoomManager::buildCompletedMatch(const LobbyRoom& room, const GameCore::GameResult& result)
{
	const int8_t winner = result.winnerSeat.has_value()
		? static_cast<int8_t>(*result.winnerSeat)
		: int8_t{ -1 };

	return CompletedMatch{
		room.gameType,
		room.mode,
		room.opponentKind,
		room.seats,
		winner,
		result.reason
	};
}
