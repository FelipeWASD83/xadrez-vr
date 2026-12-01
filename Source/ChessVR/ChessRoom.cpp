#include "ChessRoom.h"

#include "ChessRules.h"
#include "ChessVR.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TimerManager.h"

namespace
{
	constexpr float RoomHalf = 320.f;
	constexpr float RoomHeight = 280.f;
	constexpr float WallThickness = 10.f;
	constexpr float ChairDistance = 78.f;
}

AChessRoom::AChessRoom()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

UStaticMeshComponent* AChessRoom::AddMesh(USceneComponent* Parent, const TCHAR* Shape, const FVector& Center, const FVector& SizeCm,
	UMaterialInterface* Material, const FRotator& Rotation)
{
	UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(this);
	Mesh->SetStaticMesh(ChessVR::EngineMesh(Shape));
	Mesh->SetupAttachment(Parent);
	Mesh->SetRelativeLocationAndRotation(Center, Rotation);
	Mesh->SetRelativeScale3D(SizeCm / 100.f);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetMaterial(0, Material);
	Mesh->RegisterComponent();
	return Mesh;
}

UStaticMeshComponent* AChessRoom::AddBox(USceneComponent* Parent, const FVector& Center, const FVector& SizeCm, UMaterialInterface* Material)
{
	return AddMesh(Parent, TEXT("Cube"), Center, SizeCm, Material);
}

