#include "GameServer.hpp"

#include <iostream>
#include <utility>

GameServer::GameServer(
	const ServerConfig& config,
	std::filesystem::path dataDir,
	std::optional<net::TLSServerConfig> tlsConfig)
	: m_tcpServer(config.bindAddress, config.port, Games::kAuthMaxBodySize, std::move(tlsConfig))
	, m_userRepository(dataDir / "users.dat")
	, m_accountService(m_userRepository)
	, m_statsRepository(dataDir / "stats.dat")
	, m_roomManager(
		RoomManager::kDefaultMaxRoomsPerUser,
		std::chrono::seconds(config.disconnectForfeitSeconds))
{
	Games::configureServerMessageLimits(m_tcpServer);
}

GameServer::~GameServer()
{
	stop();
}

void GameServer::start()
{
	if (m_running.exchange(true))
		return;

	m_botWorker.start();
	m_tcpServer.start();
	m_loopThread = std::thread(&GameServer::loop, this);
}

void GameServer::stop()
{
	if (!m_running.exchange(false))
		return;

	if (m_loopThread.joinable())
		m_loopThread.join();

	m_botWorker.stop();
	m_tcpServer.stop();
}

bool GameServer::isRunning() const
{
	return m_running.load();
}

void GameServer::loop()
{
	auto nextTick = std::chrono::steady_clock::now() + kTickInterval;

	while (m_running.load())
	{
		bool processedAny = false;
		while (auto msg = m_tcpServer.getAndRemoveFirstMessage())
		{
			dispatchMessage(*msg);
			processedAny = true;
		}

		const auto now = std::chrono::steady_clock::now();
		if (now >= nextTick)
		{
			tick(now);
			nextTick = now + kTickInterval;
		}

		if (!processedAny)
			std::this_thread::sleep_for(kPollSleep);
	}
}

void GameServer::dispatchMessage(const net::ServerMessage& msg)
{
	const uint32_t rawType = msg.header.messageType;

	if (rawType == net::NEW_CONNECTION)
	{
		std::cout << "Client connected: session " << msg.fromID << "\n";

		return;
	}
	if (rawType == net::CONNECTION_CLOSED)
	{
		handleConnectionClosed(msg.fromID);

		return;
	}
	if (rawType == net::AUTHENTICATION)
	{
		net::DataBuffer body = msg.getBodyAsDataBuffer();
		handleAuthentication(msg.fromID, body);

		return;
	}

	if (!m_tcpServer.isAuthenticated(msg.fromID))
		return;

	switch (static_cast<Games::MsgType>(rawType))
	{
	case Games::MsgType::ChangePassword:
	{
		net::DataBuffer body = msg.getBodyAsDataBuffer();
		handleChangePassword(msg.fromID, body);
		break;
	}
	case Games::MsgType::GetCatalog:
		m_tcpServer.sendMessage(Games::makeProtocolMessage(
			msg.fromID,
			Games::MsgType::Catalog,
			RoomManager::buildCatalogMessage()));
		break;
	case Games::MsgType::ListRooms:
		m_tcpServer.sendMessage(Games::makeProtocolMessage(
			msg.fromID,
			Games::MsgType::RoomList,
			m_roomManager.buildRoomListMessage()));
		break;
	case Games::MsgType::CreateRoom:
	{
		net::DataBuffer body = msg.getBodyAsDataBuffer();
		handleCreateRoom(msg.fromID, body);
		break;
	}
	case Games::MsgType::JoinRoom:
	{
		net::DataBuffer body = msg.getBodyAsDataBuffer();
		handleJoinRoom(msg.fromID, body);
		break;
	}
	case Games::MsgType::Spectate:
	{
		net::DataBuffer body = msg.getBodyAsDataBuffer();
		handleSpectate(msg.fromID, body);
		break;
	}
	case Games::MsgType::LeaveRoom:
	{
		net::DataBuffer body = msg.getBodyAsDataBuffer();
		handleLeaveRoom(msg.fromID, body);
		break;
	}
	case Games::MsgType::SubmitAction:
	{
		net::DataBuffer body = msg.getBodyAsDataBuffer();
		handleSubmitAction(msg.fromID, body);
		break;
	}
	case Games::MsgType::Resign:
	{
		net::DataBuffer body = msg.getBodyAsDataBuffer();
		handleResign(msg.fromID, body);
		break;
	}
	case Games::MsgType::OfferDraw:
	{
		net::DataBuffer body = msg.getBodyAsDataBuffer();
		handleOfferDraw(msg.fromID, body);
		break;
	}
	case Games::MsgType::RequestTakeback:
	{
		net::DataBuffer body = msg.getBodyAsDataBuffer();
		handleRequestTakeback(msg.fromID, body);
		break;
	}
	case Games::MsgType::RespondToRequest:
	{
		net::DataBuffer body = msg.getBodyAsDataBuffer();
		handleRespondToRequest(msg.fromID, body);
		break;
	}
	case Games::MsgType::GetStats:
	{
		net::DataBuffer body = msg.getBodyAsDataBuffer();
		handleGetStats(msg.fromID, body);
		break;
	}
	case Games::MsgType::SetPerspective:
	{
		net::DataBuffer body = msg.getBodyAsDataBuffer();
		handleSetPerspective(msg.fromID, body);
		break;
	}
	case Games::MsgType::OfferRematch:
	{
		net::DataBuffer body = msg.getBodyAsDataBuffer();
		handleOfferRematch(msg.fromID, body);
		break;
	}
	default:
		break;
	}
}

