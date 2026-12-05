#include "GameCore/Chess/ChessGame.hpp"

#include <cctype>

namespace GameCore
{
	static bool isFogMoveLegal(const chess::Board& board, const chess::Move& move, chess::PieceColor color)
	{
		if (!chess::isMoveInBoardRange(move) || move.from == move.to)
			return false;

		const chess::Piece* piece = board[move.from];
		if (!piece || piece->getColor() != color)
			return false;

		if (board.hasSameColor(color, move.to))
			return false;

		if (piece->movePossible(board, move))
			return true;

		// In Fog of War, castling does not check for check
		return chess::isCastlingPossible(board, move, false);
	}

	static bool isSwapMovePossibleStatic(const chess::Board& board, const chess::Move& move, chess::PieceColor color)
	{
		if (!chess::isMoveInBoardRange(move) || move.from == move.to)
			return false;

		const chess::Piece* fromPiece = board[move.from];
		const chess::Piece* toPiece = board[move.to];
		if (!fromPiece || !toPiece)
			return false;

		if (fromPiece->getColor() != color || toPiece->getColor() != color)
			return false;

		chess::Board copyBoard = board.getDeepCopy();
		copyBoard.swapPieces(move);

		return !chess::isCheck(copyBoard, color);
	}

	static void moveBomb(std::array<std::array<bool, chess::kBoardHeight>, chess::kBoardWidth>& bombs, const chess::Move& move)
	{
		bombs[move.to.x][move.to.y] = bombs[move.from.x][move.from.y];
		bombs[move.from.x][move.from.y] = false;
	}

	// --- ChessAction ---

	ChessAction ChessAction::makeMove(int fx, int fy, int tx, int ty, char promo)
	{
		return ChessAction{
			ChessActionKind::Move,
			static_cast<uint8_t>(fx),
			static_cast<uint8_t>(fy),
			static_cast<uint8_t>(tx),
			static_cast<uint8_t>(ty),
			promo
		};
	}

	ChessAction ChessAction::makeSwap(int fx, int fy, int tx, int ty, char promo)
	{
		return ChessAction{
			ChessActionKind::Swap,
			static_cast<uint8_t>(fx),
			static_cast<uint8_t>(fy),
			static_cast<uint8_t>(tx),
			static_cast<uint8_t>(ty),
			promo
		};
	}

	ChessAction ChessAction::placeBomb(int x, int y)
	{
		return ChessAction{ ChessActionKind::PlaceBomb, static_cast<uint8_t>(x), static_cast<uint8_t>(y), 0, 0, '\0' };
	}

	ChessAction ChessAction::removeBomb(int x, int y)
	{
		return ChessAction{ ChessActionKind::RemoveBomb, static_cast<uint8_t>(x), static_cast<uint8_t>(y), 0, 0, '\0' };
	}

	ChessAction ChessAction::confirmSetup()
	{
		return ChessAction{ ChessActionKind::ConfirmSetup, 0, 0, 0, 0, '\0' };
	}

	ChessAction ChessAction::requestPeek()
	{
		return ChessAction{ ChessActionKind::RequestPeek, 0, 0, 0, 0, '\0' };
	}

	ChessAction ChessAction::acceptPeek()
	{
		return ChessAction{ ChessActionKind::AcceptPeek, 0, 0, 0, 0, '\0' };
	}

	ChessAction ChessAction::declinePeek()
	{
		return ChessAction{ ChessActionKind::DeclinePeek, 0, 0, 0, 0, '\0' };
	}

	void ChessAction::write(BinaryWriter& out) const
	{
		out.write(static_cast<uint8_t>(kind));
		switch (kind)
		{
		case ChessActionKind::Move:
		case ChessActionKind::Swap:
			out.write(fromX);
			out.write(fromY);
			out.write(toX);
			out.write(toY);
			out.write(promotionPiece);
			break;
		case ChessActionKind::PlaceBomb:
		case ChessActionKind::RemoveBomb:
			out.write(fromX);
			out.write(fromY);
			break;
		case ChessActionKind::ConfirmSetup:
		case ChessActionKind::RequestPeek:
		case ChessActionKind::AcceptPeek:
		case ChessActionKind::DeclinePeek:
			break;
		}
	}

