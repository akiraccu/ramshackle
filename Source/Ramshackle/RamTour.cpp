#include "RamTour.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "RamVitals.h"
#include "RamArsenal.h"
#include "RamBuildComponent.h"
#include "RamCharacter.h"
#include "RamGameMode.h"
#include "RamHUD.h"
#include "RamMagpie.h"
#include "RamMovementComponent.h"
#include "Ramshackle.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "UObject/UObjectIterator.h"
#include "GameFramework/PlayerController.h"
#include "AudioMixerBlueprintLibrary.h"
#include "Misc/App.h"
#include "TimerManager.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

ARamTour::ARamTour()
{
	PrimaryActorTick.bCanEverTick = true;
}

void ARamTour::BeginPlay()
{
	Super::BeginPlay();
	if (!FParse::Param(FCommandLine::Get(), TEXT("RamTourSound"))) { return; }
	FApp::SetUnfocusedVolumeMultiplier(0.02f);
	FApp::SetVolumeMultiplier(0.02f);
	UAudioMixerBlueprintLibrary::StartRecordingOutput(this, 180.f);
	RecordingSince = FPlatformTime::Seconds();
	bRecording = true;
}

void ARamTour::Finish()
{
	SetActorTickEnabled(false);
	float Wait = 0.1f;
	if (bRecording)
	{
		UAudioMixerBlueprintLibrary::StopRecordingOutputToAnyPath(this, EAudioRecordingExportType::WavFile, TEXT("tour"), FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Tools/logs")));
		Wait = 4.f;
	}
	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda([]
	{
		UE_LOG(LogRamshackle, Log, TEXT("Tour finished"));
		FPlatformMisc::RequestExit(false);
	}), Wait, false);
}

void ARamTour::Shoot(const TCHAR* Name)
{
	const double Mean = Frames > 0 ? FrameSum / Frames : 0.0;
	UE_LOG(LogRamshackle, Log, TEXT("Tour %s: %.0f fps average, slowest frame %.1f ms, over %d frames"), Name, Mean > 0.0 ? 1.0 / Mean : 0.0, FrameWorst * 1000.0, Frames);
	if (bRecording) { UE_LOG(LogRamshackle, Log, TEXT("Tour sound at %.2f: %s"), FPlatformTime::Seconds() - RecordingSince, Name); }
	FrameSum = FrameWorst = 0.0;
	Frames = 0;
	Skip = 12;
	FScreenshotRequest::RequestScreenshot(FPaths::ProjectDir() / FString::Printf(TEXT("Tools/shots/tour_%s.png"), Name), true, false);
}

void ARamTour::Next()
{
	++Step;
	Clock = 0.f;
	Done = 0;
}

/** True the first time the clock passes a moment. Marks count up from zero within each step. */
bool ARamTour::Once(int32 Mark, float At)
{
	if (Done != Mark || Clock < At) { return false; }
	++Done;
	return true;
}

void ARamTour::Look(ARamCharacter* Me, const FVector& Where, float Pitch) const
{
	if (AController* Controller = Me->GetController()) { Controller->SetControlRotation(FRotator(Pitch, (Where - Me->GetActorLocation()).Rotation().Yaw, 0.f)); }
}

/** Looks at the fighter from a point given in their own frame, to check how the body is posed. */
void ARamTour::Watch(ARamCharacter* Me, const FVector& From, float Up)
{
	if (!Side) { Side = GetWorld()->SpawnActor<ACameraActor>(); Side->GetCameraComponent()->SetFieldOfView(55.f); Side->GetCameraComponent()->SetConstraintAspectRatio(false); }
	const FVector Middle = Me->GetActorLocation() + FVector(0.f, 0.f, Up);
	const FVector Eye = Middle + FRotator(0.f, Me->GetActorRotation().Yaw, 0.f).RotateVector(From);
	Side->SetActorLocationAndRotation(Eye, (Middle - Eye).Rotation());
	if (APlayerController* PC = Cast<APlayerController>(Me->GetController()); PC && PC->GetViewTarget() != Side) { PC->SetViewTarget(Side); }
}

