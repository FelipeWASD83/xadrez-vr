#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ChessPiece.generated.h"

class UCapsuleComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

UCLASS()
class AChessPiece : public AActor
{
	GENERATED_BODY()

public:
	AChessPiece();

	void Setup(int32 InType, int32 InColor);
	void SetType(int32 InType); // promotion swaps the mesh

	int32 GetPieceType() const { return PieceType; }
	int32 GetPieceColor() const { return PieceColor; }

	// Moves the piece to Target (base of the piece) over Duration seconds, in an arc of ArcHeight cm.
	void AnimateTo(const FVector& Target, float Duration, float ArcHeight);
	bool IsAnimating() const { return AnimTime < AnimDuration; }

	void SetHighlight(float Amount); // 0 = none, 1 = hovered
	void SetHeld(bool bHeld);

	// Height of the piece in cm; used to grab it by its middle.
	float GetHeight() const { return Height; }

	// The actor origin is the middle of the piece; these work with the point under its base.
	FVector GetBaseLocation() const { return GetActorLocation() - FVector(0.f, 0.f, Height * 0.5f); }
	void SetBaseLocation(const FVector& Base) { SetActorLocation(Base + FVector(0.f, 0.f, Height * 0.5f)); }

	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UCapsuleComponent> Collision;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Mesh;

private:
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> Material;

	int32 PieceType = 0;
	int32 PieceColor = 0;
	float Height = 5.f;

	FVector AnimStart = FVector::ZeroVector;
	FVector AnimEnd = FVector::ZeroVector;
	float AnimTime = 1.f;
	float AnimDuration = 0.f;
	float AnimArc = 0.f;
};
