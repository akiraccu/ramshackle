#include "RamGameMode.h"
#include "RamBotController.h"
#include "RamBuildGrid.h"
#include "RamCharacter.h"
#include "RamArt.h"
#include "RamDrum.h"
#include "RamHUD.h"
#include "RamMagpie.h"
#include "RamPickup.h"
#include "RamScenery.h"
#include "RamSparks.h"
#include "RamArsenal.h"
#include "RamBuildComponent.h"
#include "RamMovementComponent.h"
#include "RamStorm.h"
#include "RamTour.h"
#include "RamVitals.h"
#include "Ramshackle.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

ARamGameMode::ARamGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = nullptr;
	HUDClass = ARamHUD::StaticClass();
}

void ARamGameMode::LoadPlaces()
{
	FString Text;
	TSharedPtr<FJsonObject> Root;
	const FString File = FPaths::ProjectContentDir() / TEXT("Ramshackle/Data/layout.json");
	if (!FFileHelper::LoadFileToString(Text, *File) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root)
	{
		UE_LOG(LogRamshackle, Error, TEXT("Cannot read %s"), *File);
		return;
	}
	for (const TSharedPtr<FJsonValue>& Value : Root->GetArrayField(TEXT("places")))
	{
		const TSharedPtr<FJsonObject> Entry = Value->AsObject();
		FRamPlace& Place = Places.AddDefaulted_GetRef();
		Place.Name = Entry->GetStringField(TEXT("name"));
		Place.Where = FVector(Entry->GetNumberField(TEXT("x")), Entry->GetNumberField(TEXT("y")), Entry->GetNumberField(TEXT("ground"))) * 100.f;
		Place.Radius = Entry->GetNumberField(TEXT("radius")) * 100.f;
	}
}

void ARamGameMode::BeginPlay()
{
	Super::BeginPlay();
	RamArt::Preload();
	LoadPlaces();
	Scenery = GetWorld()->SpawnActor<ARamScenery>();
	Scenery->Load();
	Sparks = GetWorld()->SpawnActor<ARamSparks>();
	Enter(ERamMatch::Lobby);
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		for (TActorIterator<ACameraActor> It(GetWorld()); It; ++It)
		{
			if (It->ActorHasTag(TEXT("LobbyCamera"))) { PC->SetViewTarget(*It); DressLobby(*It); }
		}
	}
	// Lets a test run start a match without anyone at the keyboard.
	bBotsOnly = FParse::Param(FCommandLine::Get(), TEXT("RamBotsOnly"));
	if (FParse::Param(FCommandLine::Get(), TEXT("RamTour"))) { GetWorld()->SpawnActor<ARamTour>(); }
	float Speed = 1.f;
	if (FParse::Value(FCommandLine::Get(), TEXT("RamSpeed="), Speed)) { UGameplayStatics::SetGlobalTimeDilation(this, FMath::Clamp(Speed, 0.1f, 8.f)); }
	if (bBotsOnly || FParse::Param(FCommandLine::Get(), TEXT("RamAutoPlay"))) { PressPlay(); TimeLeft = 3.f; }
}

void ARamGameMode::Enter(ERamMatch Next)
{
	Match = Next;
	UE_LOG(LogRamshackle, Log, TEXT("Match: %s"), *UEnum::GetValueAsString(Next));
}

ARamCharacter* ARamGameMode::SpawnFighter(const FVector& Where, bool bPlayer)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ARamCharacter* Fighter = GetWorld()->SpawnActor<ARamCharacter>(ARamCharacter::StaticClass(), FTransform(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Where), Params);
	if (!Fighter) { return nullptr; }
	Fighters.Add(Fighter);
	if (bPlayer)
	{
		if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->Possess(Fighter); }
	}
	else
	{
		Fighter->AIControllerClass = ARamBotController::StaticClass();
		Fighter->SpawnDefaultController();
	}
	return Fighter;
}

void ARamGameMode::PressPlay()
{
	if (Match == ERamMatch::Lobby) { StartWaiting(); }
}

void ARamGameMode::BackToLobby()
{
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)));
}