	bool ChessAction::read(BinaryReader& in, ChessAction& out)
	{
		uint8_t rawKind = 0;
		if (!in.read(rawKind) || rawKind > static_cast<uint8_t>(ChessActionKind::DeclinePeek))
			return false;

		out = {};
		out.kind = static_cast<ChessActionKind>(rawKind);
		switch (out.kind)
		{
		case ChessActionKind::Move:
		case ChessActionKind::Swap:
			return in.read(out.fromX)
				&& in.read(out.fromY)
				&& in.read(out.toX)
				&& in.read(out.toY)
				&& in.read(out.promotionPiece)
				&& in.atEnd();
		case ChessActionKind::PlaceBomb:
		case ChessActionKind::RemoveBomb:
			return in.read(out.fromX)
				&& in.read(out.fromY)
				&& in.atEnd();
		case ChessActionKind::ConfirmSetup:
		case ChessActionKind::RequestPeek:
		case ChessActionKind::AcceptPeek:
		case ChessActionKind::DeclinePeek:
			return in.atEnd();
		}

		return false;
	}

	// --- ChessView ---

	void ChessView::write(BinaryWriter& out) const
	{
		out.write(static_cast<uint16_t>(mode));
		out.write(static_cast<uint8_t>(phase));
		out.write(currentSeat);
		out.writeBytes(reinterpret_cast<const uint8_t*>(pieces.data()), pieces.size());
		out.writeBytes(visible.data(), visible.size());

		const uint8_t bombCount = static_cast<uint8_t>(bombs.size());
		out.write(bombCount);
		for (const auto& pos : bombs)
		{
			out.write(static_cast<uint8_t>(pos.x));
			out.write(static_cast<uint8_t>(pos.y));
		}

		out.write(setupReady[0]);
		out.write(setupReady[1]);
		out.write(maxBombs);
		out.write(lastMoveFromX);
		out.write(lastMoveFromY);
		out.write(lastMoveToX);
		out.write(lastMoveToY);
		out.write(lastExplosionX);
		out.write(lastExplosionY);
		out.write(inCheckSeat);
		out.write(castlingMask);
		out.write(enPassantX);
		out.write(enPassantY);
		out.write(boardRevealed);
		out.write(peekRequesterSeat);
		out.write(lastMoveDiscarded);
		out.write(lastMoveCaptured);
		out.write(ply);
		writeOptionalResult(result, out);
	}

	bool ChessView::read(BinaryReader& in, ChessView& out)
	{
		uint16_t rawMode = 0;
		uint8_t rawPhase = 0;
		if (!in.read(rawMode) || !in.read(rawPhase) || !in.read(out.currentSeat))
			return false;

		out.mode = static_cast<ChessMode>(rawMode);
		out.phase = static_cast<ChessPhase>(rawPhase);

		if (!in.readBytes(reinterpret_cast<uint8_t*>(out.pieces.data()), out.pieces.size()))
			return false;
		if (!in.readBytes(out.visible.data(), out.visible.size()))
			return false;

		uint8_t bombCount = 0;
		if (!in.read(bombCount) || bombCount > 64)
			return false;

		out.bombs.clear();
		out.bombs.reserve(bombCount);
		for (uint8_t i = 0; i < bombCount; ++i)
		{
			uint8_t bx = 0;
			uint8_t by = 0;
			if (!in.read(bx) || !in.read(by))
				return false;
			out.bombs.push_back({ static_cast<int>(bx), static_cast<int>(by) });
		}

		return in.read(out.setupReady[0])
			&& in.read(out.setupReady[1])
			&& in.read(out.maxBombs)
			&& in.read(out.lastMoveFromX)
			&& in.read(out.lastMoveFromY)
			&& in.read(out.lastMoveToX)
			&& in.read(out.lastMoveToY)
			&& in.read(out.lastExplosionX)
			&& in.read(out.lastExplosionY)
			&& in.read(out.inCheckSeat)
			&& in.read(out.castlingMask)
			&& in.read(out.enPassantX)
			&& in.read(out.enPassantY)
			&& in.read(out.boardRevealed)
			&& in.read(out.peekRequesterSeat)
			&& in.read(out.lastMoveDiscarded)
			&& in.read(out.lastMoveCaptured)
			&& in.read(out.ply)
			&& readOptionalResult(in, out.result);
	}

