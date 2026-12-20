// Définition d'une culture (blé, orge, maïs...) sous forme de Data Asset.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "CropData.generated.h"

class UStaticMesh;

/**
 *  Décrit une culture : son nom, son apparence à chaque étape de pousse,
 *  sa durée de croissance et son rendement.
 *  Créer un Data Asset par culture dans l'éditeur (ex. "DA_Ble").
 */
UCLASS(BlueprintType)
class UCropData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:

	/** Nom affiché dans l'interface (ex. "Blé") */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Crop")
	FText DisplayName;

	/**
	 *  Meshes par étape de pousse, de la plus jeune à la plus mûre.
	 *  Le dernier élément est affiché quand la culture est prête à être récoltée.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Crop")
	TArray<TObjectPtr<UStaticMesh>> GrowthStageMeshes;

	/** Durée totale de croissance, en secondes de jeu (avant multiplicateur de vitesse) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Crop", meta = (ClampMin = "0.1", ForceUnits = "s"))
	float GrowthDuration = 600.f;

	/** Quantité récoltée par case mûre (unité libre : litres, kg...) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Crop", meta = (ClampMin = "0"))
	float YieldPerCell = 10.f;

	/** Nombre d'étapes de pousse visibles */
	UFUNCTION(BlueprintPure, Category = "Crop")
	int32 GetNumGrowthStages() const { return GrowthStageMeshes.Num(); }
};
