// Champ cultivable découpé en grille de cases (labour -> semis -> pousse -> récolte).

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

/**
 *  Composants d'instances pour une culture donnée : un ISM par étape de pousse.
 */
USTRUCT()
struct FCropVisualSet
{
	GENERATED_BODY()

	/** Un composant d'instances par étape (même index que UCropData::GrowthStageMeshes) */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> StageComponents;
};

/**
 *  Champ rectangulaire découpé en grille.
 *
 *  Le champ ne connaît ni le joueur ni les véhicules : n'importe quel « outil »
 *  (personnage à pied, charrue, semoir, moissonneuse...) appelle simplement
 *  Plow / Seed / Harvest avec une position et un rayon de travail.
 *
 *  Le rectangle est centré sur l'acteur, orienté selon sa rotation (lacet).
 *  L'échelle de l'acteur est ignorée : utiliser FieldSize pour dimensionner.
 */
UCLASS()
class AFarmField : public AActor
{
	GENERATED_BODY()

	/** Racine de l'acteur */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USceneComponent> Root;

	/** Box de visualisation de la zone du champ (éditeur uniquement, sans collision) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UBoxComponent> FieldBounds;

	/** Instances de sol labouré (optionnel, voir PlowedGroundMesh) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInstancedStaticMeshComponent> PlowedGroundInstances;

public:

	AFarmField();

	// ---------------------------------------------------------------------
	// Réglages
	// ---------------------------------------------------------------------

	/** Taille du champ en unités (X = longueur, Y = largeur). Arrondie au multiple de CellSize. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farm Field", meta = (ClampMin = "1"))
	FVector2D FieldSize = FVector2D(2000.f, 2000.f);

	/** Taille d'une case de la grille, en unités */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farm Field", meta = (ClampMin = "10"))
	float CellSize = 100.f;

	/** Multiplicateur de vitesse de pousse (ex. 60 pour tester rapidement) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm Field|Growth", meta = (ClampMin = "0"))
	float GrowthSpeedMultiplier = 1.f;

	/** Intervalle du timer de mise à jour de la pousse, en secondes */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farm Field|Growth", meta = (ClampMin = "0.05", Units = "s"))
	float GrowthUpdateInterval = 1.f;

	/** Si vrai, chaque case détecte la hauteur du terrain (trace vers le sol) au BeginPlay */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farm Field|Visuals")
	bool bProjectCellsToGround = true;

	/** Hauteur au-dessus / en dessous de l'acteur explorée pour trouver le sol */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farm Field|Visuals", meta = (ClampMin = "0", EditCondition = "bProjectCellsToGround"))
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

	/**
	 *  Mesh optionnel posé sur chaque case travaillée (labourée, semée, en pousse, mûre).
	 *  Prévu pour un plan de 100x100 unités (ex. /Engine/BasicShapes/Plane) : il est mis à l'échelle de CellSize.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farm Field|Visuals")
	TObjectPtr<UStaticMesh> PlowedGroundMesh;

	/** Matériau optionnel du sol labouré (terre) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farm Field|Visuals")
	TObjectPtr<UMaterialInterface> PlowedGroundMaterial;

	/** Affiche un point de couleur par case en jeu (debug) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm Field|Debug")
	bool bDrawDebugCells = false;

	// ---------------------------------------------------------------------
	// API de jeu (utilisée par le joueur aujourd'hui, par les outils du tracteur demain)
	// ---------------------------------------------------------------------

	/** Laboure les cases en herbe dans le rayon. Renvoie le nombre de cases labourées. */
	UFUNCTION(BlueprintCallable, Category = "Farm Field")
	int32 Plow(FVector Location, float Radius);

	/** Sème la culture sur les cases labourées dans le rayon. Renvoie le nombre de cases semées. */
	UFUNCTION(BlueprintCallable, Category = "Farm Field")
	int32 Seed(FVector Location, float Radius, UCropData* Crop);

