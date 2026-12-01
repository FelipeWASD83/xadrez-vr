#include "ChessBoard.h"

#include "ChessPanel.h"
#include "ChessPiece.h"
#include "ChessVR.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "StockfishEngine.h"

using namespace chess;

namespace
{
	constexpr float S = ChessVR::SquareSize;
	constexpr float Half = S * 4.f;
	constexpr float FrameWidth = 3.2f;
	constexpr float TopZ = ChessVR::BoardThickness; // board top, relative to the actor (table top)

	const FLinearColor LastMoveColor(0.95f, 0.72f, 0.22f);
	const FLinearColor SelectedColor(1.0f, 0.86f, 0.30f);
	const FLinearColor CaptureColor(0.95f, 0.30f, 0.18f);
	const FLinearColor HoverColor(0.35f, 0.95f, 0.50f);
	const FLinearColor CheckColor(1.0f, 0.08f, 0.06f);
	const FLinearColor DotColor(0.25f, 0.80f, 0.42f);

	const FLinearColor NormalText(0.92f, 0.90f, 0.85f);
	const FLinearColor ThinkingText(0.55f, 0.78f, 1.0f);
	const FLinearColor AlertText(1.0f, 0.55f, 0.20f);
	const FLinearColor ResultTextColor(1.0f, 0.80f, 0.35f);

	// White sits on the -Y side facing +Y, so in Unreal's left-handed axes white's right is -X:
	// file a is on +X and file h on -X.
	float FileX(int32 File) { return (3.5f - File) * S; }
	float RankY(int32 Rank) { return (Rank - 3.5f) * S; }
	FVector SquareLocal(int32 Square) { return FVector(FileX(FileOf(Square)), RankY(RankOf(Square)), TopZ); }

	FString ColorName(int32 Color, bool bCapital = false)
	{
		const FString Name = Color == White ? ChessVR::Tr(TEXT("brancas"), TEXT("white")) : ChessVR::Tr(TEXT("pretas"), TEXT("black"));
		return bCapital ? Name.Left(1).ToUpper() + Name.Mid(1) : Name;
	}
}

AChessBoard::AChessBoard()
{
	PrimaryActorTick.bCanEverTick = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	BoardBase = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BoardBase"));
	BoardBase->SetupAttachment(Root);
	const float Outer = 2.f * (Half + FrameWidth);
	BoardBase->SetRelativeLocation(FVector(0.f, 0.f, (TopZ - 0.1f) * 0.5f));
	BoardBase->SetRelativeScale3D(FVector(Outer, Outer, TopZ - 0.1f) / 100.f);
	BoardBase->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	LightSquares = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("LightSquares"));
	LightSquares->SetupAttachment(Root);
	LightSquares->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LightSquares->NumCustomDataFloats = 2;
	DarkSquares = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("DarkSquares"));
	DarkSquares->SetupAttachment(Root);
	DarkSquares->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	DarkSquares->NumCustomDataFloats = 2;

	// The laser hits this box for empty squares; pieces stand above it and are hit first.
	PlayArea = CreateDefaultSubobject<UBoxComponent>(TEXT("PlayArea"));
	PlayArea->SetupAttachment(Root);
	PlayArea->SetBoxExtent(FVector(Half, Half, 0.5f));
	PlayArea->SetRelativeLocation(FVector(0.f, 0.f, TopZ - 0.5f));
	PlayArea->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	PlayArea->SetCollisionResponseToAllChannels(ECR_Ignore);
	PlayArea->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	for (int32 Sq = 0; Sq < 64; ++Sq)
	{
		const FVector Center = SquareLocal(Sq);

		UStaticMeshComponent* Overlay = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Overlay%d"), Sq));
		Overlay->SetupAttachment(Root);
		Overlay->SetRelativeLocation(Center + FVector(0.f, 0.f, 0.04f));
		Overlay->SetRelativeScale3D(FVector(S / 100.f, S / 100.f, 1.f));
		Overlay->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Overlay->SetCastShadow(false);
		Overlay->SetVisibility(false);
		Overlays.Add(Overlay);

		UStaticMeshComponent* Dot = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Dot%d"), Sq));
		Dot->SetupAttachment(Root);
		Dot->SetRelativeLocation(Center + FVector(0.f, 0.f, 0.12f));
		Dot->SetRelativeScale3D(FVector(0.017f, 0.017f, 0.0024f));
		Dot->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Dot->SetCastShadow(false);
		Dot->SetVisibility(false);
		Dots.Add(Dot);
	}

	for (int32 I = 0; I < 16; ++I)
	{
		UTextRenderComponent* Label = CreateDefaultSubobject<UTextRenderComponent>(*FString::Printf(TEXT("Label%d"), I));
		Label->SetupAttachment(Root);
		Label->SetHorizontalAlignment(EHTA_Center);
		Label->SetVerticalAlignment(EVRTA_TextCenter);
		Label->SetWorldSize(1.25f);
		Label->SetTextRenderColor(FLinearColor(0.80f, 0.64f, 0.42f).ToFColor(true));
		Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Label->SetCastShadow(false);
		Label->SetText(FText::FromString(I < 8 ? FString::Chr(TEXT('a') + I) : FString::FromInt(I - 7)));
		Labels.Add(Label);
	}
}

