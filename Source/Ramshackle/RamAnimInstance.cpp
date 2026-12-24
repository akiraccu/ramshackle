#include "RamAnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "Animation/Skeleton.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Ramshackle.h"
#include "RamArsenal.h"
#include "RamBuildComponent.h"
#include "RamCharacter.h"
#include "RamItems.h"
#include "RamMovementComponent.h"
#include "TwoBoneIK.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
	/** Eight-way walking and jogging, clockwise from straight ahead. */
	struct FGait
	{
		UAnimSequence* Idle = nullptr;
		UAnimSequence* Leap = nullptr;
		UAnimSequence* Fall = nullptr;
		UAnimSequence* Walk[8] = {};
		UAnimSequence* Jog[8] = {};
	};

	struct FClips
	{
		FGait Bare, Armed;
		UAnimSequence* Reload = nullptr;
		UAnimSequence* Recoil = nullptr;
		UAnimSequence* Chop = nullptr;
		float WalkStride = 0.f;
		float JogStride = 0.f;
		TArray<TStrongObjectPtr<UAnimSequence>> Keep;

		UAnimSequence* Load(const FString& Path)
		{
			const FString Name = FPaths::GetBaseFilename(Path);
			UAnimSequence* Clip = LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("/Game/Characters/Mannequins/Anims/%s.%s"), *Path, *Name));
			if (!Clip) { UE_LOG(LogRamshackle, Warning, TEXT("No clip %s"), *Path); }
			else { Keep.Emplace(Clip); }
			return Clip;
		}

		/** Ground covered by one cycle: read from the clip's own root travel where it has any. */
		static float Stride(const UAnimSequence* Clip, float UsualSpeed)
		{
			if (!Clip) { return UsualSpeed; }
			const double Length = Clip->GetPlayLength();
			const float Travel = Clip->ExtractRootMotionFromRange(0.0, Length, FAnimExtractContext()).GetTranslation().Size2D();
			return Travel > 50.f ? Travel : UsualSpeed * Length;
		}

		FClips()
		{
			static const TCHAR* Ways[] = { TEXT("Fwd"), TEXT("Fwd_Right"), TEXT("Right"), TEXT("Bwd_Right"), TEXT("Bwd"), TEXT("Bwd_Left"), TEXT("Left"), TEXT("Fwd_Left") };
			for (int32 Way = 0; Way < 8; ++Way)
			{
				Bare.Walk[Way] = Load(FString::Printf(TEXT("Unarmed/Walk/MF_Unarmed_Walk_%s"), Ways[Way]));
				Bare.Jog[Way] = Load(FString::Printf(TEXT("Unarmed/Jog/MF_Unarmed_Jog_%s"), Ways[Way]));
				Armed.Walk[Way] = Load(FString::Printf(TEXT("Rifle/Walk/MF_Rifle_Walk_%s"), Ways[Way]));
				Armed.Jog[Way] = Load(FString::Printf(TEXT("Rifle/Jog/MF_Rifle_Jog_%s"), Ways[Way]));
			}
			Bare.Idle = Load(TEXT("Unarmed/MM_Idle"));
			Bare.Leap = Load(TEXT("Unarmed/Jump/MM_Jump"));
			Bare.Fall = Load(TEXT("Unarmed/Jump/MM_Fall_Loop"));
			Armed.Idle = Load(TEXT("Rifle/MF_Rifle_Idle_ADS"));
			Armed.Leap = Load(TEXT("Rifle/Jump/MM_Rifle_Jump_Start"));
			Armed.Fall = Load(TEXT("Rifle/Jump/MM_Rifle_Jump_Fall_Loop"));
			Reload = Load(TEXT("Rifle/MM_Rifle_Reload"));
			Recoil = Load(TEXT("Rifle/MM_Rifle_Fire"));
			Chop = Load(TEXT("Unarmed/Attack/MM_Attack_01"));
			WalkStride = Stride(Bare.Walk[0], 230.f);
			JogStride = Stride(Bare.Jog[0], 500.f);
			UE_LOG(LogRamshackle, Log, TEXT("Animation: %d clips; a walk cycle covers %.0f cm and a jog cycle %.0f cm; reload additive %d, recoil additive %d"),
				Keep.Num(), WalkStride, JogStride, Reload && Reload->IsValidAdditive(), Recoil && Recoil->IsValidAdditive());
		}
	};

	const FClips& Clips()
	{
		static const FClips Loaded;
		return Loaded;
	}

	/** A bone's place in the body, found by walking up to the root. */
	FTransform InBody(const FCompactPose& Pose, FCompactPoseBoneIndex Bone)
	{
		FTransform Found = Pose[Bone];
		for (FCompactPoseBoneIndex Up = Pose.GetParentBoneIndex(Bone); Up.IsValid(); Up = Pose.GetParentBoneIndex(Up)) { Found *= Pose[Up]; }
		return Found;
	}
}

