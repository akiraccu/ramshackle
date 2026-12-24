#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "RamItems.h"
#include "RamArsenal.generated.h"

class ARamPickup;

struct FRamHitNote { FVector Where; float Amount = 0.f; bool bHead = false; bool bStructure = false; bool bKill = false; };
DECLARE_MULTICAST_DELEGATE_OneParam(FRamHitLanded, const FRamHitNote&);

/** Everything held: the salvage hook for harvesting, five item slots, and ammunition. */
UCLASS()
class RAMSHACKLE_API URamArsenal : public UActorComponent
{
	GENERATED_BODY()
public:
	static constexpr int32 NumSlots = 5;
	static constexpr int32 ToolSlot = -1;

	URamArsenal();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

	void Select(int32 Slot);
	void SetTrigger(bool bHeld);
	void Reload();
	bool TakeNearestPickup();
	/** Stores the item, swapping out the held one if every slot is full. */
	void Give(const FRamStack& Stack, int32 AmmoToAdd);
	void DropAll();
	/** Trades two slots, or puts one slot's contents on the ground. */
	void Swap(int32 First, int32 Second);
	void Drop(int32 Slot);
	ARamPickup* NearestPickup() const;

	int32 GetActive() const { return Active; }
	const FRamStack& GetSlot(int32 Slot) const { return Slots[Slot]; }
	const FRamStack* GetHeld() const { return Active == ToolSlot || Slots[Active].IsEmpty() ? nullptr : &Slots[Active]; }
	int32 GetReserve(ERamAmmo Kind) const { return Reserve[uint8(Kind)]; }
	void AddReserve(ERamAmmo Kind, int32 Amount) { Reserve[uint8(Kind)] = FMath::Clamp(Reserve[uint8(Kind)] + Amount, 0, 999); }
	/** Current cone half-angle in degrees, for the crosshair. */
	float GetSpread() const;
	/** 0 to 1 while reloading or healing, otherwise negative. */
	float GetBusyFraction() const { return BusyTotal > 0.f ? 1.f - BusyLeft / BusyTotal : -1.f; }
	float GetBusySeconds() const { return BusyLeft; }

	FRamHitLanded OnHitLanded;

private:
	bool GetAim(FVector& Eye, FVector& Direction) const;
	void Fire();
	void Swing();
	void BeginBusy(float Seconds) { BusyTotal = BusyLeft = Seconds; }
	void CancelBusy() { BusyTotal = BusyLeft = 0.f; }
	void FinishBusy();

	UPROPERTY() FRamStack Slots[NumSlots];
	int32 Reserve[3] = { 0, 0, 0 };
	int32 Active = ToolSlot;
	bool bTrigger = false;
	bool bShotThisPress = false;
	float Cooldown = 0.f;
	float Bloom = 0.f;
	float BusyTotal = 0.f;
	float BusyLeft = 0.f;
};
