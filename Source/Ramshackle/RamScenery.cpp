#include "RamScenery.h"
#include "RamArt.h"
#include "Ramshackle.h"
#include "Components/BoxComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "RamSparks.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

ARamScenery::ARamScenery()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void ARamScenery::Load()
{
	FString Text;
	TSharedPtr<FJsonObject> Root;
	const FString File = FPaths::ProjectContentDir() / TEXT("Ramshackle/Data/scenery.json");
	if (!FFileHelper::LoadFileToString(Text, *File) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root)
	{
		UE_LOG(LogRamshackle, Error, TEXT("Cannot read %s"), *File);
		return;
	}

	// A shelf under the sea, so that nobody can walk down out of sight: the water is waist deep everywhere.
	UBoxComponent* Shelf = NewObject<UBoxComponent>(this);
	Shelf->SetBoxExtent(FVector(300000.f, 300000.f, 50.f));
	Shelf->SetCollisionProfileName(TEXT("BlockAll"));
	Shelf->ComponentTags.Add(TEXT("Water"));
	Shelf->SetupAttachment(GetRootComponent());
	Shelf->SetRelativeLocation(FVector(0.f, 0.f, -160.f));
	Shelf->RegisterComponent();

	int32 Scattered = 0;
	for (const TSharedPtr<FJsonValue>& Value : Root->GetArrayField(TEXT("props")))
	{
		const TSharedPtr<FJsonObject> Kind = Value->AsObject();
		UHierarchicalInstancedStaticMeshComponent* Mesh = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		Mesh->SetStaticMesh(RamArt::Mesh(*Kind->GetStringField(TEXT("mesh"))));
		Mesh->SetCollisionProfileName(TEXT("BlockAll"));
		Mesh->ComponentTags.Add(FName(*Kind->GetStringField(TEXT("tag"))));
		Mesh->SetCullDistances(45000, 60000);
		Mesh->SetupAttachment(GetRootComponent());

		TArray<FTransform> Where;
		for (const TSharedPtr<FJsonValue>& Entry : Kind->GetArrayField(TEXT("at")))
		{
			const TArray<TSharedPtr<FJsonValue>>& N = Entry->AsArray();
			Where.Emplace(FRotator(0.f, N[3]->AsNumber(), 0.f), FVector(N[0]->AsNumber(), N[1]->AsNumber(), N[2]->AsNumber()) * 100.f, FVector(N[4]->AsNumber()));
		}
		Mesh->AddInstances(Where, false, true);
		Mesh->RegisterComponent();
		Kinds.Add(Mesh).Health = Kind->GetNumberField(TEXT("health"));
		Scattered += Where.Num();
	}

	const TArray<TSharedPtr<FJsonValue>>& Buildings = Root->GetArrayField(TEXT("buildings"));
	for (const TSharedPtr<FJsonValue>& Value : Buildings)
	{
		const TSharedPtr<FJsonObject> Entry = Value->AsObject();
		UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(this);
		Mesh->SetStaticMesh(RamArt::Mesh(*Entry->GetStringField(TEXT("mesh"))));
		Mesh->SetCollisionProfileName(TEXT("BlockAll"));
		Mesh->ComponentTags.Add(FName(*Entry->GetStringField(TEXT("tag"))));
		Mesh->SetupAttachment(GetRootComponent());
		Mesh->SetRelativeLocationAndRotation(FVector(Entry->GetNumberField(TEXT("x")), Entry->GetNumberField(TEXT("y")), Entry->GetNumberField(TEXT("z"))) * 100.f, FRotator(0.f, Entry->GetNumberField(TEXT("yaw")), 0.f));
		Mesh->RegisterComponent();
	}
	for (const TSharedPtr<FJsonValue>& Value : Root->GetArrayField(TEXT("loot")))
	{
		const TArray<TSharedPtr<FJsonValue>>& N = Value->AsArray();
		LootSpots.Emplace(N[0]->AsNumber() * 100.0, N[1]->AsNumber() * 100.0, N[2]->AsNumber() * 100.0);
	}
	UE_LOG(LogRamshackle, Log, TEXT("Scenery: %d trees and rocks, %d buildings, %d loot spots"), Scattered, Buildings.Num(), LootSpots.Num());
}

float ARamScenery::TakeDamage(float Amount, const FDamageEvent& Event, AController* EventInstigator, AActor* Causer)
{
	if (!Event.IsOfType(FPointDamageEvent::ClassID)) { return 0.f; }
	const FHitResult& Hit = static_cast<const FPointDamageEvent&>(Event).HitInfo;
	FKind* Kind = Kinds.Find(Hit.GetComponent());
	UHierarchicalInstancedStaticMeshComponent* Mesh = Cast<UHierarchicalInstancedStaticMeshComponent>(Hit.GetComponent());
	if (!Kind || !Mesh || Hit.Item == INDEX_NONE) { return 0.f; }

	float& Left = Kind->Left.FindOrAdd(Hit.Item, Kind->Health);
	Left -= Amount;
	if (Left <= 0.f)
	{
		// Sink it out of sight. Removing it would renumber its neighbours.
		FTransform Where;
		Mesh->GetInstanceTransform(Hit.Item, Where, true);
		if (ARamSparks* Sparks = ARamSparks::Of(this))
		{
			const bool bWood = Mesh->ComponentHasTag(TEXT("Wood"));
			Sparks->Wreck(Mesh->GetStaticMesh()->GetBoundingBox().TransformBy(Where), bWood ? FLinearColor(0.05f, 0.27f, 0.21f) : FLinearColor(0.12f, 0.1f, 0.13f), 36, bWood ? 40.f : 30.f);
		}
		RamArt::PlayAt(this, Mesh->ComponentHasTag(TEXT("Wood")) ? TEXT("Break_Wood") : TEXT("Break_Stone"), Where.GetLocation(), 7000.f);
		Where.AddToTranslation(FVector(0.f, 0.f, -60000.f));
		Mesh->UpdateInstanceTransform(Hit.Item, Where, true, true, true);
	}
	return Amount;
}
