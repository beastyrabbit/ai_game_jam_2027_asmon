#include "OutpostEnemyAnim.h"

#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"
#include "BoneContainer.h"
#include "BonePose.h"
#include "CollisionQueryParams.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/EngineTypes.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "OutpostBoss.h"
#include "OutpostEnemy.h"
#include "OutpostShapes.h"
#include "HAL/IConsoleManager.h"

namespace
{
	TAutoConsoleVariable<int32> CVarMaxFootIkTracesPerFrame(
		TEXT("outpost.MaxFootIkTracesPerFrame"),
		OutpostEnemyAnimRules::DefaultMaxFootIkTracesPerFrame,
		TEXT("Maximum global Foot-IK ground line traces performed per rendered frame across all nearby enemies."),
		ECVF_Default);

	uint64 GFootIkBudgetFrame = MAX_uint64;
	int32 GFootIkTracesUsedThisFrame = 0;
}

namespace OutpostEnemyAnimRules
{
	void ConfigureAnimUpdateRateParams(FAnimUpdateRateParameters* Params)
	{
		if (!Params)
		{
			return;
		}
		Params->bShouldUseLodMap = true;
		Params->bInterpolateSkippedFrames = true;
		Params->MaxEvalRateForInterpolation = 4;
		Params->BaseNonRenderedUpdateRate = 6;
		Params->LODToFrameSkipMap.Reset();
		// LOD0: every frame; LOD1: every 2nd; LOD2: every 3rd; LOD3: every 5th frame (40+ runners @ 60 FPS).
		Params->LODToFrameSkipMap.Add(0, 0);
		Params->LODToFrameSkipMap.Add(1, 1);
		Params->LODToFrameSkipMap.Add(2, 2);
		Params->LODToFrameSkipMap.Add(3, 4);
	}
}

namespace
{
	FCompactPoseBoneIndex FindCompactBone(const FCompactPose& Pose, FName BoneName)
	{
		if (BoneName.IsNone())
		{
			return FCompactPoseBoneIndex(INDEX_NONE);
		}
		const FBoneContainer& Container = Pose.GetBoneContainer();
		const int32 PoseIndex = Container.GetPoseBoneIndexForBoneName(BoneName);
		if (PoseIndex == INDEX_NONE)
		{
			return FCompactPoseBoneIndex(INDEX_NONE);
		}
		return Container.MakeCompactPoseIndex(FMeshPoseBoneIndex(PoseIndex));
	}

	void RotateBoneChainCS(
		FCSPose<FCompactPose>& CSPose,
		FCompactPoseBoneIndex BoneIdx,
		const FVector& OldChildPos,
		const FVector& NewChildPos)
	{
		const FTransform CurrentCS = CSPose.GetComponentSpaceTransform(BoneIdx);
		const FVector Origin = CurrentCS.GetLocation();
		const FVector OldDir = (OldChildPos - Origin).GetSafeNormal();
		const FVector NewDir = (NewChildPos - Origin).GetSafeNormal();
		if (OldDir.IsNearlyZero() || NewDir.IsNearlyZero())
		{
			return;
		}
		const FQuat DeltaRot = FQuat::FindBetweenNormals(OldDir, NewDir);
		FTransform Adjusted = CurrentCS;
		Adjusted.SetRotation((DeltaRot * CurrentCS.GetRotation()).GetNormalized());
		CSPose.SetComponentSpaceTransform(BoneIdx, Adjusted);
	}
}

// --- FOutpostEnemyAnimInstanceProxy ---

void FOutpostEnemyAnimInstanceProxy::Initialize(UAnimInstance* InAnimInstance)
{
	FAnimInstanceProxy::Initialize(InAnimInstance);
	LocomotionTime = 0.f;
}

void FOutpostEnemyAnimInstanceProxy::BindAssets(const FOutpostEnemyLoadedClips& InClips, const FOutpostEnemyModelDef& ModelDef)
{
	SeqIdle = InClips.Idle;
	SeqWalk = InClips.Walk;
	SeqRun = InClips.Run;
	SeqChargeWarn = InClips.ChargeWarn;
	SeqChargeRun = InClips.ChargeRun;
	SeqAttackLunge = InClips.AttackLunge;
	SeqSpit = InClips.Spit;
	SeqRamStuck = InClips.RamStuck;
	SeqHitFront = InClips.HitFront;
	SeqHitLeft = InClips.HitLeft;
	SeqHitRight = InClips.HitRight;
	SeqStagger = InClips.Stagger;
	SeqDeath = InClips.Death;
	SeqSnap = InClips.Snap;
	SeqBlink = InClips.Blink;

	JawBoneName = ModelDef.JawBone.IsEmpty() ? NAME_None : FName(*ModelDef.JawBone);
	TuskBoneNames.Reset(ModelDef.TuskBones.Num());
	for (const FString& B : ModelDef.TuskBones) { if (!B.IsEmpty()) { TuskBoneNames.Add(FName(*B)); } }
	LidBoneNames.Reset(ModelDef.LidBones.Num());
	for (const FString& B : ModelDef.LidBones) { if (!B.IsEmpty()) { LidBoneNames.Add(FName(*B)); } }
	AntennaBoneNames.Reset(ModelDef.AntennaBones.Num());
	for (const FString& B : ModelDef.AntennaBones) { if (!B.IsEmpty()) { AntennaBoneNames.Add(FName(*B)); } }

	IkLegCount = FMath::Min(ModelDef.FootIkLegs.Num(), OutpostEnemyAnimRules::MaxFootIkLegs);
	for (int32 i = 0; i < IkLegCount; ++i)
	{
		IkLegs[i].Hip = FName(*ModelDef.FootIkLegs[i].HipBone);
		IkLegs[i].Knee = FName(*ModelDef.FootIkLegs[i].KneeBone);
		IkLegs[i].Foot = FName(*ModelDef.FootIkLegs[i].FootBone);
		IkLegs[i].BreakablePart = ModelDef.FootIkLegs[i].BreakablePart;
	}
}