	chess::Board ChessView::toBoard() const
	{
		std::string piecesFen;
		for (int y = 0; y < chess::kBoardHeight; ++y)
		{
			int emptyCount = 0;
			for (int x = 0; x < chess::kBoardWidth; ++x)
			{
				const char c = pieces[static_cast<size_t>(y * chess::kBoardWidth + x)];
				if (c != '\0')
				{
					if (emptyCount > 0)
					{
						piecesFen += std::to_string(emptyCount);
						emptyCount = 0;
					}
					piecesFen += c;
				}
				else
				{
					++emptyCount;
				}
			}
			if (emptyCount > 0)
				piecesFen += std::to_string(emptyCount);
			if (y < chess::kBoardHeight - 1)
				piecesFen += '/';
		}

		std::string castlingFen;
		if (castlingMask & 0x01) castlingFen += 'K';
		if (castlingMask & 0x02) castlingFen += 'Q';
		if (castlingMask & 0x04) castlingFen += 'k';
		if (castlingMask & 0x08) castlingFen += 'q';
		if (castlingFen.empty())
			castlingFen = "-";

		std::string epFen = "-";
		if (enPassantX >= 0 && enPassantX < 8 && enPassantY >= 0 && enPassantY < 8)
			epFen = chess::toChessPositionString({ enPassantX, enPassantY });

		const std::string side = (currentSeat == 1) ? "b" : "w";

		return chess::Board(piecesFen + " " + side + " " + castlingFen + " " + epFen);
	}

	// --- ChessGame ---

	ChessGame::ChessGame(ChessMode mode, const std::string& initialFen)
		: m_mode(mode)
		, m_phase(mode == ChessMode::Trap ? ChessPhase::Setup : ChessPhase::Playing)
		, m_board(initialFen)
	{
		const auto parts = chess::stringSplit(initialFen, " ");
		if (parts.size() >= 2 && parts[1] == "b")
			m_currentSeat = 1;
		else
			m_currentSeat = 0;
	}

	GameModeId ChessGame::modeId() const
	{
		return GameModeId{ GameType::Chess, static_cast<uint16_t>(m_mode) };
	}

	std::unique_ptr<IGame> ChessGame::clone() const
	{
		return std::make_unique<ChessGame>(*this);
	}

	int ChessGame::seatCount() const
	{
		return 2;
	}

	std::optional<GameResult> ChessGame::result() const
	{
		return m_result;
	}

	ChessMode ChessGame::mode() const
	{
		return m_mode;
	}

	ChessPhase ChessGame::phase() const
	{
		return m_phase;
	}

	const chess::Board& ChessGame::board() const
	{
		return m_board;
	}

	int ChessGame::currentSeat() const
	{
		if (m_result.has_value())
			return kNoSeat;
		if (m_phase == ChessPhase::Setup)
			return kAnySeat;

		return m_currentSeat;
	}

	bool ChessGame::isBlindfoldMode(ChessMode mode)
	{
		return mode == ChessMode::Blindfold || mode == ChessMode::BlindfoldForgiving;
	}

	bool ChessGame::isFogStyleMode(ChessMode mode)
	{
		return mode == ChessMode::FogOfWar || mode == ChessMode::DarkChess;
	}

	chess::PieceColor ChessGame::seatToColor(int seat)
	{
		return (seat == 0) ? chess::PieceColor::WHITE : chess::PieceColor::BLACK;
	}

	int ChessGame::colorToSeat(chess::PieceColor color)
	{
		return (color == chess::PieceColor::WHITE) ? 0 : 1;
	}

	std::string ChessGame::fenString() const
	{
		return m_board.getFenString(seatToColor(m_currentSeat));
	}

