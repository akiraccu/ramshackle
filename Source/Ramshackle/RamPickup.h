#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RamItems.h"
#include "RamPickup.generated.h"

class UStaticMeshComponent;

/** An item lying in the world. */
UCLASS()
class RAMSHACKLE_API ARamPickup : public AActor
{
	GENERATED_BODY()
public:
	ARamPickup();
	virtual void Tick(float DeltaSeconds) override;
	void SetStack(const FRamStack& InStack, int32 InAmmo);
	static ARamPickup* Drop(UWorld* World, const FVector& Where, const FRamStack& Stack, int32 Ammo = 0);

	const FRamStack& GetStack() const { return Stack; }
	int32 GetAmmo() const { return Ammo; }

private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Mesh;
	UPROPERTY() FRamStack Stack;
	int32 Ammo = 0;
};
