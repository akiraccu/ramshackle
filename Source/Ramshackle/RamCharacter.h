#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "RamTypes.h"
#include "RamCharacter.generated.h"

class UAudioComponent;
class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class URamArsenal;
class URamBuildComponent;
class URamMovementComponent;
class URamVitals;
class USpringArmComponent;
class UStaticMeshComponent;
struct FInputActionValue;

UCLASS(Config = Game)
class RAMSHACKLE_API ARamCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ARamCharacter(const FObjectInitializer& ObjectInitializer);

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void Landed(const FHitResult& Hit) override;

	void BeginSkydive();

	/** Ride along with the drop craft until Unboard throws the fighter clear. */
	void Board(AActor* Craft);
	void Unboard(const FVector& Heading);
	bool IsAboard() const { return bAboard; }

	FString FighterName;

	/** Console helper: lift the player this many metres and start a dive. */
	UFUNCTION(Exec) void RamDrop(float Metres = 600.f);

	/** Console helper: fill up on every building material. */
	UFUNCTION(Exec) void RamStock();

	URamMovementComponent* GetRamMovement() const;
	URamBuildComponent* GetBuild() const { return Build; }
	URamArsenal* GetArsenal() const { return Arsenal; }
	URamVitals* GetVitals() const { return Vitals; }

	virtual float TakeDamage(float Amount, const FDamageEvent& Event, AController* EventInstigator, AActor* Causer) override;

	/** Console helper: one of every gun, healing items and ammunition. */
	UFUNCTION(Exec) void RamArm();
	float GetEnergy() const { return Energy; }
	/** When this fighter was last hurt, and from where. */
	double HurtAt = -10.0;
	FVector HurtFrom = FVector::ZeroVector;
	bool bHurtAimed = false;

	/** Guns are modelled a little large so that they read well on the ground. */
	static constexpr float HeldGunScale = 0.88f;
	/** Where shots appear to leave the gun in hand. */
	FVector GetMuzzle() const;
	void ShowShot();
	void ShowSwing();

protected:
	UPROPERTY(VisibleAnywhere, Category = "Ramshackle") TObjectPtr<USpringArmComponent> CameraArm;
	UPROPERTY(VisibleAnywhere, Category = "Ramshackle") TObjectPtr<UCameraComponent> Camera;
	UPROPERTY(VisibleAnywhere, Category = "Ramshackle") TObjectPtr<URamBuildComponent> Build;
	UPROPERTY(VisibleAnywhere, Category = "Ramshackle") TObjectPtr<URamArsenal> Arsenal;
	UPROPERTY(VisibleAnywhere, Category = "Ramshackle") TObjectPtr<URamVitals> Vitals;
	UPROPERTY(VisibleAnywhere, Category = "Ramshackle") TObjectPtr<UStaticMeshComponent> InHand;
	UPROPERTY(VisibleAnywhere, Category = "Ramshackle") TObjectPtr<UStaticMeshComponent> Kite;

	/** Degrees turned per mouse count. */
	UPROPERTY(Config, EditAnywhere, Category = "Ramshackle") float MouseSensitivity = 0.07f;
	UPROPERTY(EditAnywhere, Category = "Ramshackle") float HipFov = 88.f;
	UPROPERTY(EditAnywhere, Category = "Ramshackle") float AimFov = 62.f;
	/** The glider opens by itself at this height above ground, in metres. */
	UPROPERTY(EditAnywhere, Category = "Ramshackle") float AutoGlideHeight = 90.f;
	UPROPERTY(EditAnywhere, Category = "Ramshackle") float SafeFallMetres = 9.f;

private:
	void BuildInput();
	void OnMove(const FInputActionValue& Value);
	void OnLook(const FInputActionValue& Value);
	void OnJumpPressed();
	void OnJumpReleased();
	void OnCrouchPressed();
	void OnSprintPressed() { bSprintHeld = true; }
	void OnSprintReleased() { bSprintHeld = false; }
	void OnAimPressed();
	void OnFirePressed();
	void OnFireReleased();
	void OnPiecePressed(ERamPiece Piece);
	void OnEditPressed();
	void OnRotatePressed();
	void OnToolPressed();
	void OnSlotPressed(int32 Slot);
	void OnUsePressed();
	void HandleDeath(AController* Killer);
	void OnAimReleased() { bAimHeld = false; }

	float HeightAboveGround() const;
	void UpdateSprint(float DeltaSeconds);
	void UpdateAir();
	void Dress();
	void UpdateHand();
	void UpdateSteps(float DeltaSeconds);
	void UpdateWind(float DeltaSeconds);
	void UpdateCamera(float DeltaSeconds);

	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> InputContext;
	UPROPERTY(Transient) TObjectPtr<UInputAction> MoveAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> LookAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> JumpAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> CrouchAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> SprintAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> AimAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> FireAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> EditAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> RotateAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> ToolAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> UseAction;
	UPROPERTY(Transient) TArray<TObjectPtr<UInputAction>> SlotActions;
	UPROPERTY(Transient) TArray<TObjectPtr<UInputAction>> PieceActions;

	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Wind;
	float WindShown = 0.f;
	bool bAboard = false;
	bool bSprintHeld = false;
	bool bAimHeld = false;
	float Energy = 100.f;
	float EnergyRegenDelay = 0.f;
	float FallApexZ = 0.f;
	float StepTravel = 0.f;
	int32 ShownItem = -1;
};