	bool ChessGame::isMetaAction(const std::vector<uint8_t>& actionData) const
	{
		BinaryReader reader(actionData);
		ChessAction act;
		if (!ChessAction::read(reader, act))
			return false;

		return act.kind == ChessActionKind::RequestPeek
			|| act.kind == ChessActionKind::AcceptPeek
			|| act.kind == ChessActionKind::DeclinePeek;
	}

	bool ChessGame::applyAction(int seat, BinaryReader& action)
	{
		if (m_result.has_value() || (seat != 0 && seat != 1))
			return false;

		ChessAction act;
		if (!ChessAction::read(action, act))
			return false;

		if (act.kind == ChessActionKind::RequestPeek
			|| act.kind == ChessActionKind::AcceptPeek
			|| act.kind == ChessActionKind::DeclinePeek)
		{
			return applyPeekAction(seat, act);
		}

		if (m_phase == ChessPhase::Setup)
			return applySetupAction(seat, act);

		return applyPlayAction(seat, act);
	}

	bool ChessGame::applyPeekAction(int seat, const ChessAction& act)
	{
		if (!isBlindfoldMode(m_mode) || m_phase != ChessPhase::Playing || m_result.has_value())
			return false;

		if (act.kind == ChessActionKind::RequestPeek)
		{
			if (m_boardRevealed || m_peekRequesterSeat >= 0)
				return false;

			m_peekRequesterSeat = seat;

			return true;
		}

		if (act.kind == ChessActionKind::AcceptPeek)
		{
			if (m_peekRequesterSeat < 0 || m_peekRequesterSeat == seat)
				return false;

			m_peekRequesterSeat = -1;
			m_boardRevealed = true;

			return true;
		}

		if (act.kind == ChessActionKind::DeclinePeek)
		{
			if (m_peekRequesterSeat < 0 || m_peekRequesterSeat == seat)
				return false;

			m_peekRequesterSeat = -1;

			return true;
		}

		return false;
	}

	bool ChessGame::applySetupAction(int seat, const ChessAction& act)
	{
		if (m_mode != ChessMode::Trap || m_setupReady[seat])
			return false;

		const chess::PieceColor color = seatToColor(seat);
		auto& seatBombs = m_bombs[seat];

		if (act.kind == ChessActionKind::PlaceBomb)
		{
			const chess::Position pos{ static_cast<int>(act.fromX), static_cast<int>(act.fromY) };
			if (!chess::isIndexInsideBoardBoundaries(pos))
				return false;

			const chess::Piece* piece = m_board[pos];
			if (!piece || piece->getColor() != color)
				return false;

			if (seatBombs[pos.x][pos.y] || countBombs(seatBombs) >= kMaxBombsPerPlayer)
				return false;

			seatBombs[pos.x][pos.y] = true;

			return true;
		}

		if (act.kind == ChessActionKind::RemoveBomb)
		{
			const chess::Position pos{ static_cast<int>(act.fromX), static_cast<int>(act.fromY) };
			if (!chess::isIndexInsideBoardBoundaries(pos) || !seatBombs[pos.x][pos.y])
				return false;

			seatBombs[pos.x][pos.y] = false;

			return true;
		}

		if (act.kind == ChessActionKind::ConfirmSetup)
		{
			if (countBombs(seatBombs) != kMaxBombsPerPlayer)
				return false;

			m_setupReady[seat] = true;
			if (m_setupReady[0] && m_setupReady[1])
				m_phase = ChessPhase::Playing;

			return true;
		}

		return false;
	}

