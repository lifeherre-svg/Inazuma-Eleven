#include "RCArena.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "RCGameMode.h"

namespace
{
	const FLinearColor Sand(.72f, .55f, .36f), SandDark(.50f, .35f, .22f), Teal(.05f, .36f, .38f);
	const FLinearColor Tile(.46f, .40f, .33f), Wood(.45f, .26f, .11f), Metal(.10f, .30f, .48f), Stone(.55f, .52f, .47f);
	const FLinearColor MarkA(.85f, .26f, .12f), MarkB(.08f, .55f, .60f);
}

ARCArena::ARCArena()
{
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	SetRootComponent(Root);

	UDirectionalLightComponent* Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(Root);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetRelativeRotation(FRotator(-42.f, 35.f, 0.f));
	Sun->Intensity = 4.f;
	Sun->LightColor = FColor(255, 232, 200);
	Sun->bAtmosphereSunLight = true;
	Sun->DynamicShadowDistanceMovableLight = 5000.f;
	Sun->DynamicShadowCascades = 2;

	USkyAtmosphereComponent* Sky = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Sky"));
	Sky->SetupAttachment(Root);

	USkyLightComponent* Ambient = CreateDefaultSubobject<USkyLightComponent>(TEXT("Ambient"));
	Ambient->SetupAttachment(Root);
	Ambient->SetMobility(EComponentMobility::Movable);
	Ambient->bRealTimeCapture = true;
	Ambient->Intensity = 1.f;

	UExponentialHeightFogComponent* Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	Fog->SetupAttachment(Root);
	Fog->FogDensity = .006f;
}

void ARCArena::Box(const FVector& Center, const FVector& Size, const FLinearColor& Color, bool bCollide)
{
	ARCGameMode* GM = ARCGameMode::Get(this);
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetMobility(EComponentMobility::Movable);
	C->SetStaticMesh(GM->CubeMesh);
	C->SetMaterial(0, GM->Tint(Color));
	C->SetCollisionProfileName(bCollide ? TEXT("BlockAll") : TEXT("NoCollision"));
	C->SetupAttachment(GetRootComponent());
	C->SetRelativeLocation(Center);
	C->SetRelativeScale3D(Size / 100.f);
	C->RegisterComponent();
	AddInstanceComponent(C);
}

void ARCArena::Build()
{
	using namespace RCGrid;
	const FVector Mid(W * Cell * .5f, H * Cell * .5f, 0.f);
	Box(Mid + FVector(0, 0, -25), FVector(W * Cell, H * Cell, 50), Tile);

	for (const RCGrid::FRect& R : Map.WallRects())
	{
		// Altura variable para romper la silueta; siempre muy por encima del salto.
		const float Height = 420.f + 60.f * ((R.X * 7 + R.Y * 13) % 5);
		const FVector C((R.X + R.W * .5f) * Cell, (R.Y + R.H * .5f) * Cell, 0.f);
		const FVector S(R.W * Cell, R.H * Cell, 0.f);
		Box(C + FVector(0, 0, Height * .5f), S + FVector(0, 0, Height), Sand);
		Box(C + FVector(0, 0, 45), S + FVector(8, 8, 90), SandDark, false);
		Box(C + FVector(0, 0, Height), S + FVector(24, 24, 30), Teal, false);
	}

	for (const RCGrid::FProp& P : RCGrid::Props())
	{
		const FLinearColor Color = P.Kind == 0 ? Wood : P.Kind == 1 ? Metal : Stone;
		Box(FVector(P.X, P.Y, P.Height * .5f), FVector(P.SX, P.SY, P.Height), Color);
		Box(FVector(P.X, P.Y, P.Height - 6), FVector(P.SX + 6, P.SY + 6, 10), Color * .6f, false);
	}

	// Marco pintado en el suelo de cada zona de plante
	for (int32 S = 0; S < 2; ++S)
	{
		const RCGrid::FRect R = Site(S);
		const FVector C = SiteCenter(S);
		const float HX = R.W * Cell * .5f, HY = R.H * Cell * .5f;
		const FLinearColor Color = S == 0 ? MarkA : MarkB;
		for (float Sign : {-1.f, 1.f})
		{
			Box(C + FVector(0, Sign * HY, 1), FVector(HX * 2, 14, 2), Color, false);
			Box(C + FVector(Sign * HX, 0, 1), FVector(14, HY * 2, 2), Color, false);
		}
	}
}

TArray<FVector> ARCArena::FindPath(const FVector& From, const FVector& To) const
{
	TArray<FVector> Out;
	for (const RCGrid::FPoint& P : Map.FindPath({float(From.X), float(From.Y)}, {float(To.X), float(To.Y)}))
	{
		Out.Add(FVector(P.X, P.Y, 0.f));
	}
	return Out;
}

FVector ARCArena::RandomPointNear(const FVector& Around, float Radius) const
{
	for (int32 Try = 0; Try < 24; ++Try)
	{
		const FVector P = Around + FVector(FMath::FRandRange(-Radius, Radius), FMath::FRandRange(-Radius, Radius), 0.f);
		if (P.X > 0 && P.Y > 0 && Map.IsFree(int(P.X / RCGrid::NavCell), int(P.Y / RCGrid::NavCell))) return FVector(P.X, P.Y, 0.f);
	}
	int X = 0, Y = 0;
	return Map.Nearest(Around.X, Around.Y, X, Y) ? FVector((X + .5f) * RCGrid::NavCell, (Y + .5f) * RCGrid::NavCell, 0.f) : Around;
}

FVector ARCArena::SpawnPoint(bool bAttackers, int32 Index) const
{
	return FVector(3250.f + 500.f * (Index % 4), (bAttackers ? 5900.f : 350.f) + 150.f * (Index / 4), 95.f);
}

FVector ARCArena::SiteCenter(int32 S) const
{
	const RCGrid::FRect R = RCGrid::Site(S);
	return FVector((R.X + R.W * .5f) * RCGrid::Cell, (R.Y + R.H * .5f) * RCGrid::Cell, 0.f);
}

int32 ARCArena::SiteAt(const FVector& P) const
{
	return RCGrid::InSite(0, P.X, P.Y) ? 0 : RCGrid::InSite(1, P.X, P.Y) ? 1 : -1;
}

void ARCArena::SetTempBlock(const FVector& C, const FVector2D& Size, bool bBlocked)
{
	Map.AddBlock(C.X, C.Y, Size.X, Size.Y, bBlocked ? 1 : -1);
}

ARCProp::ARCProp()
{
	MeshComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	MeshComp->SetMobility(EComponentMobility::Movable);
	MeshComp->SetCollisionProfileName(TEXT("NoCollision"));
	SetRootComponent(MeshComp);
}

void ARCProp::Setup(UStaticMesh* Mesh, const FVector& Size, const FLinearColor& Color, bool bSolid, float Life)
{
	MeshComp->SetStaticMesh(Mesh);
	MeshComp->SetMaterial(0, ARCGameMode::Get(this)->Tint(Color));
	MeshComp->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
	MeshComp->SetCastShadow(bSolid);
	SetActorScale3D(Size / 100.f);
	if (Life > 0.f) SetLifeSpan(Life);
}
