#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "RamBuildGrid.h"
#include "RamBuildComponent.generated.h"

class ARamPiece;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;
struct FRamShape;

/** A player's hands while building: aiming, the ghost, placing, editing, and the materials carried. */
UCLASS()
class RAMSHACKLE_API URamBuildComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	URamBuildComponent();
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

	void SelectPiece(ERamPiece Piece);
	void ExitBuild();
	void SetTrigger(bool bHeld);
	void CycleMaterial();
	void Rotate() { ExtraTurns = (ExtraTurns + 1) & 3; }
	void ToggleEdit();
	void ResetEdit();
	/** Throws up a wall between the owner and a threat. Bots use this; true if one went up. */
	bool Shelter(const FVector& Threat);

	bool IsBuilding() const { return bBuilding; }
	bool IsEditing() const { return EditTarget.IsValid(); }
	ERamPiece GetPiece() const { return Piece; }
	ERamMaterial GetMaterialKind() const { return Material; }
	int32 GetStock(ERamMaterial Kind) const { return Stock[uint8(Kind)]; }
	/** Returns how much was actually taken, given the carry limit. */
	int32 AddStock(ERamMaterial Kind, int32 Amount);
	/** The latest gain of each material and when it came, for the HUD. */
	int32 GetGain(ERamMaterial Kind) const { return Gain[uint8(Kind)]; }
	double GetGainAt(ERamMaterial Kind) const { return GainAt[uint8(Kind)]; }
	/** The piece under the crosshair and close enough to edit, for the HUD prompt. */
	ARamPiece* GetLookedAt() const { return LookedAt.Get(); }

	static constexpr int32 MaxStock = 500;

private:
	bool GetView(FVector& Eye, FVector& Direction) const;
	bool PickSlot(FRamSlot& OutSlot, uint8& OutFacing) const;
	void TryPlace();
	void LiftOwner(const ARamPiece* Placed) const;
	void UpdateLookedAt();
	int32 TileUnderCrosshair() const;
	void PaintTile();
	void ConfirmEdit();
	void ShowGhost(const FRamSlot& Slot, uint8 Facing, bool bAllowed);
	void ShowEditGhost();
	void HideGhost();

	UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> Ghost;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> GhostGood;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> GhostBad;

	bool bBuilding = false;
	bool bTrigger = false;
	ERamPiece Piece = ERamPiece::Wall;
	ERamMaterial Material = ERamMaterial::Wood;
	uint8 ExtraTurns = 0;
	int32 Stock[3] = { 0, 0, 0 };
	int32 Gain[3] = { 0, 0, 0 };
	double GainAt[3] = { -10.0, -10.0, -10.0 };

	TWeakObjectPtr<ARamPiece> LookedAt;
	TWeakObjectPtr<ARamPiece> EditTarget;
	uint16 EditMask = 0;
	bool bPaintOn = true;
	TArray<int32> EditPath;
};
