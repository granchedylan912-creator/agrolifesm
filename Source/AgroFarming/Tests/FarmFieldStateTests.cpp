// Tests automatiques de l'état compact d'un champ (Session Frontend > Automation, filtre « AgroLifeSM »).

#include "FarmFieldState.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFarmFieldStateGridTest, "AgroLifeSM.Farming.FieldState.Grid",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFarmFieldStateGridTest::RunTest(const FString& Parameters)
{
	// 130 x 70 cases : blocs incomplets en bordure dans les deux directions
	FFarmFieldState State;
	State.Init(FIntPoint(130, 70));

	TestEqual(TEXT("Nombre de cases"), State.NumCells(), 130 * 70);
	TestEqual(TEXT("Blocs en X / Y"), State.GetChunkDims(), FIntPoint(3, 2));
	TestEqual(TEXT("Bloc de la première case"), State.GetChunkOfCell(0), 0);
	TestEqual(TEXT("Bloc de la case (64, 0)"), State.GetChunkOfCell(64), 1);
	TestEqual(TEXT("Bloc de la dernière case"), State.GetChunkOfCell(130 * 70 - 1), 5);

	// Grille de 4 x 2 cases de 100 unités, centrée sur l'origine
	const FIntPoint Dims(4, 2);
	TestEqual(TEXT("Coin bas-gauche"), FFarmFieldState::LocalToCell(FVector2D(-199.f, -99.f), Dims, 100.f), 0);
	TestEqual(TEXT("Centre"), FFarmFieldState::LocalToCell(FVector2D(1.f, 1.f), Dims, 100.f), 1 * 4 + 2);
	TestEqual(TEXT("Coin haut-droit"), FFarmFieldState::LocalToCell(FVector2D(199.f, 99.f), Dims, 100.f), 7);
	TestEqual(TEXT("Hors grille en X"), FFarmFieldState::LocalToCell(FVector2D(201.f, 0.f), Dims, 100.f), INDEX_NONE);
	TestEqual(TEXT("Hors grille en Y"), FFarmFieldState::LocalToCell(FVector2D(0.f, -101.f), Dims, 100.f), INDEX_NONE);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFarmFieldStateCycleTest, "AgroLifeSM.Farming.FieldState.Cycle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFarmFieldStateCycleTest::RunTest(const FString& Parameters)
{
	constexpr float Duration = 100.f;
	constexpr uint8 Wheat = 1;

	FFarmFieldState State;
	State.Init(FIntPoint(10, 10));
	const int32 Cell = 42;
	const uint32 RevisionBefore = State.GetChunkRevision(0);

	// Ordre imposé : pas de semis sur l'herbe, pas de second labour
	TestFalse(TEXT("Semis refusé sur herbe"), State.Seed(Cell, Wheat, 0.0));
	TestTrue(TEXT("Labour"), State.Plow(Cell));
	TestFalse(TEXT("Second labour refusé"), State.Plow(Cell));
	TestEqual(TEXT("État labouré"), State.GetCellState(Cell, 0.0, Duration), ECropCellState::Plowed);
	TestTrue(TEXT("La révision du bloc augmente"), State.GetChunkRevision(0) > RevisionBefore);

	// Pousse calculée depuis la date de semis
	TestTrue(TEXT("Semis"), State.Seed(Cell, Wheat, 1000.0));
	TestEqual(TEXT("Germination"), State.GetCellState(Cell, 1005.0, Duration), ECropCellState::Seeded);
	TestEqual(TEXT("Croissance"), State.GetCellState(Cell, 1050.0, Duration), ECropCellState::Growing);
	TestEqual(TEXT("Progression à mi-chemin"), State.GetGrowthProgress(Cell, 1050.0, Duration), 0.5f);
	TestEqual(TEXT("Récolte refusée avant maturité"), State.Harvest(Cell, 1050.0, Duration), FFarmFieldState::NoCrop);
	TestEqual(TEXT("Mûr"), State.GetCellState(Cell, 1100.0, Duration), ECropCellState::Ready);

	// Récolte : la case redevient de l'herbe et doit être relabourée
	TestEqual(TEXT("Récolte du blé"), State.Harvest(Cell, 1100.0, Duration), Wheat);
	TestEqual(TEXT("Herbe après récolte"), State.GetCellState(Cell, 1100.0, Duration), ECropCellState::Grass);
	TestEqual(TEXT("Seconde récolte vide"), State.Harvest(Cell, 1100.0, Duration), FFarmFieldState::NoCrop);

	// Les autres cases ne bougent pas
	TestEqual(TEXT("Case voisine intacte"), State.GetCellState(Cell + 1, 1100.0, Duration), ECropCellState::Grass);

	return true;
}

#endif
