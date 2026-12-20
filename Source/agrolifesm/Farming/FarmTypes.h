// Types partagés par le système de champs (états de case, données de case, log).

#pragma once

#include "CoreMinimal.h"
#include "Logging/LogMacros.h"
#include "FarmTypes.generated.h"

class UCropData;

/** Catégorie de log dédiée au système de ferme */
DECLARE_LOG_CATEGORY_EXTERN(LogFarming, Log, All);

/**
 *  État d'une case du champ.
 *  Cycle normal : Grass -> Plowed -> Seeded -> Growing -> Ready -> (récolte) -> Grass
 */
UENUM(BlueprintType)
enum class ECropCellState : uint8
{
	/** Sol non travaillé (herbe / chaume après récolte) */
	Grass		UMETA(DisplayName = "Herbe"),

	/** Sol labouré, prêt à être semé */
	Plowed		UMETA(DisplayName = "Labouré"),

	/** Graines plantées, la pousse n'a pas encore commencé */
	Seeded		UMETA(DisplayName = "Semé"),

	/** Culture en cours de croissance */
	Growing		UMETA(DisplayName = "En croissance"),

	/** Culture mûre, prête à être récoltée */
	Ready		UMETA(DisplayName = "Prêt à récolter")
};

/**
 *  Données d'une case de la grille du champ.
 */
USTRUCT(BlueprintType)
struct FFarmCell
{
	GENERATED_BODY()

	/** État actuel de la case */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	ECropCellState State = ECropCellState::Grass;

	/** Culture plantée (nullptr si rien n'est semé) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	TObjectPtr<UCropData> Crop = nullptr;

	/** Progression de la pousse, de 0 (semé) à 1 (mûr) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	float GrowthProgress = 0.f;

	/** Étape visuelle affichée actuellement (-1 = aucune plante). Usage interne. */
	int32 VisualStage = INDEX_NONE;

	/** Hauteur du sol sous le centre de la case, en espace local du champ. Usage interne. */
	float GroundZ = 0.f;
};
