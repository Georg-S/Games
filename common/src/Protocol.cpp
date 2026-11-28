#include "Protocol.hpp"

#include <exception>

#include "TCPClient.hpp"
#include "TCPServer.hpp"

namespace Games
{
	static constexpr uint32_t kMaxCollectionCount = 4096;

	const CatalogEntry* findCatalogEntry(
		const std::vector<CatalogEntry>& entries,
		uint16_t gameType,
		uint16_t mode)
	{
		for (const auto& entry : entries)
		{
			if (entry.gameType == gameType && entry.mode == mode)
				return &entry;
		}

		return nullptr;
	}

	static void writeBool(net::DataBuffer& buf, bool value)
	{
		const uint8_t b = value ? 1u : 0u;
		buf.addDataToBuffer(b);
	}

	static bool readBool(net::DataBuffer& buf, bool& out)
	{
		uint8_t b = 0;
		buf.getDataFromBuffer(&b);
		if (b > 1u)
			return false;
		out = (b == 1u);

		return true;
	}

	static void writeTimeControl(net::DataBuffer& buf, const TimeControl& tc)
	{
		buf.addDataToBuffer(tc.initialSeconds);
		buf.addDataToBuffer(tc.incrementSeconds);
	}

	static void readTimeControl(net::DataBuffer& buf, TimeControl& out)
	{
		buf.getDataFromBuffer(&out.initialSeconds);
		buf.getDataFromBuffer(&out.incrementSeconds);
	}

	static void writeRoomSummary(net::DataBuffer& buf, const RoomSummary& s)
	{
		buf.addDataToBuffer(s.roomId);
		buf.addDataToBuffer(s.gameType);
		buf.addDataToBuffer(s.mode);
		buf.addDataToBuffer(s.hostUsername);
		buf.addDataToBuffer(s.seats);
		buf.addDataToBuffer(s.maxSeats);
		buf.addDataToBuffer(s.spectatorCount);
		buf.addDataToBuffer(static_cast<uint8_t>(s.status));
		buf.addDataToBuffer(static_cast<uint8_t>(s.opponentKind));
		writeTimeControl(buf, s.timeControl);
	}

	static bool readRoomSummary(net::DataBuffer& buf, RoomSummary& out)
	{
		buf.getDataFromBuffer(&out.roomId);
		buf.getDataFromBuffer(&out.gameType);
		buf.getDataFromBuffer(&out.mode);
		buf.getDataFromBuffer(&out.hostUsername);
		buf.getDataFromBuffer(&out.seats);
		buf.getDataFromBuffer(&out.maxSeats);
		buf.getDataFromBuffer(&out.spectatorCount);

		uint8_t rawStatus = 0;
		uint8_t rawOpponent = 0;
		buf.getDataFromBuffer(&rawStatus);
		buf.getDataFromBuffer(&rawOpponent);
		if (rawStatus > static_cast<uint8_t>(RoomStatus::Finished)
			|| rawOpponent > static_cast<uint8_t>(OpponentKind::Ai))
		{
			return false;
		}

		out.status = static_cast<RoomStatus>(rawStatus);
		out.opponentKind = static_cast<OpponentKind>(rawOpponent);
		readTimeControl(buf, out.timeControl);

		return true;
	}

	template <typename Fn>
	static bool safeRead(Fn&& fn)
	{
		try
		{
			return fn();
		}
		catch (const std::exception&)
		{
			return false;
		}
	}

	// --- Serialization ---

	bool TimeControl::operator==(const TimeControl& other) const
	{
		return initialSeconds == other.initialSeconds && incrementSeconds == other.incrementSeconds;
	}

	void serialize(const AuthRequestMsg& msg, net::DataBuffer& buf)
	{
		buf.addDataToBuffer(msg.protocolVersion);
		writeBool(buf, msg.isRegister);
		buf.addDataToBuffer(msg.username);
		buf.addDataToBuffer(msg.password);
	}

	void serialize(const AuthResultMsg& msg, net::DataBuffer& buf)
	{
		writeBool(buf, msg.success);
		buf.addDataToBuffer(msg.username);
		buf.addDataToBuffer(msg.errorMessage);
	}

	void serialize(const KickedMsg& msg, net::DataBuffer& buf)
	{
		buf.addDataToBuffer(msg.reason);
	}

	void serialize(const ChangePasswordMsg& msg, net::DataBuffer& buf)
	{
		buf.addDataToBuffer(msg.currentPassword);
		buf.addDataToBuffer(msg.newPassword);
	}