void GameServer::handleConnectionClosed(uint32_t clientId)
{
	m_authCooldownUntil.erase(clientId);

	const auto it = m_sessionToUser.find(clientId);
	if (it != m_sessionToUser.end())
	{
		const std::string username = it->second;
		const std::string userKey = FileUserRepository::normalizeUsernameKey(username);
		const auto userIt = m_userToSession.find(userKey);
		const bool wasActiveSession = (userIt != m_userToSession.end() && userIt->second == clientId);
		if (wasActiveSession)
			m_userToSession.erase(userIt);

		std::cout << "User disconnected: " << username << " (session " << clientId << ")\n";
		m_sessionToUser.erase(it);

		if (wasActiveSession)
		{
			const auto cleanup = m_roomManager.handleUserDisconnected(username, std::chrono::steady_clock::now());
			for (const auto& summary : cleanup.updatedRooms)
				broadcastToAuthenticated(Games::makeProtocolMessage(net::BROADCAST, Games::MsgType::RoomUpdated, summary));
			for (uint32_t roomId : cleanup.removedRoomIds)
				broadcastToAuthenticated(Games::makeProtocolMessage(net::BROADCAST, Games::MsgType::RoomRemoved, Games::RoomRemovedMsg{ roomId }));
		}

		return;
	}

	std::cout << "Client disconnected: session " << clientId << "\n";
}

