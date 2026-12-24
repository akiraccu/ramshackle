#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "RamAnimInstance.generated.h"

class UAnimSequence;

/** Poses a fighter straight from the stock movement clips, with aiming, recoil, reloads and swings laid over the top. */
UCLASS(Transient, NotBlueprintable)
class RAMSHACKLE_API URamAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	virtual void NativeInitializeAnimation() override;

	void Shoot() { ++Shots; }
	void Swing() { ++Swings; }
	int32 GetShots() const { return Shots; }
	int32 GetSwings() const { return Swings; }

	/** Where a held thing sits on the right hand so that its +X points ahead of the body. */
	static FTransform Grip(bool bGun);

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;

private:
	int32 Shots = 0;
	int32 Swings = 0;
};
