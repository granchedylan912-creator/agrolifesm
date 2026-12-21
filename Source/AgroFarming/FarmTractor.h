// Tracteur agricole : réglages de physique d'un tracteur d'environ 150 ch / 5 t.

#pragma once

#include "CoreMinimal.h"
#include "ChaosVehicleWheel.h"
#include "FarmVehicle.h"
#include "FarmTractor.generated.h"

/** Roue avant de tracteur : directrice, motrice (4 roues motrices), Ø 1,30 m */
UCLASS()
class UFarmTractorFrontWheel : public UChaosVehicleWheel
{
	GENERATED_BODY()

public:
	UFarmTractorFrontWheel();
};

/** Roue arrière de tracteur : motrice, frein à main, Ø 1,90 m */
UCLASS()
class UFarmTractorRearWheel : public UChaosVehicleWheel
{
	GENERATED_BODY()

public:
	UFarmTractorRearWheel();
};

/**
 *  Tracteur : masse, moteur, boîte et roues d'un tracteur réel.
 *  Le squelette du modèle doit avoir les os Wheel_FL, Wheel_FR, Wheel_RL, Wheel_RR
 *  (c'est le cas du modèle généré par Tools/Blender/generate_tractor.py).
 *  Le modèle et l'animation des roues se choisissent dans le Blueprint enfant.
 */
UCLASS(Abstract)
class AFarmTractor : public AFarmVehicle
{
	GENERATED_BODY()

public:
	AFarmTractor();
};
