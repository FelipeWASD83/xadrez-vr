#include "StockfishEngine.h"

#include "ChessVR.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "HAL/RunnableThread.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

#include "Windows/AllowWindowsPlatformTypes.h"
#include <windows.h>
#include "Windows/HideWindowsPlatformTypes.h"

namespace
{
	const FChessLevel Levels[] = {
		{ TEXT("Iniciante"), TEXT("Beginner"), 0, 0, 150 },
		{ TEXT("Fácil"), TEXT("Easy"), 20, 1400, 500 },
		{ TEXT("Médio"), TEXT("Medium"), 20, 1800, 800 },
		{ TEXT("Difícil"), TEXT("Hard"), 20, 2300, 1200 },
		{ TEXT("Mestre"), TEXT("Master"), 20, 2800, 1500 },
		{ TEXT("Invencível"), TEXT("Unbeatable"), 20, 0, 2500 },
	};
}

int32 ChessLevels::Count()
{
	return UE_ARRAY_COUNT(Levels);
}

const FChessLevel& ChessLevels::Get(int32 Index)
{
	return Levels[FMath::Clamp(Index, 0, Count() - 1)];
}

FString ChessLevels::DisplayName(int32 Index)
{
	const FChessLevel& L = Get(Index);
	FString Name = ChessVR::Tr(L.NamePt, L.NameEn);
	if (L.Elo > 0)
	{
		Name += FString::Printf(TEXT(" (%d)"), L.Elo);
	}
	return Name;
}

FStockfishEngine::FStockfishEngine()
{
	WakeEvent = FPlatformProcess::GetSynchEventFromPool(false);
}

FStockfishEngine::~FStockfishEngine()
{
	Shutdown();
	FPlatformProcess::ReturnSynchEventToPool(WakeEvent);
	WakeEvent = nullptr;
}

void FStockfishEngine::Start()
{
	if (!Thread)
	{
		Thread = FRunnableThread::Create(this, TEXT("Stockfish"), 0, TPri_BelowNormal);
	}
}

void FStockfishEngine::Shutdown()
{
	if (Thread)
	{
		bStopping = true;
		WakeEvent->Trigger();
		Thread->WaitForCompletion();
		delete Thread;
		Thread = nullptr;
	}
}

void FStockfishEngine::RequestMove(int32 GameId, const FString& Moves, int32 Level)
{
	{
		FScopeLock Guard(&Lock);
		Pending.Reset();
		Pending.Add({ GameId, Moves, Level });
	}
	WakeEvent->Trigger();
}

bool FStockfishEngine::PollResult(int32& OutGameId, FString& OutMove)
{
	FScopeLock Guard(&Lock);
	if (Results.IsEmpty())
	{
		return false;
	}
	OutGameId = Results[0].Key;
	OutMove = Results[0].Value;
	Results.RemoveAt(0);
	return true;
}

FString FStockfishEngine::GetEngineName() const
{
	FScopeLock Guard(&Lock);
	return EngineName;
}

FString FStockfishEngine::FindExecutable()
{
	FString Custom;
	if (FParse::Value(FCommandLine::Get(), TEXT("stockfish="), Custom) && FPaths::FileExists(Custom))
	{
		return Custom;
	}

	TArray<FString> Candidates;
	const FString Path = FPlatformMisc::GetEnvironmentVariable(TEXT("PATH"));
	TArray<FString> Dirs;
	Path.ParseIntoArray(Dirs, TEXT(";"));
	for (const FString& Dir : Dirs)
	{
		Candidates.Add(FPaths::Combine(Dir, TEXT("stockfish.exe")));
	}
	const FString Local = FPlatformMisc::GetEnvironmentVariable(TEXT("LOCALAPPDATA"));
	Candidates.Add(FPaths::Combine(Local, TEXT("Microsoft/WinGet/Links/stockfish.exe")));
	for (const FString& Candidate : Candidates)
	{
		if (FPaths::FileExists(Candidate))
		{
			return Candidate;
		}
	}

	// winget keeps the real executable in a versioned package folder.
	TArray<FString> PackageDirs;
	const FString Packages = FPaths::Combine(Local, TEXT("Microsoft/WinGet/Packages"));
	IFileManager::Get().FindFiles(PackageDirs, *FPaths::Combine(Packages, TEXT("Stockfish.Stockfish*")), false, true);
	for (const FString& Dir : PackageDirs)
	{
		TArray<FString> Found;
		IFileManager::Get().FindFilesRecursive(Found, *FPaths::Combine(Packages, Dir), TEXT("stockfish*.exe"), true, false);
		if (Found.Num())
		{
			Found.Sort();
			return Found[0];
		}
	}
	return FString();
}