UAnimSequence* FOutpostEnemyAnimInstanceProxy::ResolveLocomotionSequence(EOutpostLocomotionClip Clip) const
{
	switch (Clip)
	{
	case EOutpostLocomotionClip::Walk: return SeqWalk.IsValid() ? SeqWalk.Get() : SeqIdle.Get();
	case EOutpostLocomotionClip::Run: return SeqRun.IsValid() ? SeqRun.Get() : (SeqWalk.IsValid() ? SeqWalk.Get() : SeqIdle.Get());
	case EOutpostLocomotionClip::ChargeRun: return SeqChargeRun.IsValid() ? SeqChargeRun.Get() : (SeqRun.IsValid() ? SeqRun.Get() : SeqIdle.Get());
	case EOutpostLocomotionClip::Idle:
	default: return SeqIdle.Get();
	}
}

UAnimSequence* FOutpostEnemyAnimInstanceProxy::ResolveActionSequence(EOutpostEnemyActionClip Clip) const
{
	switch (Clip)
	{
	case EOutpostEnemyActionClip::ChargeWarn: return SeqChargeWarn.Get();
	case EOutpostEnemyActionClip::AttackLunge: return SeqAttackLunge.Get();
	case EOutpostEnemyActionClip::Spit: return SeqSpit.Get();
	case EOutpostEnemyActionClip::RamStuck: return SeqRamStuck.Get();
	case EOutpostEnemyActionClip::HitFront: return SeqHitFront.Get();
	case EOutpostEnemyActionClip::HitLeft: return SeqHitLeft.Get();
	case EOutpostEnemyActionClip::HitRight: return SeqHitRight.Get();
	case EOutpostEnemyActionClip::Stagger: return SeqStagger.Get();
	case EOutpostEnemyActionClip::Death: return SeqDeath.Get();
	case EOutpostEnemyActionClip::None:
	default: return nullptr;
	}
}

void FOutpostEnemyAnimInstanceProxy::Update(float DeltaSeconds)
{
	if (Snapshot.bDead)
	{
		return;
	}
	EOutpostLocomotionClip Primary = EOutpostLocomotionClip::Idle;
	EOutpostLocomotionClip Secondary = EOutpostLocomotionClip::Idle;
	float SecondaryWeight = 0.f;
	float PlayRate = 1.f;
	OutpostEnemyAnimRules::ComputeLocomotionBlend(
		Snapshot.GroundSpeedCmS,
		Snapshot.bCharging,
		Snapshot.WalkRefSpeedCmS,
		Snapshot.RunRefSpeedCmS,
		Snapshot.ChargeRefSpeedCmS,
		Primary, Secondary, SecondaryWeight, PlayRate);

	LocomotionTime += FMath::Max(0.f, DeltaSeconds) * PlayRate;
	if (LocomotionTime > 10000.f)
	{
		LocomotionTime = FMath::Fmod(LocomotionTime, 100.f);
	}
}

