#include "RamBotController.h"
#include "RamArsenal.h"
#include "RamBuildComponent.h"
#include "RamCharacter.h"
#include "RamDrum.h"
#include "RamGameMode.h"
#include "RamMovementComponent.h"
#include "RamPickup.h"
#include "RamPiece.h"
#include "RamStorm.h"
#include "RamVitals.h"
#include "Engine/World.h"
#include "EngineUtils.h"

ARamBotController::ARamBotController()
{
	PrimaryActorTick.bCanEverTick = true;
	bSetControlRotationFromPawnOrientation = false;
	Skill = FMath::FRandRange(0.25f, 0.85f);
	Side = FMath::RandBool() ? 1.f : -1.f;
}

bool ARamBotController::CanSee(const ARamCharacter* Me, const ARamCharacter* Other) const
{
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RamBotSight), false, Me);
	const bool bBlocked = GetWorld()->LineTraceSingleByChannel(Hit, Me->GetPawnViewLocation(), Other->GetActorLocation() + FVector(0.f, 0.f, 40.f), ECC_GameTraceChannel1, Params);
	return !bBlocked || Hit.GetActor() == Other;
}

ARamCharacter* ARamBotController::FindEnemy(const ARamCharacter* Me) const
{
	ARamCharacter* Best = nullptr;
	float BestDistance = 9500.f;
	const FVector Facing = GetControlRotation().Vector();
	for (TActorIterator<ARamCharacter> It(GetWorld()); It; ++It)
	{
		if (*It == Me || !It->GetVitals()->IsAlive() || It->IsAboard()) { continue; }
		const FVector To = It->GetActorLocation() - Me->GetActorLocation();
		const float Distance = To.Size();
		if (Distance >= BestDistance || (Distance > 1500.f && (To.GetSafeNormal() | Facing) < 0.25f) || !CanSee(Me, *It)) { continue; }
		Best = *It;
		BestDistance = Distance;
	}
	return Best;
}

int32 ARamBotController::PickGun(const ARamCharacter* Me, float Metres) const
{
	int32 Best = URamArsenal::ToolSlot;
	float BestScore = 0.f;
	for (int32 Slot = 0; Slot < URamArsenal::NumSlots; ++Slot)
	{
		const FRamStack& Stack = Me->GetArsenal()->GetSlot(Slot);
		if (Stack.IsEmpty() || !Stack.Def().bGun || Stack.Loaded + Me->GetArsenal()->GetReserve(Stack.Def().Ammo) <= 0) { continue; }
		const bool bNear = Stack.Item == ERamItem::Boiler || Stack.Item == ERamItem::Stitcher;
		const float Score = (Metres < 14.f ? (bNear ? 3.f : 1.f) : Metres > 60.f ? (bNear ? 0.3f : 2.f) : (Stack.Item == ERamItem::Boiler ? 0.5f : 2.f)) + 0.2f * uint8(Stack.Rarity);
		if (Score > BestScore) { Best = Slot; BestScore = Score; }
	}
	return Best;
}

int32 ARamBotController::PickHealing(const ARamCharacter* Me) const
{
	for (int32 Slot = 0; Slot < URamArsenal::NumSlots; ++Slot)
	{
		const FRamStack& Stack = Me->GetArsenal()->GetSlot(Slot);
		if (Stack.IsEmpty() || Stack.Def().bGun) { continue; }
		if ((Stack.Def().Heals > 0.f && Me->GetVitals()->GetHealth() < 65.f) || (Stack.Def().Shields > 0.f && Me->GetVitals()->GetShield() < 75.f)) { return Slot; }
	}
	return URamArsenal::ToolSlot;
}

