#include "RamArsenal.h"
#include "RamArt.h"
#include "RamBuildComponent.h"
#include "RamCharacter.h"
#include "RamMovementComponent.h"
#include "RamPickup.h"
#include "RamPiece.h"
#include "RamScenery.h"
#include "RamSparks.h"
#include "RamVitals.h"
#include "Ramshackle.h"
#include "Engine/DamageEvents.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"

URamArsenal::URamArsenal()
{
	PrimaryComponentTick.bCanEverTick = true;
}

/** Unreal lets anything take damage, bare ground included. Only these are worth hitting. */
static bool CanBreak(const AActor* Target) { return Target->IsA<ARamPiece>() || Target->IsA<ARamScenery>(); }
static bool CanHurt(const AActor* Target) { return CanBreak(Target) || Target->IsA<ARamCharacter>(); }

bool URamArsenal::GetAim(FVector& Eye, FVector& Direction) const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const AController* Controller = Pawn ? Pawn->GetController() : nullptr;
	if (!Controller) { return false; }
	FRotator Rotation;
	Controller->GetPlayerViewPoint(Eye, Rotation);
	Direction = Rotation.Vector();
	return true;
}

float URamArsenal::GetSpread() const
{
	const FRamStack* Held = GetHeld();
	const ARamCharacter* Character = Cast<ARamCharacter>(GetOwner());
	if (!Held || !Held->Def().bGun || !Character) { return 0.f; }
	const URamMovementComponent* Movement = Character->GetRamMovement();
	const float Base = Movement->bAiming ? Held->Def().AimSpread : Held->Def().HipSpread;
	const float Pace = Movement->IsFalling() ? 1.5f : Movement->IsCrouching() ? 0.8f : Movement->Velocity.SizeSquared2D() > 100.f ? 1.2f : 1.f;
	return (Base + Bloom) * Pace;
}

void URamArsenal::Select(int32 Slot)
{
	if (Slot != ToolSlot && !(Slot >= 0 && Slot < NumSlots)) { return; }
	if (Slot == Active) { return; }
	Active = Slot;
	CancelBusy();
	Bloom = 0.f;
	Cooldown = FMath::Max(Cooldown, 0.2f);
}

void URamArsenal::SetTrigger(bool bHeld)
{
	bTrigger = bHeld;
	if (bHeld) { bShotThisPress = false; }
}

void URamArsenal::Reload()
{
	const FRamStack* Held = GetHeld();
	if (!Held || !Held->Def().bGun || BusyLeft > 0.f) { return; }
	if (Held->Loaded < Held->Def().Magazine && GetReserve(Held->Def().Ammo) > 0)
	{
		BeginBusy(Held->Def().ReloadSeconds);
		RamArt::PlayAt(this, TEXT("Reload"), GetOwner()->GetActorLocation(), 1800.f);
	}
}

void URamArsenal::FinishBusy()
{
	CancelBusy();
	if (!GetHeld()) { return; }
	FRamStack& Held = Slots[Active];
	const FRamItemDef& Def = Held.Def();
	if (Def.bGun)
	{
		const int32 Moved = FMath::Min(Def.Magazine - Held.Loaded, GetReserve(Def.Ammo));
		Held.Loaded += Moved;
		AddReserve(Def.Ammo, -Moved);
		return;
	}
	if (URamVitals* Vitals = GetOwner()->FindComponentByClass<URamVitals>()) { Vitals->Restore(Def.Heals, Def.HealthCap, Def.Shields, Def.ShieldCap); }
	if (--Held.Count <= 0) { Held = FRamStack(); Active = ToolSlot; }
}

