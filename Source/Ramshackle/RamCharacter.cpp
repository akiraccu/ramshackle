#include "RamCharacter.h"
#include "Ramshackle.h"
#include "RamArsenal.h"
#include "RamArt.h"
#include "RamAnimInstance.h"
#include "RamBuildComponent.h"
#include "RamDrum.h"
#include "RamGameMode.h"
#include "RamMovementComponent.h"
#include "RamVitals.h"
#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/LocalPlayer.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

ARamCharacter::ARamCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<URamMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(38.f, 94.f);
	bUseControllerRotationYaw = false;

	CameraArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraArm"));
	CameraArm->SetupAttachment(RootComponent);
	CameraArm->TargetArmLength = 300.f;
	CameraArm->SocketOffset = FVector(0.f, 62.f, 58.f);
	CameraArm->bUsePawnControlRotation = true;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraArm, USpringArmComponent::SocketName);
	Camera->SetFieldOfView(HipFov);

	Build = CreateDefaultSubobject<URamBuildComponent>(TEXT("Build"));
	Arsenal = CreateDefaultSubobject<URamArsenal>(TEXT("Arsenal"));
	Vitals = CreateDefaultSubobject<URamVitals>(TEXT("Vitals"));

	// The stock rig supplies the skeleton; the outfit goes on over it.
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> Body(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	if (Body.Succeeded()) { GetMesh()->SetSkeletalMeshAsset(Body.Object); }
	GetMesh()->SetAnimInstanceClass(URamAnimInstance::StaticClass());
	// Distant fighters may animate at a lower rate.
	GetMesh()->bEnableUpdateRateOptimizations = true;

	InHand = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("InHand"));
	InHand->SetupAttachment(GetMesh(), TEXT("hand_r"));
	InHand->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Kite = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Kite"));
	Kite->SetupAttachment(RootComponent);
	Kite->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -94.f), FRotator(0.f, -90.f, 0.f));
	Kite->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Kite->SetVisibility(false);

	// Shots test the body, limb by limb, rather than the movement capsule.
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Ignore);
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	GetMesh()->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Block);

	GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -94.f), FRotator(0.f, -90.f, 0.f));
}

URamMovementComponent* ARamCharacter::GetRamMovement() const
{
	return CastChecked<URamMovementComponent>(GetCharacterMovement());
}

void ARamCharacter::BeginPlay()
{
	Super::BeginPlay();
	FallApexZ = GetActorLocation().Z;
	Vitals->OnDied.AddUObject(this, &ARamCharacter::HandleDeath);

	static const TCHAR* First[] = { TEXT("Copper"), TEXT("Gale"), TEXT("Soot"), TEXT("Bramble"), TEXT("Tin"), TEXT("Marrow"), TEXT("Pepper"), TEXT("Flint"), TEXT("Quill"), TEXT("Rook") };
	static const TCHAR* Last[] = { TEXT("Kettle"), TEXT("Hatch"), TEXT("Pike"), TEXT("Lantern"), TEXT("Bolt"), TEXT("Thistle"), TEXT("Anvil"), TEXT("Skiff") };
	FighterName = FString(First[FMath::RandRange(0, 9)]) + Last[FMath::RandRange(0, 7)];

	if (!GetMesh()->GetSkeletalMeshAsset()) { UE_LOG(LogRamshackle, Error, TEXT("Body mesh MISSING")); }
	Kite->SetStaticMesh(RamArt::Mesh(TEXT("Storm_Kite")));
	Dress();
}

