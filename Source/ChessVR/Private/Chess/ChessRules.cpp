#include "ChessRules.h"

#include <sstream>

namespace chess
{
	namespace
	{
		struct ZobristKeys
		{
			uint64_t Pieces[16][64];
			uint64_t SideKey;
			uint64_t CastlingKeys[16];
			uint64_t EnPassantKeys[8];

			ZobristKeys()
			{
				uint64_t State = 0x9E3779B97F4A7C15ull;
				auto Next = [&State]()
				{
					// splitmix64: fixed seed, so hashes are stable between runs.
					uint64_t Z = (State += 0x9E3779B97F4A7C15ull);
					Z = (Z ^ (Z >> 30)) * 0xBF58476D1CE4E5B9ull;
					Z = (Z ^ (Z >> 27)) * 0x94D049BB133111EBull;
					return Z ^ (Z >> 31);
				};
				for (auto& Row : Pieces) { for (uint64_t& Key : Row) { Key = Next(); } }
				SideKey = Next();
				for (uint64_t& Key : CastlingKeys) { Key = Next(); }
				for (uint64_t& Key : EnPassantKeys) { Key = Next(); }
			}
		};

		const ZobristKeys& Zobrist()
		{
			static const ZobristKeys Keys;
			return Keys;
		}

		const int KnightSteps[8][2] = { {1, 2}, {2, 1}, {2, -1}, {1, -2}, {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2} };
		const int KingSteps[8][2] = { {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1} };
		const int DiagonalSteps[4][2] = { {1, 1}, {-1, 1}, {-1, -1}, {1, -1} };
		const int StraightSteps[4][2] = { {1, 0}, {0, 1}, {-1, 0}, {0, -1} };

		// Castling rights that survive a move touching each square.
		int CastlingMaskFor(int Square)
		{
			switch (Square)
			{
			case 0: return ~2;
			case 4: return ~3;
			case 7: return ~1;
			case 56: return ~8;
			case 60: return ~12;
			case 63: return ~4;
			default: return ~0;
			}
		}

		bool OnBoard(int File, int Rank) { return File >= 0 && File < 8 && Rank >= 0 && Rank < 8; }

		char PieceChar(int Piece)
		{
			static const char Chars[] = " pnbrqk";
			const char C = Chars[TypeOf(Piece)];
			return ColorOf(Piece) == White ? static_cast<char>(C - 'a' + 'A') : C;
		}
	}

	Position Position::Start()
	{
		Position P;
		P.SetFen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
		return P;
	}

	bool Position::SetFen(const std::string& Fen)
	{
		std::istringstream In(Fen);
		std::string Placement, SideText, CastleText, EpText;
		In >> Placement >> SideText >> CastleText >> EpText;
		if (Placement.empty() || SideText.empty())
		{
			return false;
		}
		int Half = 0, Full = 1;
		In >> Half >> Full;

		Board.fill(0);
		int Rank = 7, File = 0;
		for (char C : Placement)
		{
			if (C == '/') { --Rank; File = 0; continue; }
			if (C >= '1' && C <= '8') { File += C - '0'; continue; }
			int Type = NoType;
			switch (C | 0x20)
			{
			case 'p': Type = Pawn; break;
			case 'n': Type = Knight; break;
			case 'b': Type = Bishop; break;
			case 'r': Type = Rook; break;
			case 'q': Type = Queen; break;
			case 'k': Type = King; break;
			default: return false;
			}
			if (!OnBoard(File, Rank)) { return false; }
			Board[SquareAt(File, Rank)] = static_cast<int8_t>(MakePiece((C >= 'a') ? Black : White, Type));
			++File;
		}
		Side = (SideText == "b") ? Black : White;
		Castling = 0;
		for (char C : CastleText)
		{
			if (C == 'K') { Castling |= 1; }
			if (C == 'Q') { Castling |= 2; }
			if (C == 'k') { Castling |= 4; }
			if (C == 'q') { Castling |= 8; }
		}
		EnPassant = -1;
		if (EpText.size() == 2 && EpText[0] >= 'a' && EpText[0] <= 'h' && EpText[1] >= '1' && EpText[1] <= '8')
		{
			EnPassant = SquareAt(EpText[0] - 'a', EpText[1] - '1');
		}
		HalfMove = Half;
		FullMove = Full > 0 ? Full : 1;
		UndoStack.clear();
		History.clear();
		Hash = ComputeHash();
		return KingSquare(White) >= 0 && KingSquare(Black) >= 0;
	}

