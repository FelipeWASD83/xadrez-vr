// Standalone tests for the chess rules (perft on the standard test positions, SAN,
// game endings). Built and run by Tools/test-rules.ps1, outside Unreal.
#include "../Source/ChessVR/Private/Chess/ChessRules.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace chess;

static int Failures = 0;

static void Check(bool Ok, const std::string& What)
{
	std::printf("%s %s\n", Ok ? "ok  " : "FAIL", What.c_str());
	if (!Ok) { ++Failures; }
}

static void PerftCase(const char* Name, const char* Fen, const std::vector<uint64_t>& Expected)
{
	Position P;
	P.SetFen(Fen);
	for (size_t D = 1; D <= Expected.size(); ++D)
	{
		const uint64_t N = Perft(P, static_cast<int>(D));
		Check(N == Expected[D - 1], std::string("perft ") + Name + " d" + std::to_string(D) + " = " + std::to_string(N)
			+ " (expected " + std::to_string(Expected[D - 1]) + ")");
	}
	Check(P.Fen() == Fen, std::string("perft leaves ") + Name + " unchanged");
}

static Position Play(const std::vector<std::string>& Moves, const char* Fen = nullptr)
{
	Position P = Position::Start();
	if (Fen) { P.SetFen(Fen); }
	for (const std::string& U : Moves)
	{
		Move M;
		if (!P.FindLegal(U, M)) { Check(false, "legal move " + U); return P; }
		P.MakeMove(M);
	}
	return P;
}

static std::string San(Position& P, const std::string& Uci, const char* Letters = "KQRBN")
{
	Move M;
	if (!P.FindLegal(Uci, M)) { return "<illegal " + Uci + ">"; }
	return P.ToSan(M, Letters);
}

int main()
{
	PerftCase("start", "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", { 20, 400, 8902, 197281, 4865609 });
	PerftCase("kiwipete", "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", { 48, 2039, 97862, 4085603 });
	PerftCase("pos3", "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", { 14, 191, 2812, 43238, 674624 });
	PerftCase("pos4", "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", { 6, 264, 9467, 422333 });
	PerftCase("pos5", "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8", { 44, 1486, 62379, 2103487 });
	PerftCase("pos6", "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10", { 46, 2079, 89890, 3894594 });

	{
		Position P = Position::Start();
		Check(San(P, "g1f3") == "Nf3", "SAN Nf3");
		Check(San(P, "g1f3", "RDTBC") == "Cf3", "SAN Cf3 in Portuguese");
		Check(San(P, "e2e4") == "e4", "SAN e4");
	}
	{
		Position P;
		P.SetFen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");
		Check(San(P, "e1g1") == "O-O", "SAN short castle");
		Check(San(P, "e1c1") == "O-O-O", "SAN long castle");
		Check(San(P, "a1a8") == "Rxa8+", "SAN capture with check");
	}
	{
		Position P;
		P.SetFen("4k3/8/8/8/8/8/4K3/R6R w - - 0 1");
		Check(San(P, "a1d1") == "Rad1", "SAN file disambiguation");
	}
	{
		Position P;
		P.SetFen("4k3/8/8/R7/8/8/8/R3K3 w - - 0 1");
		Check(San(P, "a1a3") == "R1a3", "SAN rank disambiguation");
	}
	{
		Position P;
		P.SetFen("7k/P7/8/8/8/8/8/4K3 w - - 0 1");
		Check(San(P, "a7a8q") == "a8=Q+", "SAN promotion with check");
		Check(San(P, "a7a8n") == "a8=N", "SAN underpromotion");
	}
	{
		Position P = Play({ "e2e4", "d7d5", "e4e5", "f7f5" });
		Check(San(P, "e5f6") == "exf6", "SAN en passant");
		Move M;
		P.FindLegal("e5f6", M);
		P.MakeMove(M);
		Check(P.Board[SquareAt(5, 4)] == 0, "en passant removes the pawn");
		P.UnmakeMove();
		Check(P.Board[SquareAt(5, 4)] == MakePiece(Black, Pawn), "undo en passant restores the pawn");
	}
	{
		Position P = Play({ "f2f3", "e7e5", "g2g4" });
		Check(San(P, "d8h4") == "Qh4#", "SAN mate");
		P = Play({ "f2f3", "e7e5", "g2g4", "d8h4" });
		Check(P.Status() == Result::BlackWins, "fool's mate is a black win");
	}
	{
		Position P;
		P.SetFen("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1");
		Check(P.Status() == Result::Stalemate, "stalemate");
	}
	{
		Position P;
		P.SetFen("8/8/4k3/8/8/2B5/4K3/8 w - - 0 1");
		Check(P.Status() == Result::InsufficientMaterial, "K+B vs K is a draw");
		P.SetFen("8/8/4k3/8/8/2N5/4K3/2N5 w - - 0 1");
		Check(P.Status() == Result::Ongoing, "K+N+N vs K is not an automatic draw");
		P.SetFen("8/8/4kb2/8/8/2B5/4K3/8 w - - 0 1");
		Check(P.Status() == Result::InsufficientMaterial, "bishops on one square color are a draw");
		P.SetFen("8/8/4k1b1/8/8/2B5/4K3/8 w - - 0 1");
		Check(P.Status() == Result::Ongoing, "bishops on both square colors are not a draw");
	}
	{
		Position P = Play({ "g1f3", "g8f6", "f3g1", "f6g8", "g1f3", "g8f6", "f3g1" });
		Check(P.Status() == Result::Ongoing, "two repetitions are not a draw yet");
		Move M;
		P.FindLegal("f6g8", M);
		P.MakeMove(M);
		Check(P.Status() == Result::Repetition, "threefold repetition");
	}
	{
		Position P;
		P.SetFen("8/8/4k3/8/8/2R5/4K3/8 w - - 99 80");
		Move M;
		P.FindLegal("c3c4", M);
		P.MakeMove(M);
		Check(P.Status() == Result::FiftyMoves, "fifty-move rule");
	}
	{
		Position P;
		P.SetFen("r3k2r/8/8/8/8/8/8/R3K1r1 w Qkq - 0 1");
		Check(P.LegalMovesFrom(4).size() == 3, "king in check cannot castle (only Kd2, Ke2, Kf2)");
		P.SetFen("r3k2r/8/8/8/8/8/5r2/R3K2R w KQkq - 0 1");
		bool CanShort = false;
		for (const Move& M : P.LegalMovesFrom(4)) { CanShort |= M.To == 6; }
		Check(!CanShort, "cannot castle through check");
	}

	std::printf(Failures ? "\n%d FAILED\n" : "\nall passed\n", Failures);
	return Failures ? 1 : 0;
}
