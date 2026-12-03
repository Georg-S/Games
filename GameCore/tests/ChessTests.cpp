#include "doctest.h"

#include <algorithm>
#include <string>

#include "GameCore/Chess/ChessAi.hpp"
#include "GameCore/Chess/ChessGame.hpp"

using namespace GameCore;

static bool apply(IGame& game, int seat, const ChessAction& act)
{
	BinaryWriter writer;
	act.write(writer);
	BinaryReader reader(writer.data());

	return game.applyAction(seat, reader);
}

static ChessView readView(const IGame& game, Perspective who)
{
	BinaryWriter writer;
	game.writeView(who, writer);
	BinaryReader reader(writer.data());

	ChessView view;
	REQUIRE(ChessView::read(reader, view));
	CHECK(reader.atEnd());

	return view;
}

static chess::Position sq(const std::string& algebraic)
{
	const auto pos = chess::toPositionFromChessString(algebraic);
	REQUIRE(pos.has_value());

	return *pos;
}

static bool moveSq(IGame& game, int seat, const std::string& from, const std::string& to, char promo = '\0')
{
	const auto f = sq(from);
	const auto t = sq(to);

	return apply(game, seat, ChessAction::makeMove(f.x, f.y, t.x, t.y, promo));
}

static bool swapSq(IGame& game, int seat, const std::string& from, const std::string& to, char promo = '\0')
{
	const auto f = sq(from);
	const auto t = sq(to);

	return apply(game, seat, ChessAction::makeSwap(f.x, f.y, t.x, t.y, promo));
}

static void setupDefaultBombs(ChessGame& game)
{
	// White places 3 bombs on e2, d2, c2
	for (const char* s : { "e2", "d2", "c2" })
	{
		const auto p = sq(s);
		REQUIRE(apply(game, 0, ChessAction::placeBomb(p.x, p.y)));
	}
	REQUIRE(apply(game, 0, ChessAction::confirmSetup()));

	// Black places 3 bombs on e7, d7, c7
	for (const char* s : { "e7", "d7", "c7" })
	{
		const auto p = sq(s);
		REQUIRE(apply(game, 1, ChessAction::placeBomb(p.x, p.y)));
	}
	REQUIRE(apply(game, 1, ChessAction::confirmSetup()));
}

TEST_CASE("Chess Board FEN round-trip preserves pieces, castling, and en passant")
{
	const std::string fen = "r3k2r/pppq1ppp/2npbn2/2b1p3/2B1P3/2NPBN2/PPPQ1PPP/R3K2R w KQkq e6";
	const chess::Board board(fen);
	CHECK(board.getFenString(chess::PieceColor::WHITE) == fen);

	const chess::Board copy = board.getDeepCopy();
	CHECK(copy.getFenString(chess::PieceColor::WHITE) == fen);
}

TEST_CASE("ChessView::toBoard preserves pieces, castling rights, and en passant")
{
	// Start from a position where castling rights and an en passant target exist after d7-d5
	ChessGame game(ChessMode::Normal, "r3k2r/3p4/8/4P3/8/8/8/R3K2R b KQkq -");
	REQUIRE(moveSq(game, 1, "d7", "d5"));

	const auto view = readView(game, Perspective::seat(0));
	CHECK(view.castlingMask == 0x0F);
	CHECK(view.enPassantX == sq("d6").x);
	CHECK(view.enPassantY == sq("d6").y);

	const chess::Board reconstructed = view.toBoard();
	CHECK(reconstructed.getFenString(chess::PieceColor::WHITE) ==
		  game.board().getFenString(chess::PieceColor::WHITE));
}

