// Implémentation du champ cultivable.

#include "FarmField.h"
#include "CropData.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "DrawDebugHelpers.h"

DEFINE_LOG_CATEGORY(LogFarming);

namespace FarmFieldConstants
{
	/** Hauteur de la box de visualisation (demi-hauteur) */
	constexpr float BoundsHalfHeight = 50.f;

	/** Petit décalage vertical du sol labouré pour éviter le z-fighting avec le terrain */
	constexpr float PlowedGroundZOffset = 1.f;

	/** Taille de référence du mesh de sol labouré (plan moteur de 100x100) */
	constexpr float PlowedGroundMeshReferenceSize = 100.f;
}

AFarmField::AFarmField()
{
	// Pas de Tick : la pousse est gérée par un timer
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	// Box visible seulement dans l'éditeur, sans aucune collision
	FieldBounds = CreateDefaultSubobject<UBoxComponent>(TEXT("FieldBounds"));
	FieldBounds->SetupAttachment(Root);
	FieldBounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FieldBounds->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	FieldBounds->SetGenerateOverlapEvents(false);
	FieldBounds->SetHiddenInGame(true);
	FieldBounds->ShapeColor = FColor(120, 200, 60);
	FieldBounds->SetLineThickness(4.f);

	// Instances de sol labouré (vide tant que PlowedGroundMesh n'est pas renseigné)
	PlowedGroundInstances = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("PlowedGroundInstances"));
	PlowedGroundInstances->SetupAttachment(Root);
	PlowedGroundInstances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PlowedGroundInstances->SetCanEverAffectNavigation(false);
	PlowedGroundInstances->SetCastShadow(false);

	UpdateGridDimensions();
}

// -------------------------------------------------------------------------
// Cycle de vie
// -------------------------------------------------------------------------

void AFarmField::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Met à jour la box dès qu'on modifie la taille dans l'éditeur
	UpdateGridDimensions();

	PlowedGroundInstances->SetStaticMesh(PlowedGroundMesh);
	if (PlowedGroundMaterial)
	{
		PlowedGroundInstances->SetMaterial(0, PlowedGroundMaterial);
	}
}

void AFarmField::BeginPlay()
{
	Super::BeginPlay();

	InitializeGrid();

	// Timer de pousse (répété), indépendant du framerate
	GetWorldTimerManager().SetTimer(GrowthTimerHandle, this, &AFarmField::UpdateGrowth, GrowthUpdateInterval, true);
}

void AFarmField::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(GrowthTimerHandle);

	Super::EndPlay(EndPlayReason);
}

// -------------------------------------------------------------------------
// Grille
// -------------------------------------------------------------------------

void AFarmField::UpdateGridDimensions()
{
	// Nombre de cases (au moins une dans chaque direction)
	GridDimensions.X = FMath::Max(1, FMath::RoundToInt(FieldSize.X / CellSize));
	GridDimensions.Y = FMath::Max(1, FMath::RoundToInt(FieldSize.Y / CellSize));

	// La box couvre exactement la grille réelle
	if (FieldBounds)
	{
		const FVector Extent(GridDimensions.X * CellSize * 0.5f, GridDimensions.Y * CellSize * 0.5f, FarmFieldConstants::BoundsHalfHeight);
		FieldBounds->SetBoxExtent(Extent);
	}
}

void AFarmField::InitializeGrid()
{
	UpdateGridDimensions();

	Cells.Reset();
	Cells.SetNum(GridDimensions.X * GridDimensions.Y);

	// Détection de la hauteur du sol pour chaque case (terrain non plat)
	if (bProjectCellsToGround && GetWorld())
	{
		const FTransform FieldXf = GetFieldTransform();

		FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(FarmFieldGround), false, this);
		const FCollisionObjectQueryParams ObjectParams(ECC_WorldStatic);

		for (int32 Index = 0; Index < Cells.Num(); ++Index)
		{
			const FVector LocalCenter = GetCellLocalCenter(Index);
			const FVector Start = FieldXf.TransformPosition(FVector(LocalCenter.X, LocalCenter.Y, GroundTraceHalfHeight));
			const FVector End = FieldXf.TransformPosition(FVector(LocalCenter.X, LocalCenter.Y, -GroundTraceHalfHeight));

			FHitResult Hit;
			if (GetWorld()->LineTraceSingleByObjectType(Hit, Start, End, ObjectParams, QueryParams))
			{
				Cells[Index].GroundZ = FieldXf.InverseTransformPosition(Hit.ImpactPoint).Z;
			}
		}
	}

	bVisualsDirty = true;
	RebuildVisualsIfDirty();

	UE_LOG(LogFarming, Log, TEXT("%s : grille initialisée (%d x %d cases de %.0f unités)"), *GetName(), GridDimensions.X, GridDimensions.Y, CellSize);
}