	/** Récolte les cases mûres dans le rayon. Renvoie la quantité récoltée (somme des rendements). */
	UFUNCTION(BlueprintCallable, Category = "Farm Field")
	float Harvest(FVector Location, float Radius);

	/** État de la case sous une position. bIsInField = faux si la position est hors du champ. */
	UFUNCTION(BlueprintCallable, Category = "Farm Field")
	ECropCellState GetCellStateAt(FVector Location, bool& bIsInField) const;

	/** Données complètes de la case sous une position. Renvoie faux si hors du champ. */
	UFUNCTION(BlueprintCallable, Category = "Farm Field")
	bool GetCellAt(FVector Location, FFarmCell& OutCell) const;

	/** Vrai si la position (projetée à plat) est dans le rectangle du champ */
	UFUNCTION(BlueprintPure, Category = "Farm Field")
	bool IsLocationInField(FVector Location) const;

	/** Change la vitesse de pousse (pratique pour une commande de debug) */
	UFUNCTION(BlueprintCallable, Category = "Farm Field")
	void SetGrowthSpeedMultiplier(float NewMultiplier);

	/** Remet tout le champ en herbe */
	UFUNCTION(BlueprintCallable, Category = "Farm Field")
	void ResetField();

	/** Trouve le champ qui contient une position (nullptr si aucun). Utilisable par n'importe quel outil. */
	UFUNCTION(BlueprintCallable, Category = "Farm Field", meta = (WorldContext = "WorldContextObject"))
	static AFarmField* FindFieldAtLocation(const UObject* WorldContextObject, FVector Location);

	/** Nombre de cases en X et en Y */
	UFUNCTION(BlueprintPure, Category = "Farm Field")
	FIntPoint GetGridDimensions() const { return GridDimensions; }

protected:

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	/** Grille des cases, indexée par Y * GridDimensions.X + X */
	UPROPERTY(Transient)
	TArray<FFarmCell> Cells;

	/** Composants d'instances créés à la volée pour chaque culture rencontrée */
	UPROPERTY(Transient)
	TMap<TObjectPtr<UCropData>, FCropVisualSet> CropVisuals;

	/** Nombre de cases en X / Y */
	FIntPoint GridDimensions = FIntPoint(1, 1);

	/** Vrai si les instances doivent être reconstruites */
	bool bVisualsDirty = false;

	/** Timer de mise à jour de la pousse */
	FTimerHandle GrowthTimerHandle;

	/** Recalcule les dimensions de la grille et la taille de la box */
	void UpdateGridDimensions();

	/** (Re)crée toutes les cases en herbe et détecte le sol */
	void InitializeGrid();

	/** Appelé par le timer : fait avancer la pousse */
	void UpdateGrowth();

	/** Transformée du champ sans échelle (toutes les positions locales en dépendent) */
	FTransform GetFieldTransform() const;

	/** Index de la case sous une position monde, INDEX_NONE si hors du champ */
	int32 GetCellIndexAt(const FVector& WorldLocation) const;

	/** Centre d'une case en espace local (Z = hauteur du sol détectée) */
	FVector GetCellLocalCenter(int32 CellIndex) const;

	/** Appelle Func pour chaque case dont le centre est dans le rayon (et toujours la case sous Location) */
	void ForEachCellInRadius(const FVector& WorldLocation, float Radius, TFunctionRef<void(int32)> Func);

	/** Étape visuelle correspondant à l'état actuel d'une case */
	static int32 ComputeVisualStage(const FFarmCell& Cell);

	/** Met à jour l'étape visuelle d'une case et marque les visuels comme sales si elle change */
	void RefreshCellVisualStage(FFarmCell& Cell);

	/** Récupère (ou crée) les composants d'instances d'une culture */
	FCropVisualSet& GetOrCreateVisualSet(UCropData* Crop);

	/** Reconstruit toutes les instances si nécessaire */
	void RebuildVisualsIfDirty();

	/** Dessine un point de debug par case */
	void DrawDebugCells() const;
};
