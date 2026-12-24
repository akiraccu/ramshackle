#include "RamPiece.h"
#include "RamArt.h"
#include "RamSparks.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

void FRamShape::AddBlock(const FVector (&Top)[4], const FVector (&Bottom)[4])
{
	FVector Centre = FVector::ZeroVector;
	for (int32 i = 0; i < 4; ++i) { Centre += (Top[i] + Bottom[i]) / 8.f; }

	auto Triangle = [&](FVector A, FVector B, FVector C)
	{
		FVector Normal = (B - A) ^ (C - A);
		if (Normal.IsNearlyZero()) { return; }
		// Unreal draws a face whose cross product points away from the viewer, so wind it inwards.
		if ((Normal | ((A + B + C) / 3.f - Centre)) > 0.f) { Swap(B, C); } else { Normal = -Normal; }
		Normal.Normalize();
		const FVector Flat = Normal.GetAbs();
		for (const FVector& P : { A, B, C })
		{
			Triangles.Add(Vertices.Add(P));
			Normals.Add(Normal);
			UVs.Add((Flat.Z >= Flat.X && Flat.Z >= Flat.Y ? FVector2D(P.X, P.Y) : Flat.X >= Flat.Y ? FVector2D(P.Y, -P.Z) : FVector2D(P.X, -P.Z)) / 200.f);
		}
	};
	auto Quad = [&](const FVector& A, const FVector& B, const FVector& C, const FVector& D) { Triangle(A, B, C); Triangle(A, C, D); };

	Quad(Top[0], Top[1], Top[2], Top[3]);
	Quad(Bottom[0], Bottom[1], Bottom[2], Bottom[3]);
	for (int32 i = 0; i < 4; ++i)
	{
		const int32 n = (i + 1) % 4;
		Quad(Top[i], Top[n], Bottom[n], Bottom[i]);
	}
}

void FRamShape::AddBox(const FVector& A, const FVector& B)
{
	const FVector Top[4] = { { A.X, A.Y, B.Z }, { B.X, A.Y, B.Z }, { B.X, B.Y, B.Z }, { A.X, B.Y, B.Z } };
	const FVector Bottom[4] = { { A.X, A.Y, A.Z }, { B.X, A.Y, A.Z }, { B.X, B.Y, A.Z }, { A.X, B.Y, A.Z } };
	AddBlock(Top, Bottom);
}

void FRamShape::Build(ERamPiece Piece, uint8 Axis, uint8 Facing, uint16 Mask, FRamShape& Out)
{
	using namespace RamGrid;
	const float Half = Thick * 0.5f;
	const FVector Down(0.f, 0.f, -Thick);

	switch (Piece)
	{
	case ERamPiece::Wall:
		for (int32 Tile = 0; Tile < 9; ++Tile)
		{
			if (Mask & (1 << Tile)) { continue; }
			const float U0 = Cell / 3.f * (Tile % 3), Z0 = Height / 3.f * (Tile / 3);
			const float U1 = U0 + Cell / 3.f, Z1 = Z0 + Height / 3.f;
			if (Axis == 0) { Out.AddBox(FVector(-Half, U0, Z0), FVector(Half, U1, Z1)); }
			else { Out.AddBox(FVector(U0, -Half, Z0), FVector(U1, Half, Z1)); }
		}
		break;

	case ERamPiece::Floor:
		for (int32 Tile = 0; Tile < 4; ++Tile)
		{
			if (Mask & (1 << Tile)) { continue; }
			const FVector Min(Cell / 2.f * (Tile % 2), Cell / 2.f * (Tile / 2), -Half);
			Out.AddBox(Min, Min + FVector(Cell / 2.f, Cell / 2.f, Thick));
		}
		break;

	case ERamPiece::Ramp:
	{
		const float Y0 = (Mask & 1) ? Cell / 2.f : 0.f, Y1 = (Mask & 2) ? Cell / 2.f : Cell;
		auto Turned = [Facing](const FVector& P)
		{
			const FVector Middle(Cell / 2.f, Cell / 2.f, 0.f);
			return FRotator(0.f, 90.f * (Facing & 3), 0.f).RotateVector(P - Middle) + Middle;
		};
		const FVector Top[4] = { Turned({ 0.f, Y0, 0.f }), Turned({ Cell, Y0, Height }), Turned({ Cell, Y1, Height }), Turned({ 0.f, Y1, 0.f }) };
		const FVector Bottom[4] = { Top[0] + Down, Top[1] + Down, Top[2] + Down, Top[3] + Down };
		Out.AddBlock(Top, Bottom);
		break;
	}

	case ERamPiece::Roof:
	{
		// Tile order is (0,0) (1,0) (0,1) (1,1). An edge midpoint rises only when both its corners do.
		auto Raised = [Mask](int32 X, int32 Y) { return (Mask & (1 << (X + 2 * Y))) != 0; };
		const float C = Cell / 2.f;
		for (int32 Tile = 0; Tile < 4; ++Tile)
		{
			const int32 X = Tile % 2, Y = Tile / 2;
			const FVector Corner(X * Cell, Y * Cell, Raised(X, Y) ? Height : 0.f);
			const FVector MidX(C, Y * Cell, Raised(X, Y) && Raised(1 - X, Y) ? Height : 0.f);
			const FVector MidY(X * Cell, C, Raised(X, Y) && Raised(X, 1 - Y) ? Height : 0.f);
			const FVector Peak(C, C, Height * (Mask == 0 ? 0.6f : 1.f));
			const FVector Top[4] = { Corner, MidX, Peak, MidY };
			const FVector Bottom[4] = { Corner + Down, MidX + Down, Peak + Down, MidY + Down };
			Out.AddBlock(Top, Bottom);
		}
		break;
	}
	}
}

