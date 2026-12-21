// Implémentation de l'outil agricole.

#include "FarmToolComponent.h"
#include "FarmField.h"
#include "CropData.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "DrawDebugHelpers.h"

namespace FarmToolConstants
{
	/** Fréquence de travail : assez rapide pour ne pas sauter de case à vitesse de travail */
	constexpr float WorkInterval = 0.1f;
}

UFarmToolComponent::UFarmToolComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UFarmToolComponent::BeginPlay()
{
	Super::BeginPlay();

	GetWorld()->GetTimerManager().SetTimer(WorkTimerHandle, this, &UFarmToolComponent::DoWork, FarmToolConstants::WorkInterval, true);
}

void UFarmToolComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorld()->GetTimerManager().ClearTimer(WorkTimerHandle);

	Super::EndPlay(EndPlayReason);
}

void UFarmToolComponent::ToggleTool(EFarmToolType Tool)
{
	ActiveTool = (ActiveTool == Tool) ? EFarmToolType::None : Tool;

	if (GEngine)
	{
		const FString Name = StaticEnum<EFarmToolType>()->GetDisplayNameTextByValue(static_cast<int64>(ActiveTool)).ToString();
		GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Cyan, FString::Printf(TEXT("Outil : %s"), *Name));

		if (ActiveTool == EFarmToolType::Seeder && !Crop)
		{
			GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor::Red, TEXT("Semoir : aucune culture choisie"));
		}
	}
}

void UFarmToolComponent::DoWork()
{
	// Les données des champs n'existent de façon fiable que sur le serveur
	if (ActiveTool == EFarmToolType::None || !GetOwner()->HasAuthority())
	{
		return;
	}

	const FVector Location = GetComponentLocation();
	const float Radius = WorkingWidth * 0.5f;

	// Barre rouge qui montre la largeur de travail
	const FVector Side = GetRightVector() * Radius;
	DrawDebugLine(GetWorld(), Location - Side, Location + Side, FColor::Red, false, FarmToolConstants::WorkInterval * 1.5f, 0, 8.f);

	AFarmField* Field = AFarmField::FindFieldAtLocation(this, Location);
	if (!Field)
	{
		return;
	}

	switch (ActiveTool)
	{
	case EFarmToolType::Plow:
		Field->Plow(Location, Radius);
		break;

	case EFarmToolType::Seeder:
		// Sans culture, Seed avertirait 10 fois par seconde : on ne fait rien
		if (Crop)
		{
			Field->Seed(Location, Radius, Crop);
		}
		break;

	case EFarmToolType::Harvester:
		if (const float Amount = Field->Harvest(Location, Radius); Amount > 0.f)
		{
			TotalHarvested += Amount;
			if (GEngine)
			{
				// Clé fixe : le message se met à jour au lieu de s'empiler
				GEngine->AddOnScreenDebugMessage(static_cast<uint64>(GetUniqueID()), 2.f, FColor::Orange, FString::Printf(TEXT("Récolte tracteur : %.1f"), TotalHarvested));
			}
		}
		break;

	default:
		break;
	}
}