AChessBoard::~AChessBoard() = default;

void AChessBoard::BeginPlay()
{
	Super::BeginPlay();

	UStaticMesh* Cube = ChessVR::EngineMesh(TEXT("Cube"));
	BoardBase->SetStaticMesh(Cube);
	BoardBase->SetMaterial(0, ChessVR::MakeSurface(this, TEXT("T_Walnut"), FLinearColor(0.75f, 0.75f, 0.75f), 0.32f, 1.f, 0.55f));

	LightSquares->SetStaticMesh(Cube);
	DarkSquares->SetStaticMesh(Cube);
	LightSquares->SetMaterial(0, ChessVR::MakeSurface(this, TEXT("T_Maple"), FLinearColor(1.f, 1.f, 1.f), 0.30f, 0.22f, 0.55f));
	DarkSquares->SetMaterial(0, ChessVR::MakeSurface(this, TEXT("T_Walnut"), FLinearColor(1.15f, 1.1f, 1.05f), 0.30f, 0.22f, 0.55f));
	FRandomStream Random(77);
	for (int32 Sq = 0; Sq < 64; ++Sq)
	{
		const bool bLight = ((FileOf(Sq) + RankOf(Sq)) & 1) == 1;
		const FTransform Transform(FRotator::ZeroRotator, SquareLocal(Sq) - FVector(0.f, 0.f, 0.25f),
			FVector(S / 100.f, S / 100.f, 0.005f));
		UInstancedStaticMeshComponent* Target = bLight ? LightSquares : DarkSquares;
		const int32 Index = Target->AddInstance(Transform);
		// A different patch of the wood texture on every square.
		Target->SetCustomDataValue(Index, 0, Random.FRand());
		Target->SetCustomDataValue(Index, 1, Random.FRand());
	}

	UStaticMesh* Plane = ChessVR::EngineMesh(TEXT("Plane"));
	UStaticMesh* Cylinder = ChessVR::EngineMesh(TEXT("Cylinder"));
	UMaterialInstanceDynamic* DotMaterial = ChessVR::MakeGlow(this, DotColor, 1.2f, false);
	for (int32 Sq = 0; Sq < 64; ++Sq)
	{
		Overlays[Sq]->SetStaticMesh(Plane);
		// Strong color: under the lamp the board is well above 1.0 in HDR, and a weak tint at half
		// opacity would vanish into it.
		UMaterialInstanceDynamic* Mid = ChessVR::MakeGlow(this, LastMoveColor, 1.7f, true, 0.3f);
		Overlays[Sq]->SetMaterial(0, Mid);
		OverlayMaterials.Add(Mid);
		Dots[Sq]->SetStaticMesh(Cylinder);
		Dots[Sq]->SetMaterial(0, DotMaterial);
	}

	LoadSettings();
	Engine = MakeUnique<FStockfishEngine>();
	Engine->Start();
	NewGame(PlayerColor);
}

