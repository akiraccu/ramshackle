#include "RamMovementComponent.h"
#include "Components/PrimitiveComponent.h"

URamMovementComponent::URamMovementComponent()
{
	MaxWalkSpeed = 540.f;
	MaxWalkSpeedCrouched = 290.f;
	MaxAcceleration = 4200.f;
	BrakingDecelerationWalking = 3200.f;
	GroundFriction = 9.f;
	JumpZVelocity = 620.f;
	GravityScale = 1.55f;
	AirControl = DefaultAirControl;
	RotationRate = FRotator(0.f, 900.f, 0.f);
	bUseControllerDesiredRotation = true;
	bOrientRotationToMovement = false;
	SetWalkableFloorAngle(50.f);
	NavAgentProps.bCanCrouch = true;
	SetCrouchedHalfHeight(62.f);
}

float URamMovementComponent::GetMaxSpeed() const
{
	if (AirState == ERamAirState::Skydiving) { return DiveLateral; }
	if (AirState == ERamAirState::Gliding) { return GlideLateral; }
	if (IsCrouching()) { return MaxWalkSpeedCrouched; }
	const float Dry = bAiming ? AimSpeed : bWantsSprint ? SprintSpeed : RunSpeed;
	return IsWading() ? Dry * 0.6f : Dry;
}

FVector URamMovementComponent::NewFallVelocity(const FVector& InitialVelocity, const FVector& Gravity, float DeltaTime) const
{
	if (AirState == ERamAirState::Grounded)
	{
		return Super::NewFallVelocity(InitialVelocity, Gravity, DeltaTime);
	}

	// Ease towards a fixed fall speed instead of accelerating without limit.
	const bool bGliding = AirState == ERamAirState::Gliding;
	const float TargetFall = bGliding ? GlideFall : FMath::Lerp(DiveFallSlow, DiveFallFast, DiveSteepness);
	FVector Result = InitialVelocity;
	Result.Z = FMath::FInterpTo(InitialVelocity.Z, -TargetFall, DeltaTime, bGliding ? 3.f : 0.9f);
	return Result;
}

bool URamMovementComponent::IsWading() const
{
	// The sea lies at zero. Anything deeper than a shin slows a fighter down.
	return UpdatedComponent && AirState == ERamAirState::Grounded && GetActorFeetLocation().Z < -45.f;
}

void URamMovementComponent::SetAirState(ERamAirState NewState)
{
	AirState = NewState;
	const bool bAirborne = NewState != ERamAirState::Grounded;
	AirControl = bAirborne ? 1.f : DefaultAirControl;
	BrakingDecelerationFalling = bAirborne ? 700.f : 0.f;
	if (bAirborne && MovementMode != MOVE_Falling) { SetMovementMode(MOVE_Falling); }
	// Divers pass through one another. Otherwise coming down on someone's head counts as landing, hundreds of metres up.
	if (UPrimitiveComponent* Capsule = Cast<UPrimitiveComponent>(UpdatedComponent.Get())) { Capsule->SetCollisionResponseToChannel(ECC_Pawn, bAirborne ? ECR_Ignore : ECR_Block); }
}
