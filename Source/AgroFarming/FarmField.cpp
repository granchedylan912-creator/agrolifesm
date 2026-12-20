// Implémentation du champ cultivable.

#include "FarmField.h"
#include "FarmFieldState.h"
#include "FarmSubsystem.h"
#include "CropData.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"

DEFINE_LOG_CATEGORY(LogFarming);

namespace FarmFieldConstants
{
	/** Demi-hauteur de la box de visualisation */
	constexpr float BoundsHalfHeight = 50.f;

	/** Petit décalage vertical du sol labouré pour éviter le z-fighting avec le terrain */
	constexpr float PlowedGroundZOffset = 1.f;

	/** Taille de référence du mesh de sol labouré (plan moteur de 100x100) */
	constexpr float PlowedGroundMeshReferenceSize = 100.f;

	/** Clé du sol labouré dans FFieldChunkVisual::Components */
	constexpr int32 PlowedGroundKey = 0;

	/** Fréquence de vérification des changements d'étape de pousse */
	constexpr float VisualUpdateInterval = 0.05f;

	/** Temps max de reconstruction de l'affichage par passage (évite les à-coups) */
	constexpr double VisualBudgetMs = 2.0;
}

AFarmField::AFarmField()
{
	// Pas de Tick : l'affichage est vérifié par un timer
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	FieldBounds = CreateDefaultSubobject<UBoxComponent>(TEXT("FieldBounds"));
	FieldBounds->SetupAttachment(Root);
	FieldBounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FieldBounds->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	FieldBounds->SetGenerateOverlapEvents(false);
	FieldBounds->SetHiddenInGame(true);
	FieldBounds->ShapeColor = FColor(120, 200, 60);
	FieldBounds->SetLineThickness(4.f);

	UpdateGridDimensions();
}

// -------------------------------------------------------------------------
// Cycle de vie
// -------------------------------------------------------------------------

void AFarmField::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	UpdateGridDimensions();

	if (!FieldId.IsValid())
	{
		FieldId = FGuid::NewGuid();
		// Dans l'éditeur, la carte doit être réenregistrée pour garder cet identifiant
		if (!GetWorld() || !GetWorld()->IsGameWorld())
		{
			MarkPackageDirty();
		}
	}
}

void AFarmField::PostDuplicate(EDuplicateMode::Type DuplicateMode)
{
	Super::PostDuplicate(DuplicateMode);

	// Un champ copié dans l'éditeur est un nouveau champ ; la copie pour Play In Editor garde le même
	if (DuplicateMode == EDuplicateMode::Normal)
	{
		FieldId = FGuid::NewGuid();
	}
}

void AFarmField::BeginPlay()
{
	Super::BeginPlay();

	UpdateGridDimensions();

	Farm = GetWorld()->GetSubsystem<UFarmSubsystem>();
	if (!Farm)
	{
		return;
	}

	Farm->RegisterField(this);
	State = &Farm->GetOrCreateFieldState(FieldId, GridDimensions);

	ChunkVisuals.Reset();
	ChunkVisuals.SetNum(State->NumChunks());

	// Rechargement World Partition : les données existantes sont réaffichées
	RefreshVisuals(FarmFieldConstants::VisualBudgetMs);

	GetWorldTimerManager().SetTimer(VisualTimerHandle, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		RefreshVisuals(FarmFieldConstants::VisualBudgetMs);
		if (bDrawDebugCells)
		{
			DrawDebugCells();
		}
	}), FarmFieldConstants::VisualUpdateInterval, true);

	UE_LOG(LogFarming, Log, TEXT("%s : %d x %d cases, %d blocs"), *GetName(), GridDimensions.X, GridDimensions.Y, State->NumChunks());
}

void AFarmField::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(VisualTimerHandle);

	// Les données restent dans le sous-système
	if (Farm)
	{
		Farm->UnregisterField(this);
	}
	State = nullptr;

	Super::EndPlay(EndPlayReason);
}

// -------------------------------------------------------------------------
// Grille
// -------------------------------------------------------------------------