void ARamBotController::Think(ARamCharacter* Me)
{
	ARamCharacter* Seen = FindEnemy(Me);
	if (Seen && Enemy.Get() != Seen) { Reaction = FMath::Lerp(0.9f, 0.25f, Skill); }
	Enemy = Seen;
	const FVector Here = Me->GetActorLocation();
	URamArsenal* Arsenal = Me->GetArsenal();

	// Under fire, better fighters wall themselves off, then come round the side or patch up behind it.
	const float Vigour = Me->GetVitals()->GetHealth() + Me->GetVitals()->GetShield();
	const bool bHurt = Vigour < LastVigour - 1.f;
	LastVigour = Vigour;
	const double Now = GetWorld()->GetTimeSeconds();
	if (Seen && bHurt && Now > ShelterAfter && FMath::FRand() < Skill && FVector::Dist(Here, Seen->GetActorLocation()) > 700.f && Me->GetBuild()->Shelter(Seen->GetActorLocation()))
	{
		ShelterAfter = Now + FMath::FRandRange(4.f, 8.f);
	}

	if (Seen)
	{
		bHealing = false;
		const float Metres = FVector::Dist(Here, Seen->GetActorLocation()) / 100.f;
		Arsenal->Select(PickGun(Me, Metres));
		if (FMath::FRand() < 0.12f) { Side = -Side; }
		// Circle at a comfortable range for the gun in hand.
		const FVector To = (Seen->GetActorLocation() - Here).GetSafeNormal2D();
		const bool bUnarmed = !Arsenal->GetHeld();
		const float Want = bUnarmed ? 90.f : (Arsenal->GetHeld()->Item == ERamItem::Boiler ? 6.f : 24.f);
		Goal = Here + FVector(-To.Y, To.X, 0.f) * Side * 500.f + To * FMath::Clamp((Metres - Want) * 60.f, -500.f, 700.f);
		bHasGoal = true;
		return;
	}

	const int32 Healing = PickHealing(Me);
	bHealing = Healing != URamArsenal::ToolSlot;
	if (bHealing) { Arsenal->Select(Healing); }

	const ARamGameMode* Mode = GetWorld()->GetAuthGameMode<ARamGameMode>();
	const ARamStorm* Storm = Mode ? Mode->GetStorm() : nullptr;
	if (Storm && Storm->IsActive())
	{
		const float Out = FVector2D::Distance(FVector2D(Here), Storm->GetNextCentre()) - Storm->GetNextRadius();
		const float Need = Out / 600.f;
		if (Storm->IsOutside(Here) || (Out > 0.f && (Storm->IsClosing() || Need > Storm->GetTimeLeft())))
		{
			LootGoal.Reset();
			Goal = FVector(Storm->GetNextCentre(), Here.Z);
			bHasGoal = true;
			return;
		}
	}

	int32 Guns = 0;
	for (int32 Slot = 0; Slot < URamArsenal::NumSlots; ++Slot) { Guns += !Arsenal->GetSlot(Slot).IsEmpty() && Arsenal->GetSlot(Slot).Def().bGun ? 1 : 0; }
	if (!LootGoal.IsValid() && Guns < 3)
	{
		float Best = FMath::Square(Guns == 0 ? 16000.f : 5500.f);
		auto Consider = [&](AActor* Item) { const float D = FVector::DistSquared(Item->GetActorLocation(), Here); if (D < Best) { Best = D; LootGoal = Item; } };
		for (TActorIterator<ARamDrum> It(GetWorld()); It; ++It) { Consider(*It); }
		for (TActorIterator<ARamPickup> It(GetWorld()); It; ++It) { Consider(*It); }
	}
	if (AActor* Item = LootGoal.Get())
	{
		Goal = Item->GetActorLocation();
		bHasGoal = true;
		if (FVector::Dist(Here, Goal) < 230.f)
		{
			if (ARamDrum* Drum = Cast<ARamDrum>(Item)) { Drum->Open(Me); } else { Arsenal->TakeNearestPickup(); }
			LootGoal.Reset();
		}
		return;
	}
	if (!bHasGoal || FVector::Dist2D(Here, Goal) < 600.f)
	{
		const FVector2D Centre = Storm && Storm->IsActive() ? Storm->GetNextCentre() : FVector2D(Here);
		const float Range = Storm && Storm->IsActive() ? FMath::Max(Storm->GetNextRadius() * 0.7f, 500.f) : 9000.f;
		Goal = FVector(Centre + FVector2D(FMath::VRand()) * Range, Here.Z);
		bHasGoal = true;
	}
}