bool FOutpostEnemyAnimInstanceProxy::Evaluate(FPoseContext& Output)
{
	if (!Output.Pose.IsValid())
	{
		return false;
	}

	// 1. Base locomotion pose (Idle / Walk / Run / ChargeRun blended with ground-matched play rate).
	EOutpostLocomotionClip Primary = EOutpostLocomotionClip::Idle;
	EOutpostLocomotionClip Secondary = EOutpostLocomotionClip::Idle;
	float SecondaryWeight = 0.f;
	float PlayRate = 1.f;
	OutpostEnemyAnimRules::ComputeLocomotionBlend(
		Snapshot.GroundSpeedCmS,
		Snapshot.bCharging,
		Snapshot.WalkRefSpeedCmS,
		Snapshot.RunRefSpeedCmS,
		Snapshot.ChargeRefSpeedCmS,
		Primary, Secondary, SecondaryWeight, PlayRate);

	UAnimSequence* PrimarySeq = ResolveLocomotionSequence(Primary);
	UAnimSequence* SecondarySeq = ResolveLocomotionSequence(Secondary);
	if (PrimarySeq)
	{
		const float PrimaryLen = FMath::Max(0.05f, PrimarySeq->GetPlayLength());
		const float SeedPhase = static_cast<float>(Snapshot.BeetleSeed % 100u) * 0.01f * PrimaryLen;
		const double SampleTime = static_cast<double>(FMath::Fmod(LocomotionTime + SeedPhase, PrimaryLen));
		FAnimationPoseData PrimaryData(Output);
		PrimarySeq->GetAnimationPose(PrimaryData, FAnimExtractContext(SampleTime, false, FDeltaTimeRecord(), true));

		if (SecondarySeq && SecondarySeq != PrimarySeq && SecondaryWeight > 0.01f)
		{
			const float SecondaryLen = FMath::Max(0.05f, SecondarySeq->GetPlayLength());
			const double SecTime = static_cast<double>(FMath::Fmod((LocomotionTime + SeedPhase) * (SecondaryLen / PrimaryLen), SecondaryLen));
			FPoseContext SecCtx(this);
			FAnimationPoseData SecData(SecCtx);
			SecondarySeq->GetAnimationPose(SecData, FAnimExtractContext(SecTime, false, FDeltaTimeRecord(), true));
			FAnimationRuntime::BlendTwoPosesTogetherInPlace(PrimaryData, SecData, 1.f - SecondaryWeight);
		}
	}
	else
	{
		Output.ResetToRefPose();
	}

	// 2. Full-body action / reaction / death overlay.
	if (Snapshot.ActiveAction != EOutpostEnemyActionClip::None && Snapshot.ActionBlendWeight > 0.01f)
	{
		if (UAnimSequence* ActionSeq = ResolveActionSequence(Snapshot.ActiveAction))
		{
			const float Len = FMath::Max(0.05f, ActionSeq->GetPlayLength());
			const bool bLoopAction = Snapshot.ActiveAction == EOutpostEnemyActionClip::RamStuck;
			const double ActionSample = bLoopAction
				? static_cast<double>(FMath::Fmod(Snapshot.ActionTime, Len))
				: static_cast<double>(FMath::Clamp(Snapshot.ActionTime, 0.f, Len));
			FPoseContext ActionCtx(this);
			FAnimationPoseData ActionData(ActionCtx);
			ActionSeq->GetAnimationPose(ActionData, FAnimExtractContext(ActionSample, false, FDeltaTimeRecord(), bLoopAction));
			FAnimationPoseData BaseData(Output);
			FAnimationRuntime::BlendTwoPosesTogetherInPlace(BaseData, ActionData, 1.f - FMath::Clamp(Snapshot.ActionBlendWeight, 0.f, 1.f));
		}
	}

	// 3. Authored local-space additive clips: Snap (tusk_l, tusk_r, jaw) & Blink (lid_l, lid_r).
	if (Snapshot.bAllowExtraReactions && !Snapshot.bDead)
	{
		FAnimationPoseData BaseData(Output);
		if (Snapshot.bSnapActive && SeqSnap.IsValid())
		{
			UAnimSequence* SnapSeq = SeqSnap.Get();
			const float Len = FMath::Max(0.05f, SnapSeq->GetPlayLength());
			const double Sample = static_cast<double>(FMath::Clamp(Snapshot.SnapTime, 0.f, Len));
			FPoseContext AddCtx(this, true);
			FAnimationPoseData AddData(AddCtx);
			SnapSeq->GetAnimationPose(AddData, FAnimExtractContext(Sample, false, FDeltaTimeRecord(), false));
			if (SnapSeq->IsValidAdditive())
			{
				FAnimationRuntime::AccumulateLocalSpaceAdditivePose(BaseData, AddData, 1.f);
			}
		}
		if (Snapshot.bBlinkActive && SeqBlink.IsValid())
		{
			UAnimSequence* BlinkSeq = SeqBlink.Get();
			const float Len = FMath::Max(0.05f, BlinkSeq->GetPlayLength());
			const double Sample = static_cast<double>(FMath::Clamp(Snapshot.BlinkTime, 0.f, Len));
			FPoseContext AddCtx(this, true);
			FAnimationPoseData AddData(AddCtx);
			BlinkSeq->GetAnimationPose(AddData, FAnimExtractContext(Sample, false, FDeltaTimeRecord(), false));
			if (BlinkSeq->IsValidAdditive())
			{
				FAnimationRuntime::AccumulateLocalSpaceAdditivePose(BaseData, AddData, 1.f);
			}
		}

		// 4. Irregular per-beetle secondary motion on jaw, tusks, lids and antennae (even in Idle!).
		ApplySecondaryBoneMotion(Output.Pose);
	}

	// 5. U5 analytical 2-bone Foot IK on uneven terrain (only when nearby & alive).
	if (!Snapshot.bDead && Snapshot.FootIkGlobalWeight > 0.01f && IkLegCount > 0)
	{
		ApplyAnalyticalFootIk(Output.Pose);
	}

	Output.Pose.NormalizeRotations();
	return true;
}

