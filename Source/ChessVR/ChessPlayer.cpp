#include "ChessPlayer.h"

#include "Camera/CameraComponent.h"
#include "ChessBoard.h"
#include "ChessPanel.h"
#include "ChessPiece.h"
#include "ChessRoom.h"
#include "ChessRules.h"
#include "ChessVR.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "IXRTrackingSystem.h"
#include "InputCoreTypes.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MotionControllerComponent.h"
#include "StereoRendering.h"

namespace
{
	constexpr float SeatDistance = 50.f;  // eyes behind the board center
	constexpr float EyeAboveTable = 44.f;
	constexpr float LaserLength = 250.f;
	constexpr float IdleBeamLength = 18.f;
	constexpr float GrabRadius = 6.5f;
	constexpr float DesktopPitch = -36.f;
	constexpr float DesktopFov = 100.f; // wide enough for the panel on the left, also on wide screens

	const FLinearColor BeamIdle(0.9f, 0.85f, 0.7f);
	const FLinearColor BeamActive(1.0f, 0.70f, 0.25f);
}

AChessPlayer::AChessPlayer()
{
	PrimaryActorTick.bCanEverTick = true;
	bUseControllerRotationYaw = false;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;
	AutoPossessPlayer = EAutoReceiveInput::Player0;

	Origin = CreateDefaultSubobject<USceneComponent>(TEXT("Origin"));
	RootComponent = Origin;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Origin);
	Camera->bLockToHmd = true;
	Camera->bUsePawnControlRotation = false;
	Camera->SetFieldOfView(80.f);

	const FName Sources[2][2] = { { TEXT("Left"), TEXT("LeftAim") }, { TEXT("Right"), TEXT("RightAim") } };
	for (int32 I = 0; I < 2; ++I)
	{
		Grip[I] = CreateDefaultSubobject<UMotionControllerComponent>(*FString::Printf(TEXT("Grip%d"), I));
		Grip[I]->SetupAttachment(Origin);
		Grip[I]->SetTrackingMotionSource(Sources[I][0]);
		Aim[I] = CreateDefaultSubobject<UMotionControllerComponent>(*FString::Printf(TEXT("Aim%d"), I));
		Aim[I]->SetupAttachment(Origin);
		Aim[I]->SetTrackingMotionSource(Sources[I][1]);

		HandMesh[I] = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Hand%d"), I));
		HandMesh[I]->SetupAttachment(Grip[I]);
		HandMesh[I]->SetRelativeScale3D(FVector(0.075f, 0.040f, 0.040f));
		HandMesh[I]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		HandMesh[I]->SetCastShadow(false);

		Beam[I] = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Beam%d"), I));
		Beam[I]->SetupAttachment(Aim[I]);
		Beam[I]->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f)); // cylinder axis (Z) along the aim (X)
		Beam[I]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Beam[I]->SetCastShadow(false);

		BeamDot[I] = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("BeamDot%d"), I));
		BeamDot[I]->SetupAttachment(Origin);
		BeamDot[I]->SetUsingAbsoluteLocation(true);
		BeamDot[I]->SetRelativeScale3D(FVector(0.011f));
		BeamDot[I]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		BeamDot[I]->SetCastShadow(false);
		BeamDot[I]->SetVisibility(false);
	}
}