	void serialize(const ChangePasswordResultMsg& msg, net::DataBuffer& buf)
	{
		writeBool(buf, msg.success);
		buf.addDataToBuffer(msg.errorMessage);
	}

	void serialize(const CatalogMsg& msg, net::DataBuffer& buf)
	{
		const uint32_t count = static_cast<uint32_t>(msg.entries.size());
		buf.addDataToBuffer(count);
		for (const auto& entry : msg.entries)
		{
			buf.addDataToBuffer(entry.gameType);
			buf.addDataToBuffer(entry.mode);
			buf.addDataToBuffer(entry.gameName);
			buf.addDataToBuffer(entry.modeName);
			buf.addDataToBuffer(entry.description);
			buf.addDataToBuffer(entry.seatCount);
			writeBool(buf, entry.supportsAi);
			writeBool(buf, entry.supportsClock);
			buf.addDataToBuffer(entry.seatLabels);
			buf.addDataToBuffer(entry.aiDifficultyLabels);
		}
	}

	void serialize(const RoomSummary& summary, net::DataBuffer& buf)
	{
		writeRoomSummary(buf, summary);
	}

	void serialize(const RoomListMsg& msg, net::DataBuffer& buf)
	{
		const uint32_t count = static_cast<uint32_t>(msg.rooms.size());
		buf.addDataToBuffer(count);
		for (const auto& room : msg.rooms)
			writeRoomSummary(buf, room);
	}

	void serialize(const RoomRemovedMsg& msg, net::DataBuffer& buf)
	{
		buf.addDataToBuffer(msg.roomId);
	}

	void serialize(const CreateRoomMsg& msg, net::DataBuffer& buf)
	{
		buf.addDataToBuffer(msg.gameType);
		buf.addDataToBuffer(msg.mode);
		buf.addDataToBuffer(static_cast<uint8_t>(msg.opponentKind));
		buf.addDataToBuffer(msg.preferredSeat);
		buf.addDataToBuffer(msg.aiDifficulty);
		writeTimeControl(buf, msg.timeControl);
	}

	void serialize(const RoomIdMsg& msg, net::DataBuffer& buf)
	{
		buf.addDataToBuffer(msg.roomId);
	}

	void serialize(const SetPerspectiveMsg& msg, net::DataBuffer& buf)
	{
		buf.addDataToBuffer(msg.roomId);
		buf.addDataToBuffer(msg.seatIndex);
	}

	void serialize(const RoomInfoMsg& msg, net::DataBuffer& buf)
	{
		writeRoomSummary(buf, msg.summary);
		buf.addDataToBuffer(msg.assignedSeat);
		writeBool(buf, msg.isSpectator);
	}

	void serialize(const RoomErrorMsg& msg, net::DataBuffer& buf)
	{
		buf.addDataToBuffer(msg.roomId);
		buf.addDataToBuffer(msg.errorMessage);
	}

	void serialize(const SubmitActionMsg& msg, net::DataBuffer& buf)
	{
		buf.addDataToBuffer(msg.roomId);
		buf.addDataToBuffer(msg.actionData);
	}

	void serialize(const ActionRejectedMsg& msg, net::DataBuffer& buf)
	{
		buf.addDataToBuffer(msg.roomId);
		buf.addDataToBuffer(msg.reason);
	}

	void serialize(const GameViewMsg& msg, net::DataBuffer& buf)
	{
		buf.addDataToBuffer(msg.roomId);
		buf.addDataToBuffer(msg.gameType);
		buf.addDataToBuffer(msg.mode);
		buf.addDataToBuffer(msg.viewData);
	}

	void serialize(const GameOverMsg& msg, net::DataBuffer& buf)
	{
		buf.addDataToBuffer(msg.roomId);
		buf.addDataToBuffer(msg.winnerSeat);
		buf.addDataToBuffer(msg.endReason);
	}

	void serialize(const ClockUpdateMsg& msg, net::DataBuffer& buf)
	{
		buf.addDataToBuffer(msg.roomId);
		buf.addDataToBuffer(msg.remainingMs);
		buf.addDataToBuffer(msg.activeSeat);
	}

	void serialize(const RespondToRequestMsg& msg, net::DataBuffer& buf)
	{
		buf.addDataToBuffer(msg.roomId);
		buf.addDataToBuffer(static_cast<uint8_t>(msg.kind));
		writeBool(buf, msg.accept);
	}

