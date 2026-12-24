#include "RCPlayerController.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "RCCharacter.h"
#include "RCGameMode.h"
#include "RCHUD.h"

ARCPlayerController::ARCPlayerController()
{
	bAutoManageActiveCameraTarget = false;
}

void ARCPlayerController::BeginPlay()
{
	Super::BeginPlay();
#if PLATFORM_ANDROID || PLATFORM_IOS
	bTouchMode = true;
#endif
	SyncCursor();
}

ARCCharacter* ARCPlayerController::Me() const
{
	ARCCharacter* C = Cast<ARCCharacter>(GetPawn());
	return C && C->bAlive ? C : nullptr;
}

bool ARCPlayerController::MenuOpen() const
{
	const ARCGameMode* GM = ARCGameMode::Get(this);
	return bShopOpen || bPauseOpen || !GM || GM->Phase == ERCPhase::Menu || GM->Phase == ERCPhase::MatchOver;
}

void ARCPlayerController::SyncCursor()
{
	const bool bShow = !bTouchMode && MenuOpen();
	if (bCursorSync && bShow == bCursorShown) return;
	bCursorSync = true;
	bCursorShown = bShow;
	bShowMouseCursor = bShow;
	if (bShow)
	{
		FInputModeGameAndUI M;
		M.SetHideCursorDuringCapture(false);
		SetInputMode(M);
	}
	else SetInputMode(FInputModeGameOnly());
}

// ---------------------------------------------------------------- botones

void ARCPlayerController::GetButtons(const FVector2D& View, TArray<FRCButton>& Out) const
{
	const float U = View.Y / 720.f, R = View.X - 28.f * U, B = View.Y;
	auto Add = [&](ERCTouch Id, float X, float Y, float Radius, const TCHAR* Label) { Out.Add({Id, FVector2D(X, Y), Radius * U, Label}); };
	Add(ERCTouch::Pause, R - 24 * U, 40 * U, 26, TEXT("II"));
	const ARCGameMode* GM = ARCGameMode::Get(this);
	const ARCCharacter* C = Me();
	if (!GM || !C) return;
	if (GM->Phase == ERCPhase::Buy || GM->Mode == ERCMode::Skirmish) Add(ERCTouch::Shop, R - 100 * U, 40 * U, 32, TEXT("ARMAS"));
	Add(ERCTouch::Fire, R - 150 * U, B - 235 * U, 64, TEXT("FUEGO"));
	Add(ERCTouch::FireLeft, 100 * U, B - 420 * U, 42, TEXT("FUEGO"));
	Add(ERCTouch::Ads, R - 290 * U, B - 195 * U, 44, TEXT("MIRA"));
	Add(ERCTouch::Jump, R - 50 * U, B - 140 * U, 42, TEXT("SALTO"));
	Add(ERCTouch::Crouch, R - 165 * U, B - 90 * U, 42, TEXT("BAJAR"));
	Add(ERCTouch::Reload, R - 285 * U, B - 85 * U, 36, TEXT("CARGA"));
	Add(ERCTouch::Swap, R - 375 * U, B - 70 * U, 34, TEXT("ARMA"));
	const FRCAgentSpec& A = RCData::Agent(C->Agent);
	Add(ERCTouch::Ability1, R - 50 * U, B - 350 * U, 40, RCData::AbilityName(A.Abilities[0]));
	Add(ERCTouch::Ability2, R - 160 * U, B - 375 * U, 40, RCData::AbilityName(A.Abilities[1]));
	if (GM->CanPlant(C)) Add(ERCTouch::Use, R - 420 * U, B - 260 * U, 52, TEXT("PLANTAR"));
	else if (GM->CanDefuse(C)) Add(ERCTouch::Use, R - 420 * U, B - 260 * U, 52, TEXT("ANULAR"));
}

bool ARCPlayerController::IsHeld(ERCTouch Id) const
{
	for (const FFinger& F : Fingers) if (F.bDown && F.Role == Id) return true;
	return false;
}