bool FStockfishEngine::Launch()
{
	const FString Exe = FindExecutable();
	if (Exe.IsEmpty())
	{
		UE_LOG(LogChessVR, Warning, TEXT("CHESSVR: Stockfish not found"));
		return false;
	}
	UE_LOG(LogChessVR, Display, TEXT("CHESSVR: starting %s"), *Exe);

	// Win32 directly: pipes for stdin and stdout (stderr goes to stdout), an explicit inherit list so
	// the child gets only these handles, no console window.
	SECURITY_ATTRIBUTES Attr{};
	Attr.nLength = sizeof(Attr);
	Attr.bInheritHandle = 1;
	HANDLE OutRead = nullptr, OutWrite = nullptr, InRead = nullptr, InWrite = nullptr;
	if (!::CreatePipe(&OutRead, &OutWrite, &Attr, 0) || !::CreatePipe(&InRead, &InWrite, &Attr, 0))
	{
		UE_LOG(LogChessVR, Warning, TEXT("CHESSVR: could not create pipes"));
		return false;
	}
	StdOutRead = OutRead;
	StdInWrite = InWrite;
	ChildStdOut = OutWrite;
	ChildStdIn = InRead;

	STARTUPINFOEXW StartupEx{};
	StartupEx.StartupInfo.cb = sizeof(StartupEx);
	StartupEx.StartupInfo.dwFlags = STARTF_USESHOWWINDOW | STARTF_USESTDHANDLES;
	StartupEx.StartupInfo.wShowWindow = SW_HIDE;
	StartupEx.StartupInfo.hStdInput = InRead;
	StartupEx.StartupInfo.hStdOutput = OutWrite;
	StartupEx.StartupInfo.hStdError = OutWrite;
	HANDLE Inherit[2] = { OutWrite, InRead };
	SIZE_T ListSize = 0;
	::InitializeProcThreadAttributeList(nullptr, 1, 0, &ListSize);
	TArray<uint8> ListBuffer;
	ListBuffer.SetNumZeroed(static_cast<int32>(ListSize));
	StartupEx.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(ListBuffer.GetData());
	if (!::InitializeProcThreadAttributeList(StartupEx.lpAttributeList, 1, 0, &ListSize)
		// 0x00020002 is PROC_THREAD_ATTRIBUTE_HANDLE_LIST (the macro needs TRUE/FALSE, which UE hides).
		|| !::UpdateProcThreadAttribute(StartupEx.lpAttributeList, 0, 0x00020002, Inherit, sizeof(Inherit), nullptr, nullptr))
	{
		UE_LOG(LogChessVR, Warning, TEXT("CHESSVR: could not set up the handle list"));
		return false;
	}

	FString CommandLine = FString::Printf(TEXT("\"%s\""), *Exe);
	PROCESS_INFORMATION Info{};
	// Below-normal priority keeps the VR frame rate steady while the engine searches.
	const bool bCreated = ::CreateProcessW(nullptr, CommandLine.GetCharArray().GetData(), nullptr, nullptr, 1,
		BELOW_NORMAL_PRIORITY_CLASS | CREATE_NEW_PROCESS_GROUP | CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT,
		nullptr, *FPaths::GetPath(Exe), &StartupEx.StartupInfo, &Info) != 0;
	::DeleteProcThreadAttributeList(StartupEx.lpAttributeList);
	if (!bCreated)
	{
		UE_LOG(LogChessVR, Warning, TEXT("CHESSVR: could not start %s (error %u)"), *Exe, ::GetLastError());
		return false;
	}
	::CloseHandle(Info.hThread);
	ProcessHandle = Info.hProcess;

	Send(TEXT("uci"));
	FString IdLine;
	while (!bStopping)
	{
		FString Line;
		if (!WaitFor(TEXT(""), 10.0, &Line))
		{
			UE_LOG(LogChessVR, Warning, TEXT("CHESSVR: no answer to 'uci' (running=%d)"), IsProcessRunning() ? 1 : 0);
			return false;
		}
		if (Line.StartsWith(TEXT("id name ")))
		{
			FScopeLock Guard(&Lock);
			EngineName = Line.Mid(8);
		}
		if (Line == TEXT("uciok"))
		{
			break;
		}
	}
	const int32 Threads = FMath::Clamp(FPlatformMisc::NumberOfCoresIncludingHyperthreads() / 2, 1, 16);
	Send(FString::Printf(TEXT("setoption name Threads value %d"), Threads));
	Send(TEXT("setoption name Hash value 512"));
	Send(TEXT("isready"));
	if (!WaitFor(TEXT("readyok"), 10.0))
	{
		UE_LOG(LogChessVR, Warning, TEXT("CHESSVR: no 'readyok' after setup"));
		return false;
	}
	UE_LOG(LogChessVR, Display, TEXT("CHESSVR: engine ready: %s (%s, %d threads)"), *GetEngineName(), *Exe, Threads);
	return true;
}

void FStockfishEngine::Send(const FString& Line)
{
	if (!StdInWrite)
	{
		return;
	}
	FTCHARToUTF8 Utf8(*(Line + TEXT("\n")));
	DWORD Written = 0;
	::WriteFile(StdInWrite, Utf8.Get(), Utf8.Length(), &Written, nullptr);
}