void AFarmField::UpdateGridDimensions()
{
	GridDimensions.X = FMath::Max(1, FMath::RoundToInt(FieldSize.X / CellSize));
	GridDimensions.Y = FMath::Max(1, FMath::RoundToInt(FieldSize.Y / CellSize));

	if (FieldBounds)
	{
		FieldBounds->SetBoxExtent(FVector(GridDimensions.X * CellSize * 0.5f, GridDimensions.Y * CellSize * 0.5f, FarmFieldConstants::BoundsHalfHeight));
	}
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
	const FVector Local = GetFieldTransform().InverseTransformPosition(WorldLocation);
	return FFarmFieldState::LocalToCell(FVector2D(Local), GridDimensions, CellSize);
}

FVector AFarmField::GetCellLocalCenter(int32 CellIndex) const
{
	const int32 CellX = CellIndex % GridDimensions.X;
	const int32 CellY = CellIndex / GridDimensions.X;

	return FVector(
		-GridDimensions.X * CellSize * 0.5f + (CellX + 0.5f) * CellSize,
		-GridDimensions.Y * CellSize * 0.5f + (CellY + 0.5f) * CellSize,
		0.f);
}

void AFarmField::ForEachCellInRadius(const FVector& WorldLocation, float Radius, TFunctionRef<void(int32)> Func) const
{
	const FVector Local = GetFieldTransform().InverseTransformPosition(WorldLocation);
	const float SafeRadius = FMath::Max(0.f, Radius);
	const float HalfX = GridDimensions.X * CellSize * 0.5f;
	const float HalfY = GridDimensions.Y * CellSize * 0.5f;

	// Boîte englobante du cercle, bornée à la grille
	const int32 MinX = FMath::Clamp(FMath::FloorToInt((Local.X - SafeRadius + HalfX) / CellSize), 0, GridDimensions.X - 1);
	const int32 MaxX = FMath::Clamp(FMath::FloorToInt((Local.X + SafeRadius + HalfX) / CellSize), 0, GridDimensions.X - 1);
	const int32 MinY = FMath::Clamp(FMath::FloorToInt((Local.Y - SafeRadius + HalfY) / CellSize), 0, GridDimensions.Y - 1);
	const int32 MaxY = FMath::Clamp(FMath::FloorToInt((Local.Y + SafeRadius + HalfY) / CellSize), 0, GridDimensions.Y - 1);

	// La case sous la position est toujours incluse (rayon 0 = une case)
	const int32 CenterIndex = FFarmFieldState::LocalToCell(FVector2D(Local), GridDimensions, CellSize);

	const float RadiusSq = SafeRadius * SafeRadius;
	for (int32 Y = MinY; Y <= MaxY; ++Y)
	{
		for (int32 X = MinX; X <= MaxX; ++X)
		{
			const int32 Index = Y * GridDimensions.X + X;
			const FVector Center = GetCellLocalCenter(Index);
			if (Index == CenterIndex || FVector2D::DistSquared(FVector2D(Center), FVector2D(Local)) <= RadiusSq)
			{
				Func(Index);
			}
		}
	}
}

float AFarmField::GetCellGrowthDuration(int32 Cell) const
{
	const UCropData* Crop = Farm ? Farm->GetCrop(State->GetCrop(Cell)) : nullptr;
	return Crop ? Crop->GrowthDuration : 1.f;
}

// -------------------------------------------------------------------------
// API de jeu
// -------------------------------------------------------------------------

int32 AFarmField::Plow(FVector Location, float Radius)
{
	if (!State)
	{
		return 0;
	}

	int32 NumChanged = 0;
	ForEachCellInRadius(Location, Radius, [this, &NumChanged](int32 Cell)
	{
		NumChanged += State->Plow(Cell) ? 1 : 0;
	});

	RefreshVisuals(FarmFieldConstants::VisualBudgetMs);
	return NumChanged;
}