void ARCPlayerController::Press(ERCTouch Id)
{
	ARCCharacter* C = Me();
	if (Id == ERCTouch::Pause) { SetPaused(true); return; }
	if (Id == ERCTouch::Shop) { bShopOpen = true; ReleaseAll(); return; }
	if (!C) return;
	switch (Id)
	{
	case ERCTouch::Ads: bAdsOn = !bAdsOn; break;
	case ERCTouch::Jump: if (!C->bFrozen) { C->SetCrouchInput(false); C->Jump(); } break;
	case ERCTouch::Crouch: C->SetCrouchInput(!C->GetCharacterMovement()->IsCrouching()); break;
	case ERCTouch::Reload: C->Reload(); break;
	case ERCTouch::Swap: C->SwitchWeapon(); break;
	case ERCTouch::Ability1: C->UseAbility(0); break;
	case ERCTouch::Ability2: C->UseAbility(1); break;
	default: break;
	}
}

void ARCPlayerController::Release(ERCTouch Id)
{
	if (Id == ERCTouch::Stick) bStickActive = false;
	if (Id == ERCTouch::Jump) if (ARCCharacter* C = Me()) C->StopJumping();
}

void ARCPlayerController::ReleaseAll()
{
	// Los dedos siguen apoyados, pero dejan de mandar hasta que se levanten.
	for (FFinger& F : Fingers) F.Role = ERCTouch::None;
	bStickActive = bAdsOn = false;
}

// ---------------------------------------------------------------- menús

void ARCPlayerController::SetPaused(bool bOn)
{
	bPauseOpen = bOn;
	if (bOn) ReleaseAll();
	// Se congela el tiempo en vez de usar SetPause: así este controlador sigue leyendo la entrada.
	UGameplayStatics::SetGlobalTimeDilation(this, bOn ? .0001f : 1.f);
}

void ARCPlayerController::Tap(const FVector2D& P)
{
	if (const ARCHUD* H = Cast<ARCHUD>(GetHUD())) Command(H->HitTest(P));
}

void ARCPlayerController::Command(FName Id)
{
	ARCGameMode* GM = ARCGameMode::Get(this);
	if (!GM || Id.IsNone()) return;
	const FString S = Id.ToString();
	const int32 Digit = S.Len() > 0 && FChar::IsDigit(S[S.Len() - 1]) ? S[S.Len() - 1] - TEXT('0') : -1;
	URCSave* Save = GM->Settings;

	if (S == TEXT("play")) { SetPaused(false); GM->StartMatch_RC(); }
	else if (S == TEXT("menu")) { SetPaused(false); bShopOpen = false; GM->QuitToMenu(); }
	else if (S == TEXT("resume")) SetPaused(false);
	else if (S == TEXT("close")) bShopOpen = false;
	else if (S == TEXT("shield")) GM->BuyShield(0);
	else if (S.StartsWith(TEXT("buy-"))) GM->Buy(0, ERCWeapon(Digit));
	else
	{
		if (S.StartsWith(TEXT("agent-"))) Save->Agent = Digit;
		else if (S.StartsWith(TEXT("mode-"))) Save->Mode = Digit;
		else if (S.StartsWith(TEXT("diff-"))) Save->Difficulty = Digit;
		else if (S == TEXT("sensdown")) Save->Sensitivity = FMath::Max(.3f, Save->Sensitivity - .1f);
		else if (S == TEXT("sensup")) Save->Sensitivity = FMath::Min(3.f, Save->Sensitivity + .1f);
		else if (S == TEXT("autofire")) Save->bAutoFire = !Save->bAutoFire;
		GM->SaveSettings();
	}
}

// ---------------------------------------------------------------- entrada

void ARCPlayerController::AddLook(float Yaw, float Pitch)
{
	const ARCCharacter* C = Me();
	const ARCGameMode* GM = ARCGameMode::Get(this);
	if (!C || !GM) return;
	// Con la mira puesta se gira proporcionalmente más despacio; cerca de un rival, el táctil frena.
	float Scale = GM->Settings->Sensitivity * C->CurrentFov() / 90.f;
	if (bTouchMode && bNearEnemy) Scale *= .55f;
	FRotator R = GetControlRotation();
	R.Yaw += Yaw * Scale;
	R.Pitch = FMath::Clamp(float(FRotator::NormalizeAxis(R.Pitch)) + Pitch * Scale, -85.f, 85.f);
	R.Roll = 0.f;
	SetControlRotation(R);
}

