#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/SaveGame.h"
#include "RCTypes.h"
#include "RCGameMode.generated.h"

class ARCArena;
class ARCBotController;
class ARCCharacter;
class ARCProp;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMesh;
struct FCollisionQueryParams;

/** Ajustes que se conservan entre partidas. */
UCLASS()
class URCSave : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY() float Sensitivity = 1.f;
	UPROPERTY() bool bAutoFire = false;
	UPROPERTY() int32 Agent = 0;
	UPROPERTY() int32 Difficulty = 1;
	UPROPERTY() int32 Mode = 0;
};

/** Participante: sobrevive a las muertes y a los cambios de ronda. El hueco 0 es el jugador. */
struct FRCSlot
{
	FString Name;
	int32 Team = 0;
	ERCAgent Agent = ERCAgent::Brasa;
	int32 Credits = 800, Kills = 0, Deaths = 0;
	ERCWeapon Weapon = ERCWeapon::Pistol;
	bool bShield = false;
	float RespawnAt = 0.f;
	TWeakObjectPtr<ARCBotController> Bot;
	TWeakObjectPtr<ARCCharacter> Pawn;
};

struct FRCFeed { FString Killer, Victim; int32 KillerTeam = 0; bool bHead = false; float Time = 0.f; };
struct FRCSmoke { FVector Center; float Radius = 0.f, EndTime = 0.f; };

UCLASS()
class ARCGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	ARCGameMode();
	static ARCGameMode* Get(const UObject* Context);

	virtual void StartPlay() override;
	virtual void Tick(float Dt) override;
	virtual void RestartPlayer(AController* NewPlayer) override {} // los combatientes los crea SpawnSlot

	// --- Flujo de partida ---
	void StartMatch_RC();
	void QuitToMenu();
	bool Buy(int32 Slot, ERCWeapon W);
	bool BuyShield(int32 Slot);
	/** Mantener la acción de plantar o desactivar. Devuelve el progreso 0..1, o -1 si no procede. */
	float HoldObjective(ARCCharacter* C, float Dt);
	bool CanPlant(const ARCCharacter* C) const;
	bool CanDefuse(const ARCCharacter* C) const;
	void OnKilled(ARCCharacter* Victim, ARCCharacter* Killer, bool bHead);

	// --- Consultas ---
	ARCCharacter* PawnOf(int32 Slot) const;
	int32 AttackTeam() const { return bSwapped ? 1 : 0; }
	int32 AliveCount(int32 Team) const;
	float TimeLeft() const { return FMath::Max(0.f, PhaseLeft); }
	bool Sees(const ARCCharacter* A, const FVector& Point) const;
	bool InSmoke(const FVector& P) const;
	void IgnoreTeam(int32 Team, FCollisionQueryParams& Params) const;

	// --- Efectos y habilidades ---
	void SpawnTracer(const FVector& A, const FVector& B);
	void SpawnImpact(const FVector& P);
	void ThrowFlash(ARCCharacter* By);
	void PlaceSmoke(ARCCharacter* By);
	void PlaceWall(ARCCharacter* By);
	void ReconPulse(ARCCharacter* By);
	UMaterialInterface* Tint(const FLinearColor& Color);

	ERCMode Mode = ERCMode::Tactical;
	ERCPhase Phase = ERCPhase::Menu;
	ERCSpike Spike = ERCSpike::None;
	int32 Carrier = INDEX_NONE;
	FVector SpikeLocation = FVector::ZeroVector;
	float SpikeTimer = 0.f, ObjectiveProgress = 0.f;
	int32 PlannedSite = 0; // zona elegida por los bots atacantes
	FVector AlertAt[2] = {FVector::ZeroVector, FVector::ZeroVector}; // último enemigo visto por cada equipo
	float AlertTime[2] = {-100.f, -100.f};
	int32 Round = 0;
	int32 Score[2] = {0, 0};
	int32 LossStreak[2] = {0, 0};
	bool bSwapped = false;
	FString Banner, BannerSub;
	TArray<FRCSlot> Slots;
	TArray<FRCFeed> Feed;
	TArray<FRCSmoke> Smokes;

	UPROPERTY() TObjectPtr<ARCArena> Arena;
	UPROPERTY() TObjectPtr<URCSave> Settings;
	UPROPERTY() TObjectPtr<UStaticMesh> CubeMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> SphereMesh;
	void SaveSettings();

private:
	void StartRound();
	void EndRound(int32 Winner, const TCHAR* Reason);
	void FinishMatch();
	void SpawnSlot(int32 Slot, const FVector& Location, float Yaw);
	void ClearPawns();
	void BotShopping();
	FVector SkirmishSpawn(int32 Team) const;
	void UpdateSpike(float Dt);
	void DropSpikeAt(const FVector& P);
	ARCProp* SpawnProp(UStaticMesh* Mesh, const FVector& At, const FRotator& Rot, const FVector& Size, const FLinearColor& Color, bool bSolid, float Life);
	void ShowMenuCamera();

	float PhaseLeft = 0.f;
	int32 ObjectiveBy = INDEX_NONE;
	float ObjectiveTouched = 0.f;

	UPROPERTY() TObjectPtr<UMaterialInterface> BaseMaterial;
	UPROPERTY() TMap<uint32, TObjectPtr<UMaterialInstanceDynamic>> Tints;
	UPROPERTY() TObjectPtr<ARCProp> SpikeProp;
	UPROPERTY() TObjectPtr<AActor> MenuCamera;
};
