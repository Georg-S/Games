#pragma once

#include <QObject>
#include <QString>
#include <QTimer>

#include <cstdint>
#include <memory>

#include "Protocol.hpp"
#include "TCPClient.hpp"

/// Qt-friendly wrapper around net::TCPClient that polls the incoming queue on the UI thread
/// and exposes typed send methods and signals for every protocol message.
class NetworkClient : public QObject
{
	Q_OBJECT
public:
	explicit NetworkClient(QObject* parent = nullptr);
	~NetworkClient() override;

	/// Connects asynchronously to host:port using the given CA certificate file for TLS verification.
	/// Returns false and emits errorOccurred() if TCPClient initialization fails (e.g. missing CA cert).
	bool connectToServer(const QString& host, uint16_t port, const QString& caCertPath);
	void disconnectFromServer(bool emitSignal = true);
	bool isConnected() const;

	// --- Client -> Server senders ---
	void sendAuthRequest(const Games::AuthRequestMsg& msg);
	void changePassword(const std::string& currentPassword, const std::string& newPassword);
	void requestCatalog();
	void requestRoomList();
	void createRoom(const Games::CreateRoomMsg& msg);
	void joinRoom(uint32_t roomId);
	void spectateRoom(uint32_t roomId);
	void setPerspective(uint32_t roomId, int8_t seatIndex);
	void leaveRoom(uint32_t roomId);
	void submitAction(uint32_t roomId, const std::vector<uint8_t>& actionData);
	void resign(uint32_t roomId);
	void offerDraw(uint32_t roomId);
	void requestTakeback(uint32_t roomId);
	void respondToRequest(uint32_t roomId, Games::RequestKind kind, bool accept);
	void offerRematch(uint32_t roomId);
	void requestStats(const std::string& opponentUsername = {});

signals:
	void connected();
	void disconnected();
	void connectionFailed();
	void errorOccurred(const QString& message);

	void authResultReceived(const Games::AuthResultMsg& msg);
	void kicked(const Games::KickedMsg& msg);
	void changePasswordResultReceived(const Games::ChangePasswordResultMsg& msg);
	void catalogReceived(const Games::CatalogMsg& msg);
	void roomListReceived(const Games::RoomListMsg& msg);
	void roomUpdated(const Games::RoomSummary& summary);
	void roomRemoved(const Games::RoomRemovedMsg& msg);
	void roomInfoReceived(const Games::RoomInfoMsg& msg);
	void roomErrorReceived(const Games::RoomErrorMsg& msg);
	void actionRejected(const Games::ActionRejectedMsg& msg);
	void gameViewReceived(const Games::GameViewMsg& msg);
	void gameOverReceived(const Games::GameOverMsg& msg);
	void clockUpdated(const Games::ClockUpdateMsg& msg);
	void requestStateReceived(const Games::RequestStateMsg& msg);
	void statsReceived(const Games::StatsMsg& msg);

private:
	void pollMessages();
	void dispatchMessage(const net::Message& msg);
	void sendRaw(std::shared_ptr<net::Message> msg);

	std::unique_ptr<net::TCPClient> m_client;
	QTimer m_pollTimer;
	bool m_connected = false;
};