void FOutpostEnemyAnimInstanceProxy::ApplySecondaryBoneMotion(FCompactPose& Pose) const
{
	float JawPitchDeg = 0.f, TuskYawDeg = 0.f, LidAlpha = 0.f, AntennaDeg = 0.f;
	OutpostEnemyAnimRules::ComputeSecondaryMotionOffsets(
		Snapshot.WorldTime, Snapshot.BeetleSeed, Snapshot.bAllowExtraReactions,
		JawPitchDeg, TuskYawDeg, LidAlpha, AntennaDeg);

	if (const FCompactPoseBoneIndex JawIdx = FindCompactBone(Pose, JawBoneName); JawIdx != INDEX_NONE)
	{
		Pose[JawIdx].SetRotation((Pose[JawIdx].GetRotation() * FQuat(FRotator(JawPitchDeg, 0.f, 0.f))).GetNormalized());
	}
	for (int32 i = 0; i < TuskBoneNames.Num(); ++i)
	{
		if (const FCompactPoseBoneIndex Idx = FindCompactBone(Pose, TuskBoneNames[i]); Idx != INDEX_NONE)
		{
			const float Sign = (i % 2 == 0) ? 1.f : -1.f;
			Pose[Idx].SetRotation((Pose[Idx].GetRotation() * FQuat(FRotator(JawPitchDeg * 0.35f, TuskYawDeg * Sign, 0.f))).GetNormalized());
		}
	}
	if (LidAlpha > 0.01f)
	{
		for (int32 i = 0; i < LidBoneNames.Num(); ++i)
		{
			if (const FCompactPoseBoneIndex Idx = FindCompactBone(Pose, LidBoneNames[i]); Idx != INDEX_NONE)
			{
				Pose[Idx].SetRotation((Pose[Idx].GetRotation() * FQuat(FRotator(-18.f * LidAlpha, 0.f, 0.f))).GetNormalized());
			}
		}
	}
	for (int32 i = 0; i < AntennaBoneNames.Num(); ++i)
	{
		if (const FCompactPoseBoneIndex Idx = FindCompactBone(Pose, AntennaBoneNames[i]); Idx != INDEX_NONE)
		{
			const float Sign = (i % 2 == 0) ? 1.f : -1.f;
			Pose[Idx].SetRotation((Pose[Idx].GetRotation() * FQuat(FRotator(AntennaDeg * 0.4f, AntennaDeg * Sign, 0.f))).GetNormalized());
		}
	}
}

void FOutpostEnemyAnimInstanceProxy::ApplyAnalyticalFootIk(FCompactPose& Pose) const
{
	FCSPose<FCompactPose> CSPose;
	CSPose.InitPose(Pose);
	bool bModifiedAny = false;

	for (int32 i = 0; i < IkLegCount; ++i)
	{
		if (!Snapshot.LegValid[i])
		{
			continue;
		}
		if (IkLegs[i].BreakablePart >= 0 && IkLegs[i].BreakablePart < 16
			&& (Snapshot.BrokenParts & (1u << IkLegs[i].BreakablePart)) != 0)
		{
			continue;
		}
		const float Weight = Snapshot.FootIkGlobalWeight * Snapshot.LegStanceWeight[i];
		if (Weight <= 0.01f || FMath::Abs(Snapshot.LegDeltaZ[i]) <= 0.25f)
		{
			continue;
		}

		const FCompactPoseBoneIndex HipIdx = FindCompactBone(Pose, IkLegs[i].Hip);
		const FCompactPoseBoneIndex KneeIdx = FindCompactBone(Pose, IkLegs[i].Knee);
		const FCompactPoseBoneIndex FootIdx = FindCompactBone(Pose, IkLegs[i].Foot);
		if (HipIdx == INDEX_NONE || KneeIdx == INDEX_NONE || FootIdx == INDEX_NONE)
		{
			continue;
		}

		const FVector HipPos = CSPose.GetComponentSpaceTransform(HipIdx).GetLocation();
		const FVector KneePos = CSPose.GetComponentSpaceTransform(KneeIdx).GetLocation();
		const FVector FootPos = CSPose.GetComponentSpaceTransform(FootIdx).GetLocation();
		const FVector TargetFootPos = FootPos + FVector(0.f, 0.f, Snapshot.LegDeltaZ[i] * Weight);

		FVector NewKneePos = KneePos;
		FVector NewFootPos = FootPos;
		if (!OutpostEnemyAnimRules::SolveAnalyticalTwoBoneIk(HipPos, KneePos, FootPos, TargetFootPos, NewKneePos, NewFootPos))
		{
			continue;
		}

		RotateBoneChainCS(CSPose, HipIdx, KneePos, NewKneePos);

		FTransform NewKneeCS = CSPose.GetComponentSpaceTransform(KneeIdx);
		NewKneeCS.SetLocation(NewKneePos);
		CSPose.SetComponentSpaceTransform(KneeIdx, NewKneeCS);
		RotateBoneChainCS(CSPose, KneeIdx, FootPos, NewFootPos);

		FTransform NewFootCS = CSPose.GetComponentSpaceTransform(FootIdx);
		NewFootCS.SetLocation(NewFootPos);
		CSPose.SetComponentSpaceTransform(FootIdx, NewFootCS);
		bModifiedAny = true;
	}

	if (bModifiedAny)
	{
		FCSPose<FCompactPose>::ConvertComponentPosesToLocalPosesSafe(CSPose, Pose);
	}
}