void ARCPlayerController::PollTouch(const FVector2D& View)
{
	TArray<FRCButton> Buttons;
	for (int32 I = 0; I < MaxFingers; ++I)
	{
		float X = 0.f, Y = 0.f;
		bool bNow = false;
		GetInputTouchState(ETouchIndex::Type(I), X, Y, bNow);
		FFinger& F = Fingers[I];
		const FVector2D P(X, Y);

		if (bNow && !F.bDown)
		{
			bTouchMode = true;
			F.bDown = true;
			F.Last = P;
			F.Role = ERCTouch::None;
			if (MenuOpen()) { Tap(P); continue; }

			Buttons.Reset();
			GetButtons(View, Buttons);
			const FRCButton* Hit = Buttons.FindByPredicate([&P](const FRCButton& B) { return FVector2D::Distance(P, B.Center) < B.Radius * 1.12f; });
			if (Hit) { F.Role = Hit->Id; Press(Hit->Id); }
			else if (X < View.X * .42f && !bStickActive)
			{
				F.Role = ERCTouch::Stick;
				bStickActive = true;
				StickOrigin = StickNow = P;
			}
			else F.Role = ERCTouch::Look;
		}
		else if (bNow)
		{
			const FVector2D D = P - F.Last;
			F.Last = P;
			if (F.Role == ERCTouch::Stick) StickNow = P;
			// Los botones de disparo y mira también giran la cámara al arrastrar.
			else if (F.Role == ERCTouch::Look || F.Role == ERCTouch::Fire || F.Role == ERCTouch::Ads) AddLook(D.X / View.Y * 150.f, -D.Y / View.Y * 115.f);
		}
		else if (F.bDown)
		{
			Release(F.Role);
			F = FFinger();
		}
	}
}

void ARCPlayerController::PollDesktop()
{
	if (WasInputKeyJustPressed(EKeys::Escape) || WasInputKeyJustPressed(EKeys::P) || WasInputKeyJustPressed(EKeys::Android_Back))
	{
		const ARCGameMode* GM = ARCGameMode::Get(this);
		if (bShopOpen) bShopOpen = false;
		else if (GM->Phase != ERCPhase::Menu && GM->Phase != ERCPhase::MatchOver) SetPaused(!bPauseOpen);
	}
	KeyMove = FVector2D::ZeroVector;
	bMouseFire = bKeyUse = bKeySprint = false;
	if (bTouchMode) return;

	if (WasInputKeyJustPressed(EKeys::B)) bShopOpen = !bShopOpen;
	if (MenuOpen())
	{
		float X = 0.f, Y = 0.f;
		if (WasInputKeyJustPressed(EKeys::LeftMouseButton) && GetMousePosition(X, Y)) Tap(FVector2D(X, Y));
		return;
	}
	KeyMove.X = float(IsInputKeyDown(EKeys::W)) - float(IsInputKeyDown(EKeys::S));
	KeyMove.Y = float(IsInputKeyDown(EKeys::D)) - float(IsInputKeyDown(EKeys::A));
	bKeySprint = IsInputKeyDown(EKeys::LeftShift);
	bMouseFire = IsInputKeyDown(EKeys::LeftMouseButton);
	bKeyUse = IsInputKeyDown(EKeys::F);
	bAdsOn = IsInputKeyDown(EKeys::RightMouseButton);
	if (WasInputKeyJustPressed(EKeys::SpaceBar)) Press(ERCTouch::Jump);
	if (WasInputKeyJustReleased(EKeys::SpaceBar)) Release(ERCTouch::Jump);
	if (WasInputKeyJustPressed(EKeys::R)) Press(ERCTouch::Reload);
	if (WasInputKeyJustPressed(EKeys::Q)) Press(ERCTouch::Swap);
	if (WasInputKeyJustPressed(EKeys::C)) Press(ERCTouch::Ability1);
	if (WasInputKeyJustPressed(EKeys::E)) Press(ERCTouch::Ability2);
	const bool bCrouch = IsInputKeyDown(EKeys::LeftControl);
	if (bCrouch != bKeyCrouch) if (ARCCharacter* C = Me()) C->SetCrouchInput(bCrouch);
	bKeyCrouch = bCrouch;
	float DX = 0.f, DY = 0.f;
	GetInputMouseDelta(DX, DY);
	AddLook(DX * 2.5f, DY * 2.5f);
}