void AChessPlayer::BeginPlay()
{
	Super::BeginPlay();

	bVR = GEngine && GEngine->StereoRenderingDevice.IsValid() && GEngine->StereoRenderingDevice->IsStereoEnabled();
	if (bVR && GEngine->XRSystem.IsValid())
	{
		GEngine->XRSystem->SetTrackingOrigin(EHMDTrackingOrigin::LocalFloor);
	}
	UE_LOG(LogChessVR, Display, TEXT("CHESSVR: %s mode"), bVR ? TEXT("VR") : TEXT("desktop"));

	UStaticMesh* Sphere = ChessVR::EngineMesh(TEXT("Sphere"));
	UStaticMesh* Cylinder = ChessVR::EngineMesh(TEXT("Cylinder"));
	UMaterialInterface* HandMaterial = ChessVR::MakeSurface(this, nullptr, FLinearColor(0.05f, 0.055f, 0.065f), 0.35f);
	for (int32 I = 0; I < 2; ++I)
	{
		HandMesh[I]->SetStaticMesh(Sphere);
		HandMesh[I]->SetMaterial(0, HandMaterial);
		Beam[I]->SetStaticMesh(Cylinder);
		BeamMaterial[I] = ChessVR::MakeGlow(this, BeamIdle, 1.f, true, 0.35f);
		Beam[I]->SetMaterial(0, BeamMaterial[I]);
		BeamDot[I]->SetStaticMesh(Sphere);
		BeamDot[I]->SetMaterial(0, ChessVR::MakeGlow(this, BeamActive, 2.f, false));
		HandMesh[I]->SetVisibility(bVR);
		Beam[I]->SetVisibility(bVR);
	}

	if (!bVR)
	{
		Camera->SetRelativeRotation(FRotator(DesktopPitch, 0.f, 0.f));
		Camera->SetFieldOfView(DesktopFov);
		if (APlayerController* PC = Cast<APlayerController>(GetController()))
		{
			PC->bShowMouseCursor = true;
			PC->bEnableClickEvents = false;
			FInputModeGameAndUI Mode;
			Mode.SetHideCursorDuringCapture(false);
			Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
			PC->SetInputMode(Mode);
		}
	}
	RecenterTimer = 0.3f;
}

bool AChessPlayer::FindWorld()
{
	if (Board && Panel)
	{
		return true;
	}
	for (TActorIterator<AChessBoard> It(GetWorld()); It; ++It)
	{
		Board = *It;
	}
	for (TActorIterator<AChessPanel> It(GetWorld()); It; ++It)
	{
		Panel = *It;
	}
	if (Panel)
	{
		Panel->SetHint(bVR
			? ChessVR::Tr(TEXT("Gatilho: apontar e mover   Grip: pegar a peça\nB ou Y: recentralizar   Analógico direito: altura"),
				TEXT("Trigger: point and move   Grip: pick up a piece\nB or Y: recenter   Right stick: height"))
			: ChessVR::Tr(TEXT("Clique ou arraste as peças   Esc: sair"), TEXT("Click or drag the pieces   Esc: quit")));
	}
	return Board && Panel;
}

void AChessPlayer::Recenter()
{
	if (!Board)
	{
		return;
	}
	const int32 Color = Board->GetPlayerColor();
	const float Sign = Color == chess::White ? -1.f : 1.f;
	const FVector Board0 = Board->GetActorLocation();
	const FVector Eye(Board0.X, Board0.Y + Sign * SeatDistance, ChessVR::TableTop + EyeAboveTable + HeightOffset);
	const float SeatYaw = Color == chess::White ? 90.f : -90.f;

	if (bVR)
	{
		// Rotate and move the tracking origin so the head ends up at the seat, looking at the board.
		const FVector HeadLocal = Camera->GetRelativeLocation();
		const float HeadYaw = Camera->GetRelativeRotation().Yaw;
		const FRotator OriginRotation(0.f, SeatYaw - HeadYaw, 0.f);
		SetActorLocationAndRotation(Eye - OriginRotation.RotateVector(HeadLocal), OriginRotation);
	}
	else
	{
		Camera->SetRelativeLocation(FVector::ZeroVector);
		SetActorLocationAndRotation(Eye, FRotator(0.f, SeatYaw, 0.f));
	}

	// The panel stands on the player's left, turned toward the seat.
	if (Panel)
	{
		const FVector Left = FRotator(0.f, SeatYaw - 90.f, 0.f).Vector();
		const FVector Forward = FRotator(0.f, SeatYaw, 0.f).Vector();
		const FVector PanelBase = Board0 + Left * 49.f + Forward * 12.f;
		const FVector PanelCenter(PanelBase.X, PanelBase.Y, ChessVR::TableTop + 24.f);
		FVector ToEye = Eye - PanelCenter;
		ToEye.Z *= 0.35f; // lean back a little toward the eyes
		Panel->SetActorLocationAndRotation(PanelCenter, FRotationMatrix::MakeFromXZ(ToEye.GetSafeNormal(), FVector::UpVector).Rotator());
	}
	for (TActorIterator<AChessRoom> It(GetWorld()); It; ++It)
	{
		It->SetOpponentSide(Color);
	}
	SeatColor = Color;
}