void URamArsenal::Fire()
{
	FRamStack& Held = Slots[Active];
	const FRamItemDef& Def = Held.Def();
	FVector Eye, View;
	if (!GetAim(Eye, View)) { return; }

	--Held.Loaded;
	Cooldown = 1.f / Def.ShotsPerSecond;
	RamArt::PlayAt(this, *FString::Printf(TEXT("Shot_%s"), RamArt::NameOf(Held.Item)), GetOwner()->GetActorLocation(), Held.Item == ERamItem::Longcase ? 45000.f : 24000.f);
	const float Cone = FMath::DegreesToRadians(GetSpread());
	Bloom = FMath::Min(Bloom + Def.Bloom, 3.f);

	APawn* Pawn = Cast<APawn>(GetOwner());
	ARamSparks* Sparks = ARamSparks::Of(this);
	FVector Barrel = Pawn->GetActorLocation();
	if (ARamCharacter* Fighter = Cast<ARamCharacter>(Pawn))
	{
		Fighter->ShowShot();
		Barrel = Fighter->GetMuzzle();
		if (Sparks) { Sparks->Flash(Barrel, View, Def.Pellets > 1 ? 1.7f : 1.f); }
	}
	const FVector Muzzle = Pawn->GetActorLocation() + FVector(0.f, 0.f, 55.f) + View * 45.f;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RamShot), true, Pawn);
	struct FTotal { FHitResult Hit; float Amount = 0.f; bool bHead = false; };
	TMap<AActor*, FTotal> Totals;

	for (int32 Pellet = 0; Pellet < Def.Pellets; ++Pellet)
	{
		// The camera picks the point; the bullet still has to get there from the gun.
		const FVector Direction = FMath::VRandCone(View, Cone);
		const FVector Far = Eye + Direction * 60000.f;
		FHitResult Seen, Hit;
		const FVector Aim = GetWorld()->LineTraceSingleByChannel(Seen, Eye, Far, ECC_GameTraceChannel1, Params) ? Seen.ImpactPoint : Far;
		const FVector End = Muzzle + (Aim - Muzzle).GetSafeNormal() * (FVector::Dist(Aim, Muzzle) + 20.f);
		const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Muzzle, End, ECC_GameTraceChannel1, Params);
		if (Sparks)
		{
			Sparks->Tracer(Barrel, bHit ? Hit.ImpactPoint : End);
			if (bHit) { Sparks->Chips(Hit, Def.Pellets > 1 ? 2 : 5); }
		}
		if (!bHit || !Hit.GetActor() || !CanHurt(Hit.GetActor())) { continue; }

		FTotal& Total = Totals.FindOrAdd(Hit.GetActor());
		if (Total.Amount == 0.f) { Total.Hit = Hit; }
		if (Hit.GetActor()->IsA<ARamPiece>()) { Total.Amount += Def.StructureDamage / Def.Pellets; continue; }
		const bool bHead = Hit.BoneName == TEXT("head") || Hit.BoneName == TEXT("neck_01") || Hit.BoneName == TEXT("neck_02");
		const float Falloff = FMath::GetMappedRangeValueClamped(FVector2D(Def.FalloffStart, Def.FalloffEnd), FVector2D(1.f, 0.35f), Hit.Distance);
		Total.Amount += Def.Damage * RamItems::RarityScale(Held.Rarity) * Falloff * (bHead ? Def.HeadMultiplier : 1.f);
		Total.bHead |= bHead;
	}

	for (const TPair<AActor*, FTotal>& Entry : Totals)
	{
		const bool bStructure = CanBreak(Entry.Key);
		const FPointDamageEvent Event(Entry.Value.Amount, Entry.Value.Hit, View, nullptr);
		const float Dealt = Entry.Key->TakeDamage(FMath::RoundToFloat(Entry.Value.Amount), Event, Pawn->GetController(), Pawn);
		if (Dealt <= 0.f) { continue; }
		const URamVitals* Vitals = Entry.Key->FindComponentByClass<URamVitals>();
		OnHitLanded.Broadcast({ Entry.Value.Hit.ImpactPoint, Dealt, Entry.Value.bHead, bStructure, Vitals && !Vitals->IsAlive() });
	}

	if (AController* Controller = Pawn->IsPlayerControlled() ? Pawn->GetController() : nullptr)
	{
		Controller->SetControlRotation(Controller->GetControlRotation() + FRotator(Def.Kick, FMath::FRandRange(-0.3f, 0.3f) * Def.Kick, 0.f));
	}
}

