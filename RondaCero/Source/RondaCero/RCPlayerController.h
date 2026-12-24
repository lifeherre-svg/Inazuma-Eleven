#pragma once
#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "RCPlayerController.generated.h"

class ARCCharacter;
class ARCGameMode;

enum class ERCTouch : uint8 { None, Stick, Look, Fire, FireLeft, Ads, Jump, Crouch, Reload, Swap, Ability1, Ability2, Use, Pause, Shop };

struct FRCButton
{
	ERCTouch Id;
	FVector2D Center; // píxeles
	float Radius;
	const TCHAR* Label;
};

/** Lee táctil, ratón y teclado directamente, sin mapas de entrada ni assets. */
UCLASS()
class ARCPlayerController : public APlayerController
{
	GENERATED_BODY()
public:
	ARCPlayerController();
	virtual void BeginPlay() override;
	virtual void PlayerTick(float Dt) override;

	/** Botones táctiles visibles ahora mismo; HUD y entrada comparten esta única fuente. */
	void GetButtons(const FVector2D& View, TArray<FRCButton>& Out) const;
	bool IsHeld(ERCTouch Id) const;
	bool MenuOpen() const;
	ARCCharacter* Me() const;

	bool bTouchMode = false, bShopOpen = false, bPauseOpen = false, bAdsOn = false;
	float UseProgress = -1.f;
	bool bStickActive = false;
	FVector2D StickOrigin = FVector2D::ZeroVector, StickNow = FVector2D::ZeroVector;

private:
	struct FFinger { bool bDown = false; ERCTouch Role = ERCTouch::None; FVector2D Last = FVector2D::ZeroVector; };

	void Tap(const FVector2D& P);
	void Command(FName Id);
	void Press(ERCTouch Id);
	void Release(ERCTouch Id);
	void ReleaseAll();
	void PollTouch(const FVector2D& View);
	void PollDesktop();
	void AddLook(float Yaw, float Pitch);
	void UpdateAssist();
	void Spectate();
	void SetPaused(bool bOn);
	void SyncCursor();

	static constexpr int32 MaxFingers = 10;
	FFinger Fingers[MaxFingers];
	FVector2D KeyMove = FVector2D::ZeroVector;
	bool bMouseFire = false, bKeyUse = false, bKeySprint = false, bKeyCrouch = false, bCursorSync = false, bCursorShown = false;
	bool bNearEnemy = false, bOnEnemy = false;
	int32 LastPhase = -1;
};
