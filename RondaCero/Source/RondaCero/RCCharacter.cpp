#include "RCCharacter.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "Materials/MaterialInterface.h"
#include "RCArena.h"
#include "RCGameMode.h"

namespace
{
	constexpr float WalkSpeed = 430.f, SprintSpeed = 640.f, CrouchSpeed = 220.f, SlideSpeed = 950.f, SlideTime = .65f;
	constexpr float BaseFov = 90.f;
}

ARCCharacter::ARCCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	bUseControllerRotationYaw = true;
	GetCapsuleComponent()->InitCapsuleSize(34.f, 90.f);

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->GetNavAgentPropertiesRef().bCanCrouch = true;
	Move->SetCrouchedHalfHeight(62.f);
	Move->MaxWalkSpeed = WalkSpeed;
	Move->MaxWalkSpeedCrouched = CrouchSpeed;
	Move->JumpZVelocity = 520.f;
	Move->GravityScale = 1.25f;
	Move->AirControl = .4f;
	Move->MaxAcceleration = 4200.f;
	Move->BrakingDecelerationWalking = 3200.f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(GetCapsuleComponent());
	Camera->SetRelativeLocation(FVector(0, 0, 68));
	Camera->bUsePawnControlRotation = true;
	Camera->SetFieldOfView(BaseFov);

	BodyRoot = CreateDefaultSubobject<USceneComponent>(TEXT("BodyRoot"));
	BodyRoot->SetupAttachment(GetCapsuleComponent());
	BodyRoot->SetRelativeLocation(FVector(0, 0, -90));
	Head = Part(TEXT("Head"), BodyRoot);
	Visor = Part(TEXT("Visor"), BodyRoot);
	Torso = Part(TEXT("Torso"), BodyRoot);
	Vest = Part(TEXT("Vest"), BodyRoot);
	ArmL = Part(TEXT("ArmL"), BodyRoot);
	ArmR = Part(TEXT("ArmR"), BodyRoot);
	LegL = Part(TEXT("LegL"), BodyRoot);
	LegR = Part(TEXT("LegR"), BodyRoot);
	WorldGun = Part(TEXT("WorldGun"), BodyRoot);

	ViewRoot = CreateDefaultSubobject<USceneComponent>(TEXT("ViewRoot"));
	ViewRoot->SetupAttachment(Camera);
	ViewBody = Part(TEXT("ViewBody"), ViewRoot);
	ViewBarrel = Part(TEXT("ViewBarrel"), ViewRoot);
	ViewGrip = Part(TEXT("ViewGrip"), ViewRoot);
	ViewSight = Part(TEXT("ViewSight"), ViewRoot);
	ViewHand = Part(TEXT("ViewHand"), ViewRoot);
}

UStaticMeshComponent* ARCCharacter::Part(const TCHAR* Name, USceneComponent* Parent)
{
	UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	C->SetupAttachment(Parent);
	C->SetCollisionProfileName(TEXT("NoCollision"));
	const bool bView = Parent != BodyRoot;
	C->SetOnlyOwnerSee(bView);
	C->SetOwnerNoSee(!bView);
	C->SetCastShadow(!bView);
	return C;
}

void ARCCharacter::Dress(UStaticMeshComponent* C, UStaticMesh* Shape, const FVector& Location, const FVector& Size, const FLinearColor& Color)
{
	C->SetStaticMesh(Shape);
	C->SetMaterial(0, ARCGameMode::Get(this)->Tint(Color));
	C->SetRelativeLocation(Location);
	C->SetRelativeScale3D(Size / 100.f);
}