void GameServer::handleAuthentication(uint32_t clientId, net::DataBuffer& body)
{
	if (m_tcpServer.isAuthenticated(clientId))
		return;

	const auto now = std::chrono::steady_clock::now();
	const auto cooldownIt = m_authCooldownUntil.find(clientId);
	if (cooldownIt != m_authCooldownUntil.end() && now < cooldownIt->second)
	{
		const Games::AuthResultMsg res{ false, {}, "Too many failed attempts. Please wait a moment and try again." };
		m_tcpServer.sendMessage(Games::makeProtocolMessage(clientId, Games::MsgType::AuthResult, res));

		return;
	}

	Games::AuthRequestMsg req;
	if (!Games::deserialize(body, req))
	{
		m_authCooldownUntil[clientId] = now + kFailedAuthCooldown;
		const Games::AuthResultMsg res{ false, {}, "Malformed authentication request." };
		m_tcpServer.sendMessage(Games::makeProtocolMessage(clientId, Games::MsgType::AuthResult, res));

		return;
	}

	if (req.protocolVersion != Games::kProtocolVersion)
	{
		const Games::AuthResultMsg res{
			false,
			{},
			"Protocol version mismatch (server expects v" + std::to_string(Games::kProtocolVersion) + ")."
		};
		m_tcpServer.sendMessage(Games::makeProtocolMessage(clientId, Games::MsgType::AuthResult, res));

		return;
	}

	const AccountOpResult op = req.isRegister
		? m_accountService.registerUser(req.username, req.password)
		: m_accountService.authenticate(req.username, req.password);

	if (!op.success)
	{
		m_authCooldownUntil[clientId] = now + kFailedAuthCooldown;
		const Games::AuthResultMsg res{ false, {}, op.errorMessage };
		m_tcpServer.sendMessage(Games::makeProtocolMessage(clientId, Games::MsgType::AuthResult, res));

		return;
	}

	m_authCooldownUntil.erase(clientId);

	// One connection per account: kick the previous session if this user is already logged in
	const std::string userKey = FileUserRepository::normalizeUsernameKey(op.canonicalUsername);
	const auto prevIt = m_userToSession.find(userKey);
	if (prevIt != m_userToSession.end() && prevIt->second != clientId)
	{
		const uint32_t oldClientId = prevIt->second;
		m_sessionToUser.erase(oldClientId);
		const Games::KickedMsg kicked{ "Logged in from another connection." };
		m_tcpServer.sendMessage(Games::makeProtocolMessage(oldClientId, Games::MsgType::Kicked, kicked));
		m_tcpServer.disconnectClient(oldClientId);
	}

	m_userToSession[userKey] = clientId;
	m_sessionToUser[clientId] = op.canonicalUsername;
	m_tcpServer.setAuthenticated(clientId, true);

	std::cout << "User authenticated: " << op.canonicalUsername << " (session " << clientId << ")\n";
	const Games::AuthResultMsg res{ true, op.canonicalUsername, {} };
	m_tcpServer.sendMessage(Games::makeProtocolMessage(clientId, Games::MsgType::AuthResult, res));
	m_tcpServer.sendMessage(Games::makeProtocolMessage(clientId, Games::MsgType::Catalog, RoomManager::buildCatalogMessage()));
	m_tcpServer.sendMessage(Games::makeProtocolMessage(clientId, Games::MsgType::RoomList, m_roomManager.buildRoomListMessage()));

	// Re-sync any active rooms this user is seated in (reconnect or duplicate-login takeover)
	const auto reconnect = m_roomManager.handleUserReconnected(op.canonicalUsername, std::chrono::steady_clock::now());
	for (const auto& roomInfo : reconnect.rooms)
		m_tcpServer.sendMessage(Games::makeProtocolMessage(clientId, Games::MsgType::RoomInfo, roomInfo));
	for (const auto& view : reconnect.views)
		m_tcpServer.sendMessage(Games::makeProtocolMessage(clientId, Games::MsgType::GameView, view));
	for (const auto& clk : reconnect.clocks)
		m_tcpServer.sendMessage(Games::makeProtocolMessage(clientId, Games::MsgType::ClockUpdate, clk));
}

void GameServer::handleChangePassword(uint32_t clientId, net::DataBuffer& body)
{
	const auto userIt = m_sessionToUser.find(clientId);
	if (userIt == m_sessionToUser.end())
		return;

	Games::ChangePasswordMsg req;
	if (!Games::deserialize(body, req))
	{
		const Games::ChangePasswordResultMsg res{ false, "Malformed password change request." };
		m_tcpServer.sendMessage(Games::makeProtocolMessage(clientId, Games::MsgType::ChangePasswordResult, res));

		return;
	}

	const AccountOpResult op = m_accountService.changePassword(userIt->second, req.currentPassword, req.newPassword);
	const Games::ChangePasswordResultMsg res{ op.success, op.errorMessage };
	m_tcpServer.sendMessage(Games::makeProtocolMessage(clientId, Games::MsgType::ChangePasswordResult, res));
}

