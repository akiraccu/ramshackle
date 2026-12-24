#include "RamBuildComponent.h"
#include "Ramshackle.h"
#include "RamPiece.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Components/CapsuleComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

URamBuildComponent::URamBuildComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void URamBuildComponent::BeginPlay()
{
	Super::BeginPlay();
	Ghost = NewObject<UProceduralMeshComponent>(GetOwner());
	Ghost->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ghost->SetCastShadow(false);
	Ghost->SetUsingAbsoluteLocation(true);
	Ghost->SetUsingAbsoluteRotation(true);
	Ghost->SetUsingAbsoluteScale(true);
	Ghost->SetupAttachment(GetOwner()->GetRootComponent());
	Ghost->RegisterComponent();

	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ramshackle/Materials/M_Ghost.M_Ghost"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Base) { Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")); }
	GhostGood = UMaterialInstanceDynamic::Create(Base, this);
	GhostBad = UMaterialInstanceDynamic::Create(Base, this);
	GhostGood->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.62f, 0.18f));
	GhostBad->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.75f, 0.05f, 0.12f));
}

int32 URamBuildComponent::AddStock(ERamMaterial Kind, int32 Amount)
{
	int32& Held = Stock[uint8(Kind)];
	const int32 Before = Held;
	Held = FMath::Clamp(Held + Amount, 0, MaxStock);
	if (Held > Before && GetWorld())
	{
		// Quick gains in a row add up to one figure.
		const uint8 Index = uint8(Kind);
		const double Now = GetWorld()->GetTimeSeconds();
		Gain[Index] = Held - Before + (Now - GainAt[Index] < 0.9 ? Gain[Index] : 0);
		GainAt[Index] = Now;
	}
	return Held - Before;
}

void URamBuildComponent::SelectPiece(ERamPiece NewPiece)
{
	EditTarget.Reset();
	if (!bBuilding || Piece != NewPiece) { ExtraTurns = 0; }
	Piece = NewPiece;
	bBuilding = true;
}

void URamBuildComponent::ExitBuild()
{
	bBuilding = false;
	bTrigger = false;
	EditTarget.Reset();
	HideGhost();
}

void URamBuildComponent::CycleMaterial()
{
	for (int32 Step = 1; Step <= 3; ++Step)
	{
		const ERamMaterial Next = ERamMaterial((uint8(Material) + Step) % 3);
		if (GetStock(Next) >= RamGrid::Cost || Step == 3) { Material = Next; return; }
	}
}

bool URamBuildComponent::GetView(FVector& Eye, FVector& Direction) const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const AController* Controller = Pawn ? Pawn->GetController() : nullptr;
	if (!Controller) { return false; }
	FRotator Rotation;
	Controller->GetPlayerViewPoint(Eye, Rotation);
	Direction = Rotation.Vector();
	return true;
}

