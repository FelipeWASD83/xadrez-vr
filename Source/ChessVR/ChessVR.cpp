#include "ChessVR.h"

#include "ChessRules.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture.h"
#include "HAL/PlatformMisc.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Modules/ModuleManager.h"
#include "Sound/SoundBase.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, ChessVR, "ChessVR");

DEFINE_LOG_CATEGORY(LogChessVR);

namespace ChessVR
{
	bool IsPortuguese()
	{
		static const bool bPortuguese = []()
		{
			FString Lang;
			if (FParse::Value(FCommandLine::Get(), TEXT("lang="), Lang))
			{
				return Lang.StartsWith(TEXT("pt"));
			}
			// The Windows language, not Unreal's culture (which falls back to English without localization data).
			return FPlatformMisc::GetDefaultLanguage().StartsWith(TEXT("pt"));
		}();
		return bPortuguese;
	}

	float ExposureBias()
	{
		static const float Bias = []()
		{
			float Value = -5.f;
			FParse::Value(FCommandLine::Get(), TEXT("exposure="), Value);
			return Value;
		}();
		return Bias;
	}

	float EmissiveScale()
	{
		return FMath::Pow(2.f, -ExposureBias());
	}

	FString Tr(const TCHAR* Pt, const TCHAR* En)
	{
		return IsPortuguese() ? FString(Pt) : FString(En);
	}

	UStaticMesh* EngineMesh(const TCHAR* Name)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Name, Name));
	}

	UStaticMesh* PieceMesh(int32 PieceType)
	{
		static const TCHAR* Names[] = { TEXT(""), TEXT("Pawn"), TEXT("Knight"), TEXT("Bishop"), TEXT("Rook"), TEXT("Queen"), TEXT("King") };
		if (PieceType < 1 || PieceType > 6)
		{
			return nullptr;
		}
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/ChessVR/Pieces/SM_%s.SM_%s"), Names[PieceType], Names[PieceType]));
	}

	USoundBase* Sound(const TCHAR* Name)
	{
		return LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/ChessVR/Sounds/%s.%s"), Name, Name));
	}

	UMaterialInstanceDynamic* MakeSurface(UObject* Outer, const TCHAR* Texture, const FLinearColor& Tint, float Roughness, float UVScale, float Specular)
	{
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ChessVR/Materials/M_Surface.M_Surface"));
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Base, Outer);
		if (!Mid)
		{
			return nullptr;
		}
		if (Texture)
		{
			if (UTexture* Tex = LoadObject<UTexture>(nullptr, *FString::Printf(TEXT("/Game/ChessVR/Textures/%s.%s"), Texture, Texture)))
			{
				Mid->SetTextureParameterValue(TEXT("BaseTexture"), Tex);
			}
		}
		Mid->SetVectorParameterValue(TEXT("Tint"), Tint);
		Mid->SetScalarParameterValue(TEXT("Roughness"), Roughness);
		Mid->SetScalarParameterValue(TEXT("UVScale"), UVScale);
		Mid->SetScalarParameterValue(TEXT("Specular"), Specular);
		return Mid;
	}

	UMaterialInstanceDynamic* MakeGlow(UObject* Outer, const FLinearColor& Color, float Strength, bool bTranslucent, float Opacity)
	{
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr,
			bTranslucent ? TEXT("/Game/ChessVR/Materials/M_Overlay.M_Overlay") : TEXT("/Game/ChessVR/Materials/M_Glow.M_Glow"));
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Base, Outer);
		if (!Mid)
		{
			return nullptr;
		}
		Mid->SetVectorParameterValue(TEXT("Color"), Color);
		Mid->SetScalarParameterValue(TEXT("Strength"), Strength * EmissiveScale());
		if (bTranslucent)
		{
			Mid->SetScalarParameterValue(TEXT("Opacity"), Opacity);
		}
		return Mid;
	}
}
