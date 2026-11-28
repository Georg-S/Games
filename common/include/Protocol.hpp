#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "Message.hpp"

namespace net
{
	class TCPClient;
	class TCPServer;
}

// Shared client/server wire protocol.
// Intentionally Qt-free and GameCore-free: game-specific payloads travel as opaque byte vectors.
namespace Games
{
	inline constexpr uint32_t kProtocolVersion = 1;

	inline constexpr uint32_t kAuthMaxBodySize = 4096;
	inline constexpr uint32_t kDefaultMaxBodySize = 16384;
	inline constexpr uint32_t kLargeMessageMaxBodySize = 262144;

	/// Application-level message types (starting after Networking's system messages).
	/// Note: AuthRequest is sent with net::AUTHENTICATION so TCPServer's auth gate accepts it before login.
	enum class MsgType : uint32_t
	{
		// Auth
		AuthResult = net::SYSTEM_MESSAGES_END,
		Kicked,
		ChangePassword,
		ChangePasswordResult,

		// Lobby
		GetCatalog,
		Catalog,
		ListRooms,
		RoomList,
		RoomUpdated,
		RoomRemoved,
		CreateRoom,
		JoinRoom,
		Spectate,
		SetPerspective,
		LeaveRoom,
		RoomInfo,
		RoomError,

		// Game
		SubmitAction,
		ActionRejected,
		GameView,
		GameOver,
		Resign,
		ClockUpdate,

		// In-game requests
		OfferDraw,
		RequestTakeback,
		RespondToRequest,
		RequestState,
		OfferRematch,

		// Statistics
		GetStats,
		Stats
	};

	/// Lifecycle state of a lobby room.
	enum class RoomStatus : uint8_t
	{
		Waiting = 0,
		Playing = 1,
		Finished = 2
	};

	/// Whether a room's opponent is a human player or a server-side AI.
	enum class OpponentKind : uint8_t
	{
		Human = 0,
		Ai = 1
	};

	/// Kind of interactive in-game player request.
	enum class RequestKind : uint8_t
	{
		Draw = 0,
		Takeback = 1,
		Rematch = 2
	};

	/// Resolution state of an in-game request.
	enum class RequestStatus : uint8_t
	{
		Pending = 0,
		Accepted = 1,
		Declined = 2,
		Expired = 3
	};

	/// Optional chess clock settings (initialSeconds == 0 disables the clock).
	struct TimeControl
	{
		uint32_t initialSeconds = 0;
		uint32_t incrementSeconds = 0;

		bool operator==(const TimeControl& other) const;
	};

	/// Client -> Server login or registration payload (sent with net::AUTHENTICATION).
	struct AuthRequestMsg
	{
		uint32_t protocolVersion = kProtocolVersion;
		bool isRegister = false;
		std::string username;
		std::string password;
	};

	/// Server -> Client response to AuthRequestMsg.
	struct AuthResultMsg
	{
		bool success = false;
		std::string username;
		std::string errorMessage;
	};

	/// Server -> Client notice sent before disconnecting a superseded session.
	struct KickedMsg
	{
		std::string reason;
	};

	/// Client -> Server request to change the authenticated user's password.
	struct ChangePasswordMsg
	{
		std::string currentPassword;
		std::string newPassword;
	};

	/// Server -> Client response to ChangePasswordMsg.
	struct ChangePasswordResultMsg
	{
		bool success = false;
		std::string errorMessage;
	};

	/// Single game mode entry sent by the server to populate the client's Create Game dialog.
	struct CatalogEntry
	{
		uint16_t gameType = 0;
		uint16_t mode = 0;
		std::string gameName;
		std::string modeName;
		std::string description;
		uint8_t seatCount = 2;
		bool supportsAi = false;
		bool supportsClock = false;
		std::vector<std::string> seatLabels;
		std::vector<std::string> aiDifficultyLabels;
	};

	/// Finds a catalog entry matching (gameType, mode), or returns nullptr if not found.
	const CatalogEntry* findCatalogEntry(
		const std::vector<CatalogEntry>& entries,
		uint16_t gameType,
		uint16_t mode);

	/// Server -> Client list of all supported game modes.
	struct CatalogMsg
	{
		std::vector<CatalogEntry> entries;
	};

	/// Lobby summary of a single room.
	struct RoomSummary
	{
		uint32_t roomId = 0;
		uint16_t gameType = 0;
		uint16_t mode = 0;
		std::string hostUsername;
		std::vector<std::string> seats; // empty string = open seat, "AI" = bot
		uint8_t maxSeats = 2;
		uint16_t spectatorCount = 0;
		RoomStatus status = RoomStatus::Waiting;
		OpponentKind opponentKind = OpponentKind::Human;
		TimeControl timeControl;
	};