// --- UOutpostEnemyAnimInstance ---

FAnimInstanceProxy* UOutpostEnemyAnimInstance::CreateAnimInstanceProxy()
{
	EnemyProxy = new FOutpostEnemyAnimInstanceProxy(this);
	EnemyProxy->BindAssets(LoadedClips, CachedModelDef);
	return EnemyProxy;
}

void UOutpostEnemyAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	if (InProxy == EnemyProxy)
	{
		EnemyProxy = nullptr;
	}
	delete InProxy;
}

void UOutpostEnemyAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	if (EnemyProxy)
	{
		EnemyProxy->BindAssets(LoadedClips, CachedModelDef);
	}
}

void UOutpostEnemyAnimInstance::ConfigureFromModelDef(const FOutpostEnemyModelDef& InModelDef, uint32 InBeetleSeed)
{
	CachedModelDef = InModelDef;
	BeetleSeed = InBeetleSeed == 0 ? 1u : InBeetleSeed;
	KeptAliveClips.Reset();

	auto LoadClip = [this](const FString& Path) -> UAnimSequence*
	{
		UAnimSequence* Seq = OutpostEnemyAnimRules::TryLoadOptionalAsset<UAnimSequence>(Path);
		if (Seq)
		{
			KeptAliveClips.Add(Seq);
		}
		return Seq;
	};

	LoadedClips.Idle = LoadClip(InModelDef.AnimIdle);
	LoadedClips.Walk = LoadClip(InModelDef.AnimWalk);
	LoadedClips.Run = LoadClip(InModelDef.AnimRun);
	LoadedClips.ChargeWarn = LoadClip(InModelDef.AnimChargeWarn);
	LoadedClips.ChargeRun = LoadClip(InModelDef.AnimChargeRun);
	LoadedClips.AttackLunge = LoadClip(InModelDef.AnimAttackLunge);
	LoadedClips.Spit = LoadClip(InModelDef.AnimSpit);
	LoadedClips.RamStuck = LoadClip(InModelDef.AnimRamStuck);
	LoadedClips.HitFront = LoadClip(InModelDef.AnimHitFront);
	LoadedClips.HitLeft = LoadClip(InModelDef.AnimHitLeft);
	LoadedClips.HitRight = LoadClip(InModelDef.AnimHitRight);
	LoadedClips.Stagger = LoadClip(InModelDef.AnimStagger);
	LoadedClips.Death = LoadClip(InModelDef.AnimDeath);
	LoadedClips.Snap = LoadClip(InModelDef.AnimSnap);
	LoadedClips.Blink = LoadClip(InModelDef.AnimBlink);

	if (EnemyProxy)
	{
		EnemyProxy->BindAssets(LoadedClips, CachedModelDef);
	}
	ResetAnimationState();
}

void UOutpostEnemyAnimInstance::ResetAnimationState()
{
	CurrentAction = EOutpostEnemyActionClip::None;
	ActionElapsed = 0.f;
	bSnapPlaying = false;
	SnapElapsed = 0.f;
	bBlinkPlaying = false;
	BlinkElapsed = 0.f;
	NextSnapTime = 0.0;
	NextBlinkTime = 0.0;
	GaitCycleAccumulator = 0.f;
	LastFootIkWeight = 0.f;
	for (int32 i = 0; i < OutpostEnemyAnimRules::MaxFootIkLegs; ++i)
	{
		SmoothedLegDeltaZ[i] = 0.f;
		CachedLegTargetDeltaZ[i] = 0.f;
	}
	FootTraceCursor = static_cast<int32>(BeetleSeed % OutpostEnemyAnimRules::MaxFootIkLegs);
}

void UOutpostEnemyAnimInstance::TriggerActionClip(EOutpostEnemyActionClip Action, bool bForceRestart)
{
	// Death always wins and holds its final ground pose until ResetAnimationState().
	if (CurrentAction == EOutpostEnemyActionClip::Death && Action != EOutpostEnemyActionClip::Death)
	{
		return;
	}
	// Do not interrupt a strong attack/stagger/ram-stuck with a tiny directional hit flinch.
	const bool bIsHitFlinch = Action == EOutpostEnemyActionClip::HitFront
		|| Action == EOutpostEnemyActionClip::HitLeft
		|| Action == EOutpostEnemyActionClip::HitRight;
	if (bIsHitFlinch && (CurrentAction == EOutpostEnemyActionClip::AttackLunge
		|| CurrentAction == EOutpostEnemyActionClip::ChargeWarn
		|| CurrentAction == EOutpostEnemyActionClip::RamStuck
		|| CurrentAction == EOutpostEnemyActionClip::Stagger))
	{
		return;
	}
	if (!bForceRestart && CurrentAction == Action)
	{
		return;
	}
	CurrentAction = Action;
	ActionElapsed = 0.f;
}

