#include "RamArt.h"
#include "Components/AudioComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Ramshackle.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/StrongObjectPtr.h"

UStaticMesh* RamArt::Mesh(const TCHAR* Name)
{
	const FString Path = FString::Printf(TEXT("/Game/Ramshackle/Props/%s.%s"), Name, Name);
	if (UStaticMesh* Found = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet)) { return Found; }
	return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
}

const TCHAR* RamArt::NameOf(ERamItem Item)
{
	switch (Item)
	{
	case ERamItem::Rattler: return TEXT("Rattler");
	case ERamItem::Stitcher: return TEXT("Stitcher");
	case ERamItem::Boiler: return TEXT("Boiler");
	case ERamItem::Longcase: return TEXT("Longcase");
	case ERamItem::PatchKit: return TEXT("PatchKit");
	case ERamItem::FizzTonic: return TEXT("FizzTonic");
	default: return TEXT("SalvageHook");
	}
}

const TCHAR* RamArt::NameOf(ERamMaterial Kind)
{
	return Kind == ERamMaterial::Wood ? TEXT("Wood") : Kind == ERamMaterial::Stone ? TEXT("Stone") : TEXT("Metal");
}

void RamArt::Preload()
{
	static TArray<TStrongObjectPtr<UObject>> Kept;
	if (Kept.Num() > 0) { return; }
	for (const TCHAR* Folder : { TEXT("/Game/Ramshackle/Props"), TEXT("/Game/Ramshackle/Sounds") })
	{
		TArray<UObject*> Found;
		EngineUtils::FindOrLoadAssetsByPath(Folder, Found, EngineUtils::ATL_Regular);
		for (UObject* Asset : Found) { Kept.Emplace(Asset); }
	}
	UE_LOG(LogRamshackle, Log, TEXT("Preloaded %d props and sounds"), Kept.Num());
}

USoundBase* RamArt::Sound(const TCHAR* Name)
{
	return LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Ramshackle/Sounds/%s.%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
}

void RamArt::Play(const UObject* Context, const TCHAR* Name, float Volume)
{
	if (USoundBase* Found = Sound(Name)) { UGameplayStatics::PlaySound2D(Context, Found, Volume, FMath::FRandRange(0.96f, 1.04f)); }
}

void RamArt::Hum(AActor* Owner, TObjectPtr<UAudioComponent>& Loop, const TCHAR* Name, float Volume, float Pitch)
{
	const bool bHeard = Volume > 0.01f;
	if (!Loop)
	{
		USoundBase* Found = bHeard ? Sound(Name) : nullptr;
		if (!Found) { return; }
		Loop = NewObject<UAudioComponent>(Owner);
		Loop->bAutoActivate = false;
		Loop->bAllowSpatialization = false;
		Loop->SetSound(Found);
		Loop->RegisterComponent();
	}
	if (Loop->IsPlaying() != bHeard) { if (bHeard) { Loop->Play(); } else { Loop->Stop(); } }
	if (bHeard) { Loop->SetVolumeMultiplier(Volume); Loop->SetPitchMultiplier(Pitch); }
}

void RamArt::PlayAt(const UObject* Context, const TCHAR* Name, const FVector& Where, float Reach, float Volume)
{
	USoundBase* Found = Sound(Name);
	if (!Found) { return; }
	// One shared falloff per distance, made the first time it is needed.
	static TMap<int32, TStrongObjectPtr<USoundAttenuation>> Falloffs;
	TStrongObjectPtr<USoundAttenuation>& Falloff = Falloffs.FindOrAdd(FMath::RoundToInt32(Reach));
	if (!Falloff)
	{
		Falloff.Reset(NewObject<USoundAttenuation>());
		Falloff->Attenuation.AttenuationShapeExtents = FVector(Reach * 0.04f);
		Falloff->Attenuation.FalloffDistance = Reach;
		Falloff->Attenuation.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
	}
	UGameplayStatics::PlaySoundAtLocation(Context, Found, Where, FRotator::ZeroRotator, Volume, FMath::FRandRange(0.94f, 1.06f), 0.f, Falloff.Get());
}
