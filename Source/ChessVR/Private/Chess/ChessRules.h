// Chess rules in plain C++ (no Unreal types), so the same file is compiled into the
// game module and into the standalone perft test (Tests/rules_test.cpp).
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace chess
{
	enum Color : int { White = 0, Black = 1 };
	enum PieceType : int { NoType = 0, Pawn = 1, Knight = 2, Bishop = 3, Rook = 4, Queen = 5, King = 6 };

	// A piece code is type | (color << 3); 0 is an empty square.
	inline int MakePiece(int InColor, int InType) { return InType | (InColor << 3); }
	inline int TypeOf(int Piece) { return Piece & 7; }
	inline int ColorOf(int Piece) { return Piece >> 3; }
	inline int FileOf(int Square) { return Square & 7; }
	inline int RankOf(int Square) { return Square >> 3; }
	inline int SquareAt(int File, int Rank) { return Rank * 8 + File; }

	enum MoveFlag : uint8_t
	{
		FlagNone = 0,
		FlagCapture = 1,
		FlagEnPassant = 2,
		FlagCastle = 4,
		FlagDoublePush = 8,
	};

	struct Move
	{
		uint8_t From = 0;
		uint8_t To = 0;
		uint8_t Promotion = 0; // PieceType or 0
		uint8_t Flags = 0;

		bool SameAs(const Move& Other) const { return From == Other.From && To == Other.To && Promotion == Other.Promotion; }
	};

	enum class Result
	{
		Ongoing,
		WhiteWins,      // black is checkmated
		BlackWins,      // white is checkmated
		Stalemate,
		FiftyMoves,
		Repetition,
		InsufficientMaterial,
	};

	class Position
	{
	public:
		std::array<int8_t, 64> Board{};
		int Side = White;
		int Castling = 0; // 1 = white short, 2 = white long, 4 = black short, 8 = black long
		int EnPassant = -1;
		int HalfMove = 0;
		int FullMove = 1;
		uint64_t Hash = 0;

		static Position Start();
		bool SetFen(const std::string& Fen);
		std::string Fen() const;

		bool IsAttacked(int Square, int ByColor) const;
		int KingSquare(int InColor) const;
		bool InCheck(int InColor) const { const int K = KingSquare(InColor); return K >= 0 && IsAttacked(K, InColor ^ 1); }

		void GeneratePseudo(std::vector<Move>& Out) const;
		void GenerateLegal(std::vector<Move>& Out);
		std::vector<Move> LegalMovesFrom(int Square);

		// Makes the move; returns false (and leaves the position unchanged) when it would
		// leave the mover's king in check.
		bool MakeMove(const Move& M);
		void UnmakeMove();

		Result Status();
		int RepetitionCount() const; // how many earlier positions equal the current one
		bool InsufficientMaterial() const;

		// SAN of a legal move in the current position. Letters are K Q R B N in English
		// and R D T B C in Portuguese.
		std::string ToSan(const Move& M, const char* Letters = "KQRBN");
		static std::string ToUci(const Move& M);
		bool FindLegal(const std::string& Uci, Move& Out);

	private:
		struct Undo
		{
			Move M;
			int Captured;
			int Castling;
			int EnPassant;
			int HalfMove;
			uint64_t Hash;
		};
		std::vector<Undo> UndoStack;
		std::vector<uint64_t> History; // hashes of earlier positions, oldest first

		uint64_t ComputeHash() const;
		void AddMove(std::vector<Move>& Out, int From, int To, uint8_t Flags) const;
	};

	uint64_t Perft(Position& Pos, int Depth);
}