FTransform AFarmField::GetFieldTransform() const
{
	// On ignore volontairement l'échelle de l'acteur
	FTransform Xf = GetActorTransform();
	Xf.SetScale3D(FVector::OneVector);
	return Xf;
}

int32 AFarmField::GetCellIndexAt(const FVector& WorldLocation) const
{
	if (Cells.IsEmpty())
	{
		return INDEX_NONE;
	}

	const FVector Local = GetFieldTransform().InverseTransformPosition(WorldLocation);

	// Origine de la grille = coin (-X, -Y) du rectangle centré sur l'acteur
	const int32 CellX = FMath::FloorToInt((Local.X + GridDimensions.X * CellSize * 0.5f) / CellSize);
	const int32 CellY = FMath::FloorToInt((Local.Y + GridDimensions.Y * CellSize * 0.5f) / CellSize);

	if (CellX < 0 || CellX >= GridDimensions.X || CellY < 0 || CellY >= GridDimensions.Y)
	{
		return INDEX_NONE;
	}

	return CellY * GridDimensions.X + CellX;
}

FVector AFarmField::GetCellLocalCenter(int32 CellIndex) const
{
	const int32 CellX = CellIndex % GridDimensions.X;
	const int32 CellY = CellIndex / GridDimensions.X;

	const float LocalX = -GridDimensions.X * CellSize * 0.5f + (CellX + 0.5f) * CellSize;
	const float LocalY = -GridDimensions.Y * CellSize * 0.5f + (CellY + 0.5f) * CellSize;
	const float LocalZ = Cells.IsValidIndex(CellIndex) ? Cells[CellIndex].GroundZ : 0.f;

	return FVector(LocalX, LocalY, LocalZ);
}

void AFarmField::ForEachCellInRadius(const FVector& WorldLocation, float Radius, TFunctionRef<void(int32)> Func)
{
	if (Cells.IsEmpty())
	{
		return;
	}

	const FVector Local = GetFieldTransform().InverseTransformPosition(WorldLocation);
	const float SafeRadius = FMath::Max(0.f, Radius);
	const float HalfX = GridDimensions.X * CellSize * 0.5f;
	const float HalfY = GridDimensions.Y * CellSize * 0.5f;

	// Plage de cases candidates (boîte englobante du cercle), bornée à la grille
	const int32 MinX = FMath::Clamp(FMath::FloorToInt((Local.X - SafeRadius + HalfX) / CellSize), 0, GridDimensions.X - 1);
	const int32 MaxX = FMath::Clamp(FMath::FloorToInt((Local.X + SafeRadius + HalfX) / CellSize), 0, GridDimensions.X - 1);
	const int32 MinY = FMath::Clamp(FMath::FloorToInt((Local.Y - SafeRadius + HalfY) / CellSize), 0, GridDimensions.Y - 1);
	const int32 MaxY = FMath::Clamp(FMath::FloorToInt((Local.Y + SafeRadius + HalfY) / CellSize), 0, GridDimensions.Y - 1);

	// La case directement sous la position est toujours incluse (rayon 0 = une case)
	const int32 CenterIndex = GetCellIndexAt(WorldLocation);

	const float RadiusSq = SafeRadius * SafeRadius;
	for (int32 Y = MinY; Y <= MaxY; ++Y)
	{
		for (int32 X = MinX; X <= MaxX; ++X)
		{
			const int32 Index = Y * GridDimensions.X + X;
			const FVector Center = GetCellLocalCenter(Index);
			const float DistSq = FVector2D::DistSquared(FVector2D(Center.X, Center.Y), FVector2D(Local.X, Local.Y));

			if (DistSq <= RadiusSq || Index == CenterIndex)
			{
				Func(Index);
			}
		}
	}
}

