// Implémentation du composant d'interaction avec les champs.

#include "FarmInteractionComponent.h"
#include "FarmField.h"
#include "CropData.h"
#include "FarmVehicle.h"
#include "FarmSubsystem.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "DrawDebugHelpers.h"

UFarmInteractionComponent::UFarmInteractionComponent()
{
	// Aucune logique par frame : tout est déclenché par les touches
	PrimaryComponentTick.bCanEverTick = false;

	// Nécessaire pour envoyer des demandes au serveur (monter dans un véhicule)
	SetIsReplicatedByDefault(true);
}

AFarmField* UFarmInteractionComponent::FindTargetField(FVector& OutGroundLocation) const
{
	const AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	if (!Owner || !World)
	{
		OutGroundLocation = FVector::ZeroVector;
		return nullptr;
	}

	// Point visé : devant le personnage, sur le plan horizontal
	FVector Forward = Owner->GetActorForwardVector();
	Forward.Z = 0.f;
	Forward = Forward.GetSafeNormal();

	const FVector TargetPoint = Owner->GetActorLocation() + Forward * InteractionDistance;
	const FVector Start = TargetPoint + FVector::UpVector * TraceStartHeight;
	const FVector End = TargetPoint - FVector::UpVector * TraceDepth;

	// Trace uniquement contre le décor statique (terrain, sol) en ignorant le propriétaire
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(FarmInteractionTrace), false, Owner);
	const FCollisionObjectQueryParams ObjectParams(ECC_WorldStatic);

	FHitResult Hit;
	const bool bHit = World->LineTraceSingleByObjectType(Hit, Start, End, ObjectParams, QueryParams);

	// Sans impact (ex. pas de collision au sol), on garde le point visé : le champ ne regarde que X/Y
	OutGroundLocation = bHit ? Hit.ImpactPoint : TargetPoint;

	if (bDrawDebug)
	{
		DrawDebugLine(World, Start, OutGroundLocation, bHit ? FColor::Green : FColor::Red, false, 1.f, 0, 1.5f);
	}

	return AFarmField::FindFieldAtLocation(this, OutGroundLocation);
}

int32 UFarmInteractionComponent::PlowInFront()
{
	FVector GroundLocation;
	AFarmField* Field = FindTargetField(GroundLocation);
	DrawWorkArea(GroundLocation, Field != nullptr);

	if (!Field)
	{
		ShowMessage(TEXT("Labour : aucun champ devant"), FColor::Red);
		return 0;
	}

	const int32 NumCells = Field->Plow(GroundLocation, InteractionRadius);
	ShowMessage(FString::Printf(TEXT("Labour : %d case(s)"), NumCells), FColor(200, 140, 60));
	return NumCells;
}

int32 UFarmInteractionComponent::SeedInFront()
{
	if (!SelectedCrop)
	{
		ShowMessage(TEXT("Semis : aucune culture sélectionnée"), FColor::Red);
		return 0;
	}

	FVector GroundLocation;
	AFarmField* Field = FindTargetField(GroundLocation);
	DrawWorkArea(GroundLocation, Field != nullptr);

	if (!Field)
	{
		ShowMessage(TEXT("Semis : aucun champ devant"), FColor::Red);
		return 0;
	}

	const int32 NumCells = Field->Seed(GroundLocation, InteractionRadius, SelectedCrop);
	ShowMessage(FString::Printf(TEXT("Semis (%s) : %d case(s)"), *SelectedCrop->DisplayName.ToString(), NumCells), FColor::Yellow);
	return NumCells;
}