/** Copies what it needs on the game thread, then poses the body on a worker thread. */
struct FRamAnimProxy : public FAnimInstanceProxy
{
	FRamAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual void PreUpdate(UAnimInstance* Instance, float DeltaSeconds) override
	{
		FAnimInstanceProxy::PreUpdate(Instance, DeltaSeconds);
		const URamAnimInstance* Mine = CastChecked<URamAnimInstance>(Instance);
		const ARamCharacter* Fighter = Cast<ARamCharacter>(Mine->TryGetPawnOwner());
		if (!Fighter) { return; }
		const FVector Local = Fighter->GetActorRotation().UnrotateVector(Fighter->GetVelocity());
		Speed = Local.Size2D();
		if (Speed > 20.f) { Heading = FMath::Atan2(Local.Y, Local.X); }
		Rise = Local.Z;
		bAirborne = Fighter->GetRamMovement()->IsFalling() || Fighter->GetRamMovement()->IsFlying();
		Air = Fighter->IsAboard() ? ERamAirState::Grounded : Fighter->GetRamMovement()->GetAirState();
		bLow = Fighter->bIsCrouched;
		bAiming = Fighter->GetRamMovement()->bAiming;
		const FRamStack* Held = Fighter->GetArsenal()->GetHeld();
		const bool bHands = Air == ERamAirState::Grounded && !Fighter->GetBuild()->IsBuilding();
		bGun = bHands && Held && Held->Def().bGun;
		bHealing = bHands && Held && !Held->Def().bGun;
		if (bGun) { Fore = (Held->Item == ERamItem::Stitcher ? 20.f : Held->Item == ERamItem::Boiler ? 44.f : 38.f) * ARamCharacter::HeldGunScale; Hold = URamAnimInstance::Grip(true); }
		Busy = bHands ? Fighter->GetArsenal()->GetBusyFraction() : -1.f;
		LookPitch = FRotator::NormalizeAxis(Fighter->GetBaseAimRotation().Pitch);
		if (Mine->GetShots() != SeenShots) { SeenShots = Mine->GetShots(); SinceShot = 0.f; }
		if (Mine->GetSwings() != SeenSwings) { SeenSwings = Mine->GetSwings(); SinceSwing = 0.f; }
	}

	virtual void Update(float DeltaSeconds) override
	{
		const FClips& Set = Clips();
		const auto Ease = [DeltaSeconds](float& Value, float Target, float Rate) { Value = FMath::FInterpTo(Value, Target, DeltaSeconds, Rate); };
		Clock += DeltaSeconds;
		SinceShot += DeltaSeconds;
		SinceSwing += DeltaSeconds;
		AirClock = bAirborne ? AirClock + DeltaSeconds : 0.f;
		Ease(MoveBlend, Speed > 20.f ? 1.f : 0.f, 12.f);
		Ease(JogBlend, FMath::GetMappedRangeValueClamped(FVector2f(230.f, 420.f), FVector2f(0.f, 1.f), Speed), 10.f);
		Ease(AirBlend, bAirborne ? 1.f : 0.f, 14.f);
		Ease(GunBlend, bGun ? 1.f : 0.f, 14.f);
		Ease(ReadyBlend, bGun && (bAiming || SinceShot < 1.f) ? 1.f : 0.f, 16.f);
		Ease(LowBlend, bLow ? 1.f : 0.f, 12.f);
		Ease(DiveBlend, Air == ERamAirState::Skydiving ? 1.f : 0.f, 5.f);
		Ease(HangBlend, Air == ERamAirState::Gliding ? 1.f : 0.f, 7.f);
		Ease(HealBlend, bHealing && Busy >= 0.f ? 1.f : 0.f, 10.f);
		Ease(ReloadBlend, bGun && Busy >= 0.f && Busy < 0.92f ? 1.f : 0.f, 14.f);
		Ease(AimPitch, Air == ERamAirState::Grounded ? FMath::Clamp(LookPitch, -70.f, 70.f) : 0.f, 20.f);
		if (Busy >= 0.f) { BusyShown = Busy; }
		// Turn towards the new heading the short way round, so a strafe never spins through backwards.
		HeadingShown = FMath::UnwindRadians(HeadingShown + FMath::FindDeltaAngleRadians(HeadingShown, Heading) * FMath::Min(1.f, DeltaSeconds * 12.f));
		Phase = FMath::Frac(Phase + Speed * DeltaSeconds / FMath::Max(1.f, FMath::Lerp(Set.WalkStride, Set.JogStride, JogBlend)));
	}

