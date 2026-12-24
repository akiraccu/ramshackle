#pragma once
#include "CoreMinimal.h"
#include "RamTypes.h"
#include "RamItems.generated.h"

/** What an item is. Guns use the first block, healing items the second. */
struct FRamItemDef
{
	const TCHAR* Name = TEXT("");
	bool bGun = false;
	bool bAutomatic = false;
	ERamAmmo Ammo = ERamAmmo::Light;
	float Damage = 0.f;          // per pellet
	float HeadMultiplier = 1.5f;
	float StructureDamage = 0.f; // per shot
	float ShotsPerSecond = 1.f;
	int32 Pellets = 1;
	int32 Magazine = 1;
	float ReloadSeconds = 2.f;
	float HipSpread = 2.f;       // degrees
	float AimSpread = 0.5f;
	float Bloom = 0.2f;          // added per shot
	float FalloffStart = 4000.f; // cm
	float FalloffEnd = 12000.f;
	float Kick = 0.3f;           // degrees upward per shot

	float Heals = 0.f;
	float HealthCap = 100.f;
	float Shields = 0.f;
	float ShieldCap = 100.f;
	float UseSeconds = 1.f;
	int32 MaxStack = 1;
};

namespace RamItems
{
	const FRamItemDef& Get(ERamItem Item);
	/** Each rarity step adds six percent damage. */
	inline float RarityScale(ERamRarity Rarity) { return 1.f + 0.06f * float(uint8(Rarity)); }
	FLinearColor RarityColour(ERamRarity Rarity);
}

USTRUCT(BlueprintType)
struct FRamStack
{
	GENERATED_BODY()
	UPROPERTY() ERamItem Item = ERamItem::None;
	UPROPERTY() ERamRarity Rarity = ERamRarity::Common;
	UPROPERTY() int32 Count = 0;
	UPROPERTY() int32 Loaded = 0;

	bool IsEmpty() const { return Item == ERamItem::None || Count <= 0; }
	const FRamItemDef& Def() const { return RamItems::Get(Item); }
	static FRamStack Make(ERamItem Item, ERamRarity Rarity, int32 Count = 1);
};