	bool ChessGame::applyPlayAction(int seat, const ChessAction& act)
	{
		if (seat != m_currentSeat)
			return false;

		const chess::PieceColor color = seatToColor(seat);
		const chess::Move move{
			{ static_cast<int>(act.fromX), static_cast<int>(act.fromY) },
			{ static_cast<int>(act.toX), static_cast<int>(act.toY) }
		};

		if (act.kind == ChessActionKind::Swap)
		{
			if (m_mode != ChessMode::Swap || !isSwapLegal(move, color))
				return false;

			// Test whether swapping puts a pawn on its promotion rank
			chess::Board testBoard = m_board.getDeepCopy();
			testBoard.swapPieces(move);
			const auto promoPos = chess::getPromotionPawnPosition(testBoard);
			if (promoPos.has_value())
			{
				if (!isValidPromotionChar(act.promotionPiece))
					return false;
			}
			else if (act.promotionPiece != '\0')
			{
				return false;
			}

			m_board.swapPieces(move);
			m_board.resetEnPassantPossibility();
			m_board.resetCastlingPossibility(move);
			if (promoPos.has_value())
				m_board.replacePiece(*promoPos, normalizePromotionChar(act.promotionPiece, color));

			m_lastMove = move;
			m_lastMoveDiscarded = false;
			m_lastMoveCaptured = false;
			++m_ply;
			m_lastExplosion = std::nullopt;
			m_currentSeat = 1 - m_currentSeat;
			evaluateGameEnd();

			return true;
		}

		if (act.kind != ChessActionKind::Move)
			return false;

		if (!chess::isMoveInBoardRange(move))
			return false;

		if (!isMoveLegalForMode(move, color))
		{
			// In Blindfold (Forgiving), invalid moves are discarded and immediately pass the turn
			if (m_mode == ChessMode::BlindfoldForgiving)
			{
				m_board.resetEnPassantPossibility();
				m_lastMove = move;
				m_lastMoveDiscarded = true;
				m_lastMoveCaptured = false;
				++m_ply;
				m_lastExplosion = std::nullopt;
				m_boardRevealed = false;
				m_peekRequesterSeat = -1;
				m_currentSeat = 1 - m_currentSeat;

				return true;
			}

			return false;
		}

		// Check promotion requirements before mutating the board
		const chess::Piece* movingPiece = m_board[move.from];
		const bool isPromotionMove = chess::isPawn(movingPiece)
			&& ((color == chess::PieceColor::WHITE && move.to.y == 0)
				|| (color == chess::PieceColor::BLACK && move.to.y == 7));

		char effectivePromo = act.promotionPiece;
		if (isPromotionMove)
		{
			if (isBlindfoldMode(m_mode) && effectivePromo == '\0')
				effectivePromo = 'q';
			if (!isValidPromotionChar(effectivePromo))
				return false;
		}
		else if (effectivePromo != '\0' && !isBlindfoldMode(m_mode))
		{
			return false;
		}

		const bool isCaptureMove = (m_board[move.to] != nullptr)
			|| (chess::isPawn(movingPiece) && m_board.enPassantPossible(move.to));

		m_lastExplosion = std::nullopt;
		m_lastMoveDiscarded = false;
		m_lastMoveCaptured = isCaptureMove;
		m_boardRevealed = false;
		m_peekRequesterSeat = -1;

		if (m_mode == ChessMode::Trap)
		{
			const bool isEnPassantMove = chess::isPawn(movingPiece) && m_board.enPassantPossible(move.to);
			const auto diff = move.to - move.from;
			chess::Position trapCheckPos = move.to;
			if (isEnPassantMove)
			{
				const chess::Position dir{ 0, (diff.y > 0) ? 1 : -1 };
				trapCheckPos = move.to - dir;
			}

			const bool isCastlingMove = chess::isKing(movingPiece) && chess::abs(diff).x == 2;
			if (isCastlingMove)
			{
				const auto rookMove = chess::getCastlingTowerMove(move);
				moveBomb(m_bombs[seat], rookMove);
			}

			chess::makeMove(&m_board, move);
			moveBomb(m_bombs[seat], move);

			const int opponent = 1 - seat;
			if (m_bombs[opponent][trapCheckPos.x][trapCheckPos.y])
			{
				m_board.removePiece(move.to);
				m_bombs[seat][move.to.x][move.to.y] = false;
				m_bombs[opponent][trapCheckPos.x][trapCheckPos.y] = false;
				m_lastExplosion = move.to;
			}
			else if (isPromotionMove && m_board[move.to])
			{
				m_board.replacePiece(move.to, normalizePromotionChar(effectivePromo, color));
			}
		}
		else
		{
			chess::makeMove(&m_board, move);
			if (isPromotionMove && m_board[move.to])
				m_board.replacePiece(move.to, normalizePromotionChar(effectivePromo, color));
		}

		m_lastMove = move;
		++m_ply;
		m_currentSeat = 1 - m_currentSeat;
		evaluateGameEnd();

		return true;
	}