void GameServer::handleCreateRoom(uint32_t clientId, net::DataBuffer& body)
{
	const auto userIt = m_sessionToUser.find(clientId);
	if (userIt == m_sessionToUser.end())
		return;

	Games::CreateRoomMsg req;
	if (!Games::deserialize(body, req))
	{
		m_tcpServer.sendMessage(Games::makeProtocolMessage(
			clientId, Games::MsgType::RoomError, Games::RoomErrorMsg{ 0, "Malformed create-room request." }));

		return;
	}

	applyRoomActionResult(clientId, 0, m_roomManager.createRoom(userIt->second, req));
}

void GameServer::handleJoinRoom(uint32_t clientId, net::DataBuffer& body)
{
	const auto userIt = m_sessionToUser.find(clientId);
	if (userIt == m_sessionToUser.end())
		return;

	Games::RoomIdMsg req;
	if (!Games::deserialize(body, req))
		return;

	applyRoomActionResult(clientId, req.roomId, m_roomManager.joinRoom(req.roomId, userIt->second));
}

void GameServer::handleSpectate(uint32_t clientId, net::DataBuffer& body)
{
	const auto userIt = m_sessionToUser.find(clientId);
	if (userIt == m_sessionToUser.end())
		return;

	Games::RoomIdMsg req;
	if (!Games::deserialize(body, req))
		return;

	applyRoomActionResult(clientId, req.roomId, m_roomManager.spectateRoom(req.roomId, userIt->second));
}

void GameServer::handleLeaveRoom(uint32_t clientId, net::DataBuffer& body)
{
	const auto userIt = m_sessionToUser.find(clientId);
	if (userIt == m_sessionToUser.end())
		return;

	Games::RoomIdMsg req;
	if (!Games::deserialize(body, req))
		return;

	applyRoomActionResult(clientId, req.roomId, m_roomManager.leaveRoom(req.roomId, userIt->second));
}

void GameServer::applyRoomActionResult(uint32_t clientId, uint32_t fallbackRoomId, const RoomActionResult& res)
{
	if (!res.success)
	{
		m_tcpServer.sendMessage(Games::makeProtocolMessage(
			clientId,
			Games::MsgType::RoomError,
			Games::RoomErrorMsg{ fallbackRoomId, res.errorMessage }));

		return;
	}

	if (res.roomInfo.has_value())
	{
		m_tcpServer.sendMessage(Games::makeProtocolMessage(
			clientId,
			Games::MsgType::RoomInfo,
			*res.roomInfo));
	}

	if (res.updatedSummary.has_value())
	{
		broadcastToAuthenticated(Games::makeProtocolMessage(
			net::BROADCAST,
			Games::MsgType::RoomUpdated,
			*res.updatedSummary));
	}

	if (res.removedRoomId.has_value())
	{
		broadcastToAuthenticated(Games::makeProtocolMessage(
			net::BROADCAST,
			Games::MsgType::RoomRemoved,
			Games::RoomRemovedMsg{ *res.removedRoomId }));
	}

	for (const auto& targeted : res.initialViews)
	{
		sendToUser(
			targeted.username,
			Games::makeProtocolMessage(0, Games::MsgType::GameView, targeted.view));
	}

	if (res.clockUpdate.has_value())
	{
		for (const auto& userKey : res.notifyUsers)
		{
			sendToUser(
				userKey,
				Games::makeProtocolMessage(0, Games::MsgType::ClockUpdate, *res.clockUpdate));
		}
	}

	if (res.completedMatch.has_value())
		m_statsRepository.recordMatch(*res.completedMatch);

	if (res.gameOver.has_value())
	{
		for (const auto& userKey : res.notifyUsers)
		{
			sendToUser(
				userKey,
				Games::makeProtocolMessage(0, Games::MsgType::GameOver, *res.gameOver));
		}
	}

	enqueueDueBotJobs();
}

