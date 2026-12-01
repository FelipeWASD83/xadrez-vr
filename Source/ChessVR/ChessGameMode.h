#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ChessGameMode.generated.h"

class AChessBoard;
class AChessPanel;
class AChessRoom;

// Builds the room, the board and the panel, and runs the hidden test scenes
// (-ChessTest=board|select|promo|black|game|fps) that take screenshots and quit.
UCLASS()
class AChessGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AChessGameMode();

	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY()
	TObjectPtr<AChessRoom> Room;
	UPROPERTY()
	TObjectPtr<AChessPanel> Panel;
	UPROPERTY()
	TObjectPtr<AChessBoard> Board;

	FString TestScene;
	float TestClock = 0.f;
	int32 TestStep = 0;
	TArray<float> FrameTimes;
	TArray<float> GpuTimes;

	void TickTest(float DeltaSeconds);
	void Screenshot(const FString& Name) const;
	void Quit();
};
