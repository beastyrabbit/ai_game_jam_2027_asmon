#include "OutpostLadder.h"

#include "Engine/World.h"
#include "OutpostGraybox.h"

namespace OutpostLadderRules
{
	bool BuildFromEndpoints(int32 LadderId, const FVector& BottomPoint, const FVector& TopPoint, FOutpostLadderDef& OutDef)
	{
		if (LadderId < 0 || TopPoint.Z <= BottomPoint.Z + 50.f)
		{
			return false;
		}
		FOutpostLadderDef Def;
		Def.LadderId = LadderId;
		Def.BottomPoint = BottomPoint;
		Def.TopPoint = TopPoint;

		FVector Horizontal = TopPoint - BottomPoint;
		Horizontal.Z = 0.f;
		if (!Horizontal.Normalize())
		{
			Horizontal = FVector::ForwardVector;
		}
		Def.ClimbForward = Horizontal;
		Def.ClimbOutNormal = -Horizontal;
		Def.ClimbUpSpeedCmPerSec = DefaultClimbUpSpeedCmPerSec;
		Def.ClimbDownSpeedCmPerSec = DefaultClimbDownSpeedCmPerSec;
		OutDef = Def;
		return true;
	}

	FVector ComputeClimbLocationForFeetZ(const FOutpostLadderDef& Def, float FeetZ, float CapsuleHalfHeight)
	{
		const float ClampedFeetZ = FMath::Clamp(FeetZ, Def.BottomPoint.Z, Def.TopPoint.Z);
		return FVector(Def.BottomPoint.X, Def.BottomPoint.Y, ClampedFeetZ + CapsuleHalfHeight);
	}

	float ComputeBottomEntryFeetZ(const FOutpostLadderDef& Def)
	{
		return FMath::Min(Def.TopPoint.Z - TopExitMarginCm - 5.f, Def.BottomPoint.Z + BottomEntryOffsetAboveBottomCm);
	}

	float ComputeTopEntryFeetZ(const FOutpostLadderDef& Def, float CapsuleHalfHeight)
	{
		const float MinFeetZ = Def.BottomPoint.Z + BottomExitMarginCm + 10.f;
		const float Offset = FMath::Max(TopEntryOffsetBelowTopCm, FMath::Min(90.f, CapsuleHalfHeight * 0.75f));
		return FMath::Max(MinFeetZ, Def.TopPoint.Z - Offset);
	}

	FVector ComputeTopExitLocation(const FOutpostLadderDef& Def, float CapsuleHalfHeight)
	{
		return Def.TopPoint + FVector(0.f, 0.f, CapsuleHalfHeight + 2.f);
	}

	FVector ComputeBottomExitLocation(const FOutpostLadderDef& Def, float CapsuleHalfHeight)
	{
		return Def.BottomPoint + Def.ClimbOutNormal * 20.f + FVector(0.f, 0.f, CapsuleHalfHeight + 2.f);
	}

	void BuildTopExitCandidates(const FOutpostLadderDef& Def, float CapsuleHalfHeight, TArray<FVector>& OutCandidates)
	{
		OutCandidates.Reset(6);
		const FVector Center = ComputeTopExitLocation(Def, CapsuleHalfHeight);
		const FVector Right = FVector::CrossProduct(FVector::UpVector, Def.ClimbForward).GetSafeNormal();
		const float SideStep = MinSideBySideExitSpacingCm; // 90 cm >= 72 cm capsule diameter + 18 cm reserve
		const float ForwardStep = MinSideBySideExitSpacingCm;
		OutCandidates.Add(Center);
		OutCandidates.Add(Center + Right * SideStep);
		OutCandidates.Add(Center - Right * SideStep);
		OutCandidates.Add(Center + Def.ClimbForward * ForwardStep);
		OutCandidates.Add(Center + Def.ClimbForward * ForwardStep + Right * SideStep);
		OutCandidates.Add(Center + Def.ClimbForward * ForwardStep - Right * SideStep);
	}

