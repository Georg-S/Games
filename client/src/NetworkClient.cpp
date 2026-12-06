#include "NetworkClient.hpp"

#include <exception>
#include <filesystem>

static constexpr int kPollIntervalMs = 20;

NetworkClient::NetworkClient(QObject* parent)
	: QObject(parent)
{
	m_pollTimer.setInterval(kPollIntervalMs);
	connect(&m_pollTimer, &QTimer::timeout, this, &NetworkClient::pollMessages);
}

NetworkClient::~NetworkClient()
{
	disconnectFromServer(false);
}

bool NetworkClient::connectToServer(const QString& host, uint16_t port, const QString& caCertPath)
{
	disconnectFromServer();

	try
	{
		net::TLSClientConfig tlsCfg{ std::filesystem::path(caCertPath.toStdWString()) };
		m_client = std::make_unique<net::TCPClient>(host.toStdString(), port, std::move(tlsCfg));
		Games::configureClientMessageLimits(*m_client);
		m_client->connectToServer();
		m_pollTimer.start();

		return true;
	}
	catch (const std::exception& ex)
	{
		m_client.reset();
		emit errorOccurred(QString::fromUtf8(ex.what()));

		return false;
	}
}

void NetworkClient::disconnectFromServer(bool emitSignal)
{
	m_pollTimer.stop();
	if (m_client)
	{
		m_client->stop();
		m_client.reset();
	}

	if (m_connected)
	{
		m_connected = false;
		if (emitSignal)
			emit disconnected();
	}
}

bool NetworkClient::isConnected() const
{
	return m_connected && m_client && m_client->isConnected();
}

void NetworkClient::sendAuthRequest(const Games::AuthRequestMsg& msg)
{
	net::DataBuffer buf;
	Games::serialize(msg, buf);
	sendRaw(std::make_shared<net::Message>(net::SERVER, net::AUTHENTICATION, buf));
}

void NetworkClient::changePassword(const std::string& currentPassword, const std::string& newPassword)
{
	sendRaw(Games::makeProtocolMessage(
		net::SERVER,
		Games::MsgType::ChangePassword,
		Games::ChangePasswordMsg{ currentPassword, newPassword }));
}

void NetworkClient::requestCatalog()
{
	sendRaw(Games::makeEmptyProtocolMessage(net::SERVER, Games::MsgType::GetCatalog));
}

void NetworkClient::requestRoomList()
{
	sendRaw(Games::makeEmptyProtocolMessage(net::SERVER, Games::MsgType::ListRooms));
}

void NetworkClient::createRoom(const Games::CreateRoomMsg& msg)
{
	sendRaw(Games::makeProtocolMessage(net::SERVER, Games::MsgType::CreateRoom, msg));
}

void NetworkClient::joinRoom(uint32_t roomId)
{
	sendRaw(Games::makeProtocolMessage(net::SERVER, Games::MsgType::JoinRoom, Games::RoomIdMsg{ roomId }));
}

void NetworkClient::spectateRoom(uint32_t roomId)
{
	sendRaw(Games::makeProtocolMessage(net::SERVER, Games::MsgType::Spectate, Games::RoomIdMsg{ roomId }));
}

void NetworkClient::setPerspective(uint32_t roomId, int8_t seatIndex)
{
	sendRaw(Games::makeProtocolMessage(net::SERVER, Games::MsgType::SetPerspective, Games::SetPerspectiveMsg{ roomId, seatIndex }));
}

void NetworkClient::leaveRoom(uint32_t roomId)
{
	sendRaw(Games::makeProtocolMessage(net::SERVER, Games::MsgType::LeaveRoom, Games::RoomIdMsg{ roomId }));
}

void NetworkClient::submitAction(uint32_t roomId, const std::vector<uint8_t>& actionData)
{
	sendRaw(Games::makeProtocolMessage(net::SERVER, Games::MsgType::SubmitAction, Games::SubmitActionMsg{ roomId, actionData }));
}

void NetworkClient::resign(uint32_t roomId)
{
	sendRaw(Games::makeProtocolMessage(net::SERVER, Games::MsgType::Resign, Games::RoomIdMsg{ roomId }));
}

void NetworkClient::offerDraw(uint32_t roomId)
{
	sendRaw(Games::makeProtocolMessage(net::SERVER, Games::MsgType::OfferDraw, Games::RoomIdMsg{ roomId }));
}

void NetworkClient::requestTakeback(uint32_t roomId)
{
	sendRaw(Games::makeProtocolMessage(net::SERVER, Games::MsgType::RequestTakeback, Games::RoomIdMsg{ roomId }));
}

