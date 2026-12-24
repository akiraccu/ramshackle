#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "RamVitals.generated.h"

DECLARE_MULTICAST_DELEGATE_OneParam(FRamDied, AController* /*Killer*/);

/** Health and shield, each out of 100. Shield soaks damage first unless the source goes around it. */
UCLASS()
class RAMSHACKLE_API URamVitals : public UActorComponent
{
	GENERATED_BODY()
public:
	/** Returns the damage actually dealt. */
	float Hurt(float Amount, bool bIgnoreShield, AController* From);
	void Restore(float AddHealth, float HealthCap, float AddShield, float ShieldCap);

	bool IsAlive() const { return Health > 0.f; }
	float GetHealth() const { return Health; }
	float GetShield() const { return Shield; }
	FRamDied OnDied;

private:
	float Health = 100.f;
	float Shield = 0.f;
};