int32 AFarmField::Seed(FVector Location, float Radius, UCropData* Crop)
{
	if (!State)
	{
		return 0;
	}

	const uint8 CropIndex = Farm->GetCropIndex(Crop);
	if (CropIndex == FFarmFieldState::NoCrop)
	{
		UE_LOG(LogFarming, Warning, TEXT("%s : Seed appelé sans culture"), *GetName());
		return 0;
	}

	const double Now = Farm->GetFarmTime();
	int32 NumChanged = 0;
	ForEachCellInRadius(Location, Radius, [this, CropIndex, Now, &NumChanged](int32 Cell)
	{
		NumChanged += State->Seed(Cell, CropIndex, Now) ? 1 : 0;
	});

	RefreshVisuals(FarmFieldConstants::VisualBudgetMs);
	return NumChanged;
}

float AFarmField::Harvest(FVector Location, float Radius)
{
	if (!State)
	{
		return 0.f;
	}

	const double Now = Farm->GetFarmTime();
	float TotalYield = 0.f;
	ForEachCellInRadius(Location, Radius, [this, Now, &TotalYield](int32 Cell)
	{
		const UCropData* Crop = Farm->GetCrop(State->GetCrop(Cell));
		if (Crop && State->Harvest(Cell, Now, Crop->GrowthDuration) != FFarmFieldState::NoCrop)
		{
			TotalYield += Crop->YieldPerCell;
		}
	});

	RefreshVisuals(FarmFieldConstants::VisualBudgetMs);
	return TotalYield;
}

ECropCellState AFarmField::GetCellStateAt(FVector Location, bool& bIsInField) const
{
	const int32 Cell = State ? GetCellIndexAt(Location) : INDEX_NONE;
	bIsInField = Cell != INDEX_NONE;
	return bIsInField ? State->GetCellState(Cell, Farm->GetFarmTime(), GetCellGrowthDuration(Cell)) : ECropCellState::Grass;
}

bool AFarmField::IsLocationInField(FVector Location) const
{
	const FVector Local = GetFieldTransform().InverseTransformPosition(Location);
	return FMath::Abs(Local.X) <= GridDimensions.X * CellSize * 0.5f
		&& FMath::Abs(Local.Y) <= GridDimensions.Y * CellSize * 0.5f;
}

AFarmField* AFarmField::FindFieldAtLocation(const UObject* WorldContextObject, FVector Location)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
	const UFarmSubsystem* FarmSubsystem = World ? World->GetSubsystem<UFarmSubsystem>() : nullptr;
	return FarmSubsystem ? FarmSubsystem->FindFieldAtLocation(Location) : nullptr;
}

// -------------------------------------------------------------------------
// Affichage par bloc
// -------------------------------------------------------------------------

int32 AFarmField::ComputeVisualStage(float Progress, int32 NumStages)
{
	if (NumStages <= 1)
	{
		return 0;
	}
	if (Progress >= 1.f)
	{
		return NumStages - 1;
	}
	return FMath::Clamp(FMath::FloorToInt(Progress * (NumStages - 1)), 0, NumStages - 2);
}

void AFarmField::RefreshVisuals(double BudgetMs)
{
	if (!State)
	{
		return;
	}

	const double Now = Farm->GetFarmTime();
	const double StartTime = FPlatformTime::Seconds();
	const double Deadline = StartTime + BudgetMs / 1000.0;
	int32 NumRebuilt = 0;

	// Passe 0 : blocs modifiés par un outil (le joueur doit voir son travail tout de suite)
	// Passe 1 : blocs dont une plante change d'étape (peut attendre quelques images)
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		for (int32 Chunk = 0; Chunk < ChunkVisuals.Num(); ++Chunk)
		{
			const FFieldChunkVisual& Visual = ChunkVisuals[Chunk];
			const bool bModified = Visual.RenderedRevision != State->GetChunkRevision(Chunk);
			const bool bNeedsRebuild = (Pass == 0) ? bModified : (Now >= Visual.NextStageTime);
			if (!bNeedsRebuild)
			{
				continue;
			}

			// Au moins un bloc par appel pour toujours avancer, puis arrêt une fois le budget dépassé
			if (NumRebuilt > 0 && FPlatformTime::Seconds() >= Deadline)
			{
				Pass = 2;
				break;
			}

			RebuildChunk(Chunk);
			++NumRebuilt;
		}
	}

	// Signale les reconstructions assez longues pour se voir à l'écran
	const double ElapsedMs = (FPlatformTime::Seconds() - StartTime) * 1000.0;
	if (ElapsedMs >= 5.0)
	{
		UE_LOG(LogFarming, Log, TEXT("%s : %d bloc(s) reconstruit(s) en %.1f ms"), *GetName(), NumRebuilt, ElapsedMs);
	}
}