	std::string Position::Fen() const
	{
		std::string Out;
		for (int Rank = 7; Rank >= 0; --Rank)
		{
			int Empty = 0;
			for (int File = 0; File < 8; ++File)
			{
				const int P = Board[SquareAt(File, Rank)];
				if (!P) { ++Empty; continue; }
				if (Empty) { Out += static_cast<char>('0' + Empty); Empty = 0; }
				Out += PieceChar(P);
			}
			if (Empty) { Out += static_cast<char>('0' + Empty); }
			if (Rank) { Out += '/'; }
		}
		Out += Side == White ? " w " : " b ";
		std::string Castle;
		if (Castling & 1) { Castle += 'K'; }
		if (Castling & 2) { Castle += 'Q'; }
		if (Castling & 4) { Castle += 'k'; }
		if (Castling & 8) { Castle += 'q'; }
		Out += Castle.empty() ? "-" : Castle;
		Out += ' ';
		if (EnPassant >= 0)
		{
			Out += static_cast<char>('a' + FileOf(EnPassant));
			Out += static_cast<char>('1' + RankOf(EnPassant));
		}
		else
		{
			Out += '-';
		}
		Out += " " + std::to_string(HalfMove) + " " + std::to_string(FullMove);
		return Out;
	}

	uint64_t Position::ComputeHash() const
	{
		const ZobristKeys& Z = Zobrist();
		uint64_t H = 0;
		for (int S = 0; S < 64; ++S)
		{
			if (Board[S]) { H ^= Z.Pieces[Board[S]][S]; }
		}
		if (Side == Black) { H ^= Z.SideKey; }
		H ^= Z.CastlingKeys[Castling & 15];
		// The en passant square only changes the position when a capture is actually possible.
		if (EnPassant >= 0)
		{
			const int PawnRank = RankOf(EnPassant) + (Side == White ? -1 : 1);
			for (int DF : { -1, 1 })
			{
				const int F = FileOf(EnPassant) + DF;
				if (OnBoard(F, PawnRank) && Board[SquareAt(F, PawnRank)] == MakePiece(Side, Pawn))
				{
					H ^= Z.EnPassantKeys[FileOf(EnPassant)];
					break;
				}
			}
		}
		return H;
	}

	int Position::KingSquare(int InColor) const
	{
		const int K = MakePiece(InColor, King);
		for (int S = 0; S < 64; ++S)
		{
			if (Board[S] == K) { return S; }
		}
		return -1;
	}

	bool Position::IsAttacked(int Square, int ByColor) const
	{
		const int F = FileOf(Square), R = RankOf(Square);

		// A white pawn attacks upwards, so it sits one rank below the target.
		const int PawnRank = R + (ByColor == White ? -1 : 1);
		for (int DF : { -1, 1 })
		{
			if (OnBoard(F + DF, PawnRank) && Board[SquareAt(F + DF, PawnRank)] == MakePiece(ByColor, Pawn)) { return true; }
		}
		for (const auto& S : KnightSteps)
		{
			if (OnBoard(F + S[0], R + S[1]) && Board[SquareAt(F + S[0], R + S[1])] == MakePiece(ByColor, Knight)) { return true; }
		}
		for (const auto& S : KingSteps)
		{
			if (OnBoard(F + S[0], R + S[1]) && Board[SquareAt(F + S[0], R + S[1])] == MakePiece(ByColor, King)) { return true; }
		}
		auto Ray = [&](const int (*Steps)[2], int Count, int Slider) -> bool
		{
			for (int I = 0; I < Count; ++I)
			{
				int CF = F + Steps[I][0], CR = R + Steps[I][1];
				while (OnBoard(CF, CR))
				{
					const int P = Board[SquareAt(CF, CR)];
					if (P)
					{
						if (P == MakePiece(ByColor, Slider) || P == MakePiece(ByColor, Queen)) { return true; }
						break;
					}
					CF += Steps[I][0];
					CR += Steps[I][1];
				}
			}
			return false;
		};
		return Ray(DiagonalSteps, 4, Bishop) || Ray(StraightSteps, 4, Rook);
	}

