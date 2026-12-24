#include "RamItems.h"

static TArray<FRamItemDef> MakeDefs()
{
	TArray<FRamItemDef> Defs;
	Defs.SetNum(int32(ERamItem::Count));

	FRamItemDef& Rattler = Defs[int32(ERamItem::Rattler)];
	Rattler.Name = TEXT("Rattler"); Rattler.bGun = true; Rattler.bAutomatic = true; Rattler.Ammo = ERamAmmo::Heavy;
	Rattler.Damage = 29.f; Rattler.StructureDamage = 30.f; Rattler.ShotsPerSecond = 5.8f; Rattler.Magazine = 28; Rattler.ReloadSeconds = 2.3f;
	Rattler.HipSpread = 2.4f; Rattler.AimSpread = 0.45f; Rattler.Bloom = 0.32f; Rattler.FalloffStart = 5500.f; Rattler.FalloffEnd = 16000.f; Rattler.Kick = 0.34f;

	FRamItemDef& Stitcher = Defs[int32(ERamItem::Stitcher)];
	Stitcher.Name = TEXT("Stitcher"); Stitcher.bGun = true; Stitcher.bAutomatic = true; Stitcher.Ammo = ERamAmmo::Light;
	Stitcher.Damage = 16.f; Stitcher.HeadMultiplier = 1.6f; Stitcher.StructureDamage = 20.f; Stitcher.ShotsPerSecond = 11.5f; Stitcher.Magazine = 34; Stitcher.ReloadSeconds = 1.9f;
	Stitcher.HipSpread = 3.f; Stitcher.AimSpread = 1.5f; Stitcher.Bloom = 0.2f; Stitcher.FalloffStart = 1800.f; Stitcher.FalloffEnd = 6000.f; Stitcher.Kick = 0.2f;

	FRamItemDef& Boiler = Defs[int32(ERamItem::Boiler)];
	Boiler.Name = TEXT("Boiler"); Boiler.bGun = true; Boiler.Ammo = ERamAmmo::Shells;
	Boiler.Damage = 9.5f; Boiler.HeadMultiplier = 1.6f; Boiler.StructureDamage = 55.f; Boiler.ShotsPerSecond = 0.95f; Boiler.Pellets = 10; Boiler.Magazine = 5; Boiler.ReloadSeconds = 3.8f;
	Boiler.HipSpread = 3.8f; Boiler.AimSpread = 3.f; Boiler.Bloom = 0.f; Boiler.FalloffStart = 700.f; Boiler.FalloffEnd = 2600.f; Boiler.Kick = 1.7f;

	FRamItemDef& Longcase = Defs[int32(ERamItem::Longcase)];
	Longcase.Name = TEXT("Longcase"); Longcase.bGun = true; Longcase.Ammo = ERamAmmo::Heavy;
	Longcase.Damage = 92.f; Longcase.HeadMultiplier = 2.2f; Longcase.StructureDamage = 100.f; Longcase.ShotsPerSecond = 0.6f; Longcase.Magazine = 3; Longcase.ReloadSeconds = 3.f;
	Longcase.HipSpread = 5.f; Longcase.AimSpread = 0.02f; Longcase.FalloffStart = 30000.f; Longcase.FalloffEnd = 60000.f; Longcase.Kick = 2.2f;

	FRamItemDef& PatchKit = Defs[int32(ERamItem::PatchKit)];
	PatchKit.Name = TEXT("Patch Kit"); PatchKit.Heals = 60.f; PatchKit.UseSeconds = 5.5f; PatchKit.MaxStack = 3;

	FRamItemDef& FizzTonic = Defs[int32(ERamItem::FizzTonic)];
	FizzTonic.Name = TEXT("Fizz Tonic"); FizzTonic.Shields = 30.f; FizzTonic.UseSeconds = 2.2f; FizzTonic.MaxStack = 6;
	return Defs;
}

const FRamItemDef& RamItems::Get(ERamItem Item)
{
	static const TArray<FRamItemDef> Defs = MakeDefs();
	return Defs[Defs.IsValidIndex(int32(Item)) ? int32(Item) : 0];
}

FLinearColor RamItems::RarityColour(ERamRarity Rarity)
{
	// Named after metals and glazes: tin, copper, jade, cobalt, ember.
	switch (Rarity)
	{
	case ERamRarity::Common: return FLinearColor(0.45f, 0.44f, 0.42f);
	case ERamRarity::Uncommon: return FLinearColor(0.62f, 0.27f, 0.12f);
	case ERamRarity::Rare: return FLinearColor(0.05f, 0.42f, 0.30f);
	case ERamRarity::Epic: return FLinearColor(0.07f, 0.13f, 0.62f);
	default: return FLinearColor(0.95f, 0.10f, 0.08f);
	}
}

FRamStack FRamStack::Make(ERamItem Item, ERamRarity Rarity, int32 Count)
{
	FRamStack Stack;
	Stack.Item = Item;
	Stack.Rarity = Rarity;
	Stack.Count = Count;
	Stack.Loaded = RamItems::Get(Item).bGun ? RamItems::Get(Item).Magazine : 0;
	return Stack;
}