void ARamGameMode::DressLobby(ACameraActor* Shot)
{
	// The lobby is the Magpie's deck, hanging over the bay. The camera looks across it from rail to rail.
	Shot->GetCameraComponent()->SetFieldOfView(66.f);
	Shot->GetCameraComponent()->SetConstraintAspectRatio(false);
	const FRotator Facing(0.f, Shot->GetActorRotation().Yaw - 90.f, 0.f);
	const FVector Hull = Shot->GetActorLocation() - Facing.RotateVector(FVector(-100.f, -225.f, 205.f));
	ARamMagpie* Stage = GetWorld()->SpawnActor<ARamMagpie>();
	Stage->Moor(Hull, Facing);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector Mark = Hull + Facing.RotateVector(FVector(-185.f, 105.f, 75.f + 94.f));
	ARamCharacter* Model = GetWorld()->SpawnActor<ARamCharacter>(ARamCharacter::StaticClass(), FTransform(FRotator(0.f, Shot->GetActorRotation().Yaw + 155.f, 0.f), Mark), Params);
	Model->GetRamMovement()->DisableMovement();
	Model->GetArsenal()->Give(FRamStack::Make(ERamItem::Rattler, ERamRarity::Rare), 0);
	Model->GetArsenal()->Select(0);
	LobbyProps = { Stage, Model };
}

void ARamGameMode::StartWaiting()
{
	for (AActor* Prop : LobbyProps) { if (Prop) { Prop->Destroy(); } }
	LobbyProps.Reset();
	Enter(ERamMatch::Waiting);
	TimeLeft = 20.f;
	const FRamPlace* Stub = Places.FindByPredicate([](const FRamPlace& Place) { return Place.Name == TEXT("The Stub"); });
	const FVector Centre = Stub ? Stub->Where : FVector(0.f, 0.f, 3000.f);
	for (int32 Index = 0; Index < 10; ++Index)
	{
		const FVector Offset = FRotator(0.f, 36.f * Index, 0.f).RotateVector(FVector(1500.f, 0.f, 300.f));
		ARamCharacter* Fighter = SpawnFighter(Centre + Offset, Index == 0 && !bBotsOnly);
		if (Fighter && Index == 0) { Fighter->RamStock(); }
	}
	for (int32 Index = 0; Index < 14; ++Index)
	{
		const FRamStack Gun = ARamDrum::RollGun(1);
		ARamPickup::Drop(GetWorld(), Centre + FRotator(0.f, 25.7f * Index, 0.f).RotateVector(FVector(800.f + 90.f * (Index % 5), 0.f, 300.f)), Gun, ARamDrum::AmmoFor(Gun));
	}
}

void ARamGameMode::ScatterLoot()
{
	int32 Drums = 0, Items = 0;
	auto DropAt = [&](const FVector& Where)
	{
		// Some spots around the shore fall in the water, where nobody would find anything.
		FHitResult Ground;
		if (!GetWorld()->LineTraceSingleByObjectType(Ground, Where + FVector(0.f, 0.f, 80.f), Where - FVector(0.f, 0.f, 3000.f), FCollisionObjectQueryParams(ECC_WorldStatic)) || Ground.ImpactPoint.Z < 40.f) { return; }
		const float Roll = FMath::FRand();
		if (Roll < 0.3f)
		{
			FHitResult Hit;
			if (GetWorld()->LineTraceSingleByObjectType(Hit, Where + FVector(0.f, 0.f, 80.f), Where - FVector(0.f, 0.f, 3000.f), FCollisionObjectQueryParams(ECC_WorldStatic)))
			{
				GetWorld()->SpawnActor<ARamDrum>(ARamDrum::StaticClass(), FTransform(Hit.ImpactPoint));
				++Drums;
			}
			return;
		}
		const FRamStack Item = Roll < 0.75f ? ARamDrum::RollGun(0) : ARamDrum::RollHealing();
		ARamPickup::Drop(GetWorld(), Where, Item, Item.Def().bGun ? ARamDrum::AmmoFor(Item) : 0);
		++Items;
	};

	// Marked spots indoors first, then a sprinkling around each place.
	for (const FVector& Spot : Scenery->GetLootSpots()) { DropAt(Spot); }
	for (const FRamPlace& Place : Places)
	{
		for (int32 Index = 0; Index < 9; ++Index)
		{
			DropAt(Place.Where + FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f).RotateVector(FVector(Place.Radius * FMath::FRandRange(0.15f, 0.9f), 0.f, 250.f)));
		}
	}
	UE_LOG(LogRamshackle, Log, TEXT("Loot: %d drums, %d items"), Drums, Items);
}

