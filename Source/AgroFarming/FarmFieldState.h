// Données d'un champ, compactes et découpées en blocs. Aucun UObject : rien à parcourir pour le ramasse-miettes,
// facile à sauvegarder et, plus tard, à répliquer bloc par bloc.

#pragma once

#include "CoreMinimal.h"
#include "FarmTypes.h"

/** Travail du sol d'une case, indépendant de la culture */
enum class ESoilWork : uint8
{
	Unworked = 0,
	Plowed = 1
};

/**
 *  État de toutes les cases d'un champ (6 octets par case).
 *  Les cases sont rangées ligne par ligne (index = Y * Dims.X + X) et groupées en blocs de ChunkSize x ChunkSize ;
 *  chaque modification incrémente la révision de son bloc, ce qui permet de ne retraiter que les blocs changés.
 *  La pousse n'est pas stockée : elle se calcule à partir de la date de semis et de l'heure de jeu.
 */
struct FFarmFieldState
{
	/** Côté d'un bloc, en cases */
	static constexpr int32 ChunkSize = 64;

	/** Indice de culture signifiant « rien de planté » */
	static constexpr uint8 NoCrop = 0;

	/** Part de la pousse considérée comme simple germination (état Seeded) */
	static constexpr float SeededPhase = 0.1f;

	/** (Re)crée un champ vide de Dims cases */
	void Init(FIntPoint InDims);

	FIntPoint GetDims() const { return Dims; }
	int32 NumCells() const { return Soil.Num(); }

	/** Nombre de blocs en X et en Y */
	FIntPoint GetChunkDims() const;
	int32 NumChunks() const { return ChunkRevision.Num(); }
	int32 GetChunkOfCell(int32 Cell) const;
	uint32 GetChunkRevision(int32 Chunk) const { return ChunkRevision[Chunk]; }

	ESoilWork GetSoil(int32 Cell) const { return static_cast<ESoilWork>(Soil[Cell]); }
	uint8 GetCrop(int32 Cell) const { return Crop[Cell]; }
	int32 GetSowTime(int32 Cell) const { return SowTime[Cell]; }

	/** Progression de 0 à 1 d'une case semée */
	float GetGrowthProgress(int32 Cell, double Now, float GrowthDuration) const;

	/** État affichable (Grass, Plowed, Seeded, Growing, Ready) */
	ECropCellState GetCellState(int32 Cell, double Now, float GrowthDuration) const;

	/** Laboure une case non travaillée et vide. Renvoie vrai si elle a changé. */
	bool Plow(int32 Cell);

	/** Sème une case labourée et vide. Renvoie vrai si elle a changé. */
	bool Seed(int32 Cell, uint8 CropIndex, double Now);

	/** Récolte une case mûre : elle redevient non travaillée. Renvoie la culture récoltée, ou NoCrop. */
	uint8 Harvest(int32 Cell, double Now, float GrowthDuration);

	/** Case contenant un point local (origine au centre de la grille), INDEX_NONE si hors grille */
	static int32 LocalToCell(const FVector2D& Local, FIntPoint Dims, float CellSize);

private:

	FIntPoint Dims = FIntPoint::ZeroValue;

	TArray<uint8> Soil;
	TArray<uint8> Crop;

	/** Date de semis en secondes de jeu (int32 : 68 ans de jeu, à la seconde près) */
	TArray<int32> SowTime;

	TArray<uint32> ChunkRevision;

	void MarkChanged(int32 Cell) { ++ChunkRevision[GetChunkOfCell(Cell)]; }
};