TEST_CASE("Normal Chess handles castling, en passant, and pawn promotion")
{
	SUBCASE("Kingside and queenside castling")
	{
		// Clear squares between king and both rooks for White
		ChessGame game(ChessMode::Normal, "r3k2r/8/8/8/8/8/8/R3K2R w KQkq -");
		REQUIRE(moveSq(game, 0, "e1", "g1"));
		CHECK(game.board()[sq("g1")]->getFenCharacter() == 'K');
		CHECK(game.board()[sq("f1")]->getFenCharacter() == 'R');

		// Black castles queenside
		REQUIRE(moveSq(game, 1, "e8", "c8"));
		CHECK(game.board()[sq("c8")]->getFenCharacter() == 'k');
		CHECK(game.board()[sq("d8")]->getFenCharacter() == 'r');
	}

	SUBCASE("Queenside castling blocked on b1 is rejected")
	{
		ChessGame game(ChessMode::Normal, "4k3/8/8/8/8/8/8/RN2K3 w Q -");
		CHECK_FALSE(moveSq(game, 0, "e1", "c1"));
	}

	SUBCASE("En passant capture removes passed pawn")
	{
		ChessGame game(ChessMode::Normal, "4k3/3p4/8/4P3/8/8/8/4K3 b - -");
		REQUIRE(moveSq(game, 1, "d7", "d5"));
		REQUIRE(moveSq(game, 0, "e5", "d6"));
		CHECK(game.board()[sq("d6")]->getFenCharacter() == 'P');
		CHECK(game.board()[sq("d5")] == nullptr);
	}

	SUBCASE("Pawn promotion requires valid promotion piece")
	{
		ChessGame game(ChessMode::Normal, "4k3/P7/8/8/8/8/8/4K3 w - -");

		// Missing promotion piece rejected
		CHECK_FALSE(moveSq(game, 0, "a7", "a8", '\0'));
		// Invalid promotion piece rejected
		CHECK_FALSE(moveSq(game, 0, "a7", "a8", 'k'));
		// Valid promotion to queen succeeds
		REQUIRE(moveSq(game, 0, "a7", "a8", 'q'));
		REQUIRE(game.board()[sq("a8")] != nullptr);
		CHECK(game.board()[sq("a8")]->getFenCharacter() == 'Q');
	}
}

TEST_CASE("Normal Chess detects checkmate and stalemate")
{
	SUBCASE("Fool's Mate checkmate")
	{
		ChessGame game(ChessMode::Normal);
		REQUIRE(moveSq(game, 0, "f2", "f3"));
		REQUIRE(moveSq(game, 1, "e7", "e5"));
		REQUIRE(moveSq(game, 0, "g2", "g4"));
		REQUIRE(moveSq(game, 1, "d8", "h4"));

		REQUIRE(game.result().has_value());
		CHECK(*game.result() == GameResult::win(1, EndReason::Normal));
		CHECK(game.currentSeat() == kNoSeat);
	}

	SUBCASE("Stalemate is a draw")
	{
		ChessGame staleGame(ChessMode::Normal, "k7/8/1K6/8/8/8/2Q5/8 w - -");
		// From c7, Queen covers a7, b7, and b8; Black king on a8 is not in check and has no legal moves
		REQUIRE(moveSq(staleGame, 0, "c2", "c7"));
		REQUIRE(staleGame.result().has_value());
		CHECK(staleGame.result()->isDraw());
		CHECK(staleGame.result()->reason == EndReason::Normal);
	}
}

TEST_CASE("Swap Chess allows valid own-piece swaps and rejects illegal swaps")
{
	ChessGame game(ChessMode::Swap);

	// Swapping two own pieces succeeds (e.g. a1 rook and e2 pawn)
	REQUIRE(swapSq(game, 0, "a1", "e2"));
	CHECK(game.board()[sq("a1")]->getFenCharacter() == 'P');
	CHECK(game.board()[sq("e2")]->getFenCharacter() == 'R');

	// Swapping with an empty square or opponent piece is rejected
	CHECK_FALSE(swapSq(game, 1, "a8", "a5"));
	CHECK_FALSE(swapSq(game, 1, "a8", "a1"));

	// Swap that leaves own king in check is rejected
	ChessGame exposed(ChessMode::Swap, "r3k3/8/8/8/8/8/P7/4K3 w - -");
	CHECK_FALSE(swapSq(exposed, 0, "e1", "a2"));
}

