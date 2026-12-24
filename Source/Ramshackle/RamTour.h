#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RamTour.generated.h"

class ARamCharacter;
class ARamGameMode;

/** Test helper, started with -RamTour: plays through a match by itself, taking pictures and timing frames. */
UCLASS()
class RAMSHACKLE_API ARamTour : public AActor
{
	GENERATED_BODY()
public:
	ARamTour();
	virtual void Tick(float DeltaSeconds) override;
	virtual void BeginPlay() override;

private:
	void Shoot(const TCHAR* Name);
	void Next();
	bool Once(int32 Mark, float At);
	void Look(ARamCharacter* Me, const FVector& Where, float Pitch) const;

	/** Ends the tour, saving the sound first if it was being recorded. */
	void Finish();

	/** With -RamTourSound the tour records what the game plays, turned down so far that the speakers stay quiet. */
	bool bRecording = false;
	double RecordingSince = 0.0;
	int32 Step = 0;
	float Clock = 0.f;
	int32 Done = 0;
	FVector Goal = FVector::ZeroVector;
	float JumpAt = 0.5f;
	double FrameSum = 0.0;
	double FrameWorst = 0.0;
	int32 Frames = 0;
	/** Frames left to ignore after a picture, since saving it stalls the game. */
	int32 Skip = 0;
	UPROPERTY(Transient) TObjectPtr<class ACameraActor> Side;
	void Watch(ARamCharacter* Me, const FVector& From, float Up);
};