	virtual bool Evaluate(FPoseContext& Output) override
	{
		const FClips& Set = Clips();
		if (!Set.Bare.Idle || !Set.Armed.Idle) { return false; }

		Whole(Output, Set.Bare, 1.f - GunBlend, Set.Armed, GunBlend);
		// The jog carries the gun low, so bring it up to the shoulder whenever it is in use.
		if (ReadyBlend > 0.01f)
		{
			FPoseContext Still(Output);
			Take(Still, Set.Armed.Idle, Clock, true);
			Layer(Output, Set.Armed.Idle, FMath::Frac(Clock / Set.Armed.Idle->GetPlayLength()), ReadyBlend);
			// Running tips and twists the hips. Undo that at the foot of the spine so the barrel stays on target.
			const FCompactPoseBoneIndex Base = Find(Output.Pose, TEXT("spine_01"));
			if (Base.IsValid())
			{
				const FQuat Hips = InBody(Output.Pose, Output.Pose.GetParentBoneIndex(Base)).GetRotation();
				const FQuat Level = (Hips.Inverse() * InBody(Still.Pose, Base).GetRotation()).GetNormalized();
				Output.Pose[Base].SetRotation(FQuat::Slerp(Output.Pose[Base].GetRotation(), Level, ReadyBlend).GetNormalized());
			}
		}
		if (ReloadBlend > 0.01f) { Layer(Output, Set.Reload, BusyShown, ReloadBlend); }
		if (SinceShot < 0.25f && Set.Recoil) { Layer(Output, Set.Recoil, SinceShot / Set.Recoil->GetPlayLength(), 1.f - SinceShot / 0.25f); }
		if (SinceSwing < SwingSeconds)
		{
			const float Along = SinceSwing / SwingSeconds;
			Layer(Output, Set.Chop, 0.05f + Along * 0.6f, FMath::Min(1.f, FMath::Min(Along / 0.12f, (1.f - Along) / 0.3f)));
		}

		// The clips walk the root bone along; the movement component already moves the fighter.
		Output.Pose[FCompactPoseBoneIndex(0)] = Output.Pose.GetRefPose(FCompactPoseBoneIndex(0));
		Bend(Output.Pose);
		Output.Pose.NormalizeRotations();
		return true;
	}

private:
	static constexpr float SwingSeconds = 0.5f;

	static void Take(FPoseContext& Into, const UAnimSequence* Clip, double Time, bool bLoop)
	{
		Into.ResetToRefPose();
		if (!Clip) { return; }
		const double Length = Clip->GetPlayLength();
		FAnimationPoseData Data(Into);
		Clip->GetAnimationPose(Data, FAnimExtractContext(bLoop ? FMath::Fmod(Time, Length) : FMath::Clamp(Time, 0.0, Length), false, {}, bLoop));
	}

	static void Mix(FPoseContext& Into, const FPoseContext& Other, float Weight)
	{
		for (const FCompactPoseBoneIndex Bone : Into.Pose.ForEachBoneIndex()) { Into.Pose[Bone].BlendWith(Other.Pose[Bone], Weight); }
	}