bool AChessPlayer::KeyDown(const FKey& Click, const FKey& Axis, bool bWasDown) const
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC)
	{
		return false;
	}
	// Hysteresis on the analog value so a half-pressed trigger does not flicker.
	const float Value = PC->GetInputAnalogKeyState(Axis);
	return PC->IsInputKeyDown(Click) || Value > (bWasDown ? 0.35f : 0.6f);
}

void AChessPlayer::Pulse(int32 Index, float Strength)
{
	if (!bVR)
	{
		return;
	}
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->SetHapticsByValue(0.6f, Strength, Index == 0 ? EControllerHand::Left : EControllerHand::Right);
		Hands[Index].Haptic = 0.05f;
	}
}

AChessPiece* AChessPlayer::NearestPickable(const FVector& Point, float MaxDistance) const
{
	AChessPiece* Best = nullptr;
	float BestDistance = MaxDistance;
	for (int32 Sq = 0; Sq < 64; ++Sq)
	{
		AChessPiece* Piece = Board->GetPiece(Sq);
		if (!Board->CanPickUp(Piece))
		{
			continue;
		}
		const FVector Base = Piece->GetBaseLocation();
		const FVector Closest = FMath::ClosestPointOnSegment(Point, Base, Base + FVector(0.f, 0.f, Piece->GetHeight()));
		const float Distance = FVector::Dist(Point, Closest);
		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = Piece;
		}
	}
	return Best;
}