bool URamBuildComponent::PickSlot(FRamSlot& OutSlot, uint8& OutFacing) const
{
	using namespace RamGrid;
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const URamBuildGrid* Grid = GetWorld()->GetSubsystem<URamBuildGrid>();
	FVector Eye, View;
	if (!Character || !Grid || !GetView(Eye, View)) { return false; }

	const FVector Body = Character->GetActorLocation();
	const float Feet = Body.Z - Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float Pitch = FMath::RadiansToDegrees(FMath::Asin(View.Z));
	const FVector Flat = FVector(View.X, View.Y, 0.f).GetSafeNormal();
	const int32 Storey = FMath::FloorToInt32((Feet + 20.f) / Height);

	OutFacing = uint8((FMath::RoundToInt32(Flat.Rotation().Yaw / 90.f) + 4 + ExtraTurns) & 3);
	OutSlot = FRamSlot();
	OutSlot.Piece = Piece;

	// Looking down pulls the target in towards the player's own tile.
	const float Reach = Cell * 0.75f * FMath::Clamp(1.f - (-Pitch - 20.f) / 45.f, 0.f, 1.f);
	const FVector Point = Body + Flat * Reach;
	OutSlot.Cell = FIntVector(FMath::FloorToInt32(Point.X / Cell), FMath::FloorToInt32(Point.Y / Cell), Storey);
	const int32 Up = Pitch > 25.f ? 1 : 0;

	TArray<int32, TInlineAllocator<4>> Levels;
	if (Piece == ERamPiece::Wall)
	{
		const uint8 Axis = FMath::Abs(Flat.X) >= FMath::Abs(Flat.Y) ? 0 : 1;
		const uint8 Side = 1 - Axis;
		const int32 Plane = Flat[Axis] > 0.f ? FMath::CeilToInt32((Body[Axis] + 30.f) / Cell) : FMath::FloorToInt32((Body[Axis] - 30.f) / Cell);
		const float Across = Body[Side] + Flat[Side] / Flat[Axis] * (Plane * Cell - Body[Axis]);
		OutSlot.Axis = Axis;
		OutSlot.Cell[Axis] = Plane;
		OutSlot.Cell[Side] = FMath::FloorToInt32(Across / Cell);
		Levels = { Storey + Up, Storey, Storey + 1, Storey - 1 };
	}
	else if (Piece == ERamPiece::Floor)
	{
		const int32 Nearest = FMath::RoundToInt32(Feet / Height);
		Levels = { Nearest + Up, Nearest, Nearest + 1, Nearest - 1 };
	}
	else
	{
		// Running up a ramp, the next one belongs a storey higher.
		FRamSlot Under;
		Under.Piece = ERamPiece::Ramp;
		Under.Cell = FIntVector(FMath::FloorToInt32(Body.X / Cell), FMath::FloorToInt32(Body.Y / Cell), Storey);
		const ARamPiece* Below = Grid->Find(Under);
		const bool bClimbing = Piece == ERamPiece::Ramp && Below && Below->GetFacing() == OutFacing && OutSlot.Cell != Under.Cell;
		Levels = bClimbing ? TArray<int32, TInlineAllocator<4>>{ Storey + 1, Storey } : TArray<int32, TInlineAllocator<4>>{ Storey + Up, Storey, Storey + 1, Storey - 1 };
	}

	for (const int32 Level : Levels)
	{
		OutSlot.Cell.Z = Level;
		if (Grid->CanPlace(OutSlot, OutFacing)) { return true; }
	}
	OutSlot.Cell.Z = Levels[0];
	return false;
}

bool URamBuildComponent::Shelter(const FVector& Threat)
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	URamBuildGrid* Grid = GetWorld()->GetSubsystem<URamBuildGrid>();
	int32 Kind = 0;
	while (Kind < 3 && Stock[Kind] < RamGrid::Cost) { ++Kind; }
	if (!Character || !Grid || Kind == 3) { return false; }

	const FVector Body = Character->GetActorLocation();
	const FVector Flat = (Threat - Body).GetSafeNormal2D();
	const int32 Storey = FMath::FloorToInt32((Body.Z - Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 20.f) / RamGrid::Height);
	FRamSlot Slot;
	Slot.Piece = ERamPiece::Wall;
	Slot.Axis = FMath::Abs(Flat.X) >= FMath::Abs(Flat.Y) ? 0 : 1;
	const uint8 Side = 1 - Slot.Axis;
	Slot.Cell[Slot.Axis] = Flat[Slot.Axis] > 0.f ? FMath::CeilToInt32((Body[Slot.Axis] + 45.f) / RamGrid::Cell) : FMath::FloorToInt32((Body[Slot.Axis] - 45.f) / RamGrid::Cell);
	Slot.Cell[Side] = FMath::FloorToInt32(Body[Side] / RamGrid::Cell);
	for (const int32 Level : { Storey, Storey + 1 })
	{
		Slot.Cell.Z = Level;
		if (Grid->Place(Slot, 0, ERamMaterial(Kind), GetOwner())) { AddStock(ERamMaterial(Kind), -RamGrid::Cost); UE_LOG(LogRamshackle, Verbose, TEXT("%s took cover"), *Character->GetName()); return true; }
	}
	return false;
}

void URamBuildComponent::TryPlace()
{
	if (GetStock(Material) < RamGrid::Cost)
	{
		CycleMaterial();
		if (GetStock(Material) < RamGrid::Cost) { return; }
	}
	FRamSlot Slot;
	uint8 Facing;
	if (!PickSlot(Slot, Facing)) { return; }
	if (ARamPiece* Placed = GetWorld()->GetSubsystem<URamBuildGrid>()->Place(Slot, Facing, Material, GetOwner()))
	{
		AddStock(Material, -RamGrid::Cost);
		LiftOwner(Placed);
	}
}

