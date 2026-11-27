#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <thread>

#include "Protocol.hpp"
#include "TCPServer.hpp"

/// Top-level server controller that owns TCPServer, drains incoming client messages,
/// dispatches them by MsgType, and runs a periodic tick for timers and background jobs.
class GameServer
{
public:
	GameServer(
		std::string bindAddress,
		uint16_t port,
		std::optional<net::TLSServerConfig> tlsConfig = std::nullopt);
	~GameServer();

	GameServer(const GameServer&) = delete;
	GameServer& operator=(const GameServer&) = delete;

	void start();
	void stop();
	bool isRunning() const { return m_running.load(); }

private:
	void loop();
	void dispatchMessage(const net::ServerMessage& msg);
	void handleAuthentication(uint32_t clientId, net::DataBuffer& body);
	void tick(std::chrono::steady_clock::time_point now);

	static constexpr auto kTickInterval = std::chrono::milliseconds(50);
	static constexpr auto kPollSleep = std::chrono::milliseconds(5);

	net::TCPServer m_tcpServer;
	std::atomic<bool> m_running{ false };
	std::thread m_loopThread;
};