	/// Server -> Client full room list for the server browser.
	struct RoomListMsg
	{
		std::vector<RoomSummary> rooms;
	};

	/// Server -> Client notification that a room was closed/deleted.
	struct RoomRemovedMsg
	{
		uint32_t roomId = 0;
	};

	/// Client -> Server request to create a new room.
	struct CreateRoomMsg
	{
		uint16_t gameType = 0;
		uint16_t mode = 0;
		OpponentKind opponentKind = OpponentKind::Human;
		int8_t preferredSeat = -1; // -1 = auto/host default, 0..N = specific side
		uint8_t aiDifficulty = 0;  // 0 = default
		TimeControl timeControl;
	};

	/// Generic payload carrying only a roomId (JoinRoom, Spectate, LeaveRoom, Resign, OfferDraw, RequestTakeback, OfferRematch).
	struct RoomIdMsg
	{
		uint32_t roomId = 0;
	};

	/// Client -> Server spectator perspective selection (-1 = omniscient, 0..N = seat).
	struct SetPerspectiveMsg
	{
		uint32_t roomId = 0;
		int8_t seatIndex = -1;
	};

	/// Server -> Client confirmation/update of room membership (assignedSeat = -1 for spectators).
	struct RoomInfoMsg
	{
		RoomSummary summary;
		int8_t assignedSeat = -1;
		bool isSpectator = false;
	};

	/// Server -> Client error response for a room-related request.
	struct RoomErrorMsg
	{
		uint32_t roomId = 0;
		std::string errorMessage;
	};

	/// Client -> Server opaque game action payload.
	struct SubmitActionMsg
	{
		uint32_t roomId = 0;
		std::vector<uint8_t> actionData;
	};

	/// Server -> Client rejection of an illegal or out-of-turn action.
	struct ActionRejectedMsg
	{
		uint32_t roomId = 0;
		std::string reason;
	};

	/// Server -> Client perspective-filtered opaque game view snapshot.
	struct GameViewMsg
	{
		uint32_t roomId = 0;
		uint16_t gameType = 0;
		uint16_t mode = 0;
		std::vector<uint8_t> viewData;
	};

	/// Server -> Client game result notification (winnerSeat = -1 for draw).
	struct GameOverMsg
	{
		uint32_t roomId = 0;
		int8_t winnerSeat = -1;
		uint8_t endReason = 0;
	};

	/// Server -> Client authoritative clock snapshot (milliseconds remaining per seat; activeSeat = -1 if paused).
	struct ClockUpdateMsg
	{
		uint32_t roomId = 0;
		std::vector<uint32_t> remainingMs;
		int8_t activeSeat = -1;
	};

	/// Client -> Server acceptance or decline of a pending Draw / Takeback / Rematch request.
	struct RespondToRequestMsg
	{
		uint32_t roomId = 0;
		RequestKind kind = RequestKind::Draw;
		bool accept = false;
	};

	/// Server -> Client broadcast of a request's current status.
	struct RequestStateMsg
	{
		uint32_t roomId = 0;
		RequestKind kind = RequestKind::Draw;
		RequestStatus status = RequestStatus::Pending;
		std::string requesterUsername;
	};

	/// Client -> Server statistics query (empty opponentUsername = all stats; non-empty = filter head-to-head).
	struct GetStatsMsg
	{
		std::string opponentUsername;
	};

	/// Aggregate win/loss/draw totals for one (gameType, mode, opponentKind) tuple.
	struct StatsEntry
	{
		uint16_t gameType = 0;
		uint16_t mode = 0;
		OpponentKind opponentKind = OpponentKind::Human;
		uint32_t wins = 0;
		uint32_t losses = 0;
		uint32_t draws = 0;
	};

	/// Head-to-head win/loss/draw totals against a specific player for one (gameType, mode).
	struct HeadToHeadEntry
	{
		std::string opponentUsername;
		uint16_t gameType = 0;
		uint16_t mode = 0;
		uint32_t wins = 0;
		uint32_t losses = 0;
		uint32_t draws = 0;
	};

	/// Server -> Client statistics response containing overall and head-to-head records.
	struct StatsMsg
	{
		std::string username;
		std::vector<StatsEntry> overall;
		std::vector<HeadToHeadEntry> headToHead;
	};

	// --- Serialization ---

