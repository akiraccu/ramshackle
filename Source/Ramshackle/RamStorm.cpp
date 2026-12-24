#include "RamStorm.h"
#include "RamArt.h"
#include "RamCharacter.h"
#include "RamVitals.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"

namespace
{
	struct FAshPhase { float Wait, Close, Radius, HurtPerSecond; };
	// Metres and seconds. Waits shorten and the ash bites harder; about nine minutes in all.
	constexpr FAshPhase Phases[] = { { 75, 60, 620, 1 }, { 60, 50, 390, 1 }, { 50, 45, 225, 2 }, { 40, 35, 115, 5 }, { 30, 30, 45, 8 }, { 20, 25, 0, 10 } };
}

ARamStorm::ARamStorm()
{
	PrimaryActorTick.bCanEverTick = true;
	Wall = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Wall"));
	Wall->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Wall->SetCastShadow(false);
	SetRootComponent(Wall);
	SetActorHiddenInGame(true);
}

void ARamStorm::Begin()
{
	Wall->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
	if (UMaterialInterface* Ash = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ramshackle/Materials/M_Ashfall.M_Ashfall"), nullptr, LOAD_NoWarn | LOAD_Quiet)) { Wall->SetMaterial(0, Ash); SetActorHiddenInGame(false); }
	EnterPhase(0);
	PlaceWall();
}

void ARamStorm::EnterPhase(int32 NewPhase)
{
	Phase = NewPhase;
	bClosing = false;
	TimeLeft = Phases[Phase].Wait;
	FromCentre = Centre;
	FromRadius = Radius;
	NextRadius = Phases[Phase].Radius * 100.f;

	// Aim for a circle wholly inside this one, with its middle on dry land.
	const float Room = FMath::Max(0.f, FMath::Min(Radius, 78000.f) - NextRadius);
	for (int32 Try = 0; Try < 24; ++Try)
	{
		const FVector2D Offset(FMath::VRand());
		NextCentre = Centre + Offset.GetSafeNormal() * Room * FMath::Sqrt(FMath::FRand());
		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByObjectType(Hit, FVector(NextCentre, 60000.f), FVector(NextCentre, -60000.f), FCollisionObjectQueryParams(ECC_WorldStatic)) && Hit.ImpactPoint.Z > 200.f) { break; }
	}
}

void ARamStorm::PlaceWall()
{
	SetActorLocation(FVector(Centre, 20000.f));
	SetActorScale3D(FVector(FMath::Max(Radius, 1.f) / 50.f, FMath::Max(Radius, 1.f) / 50.f, 900.f));
}

void ARamStorm::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!IsActive()) { return; }

	if (const APlayerCameraManager* Eyes = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		// Grows louder over the last sixty metres to the wall, and stays loud beyond it.
		const float Inside = Radius - FVector2D::Distance(FVector2D(Eyes->GetCameraLocation()), Centre);
		RamArt::Hum(this, Roar, TEXT("Loop_Ash"), FMath::Clamp(1.f - Inside / 6000.f, 0.f, 1.f) * 0.8f);
	}
	TimeLeft = FMath::Max(0.f, TimeLeft - DeltaSeconds);
	if (bClosing)
	{
		const float Done = 1.f - TimeLeft / Phases[Phase].Close;
		Centre = FMath::Lerp(FromCentre, NextCentre, Done);
		Radius = FMath::Lerp(FromRadius, NextRadius, Done);
		PlaceWall();
	}
	if (TimeLeft <= 0.f)
	{
		if (!bClosing) { bClosing = true; TimeLeft = Phases[Phase].Close; RamArt::Play(this, TEXT("Ash_Warning")); }
		else if (Phase + 1 < int32(UE_ARRAY_COUNT(Phases))) { EnterPhase(Phase + 1); }
	}

	if ((HurtIn -= DeltaSeconds) > 0.f) { return; }
	HurtIn += 1.f;
	for (TActorIterator<ARamCharacter> It(GetWorld()); It; ++It)
	{
		if (It->GetVitals()->IsAlive() && IsOutside(It->GetActorLocation())) { It->TakeDamage(Phases[Phase].HurtPerSecond, FDamageEvent(), nullptr, this); }
	}
}
