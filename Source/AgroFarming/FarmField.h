// Champ cultivable : définit la zone et la grille, et affiche son contenu. Les données sont dans UFarmSubsystem.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FarmTypes.h"
#include "FarmField.generated.h"

class UBoxComponent;
class UInstancedStaticMeshComponent;
class UStaticMesh;
class UMaterialInterface;
class UCropData;
class UFarmSubsystem;
struct FFarmFieldState;

/**
 *  Affichage d'un bloc du champ : un composant d'instances par contenu
 *  (clé 0 = sol labouré, sinon (indice de culture << 8) | étape de pousse).
 */
USTRUCT()
struct FFieldChunkVisual
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TMap<int32, TObjectPtr<UInstancedStaticMeshComponent>> Components;

	/** Hauteur du sol par case du bloc, en espace local (mesurée une fois, au premier contenu) */
	TArray<float> GroundZ;

	/** Révision des données déjà affichée */
	uint32 RenderedRevision = 0;

	/** Heure de jeu à laquelle une plante du bloc change d'étape */
	double NextStageTime = TNumericLimits<double>::Max();
};

/**
 *  Champ rectangulaire découpé en grille.
 *
 *  Le champ ne connaît ni le joueur ni les véhicules : n'importe quel outil
 *  appelle Plow / Seed / Harvest avec une position et un rayon de travail.
 *
 *  Le rectangle est centré sur l'acteur, orienté selon sa rotation (lacet).
 *  L'échelle de l'acteur est ignorée : utiliser FieldSize pour dimensionner.
 */
UCLASS()
class AFarmField : public AActor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USceneComponent> Root;

	/** Box de visualisation de la zone du champ (éditeur uniquement, sans collision) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UBoxComponent> FieldBounds;

public:

	AFarmField();

	// ---------------------------------------------------------------------
	// Réglages
	// ---------------------------------------------------------------------

	/** Identifiant stable du champ (sauvegarde, rechargement World Partition). Généré automatiquement. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farm Field")
	FGuid FieldId;

	/** Taille du champ en unités (X = longueur, Y = largeur). Arrondie au multiple de CellSize. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farm Field", meta = (ClampMin = "1"))
	FVector2D FieldSize = FVector2D(2000.f, 2000.f);

	/** Taille d'une case de la grille, en unités */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farm Field", meta = (ClampMin = "10"))
	float CellSize = 100.f;

	/** Hauteur au-dessus / en dessous de l'acteur explorée pour trouver le sol */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farm Field|Visuals", meta = (ClampMin = "0"))
	float GroundTraceHalfHeight = 2000.f;

	/** Rotation aléatoire (lacet) des plantes pour casser l'effet de grille */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farm Field|Visuals")
	bool bRandomPlantYaw = true;

	/** Variation d'échelle aléatoire des plantes (min / max) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farm Field|Visuals")
	FVector2D PlantScaleRange = FVector2D(0.9f, 1.1f);

	/** Distance à partir de laquelle les plantes disparaissent (0 = jamais) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farm Field|Visuals", meta = (ClampMin = "0"))
	float PlantCullDistance = 0.f;

	/** Mesh optionnel posé sur chaque case travaillée, prévu pour un plan de 100x100 unités (ex. /Engine/BasicShapes/Plane) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farm Field|Visuals")
	TObjectPtr<UStaticMesh> PlowedGroundMesh;

	/** Matériau optionnel du sol labouré */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farm Field|Visuals")
	TObjectPtr<UMaterialInterface> PlowedGroundMaterial;

	/** Affiche un point de couleur par case en jeu (debug) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm Field|Debug")
	bool bDrawDebugCells = false;

	// ---------------------------------------------------------------------
	// API de jeu (joueur à pied, outils du tracteur)
	// ---------------------------------------------------------------------

	/** Laboure les cases non travaillées dans le rayon. Renvoie le nombre de cases labourées. */
	UFUNCTION(BlueprintCallable, Category = "Farm Field")
	int32 Plow(FVector Location, float Radius);

	/** Sème la culture sur les cases labourées dans le rayon. Renvoie le nombre de cases semées. */
	UFUNCTION(BlueprintCallable, Category = "Farm Field")
	int32 Seed(FVector Location, float Radius, UCropData* Crop);

	/** Récolte les cases mûres dans le rayon. Renvoie la quantité récoltée. */
	UFUNCTION(BlueprintCallable, Category = "Farm Field")
	float Harvest(FVector Location, float Radius);

	/** État de la case sous une position. bIsInField = faux si la position est hors du champ. */
	UFUNCTION(BlueprintCallable, Category = "Farm Field")
	ECropCellState GetCellStateAt(FVector Location, bool& bIsInField) const;

	/** Vrai si la position (projetée à plat) est dans le rectangle du champ */
	UFUNCTION(BlueprintPure, Category = "Farm Field")
	bool IsLocationInField(FVector Location) const;

	/** Mesure de performances : laboure et sème toutes les cases, reconstruit tout l'affichage et écrit les temps dans le journal */
	void RunBenchmark(UCropData* Crop);

	/** Trouve le champ chargé qui contient une position (nullptr si aucun). Utilisable par n'importe quel outil. */
	UFUNCTION(BlueprintCallable, Category = "Farm Field", meta = (WorldContext = "WorldContextObject"))
	static AFarmField* FindFieldAtLocation(const UObject* WorldContextObject, FVector Location);

