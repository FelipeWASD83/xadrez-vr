#pragma once

#include "CoreMinimal.h"

DECLARE_LOG_CATEGORY_EXTERN(LogChessVR, Log, All);

class UMaterialInstanceDynamic;
class USoundBase;
class UStaticMesh;

namespace ChessVR
{
	// Screen text follows the system language (Portuguese or English); -lang=en / -lang=pt override it.
	bool IsPortuguese();
	FString Tr(const TCHAR* Pt, const TCHAR* En);

	UStaticMesh* EngineMesh(const TCHAR* Name); // Cube, Plane, Cylinder, Sphere, Cone
	UStaticMesh* PieceMesh(int32 PieceType);    // chess::PieceType
	USoundBase* Sound(const TCHAR* Name);

	// Lit surface: texture (or plain white) times tint.
	UMaterialInstanceDynamic* MakeSurface(UObject* Outer, const TCHAR* Texture, const FLinearColor& Tint, float Roughness,
		float UVScale = 1.f, float Specular = 0.5f);
	// Unlit color; translucent version takes an opacity.
	UMaterialInstanceDynamic* MakeGlow(UObject* Outer, const FLinearColor& Color, float Strength, bool bTranslucent, float Opacity = 1.f);

	// Fixed exposure of the room (EV bias). Emissive colors are multiplied by 2^-ExposureBias so a
	// glow of strength 1 still shows at full brightness. -exposure=<bias> overrides it for calibrating.
	float ExposureBias();
	float EmissiveScale();

	// Board geometry, in centimeters.
	constexpr float SquareSize = 5.5f;
	constexpr float TableTop = 74.f;
	constexpr float BoardThickness = 2.f;
	constexpr float BoardTop = TableTop + BoardThickness;
}
