#pragma once

#include "CoreMinimal.h"
#include "ChessRules.h"
#include "GameFramework/Actor.h"
#include "StockfishEngine.h"
#include "ChessBoard.generated.h"

class AChessPanel;
class AChessPiece;
class UBoxComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;
class UTextRenderComponent;
enum class EChessButton : uint8;

enum class EChessState : uint8
{
	PlayerTurn,
	Promotion,
	EngineThinking,
	Animating,
	GameOver,
	NoEngine,
};

// The board on the table, the pieces on it and the game itself: rules, the Stockfish opponent,
// highlights, captured pieces and the panel text. The board center is the actor origin at table
// height; ranks run along +Y (1 to 8) and white sits on the -Y side, so files run along -X (a to h).
UCLASS()
class AChessBoard : public AActor
{
	GENERATED_BODY()

public:
	AChessBoard();
	virtual ~AChessBoard() override;

	void SetPanel(AChessPanel* InPanel) { Panel = InPanel; }
	void NewGame(int32 PlayerColor);
	void OnButton(EChessButton Button);

	int32 GetPlayerColor() const { return PlayerColor; }
	EChessState GetState() const { return State; }
	bool IsPlayerTurn() const { return State == EChessState::PlayerTurn; }

	// Squares: 0 = a1 ... 63 = h8.
	FVector SquareCenter(int32 Square) const;
	int32 SquareAtWorld(const FVector& World, float Margin = 0.f) const;
	AChessPiece* GetPiece(int32 Square) const;
	int32 SquareOf(const AChessPiece* Piece) const;
	bool CanPickUp(const AChessPiece* Piece) const;

	void Select(int32 Square);
	void ClearSelection();
	int32 GetSelected() const { return Selected; }
	bool IsLegalTarget(int32 Square) const;
	void SetHoverSquare(int32 Square);

	// Plays From -> To for the player. bFromHand: the piece was carried there by hand, so it only
	// snaps into place. Returns false if the move is not legal.
	bool TryPlayerMove(int32 From, int32 To, bool bFromHand);
	void ReturnPiece(AChessPiece* Piece);
	void OnPiecePicked(AChessPiece* Piece);

	// Test mode: Stockfish plays both sides, or a fixed list of UCI moves is played at once.
	void SetAutoPlay(bool bEnabled, int32 InLevel);
	void PlayMovesForTest(const TArray<FString>& Moves);
	int32 GetPlyCount() const { return MoveList.Num(); }

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> BoardBase;
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> LightSquares;
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> DarkSquares;
	UPROPERTY()
	TObjectPtr<UBoxComponent> PlayArea;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Overlays;
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> OverlayMaterials;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Dots;
	UPROPERTY()
	TArray<TObjectPtr<UTextRenderComponent>> Labels;
	UPROPERTY()
	TObjectPtr<AChessPanel> Panel;
	UPROPERTY()
	TArray<TObjectPtr<AChessPiece>> Pieces; // every piece actor, on the board or captured
	UPROPERTY()
	TArray<TObjectPtr<AChessPiece>> CapturedWhite; // white pieces that black took
	UPROPERTY()
	TArray<TObjectPtr<AChessPiece>> CapturedBlack;

	AChessPiece* PieceAt[64] = {};

	chess::Position Pos;
	TArray<FString> MoveList; // UCI, from the start position
	TArray<FString> SanList;
	EChessState State = EChessState::PlayerTurn;
	chess::Result GameResult = chess::Result::Ongoing;
	int32 PlayerColor = chess::White;
	int32 Level = 2;
	int32 GameId = 0;
	int32 Selected = -1;
	int32 Hover = -1;
	TArray<chess::Move> SelectedMoves;
	bool bHasLastMove = false;
	chess::Move LastMove;
	int32 PromotionFrom = -1;
	int32 PromotionTo = -1;
	float AnimationLeft = 0.f;
	double EngineAskedAt = 0.0;
	FString PendingEngineMove;
	bool bPendingCaptureSound = false;
	bool bAutoPlay = false;
	int32 AutoLevel = 0;
	bool bEngineFailed = false;

	TUniquePtr<FStockfishEngine> Engine;

	void SpawnPieces();
	void ClearPieces();
	void PlaceLabels();
	void ApplyMove(const chess::Move& M, bool bAnimate, bool bFromHand);
	void AfterMove();
	void AskEngine();
	FVector CapturedSlot(int32 Color, int32 Index) const;
	void RefreshHighlights();
	void RefreshPanel();
	FString MoveHistoryText() const;
	FString ResultText() const;
	void PlaySound(const TCHAR* Name, const FVector& Where) const;
	void LoadSettings();
	void SaveSettings() const;
};