void ARCPlayerController::UpdateAssist()
{
	bNearEnemy = bOnEnemy = false;
	const ARCCharacter* C = Me();
	const ARCGameMode* GM = ARCGameMode::Get(this);
	if (!C || !bTouchMode) return;
	const FVector Eye = C->EyeLocation(), Dir = GetControlRotation().Vector();
	for (int32 I = 0; I < GM->Slots.Num(); ++I)
	{
		const ARCCharacter* E = GM->PawnOf(I);
		if (!E || !E->bAlive || E->Team == C->Team) continue;
		const FVector Chest = E->GetActorLocation() + FVector(0, 0, 25);
		if (FVector::DotProduct(Dir, Chest - Eye) <= 0.f) continue;
		const float Miss = FMath::Min(FMath::PointDistToLine(Chest, Dir, Eye), FMath::PointDistToLine(E->HeadLocation(), Dir, Eye));
		if (Miss > 95.f || !GM->Sees(C, Chest)) continue;
		bNearEnemy = true;
		bOnEnemy |= Miss < 24.f;
	}
}

void ARCPlayerController::Spectate()
{
	ARCGameMode* GM = ARCGameMode::Get(this);
	if (Me() || GM->Phase == ERCPhase::Menu || GM->Mode == ERCMode::Skirmish) return;
	const ARCCharacter* Mine = GM->PawnOf(0);
	if (Mine && GetWorld()->GetTimeSeconds() - Mine->LastDamageTime < 1.5f) return;
	const ARCCharacter* Watching = Cast<ARCCharacter>(GetViewTarget());
	if (Watching && Watching->bAlive) return;
	for (int32 I = 1; I < GM->Slots.Num(); ++I)
	{
		ARCCharacter* C = GM->PawnOf(I);
		if (C && C->bAlive && C->Team == 0) { SetViewTarget(C); return; }
	}
}

void ARCPlayerController::PlayerTick(float Dt)
{
	Super::PlayerTick(Dt);
	ARCGameMode* GM = ARCGameMode::Get(this);
	if (!GM || !GM->Settings) return;

	if (int32(GM->Phase) != LastPhase)
	{
		// La tienda se abre al empezar la compra y se cierra al acabar.
		if (GM->Phase == ERCPhase::Buy) { ReleaseAll(); bShopOpen = true; }
		else bShopOpen = false;
		LastPhase = int32(GM->Phase);
	}

	int32 VX = 0, VY = 0;
	GetViewportSize(VX, VY);
	if (VX <= 0 || VY <= 0) return;
	UpdateAssist();
	PollTouch(FVector2D(VX, VY));
	PollDesktop();
	SyncCursor();
	Spectate();

	UseProgress = -1.f;
	ARCCharacter* C = Me();
	if (!C || bPauseOpen) return;

	FVector2D Move = KeyMove;
	bool bSprint = bKeySprint;
	if (bStickActive)
	{
		const FVector2D D = (StickNow - StickOrigin) / (VY * .11f);
		const float Len = D.Size();
		const FVector2D N = Len > 1.f ? D / Len : D;
		Move = FVector2D(-N.Y, N.X);
		bSprint = Len > 1.15f && Move.X > .7f; // empujar el stick hasta el fondo esprinta
	}
	const bool bLocked = MenuOpen();
	C->MoveInput = bLocked ? FVector2D::ZeroVector : Move;
	C->bWantsSprint = bSprint;
	C->bWantsAds = bAdsOn && !bLocked;
	const bool bAuto = GM->Settings->bAutoFire && bOnEnemy;
	C->bWantsFire = !bLocked && (bMouseFire || bAuto || IsHeld(ERCTouch::Fire) || IsHeld(ERCTouch::FireLeft));

	const bool bUse = !bLocked && (bKeyUse || IsHeld(ERCTouch::Use));
	if (bUse) UseProgress = GM->HoldObjective(C, Dt);
	if (GM->Phase == ERCPhase::Live) C->bFrozen = UseProgress >= 0.f;
}
