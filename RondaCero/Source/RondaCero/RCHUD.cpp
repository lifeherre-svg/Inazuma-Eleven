#include "RCHUD.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "Fonts/SlateFontInfo.h"
#include "RCArena.h"
#include "RCCharacter.h"
#include "RCGameMode.h"
#include "RCPlayerController.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const FLinearColor Ink(.012f, .035f, .042f, .82f), InkSoft(.012f, .035f, .042f, .45f), Bone(.93f, .87f, .75f), Dim(.55f, .55f, .50f);
	const FLinearColor Coral(1.f, .20f, .10f), Teal(.05f, .55f, .52f), Amber(1.f, .55f, .08f);
	FLinearColor Fade(FLinearColor C, float A) { C.A = A; return C; }
}

ARCHUD::ARCHUD()
{
	static ConstructorHelpers::FObjectFinder<UFont> FontAsset(TEXT("/Engine/EngineFonts/Roboto.Roboto"));
	Font = FontAsset.Object;
}

FName ARCHUD::HitTest(const FVector2D& Pixel) const
{
	for (int32 I = Zones.Num() - 1; I >= 0; --I) if (Zones[I].Box.IsInside(Pixel)) return Zones[I].Id;
	return NAME_None;
}

void ARCHUD::Fill(float X, float Y, float W, float H, const FLinearColor& C) { DrawRect(C, X * U, Y * U, W * U, H * U); }

void ARCHUD::Line(float X0, float Y0, float X1, float Y1, const FLinearColor& C, float T) { DrawLine(X0 * U, Y0 * U, X1 * U, Y1 * U, C, T * U); }

