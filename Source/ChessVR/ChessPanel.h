#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ChessPanel.generated.h"

class UBoxComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;
class UTextRenderComponent;

enum class EChessButton : uint8
{
	None,
	NewWhite,
	NewBlack,
	Level,
	PromoteQueen,
	PromoteRook,
	PromoteBishop,
	PromoteKnight,
};

// Floating panel standing on the table: status, last moves and big buttons that the laser
// (or the mouse) presses. Its front faces local +X.
UCLASS()
class AChessPanel : public AActor
{
	GENERATED_BODY()

public:
	AChessPanel();

	void SetStatus(const FString& Text, const FLinearColor& Color);
	void SetInfo(const FString& Text);
	void SetHint(const FString& Text);
	// Up to four buttons, top to bottom.
	void SetButtons(const TArray<TPair<EChessButton, FString>>& Buttons);

	EChessButton ButtonFromComponent(const UPrimitiveComponent* Component) const;
	void SetHovered(EChessButton Button);
	void Press(EChessButton Button);

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	static constexpr int32 MaxButtons = 4;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Backplate;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Stand;
	UPROPERTY()
	TObjectPtr<UTextRenderComponent> Title;
	UPROPERTY()
	TObjectPtr<UTextRenderComponent> Status;
	UPROPERTY()
	TObjectPtr<UTextRenderComponent> Info;
	UPROPERTY()
	TObjectPtr<UTextRenderComponent> Hint;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> ButtonMeshes;
	UPROPERTY()
	TArray<TObjectPtr<UTextRenderComponent>> ButtonLabels;
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> ButtonMaterials;

	TArray<EChessButton> ButtonIds;
	EChessButton Hovered = EChessButton::None;
	EChessButton Flashing = EChessButton::None;
	float FlashTime = 0.f;

	void UpdateButtonColors();
};