void URamArsenal::Swing()
{
	Cooldown = 0.55f;
	FVector Eye, View;
	if (!GetAim(Eye, View)) { return; }
	APawn* Pawn = Cast<APawn>(GetOwner());
	if (ARamCharacter* Fighter = Cast<ARamCharacter>(Pawn)) { Fighter->ShowSwing(); }
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RamSwing), false, Pawn);
	auto Strikes = [&](const FVector& From, const FVector& To, float Radius)
	{
		return GetWorld()->SweepSingleByChannel(Hit, From, To, FQuat::Identity, ECC_GameTraceChannel1, FCollisionShape::MakeSphere(Radius), Params)
			&& Hit.GetActor() && FVector::Dist(Hit.ImpactPoint, Pawn->GetActorLocation()) <= 260.f;
	};
	// What the crosshair is on comes first. The camera sits over one shoulder, so also try what is right in front of the fighter.
	const FVector Chest = Pawn->GetActorLocation() + FVector(0.f, 0.f, 30.f);
	if (!(Strikes(Eye, Eye + View * 900.f, 12.f) && CanHurt(Hit.GetActor())) && !Strikes(Chest, Chest + View * 190.f, 34.f)) { return; }

	if (ARamSparks* Sparks = ARamSparks::Of(this)) { Sparks->Chips(Hit, 8, 8.f); }
	const bool bPiece = Hit.GetActor()->IsA<ARamPiece>();
	const float Dealt = !CanHurt(Hit.GetActor()) ? 0.f : Hit.GetActor()->TakeDamage(bPiece ? 60.f : 20.f, FPointDamageEvent(20.f, Hit, View, nullptr), Pawn->GetController(), Pawn);

	// Scenery says what it is made of with a component tag.
	static const TPair<FName, ERamMaterial> Tags[] = { { TEXT("Wood"), ERamMaterial::Wood }, { TEXT("Stone"), ERamMaterial::Stone }, { TEXT("Metal"), ERamMaterial::Metal } };
	URamBuildComponent* Build = Pawn->FindComponentByClass<URamBuildComponent>();
	for (const TPair<FName, ERamMaterial>& Tag : Tags)
	{
		if (Build && Hit.GetComponent() && Hit.GetComponent()->ComponentHasTag(Tag.Key))
		{
			Build->AddStock(Tag.Value, FMath::RandRange(7, 11));
			RamArt::PlayAt(this, *FString::Printf(TEXT("Strike_%s"), RamArt::NameOf(Tag.Value)), Hit.ImpactPoint, 4000.f);
		}
	}
	if (Dealt > 0.f) { OnHitLanded.Broadcast({ Hit.ImpactPoint, Dealt, false, CanBreak(Hit.GetActor()), false }); }
}

void URamArsenal::Give(const FRamStack& Stack, int32 AmmoToAdd)
{
	FRamStack Left = Stack;
	if (Left.Def().bGun) { AddReserve(Left.Def().Ammo, AmmoToAdd); }
	else
	{
		for (FRamStack& Slot : Slots)
		{
			if (Slot.Item != Left.Item) { continue; }
			const int32 Moved = FMath::Min(Left.Count, Left.Def().MaxStack - Slot.Count);
			Slot.Count += Moved;
			Left.Count -= Moved;
		}
	}
	if (Left.IsEmpty()) { return; }
	for (int32 Index = 0; Index < NumSlots; ++Index)
	{
		if (Slots[Index].IsEmpty()) { Slots[Index] = Left; return; }
	}
	const int32 Swap = Active == ToolSlot ? 0 : Active;
	ARamPickup::Drop(GetWorld(), GetOwner()->GetActorLocation() + GetOwner()->GetActorForwardVector() * 90.f, Slots[Swap]);
	Slots[Swap] = Left;
	CancelBusy();
}