	void serialize(const RequestStateMsg& msg, net::DataBuffer& buf)
	{
		buf.addDataToBuffer(msg.roomId);
		buf.addDataToBuffer(static_cast<uint8_t>(msg.kind));
		buf.addDataToBuffer(static_cast<uint8_t>(msg.status));
		buf.addDataToBuffer(msg.requesterUsername);
	}

	void serialize(const GetStatsMsg& msg, net::DataBuffer& buf)
	{
		buf.addDataToBuffer(msg.opponentUsername);
	}

	void serialize(const StatsMsg& msg, net::DataBuffer& buf)
	{
		buf.addDataToBuffer(msg.username);

		const uint32_t overallCount = static_cast<uint32_t>(msg.overall.size());
		buf.addDataToBuffer(overallCount);
		for (const auto& entry : msg.overall)
		{
			buf.addDataToBuffer(entry.gameType);
			buf.addDataToBuffer(entry.mode);
			buf.addDataToBuffer(static_cast<uint8_t>(entry.opponentKind));
			buf.addDataToBuffer(entry.wins);
			buf.addDataToBuffer(entry.losses);
			buf.addDataToBuffer(entry.draws);
		}

		const uint32_t h2hCount = static_cast<uint32_t>(msg.headToHead.size());
		buf.addDataToBuffer(h2hCount);
		for (const auto& entry : msg.headToHead)
		{
			buf.addDataToBuffer(entry.opponentUsername);
			buf.addDataToBuffer(entry.gameType);
			buf.addDataToBuffer(entry.mode);
			buf.addDataToBuffer(entry.wins);
			buf.addDataToBuffer(entry.losses);
			buf.addDataToBuffer(entry.draws);
		}
	}

	// --- Deserialization ---

	bool deserialize(net::DataBuffer& buf, AuthRequestMsg& out)
	{
		return safeRead([&]()
		{
			buf.getDataFromBuffer(&out.protocolVersion);
			if (!readBool(buf, out.isRegister))
				return false;
			buf.getDataFromBuffer(&out.username);
			buf.getDataFromBuffer(&out.password);

			return true;
		});
	}

	bool deserialize(net::DataBuffer& buf, AuthResultMsg& out)
	{
		return safeRead([&]()
		{
			if (!readBool(buf, out.success))
				return false;
			buf.getDataFromBuffer(&out.username);
			buf.getDataFromBuffer(&out.errorMessage);

			return true;
		});
	}

	bool deserialize(net::DataBuffer& buf, KickedMsg& out)
	{
		return safeRead([&]()
		{
			buf.getDataFromBuffer(&out.reason);

			return true;
		});
	}

	bool deserialize(net::DataBuffer& buf, ChangePasswordMsg& out)
	{
		return safeRead([&]()
		{
			buf.getDataFromBuffer(&out.currentPassword);
			buf.getDataFromBuffer(&out.newPassword);

			return true;
		});
	}

	bool deserialize(net::DataBuffer& buf, ChangePasswordResultMsg& out)
	{
		return safeRead([&]()
		{
			if (!readBool(buf, out.success))
				return false;
			buf.getDataFromBuffer(&out.errorMessage);

			return true;
		});
	}

	bool deserialize(net::DataBuffer& buf, CatalogMsg& out)
	{
		return safeRead([&]()
		{
			uint32_t count = 0;
			buf.getDataFromBuffer(&count);
			if (count > kMaxCollectionCount)
				return false;

			out.entries.clear();
			out.entries.reserve(count);
			for (uint32_t i = 0; i < count; ++i)
			{
				CatalogEntry entry;
				buf.getDataFromBuffer(&entry.gameType);
				buf.getDataFromBuffer(&entry.mode);
				buf.getDataFromBuffer(&entry.gameName);
				buf.getDataFromBuffer(&entry.modeName);
				buf.getDataFromBuffer(&entry.description);
				buf.getDataFromBuffer(&entry.seatCount);
				if (!readBool(buf, entry.supportsAi) || !readBool(buf, entry.supportsClock))
					return false;
				buf.getDataFromBuffer(&entry.seatLabels);
				buf.getDataFromBuffer(&entry.aiDifficultyLabels);
				out.entries.push_back(std::move(entry));
			}

			return true;
		});
	}

	bool deserialize(net::DataBuffer& buf, RoomSummary& out)
	{
		return safeRead([&]()
		{
			return readRoomSummary(buf, out);
		});
	}

