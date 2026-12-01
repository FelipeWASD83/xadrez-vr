#include "ChessGameMode.h"

#include "ChessBoard.h"
#include "ChessPanel.h"
#include "ChessPlayer.h"
#include "ChessRoom.h"
#include "ChessVR.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerStart.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "RHI.h"
#include "UnrealClient.h"

AChessGameMode::AChessGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = AChessPlayer::StaticClass();
}

void AChessGameMode::StartPlay()
{
	FParse::Value(FCommandLine::Get(), TEXT("ChessTest="), TestScene);
	if (!TestScene.IsEmpty())
	{
		UE_LOG(LogChessVR, Display, TEXT("CHESSVR: test scene '%s'"), *TestScene);
	}

	UWorld* World = GetWorld();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	// The map is empty; the player needs a start spot (the pawn recenters itself to the seat anyway).
	World->SpawnActor<APlayerStart>(APlayerStart::StaticClass(), FTransform(FRotator(0.f, 90.f, 0.f), FVector(0.f, -50.f, 100.f)), Params);
	Room = World->SpawnActor<AChessRoom>(AChessRoom::StaticClass(), FTransform::Identity, Params);
	Panel = World->SpawnActor<AChessPanel>(AChessPanel::StaticClass(), FTransform(FVector(-50.f, 0.f, ChessVR::TableTop + 24.f)), Params);
	Board = World->SpawnActorDeferred<AChessBoard>(AChessBoard::StaticClass(), FTransform(FVector(0.f, 0.f, ChessVR::TableTop)));
	Board->SetPanel(Panel);
	Board->FinishSpawning(FTransform(FVector(0.f, 0.f, ChessVR::TableTop)));

	Super::StartPlay();
}

void AChessGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!TestScene.IsEmpty())
	{
		TickTest(DeltaSeconds);
	}
}

void AChessGameMode::Screenshot(const FString& Name) const
{
	const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("ChessTest") / (Name + TEXT(".png")));
	FScreenshotRequest::RequestScreenshot(Path, false, false);
	UE_LOG(LogChessVR, Display, TEXT("CHESSVR: screenshot %s"), *Path);
}

void AChessGameMode::Quit()
{
	UKismetSystemLibrary::QuitGame(this, nullptr, EQuitPreference::Quit, false);
}