	void BuildBottomExitCandidates(const FOutpostLadderDef& Def, float CapsuleHalfHeight, TArray<FVector>& OutCandidates)
	{
		OutCandidates.Reset(6);
		const FVector Center = ComputeBottomExitLocation(Def, CapsuleHalfHeight);
		const FVector Right = FVector::CrossProduct(FVector::UpVector, Def.ClimbForward).GetSafeNormal();
		const float SideStep = MinSideBySideExitSpacingCm; // 90 cm >= 72 cm capsule diameter + 18 cm reserve
		const float BackStep = MinSideBySideExitSpacingCm;
		OutCandidates.Add(Center);
		OutCandidates.Add(Center + Right * SideStep);
		OutCandidates.Add(Center - Right * SideStep);
		OutCandidates.Add(Center + Def.ClimbOutNormal * BackStep);
		OutCandidates.Add(Center + Def.ClimbOutNormal * BackStep + Right * SideStep);
		OutCandidates.Add(Center + Def.ClimbOutNormal * BackStep - Right * SideStep);
	}

	bool EvaluateMountCandidate(
		const FOutpostLadderDef& Def,
		const FVector& ActorLocation,
		float CapsuleHalfHeight,
		const FVector& ViewForward2D,
		float ForwardInput,
		bool bExplicitUse,
		bool bAllowAutoMount,
		EOutpostLadderEntrySide& OutSide)
	{
		OutSide = EOutpostLadderEntrySide::None;
		if (!Def.IsValid())
		{
			return false;
		}
		if (!bExplicitUse && !bAllowAutoMount)
		{
			return false;
		}

		const float FeetZ = ActorLocation.Z - CapsuleHalfHeight;
		const FVector Right = FVector::CrossProduct(FVector::UpVector, Def.ClimbForward).GetSafeNormal();
		const FVector ViewDir = ViewForward2D.GetSafeNormal2D();

		// 1. Check bottom entry (standing in front of the ladder on the ground).
		if (FeetZ >= Def.BottomPoint.Z - 90.f && FeetZ <= Def.BottomPoint.Z + 180.f)
		{
			const FVector Delta = ActorLocation - Def.BottomPoint;
			const float Lateral = FMath::Abs(FVector::DotProduct(Delta, Right));
			const float Dist2D = FVector::Dist2D(ActorLocation, Def.BottomPoint);
			const float DistToRungs2D = FVector::Dist2D(ActorLocation, Def.BottomPoint + Def.ClimbForward * LadderPlaneForwardOffsetCm);

			if (Lateral <= Def.HalfWidthCm && (Dist2D <= Def.BottomTriggerRadiusCm || DistToRungs2D <= Def.BottomTriggerRadiusCm))
			{
				if (bExplicitUse)
				{
					OutSide = EOutpostLadderEntrySide::Bottom;
					return true;
				}
				const bool bFacingLadder = !ViewDir.IsNearlyZero() && FVector::DotProduct(ViewDir, Def.ClimbForward) > 0.45f;
				if (bAllowAutoMount && ForwardInput > 0.25f && bFacingLadder && Dist2D <= 95.f)
				{
					OutSide = EOutpostLadderEntrySide::Bottom;
					return true;
				}
			}
		}

		// 2. Check top entry (standing on the upper walkway near the railing gap).
		if (FeetZ >= Def.TopPoint.Z - 120.f && FeetZ <= Def.TopPoint.Z + 120.f)
		{
			const FVector Delta = ActorLocation - Def.TopPoint;
			const float Lateral = FMath::Abs(FVector::DotProduct(Delta, Right));
			const float Dist2D = FVector::Dist2D(ActorLocation, Def.TopPoint);

			if (Lateral <= Def.HalfWidthCm && Dist2D <= Def.TopTriggerRadiusCm)
			{
				if (bExplicitUse)
				{
					OutSide = EOutpostLadderEntrySide::Top;
					return true;
				}
				// Auto-mount from the top only when deliberately walking right to the drop edge facing out,
				// so a player fighting near the railing gap never gets pulled onto the ladder by accident.
				const float AlongFromTop = FVector::DotProduct(Delta, Def.ClimbForward);
				const bool bFacingOut = !ViewDir.IsNearlyZero() && FVector::DotProduct(ViewDir, Def.ClimbOutNormal) > 0.65f;
				const bool bAtEdge = AlongFromTop <= -40.f && AlongFromTop >= -160.f;
				if (bAllowAutoMount && ForwardInput > 0.25f && bFacingOut && bAtEdge)
				{
					OutSide = EOutpostLadderEntrySide::Top;
					return true;
				}
			}
		}

		return false;
	}

