// Prueba del mapa y la navegación sin Unreal:  g++ -std=c++17 -I../Source/RondaCero grid_test.cpp && ./a.out
#include "RCGrid.h"
#include <cstdio>
#include <cstdlib>
using namespace RCGrid;
#define CHECK(c) do { if (!(c)) { std::printf("FALLO linea %d: %s\n", __LINE__, #c); std::exit(1); } } while (0)

int main()
{
	FMap M;
	auto Center = [](FRect R) { return FPoint{(R.X + R.W * .5f) * Cell, (R.Y + R.H * .5f) * Cell}; };
	// Bordes cerrados
	for (int X = 0; X < W; ++X) CHECK(M.Solid[X] && M.Solid[(H - 1) * W + X]);
	for (int Y = 0; Y < H; ++Y) CHECK(M.Solid[Y * W] && M.Solid[Y * W + W - 1]);
	// Las piezas de pared cubren lo macizo exactamente una vez
	std::vector<int> Cover(W * H, 0);
	for (FRect R : M.WallRects()) for (int Y = 0; Y < R.H; ++Y) for (int X = 0; X < R.W; ++X) Cover[(R.Y + Y) * W + R.X + X]++;
	for (int I = 0; I < W * H; ++I) CHECK(Cover[I] == (M.Solid[I] ? 1 : 0));
	// Todas las celdas libres son alcanzables desde la base atacante
	const FPoint Base{4000, 6000};
	int Free = 0;
	for (int Y = 0; Y < NH; ++Y) for (int X = 0; X < NW; ++X) if (M.IsFree(X, Y))
	{
		++Free;
		if ((X + Y) % 5 == 0) CHECK(!M.FindPath(Base, {(X + .5f) * NavCell, (Y + .5f) * NavCell}).empty());
	}
	// Tiempos de llegada equilibrados
	auto Len = [&](FPoint A, FPoint B) { float D = 0; FPoint P = A; for (FPoint Q : M.FindPath(A, B)) { D += std::hypot(Q.X - P.X, Q.Y - P.Y); P = Q; } return D / 100; };
	const FPoint Def{4000, 400};
	for (int S = 0; S < 2; ++S)
	{
		const float A = Len(Base, Center(Site(S))), D = Len(Def, Center(Site(S)));
		std::printf("Zona %c: atacante %.0f m, defensor %.0f m\n", 'A' + S, A, D);
		CHECK(D < A);
	}
	// Una pared temporal desvía la ruta y al retirarla vuelve a la original
	const float L0 = Len(Base, Def);
	M.AddBlock(4000, 3600, 1400, 100, 1);
	const float L1 = Len(Base, Def);
	M.AddBlock(4000, 3600, 1400, 100, -1);
	CHECK(L1 > L0 && std::fabs(Len(Base, Def) - L0) < .01f);
	std::printf("OK: %d celdas transitables, %zu piezas de pared\n", Free, M.WallRects().size());
	for (int Y = 0; Y < NH; Y += 2) { for (int X = 0; X < NW; ++X) std::putchar(M.Solid[Y / 2 * W + X / 2] ? '#' : M.Blocked[Y * NW + X] ? 'o' : (InSite(0, (X + .5f) * 100, (Y + .5f) * 100) || InSite(1, (X + .5f) * 100, (Y + .5f) * 100)) ? ':' : ' '); std::putchar('\n'); }
}
