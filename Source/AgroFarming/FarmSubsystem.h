// Gestionnaire de la ferme pour un monde : heure de jeu, données des champs, liste des cultures.
// Les données vivent ici et non dans les acteurs : un champ déchargé par World Partition ne perd rien.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FarmFieldState.h"
#include "FarmSubsystem.generated.h"

class AFarmField;
class UCropData;

UCLASS()
class UFarmSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** Heure de jeu en secondes depuis le début de la partie */
	UFUNCTION(BlueprintPure, Category = "Farming")
	double GetFarmTime() const { return FarmTime; }

	UFUNCTION(BlueprintPure, Category = "Farming")
	float GetTimeScale() const { return TimeScale; }

	/** Change la vitesse du temps (0 = pause) */
	UFUNCTION(BlueprintCallable, Category = "Farming")
	void SetTimeScale(float NewTimeScale);

	/** Données d'un champ, créées vides au premier appel (ou si sa taille a changé) */
	FFarmFieldState& GetOrCreateFieldState(const FGuid& FieldId, FIntPoint Dims);

	/** Indice compact d'une culture (ajoutée à la liste au premier appel) ; NoCrop si nulle ou liste pleine */
	uint8 GetCropIndex(UCropData* Crop);

	/** Culture correspondant à un indice compact (nullptr pour NoCrop) */
	UCropData* GetCrop(uint8 CropIndex) const;

	void RegisterField(AFarmField* Field);
	void UnregisterField(AFarmField* Field);

	/** Champ chargé contenant une position (nullptr si aucun) */
	AFarmField* FindFieldAtLocation(const FVector& Location) const;

protected:

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:

	double FarmTime = 0.0;
	float TimeScale = 1.f;

	/** Données par identifiant de champ (pointeurs stables même quand la table grandit) */
	TMap<FGuid, TUniquePtr<FFarmFieldState>> FieldStates;

	/** Liste des cultures : l'indice compact N correspond à CropPalette[N - 1] */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UCropData>> CropPalette;

	/** Champs actuellement chargés */
	TArray<TWeakObjectPtr<AFarmField>> LoadedFields;
};