void AChessGameMode::TickTest(float DeltaSeconds)
{
	TestClock += DeltaSeconds;
	auto Step = [this](int32 Index, float At) { return TestStep == Index && TestClock >= At; };
	AChessPlayer* Player = Cast<AChessPlayer>(UGameplayStatics::GetPlayerPawn(this, 0));

	if (TestScene == TEXT("board"))
	{
		if (Step(0, 4.f)) { Screenshot(TEXT("board")); ++TestStep; }
		if (Step(1, 5.f)) { Quit(); ++TestStep; }
	}
	else if (TestScene == TEXT("select"))
	{
		if (Step(0, 3.f))
		{
			Board->Select(chess::SquareAt(4, 1)); // e2
			if (Player)
			{
				Player->SetTestAim(Board->SquareCenter(chess::SquareAt(4, 3))); // e4
			}
			++TestStep;
		}
		if (Step(1, 4.f)) { Screenshot(TEXT("select")); ++TestStep; }
		if (Step(2, 5.f)) { Quit(); ++TestStep; }
	}
	else if (TestScene == TEXT("promo"))
	{
		if (Step(0, 2.f))
		{
			Board->PlayMovesForTest({ TEXT("a2a4"), TEXT("h7h6"), TEXT("a4a5"), TEXT("h6h5"), TEXT("a5a6"), TEXT("h5h4"), TEXT("a6b7"), TEXT("h4h3") });
			++TestStep;
		}
		if (Step(1, 3.f))
		{
			const bool bStarted = Board->TryPlayerMove(chess::SquareAt(1, 6), chess::SquareAt(0, 7), false); // bxa8
			UE_LOG(LogChessVR, Display, TEXT("CHESSVR: promotion started=%d state=%d"), bStarted ? 1 : 0, (int32)Board->GetState());
			++TestStep;
		}
		if (Step(2, 4.f)) { Screenshot(TEXT("promo_choice")); ++TestStep; }
		if (Step(3, 4.5f)) { Board->OnButton(EChessButton::PromoteKnight); ++TestStep; }
		if (Step(4, 5.2f)) { Screenshot(TEXT("promo_done")); ++TestStep; }
		if (Step(5, 6.f)) { Quit(); ++TestStep; }
	}
	else if (TestScene == TEXT("black"))
	{
		if (Step(0, 1.5f)) { Board->NewGame(chess::Black); ++TestStep; }
		if (Step(1, 6.f)) { Screenshot(TEXT("black")); ++TestStep; }
		if (Step(2, 7.f)) { Quit(); ++TestStep; }
	}
	else if (TestScene == TEXT("game"))
	{
		if (Step(0, 1.5f)) { Board->SetAutoPlay(true, 0); ++TestStep; }
		const bool bDone = Board->GetState() == EChessState::GameOver || Board->GetPlyCount() >= 30 || TestClock > 70.f;
		if (TestStep == 1 && bDone)
		{
			Board->SetAutoPlay(false, 0);
			UE_LOG(LogChessVR, Display, TEXT("CHESSVR: game test reached %d plies, state %d"), Board->GetPlyCount(), (int32)Board->GetState());
			TestClock = 100.f;
			++TestStep;
		}
		if (Step(2, 101.f)) { Screenshot(TEXT("game")); ++TestStep; }
		if (Step(3, 102.f)) { Quit(); ++TestStep; }
	}
	else if (TestScene == TEXT("fps"))
	{
		if (Step(0, 1.f))
		{
			GEngine->bSmoothFrameRate = false;
			GEngine->SetMaxFPS(0.f);
			GEngine->Exec(GetWorld(), TEXT("r.VSync 0"));
			GEngine->Exec(GetWorld(), TEXT("t.MaxFPS 0"));
			Board->SetAutoPlay(true, 0);
			++TestStep;
		}
		if (TestClock > 5.f && TestClock <= 20.f)
		{
			FrameTimes.Add(DeltaSeconds);
			GpuTimes.Add(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0)));
		}
		if (Step(1, 20.f))
		{
			Screenshot(TEXT("fps"));
			TArray<float> Sorted = FrameTimes;
			Sorted.Sort();
			const float Median = Sorted.Num() ? Sorted[Sorted.Num() / 2] : 0.f;
			const float Worst5 = Sorted.Num() ? Sorted[FMath::Min(Sorted.Num() - 1, (int32)(Sorted.Num() * 0.95f))] : 0.f;
			TArray<float> Gpu = GpuTimes;
			Gpu.Sort();
			const FIntPoint Size = GEngine->GameViewport ? GEngine->GameViewport->Viewport->GetSizeXY() : FIntPoint::ZeroValue;
			const FString Report = FString::Printf(TEXT("resolution=%dx%d frames=%d fps_median=%.1f fps_5worst=%.1f gpu_ms=%.2f rhi=%s\n"),
				Size.X, Size.Y, Sorted.Num(), Median > 0.f ? 1.f / Median : 0.f, Worst5 > 0.f ? 1.f / Worst5 : 0.f,
				Gpu.Num() ? Gpu[Gpu.Num() / 2] : 0.f, GDynamicRHI ? GDynamicRHI->GetName() : TEXT("?"));
			FFileHelper::SaveStringToFile(Report, *(FPaths::ProjectSavedDir() / TEXT("ChessTest") / TEXT("fps.txt")));
			UE_LOG(LogChessVR, Display, TEXT("CHESSVR: %s"), *Report);
			Board->SetAutoPlay(false, 0);
			++TestStep;
		}
		if (Step(2, 21.f)) { Quit(); ++TestStep; }
	}
	else
	{
		UE_LOG(LogChessVR, Warning, TEXT("CHESSVR: unknown test scene '%s'"), *TestScene);
		Quit();
		TestScene.Reset();
	}
}
