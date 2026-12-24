#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "RCHUD.generated.h"

class ARCCharacter;
class ARCGameMode;
class ARCPlayerController;
class UFont;

/** Toda la interfaz se dibuja con Canvas en un lienzo virtual de 720 de alto. */
UCLASS()
class ARCHUD : public AHUD
{
	GENERATED_BODY()
public:
	ARCHUD();
	virtual void DrawHUD() override;
	/** Id del control de menú bajo el punto (en píxeles), o NAME_None. */
	FName HitTest(const FVector2D& Pixel) const;

private:
	struct FZone { FName Id; FBox2D Box; };

	void Fill(float X, float Y, float W, float H, const FLinearColor& C);
	void Say(const FString& S, float X, float Y, float Size, const FLinearColor& C, bool bCenter = false, bool bBold = true);
	void Line(float X0, float Y0, float X1, float Y1, const FLinearColor& C, float T = 2.f);
	void Disc(float X, float Y, float R, const FLinearColor& Inside, const FLinearColor& Edge);
	void Option(const FName& Id, const FString& S, float X, float Y, float W, float H, bool bOn, float Size = 20.f);

	void DrawMenu();
	void DrawShop();
	void DrawPause();
	void DrawResults();
	void DrawCombat(ARCCharacter* C);
	void DrawTop();
	void DrawMinimap(ARCCharacter* C);
	void DrawFeed();
	void DrawTouch();
	void DrawSettings(float X, float Y);

	UPROPERTY() TObjectPtr<UFont> Font;
	ARCGameMode* GM = nullptr;       // válidos solo durante DrawHUD
	ARCPlayerController* PC = nullptr;
	float U = 1.f, VW = 1280.f, Now = 0.f;
	static constexpr float VH = 720.f;
	TArray<FZone> Zones;
};
