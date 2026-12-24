#include "Misc/AutomationTest.h"
#include "RamBuildGrid.h"
#include "RamPiece.h"
#include "Components/BoxComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRamBuildGridTest, "Ramshackle.Building.SupportAndEdit",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FRamBuildGridTest::RunTest(const FString&)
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

	URamBuildGrid* Grid = World->GetSubsystem<URamBuildGrid>();
	auto At = [](ERamPiece Piece, int32 X, int32 Y, int32 Z, uint8 Axis = 0) { FRamSlot S; S.Piece = Piece; S.Cell = FIntVector(X, Y, Z); S.Axis = Axis; return S; };

	TestFalse(TEXT("nothing can hang in mid-air"), Grid->CanPlace(At(ERamPiece::Floor, 0, 0, 5), 0));
	ARamPiece* WallA = Grid->Place(At(ERamPiece::Wall, 0, 0, 0), 0, ERamMaterial::Wood, nullptr);
	ARamPiece* WallB = Grid->Place(At(ERamPiece::Wall, 1, 0, 0), 0, ERamMaterial::Stone, nullptr);
	TestNotNull(TEXT("wall stands on the ground"), WallA);
	TestNotNull(TEXT("second wall stands on the ground"), WallB);
	TestNull(TEXT("a slot holds one piece"), Grid->Place(At(ERamPiece::Wall, 0, 0, 0), 0, ERamMaterial::Wood, nullptr));
	ARamPiece* Deck = Grid->Place(At(ERamPiece::Floor, 0, 0, 1), 0, ERamMaterial::Wood, nullptr);
	ARamPiece* Ramp = Grid->Place(At(ERamPiece::Ramp, 0, 0, 1), 0, ERamMaterial::Wood, nullptr);
	TestNotNull(TEXT("floor rests on the walls"), Deck);
	TestNotNull(TEXT("ramp rests on the floor"), Ramp);
	if (!WallA || !WallB || !Deck || !Ramp) { return false; }
	TestTrue(TEXT("wall is grounded"), WallA->IsGrounded());
	TestFalse(TEXT("raised floor is not grounded"), Deck->IsGrounded());

	WallA->TakeDamage(10000.f, FDamageEvent(), nullptr, nullptr);
	TestEqual(TEXT("one wall gone, the rest still held"), Grid->NumPieces(), 3);
	WallB->TakeDamage(10000.f, FDamageEvent(), nullptr, nullptr);
	TestEqual(TEXT("last support gone, everything falls"), Grid->NumPieces(), 0);

	ARamPiece* Door = Grid->Place(At(ERamPiece::Wall, 3, 0, 0), 0, ERamMaterial::Metal, nullptr);
	auto Blocked = [World](float Y, float Z) { return World->LineTraceTestByChannel(FVector(1100.f, Y, Z), FVector(1300.f, Y, Z), ECC_Visibility); };
	TestTrue(TEXT("whole wall blocks shots"), Blocked(200.f, 100.f));
	TestTrue(TEXT("doorway edit accepted"), Door && Door->SetMask((1 << 1) | (1 << 4)));
	TestFalse(TEXT("doorway lets shots through"), Blocked(200.f, 100.f));
	TestTrue(TEXT("wall beside the doorway still blocks"), Blocked(60.f, 100.f));
	TestFalse(TEXT("cannot edit away a whole wall"), Door && Door->SetMask(0x1FF));

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
