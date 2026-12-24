#pragma once
#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "RamTypes.h"
#include "RamMovementComponent.generated.h"

/** Ground speeds plus skydive and glide, built on the stock falling mode. Speeds are cm/s. */
UCLASS()
class RAMSHACKLE_API URamMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	URamMovementComponent();

	virtual float GetMaxSpeed() const override;
	virtual FVector NewFallVelocity(const FVector& InitialVelocity, const FVector& Gravity, float DeltaTime) const override;

	void SetAirState(ERamAirState NewState);
	bool IsWading() const;
	ERamAirState GetAirState() const { return AirState; }

	/** 0 = level, 1 = looking straight down. Steeper means a faster dive. */
	void SetDiveSteepness(float Steepness) { DiveSteepness = FMath::Clamp(Steepness, 0.f, 1.f); }

	bool bWantsSprint = false;
	bool bAiming = false;

	UPROPERTY(EditAnywhere, Category = "Ramshackle|Ground") float RunSpeed = 540.f;
	UPROPERTY(EditAnywhere, Category = "Ramshackle|Ground") float SprintSpeed = 760.f;
	UPROPERTY(EditAnywhere, Category = "Ramshackle|Ground") float AimSpeed = 340.f;
	UPROPERTY(EditAnywhere, Category = "Ramshackle|Air") float DiveFallSlow = 2600.f;
	UPROPERTY(EditAnywhere, Category = "Ramshackle|Air") float DiveFallFast = 5200.f;
	UPROPERTY(EditAnywhere, Category = "Ramshackle|Air") float DiveLateral = 2200.f;
	UPROPERTY(EditAnywhere, Category = "Ramshackle|Air") float GlideFall = 650.f;
	UPROPERTY(EditAnywhere, Category = "Ramshackle|Air") float GlideLateral = 1500.f;

private:
	ERamAirState AirState = ERamAirState::Grounded;
	float DiveSteepness = 0.f;
	float DefaultAirControl = 0.45f;
};
