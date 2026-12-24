#include "Misc/AutomationTest.h"
#include "RamItems.h"
#include "RamVitals.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRamVitalsTest, "Ramshackle.Combat.Vitals",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FRamVitalsTest::RunTest(const FString&)
{
	URamVitals* Vitals = NewObject<URamVitals>();
	int32 Deaths = 0;
	Vitals->OnDied.AddLambda([&Deaths](AController*) { ++Deaths; });

	Vitals->Restore(0.f, 100.f, 60.f, 50.f);
	TestEqual(TEXT("shield stops at the item's cap"), Vitals->GetShield(), 50.f);
	Vitals->Hurt(70.f, false, nullptr);
	TestEqual(TEXT("shield soaks first"), Vitals->GetShield(), 0.f);
	TestEqual(TEXT("the rest reaches health"), Vitals->GetHealth(), 80.f);
	Vitals->Restore(0.f, 100.f, 50.f, 100.f);
	Vitals->Hurt(30.f, true, nullptr);
	TestEqual(TEXT("storm and falls go past the shield"), Vitals->GetShield(), 50.f);
	TestEqual(TEXT("and hit health"), Vitals->GetHealth(), 50.f);
	Vitals->Restore(10.f, 40.f, 0.f, 100.f);
	TestEqual(TEXT("a low cap never lowers health"), Vitals->GetHealth(), 50.f);
	TestEqual(TEXT("reported damage is what was left"), Vitals->Hurt(500.f, false, nullptr), 100.f);
	Vitals->Hurt(10.f, false, nullptr);
	TestEqual(TEXT("death happens once"), Deaths, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRamItemsTest, "Ramshackle.Combat.ItemTable",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FRamItemsTest::RunTest(const FString&)
{
	for (int32 Index = 1; Index < int32(ERamItem::Count); ++Index)
	{
		const FRamItemDef& Def = RamItems::Get(ERamItem(Index));
		TestTrue(FString::Printf(TEXT("item %d has a name"), Index), FCString::Strlen(Def.Name) > 0);
		if (Def.bGun)
		{
			TestTrue(FString::Printf(TEXT("%s can hurt"), Def.Name), Def.Damage > 0.f && Def.StructureDamage > 0.f);
			TestTrue(FString::Printf(TEXT("%s is steadier when aimed"), Def.Name), Def.AimSpread < Def.HipSpread);
			TestEqual(FString::Printf(TEXT("%s starts loaded"), Def.Name), FRamStack::Make(ERamItem(Index), ERamRarity::Common).Loaded, Def.Magazine);
		}
		else { TestTrue(FString::Printf(TEXT("%s restores something"), Def.Name), Def.Heals + Def.Shields > 0.f); }
	}
	return true;
}

#endif