void GameServer::handleSubmitAction(uint32_t clientId, net::DataBuffer& body)
{
	const auto userIt = m_sessionToUser.find(clientId);
	if (userIt == m_sessionToUser.end())
		return;

	Games::SubmitActionMsg req;
	if (!Games::deserialize(body, req))
		return;

	applyGameSessionResult(clientId, req.roomId, m_roomManager.submitAction(req.roomId, userIt->second, req.actionData), true);
}

void GameServer::handleResign(uint32_t clientId, net::DataBuffer& body)
{
	const auto userIt = m_sessionToUser.find(clientId);
	if (userIt == m_sessionToUser.end())
		return;

	Games::RoomIdMsg req;
	if (!Games::deserialize(body, req))
		return;

	applyGameSessionResult(clientId, req.roomId, m_roomManager.resign(req.roomId, userIt->second), false);
}

void GameServer::handleOfferDraw(uint32_t clientId, net::DataBuffer& body)
{
	const auto userIt = m_sessionToUser.find(clientId);
	if (userIt == m_sessionToUser.end())
		return;

	Games::RoomIdMsg req;
	if (!Games::deserialize(body, req))
		return;

	applyGameSessionResult(clientId, req.roomId, m_roomManager.offerDraw(req.roomId, userIt->second), false);
}

void GameServer::handleRequestTakeback(uint32_t clientId, net::DataBuffer& body)
{
	const auto userIt = m_sessionToUser.find(clientId);
	if (userIt == m_sessionToUser.end())
		return;

	Games::RoomIdMsg req;
	if (!Games::deserialize(body, req))
		return;

	applyGameSessionResult(clientId, req.roomId, m_roomManager.requestTakeback(req.roomId, userIt->second), false);
}

void GameServer::handleOfferRematch(uint32_t clientId, net::DataBuffer& body)
{
	const auto userIt = m_sessionToUser.find(clientId);
	if (userIt == m_sessionToUser.end())
		return;

	Games::RoomIdMsg req;
	if (!Games::deserialize(body, req))
		return;

	applyGameSessionResult(clientId, req.roomId, m_roomManager.offerRematch(req.roomId, userIt->second), false);
}

void GameServer::handleRespondToRequest(uint32_t clientId, net::DataBuffer& body)
{
	const auto userIt = m_sessionToUser.find(clientId);
	if (userIt == m_sessionToUser.end())
		return;

	Games::RespondToRequestMsg req;
	if (!Games::deserialize(body, req))
		return;

	applyGameSessionResult(
		clientId,
		req.roomId,
		m_roomManager.respondToRequest(req.roomId, userIt->second, req.kind, req.accept),
		false);
}

void GameServer::handleSetPerspective(uint32_t clientId, net::DataBuffer& body)
{
	const auto userIt = m_sessionToUser.find(clientId);
	if (userIt == m_sessionToUser.end())
		return;

	Games::SetPerspectiveMsg req;
	if (!Games::deserialize(body, req))
		return;

	applyGameSessionResult(
		clientId,
		req.roomId,
		m_roomManager.setSpectatorPerspective(req.roomId, userIt->second, req.seatIndex),
		false);
}

void GameServer::handleGetStats(uint32_t clientId, net::DataBuffer& body)
{
	const auto userIt = m_sessionToUser.find(clientId);
	if (userIt == m_sessionToUser.end())
		return;

	Games::GetStatsMsg req;
	if (!Games::deserialize(body, req))
		return;

	const Games::StatsMsg stats = m_statsRepository.getStats(userIt->second, req.opponentUsername);
	m_tcpServer.sendMessage(Games::makeProtocolMessage(clientId, Games::MsgType::Stats, stats));
}