	bool deserialize(net::DataBuffer& buf, RoomListMsg& out)
	{
		return safeRead([&]()
		{
			uint32_t count = 0;
			buf.getDataFromBuffer(&count);
			if (count > kMaxCollectionCount)
				return false;

			out.rooms.clear();
			out.rooms.reserve(count);
			for (uint32_t i = 0; i < count; ++i)
			{
				RoomSummary summary;
				if (!readRoomSummary(buf, summary))
					return false;
				out.rooms.push_back(std::move(summary));
			}

			return true;
		});
	}

	bool deserialize(net::DataBuffer& buf, RoomRemovedMsg& out)
	{
		return safeRead([&]()
		{
			buf.getDataFromBuffer(&out.roomId);

			return true;
		});
	}

	bool deserialize(net::DataBuffer& buf, CreateRoomMsg& out)
	{
		return safeRead([&]()
		{
			buf.getDataFromBuffer(&out.gameType);
			buf.getDataFromBuffer(&out.mode);

			uint8_t rawOpponent = 0;
			buf.getDataFromBuffer(&rawOpponent);
			if (rawOpponent > static_cast<uint8_t>(OpponentKind::Ai))
				return false;
			out.opponentKind = static_cast<OpponentKind>(rawOpponent);

			buf.getDataFromBuffer(&out.preferredSeat);
			buf.getDataFromBuffer(&out.aiDifficulty);
			readTimeControl(buf, out.timeControl);

			return true;
		});
	}

	bool deserialize(net::DataBuffer& buf, RoomIdMsg& out)
	{
		return safeRead([&]()
		{
			buf.getDataFromBuffer(&out.roomId);

			return true;
		});
	}

	bool deserialize(net::DataBuffer& buf, SetPerspectiveMsg& out)
	{
		return safeRead([&]()
		{
			buf.getDataFromBuffer(&out.roomId);
			buf.getDataFromBuffer(&out.seatIndex);

			return true;
		});
	}

	bool deserialize(net::DataBuffer& buf, RoomInfoMsg& out)
	{
		return safeRead([&]()
		{
			if (!readRoomSummary(buf, out.summary))
				return false;
			buf.getDataFromBuffer(&out.assignedSeat);

			return readBool(buf, out.isSpectator);
		});
	}

	bool deserialize(net::DataBuffer& buf, RoomErrorMsg& out)
	{
		return safeRead([&]()
		{
			buf.getDataFromBuffer(&out.roomId);
			buf.getDataFromBuffer(&out.errorMessage);

			return true;
		});
	}

	bool deserialize(net::DataBuffer& buf, SubmitActionMsg& out)
	{
		return safeRead([&]()
		{
			buf.getDataFromBuffer(&out.roomId);
			buf.getDataFromBuffer(&out.actionData);

			return true;
		});
	}

	bool deserialize(net::DataBuffer& buf, ActionRejectedMsg& out)
	{
		return safeRead([&]()
		{
			buf.getDataFromBuffer(&out.roomId);
			buf.getDataFromBuffer(&out.reason);

			return true;
		});
	}

	bool deserialize(net::DataBuffer& buf, GameViewMsg& out)
	{
		return safeRead([&]()
		{
			buf.getDataFromBuffer(&out.roomId);
			buf.getDataFromBuffer(&out.gameType);
			buf.getDataFromBuffer(&out.mode);
			buf.getDataFromBuffer(&out.viewData);

			return true;
		});
	}

	bool deserialize(net::DataBuffer& buf, GameOverMsg& out)
	{
		return safeRead([&]()
		{
			buf.getDataFromBuffer(&out.roomId);
			buf.getDataFromBuffer(&out.winnerSeat);
			buf.getDataFromBuffer(&out.endReason);

			return true;
		});
	}

	bool deserialize(net::DataBuffer& buf, ClockUpdateMsg& out)
	{
		return safeRead([&]()
		{
			buf.getDataFromBuffer(&out.roomId);
			buf.getDataFromBuffer(&out.remainingMs);
			buf.getDataFromBuffer(&out.activeSeat);

			return true;
		});
	}

	bool deserialize(net::DataBuffer& buf, RespondToRequestMsg& out)
	{
		return safeRead([&]()
		{
			buf.getDataFromBuffer(&out.roomId);

			uint8_t rawKind = 0;
			buf.getDataFromBuffer(&rawKind);
			if (rawKind > static_cast<uint8_t>(RequestKind::Rematch))
				return false;
			out.kind = static_cast<RequestKind>(rawKind);

			return readBool(buf, out.accept);
		});
	}

