#include "RCGameMode.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "RCArena.h"
#include "RCBotController.h"
#include "RCCharacter.h"
#include "RCHUD.h"
#include "RCPlayerController.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

using namespace RCData;

namespace
{
	const TCHAR* SaveSlot = TEXT("RondaCero");
	const FLinearColor SpikeColor(1.f, .55f, .05f);
}

ARCGameMode::ARCGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = nullptr;
	PlayerControllerClass = ARCPlayerController::StaticClass();
	HUDClass = ARCHUD::StaticClass();

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeAsset(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereAsset(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MaterialAsset(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	CubeMesh = CubeAsset.Object;
	SphereMesh = SphereAsset.Object;
	BaseMaterial = MaterialAsset.Object;
}

ARCGameMode* ARCGameMode::Get(const UObject* Context)
{
	return Cast<ARCGameMode>(UGameplayStatics::GetGameMode(Context));
}

UMaterialInterface* ARCGameMode::Tint(const FLinearColor& Color)
{
	const uint32 Key = Color.ToFColor(true).ToPackedARGB();
	if (const TObjectPtr<UMaterialInstanceDynamic>* Found = Tints.Find(Key)) return *Found;
	UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(BaseMaterial, this);
	M->SetVectorParameterValue(TEXT("Color"), Color);
	Tints.Add(Key, M);
	return M;
}

void ARCGameMode::StartPlay()
{
	Settings = Cast<URCSave>(UGameplayStatics::LoadGameFromSlot(SaveSlot, 0));
	if (!Settings) Settings = Cast<URCSave>(UGameplayStatics::CreateSaveGameObject(URCSave::StaticClass()));
	Settings->Agent = FMath::Clamp(Settings->Agent, 0, int32(ERCAgent::Count) - 1);
	Settings->Difficulty = FMath::Clamp(Settings->Difficulty, 0, 2);

	Arena = GetWorld()->SpawnActor<ARCArena>();
	Arena->Build();
	Super::StartPlay();
	ShowMenuCamera();
}

void ARCGameMode::SaveSettings() { UGameplayStatics::SaveGameToSlot(Settings, SaveSlot, 0); }

void ARCGameMode::ShowMenuCamera()
{
	if (!MenuCamera)
	{
		const FVector From(4000, 5900, 900), To(4000, 2600, 100);
		ACameraActor* Cam = GetWorld()->SpawnActor<ACameraActor>(From, (To - From).Rotation());
		Cam->GetCameraComponent()->bConstrainAspectRatio = false;
		MenuCamera = Cam;
	}
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) PC->SetViewTarget(MenuCamera);
}

// ---------------------------------------------------------------- partida

void ARCGameMode::StartMatch_RC()
{
	QuitToMenu();
	Mode = Settings->Mode == 0 ? ERCMode::Tactical : ERCMode::Skirmish;
	Score[0] = Score[1] = LossStreak[0] = LossStreak[1] = 0;
	Round = 0;
	bSwapped = false;
	Feed.Reset();

	static const TCHAR* Names[] = {TEXT("Tú"), TEXT("Lince"), TEXT("Duna"), TEXT("Faro"), TEXT("Cuervo"), TEXT("Sable"), TEXT("Nieve"), TEXT("Toro")};
	for (int32 I = 0; I < TeamSize * 2; ++I)
	{
		FRCSlot S;
		S.Name = Names[I];
		S.Team = I / TeamSize;
		S.Agent = I == 0 ? ERCAgent(Settings->Agent) : ERCAgent((Settings->Agent + I) % int32(ERCAgent::Count));
		if (I > 0) S.Bot = GetWorld()->SpawnActor<ARCBotController>();
		if (S.Bot.IsValid()) S.Bot->Init(I, Settings->Difficulty);
		Slots.Add(S);
	}

	if (Mode == ERCMode::Tactical) { StartRound(); return; }

	Phase = ERCPhase::Live;
	PhaseLeft = SkirmishTime;
	Spike = ERCSpike::None;
	Banner = TEXT("REFRIEGA");
	BannerSub = FString::Printf(TEXT("Primero en llegar a %d bajas"), SkirmishKills);
	for (int32 I = 0; I < Slots.Num(); ++I)
	{
		Slots[I].Weapon = I % 3 == 2 ? ERCWeapon::Smg : ERCWeapon::Rifle;
		SpawnSlot(I, Arena->SpawnPoint(Slots[I].Team == 0, I % TeamSize), Slots[I].Team == 0 ? -90.f : 90.f);
	}
}

void ARCGameMode::QuitToMenu()
{
	ClearPawns();
	for (FRCSlot& S : Slots) if (S.Bot.IsValid()) S.Bot->Destroy();
	Slots.Reset();
	Smokes.Reset();
	if (SpikeProp) { SpikeProp->Destroy(); SpikeProp = nullptr; }
	Spike = ERCSpike::None;
	Phase = ERCPhase::Menu;
	Banner.Empty();
	BannerSub.Empty();
	ShowMenuCamera();
}

void ARCGameMode::ClearPawns()
{
	for (TActorIterator<ARCCharacter> It(GetWorld()); It; ++It)
	{
		if (AController* C = It->GetController()) C->UnPossess();
		It->Destroy();
	}
	for (FRCSlot& S : Slots) S.Pawn.Reset();
}

void ARCGameMode::SpawnSlot(int32 Index, const FVector& Location, float Yaw)
{
	FRCSlot& S = Slots[Index];
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	const FRotator Rot(0, Yaw, 0);
	ARCCharacter* C = GetWorld()->SpawnActor<ARCCharacter>(Location, Rot, Params);
	S.Pawn = C;
	C->Setup(Index, S.Team, S.Agent, S.Weapon, S.bShield ? 50.f : 0.f, S.Team != 0);
	AController* Controller = Index == 0 ? Cast<AController>(GetWorld()->GetFirstPlayerController()) : S.Bot.Get();
	if (Controller)
	{
		Controller->Possess(C);
		Controller->SetControlRotation(Rot);
		if (APlayerController* PC = Cast<APlayerController>(Controller)) PC->SetViewTarget(C);
	}
}

void ARCGameMode::StartRound()
{
	++Round;
	if (Round == HalfRounds + 1)
	{
		bSwapped = true;
		for (FRCSlot& S : Slots) { S.Credits = 800; S.Weapon = ERCWeapon::Pistol; S.bShield = false; }
		LossStreak[0] = LossStreak[1] = 0;
	}
	ClearPawns();
	Smokes.Reset();
	if (SpikeProp) { SpikeProp->Destroy(); SpikeProp = nullptr; }
	SpikeTimer = ObjectiveProgress = 0.f;
	AlertTime[0] = AlertTime[1] = -100.f;
	PlannedSite = FMath::RandRange(0, 1);
	Phase = ERCPhase::Buy;
	PhaseLeft = BuyTime;

	BotShopping();
	for (int32 I = 0; I < Slots.Num(); ++I)
	{
		const bool bAttack = Slots[I].Team == AttackTeam();
		SpawnSlot(I, Arena->SpawnPoint(bAttack, I % TeamSize), bAttack ? -90.f : 90.f);
		if (ARCCharacter* C = PawnOf(I)) C->bFrozen = true;
		if (Slots[I].Bot.IsValid()) Slots[I].Bot->OnRoundStart();
	}
	Carrier = AttackTeam() * TeamSize + FMath::RandRange(0, TeamSize - 1);
	Spike = ERCSpike::Carried;
	Banner = FString::Printf(TEXT("RONDA %d"), Round);
	BannerSub = AttackTeam() == 0 ? TEXT("Atacas: planta la carga en A o B") : TEXT("Defiendes: evita que planten");
}

void ARCGameMode::EndRound(int32 Winner, const TCHAR* Reason)
{
	if (Phase != ERCPhase::Live) return;
	++Score[Winner];
	LossStreak[Winner] = 0;
	const int32 Loser = 1 - Winner;
	const int32 LossPay = 1900 + 500 * FMath::Min(LossStreak[Loser]++, 2);
	for (int32 I = 0; I < Slots.Num(); ++I)
	{
		FRCSlot& S = Slots[I];
		S.Credits = FMath::Min(MaxCredits, S.Credits + (S.Team == Winner ? 3000 : LossPay));
		// Quien muere pierde el equipo; quien sobrevive conserva el arma y el escudo que le quede.
		const ARCCharacter* C = PawnOf(I);
		if (!C || !C->bAlive) { S.Weapon = ERCWeapon::Pistol; S.bShield = false; }
		else if (C->Shield < 25.f) S.bShield = false;
	}
	Phase = ERCPhase::PostRound;
	PhaseLeft = PostTime;
	Banner = Winner == 0 ? TEXT("RONDA GANADA") : TEXT("RONDA PERDIDA");
	BannerSub = Reason;
}

void ARCGameMode::FinishMatch()
{
	Phase = ERCPhase::MatchOver;
	Banner = Score[0] > Score[1] ? TEXT("VICTORIA") : Score[0] < Score[1] ? TEXT("DERROTA") : TEXT("EMPATE");
	BannerSub = FString::Printf(TEXT("%d - %d"), Score[0], Score[1]);
}

void ARCGameMode::Tick(float Dt)
{
	Super::Tick(Dt);
	const float Now = GetWorld()->GetTimeSeconds();
	Smokes.RemoveAll([Now](const FRCSmoke& S) { return S.EndTime <= Now; });
	if (Phase == ERCPhase::Menu || Phase == ERCPhase::MatchOver) return;
	PhaseLeft -= Dt;

	if (Phase == ERCPhase::Buy)
	{
		if (PhaseLeft > 0.f) return;
		Phase = ERCPhase::Live;
		PhaseLeft = RoundTime;
		Banner.Empty();
		BannerSub.Empty();
		for (int32 I = 0; I < Slots.Num(); ++I) if (ARCCharacter* C = PawnOf(I)) C->bFrozen = false;
		return;
	}
	if (Phase == ERCPhase::PostRound)
	{
		if (PhaseLeft > 0.f) return;
		if (Score[0] >= RoundsToWin || Score[1] >= RoundsToWin) FinishMatch();
		else StartRound();
		return;
	}

	if (Mode == ERCMode::Skirmish)
	{
		if (PhaseLeft < SkirmishTime - 3.f) { Banner.Empty(); BannerSub.Empty(); }
		for (int32 I = 0; I < Slots.Num(); ++I)
		{
			const ARCCharacter* C = PawnOf(I);
			if ((!C || !C->bAlive) && Now >= Slots[I].RespawnAt) SpawnSlot(I, SkirmishSpawn(Slots[I].Team), FMath::FRandRange(0.f, 360.f));
		}
		if (PhaseLeft <= 0.f || Score[0] >= SkirmishKills || Score[1] >= SkirmishKills) FinishMatch();
		return;
	}

	UpdateSpike(Dt);
	if (Phase != ERCPhase::Live) return;
	const int32 Atk = AttackTeam(), Def = 1 - Atk;
	if (AliveCount(Def) == 0) EndRound(Atk, TEXT("Defensores eliminados"));
	else if (Spike != ERCSpike::Planted && AliveCount(Atk) == 0) EndRound(Def, TEXT("Atacantes eliminados"));
	else if (Spike != ERCSpike::Planted && PhaseLeft <= 0.f) EndRound(Def, TEXT("Tiempo agotado"));
}

void ARCGameMode::OnKilled(ARCCharacter* Victim, ARCCharacter* Killer, bool bHead)
{
	FRCSlot& V = Slots[Victim->Slot];
	++V.Deaths;
	V.RespawnAt = GetWorld()->GetTimeSeconds() + RespawnTime;
	FRCFeed F;
	F.Victim = V.Name;
	F.bHead = bHead;
	F.Time = GetWorld()->GetTimeSeconds();
	F.KillerTeam = 1 - V.Team;
	if (Killer)
	{
		FRCSlot& K = Slots[Killer->Slot];
		++K.Kills;
		K.Credits = FMath::Min(MaxCredits, K.Credits + 200);
		F.Killer = K.Name;
		F.KillerTeam = K.Team;
		if (Mode == ERCMode::Skirmish) ++Score[K.Team];
	}
	Feed.Add(F);
	if (Feed.Num() > 5) Feed.RemoveAt(0);
	if (Mode == ERCMode::Tactical && Spike == ERCSpike::Carried && Carrier == Victim->Slot) DropSpikeAt(Victim->GetActorLocation());
}

// ---------------------------------------------------------------- compra

bool ARCGameMode::Buy(int32 Index, ERCWeapon W)
{
	if (!Slots.IsValidIndex(Index)) return false;
	FRCSlot& S = Slots[Index];
	if (Mode == ERCMode::Skirmish) { S.Weapon = W; return true; } // gratis, se aplica al reaparecer
	if (Phase != ERCPhase::Buy || S.Weapon == W || S.Credits < Weapon(W).Price) return false;
	S.Credits -= Weapon(W).Price;
	S.Weapon = W;
	if (ARCCharacter* C = PawnOf(Index)) C->GivePrimary(W);
	return true;
}

bool ARCGameMode::BuyShield(int32 Index)
{
	if (Mode != ERCMode::Tactical || Phase != ERCPhase::Buy || !Slots.IsValidIndex(Index)) return false;
	FRCSlot& S = Slots[Index];
	if (S.bShield || S.Credits < ShieldPrice) return false;
	S.Credits -= ShieldPrice;
	S.bShield = true;
	if (ARCCharacter* C = PawnOf(Index)) C->Shield = 50.f;
	return true;
}

void ARCGameMode::BotShopping()
{
	for (int32 I = 1; I < Slots.Num(); ++I)
	{
		FRCSlot& S = Slots[I];
		if (S.Weapon == ERCWeapon::Pistol)
		{
			const ERCWeapon Dream = I % 4 == 3 ? ERCWeapon::Sniper : ERCWeapon::Rifle;
			for (ERCWeapon W : {Dream, ERCWeapon::Rifle, ERCWeapon::Smg})
			{
				if (S.Credits < Weapon(W).Price) continue;
				S.Credits -= Weapon(W).Price;
				S.Weapon = W;
				break;
			}
		}
		if (!S.bShield && S.Credits >= ShieldPrice) { S.Credits -= ShieldPrice; S.bShield = true; }
	}
}

// ---------------------------------------------------------------- carga

void ARCGameMode::DropSpikeAt(const FVector& P)
{
	Spike = ERCSpike::Dropped;
	Carrier = INDEX_NONE;
	SpikeLocation = Arena->RandomPointNear(FVector(P.X, P.Y, 0), 60.f);
	if (SpikeProp) SpikeProp->Destroy();
	SpikeProp = SpawnProp(CubeMesh, SpikeLocation + FVector(0, 0, 14), FRotator::ZeroRotator, FVector(34, 24, 28), SpikeColor, false, 0.f);
}

bool ARCGameMode::CanPlant(const ARCCharacter* C) const
{
	return C && C->bAlive && Phase == ERCPhase::Live && Spike == ERCSpike::Carried && Carrier == C->Slot && Arena->SiteAt(C->GetActorLocation()) >= 0;
}

bool ARCGameMode::CanDefuse(const ARCCharacter* C) const
{
	return C && C->bAlive && Phase == ERCPhase::Live && Spike == ERCSpike::Planted && C->Team != AttackTeam() && FVector::Dist2D(C->GetActorLocation(), SpikeLocation) < 170.f;
}

float ARCGameMode::HoldObjective(ARCCharacter* C, float Dt)
{
	const bool bPlant = CanPlant(C);
	if (!bPlant && !CanDefuse(C)) return -1.f;
	const float Now = GetWorld()->GetTimeSeconds();
	const bool bStale = Now - ObjectiveTouched > .25f;
	if (ObjectiveBy != C->Slot)
	{
		if (!bStale) return -1.f; // ya lo está haciendo otro
		ObjectiveBy = C->Slot;
		ObjectiveProgress = 0.f;
	}
	else if (bStale) ObjectiveProgress = 0.f; // se soltó: vuelta a empezar
	ObjectiveTouched = Now;
	ObjectiveProgress += Dt / (bPlant ? PlantTime : DefuseTime);
	const float Result = FMath::Min(ObjectiveProgress, 1.f);
	if (ObjectiveProgress < 1.f) return Result;

	ObjectiveProgress = 0.f;
	ObjectiveBy = INDEX_NONE;
	FRCSlot& S = Slots[C->Slot];
	S.Credits = FMath::Min(MaxCredits, S.Credits + 300);
	if (bPlant)
	{
		DropSpikeAt(C->GetActorLocation());
		Spike = ERCSpike::Planted;
		SpikeTimer = FuseTime;
		Banner = TEXT("CARGA PLANTADA");
		BannerSub = AttackTeam() == 0 ? TEXT("Protégela hasta que explote") : TEXT("Desactívala antes de que explote");
	}
	else
	{
		Spike = ERCSpike::Done;
		EndRound(1 - AttackTeam(), TEXT("Carga desactivada"));
	}
	return Result;
}

void ARCGameMode::UpdateSpike(float Dt)
{
	if (Spike == ERCSpike::Dropped)
	{
		for (int32 I = 0; I < Slots.Num(); ++I)
		{
			const ARCCharacter* C = PawnOf(I);
			if (!C || !C->bAlive || C->Team != AttackTeam() || FVector::Dist2D(C->GetActorLocation(), SpikeLocation) > 110.f) continue;
			Spike = ERCSpike::Carried;
			Carrier = I;
			if (SpikeProp) { SpikeProp->Destroy(); SpikeProp = nullptr; }
			break;
		}
	}
	else if (Spike == ERCSpike::Planted)
	{
		SpikeTimer -= Dt;
		if (SpikeTimer < FuseTime - 3.f) { Banner.Empty(); BannerSub.Empty(); }
		if (SpikeTimer <= 0.f)
		{
			SpawnProp(SphereMesh, SpikeLocation, FRotator::ZeroRotator, FVector(1400), SpikeColor, false, .6f);
			Spike = ERCSpike::Done;
			// La explosión solo hiere mientras la ronda sigue viva, así que va antes de cerrarla.
			for (int32 I = 0; I < Slots.Num(); ++I)
			{
				ARCCharacter* C = PawnOf(I);
				if (C && FVector::Dist2D(C->GetActorLocation(), SpikeLocation) < 900.f) C->TakeHit(500.f, nullptr, false);
			}
			EndRound(AttackTeam(), TEXT("La carga ha explotado"));
		}
	}
}

// ---------------------------------------------------------------- consultas

ARCCharacter* ARCGameMode::PawnOf(int32 Index) const { return Slots.IsValidIndex(Index) ? Slots[Index].Pawn.Get() : nullptr; }

int32 ARCGameMode::AliveCount(int32 Team) const
{
	int32 N = 0;
	for (int32 I = 0; I < Slots.Num(); ++I)
	{
		const ARCCharacter* C = PawnOf(I);
		N += C && C->bAlive && C->Team == Team;
	}
	return N;
}

FVector ARCGameMode::SkirmishSpawn(int32 Team) const
{
	// El punto con el enemigo más cercano lo más lejos posible, con algo de azar.
	FVector Best = Arena->SpawnPoint(Team == 0, 0);
	float BestScore = -1.f;
	for (int32 Try = 0; Try < 14; ++Try)
	{
		const FVector P = Arena->RandomPointNear(FVector(4000, 3200, 0), 3600.f) + FVector(0, 0, 95);
		float Near = 1e9f;
		for (int32 I = 0; I < Slots.Num(); ++I)
		{
			const ARCCharacter* C = PawnOf(I);
			if (C && C->bAlive && C->Team != Team) Near = FMath::Min(Near, float(FVector::Dist(C->GetActorLocation(), P)));
		}
		Near = FMath::Min(Near, 3500.f) + FMath::FRandRange(0.f, 500.f);
		if (Near > BestScore) { BestScore = Near; Best = P; }
	}
	return Best;
}

void ARCGameMode::IgnoreTeam(int32 Team, FCollisionQueryParams& Params) const
{
	for (int32 I = 0; I < Slots.Num(); ++I)
	{
		const ARCCharacter* C = PawnOf(I);
		if (C && C->Team == Team) Params.AddIgnoredActor(C);
	}
}

bool ARCGameMode::InSmoke(const FVector& P) const
{
	return Smokes.ContainsByPredicate([&P](const FRCSmoke& S) { return FVector::DistSquared(P, S.Center) < S.Radius * S.Radius; });
}

bool ARCGameMode::Sees(const ARCCharacter* A, const FVector& Point) const
{
	const FVector Eye = A->EyeLocation();
	for (const FRCSmoke& S : Smokes)
	{
		if (FMath::PointDistToSegment(S.Center, Eye, Point) < S.Radius) return false;
	}
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams Params(FName(TEXT("Sight")), false, A);
	return !GetWorld()->LineTraceTestByObjectType(Eye, Point, Objects, Params);
}

// ---------------------------------------------------------------- efectos y habilidades

ARCProp* ARCGameMode::SpawnProp(UStaticMesh* Mesh, const FVector& At, const FRotator& Rot, const FVector& Size, const FLinearColor& Color, bool bSolid, float Life)
{
	ARCProp* P = GetWorld()->SpawnActor<ARCProp>(At, Rot);
	if (P) P->Setup(Mesh, Size, Color, bSolid, Life);
	return P;
}

void ARCGameMode::SpawnTracer(const FVector& A, const FVector& B)
{
	const float Length = FVector::Dist(A, B);
	if (Length > 150.f) SpawnProp(CubeMesh, (A + B) * .5f, (B - A).Rotation(), FVector(Length, 1.2f, 1.2f), FLinearColor(1.f, .85f, .45f), false, .04f);
}

void ARCGameMode::SpawnImpact(const FVector& P)
{
	SpawnProp(CubeMesh, P, FRotator(45, 45, 0), FVector(7), FLinearColor(.12f, .10f, .08f), false, 1.5f);
}

void ARCGameMode::ThrowFlash(ARCCharacter* By)
{
	// Estalla delante del agente o justo antes de la pared que encuentre.
	const FVector Eye = By->EyeLocation(), Dir = By->GetControlRotation().Vector();
	FVector At = Eye + Dir * 1100.f;
	FHitResult Hit;
	FCollisionQueryParams Params(FName(TEXT("Flash")), false, By);
	if (GetWorld()->LineTraceSingleByObjectType(Hit, Eye, At, FCollisionObjectQueryParams(ECC_WorldStatic), Params)) At = Hit.ImpactPoint - Dir * 40.f;
	SpawnProp(SphereMesh, At, FRotator::ZeroRotator, FVector(18), FLinearColor(1.f, 1.f, .8f), false, .55f);

	const int32 Team = By->Team;
	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, At, Team]()
	{
		SpawnProp(SphereMesh, At, FRotator::ZeroRotator, FVector(140), FLinearColor::White, false, .08f);
		for (int32 I = 0; I < Slots.Num(); ++I)
		{
			ARCCharacter* C = PawnOf(I);
			if (!C || !C->bAlive || C->Team == Team || !Sees(C, At)) continue;
			const float Facing = FVector::DotProduct(C->GetControlRotation().Vector(), (At - C->EyeLocation()).GetSafeNormal());
			if (Facing > .2f) C->BlindUntil = GetWorld()->GetTimeSeconds() + FMath::Lerp(.8f, 2.2f, Facing);
		}
	}), .55f, false);
}

