#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "GameCore/Chess/Board.hpp"
#include "GameCore/Chess/GameLogic.hpp"
#include "GameCore/IGame.hpp"

namespace GameCore
{
	/// Playable Chess variants.
	enum class ChessMode : uint16_t
	{
		Normal = 0,
		Swap = 1,
		Trap = 2,
		FogOfWar = 3,
		Blindfold = 4,
		BlindfoldForgiving = 5,
		DarkChess = 6
	};

	inline constexpr GameModeId kChessNormalMode{ GameType::Chess, static_cast<uint16_t>(ChessMode::Normal) };
	inline constexpr GameModeId kChessSwapMode{ GameType::Chess, static_cast<uint16_t>(ChessMode::Swap) };
	inline constexpr GameModeId kChessTrapMode{ GameType::Chess, static_cast<uint16_t>(ChessMode::Trap) };
	inline constexpr GameModeId kChessFogOfWarMode{ GameType::Chess, static_cast<uint16_t>(ChessMode::FogOfWar) };
	inline constexpr GameModeId kChessBlindfoldMode{ GameType::Chess, static_cast<uint16_t>(ChessMode::Blindfold) };
	inline constexpr GameModeId kChessBlindfoldForgivingMode{ GameType::Chess, static_cast<uint16_t>(ChessMode::BlindfoldForgiving) };
	inline constexpr GameModeId kChessDarkChessMode{ GameType::Chess, static_cast<uint16_t>(ChessMode::DarkChess) };

	/// Discriminator for ChessAction payloads.
	enum class ChessActionKind : uint8_t
	{
		Move = 0,
		Swap = 1,
		PlaceBomb = 2,
		RemoveBomb = 3,
		ConfirmSetup = 4,
		RequestPeek = 5,
		AcceptPeek = 6,
		DeclinePeek = 7
	};

	/// Current phase of a Chess game (Setup is used by Trap Chess for bomb placement).
	enum class ChessPhase : uint8_t
	{
		Setup = 0,
		Playing = 1
	};

	/// Client-to-server action payload for all Chess modes.
	struct ChessAction
	{
		ChessActionKind kind = ChessActionKind::Move;
		uint8_t fromX = 0;
		uint8_t fromY = 0;
		uint8_t toX = 0;
		uint8_t toY = 0;
		char promotionPiece = '\0'; // '\0' if not a promotion, else 'q', 'r', 'b', 'n'

		static ChessAction makeMove(int fx, int fy, int tx, int ty, char promo = '\0');
		static ChessAction makeSwap(int fx, int fy, int tx, int ty, char promo = '\0');
		static ChessAction placeBomb(int x, int y);
		static ChessAction removeBomb(int x, int y);
		static ChessAction confirmSetup();
		static ChessAction requestPeek();
		static ChessAction acceptPeek();
		static ChessAction declinePeek();

		void write(BinaryWriter& out) const;
		static bool read(BinaryReader& in, ChessAction& out);
	};

	/// Server-to-client state snapshot for rendering Chess (filtered for Fog of War / Trap perspectives).
	struct ChessView
	{
		ChessMode mode = ChessMode::Normal;
		ChessPhase phase = ChessPhase::Playing;
		int8_t currentSeat = 0;
		std::array<char, 64> pieces = {};       // index = y * 8 + x; '\0' = empty or hidden
		std::array<uint8_t, 64> visible = {};   // index = y * 8 + x; 1 = visible, 0 = fogged
		std::vector<chess::Position> bombs;
		std::array<uint8_t, 2> setupReady = {};
		uint8_t maxBombs = 0;
		int8_t lastMoveFromX = -1;
		int8_t lastMoveFromY = -1;
		int8_t lastMoveToX = -1;
		int8_t lastMoveToY = -1;
		int8_t lastExplosionX = -1;
		int8_t lastExplosionY = -1;
		int8_t inCheckSeat = -1;
		uint8_t castlingMask = 0; // bit 0=K, 1=Q, 2=k, 3=q
		int8_t enPassantX = -1;
		int8_t enPassantY = -1;
		uint8_t boardRevealed = 0;     // Blindfold modes: 1 while peek is active until next ply
		int8_t peekRequesterSeat = -1; // Blindfold modes: seat requesting peek, or -1 if none
		uint8_t lastMoveDiscarded = 0; // BlindfoldForgiving: 1 if lastMove was invalid and skipped
		uint8_t lastMoveCaptured = 0;  // 1 if the last move captured a piece (masked if hidden in fog)
		uint16_t ply = 0;              // Total half-moves played so far (used for sound/change detection)
		std::optional<GameResult> result;