float UOutpostEnemyAnimInstance::GetActionClipLength(EOutpostEnemyActionClip Action) const
{
	auto LenOr = [](UAnimSequence* Seq, float Fallback) -> float
	{
		return Seq ? FMath::Max(0.1f, Seq->GetPlayLength()) : Fallback;
	};
	switch (Action)
	{
	case EOutpostEnemyActionClip::ChargeWarn: return LenOr(LoadedClips.ChargeWarn, 0.80f);
	case EOutpostEnemyActionClip::AttackLunge: return LenOr(LoadedClips.AttackLunge, 0.86f);
	case EOutpostEnemyActionClip::Spit: return LenOr(LoadedClips.Spit, 1.50f);
	case EOutpostEnemyActionClip::RamStuck: return LenOr(LoadedClips.RamStuck, 1.80f);
	case EOutpostEnemyActionClip::HitFront: return LenOr(LoadedClips.HitFront, 0.40f);
	case EOutpostEnemyActionClip::HitLeft: return LenOr(LoadedClips.HitLeft, 0.40f);
	case EOutpostEnemyActionClip::HitRight: return LenOr(LoadedClips.HitRight, 0.40f);
	case EOutpostEnemyActionClip::Stagger: return LenOr(LoadedClips.Stagger, 1.00f);
	case EOutpostEnemyActionClip::Death: return LenOr(LoadedClips.Death, 1.50f);
	default: return 0.f;
	}
}

void UOutpostEnemyAnimInstance::UpdateNearbyFootIkTraces(
	const AOutpostEnemy* Enemy,
	float DeltaSeconds,
	FOutpostEnemyAnimSnapshot& OutSnapshot)
{
	LastFootIkWeight = 0.f;
	OutSnapshot.FootIkGlobalWeight = 0.f;
	if (!Enemy || !Enemy->IsAlive() || CachedModelDef.FootIkLegs.IsEmpty())
	{
		return;
	}
	const UWorld* World = Enemy->GetWorld();
	const USkeletalMeshComponent* SkelComp = GetSkelMeshComponent();
	if (!World || !SkelComp || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	// Distance-limit Foot IK to nearby enemies relative to the local camera (U5: smooth fade, zero popping).
	float CameraDistCm = TNumericLimits<float>::Max();
	if (const APlayerController* LocalPC = World->GetFirstPlayerController())
	{
		FVector ViewLoc = FVector::ZeroVector;
		FRotator ViewRot = FRotator::ZeroRotator;
		LocalPC->GetPlayerViewPoint(ViewLoc, ViewRot);
		CameraDistCm = FVector::Dist(ViewLoc, Enemy->GetActorLocation());
	}
	const float GlobalWeight = OutpostEnemyAnimRules::ComputeFootIkDistanceWeight(
		CameraDistCm, CachedModelDef.FootIkFadeStartCm, CachedModelDef.FootIkMaxDistCm);
	LastFootIkWeight = GlobalWeight;
	OutSnapshot.FootIkGlobalWeight = GlobalWeight;
	if (GlobalWeight <= 0.01f)
	{
		return;
	}

	const float SpeedAlpha = FMath::Clamp(OutSnapshot.GroundSpeedCmS / FMath::Max(1.f, CachedModelDef.WalkRefSpeedCmS), 0.f, 1.f);
	const float MeshScale = FMath::Max(0.1f, SkelComp->GetComponentScale().Z);
	FCollisionObjectQueryParams StaticObjects(ECC_WorldStatic);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(OutpostEnemyFootIK), false, Enemy);

	const int32 LegCount = FMath::Min(CachedModelDef.FootIkLegs.Num(), OutpostEnemyAnimRules::MaxFootIkLegs);
	const int32 GlobalBudget = FMath::Max(0, CVarMaxFootIkTracesPerFrame.GetValueOnGameThread());
	int32 TracesDoneThisBeetle = 0;

	// C10: Distribute ground traces round-robin (at most 2 legs per beetle per tick) under a hard per-frame global cap.
	for (int32 Step = 0; Step < LegCount; ++Step)
	{
		const int32 i = (FootTraceCursor + Step) % LegCount;
		const FOutpostEnemyFootIkLegDef& Leg = CachedModelDef.FootIkLegs[i];
		if (Leg.BreakablePart >= 0 && Leg.BreakablePart < 16 && (OutSnapshot.BrokenParts & (1u << Leg.BreakablePart)) != 0)
		{
			OutSnapshot.LegValid[i] = false;
			SmoothedLegDeltaZ[i] = 0.f;
			CachedLegTargetDeltaZ[i] = 0.f;
			continue;
		}
		const FName FootName(*Leg.FootBone);
		if (SkelComp->GetBoneIndex(FootName) == INDEX_NONE)
		{
			OutSnapshot.LegValid[i] = false;
			continue;
		}

		const float StanceWeight = OutpostEnemyAnimRules::ComputeFootStanceWeight(OutSnapshot.GaitCycle01, Leg.GaitPhaseOffset, SpeedAlpha);
		if (StanceWeight <= 0.05f)
		{
			CachedLegTargetDeltaZ[i] = 0.f;
		}
		else if (TracesDoneThisBeetle < OutpostEnemyAnimRules::MaxFootIkTracesPerBeetlePerTick
			&& OutpostEnemyAnimRules::TryConsumeFootIkTraceBudget(GFrameCounter, GFootIkBudgetFrame, GFootIkTracesUsedThisFrame, GlobalBudget))
		{
			TracesDoneThisBeetle++;
			const FVector FootWorld = SkelComp->GetSocketTransform(FootName, RTS_World).GetLocation();
			FHitResult Hit;
			const FVector Start = FootWorld + FVector(0.f, 0.f, OutpostEnemyAnimRules::FootIkTraceUpCm * MeshScale);
			const FVector End = FootWorld - FVector(0.f, 0.f, OutpostEnemyAnimRules::FootIkTraceDownCm * MeshScale);
			if (World->LineTraceSingleByObjectType(Hit, Start, End, StaticObjects, Query))
			{
				const float DesiredFootZ = Hit.ImpactPoint.Z + Leg.FootSoleHeightCm * MeshScale;
				const float WorldDeltaZ = DesiredFootZ - FootWorld.Z;
				// Convert to unscaled component space and clamp so steps/roots never hyperextend legs.
				CachedLegTargetDeltaZ[i] = FMath::Clamp(WorldDeltaZ / MeshScale, -OutpostEnemyAnimRules::FootIkMaxOffsetCm, OutpostEnemyAnimRules::FootIkMaxOffsetCm);
			}
			else
			{
				CachedLegTargetDeltaZ[i] = 0.f;
			}
		}

		SmoothedLegDeltaZ[i] = FMath::FInterpTo(SmoothedLegDeltaZ[i], CachedLegTargetDeltaZ[i], DeltaSeconds, 16.f);
		OutSnapshot.LegDeltaZ[i] = SmoothedLegDeltaZ[i];
		OutSnapshot.LegStanceWeight[i] = StanceWeight;
		OutSnapshot.LegValid[i] = true;
	}
	if (LegCount > 0)
	{
		FootTraceCursor = (FootTraceCursor + FMath::Max(1, TracesDoneThisBeetle)) % LegCount;
	}
}

void UOutpostEnemyAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	const AOutpostEnemy* Enemy = Cast<AOutpostEnemy>(TryGetPawnOwner());
	if (!Enemy || !EnemyProxy)
	{
		return;
	}

	const double Now = Enemy->GetWorld() ? Enemy->GetWorld()->GetTimeSeconds() : 0.0;
	FOutpostEnemyAnimSnapshot Snap;
	Snap.WorldTime = Now;
	Snap.BeetleSeed = BeetleSeed;
	Snap.GroundSpeedCmS = Enemy->GetVelocity().Size2D();
	Snap.WalkRefSpeedCmS = CachedModelDef.WalkRefSpeedCmS;
	Snap.RunRefSpeedCmS = CachedModelDef.RunRefSpeedCmS;
	Snap.ChargeRefSpeedCmS = CachedModelDef.ChargeRefSpeedCmS;
	Snap.bDead = !Enemy->IsAlive();
	Snap.BrokenParts = Enemy->GetBrokenPartsMask();

	// Sync Boss actions (Porter ChargeWarn / ChargeRun / RamStuck) automatically when applicable.
	if (const UOutpostBossComponent* Boss = Enemy->GetBossComponent(); Boss && Boss->IsActiveBoss())
	{
		const EOutpostBossAction BossAct = Boss->GetBossAction();
		Snap.bCharging = (BossAct == EOutpostBossAction::Charging);
		if (BossAct == EOutpostBossAction::ChargeWindup)
		{
			TriggerActionClip(EOutpostEnemyActionClip::ChargeWarn, false);
		}
		else if (BossAct == EOutpostBossAction::StuckInPillar)
		{
			TriggerActionClip(EOutpostEnemyActionClip::RamStuck, false);
		}
		else if (CurrentAction == EOutpostEnemyActionClip::RamStuck || CurrentAction == EOutpostEnemyActionClip::ChargeWarn)
		{
			CurrentAction = EOutpostEnemyActionClip::None;
		}
	}

	if (Snap.bDead && CurrentAction != EOutpostEnemyActionClip::Death)
	{
		TriggerActionClip(EOutpostEnemyActionClip::Death, true);
	}

	// Advance active full-body one-shot action clip.
	if (CurrentAction != EOutpostEnemyActionClip::None)
	{
		ActionElapsed += FMath::Max(0.f, DeltaSeconds);
		const float ClipLen = GetActionClipLength(CurrentAction);
		if (CurrentAction == EOutpostEnemyActionClip::Death)
		{
			Snap.ActiveAction = EOutpostEnemyActionClip::Death;
			Snap.ActionTime = FMath::Min(ActionElapsed, ClipLen);
			Snap.ActionBlendWeight = FMath::Clamp(ActionElapsed / 0.12f, 0.f, 1.f);
		}
		else if (CurrentAction == EOutpostEnemyActionClip::RamStuck)
		{
			Snap.ActiveAction = EOutpostEnemyActionClip::RamStuck;
			Snap.ActionTime = ActionElapsed;
			Snap.ActionBlendWeight = FMath::Clamp(ActionElapsed / 0.10f, 0.f, 1.f);
		}
		else if (ActionElapsed >= ClipLen)
		{
			CurrentAction = EOutpostEnemyActionClip::None;
			ActionElapsed = 0.f;
		}
		else
		{
			Snap.ActiveAction = CurrentAction;
			Snap.ActionTime = ActionElapsed;
			const float FadeIn = FMath::Clamp(ActionElapsed / 0.08f, 0.f, 1.f);
			const float FadeOut = FMath::Clamp((ClipLen - ActionElapsed) / 0.12f, 0.f, 1.f);
			Snap.ActionBlendWeight = FMath::Min(FadeIn, FadeOut);
		}
	}

	// Suppress extra Snap/Blink/idle secondary motion during attacks, hits, stagger or death (stand.md).
	Snap.bAllowExtraReactions = !Snap.bDead && CurrentAction == EOutpostEnemyActionClip::None;

	bool bStartSnap = false, bStartBlink = false;
	OutpostEnemyAnimRules::UpdateAdditiveTriggerSchedule(
		Now, BeetleSeed, Snap.bAllowExtraReactions,
		NextSnapTime, NextBlinkTime, TriggerRngCounter, bStartSnap, bStartBlink);
	if (bStartSnap && !bSnapPlaying && LoadedClips.Snap)
	{
		bSnapPlaying = true;
		SnapElapsed = 0.f;
	}
	if (bStartBlink && !bBlinkPlaying && LoadedClips.Blink)
	{
		bBlinkPlaying = true;
		BlinkElapsed = 0.f;
	}
	if (bSnapPlaying)
	{
		SnapElapsed += FMath::Max(0.f, DeltaSeconds);
		const float Len = LoadedClips.Snap ? FMath::Max(0.1f, LoadedClips.Snap->GetPlayLength()) : 0.85f;
		if (SnapElapsed >= Len || !Snap.bAllowExtraReactions)
		{
			bSnapPlaying = false;
			SnapElapsed = 0.f;
		}
	}
	if (bBlinkPlaying)
	{
		BlinkElapsed += FMath::Max(0.f, DeltaSeconds);
		const float Len = LoadedClips.Blink ? FMath::Max(0.1f, LoadedClips.Blink->GetPlayLength()) : 0.30f;
		if (BlinkElapsed >= Len || !Snap.bAllowExtraReactions)
		{
			bBlinkPlaying = false;
			BlinkElapsed = 0.f;
		}
	}
	Snap.bSnapActive = bSnapPlaying;
	Snap.SnapTime = SnapElapsed;
	Snap.bBlinkActive = bBlinkPlaying;
	Snap.BlinkTime = BlinkElapsed;

	// Track normalized gait cycle for U5 Foot IK stance/swing phases.
	const float StrideCycleRate = Snap.GroundSpeedCmS > 12.f
		? FMath::Clamp(Snap.GroundSpeedCmS / FMath::Max(120.f, CachedModelDef.RunRefSpeedCmS * 0.45f), 0.5f, 3.2f)
		: 0.f;
	GaitCycleAccumulator = FMath::Fmod(GaitCycleAccumulator + FMath::Max(0.f, DeltaSeconds) * StrideCycleRate, 1.f);
	Snap.GaitCycle01 = GaitCycleAccumulator;

	UpdateNearbyFootIkTraces(Enemy, DeltaSeconds, Snap);
	EnemyProxy->ApplySnapshot(Snap);
}

