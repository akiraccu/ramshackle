#include "Misc/AutomationTest.h"
#include "RamArsenal.h"
#include "RamBuildComponent.h"
#include "RamBuildGrid.h"
#include "RamCharacter.h"
#include "RamPickup.h"
#include "RamPiece.h"
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRamFighterTest, "Ramshackle.Fighter.PackAndShelter",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FRamFighterTest::RunTest(const FString&)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();

	AActor* Ground = World->SpawnActor<AActor>();
	UBoxComponent* Slab = NewObject<UBoxComponent>(Ground);
	Slab->SetBoxExtent(FVector(4000.f, 4000.f, 50.f));
	Slab->SetCollisionProfileName(TEXT("BlockAll"));
	Slab->SetCollisionObjectType(ECC_WorldStatic);
	Ground->SetRootComponent(Slab);
	Slab->RegisterComponent();
	Ground->SetActorLocation(FVector(0.f, 0.f, -50.f));

	ARamCharacter* Fighter = World->SpawnActor<ARamCharacter>(ARamCharacter::StaticClass(), FTransform(FVector(200.f, 200.f, 96.f)));
	if (!TestNotNull(TEXT("fighter spawns"), Fighter)) { return false; }

	// Pack: trade two slots, trade with an empty one, then drop.
	URamArsenal* Arsenal = Fighter->GetArsenal();
	Arsenal->Give(FRamStack::Make(ERamItem::Rattler, ERamRarity::Rare), 30);
	Arsenal->Give(FRamStack::Make(ERamItem::PatchKit, ERamRarity::Common, 2), 0);
	Arsenal->Swap(0, 1);
	TestTrue(TEXT("trading moves both items"), Arsenal->GetSlot(0).Item == ERamItem::PatchKit && Arsenal->GetSlot(1).Item == ERamItem::Rattler);
	Arsenal->Swap(1, 4);
	TestTrue(TEXT("an item can move to an empty slot"), Arsenal->GetSlot(1).IsEmpty() && Arsenal->GetSlot(4).Item == ERamItem::Rattler);
	Arsenal->Swap(0, 9);
	TestTrue(TEXT("a slot that does not exist changes nothing"), Arsenal->GetSlot(0).Item == ERamItem::PatchKit);
	Arsenal->Select(4);
	Arsenal->Drop(4);
	int32 OnGround = 0;
	for (TActorIterator<ARamPickup> It(World); It; ++It) { ++OnGround; }
	TestEqual(TEXT("a dropped item lies on the ground"), OnGround, 1);
	TestTrue(TEXT("dropping the held item brings back the hook"), Arsenal->GetSlot(4).IsEmpty() && Arsenal->GetActive() == URamArsenal::ToolSlot);

	// Shelter: one wall, on the side the threat is on, paid for.
	URamBuildComponent* Build = Fighter->GetBuild();
	URamBuildGrid* Grid = World->GetSubsystem<URamBuildGrid>();
	TestFalse(TEXT("no materials, no wall"), Build->Shelter(FVector(3000.f, 200.f, 96.f)));
	Build->AddStock(ERamMaterial::Wood, RamGrid::Cost);
	TestTrue(TEXT("a wall goes up"), Build->Shelter(FVector(3000.f, 200.f, 96.f)));
	TestEqual(TEXT("and is paid for"), Build->GetStock(ERamMaterial::Wood), 0);
	FHitResult Hit;
	const bool bBlocked = World->LineTraceSingleByChannel(Hit, FVector(3000.f, 200.f, 96.f), FVector(200.f, 200.f, 96.f), ECC_Visibility);
	TestTrue(TEXT("it stands between fighter and threat"), bBlocked && Cast<ARamPiece>(Hit.GetActor()) != nullptr);
	TestEqual(TEXT("only one wall"), Grid->NumPieces(), 1);

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