void ARamCharacter::Dress()
{
	const USkeletalMesh* Body = GetMesh()->GetSkeletalMeshAsset();
	if (!Body) { return; }

	static const FLinearColor Coats[] = { { 0.10f, 0.12f, 0.16f }, { 0.04f, 0.20f, 0.19f }, { 0.30f, 0.09f, 0.04f }, { 0.34f, 0.24f, 0.13f }, { 0.16f, 0.08f, 0.15f } };
	if (UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ramshackle/Materials/M_Cloth.M_Cloth")))
	{
		UMaterialInstanceDynamic* Coat = UMaterialInstanceDynamic::Create(Paint, this);
		Coat->SetVectorParameterValue(TEXT("Color"), Coats[FMath::RandRange(0, int32(UE_ARRAY_COUNT(Coats)) - 1)]);
		for (int32 Index = 0; Index < GetMesh()->GetNumMaterials(); ++Index) { GetMesh()->SetMaterial(Index, Coat); }
	}

	// Each piece is modelled in place on the resting body, so undo its bone's resting pose to hang it there.
	static const TPair<const TCHAR*, const TCHAR*> Outfit[] = {
		{ TEXT("Gear_Head"), TEXT("head") }, { TEXT("Gear_Chest"), TEXT("spine_05") }, { TEXT("Gear_Waist"), TEXT("spine_02") }, { TEXT("Gear_Belt"), TEXT("pelvis") },
		{ TEXT("Gear_Shoulder"), TEXT("clavicle_l") }, { TEXT("Gear_Shin_L"), TEXT("calf_l") }, { TEXT("Gear_Shin_R"), TEXT("calf_r") } };
	const FReferenceSkeleton& Bones = Body->GetRefSkeleton();
	for (const TPair<const TCHAR*, const TCHAR*>& Item : Outfit)
	{
		const int32 Bone = Bones.FindBoneIndex(Item.Value);
		if (Bone == INDEX_NONE) { UE_LOG(LogRamshackle, Warning, TEXT("No bone %s for %s"), Item.Value, Item.Key); continue; }
		FTransform Rest = FTransform::Identity;
		for (int32 Index = Bone; Index != INDEX_NONE; Index = Bones.GetParentIndex(Index)) { Rest = Rest * Bones.GetRefBonePose()[Index]; }
		UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this);
		Piece->SetStaticMesh(RamArt::Mesh(Item.Key));
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetupAttachment(GetMesh(), Item.Value);
		Piece->SetRelativeTransform(Rest.Inverse());
		Piece->RegisterComponent();
	}
}

void ARamCharacter::BuildInput()
{
	if (InputContext) { return; }
	InputContext = NewObject<UInputMappingContext>(this);

	auto MakeAction = [this](EInputActionValueType Type)
	{
		UInputAction* Action = NewObject<UInputAction>(this);
		Action->ValueType = Type;
		return Action;
	};
	MoveAction = MakeAction(EInputActionValueType::Axis2D);
	LookAction = MakeAction(EInputActionValueType::Axis2D);
	JumpAction = MakeAction(EInputActionValueType::Boolean);
	CrouchAction = MakeAction(EInputActionValueType::Boolean);
	SprintAction = MakeAction(EInputActionValueType::Boolean);
	AimAction = MakeAction(EInputActionValueType::Boolean);
	FireAction = MakeAction(EInputActionValueType::Boolean);
	EditAction = MakeAction(EInputActionValueType::Boolean);
	RotateAction = MakeAction(EInputActionValueType::Boolean);
	ToolAction = MakeAction(EInputActionValueType::Boolean);
	UseAction = MakeAction(EInputActionValueType::Boolean);
	for (int32 Index = 0; Index < URamArsenal::NumSlots; ++Index) { SlotActions.Add(MakeAction(EInputActionValueType::Boolean)); }
	for (int32 Index = 0; Index < 4; ++Index) { PieceActions.Add(MakeAction(EInputActionValueType::Boolean)); }

	auto MapMove = [this](const FKey& Key, bool bForwardAxis, bool bNegative)
	{
		FEnhancedActionKeyMapping& Mapping = InputContext->MapKey(MoveAction, Key);
		if (bForwardAxis) { Mapping.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(InputContext)); }
		if (bNegative) { Mapping.Modifiers.Add(NewObject<UInputModifierNegate>(InputContext)); }
	};
	MapMove(EKeys::W, true, false);
	MapMove(EKeys::S, true, true);
	MapMove(EKeys::D, false, false);
	MapMove(EKeys::A, false, true);

	InputContext->MapKey(LookAction, EKeys::Mouse2D);
	InputContext->MapKey(JumpAction, EKeys::SpaceBar);
	InputContext->MapKey(CrouchAction, EKeys::LeftControl);
	InputContext->MapKey(SprintAction, EKeys::LeftShift);
	InputContext->MapKey(AimAction, EKeys::RightMouseButton);
	InputContext->MapKey(FireAction, EKeys::LeftMouseButton);
	InputContext->MapKey(EditAction, EKeys::G);
	InputContext->MapKey(RotateAction, EKeys::R);
	InputContext->MapKey(ToolAction, EKeys::One);
	InputContext->MapKey(UseAction, EKeys::E);
	const FKey SlotKeys[URamArsenal::NumSlots] = { EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six };
	for (int32 Index = 0; Index < URamArsenal::NumSlots; ++Index) { InputContext->MapKey(SlotActions[Index], SlotKeys[Index]); }
	// Order follows ERamPiece: wall, floor, ramp, roof.
	const FKey PieceKeys[4] = { EKeys::Q, EKeys::C, EKeys::F, EKeys::X };
	for (int32 Index = 0; Index < 4; ++Index) { InputContext->MapKey(PieceActions[Index], PieceKeys[Index]); }
}

void ARamCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	BuildInput();

	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Input->AddMappingContext(InputContext, 0);
		}
	}

	UEnhancedInputComponent* Input = CastChecked<UEnhancedInputComponent>(PlayerInputComponent);
	Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ARamCharacter::OnMove);
	Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &ARamCharacter::OnLook);
	Input->BindAction(JumpAction, ETriggerEvent::Started, this, &ARamCharacter::OnJumpPressed);
	Input->BindAction(JumpAction, ETriggerEvent::Completed, this, &ARamCharacter::OnJumpReleased);
	Input->BindAction(CrouchAction, ETriggerEvent::Started, this, &ARamCharacter::OnCrouchPressed);
	Input->BindAction(SprintAction, ETriggerEvent::Started, this, &ARamCharacter::OnSprintPressed);
	Input->BindAction(SprintAction, ETriggerEvent::Completed, this, &ARamCharacter::OnSprintReleased);
	Input->BindAction(AimAction, ETriggerEvent::Started, this, &ARamCharacter::OnAimPressed);
	Input->BindAction(AimAction, ETriggerEvent::Completed, this, &ARamCharacter::OnAimReleased);
	Input->BindAction(FireAction, ETriggerEvent::Started, this, &ARamCharacter::OnFirePressed);
	Input->BindAction(FireAction, ETriggerEvent::Completed, this, &ARamCharacter::OnFireReleased);
	Input->BindAction(EditAction, ETriggerEvent::Started, this, &ARamCharacter::OnEditPressed);
	Input->BindAction(RotateAction, ETriggerEvent::Started, this, &ARamCharacter::OnRotatePressed);
	Input->BindAction(ToolAction, ETriggerEvent::Started, this, &ARamCharacter::OnToolPressed);
	Input->BindAction(UseAction, ETriggerEvent::Started, this, &ARamCharacter::OnUsePressed);
	for (int32 Index = 0; Index < URamArsenal::NumSlots; ++Index) { Input->BindAction(SlotActions[Index], ETriggerEvent::Started, this, &ARamCharacter::OnSlotPressed, Index); }
	for (int32 Index = 0; Index < 4; ++Index) { Input->BindAction(PieceActions[Index], ETriggerEvent::Started, this, &ARamCharacter::OnPiecePressed, ERamPiece(Index)); }
}

void ARamCharacter::OnMove(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	const FRotationMatrix Facing(FRotator(0.f, GetControlRotation().Yaw, 0.f));
	AddMovementInput(Facing.GetUnitAxis(EAxis::X), Axis.Y);
	AddMovementInput(Facing.GetUnitAxis(EAxis::Y), Axis.X);
}

void ARamCharacter::OnLook(const FInputActionValue& Value)
{
	if (!Controller) { return; }
	// Slow the mouse in step with zoom so aiming feels the same at any field of view.
	const FVector2D Delta = Value.Get<FVector2D>() * MouseSensitivity * (Camera->FieldOfView / HipFov);
	FRotator Rotation = Controller->GetControlRotation();
	Rotation.Yaw += Delta.X;
	Rotation.Pitch = FMath::Clamp(FRotator::NormalizeAxis(Rotation.Pitch) + Delta.Y, -85.f, 80.f);
	Controller->SetControlRotation(Rotation);
}

void ARamCharacter::OnJumpPressed()
{
	if (bAboard)
	{
		if (ARamGameMode* Mode = GetWorld()->GetAuthGameMode<ARamGameMode>()) { Mode->LeaveCraft(this); }
		return;
	}
	URamMovementComponent* Movement = GetRamMovement();
	switch (Movement->GetAirState())
	{
	case ERamAirState::Skydiving: Movement->SetAirState(ERamAirState::Gliding); break;
	case ERamAirState::Gliding:
		if (HeightAboveGround() > AutoGlideHeight) { Movement->SetAirState(ERamAirState::Skydiving); }
		break;
	default:
		if (bIsCrouched) { UnCrouch(); }
		if (CanJump()) { RamArt::Play(this, TEXT("Jump"), 0.5f); }
		Jump();
		break;
	}
}