ARamPickup* URamArsenal::NearestPickup() const
{
	ARamPickup* Best = nullptr;
	float BestDistance = FMath::Square(260.f);
	for (TActorIterator<ARamPickup> It(GetWorld()); It; ++It)
	{
		const float Distance = FVector::DistSquared(It->GetActorLocation(), GetOwner()->GetActorLocation());
		if (Distance < BestDistance) { Best = *It; BestDistance = Distance; }
	}
	return Best;
}

bool URamArsenal::TakeNearestPickup()
{
	ARamPickup* Pickup = NearestPickup();
	if (!Pickup) { return false; }
	const FRamStack Stack = Pickup->GetStack();
	const int32 Ammo = Pickup->GetAmmo();
	RamArt::PlayAt(this, TEXT("Pickup"), Pickup->GetActorLocation(), 1200.f);
	Pickup->Destroy();
	Give(Stack, Ammo);
	return true;
}

void URamArsenal::Swap(int32 First, int32 Second)
{
	if (First == Second || First < 0 || Second < 0 || First >= NumSlots || Second >= NumSlots) { return; }
	::Swap(Slots[First], Slots[Second]);
	if (Active == First || Active == Second) { CancelBusy(); }
}

void URamArsenal::Drop(int32 Slot)
{
	if (Slot < 0 || Slot >= NumSlots || Slots[Slot].IsEmpty()) { return; }
	ARamPickup::Drop(GetWorld(), GetOwner()->GetActorLocation() + GetOwner()->GetActorForwardVector() * 130.f, Slots[Slot], 0);
	Slots[Slot] = FRamStack();
	if (Active == Slot) { CancelBusy(); Active = ToolSlot; }
}

void URamArsenal::DropAll()
{
	for (int32 Index = 0; Index < NumSlots; ++Index)
	{
		if (Slots[Index].IsEmpty()) { continue; }
		const FVector Offset = FRotator(0.f, 72.f * Index, 0.f).RotateVector(FVector(110.f, 0.f, 0.f));
		const int32 Ammo = Slots[Index].Def().bGun ? FMath::Min(GetReserve(Slots[Index].Def().Ammo), 60) : 0;
		ARamPickup::Drop(GetWorld(), GetOwner()->GetActorLocation() + Offset, Slots[Index], Ammo);
		Slots[Index] = FRamStack();
	}
	Active = ToolSlot;
	CancelBusy();
}

void URamArsenal::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	Cooldown = FMath::Max(0.f, Cooldown - DeltaTime);
	Bloom = FMath::Max(0.f, Bloom - 2.2f * DeltaTime);
	if (BusyLeft > 0.f && (BusyLeft -= DeltaTime) <= 0.f) { FinishBusy(); }
	if (!bTrigger || Cooldown > 0.f) { return; }

	const FRamStack* Held = GetHeld();
	if (!Held) { if (Active == ToolSlot) { Swing(); } return; }
	const FRamItemDef& Def = Held->Def();
	if (!Def.bGun)
	{
		const URamVitals* Vitals = GetOwner()->FindComponentByClass<URamVitals>();
		const bool bUseful = Vitals && ((Def.Heals > 0.f && Vitals->GetHealth() < Def.HealthCap) || (Def.Shields > 0.f && Vitals->GetShield() < Def.ShieldCap));
		if (BusyLeft <= 0.f && bUseful)
		{
			BeginBusy(Def.UseSeconds);
			RamArt::PlayAt(this, Def.Heals > 0.f ? TEXT("Bandage") : TEXT("Drink"), GetOwner()->GetActorLocation(), 1500.f);
		}
		return;
	}
	if (BusyLeft > 0.f || (!Def.bAutomatic && bShotThisPress)) { return; }
	if (Held->Loaded <= 0)
	{
		if (GetReserve(Def.Ammo) > 0) { Reload(); }
		else if (!bShotThisPress) { bShotThisPress = true; RamArt::PlayAt(this, TEXT("Dry"), GetOwner()->GetActorLocation(), 1200.f); }
		return;
	}
	bShotThisPress = true;
	Fire();
}