	FOutpostClimbStepResult EvaluateClimbStep(
		const FOutpostLadderDef& Def,
		float CurrentFeetZ,
		float ClimbInput,
		float DeltaSeconds)
	{
		FOutpostClimbStepResult Result;
		Result.NewFeetZ = FMath::Clamp(CurrentFeetZ, Def.BottomPoint.Z, Def.TopPoint.Z);

		if (!Def.IsValid() || DeltaSeconds <= 0.f)
		{
			return Result;
		}

		const float Input = FMath::Clamp(ClimbInput, -1.f, 1.f);
		if (FMath::Abs(Input) < 0.05f)
		{
			Result.VelocityZ = 0.f;
			return Result;
		}

		const float Speed = Input > 0.f ? Def.ClimbUpSpeedCmPerSec : Def.ClimbDownSpeedCmPerSec;
		const float VelocityZ = Input * Speed;
		const float NextFeetZ = CurrentFeetZ + VelocityZ * DeltaSeconds;

		if (Input > 0.1f && NextFeetZ >= Def.TopPoint.Z - TopExitMarginCm)
		{
			Result.Outcome = EOutpostClimbStepOutcome::ExitTop;
			Result.NewFeetZ = Def.TopPoint.Z;
			Result.VelocityZ = 0.f;
			return Result;
		}
		if (Input < -0.1f && NextFeetZ <= Def.BottomPoint.Z + BottomExitMarginCm)
		{
			Result.Outcome = EOutpostClimbStepOutcome::ExitBottom;
			Result.NewFeetZ = Def.BottomPoint.Z;
			Result.VelocityZ = 0.f;
			return Result;
		}

		Result.Outcome = EOutpostClimbStepOutcome::Continue;
		Result.NewFeetZ = FMath::Clamp(NextFeetZ, Def.BottomPoint.Z, Def.TopPoint.Z);
		Result.VelocityZ = VelocityZ;
		return Result;
	}

	FVector ComputeJumpOffVelocity(const FOutpostLadderDef& Def, bool bFromDamage)
	{
		const float BackSpeed = bFromDamage ? KnockOffBackSpeedCmPerSec : JumpOffBackSpeedCmPerSec;
		const float UpSpeed = bFromDamage ? KnockOffUpSpeedCmPerSec : JumpOffUpSpeedCmPerSec;
		return Def.ClimbOutNormal * BackSpeed + FVector(0.f, 0.f, UpSpeed);
	}

	float ComputeClimbDurationSeconds(const FOutpostLadderDef& Def, bool bGoingUp)
	{
		const float Speed = bGoingUp ? Def.ClimbUpSpeedCmPerSec : Def.ClimbDownSpeedCmPerSec;
		if (!Def.IsValid() || Speed <= KINDA_SMALL_NUMBER)
		{
			return 0.f;
		}
		return Def.HeightCm() / Speed;
	}

	float ClampCameraArmOutsideTower(
		const FOutpostLadderDef& Def,
		const FVector& ArmPivotWorld,
		const FVector& ArmDirectionWorld,
		float DesiredArmLength)
	{
		const float ClampedDesired = FMath::Max(0.f, DesiredArmLength);
		if (!Def.IsValid() || ClampedDesired <= KINDA_SMALL_NUMBER)
		{
			return ClampedDesired;
		}

		const FVector Dir = ArmDirectionWorld.GetSafeNormal();
		if (Dir.IsNearlyZero())
		{
			return ClampedDesired;
		}

		// Plane situated just in front of the ladder rungs; +ClimbForward points toward the ladder and tower.
		const FVector LadderPlaneOrigin = Def.BottomPoint + Def.ClimbForward * LadderPlaneForwardOffsetCm;
		const float PivotDepth = FVector::DotProduct(ArmPivotWorld - LadderPlaneOrigin, Def.ClimbForward);
		const float DirIntoTower = FVector::DotProduct(Dir, Def.ClimbForward);
		const float MaxAllowedDepth = -CameraOutsideClearanceCm;

		if (DirIntoTower <= KINDA_SMALL_NUMBER)
		{
			// Arm points parallel to or away from the tower: full arm length is outside.
			return ClampedDesired;
		}

		if (PivotDepth >= MaxAllowedDepth)
		{
			return 0.f;
		}

		const float MaxArmLength = (MaxAllowedDepth - PivotDepth) / DirIntoTower;
		return FMath::Clamp(MaxArmLength, 0.f, ClampedDesired);
	}
}

