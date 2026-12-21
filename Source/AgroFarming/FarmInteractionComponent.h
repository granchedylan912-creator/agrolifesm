// Composant permettant au personnage à pied de travailler un champ (labour, semis, récolte).

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FarmTypes.h"
#include "FarmInteractionComponent.generated.h"

class AFarmField;
class UCropData;

/**
 *  À ajouter au personnage du joueur.
 *  Trace vers le sol devant le propriétaire, trouve le AFarmField à cet endroit
 *  et appelle Plow / Seed / Harvest avec InteractionRadius comme largeur de travail.
 *  Les fonctions « ...InFront » sont faites pour être liées à des Input Actions en Blueprint.
 */
UCLASS(ClassGroup = (Farming), meta = (BlueprintSpawnableComponent))
class UFarmInteractionComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UFarmInteractionComponent();

	// ---------------------------------------------------------------------
	// Réglages
	// ---------------------------------------------------------------------

	/** Culture utilisée par SeedInFront */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farming")
	TObjectPtr<UCropData> SelectedCrop;

	/** Cultures disponibles pour SelectNextCrop (optionnel) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farming")
	TArray<TObjectPtr<UCropData>> AvailableCrops;

	/** Distance devant le personnage où l'on travaille le sol */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farming", meta = (ClampMin = "0"))
	float InteractionDistance = 150.f;

	/** Rayon de travail (équivalent de la largeur d'outil) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farming", meta = (ClampMin = "0"))
	float InteractionRadius = 100.f;

	/** Hauteur de départ de la trace au-dessus du point visé */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farming|Trace", meta = (ClampMin = "0"))
	float TraceStartHeight = 100.f;

	/** Profondeur de la trace sous le point visé */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farming|Trace", meta = (ClampMin = "0"))
	float TraceDepth = 500.f;

	/** Dessine la trace et la zone de travail */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farming|Debug")
	bool bDrawDebug = true;

	/** Affiche le résultat de chaque action à l'écran */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farming|Debug")
	bool bShowDebugMessages = true;

	/** Total récolté depuis le début de la partie (en attendant un vrai inventaire) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	float TotalHarvested = 0.f;

	// ---------------------------------------------------------------------
	// Actions (à lier aux touches)
	// ---------------------------------------------------------------------

	/** Laboure devant le personnage. Renvoie le nombre de cases labourées. */
	UFUNCTION(BlueprintCallable, Category = "Farming")
	int32 PlowInFront();

	/** Sème SelectedCrop devant le personnage. Renvoie le nombre de cases semées. */
	UFUNCTION(BlueprintCallable, Category = "Farming")
	int32 SeedInFront();

	/** Récolte devant le personnage. Renvoie la quantité récoltée. */
	UFUNCTION(BlueprintCallable, Category = "Farming")
	float HarvestInFront();

	/**
	 *  Monte dans le véhicule le plus proche (à moins de EnterTractorDistance).
	 *  Côté client, envoie la demande au serveur et renvoie vrai ; côté serveur, renvoie vrai si on est monté.
	 */
	UFUNCTION(BlueprintCallable, Category = "Farming")
	bool EnterNearbyTractor();

	/** Distance max pour monter dans un véhicule */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Farming", meta = (ClampMin = "0"))
	float EnterTractorDistance = 400.f;

	/** Passe à la culture suivante de AvailableCrops */
	UFUNCTION(BlueprintCallable, Category = "Farming")
	void SelectNextCrop();

	/** Change la culture sélectionnée */
	UFUNCTION(BlueprintCallable, Category = "Farming")
	void SetSelectedCrop(UCropData* NewCrop);

	/** Point du sol visé devant le personnage et champ correspondant (nullptr si hors champ) */
	UFUNCTION(BlueprintCallable, Category = "Farming")
	AFarmField* FindTargetField(FVector& OutGroundLocation) const;

	/** État de la case visée. bIsOnField = faux si aucun champ devant. */
	UFUNCTION(BlueprintCallable, Category = "Farming")
	ECropCellState GetTargetCellState(bool& bIsOnField) const;

private:

	/** Demande de montée envoyée au serveur, qui vérifie lui-même la distance */
	UFUNCTION(Server, Reliable)
	void ServerEnterNearbyTractor();

	/** Affiche un message de debug (écran + log) */
	void ShowMessage(const FString& Message, const FColor& Color) const;

	/** Dessine la zone de travail */
	void DrawWorkArea(const FVector& GroundLocation, bool bOnField) const;
};