	bool deserialize(net::DataBuffer& buf, RequestStateMsg& out)
	{
		return safeRead([&]()
		{
			buf.getDataFromBuffer(&out.roomId);

			uint8_t rawKind = 0;
			uint8_t rawStatus = 0;
			buf.getDataFromBuffer(&rawKind);
			buf.getDataFromBuffer(&rawStatus);
			if (rawKind > static_cast<uint8_t>(RequestKind::Rematch)
				|| rawStatus > static_cast<uint8_t>(RequestStatus::Expired))
			{
				return false;
			}
			out.kind = static_cast<RequestKind>(rawKind);
			out.status = static_cast<RequestStatus>(rawStatus);
			buf.getDataFromBuffer(&out.requesterUsername);

			return true;
		});
	}

	bool deserialize(net::DataBuffer& buf, GetStatsMsg& out)
	{
		return safeRead([&]()
		{
			buf.getDataFromBuffer(&out.opponentUsername);

			return true;
		});
	}

	bool deserialize(net::DataBuffer& buf, StatsMsg& out)
	{
		return safeRead([&]()
		{
			buf.getDataFromBuffer(&out.username);

			uint32_t overallCount = 0;
			buf.getDataFromBuffer(&overallCount);
			if (overallCount > kMaxCollectionCount)
				return false;

			out.overall.clear();
			out.overall.reserve(overallCount);
			for (uint32_t i = 0; i < overallCount; ++i)
			{
				StatsEntry entry;
				buf.getDataFromBuffer(&entry.gameType);
				buf.getDataFromBuffer(&entry.mode);

				uint8_t rawOpponent = 0;
				buf.getDataFromBuffer(&rawOpponent);
				if (rawOpponent > static_cast<uint8_t>(OpponentKind::Ai))
					return false;
				entry.opponentKind = static_cast<OpponentKind>(rawOpponent);

				buf.getDataFromBuffer(&entry.wins);
				buf.getDataFromBuffer(&entry.losses);
				buf.getDataFromBuffer(&entry.draws);
				out.overall.push_back(entry);
			}

			uint32_t h2hCount = 0;
			buf.getDataFromBuffer(&h2hCount);
			if (h2hCount > kMaxCollectionCount)
				return false;

			out.headToHead.clear();
			out.headToHead.reserve(h2hCount);
			for (uint32_t i = 0; i < h2hCount; ++i)
			{
				HeadToHeadEntry entry;
				buf.getDataFromBuffer(&entry.opponentUsername);
				buf.getDataFromBuffer(&entry.gameType);
				buf.getDataFromBuffer(&entry.mode);
				buf.getDataFromBuffer(&entry.wins);
				buf.getDataFromBuffer(&entry.losses);
				buf.getDataFromBuffer(&entry.draws);
				out.headToHead.push_back(std::move(entry));
			}

			return true;
		});
	}

	std::shared_ptr<net::Message> makeEmptyProtocolMessage(uint32_t toId, MsgType type)
	{
		return std::make_shared<net::Message>(toId, static_cast<uint32_t>(type));
	}

	void configureServerMessageLimits(net::TCPServer& server)
	{
		server.setMaxMessageBodySize(kDefaultMaxBodySize);
		server.setMaxMessageBodySize(net::AUTHENTICATION, kAuthMaxBodySize);
		server.setMaxMessageBodySize(MsgType::ChangePassword, kAuthMaxBodySize);
		server.setMaxMessageBodySize(MsgType::SubmitAction, kDefaultMaxBodySize);
		server.setMaxMessageBodySize(MsgType::GetCatalog, 0);
		server.setMaxMessageBodySize(MsgType::ListRooms, 0);
	}

	void configureClientMessageLimits(net::TCPClient& client)
	{
		client.setMaxMessageBodySize(kDefaultMaxBodySize);
		client.setMaxMessageBodySize(MsgType::Catalog, kLargeMessageMaxBodySize);
		client.setMaxMessageBodySize(MsgType::RoomList, kLargeMessageMaxBodySize);
		client.setMaxMessageBodySize(MsgType::GameView, kLargeMessageMaxBodySize);
		client.setMaxMessageBodySize(MsgType::Stats, kLargeMessageMaxBodySize);
	}
} // namespace Games