void AChessPlayer::UpdateHand(int32 Index, const FVector& RayStart, const FVector& RayDir, bool bTriggerNow, bool bGripNow,
	const FVector& GripPoint, float DeltaSeconds, EChessButton& OutHovered, int32& OutHoverSquare)
{
	FHand& Hand = Hands[Index];
	const bool bTriggerPressed = bTriggerNow && !Hand.bTrigger;
	const bool bTriggerReleased = !bTriggerNow && Hand.bTrigger;
	const bool bGripPressed = bGripNow && !Hand.bGrip;
	const bool bGripReleased = !bGripNow && Hand.bGrip;
	Hand.bTrigger = bTriggerNow;
	Hand.bGrip = bGripNow;

	// Grip: carry a piece by hand.
	if (bGripPressed && !Hand.Held.IsValid() && !Hand.Dragged.IsValid())
	{
		if (AChessPiece* Piece = NearestPickable(GripPoint, GrabRadius))
		{
			Hand.Held = Piece;
			Hand.HoldOffset = Piece->GetBaseLocation() - GripPoint;
			Piece->SetHeld(true);
			Board->OnPiecePicked(Piece);
			Pulse(Index, 0.5f);
		}
	}
	if (AChessPiece* Held = Hand.Held.Get())
	{
		const FVector Base = GripPoint + Hand.HoldOffset;
		Held->SetBaseLocation(FVector(Base.X, Base.Y, FMath::Max(Base.Z, ChessVR::BoardTop)));
		OutHoverSquare = Board->SquareAtWorld(Held->GetBaseLocation());
		if (bGripReleased || !Board->IsPlayerTurn())
		{
			Held->SetHeld(false);
			const int32 From = Board->SquareOf(Held);
			const int32 To = Board->SquareAtWorld(Held->GetBaseLocation(), 1.f);
			if (!(To >= 0 && To != From && Board->TryPlayerMove(From, To, true)))
			{
				Board->ReturnPiece(Held);
				Board->ClearSelection();
			}
			Pulse(Index, 0.35f);
			Hand.Held = nullptr;
		}
		Beam[Index]->SetVisibility(false);
		BeamDot[Index]->SetVisibility(false);
		return;
	}

	// Laser.
	FHitResult Hit;
	FCollisionQueryParams Params(TEXT("ChessLaser"), false, this);
	if (AChessPiece* Dragged = Hand.Dragged.Get())
	{
		Params.AddIgnoredActor(Dragged);
	}
	const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, RayStart, RayStart + RayDir * LaserLength, ECC_Visibility, Params);
	const EChessButton Button = bHit && Panel ? Panel->ButtonFromComponent(Hit.GetComponent()) : EChessButton::None;
	AChessPiece* HitPiece = bHit ? Cast<AChessPiece>(Hit.GetActor()) : nullptr;
	int32 HitSquare = -1;
	if (HitPiece)
	{
		HitSquare = Board->SquareOf(HitPiece);
	}
	else if (bHit && Hit.GetActor() == Board)
	{
		HitSquare = Board->SquareAtWorld(Hit.ImpactPoint);
	}

	const bool bInteresting = Button != EChessButton::None || HitSquare >= 0;
	if (bVR)
	{
		const float Length = bHit && bInteresting ? Hit.Distance : IdleBeamLength;
		Beam[Index]->SetVisibility(true);
		Beam[Index]->SetRelativeLocation(FVector(Length * 0.5f, 0.f, 0.f));
		Beam[Index]->SetRelativeScale3D(FVector(0.0035f, 0.0035f, Length / 100.f));
		BeamMaterial[Index]->SetVectorParameterValue(TEXT("Color"), bInteresting ? BeamActive : BeamIdle);
		BeamMaterial[Index]->SetScalarParameterValue(TEXT("Opacity"), bInteresting ? 0.7f : 0.25f);
		BeamDot[Index]->SetVisibility(bHit && bInteresting);
		if (bHit)
		{
			BeamDot[Index]->SetWorldLocation(Hit.ImpactPoint);
		}
	}

	if (Button != EChessButton::None)
	{
		OutHovered = Button;
	}
	if (HitPiece && Board->CanPickUp(HitPiece) && !Hand.Dragged.IsValid())
	{
		Highlighted.AddUnique(HitPiece);
	}

	if (bTriggerPressed)
	{
		if (Button != EChessButton::None)
		{
			Board->OnButton(Button);
			Pulse(Index, 0.4f);
		}
		else if (Board->IsPlayerTurn())
		{
			const int32 Selected = Board->GetSelected();
			if (Selected >= 0 && HitSquare >= 0 && Board->IsLegalTarget(HitSquare))
			{
				Board->TryPlayerMove(Selected, HitSquare, false);
				Pulse(Index, 0.4f);
			}
			else if (HitPiece && Board->CanPickUp(HitPiece))
			{
				if (Selected != Board->SquareOf(HitPiece))
				{
					Board->OnPiecePicked(HitPiece);
				}
				Hand.Dragged = HitPiece;
				Hand.DragFrom = Board->SquareOf(HitPiece);
				Hand.bDragMoved = false;
				Hand.bHasAnchor = false;
				Hand.DragBase = HitPiece->GetBaseLocation();
				Pulse(Index, 0.3f);
			}
			else
			{
				Board->ClearSelection();
			}
		}
	}

	if (AChessPiece* Dragged = Hand.Dragged.Get())
	{
		// The dragged piece follows the laser's movement over the board plane (not the point the
		// laser hits, which for a tall piece lies squares behind it), lifted a little.
		int32 Under = Hand.DragFrom;
		if (RayDir.Z < -0.01f)
		{
			const float T = (ChessVR::BoardTop - RayStart.Z) / RayDir.Z;
			const FVector OnPlane = RayStart + RayDir * T;
			if (!Hand.bHasAnchor)
			{
				Hand.DragAnchor = OnPlane;
				Hand.bHasAnchor = true;
			}
			FVector Base = Hand.DragBase + (OnPlane - Hand.DragAnchor);
			Base.Z = ChessVR::BoardTop;
			if (FVector::Dist2D(Base, Hand.DragBase) > ChessVR::SquareSize * 0.45f)
			{
				Hand.bDragMoved = true;
			}
			if (Hand.bDragMoved && Board->IsPlayerTurn())
			{
				Under = Board->SquareAtWorld(Base, 2.f);
				Dragged->SetBaseLocation(Base + FVector(0.f, 0.f, 2.f));
				Dragged->SetHeld(true);
			}
		}
		OutHoverSquare = Under;
		if (bTriggerReleased || !Board->IsPlayerTurn())
		{
			Dragged->SetHeld(false);
			const bool bMoved = Hand.bDragMoved && Under >= 0 && Under != Hand.DragFrom && Board->IsPlayerTurn()
				&& Board->TryPlayerMove(Hand.DragFrom, Under, true);
			if (!bMoved && Hand.bDragMoved)
			{
				Board->ReturnPiece(Dragged);
			}
			Hand.Dragged = nullptr;
		}
	}
	else if (OutHoverSquare < 0)
	{
		OutHoverSquare = HitSquare;
	}
}