void ARCCharacter::Setup(int32 InSlot, int32 InTeam, ERCAgent InAgent, ERCWeapon Primary, float InShield, bool bEnemyOfPlayer)
{
	Slot = InSlot;
	Team = InTeam;
	Agent = InAgent;
	Shield = InShield;
	const FRCAgentSpec& Spec = RCData::Agent(Agent);
	for (int32 I = 0; I < 2; ++I) Charges[I] = Spec.Charges[I];

	// Color de equipo en el cuerpo (lectura inmediata) y color de agente en chaleco y visor.
	ARCGameMode* GM = ARCGameMode::Get(this);
	const FLinearColor TeamColor = bEnemyOfPlayer ? FLinearColor(.75f, .05f, .04f) : FLinearColor(.04f, .22f, .55f);
	const FLinearColor Dark = TeamColor * .45f, Skin(.55f, .33f, .22f);
	Dress(Head, GM->SphereMesh, FVector(0, 0, 160), FVector(27, 25, 31), Skin);
	Dress(Visor, GM->CubeMesh, FVector(9, 0, 163), FVector(10, 22, 7), Spec.Color);
	Dress(Torso, GM->CubeMesh, FVector(0, 0, 118), FVector(24, 42, 54), TeamColor);
	Dress(Vest, GM->CubeMesh, FVector(1, 0, 124), FVector(30, 34, 34), Spec.Color);
	Dress(ArmL, GM->CubeMesh, FVector(20, -22, 122), FVector(46, 11, 12), TeamColor);
	Dress(ArmR, GM->CubeMesh, FVector(16, 24, 122), FVector(38, 11, 12), TeamColor);
	Dress(LegL, GM->CubeMesh, FVector(0, -11, 46), FVector(17, 16, 92), Dark);
	Dress(LegR, GM->CubeMesh, FVector(0, 11, 46), FVector(17, 16, 92), Dark);

	Guns[0] = {ERCWeapon::Pistol, RCData::Weapon(ERCWeapon::Pistol).Mag, RCData::Weapon(ERCWeapon::Pistol).Reserve};
	GivePrimary(Primary);
}

void ARCCharacter::GivePrimary(ERCWeapon W)
{
	if (W != ERCWeapon::Pistol)
	{
		const FRCWeaponSpec& S = RCData::Weapon(W);
		Guns[1] = {W, S.Mag, S.Reserve};
		GunCount = 2;
		Active = 1;
	}
	ReloadLeft = 0.f;
	RefreshWeaponModel();
}

void ARCCharacter::RefreshWeaponModel()
{
	ARCGameMode* GM = ARCGameMode::Get(this);
	const FRCWeaponSpec& S = RCData::Weapon(CurrentWeapon());
	const float L = S.BarrelLength;
	const bool bLong = CurrentWeapon() != ERCWeapon::Pistol;
	const FLinearColor Gun(.05f, .06f, .07f), Accent = RCData::Agent(Agent).Color, Glove(.12f, .10f, .09f);
	Dress(ViewBody, GM->CubeMesh, FVector(0, 0, 0), FVector(bLong ? 34 : 18, 5, 8), Gun);
	Dress(ViewBarrel, GM->CubeMesh, FVector((bLong ? 17 : 6) + L * .5f, 0, 1.5f), FVector(L, 2.4f, 2.4f), Gun * 1.8f);
	Dress(ViewGrip, GM->CubeMesh, FVector(bLong ? -8 : -5, 0, -8), FVector(5, 4, 12), Accent);
	Dress(ViewSight, GM->CubeMesh, FVector(2, 0, 5.5f), CurrentWeapon() == ERCWeapon::Sniper ? FVector(18, 4, 4) : FVector(4, 1.2f, 2.5f), Accent);
	Dress(ViewHand, GM->SphereMesh, FVector(bLong ? 14 : -4, 0, -7), FVector(11, 9, 9), Glove);
	Dress(WorldGun, GM->CubeMesh, FVector(44, 6, 126), FVector(24 + L, 5, 9), Gun);
}

bool ARCCharacter::IsBlind() const { return GetWorld()->GetTimeSeconds() < BlindUntil; }

bool ARCCharacter::IsSprinting() const
{
	return bWantsSprint && !bWantsAds && !bWantsFire && !IsReloading() && MoveInput.X > .5f && SlideLeft <= 0.f && !GetCharacterMovement()->IsCrouching();
}

FVector ARCCharacter::EyeLocation() const { return Camera->GetComponentLocation(); }