void URamBuildComponent::LiftOwner(const ARamPiece* Placed) const
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || Placed->GetSlot().Piece == ERamPiece::Wall) { return; }
	const float Half = Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Body = Character->GetActorLocation();
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RamLift), true, Character);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Body + FVector(0.f, 0.f, Half), Body - FVector(0.f, 0.f, Half), ECC_Visibility, Params) && Hit.GetActor() == Placed)
	{
		// A piece that appears through the player's legs carries them up onto it.
		Character->SetActorLocation(FVector(Body.X, Body.Y, Hit.ImpactPoint.Z + Half + 30.f), false, nullptr, ETeleportType::TeleportPhysics);
	}
}

void URamBuildComponent::SetTrigger(bool bHeld)
{
	bTrigger = bHeld;
	if (bHeld && IsEditing())
	{
		const int32 Tile = TileUnderCrosshair();
		bPaintOn = Tile == INDEX_NONE || !(EditMask & (1 << Tile));
		EditPath.Reset();
		PaintTile();
	}
}

void URamBuildComponent::UpdateLookedAt()
{
	LookedAt.Reset();
	FVector Eye, View;
	if (!GetView(Eye, View)) { return; }
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RamLook), false, GetOwner());
	if (GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + View * 1400.f, ECC_Visibility, Params)
		&& FVector::Dist(Hit.ImpactPoint, GetOwner()->GetActorLocation()) < 620.f)
	{
		LookedAt = Cast<ARamPiece>(Hit.GetActor());
	}
}

void URamBuildComponent::ToggleEdit()
{
	if (IsEditing()) { ConfirmEdit(); return; }
	UpdateLookedAt();
	if (ARamPiece* Target = LookedAt.Get())
	{
		EditTarget = Target;
		EditMask = Target->GetMask();
		EditPath.Reset();
	}
}

void URamBuildComponent::ResetEdit()
{
	if (ARamPiece* Target = EditTarget.Get()) { Target->SetMask(0); }
	EditTarget.Reset();
	HideGhost();
}

int32 URamBuildComponent::TileUnderCrosshair() const
{
	using namespace RamGrid;
	const ARamPiece* Target = EditTarget.Get();
	FVector Eye, View;
	if (!Target || !GetView(Eye, View)) { return INDEX_NONE; }
	const FRamSlot& Slot = Target->GetSlot();
	const bool bWall = Slot.Piece == ERamPiece::Wall;
	const int32 Axis = bWall ? Slot.Axis : 2;
	const float Plane = Slot.Origin()[Axis] + (Slot.Piece == ERamPiece::Ramp || Slot.Piece == ERamPiece::Roof ? Height * 0.4f : 0.f);
	if (FMath::IsNearlyZero(View[Axis])) { return INDEX_NONE; }
	const float Distance = (Plane - Eye[Axis]) / View[Axis];
	if (Distance <= 0.f) { return INDEX_NONE; }

	const FVector Local = Eye + View * Distance - Slot.Origin();
	const int32 Count = bWall ? 3 : 2;
	const float U = bWall ? Local[1 - Slot.Axis] : Local.X, V = bWall ? Local.Z : Local.Y;
	const int32 Column = FMath::FloorToInt32(U / Cell * Count), Row = FMath::FloorToInt32(V / (bWall ? Height : Cell) * Count);
	return Column < 0 || Row < 0 || Column >= Count || Row >= Count ? INDEX_NONE : Column + Row * Count;
}

void URamBuildComponent::PaintTile()
{
	const int32 Tile = TileUnderCrosshair();
	if (Tile == INDEX_NONE) { return; }
	if (EditTarget->GetSlot().Piece == ERamPiece::Ramp) { EditPath.AddUnique(Tile); return; }
	if (bPaintOn) { EditMask |= uint16(1 << Tile); } else { EditMask &= uint16(~(1 << Tile)); }
}

