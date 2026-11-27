#include "GameServer.hpp"

#include <iostream>
#include <utility>

GameServer::GameServer(
	std::string bindAddress,
	uint16_t port,
	std::filesystem::path dataDir,
	std::optional<net::TLSServerConfig> tlsConfig)
	: m_tcpServer(std::move(bindAddress), port, Games::kAuthMaxBodySize, std::move(tlsConfig))
	, m_userRepository(dataDir / "users.dat")
	, m_accountService(m_userRepository)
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

	m_tcpServer.start();
	m_loopThread = std::thread(&GameServer::loop, this);
}

void GameServer::stop()
{
	if (!m_running.exchange(false))
		return;

	if (m_loopThread.joinable())
		m_loopThread.join();

	m_tcpServer.stop();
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
	case Games::MsgType::ListRooms:
	case Games::MsgType::CreateRoom:
	case Games::MsgType::JoinRoom:
	case Games::MsgType::Spectate:
	case Games::MsgType::SetPerspective:
	case Games::MsgType::LeaveRoom:
	case Games::MsgType::SubmitAction:
	case Games::MsgType::Resign:
	case Games::MsgType::OfferDraw:
	case Games::MsgType::RequestTakeback:
	case Games::MsgType::RespondToRequest:
	case Games::MsgType::OfferRematch:
	case Games::MsgType::GetStats:
		break;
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
		const std::string userKey = FileUserRepository::normalizeUsernameKey(it->second);
		const auto userIt = m_userToSession.find(userKey);
		if (userIt != m_userToSession.end() && userIt->second == clientId)
			m_userToSession.erase(userIt);

		std::cout << "User disconnected: " << it->second << " (session " << clientId << ")\n";
		m_sessionToUser.erase(it);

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

void GameServer::tick(std::chrono::steady_clock::time_point /*now*/)
{
	// Periodic timers (clocks, reconnect timeouts, AI results) are wired in later steps.
}