void ARamBotController::Fly(ARamCharacter* Me)
{
	const FVector To = DropGoal - Me->GetActorLocation();
	const float Flat = To.Size2D(), Fall = FMath::Max(-To.Z, 1.f);
	SetControlRotation(FRotator(-FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(Fall, Flat)), 10.f, 80.f), To.Rotation().Yaw, 0.f));
	if (Flat > 300.f) { Me->AddMovementInput(To.GetSafeNormal2D()); }
}

void ARamBotController::Walk(ARamCharacter* Me, float DeltaSeconds)
{
	if (!bHasGoal || (bHealing && !Enemy.IsValid())) { return; }
	FVector Way = (Goal - Me->GetActorLocation()).GetSafeNormal2D();
	if (DetourFor > 0.f)
	{
		DetourFor -= DeltaSeconds;
		Way = FVector(-Way.Y, Way.X, 0.f) * Side * 0.9f + Way * 0.2f;
	}
	Me->AddMovementInput(Way);

	// Not getting anywhere: hop, then slide round, then slide back the other way.
	StuckFor = Me->GetVelocity().Size2D() < 90.f ? StuckFor + DeltaSeconds : 0.f;
	if (StuckFor > 0.35f) { Me->Jump(); }
	if (StuckFor > 1.f)
	{
		Side = -Side;
		DetourFor = FMath::FRandRange(0.7f, 1.6f);
		StuckFor = 0.f;
		if (!LootGoal.IsValid() && !Enemy.IsValid()) { bHasGoal = false; }
	}
}

void ARamBotController::AimAndShoot(ARamCharacter* Me, float DeltaSeconds)
{
	URamArsenal* Arsenal = Me->GetArsenal();
	FRotator Want = GetControlRotation();
	bool bPull = false;
	if (const ARamCharacter* Seen = Enemy.Get())
	{
		// The aim wanders, less for better shots, and tightens while the target stays in view.
		AimOffset = FMath::VInterpTo(AimOffset, FMath::VRand() * FMath::Lerp(170.f, 45.f, Skill), DeltaSeconds, 2.5f);
		Want = (Seen->GetActorLocation() + FVector(0.f, 0.f, 25.f) + AimOffset - Me->GetPawnViewLocation()).Rotation();
		Reaction -= DeltaSeconds;
		const FRamStack* Held = Arsenal->GetHeld();
		bPull = Reaction <= 0.f && Held && Held->Def().bGun && (Want - GetControlRotation()).GetNormalized().Euler().Size() < 7.f;
	}
	else if (bHealing) { bPull = true; }
	else if (bHasGoal) { Want = FRotator(-4.f, (Goal - Me->GetActorLocation()).Rotation().Yaw, 0.f); }
	SetControlRotation(FMath::RInterpTo(GetControlRotation(), Want, DeltaSeconds, FMath::Lerp(5.f, 11.f, Skill)));
	Me->GetRamMovement()->bAiming = bPull && !bHealing && Enemy.IsValid();
	Arsenal->SetTrigger(bPull);
}

void ARamBotController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ARamCharacter* Me = Cast<ARamCharacter>(GetPawn());
	if (!Me || !Me->GetVitals()->IsAlive() || Me->IsAboard()) { return; }
	if (Me->GetRamMovement()->GetAirState() != ERamAirState::Grounded) { Fly(Me); return; }
	if ((ThinkIn -= DeltaSeconds) <= 0.f) { ThinkIn = FMath::FRandRange(0.2f, 0.35f); Think(Me); }
	Walk(Me, DeltaSeconds);
	AimAndShoot(Me, DeltaSeconds);
}