bool FStockfishEngine::IsProcessRunning() const
{
	return ProcessHandle && ::WaitForSingleObject(ProcessHandle, 0) == WAIT_TIMEOUT;
}

bool FStockfishEngine::ReadLine(FString& OutLine)
{
	int32 Newline = INDEX_NONE;
	if (!ReadBuffer.FindChar(TEXT('\n'), Newline))
	{
		DWORD Available = 0;
		const bool bPeek = StdOutRead && ::PeekNamedPipe(StdOutRead, nullptr, 0, nullptr, &Available, nullptr);
		if (bPeek && Available > 0)
		{
			TArray<ANSICHAR> Bytes;
			Bytes.SetNumUninitialized(Available + 1);
			DWORD Read = 0;
			if (::ReadFile(StdOutRead, Bytes.GetData(), Available, &Read, nullptr))
			{
				Bytes[Read] = 0;
				ReadBuffer += UTF8_TO_TCHAR(Bytes.GetData());
			}
		}
		if (!ReadBuffer.FindChar(TEXT('\n'), Newline))
		{
			return false;
		}
	}
	OutLine = ReadBuffer.Left(Newline).TrimEnd();
	ReadBuffer.RightChopInline(Newline + 1);
	return true;
}

bool FStockfishEngine::WaitFor(const FString& Prefix, double TimeoutSeconds, FString* OutLine)
{
	const double End = FPlatformTime::Seconds() + TimeoutSeconds;
	while (!bStopping && FPlatformTime::Seconds() < End)
	{
		FString Line;
		if (ReadLine(Line))
		{
			// An empty prefix means "any line" (FString::StartsWith is false for an empty prefix).
			if (Prefix.IsEmpty() || Line.StartsWith(Prefix))
			{
				if (OutLine)
				{
					*OutLine = Line;
				}
				return true;
			}
			continue;
		}
		if (!IsProcessRunning())
		{
			return false;
		}
		FPlatformProcess::Sleep(0.003f);
	}
	return false;
}

uint32 FStockfishEngine::Run()
{
	if (!Launch())
	{
		bFailed = true;
		CloseProcess();
		return 1;
	}
	bReady = true;

	while (!bStopping)
	{
		FRequest Request;
		bool bHave = false;
		{
			FScopeLock Guard(&Lock);
			if (Pending.Num())
			{
				Request = Pending.Pop();
				bHave = true;
			}
		}
		if (!bHave)
		{
			WakeEvent->Wait(200);
			continue;
		}

		const FChessLevel& Level = ChessLevels::Get(Request.Level);
		if (Request.Level != CurrentLevel)
		{
			Send(FString::Printf(TEXT("setoption name UCI_LimitStrength value %s"), Level.Elo > 0 ? TEXT("true") : TEXT("false")));
			if (Level.Elo > 0)
			{
				Send(FString::Printf(TEXT("setoption name UCI_Elo value %d"), Level.Elo));
			}
			Send(FString::Printf(TEXT("setoption name Skill Level value %d"), Level.SkillLevel));
			CurrentLevel = Request.Level;
		}
		if (Request.GameId != LastGameId)
		{
			Send(TEXT("ucinewgame"));
			LastGameId = Request.GameId;
		}
		Send(TEXT("isready"));
		if (!WaitFor(TEXT("readyok"), 10.0))
		{
			bFailed = true;
			break;
		}
		Send(Request.Moves.IsEmpty() ? FString(TEXT("position startpos")) : TEXT("position startpos moves ") + Request.Moves);
		Send(FString::Printf(TEXT("go movetime %d"), Level.MoveTimeMs));

		FString Line;
		if (!WaitFor(TEXT("bestmove"), Level.MoveTimeMs / 1000.0 + 20.0, &Line))
		{
			bFailed = true;
			break;
		}
		TArray<FString> Parts;
		Line.ParseIntoArrayWS(Parts);
		FScopeLock Guard(&Lock);
		Results.Add({ Request.GameId, Parts.Num() > 1 ? Parts[1] : FString() });
	}

	CloseProcess();
	return 0;
}

void FStockfishEngine::CloseProcess()
{
	if (ProcessHandle)
	{
		Send(TEXT("quit"));
		if (::WaitForSingleObject(ProcessHandle, 1000) == WAIT_TIMEOUT)
		{
			::TerminateProcess(ProcessHandle, 1);
		}
		::CloseHandle(ProcessHandle);
		ProcessHandle = nullptr;
	}
	if (StdOutRead)
	{
		::CloseHandle(StdOutRead);
		StdOutRead = nullptr;
	}
	if (StdInWrite)
	{
		::CloseHandle(StdInWrite);
		StdInWrite = nullptr;
	}
	if (ChildStdOut)
	{
		::CloseHandle(ChildStdOut);
		ChildStdOut = nullptr;
	}
	if (ChildStdIn)
	{
		::CloseHandle(ChildStdIn);
		ChildStdIn = nullptr;
	}
	bReady = false;
}
