#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RCGrid.h"
#include "RCArena.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

/** Construye el mapa a partir de RCGrid y responde a consultas de navegación. */
UCLASS()
class ARCArena : public AActor
{
	GENERATED_BODY()
public:
	ARCArena();
	void Build();

	TArray<FVector> FindPath(const FVector& From, const FVector& To) const;
	/** Punto transitable al azar a menos de Radius cm de Around. */
	FVector RandomPointNear(const FVector& Around, float Radius) const;
	FVector SpawnPoint(bool bAttackers, int32 Index) const;
	FVector SiteCenter(int32 Site) const;
	/** 0 = A, 1 = B, -1 = fuera de zona. */
	int32 SiteAt(const FVector& P) const;
	void SetTempBlock(const FVector& Center, const FVector2D& Size, bool bBlocked);

	const RCGrid::FMap& GetMap() const { return Map; }

private:
	void Box(const FVector& Center, const FVector& Size, const FLinearColor& Color, bool bCollide = true);

	RCGrid::FMap Map;
};

/** Pieza visual con vida limitada: trazadoras, impactos, humo, muros y la carga. */
UCLASS()
class ARCProp : public AActor
{
	GENERATED_BODY()
public:
	ARCProp();
	void Setup(UStaticMesh* Mesh, const FVector& Size, const FLinearColor& Color, bool bSolid, float Life);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> MeshComp;
};