	void Position::AddMove(std::vector<Move>& Out, int From, int To, uint8_t Flags) const
	{
		Move M;
		M.From = static_cast<uint8_t>(From);
		M.To = static_cast<uint8_t>(To);
		M.Flags = Flags;
		const bool Promotes = TypeOf(Board[From]) == Pawn && (RankOf(To) == 7 || RankOf(To) == 0);
		if (!Promotes)
		{
			Out.push_back(M);
			return;
		}
		for (int Type : { Queen, Rook, Bishop, Knight })
		{
			M.Promotion = static_cast<uint8_t>(Type);
			Out.push_back(M);
		}
	}

	void Position::GeneratePseudo(std::vector<Move>& Out) const
	{
		const int Us = Side, Them = Side ^ 1;
		for (int From = 0; From < 64; ++From)
		{
			const int P = Board[From];
			if (!P || ColorOf(P) != Us) { continue; }
			const int F = FileOf(From), R = RankOf(From);
			switch (TypeOf(P))
			{
			case Pawn:
			{
				const int Dir = Us == White ? 1 : -1;
				const int StartRank = Us == White ? 1 : 6;
				if (OnBoard(F, R + Dir) && !Board[SquareAt(F, R + Dir)])
				{
					AddMove(Out, From, SquareAt(F, R + Dir), FlagNone);
					if (R == StartRank && !Board[SquareAt(F, R + 2 * Dir)])
					{
						AddMove(Out, From, SquareAt(F, R + 2 * Dir), FlagDoublePush);
					}
				}
				for (int DF : { -1, 1 })
				{
					if (!OnBoard(F + DF, R + Dir)) { continue; }
					const int To = SquareAt(F + DF, R + Dir);
					if (Board[To] && ColorOf(Board[To]) == Them) { AddMove(Out, From, To, FlagCapture); }
					else if (To == EnPassant) { AddMove(Out, From, To, FlagCapture | FlagEnPassant); }
				}
				break;
			}
			case Knight:
			case King:
			{
				const auto& Steps = TypeOf(P) == Knight ? KnightSteps : KingSteps;
				for (const auto& S : Steps)
				{
					if (!OnBoard(F + S[0], R + S[1])) { continue; }
					const int To = SquareAt(F + S[0], R + S[1]);
					if (!Board[To]) { AddMove(Out, From, To, FlagNone); }
					else if (ColorOf(Board[To]) == Them) { AddMove(Out, From, To, FlagCapture); }
				}
				break;
			}
			default:
			{
				const int Type = TypeOf(P);
				auto Slide = [&](const int (*Steps)[2])
				{
					for (int I = 0; I < 4; ++I)
					{
						int CF = F + Steps[I][0], CR = R + Steps[I][1];
						while (OnBoard(CF, CR))
						{
							const int To = SquareAt(CF, CR);
							if (Board[To])
							{
								if (ColorOf(Board[To]) == Them) { AddMove(Out, From, To, FlagCapture); }
								break;
							}
							AddMove(Out, From, To, FlagNone);
							CF += Steps[I][0];
							CR += Steps[I][1];
						}
					}
				};
				if (Type == Bishop || Type == Queen) { Slide(DiagonalSteps); }
				if (Type == Rook || Type == Queen) { Slide(StraightSteps); }
				break;
			}
			}
		}

		// Castling: king and rook on their home squares, path empty, king never passes through check.
		const int Home = Us == White ? 0 : 56;
		const int ShortRight = Us == White ? 1 : 4, LongRight = Us == White ? 2 : 8;
		if (Board[Home + 4] == MakePiece(Us, King) && (Castling & (ShortRight | LongRight)) && !IsAttacked(Home + 4, Them))
		{
			if ((Castling & ShortRight) && Board[Home + 7] == MakePiece(Us, Rook) && !Board[Home + 5] && !Board[Home + 6]
				&& !IsAttacked(Home + 5, Them) && !IsAttacked(Home + 6, Them))
			{
				AddMove(Out, Home + 4, Home + 6, FlagCastle);
			}
			if ((Castling & LongRight) && Board[Home] == MakePiece(Us, Rook) && !Board[Home + 1] && !Board[Home + 2] && !Board[Home + 3]
				&& !IsAttacked(Home + 3, Them) && !IsAttacked(Home + 2, Them))
			{
				AddMove(Out, Home + 4, Home + 2, FlagCastle);
			}
		}
	}

