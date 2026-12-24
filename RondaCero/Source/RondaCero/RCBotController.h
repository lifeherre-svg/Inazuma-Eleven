#pragma once
#include "CoreMinimal.h"
#include "AIController.h"
#include "RCBotController.generated.h"

class ARCCharacter;
class ARCGameMode;

UCLASS()
class ARCBotController : public AAIController
{
	GENERATED_BODY()
public:
	ARCBotController();
	void Init(int32 InSlot, int32 InDifficulty);
	void OnRoundStart();
	virtual void Tick(float Dt) override;
	/** La versión base reescribe la rotación con el foco; aquí la puntería es nuestra. */
	virtual void UpdateControlRotation(float Dt, bool bUpdatePawn = true) override;

private:
	void Look(ARCCharacter* C, ARCGameMode* GM);
	void Fight(ARCCharacter* C, ARCCharacter* Enemy, float Dt);
	FVector ChooseGoal(ARCCharacter* C, ARCGameMode* GM);
	void Travel(ARCCharacter* C, ARCGameMode* GM, float Dt);
	void SteerTo(ARCCharacter* C, const FVector& WorldDir, float Scale = 1.f) const;
	void TurnTo(const FRotator& Wanted, float Speed, float Dt);

	int32 Slot = 0;
	float Reaction = .45f, AimError = 3.5f, TurnSpeed = 340.f, HeadChance = .2f;

	TWeakObjectPtr<ARCCharacter> Target;
	float SeenFor = 0.f, NextLook = 0.f, NextStrafe = 0.f, StrafeSign = 1.f, NextNoise = 0.f, LostAt = -100.f;
	bool bAimHead = false;
	FVector Noise = FVector::ZeroVector, LastSeen = FVector::ZeroVector;

	FVector Goal = FVector::ZeroVector, Post = FVector::ZeroVector;
	bool bHasPost = false;
	float NextGoal = 0.f, StuckFor = 0.f, IdleYaw = 0.f, NextIdle = 0.f;
	TArray<FVector> Path;
	int32 PathIndex = 0;
};
