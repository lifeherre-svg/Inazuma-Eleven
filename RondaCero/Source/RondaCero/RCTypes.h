#pragma once
#include "CoreMinimal.h"
#include "RCTypes.generated.h"

UENUM()
enum class ERCWeapon : uint8 { Pistol, Smg, Shotgun, Rifle, Sniper, Count };

UENUM()
enum class ERCAgent : uint8 { Brasa, Niebla, Raiz, Eco, Count };

UENUM()
enum class ERCAbility : uint8 { Dash, Flash, Smoke, Recon, Heal, Wall };

UENUM()
enum class ERCMode : uint8 { Tactical, Skirmish };

UENUM()
enum class ERCPhase : uint8 { Menu, Buy, Live, PostRound, MatchOver };

UENUM()
enum class ERCSpike : uint8 { None, Carried, Dropped, Planted, Done };

struct FRCWeaponSpec
{
	const TCHAR* Name;
	int32 Price;
	float Damage, HeadMult;
	float FalloffStart, FalloffMult; // cm; multiplicador a partir de esa distancia
	float Interval;                  // segundos entre disparos
	int32 Mag, Reserve, Pellets;
	bool bAuto;
	float ReloadTime;
	float HipSpread, AdsSpread;      // grados
	float Recoil;                    // grados por disparo
	float AdsFov;
	float SpeedMult;
	float BarrelLength;              // cm, para el modelo
};

struct FRCAgentSpec
{
	const TCHAR* Name;
	const TCHAR* Role;
	FLinearColor Color;
	ERCAbility Abilities[2];
	int32 Charges[2];
};

namespace RCData
{
	const FRCWeaponSpec& Weapon(ERCWeapon W);
	const FRCAgentSpec& Agent(ERCAgent A);
	const TCHAR* AbilityName(ERCAbility A);

	constexpr int32 TeamSize = 4;
	constexpr int32 ShieldPrice = 1000;
	constexpr int32 MaxCredits = 9000;
	constexpr int32 RoundsToWin = 5;
	constexpr int32 HalfRounds = 4;
	constexpr int32 SkirmishKills = 40;
	constexpr float BuyTime = 15.f, RoundTime = 100.f, PostTime = 5.f;
	constexpr float PlantTime = 4.f, DefuseTime = 6.f, FuseTime = 40.f;
	constexpr float SkirmishTime = 360.f, RespawnTime = 3.f;
}