void ARamTour::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Clock += DeltaSeconds;
	if (Skip > 0) { --Skip; }
	else
	{
		const double Frame = FApp::GetDeltaTime();
		FrameSum += Frame;
		FrameWorst = FMath::Max(FrameWorst, Frame);
		if (Frame > 0.05) { UE_LOG(LogRamshackle, Log, TEXT("Tour stall: %.0f ms at step %d, %.1f s in"), Frame * 1000.0, Step, Clock); }
		++Frames;
	}

	ARamGameMode* Mode = GetWorld()->GetAuthGameMode<ARamGameMode>();
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	ARamCharacter* Me = PC ? Cast<ARamCharacter>(PC->GetPawn()) : nullptr;
	if (!Mode || !PC) { return; }

	switch (Step)
	{
	case 0: // Lobby. The first seconds go to loading, so do not time them.
		if (Once(0, 6.f)) { FrameSum = FrameWorst = 0.0; Frames = 0; }
		if (Once(1, 8.f)) { Shoot(TEXT("01_lobby")); }
		if (Once(2, 8.6f)) { Mode->PressPlay(); Next(); }
		break;

	case 1: // Waiting area: arm up, then build a wall, a ramp and a doorway.
		if (!Me) { break; }
		if (Once(0, 1.f)) { Me->RamArm(); Me->GetArsenal()->Select(0); Look(Me, FVector::ZeroVector, -4.f); }
		if (Once(1, 3.f)) { Shoot(TEXT("02_waiting")); }
		if (Once(2, 3.5f)) { Me->GetBuild()->SelectPiece(ERamPiece::Wall); }
		if (Once(3, 4.f)) { Shoot(TEXT("03_ghost")); }
		if (Once(4, 4.5f)) { Me->GetBuild()->SetTrigger(true); }
		if (Once(5, 4.8f)) { Me->GetBuild()->SetTrigger(false); Me->GetBuild()->ToggleEdit(); }
		if (Once(6, 5.2f)) { Me->GetBuild()->SetTrigger(true); }
		if (Once(7, 5.6f)) { Shoot(TEXT("04_edit")); }
		if (Once(8, 6.f)) { Me->GetBuild()->SetTrigger(false); Me->GetBuild()->ToggleEdit(); Look(Me, Me->GetActorLocation() + Me->GetActorRightVector() * 1000.f, -8.f); }
		if (Once(9, 6.6f)) { Me->GetBuild()->SelectPiece(ERamPiece::Ramp); Me->GetBuild()->SetTrigger(true); }
		if (Clock > 6.8f && Clock < 9.5f) { Me->AddMovementInput(Me->GetActorForwardVector()); }
		if (Once(10, 9.4f)) { Shoot(TEXT("05_ramps")); Me->GetBuild()->SetTrigger(false); }
		if (Mode->GetMatch() == ERamMatch::Flight) { Next(); }
		break;

	case 2: // Aboard the Magpie. Jump for whichever place is nearest the course.
		if (!Me || !Mode->GetCraft()) { break; }
		if (Once(0, 0.f))
		{
			const ARamMagpie* Craft = Mode->GetCraft();
			float Best = UE_BIG_NUMBER;
			for (const FRamPlace& Place : Mode->GetPlaces())
			{
				const float Along = Craft->ProgressNear(Place.Where);
				const float Aside = FVector::Dist2D(Craft->GetStart() + Craft->GetHeading() * Along * Craft->GetLength(), Place.Where);
				if (Along > 0.25f && Along < 0.8f && Aside < Best) { Best = Aside; Goal = Place.Where; JumpAt = Along - 0.07f; }
			}
			PC->SetControlRotation(Craft->GetHeading().Rotation() + FRotator(-22.f, 30.f, 0.f));
		}
		if (Once(1, 5.f)) { Shoot(TEXT("06_flight")); }
		if (Mode->GetCraft()->GetProgress() > JumpAt) { Mode->LeaveCraft(Me); if (!Me->IsAboard()) { Next(); } }
		break;

	case 3: // Dive and glide in.
	{
		if (!Me) { break; }
		const FVector To = Goal - Me->GetActorLocation();
		const ERamAirState Air = Me->GetRamMovement()->GetAirState();
		Look(Me, Goal, Air == ERamAirState::Skydiving ? -58.f : -20.f);
		if (To.Size2D() > 600.f) { Me->AddMovementInput(To.GetSafeNormal2D()); }
		if (Once(0, 2.5f)) { Shoot(TEXT("07_dive")); }
		if (Done == 1 && Air == ERamAirState::Gliding) { ++Done; Clock = 0.f; }
		if (Once(2, 1.5f)) { Shoot(TEXT("08_glide")); }
		if (Done >= 3 && Clock < 3.f) { if (Clock > 1.7f) { Watch(Me, FVector(420.f, -260.f, 40.f), 60.f); } }
		if (Once(3, 2.4f)) { Shoot(TEXT("08b_glide_front")); }
		if (Once(4, 3.f)) { PC->SetViewTarget(Me); }
		if (Air == ERamAirState::Grounded) { UE_LOG(LogRamshackle, Log, TEXT("Tour landed %.0f m from its goal"), To.Size2D() / 100.f); PC->SetViewTarget(Me); Next(); }
		break;
	}

	default: // On the ground.
		if (!Me) { break; }
		if (Once(0, 1.f)) { Me->RamArm(); Me->GetArsenal()->Select(0); }
		if (Once(1, 2.f)) { Shoot(TEXT("09_landed")); }
		// "-RamTourDrop" stops here, for looking into the drop alone.
		if (Clock > 2.f + 1.f && FParse::Param(FCommandLine::Get(), TEXT("RamTourDrop"))) { Finish(); return; }
		if (Once(2, 2.5f)) { Me->GetArsenal()->SetTrigger(true); }
		if (Once(3, 3.2f)) { Shoot(TEXT("10_firing")); }
		if (Once(4, 3.6f)) { Me->GetArsenal()->SetTrigger(false); if (ARamHUD* Hud = Cast<ARamHUD>(PC->GetHUD())) { Hud->bBigMap = true; } }
		if (Once(5, 4.4f)) { Shoot(TEXT("11_map")); }
		if (Once(6, 4.8f)) { if (ARamHUD* Hud = Cast<ARamHUD>(PC->GetHUD())) { Hud->bBigMap = false; Hud->bPack = true; } }
		if (Once(7, 5.4f)) { Shoot(TEXT("12_pack")); }
		if (Once(8, 5.8f)) { if (ARamHUD* Hud = Cast<ARamHUD>(PC->GetHUD())) { Hud->bPack = false; } }
		if (Clock > 6.f && Clock < 8.f) { Watch(Me, FVector(230.f, -170.f, 20.f), 0.f); }
		if (Once(9, 6.8f)) { Shoot(TEXT("13_rifle")); }
		if (Clock > 7.2f && Clock < 8.8f) { Me->AddMovementInput(Me->GetActorForwardVector()); Me->GetArsenal()->SetTrigger(Clock > 8.f && Clock < 8.6f); }
		if (Clock >= 8.f && Clock < 9.f) { Watch(Me, FVector(120.f, -420.f, 60.f), 0.f); }
		// Bots shoot at the tour's player like at anyone else, so patch it up until the pictures that need damage.
		if (Clock < 16.5f) { Me->GetVitals()->Restore(100.f, 100.f, 0.f, 100.f); }
		if (Once(10, 8.5f)) { Shoot(TEXT("14_run")); }
		if (Once(11, 9.f)) { Me->Crouch(); }
		if (Clock >= 9.f && Clock < 14.f) { Watch(Me, FVector(230.f, 190.f, 30.f), 0.f); }
		if (Once(12, 10.f)) { Shoot(TEXT("15_crouch")); }
		if (Once(13, 10.4f)) { Me->UnCrouch(); Me->GetArsenal()->Select(URamArsenal::ToolSlot); }
		if (Once(14, 11.f)) { Shoot(TEXT("16_hook")); }
		if (Once(15, 11.4f)) { Me->GetArsenal()->SetTrigger(true); }
		if (Once(16, 11.56f)) { Shoot(TEXT("17_swing")); }
		if (Once(17, 12.f)) { Me->GetArsenal()->SetTrigger(false); Me->GetArsenal()->Select(4); }
		if (Once(18, 12.4f)) { Me->GetArsenal()->SetTrigger(true); }
		if (Once(19, 13.2f)) { Shoot(TEXT("18_drink")); }
		if (Once(20, 14.f))
		{
			// Step up to the nearest tree and chop.
			Me->GetArsenal()->SetTrigger(false);
			Me->GetArsenal()->Select(URamArsenal::ToolSlot);
			PC->SetViewTarget(Me);
			FVector Tree = Me->GetActorLocation() + FVector(200.f, 0.f, 0.f);
			float Best = UE_BIG_NUMBER;
			for (TObjectIterator<UInstancedStaticMeshComponent> It; It; ++It)
			{
				if (It->GetWorld() != GetWorld() || !It->ComponentHasTag(TEXT("Wood"))) { continue; }
				for (int32 Index = 0; Index < It->GetInstanceCount(); ++Index)
				{
					FTransform Where;
					It->GetInstanceTransform(Index, Where, true);
					const float Away = FVector::Dist2D(Where.GetLocation(), Me->GetActorLocation());
					if (Away < Best) { Best = Away; Tree = Where.GetLocation(); }
				}
			}
			const FVector Back = (Me->GetActorLocation() - Tree).GetSafeNormal2D();
			Me->SetActorLocation(Tree + Back * 170.f + FVector(0.f, 0.f, 130.f), false, nullptr, ETeleportType::TeleportPhysics);
			Look(Me, Tree, 0.f);
		}
		if (Once(21, 14.6f)) { Me->GetArsenal()->SetTrigger(true); }
		if (Once(22, 15.95f)) { Shoot(TEXT("19_harvest")); }
		if (Once(23, 16.4f)) { Me->GetArsenal()->SetTrigger(false); UE_LOG(LogRamshackle, Log, TEXT("Tour harvested %d wood"), Me->GetBuild()->GetStock(ERamMaterial::Wood)); }
		if (Once(24, 16.6f))
		{
			for (TActorIterator<ARamCharacter> It(GetWorld()); It; ++It) { if (*It != Me && It->GetController()) { Me->TakeDamage(35.f, FDamageEvent(), It->GetController(), *It); break; } }
		}
		if (Once(25, 16.75f)) { Shoot(TEXT("20_hurt")); }
		if (Once(26, 17.4f))
		{
			// Head for the nearest sea in any of eight directions and wade.
			bool bFound = false;
			for (float Away = 2000.f; Away < 120000.f && !bFound; Away += 1500.f)
			{
				for (int32 Side8 = 0; Side8 < 8 && !bFound; ++Side8)
				{
					const FVector Out = FRotator(0.f, Side8 * 45.f, 0.f).Vector();
					const FVector At = Me->GetActorLocation() + Out * Away;
					FHitResult Hit;
					if (!GetWorld()->LineTraceSingleByObjectType(Hit, FVector(At.X, At.Y, 30000.f), FVector(At.X, At.Y, -30000.f), FCollisionObjectQueryParams(ECC_WorldStatic)) || Hit.ImpactPoint.Z > 0.f) { continue; }
					// Let go just above the water and see where the fighter comes to stand.
					Me->SetActorLocation(FVector(At.X, At.Y, 150.f), false, nullptr, ETeleportType::TeleportPhysics);
					Look(Me, Me->GetActorLocation() - Out * 1000.f, -8.f);
					bFound = true;
				}
			}
		}
		if (Clock > 17.6f && Clock < 19.2f) { Me->AddMovementInput(Me->GetActorForwardVector()); }
		if (Once(27, 19.f)) { Shoot(TEXT("21_wading")); UE_LOG(LogRamshackle, Log, TEXT("Tour waded at %.0f cm/s, standing at %.0f cm"), Me->GetVelocity().Size2D(), Me->GetActorLocation().Z - 94.f); }
		if (Once(28, 19.6f)) { Me->TakeDamage(500.f, FDamageEvent(), nullptr, nullptr); }
		if (Once(29, 20.8f)) { Shoot(TEXT("22_ending")); }
		if (Once(30, 21.6f)) { Finish(); }
		break;
	}
}
