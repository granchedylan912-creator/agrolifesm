// Implémentation du véhicule agricole à physique Chaos.

#include "FarmVehicle.h"
#include "FarmToolComponent.h"
#include "FarmInteractionComponent.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Camera/CameraComponent.h"
#include "EnhancedInputComponent.h"
#include "InputActionValue.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

namespace FarmVehicleConstants
{
	/** Distance latérale du point de descente, depuis le centre du véhicule */
	constexpr float ExitSideOffset = 250.f;
}

AFarmVehicle::AFarmVehicle()
{
	// La caméra tourne autour du véhicule sans le faire tourner
	bUseControllerRotationYaw = false;

	// La caisse doit être simulée, sinon le véhicule reste figé (constaté sur le châssis d'essai)
	GetMesh()->BodyInstance.bSimulatePhysics = true;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(GetMesh());
	// Point de départ de la perche au-dessus du sol : à ras du terrain, elle coince la caméra dessous
	CameraBoom->SetRelativeLocation(FVector(0.f, 0.f, 200.f));
	CameraBoom->TargetArmLength = 900.f;
	CameraBoom->SocketOffset = FVector(0.f, 0.f, 250.f);
	CameraBoom->bUsePawnControlRotation = true;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);

	// Chaos n'a aucune courbe de couple par défaut (couple nul : le véhicule ne bouge pas).
	// shortcut: courbe générique pour le châssis d'essai, à remplacer par une vraie courbe de moteur de tracteur à l'étape 4d
	if (UChaosWheeledVehicleMovementComponent* Movement = Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovement()))
	{
		FRichCurve* Torque = Movement->EngineSetup.TorqueCurve.GetRichCurve();
		Torque->AddKey(0.f, 0.6f);
		Torque->AddKey(2000.f, 1.f);
		Torque->AddKey(Movement->EngineSetup.MaxRPM, 0.7f);
	}

	// Outil au sol, derrière le véhicule (position à ajuster dans le Blueprint selon le modèle)
	Tool = CreateDefaultSubobject<UFarmToolComponent>(TEXT("Tool"));
	Tool->SetupAttachment(GetMesh());
	Tool->SetRelativeLocation(FVector(-350.f, 0.f, 0.f));
}

void AFarmVehicle::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!Input)
	{
		return;
	}

	if (MoveAction)
	{
		Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AFarmVehicle::Move);
		Input->BindAction(MoveAction, ETriggerEvent::Completed, this, &AFarmVehicle::StopMove);
	}
	if (HandbrakeAction)
	{
		Input->BindAction(HandbrakeAction, ETriggerEvent::Started, this, &AFarmVehicle::StartHandbrake);
		Input->BindAction(HandbrakeAction, ETriggerEvent::Completed, this, &AFarmVehicle::StopHandbrake);
	}
	if (LookAction)			{ Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &AFarmVehicle::Look); }
	if (MouseLookAction)	{ Input->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AFarmVehicle::Look); }
	if (InteractAction)		{ Input->BindAction(InteractAction, ETriggerEvent::Started, this, &AFarmVehicle::ExitVehicle); }
	if (PlowAction)			{ Input->BindAction(PlowAction, ETriggerEvent::Started, this, &AFarmVehicle::TogglePlow); }
	if (SeedAction)			{ Input->BindAction(SeedAction, ETriggerEvent::Started, this, &AFarmVehicle::ToggleSeeder); }
	if (HarvestAction)		{ Input->BindAction(HarvestAction, ETriggerEvent::Started, this, &AFarmVehicle::ToggleHarvester); }
}

// -------------------------------------------------------------------------
// Conduite (Chaos réplique lui-même les commandes vers le serveur)
// -------------------------------------------------------------------------

void AFarmVehicle::Move(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();

	// Avant = accélérateur ; arrière = frein, puis marche arrière une fois arrêté (boîte automatique)
	GetVehicleMovementComponent()->SetThrottleInput(FMath::Max(Axis.Y, 0.f));
	GetVehicleMovementComponent()->SetBrakeInput(FMath::Max(-Axis.Y, 0.f));
	GetVehicleMovementComponent()->SetSteeringInput(Axis.X);
}

void AFarmVehicle::StopMove(const FInputActionValue& Value)
{
	GetVehicleMovementComponent()->SetThrottleInput(0.f);
	GetVehicleMovementComponent()->SetBrakeInput(0.f);
	GetVehicleMovementComponent()->SetSteeringInput(0.f);
}

void AFarmVehicle::Look(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Axis.Y);
}