// -------------------------------------------------------------------------
// API de jeu
// -------------------------------------------------------------------------

int32 AFarmField::Plow(FVector Location, float Radius)
{
	int32 NumChanged = 0;

	ForEachCellInRadius(Location, Radius, [this, &NumChanged](int32 Index)
	{
		FFarmCell& Cell = Cells[Index];
		if (Cell.State == ECropCellState::Grass)
		{
			Cell.State = ECropCellState::Plowed;
			Cell.Crop = nullptr;
			Cell.GrowthProgress = 0.f;
			RefreshCellVisualStage(Cell);
			++NumChanged;
		}
	});

	if (NumChanged > 0)
	{
		// Le sol labouré doit apparaître
		bVisualsDirty = true;
		RebuildVisualsIfDirty();
	}

	return NumChanged;
}

int32 AFarmField::Seed(FVector Location, float Radius, UCropData* Crop)
{
	if (!Crop)
	{
		UE_LOG(LogFarming, Warning, TEXT("%s : Seed appelé sans culture"), *GetName());
		return 0;
	}

	if (Crop->GrowthStageMeshes.IsEmpty())
	{
		UE_LOG(LogFarming, Warning, TEXT("%s : la culture %s n'a aucun mesh d'étape, elle sera invisible"), *GetName(), *Crop->GetName());
	}

	int32 NumChanged = 0;

	ForEachCellInRadius(Location, Radius, [this, Crop, &NumChanged](int32 Index)
	{
		FFarmCell& Cell = Cells[Index];
		if (Cell.State == ECropCellState::Plowed)
		{
			Cell.State = ECropCellState::Seeded;
			Cell.Crop = Crop;
			Cell.GrowthProgress = 0.f;
			RefreshCellVisualStage(Cell);
			++NumChanged;
		}
	});

	RebuildVisualsIfDirty();
	return NumChanged;
}

float AFarmField::Harvest(FVector Location, float Radius)
{
	float TotalYield = 0.f;
	int32 NumHarvested = 0;

	ForEachCellInRadius(Location, Radius, [this, &TotalYield, &NumHarvested](int32 Index)
	{
		FFarmCell& Cell = Cells[Index];
		if (Cell.State == ECropCellState::Ready && Cell.Crop)
		{
			TotalYield += Cell.Crop->YieldPerCell;
			++NumHarvested;

			// Après la récolte, le sol redevient non travaillé : il faut relabourer
			Cell.State = ECropCellState::Grass;
			Cell.Crop = nullptr;
			Cell.GrowthProgress = 0.f;
			RefreshCellVisualStage(Cell);
		}
	});

	if (NumHarvested > 0)
	{
		bVisualsDirty = true;
		RebuildVisualsIfDirty();
	}

	return TotalYield;
}

ECropCellState AFarmField::GetCellStateAt(FVector Location, bool& bIsInField) const
{
	const int32 Index = GetCellIndexAt(Location);
	bIsInField = Cells.IsValidIndex(Index);
	return bIsInField ? Cells[Index].State : ECropCellState::Grass;
}

bool AFarmField::GetCellAt(FVector Location, FFarmCell& OutCell) const
{
	const int32 Index = GetCellIndexAt(Location);
	if (!Cells.IsValidIndex(Index))
	{
		return false;
	}

	OutCell = Cells[Index];
	return true;
}

bool AFarmField::IsLocationInField(FVector Location) const
{
	const FVector Local = GetFieldTransform().InverseTransformPosition(Location);
	return FMath::Abs(Local.X) <= GridDimensions.X * CellSize * 0.5f
		&& FMath::Abs(Local.Y) <= GridDimensions.Y * CellSize * 0.5f;
}

void AFarmField::SetGrowthSpeedMultiplier(float NewMultiplier)
{
	GrowthSpeedMultiplier = FMath::Max(0.f, NewMultiplier);
}

