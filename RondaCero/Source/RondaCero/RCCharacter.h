#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "RCTypes.h"
#include "RCCharacter.generated.h"

class UCameraComponent;
class USceneComponent;
class UStaticMeshComponent;

/** Combatiente. Lo controlan igual el jugador y los bots mediante los campos "want". */
UCLASS()
class ARCCharacter : public ACharacter
{
	GENERATED_BODY()
public:
	ARCCharacter();
	virtual void Tick(float Dt) override;

	/** Prepara equipo, agente y armas. Se llama una vez, justo después de aparecer. */
	void Setup(int32 InSlot, int32 InTeam, ERCAgent InAgent, ERCWeapon Primary, float InShield, bool bEnemyOfPlayer);
	void GivePrimary(ERCWeapon W);

	// --- Intenciones de control ---
	FVector2D MoveInput = FVector2D::ZeroVector; // X = adelante, Y = derecha
	bool bWantsFire = false;
	bool bWantsAds = false;
	bool bWantsSprint = false;
	bool bFrozen = false; // fase de compra, plantar o desactivar
	void SetCrouchInput(bool bDown);
	void Reload();
	void SwitchWeapon();
	bool UseAbility(int32 Index);

	// --- Estado ---
	int32 Slot = 0, Team = 0;
	ERCAgent Agent = ERCAgent::Brasa;
	float Health = 100.f, Shield = 0.f;
	bool bAlive = true;
	int32 Charges[2] = {0, 0};
	float RevealedUntil = 0.f, BlindUntil = 0.f, LastDamageTime = -100.f, LastHitTime = -100.f, LastShotTime = -100.f;
	bool bLastHitHead = false, bLastHitKill = false;
	FVector LastDamageFrom = FVector::ZeroVector;

	ERCWeapon CurrentWeapon() const { return Guns[Active].Type; }
	int32 Ammo() const { return Guns[Active].Ammo; }
	int32 Reserve() const { return Guns[Active].Reserve; }
	bool IsReloading() const { return ReloadLeft > 0.f; }
	bool IsBlind() const;
	bool IsSprinting() const;
	bool IsScoped() const { return CurrentWeapon() == ERCWeapon::Sniper && AdsAlpha > .8f; }
	float GetSpread() const; // grados
	float CurrentFov() const;
	FVector EyeLocation() const;
	FVector HeadLocation() const { return EyeLocation(); }

	void TakeHit(float Damage, ARCCharacter* From, bool bHead);

	UPROPERTY()
	TObjectPtr<UCameraComponent> Camera;

private:
	struct FGun { ERCWeapon Type = ERCWeapon::Pistol; int32 Ammo = 0, Reserve = 0; };

	UStaticMeshComponent* Part(const TCHAR* Name, USceneComponent* Parent);
	void Dress(UStaticMeshComponent* C, class UStaticMesh* Shape, const FVector& Location, const FVector& Size, const FLinearColor& Color);
	void Fire();
	void Die(ARCCharacter* Killer, bool bHead);
	void RefreshWeaponModel();
	void Animate(float Dt);

	FGun Guns[2];
	int32 Active = 0, GunCount = 1;
	float NextFire = 0.f, ReloadLeft = 0.f, Bloom = 0.f, AdsAlpha = 0.f, SlideLeft = 0.f, DeadTime = 0.f, Kick = 0.f, StridePhase = 0.f;
	bool bFireHeld = false;

	UPROPERTY() TObjectPtr<USceneComponent> BodyRoot;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Head;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Visor;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Torso;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Vest;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> ArmL;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> ArmR;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> LegL;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> LegR;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> WorldGun;
	UPROPERTY() TObjectPtr<USceneComponent> ViewRoot;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> ViewBody;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> ViewBarrel;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> ViewGrip;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> ViewSight;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> ViewHand;
};
