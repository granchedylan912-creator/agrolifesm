// Outil agricole (charrue, semoir, moissonneuse) : travaille le champ sous lui pendant qu'il est abaissé.

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "FarmToolComponent.generated.h"

class UCropData;

/** Type d'outil actif */
UENUM(BlueprintType)
enum class EFarmToolType : uint8
{
	None		UMETA(DisplayName = "Aucun (relevé)"),
	Plow		UMETA(DisplayName = "Charrue"),
	Seeder		UMETA(DisplayName = "Semoir"),
	Harvester	UMETA(DisplayName = "Moissonneuse")
};

/**
 *  Point de travail d'un outil, placé derrière le véhicule.
 *  Tant qu'un outil est actif, appelle régulièrement Plow / Seed / Harvest du champ
 *  situé sous lui avec WorkingWidth / 2 comme rayon : en roulant, il trace une bande de cette largeur.
 */
UCLASS(ClassGroup = (Farming), meta = (BlueprintSpawnableComponent))
class UFarmToolComponent : public USceneComponent
{
	GENERATED_BODY()

public:

	UFarmToolComponent();

	/** Outil actif (None = relevé, ne travaille pas) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farm Tool")
	EFarmToolType ActiveTool = EFarmToolType::None;

	/** Largeur de travail en unités (300 = 3 m) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm Tool", meta = (ClampMin = "10"))
	float WorkingWidth = 300.f;

	/** Culture semée par le semoir */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farm Tool")
	TObjectPtr<UCropData> Crop;

	/** Total récolté par la moissonneuse */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farm Tool")
	float TotalHarvested = 0.f;

	/** Active cet outil, ou le relève s'il était déjà actif */
	UFUNCTION(BlueprintCallable, Category = "Farm Tool")
	void ToggleTool(EFarmToolType Tool);

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	FTimerHandle WorkTimerHandle;

	/** Appelé par le timer : travaille le champ sous l'outil */
	void DoWork();
};
