#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RamSparks.generated.h"

class UInstancedStaticMeshComponent;

/** Every tracer, muzzle flash and flying chip in the match, drawn as one batch of small boxes. */
UCLASS()
class RAMSHACKLE_API ARamSparks : public AActor
{
	GENERATED_BODY()
public:
	ARamSparks();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** The match's sparks, or null where nothing is drawn, such as in tests. */
	static ARamSparks* Of(const UObject* Context);

	void Flash(const FVector& Muzzle, const FVector& Along, float Size);
	void Tracer(const FVector& From, const FVector& To);
	/** Chips thrown off a surface in its own colour. */
	void Chips(const FHitResult& Hit, int32 Count, float Size = 6.f);
	/** Something coming apart: pieces scattered through a box. */
	void Wreck(const FBox& Volume, const FLinearColor& Colour, int32 Count, float Size);

private:
	struct FBit { FVector Where, Velocity, Scale; FQuat Turn; float Age = 0.f, Life = 0.f, Gravity = 0.f; };
	void Add(const FVector& Where, const FVector& Velocity, const FVector& Scale, const FQuat& Turn, const FLinearColor& Colour, float Glow, float Life, float Gravity);

	static constexpr int32 Most = 512;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> Boxes;
	TArray<FBit> Bits;
	TArray<FTransform> Places;
	int32 Next = 0;
	int32 Live = 0;
};