	void serialize(const AuthRequestMsg& msg, net::DataBuffer& buf);
	void serialize(const AuthResultMsg& msg, net::DataBuffer& buf);
	void serialize(const KickedMsg& msg, net::DataBuffer& buf);
	void serialize(const ChangePasswordMsg& msg, net::DataBuffer& buf);
	void serialize(const ChangePasswordResultMsg& msg, net::DataBuffer& buf);
	void serialize(const CatalogMsg& msg, net::DataBuffer& buf);
	void serialize(const RoomSummary& summary, net::DataBuffer& buf);
	void serialize(const RoomListMsg& msg, net::DataBuffer& buf);
	void serialize(const RoomRemovedMsg& msg, net::DataBuffer& buf);
	void serialize(const CreateRoomMsg& msg, net::DataBuffer& buf);
	void serialize(const RoomIdMsg& msg, net::DataBuffer& buf);
	void serialize(const SetPerspectiveMsg& msg, net::DataBuffer& buf);
	void serialize(const RoomInfoMsg& msg, net::DataBuffer& buf);
	void serialize(const RoomErrorMsg& msg, net::DataBuffer& buf);
	void serialize(const SubmitActionMsg& msg, net::DataBuffer& buf);
	void serialize(const ActionRejectedMsg& msg, net::DataBuffer& buf);
	void serialize(const GameViewMsg& msg, net::DataBuffer& buf);
	void serialize(const GameOverMsg& msg, net::DataBuffer& buf);
	void serialize(const ClockUpdateMsg& msg, net::DataBuffer& buf);
	void serialize(const RespondToRequestMsg& msg, net::DataBuffer& buf);
	void serialize(const RequestStateMsg& msg, net::DataBuffer& buf);
	void serialize(const GetStatsMsg& msg, net::DataBuffer& buf);
	void serialize(const StatsMsg& msg, net::DataBuffer& buf);

	// --- Deserialization (returns false on malformed or truncated data) ---

	bool deserialize(net::DataBuffer& buf, AuthRequestMsg& out);
	bool deserialize(net::DataBuffer& buf, AuthResultMsg& out);
	bool deserialize(net::DataBuffer& buf, KickedMsg& out);
	bool deserialize(net::DataBuffer& buf, ChangePasswordMsg& out);
	bool deserialize(net::DataBuffer& buf, ChangePasswordResultMsg& out);
	bool deserialize(net::DataBuffer& buf, CatalogMsg& out);
	bool deserialize(net::DataBuffer& buf, RoomSummary& out);
	bool deserialize(net::DataBuffer& buf, RoomListMsg& out);
	bool deserialize(net::DataBuffer& buf, RoomRemovedMsg& out);
	bool deserialize(net::DataBuffer& buf, CreateRoomMsg& out);
	bool deserialize(net::DataBuffer& buf, RoomIdMsg& out);
	bool deserialize(net::DataBuffer& buf, SetPerspectiveMsg& out);
	bool deserialize(net::DataBuffer& buf, RoomInfoMsg& out);
	bool deserialize(net::DataBuffer& buf, RoomErrorMsg& out);
	bool deserialize(net::DataBuffer& buf, SubmitActionMsg& out);
	bool deserialize(net::DataBuffer& buf, ActionRejectedMsg& out);
	bool deserialize(net::DataBuffer& buf, GameViewMsg& out);
	bool deserialize(net::DataBuffer& buf, GameOverMsg& out);
	bool deserialize(net::DataBuffer& buf, ClockUpdateMsg& out);
	bool deserialize(net::DataBuffer& buf, RespondToRequestMsg& out);
	bool deserialize(net::DataBuffer& buf, RequestStateMsg& out);
	bool deserialize(net::DataBuffer& buf, GetStatsMsg& out);
	bool deserialize(net::DataBuffer& buf, StatsMsg& out);

	/// Helper to construct a net::Message with a typed payload.
	template <typename Payload>
	std::shared_ptr<net::Message> makeProtocolMessage(uint32_t toId, MsgType type, const Payload& payload)
	{
		net::DataBuffer buf;
		serialize(payload, buf);

		return std::make_shared<net::Message>(toId, static_cast<uint32_t>(type), buf);
	}

	/// Helper to construct an empty-body net::Message (e.g. GetCatalog, ListRooms).
	std::shared_ptr<net::Message> makeEmptyProtocolMessage(uint32_t toId, MsgType type);

	/// Applies consistent default and per-message-type body size limits to TCPServer / TCPClient.
	void configureServerMessageLimits(net::TCPServer& server);
	void configureClientMessageLimits(net::TCPClient& client);
} // namespace Games
