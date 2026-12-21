// Véhicule agricole à physique Chaos (tracteur, et plus tard moissonneuse, chargeur...).

#pragma once

#include "CoreMinimal.h"
#include "WheeledVehiclePawn.h"
#include "FarmVehicle.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UFarmToolComponent;
class UInputAction;
struct FInputActionValue;

/**
 *  Véhicule conduisible à physique réelle (Chaos Vehicles).
 *  Le modèle, les roues et les réglages de physique se choisissent dans un Blueprint enfant (ex. BP_FarmTractor).
 *
 *  Multijoueur : monter et descendre passent par le serveur ; la conduite est répliquée par Chaos.
 */
UCLASS(Abstract)
class AFarmVehicle : public AWheeledVehiclePawn
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCameraComponent> Camera;

	/** Outil attelé (provisoire, en attendant l'attelage) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UFarmToolComponent> Tool;

public:

	AFarmVehicle();

	// --- Entrées (à choisir dans le Blueprint enfant) ---

	/** Accélérer / freiner-reculer (Y) et tourner (X) : IA_Move */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> MouseLookAction;

	/** Frein à main : IA_Jump (espace) */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> HandbrakeAction;

	/** Descendre : IA_Interact */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> InteractAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> PlowAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> SeedAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> HarvestAction;

	/** Fait monter un pilote (serveur uniquement) : il est caché et son contrôleur prend le véhicule */
	void EnterVehicle(APawn* NewDriver);

	/** Demande au serveur de faire descendre le pilote */
	UFUNCTION(BlueprintCallable, Category = "Vehicle")
	void ExitVehicle();

	/** Vrai si quelqu'un conduit */
	UFUNCTION(BlueprintPure, Category = "Vehicle")
	bool HasDriver() const { return Driver != nullptr; }

protected:

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

private:

	/** Pilote actuel (connu du serveur uniquement) */
	UPROPERTY(Transient)
	TObjectPtr<APawn> Driver;

	UFUNCTION(Server, Reliable)
	void ServerExitVehicle();

	UFUNCTION(Server, Reliable)
	void ServerToggleTool(uint8 ToolType);

	void Move(const FInputActionValue& Value);
	void StopMove(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void StartHandbrake();
	void StopHandbrake();
	void TogglePlow();
	void ToggleSeeder();
	void ToggleHarvester();

	/** Trouve une position libre pour poser le pilote à côté du véhicule */
	FVector FindExitLocation() const;
};
