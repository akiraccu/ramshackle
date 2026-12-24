#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RamMagpie.generated.h"

class UAudioComponent;
class UStaticMeshComponent;

/** The Magpie, a twin-rotor cargo barge that crosses the island once while everyone jumps. */
UCLASS()
class RAMSHACKLE_API ARamMagpie : public AActor
{
	GENERATED_BODY()
public:
	ARamMagpie();
	virtual void Tick(float DeltaSeconds) override;
	/** Picks a random straight course over the middle of the island. */
	void ChartCourse();
	/** Hang still in one spot, as the lobby's stage. */
	void Moor(const FVector& Where, const FRotator& Facing);

	/** 0 at the start of the crossing, 1 at the end. */
	float GetProgress() const { return Travelled / Length; }
	bool CanJump() const { return GetProgress() > 0.08f; }
	bool IsFinished() const { return GetProgress() >= 0.94f; }
	/** How far along the course the craft passes nearest to a point. */
	float ProgressNear(const FVector& Where) const;
	FVector GetStart() const { return Start; }
	FVector GetHeading() const { return Heading; }
	float GetLength() const { return Length; }

private:
	void Fit();

	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Rotors[2];
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Engine;
	bool bMoored = false;
	FVector Start = FVector::ZeroVector, Heading = FVector::ForwardVector;
	float Length = 240000.f, Travelled = 0.f, Speed = 5600.f;
};