TEST_CASE("Trap Chess setup phase, perspective filtering, and bomb explosions")
{
	ChessGame game(ChessMode::Trap);
	CHECK(game.phase() == ChessPhase::Setup);
	CHECK(game.currentSeat() == kAnySeat);

	// Cannot confirm before placing 3 bombs
	CHECK_FALSE(apply(game, 0, ChessAction::confirmSetup()));
	// Cannot place bomb on opponent's piece or empty square
	const auto e7 = sq("e7");
	const auto e4 = sq("e4");
	CHECK_FALSE(apply(game, 0, ChessAction::placeBomb(e7.x, e7.y)));
	CHECK_FALSE(apply(game, 0, ChessAction::placeBomb(e4.x, e4.y)));

	// Place and remove a bomb works during setup
	const auto a2 = sq("a2");
	REQUIRE(apply(game, 0, ChessAction::placeBomb(a2.x, a2.y)));
	REQUIRE(apply(game, 0, ChessAction::removeBomb(a2.x, a2.y)));

	// Complete setup for both players
	setupDefaultBombs(game);
	CHECK(game.phase() == ChessPhase::Playing);
	CHECK(game.currentSeat() == 0);

	// Perspective filtering: each player sees only their own 3 bombs; omniscient sees all 6
	const auto whiteView = readView(game, Perspective::seat(0));
	const auto blackView = readView(game, Perspective::seat(1));
	const auto specView = readView(game, Perspective::omniscient());
	CHECK(whiteView.bombs.size() == 3);
	CHECK(blackView.bombs.size() == 3);
	CHECK(specView.bombs.size() == 6);
	for (const auto& b : whiteView.bombs)
		CHECK(b.y == 6); // rank 2
	for (const auto& b : blackView.bombs)
		CHECK(b.y == 1); // rank 7

	// Capturing a bombed piece destroys both pieces and records explosion
	REQUIRE(moveSq(game, 0, "e2", "e4"));
	REQUIRE(moveSq(game, 1, "d7", "d5"));
	// White pawn on e4 (bombed) captures Black pawn on d5 (bombed) -> both explode!
	REQUIRE(moveSq(game, 0, "e4", "d5"));
	CHECK(game.board()[sq("d5")] == nullptr);

	const auto afterExplosion = readView(game, Perspective::omniscient());
	CHECK(afterExplosion.lastExplosionX == sq("d5").x);
	CHECK(afterExplosion.lastExplosionY == sq("d5").y);
	CHECK(afterExplosion.bombs.size() == 4);
}

TEST_CASE("Trap Chess ends immediately if a king explodes on a bomb")
{
	ChessGame game(ChessMode::Trap, "4k3/3ppp2/8/8/8/8/3PPP2/4K3 w - -");

	// White places bombs on d2, e2, f2; Black places bombs on d7, e7, f7
	for (const char* s : { "d2", "e2", "f2" })
	{
		const auto p = sq(s);
		REQUIRE(apply(game, 0, ChessAction::placeBomb(p.x, p.y)));
	}
	REQUIRE(apply(game, 0, ChessAction::confirmSetup()));

	for (const char* s : { "d7", "e7", "f7" })
	{
		const auto p = sq(s);
		REQUIRE(apply(game, 1, ChessAction::placeBomb(p.x, p.y)));
	}
	REQUIRE(apply(game, 1, ChessAction::confirmSetup()));

	// March Black's bombed e7 pawn down to e3, White's king captures it and explodes
	REQUIRE(moveSq(game, 0, "d2", "d3"));
	REQUIRE(moveSq(game, 1, "e7", "e5"));
	REQUIRE(moveSq(game, 0, "d3", "d4"));
	REQUIRE(moveSq(game, 1, "e5", "e4"));
	REQUIRE(moveSq(game, 0, "e1", "d2"));
	REQUIRE(moveSq(game, 1, "e4", "e3"));
	REQUIRE(moveSq(game, 0, "d2", "e3")); // White king captures bombed black pawn on e3

	REQUIRE(game.result().has_value());
	CHECK(*game.result() == GameResult::win(1, EndReason::Normal));
}

TEST_CASE("Fog of War filters visibility per perspective and ends on king capture")
{
	ChessGame game(ChessMode::FogOfWar);

	const auto whiteView = readView(game, Perspective::seat(0));
	const auto blackView = readView(game, Perspective::seat(1));
	const auto specView = readView(game, Perspective::omniscient());

	// White can see ranks 1..3 (y = 5..7) and cannot see rank 8 (y = 0)
	CHECK(whiteView.visible[7 * 8 + 4] == 1);
	CHECK(whiteView.visible[5 * 8 + 4] == 1);
	CHECK(whiteView.visible[0 * 8 + 4] == 0);
	CHECK(whiteView.pieces[0 * 8 + 4] == '\0');

	// Black can see ranks 6..8 (y = 0..2) and cannot see rank 1 (y = 7)
	CHECK(blackView.visible[0 * 8 + 4] == 1);
	CHECK(blackView.visible[7 * 8 + 4] == 0);
	CHECK(blackView.pieces[7 * 8 + 4] == '\0');

	// Omniscient spectator sees all 64 squares and both kings
	CHECK(std::all_of(specView.visible.begin(), specView.visible.end(), [](uint8_t v) { return v == 1; }));
	CHECK(specView.pieces[0 * 8 + 4] == 'k');
	CHECK(specView.pieces[7 * 8 + 4] == 'K');

	// Capturing the opponent's king ends Fog of War immediately
	ChessGame kingCapture(ChessMode::FogOfWar, "4k3/8/8/8/8/8/8/4R1K1 w - -");
	REQUIRE(moveSq(kingCapture, 0, "e1", "e8"));
	REQUIRE(kingCapture.result().has_value());
	CHECK(*kingCapture.result() == GameResult::win(0, EndReason::Normal));
}