// --- AOutpostDetachedPartActor ---

AOutpostDetachedPartActor::AOutpostDetachedPartActor()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;
	InitialLifeSpan = 8.f;

	DebrisMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DebrisMesh"));
	SetRootComponent(DebrisMesh);
	DebrisMesh->SetCollisionObjectType(ECC_PhysicsBody);
	DebrisMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	DebrisMesh->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	DebrisMesh->SetCollisionResponseToChannel(OUTPOST_WEAPON_TRACE, ECR_Block);
	DebrisMesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	DebrisMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
}

void AOutpostDetachedPartActor::InitDetachedPart(
	UStaticMesh* Mesh,
	UMaterialInterface* Material,
	float UniformScale,
	const FVector& LaunchDirection,
	float LaunchSpeed)
{
	if (!DebrisMesh || !Mesh)
	{
		Destroy();
		return;
	}
	DebrisMesh->SetStaticMesh(Mesh);
	if (Material)
	{
		DebrisMesh->SetMaterial(0, Material);
	}
	DebrisMesh->SetWorldScale3D(FVector(FMath::Max(0.1f, UniformScale)));
	DebrisMesh->SetSimulatePhysics(true);
	const FVector Dir = LaunchDirection.GetSafeNormal().IsNearlyZero() ? FVector::UpVector : LaunchDirection.GetSafeNormal();
	DebrisMesh->SetPhysicsLinearVelocity(FMath::VRandCone(Dir, 0.45f) * LaunchSpeed + FVector(0.f, 0.f, 185.f));
	DebrisMesh->SetPhysicsAngularVelocityInDegrees(FMath::VRand() * 380.f);
}
