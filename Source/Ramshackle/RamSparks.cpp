#include "RamSparks.h"
#include "RamCharacter.h"
#include "RamGameMode.h"
#include "RamPiece.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"

ARamSparks::ARamSparks()
{
	PrimaryActorTick.bCanEverTick = true;
	Boxes = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Boxes"));
	Boxes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Boxes->SetCastShadow(false);
	Boxes->NumCustomDataFloats = 4;
	SetRootComponent(Boxes);
}

void ARamSparks::BeginPlay()
{
	Super::BeginPlay();
	Boxes->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Boxes->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ramshackle/Materials/M_Spark.M_Spark")));
	Bits.SetNum(Most);
	Places.Init(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector), Most);
	Boxes->AddInstances(Places, false, true);
}

ARamSparks* ARamSparks::Of(const UObject* Context)
{
	const UWorld* World = Context ? Context->GetWorld() : nullptr;
	const ARamGameMode* Mode = World ? World->GetAuthGameMode<ARamGameMode>() : nullptr;
	return Mode && FApp::CanEverRender() ? Mode->GetSparks() : nullptr;
}

void ARamSparks::Add(const FVector& Where, const FVector& Velocity, const FVector& Scale, const FQuat& Turn, const FLinearColor& Colour, float Glow, float Life, float Gravity)
{
	if (Bits.Num() != Most) { return; }
	Bits[Next] = { Where, Velocity, Scale, Turn, 0.f, Life, Gravity };
	const float Data[] = { Colour.R, Colour.G, Colour.B, Glow };
	Boxes->SetCustomData(Next, Data, false);
	Next = (Next + 1) % Most;
	Live = Most;
}

void ARamSparks::Flash(const FVector& Muzzle, const FVector& Along, float Size)
{
	const FQuat Aim = Along.ToOrientationQuat();
	for (int32 Petal = 0; Petal < 4; ++Petal)
	{
		const FQuat Turn = Aim * FRotator(FMath::FRandRange(-38.f, 38.f), FMath::FRandRange(-38.f, 38.f), FMath::FRandRange(0.f, 90.f)).Quaternion();
		const float Long = Size * FMath::FRandRange(0.16f, 0.34f);
		Add(Muzzle + Turn.GetForwardVector() * Long * 50.f, Along * 200.f, FVector(Long, 0.045f * Size, 0.045f * Size), Turn, FLinearColor(1.f, 0.62f, 0.2f), 9.f, 0.05f, 0.f);
	}
}

void ARamSparks::Tracer(const FVector& From, const FVector& To)
{
	constexpr float Speed = 42000.f, Long = 420.f;
	const FVector Along = (To - From).GetSafeNormal();
	const float Distance = FVector::Dist(From, To);
	if (Distance < Long * 1.5f) { return; }
	Add(From + Along * Long * 0.6f, Along * Speed, FVector(Long / 100.f, 0.018f, 0.018f), Along.ToOrientationQuat(), FLinearColor(1.f, 0.78f, 0.42f), 4.f, FMath::Min((Distance - Long) / Speed, 0.6f), 0.f);
}

void ARamSparks::Chips(const FHitResult& Hit, int32 Count, float Size)
{
	FLinearColor Colour(0.36f, 0.27f, 0.12f);
	if (const ARamPiece* Piece = Cast<ARamPiece>(Hit.GetActor())) { Colour = ARamPiece::ColourOf(Piece->GetMaterialKind()); }
	else if (Cast<ARamCharacter>(Hit.GetActor())) { Colour = FLinearColor(0.85f, 0.8f, 0.7f); }
	else if (const UPrimitiveComponent* Part = Hit.GetComponent())
	{
		if (Part->ComponentHasTag(TEXT("Wood"))) { Colour = ARamPiece::ColourOf(ERamMaterial::Wood); }
		else if (Part->ComponentHasTag(TEXT("Stone"))) { Colour = ARamPiece::ColourOf(ERamMaterial::Stone); }
		else if (Part->ComponentHasTag(TEXT("Metal"))) { Colour = FLinearColor(1.f, 0.6f, 0.2f) * 2.f; }
		else if (Part->ComponentHasTag(TEXT("Water"))) { Colour = FLinearColor(0.4f, 0.56f, 0.56f); }
	}
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FVector Away = (Hit.ImpactNormal * 1.2f + FMath::VRand()).GetSafeNormal();
		const float Edge = Size * FMath::FRandRange(0.5f, 1.2f) / 100.f;
		Add(Hit.ImpactPoint + Hit.ImpactNormal * 3.f, Away * FMath::FRandRange(120.f, 420.f), FVector(Edge, Edge * 0.7f, Edge * 0.5f), FQuat(FMath::VRand(), FMath::FRandRange(0.f, 3.f)), Colour * FMath::FRandRange(0.7f, 1.3f), 1.f, FMath::FRandRange(0.3f, 0.6f), 980.f);
	}
}

void ARamSparks::Wreck(const FBox& Volume, const FLinearColor& Colour, int32 Count, float Size)
{
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FVector Where = FMath::RandPointInBox(Volume);
		const FVector Away = (Where - Volume.GetCenter()).GetSafeNormal() + FVector(0.f, 0.f, 0.5f);
		const float Edge = Size * FMath::FRandRange(0.4f, 1.2f) / 100.f;
		Add(Where, Away * FMath::FRandRange(120.f, 380.f), FVector(Edge * 1.8f, Edge * 0.7f, Edge * 0.25f), FQuat(FMath::VRand(), FMath::FRandRange(0.f, 3.f)), Colour * FMath::FRandRange(0.6f, 1.2f), 1.f, FMath::FRandRange(0.6f, 1.1f), 980.f);
	}
}

void ARamSparks::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Live <= 0) { return; }
	Live = 0;
	for (int32 Index = 0; Index < Bits.Num(); ++Index)
	{
		FBit& Bit = Bits[Index];
		if (Bit.Age >= Bit.Life) { Places[Index].SetScale3D(FVector::ZeroVector); continue; }
		++Live;
		// Place first, then move on, so even the shortest flash is drawn once where it began.
		const float Fade = Bit.Gravity > 0.f ? FMath::Min(1.f, (Bit.Life - Bit.Age) / (Bit.Life * 0.4f)) : 1.f;
		Places[Index] = FTransform(Bit.Turn, Bit.Where, Bit.Scale * Fade);
		Bit.Velocity.Z -= Bit.Gravity * DeltaSeconds;
		Bit.Where += Bit.Velocity * DeltaSeconds;
		Bit.Age += DeltaSeconds;
	}
	Boxes->BatchUpdateInstancesTransforms(0, Places, true, true, true);
}
