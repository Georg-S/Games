#pragma once

#include "GameCore/Chess/Pieces/Piece.hpp"

namespace GameCore::chess
{
	/// Pawn piece with single/double advance, diagonal capture, and en passant.
	class Pawn : public Piece
	{
	public:
		explicit Pawn(PieceColor color);

		char getFenCharacter() const override;
		bool movePossible(const Board& board, const Move& move) const override;
		std::unique_ptr<Piece> getDeepCopy() const override;
		void makeMove(Board* inOutBoard, const Move& move) const override;

	private:
		bool movePossible(const Board& board, const Move& move, int allowedYDirection, int twoMovesRow) const;
	};

	/// Rook piece moving orthogonally.
	class Rook : public Piece
	{
	public:
		explicit Rook(PieceColor color);

		char getFenCharacter() const override;
		bool movePossible(const Board& board, const Move& move) const override;
		std::unique_ptr<Piece> getDeepCopy() const override;
	};

	/// Knight piece moving in an L-shape.
	class Knight : public Piece
	{
	public:
		explicit Knight(PieceColor color);

		char getFenCharacter() const override;
		bool movePossible(const Board& board, const Move& move) const override;
		std::unique_ptr<Piece> getDeepCopy() const override;
	};

	/// Bishop piece moving diagonally.
	class Bishop : public Piece
	{
	public:
		explicit Bishop(PieceColor color);

		char getFenCharacter() const override;
		bool movePossible(const Board& board, const Move& move) const override;
		std::unique_ptr<Piece> getDeepCopy() const override;
	};

	/// Queen piece moving orthogonally or diagonally.
	class Queen : public Piece
	{
	public:
		explicit Queen(PieceColor color);

		char getFenCharacter() const override;
		bool movePossible(const Board& board, const Move& move) const override;
		std::unique_ptr<Piece> getDeepCopy() const override;
	};

	/// King piece supporting 1-square moves and castling.
	class King : public Piece
	{
	public:
		explicit King(PieceColor color);

		char getFenCharacter() const override;
		bool movePossible(const Board& board, const Move& move) const override;
		std::unique_ptr<Piece> getDeepCopy() const override;
		void makeMove(Board* inOutBoard, const Move& move) const override;
	};
} // namespace GameCore::chess
