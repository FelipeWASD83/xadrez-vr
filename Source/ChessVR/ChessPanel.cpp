#include "ChessPanel.h"

#include "ChessVR.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	constexpr float PanelWidth = 32.f;
	constexpr float PanelHeight = 46.f;
	constexpr float ButtonWidth = 27.f;
	constexpr float ButtonHeight = 4.6f;
	const float ButtonZ[] = { 2.5f, -3.3f, -9.1f, -14.9f };

	const FLinearColor PanelColor(0.030f, 0.034f, 0.042f);
	const FLinearColor ButtonColor(0.085f, 0.11f, 0.15f);
	const FLinearColor ButtonHoverColor(0.85f, 0.52f, 0.14f);
	const FLinearColor ButtonFlashColor(1.0f, 0.85f, 0.45f);
	const FLinearColor TextColor(0.92f, 0.90f, 0.85f);

	UTextRenderComponent* MakeText(AActor* Owner, USceneComponent* Parent, const FName Name, float Z, float Size, const FLinearColor& Color)
	{
		UTextRenderComponent* Text = Owner->CreateDefaultSubobject<UTextRenderComponent>(Name);
		Text->SetupAttachment(Parent);
		Text->SetRelativeLocation(FVector(0.8f, 0.f, Z));
		Text->SetHorizontalAlignment(EHTA_Center);
		Text->SetVerticalAlignment(EVRTA_TextCenter);
		Text->SetWorldSize(Size);
		Text->SetTextRenderColor(Color.ToFColor(true));
		Text->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Text->SetCastShadow(false);
		return Text;
	}

	UStaticMeshComponent* MakeBox(AActor* Owner, USceneComponent* Parent, const FName Name, const FVector& Location, const FVector& SizeCm)
	{
		UStaticMeshComponent* Box = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Box->SetupAttachment(Parent);
		Box->SetRelativeLocation(Location);
		Box->SetRelativeScale3D(SizeCm / 100.f);
		Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return Box;
	}
}

AChessPanel::AChessPanel()
{
	PrimaryActorTick.bCanEverTick = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Backplate = MakeBox(this, Root, TEXT("Backplate"), FVector::ZeroVector, FVector(1.2f, PanelWidth, PanelHeight));
	// A small foot under the panel so it reads as standing on the table.
	Stand = MakeBox(this, Root, TEXT("Stand"), FVector(-1.5f, 0.f, -PanelHeight * 0.5f - 0.6f), FVector(9.f, 14.f, 1.2f));

	Title = MakeText(this, Root, TEXT("Title"), 19.f, 3.0f, FLinearColor(0.95f, 0.72f, 0.30f));
	Status = MakeText(this, Root, TEXT("Status"), 13.6f, 1.9f, TextColor);
	Info = MakeText(this, Root, TEXT("Info"), 8.6f, 1.35f, FLinearColor(0.70f, 0.72f, 0.75f));
	Hint = MakeText(this, Root, TEXT("Hint"), -20.0f, 1.0f, FLinearColor(0.55f, 0.57f, 0.60f));

	for (int32 I = 0; I < MaxButtons; ++I)
	{
		UStaticMeshComponent* Button = MakeBox(this, Root, *FString::Printf(TEXT("Button%d"), I), FVector(0.5f, 0.f, ButtonZ[I]),
			FVector(1.2f, ButtonWidth, ButtonHeight));
		Button->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Button->SetCollisionResponseToAllChannels(ECR_Ignore);
		Button->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Button->SetCastShadow(false);
		ButtonMeshes.Add(Button);

		UTextRenderComponent* Label = MakeText(this, Root, *FString::Printf(TEXT("Label%d"), I), ButtonZ[I], 1.5f, TextColor);
		Label->SetRelativeLocation(FVector(1.3f, 0.f, ButtonZ[I]));
		ButtonLabels.Add(Label);
	}
}

void AChessPanel::BeginPlay()
{
	Super::BeginPlay();

	UStaticMesh* Cube = ChessVR::EngineMesh(TEXT("Cube"));
	Backplate->SetStaticMesh(Cube);
	Backplate->SetMaterial(0, ChessVR::MakeSurface(this, nullptr, PanelColor, 0.6f, 1.f, 0.3f));
	Stand->SetStaticMesh(Cube);
	Stand->SetMaterial(0, ChessVR::MakeSurface(this, TEXT("T_Walnut"), FLinearColor(0.8f, 0.8f, 0.8f), 0.45f));

	for (UStaticMeshComponent* Button : ButtonMeshes)
	{
		Button->SetStaticMesh(Cube);
		UMaterialInstanceDynamic* Mid = ChessVR::MakeGlow(this, ButtonColor, 1.f, false);
		Button->SetMaterial(0, Mid);
		ButtonMaterials.Add(Mid);
	}
	Title->SetText(FText::FromString(ChessVR::Tr(TEXT("Xadrez VR"), TEXT("Chess VR"))));
	UpdateButtonColors();
}

void AChessPanel::SetStatus(const FString& Text, const FLinearColor& Color)
{
	Status->SetText(FText::FromString(Text));
	Status->SetTextRenderColor(Color.ToFColor(true));
}

void AChessPanel::SetInfo(const FString& Text)
{
	Info->SetText(FText::FromString(Text));
}

void AChessPanel::SetHint(const FString& Text)
{
	Hint->SetText(FText::FromString(Text));
}

void AChessPanel::SetButtons(const TArray<TPair<EChessButton, FString>>& Buttons)
{
	ButtonIds.Reset();
	for (int32 I = 0; I < MaxButtons; ++I)
	{
		const bool bUsed = Buttons.IsValidIndex(I);
		ButtonIds.Add(bUsed ? Buttons[I].Key : EChessButton::None);
		ButtonMeshes[I]->SetVisibility(bUsed);
		ButtonMeshes[I]->SetCollisionEnabled(bUsed ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
		ButtonLabels[I]->SetVisibility(bUsed);
		ButtonLabels[I]->SetText(FText::FromString(bUsed ? Buttons[I].Value : FString()));
	}
	UpdateButtonColors();
}

EChessButton AChessPanel::ButtonFromComponent(const UPrimitiveComponent* Component) const
{
	for (int32 I = 0; I < ButtonMeshes.Num(); ++I)
	{
		if (ButtonMeshes[I] == Component && ButtonIds.IsValidIndex(I))
		{
			return ButtonIds[I];
		}
	}
	return EChessButton::None;
}

void AChessPanel::SetHovered(EChessButton Button)
{
	if (Hovered != Button)
	{
		Hovered = Button;
		UpdateButtonColors();
	}
}

void AChessPanel::Press(EChessButton Button)
{
	Flashing = Button;
	FlashTime = 0.18f;
	UpdateButtonColors();
}

void AChessPanel::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (FlashTime > 0.f)
	{
		FlashTime -= DeltaSeconds;
		if (FlashTime <= 0.f)
		{
			Flashing = EChessButton::None;
			UpdateButtonColors();
		}
	}
}

void AChessPanel::UpdateButtonColors()
{
	for (int32 I = 0; I < ButtonMaterials.Num() && I < ButtonIds.Num(); ++I)
	{
		const EChessButton Id = ButtonIds[I];
		FLinearColor Color = ButtonColor;
		if (Id != EChessButton::None && Id == Flashing)
		{
			Color = ButtonFlashColor;
		}
		else if (Id != EChessButton::None && Id == Hovered)
		{
			Color = ButtonHoverColor;
		}
		ButtonMaterials[I]->SetVectorParameterValue(TEXT("Color"), Color);
	}
}
