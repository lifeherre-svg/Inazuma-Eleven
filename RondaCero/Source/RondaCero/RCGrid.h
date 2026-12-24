// Mapa y navegación en C++ puro, sin dependencias de Unreal, para poder probarlos aparte
// (ver Tests/grid_test.cpp). Unidades en centímetros; el defensor aparece arriba (Y pequeña).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <queue>
#include <utility>
#include <vector>

namespace RCGrid
{
constexpr int W = 40, H = 32;      // celdas de mapa
constexpr float Cell = 200.f;
constexpr int NW = 80, NH = 64;    // celdas de navegación
constexpr float NavCell = 100.f;
constexpr float AgentRadius = 40.f;

struct FRect { int X, Y, W, H; };
struct FProp { float X, Y, SX, SY, Height; int Kind; }; // centro y tamaño; Kind: 0 madera, 1 metal, 2 piedra
struct FPoint { float X, Y; };

inline const std::vector<FRect>& Rooms()
{
	static const std::vector<FRect> R = {
		{14, 1, 12, 5}, {8, 3, 6, 3}, {26, 3, 6, 3},      // base defensora y salidas
		{2, 6, 11, 9}, {27, 6, 11, 9},                    // zonas A y B
		{17, 6, 6, 20}, {13, 11, 4, 2}, {23, 11, 4, 2},   // medio y conectores
		{3, 15, 3, 10}, {34, 15, 3, 10},                  // largos
		{3, 25, 10, 3}, {27, 25, 10, 3},
		{9, 15, 3, 6}, {28, 15, 3, 6},                    // cortos
		{12, 18, 5, 3}, {23, 18, 5, 3},
		{6, 18, 3, 2}, {31, 18, 3, 2},                    // pasos entre corto y largo
		{13, 26, 14, 5},                                  // base atacante
	};
	return R;
}

inline const std::vector<FProp>& Props()
{
	static const std::vector<FProp> P = {
		// medio
		{4000, 3000, 500, 300, 300, 2}, {3560, 1900, 200, 200, 110, 0}, {4440, 4200, 200, 200, 110, 0},
		// zona A
		{1000, 2050, 300, 200, 220, 0}, {1500, 2500, 200, 200, 110, 0}, {700, 1500, 200, 300, 110, 0},
		{2100, 1700, 200, 200, 220, 1}, {1900, 2650, 200, 200, 110, 0},
		// zona B
		{7000, 2000, 600, 240, 260, 1}, {6300, 2550, 240, 200, 110, 0}, {7300, 1450, 200, 200, 110, 0},
		{5900, 1700, 200, 300, 260, 1}, {6700, 2750, 200, 200, 110, 0},
		// largos y bases
		{700, 3900, 200, 200, 110, 0}, {7300, 4000, 200, 200, 220, 1},
		{4000, 5650, 400, 200, 110, 2}, {4000, 700, 400, 200, 110, 2},
	};
	return P;
}

inline FRect Site(int Index) { return Index == 0 ? FRect{4, 8, 6, 5} : FRect{30, 8, 6, 5}; }

inline bool InSite(int Index, float X, float Y)
{
	const FRect R = Site(Index);
	return X >= R.X * Cell && X <= (R.X + R.W) * Cell && Y >= R.Y * Cell && Y <= (R.Y + R.H) * Cell;
}

class FMap
{
public:
	std::vector<uint8_t> Solid;   // W*H
	std::vector<uint8_t> Blocked; // NW*NH, contador para admitir bloqueos temporales

	FMap() : Solid(W * H, 1), Blocked(NW * NH, 0)
	{
		for (const FRect& R : Rooms())
			for (int Y = R.Y; Y < R.Y + R.H; ++Y)
				for (int X = R.X; X < R.X + R.W; ++X) Solid[Y * W + X] = 0;
		for (int Y = 0; Y < NH; ++Y)
			for (int X = 0; X < NW; ++X)
				if (Solid[(Y / 2) * W + X / 2]) Blocked[Y * NW + X] = 1;
		for (const FProp& P : Props()) AddBlock(P.X, P.Y, P.SX, P.SY, 1);
	}

	// Delta = +1 bloquea y -1 libera el rectángulo, inflado con el radio del agente.
	void AddBlock(float CX, float CY, float SX, float SY, int Delta)
	{
		for (int Y = 0; Y < NH; ++Y)
			for (int X = 0; X < NW; ++X)
			{
				const float PX = (X + .5f) * NavCell, PY = (Y + .5f) * NavCell;
				if (std::fabs(PX - CX) < SX * .5f + AgentRadius && std::fabs(PY - CY) < SY * .5f + AgentRadius)
					Blocked[Y * NW + X] = uint8_t(std::max(0, int(Blocked[Y * NW + X]) + Delta));
			}
	}