float ARCCharacter::GetSpread() const
{
	const FRCWeaponSpec& S = RCData::Weapon(CurrentWeapon());
	const float Speed = GetVelocity().Size2D() / WalkSpeed;
	float Spread = FMath::Lerp(S.HipSpread * (1.f + Speed * .7f), S.AdsSpread * (1.f + Speed * 2.5f), AdsAlpha);
	if (GetCharacterMovement()->IsCrouching() && SlideLeft <= 0.f) Spread *= .75f;
	if (GetCharacterMovement()->IsFalling()) Spread = Spread * 1.6f + 1.5f;
	return Spread + Bloom;
}

float ARCCharacter::CurrentFov() const
{
	return FMath::Lerp(BaseFov, RCData::Weapon(CurrentWeapon()).AdsFov, AdsAlpha);
}

void ARCCharacter::SetCrouchInput(bool bDown)
{
	if (!bAlive || bFrozen) return;
	if (!bDown) { UnCrouch(); return; }
	if (IsSprinting() && GetCharacterMovement()->IsMovingOnGround()) SlideLeft = SlideTime;
	Crouch();
}

void ARCCharacter::Reload()
{
	const FGun& G = Guns[Active];
	const FRCWeaponSpec& S = RCData::Weapon(G.Type);
	if (bAlive && !IsReloading() && G.Ammo < S.Mag && G.Reserve > 0) ReloadLeft = S.ReloadTime;
}

void ARCCharacter::SwitchWeapon()
{
	if (!bAlive || GunCount < 2) return;
	Active = 1 - Active;
	ReloadLeft = 0.f;
	NextFire = GetWorld()->GetTimeSeconds() + .45f;
	RefreshWeaponModel();
}

void ARCCharacter::Tick(float Dt)
{
	Super::Tick(Dt);
	const float Now = GetWorld()->GetTimeSeconds();
	UCharacterMovementComponent* Move = GetCharacterMovement();

	if (!bAlive)
	{
		DeadTime += Dt;
		BodyRoot->SetRelativeRotation(FRotator(FMath::Min(DeadTime * 3.2f, 1.f) * 86.f, 0, 0));
		return;
	}

	// Movimiento
	const FRCWeaponSpec& S = RCData::Weapon(CurrentWeapon());
	const FRotator Yaw(0, GetControlRotation().Yaw, 0);
	if (SlideLeft > 0.f)
	{
		SlideLeft -= Dt;
		Move->MaxWalkSpeedCrouched = FMath::Lerp(CrouchSpeed, SlideSpeed, FMath::Clamp(SlideLeft / SlideTime, 0.f, 1.f));
		AddMovementInput(Yaw.Vector(), 1.f);
	}
	else
	{
		Move->MaxWalkSpeedCrouched = CrouchSpeed;
		Move->MaxWalkSpeed = (IsSprinting() ? SprintSpeed : WalkSpeed) * S.SpeedMult * FMath::Lerp(1.f, .6f, AdsAlpha);
		if (!bFrozen)
		{
			AddMovementInput(Yaw.Vector(), MoveInput.X);
			AddMovementInput(FRotationMatrix(Yaw).GetScaledAxis(EAxis::Y), MoveInput.Y);
		}
	}

	// Arma
	const bool bAds = bWantsAds && !IsReloading() && !bFrozen;
	AdsAlpha = FMath::FInterpConstantTo(AdsAlpha, bAds ? 1.f : 0.f, Dt, CurrentWeapon() == ERCWeapon::Sniper ? 4.f : 6.5f);
	Bloom = FMath::FInterpTo(Bloom, 0.f, Dt, 6.f);
	Kick = FMath::FInterpTo(Kick, 0.f, Dt, 12.f);
	if (ReloadLeft > 0.f)
	{
		ReloadLeft -= Dt;
		if (ReloadLeft <= 0.f)
		{
			FGun& G = Guns[Active];
			const int32 Take = FMath::Min(S.Mag - G.Ammo, G.Reserve);
			G.Ammo += Take;
			G.Reserve -= Take;
		}
	}
	const bool bTrigger = bWantsFire && (S.bAuto || !bFireHeld);
	if (bTrigger && !bFrozen && !IsReloading() && Now >= NextFire)
	{
		if (Guns[Active].Ammo > 0) { Fire(); bFireHeld = true; }
		else Reload();
	}
	if (!bWantsFire) bFireHeld = false;

	// Regeneración solo en Refriega
	if (ARCGameMode::Get(this)->Mode == ERCMode::Skirmish && Now - LastDamageTime > 5.f) Health = FMath::Min(100.f, Health + 28.f * Dt);

	Animate(Dt);
}

