#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Styling/SlateBrush.h"
#include "RamTypes.h"
#include "RamHUD.generated.h"

class ARamCharacter;
class ARamGameMode;
class SWidget;
class UTexture2D;
struct FRamHitNote;

/** Owns the lobby, the in-match display and the ending, and shows whichever the match calls for. */
UCLASS()
class RAMSHACKLE_API ARamHUD : public AHUD
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

	struct FPop { FVector Where; FString Text; FLinearColor Colour; double At = 0.0; float Drift = 0.f; float Size = 20.f; };
	TArray<FPop> Pops;
	double HitAt = -10.0;
	bool bHitKilled = false;
	bool bBigMap = false;
	bool bPack = false;
	FSlateBrush BigMap, MiniMap;
	/** One picture per item; ERamItem::None is the salvage hook. */
	FSlateBrush Icons[int32(ERamItem::Count)];

	ARamGameMode* GetMode() const;
	ARamCharacter* GetFighter() const;

private:
	void OnHit(const FRamHitNote& Note);
	void ShowScreen(int32 Screen);
	TSharedRef<SWidget> MakeLobby();
	TSharedRef<SWidget> MakeEnding();
	TSharedRef<SWidget> MakePack();

	UPROPERTY(Transient) TObjectPtr<UTexture2D> MapTexture;
	UPROPERTY(Transient) TArray<TObjectPtr<UTexture2D>> IconTextures;
	TWeakObjectPtr<ARamCharacter> Bound;
	TSharedPtr<SWidget> Display, Screen;
	int32 ShownScreen = -1;
	/** The pack slot picked first, waiting for the one to trade it with. */
	int32 Picked = -1;
};
