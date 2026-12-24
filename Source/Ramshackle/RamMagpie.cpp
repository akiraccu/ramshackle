#include "RamMagpie.h"
#include "RamArt.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"

ARamMagpie::ARamMagpie()
{
	PrimaryActorTick.bCanEverTick = true;
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetRootComponent(Body);
	for (int32 Index = 0; Index < 2; ++Index)
	{
		Rotors[Index] = CreateDefaultSubobject<UStaticMeshComponent>(Index ? TEXT("RotorFore") : TEXT("RotorAft"));
		Rotors[Index]->SetupAttachment(Body);
		Rotors[Index]->SetRelativeLocation(FVector(Index ? 400.f : -600.f, 0.f, 750.f));
		Rotors[Index]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}

void ARamMagpie::Fit()
{
	Body->SetStaticMesh(RamArt::Mesh(TEXT("Magpie")));
	for (UStaticMeshComponent* Rotor : Rotors) { Rotor->SetStaticMesh(RamArt::Mesh(TEXT("Rotor"))); }
}

void ARamMagpie::Moor(const FVector& Where, const FRotator& Facing)
{
	Fit();
	bMoored = true;
	SetActorLocationAndRotation(Where, Facing);
}

void ARamMagpie::ChartCourse()
{
	Fit();
	const float Angle = FMath::FRandRange(0.f, 360.f);
	Heading = FRotator(0.f, Angle, 0.f).Vector();
	const FVector Middle = FVector(-Heading.Y, Heading.X, 0.f) * FMath::FRandRange(-25000.f, 25000.f) + FVector(0.f, 0.f, 42000.f);
	Start = Middle - Heading * Length * 0.5f;
	Travelled = 0.f;
	SetActorLocationAndRotation(Start, Heading.Rotation());
}

float ARamMagpie::ProgressNear(const FVector& Where) const { return ((Where - Start) | Heading) / Length; }

void ARamMagpie::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	for (int32 Index = 0; Index < 2; ++Index) { Rotors[Index]->AddLocalRotation(FRotator(0.f, (Index ? -620.f : 620.f) * DeltaSeconds, 0.f)); }
	const APlayerCameraManager* Eyes = UGameplayStatics::GetPlayerCameraManager(this, 0);
	const float Away = Eyes ? FVector::Dist(Eyes->GetCameraLocation(), GetActorLocation()) : 1.e6f;
	RamArt::Hum(this, Engine, TEXT("Loop_Magpie"), FMath::Square(FMath::Clamp(1.f - Away / 30000.f, 0.f, 1.f)) * (bMoored ? 0.25f : 0.8f));
	if (bMoored) { return; }
	Travelled += Speed * DeltaSeconds;
	const float Sway = FMath::Sin(Travelled / 9000.f);
	SetActorLocationAndRotation(Start + Heading * Travelled + FVector(0.f, 0.f, Sway * 60.f), Heading.Rotation() + FRotator(0.f, 0.f, Sway * 1.5f));
}
