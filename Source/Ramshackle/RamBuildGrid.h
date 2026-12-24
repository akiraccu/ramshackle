#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RamTypes.h"
#include "RamBuildGrid.generated.h"

class ARamPiece;

namespace RamGrid
{
	inline constexpr float Cell = 400.f;    // width of a tile, cm
	inline constexpr float Height = 320.f;  // height of a storey, cm
	inline constexpr float Thick = 14.f;
	inline constexpr int32 Cost = 10;
}

/** One place a piece can occupy. Axis matters only for walls: 0 = the cell's -X side, 1 = its -Y side. */
USTRUCT()
struct FRamSlot
{
	GENERATED_BODY()

	UPROPERTY() FIntVector Cell = FIntVector::ZeroValue;
	UPROPERTY() ERamPiece Piece = ERamPiece::Wall;
	UPROPERTY() uint8 Axis = 0;

	bool operator==(const FRamSlot& Other) const { return Cell == Other.Cell && Piece == Other.Piece && Axis == Other.Axis; }
	FVector Origin() const { return FVector(Cell.X * RamGrid::Cell, Cell.Y * RamGrid::Cell, Cell.Z * RamGrid::Height); }
};

inline uint32 GetTypeHash(const FRamSlot& Slot)
{
	return HashCombine(GetTypeHash(Slot.Cell), (uint32(Slot.Piece) << 1) | Slot.Axis);
}

/** A line of the grid. Two pieces that share one hold each other up. */
struct FRamEdge
{
	FIntVector From;
	uint8 Axis;
	bool operator==(const FRamEdge& Other) const { return From == Other.From && Axis == Other.Axis; }
	friend uint32 GetTypeHash(const FRamEdge& Edge) { return HashCombine(GetTypeHash(Edge.From), Edge.Axis); }
};

/** Knows every placed piece, what touches what, and what falls when something breaks. */
UCLASS()
class RAMSHACKLE_API URamBuildGrid : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	bool CanPlace(const FRamSlot& Slot, uint8 Facing) const;
	ARamPiece* Place(const FRamSlot& Slot, uint8 Facing, ERamMaterial Material, AActor* Builder);
	/** Takes the piece off the grid and drops whatever it was holding up. */
	void Remove(ARamPiece* Piece);
	/** Re-registers a ramp after an edit turns it, then drops anything left hanging. */
	void Turn(ARamPiece* Piece, uint8 NewFacing);
	void Clear();
	ARamPiece* Find(const FRamSlot& Slot) const;
	int32 NumPieces() const { return Pieces.Num(); }

private:
	static void EdgesOf(const FRamSlot& Slot, uint8 Facing, TArray<FRamEdge>& Out);
	bool TouchesWorld(const FRamSlot& Slot) const;
	void Link(ARamPiece* Piece);
	void Unlink(ARamPiece* Piece);
	void Neighbours(const FRamSlot& Slot, uint8 Facing, TArray<ARamPiece*>& Out) const;
	void DropUnsupported(const TArray<ARamPiece*>& Starts);

	UPROPERTY() TMap<FRamSlot, TObjectPtr<ARamPiece>> Pieces;
	TMultiMap<FRamEdge, ARamPiece*> Edges;
};
