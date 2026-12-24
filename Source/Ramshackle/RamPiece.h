#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RamBuildGrid.h"
#include "RamPiece.generated.h"

class UProceduralMeshComponent;

/** Triangles for a piece, shared by placed pieces and the placement ghost. */
struct FRamShape
{
	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;

	/** A solid block from four top corners and the four corners under them, both in the same winding order. */
	void AddBlock(const FVector (&Top)[4], const FVector (&Bottom)[4]);
	void AddBox(const FVector& Min, const FVector& Max);

	/**
	 * Mask bits by piece: wall = 3x3 tiles cut out; floor = 2x2 tiles cut out;
	 * roof = 2x2 corners raised; ramp = left half (1) or right half (2) cut away.
	 */
	static void Build(ERamPiece Piece, uint8 Axis, uint8 Facing, uint16 Mask, FRamShape& Out);
	void Apply(UProceduralMeshComponent* Mesh, int32 Section, bool bCollision) const;
};

UCLASS()
class RAMSHACKLE_API ARamPiece : public AActor
{
	GENERATED_BODY()

public:
	ARamPiece();

	void Setup(const FRamSlot& InSlot, uint8 InFacing, ERamMaterial InMaterial, bool bInGrounded);
	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float Amount, const FDamageEvent& Event, AController* Instigator, AActor* Causer) override;

	bool SetMask(uint16 NewMask);
	void SetFacing(uint8 NewFacing);
	void Collapse(float Delay);

	const FRamSlot& GetSlot() const { return Slot; }
	uint8 GetFacing() const { return Facing; }
	uint16 GetMask() const { return Mask; }
	bool IsGrounded() const { return bGrounded; }
	float GetHealth() const { return Health; }
	float GetMaxHealth() const { return MaxHealth; }
	ERamMaterial GetMaterialKind() const { return Material; }

	static FLinearColor ColourOf(ERamMaterial Kind);
	static int32 TileCount(ERamPiece Piece) { return Piece == ERamPiece::Wall ? 9 : 4; }

private:
	void Rebuild();

	UPROPERTY(VisibleAnywhere) TObjectPtr<UProceduralMeshComponent> Mesh;
	UPROPERTY() FRamSlot Slot;
	ERamMaterial Material = ERamMaterial::Wood;
	uint8 Facing = 0;
	uint16 Mask = 0;
	bool bGrounded = false;
	bool bFalling = false;
	float Health = 1.f;
	float MaxHealth = 1.f;
	float HealthPerSecond = 0.f;
	float LeftToBuild = 0.f;
};