void ARamCharacter::OnJumpReleased() { StopJumping(); }

void ARamCharacter::OnCrouchPressed()
{
	if (bIsCrouched) { UnCrouch(); } else { Crouch(); }
}

void ARamCharacter::OnPiecePressed(ERamPiece Piece)
{
	if (GetRamMovement()->GetAirState() == ERamAirState::Grounded) { bAimHeld = false; Arsenal->SetTrigger(false); Build->SelectPiece(Piece); }
}

void ARamCharacter::OnFirePressed()
{
	// While the cursor is out, clicks belong to the pack screen.
	if (const APlayerController* PC = Cast<APlayerController>(GetController()); PC && PC->ShouldShowMouseCursor()) { return; }
	if (GetRamMovement()->GetAirState() != ERamAirState::Grounded) { return; }
	if (Build->IsBuilding() || Build->IsEditing()) { Build->SetTrigger(true); } else { Arsenal->SetTrigger(true); }
}

void ARamCharacter::OnFireReleased()
{
	Build->SetTrigger(false);
	Arsenal->SetTrigger(false);
}

void ARamCharacter::OnEditPressed() { Arsenal->SetTrigger(false); Build->ToggleEdit(); }
void ARamCharacter::OnRotatePressed() { if (Build->IsBuilding()) { Build->Rotate(); } else { Arsenal->Reload(); } }
void ARamCharacter::OnToolPressed() { Build->ExitBuild(); Arsenal->Select(URamArsenal::ToolSlot); }
void ARamCharacter::OnSlotPressed(int32 Slot) { Build->ExitBuild(); Arsenal->Select(Slot); }
void ARamCharacter::OnUsePressed()
{
	for (TActorIterator<ARamDrum> It(GetWorld()); It; ++It)
	{
		if (FVector::Dist(It->GetActorLocation(), GetActorLocation()) < 260.f) { It->Open(this); return; }
	}
	Arsenal->TakeNearestPickup();
}

float ARamCharacter::TakeDamage(float Amount, const FDamageEvent& Event, AController* EventInstigator, AActor* Causer)
{
	const ARamGameMode* Mode = GetWorld()->GetAuthGameMode<ARamGameMode>();
	if (Mode && !Mode->CanHurt()) { return 0.f; }
	// Falls and the storm come from no opponent, and go straight past the shield.
	const float Dealt = Vitals->Hurt(Amount, EventInstigator == nullptr, EventInstigator);
	if (Dealt > 0.f)
	{
		HurtAt = GetWorld()->GetTimeSeconds();
		bHurtAimed = EventInstigator && EventInstigator->GetPawn();
		if (bHurtAimed) { HurtFrom = EventInstigator->GetPawn()->GetActorLocation(); }
		if (IsPlayerControlled()) { RamArt::Play(this, TEXT("Hurt")); }
	}
	return Dealt;
}

void ARamCharacter::HandleDeath(AController* Killer)
{
	UE_LOG(LogRamshackle, Log, TEXT("%s is out (by %s)"), *GetName(), Killer ? *Killer->GetName() : TEXT("the island"));
	if (ARamGameMode* Mode = GetWorld()->GetAuthGameMode<ARamGameMode>()) { Mode->NotifyDeath(this, Killer); }
	Build->ExitBuild();
	Arsenal->SetTrigger(false);
	Arsenal->DropAll();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
	GetMesh()->SetSimulatePhysics(true);
	if (APlayerController* PC = Cast<APlayerController>(GetController())) { DisableInput(PC); }
}

void ARamCharacter::RamArm()
{
	Arsenal->Give(FRamStack::Make(ERamItem::Rattler, ERamRarity::Rare), 120);
	Arsenal->Give(FRamStack::Make(ERamItem::Boiler, ERamRarity::Uncommon), 30);
	Arsenal->Give(FRamStack::Make(ERamItem::Stitcher, ERamRarity::Epic), 150);
	Arsenal->Give(FRamStack::Make(ERamItem::Longcase, ERamRarity::Legendary), 20);
	Arsenal->Give(FRamStack::Make(ERamItem::FizzTonic, ERamRarity::Uncommon, 3), 0);
}

void ARamCharacter::OnAimPressed()
{
	// The aim button resets an edit, or swaps material while building.
	if (Build->IsEditing()) { Build->ResetEdit(); }
	else if (Build->IsBuilding()) { Build->CycleMaterial(); }
	else { bAimHeld = true; }
}

