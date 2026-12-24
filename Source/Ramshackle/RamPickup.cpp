#include "RamPickup.h"
#include "RamArt.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

ARamPickup::ARamPickup()
{
	PrimaryActorTick.bCanEverTick = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetRootComponent(Mesh);
}

void ARamPickup::SetStack(const FRamStack& InStack, int32 InAmmo)
{
	Stack = InStack;
	Ammo = InAmmo;
	Mesh->SetStaticMesh(RamArt::Mesh(RamArt::NameOf(Stack.Item)));
	Mesh->SetRelativeScale3D(FVector(Stack.Def().bGun ? 1.25f : 1.6f));
}

ARamPickup* ARamPickup::Drop(UWorld* World, const FVector& Where, const FRamStack& Stack, int32 Ammo)
{
	FVector Rest = Where;
	FHitResult Hit;
	if (World->LineTraceSingleByObjectType(Hit, Where + FVector(0.f, 0.f, 60.f), Where - FVector(0.f, 0.f, 5000.f), FCollisionObjectQueryParams(ECC_TO_BITFIELD(ECC_WorldStatic) | ECC_TO_BITFIELD(ECC_WorldDynamic))))
	{
		Rest = Hit.ImpactPoint + FVector(0.f, 0.f, 45.f);
	}
	ARamPickup* Pickup = World->SpawnActor<ARamPickup>(ARamPickup::StaticClass(), FTransform(Rest));
	if (Pickup) { Pickup->SetStack(Stack, Ammo); }
	return Pickup;
}

void ARamPickup::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AddActorWorldRotation(FRotator(0.f, 60.f * DeltaSeconds, 0.f));
}