void AFarmField::ResetField()
{
	for (FFarmCell& Cell : Cells)
	{
		Cell.State = ECropCellState::Grass;
		Cell.Crop = nullptr;
		Cell.GrowthProgress = 0.f;
		Cell.VisualStage = INDEX_NONE;
	}

	bVisualsDirty = true;
	RebuildVisualsIfDirty();
}

AFarmField* AFarmField::FindFieldAtLocation(const UObject* WorldContextObject, FVector Location)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
	if (!World)
	{
		return nullptr;
	}

	for (TActorIterator<AFarmField> It(World); It; ++It)
	{
		if (It->IsLocationInField(Location))
		{
			return *It;
		}
	}

	return nullptr;
}

// -------------------------------------------------------------------------
// Pousse
// -------------------------------------------------------------------------

void AFarmField::UpdateGrowth()
{
	const float ElapsedGameSeconds = GrowthUpdateInterval * GrowthSpeedMultiplier;

	if (ElapsedGameSeconds > 0.f)
	{
		for (FFarmCell& Cell : Cells)
		{
			if ((Cell.State != ECropCellState::Seeded && Cell.State != ECropCellState::Growing) || !Cell.Crop)
			{
				continue;
			}

			Cell.State = ECropCellState::Growing;
			Cell.GrowthProgress = FMath::Min(1.f, Cell.GrowthProgress + ElapsedGameSeconds / FMath::Max(0.1f, Cell.Crop->GrowthDuration));

			if (Cell.GrowthProgress >= 1.f)
			{
				Cell.State = ECropCellState::Ready;
			}

			RefreshCellVisualStage(Cell);
		}
	}

	// Les instances ne sont reconstruites que si une plante a changé d'étape
	RebuildVisualsIfDirty();

	if (bDrawDebugCells)
	{
		DrawDebugCells();
	}
}

int32 AFarmField::ComputeVisualStage(const FFarmCell& Cell)
{
	if (!Cell.Crop)
	{
		return INDEX_NONE;
	}

	const int32 NumStages = Cell.Crop->GrowthStageMeshes.Num();
	if (NumStages == 0)
	{
		return INDEX_NONE;
	}

	switch (Cell.State)
	{
	case ECropCellState::Seeded:
		return 0;

	case ECropCellState::Growing:
		// La dernière étape est réservée à l'état « mûr »
		return NumStages == 1 ? 0 : FMath::Clamp(FMath::FloorToInt(Cell.GrowthProgress * (NumStages - 1)), 0, NumStages - 2);

	case ECropCellState::Ready:
		return NumStages - 1;

	default:
		return INDEX_NONE;
	}
}

void AFarmField::RefreshCellVisualStage(FFarmCell& Cell)
{
	const int32 NewStage = ComputeVisualStage(Cell);
	if (NewStage != Cell.VisualStage)
	{
		Cell.VisualStage = NewStage;
		bVisualsDirty = true;
	}
}

// -------------------------------------------------------------------------
// Visuels (instanced static meshes)
// -------------------------------------------------------------------------

FCropVisualSet& AFarmField::GetOrCreateVisualSet(UCropData* Crop)
{
	FCropVisualSet& VisualSet = CropVisuals.FindOrAdd(Crop);

	// Un ISM par étape de pousse, créé une seule fois par culture
	while (VisualSet.StageComponents.Num() < Crop->GrowthStageMeshes.Num())
	{
		const int32 StageIndex = VisualSet.StageComponents.Num();
		const FName ComponentName = MakeUniqueObjectName(this, UInstancedStaticMeshComponent::StaticClass(),
			*FString::Printf(TEXT("ISM_%s_Stage%d"), *Crop->GetName(), StageIndex));

		UInstancedStaticMeshComponent* ISM = NewObject<UInstancedStaticMeshComponent>(this, ComponentName, RF_Transient);
		ISM->SetStaticMesh(Crop->GrowthStageMeshes[StageIndex]);
		ISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ISM->SetCanEverAffectNavigation(false);
		if (PlantCullDistance > 0.f)
		{
			ISM->SetCullDistances(FMath::RoundToInt(PlantCullDistance * 0.8f), FMath::RoundToInt(PlantCullDistance));
		}
		ISM->SetupAttachment(Root);
		ISM->RegisterComponent();
		AddInstanceComponent(ISM);

		VisualSet.StageComponents.Add(ISM);
	}

	return VisualSet;
}

