#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "ChessPlayer.generated.h"

class AChessBoard;
class AChessPanel;
class AChessPiece;
class UCameraComponent;
class UMotionControllerComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
enum class EChessButton : uint8;

// The seated player. In VR: head tracked, two Touch controllers with a laser each (trigger points
// and moves) and a grip that picks a piece up by hand. Without a headset the same laser comes from
// the mouse cursor (click or drag).
UCLASS()
class AChessPlayer : public APawn
{
	GENERATED_BODY()

public:
	AChessPlayer();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	// Puts the eyes at the seat of the side the player is on, facing the board.
	void Recenter();
	bool IsVR() const { return bVR; }

	// Test mode: aim the desktop laser at a world point as if the mouse were there.
	void SetTestAim(const FVector& Target) { TestAim = Target; bHasTestAim = true; }

private:
	struct FHand
	{
		bool bTrigger = false;
		bool bGrip = false;
		TWeakObjectPtr<AChessPiece> Held;       // grabbed with the grip
		FVector HoldOffset = FVector::ZeroVector;
		TWeakObjectPtr<AChessPiece> Dragged;    // dragged with the laser
		int32 DragFrom = -1;
		bool bDragMoved = false;
		bool bHasAnchor = false;
		FVector DragAnchor = FVector::ZeroVector; // laser point on the board plane when the drag began
		FVector DragBase = FVector::ZeroVector;   // piece base at that moment
		float Haptic = 0.f;
	};

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> Origin;
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UCameraComponent> Camera;
	UPROPERTY()
	TObjectPtr<UMotionControllerComponent> Grip[2];
	UPROPERTY()
	TObjectPtr<UMotionControllerComponent> Aim[2];
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> HandMesh[2];
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Beam[2];
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> BeamDot[2];
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> BeamMaterial[2];
	UPROPERTY()
	TObjectPtr<AChessBoard> Board;
	UPROPERTY()
	TObjectPtr<AChessPanel> Panel;
	UPROPERTY()
	TArray<TObjectPtr<AChessPiece>> Highlighted;

	FHand Hands[2];
	bool bVR = false;
	bool bMouseDown = false;
	int32 SeatColor = -1;
	float RecenterTimer = 0.f;
	int32 RecentersLeft = 2;
	float HeightOffset = 0.f;
	FVector TestAim = FVector::ZeroVector;
	bool bHasTestAim = false;

	bool FindWorld();
	void UpdateHand(int32 Index, const FVector& RayStart, const FVector& RayDir, bool bTriggerNow, bool bGripNow,
		const FVector& GripPoint, float DeltaSeconds, EChessButton& OutHovered, int32& OutHoverSquare);
	AChessPiece* NearestPickable(const FVector& Point, float MaxDistance) const;
	void Pulse(int32 Index, float Strength);
	bool KeyDown(const FKey& Click, const FKey& Axis, bool bWasDown) const;
};