	/** Standing, moving and falling for one way of holding things. */
	void Stance(FPoseContext& Output, const FGait& Gait) const
	{
		Take(Output, Gait.Idle, Clock, true);
		if (MoveBlend > 0.01f && AirBlend < 0.99f)
		{
			const float Turn = (HeadingShown < 0.f ? HeadingShown + UE_TWO_PI : HeadingShown) / UE_HALF_PI * 2.f;
			const int32 Way = FMath::FloorToInt32(Turn) % 8;
			const float Between = Turn - FMath::FloorToFloat(Turn);
			FPoseContext Legs(Output), Part(Output);
			bool bAny = false;
			const auto Add = [&](UAnimSequence* const (&Set)[8], float Weight)
			{
				// Feeding each clip in by its share of the running total leaves every clip with its own weight.
				for (int32 Side = 0; Side < 2; ++Side)
				{
					const float Share = Weight * (Side ? Between : 1.f - Between);
					const UAnimSequence* Clip = Set[(Way + Side) % 8];
					if (Share < 0.02f || !Clip) { continue; }
					Total += Share;
					Take(bAny ? Part : Legs, Clip, Phase * Clip->GetPlayLength(), true);
					if (bAny) { Mix(Legs, Part, Share / Total); }
					bAny = true;
				}
			};
			Total = 0.f;
			Add(Gait.Walk, 1.f - JogBlend);
			Add(Gait.Jog, JogBlend);
			if (bAny) { Mix(Output, Legs, MoveBlend); }
		}
		if (AirBlend > 0.01f)
		{
			FPoseContext Up(Output);
			const bool bLeaping = Rise > 0.f && Gait.Leap && AirClock < Gait.Leap->GetPlayLength();
			Take(Up, bLeaping ? Gait.Leap : Gait.Fall, bLeaping ? AirClock : Clock, !bLeaping);
			Mix(Output, Up, AirBlend);
		}
	}

	void Whole(FPoseContext& Output, const FGait& First, float FirstWeight, const FGait& Second, float SecondWeight) const
	{
		if (SecondWeight < 0.01f) { Stance(Output, First); return; }
		Stance(Output, Second);
		if (FirstWeight < 0.01f) { return; }
		FPoseContext Other(Output);
		Stance(Other, First);
		Mix(Output, Other, FirstWeight);
	}

	/** Plays a clip on the arms and chest only. Additive clips are added; the rest replace. */
	static void Layer(FPoseContext& Output, const UAnimSequence* Clip, float Along, float Weight)
	{
		if (!Clip) { return; }
		FPoseContext Over(Output);
		if (Clip->IsValidAdditive()) { Over.ResetToAdditiveIdentity(); }
		else { Over.ResetToRefPose(); }
		FAnimationPoseData Data(Over);
		Clip->GetAnimationPose(Data, FAnimExtractContext(double(FMath::Clamp(Along, 0.f, 1.f) * Clip->GetPlayLength())));
		const FCompactPoseBoneIndex Chest = Find(Output.Pose, TEXT("spine_01"));
		if (!Chest.IsValid()) { return; }
		TArray<bool, TInlineAllocator<256>> bUpper;
		bUpper.SetNumZeroed(Output.Pose.GetNumBones());
		for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
		{
			// Parents always come first, so one pass marks everything above the hips.
			const FCompactPoseBoneIndex Up = Output.Pose.GetParentBoneIndex(Bone);
			bUpper[Bone.GetInt()] = Bone == Chest || (Up.IsValid() && bUpper[Up.GetInt()]);
			if (!bUpper[Bone.GetInt()]) { continue; }
			FTransform& Mine = Output.Pose[Bone];
			if (!Clip->IsValidAdditive()) { Mine.BlendWith(Over.Pose[Bone], Weight); continue; }
			Mine.SetRotation((FQuat::Slerp(FQuat::Identity, Over.Pose[Bone].GetRotation(), Weight) * Mine.GetRotation()).GetNormalized());
			Mine.AddToTranslation(Over.Pose[Bone].GetTranslation() * Weight);
		}
	}

