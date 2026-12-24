#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RamScenery.generated.h"

class UHierarchicalInstancedStaticMeshComponent;

/** Trees, rocks and buildings, laid out from a data file. Trees and rocks wear out as they are harvested. */
UCLASS()
class RAMSHACKLE_API ARamScenery : public AActor
{
	GENERATED_BODY()
public:
	ARamScenery();
	void Load();
	virtual float TakeDamage(float Amount, const FDamageEvent& Event, AController* EventInstigator, AActor* Causer) override;
	const TArray<FVector>& GetLootSpots() const { return LootSpots; }

private:
	struct FKind { float Health = 100.f; TMap<int32, float> Left; };
	TMap<const UPrimitiveComponent*, FKind> Kinds;
	TArray<FVector> LootSpots;
};