	bool ChessGame::isMoveLegalForMode(const chess::Move& move, chess::PieceColor color) const
	{
		if (isFogStyleMode(m_mode) || m_mode == ChessMode::BlindfoldForgiving)
			return isFogMoveLegal(m_board, move, color);

		if (!chess::isMoveInBoardRange(move))
			return false;

		const chess::Piece* piece = m_board[move.from];
		if (!piece || piece->getColor() != color)
			return false;

		return chess::isMovePossible(m_board, move);
	}

	bool ChessGame::isSwapLegal(const chess::Move& move, chess::PieceColor color) const
	{
		return isSwapMovePossibleStatic(m_board, move, color);
	}

	bool ChessGame::hasAnyLegalMove(chess::PieceColor color) const
	{
		chess::Position from{};
		for (from.x = 0; from.x < chess::kBoardWidth; ++from.x)
		{
			for (from.y = 0; from.y < chess::kBoardHeight; ++from.y)
			{
				const chess::Piece* piece = m_board[from];
				if (!piece || piece->getColor() != color)
					continue;

				if (!legalDestinations(m_mode, m_board, color, from).empty())
					return true;
			}
		}

		return false;
	}

	void ChessGame::evaluateGameEnd()
	{
		const bool whiteKingAlive = chess::getKingPosition(m_board, chess::PieceColor::WHITE).has_value();
		const bool blackKingAlive = chess::getKingPosition(m_board, chess::PieceColor::BLACK).has_value();

		if (!whiteKingAlive && !blackKingAlive)
		{
			m_result = GameResult::draw(EndReason::Normal);

			return;
		}
		if (!whiteKingAlive)
		{
			m_result = GameResult::win(1, EndReason::Normal);

			return;
		}
		if (!blackKingAlive)
		{
			m_result = GameResult::win(0, EndReason::Normal);

			return;
		}

		// Fog of War, Dark Chess, and Blindfold (Forgiving) only end when a king is captured
		if (isFogStyleMode(m_mode) || m_mode == ChessMode::BlindfoldForgiving)
			return;

		const chess::PieceColor nextColor = seatToColor(m_currentSeat);
		if (!hasAnyLegalMove(nextColor))
		{
			if (chess::isCheck(m_board, nextColor))
				m_result = GameResult::win(1 - m_currentSeat, EndReason::Normal);
			else
				m_result = GameResult::draw(EndReason::Normal);
		}
	}

