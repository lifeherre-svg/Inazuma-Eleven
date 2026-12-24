#include "RCBotController.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "RCArena.h"
#include "RCCharacter.h"
#include "RCGameMode.h"

ARCBotController::ARCBotController()
{
	PrimaryActorTick.bCanEverTick = true;
	bWantsPlayerState = false;
}

void ARCBotController::Init(int32 InSlot, int32 Difficulty)
{
	static const float R[] = {.80f, .48f, .26f}, E[] = {6.5f, 3.6f, 2.0f}, T[] = {210.f, 340.f, 520.f}, H[] = {.05f, .2f, .4f};
	Slot = InSlot;
	const int32 D = FMath::Clamp(Difficulty, 0, 2);
	Reaction = R[D];
	AimError = E[D];
	TurnSpeed = T[D];
	HeadChance = H[D];
}

void ARCBotController::OnRoundStart()
{
	Target.Reset();
	Path.Reset();
	bHasPost = false;
	SeenFor = 0.f;
	NextGoal = 0.f;
	LostAt = -100.f;
}

void ARCBotController::UpdateControlRotation(float Dt, bool bUpdatePawn)
{
	if (APawn* P = GetPawn(); P && bUpdatePawn) P->FaceRotation(GetControlRotation(), Dt);
}

void ARCBotController::TurnTo(const FRotator& Wanted, float Speed, float Dt)
{
	SetControlRotation(FMath::RInterpConstantTo(GetControlRotation(), Wanted, Dt, Speed));
}

void ARCBotController::SteerTo(ARCCharacter* C, const FVector& WorldDir, float Scale) const
{
	const FVector Local = FRotator(0, GetControlRotation().Yaw, 0).UnrotateVector(WorldDir.GetSafeNormal2D()) * Scale;
	C->MoveInput = FVector2D(Local.X, Local.Y);
}

void ARCBotController::Tick(float Dt)
{
	Super::Tick(Dt);
	ARCGameMode* GM = ARCGameMode::Get(this);
	ARCCharacter* C = Cast<ARCCharacter>(GetPawn());
	if (!GM || !C || !C->bAlive) { Target.Reset(); return; }
	C->MoveInput = FVector2D::ZeroVector;
	C->bWantsFire = C->bWantsAds = C->bWantsSprint = false;
	if (GM->Phase != ERCPhase::Live) return;

	const float Now = GetWorld()->GetTimeSeconds();
	if (Now >= NextLook)
	{
		NextLook = Now + FMath::FRandRange(.10f, .18f);
		Look(C, GM);
	}

	if (ARCCharacter* Enemy = Target.Get()) { Fight(C, Enemy, Dt); return; }

	if (C->Health < 55.f)
	{
		for (int32 I = 0; I < 2; ++I) if (RCData::Agent(C->Agent).Abilities[I] == ERCAbility::Heal) C->UseAbility(I);
	}
	if (C->Ammo() < RCData::Weapon(C->CurrentWeapon()).Mag / 2) C->Reload();
	if (C->Ammo() == 0 && C->Reserve() == 0) C->SwitchWeapon();
	Travel(C, GM, Dt);
}

void ARCBotController::Look(ARCCharacter* C, ARCGameMode* GM)
{
	const float Now = GetWorld()->GetTimeSeconds();
	ARCCharacter* Best = nullptr;
	float BestDist = 1e9f;
	if (!C->IsBlind())
	{
		const FVector Forward = GetControlRotation().Vector();
		for (int32 I = 0; I < GM->Slots.Num(); ++I)
		{
			ARCCharacter* E = GM->PawnOf(I);
			if (!E || !E->bAlive || E->Team == C->Team) continue;
			const FVector To = E->GetActorLocation() - C->GetActorLocation();
			const float Dist = To.Size();
			const bool bInView = FVector::DotProduct(Forward, To.GetSafeNormal()) > .35f;
			const bool bHeard = Dist < 350.f || (Dist < 2200.f && Now - E->LastShotTime < .4f) || E->RevealedUntil > Now;
			const float Weighted = E == Target.Get() ? Dist * .7f : Dist; // evita cambiar de objetivo sin motivo
			if ((bInView || bHeard) && Weighted < BestDist && (GM->Sees(C, E->HeadLocation()) || GM->Sees(C, E->GetActorLocation())))
			{
				Best = E;
				BestDist = Weighted;
			}
		}
	}

	if (Best != Target.Get())
	{
		if (Target.IsValid() && Target->bAlive) LostAt = Now;
		SeenFor = 0.f;
		bAimHead = FMath::FRand() < HeadChance;
		if (Best && FMath::FRand() < .3f)
		{
			for (int32 I = 0; I < 2; ++I) if (RCData::Agent(C->Agent).Abilities[I] == ERCAbility::Flash && C->UseAbility(I)) break;
		}
		Target = Best;
	}
	if (Best)
	{
		LastSeen = Best->GetActorLocation();
		GM->AlertAt[C->Team] = LastSeen;
		GM->AlertTime[C->Team] = Now;
	}
	else if (Now - C->LastDamageTime < .3f)
	{
		LastSeen = C->LastDamageFrom; // le disparan sin verlo: gira hacia el origen
		LostAt = Now;
	}
}