void AChessPlayer::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!FindWorld())
	{
		return;
	}

	if (RecentersLeft > 0)
	{
		RecenterTimer -= DeltaSeconds;
		if (RecenterTimer <= 0.f)
		{
			Recenter();
			--RecentersLeft;
			RecenterTimer = 1.2f;
		}
	}
	else if (SeatColor != Board->GetPlayerColor())
	{
		Recenter();
	}

	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC)
	{
		return;
	}

	for (AChessPiece* Piece : Highlighted)
	{
		if (Piece)
		{
			Piece->SetHighlight(0.f);
		}
	}
	Highlighted.Reset();

	EChessButton Hovered = EChessButton::None;
	int32 HoverSquare = -1;

	if (bVR)
	{
		if (PC->WasInputKeyJustPressed(EKeys::OculusTouch_Right_B_Click) || PC->WasInputKeyJustPressed(EKeys::OculusTouch_Left_Y_Click))
		{
			Recenter();
		}
		const float Stick = PC->GetInputAnalogKeyState(EKeys::OculusTouch_Right_Thumbstick_Y);
		if (FMath::Abs(Stick) > 0.3f)
		{
			// Stick up raises the table, i.e. lowers the player.
			const float Delta = -Stick * 20.f * DeltaSeconds;
			HeightOffset = FMath::Clamp(HeightOffset - Delta, -40.f, 40.f);
			AddActorWorldOffset(FVector(0.f, 0.f, Delta));
		}

		const FKey TriggerClick[2] = { EKeys::OculusTouch_Left_Trigger_Click, EKeys::OculusTouch_Right_Trigger_Click };
		const FKey TriggerAxis[2] = { EKeys::OculusTouch_Left_Trigger_Axis, EKeys::OculusTouch_Right_Trigger_Axis };
		const FKey GripClick[2] = { EKeys::OculusTouch_Left_Grip_Click, EKeys::OculusTouch_Right_Grip_Click };
		const FKey GripAxis[2] = { EKeys::OculusTouch_Left_Grip_Axis, EKeys::OculusTouch_Right_Grip_Axis };
		for (int32 I = 0; I < 2; ++I)
		{
			const bool bTracked = Aim[I]->IsTracked() || Grip[I]->IsTracked();
			HandMesh[I]->SetVisibility(Grip[I]->IsTracked());
			if (!bTracked)
			{
				Beam[I]->SetVisibility(false);
				BeamDot[I]->SetVisibility(false);
				continue;
			}
			const bool bTrigger = KeyDown(TriggerClick[I], TriggerAxis[I], Hands[I].bTrigger);
			const bool bGrip = KeyDown(GripClick[I], GripAxis[I], Hands[I].bGrip);
			UpdateHand(I, Aim[I]->GetComponentLocation(), Aim[I]->GetForwardVector(), bTrigger, bGrip,
				Grip[I]->GetComponentLocation(), DeltaSeconds, Hovered, HoverSquare);

			if (Hands[I].Haptic > 0.f)
			{
				Hands[I].Haptic -= DeltaSeconds;
				if (Hands[I].Haptic <= 0.f)
				{
					PC->SetHapticsByValue(0.f, 0.f, I == 0 ? EControllerHand::Left : EControllerHand::Right);
				}
			}
		}
	}
	else
	{
		if (PC->WasInputKeyJustPressed(EKeys::Escape))
		{
			UKismetSystemLibrary::QuitGame(this, PC, EQuitPreference::Quit, false);
			return;
		}
		FVector Start, Direction;
		bool bRay = false;
		if (bHasTestAim)
		{
			Start = Camera->GetComponentLocation();
			Direction = (TestAim - Start).GetSafeNormal();
			bRay = true;
		}
		else
		{
			bRay = PC->DeprojectMousePositionToWorld(Start, Direction);
		}
		const bool bMouse = PC->IsInputKeyDown(EKeys::LeftMouseButton);
		if (bRay)
		{
			UpdateHand(1, Start, Direction, bMouse, false, FVector::ZeroVector, DeltaSeconds, Hovered, HoverSquare);
		}
	}

	for (AChessPiece* Piece : Highlighted)
	{
		Piece->SetHighlight(1.f);
	}
	Panel->SetHovered(Hovered);
	Board->SetHoverSquare(HoverSquare);
}