		void write(BinaryWriter& out) const;
		static bool read(BinaryReader& in, ChessView& out);
		/// Reconstructs a chess::Board from the visible pieces, castling rights, and en passant square (for client move highlights).
		chess::Board toBoard() const;
	};

	/// IGame implementation for Normal, Swap, Trap, and Fog of War Chess (seat 0 = White, seat 1 = Black).
	class ChessGame : public IGame
	{
	public:
		static constexpr int kMaxBombsPerPlayer = 3;

		explicit ChessGame(ChessMode mode, const std::string& initialFen = chess::kDefaultStartFen);

		GameModeId modeId() const override;
		std::unique_ptr<IGame> clone() const override;
		int seatCount() const override;
		int currentSeat() const override;
		bool applyAction(int seat, BinaryReader& action) override;
		bool isMetaAction(const std::vector<uint8_t>& actionData) const override;
		void writeView(Perspective who, BinaryWriter& out) const override;
		std::optional<GameResult> result() const override;
		void forfeit(int seat, EndReason reason = EndReason::Resign) override;
		void agreeDraw() override;

		ChessMode mode() const;
		ChessPhase phase() const;
		const chess::Board& board() const;
		std::string fenString() const;
		std::vector<chess::Position> legalDestinations(const chess::Position& from) const;

		static bool isBlindfoldMode(ChessMode mode);
		static bool isFogStyleMode(ChessMode mode);
		static chess::PieceColor seatToColor(int seat);
		static int colorToSeat(chess::PieceColor color);
		static std::vector<chess::Position> legalDestinations(
			ChessMode mode,
			const chess::Board& board,
			chess::PieceColor player,
			const chess::Position& from);

	private:
		using BombGrid = std::array<std::array<bool, chess::kBoardHeight>, chess::kBoardWidth>;

		bool applySetupAction(int seat, const ChessAction& act);
		bool applyPeekAction(int seat, const ChessAction& act);
		bool applyPlayAction(int seat, const ChessAction& act);
		bool isMoveLegalForMode(const chess::Move& move, chess::PieceColor color) const;
		bool isSwapLegal(const chess::Move& move, chess::PieceColor color) const;
		bool hasAnyLegalMove(chess::PieceColor color) const;
		void evaluateGameEnd();

		static int countBombs(const BombGrid& grid);
		static void collectBombs(const BombGrid& grid, std::vector<chess::Position>& out);
		static std::array<uint8_t, 64> computeFogVisibility(const chess::Board& board, chess::PieceColor color);
		static std::array<uint8_t, 64> computeMoveVisibility(const chess::Board& board, chess::PieceColor color);
		static bool isValidPromotionChar(char c);
		static char normalizePromotionChar(char c, chess::PieceColor color);

		ChessMode m_mode = ChessMode::Normal;
		ChessPhase m_phase = ChessPhase::Playing;
		chess::Board m_board;
		int m_currentSeat = 0;
		std::array<BombGrid, 2> m_bombs = {};
		std::array<bool, 2> m_setupReady = {};
		std::optional<chess::Move> m_lastMove;
		bool m_lastMoveDiscarded = false;
		bool m_lastMoveCaptured = false;
		uint16_t m_ply = 0;
		bool m_boardRevealed = false;
		int m_peekRequesterSeat = -1;
		std::optional<chess::Position> m_lastExplosion;
		std::optional<GameResult> m_result;
	};
} // namespace GameCore