void URamBuildComponent::ConfirmEdit()
{
	ARamPiece* Target = EditTarget.Get();
	EditTarget.Reset();
	HideGhost();
	if (!Target) { return; }
	if (Target->GetSlot().Piece != ERamPiece::Ramp) { Target->SetMask(EditMask); return; }

	if (EditPath.Num() == 1)
	{
		// One tile: cut away the half of the ramp it sits on.
		const FVector Tile((EditPath[0] % 2) - 0.5f, (EditPath[0] / 2) - 0.5f, 0.f);
		const float Side = FRotator(0.f, -90.f * Target->GetFacing(), 0.f).RotateVector(Tile).Y;
		Target->SetMask(Side < 0.f ? 1 : 2);
	}
	else if (EditPath.Num() >= 2)
	{
		// A drag: the ramp now climbs the way the drag went.
		const int32 DX = EditPath[1] % 2 - EditPath[0] % 2, DY = EditPath[1] / 2 - EditPath[0] / 2;
		if (DX != 0 && DY != 0) { return; }
		Target->SetMask(0);
		GetWorld()->GetSubsystem<URamBuildGrid>()->Turn(Target, DX > 0 ? 0 : DY > 0 ? 1 : DX < 0 ? 2 : 3);
	}
}

void URamBuildComponent::HideGhost()
{
	if (Ghost) { Ghost->SetVisibility(false); }
}

void URamBuildComponent::ShowGhost(const FRamSlot& Slot, uint8 Facing, bool bAllowed)
{
	FRamShape Shape;
	FRamShape::Build(Slot.Piece, Slot.Axis, Facing, 0, Shape);
	Ghost->ClearAllMeshSections();
	Shape.Apply(Ghost, 0, false);
	Ghost->SetMaterial(0, bAllowed && GetStock(Material) >= RamGrid::Cost ? GhostGood : GhostBad);
	Ghost->SetWorldLocation(Slot.Origin());
	Ghost->SetVisibility(true);
}

void URamBuildComponent::ShowEditGhost()
{
	using namespace RamGrid;
	const ARamPiece* Target = EditTarget.Get();
	const FRamSlot& Slot = Target->GetSlot();
	FRamShape Kept, Cut;
	if (Slot.Piece == ERamPiece::Wall || Slot.Piece == ERamPiece::Floor)
	{
		FRamShape::Build(Slot.Piece, Slot.Axis, 0, EditMask, Kept);
		FRamShape::Build(Slot.Piece, Slot.Axis, 0, uint16(~EditMask), Cut);
	}
	else
	{
		FRamShape::Build(Slot.Piece, 0, Target->GetFacing(), EditMask, Kept);
		for (const int32 Tile : EditPath)
		{
			const FVector Min(Cell / 2.f * (Tile % 2) + 30.f, Cell / 2.f * (Tile / 2) + 30.f, Height * 0.4f);
			Cut.AddBox(Min, Min + FVector(Cell / 2.f - 60.f, Cell / 2.f - 60.f, 8.f));
		}
	}
	Ghost->ClearAllMeshSections();
	if (Kept.Vertices.Num()) { Kept.Apply(Ghost, 0, false); Ghost->SetMaterial(0, GhostGood); }
	if (Cut.Vertices.Num()) { Cut.Apply(Ghost, 1, false); Ghost->SetMaterial(1, GhostBad); }
	Ghost->SetWorldLocation(Slot.Origin() + (Slot.Piece == ERamPiece::Ramp || Slot.Piece == ERamPiece::Roof ? FVector(0.f, 0.f, 5.f) : FVector::ZeroVector));
	Ghost->SetVisibility(true);
}

void URamBuildComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn || !Pawn->IsPlayerControlled()) { return; }

	UpdateLookedAt();
	if (IsEditing())
	{
		if (FVector::Dist(EditTarget->GetActorLocation(), Pawn->GetActorLocation()) > 1100.f) { EditTarget.Reset(); HideGhost(); return; }
		if (bTrigger) { PaintTile(); }
		ShowEditGhost();
	}
	else if (bBuilding)
	{
		// Holding the trigger keeps building as the aim moves to new free slots.
		if (bTrigger) { TryPlace(); }
		FRamSlot Slot;
		uint8 Facing;
		const bool bAllowed = PickSlot(Slot, Facing);
		ShowGhost(Slot, Facing, bAllowed);
	}
	else { HideGhost(); }
}