void ARCBotController::Fight(ARCCharacter* C, ARCCharacter* Enemy, float Dt)
{
	const float Now = GetWorld()->GetTimeSeconds();
	SeenFor += Dt;
	Path.Reset();
	NextGoal = 0.f;

	// El error de puntería se renueva a tirones y se reduce cuanto más tiempo ve al objetivo.
	if (Now >= NextNoise)
	{
		NextNoise = Now + FMath::FRandRange(.18f, .4f);
		Noise = FVector(0, FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-.6f, .6f));
	}
	const float Error = AimError * FMath::Lerp(1.f, .3f, FMath::Clamp(SeenFor / 1.6f, 0.f, 1.f));
	const FVector At = bAimHead ? Enemy->HeadLocation() : Enemy->GetActorLocation() + FVector(0, 0, 25);
	const FVector To = At - C->EyeLocation();
	FRotator Wanted = To.Rotation();
	Wanted.Yaw += Noise.Y * Error;
	Wanted.Pitch += Noise.Z * Error;
	TurnTo(Wanted, TurnSpeed, Dt);

	const float Dist = To.Size();
	const ERCWeapon W = C->CurrentWeapon();
	const float Off = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(float(FVector::DotProduct(GetControlRotation().Vector(), Wanted.Vector())), -1.f, 1.f)));
	C->bWantsAds = Dist > 900.f && W != ERCWeapon::Shotgun;
	const bool bScopeReady = W != ERCWeapon::Sniper || C->IsScoped();
	// En automático dispara a ráfagas; en semiautomático debe soltar el gatillo entre tiros.
	const bool bBurst = RCData::Weapon(W).bAuto ? FMath::Fmod(Now + Slot * .37f, .85f) < (Dist > 1800.f ? .35f : .65f) : FMath::Fmod(Now + Slot * .1f, .3f) < .15f;
	C->bWantsFire = SeenFor > Reaction && Off < 3.f && bBurst && bScopeReady;
	if (C->Ammo() == 0)
	{
		if (Dist < 1200.f && C->CurrentWeapon() != ERCWeapon::Pistol) C->SwitchWeapon();
		else C->Reload();
	}

	if (Now >= NextStrafe)
	{
		NextStrafe = Now + FMath::FRandRange(.35f, .9f);
		StrafeSign = FMath::RandBool() ? 1.f : -1.f;
	}
	const FVector Side = FVector::CrossProduct(FVector::UpVector, To.GetSafeNormal2D()) * StrafeSign;
	const FVector Push = W == ERCWeapon::Shotgun && Dist > 500.f ? To.GetSafeNormal2D() : FVector::ZeroVector;
	SteerTo(C, Side + Push, C->bWantsFire && Dist > 1500.f ? 0.f : .8f);
}

FVector ARCBotController::ChooseGoal(ARCCharacter* C, ARCGameMode* GM)
{
	const float Now = GetWorld()->GetTimeSeconds();
	const ARCArena* A = GM->Arena;
	const FVector Me = C->GetActorLocation();

	if (GM->Mode == ERCMode::Skirmish)
	{
		if (Now - GM->AlertTime[C->Team] < 6.f && FMath::FRand() < .6f) return A->RandomPointNear(GM->AlertAt[C->Team], 500.f);
		return A->RandomPointNear(FVector(4000, 3000, 0), 3400.f);
	}

	const bool bAttack = C->Team == GM->AttackTeam();
	if (GM->Spike == ERCSpike::Planted)
	{
		return A->RandomPointNear(GM->SpikeLocation, bAttack ? 900.f : 90.f);
	}
	if (bAttack)
	{
		if (GM->Spike == ERCSpike::Dropped) return GM->SpikeLocation;
		// Si la carga la lleva el jugador, el equipo le acompaña a la zona a la que se acerque.
		if (const ARCCharacter* Lead = GM->PawnOf(GM->Carrier); Lead && GM->Carrier == 0)
		{
			for (int32 S = 0; S < 2; ++S) if (FVector::Dist2D(Lead->GetActorLocation(), A->SiteCenter(S)) < 2600.f) GM->PlannedSite = S;
		}
		return A->RandomPointNear(A->SiteCenter(GM->PlannedSite), GM->Carrier == Slot ? 250.f : 600.f);
	}

	// Defensa: un puesto por ronda (A, B, comodín y medio); los libres acuden a los avisos.
	const int32 Duty = Slot % RCData::TeamSize;
	if (Duty >= 2 && Now - GM->AlertTime[C->Team] < 5.f) return A->RandomPointNear(GM->AlertAt[C->Team], 600.f);
	if (!bHasPost)
	{
		bHasPost = true;
		Post = Duty == 0 ? A->SiteCenter(0) : Duty == 1 ? A->SiteCenter(1) : Duty == 2 ? A->SiteCenter(FMath::RandRange(0, 1)) : FVector(4000, 1700, 0);
	}
	return A->RandomPointNear(Post, FVector::Dist2D(Me, Post) < 700.f ? 550.f : 350.f);
}