void AFarmField::RunBenchmark(UCropData* Crop)
{
	if (!State || !Crop)
	{
		return;
	}

	const uint8 CropIndex = Farm->GetCropIndex(Crop);
	const double Now = Farm->GetFarmTime();
	const int32 NumCells = State->NumCells();

	const double T0 = FPlatformTime::Seconds();
	for (int32 Cell = 0; Cell < NumCells; ++Cell)
	{
		State->Plow(Cell);
	}
	const double T1 = FPlatformTime::Seconds();
	for (int32 Cell = 0; Cell < NumCells; ++Cell)
	{
		State->Seed(Cell, CropIndex, Now);
	}
	const double T2 = FPlatformTime::Seconds();

	// Premier affichage : inclut la mesure du sol de chaque bloc
	RefreshVisuals(TNumericLimits<double>::Max());
	const double T3 = FPlatformTime::Seconds();

	// Second affichage forcé : reconstruction seule, sol déjà mesuré
	for (FFieldChunkVisual& Visual : ChunkVisuals)
	{
		Visual.RenderedRevision = 0;
	}
	RefreshVisuals(TNumericLimits<double>::Max());
	const double T4 = FPlatformTime::Seconds();

	int32 NumInstances = 0;
	int32 NumComponents = 0;
	for (const FFieldChunkVisual& Visual : ChunkVisuals)
	{
		for (const TPair<int32, TObjectPtr<UInstancedStaticMeshComponent>>& Pair : Visual.Components)
		{
			NumInstances += Pair.Value->GetInstanceCount();
			++NumComponents;
		}
	}

	const FString Report = FString::Printf(
		TEXT("Benchmark %s : %d cases, %d blocs, données %.1f Mo | labour %.1f ms, semis %.1f ms | affichage avec sol %.0f ms, sans sol %.0f ms | %d instances, %d composants"),
		*GetName(), NumCells, State->NumChunks(), NumCells * 6.0 / (1024.0 * 1024.0),
		(T1 - T0) * 1000.0, (T2 - T1) * 1000.0, (T3 - T2) * 1000.0, (T4 - T3) * 1000.0, NumInstances, NumComponents);

	UE_LOG(LogFarming, Log, TEXT("%s"), *Report);
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 60.f, FColor::Green, Report);
	}
}

// Commande console : Farm.Benchmark [chemin du Data Asset de culture]
static FAutoConsoleCommandWithWorldAndArgs GFarmBenchmarkCommand(
	TEXT("Farm.Benchmark"),
	TEXT("Laboure et sème toutes les cases des champs chargés, puis affiche les temps mesurés."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
	{
		const FString CropPath = Args.Num() > 0 ? Args[0] : TEXT("/Game/Farming/DA_Ble.DA_Ble");
		UCropData* Crop = LoadObject<UCropData>(nullptr, *CropPath);
		if (!Crop || !World)
		{
			UE_LOG(LogFarming, Error, TEXT("Farm.Benchmark : culture introuvable (%s)"), *CropPath);
			return;
		}

		for (TActorIterator<AFarmField> It(World); It; ++It)
		{
			It->RunBenchmark(Crop);
		}
	}));

