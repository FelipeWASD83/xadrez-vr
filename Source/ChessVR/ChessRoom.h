#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ChessRoom.generated.h"

class USceneComponent;
class USkyLightComponent;
class UStaticMeshComponent;

// The room around the table, built in code: wooden floor, sage walls, rug, table, the empty chair
// of the opponent, a night window and a pendant lamp over the board. The floor is at Z = 0 and
// the table is centered on the origin.
UCLASS()
class AChessRoom : public AActor
{
	GENERATED_BODY()

public:
	AChessRoom();

	// Moves the empty chair to the side the computer plays.
	void SetOpponentSide(int32 PlayerColor);

	virtual void BeginPlay() override;

private:
	UPROPERTY()
	TObjectPtr<USceneComponent> OpponentChair;
	UPROPERTY()
	TObjectPtr<USkyLightComponent> SkyLight;

	UStaticMeshComponent* AddBox(USceneComponent* Parent, const FVector& Center, const FVector& SizeCm, UMaterialInterface* Material);
	UStaticMeshComponent* AddMesh(USceneComponent* Parent, const TCHAR* Shape, const FVector& Center, const FVector& SizeCm,
		UMaterialInterface* Material, const FRotator& Rotation = FRotator::ZeroRotator);
};
