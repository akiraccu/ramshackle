#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RamStorm.generated.h"

class UAudioComponent;
class UStaticMeshComponent;

/** The Ashfall: a wall of volcanic ash that waits, then closes on a smaller circle, again and again. */
UCLASS()
class RAMSHACKLE_API ARamStorm : public AActor
{
	GENERATED_BODY()
public:
	ARamStorm();
	virtual void Tick(float DeltaSeconds) override;
	void Begin();

	bool IsActive() const { return Phase >= 0; }
	bool IsClosing() const { return bClosing; }
	int32 GetPhase() const { return Phase; }
	float GetTimeLeft() const { return TimeLeft; }
	FVector2D GetCentre() const { return Centre; }
	float GetRadius() const { return Radius; }
	FVector2D GetNextCentre() const { return NextCentre; }
	float GetNextRadius() const { return NextRadius; }
	bool IsOutside(const FVector& Where) const { return FVector2D::Distance(FVector2D(Where), Centre) > Radius; }

private:
	void EnterPhase(int32 NewPhase);
	void PlaceWall();

	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Wall;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Roar;
	int32 Phase = -1;
	bool bClosing = false;
	float TimeLeft = 0.f;
	float HurtIn = 1.f;
	FVector2D Centre = FVector2D::ZeroVector, FromCentre = FVector2D::ZeroVector, NextCentre = FVector2D::ZeroVector;
	float Radius = 120000.f, FromRadius = 120000.f, NextRadius = 120000.f;
};