void ARamCharacter::RamStock()
{
	for (int32 Kind = 0; Kind < 3; ++Kind) { Build->AddStock(ERamMaterial(Kind), URamBuildComponent::MaxStock); }
}

void ARamCharacter::BeginSkydive()
{
	GetRamMovement()->SetAirState(ERamAirState::Skydiving);
}

void ARamCharacter::Board(AActor* Craft)
{
	bAboard = true;
	SetActorEnableCollision(false);
	GetMesh()->SetVisibility(false, true);
	GetCharacterMovement()->DisableMovement();
	AttachToActor(Craft, FAttachmentTransformRules::KeepWorldTransform);
	SetActorRelativeLocation(FVector(0.f, 0.f, 260.f));
}

void ARamCharacter::Unboard(const FVector& Heading)
{
	bAboard = false;
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	SetActorLocationAndRotation(GetActorLocation() - FVector(0.f, 0.f, 900.f), FRotator(0.f, GetControlRotation().Yaw, 0.f));
	SetActorEnableCollision(true);
	GetMesh()->SetVisibility(true, true);
	BeginSkydive();
	GetCharacterMovement()->Velocity = Heading * 2000.f - FVector(0.f, 0.f, 600.f);
}

void ARamCharacter::RamDrop(float Metres)
{
	SetActorLocation(GetActorLocation() + FVector(0.f, 0.f, Metres * 100.f), false, nullptr, ETeleportType::TeleportPhysics);
	BeginSkydive();
}

void ARamCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	URamMovementComponent* Movement = GetRamMovement();
	const bool bWasFlying = Movement->GetAirState() != ERamAirState::Grounded;
	const float Dropped = (FallApexZ - GetActorLocation().Z) / 100.f;
	RamArt::PlayAt(this, TEXT("Land"), GetActorLocation(), 2500.f, FMath::Clamp(Dropped / 6.f, 0.2f, 1.f));
	Movement->SetAirState(ERamAirState::Grounded);
	FallApexZ = GetActorLocation().Z;

	if (!bWasFlying && Dropped > SafeFallMetres)
	{
		TakeDamage((Dropped - SafeFallMetres) * 9.f, FDamageEvent(), nullptr, this);
	}
	UE_LOG(LogRamshackle, Log, TEXT("Landed: %s, fell %.1f m"), bWasFlying ? TEXT("from the drop") : TEXT("on foot"), Dropped);
}

float ARamCharacter::HeightAboveGround() const
{
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RamHeight), false, this);
	const FVector Start = GetActorLocation();
	const FVector End = Start - FVector(0.f, 0.f, 200000.f);
	return GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params) ? Hit.Distance / 100.f : 2000.f;
}

void ARamCharacter::UpdateSprint(float DeltaSeconds)
{
	URamMovementComponent* Movement = GetRamMovement();
	const FVector Input = GetLastMovementInputVector();
	const bool bForward = (Input | FRotator(0.f, GetControlRotation().Yaw, 0.f).Vector()) > 0.5f;
	const bool bSprinting = bSprintHeld && bForward && !bAimHeld && !bIsCrouched && Movement->IsMovingOnGround() && Energy > 0.f;

	if (bSprinting)
	{
		Energy = FMath::Max(0.f, Energy - 12.f * DeltaSeconds);
		EnergyRegenDelay = 1.f;
	}
	else if ((EnergyRegenDelay -= DeltaSeconds) <= 0.f)
	{
		Energy = FMath::Min(100.f, Energy + 18.f * DeltaSeconds);
	}

	Movement->bWantsSprint = bSprinting;
	Movement->bAiming = bAimHeld;
	Movement->bOrientRotationToMovement = bSprinting;
	Movement->bUseControllerDesiredRotation = !bSprinting;
}

void ARamCharacter::UpdateAir()
{
	URamMovementComponent* Movement = GetRamMovement();
	if (Movement->GetAirState() == ERamAirState::Skydiving)
	{
		Movement->SetDiveSteepness(-FRotator::NormalizeAxis(GetControlRotation().Pitch) / 85.f);
		if (HeightAboveGround() < AutoGlideHeight)
		{
			Movement->SetAirState(ERamAirState::Gliding);
			RamArt::PlayAt(this, TEXT("Glider_Open"), GetActorLocation(), 4000.f);
		}
	}
	FallApexZ = Movement->IsFalling() ? FMath::Max(FallApexZ, GetActorLocation().Z) : GetActorLocation().Z;
}