float UFarmInteractionComponent::HarvestInFront()
{
	FVector GroundLocation;
	AFarmField* Field = FindTargetField(GroundLocation);
	DrawWorkArea(GroundLocation, Field != nullptr);

	if (!Field)
	{
		ShowMessage(TEXT("Récolte : aucun champ devant"), FColor::Red);
		return 0.f;
	}

	const float Amount = Field->Harvest(GroundLocation, InteractionRadius);
	if (Amount <= 0.f)
	{
		// Explique pourquoi rien n'a été récolté
		bool bInField = false;
		const ECropCellState CellState = Field->GetCellStateAt(GroundLocation, bInField);
		const UFarmSubsystem* Farm = GetWorld()->GetSubsystem<UFarmSubsystem>();
		ShowMessage(FString::Printf(TEXT("Récolte : rien de mûr ici (état : %s, heure de jeu : %.0f s)"),
			*StaticEnum<ECropCellState>()->GetDisplayNameTextByValue(static_cast<int64>(CellState)).ToString(),
			Farm ? Farm->GetFarmTime() : 0.0), FColor::Orange);
		return 0.f;
	}

	TotalHarvested += Amount;
	ShowMessage(FString::Printf(TEXT("Récolte : %.1f (total %.1f)"), Amount, TotalHarvested), FColor::Orange);
	return Amount;
}

bool UFarmInteractionComponent::EnterNearbyTractor()
{
	APawn* OwnerPawn = Cast<APawn>(GetOwner());
	if (!OwnerPawn)
	{
		return false;
	}

	if (!OwnerPawn->HasAuthority())
	{
		ServerEnterNearbyTractor();
		return true;
	}

	// Véhicule libre le plus proche dans la distance autorisée
	AFarmVehicle* Closest = nullptr;
	float ClosestDistSq = FMath::Square(EnterTractorDistance);
	for (TActorIterator<AFarmVehicle> It(GetWorld()); It; ++It)
	{
		const float DistSq = FVector::DistSquared(It->GetActorLocation(), OwnerPawn->GetActorLocation());
		if (!It->HasDriver() && DistSq <= ClosestDistSq)
		{
			Closest = *It;
			ClosestDistSq = DistSq;
		}
	}

	if (!Closest)
	{
		ShowMessage(TEXT("Aucun véhicule libre à proximité"), FColor::Red);
		return false;
	}

	Closest->EnterVehicle(OwnerPawn);
	return true;
}

void UFarmInteractionComponent::ServerEnterNearbyTractor_Implementation()
{
	EnterNearbyTractor();
}

void UFarmInteractionComponent::SelectNextCrop()
{
	if (AvailableCrops.IsEmpty())
	{
		ShowMessage(TEXT("Aucune culture dans AvailableCrops"), FColor::Red);
		return;
	}

	// Culture suivante (ou la première si la sélection actuelle n'est pas dans la liste)
	const int32 CurrentIndex = AvailableCrops.IndexOfByKey(SelectedCrop);
	const int32 NextIndex = (CurrentIndex + 1) % AvailableCrops.Num();
	SetSelectedCrop(AvailableCrops[NextIndex]);
}

void UFarmInteractionComponent::SetSelectedCrop(UCropData* NewCrop)
{
	SelectedCrop = NewCrop;
	ShowMessage(FString::Printf(TEXT("Culture sélectionnée : %s"), NewCrop ? *NewCrop->DisplayName.ToString() : TEXT("aucune")), FColor::Cyan);
}

ECropCellState UFarmInteractionComponent::GetTargetCellState(bool& bIsOnField) const
{
	FVector GroundLocation;
	const AFarmField* Field = FindTargetField(GroundLocation);
	if (!Field)
	{
		bIsOnField = false;
		return ECropCellState::Grass;
	}

	return Field->GetCellStateAt(GroundLocation, bIsOnField);
}

void UFarmInteractionComponent::ShowMessage(const FString& Message, const FColor& Color) const
{
	UE_LOG(LogFarming, Log, TEXT("%s"), *Message);

	if (bShowDebugMessages && GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.f, Color, Message);
	}
}

void UFarmInteractionComponent::DrawWorkArea(const FVector& GroundLocation, bool bOnField) const
{
	if (bDrawDebug && GetWorld())
	{
		DrawDebugCircle(GetWorld(), GroundLocation + FVector(0.f, 0.f, 5.f), FMath::Max(InteractionRadius, 10.f), 32,
			bOnField ? FColor::Green : FColor::Red, false, 1.f, 0, 2.f, FVector(1.f, 0.f, 0.f), FVector(0.f, 1.f, 0.f), false);
	}
}
