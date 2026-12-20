// Implémentation du gestionnaire de la ferme.

#include "FarmSubsystem.h"
#include "FarmField.h"
#include "FarmSettings.h"
#include "CropData.h"

void UFarmSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	TimeScale = GetDefault<UFarmSettings>()->TimeScale;
	UE_LOG(LogFarming, Log, TEXT("Ferme : vitesse du temps x%.1f"), TimeScale);
}

void UFarmSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	FarmTime += static_cast<double>(DeltaTime) * TimeScale;
}

TStatId UFarmSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UFarmSubsystem, STATGROUP_Tickables);
}

bool UFarmSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	// Uniquement en jeu (et en Play In Editor), pas dans le monde de l'éditeur
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UFarmSubsystem::SetTimeScale(float NewTimeScale)
{
	TimeScale = FMath::Max(0.f, NewTimeScale);
}

FFarmFieldState& UFarmSubsystem::GetOrCreateFieldState(const FGuid& FieldId, FIntPoint Dims)
{
	TUniquePtr<FFarmFieldState>& State = FieldStates.FindOrAdd(FieldId);
	if (!State.IsValid())
	{
		State = MakeUnique<FFarmFieldState>();
		State->Init(Dims);
	}
	else if (State->GetDims() != Dims)
	{
		UE_LOG(LogFarming, Warning, TEXT("Champ %s : taille changée, contenu remis à zéro"), *FieldId.ToString());
		State->Init(Dims);
	}
	return *State;
}

uint8 UFarmSubsystem::GetCropIndex(UCropData* Crop)
{
	if (!Crop)
	{
		return FFarmFieldState::NoCrop;
	}

	const int32 Existing = CropPalette.IndexOfByKey(Crop);
	if (Existing != INDEX_NONE)
	{
		return static_cast<uint8>(Existing + 1);
	}

	if (CropPalette.Num() >= MAX_uint8)
	{
		UE_LOG(LogFarming, Error, TEXT("Trop de cultures différentes (max %d)"), MAX_uint8);
		return FFarmFieldState::NoCrop;
	}

	CropPalette.Add(Crop);
	return static_cast<uint8>(CropPalette.Num());
}

UCropData* UFarmSubsystem::GetCrop(uint8 CropIndex) const
{
	return CropPalette.IsValidIndex(CropIndex - 1) ? CropPalette[CropIndex - 1] : nullptr;
}

void UFarmSubsystem::RegisterField(AFarmField* Field)
{
	LoadedFields.AddUnique(Field);
}

void UFarmSubsystem::UnregisterField(AFarmField* Field)
{
	LoadedFields.Remove(Field);
}

AFarmField* UFarmSubsystem::FindFieldAtLocation(const FVector& Location) const
{
	for (const TWeakObjectPtr<AFarmField>& Field : LoadedFields)
	{
		if (Field.IsValid() && Field->IsLocationInField(Location))
		{
			return Field.Get();
		}
	}
	return nullptr;
}
