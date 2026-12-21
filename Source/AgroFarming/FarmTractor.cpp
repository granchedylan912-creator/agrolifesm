// Réglages de physique du tracteur. Valeurs de départ, à affiner par essais en jeu.
// Repères : roues Chaos par défaut = voiture de 1,5 t (ressort 250, précharge 50, frein 1500).

#include "FarmTractor.h"
#include "ChaosWheeledVehicleMovementComponent.h"

namespace FarmTractorConstants
{
	/** Régime maximal d'un moteur diesel de tracteur */
	constexpr float MaxRPM = 2300.f;

	/** Rapport de pont : avec le dernier rapport (1,0), 2300 tr/min ≈ 40 km/h sur des roues de 0,95 m de rayon */
	constexpr float FinalRatio = 20.f;
}

UFarmTractorFrontWheel::UFarmTractorFrontWheel()
{
	AxleType = EAxleType::Front;
	WheelRadius = 65.f;
	WheelWidth = 48.f;
	WheelMass = 60.f;
	bAffectedBySteering = true;
	MaxSteerAngle = 50.f;
	// Roues avant libres : entraînées au même régime que les grandes roues arrière, elles ripent et empêchent de tourner.
	// shortcut: pas de 4 roues motrices ; à réintroduire avec un rapport d'avance de l'essieu avant
	bAffectedByEngine = false;
	bAffectedByHandbrake = false;

	// L'avant porte environ 40 % des 5 t
	SpringRate = 750.f;
	SpringPreload = 150.f;
	SuspensionMaxRaise = 8.f;
	SuspensionMaxDrop = 8.f;
	CorneringStiffness = 2500.f;
	MaxBrakeTorque = 5000.f;
}

UFarmTractorRearWheel::UFarmTractorRearWheel()
{
	AxleType = EAxleType::Rear;
	WheelRadius = 95.f;
	WheelWidth = 60.f;
	WheelMass = 150.f;
	bAffectedBySteering = false;
	bAffectedByEngine = true;
	bAffectedByHandbrake = true;

	// L'arrière porte environ 60 % des 5 t
	SpringRate = 1000.f;
	SpringPreload = 200.f;
	SuspensionMaxRaise = 8.f;
	SuspensionMaxDrop = 8.f;
	CorneringStiffness = 3500.f;
	MaxBrakeTorque = 8000.f;
	MaxHandBrakeTorque = 12000.f;
}

AFarmTractor::AFarmTractor()
{
	UChaosWheeledVehicleMovementComponent* Movement = CastChecked<UChaosWheeledVehicleMovementComponent>(GetVehicleMovement());

	Movement->Mass = 5000.f;

	// Centre de gravité bas et vers l'arrière (moteur à l'avant, mais grosses roues et cabine à l'arrière)
	Movement->bEnableCenterOfMassOverride = true;
	Movement->CenterOfMassOverride = FVector(-20.f, 0.f, 90.f);

	// Moteur : couple élevé à bas régime
	Movement->EngineSetup.MaxRPM = FarmTractorConstants::MaxRPM;
	Movement->EngineSetup.EngineIdleRPM = 850.f;
	Movement->EngineSetup.MaxTorque = 700.f;
	FRichCurve* Torque = Movement->EngineSetup.TorqueCurve.GetRichCurve();
	Torque->Reset();
	Torque->AddKey(0.f, 0.7f);
	Torque->AddKey(1500.f, 1.f);
	Torque->AddKey(FarmTractorConstants::MaxRPM, 0.85f);

	// Boîte automatique à 7 rapports, première très courte
	Movement->TransmissionSetup.bUseAutomaticGears = true;
	Movement->TransmissionSetup.bUseAutoReverse = true;
	Movement->TransmissionSetup.FinalRatio = FarmTractorConstants::FinalRatio;
	Movement->TransmissionSetup.ForwardGearRatios = { 6.0f, 4.2f, 3.0f, 2.2f, 1.6f, 1.25f, 1.0f };
	Movement->TransmissionSetup.ReverseGearRatios = { 4.0f };
	Movement->TransmissionSetup.ChangeUpRPM = 2100.f;
	Movement->TransmissionSetup.ChangeDownRPM = 1300.f;

	// Propulsion (roues arrière motrices), comme un tracteur sur route en 2 roues motrices
	Movement->DifferentialSetup.DifferentialType = EVehicleDifferential::RearWheelDrive;

	// Os de roue du modèle généré par Tools/Blender/generate_tractor.py
	Movement->WheelSetups.SetNum(4);
	Movement->WheelSetups[0].WheelClass = UFarmTractorFrontWheel::StaticClass();
	Movement->WheelSetups[0].BoneName = TEXT("Wheel_FL");
	Movement->WheelSetups[1].WheelClass = UFarmTractorFrontWheel::StaticClass();
	Movement->WheelSetups[1].BoneName = TEXT("Wheel_FR");
	Movement->WheelSetups[2].WheelClass = UFarmTractorRearWheel::StaticClass();
	Movement->WheelSetups[2].BoneName = TEXT("Wheel_RL");
	Movement->WheelSetups[3].WheelClass = UFarmTractorRearWheel::StaticClass();
	Movement->WheelSetups[3].BoneName = TEXT("Wheel_RR");
}
