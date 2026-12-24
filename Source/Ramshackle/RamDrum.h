#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RamItems.h"
#include "RamDrum.generated.h"

class UStaticMeshComponent;

/** A supply drum. Opening one scatters a gun, a healing item and some building material. */
UCLASS()
class RAMSHACKLE_API ARamDrum : public AActor
{
	GENERATED_BODY()
public:
	ARamDrum();
	virtual void BeginPlay() override;
	void Open(AActor* Opener);

	static FRamStack RollGun(int32 Luck);
	static FRamStack RollHealing();
	static int32 AmmoFor(const FRamStack& Gun) { return Gun.Def().Magazine * 2; }

private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Mesh;
};
