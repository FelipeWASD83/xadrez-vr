#pragma once

#include "CoreMinimal.h"
#include "HAL/Runnable.h"
#include "HAL/ThreadSafeBool.h"

// Difficulty levels, weakest first. Elo 0 means Stockfish at full strength.
struct FChessLevel
{
	const TCHAR* NamePt;
	const TCHAR* NameEn;
	int32 SkillLevel;
	int32 Elo;
	int32 MoveTimeMs;
};

namespace ChessLevels
{
	int32 Count();
	const FChessLevel& Get(int32 Index);
	FString DisplayName(int32 Index);
}

// Runs Stockfish as a child process (UCI over pipes) on its own thread, one request at a time.
// The game thread never waits: it posts a request and polls for the answer every frame. Answers
// carry the game id of the request, so a new game in the middle of a search just drops the old answer.
class FStockfishEngine : public FRunnable
{
public:
	FStockfishEngine();
	virtual ~FStockfishEngine() override;

	void Start();
	void Shutdown();

	// Moves is the UCI move list from the start position, separated by spaces.
	void RequestMove(int32 GameId, const FString& Moves, int32 Level);
	bool PollResult(int32& OutGameId, FString& OutMove);

	bool IsReady() const { return bReady; }
	bool HasFailed() const { return bFailed; }
	FString GetEngineName() const;

	static FString FindExecutable();

	virtual uint32 Run() override;
	virtual void Stop() override { bStopping = true; }

private:
	struct FRequest
	{
		int32 GameId = 0;
		FString Moves;
		int32 Level = 0;
	};

	bool Launch();
	void Send(const FString& Line);
	bool WaitFor(const FString& Prefix, double TimeoutSeconds, FString* OutLine = nullptr);
	bool ReadLine(FString& OutLine);
	void CloseProcess();

	FRunnableThread* Thread = nullptr;
	FEvent* WakeEvent = nullptr;
	mutable FCriticalSection Lock;
	TArray<FRequest> Pending;
	TArray<TPair<int32, FString>> Results;
	FString EngineName;
	FThreadSafeBool bStopping = false;
	FThreadSafeBool bReady = false;
	FThreadSafeBool bFailed = false;

	bool IsProcessRunning() const;

	// Win32 handles: the process, our ends of the two pipes and the child's ends, which stay open
	// until the process is closed (see Launch).
	void* ProcessHandle = nullptr;
	void* StdOutRead = nullptr;
	void* ChildStdOut = nullptr;
	void* ChildStdIn = nullptr;
	void* StdInWrite = nullptr;
	FString ReadBuffer;
	int32 CurrentLevel = -1;
	int32 LastGameId = -1;
};