void ARamCharacter::UpdateHand()
{
	const bool bGliding = !bAboard && GetRamMovement()->GetAirState() == ERamAirState::Gliding;
	if (Kite->IsVisible() != bGliding) { Kite->SetVisibility(bGliding); }
	const FRamStack* Held = Arsenal->GetHeld();
	const bool bEmpty = bAboard || Build->IsBuilding() || GetRamMovement()->GetAirState() != ERamAirState::Grounded;
	const int32 Wanted = bEmpty ? -2 : Held ? int32(Held->Item) : 0;
	if (Wanted == ShownItem) { return; }
	ShownItem = Wanted;
	InHand->SetVisibility(!bEmpty);
	if (bEmpty) { return; }
	InHand->SetStaticMesh(RamArt::Mesh(RamArt::NameOf(ERamItem(Wanted))));
	FTransform Grip = URamAnimInstance::Grip(Held && Held->Def().bGun);
	Grip.SetScale3D(FVector(!Held ? 0.95f : Held->Def().bGun ? HeldGunScale : 0.62f));
	InHand->SetRelativeTransform(Grip);
}

FVector ARamCharacter::GetMuzzle() const
{
	const UStaticMesh* Gun = InHand->GetStaticMesh();
	if (!Gun || !InHand->IsVisible()) { return GetActorLocation() + FVector(0.f, 0.f, 50.f) + GetActorForwardVector() * 60.f; }
	return InHand->GetComponentTransform().TransformPosition(FVector(Gun->GetBoundingBox().Max.X, 0.f, 10.f));
}

void ARamCharacter::ShowShot()
{
	if (URamAnimInstance* Anim = Cast<URamAnimInstance>(GetMesh()->GetAnimInstance())) { Anim->Shoot(); }
}

void ARamCharacter::ShowSwing()
{
	if (URamAnimInstance* Anim = Cast<URamAnimInstance>(GetMesh()->GetAnimInstance())) { Anim->Swing(); }
}

void ARamCharacter::UpdateWind(float DeltaSeconds)
{
	// Rushing air: a roar in a dive, a breeze under the kite, nothing on the ground.
	const ERamAirState Air = GetRamMovement()->GetAirState();
	const float Fall = FMath::Clamp(-GetVelocity().Z / 5200.f, 0.f, 1.f);
	const float Wanted = bAboard ? 0.15f : Air == ERamAirState::Skydiving ? 0.35f + 0.65f * Fall : Air == ERamAirState::Gliding ? 0.3f : 0.f;
	WindShown = FMath::FInterpTo(WindShown, Wanted, DeltaSeconds, 4.f);
	RamArt::Hum(this, Wind, TEXT("Loop_Wind"), WindShown, 0.8f + 0.5f * Fall);
}

void ARamCharacter::UpdateSteps(float DeltaSeconds)
{
	if (!GetRamMovement()->IsMovingOnGround()) { return; }
	StepTravel += GetVelocity().Size2D() * DeltaSeconds;
	if (StepTravel < 190.f) { return; }
	StepTravel = 0.f;
	RamArt::PlayAt(this, *FString::Printf(TEXT("Step_%d"), FMath::RandRange(1, 3)), GetActorLocation() - FVector(0.f, 0.f, 90.f), 2200.f, bIsCrouched ? 0.2f : 0.7f);
}

void ARamCharacter::UpdateCamera(float DeltaSeconds)
{
	const bool bFlying = bAboard || GetRamMovement()->GetAirState() != ERamAirState::Grounded;
	const float TargetFov = bAimHeld && !bFlying ? AimFov : HipFov;
	const float TargetArm = bAboard ? 2600.f : bFlying ? 620.f : (bAimHeld ? 190.f : 300.f);
	Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, TargetFov, DeltaSeconds, 16.f));
	CameraArm->TargetArmLength = FMath::FInterpTo(CameraArm->TargetArmLength, TargetArm, DeltaSeconds, bFlying ? 3.f : 14.f);
}

void ARamCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bAboard) { UpdateAir(); UpdateSteps(DeltaSeconds); }
	UpdateHand();
	if (!IsPlayerControlled()) { return; }
	UpdateSprint(DeltaSeconds);
	UpdateCamera(DeltaSeconds);
	UpdateWind(DeltaSeconds);
}