void AFarmVehicle::StartHandbrake()	{ GetVehicleMovementComponent()->SetHandbrakeInput(true); }
void AFarmVehicle::StopHandbrake()	{ GetVehicleMovementComponent()->SetHandbrakeInput(false); }

// -------------------------------------------------------------------------
// Outil (l'état du champ n'existe que sur le serveur)
// -------------------------------------------------------------------------

void AFarmVehicle::TogglePlow()			{ ServerToggleTool(static_cast<uint8>(EFarmToolType::Plow)); }
void AFarmVehicle::ToggleSeeder()		{ ServerToggleTool(static_cast<uint8>(EFarmToolType::Seeder)); }
void AFarmVehicle::ToggleHarvester()	{ ServerToggleTool(static_cast<uint8>(EFarmToolType::Harvester)); }

void AFarmVehicle::ServerToggleTool_Implementation(uint8 ToolType)
{
	// Valeur venue du réseau : on refuse tout ce qui n'est pas un outil connu
	if (ToolType > static_cast<uint8>(EFarmToolType::Harvester))
	{
		return;
	}
	Tool->ToggleTool(static_cast<EFarmToolType>(ToolType));
}

// -------------------------------------------------------------------------
// Monter / descendre
// -------------------------------------------------------------------------

void AFarmVehicle::EnterVehicle(APawn* NewDriver)
{
	AController* DriverController = NewDriver ? NewDriver->GetController() : nullptr;
	if (!HasAuthority() || Driver || !DriverController)
	{
		return;
	}

	Driver = NewDriver;

	// Le pilote disparaît le temps de la conduite (caché, sans collision, immobile ; répliqué aux autres joueurs)
	Driver->SetActorHiddenInGame(true);
	Driver->SetActorEnableCollision(false);
	if (ACharacter* Character = Cast<ACharacter>(Driver))
	{
		Character->GetCharacterMovement()->DisableMovement();
	}

	// Le semoir reprend la culture choisie à pied
	if (!Tool->Crop)
	{
		if (const UFarmInteractionComponent* Interaction = Driver->FindComponentByClass<UFarmInteractionComponent>())
		{
			Tool->Crop = Interaction->SelectedCrop;
		}
	}

	DriverController->Possess(this);

	// Caméra derrière le véhicule, légèrement plongeante : l'angle de vue à pied pouvait la placer sous le sol
	if (APlayerController* PlayerController = Cast<APlayerController>(DriverController))
	{
		PlayerController->ClientSetRotation(FRotator(-15.f, GetActorRotation().Yaw, 0.f));
	}
}

void AFarmVehicle::ExitVehicle()
{
	if (HasAuthority())
	{
		ServerExitVehicle_Implementation();
	}
	else
	{
		ServerExitVehicle();
	}
}

void AFarmVehicle::ServerExitVehicle_Implementation()
{
	if (!Driver)
	{
		return;
	}

	// Le véhicule s'arrête quand on le quitte
	GetVehicleMovementComponent()->SetThrottleInput(0.f);
	GetVehicleMovementComponent()->SetSteeringInput(0.f);
	GetVehicleMovementComponent()->SetHandbrakeInput(true);

	Driver->SetActorLocation(FindExitLocation(), false, nullptr, ETeleportType::TeleportPhysics);
	Driver->SetActorHiddenInGame(false);
	Driver->SetActorEnableCollision(true);
	if (ACharacter* Character = Cast<ACharacter>(Driver))
	{
		Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	}

	if (AController* PlayerController = GetController())
	{
		PlayerController->Possess(Driver);
	}

	Driver = nullptr;
}

FVector AFarmVehicle::FindExitLocation() const
{
	const FVector Center = GetActorLocation() + FVector(0.f, 0.f, 50.f);
	const FVector Right = GetActorRightVector() * FarmVehicleConstants::ExitSideOffset;
	const FVector Back = -GetActorForwardVector() * FarmVehicleConstants::ExitSideOffset * 1.5f;

	// Gauche, droite, puis arrière : le premier endroit où le pilote tient sans collision
	for (const FVector& Candidate : { Center - Right, Center + Right, Center + Back })
	{
		FVector Spot = Candidate;
		if (GetWorld()->FindTeleportSpot(Driver, Spot, Driver->GetActorRotation()))
		{
			return Spot;
		}
	}

	// shortcut: aucun endroit libre trouvé, on pose au-dessus du véhicule ; à revoir si ça arrive en jeu
	return Center + FVector(0.f, 0.f, 300.f);
}