	void ChessGame::writeView(Perspective who, BinaryWriter& out) const
	{
		ChessView view;
		view.mode = m_mode;
		view.phase = m_phase;
		view.currentSeat = static_cast<int8_t>(currentSeat());
		view.visible.fill(1);

		if (m_mode == ChessMode::FogOfWar && !who.isOmniscient() && !m_result.has_value())
		{
			view.visible = computeFogVisibility(m_board, seatToColor(*who.seatIndex));
		}
		else if (m_mode == ChessMode::DarkChess && !who.isOmniscient() && !m_result.has_value())
		{
			view.visible = computeMoveVisibility(m_board, seatToColor(*who.seatIndex));
		}
		else if (isBlindfoldMode(m_mode) && !who.isOmniscient() && !m_result.has_value() && !m_boardRevealed)
		{
			view.visible.fill(0);
		}

		for (int y = 0; y < chess::kBoardHeight; ++y)
		{
			for (int x = 0; x < chess::kBoardWidth; ++x)
			{
				const size_t idx = static_cast<size_t>(y * chess::kBoardWidth + x);
				if (view.visible[idx])
				{
					const chess::Piece* piece = m_board[{ x, y }];
					view.pieces[idx] = piece ? piece->getFenCharacter() : '\0';
				}
				else
				{
					view.pieces[idx] = '\0';
				}
			}
		}

		if (m_mode == ChessMode::Trap)
		{
			view.maxBombs = static_cast<uint8_t>(kMaxBombsPerPlayer);
			view.setupReady[0] = m_setupReady[0] ? 1u : 0u;
			view.setupReady[1] = m_setupReady[1] ? 1u : 0u;

			if (who.isOmniscient() || m_result.has_value())
			{
				collectBombs(m_bombs[0], view.bombs);
				collectBombs(m_bombs[1], view.bombs);
			}
			else if (*who.seatIndex == 0 || *who.seatIndex == 1)
			{
				collectBombs(m_bombs[*who.seatIndex], view.bombs);
			}
		}

		// Hide lastMove for players in fog-style modes to avoid leaking hidden enemy moves
		const bool showLastMove = m_lastMove.has_value()
			&& (!isFogStyleMode(m_mode) || who.isOmniscient() || m_result.has_value());
		if (showLastMove)
		{
			view.lastMoveFromX = static_cast<int8_t>(m_lastMove->from.x);
			view.lastMoveFromY = static_cast<int8_t>(m_lastMove->from.y);
			view.lastMoveToX = static_cast<int8_t>(m_lastMove->to.x);
			view.lastMoveToY = static_cast<int8_t>(m_lastMove->to.y);
		}

		if (m_lastExplosion.has_value())
		{
			view.lastExplosionX = static_cast<int8_t>(m_lastExplosion->x);
			view.lastExplosionY = static_cast<int8_t>(m_lastExplosion->y);
		}

		if (!isFogStyleMode(m_mode)
			&& m_mode != ChessMode::BlindfoldForgiving
			&& m_phase == ChessPhase::Playing
			&& !m_result.has_value())
		{
			if (chess::isCheck(m_board, chess::PieceColor::WHITE))
				view.inCheckSeat = 0;
			else if (chess::isCheck(m_board, chess::PieceColor::BLACK))
				view.inCheckSeat = 1;
		}

		if (m_board.castlingPossible({ 7, 7 })) view.castlingMask |= 0x01;
		if (m_board.castlingPossible({ 0, 7 })) view.castlingMask |= 0x02;
		if (m_board.castlingPossible({ 7, 0 })) view.castlingMask |= 0x04;
		if (m_board.castlingPossible({ 0, 0 })) view.castlingMask |= 0x08;

		for (int y = 0; y < chess::kBoardHeight; ++y)
		{
			for (int x = 0; x < chess::kBoardWidth; ++x)
			{
				if (m_board.enPassantPossible({ x, y })
					&& view.visible[static_cast<size_t>(y * chess::kBoardWidth + x)])
				{
					view.enPassantX = static_cast<int8_t>(x);
					view.enPassantY = static_cast<int8_t>(y);
				}
			}
		}

		view.boardRevealed = m_boardRevealed ? 1u : 0u;
		view.peekRequesterSeat = static_cast<int8_t>(m_peekRequesterSeat);
		view.lastMoveDiscarded = m_lastMoveDiscarded ? 1u : 0u;
		bool revealCapture = m_lastMoveCaptured;
		if (revealCapture && isFogStyleMode(m_mode) && !who.isOmniscient() && !m_result.has_value() && m_lastMove.has_value())
		{
			const size_t toIdx = static_cast<size_t>(m_lastMove->to.y * chess::kBoardWidth + m_lastMove->to.x);
			if (view.visible[toIdx] == 0)
				revealCapture = false;
		}
		view.lastMoveCaptured = revealCapture ? 1u : 0u;
		view.ply = m_ply;
		view.result = m_result;
		view.write(out);
	}

	void ChessGame::forfeit(int seat, EndReason reason)
	{
		if (m_result.has_value() || (seat != 0 && seat != 1))
			return;

		m_result = GameResult::win(1 - seat, reason);
	}

	void ChessGame::agreeDraw()
	{
		if (m_result.has_value())
			return;

		m_result = GameResult::draw(EndReason::DrawAgreed);
	}