TEST_CASE("Blindfold Chess hides pieces, shows last move, and supports board peek until next ply")
{
	ChessGame game(ChessMode::Blindfold);

	// Pieces are hidden for both players, visible for omniscient spectators
	const auto initialWhite = readView(game, Perspective::seat(0));
	const auto initialSpec = readView(game, Perspective::omniscient());
	CHECK(std::all_of(initialWhite.visible.begin(), initialWhite.visible.end(), [](uint8_t v) { return v == 0; }));
	CHECK(std::all_of(initialWhite.pieces.begin(), initialWhite.pieces.end(), [](char c) { return c == '\0'; }));
	CHECK(initialSpec.pieces[7 * 8 + 4] == 'K');

	// Strict Blindfold rejects illegal moves and keeps turn
	CHECK_FALSE(moveSq(game, 0, "e2", "e5"));
	CHECK(game.currentSeat() == 0);

	// Legal move succeeds and last move is visible to both players
	REQUIRE(moveSq(game, 0, "e2", "e4"));
	CHECK(game.currentSeat() == 1);
	const auto afterMove1 = readView(game, Perspective::seat(1));
	CHECK(afterMove1.lastMoveFromX == sq("e2").x);
	CHECK(afterMove1.lastMoveFromY == sq("e2").y);
	CHECK(afterMove1.lastMoveToX == sq("e4").x);
	CHECK(afterMove1.lastMoveToY == sq("e4").y);
	CHECK(afterMove1.lastMoveDiscarded == 0);

	// Peek request flow: White requests -> Black declines -> still hidden
	REQUIRE(apply(game, 0, ChessAction::requestPeek()));
	CHECK(readView(game, Perspective::seat(1)).peekRequesterSeat == 0);
	CHECK_FALSE(apply(game, 0, ChessAction::acceptPeek())); // cannot accept own request
	REQUIRE(apply(game, 1, ChessAction::declinePeek()));
	CHECK(readView(game, Perspective::seat(0)).peekRequesterSeat == -1);
	CHECK(readView(game, Perspective::seat(0)).boardRevealed == 0);

	// Peek request accepted -> both players see the board until the next ply
	REQUIRE(apply(game, 0, ChessAction::requestPeek()));
	REQUIRE(apply(game, 1, ChessAction::acceptPeek()));
	const auto revealedWhite = readView(game, Perspective::seat(0));
	const auto revealedBlack = readView(game, Perspective::seat(1));
	CHECK(revealedWhite.boardRevealed == 1);
	CHECK(revealedBlack.boardRevealed == 1);
	CHECK(revealedWhite.pieces[sq("e4").y * 8 + sq("e4").x] == 'P');
	CHECK(revealedBlack.pieces[sq("e4").y * 8 + sq("e4").x] == 'P');

	// Next move hides the board again
	REQUIRE(moveSq(game, 1, "e7", "e5"));
	const auto hiddenAgain = readView(game, Perspective::seat(0));
	CHECK(hiddenAgain.boardRevealed == 0);
	CHECK(std::all_of(hiddenAgain.pieces.begin(), hiddenAgain.pieces.end(), [](char c) { return c == '\0'; }));
}

TEST_CASE("Blindfold (Forgiving) discards invalid moves, ignores check, and ends on king capture")
{
	ChessGame game(ChessMode::BlindfoldForgiving);

	// Invalid move (e2->e5) is discarded and passes turn to Black
	REQUIRE(moveSq(game, 0, "e2", "e5"));
	CHECK(game.currentSeat() == 1);
	CHECK(game.board()[sq("e2")]->getFenCharacter() == 'P');
	CHECK(game.board()[sq("e5")] == nullptr);

	const auto viewAfterDiscard = readView(game, Perspective::seat(1));
	CHECK(viewAfterDiscard.lastMoveFromX == sq("e2").x);
	CHECK(viewAfterDiscard.lastMoveToY == sq("e5").y);
	CHECK(viewAfterDiscard.lastMoveDiscarded == 1);

	// Check does not force moving out of check; capturing the king wins immediately
	ChessGame inCheck(ChessMode::BlindfoldForgiving, "4k3/8/8/8/8/8/P7/4r2K w - -");
	// White is in check from Black rook on e1, yet can legally push a2->a3
	REQUIRE(moveSq(inCheck, 0, "a2", "a3"));
	CHECK_FALSE(inCheck.result().has_value());
	// Black captures White's king on h1 -> Black wins
	REQUIRE(moveSq(inCheck, 1, "e1", "h1"));
	REQUIRE(inCheck.result().has_value());
	CHECK(*inCheck.result() == GameResult::win(1, EndReason::Normal));
}