void ARamGameMode::StartFlight()
{
	// Nothing from the waiting area comes along.
	for (ARamCharacter* Fighter : Fighters)
	{
		if (!Fighter) { continue; }
		AController* Old = Fighter->GetController();
		Fighter->Destroy();
		if (Old && !Old->IsPlayerController()) { Old->Destroy(); }
	}
	Fighters.Reset();
	for (TActorIterator<ARamPickup> It(GetWorld()); It; ++It) { It->Destroy(); }
	GetWorld()->GetSubsystem<URamBuildGrid>()->Clear();

	Enter(ERamMatch::Flight);
	Feed.Reset();
	Kills = Placement = 0;
	Alive = NumFighters;
	StormIn = 48.f;
	ScatterLoot();
	Storm = GetWorld()->SpawnActor<ARamStorm>();
	Craft = GetWorld()->SpawnActor<ARamMagpie>();
	Craft->ChartCourse();
	Boarded = 0;
	BoardSome(1);
}

void ARamGameMode::BoardSome(int32 Most)
{
	for (; Boarded < NumFighters && Most > 0; ++Boarded, --Most)
	{
		const int32 Index = Boarded;
		ARamCharacter* Fighter = SpawnFighter(Craft->GetActorLocation() + FVector(0.f, 0.f, 200.f), Index == 0 && !bBotsOnly);
		if (!Fighter) { continue; }
		Fighter->Board(Craft);
		if (ARamBotController* Bot = Cast<ARamBotController>(Fighter->GetController()); Bot && Places.Num() > 0)
		{
			// Bots carry some timber from the start rather than stopping to gather it.
			Fighter->GetBuild()->AddStock(ERamMaterial::Wood, FMath::RandRange(4, 16) * 10);
			const FRamPlace& Place = Places[FMath::RandRange(0, Places.Num() - 1)];
			Bot->DropGoal = Place.Where + FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f).RotateVector(FVector(Place.Radius * FMath::FRandRange(0.1f, 0.9f), 0.f, 0.f));
			// Leave a little early, since a dive carries forward.
			Bot->JumpAt = FMath::Clamp(Craft->ProgressNear(Bot->DropGoal) - FMath::FRandRange(0.04f, 0.12f), 0.1f, 0.92f);
		}
	}
}

void ARamGameMode::LeaveCraft(ARamCharacter* Who)
{
	if (Craft && Who && Who->IsAboard() && Craft->CanJump()) { Who->Unboard(Craft->GetHeading()); }
}

void ARamGameMode::NotifyDeath(ARamCharacter* Who, AController* Killer)
{
	if (!CanHurt()) { return; }
	--Alive;
	const bool bPlayerDied = Who->IsPlayerControlled();
	const bool bPlayerKilled = Killer && Killer->IsPlayerController() && !bPlayerDied;
	Kills += bPlayerKilled ? 1 : 0;
	const ARamCharacter* Slayer = Killer ? Cast<ARamCharacter>(Killer->GetPawn()) : nullptr;
	Feed.Add({ Slayer ? FString::Printf(TEXT("%s took out %s"), *Slayer->FighterName, *Who->FighterName) : FString::Printf(TEXT("%s was lost to the island"), *Who->FighterName), GetWorld()->GetTimeSeconds(), bPlayerKilled || bPlayerDied });
	if (Feed.Num() > 6) { Feed.RemoveAt(0); }

	if (bPlayerDied) { Placement = Alive + 1; Enter(ERamMatch::Over); }
	else if (Alive <= 1) { Placement = 1; Enter(ERamMatch::Over); RamArt::Play(this, TEXT("Victory")); }
	UE_LOG(LogRamshackle, Log, TEXT("%s; %d left, %.0f s in"), *Feed.Last().Text, Alive, GetWorld()->GetTimeSeconds());
	if (bBotsOnly && Match == ERamMatch::Over) { FPlatformMisc::RequestExit(false); }
}

void ARamGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	TimeLeft = FMath::Max(0.f, TimeLeft - DeltaSeconds);
	if (Match == ERamMatch::Waiting && TimeLeft <= 0.f) { StartFlight(); return; }

	if (Match == ERamMatch::Flight && Craft)
	{
		BoardSome(2);
		int32 Aboard = 0;
		for (ARamCharacter* Fighter : Fighters)
		{
			if (!Fighter || !Fighter->IsAboard()) { continue; }
			const ARamBotController* Bot = Cast<ARamBotController>(Fighter->GetController());
			if (Craft->IsFinished() || (Bot && Craft->GetProgress() >= Bot->JumpAt)) { LeaveCraft(Fighter); } else { ++Aboard; }
		}
		if (Aboard == 0 && Craft->IsFinished())
		{
			Craft->SetLifeSpan(12.f);
			Craft = nullptr;
			Enter(ERamMatch::Fight);
		}
	}
	if (Storm && !Storm->IsActive() && CanHurt() && (StormIn -= DeltaSeconds) <= 0.f) { Storm->Begin(); }
}