void ARCBotController::Travel(ARCCharacter* C, ARCGameMode* GM, float Dt)
{
	const float Now = GetWorld()->GetTimeSeconds();
	const FVector Me = C->GetActorLocation();
	const bool bTactical = GM->Mode == ERCMode::Tactical;

	// Objetivos: plantar o desactivar tiene prioridad sobre moverse.
	const bool bMayDefuse = GM->CanDefuse(C);
	if (GM->CanPlant(C) || bMayDefuse)
	{
		// Al plantar, primero se adentra en la zona salvo que ya haya llegado a su punto.
		if ((bMayDefuse || PathIndex >= Path.Num()) && GM->HoldObjective(C, Dt) >= 0.f) return;
	}

	const bool bUrgent = bTactical && GM->Spike == ERCSpike::Planted && C->Team != GM->AttackTeam();
	if (PathIndex >= Path.Num() && Now >= NextGoal)
	{
		// Un enemigo recién perdido se persigue, salvo si hay una carga que atender.
		const bool bChase = Now - LostAt < 3.f && !bUrgent && GM->Carrier != Slot;
		Goal = bChase ? GM->Arena->RandomPointNear(LastSeen, 150.f) : ChooseGoal(C, GM);
		Path = GM->Arena->FindPath(Me, Goal);
		PathIndex = 0;
		StuckFor = 0.f;
		const bool bHold = bTactical && !bUrgent && GM->Carrier != Slot;
		NextGoal = Now + (bHold ? FMath::FRandRange(2.5f, 6.f) : .3f);
	}

	if (PathIndex < Path.Num())
	{
		const FVector To = (Path[PathIndex] - Me) * FVector(1, 1, 0);
		if (To.Size() < 55.f) { ++PathIndex; return; }
		SteerTo(C, To);
		const float SiteDist = FVector::Dist2D(Me, GM->Arena->SiteCenter(GM->PlannedSite));
		C->bWantsSprint = To.Size() > 400.f && (!bTactical || bUrgent || SiteDist > 3200.f);
		TurnTo(FRotator(0, To.Rotation().Yaw, 0), TurnSpeed * .8f, Dt);

		// Apoyo a la entrada en zona: humo o pulso una vez a media distancia.
		if (bTactical && C->Team == GM->AttackTeam() && GM->Spike == ERCSpike::Carried && SiteDist > 1500.f && SiteDist < 2600.f)
		{
			for (int32 I = 0; I < 2; ++I)
			{
				const ERCAbility Ab = RCData::Agent(C->Agent).Abilities[I];
				if ((Ab == ERCAbility::Smoke || Ab == ERCAbility::Recon) && FMath::FRand() < Dt * .7f) C->UseAbility(I);
			}
		}

		StuckFor = C->GetVelocity().Size2D() < 60.f ? StuckFor + Dt : 0.f;
		if (StuckFor > .8f)
		{
			C->Jump();
			Path.Reset();
			PathIndex = 0;
			NextGoal = StuckFor = 0.f;
		}
		return;
	}

	// Quieto en su puesto: barre con la mirada hacia el último aviso o al azar.
	if (Now >= NextIdle)
	{
		NextIdle = Now + FMath::FRandRange(1.f, 2.4f);
		const bool bAlert = Now - GM->AlertTime[C->Team] < 8.f;
		const FVector Threat = bAlert ? GM->AlertAt[C->Team] : GM->Arena->SpawnPoint(C->Team != GM->AttackTeam(), 1);
		IdleYaw = (Threat - Me).Rotation().Yaw + FMath::FRandRange(-50.f, 50.f);
	}
	TurnTo(FRotator(0, IdleYaw, 0), TurnSpeed * .4f, Dt);
}