void AFarmField::RebuildVisualsIfDirty()
{
	if (!bVisualsDirty)
	{
		return;
	}
	bVisualsDirty = false;

	const FTransform FieldXf = GetFieldTransform();

	// Regroupe les transformées par culture et par étape
	TMap<UCropData*, TArray<TArray<FTransform>>> PlantTransforms;
	TArray<FTransform> PlowedTransforms;

	const float PlowedScale = CellSize / FarmFieldConstants::PlowedGroundMeshReferenceSize;

	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const FFarmCell& Cell = Cells[Index];
		if (Cell.State == ECropCellState::Grass)
		{
			continue;
		}

		const FVector LocalCenter = GetCellLocalCenter(Index);

		// Sol labouré sous toute case travaillée
		if (PlowedGroundMesh)
		{
			const FVector WorldPos = FieldXf.TransformPosition(LocalCenter + FVector(0.f, 0.f, FarmFieldConstants::PlowedGroundZOffset));
			PlowedTransforms.Emplace(FieldXf.GetRotation(), WorldPos, FVector(PlowedScale, PlowedScale, 1.f));
		}

		// Plante
		if (Cell.Crop && Cell.VisualStage != INDEX_NONE)
		{
			TArray<TArray<FTransform>>& Stages = PlantTransforms.FindOrAdd(Cell.Crop);
			Stages.SetNum(Cell.Crop->GrowthStageMeshes.Num());

			// Variation déterministe par case (stable d'une reconstruction à l'autre)
			FRandomStream Random(Index * 7919 + 13);
			const float Yaw = bRandomPlantYaw ? Random.FRandRange(0.f, 360.f) : 0.f;
			const float Scale = Random.FRandRange(PlantScaleRange.X, PlantScaleRange.Y);

			const FQuat Rotation = FieldXf.GetRotation() * FQuat(FVector::UpVector, FMath::DegreesToRadians(Yaw));
			const FVector WorldPos = FieldXf.TransformPosition(LocalCenter);
			Stages[Cell.VisualStage].Emplace(Rotation, WorldPos, FVector(Scale));
		}
	}

	// Sol labouré
	PlowedGroundInstances->ClearInstances();
	if (PlowedTransforms.Num() > 0)
	{
		PlowedGroundInstances->AddInstances(PlowedTransforms, false, true);
	}

	// Vide toutes les instances de plantes existantes
	for (TPair<TObjectPtr<UCropData>, FCropVisualSet>& Pair : CropVisuals)
	{
		for (UInstancedStaticMeshComponent* ISM : Pair.Value.StageComponents)
		{
			if (ISM)
			{
				ISM->ClearInstances();
			}
		}
	}

	// Ajoute les plantes par lot (un seul appel par étape)
	for (TPair<UCropData*, TArray<TArray<FTransform>>>& Pair : PlantTransforms)
	{
		FCropVisualSet& VisualSet = GetOrCreateVisualSet(Pair.Key);
		for (int32 Stage = 0; Stage < Pair.Value.Num() && Stage < VisualSet.StageComponents.Num(); ++Stage)
		{
			if (Pair.Value[Stage].Num() > 0 && VisualSet.StageComponents[Stage])
			{
				VisualSet.StageComponents[Stage]->AddInstances(Pair.Value[Stage], false, true);
			}
		}
	}
}

void AFarmField::DrawDebugCells() const
{
	const FTransform FieldXf = GetFieldTransform();

	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		FColor Color;
		switch (Cells[Index].State)
		{
		case ECropCellState::Plowed:	Color = FColor(110, 70, 30);	break;
		case ECropCellState::Seeded:	Color = FColor::Yellow;			break;
		case ECropCellState::Growing:	Color = FColor::Green;			break;
		case ECropCellState::Ready:		Color = FColor::Orange;			break;
		default:						continue; // L'herbe n'est pas dessinée
		}

		const FVector WorldPos = FieldXf.TransformPosition(GetCellLocalCenter(Index) + FVector(0.f, 0.f, 20.f));
		DrawDebugPoint(GetWorld(), WorldPos, 10.f, Color, false, GrowthUpdateInterval * 1.1f);
	}
}
