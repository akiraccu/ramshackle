#include "RamDrum.h"
#include "RamArt.h"
#include "RamBuildComponent.h"
#include "RamPickup.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"

ARamDrum::ARamDrum()
{
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	SetRootComponent(Mesh);
}

void ARamDrum::BeginPlay()
{
	Super::BeginPlay();
	Mesh->SetStaticMesh(RamArt::Mesh(TEXT("Supply_Drum")));
}

FRamStack ARamDrum::RollGun(int32 Luck)
{
	const float Roll = FMath::FRand();
	const ERamItem Gun = Roll < 0.34f ? ERamItem::Rattler : Roll < 0.62f ? ERamItem::Stitcher : Roll < 0.9f ? ERamItem::Boiler : ERamItem::Longcase;
	// Each point of luck is another chance to climb a tier.
	int32 Tier = 0;
	for (int32 Try = 0; Try < 2 + Luck; ++Try) { Tier += FMath::FRand() < 0.33f ? 1 : 0; }
	return FRamStack::Make(Gun, ERamRarity(FMath::Min(Tier, 4)));
}

FRamStack ARamDrum::RollHealing()
{
	return FMath::FRand() < 0.6f ? FRamStack::Make(ERamItem::FizzTonic, ERamRarity::Uncommon, FMath::RandRange(2, 3)) : FRamStack::Make(ERamItem::PatchKit, ERamRarity::Common, 1);
}

void ARamDrum::Open(AActor* Opener)
{
	const FVector Towards = (Opener->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	const FVector Across(-Towards.Y, Towards.X, 0.f);
	SetActorEnableCollision(false);
	RamArt::PlayAt(this, TEXT("Drum_Open"), GetActorLocation(), 3500.f);
	const FRamStack Gun = RollGun(2);
	ARamPickup::Drop(GetWorld(), GetActorLocation() + Towards * 70.f + Across * 60.f + FVector(0.f, 0.f, 60.f), Gun, AmmoFor(Gun));
	ARamPickup::Drop(GetWorld(), GetActorLocation() + Towards * 70.f - Across * 60.f + FVector(0.f, 0.f, 60.f), RollHealing());
	if (URamBuildComponent* Build = Opener->FindComponentByClass<URamBuildComponent>()) { Build->AddStock(ERamMaterial(FMath::RandRange(0, 2)), 30); }
	Destroy();
}