protected:

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void PostDuplicate(EDuplicateMode::Type DuplicateMode) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	/** Affichage de chaque bloc */
	UPROPERTY(Transient)
	TArray<FFieldChunkVisual> ChunkVisuals;

	UPROPERTY(Transient)
	TObjectPtr<UFarmSubsystem> Farm;

	/** Données du champ, possédées par le sous-système (valide entre BeginPlay et EndPlay) */
	FFarmFieldState* State = nullptr;

	/** Nombre de cases en X / Y */
	FIntPoint GridDimensions = FIntPoint(1, 1);

	FTimerHandle VisualTimerHandle;

	/** Recalcule les dimensions de la grille et la taille de la box */
	void UpdateGridDimensions();

	/** Transformée du champ sans échelle */
	FTransform GetFieldTransform() const;

	/** Index de la case sous une position monde, INDEX_NONE si hors du champ */
	int32 GetCellIndexAt(const FVector& WorldLocation) const;

	/** Centre d'une case en espace local (Z = 0) */
	FVector GetCellLocalCenter(int32 CellIndex) const;

	/** Appelle Func pour chaque case dont le centre est dans le rayon (et toujours la case sous Location) */
	void ForEachCellInRadius(const FVector& WorldLocation, float Radius, TFunctionRef<void(int32)> Func) const;

	/** Durée de pousse de la culture d'une case */
	float GetCellGrowthDuration(int32 Cell) const;

	/**
	 *  Reconstruit l'affichage des blocs modifiés, puis de ceux dont une plante change d'étape,
	 *  en s'arrêtant après BudgetMs (au moins un bloc par appel). Le reste est traité aux passages suivants.
	 */
	void RefreshVisuals(double BudgetMs);

	/** Reconstruit l'affichage d'un bloc */
	void RebuildChunk(int32 Chunk);

	/** Mesure la hauteur du sol de chaque case d'un bloc */
	void SampleChunkGround(int32 Chunk, FFieldChunkVisual& Visual) const;

	/** Composant d'instances d'un bloc pour une clé de contenu (créé au besoin) */
	UInstancedStaticMeshComponent* GetOrCreateChunkComponent(FFieldChunkVisual& Visual, int32 Key, UStaticMesh* Mesh);

	/** Étape visuelle (0 .. NumStages-1) pour une progression ; la dernière étape est réservée à la maturité */
	static int32 ComputeVisualStage(float Progress, int32 NumStages);

	/** Dessine un point de debug par case travaillée */
	void DrawDebugCells() const;
};
