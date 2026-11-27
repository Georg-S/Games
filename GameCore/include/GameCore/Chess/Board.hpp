#pragma once

#include <array>
#include <memory>
#include <string>

#include "GameCore/Chess/Pieces/Piece.hpp"
#include "GameCore/Chess/Utility.hpp"

namespace GameCore::chess
{
	inline constexpr int kBoardWidth = 8;
	inline constexpr int kBoardHeight = 8;

	/// 8x8 chess board storing pieces, castling rights, and en passant state (FEN-compatible).
	class Board
	{
	public:
		Board() = default;
		explicit Board(const std::string& fenString);
		Board(const Board& other);
		Board& operator=(const Board& other);
		Board(Board&&) noexcept = default;
		Board& operator=(Board&&) noexcept = default;

		void loadBoardStateFromFenString(const std::string& fenString);
		void movePiece(const Move& move);
		std::string getFenString(PieceColor currentPlayer) const;
		const Piece* operator[](const Position& pos) const;
		bool hasSameColor(PieceColor color, const Position& pos) const;
		bool enPassantPossible(const Position& position) const;
		bool castlingPossible(const Position& position) const;
		bool isOccupied(const Position& position) const;
		Board getDeepCopy() const;
		void resetCastlingPossibility(const Move& move);
		void resetCastlingPossibility(const Position& position);
		void resetEnPassantPossibility();
		void setEnPassantPossibility(const Position& position);
		void removePiece(const Position& position);
		void replacePiece(const Position& position, char fenCharacter);
		void swapPieces(const Move& move);

	private:
		std::string getPiecesFenString() const;
		std::string getCastlingFenString() const;
		std::string getEnPassantFenString() const;
		void setPiecesFromFenString(const std::string& piecesFen);
		void setCastlingFromFenString(const std::string& castlingFen);
		void setEnPassantFromFenString(const std::string& enPassantFen);
		static std::unique_ptr<Piece> createPieceFromFenCharacter(char fenCharacter);

		std::array<std::array<std::unique_ptr<Piece>, kBoardHeight>, kBoardWidth> m_board;
		std::array<std::array<bool, kBoardHeight>, kBoardWidth> m_castlingPossible = {};
		std::array<std::array<bool, kBoardHeight>, kBoardWidth> m_enPassantPossible = {};
	};
} // namespace GameCore::chess