void ARCCharacter::Animate(float Dt)
{
	const float Speed = GetVelocity().Size2D();
	const bool bCrouch = GetCharacterMovement()->IsCrouching();
	StridePhase += Speed * Dt * .022f;
	const float Swing = FMath::Sin(StridePhase) * FMath::Clamp(Speed / WalkSpeed, 0.f, 1.f);

	// La cápsula cambia de altura al agacharse; los pies deben seguir en el suelo.
	BodyRoot->SetRelativeLocation(FVector(0, 0, -GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
	BodyRoot->SetRelativeScale3D(FVector(1, 1, bCrouch ? .69f : 1.f));
	LegL->SetRelativeLocationAndRotation(FVector(-Swing * 16.f, -11, 46), FRotator(Swing * 26.f, 0, 0));
	LegR->SetRelativeLocationAndRotation(FVector(Swing * 16.f, 11, 46), FRotator(-Swing * 26.f, 0, 0));

	// Arma en primera persona: posición de cadera a mira, retroceso, recarga y balanceo.
	const FVector Hip(46, 16, -15), Aim(40, 0, -8.6f);
	FVector P = FMath::Lerp(Hip, Aim, AdsAlpha);
	const float Bob = (1.f - AdsAlpha) * FMath::Clamp(Speed / WalkSpeed, 0.f, 1.4f);
	P += FVector(-Kick * 5.f, FMath::Sin(StridePhase) * 1.1f * Bob, FMath::Abs(FMath::Cos(StridePhase)) * 1.1f * Bob);
	FRotator R(Kick * 3.f, 0, 0);
	if (IsReloading())
	{
		const float T = FMath::Sin(UE_PI * FMath::Clamp(ReloadLeft / RCData::Weapon(CurrentWeapon()).ReloadTime, 0.f, 1.f));
		P.Z -= 9.f * T;
		R += FRotator(-28.f * T, 0, 30.f * T);
	}
	else if (IsSprinting())
	{
		R += FRotator(-12.f, -28.f, 0);
	}
	ViewRoot->SetRelativeLocationAndRotation(P, R);
	ViewRoot->SetVisibility(!IsScoped(), true);
	// Al agacharse la vista baja hasta la cabeza del modelo (el escalado deja la cabeza a 110 cm).
	Camera->SetRelativeLocation(FVector(0, 0, FMath::FInterpTo(Camera->GetRelativeLocation().Z, bCrouch ? 48.f : 68.f, Dt, 14.f)));
	Camera->SetFieldOfView(CurrentFov());
}

void ARCCharacter::Fire()
{
	const FRCWeaponSpec& S = RCData::Weapon(CurrentWeapon());
	const float Now = GetWorld()->GetTimeSeconds();
	ARCGameMode* GM = ARCGameMode::Get(this);
	NextFire = Now + S.Interval;
	LastShotTime = Now;
	--Guns[Active].Ammo;

	const FVector Eye = EyeLocation();
	const FVector Aim = GetControlRotation().Vector();
	const FVector Muzzle = Eye + GetControlRotation().RotateVector(FVector(75, FMath::Lerp(16.f, 0.f, AdsAlpha), -12));
	const float HalfCone = FMath::DegreesToRadians(GetSpread());

	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	Objects.AddObjectTypesToQuery(ECC_Pawn);
	FCollisionQueryParams Params(FName(TEXT("Shot")), false, this);
	GM->IgnoreTeam(Team, Params);

	// Los perdigones se acumulan por víctima para aplicar un solo impacto.
	TMap<ARCCharacter*, TPair<float, bool>> Hits;
	for (int32 I = 0; I < S.Pellets; ++I)
	{
		const FVector Dir = FMath::VRandCone(Aim, HalfCone);
		FVector End = Eye + Dir * 12000.f;
		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByObjectType(Hit, Eye, End, Objects, Params))
		{
			End = Hit.ImpactPoint;
			if (ARCCharacter* Victim = Cast<ARCCharacter>(Hit.GetActor()))
			{
				const bool bHead = FMath::PointDistToLine(Victim->HeadLocation(), Dir, Eye) < 17.f;
				const float Far = Hit.Distance > S.FalloffStart ? S.FalloffMult : 1.f;
				TPair<float, bool>& Sum = Hits.FindOrAdd(Victim, TPair<float, bool>(0.f, false));
				Sum.Key += S.Damage * Far * (bHead ? S.HeadMult : 1.f);
				Sum.Value |= bHead;
			}
			else GM->SpawnImpact(End);
		}
		GM->SpawnTracer(Muzzle, End);
	}
	for (const TPair<ARCCharacter*, TPair<float, bool>>& H : Hits) H.Key->TakeHit(H.Value.Key, this, H.Value.Value);

	Kick = 1.f;
	Bloom = FMath::Min(Bloom + S.Recoil * .55f, 3.f);
	if (Controller && Slot == 0)
	{
		FRotator R = Controller->GetControlRotation();
		R.Pitch = FMath::ClampAngle(R.Pitch + S.Recoil * FMath::Lerp(1.f, .75f, AdsAlpha), -85.f, 85.f);
		R.Yaw += FMath::FRandRange(-.4f, .4f) * S.Recoil;
		Controller->SetControlRotation(R);
	}
}

void ARCCharacter::TakeHit(float Damage, ARCCharacter* From, bool bHead)
{
	ARCGameMode* GM = ARCGameMode::Get(this);
	if (!bAlive || GM->Phase != ERCPhase::Live) return;
	const float Now = GetWorld()->GetTimeSeconds();
	const float Absorbed = FMath::Min(Shield, Damage * .66f);
	Shield -= Absorbed;
	Health -= Damage - Absorbed;
	LastDamageTime = Now;
	if (From)
	{
		LastDamageFrom = From->GetActorLocation();
		From->LastHitTime = Now;
		From->bLastHitHead = bHead;
		From->bLastHitKill = Health <= 0.f;
	}
	if (Health <= 0.f) Die(From, bHead);
}

void ARCCharacter::Die(ARCCharacter* Killer, bool bHead)
{
	Health = 0.f;
	bAlive = false;
	bWantsFire = bWantsAds = false;
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	ViewRoot->SetVisibility(false, true);
	SetLifeSpan(6.f);
	ARCGameMode::Get(this)->OnKilled(this, Killer, bHead);
}

bool ARCCharacter::UseAbility(int32 Index)
{
	ARCGameMode* GM = ARCGameMode::Get(this);
	if (!bAlive || GM->Phase != ERCPhase::Live || Charges[Index] <= 0) return false;
	const FRotator Yaw(0, GetControlRotation().Yaw, 0);

	switch (RCData::Agent(Agent).Abilities[Index])
	{
	case ERCAbility::Dash:
	{
		FVector Dir = Yaw.RotateVector(FVector(MoveInput.X, MoveInput.Y, 0));
		if (Dir.SizeSquared() < .05f) Dir = Yaw.Vector();
		LaunchCharacter(Dir.GetSafeNormal() * 1900.f + FVector(0, 0, 160), true, true);
		break;
	}
	case ERCAbility::Heal:
		if (Health >= 100.f) return false;
		Health = FMath::Min(100.f, Health + 60.f);
		break;
	case ERCAbility::Flash: GM->ThrowFlash(this); break;
	case ERCAbility::Smoke: GM->PlaceSmoke(this); break;
	case ERCAbility::Recon: GM->ReconPulse(this); break;
	case ERCAbility::Wall: GM->PlaceWall(this); break;
	}
	--Charges[Index];
	return true;
}