void ARCHUD::Say(const FString& S, float X, float Y, float Size, const FLinearColor& C, bool bCenter, bool bBold)
{
	const FSlateFontInfo Info(Font.Get(), FMath::Max(1, FMath::RoundToInt(Size * U * .75f)), bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular")));
	FCanvasTextItem Item(FVector2D(X * U, Y * U), FText::FromString(S), Info, C);
	Item.bCentreX = bCenter;
	Item.EnableShadow(FLinearColor(0, 0, 0, .55f * C.A));
	Canvas->DrawItem(Item);
}

void ARCHUD::Disc(float X, float Y, float R, const FLinearColor& Inside, const FLinearColor& Edge)
{
	constexpr int32 Strips = 14, Sides = 28;
	const float H = 2.f * R / Strips;
	for (int32 I = 0; I < Strips; ++I)
	{
		const float Mid = -R + (I + .5f) * H, Half = FMath::Sqrt(FMath::Max(0.f, R * R - Mid * Mid));
		Fill(X - Half, Y - R + I * H, Half * 2.f, H, Inside);
	}
	for (int32 I = 0; I < Sides; ++I)
	{
		const float A = 2.f * UE_PI * I / Sides, B = 2.f * UE_PI * (I + 1) / Sides;
		Line(X + R * FMath::Cos(A), Y + R * FMath::Sin(A), X + R * FMath::Cos(B), Y + R * FMath::Sin(B), Edge, 2.5f);
	}
}

void ARCHUD::Option(const FName& Id, const FString& S, float X, float Y, float W, float H, bool bOn, float Size)
{
	Fill(X, Y, W, H, bOn ? Bone : Ink);
	Say(S, X + W * .5f, Y + H * .5f - Size * .62f, Size, bOn ? FLinearColor(.01f, .03f, .035f) : Bone, true);
	Zones.Add({Id, FBox2D(FVector2D(X * U, Y * U), FVector2D((X + W) * U, (Y + H) * U))});
}

void ARCHUD::DrawHUD()
{
	Super::DrawHUD();
	GM = ARCGameMode::Get(this);
	PC = Cast<ARCPlayerController>(PlayerOwner);
	Zones.Reset();
	if (!GM || !PC || !Canvas || !Font || !GM->Settings) return;
	U = Canvas->SizeY / VH;
	VW = Canvas->SizeX / U;
	Now = GetWorld()->GetTimeSeconds();

	if (GM->Phase == ERCPhase::Menu) { DrawMenu(); return; }
	if (GM->Phase == ERCPhase::MatchOver) { DrawResults(); return; }

	if (ARCCharacter* C = PC->Me()) DrawCombat(C);
	else
	{
		const bool bRespawn = GM->Mode == ERCMode::Skirmish && GM->Slots.Num() > 0;
		Say(bRespawn ? FString::Printf(TEXT("Reapareces en %d"), FMath::Max(1, FMath::CeilToInt(GM->Slots[0].RespawnAt - Now))) : FString(TEXT("Observando a tu equipo")), VW * .5f, VH - 120, 24, Bone, true);
	}
	DrawTop();
	DrawFeed();
	if (!GM->Banner.IsEmpty() && !PC->bShopOpen)
	{
		Fill(0, 148, VW, 92, InkSoft);
		Say(GM->Banner, VW * .5f, 154, 46, Bone, true);
		Say(GM->BannerSub, VW * .5f, 208, 20, Amber, true, false);
	}
	if (PC->bPauseOpen) DrawPause();
	else if (PC->bShopOpen) DrawShop();
	else if (PC->bTouchMode) DrawTouch();
}

// ---------------------------------------------------------------- combate

void ARCHUD::DrawCombat(ARCCharacter* C)
{
	const float CX = VW * .5f, CY = VH * .5f;

	if (GM->InSmoke(C->EyeLocation())) Fill(0, 0, VW, VH, FLinearColor(.34f, .33f, .42f, .93f));

	// Enemigos revelados
	for (int32 I = 0; I < GM->Slots.Num(); ++I)
	{
		const ARCCharacter* E = GM->PawnOf(I);
		if (!E || !E->bAlive || E->Team == C->Team || E->RevealedUntil < Now) continue;
		const FVector P = Project(E->GetActorLocation() + FVector(0, 0, 30));
		if (P.Z <= 0.f) continue;
		const float X = P.X / U, Y = P.Y / U;
		Line(X, Y - 14, X + 10, Y, Coral); Line(X + 10, Y, X, Y + 14, Coral);
		Line(X, Y + 14, X - 10, Y, Coral); Line(X - 10, Y, X, Y - 14, Coral);
	}

	if (C->IsScoped())
	{
		const float R = VH * .46f;
		Fill(0, 0, CX - R, VH, FLinearColor::Black); Fill(CX + R, 0, VW - CX - R, VH, FLinearColor::Black);
		Fill(CX - R, 0, R * 2, CY - R, FLinearColor::Black); Fill(CX - R, CY + R, R * 2, VH - CY - R, FLinearColor::Black);
		Line(CX - R, CY, CX + R, CY, FLinearColor::Black, 1.5f); Line(CX, CY - R, CX, CY + R, FLinearColor::Black, 1.5f);
	}
	else
	{
		// La cruceta muestra la dispersión real del arma, convertida de grados a pantalla.
		const float HalfFov = FMath::DegreesToRadians(C->CurrentFov() * .5f);
		const float Gap = 3.f + FMath::Tan(FMath::DegreesToRadians(C->GetSpread())) / FMath::Tan(HalfFov) * VW * .5f;
		const FLinearColor X = Bone;
		Fill(CX - Gap - 9, CY - 1.25f, 9, 2.5f, X); Fill(CX + Gap, CY - 1.25f, 9, 2.5f, X);
		Fill(CX - 1.25f, CY - Gap - 9, 2.5f, 9, X); Fill(CX - 1.25f, CY + Gap, 2.5f, 9, X);
	}

	const float HitAge = Now - C->LastHitTime;
	if (HitAge < .22f)
	{
		const FLinearColor X = C->bLastHitKill ? Coral : C->bLastHitHead ? Amber : FLinearColor::White;
		const float A = 9 + HitAge * 24, B = A + (C->bLastHitKill ? 14 : 9);
		for (float SX : {-1.f, 1.f}) for (float SY : {-1.f, 1.f}) Line(CX + SX * A, CY + SY * A, CX + SX * B, CY + SY * B, X, 3);
	}

	const float HurtAge = Now - C->LastDamageTime;
	if (HurtAge < 1.2f)
	{
		const float A = 1.f - HurtAge / 1.2f;
		Fill(0, 0, VW, 14, Fade(Coral, A * .5f)); Fill(0, VH - 14, VW, 14, Fade(Coral, A * .5f));
		Fill(0, 0, 14, VH, Fade(Coral, A * .5f)); Fill(VW - 14, 0, 14, VH, Fade(Coral, A * .5f));
		const FVector To = C->LastDamageFrom - C->GetActorLocation();
		const float Ang = FMath::DegreesToRadians(float(To.Rotation().Yaw - C->GetControlRotation().Yaw));
		for (int32 I = -3; I < 3; ++I)
		{
			const float P = Ang + I * .07f, Q = P + .07f;
			Line(CX + FMath::Sin(P) * 130, CY - FMath::Cos(P) * 130, CX + FMath::Sin(Q) * 130, CY - FMath::Cos(Q) * 130, Fade(Coral, A), 6);
		}
	}

	if (C->IsBlind()) Fill(0, 0, VW, VH, FLinearColor(1, 1, .96f, FMath::Clamp((C->BlindUntil - Now) * 1.4f, 0.f, 1.f)));

	// Vida, escudo y munición
	const float HX = VW * .5f - 230;
	Fill(HX, VH - 62, 180, 46, Ink);
	Say(FString::FromInt(FMath::CeilToInt(C->Health)), HX + 12, VH - 60, 32, C->Health < 35 ? Coral : Bone);
	Fill(HX + 78, VH - 44, 92, 8, InkSoft);
	Fill(HX + 78, VH - 44, 92 * C->Health / 100.f, 8, C->Health < 35 ? Coral : Bone);
	Fill(HX + 78, VH - 32, 92 * C->Shield / 50.f, 6, Teal);
	const float AX = VW * .5f + 20;
	Fill(AX, VH - 62, 210, 46, Ink);
	Say(C->IsReloading() ? FString(TEXT("Recargando")) : FString::Printf(TEXT("%d / %d"), C->Ammo(), C->Reserve()), AX + 12, VH - 58, C->IsReloading() ? 20 : 28, C->Ammo() == 0 ? Coral : Bone);
	Say(RCData::Weapon(C->CurrentWeapon()).Name, AX + 122, VH - 50, 16, Dim);
	if (!PC->bTouchMode)
	{
		const FRCAgentSpec& A = RCData::Agent(C->Agent);
		Say(FString::Printf(TEXT("C  %s x%d     E  %s x%d"), RCData::AbilityName(A.Abilities[0]), C->Charges[0], RCData::AbilityName(A.Abilities[1]), C->Charges[1]), VW * .5f, VH - 92, 17, Bone, true, false);
		if (GM->CanPlant(C) || GM->CanDefuse(C)) Say(GM->CanPlant(C) ? TEXT("Mantén F para plantar") : TEXT("Mantén F para desactivar"), VW * .5f, CY + 90, 22, Amber, true);
	}
	if (PC->UseProgress >= 0.f)
	{
		Fill(CX - 130, CY + 130, 260, 12, Ink);
		Fill(CX - 130, CY + 130, 260 * PC->UseProgress, 12, Amber);
	}
	if (GM->Spike == ERCSpike::Carried && GM->Carrier == 0) Say(TEXT("Llevas la carga"), VW * .5f, VH - 118, 18, Amber, true);
	DrawMinimap(C);
}

void ARCHUD::DrawTop()
{
	const float CX = VW * .5f;
	Fill(CX - 150, 10, 300, 52, Ink);
	Fill(CX - 150, 10, 5, 52, Teal);
	Fill(CX + 145, 10, 5, 52, Coral);
	Say(FString::FromInt(GM->Score[0]), CX - 110, 14, 34, Teal * 1.5f, true);
	Say(FString::FromInt(GM->Score[1]), CX + 110, 14, 34, Coral, true);
	if (GM->Spike == ERCSpike::Planted) Say(FString::Printf(TEXT("%.1f"), FMath::Max(0.f, GM->SpikeTimer)), CX, 16, 32, Amber, true);
	else
	{
		const int32 T = FMath::CeilToInt(GM->TimeLeft());
		Say(FString::Printf(TEXT("%d:%02d"), T / 60, T % 60), CX, 16, 32, T <= 10 ? Coral : Bone, true);
	}
	if (GM->Mode != ERCMode::Tactical) return;
	for (int32 I = 0; I < GM->Slots.Num(); ++I)
	{
		const ARCCharacter* C = GM->PawnOf(I);
		const bool bAlly = GM->Slots[I].Team == 0;
		const int32 K = I % RCData::TeamSize;
		const FLinearColor Color = C && C->bAlive ? RCData::Agent(GM->Slots[I].Agent).Color : InkSoft;
		Fill(bAlly ? CX - 182 - K * 28 : CX + 160 + K * 28, 22, 22, 22, Color);
	}
	Say(FString::Printf(TEXT("%d cr."), GM->Slots[0].Credits), CX, 66, 17, Bone, true, false);
}

void ARCHUD::DrawFeed()
{
	float Y = 84;
	for (const FRCFeed& F : GM->Feed)
	{
		if (Now - F.Time > 6.f) continue;
		const float X = VW - 330;
		Fill(X, Y, 300, 26, Ink);
		Fill(X, Y, 4, 26, F.KillerTeam == 0 ? Teal : Coral);
		Say(F.Killer.IsEmpty() ? FString(TEXT("Explosión")) : F.Killer, X + 14, Y + 3, 16, F.KillerTeam == 0 ? Teal * 1.6f : Coral);
		Say(F.bHead ? TEXT("cabeza") : TEXT("baja"), X + 150, Y + 4, 14, F.bHead ? Amber : Dim, true, false);
		Say(F.Victim, X + 200, Y + 3, 16, Bone);
		Y += 30;
	}
}

void ARCHUD::DrawMinimap(ARCCharacter* Me)
{
	const float S = 4.6f, X0 = 22, Y0 = 16, K = S / RCGrid::Cell;
	Fill(X0 - 4, Y0 - 4, RCGrid::W * S + 8, RCGrid::H * S + 8, Ink);
	for (const RCGrid::FRect& R : RCGrid::Rooms()) Fill(X0 + R.X * S, Y0 + R.Y * S, R.W * S, R.H * S, FLinearColor(.16f, .18f, .17f));
	for (int32 I = 0; I < 2; ++I)
	{
		const RCGrid::FRect R = RCGrid::Site(I);
		Fill(X0 + R.X * S, Y0 + R.Y * S, R.W * S, R.H * S, FLinearColor(.40f, .28f, .12f));
		Say(I == 0 ? TEXT("A") : TEXT("B"), X0 + (R.X + R.W * .5f) * S, Y0 + R.Y * S, 18, Bone, true);
	}
	auto Dot = [&](const FVector& P, const FLinearColor& C, float D) { Fill(X0 + P.X * K - D, Y0 + P.Y * K - D, D * 2, D * 2, C); };
	if (GM->Spike == ERCSpike::Planted || (GM->Spike == ERCSpike::Dropped && GM->AttackTeam() == 0)) Dot(GM->SpikeLocation, Amber, 4);
	for (int32 I = 0; I < GM->Slots.Num(); ++I)
	{
		const ARCCharacter* C = GM->PawnOf(I);
		if (!C || !C->bAlive || C == Me) continue;
		// Los rivales aparecen al disparar o si un pulso los ha revelado.
		if (C->Team == Me->Team) Dot(C->GetActorLocation(), I == GM->Carrier ? Amber : Teal * 1.6f, 3);
		else if (C->RevealedUntil > Now || Now - C->LastShotTime < 1.f) Dot(C->GetActorLocation(), Coral, 3.5f);
	}
	const FVector P = Me->GetActorLocation(), F = FRotator(0, Me->GetControlRotation().Yaw, 0).Vector();
	Dot(P, FLinearColor::White, 3.5f);
	Line(X0 + P.X * K, Y0 + P.Y * K, X0 + P.X * K + F.X * 14, Y0 + P.Y * K + F.Y * 14, FLinearColor::White, 2);
}

void ARCHUD::DrawTouch()
{
	TArray<FRCButton> Buttons;
	PC->GetButtons(FVector2D(Canvas->SizeX, Canvas->SizeY), Buttons);
	const ARCCharacter* C = PC->Me();
	for (const FRCButton& B : Buttons)
	{
		const float X = B.Center.X / U, Y = B.Center.Y / U, R = B.Radius / U;
		const bool bAbility = B.Id == ERCTouch::Ability1 || B.Id == ERCTouch::Ability2;
		const int32 Charges = bAbility && C ? C->Charges[B.Id == ERCTouch::Ability2] : 1;
		const bool bOn = PC->IsHeld(B.Id) || (B.Id == ERCTouch::Ads && PC->bAdsOn);
		const FLinearColor Edge = B.Id == ERCTouch::Use ? Amber : bAbility && C ? RCData::Agent(C->Agent).Color : Bone;
		Disc(X, Y, R, bOn ? Fade(Edge, .45f) : InkSoft, Fade(Edge, Charges > 0 ? .85f : .25f));
		Say(B.Label, X, Y - 9, R > 38 ? 15 : 13, Fade(Bone, Charges > 0 ? 1.f : .4f), true);
		if (bAbility) Say(FString::FromInt(Charges), X, Y + 10, 14, Amber, true);
	}
	const FVector2D O = PC->bStickActive ? PC->StickOrigin / U : FVector2D(170, VH - 170);
	Disc(O.X, O.Y, 79, Fade(Ink, .22f), Fade(Bone, .35f));
	FVector2D D = PC->bStickActive ? (PC->StickNow - PC->StickOrigin) / U : FVector2D::ZeroVector;
	if (D.Size() > 79.f) D = D.GetSafeNormal() * 79.f;
	Disc(O.X + D.X, O.Y + D.Y, 32, Fade(Bone, .4f), Fade(Bone, .8f));
}

// ---------------------------------------------------------------- menús

void ARCHUD::DrawSettings(float X, float Y)
{
	Say(TEXT("Sensibilidad"), X, Y + 12, 18, Bone, false, false);
	Option(TEXT("sensdown"), TEXT("-"), X + 130, Y, 48, 48, false, 26);
	Say(FString::Printf(TEXT("%.1f"), GM->Settings->Sensitivity), X + 208, Y + 10, 22, Bone, true);
	Option(TEXT("sensup"), TEXT("+"), X + 238, Y, 48, 48, false, 26);
	Option(TEXT("autofire"), GM->Settings->bAutoFire ? TEXT("Disparo automático: sí") : TEXT("Disparo automático: no"), X + 306, Y, 236, 48, GM->Settings->bAutoFire, 17);
}

void ARCHUD::DrawMenu()
{
	const float X = 56;
	Fill(0, 0, 640, VH, Ink);
	Say(TEXT("RONDA CERO"), X, 30, 64, Bone);
	Say(TEXT("Shooter táctico 4 contra 4 con bots"), X, 106, 19, Amber, false, false);

	const URCSave* S = GM->Settings;
	Option(TEXT("mode-0"), TEXT("Táctico"), X, 150, 264, 54, S->Mode == 0, 24);
	Option(TEXT("mode-1"), TEXT("Refriega"), X + 276, 150, 264, 54, S->Mode == 1, 24);
	Say(S->Mode == 0 ? TEXT("Rondas, compra de armas y plantar la carga. Gana quien llegue a 5.") : TEXT("Reapariciones y vida que se regenera. Gana quien llegue a 40 bajas."), X, 212, 16, Dim, false, false);

	for (int32 I = 0; I < int32(ERCAgent::Count); ++I)
	{
		const FRCAgentSpec& A = RCData::Agent(ERCAgent(I));
		const float AX = X + (I % 2) * 276, AY = 250 + (I / 2) * 116;
		const bool bOn = S->Agent == I;
		const FLinearColor Text = bOn ? FLinearColor(.01f, .03f, .035f) : Bone;
		Option(FName(*FString::Printf(TEXT("agent-%d"), I)), FString(), AX, AY, 264, 104, bOn);
		Fill(AX, AY, 12, 104, A.Color);
		Say(A.Name, AX + 28, AY + 10, 28, Text);
		Say(A.Role, AX + 28, AY + 46, 16, bOn ? Text : Dim, false, false);
		Say(FString::Printf(TEXT("%s y %s"), RCData::AbilityName(A.Abilities[0]), RCData::AbilityName(A.Abilities[1])), AX + 28, AY + 70, 17, Text);
	}

	static const TCHAR* Levels[] = {TEXT("Fácil"), TEXT("Normal"), TEXT("Difícil")};
	for (int32 I = 0; I < 3; ++I) Option(FName(*FString::Printf(TEXT("diff-%d"), I)), Levels[I], X + I * 184, 492, 172, 48, S->Difficulty == I);
	DrawSettings(X, 556);

	Fill(X, 624, 540, 66, Coral);
	Say(TEXT("JUGAR"), X + 270, 634, 38, FLinearColor(.02f, .02f, .02f), true);
	Zones.Add({TEXT("play"), FBox2D(FVector2D(X * U, 624 * U), FVector2D((X + 540) * U, 690 * U))});
}

void ARCHUD::DrawShop()
{
	const bool bTactical = GM->Mode == ERCMode::Tactical;
	const FRCSlot& Me = GM->Slots[0];
	const float W = 760, X = (VW - W) * .5f, Y = 130;
	Fill(X, Y, W, 440, Ink);
	Say(TEXT("Arsenal"), X + 28, Y + 18, 34, Bone);
	Say(bTactical ? FString::Printf(TEXT("%d créditos"), Me.Credits) : FString(TEXT("Gratis; se aplica al reaparecer")), X + 210, Y + 28, 20, Amber);
	Option(TEXT("close"), TEXT("Cerrar"), X + W - 148, Y + 18, 120, 48, false);

	for (int32 I = 0; I < int32(ERCWeapon::Count); ++I)
	{
		const FRCWeaponSpec& S = RCData::Weapon(ERCWeapon(I));
		const float CX = X + 28 + (I % 3) * 238, CY = Y + 86 + (I / 3) * 168;
		const bool bOwned = Me.Weapon == ERCWeapon(I), bCan = !bTactical || S.Price <= Me.Credits || bOwned;
		const FLinearColor Text = bOwned ? FLinearColor(.01f, .03f, .035f) : bCan ? Bone : Dim * .7f;
		Option(FName(*FString::Printf(TEXT("buy-%d"), I)), FString(), CX, CY, 226, 156, bOwned);
		Say(S.Name, CX + 14, CY + 10, 24, Text);
		// Silueta proporcional al modelo del arma
		Fill(CX + 16, CY + 62, 52, 14, Text); Fill(CX + 68, CY + 65, S.BarrelLength * 1.7f, 6, Text); Fill(CX + 26, CY + 76, 10, 18, Text);
		Say(FString::Printf(TEXT("Daño %d   Cargador %d"), FMath::RoundToInt(S.Damage * S.Pellets), S.Mag), CX + 14, CY + 102, 15, Text, false, false);
		if (bTactical) Say(bOwned ? FString(TEXT("Equipada")) : S.Price == 0 ? FString(TEXT("Gratis")) : FString::Printf(TEXT("%d"), S.Price), CX + 14, CY + 124, 18, bOwned ? Text : bCan ? Amber : Dim * .7f);
	}
	if (bTactical) Option(TEXT("shield"), Me.bShield ? FString(TEXT("Escudo listo")) : FString::Printf(TEXT("Escudo: %d"), RCData::ShieldPrice), X + 28 + 2 * 238, Y + 86 + 168, 226, 156, Me.bShield, 22);
}

void ARCHUD::DrawPause()
{
	Fill(0, 0, VW, VH, FLinearColor(0, 0, 0, .5f));
	const float X = VW * .5f - 300;
	Fill(X, 190, 600, 330, Ink);
	Say(TEXT("Pausa"), X + 28, 208, 38, Bone);
	DrawSettings(X + 28, 290);
	Option(TEXT("resume"), TEXT("Seguir jugando"), X + 28, 420, 262, 64, true, 22);
	Option(TEXT("menu"), TEXT("Salir al menú"), X + 310, 420, 262, 64, false, 22);
}

void ARCHUD::DrawResults()
{
	Fill(0, 0, VW, VH, Ink);
	Say(GM->Banner, VW * .5f, 40, 64, GM->Score[0] >= GM->Score[1] ? Amber : Coral, true);
	Say(GM->BannerSub, VW * .5f, 116, 34, Bone, true);
	for (int32 I = 0; I < GM->Slots.Num(); ++I)
	{
		const FRCSlot& S = GM->Slots[I];
		const float X = S.Team == 0 ? VW * .5f - 470 : VW * .5f + 20, Y = 200 + (I % RCData::TeamSize) * 72;
		Fill(X, Y, 450, 62, I == 0 ? Fade(Teal, .5f) : InkSoft);
		Fill(X, Y, 8, 62, RCData::Agent(S.Agent).Color);
		Say(S.Name, X + 26, Y + 16, 24, Bone);
		Say(RCData::Agent(S.Agent).Name, X + 160, Y + 20, 18, Dim, false, false);
		Say(FString::Printf(TEXT("%d bajas   %d muertes"), S.Kills, S.Deaths), X + 262, Y + 20, 18, Bone, false, false);
	}
	Option(TEXT("play"), TEXT("Jugar otra vez"), VW * .5f - 290, 560, 280, 72, true, 24);
	Option(TEXT("menu"), TEXT("Menú"), VW * .5f + 10, 560, 280, 72, false, 24);
}
