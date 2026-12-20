// Implémentation de l'état compact d'un champ.

#include "FarmFieldState.h"

void FFarmFieldState::Init(FIntPoint InDims)
{
	Dims = FIntPoint(FMath::Max(1, InDims.X), FMath::Max(1, InDims.Y));
	const int32 Count = Dims.X * Dims.Y;

	Soil.Init(static_cast<uint8>(ESoilWork::Unworked), Count);
	Crop.Init(NoCrop, Count);
	SowTime.Init(0, Count);

	const FIntPoint Chunks = GetChunkDims();
	// Révision 1 : un affichage neuf (révision 0) reconstruit tout au premier passage
	ChunkRevision.Init(1, Chunks.X * Chunks.Y);
}

FIntPoint FFarmFieldState::GetChunkDims() const
{
	return FIntPoint(FMath::DivideAndRoundUp(Dims.X, ChunkSize), FMath::DivideAndRoundUp(Dims.Y, ChunkSize));
}

int32 FFarmFieldState::GetChunkOfCell(int32 Cell) const
{
	const int32 X = Cell % Dims.X;
	const int32 Y = Cell / Dims.X;
	return (Y / ChunkSize) * GetChunkDims().X + (X / ChunkSize);
}

float FFarmFieldState::GetGrowthProgress(int32 Cell, double Now, float GrowthDuration) const
{
	if (Crop[Cell] == NoCrop)
	{
		return 0.f;
	}
	return FMath::Clamp(static_cast<float>((Now - SowTime[Cell]) / FMath::Max(0.1f, GrowthDuration)), 0.f, 1.f);
}

ECropCellState FFarmFieldState::GetCellState(int32 Cell, double Now, float GrowthDuration) const
{
	if (Crop[Cell] == NoCrop)
	{
		return GetSoil(Cell) == ESoilWork::Plowed ? ECropCellState::Plowed : ECropCellState::Grass;
	}

	const float Progress = GetGrowthProgress(Cell, Now, GrowthDuration);
	if (Progress >= 1.f)
	{
		return ECropCellState::Ready;
	}
	return Progress < SeededPhase ? ECropCellState::Seeded : ECropCellState::Growing;
}

bool FFarmFieldState::Plow(int32 Cell)
{
	if (GetSoil(Cell) != ESoilWork::Unworked || Crop[Cell] != NoCrop)
	{
		return false;
	}

	Soil[Cell] = static_cast<uint8>(ESoilWork::Plowed);
	MarkChanged(Cell);
	return true;
}

bool FFarmFieldState::Seed(int32 Cell, uint8 CropIndex, double Now)
{
	if (CropIndex == NoCrop || GetSoil(Cell) != ESoilWork::Plowed || Crop[Cell] != NoCrop)
	{
		return false;
	}

	Crop[Cell] = CropIndex;
	SowTime[Cell] = FMath::FloorToInt32(Now);
	MarkChanged(Cell);
	return true;
}

uint8 FFarmFieldState::Harvest(int32 Cell, double Now, float GrowthDuration)
{
	if (Crop[Cell] == NoCrop || GetGrowthProgress(Cell, Now, GrowthDuration) < 1.f)
	{
		return NoCrop;
	}

	const uint8 Harvested = Crop[Cell];
	Crop[Cell] = NoCrop;
	Soil[Cell] = static_cast<uint8>(ESoilWork::Unworked);
	MarkChanged(Cell);
	return Harvested;
}

int32 FFarmFieldState::LocalToCell(const FVector2D& Local, FIntPoint InDims, float CellSize)
{
	const int32 X = FMath::FloorToInt32((Local.X + InDims.X * CellSize * 0.5f) / CellSize);
	const int32 Y = FMath::FloorToInt32((Local.Y + InDims.Y * CellSize * 0.5f) / CellSize);

	if (X < 0 || X >= InDims.X || Y < 0 || Y >= InDims.Y)
	{
		return INDEX_NONE;
	}
	return Y * InDims.X + X;
}