TEST_CASE("DarkChess (Move Vision) reveals only own pieces and pseudo-legal destinations and ends on king capture")
{
	SUBCASE("Starting position reveals ranks 1-4 for White and hides ranks 5-8")
	{
		ChessGame game(ChessMode::DarkChess);
		const auto whiteView = readView(game, Perspective::seat(0));
		const auto specView = readView(game, Perspective::omniscient());

		// Own pieces (ranks 1-2: y=6..7) and pawn/knight destinations (ranks 3-4: y=4..5) are visible
		CHECK(whiteView.visible[sq("e1").y * 8 + sq("e1").x] == 1);
		CHECK(whiteView.visible[sq("e3").y * 8 + sq("e3").x] == 1);
		CHECK(whiteView.visible[sq("e4").y * 8 + sq("e4").x] == 1);
		// Ranks 5-8 (y=0..3) are hidden
		CHECK(whiteView.visible[sq("e5").y * 8 + sq("e5").x] == 0);
		CHECK(whiteView.visible[sq("e8").y * 8 + sq("e8").x] == 0);
		CHECK(whiteView.pieces[sq("e8").y * 8 + sq("e8").x] == '\0');

		// Omniscient spectator sees all 64 squares
		CHECK(std::all_of(specView.visible.begin(), specView.visible.end(), [](uint8_t v) { return v == 1; }));
	}

	SUBCASE("Sliding piece ray stops at blocker; pawn sees diagonal only when enemy occupies it; king capture wins")
	{
		// White Rook on a1 sees up to a6 (blocked by Black pawn on a6), cannot see a7/a8
		// White Pawn on e4 sees e5 (empty) and d5 (Black pawn), does NOT see f5 (empty diagonal)
		ChessGame game(ChessMode::DarkChess, "r3k3/8/p7/3p4/4P3/8/8/R3K3 w - -");
		const auto whiteView = readView(game, Perspective::seat(0));

		CHECK(whiteView.visible[sq("a5").y * 8 + sq("a5").x] == 1);
		CHECK(whiteView.visible[sq("a6").y * 8 + sq("a6").x] == 1);
		CHECK(whiteView.pieces[sq("a6").y * 8 + sq("a6").x] == 'p');
		CHECK(whiteView.visible[sq("a7").y * 8 + sq("a7").x] == 0);
		CHECK(whiteView.visible[sq("a8").y * 8 + sq("a8").x] == 0);

		CHECK(whiteView.visible[sq("e5").y * 8 + sq("e5").x] == 1);
		CHECK(whiteView.visible[sq("d5").y * 8 + sq("d5").x] == 1);
		CHECK(whiteView.pieces[sq("d5").y * 8 + sq("d5").x] == 'p');
		CHECK(whiteView.visible[sq("f5").y * 8 + sq("f5").x] == 0);

		// Check is not enforced; capturing the enemy king ends the game immediately
		ChessGame kingCapture(ChessMode::DarkChess, "4k3/8/8/8/8/8/8/4R1K1 w - -");
		REQUIRE(moveSq(kingCapture, 0, "e1", "e8"));
		REQUIRE(kingCapture.result().has_value());
		CHECK(*kingCapture.result() == GameResult::win(0, EndReason::Normal));
	}
}

TEST_CASE("ChessAi returns legal moves and finds mate-in-1")
{
	ChessAi ai(2);

	SUBCASE("Returns a legal opening move")
	{
		ChessGame game(ChessMode::Normal);
		const auto bytes = ai.chooseAction(game, 0);
		REQUIRE(!bytes.empty());

		BinaryReader reader(bytes);
		CHECK(game.applyAction(0, reader));
		CHECK(game.currentSeat() == 1);
	}

	SUBCASE("Finds mate-in-1")
	{
		// Back-rank mate in 1: White rook on d1 -> d8#
		ChessGame game(ChessMode::Normal, "6k1/5ppp/8/8/8/8/5PPP/3R2K1 w - -");
		const auto bytes = ai.chooseAction(game, 0);
		REQUIRE(!bytes.empty());

		BinaryReader reader(bytes);
		REQUIRE(game.applyAction(0, reader));
		REQUIRE(game.result().has_value());
		CHECK(*game.result() == GameResult::win(0, EndReason::Normal));
	}
}
