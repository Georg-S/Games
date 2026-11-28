#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>

#include "Accounts/AccountService.hpp"
#include "Accounts/UserRepository.hpp"
#include "Bots/BotWorker.hpp"
#include "Lobby/RoomManager.hpp"
#include "Protocol.hpp"
#include "ServerConfig.hpp"
#include "Stats/StatsRepository.hpp"
#include "TCPServer.hpp"

/// Top-level server controller that owns TCPServer, account/session state,
/// message dispatch, and a periodic tick for timers and background jobs.
class GameServer
{
public:
	GameServer(
		const ServerConfig& config,
		std::filesystem::path dataDir,
		std::optional<net::TLSServerConfig> tlsConfig = std::nullopt);
	~GameServer();

	GameServer(const GameServer&) = delete;
	GameServer& operator=(const GameServer&) = delete;

	void start();
	void stop();
	bool isRunning() const;

private:
	void loop();
	void dispatchMessage(const net::ServerMessage& msg);
	void handleConnectionClosed(uint32_t clientId);
	void handleAuthentication(uint32_t clientId, net::DataBuffer& body);
	void handleChangePassword(uint32_t clientId, net::DataBuffer& body);
	void handleCreateRoom(uint32_t clientId, net::DataBuffer& body);
	void handleJoinRoom(uint32_t clientId, net::DataBuffer& body);
	void handleSpectate(uint32_t clientId, net::DataBuffer& body);
	void handleLeaveRoom(uint32_t clientId, net::DataBuffer& body);
	void handleSubmitAction(uint32_t clientId, net::DataBuffer& body);
	void handleResign(uint32_t clientId, net::DataBuffer& body);
	void handleOfferDraw(uint32_t clientId, net::DataBuffer& body);
	void handleRequestTakeback(uint32_t clientId, net::DataBuffer& body);
	void handleOfferRematch(uint32_t clientId, net::DataBuffer& body);
	void handleRespondToRequest(uint32_t clientId, net::DataBuffer& body);
	void handleSetPerspective(uint32_t clientId, net::DataBuffer& body);
	void handleGetStats(uint32_t clientId, net::DataBuffer& body);
	void applyRoomActionResult(uint32_t clientId, uint32_t fallbackRoomId, const RoomActionResult& res);
	void applyGameSessionResult(uint32_t clientId, uint32_t roomId, const GameSessionResult& res, bool isAction);
	void sendToUser(const std::string& normalizedUserKey, std::shared_ptr<net::Message> msg);
	void broadcastToAuthenticated(std::shared_ptr<net::Message> msg);
	void enqueueDueBotJobs();
	void tick(std::chrono::steady_clock::time_point now);

	static constexpr auto kTickInterval = std::chrono::milliseconds(50);
	static constexpr auto kPollSleep = std::chrono::milliseconds(5);
	static constexpr auto kFailedAuthCooldown = std::chrono::seconds(1);

	net::TCPServer m_tcpServer;
	FileUserRepository m_userRepository;
	AccountService m_accountService;
	FileStatsRepository m_statsRepository;
	RoomManager m_roomManager;
	BotWorker m_botWorker;
	std::unordered_map<uint32_t, std::string> m_sessionToUser;
	std::unordered_map<std::string, uint32_t> m_userToSession; // keyed by normalized lowercase username
	std::unordered_map<uint32_t, std::chrono::steady_clock::time_point> m_authCooldownUntil;
	std::atomic<bool> m_running{ false };
	std::thread m_loopThread;
};
