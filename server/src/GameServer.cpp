#include "GameServer.hpp"

#include <iostream>
#include <utility>

GameServer::GameServer(
	std::string bindAddress,
	uint16_t port,
	std::optional<net::TLSServerConfig> tlsConfig)
	: m_tcpServer(std::move(bindAddress), port, Games::kAuthMaxBodySize, std::move(tlsConfig))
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
		std::cout << "Client disconnected: session " << msg.fromID << "\n";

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

	// Lobby, Game, Request, and Stats handlers are added in Steps 5-12.
	switch (static_cast<Games::MsgType>(rawType))
	{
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

void GameServer::handleAuthentication(uint32_t clientId, net::DataBuffer& body)
{
	Games::AuthRequestMsg req;
	if (!Games::deserialize(body, req))
	{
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

	// Account verification is implemented in Step 4.
	const Games::AuthResultMsg res{ false, {}, "Authentication service not yet configured." };
	m_tcpServer.sendMessage(Games::makeProtocolMessage(clientId, Games::MsgType::AuthResult, res));
}

void GameServer::tick(std::chrono::steady_clock::time_point /*now*/)
{
	// Periodic timers (clocks, reconnect timeouts, AI results) are wired in later steps.
}
