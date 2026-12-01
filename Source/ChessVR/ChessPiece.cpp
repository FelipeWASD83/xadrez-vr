#include "ChessPiece.h"

#include "ChessRules.h"
#include "ChessVR.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	// The imported knight looks down -X; rotate it so a white knight faces the black side (+Y).
	constexpr float KnightYawOffset = 90.f;

	const FLinearColor WhiteTint(0.80f, 0.78f, 0.73f);
	const FLinearColor BlackTint(0.022f, 0.022f, 0.026f);
}

AChessPiece::AChessPiece()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Collision = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Collision"));
	Collision->SetCollisionProfileName(TEXT("NoCollision"));
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	RootComponent = Collision;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Collision);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetMobility(EComponentMobility::Movable);
}

void AChessPiece::Setup(int32 InType, int32 InColor)
{
	PieceColor = InColor;
	Material = ChessVR::MakeSurface(this, nullptr, InColor == chess::White ? WhiteTint : BlackTint, InColor == chess::White ? 0.38f : 0.30f);
	SetType(InType);
}

void AChessPiece::SetType(int32 InType)
{
	PieceType = InType;
	UStaticMesh* StaticMesh = ChessVR::PieceMesh(InType);
	Mesh->SetStaticMesh(StaticMesh);
	if (Material)
	{
		Mesh->SetMaterial(0, Material);
	}
	if (!StaticMesh)
	{
		return;
	}

	// Put the base of the mesh on the actor origin, whatever pivot the import gave it.
	const FBox Bounds = StaticMesh->GetBoundingBox();
	const float Yaw = InType == chess::Knight ? KnightYawOffset + (PieceColor == chess::White ? 0.f : 180.f) : 0.f;
	const FRotator Rotation(0.f, Yaw, 0.f);
	const FVector Center = Bounds.GetCenter();
	const FVector Offset = -Rotation.RotateVector(FVector(Center.X, Center.Y, Bounds.Min.Z));
	Mesh->SetRelativeLocationAndRotation(FVector(Offset.X, Offset.Y, -Bounds.Min.Z), Rotation);

	Height = Bounds.Max.Z - Bounds.Min.Z;
	const float Radius = FMath::Max(Bounds.GetExtent().X, Bounds.GetExtent().Y);
	// The capsule is the root, centered half way up; the mesh hangs from it.
	Collision->SetCapsuleSize(Radius, Height * 0.5f);
	Mesh->SetRelativeLocation(Mesh->GetRelativeLocation() - FVector(0.f, 0.f, Height * 0.5f));
}

void AChessPiece::AnimateTo(const FVector& Target, float Duration, float ArcHeight)
{
	AnimStart = GetActorLocation() - FVector(0.f, 0.f, Height * 0.5f);
	AnimEnd = Target;
	AnimDuration = FMath::Max(Duration, 0.01f);
	AnimArc = ArcHeight;
	AnimTime = 0.f;
	SetActorTickEnabled(true);
}

void AChessPiece::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (AnimTime >= AnimDuration)
	{
		SetActorTickEnabled(false);
		return;
	}
	AnimTime = FMath::Min(AnimTime + DeltaSeconds, AnimDuration);
	const float T = AnimTime / AnimDuration;
	const float Eased = T * T * (3.f - 2.f * T);
	FVector Base = FMath::Lerp(AnimStart, AnimEnd, Eased);
	Base.Z += AnimArc * 4.f * T * (1.f - T);
	SetActorLocation(Base + FVector(0.f, 0.f, Height * 0.5f));
}

void AChessPiece::SetHighlight(float Amount)
{
	if (Material)
	{
		const FLinearColor Glow = PieceColor == chess::White ? FLinearColor(0.10f, 0.08f, 0.03f) : FLinearColor(0.12f, 0.09f, 0.03f);
		Material->SetVectorParameterValue(TEXT("Glow"), Glow * Amount * ChessVR::EmissiveScale());
	}
}

void AChessPiece::SetHeld(bool bHeld)
{
	Collision->SetCollisionEnabled(bHeld ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly);
}