void AFarmField::SampleChunkGround(int32 Chunk, FFieldChunkVisual& Visual) const
{
	constexpr int32 CS = FFarmFieldState::ChunkSize;
	Visual.GroundZ.Init(0.f, CS * CS);

	const FIntPoint ChunkDims = State->GetChunkDims();
	const int32 X0 = (Chunk % ChunkDims.X) * CS;
	const int32 Y0 = (Chunk / ChunkDims.X) * CS;
	const FTransform FieldXf = GetFieldTransform();

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(FarmFieldGround), false, this);
	const FCollisionObjectQueryParams ObjectParams(ECC_WorldStatic);

	for (int32 LY = 0; LY < CS && Y0 + LY < GridDimensions.Y; ++LY)
	{
		for (int32 LX = 0; LX < CS && X0 + LX < GridDimensions.X; ++LX)
		{
			const FVector Center = GetCellLocalCenter((Y0 + LY) * GridDimensions.X + (X0 + LX));
			const FVector Start = FieldXf.TransformPosition(FVector(Center.X, Center.Y, GroundTraceHalfHeight));
			const FVector End = FieldXf.TransformPosition(FVector(Center.X, Center.Y, -GroundTraceHalfHeight));

			FHitResult Hit;
			if (GetWorld()->LineTraceSingleByObjectType(Hit, Start, End, ObjectParams, QueryParams))
			{
				Visual.GroundZ[LY * CS + LX] = FieldXf.InverseTransformPosition(Hit.ImpactPoint).Z;
			}
		}
	}
}

UInstancedStaticMeshComponent* AFarmField::GetOrCreateChunkComponent(FFieldChunkVisual& Visual, int32 Key, UStaticMesh* Mesh)
{
	if (TObjectPtr<UInstancedStaticMeshComponent>* Existing = Visual.Components.Find(Key))
	{
		return *Existing;
	}

	UInstancedStaticMeshComponent* ISM = NewObject<UInstancedStaticMeshComponent>(this, NAME_None, RF_Transient);
	ISM->SetStaticMesh(Mesh);
	ISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ISM->SetCanEverAffectNavigation(false);

	if (Key == FarmFieldConstants::PlowedGroundKey)
	{
		ISM->SetCastShadow(false);
		if (PlowedGroundMaterial)
		{
			ISM->SetMaterial(0, PlowedGroundMaterial);
		}
	}
	else if (PlantCullDistance > 0.f)
	{
		ISM->SetCullDistances(FMath::RoundToInt(PlantCullDistance * 0.8f), FMath::RoundToInt(PlantCullDistance));
	}

	ISM->SetupAttachment(Root);
	ISM->RegisterComponent();
	AddInstanceComponent(ISM);

	Visual.Components.Add(Key, ISM);
	return ISM;
}

