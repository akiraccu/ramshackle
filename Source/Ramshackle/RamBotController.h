#pragma once
#include "CoreMinimal.h"
#include "AIController.h"
#include "RamBotController.generated.h"

class ARamCharacter;

/** An opponent: drops at a place, loots, keeps ahead of the ash, heals, and fights what it can see. */
UCLASS()
class RAMSHACKLE_API ARamBotController : public AAIController
{
	GENERATED_BODY()
public:
	ARamBotController();
	virtual void Tick(float DeltaSeconds) override;

	FVector DropGoal = FVector::ZeroVector;
	float JumpAt = 0.5f;

private:
	void Think(ARamCharacter* Me);
	void Fly(ARamCharacter* Me);
	void Walk(ARamCharacter* Me, float DeltaSeconds);
	void AimAndShoot(ARamCharacter* Me, float DeltaSeconds);
	ARamCharacter* FindEnemy(const ARamCharacter* Me) const;
	bool CanSee(const ARamCharacter* Me, const ARamCharacter* Other) const;
	int32 PickGun(const ARamCharacter* Me, float Metres) const;
	int32 PickHealing(const ARamCharacter* Me) const;

	TWeakObjectPtr<ARamCharacter> Enemy;
	TWeakObjectPtr<AActor> LootGoal;
	FVector Goal = FVector::ZeroVector;
	FVector AimOffset = FVector::ZeroVector;
	float ThinkIn = 0.f;
	float LastVigour = 100.f;
	double ShelterAfter = 0.0;
	float Reaction = 0.f;
	float StuckFor = 0.f;
	float DetourFor = 0.f;
	float Side = 1.f;
	float Skill = 0.5f;
	bool bHasGoal = false;
	bool bHealing = false;
};