void AChessBoard::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Engine)
	{
		Engine->Shutdown();
	}
	Super::EndPlay(Reason);
}

void AChessBoard::LoadSettings()
{
	GConfig->GetInt(TEXT("ChessVR"), TEXT("Level"), Level, GGameUserSettingsIni);
	GConfig->GetInt(TEXT("ChessVR"), TEXT("PlayerColor"), PlayerColor, GGameUserSettingsIni);
	Level = FMath::Clamp(Level, 0, ChessLevels::Count() - 1);
	PlayerColor = PlayerColor == Black ? Black : White;
}

void AChessBoard::SaveSettings() const
{
	if (FCString::Strifind(FCommandLine::Get(), TEXT("-ChessTest=")))
	{
		return; // test scenes must not change the player's saved color and level
	}
	GConfig->SetInt(TEXT("ChessVR"), TEXT("Level"), Level, GGameUserSettingsIni);
	GConfig->SetInt(TEXT("ChessVR"), TEXT("PlayerColor"), PlayerColor, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

FVector AChessBoard::SquareCenter(int32 Square) const
{
	return GetActorTransform().TransformPosition(SquareLocal(Square));
}

int32 AChessBoard::SquareAtWorld(const FVector& World, float Margin) const
{
	const FVector Local = GetActorTransform().InverseTransformPosition(World);
	if (FMath::Abs(Local.X) > Half + Margin || FMath::Abs(Local.Y) > Half + Margin)
	{
		return -1;
	}
	const int32 File = FMath::Clamp(FMath::FloorToInt(4.f - Local.X / S), 0, 7);
	const int32 Rank = FMath::Clamp(FMath::FloorToInt(Local.Y / S + 4.f), 0, 7);
	return SquareAt(File, Rank);
}

AChessPiece* AChessBoard::GetPiece(int32 Square) const
{
	return Square >= 0 && Square < 64 ? PieceAt[Square] : nullptr;
}

int32 AChessBoard::SquareOf(const AChessPiece* Piece) const
{
	for (int32 Sq = 0; Sq < 64; ++Sq)
	{
		if (Piece && PieceAt[Sq] == Piece)
		{
			return Sq;
		}
	}
	return -1;
}

bool AChessBoard::CanPickUp(const AChessPiece* Piece) const
{
	return State == EChessState::PlayerTurn && Piece && Piece->GetPieceColor() == PlayerColor && SquareOf(Piece) >= 0;
}

void AChessBoard::NewGame(int32 InPlayerColor)
{
	++GameId;
	PlayerColor = InPlayerColor == Black ? Black : White;
	ClearPieces();
	Pos = Position::Start();
	MoveList.Reset();
	SanList.Reset();
	Selected = -1;
	Hover = -1;
	SelectedMoves.Reset();
	bHasLastMove = false;
	GameResult = Result::Ongoing;
	PendingEngineMove.Reset();
	PromotionFrom = PromotionTo = -1;
	SpawnPieces();
	PlaceLabels();
	SaveSettings();

	if (Pos.Side == PlayerColor && !bAutoPlay)
	{
		State = EChessState::PlayerTurn;
	}
	else
	{
		AskEngine();
	}
	RefreshHighlights();
	RefreshPanel();
}

void AChessBoard::SpawnPieces()
{
	for (int32 Sq = 0; Sq < 64; ++Sq)
	{
		const int32 Code = Pos.Board[Sq];
		if (!Code)
		{
			continue;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AChessPiece* Piece = GetWorld()->SpawnActor<AChessPiece>(AChessPiece::StaticClass(), FTransform(SquareCenter(Sq)), Params);
		Piece->Setup(TypeOf(Code), ColorOf(Code));
		Piece->SetBaseLocation(SquareCenter(Sq));
		PieceAt[Sq] = Piece;
		Pieces.Add(Piece);
	}
}

void AChessBoard::ClearPieces()
{
	for (AChessPiece* Piece : Pieces)
	{
		if (Piece)
		{
			Piece->Destroy();
		}
	}
	Pieces.Reset();
	CapturedWhite.Reset();
	CapturedBlack.Reset();
	for (AChessPiece*& Slot : PieceAt)
	{
		Slot = nullptr;
	}
}

void AChessBoard::PlaceLabels()
{
	// Letters along the edge nearest the player, numbers on the player's left, readable from the seat.
	const float Sign = PlayerColor == White ? 1.f : -1.f;
	const FRotator Flat = FRotationMatrix::MakeFromXZ(FVector::UpVector, FVector(0.f, Sign, 0.f)).Rotator();
	const float Edge = Half + FrameWidth * 0.5f;
	for (int32 I = 0; I < 8; ++I)
	{
		Labels[I]->SetRelativeLocationAndRotation(FVector(FileX(I), -Sign * Edge, TopZ - 0.08f), Flat);
		Labels[I + 8]->SetRelativeLocationAndRotation(FVector(Sign * Edge, RankY(I), TopZ - 0.08f), Flat);
	}
}

void AChessBoard::Select(int32 Square)
{
	if (State != EChessState::PlayerTurn || Square < 0)
	{
		return;
	}
	Selected = Square;
	const std::vector<chess::Move> Legal = Pos.LegalMovesFrom(Square);
	SelectedMoves = TArray<chess::Move>(Legal.data(), static_cast<int32>(Legal.size()));
	RefreshHighlights();
}

void AChessBoard::ClearSelection()
{
	if (Selected >= 0 || SelectedMoves.Num())
	{
		Selected = -1;
		SelectedMoves.Reset();
		RefreshHighlights();
	}
}

bool AChessBoard::IsLegalTarget(int32 Square) const
{
	for (const chess::Move& M : SelectedMoves)
	{
		if (M.To == Square)
		{
			return true;
		}
	}
	return false;
}

void AChessBoard::SetHoverSquare(int32 Square)
{
	if (Hover != Square)
	{
		Hover = Square;
		RefreshHighlights();
	}
}

void AChessBoard::OnPiecePicked(AChessPiece* Piece)
{
	PlaySound(TEXT("S_Pick"), Piece->GetActorLocation());
	Select(SquareOf(Piece));
}

void AChessBoard::ReturnPiece(AChessPiece* Piece)
{
	const int32 Sq = SquareOf(Piece);
	if (Sq >= 0)
	{
		Piece->AnimateTo(SquareCenter(Sq), 0.22f, 1.5f);
	}
}

bool AChessBoard::TryPlayerMove(int32 From, int32 To, bool bFromHand)
{
	if (State != EChessState::PlayerTurn || From < 0 || To < 0)
	{
		return false;
	}
	TArray<chess::Move> Matches;
	for (const chess::Move& M : Pos.LegalMovesFrom(From))
	{
		if (M.To == To)
		{
			Matches.Add(M);
		}
	}
	if (Matches.IsEmpty())
	{
		return false;
	}
	if (Matches.Num() > 1)
	{
		// Promotion: the pawn waits on the last rank until a piece is chosen on the panel.
		PromotionFrom = From;
		PromotionTo = To;
		State = EChessState::Promotion;
		if (AChessPiece* Pawn = PieceAt[From])
		{
			Pawn->AnimateTo(SquareCenter(To) + FVector(0.f, 0.f, 1.5f), bFromHand ? 0.12f : 0.3f, bFromHand ? 0.f : 3.f);
		}
		Selected = -1;
		SelectedMoves.Reset();
		RefreshHighlights();
		RefreshPanel();
		return true;
	}
	ApplyMove(Matches[0], true, bFromHand);
	return true;
}

void AChessBoard::ApplyMove(const chess::Move& M, bool bAnimate, bool bFromHand)
{
	const int32 Us = Pos.Side;
	const std::string San = Pos.ToSan(M, ChessVR::IsPortuguese() ? "RDTBC" : "KQRBN");
	AChessPiece* Mover = PieceAt[M.From];
	const int32 CaptureSquare = (M.Flags & FlagEnPassant) ? M.To + (Us == White ? -8 : 8) : M.To;
	AChessPiece* Victim = (M.Flags & FlagCapture) ? PieceAt[CaptureSquare] : nullptr;

	Pos.MakeMove(M);
	MoveList.Add(UTF8_TO_TCHAR(Position::ToUci(M).c_str()));
	SanList.Add(UTF8_TO_TCHAR(San.c_str()));
	UE_LOG(LogChessVR, Display, TEXT("CHESSVR: ply %d %s (%s)"), MoveList.Num(), *SanList.Last(), *MoveList.Last());

	PieceAt[CaptureSquare] = nullptr;
	PieceAt[M.From] = nullptr;
	PieceAt[M.To] = Mover;

	const float Duration = bFromHand ? 0.12f : (bAnimate ? 0.42f : 0.01f);
	float Longest = Duration;
	if (Mover)
	{
		Mover->AnimateTo(SquareCenter(M.To), Duration, bFromHand ? 0.f : 3.5f);
		if (M.Promotion)
		{
			Mover->SetType(M.Promotion);
		}
	}
	if (M.Flags & FlagCastle)
	{
		const int32 Home = Us == White ? 0 : 56;
		const bool bShort = M.To == Home + 6;
		const int32 RookFrom = bShort ? Home + 7 : Home;
		const int32 RookTo = bShort ? Home + 5 : Home + 3;
		AChessPiece* Rook = PieceAt[RookFrom];
		PieceAt[RookFrom] = nullptr;
		PieceAt[RookTo] = Rook;
		if (Rook)
		{
			Rook->AnimateTo(SquareCenter(RookTo), 0.42f, 6.f);
			Longest = FMath::Max(Longest, 0.42f);
		}
	}
	bPendingCaptureSound = Victim != nullptr;
	if (Victim)
	{
		TArray<TObjectPtr<AChessPiece>>& Taken = Victim->GetPieceColor() == White ? CapturedWhite : CapturedBlack;
		Victim->SetHeld(true); // captured pieces no longer take laser hits
		Victim->AnimateTo(CapturedSlot(Victim->GetPieceColor(), Taken.Num()), 0.5f, 8.f);
		Taken.Add(Victim);
		Longest = FMath::Max(Longest, 0.5f);
	}

	LastMove = M;
	bHasLastMove = true;
	Selected = -1;
	Hover = -1;
	SelectedMoves.Reset();
	PromotionFrom = PromotionTo = -1;
	AnimationLeft = Longest + 0.02f;
	State = EChessState::Animating;
	RefreshHighlights();
	RefreshPanel();
}

void AChessBoard::AfterMove()
{
	PlaySound(bPendingCaptureSound ? TEXT("S_Capture") : TEXT("S_Place"), SquareCenter(LastMove.To));
	GameResult = Pos.Status();
	if (GameResult != Result::Ongoing)
	{
		State = EChessState::GameOver;
		PlaySound(TEXT("S_End"), GetActorLocation());
		UE_LOG(LogChessVR, Display, TEXT("CHESSVR: game over after %d plies: %s"), MoveList.Num(), *ResultText());
	}
	else
	{
		if (Pos.InCheck(Pos.Side))
		{
			PlaySound(TEXT("S_Check"), GetActorLocation());
		}
		if (Pos.Side == PlayerColor && !bAutoPlay)
		{
			State = EChessState::PlayerTurn;
		}
		else
		{
			AskEngine();
		}
	}
	RefreshHighlights();
	RefreshPanel();
}

void AChessBoard::AskEngine()
{
	if (bEngineFailed || !Engine)
	{
		State = EChessState::NoEngine;
		return;
	}
	State = EChessState::EngineThinking;
	PendingEngineMove.Reset();
	Engine->RequestMove(GameId, FString::Join(MoveList, TEXT(" ")), bAutoPlay ? AutoLevel : Level);
	EngineAskedAt = FPlatformTime::Seconds();
}

void AChessBoard::SetAutoPlay(bool bEnabled, int32 InLevel)
{
	bAutoPlay = bEnabled;
	AutoLevel = InLevel;
	if (bAutoPlay && State == EChessState::PlayerTurn)
	{
		AskEngine();
		RefreshPanel();
	}
}

void AChessBoard::PlayMovesForTest(const TArray<FString>& Moves)
{
	for (const FString& Uci : Moves)
	{
		chess::Move M;
		if (!Pos.FindLegal(TCHAR_TO_UTF8(*Uci), M))
		{
			UE_LOG(LogChessVR, Warning, TEXT("CHESSVR: test move %s is not legal"), *Uci);
			break;
		}
		ApplyMove(M, false, false);
	}
}

void AChessBoard::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (State == EChessState::Animating)
	{
		AnimationLeft -= DeltaSeconds;
		if (AnimationLeft <= 0.f)
		{
			AfterMove();
		}
		return;
	}

	if (State != EChessState::EngineThinking || !Engine)
	{
		return;
	}
	if (Engine->HasFailed())
	{
		bEngineFailed = true;
		State = EChessState::NoEngine;
		RefreshPanel();
		return;
	}
	int32 ResultGame = 0;
	FString Uci;
	while (Engine->PollResult(ResultGame, Uci))
	{
		if (ResultGame == GameId)
		{
			PendingEngineMove = Uci;
		}
	}
	// A short minimum wait, so a reply never lands in the same instant as the player's move.
	const double MinThink = bAutoPlay ? 0.05 : 0.6;
	if (!PendingEngineMove.IsEmpty() && FPlatformTime::Seconds() - EngineAskedAt >= MinThink)
	{
		chess::Move M;
		if (Pos.FindLegal(TCHAR_TO_UTF8(*PendingEngineMove), M))
		{
			ApplyMove(M, true, false);
		}
		else
		{
			UE_LOG(LogChessVR, Warning, TEXT("CHESSVR: engine answered an illegal move '%s'"), *PendingEngineMove);
			bEngineFailed = true;
			State = EChessState::NoEngine;
			RefreshPanel();
		}
		PendingEngineMove.Reset();
	}
}

void AChessBoard::OnButton(EChessButton Button)
{
	if (Panel)
	{
		Panel->Press(Button);
	}
	switch (Button)
	{
	case EChessButton::NewWhite:
		NewGame(White);
		break;
	case EChessButton::NewBlack:
		NewGame(Black);
		break;
	case EChessButton::Level:
		Level = (Level + 1) % ChessLevels::Count();
		SaveSettings();
		RefreshPanel();
		break;
	case EChessButton::PromoteQueen:
	case EChessButton::PromoteRook:
	case EChessButton::PromoteBishop:
	case EChessButton::PromoteKnight:
	{
		if (State != EChessState::Promotion)
		{
			break;
		}
		const int32 Type = Button == EChessButton::PromoteQueen ? Queen : Button == EChessButton::PromoteRook ? Rook
			: Button == EChessButton::PromoteBishop ? Bishop : Knight;
		for (const chess::Move& M : Pos.LegalMovesFrom(PromotionFrom))
		{
			if (M.To == PromotionTo && M.Promotion == Type)
			{
				State = EChessState::PlayerTurn;
				ApplyMove(M, true, true);
				break;
			}
		}
		break;
	}
	default:
		break;
	}
}

FVector AChessBoard::CapturedSlot(int32 Color, int32 Index) const
{
	// Each side keeps what it took on its right: black pieces next to white's right hand (-X),
	// white pieces next to black's right hand (+X). Two columns of eight.
	const int32 Column = Index / 8;
	const int32 Row = Index % 8;
	const float Sign = Color == White ? 1.f : -1.f;
	const FVector Local(Sign * (Half + FrameWidth + 5.f + Column * 4.6f), Sign * (Half - 4.f - Row * 4.6f), 0.f);
	return GetActorTransform().TransformPosition(Local);
}

void AChessBoard::RefreshHighlights()
{
	TArray<FLinearColor> Colors;
	TArray<float> Opacity;
	Colors.Init(FLinearColor::Black, 64);
	Opacity.Init(0.f, 64);
	TArray<bool> ShowDot;
	ShowDot.Init(false, 64);

	auto Mark = [&](int32 Sq, const FLinearColor& Color, float Alpha)
	{
		if (Sq >= 0 && Sq < 64)
		{
			Colors[Sq] = Color;
			Opacity[Sq] = Alpha;
		}
	};

	if (bHasLastMove)
	{
		Mark(LastMove.From, LastMoveColor, 0.38f);
		Mark(LastMove.To, LastMoveColor, 0.5f);
	}
	if (State == EChessState::Promotion)
	{
		Mark(PromotionTo, SelectedColor, 0.6f);
	}
	if (GameResult != Result::Stalemate && Pos.InCheck(Pos.Side))
	{
		Mark(Pos.KingSquare(Pos.Side), CheckColor, 0.65f);
	}
	if (Selected >= 0)
	{
		Mark(Selected, SelectedColor, 0.6f);
		for (const chess::Move& M : SelectedMoves)
		{
			if (M.Flags & FlagCapture)
			{
				Mark(M.To, CaptureColor, 0.6f);
			}
			else
			{
				ShowDot[M.To] = true;
			}
		}
		if (IsLegalTarget(Hover))
		{
			Mark(Hover, HoverColor, 0.65f);
			ShowDot[Hover] = false;
		}
	}

	for (int32 Sq = 0; Sq < 64; ++Sq)
	{
		const bool bShow = Opacity[Sq] > 0.f;
		Overlays[Sq]->SetVisibility(bShow);
		if (bShow && OverlayMaterials.IsValidIndex(Sq))
		{
			OverlayMaterials[Sq]->SetVectorParameterValue(TEXT("Color"), Colors[Sq]);
			OverlayMaterials[Sq]->SetScalarParameterValue(TEXT("Opacity"), Opacity[Sq]);
		}
		Dots[Sq]->SetVisibility(ShowDot[Sq]);
	}
}

FString AChessBoard::MoveHistoryText() const
{
	if (SanList.IsEmpty())
	{
		return FString();
	}
	int32 Start = FMath::Max(0, SanList.Num() - 6);
	Start -= Start % 2;
	FString Text;
	for (int32 I = Start; I < SanList.Num(); ++I)
	{
		if (I % 2 == 0)
		{
			Text += FString::Printf(TEXT("%s%d. %s"), Text.IsEmpty() ? TEXT("") : TEXT("   "), I / 2 + 1, *SanList[I]);
		}
		else
		{
			Text += TEXT(" ") + SanList[I];
		}
	}
	return Text;
}

FString AChessBoard::ResultText() const
{
	switch (GameResult)
	{
	case Result::WhiteWins:
	case Result::BlackWins:
	{
		const int32 Winner = GameResult == Result::WhiteWins ? White : Black;
		if (bAutoPlay)
		{
			return ChessVR::Tr(TEXT("Xeque-mate: "), TEXT("Checkmate: ")) + ColorName(Winner)
				+ ChessVR::Tr(TEXT(" vencem"), TEXT(" wins"));
		}
		return Winner == PlayerColor ? ChessVR::Tr(TEXT("Xeque-mate: você venceu!"), TEXT("Checkmate: you win!"))
			: ChessVR::Tr(TEXT("Xeque-mate: o Stockfish venceu"), TEXT("Checkmate: Stockfish wins"));
	}
	case Result::Stalemate:
		return ChessVR::Tr(TEXT("Empate por afogamento"), TEXT("Draw by stalemate"));
	case Result::FiftyMoves:
		return ChessVR::Tr(TEXT("Empate pela regra dos 50 lances"), TEXT("Draw by the fifty-move rule"));
	case Result::Repetition:
		return ChessVR::Tr(TEXT("Empate por repetição"), TEXT("Draw by repetition"));
	case Result::InsufficientMaterial:
		return ChessVR::Tr(TEXT("Empate: material insuficiente"), TEXT("Draw: insufficient material"));
	default:
		return FString();
	}
}

void AChessBoard::RefreshPanel()
{
	if (!Panel)
	{
		return;
	}
	const bool bCheck = Pos.InCheck(Pos.Side);
	switch (State)
	{
	case EChessState::PlayerTurn:
		Panel->SetStatus(bCheck ? ChessVR::Tr(TEXT("Xeque! Sua vez"), TEXT("Check! Your move"))
			: ChessVR::Tr(TEXT("Sua vez, "), TEXT("Your move, ")) + ColorName(PlayerColor), bCheck ? AlertText : NormalText);
		break;
	case EChessState::Promotion:
		Panel->SetStatus(ChessVR::Tr(TEXT("Promover o peão a:"), TEXT("Promote the pawn to:")), AlertText);
		break;
	case EChessState::EngineThinking:
		Panel->SetStatus(bAutoPlay ? ColorName(Pos.Side, true) + ChessVR::Tr(TEXT(" pensando..."), TEXT(" thinking..."))
			: ChessVR::Tr(TEXT("Stockfish pensando..."), TEXT("Stockfish is thinking...")), ThinkingText);
		break;
	case EChessState::Animating:
		break;
	case EChessState::GameOver:
		Panel->SetStatus(ResultText(), ResultTextColor);
		break;
	case EChessState::NoEngine:
		Panel->SetStatus(ChessVR::Tr(TEXT("Stockfish não encontrado"), TEXT("Stockfish not found")), AlertText);
		break;
	}

	FString Info = MoveHistoryText();
	if (State == EChessState::NoEngine)
	{
		Info = TEXT("winget install Stockfish.Stockfish");
	}
	else if (Info.IsEmpty())
	{
		Info = ChessVR::Tr(TEXT("Você joga de "), TEXT("You play ")) + ColorName(PlayerColor);
	}
	Panel->SetInfo(Info);

	TArray<TPair<EChessButton, FString>> Buttons;
	if (State == EChessState::Promotion)
	{
		Buttons.Add({ EChessButton::PromoteQueen, ChessVR::Tr(TEXT("Dama"), TEXT("Queen")) });
		Buttons.Add({ EChessButton::PromoteRook, ChessVR::Tr(TEXT("Torre"), TEXT("Rook")) });
		Buttons.Add({ EChessButton::PromoteBishop, ChessVR::Tr(TEXT("Bispo"), TEXT("Bishop")) });
		Buttons.Add({ EChessButton::PromoteKnight, ChessVR::Tr(TEXT("Cavalo"), TEXT("Knight")) });
	}
	else
	{
		Buttons.Add({ EChessButton::NewWhite, ChessVR::Tr(TEXT("Nova partida de brancas"), TEXT("New game as white")) });
		Buttons.Add({ EChessButton::NewBlack, ChessVR::Tr(TEXT("Nova partida de pretas"), TEXT("New game as black")) });
		Buttons.Add({ EChessButton::Level, ChessVR::Tr(TEXT("Nível: "), TEXT("Level: ")) + ChessLevels::DisplayName(Level) });
	}
	Panel->SetButtons(Buttons);
}

void AChessBoard::PlaySound(const TCHAR* Name, const FVector& Where) const
{
	if (USoundBase* Sound = ChessVR::Sound(Name))
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Where);
	}
}