	std::vector<chess::Position> ChessGame::legalDestinations(const chess::Position& from) const
	{
		if (m_result.has_value() || m_phase != ChessPhase::Playing)
			return {};

		return legalDestinations(m_mode, m_board, seatToColor(m_currentSeat), from);
	}

	std::vector<chess::Position> ChessGame::legalDestinations(
		ChessMode mode,
		const chess::Board& board,
		chess::PieceColor player,
		const chess::Position& from)
	{
		if (!chess::isIndexInsideBoardBoundaries(from))
			return {};

		const chess::Piece* piece = board[from];
		if (!piece || piece->getColor() != player)
			return {};

		std::vector<chess::Position> destinations;
		chess::Position to{};
		for (to.x = 0; to.x < chess::kBoardWidth; ++to.x)
		{
			for (to.y = 0; to.y < chess::kBoardHeight; ++to.y)
			{
				const chess::Move move{ from, to };
				bool legal = false;
				if (isFogStyleMode(mode) || mode == ChessMode::BlindfoldForgiving)
					legal = isFogMoveLegal(board, move, player);
				else if (mode == ChessMode::Swap)
					legal = chess::isMovePossible(board, move) || isSwapMovePossibleStatic(board, move, player);
				else
					legal = chess::isMovePossible(board, move);

				if (legal)
					destinations.push_back(to);
			}
		}

		return destinations;
	}

	int ChessGame::countBombs(const BombGrid& grid)
	{
		int count = 0;
		for (int x = 0; x < chess::kBoardWidth; ++x)
		{
			for (int y = 0; y < chess::kBoardHeight; ++y)
			{
				if (grid[x][y])
					++count;
			}
		}

		return count;
	}

	void ChessGame::collectBombs(const BombGrid& grid, std::vector<chess::Position>& out)
	{
		for (int x = 0; x < chess::kBoardWidth; ++x)
		{
			for (int y = 0; y < chess::kBoardHeight; ++y)
			{
				if (grid[x][y])
					out.push_back({ x, y });
			}
		}
	}

	std::array<uint8_t, 64> ChessGame::computeFogVisibility(const chess::Board& board, chess::PieceColor color)
	{
		std::array<uint8_t, 64> visible = {};

		for (int x = 0; x < chess::kBoardWidth; ++x)
		{
			for (int y = 0; y < chess::kBoardHeight; ++y)
			{
				const chess::Piece* piece = board[{ x, y }];
				if (!piece || piece->getColor() != color)
					continue;

				for (int dx = -1; dx <= 1; ++dx)
				{
					for (int dy = -1; dy <= 1; ++dy)
					{
						const chess::Position p{ x + dx, y + dy };
						if (chess::isIndexInsideBoardBoundaries(p))
							visible[static_cast<size_t>(p.y * chess::kBoardWidth + p.x)] = 1;
					}
				}
			}
		}

		return visible;
	}

	std::array<uint8_t, 64> ChessGame::computeMoveVisibility(const chess::Board& board, chess::PieceColor color)
	{
		std::array<uint8_t, 64> visible = {};

		for (int x = 0; x < chess::kBoardWidth; ++x)
		{
			for (int y = 0; y < chess::kBoardHeight; ++y)
			{
				const chess::Position from{ x, y };
				const chess::Piece* piece = board[from];
				if (!piece || piece->getColor() != color)
					continue;

				visible[static_cast<size_t>(y * chess::kBoardWidth + x)] = 1;
				for (const auto& dest : legalDestinations(ChessMode::DarkChess, board, color, from))
					visible[static_cast<size_t>(dest.y * chess::kBoardWidth + dest.x)] = 1;
			}
		}

		return visible;
	}

	bool ChessGame::isValidPromotionChar(char c)
	{
		const char lower = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

		return lower == 'q' || lower == 'r' || lower == 'b' || lower == 'n';
	}

	char ChessGame::normalizePromotionChar(char c, chess::PieceColor color)
	{
		const unsigned char uc = static_cast<unsigned char>(c);
		if (color == chess::PieceColor::WHITE)
			return static_cast<char>(std::toupper(uc));

		return static_cast<char>(std::tolower(uc));
	}
} // namespace GameCore
