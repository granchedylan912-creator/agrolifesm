// Implémentation du tracteur.

#include "FarmTractor.h"
#include "FarmToolComponent.h"
#include "FarmInteractionComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "Camera/CameraComponent.h"
#include "EnhancedInputComponent.h"
#include "InputActionValue.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "UObject/ConstructorHelpers.h"

namespace FarmTractorConstants
{
	/** Demi-taille de la carrosserie : 3 m x 1,8 m x 1,6 m */
	const FVector BodyExtent(150.f, 90.f, 80.f);

	/** Garde au sol : laisse la box glisser sur les petites bosses sans accrocher */
	constexpr float GroundClearance = 10.f;
}

AFarmTractor::AFarmTractor()
{
	PrimaryActorTick.bCanEverTick = true;

	// La caméra tourne autour du tracteur sans le faire tourner
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	Body = CreateDefaultSubobject<UBoxComponent>(TEXT("Body"));
	Body->SetBoxExtent(FarmTractorConstants::BodyExtent);
	Body->SetCollisionProfileName(UCollisionProfile::Pawn_ProfileName);
	SetRootComponent(Body);

	// Bloc provisoire : cube moteur de 100 unités mis à la taille de la carrosserie
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Body);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetRelativeScale3D(FarmTractorConstants::BodyExtent / 50.f);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CubeMesh.Object);
	}

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(Body);
	CameraBoom->TargetArmLength = 900.f;
	CameraBoom->SocketOffset = FVector(0.f, 0.f, 250.f);
	CameraBoom->bUsePawnControlRotation = true;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);

	// Outil au sol, 1 m derrière le tracteur
	Tool = CreateDefaultSubobject<UFarmToolComponent>(TEXT("Tool"));
	Tool->SetupAttachment(Body);
	Tool->SetRelativeLocation(FVector(-FarmTractorConstants::BodyExtent.X - 100.f, 0.f, -FarmTractorConstants::BodyExtent.Z));

	// Entrées existantes du projet, pour ne rien avoir à régler dans l'éditeur
	static ConstructorHelpers::FObjectFinder<UInputAction> MoveFinder(TEXT("/Game/Input/Actions/IA_Move.IA_Move"));
	static ConstructorHelpers::FObjectFinder<UInputAction> LookFinder(TEXT("/Game/Input/Actions/IA_Look.IA_Look"));
	static ConstructorHelpers::FObjectFinder<UInputAction> MouseLookFinder(TEXT("/Game/Input/Actions/IA_MouseLook.IA_MouseLook"));
	static ConstructorHelpers::FObjectFinder<UInputAction> PlowFinder(TEXT("/Game/Input/IA_Plow.IA_Plow"));
	static ConstructorHelpers::FObjectFinder<UInputAction> SeedFinder(TEXT("/Game/Input/IA_Seed.IA_Seed"));
	static ConstructorHelpers::FObjectFinder<UInputAction> HarvestFinder(TEXT("/Game/Input/IA_Harvest.IA_Harvest"));
	MoveAction = MoveFinder.Object;
	LookAction = LookFinder.Object;
	MouseLookAction = MouseLookFinder.Object;
	PlowAction = PlowFinder.Object;
	SeedAction = SeedFinder.Object;
	HarvestAction = HarvestFinder.Object;
}

void AFarmTractor::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!Input)
	{
		return;
	}

	if (MoveAction)
	{
		Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AFarmTractor::Move);
		Input->BindAction(MoveAction, ETriggerEvent::Completed, this, &AFarmTractor::StopMove);
	}
	if (LookAction)			{ Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &AFarmTractor::Look); }
	if (MouseLookAction)	{ Input->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AFarmTractor::Look); }
	if (PlowAction)			{ Input->BindAction(PlowAction, ETriggerEvent::Started, this, &AFarmTractor::TogglePlow); }
	if (SeedAction)			{ Input->BindAction(SeedAction, ETriggerEvent::Started, this, &AFarmTractor::ToggleSeeder); }
	if (HarvestAction)		{ Input->BindAction(HarvestAction, ETriggerEvent::Started, this, &AFarmTractor::ToggleHarvester); }
	if (InteractAction)		{ Input->BindAction(InteractAction, ETriggerEvent::Started, this, &AFarmTractor::ExitVehicle); }
}

void AFarmTractor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Vitesse visée selon l'accélérateur, atteinte progressivement
	const float TargetSpeed = ThrottleInput >= 0.f ? ThrottleInput * MaxSpeed : ThrottleInput * MaxReverseSpeed;
	CurrentSpeed = FMath::FInterpConstantTo(CurrentSpeed, TargetSpeed, DeltaSeconds, Acceleration);

	if (FMath::Abs(CurrentSpeed) > 1.f)
	{
		// Modèle « vélo » : vitesse de lacet = vitesse / empattement * tan(braquage)
		const float SteerRadians = FMath::DegreesToRadians(SteerInput * MaxSteerAngle);
		const float YawRate = FMath::RadiansToDegrees(CurrentSpeed / Wheelbase * FMath::Tan(SteerRadians));
		AddActorWorldRotation(FRotator(0.f, YawRate * DeltaSeconds, 0.f));

		// Déplacement avec collision : on s'arrête contre un obstacle
		FHitResult Hit;
		AddActorWorldOffset(GetActorForwardVector() * CurrentSpeed * DeltaSeconds, true, &Hit);
		if (Hit.bBlockingHit)
		{
			CurrentSpeed = 0.f;
		}
	}

	SnapToGround();
}

void AFarmTractor::SnapToGround()
{
	const FVector Location = GetActorLocation();

	FCollisionQueryParams Params(SCENE_QUERY_STAT(TractorGround), false, this);
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByObjectType(Hit, Location + FVector(0.f, 0.f, 300.f), Location - FVector(0.f, 0.f, 1000.f), FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		const float GroundedZ = Hit.ImpactPoint.Z + FarmTractorConstants::BodyExtent.Z + FarmTractorConstants::GroundClearance;
		SetActorLocation(FVector(Location.X, Location.Y, GroundedZ));
	}
}

void AFarmTractor::Move(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	SteerInput = Axis.X;
	ThrottleInput = Axis.Y;
}

void AFarmTractor::StopMove(const FInputActionValue& Value)
{
	SteerInput = 0.f;
	ThrottleInput = 0.f;
}

void AFarmTractor::Look(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Axis.Y);
}

void AFarmTractor::TogglePlow()		{ Tool->ToggleTool(EFarmToolType::Plow); }
void AFarmTractor::ToggleSeeder()		{ Tool->ToggleTool(EFarmToolType::Seeder); }
void AFarmTractor::ToggleHarvester()	{ Tool->ToggleTool(EFarmToolType::Harvester); }

void AFarmTractor::EnterVehicle(APawn* NewDriver)
{
	AController* DriverController = NewDriver ? NewDriver->GetController() : nullptr;
	if (Driver || !DriverController)
	{
		return;
	}

	Driver = NewDriver;

	// Le pilote disparaît le temps de la conduite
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

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor::Cyan, TEXT("Tracteur : F charrue, G semoir, H moissonneuse"));
	}
}

void AFarmTractor::ExitVehicle()
{
	if (!Driver)
	{
		return;
	}

	ThrottleInput = 0.f;
	SteerInput = 0.f;

	// Le pilote réapparaît à gauche du tracteur
	const FVector ExitLocation = GetActorLocation() - GetActorRightVector() * (FarmTractorConstants::BodyExtent.Y + 120.f);
	Driver->SetActorLocation(ExitLocation, false, nullptr, ETeleportType::TeleportPhysics);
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