UOutpostLadderSubsystem* UOutpostLadderSubsystem::Find(const UObject* WorldContext)
{
	if (!WorldContext)
	{
		return nullptr;
	}
	UWorld* World = WorldContext->GetWorld();
	return World ? World->GetSubsystem<UOutpostLadderSubsystem>() : nullptr;
}

void UOutpostLadderSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
}

void UOutpostLadderSubsystem::Deinitialize()
{
	Ladders.Reset();
	Super::Deinitialize();
}

void UOutpostLadderSubsystem::LoadFromGraybox()
{
	Ladders.Reset();
	const UOutpostGrayboxData* Data = UOutpostGrayboxData::Find(GetWorld());
	if (!Data || !Data->IsLoaded())
	{
		return;
	}
	const TArray<FVector>& Points = Data->Outside().Ladder;
	if (Points.Num() < 2)
	{
		return;
	}
	// Support one or multiple [bottom, top] pairs in outside.ladder.
	const int32 PairCount = Points.Num() / 2;
	for (int32 i = 0; i < PairCount; ++i)
	{
		FOutpostLadderDef Def;
		if (OutpostLadderRules::BuildFromEndpoints(i, Points[i * 2], Points[i * 2 + 1], Def))
		{
			Ladders.Add(Def);
			UE_LOG(LogTemp, Display, TEXT("outpost: registered ladder %d from (%.0f, %.0f, %.0f) to (%.0f, %.0f, %.0f) (%.1f m, up %.1f s / down %.1f s)"),
				Def.LadderId,
				Def.BottomPoint.X, Def.BottomPoint.Y, Def.BottomPoint.Z,
				Def.TopPoint.X, Def.TopPoint.Y, Def.TopPoint.Z,
				Def.HeightCm() * 0.01f,
				OutpostLadderRules::ComputeClimbDurationSeconds(Def, true),
				OutpostLadderRules::ComputeClimbDurationSeconds(Def, false));
		}
	}
}

void UOutpostLadderSubsystem::ClearLadders()
{
	Ladders.Reset();
}

void UOutpostLadderSubsystem::SetLaddersForTests(const TArray<FOutpostLadderDef>& InLadders)
{
	Ladders = InLadders;
}

const FOutpostLadderDef* UOutpostLadderSubsystem::FindLadderById(int32 LadderId) const
{
	for (const FOutpostLadderDef& Def : Ladders)
	{
		if (Def.LadderId == LadderId)
		{
			return &Def;
		}
	}
	return nullptr;
}

const FOutpostLadderDef* UOutpostLadderSubsystem::FindNearestLadder(const FVector& ActorLocation, float MaxDistance2D) const
{
	const FOutpostLadderDef* Best = nullptr;
	float BestDistSq = FMath::Square(MaxDistance2D);
	for (const FOutpostLadderDef& Def : Ladders)
	{
		const float DistBottomSq = FVector::DistSquared2D(ActorLocation, Def.BottomPoint);
		const float DistTopSq = FVector::DistSquared2D(ActorLocation, Def.TopPoint);
		const float MinSq = FMath::Min(DistBottomSq, DistTopSq);
		if (MinSq <= BestDistSq)
		{
			BestDistSq = MinSq;
			Best = &Def;
		}
	}
	return Best;
}

const FOutpostLadderDef* UOutpostLadderSubsystem::FindBestMountLadder(
	const FVector& ActorLocation,
	float CapsuleHalfHeight,
	const FVector& ViewForward2D,
	float ForwardInput,
	bool bExplicitUse,
	bool bAllowAutoMount,
	EOutpostLadderEntrySide& OutSide) const
{
	OutSide = EOutpostLadderEntrySide::None;
	const FOutpostLadderDef* Best = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();
	for (const FOutpostLadderDef& Def : Ladders)
	{
		EOutpostLadderEntrySide CandidateSide = EOutpostLadderEntrySide::None;
		if (OutpostLadderRules::EvaluateMountCandidate(
			Def,
			ActorLocation,
			CapsuleHalfHeight,
			ViewForward2D,
			ForwardInput,
			bExplicitUse,
			bAllowAutoMount,
			CandidateSide))
		{
			const FVector Anchor = (CandidateSide == EOutpostLadderEntrySide::Top) ? Def.TopPoint : Def.BottomPoint;
			const float DistSq = FVector::DistSquared(ActorLocation, Anchor);
			if (DistSq < BestDistSq)
			{
				BestDistSq = DistSq;
				Best = &Def;
				OutSide = CandidateSide;
			}
		}
	}
	return Best;
}
