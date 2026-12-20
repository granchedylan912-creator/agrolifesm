// Réglages du système de ferme (Project Settings > Game > Farming), enregistrés dans DefaultGame.ini.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "FarmSettings.generated.h"

UCLASS(config = Game, defaultconfig, meta = (DisplayName = "Farming"))
class UFarmSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:

	/** Vitesse du temps de jeu par rapport au temps réel (60 = une minute de jeu par seconde réelle) */
	UPROPERTY(config, EditAnywhere, Category = "Time", meta = (ClampMin = "0"))
	float TimeScale = 1.f;
};