	bool IsFree(int X, int Y) const { return X >= 0 && Y >= 0 && X < NW && Y < NH && !Blocked[Y * NW + X]; }

	// Agrupa las celdas macizas en rectángulos para crear pocas piezas de pared.
	std::vector<FRect> WallRects() const
	{
		std::vector<FRect> Out;
		std::vector<uint8_t> Used(W * H, 0);
		auto Free = [&](int X, int Y) { return Solid[Y * W + X] && !Used[Y * W + X]; };
		for (int Y = 0; Y < H; ++Y)
			for (int X = 0; X < W; ++X)
			{
				if (!Free(X, Y)) continue;
				int RW = 1, RH = 1;
				while (X + RW < W && Free(X + RW, Y)) ++RW;
				for (bool bGrow = true; bGrow && Y + RH < H;)
				{
					for (int I = 0; I < RW; ++I) if (!Free(X + I, Y + RH)) { bGrow = false; break; }
					if (bGrow) ++RH;
				}
				for (int J = 0; J < RH; ++J) for (int I = 0; I < RW; ++I) Used[(Y + J) * W + X + I] = 1;
				Out.push_back({X, Y, RW, RH});
			}
		return Out;
	}

	bool Nearest(float PX, float PY, int& OX, int& OY) const
	{
		const int CX = int(std::floor(PX / NavCell)), CY = int(std::floor(PY / NavCell));
		for (int R = 0; R < 8; ++R)
		{
			float Best = 1e30f;
			for (int Y = CY - R; Y <= CY + R; ++Y)
				for (int X = CX - R; X <= CX + R; ++X)
				{
					if (!IsFree(X, Y)) continue;
					const float DX = (X + .5f) * NavCell - PX, DY = (Y + .5f) * NavCell - PY;
					if (DX * DX + DY * DY < Best) { Best = DX * DX + DY * DY; OX = X; OY = Y; }
				}
			if (Best < 1e29f) return true;
		}
		return false;
	}

	bool ClearLine(FPoint A, FPoint B) const
	{
		const float D = std::hypot(B.X - A.X, B.Y - A.Y);
		const int N = std::max(1, int(D / 20.f));
		for (int I = 0; I <= N; ++I)
		{
			const float T = float(I) / N;
			if (!IsFree(int((A.X + (B.X - A.X) * T) / NavCell), int((A.Y + (B.Y - A.Y) * T) / NavCell))) return false;
		}
		return true;
	}

	// A* en 8 direcciones sin cortar esquinas, con suavizado por visibilidad.
	std::vector<FPoint> FindPath(FPoint From, FPoint To) const
	{
		int SX = 0, SY = 0, GX = 0, GY = 0;
		if (!Nearest(From.X, From.Y, SX, SY) || !Nearest(To.X, To.Y, GX, GY)) return {};
		const int Start = SY * NW + SX, Goal = GY * NW + GX;
		std::vector<float> Cost(NW * NH, 1e30f);
		std::vector<int> Parent(NW * NH, -1);
		using FNode = std::pair<float, int>;
		std::priority_queue<FNode, std::vector<FNode>, std::greater<FNode>> Open;
		auto Heur = [&](int I) { return std::hypot(float(I % NW - GX), float(I / NW - GY)); };
		Cost[Start] = 0;
		Open.push({Heur(Start), Start});
		while (!Open.empty())
		{
			const FNode Top = Open.top();
			Open.pop();
			const int I = Top.second;
			if (I == Goal) break;
			if (Top.first > Cost[I] + Heur(I) + 1e-3f) continue;
			const int X = I % NW, Y = I / NW;
			for (int DY = -1; DY <= 1; ++DY)
				for (int DX = -1; DX <= 1; ++DX)
				{
					if ((!DX && !DY) || !IsFree(X + DX, Y + DY)) continue;
					if (DX && DY && (!IsFree(X + DX, Y) || !IsFree(X, Y + DY))) continue;
					const int N = (Y + DY) * NW + X + DX;
					const float C = Cost[I] + (DX && DY ? 1.41421f : 1.f);
					if (C < Cost[N]) { Cost[N] = C; Parent[N] = I; Open.push({C + Heur(N), N}); }
				}
		}
		if (Start != Goal && Parent[Goal] < 0) return {};
		std::vector<FPoint> Raw;
		for (int I = Goal; I >= 0; I = Parent[I]) Raw.push_back({(I % NW + .5f) * NavCell, (I / NW + .5f) * NavCell});
		std::reverse(Raw.begin(), Raw.end());
		std::vector<FPoint> Out;
		for (size_t I = 0; I + 1 < Raw.size();)
		{
			size_t J = Raw.size() - 1;
			while (J > I + 1 && !ClearLine(Raw[I], Raw[J])) --J;
			Out.push_back(Raw[J]);
			I = J;
		}
		if (Out.empty()) Out.push_back(Raw.back());
		return Out;
	}
};
}
