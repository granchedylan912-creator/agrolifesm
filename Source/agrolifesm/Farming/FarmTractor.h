// Tracteur conduisible portant un outil agricole.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "FarmTractor.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class USpringArmComponent;
class UCameraComponent;
class UFarmToolComponent;
class UInputAction;
struct FInputActionValue;

/**
 *  Tracteur simple : conduite arcade (modèle « vélo »), suit le relief, porte un UFarmToolComponent.
 *  shortcut: pas de physique de véhicule (Chaos Vehicles) ni d'inclinaison sur les pentes, à remplacer quand on aura un vrai modèle de tracteur.
 *
 *  Le joueur monte avec UFarmInteractionComponent::EnterNearbyTractor et descend avec InteractAction.
 */
UCLASS()
class AFarmTractor : public APawn
{
	GENERATED_BODY()

	/** Collision de la carrosserie (racine) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UBoxComponent> Body;

	/** Apparence (bloc provisoire par défaut) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCameraComponent> Camera;

	/** Outil attelé à l'arrière */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UFarmToolComponent> Tool;

public:

	AFarmTractor();

	// --- Conduite ---

	/** Vitesse max en marche avant (unités/s ; 1100 ≈ 40 km/h) */
	UPROPERTY(EditAnywhere, Category = "Tractor", meta = (ClampMin = "0"))
	float MaxSpeed = 1100.f;

	/** Vitesse max en marche arrière */
	UPROPERTY(EditAnywhere, Category = "Tractor", meta = (ClampMin = "0"))
	float MaxReverseSpeed = 400.f;

	/** Accélération et freinage (unités/s²) */
	UPROPERTY(EditAnywhere, Category = "Tractor", meta = (ClampMin = "0"))
	float Acceleration = 600.f;

	/** Empattement : plus il est grand, plus le tracteur tourne large */
	UPROPERTY(EditAnywhere, Category = "Tractor", meta = (ClampMin = "10"))
	float Wheelbase = 250.f;

	/** Braquage max des roues avant (degrés) */
	UPROPERTY(EditAnywhere, Category = "Tractor", meta = (ClampMin = "1", ClampMax = "60"))
	float MaxSteerAngle = 35.f;

	// --- Entrées (Move / Look / F G H sont préremplies avec les assets du projet) ---

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> MouseLookAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> PlowAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> SeedAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> HarvestAction;

	/** Touche pour descendre du tracteur (à renseigner : IA_Interact) */
	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> InteractAction;

	/** Fait monter un pilote : il est caché et le joueur contrôle le tracteur */
	UFUNCTION(BlueprintCallable, Category = "Tractor")
	void EnterVehicle(APawn* NewDriver);

	/** Fait descendre le pilote à côté du tracteur */
	UFUNCTION(BlueprintCallable, Category = "Tractor")
	void ExitVehicle();

protected:

	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

private:

	/** Pilote actuel (nullptr si personne) */
	UPROPERTY(Transient)
	TObjectPtr<APawn> Driver;

	float ThrottleInput = 0.f;
	float SteerInput = 0.f;
	float CurrentSpeed = 0.f;

	void Move(const FInputActionValue& Value);
	void StopMove(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void TogglePlow();
	void ToggleSeeder();
	void ToggleHarvester();

	/** Pose le tracteur sur le sol sous sa position actuelle */
	void SnapToGround();
};