void GameServer::applyGameSessionResult(
	uint32_t clientId,
	uint32_t roomId,
	const GameSessionResult& res,
	bool isAction)
{
	if (!res.success)
	{
		if (isAction)
		{
			m_tcpServer.sendMessage(Games::makeProtocolMessage(
				clientId,
				Games::MsgType::ActionRejected,
				Games::ActionRejectedMsg{ roomId, res.errorMessage }));
		}
		else
		{
			m_tcpServer.sendMessage(Games::makeProtocolMessage(
				clientId,
				Games::MsgType::RoomError,
				Games::RoomErrorMsg{ roomId, res.errorMessage }));
		}

		return;
	}

	if (res.requestState.has_value())
	{
		for (const auto& userKey : res.participants)
		{
			sendToUser(
				userKey,
				Games::makeProtocolMessage(0, Games::MsgType::RequestState, *res.requestState));
		}
	}

	for (const auto& targeted : res.roomInfos)
	{
		sendToUser(
			targeted.username,
			Games::makeProtocolMessage(0, Games::MsgType::RoomInfo, targeted.info));
	}

	for (const auto& targeted : res.views)
	{
		sendToUser(
			targeted.username,
			Games::makeProtocolMessage(0, Games::MsgType::GameView, targeted.view));
	}

	if (res.clockUpdate.has_value())
	{
		for (const auto& userKey : res.participants)
		{
			sendToUser(
				userKey,
				Games::makeProtocolMessage(0, Games::MsgType::ClockUpdate, *res.clockUpdate));
		}
	}

	if (res.completedMatch.has_value())
		m_statsRepository.recordMatch(*res.completedMatch);

	if (res.gameOver.has_value())
	{
		for (const auto& userKey : res.participants)
		{
			sendToUser(
				userKey,
				Games::makeProtocolMessage(0, Games::MsgType::GameOver, *res.gameOver));
		}
	}

	if (res.updatedSummary.has_value())
	{
		broadcastToAuthenticated(Games::makeProtocolMessage(
			net::BROADCAST,
			Games::MsgType::RoomUpdated,
			*res.updatedSummary));
	}

	enqueueDueBotJobs();
}

void GameServer::enqueueDueBotJobs()
{
	for (auto& job : m_roomManager.collectDueBotJobs())
		m_botWorker.enqueue(std::move(job));
}

void GameServer::sendToUser(const std::string& normalizedUserKey, std::shared_ptr<net::Message> msg)
{
	const auto it = m_userToSession.find(normalizedUserKey);
	if (it == m_userToSession.end())
		return;

	msg->header.toID = it->second;
	m_tcpServer.sendMessage(std::move(msg));
}

void GameServer::broadcastToAuthenticated(std::shared_ptr<net::Message> msg)
{
	for (const auto& [sessionId, username] : m_sessionToUser)
	{
		auto copy = std::make_shared<net::Message>(*msg);
		copy->header.toID = sessionId;
		m_tcpServer.sendMessage(std::move(copy));
	}
}

void GameServer::tick(std::chrono::steady_clock::time_point now)
{
	for (const auto& botResult : m_botWorker.pollResults())
	{
		const GameSessionResult res = m_roomManager.applyBotAction(botResult);
		if (res.success)
			applyGameSessionResult(0, botResult.roomId, res, false);
	}

	for (const auto& timeoutRes : m_roomManager.checkDisconnectTimeouts(now))
	{
		const uint32_t roomId = timeoutRes.gameOver.has_value() ? timeoutRes.gameOver->roomId : 0;
		applyGameSessionResult(0, roomId, timeoutRes, false);
	}

	for (const auto& clockRes : m_roomManager.checkClockTimeouts(now))
	{
		const uint32_t roomId = clockRes.gameOver.has_value() ? clockRes.gameOver->roomId : 0;
		applyGameSessionResult(0, roomId, clockRes, false);
	}
}
