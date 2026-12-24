#include "RCTypes.h"

namespace RCData
{
const FRCWeaponSpec& Weapon(ERCWeapon W)
{
	//  nombre                precio  daño  cab.  caída       cadencia carg. res. perd. auto  recarga cadera mira  retroc. fov  vel.  cañón
	static const FRCWeaponSpec Specs[] = {
		{TEXT("Alba"),        0,      28.f, 3.0f, 2500.f, .75f, .16f,   12,   36,  1,    false, 1.6f,  1.4f,  .35f, .55f,   70.f, 1.00f, 14.f},
		{TEXT("Avispa"),      1600,   24.f, 2.6f, 1800.f, .75f, .075f,  30,   90,  1,    true,  2.1f,  1.9f,  .80f, .32f,   68.f, 0.98f, 22.f},
		{TEXT("Trueno"),      1850,   16.f, 1.8f, 900.f,  .45f, .70f,   6,    24,  9,    false, 2.6f,  4.2f,  3.2f, 2.2f,   72.f, 0.94f, 38.f},
		{TEXT("Centella"),    2900,   38.f, 3.6f, 4000.f, .90f, .105f,  25,   75,  1,    true,  2.4f,  2.2f,  .28f, .48f,   58.f, 0.92f, 42.f},
		{TEXT("Meridiano"),   4500,   145.f,1.8f, 99999.f,1.0f, 1.35f,  5,    15,  1,    false, 3.3f,  6.0f,  .03f, 3.0f,   24.f, 0.84f, 64.f},
	};
	static_assert(UE_ARRAY_COUNT(Specs) == int32(ERCWeapon::Count), "Falta un arma");
	return Specs[int32(W)];
}

const FRCAgentSpec& Agent(ERCAgent A)
{
	static const FRCAgentSpec Specs[] = {
		{TEXT("Brasa"),  TEXT("Duelista"),    FLinearColor(1.f, .28f, .12f),   {ERCAbility::Dash, ERCAbility::Flash},  {2, 1}},
		{TEXT("Niebla"), TEXT("Controladora"),FLinearColor(.45f, .38f, .95f),  {ERCAbility::Smoke, ERCAbility::Recon}, {2, 1}},
		{TEXT("Raíz"),   TEXT("Centinela"),   FLinearColor(.25f, .75f, .30f),  {ERCAbility::Heal, ERCAbility::Wall},   {1, 1}},
		{TEXT("Eco"),    TEXT("Iniciador"),   FLinearColor(.10f, .72f, .85f),  {ERCAbility::Recon, ERCAbility::Flash}, {1, 2}},
	};
	static_assert(UE_ARRAY_COUNT(Specs) == int32(ERCAgent::Count), "Falta un agente");
	return Specs[int32(A)];
}

const TCHAR* AbilityName(ERCAbility A)
{
	switch (A)
	{
	case ERCAbility::Dash: return TEXT("Impulso");
	case ERCAbility::Flash: return TEXT("Destello");
	case ERCAbility::Smoke: return TEXT("Humo");
	case ERCAbility::Recon: return TEXT("Pulso");
	case ERCAbility::Heal: return TEXT("Cura");
	default: return TEXT("Muro");
	}
}
}
