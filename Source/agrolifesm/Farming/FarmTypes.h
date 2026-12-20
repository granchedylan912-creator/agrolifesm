// Types partagés par le système de champs.

#pragma once

#include "CoreMinimal.h"
#include "Logging/LogMacros.h"
#include "FarmTypes.generated.h"

/** Catégorie de log dédiée au système de ferme */
DECLARE_LOG_CATEGORY_EXTERN(LogFarming, Log, All);

/**
 *  État affichable d'une case, déduit du travail du sol et de la culture.
 *  Cycle normal : Grass -> Plowed -> Seeded -> Growing -> Ready -> (récolte) -> Grass
 */
UENUM(BlueprintType)
enum class ECropCellState : uint8
{
	/** Sol non travaillé (herbe / chaume après récolte) */
	Grass		UMETA(DisplayName = "Herbe"),

	/** Sol labouré, prêt à être semé */
	Plowed		UMETA(DisplayName = "Labouré"),

	/** Graines plantées, germination */
	Seeded		UMETA(DisplayName = "Semé"),

	/** Culture en cours de croissance */
	Growing		UMETA(DisplayName = "En croissance"),

	/** Culture mûre, prête à être récoltée */
	Ready		UMETA(DisplayName = "Prêt à récolter")
};