void AChessRoom::BeginPlay()
{
	Super::BeginPlay();
	USceneComponent* Root = RootComponent;

	UMaterialInterface* Floor = ChessVR::MakeSurface(this, TEXT("T_FloorPlanks"), FLinearColor(0.9f, 0.9f, 0.9f), 0.55f, 4.f, 0.4f);
	UMaterialInterface* Wall = ChessVR::MakeSurface(this, TEXT("T_Plaster"), FLinearColor(1.f, 1.f, 1.f), 0.9f, 2.5f, 0.3f);
	UMaterialInterface* Ceiling = ChessVR::MakeSurface(this, TEXT("T_Plaster"), FLinearColor(1.45f, 1.42f, 1.38f), 0.95f, 2.5f, 0.2f);
	UMaterialInterface* Trim = ChessVR::MakeSurface(this, TEXT("T_Walnut"), FLinearColor(0.9f, 0.9f, 0.9f), 0.5f, 1.f, 0.4f);
	UMaterialInterface* TableWood = ChessVR::MakeSurface(this, TEXT("T_TableWood"), FLinearColor(1.f, 1.f, 1.f), 0.5f, 1.f, 0.45f);
	UMaterialInterface* Rug = ChessVR::MakeSurface(this, TEXT("T_Rug"), FLinearColor(0.85f, 0.85f, 0.85f), 0.95f, 1.6f, 0.2f);
	UMaterialInterface* Metal = ChessVR::MakeSurface(this, nullptr, FLinearColor(0.035f, 0.035f, 0.035f), 0.35f, 1.f, 0.5f);
	UMaterialInterface* Brass = ChessVR::MakeSurface(this, nullptr, FLinearColor(0.55f, 0.38f, 0.16f), 0.3f, 1.f, 0.8f);
	UMaterialInterface* Bulb = ChessVR::MakeGlow(this, FLinearColor(1.f, 0.78f, 0.5f), 4.f, false);
	UMaterialInterface* NightSky = ChessVR::MakeGlow(this, FLinearColor(0.035f, 0.06f, 0.12f), 0.6f, false);

	// Shell.
	AddMesh(Root, TEXT("Plane"), FVector(0.f, 0.f, 0.f), FVector(2.f * RoomHalf, 2.f * RoomHalf, 1.f), Floor);
	AddBox(Root, FVector(0.f, 0.f, RoomHeight + 5.f), FVector(2.f * RoomHalf, 2.f * RoomHalf, 10.f), Ceiling);
	const float WallCenter = RoomHalf + WallThickness * 0.5f;
	AddBox(Root, FVector(0.f, WallCenter, RoomHeight * 0.5f), FVector(2.f * RoomHalf, WallThickness, RoomHeight), Wall);
	AddBox(Root, FVector(0.f, -WallCenter, RoomHeight * 0.5f), FVector(2.f * RoomHalf, WallThickness, RoomHeight), Wall);
	AddBox(Root, FVector(WallCenter, 0.f, RoomHeight * 0.5f), FVector(WallThickness, 2.f * RoomHalf, RoomHeight), Wall);
	AddBox(Root, FVector(-WallCenter, 0.f, RoomHeight * 0.5f), FVector(WallThickness, 2.f * RoomHalf, RoomHeight), Wall);
	for (int32 Side = 0; Side < 4; ++Side)
	{
		const bool bAlongX = Side < 2;
		const float Sign = (Side % 2) ? -1.f : 1.f;
		const FVector Center = bAlongX ? FVector(0.f, Sign * (RoomHalf - 1.f), 6.f) : FVector(Sign * (RoomHalf - 1.f), 0.f, 6.f);
		AddBox(Root, Center, bAlongX ? FVector(2.f * RoomHalf, 2.f, 12.f) : FVector(2.f, 2.f * RoomHalf, 12.f), Trim);
	}

	// Night window on the wall behind the opponent: a dark blue pane with a wooden frame and cross.
	{
		const float Y = RoomHalf - 0.5f;
		const FVector Center(0.f, Y, 155.f);
		AddBox(Root, Center, FVector(120.f, 1.f, 130.f), NightSky);
		AddBox(Root, Center + FVector(0.f, -2.f, 66.f), FVector(128.f, 6.f, 6.f), Trim);
		AddBox(Root, Center + FVector(0.f, -2.f, -66.f), FVector(136.f, 10.f, 6.f), Trim);
		AddBox(Root, Center + FVector(62.f, -2.f, 0.f), FVector(6.f, 6.f, 138.f), Trim);
		AddBox(Root, Center + FVector(-62.f, -2.f, 0.f), FVector(6.f, 6.f, 138.f), Trim);
		AddBox(Root, Center + FVector(0.f, -2.f, 0.f), FVector(4.f, 4.f, 130.f), Trim);
		AddBox(Root, Center + FVector(0.f, -2.f, 0.f), FVector(120.f, 4.f, 4.f), Trim);
	}

	// Rug and table.
	AddBox(Root, FVector(0.f, 0.f, 0.5f), FVector(240.f, 200.f, 1.f), Rug);
	constexpr float TopThickness = 4.f;
	AddBox(Root, FVector(0.f, 0.f, ChessVR::TableTop - TopThickness * 0.5f), FVector(120.f, 90.f, TopThickness), TableWood);
	AddBox(Root, FVector(0.f, 0.f, ChessVR::TableTop - TopThickness - 4.f), FVector(108.f, 78.f, 8.f), TableWood);
	for (int32 Corner = 0; Corner < 4; ++Corner)
	{
		const float X = (Corner & 1) ? 52.f : -52.f;
		const float Y = (Corner & 2) ? 37.f : -37.f;
		const float LegHeight = ChessVR::TableTop - TopThickness;
		AddBox(Root, FVector(X, Y, LegHeight * 0.5f), FVector(6.f, 6.f, LegHeight), TableWood);
	}

	// The opponent's chair; it swaps sides with the player.
	OpponentChair = NewObject<USceneComponent>(this);
	OpponentChair->SetupAttachment(Root);
	OpponentChair->RegisterComponent();
	AddBox(OpponentChair, FVector(0.f, 0.f, 45.f), FVector(46.f, 44.f, 5.f), TableWood);
	AddBox(OpponentChair, FVector(0.f, 20.f, 72.f), FVector(46.f, 4.f, 50.f), TableWood);
	for (int32 Corner = 0; Corner < 4; ++Corner)
	{
		const float X = (Corner & 1) ? 19.f : -19.f;
		const float Y = (Corner & 2) ? 18.f : -18.f;
		AddBox(OpponentChair, FVector(X, Y, 21.f), FVector(4.f, 4.f, 42.f), TableWood);
	}
	SetOpponentSide(chess::White);

	// Pendant lamp over the board.
	constexpr float LampZ = 158.f;
	AddMesh(Root, TEXT("Cylinder"), FVector(0.f, 0.f, (LampZ + RoomHeight) * 0.5f + 10.f), FVector(0.6f, 0.6f, RoomHeight - LampZ - 20.f), Metal);
	AddMesh(Root, TEXT("Cone"), FVector(0.f, 0.f, LampZ), FVector(42.f, 42.f, 24.f), Metal);
	AddMesh(Root, TEXT("Cylinder"), FVector(0.f, 0.f, LampZ - 12.5f), FVector(42.5f, 42.5f, 1.2f), Brass);
	AddMesh(Root, TEXT("Sphere"), FVector(0.f, 0.f, LampZ - 9.f), FVector(10.f, 10.f, 10.f), Bulb);

	USpotLightComponent* Spot = NewObject<USpotLightComponent>(this);
	Spot->SetupAttachment(Root);
	Spot->SetRelativeLocationAndRotation(FVector(0.f, 0.f, LampZ - 13.f), FRotator(-90.f, 0.f, 0.f));
	Spot->SetIntensityUnits(ELightUnits::Lumens);
	Spot->SetIntensity(1300.f);
	Spot->SetLightColor(FLinearColor(1.f, 0.84f, 0.64f));
	Spot->SetInnerConeAngle(28.f);
	Spot->SetOuterConeAngle(62.f);
	Spot->SetAttenuationRadius(900.f);
	Spot->SetSourceRadius(4.f);
	Spot->SetSoftSourceRadius(6.f);
	Spot->SetCastShadows(true);
	Spot->SetMobility(EComponentMobility::Movable);
	Spot->RegisterComponent();

	// The lamp is over the board center, so the side of the pieces facing each player would be in
	// shadow. A soft light high above each seat lights the pieces from the front.
	for (const float Side : { -1.f, 1.f })
	{
		UPointLightComponent* Front = NewObject<UPointLightComponent>(this);
		Front->SetupAttachment(Root);
		Front->SetRelativeLocation(FVector(0.f, Side * 140.f, 215.f));
		Front->SetIntensityUnits(ELightUnits::Lumens);
		Front->SetIntensity(650.f);
		Front->SetLightColor(FLinearColor(1.f, 0.88f, 0.74f));
		Front->SetAttenuationRadius(600.f);
		Front->SetSourceRadius(40.f);
		Front->SetCastShadows(false);
		Front->SetMobility(EComponentMobility::Movable);
		Front->RegisterComponent();
	}

	// Warm fill from a corner so the walls are not black.
	UPointLightComponent* Fill = NewObject<UPointLightComponent>(this);
	Fill->SetupAttachment(Root);
	Fill->SetRelativeLocation(FVector(-RoomHalf + 60.f, -RoomHalf + 60.f, 200.f));
	Fill->SetIntensityUnits(ELightUnits::Lumens);
	Fill->SetIntensity(900.f);
	Fill->SetLightColor(FLinearColor(1.f, 0.75f, 0.52f));
	Fill->SetAttenuationRadius(1100.f);
	Fill->SetSourceRadius(20.f);
	Fill->SetCastShadows(false);
	Fill->SetMobility(EComponentMobility::Movable);
	Fill->RegisterComponent();
	AddMesh(Root, TEXT("Sphere"), Fill->GetRelativeLocation(), FVector(14.f, 14.f, 14.f), Bulb);

	// Cool moonlight from the window side.
	UPointLightComponent* Moon = NewObject<UPointLightComponent>(this);
	Moon->SetupAttachment(Root);
	Moon->SetRelativeLocation(FVector(0.f, RoomHalf - 40.f, 160.f));
	Moon->SetIntensityUnits(ELightUnits::Lumens);
	Moon->SetIntensity(180.f);
	Moon->SetLightColor(FLinearColor(0.55f, 0.68f, 1.f));
	Moon->SetAttenuationRadius(700.f);
	Moon->SetSourceRadius(60.f);
	Moon->SetCastShadows(false);
	Moon->SetMobility(EComponentMobility::Movable);
	Moon->RegisterComponent();

	SkyLight = NewObject<USkyLightComponent>(this);
	SkyLight->SetupAttachment(Root);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->SourceType = ESkyLightSourceType::SLS_CapturedScene;
	SkyLight->SetIntensity(0.6f);
	SkyLight->SetLightColor(FLinearColor(1.f, 0.85f, 0.7f));
	SkyLight->RegisterComponent();

	// Fixed exposure: in VR an eye adaptation that pumps when you look at the lamp is unpleasant.
	UPostProcessComponent* Post = NewObject<UPostProcessComponent>(this);
	Post->SetupAttachment(Root);
	Post->bUnbound = true;
	FPostProcessSettings& Settings = Post->Settings;
	Settings.bOverride_AutoExposureMethod = true;
	Settings.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
	Settings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Settings.AutoExposureApplyPhysicalCameraExposure = false;
	Settings.bOverride_AutoExposureBias = true;
	Settings.AutoExposureBias = ChessVR::ExposureBias();
	Settings.bOverride_VignetteIntensity = true;
	Settings.VignetteIntensity = 0.f;
	Settings.bOverride_BloomIntensity = true;
	Settings.BloomIntensity = 0.35f;
	Post->RegisterComponent();

	// The sky light captures the room once everything is in place.
	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		if (SkyLight)
		{
			SkyLight->RecaptureSky();
		}
	}), 0.3f, false);
}

void AChessRoom::SetOpponentSide(int32 PlayerColor)
{
	if (!OpponentChair)
	{
		return;
	}
	// The chair back is on +Y of the chair; the opponent faces the player.
	const float Sign = PlayerColor == chess::White ? 1.f : -1.f;
	OpponentChair->SetRelativeLocationAndRotation(FVector(0.f, Sign * ChairDistance, 0.f), FRotator(0.f, Sign > 0.f ? 0.f : 180.f, 0.f));
}
