#pragma once

#include <cstdint>
#include <memory>

#include "GameCore/Chess/Utility.hpp"

namespace GameCore::chess
{
	class Board;

	/// Chess piece side.
	enum class PieceColor : uint8_t
	{
		WHITE = 0,
		BLACK = 1,
		NONE = 2
	};

	/// Abstract base class for all chess pieces.
	class Piece
	{
	public:
		explicit Piece(PieceColor color);
		virtual ~Piece() = default;

		virtual char getFenCharacter() const = 0;
		virtual bool movePossible(const Board& board, const Move& move) const = 0;
		virtual std::unique_ptr<Piece> getDeepCopy() const = 0;
		virtual void makeMove(Board* inOutBoard, const Move& move) const;
		PieceColor getColor() const;

	protected:
		char getFenPieceCharacter(char character) const;

		PieceColor m_pieceColor = PieceColor::NONE;
	};
} // namespace GameCore::chess