void FRamShape::Apply(UProceduralMeshComponent* Mesh, int32 Section, bool bCollision) const
{
	Mesh->CreateMeshSection_LinearColor(Section, Vertices, Triangles, Normals, UVs, TArray<FLinearColor>(), TArray<FProcMeshTangent>(), bCollision);
}

ARamPiece::ARamPiece()
{
	PrimaryActorTick.bCanEverTick = true;
	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Mesh"));
	Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Mesh->bUseAsyncCooking = false;
	SetRootComponent(Mesh);
}

FLinearColor ARamPiece::ColourOf(ERamMaterial Kind)
{
	switch (Kind)
	{
	case ERamMaterial::Wood: return FLinearColor(0.42f, 0.17f, 0.07f);
	case ERamMaterial::Stone: return FLinearColor(0.16f, 0.15f, 0.19f);
	default: return FLinearColor(0.10f, 0.36f, 0.36f);
	}
}

void ARamPiece::Setup(const FRamSlot& InSlot, uint8 InFacing, ERamMaterial InMaterial, bool bInGrounded)
{
	Slot = InSlot;
	Facing = InFacing;
	Material = InMaterial;
	bGrounded = bInGrounded;

	// Wood is up quickly but stays weak; metal starts little better and ends far stronger.
	const FVector Stats = Material == ERamMaterial::Wood ? FVector(80.f, 160.f, 3.5f) : Material == ERamMaterial::Stone ? FVector(90.f, 300.f, 11.f) : FVector(100.f, 450.f, 22.f);
	Health = Stats.X;
	MaxHealth = Stats.Y;
	LeftToBuild = MaxHealth - Health;
	HealthPerSecond = LeftToBuild / Stats.Z;
	RamArt::PlayAt(this, *FString::Printf(TEXT("Place_%s"), RamArt::NameOf(Material)), GetActorLocation(), 5000.f, 0.8f);
	Rebuild();
}

void ARamPiece::Rebuild()
{
	FRamShape Shape;
	FRamShape::Build(Slot.Piece, Slot.Axis, Facing, Mask, Shape);
	Mesh->ClearAllMeshSections();
	Shape.Apply(Mesh, 0, true);
	if (!Mesh->GetMaterial(0) || !Mesh->GetMaterial(0)->IsA<UMaterialInstanceDynamic>())
	{
		if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ramshackle/Materials/M_Surface.M_Surface")))
		{
			UMaterialInstanceDynamic* Tinted = UMaterialInstanceDynamic::Create(Base, this);
			Tinted->SetVectorParameterValue(TEXT("Color"), ColourOf(Material));
			Tinted->SetScalarParameterValue(TEXT("Kind"), float(uint8(Material)));
			Mesh->SetMaterial(0, Tinted);
		}
	}
}

void ARamPiece::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Gain = FMath::Min(LeftToBuild, HealthPerSecond * DeltaSeconds);
	Health += Gain;
	LeftToBuild -= Gain;
	if (LeftToBuild <= 0.f) { SetActorTickEnabled(false); }
}

float ARamPiece::TakeDamage(float Amount, const FDamageEvent& Event, AController* EventInstigator, AActor* Causer)
{
	if (bFalling || Amount <= 0.f) { return 0.f; }
	const float Dealt = FMath::Min(Health, Amount);
	Health -= Dealt;
	if (Health <= 0.f)
	{
		bFalling = true;
		RamArt::PlayAt(this, *FString::Printf(TEXT("Break_%s"), RamArt::NameOf(Material)), GetActorLocation(), 7000.f);
		if (ARamSparks* Sparks = ARamSparks::Of(this)) { Sparks->Wreck(Mesh->Bounds.GetBox(), ColourOf(Material), 18, 38.f); }
		if (URamBuildGrid* Grid = GetWorld()->GetSubsystem<URamBuildGrid>()) { Grid->Remove(this); }
		Destroy();
	}
	return Dealt;
}

bool ARamPiece::SetMask(uint16 NewMask)
{
	const uint16 All = Slot.Piece == ERamPiece::Ramp ? 3 : uint16((1 << TileCount(Slot.Piece)) - 1);
	NewMask &= All;
	// Something must remain. A roof only bends, so every corner may be raised.
	if (NewMask == All && Slot.Piece != ERamPiece::Roof) { return false; }
	Mask = NewMask;
	Rebuild();
	return true;
}

void ARamPiece::SetFacing(uint8 NewFacing)
{
	Facing = NewFacing & 3;
	Rebuild();
}

void ARamPiece::Collapse(float Delay)
{
	bFalling = true;
	SetLifeSpan(Delay);
}