	static FCompactPoseBoneIndex Find(const FCompactPose& Pose, const TCHAR* Name)
	{
		const FBoneContainer& Bones = Pose.GetBoneContainer();
		const int32 Index = Bones.GetPoseBoneIndexForBoneName(Name);
		return Index == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Index));
	}

	/** Turns a bone, and everything hanging from it, by a rotation given in body space. */
	static void Turn(FCompactPose& Pose, const TCHAR* Name, const FQuat& By)
	{
		const FCompactPoseBoneIndex Bone = Find(Pose, Name);
		if (!Bone.IsValid()) { return; }
		const FCompactPoseBoneIndex Up = Pose.GetParentBoneIndex(Bone);
		const FQuat Frame = Up.IsValid() ? InBody(Pose, Up).GetRotation() : FQuat::Identity;
		Pose[Bone].SetRotation((Frame.Inverse() * By * Frame * Pose[Bone].GetRotation()).GetNormalized());
	}

	/** Puts the end of an arm or leg at a point in body space. */
	static void Reach(FCompactPose& Pose, const TCHAR* Upper, const TCHAR* Lower, const TCHAR* End, const FVector& Goal, const FVector& Elbow, float Weight, bool bKeepEndTurn)
	{
		const FCompactPoseBoneIndex A = Find(Pose, Upper), B = Find(Pose, Lower), C = Find(Pose, End);
		if (Weight < 0.01f || !A.IsValid() || !B.IsValid() || !C.IsValid()) { return; }
		FTransform Root = InBody(Pose, A), Joint = InBody(Pose, B), Tip = InBody(Pose, C);
		const FQuat TipTurn = Tip.GetRotation();
		AnimationCore::SolveTwoBoneIK(Root, Joint, Tip, Elbow, FMath::Lerp(Tip.GetTranslation(), Goal, double(Weight)), false, 1.0, 1.0);
		const FCompactPoseBoneIndex Up = Pose.GetParentBoneIndex(A);
		const FQuat HandTurn = Pose[C].GetRotation();
		Pose[A].SetRotation(Root.GetRelativeTransform(InBody(Pose, Up)).GetRotation());
		Pose[B].SetRotation(Joint.GetRelativeTransform(InBody(Pose, A)).GetRotation());
		Pose[C].SetRotation(bKeepEndTurn ? (InBody(Pose, B).GetRotation().Inverse() * TipTurn).GetNormalized() : HandTurn);
	}

	/** Everything the clips do not cover: aiming, crouching, diving, hanging from the kite and patching up. */
	void Bend(FCompactPose& Pose) const
	{
		// The body faces +Y here, with +X to its left, so turning about X tips it forwards or back.
		const auto Tip = [](float Degrees) { return FQuat(FVector::XAxisVector, FMath::DegreesToRadians(Degrees)); };
		const auto Roll = [](float Degrees) { return FQuat(FVector::YAxisVector, FMath::DegreesToRadians(Degrees)); };

		if (LowBlend > 0.01f)
		{
			const FCompactPoseBoneIndex Hips = Find(Pose, TEXT("pelvis"));
			const FCompactPoseBoneIndex Feet[] = { Find(Pose, TEXT("foot_l")), Find(Pose, TEXT("foot_r")) };
			if (Hips.IsValid() && Feet[0].IsValid() && Feet[1].IsValid())
			{
				const FVector Left = InBody(Pose, Feet[0]).GetTranslation(), Right = InBody(Pose, Feet[1]).GetTranslation();
				const FCompactPoseBoneIndex Up = Pose.GetParentBoneIndex(Hips);
				const FTransform Frame = Up.IsValid() ? InBody(Pose, Up) : FTransform::Identity;
				Pose[Hips].AddToTranslation(Frame.InverseTransformVector(FVector(0.f, -10.f, -36.f) * LowBlend));
				Reach(Pose, TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l"), Left, Left + FVector(12.f, 120.f, 40.f), 1.f, true);
				Reach(Pose, TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_r"), Right, Right + FVector(-12.f, 120.f, 40.f), 1.f, true);
				Turn(Pose, TEXT("spine_01"), Tip(-16.f * LowBlend));
				Turn(Pose, TEXT("spine_04"), Tip(10.f * LowBlend));
			}
		}

		if (FMath::Abs(AimPitch) > 0.5f)
		{
			// Armed fighters bend the whole back to point the gun; empty-handed ones mostly look.
			const float Back = AimPitch * FMath::Lerp(0.35f, 1.f, GunBlend);
			static const TCHAR* Spine[] = { TEXT("spine_01"), TEXT("spine_02"), TEXT("spine_03"), TEXT("spine_04"), TEXT("spine_05") };
			for (const TCHAR* Bone : Spine) { Turn(Pose, Bone, Tip(Back / 5.f)); }
			Turn(Pose, TEXT("neck_01"), Tip(FMath::Clamp(AimPitch - Back, -35.f, 35.f)));
		}

		if (const float Support = GunBlend * (1.f - ReloadBlend) * (1.f - AirBlend * 0.5f); Support > 0.01f)
		{
			// Every gun is a different length, so the left hand finds the fore-end wherever the right one carries it.
			const FTransform Gun = Hold * InBody(Pose, Find(Pose, TEXT("hand_r")));
			Reach(Pose, TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), Gun.TransformPosition(FVector(Fore - 6.f, -5.f, 0.f)), FVector(55.f, 5.f, 85.f), Support, true);
		}

		if (DiveBlend > 0.01f)
		{
			const float Steep = FMath::Clamp(-LookPitch, 0.f, 80.f);
			Turn(Pose, TEXT("pelvis"), Tip((-62.f - Steep * 0.3f) * DiveBlend));
			// Arms sweep back as the dive steepens, and spread wide when it flattens out.
			const float Spread = FMath::GetMappedRangeValueClamped(FVector2f(20.f, 75.f), FVector2f(48.f, 8.f), Steep) * DiveBlend;
			Turn(Pose, TEXT("upperarm_l"), Roll(-Spread));
			Turn(Pose, TEXT("upperarm_r"), Roll(Spread));
			Turn(Pose, TEXT("neck_01"), Tip(34.f * DiveBlend));
		}

		if (HangBlend > 0.01f)
		{
			Reach(Pose, TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), FVector(24.f, 12.f, 196.f), FVector(70.f, -10.f, 150.f), HangBlend, false);
			Reach(Pose, TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r"), FVector(-24.f, 12.f, 196.f), FVector(-70.f, -10.f, 150.f), HangBlend, false);
			const float Sway = FMath::Sin(Clock * 1.7f) * 5.f;
			Turn(Pose, TEXT("thigh_l"), Tip((-14.f + Sway) * HangBlend));
			Turn(Pose, TEXT("thigh_r"), Tip((-22.f - Sway) * HangBlend));
		}

		if (HealBlend > 0.01f)
		{
			const FVector Mouth(-7.f, 25.f, 153.f + FMath::Sin(Clock * 5.f) * 2.f);
			Reach(Pose, TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r"), Mouth, FVector(-60.f, 0.f, 110.f), HealBlend, false);
			Reach(Pose, TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), FVector(15.f, 24.f, 124.f), FVector(60.f, 0.f, 110.f), HealBlend, false);
		}
	}

	// Copied from the fighter on the game thread.
	FTransform Hold = FTransform::Identity;
	float Fore = 38.f;
	float Speed = 0.f, Heading = 0.f, Rise = 0.f, Busy = -1.f, LookPitch = 0.f;
	bool bAirborne = false, bLow = false, bAiming = false, bGun = false, bHealing = false;
	ERamAirState Air = ERamAirState::Grounded;
	int32 SeenShots = 0, SeenSwings = 0;

	// Eased from frame to frame.
	float Clock = 0.f, AirClock = 0.f, Phase = 0.f, HeadingShown = 0.f, AimPitch = 0.f, BusyShown = 0.f;
	float SinceShot = 10.f, SinceSwing = 10.f;
	float MoveBlend = 0.f, JogBlend = 0.f, AirBlend = 0.f, GunBlend = 0.f, LowBlend = 0.f, ReadyBlend = 0.f;
	float DiveBlend = 0.f, HangBlend = 0.f, HealBlend = 0.f, ReloadBlend = 0.f;
	mutable float Total = 0.f;
};

void URamAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	Clips();
}

FAnimInstanceProxy* URamAnimInstance::CreateAnimInstanceProxy()
{
	return new FRamAnimProxy(this);
}

FTransform URamAnimInstance::Grip(bool bGun)
{
	static TOptional<FTransform> Known[2];
	if (Known[bGun]) { return *Known[bGun]; }
	const UAnimSequence* Clip = bGun ? Clips().Armed.Idle : Clips().Bare.Idle;
	const USkeleton* Skeleton = Clip ? Clip->GetSkeleton() : nullptr;
	if (!Skeleton) { return FTransform::Identity; }
	const FReferenceSkeleton& Bones = Skeleton->GetReferenceSkeleton();
	FTransform Hand = FTransform::Identity;
	for (int32 Bone = Bones.FindBoneIndex(TEXT("hand_r")); Bone > 0; Bone = Bones.GetParentIndex(Bone))
	{
		FTransform Local;
		Clip->GetBoneTransform(Local, FSkeletonPoseBoneIndex(Bone), FAnimExtractContext(0.0), false);
		Hand = Hand * Local;
	}
	// The body faces +Y, so a thing modelled along +X needs a quarter turn; the hook also tilts its head up.
	const FQuat Wanted = FRotator(bGun ? 0.f : 35.f, 90.f, 0.f).Quaternion();
	const USkeletalMeshSocket* Socket = Skeleton->FindSocket(TEXT("HandGrip_R"));
	const FVector Palm = Socket ? Socket->RelativeLocation : FVector(-9.f, 3.f, 0.f);
	UE_LOG(LogRamshackle, Log, TEXT("Grip: palm at %s, hand at %s"), *Palm.ToCompactString(), *Hand.GetTranslation().ToCompactString());
	Known[bGun] = FTransform(Hand.GetRotation().Inverse() * Wanted, Palm);
	return *Known[bGun];
}