void ARCGameMode::PlaceSmoke(ARCCharacter* By)
{
	const FVector Eye = By->EyeLocation();
	FVector At = Eye + By->GetControlRotation().Vector() * 3500.f;
	FHitResult Hit;
	FCollisionQueryParams Params(FName(TEXT("Smoke")), false, By);
	if (GetWorld()->LineTraceSingleByObjectType(Hit, Eye, At, FCollisionObjectQueryParams(ECC_WorldStatic), Params)) At = Hit.ImpactPoint;
	FRCSmoke S;
	S.Center = FVector(At.X, At.Y, 120);
	S.Radius = 330.f;
	S.EndTime = GetWorld()->GetTimeSeconds() + 14.f;
	Smokes.Add(S);
	SpawnProp(SphereMesh, S.Center, FRotator::ZeroRotator, FVector(S.Radius * 2.f), FLinearColor(.34f, .33f, .42f), false, 14.f);
}

void ARCGameMode::PlaceWall(ARCCharacter* By)
{
	const float Yaw = FMath::RoundToFloat(By->GetControlRotation().Yaw / 90.f) * 90.f; // alineado a la rejilla
	const FVector Dir = FRotator(0, Yaw, 0).Vector();
	const FVector At = FVector(By->GetActorLocation().X, By->GetActorLocation().Y, 0) + Dir * 260.f;
	SpawnProp(CubeMesh, At + FVector(0, 0, 130), FRotator(0, Yaw, 0), FVector(40, 520, 260), FLinearColor(.18f, .55f, .28f), true, 12.f);

	const bool bAlongX = FMath::Abs(Dir.X) > .5f;
	const FVector2D Size = bAlongX ? FVector2D(40, 520) : FVector2D(520, 40);
	Arena->SetTempBlock(At, Size, true);
	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, At, Size]() { Arena->SetTempBlock(At, Size, false); }), 12.f, false);
}

void ARCGameMode::ReconPulse(ARCCharacter* By)
{
	SpawnProp(SphereMesh, By->GetActorLocation(), FRotator::ZeroRotator, FVector(60), FLinearColor(.1f, .8f, .95f), false, .3f);
	for (int32 I = 0; I < Slots.Num(); ++I)
	{
		ARCCharacter* C = PawnOf(I);
		if (C && C->bAlive && C->Team != By->Team && FVector::Dist2D(C->GetActorLocation(), By->GetActorLocation()) < 2600.f)
			C->RevealedUntil = GetWorld()->GetTimeSeconds() + 3.5f;
	}
}