void AFarmField::RebuildChunk(int32 Chunk)
{
	constexpr int32 CS = FFarmFieldState::ChunkSize;
	FFieldChunkVisual& Visual = ChunkVisuals[Chunk];

	const FIntPoint ChunkDims = State->GetChunkDims();
	const int32 X0 = (Chunk % ChunkDims.X) * CS;
	const int32 Y0 = (Chunk / ChunkDims.X) * CS;
	const double Now = Farm->GetFarmTime();
	const FTransform FieldXf = GetFieldTransform();
	const float PlowedScale = CellSize / FarmFieldConstants::PlowedGroundMeshReferenceSize;

	TMap<int32, TArray<FTransform>> Groups;
	double NextStageTime = TNumericLimits<double>::Max();

	for (int32 LY = 0; LY < CS && Y0 + LY < GridDimensions.Y; ++LY)
	{
		for (int32 LX = 0; LX < CS && X0 + LX < GridDimensions.X; ++LX)
		{
			const int32 Cell = (Y0 + LY) * GridDimensions.X + (X0 + LX);
			const uint8 CropIndex = State->GetCrop(Cell);
			if (State->GetSoil(Cell) == ESoilWork::Unworked && CropIndex == FFarmFieldState::NoCrop)
			{
				continue;
			}

			// Hauteur du sol mesurée une seule fois par bloc, au premier contenu
			if (Visual.GroundZ.IsEmpty())
			{
				SampleChunkGround(Chunk, Visual);
			}

			FVector LocalCenter = GetCellLocalCenter(Cell);
			LocalCenter.Z = Visual.GroundZ[LY * CS + LX];

			if (PlowedGroundMesh && State->GetSoil(Cell) == ESoilWork::Plowed)
			{
				const FVector WorldPos = FieldXf.TransformPosition(LocalCenter + FVector(0.f, 0.f, FarmFieldConstants::PlowedGroundZOffset));
				Groups.FindOrAdd(FarmFieldConstants::PlowedGroundKey).Emplace(FieldXf.GetRotation(), WorldPos, FVector(PlowedScale, PlowedScale, 1.f));
			}

			const UCropData* Crop = Farm->GetCrop(CropIndex);
			const int32 NumStages = Crop ? Crop->GrowthStageMeshes.Num() : 0;
			if (NumStages == 0)
			{
				continue;
			}

			const float Progress = State->GetGrowthProgress(Cell, Now, Crop->GrowthDuration);
			const int32 Stage = ComputeVisualStage(Progress, NumStages);

			// Prochain changement d'étape de cette plante
			if (NumStages > 1 && Stage < NumStages - 1)
			{
				const double StageChange = State->GetSowTime(Cell) + Crop->GrowthDuration * static_cast<double>(Stage + 1) / (NumStages - 1);
				NextStageTime = FMath::Min(NextStageTime, StageChange);
			}

			// Variation déterministe par case (stable d'une reconstruction à l'autre)
			FRandomStream Random(Cell * 7919 + 13);
			const float Yaw = bRandomPlantYaw ? Random.FRandRange(0.f, 360.f) : 0.f;
			const float Scale = Random.FRandRange(PlantScaleRange.X, PlantScaleRange.Y);
			const FQuat Rotation = FieldXf.GetRotation() * FQuat(FVector::UpVector, FMath::DegreesToRadians(Yaw));

			Groups.FindOrAdd((static_cast<int32>(CropIndex) << 8) | Stage).Emplace(Rotation, FieldXf.TransformPosition(LocalCenter), FVector(Scale));
		}
	}

	// Vide les composants du bloc, puis ajoute chaque groupe en un seul appel
	for (TPair<int32, TObjectPtr<UInstancedStaticMeshComponent>>& Pair : Visual.Components)
	{
		Pair.Value->ClearInstances();
	}

	for (TPair<int32, TArray<FTransform>>& Group : Groups)
	{
		UStaticMesh* Mesh = PlowedGroundMesh;
		if (Group.Key != FarmFieldConstants::PlowedGroundKey)
		{
			Mesh = Farm->GetCrop(static_cast<uint8>(Group.Key >> 8))->GrowthStageMeshes[Group.Key & 0xFF];
		}
		GetOrCreateChunkComponent(Visual, Group.Key, Mesh)->AddInstances(Group.Value, false, true);
	}

	Visual.NextStageTime = NextStageTime;
	Visual.RenderedRevision = State->GetChunkRevision(Chunk);
}

void AFarmField::DrawDebugCells() const
{
	if (!State)
	{
		return;
	}

	const FTransform FieldXf = GetFieldTransform();
	const double Now = Farm->GetFarmTime();

	for (int32 Cell = 0; Cell < State->NumCells(); ++Cell)
	{
		FColor Color;
		switch (State->GetCellState(Cell, Now, GetCellGrowthDuration(Cell)))
		{
		case ECropCellState::Plowed:	Color = FColor(110, 70, 30);	break;
		case ECropCellState::Seeded:	Color = FColor::Yellow;			break;
		case ECropCellState::Growing:	Color = FColor::Green;			break;
		case ECropCellState::Ready:		Color = FColor::Orange;			break;
		default:						continue; // L'herbe n'est pas dessinée
		}

		// Hauteur du sol mesurée pour l'affichage du bloc
		constexpr int32 CS = FFarmFieldState::ChunkSize;
		const TArray<float>& GroundZ = ChunkVisuals[State->GetChunkOfCell(Cell)].GroundZ;
		const int32 LocalIndex = ((Cell / GridDimensions.X) % CS) * CS + (Cell % GridDimensions.X) % CS;
		FVector LocalPos = GetCellLocalCenter(Cell);
		LocalPos.Z = (GroundZ.IsValidIndex(LocalIndex) ? GroundZ[LocalIndex] : 0.f) + 20.f;

		const FVector WorldPos = FieldXf.TransformPosition(LocalPos);
		DrawDebugPoint(GetWorld(), WorldPos, 10.f, Color, false, FarmFieldConstants::VisualUpdateInterval * 1.1f);
	}
}