	bool Position::MakeMove(const Move& M)
	{
		const int Us = Side;
		const int Piece = Board[M.From];
		Undo U{ M, Board[M.To], Castling, EnPassant, HalfMove, Hash };

		if (M.Flags & FlagEnPassant)
		{
			const int CaptureSquare = M.To + (Us == White ? -8 : 8);
			U.Captured = Board[CaptureSquare];
			Board[CaptureSquare] = 0;
		}
		Board[M.To] = static_cast<int8_t>(M.Promotion ? MakePiece(Us, M.Promotion) : Piece);
		Board[M.From] = 0;
		if (M.Flags & FlagCastle)
		{
			const int Home = Us == White ? 0 : 56;
			const bool Short = M.To == Home + 6;
			const int RookFrom = Short ? Home + 7 : Home;
			const int RookTo = Short ? Home + 5 : Home + 3;
			Board[RookTo] = Board[RookFrom];
			Board[RookFrom] = 0;
		}
		Castling &= CastlingMaskFor(M.From) & CastlingMaskFor(M.To);
		EnPassant = (M.Flags & FlagDoublePush) ? (M.From + M.To) / 2 : -1;
		HalfMove = (TypeOf(Piece) == Pawn || U.Captured) ? 0 : HalfMove + 1;
		if (Us == Black) { ++FullMove; }
		Side ^= 1;

		UndoStack.push_back(U);
		History.push_back(U.Hash);
		Hash = ComputeHash();

		if (InCheck(Us))
		{
			UnmakeMove();
			return false;
		}
		return true;
	}

	void Position::UnmakeMove()
	{
		if (UndoStack.empty()) { return; }
		const Undo U = UndoStack.back();
		UndoStack.pop_back();
		History.pop_back();

		Side ^= 1;
		const int Us = Side;
		if (Us == Black) { --FullMove; }
		const Move& M = U.M;
		Board[M.From] = static_cast<int8_t>(M.Promotion ? MakePiece(Us, Pawn) : Board[M.To]);
		if (M.Flags & FlagEnPassant)
		{
			Board[M.To] = 0;
			Board[M.To + (Us == White ? -8 : 8)] = static_cast<int8_t>(U.Captured);
		}
		else
		{
			Board[M.To] = static_cast<int8_t>(U.Captured);
		}
		if (M.Flags & FlagCastle)
		{
			const int Home = Us == White ? 0 : 56;
			const bool Short = M.To == Home + 6;
			const int RookFrom = Short ? Home + 7 : Home;
			const int RookTo = Short ? Home + 5 : Home + 3;
			Board[RookFrom] = Board[RookTo];
			Board[RookTo] = 0;
		}
		Castling = U.Castling;
		EnPassant = U.EnPassant;
		HalfMove = U.HalfMove;
		Hash = U.Hash;
	}

	void Position::GenerateLegal(std::vector<Move>& Out)
	{
		std::vector<Move> Pseudo;
		Pseudo.reserve(64);
		GeneratePseudo(Pseudo);
		Out.clear();
		for (const Move& M : Pseudo)
		{
			if (MakeMove(M))
			{
				UnmakeMove();
				Out.push_back(M);
			}
		}
	}

	std::vector<Move> Position::LegalMovesFrom(int Square)
	{
		std::vector<Move> All, Out;
		GenerateLegal(All);
		for (const Move& M : All)
		{
			if (M.From == Square) { Out.push_back(M); }
		}
		return Out;
	}

	int Position::RepetitionCount() const
	{
		// Only positions since the last capture or pawn move can repeat; same side to move
		// means every second entry.
		int Count = 0;
		const int Limit = static_cast<int>(History.size()) - HalfMove;
		for (int I = static_cast<int>(History.size()) - 2; I >= 0 && I >= Limit; I -= 2)
		{
			if (History[I] == Hash) { ++Count; }
		}
		return Count;
	}