void NetworkClient::respondToRequest(uint32_t roomId, Games::RequestKind kind, bool accept)
{
	sendRaw(Games::makeProtocolMessage(net::SERVER, Games::MsgType::RespondToRequest, Games::RespondToRequestMsg{ roomId, kind, accept }));
}

void NetworkClient::offerRematch(uint32_t roomId)
{
	sendRaw(Games::makeProtocolMessage(net::SERVER, Games::MsgType::OfferRematch, Games::RoomIdMsg{ roomId }));
}

void NetworkClient::requestStats(const std::string& opponentUsername)
{
	sendRaw(Games::makeProtocolMessage(net::SERVER, Games::MsgType::GetStats, Games::GetStatsMsg{ opponentUsername }));
}

void NetworkClient::sendRaw(std::shared_ptr<net::Message> msg)
{
	if (!m_client || !m_connected)
		return;

	m_client->sendMessage(std::move(msg));
}

void NetworkClient::pollMessages()
{
	while (m_client)
	{
		auto msg = m_client->getAndRemoveFirstMessage();
		if (!msg)
			break;

		dispatchMessage(*msg);
	}
}

void NetworkClient::dispatchMessage(const net::Message& msg)
{
	const uint32_t rawType = msg.header.messageType;

	if (rawType == net::NEW_CONNECTION)
	{
		m_connected = true;
		emit connected();

		return;
	}
	if (rawType == net::CONNECTION_CLOSED)
	{
		m_connected = false;
		m_pollTimer.stop();
		emit disconnected();

		return;
	}
	if (rawType == net::UNABLE_TO_CONNECT)
	{
		m_connected = false;
		m_pollTimer.stop();
		emit connectionFailed();

		return;
	}

	net::DataBuffer buf = msg.getBodyAsDataBuffer();
	switch (static_cast<Games::MsgType>(rawType))
	{
	case Games::MsgType::AuthResult:
	{
		Games::AuthResultMsg payload;
		if (Games::deserialize(buf, payload))
			emit authResultReceived(payload);
		break;
	}
	case Games::MsgType::Kicked:
	{
		Games::KickedMsg payload;
		if (Games::deserialize(buf, payload))
			emit kicked(payload);
		break;
	}
	case Games::MsgType::ChangePasswordResult:
	{
		Games::ChangePasswordResultMsg payload;
		if (Games::deserialize(buf, payload))
			emit changePasswordResultReceived(payload);
		break;
	}
	case Games::MsgType::Catalog:
	{
		Games::CatalogMsg payload;
		if (Games::deserialize(buf, payload))
			emit catalogReceived(payload);
		break;
	}
	case Games::MsgType::RoomList:
	{
		Games::RoomListMsg payload;
		if (Games::deserialize(buf, payload))
			emit roomListReceived(payload);
		break;
	}
	case Games::MsgType::RoomUpdated:
	{
		Games::RoomSummary payload;
		if (Games::deserialize(buf, payload))
			emit roomUpdated(payload);
		break;
	}
	case Games::MsgType::RoomRemoved:
	{
		Games::RoomRemovedMsg payload;
		if (Games::deserialize(buf, payload))
			emit roomRemoved(payload);
		break;
	}
	case Games::MsgType::RoomInfo:
	{
		Games::RoomInfoMsg payload;
		if (Games::deserialize(buf, payload))
			emit roomInfoReceived(payload);
		break;
	}
	case Games::MsgType::RoomError:
	{
		Games::RoomErrorMsg payload;
		if (Games::deserialize(buf, payload))
			emit roomErrorReceived(payload);
		break;
	}
	case Games::MsgType::ActionRejected:
	{
		Games::ActionRejectedMsg payload;
		if (Games::deserialize(buf, payload))
			emit actionRejected(payload);
		break;
	}
	case Games::MsgType::GameView:
	{
		Games::GameViewMsg payload;
		if (Games::deserialize(buf, payload))
			emit gameViewReceived(payload);
		break;
	}
	case Games::MsgType::GameOver:
	{
		Games::GameOverMsg payload;
		if (Games::deserialize(buf, payload))
			emit gameOverReceived(payload);
		break;
	}
	case Games::MsgType::ClockUpdate:
	{
		Games::ClockUpdateMsg payload;
		if (Games::deserialize(buf, payload))
			emit clockUpdated(payload);
		break;
	}
	case Games::MsgType::RequestState:
	{
		Games::RequestStateMsg payload;
		if (Games::deserialize(buf, payload))
			emit requestStateReceived(payload);
		break;
	}
	case Games::MsgType::Stats:
	{
		Games::StatsMsg payload;
		if (Games::deserialize(buf, payload))
			emit statsReceived(payload);
		break;
	}
	default:
		break;
	}
}
