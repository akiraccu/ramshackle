#include "RamBuildGrid.h"
#include "RamPiece.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"

void URamBuildGrid::EdgesOf(const FRamSlot& Slot, uint8 Facing, TArray<FRamEdge>& Out)
{
	const FIntVector C = Slot.Cell;
	const FIntVector X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
	switch (Slot.Piece)
	{
	case ERamPiece::Wall:
	{
		const uint8 Along = Slot.Axis == 0 ? 1 : 0;
		const FIntVector Step = Slot.Axis == 0 ? Y : X;
		Out.Append({ { C, Along }, { C + Z, Along }, { C, 2 }, { C + Step, 2 } });
		break;
	}
	case ERamPiece::Floor:
	case ERamPiece::Roof:
		Out.Append({ { C, 0 }, { C + Y, 0 }, { C, 1 }, { C + X, 1 } });
		break;
	case ERamPiece::Ramp:
		// Facing is the uphill direction: 0 +X, 1 +Y, 2 -X, 3 -Y. A ramp holds on at its foot and its top.
		switch (Facing & 3)
		{
		case 0: Out.Append({ { C, 1 }, { C + X + Z, 1 } }); break;
		case 1: Out.Append({ { C, 0 }, { C + Y + Z, 0 } }); break;
		case 2: Out.Append({ { C + X, 1 }, { C + Z, 1 } }); break;
		default: Out.Append({ { C + Y, 0 }, { C + Z, 0 } }); break;
		}
		break;
	}
}

ARamPiece* URamBuildGrid::Find(const FRamSlot& Slot) const
{
	const TObjectPtr<ARamPiece>* Found = Pieces.Find(Slot);
	return Found ? Found->Get() : nullptr;
}

void URamBuildGrid::Neighbours(const FRamSlot& Slot, uint8 Facing, TArray<ARamPiece*>& Out) const
{
	TArray<FRamEdge> Mine;
	EdgesOf(Slot, Facing, Mine);
	for (const FRamEdge& Edge : Mine)
	{
		for (auto It = Edges.CreateConstKeyIterator(Edge); It; ++It) { Out.AddUnique(It.Value()); }
	}
}

void URamBuildGrid::Clear()
{
	for (const TPair<FRamSlot, TObjectPtr<ARamPiece>>& Entry : Pieces) { if (Entry.Value) { Entry.Value->Destroy(); } }
	Pieces.Reset();
	Edges.Reset();
}

bool URamBuildGrid::TouchesWorld(const FRamSlot& Slot) const
{
	using namespace RamGrid;
	FVector Min(0.f), Max(Cell, Cell, Height);
	if (Slot.Piece == ERamPiece::Wall) { Max[Slot.Axis] = Thick; }
	if (Slot.Piece == ERamPiece::Floor) { Max.Z = Thick; }
	// Reach slightly below so a piece resting just above uneven ground still counts.
	Min.Z -= 30.f;

	const FBox Box(Slot.Origin() + Min, Slot.Origin() + Max);
	FCollisionObjectQueryParams Objects(ECC_WorldStatic);
	return GetWorld()->OverlapAnyTestByObjectType(Box.GetCenter(), FQuat::Identity, Objects, FCollisionShape::MakeBox(Box.GetExtent()));
}

bool URamBuildGrid::CanPlace(const FRamSlot& Slot, uint8 Facing) const
{
	if (Find(Slot)) { return false; }
	TArray<ARamPiece*> Near;
	Neighbours(Slot, Facing, Near);
	return Near.Num() > 0 || TouchesWorld(Slot);
}

ARamPiece* URamBuildGrid::Place(const FRamSlot& Slot, uint8 Facing, ERamMaterial Material, AActor* Builder)
{
	if (!CanPlace(Slot, Facing)) { return nullptr; }
	FActorSpawnParameters Params;
	Params.Owner = Builder;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ARamPiece* Piece = GetWorld()->SpawnActor<ARamPiece>(ARamPiece::StaticClass(), FTransform(Slot.Origin()), Params);
	if (!Piece) { return nullptr; }
	Piece->Setup(Slot, Facing, Material, TouchesWorld(Slot));
	Pieces.Add(Slot, Piece);
	Link(Piece);
	return Piece;
}

void URamBuildGrid::Link(ARamPiece* Piece)
{
	TArray<FRamEdge> Mine;
	EdgesOf(Piece->GetSlot(), Piece->GetFacing(), Mine);
	for (const FRamEdge& Edge : Mine) { Edges.Add(Edge, Piece); }
}

void URamBuildGrid::Unlink(ARamPiece* Piece)
{
	TArray<FRamEdge> Mine;
	EdgesOf(Piece->GetSlot(), Piece->GetFacing(), Mine);
	for (const FRamEdge& Edge : Mine) { Edges.RemoveSingle(Edge, Piece); }
}

void URamBuildGrid::Remove(ARamPiece* Piece)
{
	if (!Piece || Find(Piece->GetSlot()) != Piece) { return; }
	TArray<ARamPiece*> Near;
	Unlink(Piece);
	Pieces.Remove(Piece->GetSlot());
	Neighbours(Piece->GetSlot(), Piece->GetFacing(), Near);
	DropUnsupported(Near);
}

void URamBuildGrid::Turn(ARamPiece* Piece, uint8 NewFacing)
{
	if (!Piece || Find(Piece->GetSlot()) != Piece) { return; }
	TArray<ARamPiece*> Near;
	Unlink(Piece);
	Neighbours(Piece->GetSlot(), Piece->GetFacing(), Near);
	Piece->SetFacing(NewFacing);
	Link(Piece);
	Near.AddUnique(Piece);
	DropUnsupported(Near);
}

void URamBuildGrid::DropUnsupported(const TArray<ARamPiece*>& Starts)
{
	TSet<ARamPiece*> Seen;
	for (ARamPiece* Start : Starts)
	{
		if (!Start || Seen.Contains(Start)) { continue; }

		// Walk everything joined to this piece; one grounded member saves the lot.
		TArray<ARamPiece*> Group{ Start };
		Seen.Add(Start);
		bool bHeld = false;
		for (int32 Index = 0; Index < Group.Num(); ++Index)
		{
			bHeld |= Group[Index]->IsGrounded();
			TArray<ARamPiece*> Near;
			Neighbours(Group[Index]->GetSlot(), Group[Index]->GetFacing(), Near);
			for (ARamPiece* Other : Near)
			{
				if (!Seen.Contains(Other)) { Seen.Add(Other); Group.Add(Other); }
			}
		}
		if (bHeld) { continue; }

		// Group is in walking order, so the fall ripples outwards from the break.
		for (int32 Index = 0; Index < Group.Num(); ++Index)
		{
			Unlink(Group[Index]);
			Pieces.Remove(Group[Index]->GetSlot());
			Group[Index]->Collapse(0.05f + 0.035f * Index);
		}
	}
}