	bool Position::InsufficientMaterial() const
	{
		int Minor = 0;
		int BishopSquareColors = 0; // bit 0 = light-square bishop seen, bit 1 = dark
		bool OnlyBishops = true;
		for (int S = 0; S < 64; ++S)
		{
			const int T = TypeOf(Board[S]);
			if (T == Pawn || T == Rook || T == Queen) { return false; }
			if (T == Knight) { ++Minor; OnlyBishops = false; }
			if (T == Bishop)
			{
				++Minor;
				BishopSquareColors |= ((FileOf(S) + RankOf(S)) & 1) ? 1 : 2;
			}
		}
		if (Minor <= 1) { return true; }
		// Any number of bishops all on squares of one color can never mate.
		return OnlyBishops && BishopSquareColors != 3;
	}

	Result Position::Status()
	{
		std::vector<Move> Moves;
		GenerateLegal(Moves);
		if (Moves.empty())
		{
			if (InCheck(Side)) { return Side == White ? Result::BlackWins : Result::WhiteWins; }
			return Result::Stalemate;
		}
		if (HalfMove >= 100) { return Result::FiftyMoves; }
		if (RepetitionCount() >= 2) { return Result::Repetition; }
		if (InsufficientMaterial()) { return Result::InsufficientMaterial; }
		return Result::Ongoing;
	}

	std::string Position::ToUci(const Move& M)
	{
		std::string Out;
		Out += static_cast<char>('a' + FileOf(M.From));
		Out += static_cast<char>('1' + RankOf(M.From));
		Out += static_cast<char>('a' + FileOf(M.To));
		Out += static_cast<char>('1' + RankOf(M.To));
		if (M.Promotion) { Out += " pnbrqk"[M.Promotion]; }
		return Out;
	}

	bool Position::FindLegal(const std::string& Uci, Move& Out)
	{
		std::vector<Move> Moves;
		GenerateLegal(Moves);
		for (const Move& M : Moves)
		{
			if (ToUci(M) == Uci)
			{
				Out = M;
				return true;
			}
		}
		return false;
	}

	std::string Position::ToSan(const Move& M, const char* Letters)
	{
		std::string San;
		const int Type = TypeOf(Board[M.From]);
		auto LetterOf = [Letters](int T) { return Letters[T == King ? 0 : T == Queen ? 1 : T == Rook ? 2 : T == Bishop ? 3 : 4]; };

		if (M.Flags & FlagCastle)
		{
			San = FileOf(M.To) == 6 ? "O-O" : "O-O-O";
		}
		else
		{
			if (Type == Pawn)
			{
				if (M.Flags & FlagCapture) { San += static_cast<char>('a' + FileOf(M.From)); }
			}
			else
			{
				San += LetterOf(Type);
				std::vector<Move> Moves;
				GenerateLegal(Moves);
				bool Ambiguous = false, SameFile = false, SameRank = false;
				for (const Move& Other : Moves)
				{
					if (Other.To != M.To || Other.From == M.From || TypeOf(Board[Other.From]) != Type) { continue; }
					Ambiguous = true;
					SameFile |= FileOf(Other.From) == FileOf(M.From);
					SameRank |= RankOf(Other.From) == RankOf(M.From);
				}
				if (Ambiguous)
				{
					if (!SameFile) { San += static_cast<char>('a' + FileOf(M.From)); }
					else if (!SameRank) { San += static_cast<char>('1' + RankOf(M.From)); }
					else
					{
						San += static_cast<char>('a' + FileOf(M.From));
						San += static_cast<char>('1' + RankOf(M.From));
					}
				}
			}
			if (M.Flags & FlagCapture) { San += 'x'; }
			San += static_cast<char>('a' + FileOf(M.To));
			San += static_cast<char>('1' + RankOf(M.To));
			if (M.Promotion)
			{
				San += '=';
				San += LetterOf(M.Promotion);
			}
		}

		if (MakeMove(M))
		{
			if (InCheck(Side))
			{
				std::vector<Move> Replies;
				GenerateLegal(Replies);
				San += Replies.empty() ? '#' : '+';
			}
			UnmakeMove();
		}
		return San;
	}

	uint64_t Perft(Position& Pos, int Depth)
	{
		if (Depth == 0) { return 1; }
		std::vector<Move> Moves;
		Pos.GeneratePseudo(Moves);
		uint64_t Nodes = 0;
		for (const Move& M : Moves)
		{
			if (!Pos.MakeMove(M)) { continue; }
			Nodes += Perft(Pos, Depth - 1);
			Pos.UnmakeMove();
		}
		return Nodes;
	}
}
