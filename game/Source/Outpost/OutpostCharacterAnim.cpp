#include "OutpostCharacterAnim.h"

#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"
#include "BoneContainer.h"
#include "BonePose.h"
#include "Camera/PlayerCameraManager.h"
#include "CollisionQueryParams.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/EngineTypes.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/CriticalSection.h"
#include "Misc/FileHelper.h"
#include "Misc/ScopeLock.h"
#include "OutpostCharacter.h"
#include "OutpostData.h"
#include "OutpostMovement.h"
#include "OutpostNpc.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	FCompactPoseBoneIndex CharAnim_FindCompactBone(const FCompactPose& Pose, FName BoneName)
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

	void CharAnim_RotateBoneChainCS(
		FCSPose<FCompactPose>& CSPose,
		FCompactPoseBoneIndex BoneIdx,
		const FVector& OldChildPos,
		const FVector& NewChildPos)
	{
		FTransform BoneCS = CSPose.GetComponentSpaceTransform(BoneIdx);
		const FVector BonePos = BoneCS.GetLocation();
		const FVector OldDir = (OldChildPos - BonePos).GetSafeNormal();
		const FVector NewDir = (NewChildPos - BonePos).GetSafeNormal();
		if (OldDir.IsNearlyZero() || NewDir.IsNearlyZero())
		{
			return;
		}
		const FQuat Delta = FQuat::FindBetweenNormals(OldDir, NewDir);
		BoneCS.SetRotation((Delta * BoneCS.GetRotation()).GetNormalized());
		CSPose.SetComponentSpaceTransform(BoneIdx, BoneCS);
	}

	void CharAnim_ApplyIncrementalQuatCS(FCSPose<FCompactPose>& CSPose, const FCompactPose& Pose, FName BoneName, const FQuat& StepDelta)
	{
		if (StepDelta.Equals(FQuat::Identity, 1e-6))
		{
			return;
		}
		const FCompactPoseBoneIndex Idx = CharAnim_FindCompactBone(Pose, BoneName);
		if (Idx == INDEX_NONE)
		{
			return;
		}
		FTransform CS = CSPose.GetComponentSpaceTransform(Idx);
		CS.SetRotation((StepDelta * CS.GetRotation()).GetNormalized());
		CSPose.SetComponentSpaceTransform(Idx, CS);
	}

	struct FCharAnimLongGunAimSolution
	{
		float ChestPitchDeg = -2.f;
		float ChestYawDeg = 46.f;
		float ChestRollDeg = 6.f;
		float ClavicleRYawDeg = 16.f;
		float ClavicleRPitchDeg = 6.f;
		float ClavicleRRollDeg = -6.f;
		float NeckPitchDeg = -6.f;
		float HeadRollDeg = 22.f;
		float ClavicleLYawDeg = 18.f;
		float ClavicleLPitchDeg = 0.f;
		float ClavicleLRollDeg = 0.f;
		float ForegripSlideXCm = 0.f;
		float StockVerticalOffsetCm = 0.f;
		float StockLateralOffsetCm = 0.f;
	};

	/** Prone lumbar arch blend weights along spine_01..spine_05 (pelvis/belly flat on Z=0, upper chest rises gently). */
	static constexpr float CharAnim_ProneSpineAlphas[5] = { 0.01f, 0.03f, 0.07f, 0.14f, 1.00f };

	/** Derives prone pelvis pitch from per-body pelvis vs lower-chest armor thickness so spine_02 clears ProneChestHeightCm. */
	float CharAnim_ComputePronePelvisPitchDeg(float PronePelvisHeightCm, float ProneChestHeightCm, float HeightScale)
	{
		const float Spine12LenCm = FMath::Max(1.0f, 19.0f * HeightScale);
		const float ExtraChestDzCm = ProneChestHeightCm - (PronePelvisHeightCm + 0.8f * HeightScale);
		const float Ratio = FMath::Clamp(ExtraChestDzCm / Spine12LenCm, -0.07f, 0.25f);
		return -88.0f + FMath::RadiansToDegrees(FMath::Asin(Ratio));
	}

	/**
	 * Exact 2-bone arm IK for Prone that chooses the elbow angle on the shoulder-to-hand circle so Elbow.Z
	 * rests at TargetElbowZ (floor contact for armored elbows) while flaring outward along OutwardHintDir.
	 * Preserves exact bone lengths and HandPos with 0 cm grip drift.
	 */
	bool CharAnim_SolveProneElbowOnFloorIk(
		const FVector& RootPos,
		float UpperLen,
		float LowerLen,
		const FVector& TargetPos,
		const FVector& OutwardHintDir,
		float TargetElbowZ,
		FVector& OutMidPos,
		FVector& OutEndPos)
	{
		if (UpperLen <= 1.f || LowerLen <= 1.f)
		{
			OutMidPos = RootPos;
			OutEndPos = TargetPos;
			return false;
		}
		const FVector ToTarget = TargetPos - RootPos;
		const float RawDist = static_cast<float>(ToTarget.Size());
		if (RawDist <= KINDA_SMALL_NUMBER)
		{
			OutMidPos = RootPos + OutwardHintDir.GetSafeNormal() * UpperLen;
			OutEndPos = RootPos;
			return false;
		}
		const float MinReach = FMath::Abs(UpperLen - LowerLen) + 1.5f;
		const float MaxReach = (UpperLen + LowerLen) * 0.996f;
		const float Dist = FMath::Clamp(RawDist, MinReach, MaxReach);
		const FVector Dir = ToTarget / RawDist;
		OutEndPos = RootPos + Dir * Dist;

		const float CosAngle = FMath::Clamp(
			(UpperLen * UpperLen + Dist * Dist - LowerLen * LowerLen) / (2.f * UpperLen * Dist),
			-1.f, 1.f);
		const float SinAngle = FMath::Sqrt(FMath::Max(0.f, 1.f - CosAngle * CosAngle));
		const FVector Center = RootPos + Dir * (UpperLen * CosAngle);
		const float Radius = UpperLen * SinAngle;

		// Orthonormal basis (UDown, UOut) in plane perpendicular to Dir:
		// UDown points maximally downward (-Z), UOut lies horizontal (UOut.Z == 0) toward OutwardHintDir.
		const FVector DownVec(0.0, 0.0, -1.0);
		FVector UDown = DownVec - Dir * FVector::DotProduct(DownVec, Dir);
		if (!UDown.Normalize())
		{
			UDown = OutwardHintDir.GetSafeNormal();
		}
		FVector UOut = FVector::CrossProduct(Dir, UDown).GetSafeNormal();
		if (FVector::DotProduct(UOut, OutwardHintDir) < 0.0)
		{
			UOut = -UOut;
		}

		float CosPhi = 0.7f;
		if (Radius > 1e-4f && FMath::Abs(UDown.Z) > 1e-4)
		{
			const float ReqCos = static_cast<float>((static_cast<double>(TargetElbowZ) - Center.Z) / (static_cast<double>(Radius) * UDown.Z));
			CosPhi = FMath::Clamp(ReqCos, -0.75f, 0.985f);
		}
		const float SinPhi = FMath::Sqrt(FMath::Max(0.f, 1.f - CosPhi * CosPhi));
		const FVector BendDir = (UDown * CosPhi + UOut * SinPhi).GetSafeNormal();
		OutMidPos = Center + BendDir * Radius;
		return true;
	}

	/**
	 * Rest-relative component-space delta quaternion laying foot_l (Sign=-1) or foot_r (Sign=+1) flat on the floor
	 * with toes pointing outward and inner boot edge resting on Z = 0, aligned to BodyYawDeg.
	 */
	FQuat CharAnim_MakeProneFootDeltaQuat(float Sign, float BodyYawDeg)
	{
		const double YawRad = FMath::DegreesToRadians(static_cast<double>(BodyYawDeg));
		const double C = FMath::Cos(YawRad);
		const double S = FMath::Sin(YawRad);
		const FVector BodyFwd(C, S, 0.0);
		const FVector BodyRight(-S, C, 0.0);
		const FVector ToesDir = (-BodyFwd * 0.30 + BodyRight * (static_cast<double>(Sign) * 0.95)).GetSafeNormal();
		const FVector ShinDir = (BodyFwd * 0.95 + BodyRight * (static_cast<double>(Sign) * 0.30)).GetSafeNormal();
		return FRotationMatrix::MakeFromXZ(ToesDir, ShinDir).ToQuat().GetNormalized();
	}

	float CharAnim_SoftBandSq(float Value, float ComfortLo, float ComfortHi)
	{
		if (Value < ComfortLo)
		{
			const float D = ComfortLo - Value;
			return D * D;
		}
		if (Value > ComfortHi)
		{
			const float D = Value - ComfortHi;
			return D * D;
		}
		return 0.f;
	}

	FCharAnimLongGunAimSolution CharAnim_SolveLongGunAimParams(
		float BaseChestPitchDeg,
		float HeightScale,
		const FVector& ShoulderRFromClavR,
		const FVector& EyeFromHead,
		const FTransform& StockLocal,
		const FTransform& ForegripLocal,
		const FVector& SightLocal,
		const FTransform& WeaponRLocalToHandR,
		const FTransform& PalmLLocalToHandL,
		float MaxForegripSlideRearCm,
		bool bUseSoftJointLimitPenalty,
		int32* OutEvalCount = nullptr)
	{
		int32 LocalEvalCount = 0;
		const FVector RestClavL(0.0, -6.0 * HeightScale, 6.0 * HeightScale);
		const FVector RestClavR(0.0, 6.0 * HeightScale, 6.0 * HeightScale);
		const FVector RestUALFromClav(0.0, -16.0 * HeightScale, -4.0 * HeightScale);
		const FVector RestUARFromClav(0.0, 16.0 * HeightScale, -4.0 * HeightScale);
		const FVector RestNeck1FromS5(0.0, 0.0, 11.0 * HeightScale);
		const FVector RestNeck2FromN1(0.0, 0.0, 4.0 * HeightScale);
		const FVector RestHeadFromN2(0.0, 0.0, 4.0 * HeightScale);
		const float ArmTotal = OutpostCharacterAnimRules::ArmTotalReachCm * HeightScale;
		const float SoftArmLimit = ArmTotal * 0.955f;
		const FTransform WeaponRInv = WeaponRLocalToHandR.Inverse();
		const FTransform PalmLInv = PalmLLocalToHandL.Inverse();
		const float ClampedMaxSlide = FMath::Clamp(MaxForegripSlideRearCm, 0.f, OutpostCharacterAnimRules::MaxAimForegripSlideRearCm);

		// 9 bounded anatomical variables:
		// [0] ChestYaw [0..48] (squared-up to bladed; keeps Neck+Head yaw vs Spine05 <= 50 deg),
		// [1] ChestRoll [-6..12],
		// [2] ClavRYaw [-20..20] (protraction to retraction), [3] ClavRPitch [0..10], [4] ClavRRoll [-10..8],
		// [5] NeckPitch [-20..12], [6] HeadRoll [0..25] (strictly <= 25 deg),
		// [7] ClavLYaw [0..22] (protraction keeping left arm >= 4% reserve),
		// [8] ForegripSlideX [-ClampedMaxSlide..0] (per-weapon rearward forend limit: 10 cm Rifle/Patience, 6 cm Shotgun).
		static constexpr int32 NumVars = 9;
		const float Lo[NumVars] = { 0.f, -6.f, -20.f, 0.f, -10.f, -20.f, 0.f, 0.f, -ClampedMaxSlide };
		static constexpr float Hi[NumVars] = { 48.f, 12.f, 20.f, 10.f, 8.f, 12.f, 25.f, 22.f, 0.f };
		static constexpr int32 NumSeeds = 5;
		const float Seeds[NumSeeds][NumVars] = {
			{  4.f, 4.f, -16.f, 4.f, -4.f, -8.f, 16.f, 12.f, -ClampedMaxSlide },        // Squared-up tactical armor stance
			{ 22.f, 4.f, -16.f, 4.f, -4.f, -6.f, 16.f, 12.f, -ClampedMaxSlide },        // Half-bladed + protracted shoulder
			{ 36.f, 6.f, -18.f, 4.f, -4.f, -6.f, 20.f, 16.f, -ClampedMaxSlide },        // Three-quarter bladed + slide
			{ 24.f, 4.f,   0.f, 4.f, -4.f, -6.f, 14.f, 10.f, -ClampedMaxSlide * 0.5f }, // Moderate neutral shoulder
			{ 46.f, 6.f,  16.f, 6.f, -6.f, -6.f, 18.f, 14.f,  0.f },                    // Classic bladed + retracted shoulder
		};

		auto EvalObjective = [&](const float V[NumVars]) -> float
		{
			++LocalEvalCount;
			const FQuat QChest = FRotator(BaseChestPitchDeg, V[0], V[1]).Quaternion().GetNormalized();
			const FQuat QClavR = (QChest * FRotator(V[3], V[2], V[4]).Quaternion()).GetNormalized();
			const FQuat QClavL = (QChest * FRotator(0.f, V[7], 0.f).Quaternion()).GetNormalized();

			const FVector ClavRPos = QChest.RotateVector(RestClavR);
			const FVector ClavLPos = QChest.RotateVector(RestClavL);
			const FVector ShR = ClavRPos + QClavR.RotateVector(ShoulderRFromClavR);
			const FVector UAR = ClavRPos + QClavR.RotateVector(RestUARFromClav);
			const FVector UAL = ClavLPos + QClavL.RotateVector(RestUALFromClav);

			// Weapon upright along +X in Aim Frame with Stock exactly at ShR.
			const FTransform Gun(FQuat::Identity, ShR - StockLocal.GetLocation(), FVector::OneVector);
			const FVector Sight = Gun.GetLocation() + SightLocal;

			const FVector N1Pos = QChest.RotateVector(RestNeck1FromS5);
			const FQuat QN1 = FRotator(V[5] * 0.5f, 0.f, V[6] * 0.5f).Quaternion().GetNormalized();
			const FQuat QN2 = FRotator(V[5], 0.f, V[6]).Quaternion().GetNormalized();
			const FVector N2Pos = N1Pos + QN1.RotateVector(RestNeck2FromN1);
			const FVector HeadPos = N2Pos + QN2.RotateVector(RestHeadFromN2);
			const FQuat QHead = FRotator(0.f, 0.f, V[6]).Quaternion().GetNormalized();
			const FVector Eye = HeadPos + QHead.RotateVector(EyeFromHead);

			FTransform SlidForegrip = ForegripLocal;
			SlidForegrip.AddToTranslation(FVector(static_cast<double>(V[8]), 0.0, 0.0));
			const FTransform HandL = PalmLInv * (SlidForegrip * Gun);
			const FTransform HandR = WeaponRInv * Gun;
			const float DistL = static_cast<float>(FVector::Dist(HandL.GetLocation(), UAL));
			const float DistR = static_cast<float>(FVector::Dist(HandR.GetLocation(), UAR));

			const float DY = static_cast<float>(Eye.Y - Sight.Y);
			const float DZ = static_cast<float>(Eye.Z - Sight.Z);
			const float DX = static_cast<float>(Eye.X - Sight.X);

			float Penalty = 0.f;
			if (DistL > SoftArmLimit)
			{
				const float Ex = DistL - SoftArmLimit;
				Penalty += 600.f * Ex * Ex;
			}
			if (DistR > SoftArmLimit)
			{
				const float Ex = DistR - SoftArmLimit;
				Penalty += 600.f * Ex * Ex;
			}
			if (DX > -1.0f)
			{
				const float Ex = DX + 1.0f;
				Penalty += 30.f * Ex * Ex;
			}
			const float Reg = 0.004f * (V[1] * V[1] + V[3] * V[3] + V[4] * V[4] + 0.2f * V[5] * V[5] + 0.05f * V[7] * V[7] + 0.04f * V[8] * V[8]);
			if (!bUseSoftJointLimitPenalty)
			{
				return DY * DY + 10.f * DZ * DZ + Penalty + Reg;
			}

			// Natural posture objective: accepts up to ~1.5-2.0 cm lateral offset to keep head roll & clavicles off hard stops,
			// while enforcing <= 1.5 cm vertical alignment via a steep wall above 1.15 cm.
			const float LatTerm = 0.25f * DY * DY + 1.0f * CharAnim_SoftBandSq(DY, -1.5f, 1.5f);
			const float VertTerm = 2.0f * DZ * DZ + 80.0f * CharAnim_SoftBandSq(DZ, -1.15f, 1.15f);
			const float LimitPenalty =
				0.12f * CharAnim_SoftBandSq(V[6], 0.f, 14.f)       // HeadRoll comfort <= 14 deg (hard 25)
				+ 0.10f * CharAnim_SoftBandSq(V[7], 0.f, 12.f)     // ClavicleLYaw comfort <= 12 deg (hard 22)
				+ 0.04f * CharAnim_SoftBandSq(V[2], -14.f, 14.f)   // ClavicleRYaw comfort [-14..+14] (hard +-20)
				+ 0.04f * CharAnim_SoftBandSq(V[1], -4.f, 7.f)     // ChestRoll comfort [-4..+7] (hard -6..+12)
				+ 0.03f * CharAnim_SoftBandSq(V[3], 0.f, 7.f)      // ClavicleRPitch comfort [0..7] (hard 10)
				+ 0.03f * CharAnim_SoftBandSq(V[4], -7.f, 5.f)     // ClavicleRRoll comfort [-7..+5] (hard -10..+8)
				+ 0.02f * CharAnim_SoftBandSq(V[5], -14.f, 8.f);   // NeckPitch comfort [-14..+8] (hard -20..+12)
			return LatTerm + VertTerm + LimitPenalty + Penalty + Reg;
		};

		// Deterministic multi-start diagonal-Newton coordinate descent (5 seeds x 14 iterations, global best).
		float BestObj = BIG_NUMBER;
		float BestX[NumVars] = {};
		constexpr float Eps = 0.05f;
		for (int32 SeedIdx = 0; SeedIdx < NumSeeds; ++SeedIdx)
		{
			float X[NumVars];
			for (int32 k = 0; k < NumVars; ++k)
			{
				X[k] = Seeds[SeedIdx][k];
			}

			for (int32 Iter = 0; Iter < 14; ++Iter)
			{
				for (int32 i = 0; i < NumVars; ++i)
				{
					const float F0 = EvalObjective(X);
					float XP[NumVars];
					float XM[NumVars];
					for (int32 k = 0; k < NumVars; ++k)
					{
						XP[k] = X[k];
						XM[k] = X[k];
					}
					XP[i] = FMath::Min(Hi[i], X[i] + Eps);
					XM[i] = FMath::Max(Lo[i], X[i] - Eps);
					const float HP = XP[i] - X[i];
					const float HM = X[i] - XM[i];
					if (HP + HM < 1e-6f)
					{
						continue;
					}
					const float FP = EvalObjective(XP);
					const float FM = EvalObjective(XM);
					float G = 0.f;
					float H2 = 0.f;
					if (HP > 1e-5f && HM > 1e-5f)
					{
						G = (FP - FM) / (HP + HM);
						H2 = (FP - 2.f * F0 + FM) / (Eps * Eps);
					}
					else
					{
						G = (HP > HM) ? ((FP - F0) / HP) : ((F0 - FM) / HM);
					}
					const float Denom = FMath::Max(0.5f, H2 + 0.25f);
					const float Delta = FMath::Clamp(-G / Denom, -6.f, 6.f);

					float Cand[NumVars];
					for (int32 k = 0; k < NumVars; ++k)
					{
						Cand[k] = X[k];
					}
					Cand[i] = FMath::Clamp(X[i] + Delta, Lo[i], Hi[i]);
					if (EvalObjective(Cand) < F0)
					{
						X[i] = Cand[i];
					}
					else
					{
						Cand[i] = FMath::Clamp(X[i] + Delta * 0.35f, Lo[i], Hi[i]);
						if (EvalObjective(Cand) < F0)
						{
							X[i] = Cand[i];
						}
					}
				}
			}

			const float EndObj = EvalObjective(X);
			if (EndObj < BestObj)
			{
				BestObj = EndObj;
				for (int32 k = 0; k < NumVars; ++k)
				{
					BestX[k] = X[k];
				}
			}
		}

		if (OutEvalCount)
		{
			*OutEvalCount += LocalEvalCount;
		}

		FCharAnimLongGunAimSolution Sol;
		Sol.ChestPitchDeg = BaseChestPitchDeg;
		Sol.ChestYawDeg = BestX[0];
		Sol.ChestRollDeg = BestX[1];
		Sol.ClavicleRYawDeg = BestX[2];
		Sol.ClavicleRPitchDeg = BestX[3];
		Sol.ClavicleRRollDeg = BestX[4];
		Sol.NeckPitchDeg = BestX[5];
		Sol.HeadRollDeg = BestX[6];
		Sol.ClavicleLYawDeg = BestX[7];
		Sol.ClavicleLPitchDeg = 0.f;
		Sol.ClavicleLRollDeg = 0.f;
		Sol.ForegripSlideXCm = BestX[8];
		Sol.StockVerticalOffsetCm = 0.f;
		Sol.StockLateralOffsetCm = 0.f;
		return Sol;
	}

	/**
	 * Dedicated Round 7 prone long-gun aiming solver: uses per-body armor thicknesses (PronePelvisHeightCm,
	 * ProneChestHeightCm, ProneElbowHeightCm) with exact 5-bone spine FK to compute Spine05.Z, prioritizing ground
	 * contact for BOTH elbows (TargetElbowZ = ProneElbowHeightCm, 8.5 cm for A01) while keeping sight/stock errors
	 * strictly within <= 4 cm (<= 3.9 cm 2D stock pocket radius), >= 4% left arm reserve, HeadRoll <= 25 deg,
	 * NeckHeadYaw <= 50 deg. Integrated directly with FCharAnimAimLutCache (0 evals/frame on hit).
	 */
	FCharAnimLongGunAimSolution CharAnim_SolveProneLongGunAimParams(
		float HeightScale,
		float PronePelvisHeightCm,
		float ProneChestHeightCm,
		float ProneElbowHeightCm,
		const FVector& ShoulderRFromClavR,
		const FVector& EyeFromHead,
		const FTransform& StockLocal,
		const FTransform& ForegripLocal,
		const FVector& SightLocal,
		const FTransform& WeaponRLocalToHandR,
		const FTransform& PalmLLocalToHandL,
		float MaxForegripSlideRearCm,
		int32* OutEvalCount = nullptr)
	{
		int32 LocalEvalCount = 0;
		const FVector RestClavL(0.0, -6.0 * HeightScale, 6.0 * HeightScale);
		const FVector RestClavR(0.0, 6.0 * HeightScale, 6.0 * HeightScale);
		const FVector RestUALFromClav(0.0, -16.0 * HeightScale, -4.0 * HeightScale);
		const FVector RestUARFromClav(0.0, 16.0 * HeightScale, -4.0 * HeightScale);
		const FVector RestNeck1FromS5(0.0, 0.0, 11.0 * HeightScale);
		const FVector RestNeck2FromN1(0.0, 0.0, 4.0 * HeightScale);
		const FVector RestHeadFromN2(0.0, 0.0, 4.0 * HeightScale);
		const FVector SpineOffsets[5] = {
			FVector(0.0, 0.0, 8.0 * HeightScale),
			FVector(0.0, 0.0, 11.0 * HeightScale),
			FVector(0.0, 0.0, 10.0 * HeightScale),
			FVector(0.0, 0.0, 11.0 * HeightScale),
			FVector(0.0, 0.0, 10.0 * HeightScale),
		};
		const float ArmUpper = OutpostCharacterAnimRules::ArmUpperLengthCm * HeightScale;
		const float ArmLower = OutpostCharacterAnimRules::ArmLowerLengthCm * HeightScale;
		const float ArmTotal = ArmUpper + ArmLower;
		const float SoftArmLimit = ArmTotal * 0.952f;
		const float PronePelvisPitchDeg = CharAnim_ComputePronePelvisPitchDeg(PronePelvisHeightCm, ProneChestHeightCm, HeightScale);
		const FQuat RefQPelvis = FRotator(PronePelvisPitchDeg, 14.0f, 0.0f).Quaternion().GetNormalized();
		const float TargetElbowZ = ProneElbowHeightCm;
		const FTransform WeaponRInv = WeaponRLocalToHandR.Inverse();
		const FTransform PalmLInv = PalmLLocalToHandL.Inverse();
		const float ClampedMaxSlide = FMath::Clamp(MaxForegripSlideRearCm, 0.f, OutpostCharacterAnimRules::MaxAimForegripSlideRearCm);

		// 14 bounded anatomical variables for grounded prone aiming:
		// [0] ChestPitch [-14..-4], [1] ChestYaw [22..48], [2] ChestRoll [-12..12],
		// [3] ClavRYaw [-24..18], [4] ClavRPitch [-18..22], [5] ClavRRoll [-14..20],
		// [6] NeckPitch [-42..6], [7] HeadRoll [0..25],
		// [8] ClavLYaw [0..42], [9] ClavLPitch [-22..22], [10] ClavLRoll [-26..10],
		// [11] ForegripSlideX [-ClampedMaxSlide..0],
		// [12] StockVerticalOffset [-3.9..+3.9], [13] StockLateralOffset [-3.5..0.0] (clamped to 2D radius <= 3.90 cm < 4.0 cm).
		static constexpr int32 NumVars = 14;
		const float Lo[NumVars] = { -14.f, 22.f, -12.f, -24.f, -18.f, -14.f, -42.f,  0.f,  0.f, -22.f, -26.f, -ClampedMaxSlide, -3.9f, -3.5f };
		static constexpr float Hi[NumVars] = { -4.f, 48.f,  12.f,  18.f,  22.f,  20.f,   6.f, 25.f, 42.f,  22.f,  10.f,  0.f, 3.9f,  0.0f };
		static constexpr int32 NumSeeds = 4;
		const float Seeds[NumSeeds][NumVars] = {
			{  -8.f, 46.f, -4.f, -12.f,  10.f,  8.f, -30.f, 22.f, 38.f,  4.f, -22.f, -ClampedMaxSlide, -3.0f, -2.4f },
			{  -6.f, 48.f,  8.f,  -8.f,  20.f,  4.f, -32.f, 25.f, 40.f, 12.f, -24.f, -ClampedMaxSlide, -3.0f, -2.5f },
			{  -6.f, 48.f, 12.f, -10.f,  22.f,  4.f, -28.f, 25.f, 40.f, 14.f, -24.f, -ClampedMaxSlide, -2.6f, -2.9f },
			{ -12.f, 44.f, -8.f, -16.f, -12.f, 16.f, -38.f, 25.f, 40.f,  6.f, -24.f, -ClampedMaxSlide, -3.2f, -2.2f },
		};

		auto EvalObjective = [&](const float V[NumVars]) -> float
		{
			++LocalEvalCount;
			const FQuat QChest = FRotator(V[0], V[1], V[2]).Quaternion().GetNormalized();
			const FQuat QClavR = (QChest * FRotator(V[4], V[3], V[5]).Quaternion()).GetNormalized();
			const FQuat QClavL = (QChest * FRotator(V[9], V[8], V[10]).Quaternion()).GetNormalized();

			FVector S5Pos(0.0, 0.0, static_cast<double>(PronePelvisHeightCm));
			FQuat CurQ = RefQPelvis;
			for (int32 s = 0; s < 5; ++s)
			{
				S5Pos += CurQ.RotateVector(SpineOffsets[s]);
				CurQ = FQuat::Slerp(RefQPelvis, QChest, CharAnim_ProneSpineAlphas[s]).GetNormalized();
			}
			const FVector ClavLPos = S5Pos + QChest.RotateVector(RestClavL);
			const FVector ClavRPos = S5Pos + QChest.RotateVector(RestClavR);
			const FVector UAL = ClavLPos + QClavL.RotateVector(RestUALFromClav);
			const FVector UAR = ClavRPos + QClavR.RotateVector(RestUARFromClav);
			const FVector ShR = ClavRPos + QClavR.RotateVector(ShoulderRFromClavR);

			float StY = V[13];
			float StZ = V[12];
			const float StR = FMath::Sqrt(StY * StY + StZ * StZ);
			if (StR > 3.90f)
			{
				const float Sc = 3.90f / StR;
				StY *= Sc;
				StZ *= Sc;
			}
			const FVector StockTarget(ShR.X, ShR.Y + static_cast<double>(StY), ShR.Z + static_cast<double>(StZ));
			const FTransform Gun(FQuat::Identity, StockTarget - StockLocal.GetLocation(), FVector::OneVector);
			const FVector Sight = Gun.GetLocation() + SightLocal;

			const FVector N1Pos = S5Pos + QChest.RotateVector(RestNeck1FromS5);
			const FQuat QN1 = FRotator(V[6] * 0.65f, 0.f, V[7] * 0.5f).Quaternion().GetNormalized();
			const FQuat QN2 = FRotator(V[6], 0.f, V[7]).Quaternion().GetNormalized();
			const FVector N2Pos = N1Pos + QN1.RotateVector(RestNeck2FromN1);
			const FVector HeadPos = N2Pos + QN2.RotateVector(RestHeadFromN2);
			const FQuat QHead = FRotator(0.f, 0.f, V[7]).Quaternion().GetNormalized();
			const FVector Eye = HeadPos + QHead.RotateVector(EyeFromHead);

			FTransform SlidForegrip = ForegripLocal;
			SlidForegrip.AddToTranslation(FVector(static_cast<double>(V[11]), 0.0, 0.0));
			const FTransform HandL = PalmLInv * (SlidForegrip * Gun);
			const FTransform HandR = WeaponRInv * Gun;
			const float DistL = static_cast<float>(FVector::Dist(HandL.GetLocation(), UAL));
			const float DistR = static_cast<float>(FVector::Dist(HandR.GetLocation(), UAR));

			FVector ElbL, ElbR, EndL, EndR;
			CharAnim_SolveProneElbowOnFloorIk(UAL, ArmUpper, ArmLower, HandL.GetLocation(), FVector(0.0, -1.0, 0.0), TargetElbowZ, ElbL, EndL);
			CharAnim_SolveProneElbowOnFloorIk(UAR, ArmUpper, ArmLower, HandR.GetLocation(), FVector(0.0,  1.0, 0.0), TargetElbowZ, ElbR, EndR);

			const float DY = static_cast<float>(Eye.Y - Sight.Y);
			const float DZ = static_cast<float>(Eye.Z - Sight.Z);
			const float DX = static_cast<float>(Eye.X - Sight.X);

			float Penalty = 0.f;
			if (DistL > SoftArmLimit)
			{
				const float Ex = DistL - SoftArmLimit;
				Penalty += 1200.f * Ex * Ex;
			}
			if (DistR > SoftArmLimit)
			{
				const float Ex = DistR - SoftArmLimit;
				Penalty += 1200.f * Ex * Ex;
			}
			if (DX > -1.0f)
			{
				const float Ex = DX + 1.0f;
				Penalty += 30.f * Ex * Ex;
			}
			const FRotator HeadVsChest = (QChest.Inverse() * QHead).GetNormalized().Rotator();
			const float NeckYawDeg = static_cast<float>(FMath::Abs(FRotator::NormalizeAxis(HeadVsChest.Yaw)));
			if (NeckYawDeg > 48.0f)
			{
				const float Ex = NeckYawDeg - 48.0f;
				Penalty += 1200.f * Ex * Ex;
			}
			if (StR > 3.90f)
			{
				const float Ex = StR - 3.90f;
				Penalty += 200.f * Ex * Ex;
			}
			const float ElErr = FMath::Max(0.f, static_cast<float>(ElbL.Z) - (TargetElbowZ + 0.05f));
			const float ErErr = FMath::Max(0.f, static_cast<float>(ElbR.Z) - (TargetElbowZ + 0.05f));
			Penalty += 350.f * (ElErr * ElErr + ErErr * ErErr);

			const float LatTerm = 0.35f * DY * DY + 3000.f * CharAnim_SoftBandSq(DY, -3.55f, 3.55f);
			const float VertTerm = 0.45f * DZ * DZ + 3000.f * CharAnim_SoftBandSq(DZ, -3.55f, 3.55f);
			const float Reg = 0.004f * ((V[0] + 8.f) * (V[0] + 8.f) + V[2] * V[2] + V[3] * V[3]
				+ 0.4f * V[4] * V[4] + 0.4f * V[5] * V[5] + 0.05f * V[6] * V[6]
				+ 0.04f * V[9] * V[9] + 0.04f * V[10] * V[10] + 0.06f * (V[12] * V[12] + V[13] * V[13]));
			return LatTerm + VertTerm + Penalty + Reg;
		};

		float BestObj = BIG_NUMBER;
		float BestX[NumVars] = {};
		constexpr float Eps = 0.05f;
		for (int32 SeedIdx = 0; SeedIdx < NumSeeds; ++SeedIdx)
		{
			float X[NumVars];
			for (int32 k = 0; k < NumVars; ++k)
			{
				X[k] = Seeds[SeedIdx][k];
			}
			for (int32 Iter = 0; Iter < 18; ++Iter)
			{
				for (int32 i = 0; i < NumVars; ++i)
				{
					const float F0 = EvalObjective(X);
					float XP[NumVars];
					float XM[NumVars];
					for (int32 k = 0; k < NumVars; ++k)
					{
						XP[k] = X[k];
						XM[k] = X[k];
					}
					XP[i] = FMath::Min(Hi[i], X[i] + Eps);
					XM[i] = FMath::Max(Lo[i], X[i] - Eps);
					const float HP = XP[i] - X[i];
					const float HM = X[i] - XM[i];
					if (HP + HM < 1e-6f)
					{
						continue;
					}
					const float FP = EvalObjective(XP);
					const float FM = EvalObjective(XM);
					float G = 0.f;
					float H2 = 0.f;
					if (HP > 1e-5f && HM > 1e-5f)
					{
						G = (FP - FM) / (HP + HM);
						H2 = (FP - 2.f * F0 + FM) / (Eps * Eps);
					}
					else
					{
						G = (HP > HM) ? ((FP - F0) / HP) : ((F0 - FM) / HM);
					}
					const float Denom = FMath::Max(0.5f, H2 + 0.25f);
					const float Delta = FMath::Clamp(-G / Denom, -6.f, 6.f);

					float Cand[NumVars];
					for (int32 k = 0; k < NumVars; ++k)
					{
						Cand[k] = X[k];
					}
					Cand[i] = FMath::Clamp(X[i] + Delta, Lo[i], Hi[i]);
					if (EvalObjective(Cand) < F0)
					{
						X[i] = Cand[i];
					}
					else
					{
						Cand[i] = FMath::Clamp(X[i] + Delta * 0.35f, Lo[i], Hi[i]);
						if (EvalObjective(Cand) < F0)
						{
							X[i] = Cand[i];
						}
					}
				}
			}
			const float EndObj = EvalObjective(X);
			if (EndObj < BestObj)
			{
				BestObj = EndObj;
				for (int32 k = 0; k < NumVars; ++k)
				{
					BestX[k] = X[k];
				}
			}
		}

		if (OutEvalCount)
		{
			*OutEvalCount += LocalEvalCount;
		}

		float OutStY = BestX[13];
		float OutStZ = BestX[12];
		const float OutStR = FMath::Sqrt(OutStY * OutStY + OutStZ * OutStZ);
		if (OutStR > 3.90f)
		{
			const float Sc = 3.90f / OutStR;
			OutStY *= Sc;
			OutStZ *= Sc;
		}

		FCharAnimLongGunAimSolution Sol;
		Sol.ChestPitchDeg = BestX[0];
		Sol.ChestYawDeg = BestX[1];
		Sol.ChestRollDeg = BestX[2];
		Sol.ClavicleRYawDeg = BestX[3];
		Sol.ClavicleRPitchDeg = BestX[4];
		Sol.ClavicleRRollDeg = BestX[5];
		Sol.NeckPitchDeg = BestX[6];
		Sol.HeadRollDeg = BestX[7];
		Sol.ClavicleLYawDeg = BestX[8];
		Sol.ClavicleLPitchDeg = BestX[9];
		Sol.ClavicleLRollDeg = BestX[10];
		Sol.ForegripSlideXCm = BestX[11];
		Sol.StockVerticalOffsetCm = OutStZ;
		Sol.StockLateralOffsetCm = OutStY;
		return Sol;
	}

	/**
	 * Precomputed pitch lookup table [-60 deg .. +60 deg] (25 samples, 5 deg spacing) for one
	 * (weapon static sockets, body metrics, stance base pitch, hand reference sockets) configuration.
	 * Moving foregrip (pump/bolt travel) and recoil stay strictly outside this table.
	 */
	struct FCharAnimAimPitchLut
	{
		static constexpr float PitchMinDeg = -60.f;
		static constexpr float PitchMaxDeg = 60.f;
		static constexpr float PitchStepDeg = 5.f;
		static constexpr int32 NumSamples = 25;

		FCharAnimLongGunAimSolution Samples[NumSamples];

		FCharAnimLongGunAimSolution Sample(float AimPitchDeg) const
		{
			const float ClampedPitch = FMath::Clamp(AimPitchDeg, PitchMinDeg, PitchMaxDeg);
			const float GridPos = (ClampedPitch - PitchMinDeg) / PitchStepDeg;
			const int32 Idx0 = FMath::Clamp(FMath::FloorToInt(GridPos), 0, NumSamples - 1);
			const int32 Idx1 = FMath::Min(NumSamples - 1, Idx0 + 1);
			const float Alpha = FMath::Clamp(GridPos - static_cast<float>(Idx0), 0.f, 1.f);
			const FCharAnimLongGunAimSolution& A = Samples[Idx0];
			const FCharAnimLongGunAimSolution& B = Samples[Idx1];

			FCharAnimLongGunAimSolution Out;
			Out.ChestPitchDeg = FMath::Lerp(A.ChestPitchDeg, B.ChestPitchDeg, Alpha);
			Out.ChestYawDeg = FMath::Lerp(A.ChestYawDeg, B.ChestYawDeg, Alpha);
			Out.ChestRollDeg = FMath::Lerp(A.ChestRollDeg, B.ChestRollDeg, Alpha);
			Out.ClavicleRYawDeg = FMath::Lerp(A.ClavicleRYawDeg, B.ClavicleRYawDeg, Alpha);
			Out.ClavicleRPitchDeg = FMath::Lerp(A.ClavicleRPitchDeg, B.ClavicleRPitchDeg, Alpha);
			Out.ClavicleRRollDeg = FMath::Lerp(A.ClavicleRRollDeg, B.ClavicleRRollDeg, Alpha);
			Out.NeckPitchDeg = FMath::Lerp(A.NeckPitchDeg, B.NeckPitchDeg, Alpha);
			Out.HeadRollDeg = FMath::Lerp(A.HeadRollDeg, B.HeadRollDeg, Alpha);
			Out.ClavicleLYawDeg = FMath::Lerp(A.ClavicleLYawDeg, B.ClavicleLYawDeg, Alpha);
			Out.ClavicleLPitchDeg = FMath::Lerp(A.ClavicleLPitchDeg, B.ClavicleLPitchDeg, Alpha);
			Out.ClavicleLRollDeg = FMath::Lerp(A.ClavicleLRollDeg, B.ClavicleLRollDeg, Alpha);
			Out.ForegripSlideXCm = FMath::Lerp(A.ForegripSlideXCm, B.ForegripSlideXCm, Alpha);
			Out.StockVerticalOffsetCm = FMath::Lerp(A.StockVerticalOffsetCm, B.StockVerticalOffsetCm, Alpha);
			Out.StockLateralOffsetCm = FMath::Lerp(A.StockLateralOffsetCm, B.StockLateralOffsetCm, Alpha);
			return Out;
		}
	};

	struct FCharAnimAimLutKey
	{
		static constexpr int32 NumWords = 41;
		int32 Words[NumWords] = {};

		static FCharAnimAimLutKey Build(
			float BaseChestPitchDeg,
			float HeightScale,
			float PronePelvisHeightCm,
			float ProneChestHeightCm,
			float ProneElbowHeightCm,
			const FVector& ShoulderRFromClavR,
			const FVector& EyeFromHead,
			const FTransform& StockLocal,
			const FTransform& StaticForegripLocal,
			const FVector& SightLocal,
			const FTransform& WeaponRLocalToHandR,
			const FTransform& PalmLLocalToHandL,
			float MaxForegripSlideRearCm,
			bool bUseSoftJointLimitPenalty,
			bool bProne)
		{
			FCharAnimAimLutKey Key;
			int32 Idx = 0;
			auto PushInt = [&](double Val, double Scale)
			{
				Key.Words[Idx++] = static_cast<int32>(FMath::RoundToInt(Val * Scale));
			};
			auto PushVec = [&](const FVector& V)
			{
				PushInt(V.X, 1000.0);
				PushInt(V.Y, 1000.0);
				PushInt(V.Z, 1000.0);
			};
			auto PushQuat = [&](const FQuat& RawQ)
			{
				FQuat Q = RawQ.GetNormalized();
				if (Q.W < 0.0)
				{
					Q = FQuat(-Q.X, -Q.Y, -Q.Z, -Q.W);
				}
				PushInt(Q.X, 100000.0);
				PushInt(Q.Y, 100000.0);
				PushInt(Q.Z, 100000.0);
				PushInt(Q.W, 100000.0);
			};

			PushInt(static_cast<double>(BaseChestPitchDeg), 100.0);
			PushInt(static_cast<double>(HeightScale), 10000.0);
			PushInt(bProne ? static_cast<double>(PronePelvisHeightCm) : 0.0, 1000.0);
			PushInt(bProne ? static_cast<double>(ProneChestHeightCm) : 0.0, 1000.0);
			PushInt(bProne ? static_cast<double>(ProneElbowHeightCm) : 0.0, 1000.0);
			PushVec(ShoulderRFromClavR);
			PushVec(EyeFromHead);
			PushVec(StockLocal.GetLocation());
			PushVec(StaticForegripLocal.GetLocation());
			PushQuat(StaticForegripLocal.GetRotation());
			PushVec(SightLocal);
			PushVec(WeaponRLocalToHandR.GetLocation());
			PushQuat(WeaponRLocalToHandR.GetRotation());
			PushVec(PalmLLocalToHandL.GetLocation());
			PushQuat(PalmLLocalToHandL.GetRotation());
			PushInt(static_cast<double>(MaxForegripSlideRearCm), 1000.0);
			Key.Words[Idx++] = bUseSoftJointLimitPenalty ? 1 : 0;
			Key.Words[Idx++] = bProne ? 1 : 0;
			check(Idx == NumWords);
			return Key;
		}

		bool operator==(const FCharAnimAimLutKey& Other) const
		{
			return FMemory::Memcmp(Words, Other.Words, sizeof(Words)) == 0;
		}
	};

	uint32 GetTypeHash(const FCharAnimAimLutKey& Key)
	{
		return FCrc::MemCrc32(Key.Words, sizeof(Key.Words), 0);
	}

	struct FCharAnimAimLutCache
	{
		static constexpr int32 MaxCachedTables = 128;

		FCriticalSection Mutex;
		TMap<FCharAnimAimLutKey, TSharedPtr<const FCharAnimAimPitchLut, ESPMode::ThreadSafe>> Tables;
		int64 CacheHits = 0;
		int64 CacheMisses = 0;

		static FCharAnimAimLutCache& Get()
		{
			static FCharAnimAimLutCache Instance;
			return Instance;
		}

		FCharAnimLongGunAimSolution LookupOrBuildAndSample(
			float AimPitchDeg,
			float BaseChestPitchDeg,
			float HeightScale,
			float PronePelvisHeightCm,
			float ProneChestHeightCm,
			float ProneElbowHeightCm,
			const FVector& ShoulderRFromClavR,
			const FVector& EyeFromHead,
			const FTransform& StockLocal,
			const FTransform& StaticForegripLocal,
			const FVector& SightLocal,
			const FTransform& WeaponRLocalToHandR,
			const FTransform& PalmLLocalToHandL,
			float MaxForegripSlideRearCm,
			bool bUseSoftJointLimitPenalty,
			bool bProne,
			int32* OutEvalCount)
		{
			const FCharAnimAimLutKey Key = FCharAnimAimLutKey::Build(
				BaseChestPitchDeg,
				HeightScale,
				PronePelvisHeightCm,
				ProneChestHeightCm,
				ProneElbowHeightCm,
				ShoulderRFromClavR,
				EyeFromHead,
				StockLocal,
				StaticForegripLocal,
				SightLocal,
				WeaponRLocalToHandR,
				PalmLLocalToHandL,
				MaxForegripSlideRearCm,
				bUseSoftJointLimitPenalty,
				bProne);

			TSharedPtr<const FCharAnimAimPitchLut, ESPMode::ThreadSafe> Table;
			{
				FScopeLock Lock(&Mutex);
				if (const TSharedPtr<const FCharAnimAimPitchLut, ESPMode::ThreadSafe>* Found = Tables.Find(Key))
				{
					Table = *Found;
					++CacheHits;
				}
			}

			if (!Table.IsValid())
			{
				// Build table outside the lock so concurrent AnimWorker threads never block each other.
				TSharedRef<FCharAnimAimPitchLut, ESPMode::ThreadSafe> Built = MakeShared<FCharAnimAimPitchLut, ESPMode::ThreadSafe>();
				const FCharAnimLongGunAimSolution BaseSol = bProne
					? CharAnim_SolveProneLongGunAimParams(
						HeightScale,
						PronePelvisHeightCm,
						ProneChestHeightCm,
						ProneElbowHeightCm,
						ShoulderRFromClavR,
						EyeFromHead,
						StockLocal,
						StaticForegripLocal,
						SightLocal,
						WeaponRLocalToHandR,
						PalmLLocalToHandL,
						MaxForegripSlideRearCm,
						OutEvalCount)
					: CharAnim_SolveLongGunAimParams(
						BaseChestPitchDeg,
						HeightScale,
						ShoulderRFromClavR,
						EyeFromHead,
						StockLocal,
						StaticForegripLocal,
						SightLocal,
						WeaponRLocalToHandR,
						PalmLLocalToHandL,
						MaxForegripSlideRearCm,
						bUseSoftJointLimitPenalty,
						OutEvalCount);
				for (int32 SampleIdx = 0; SampleIdx < FCharAnimAimPitchLut::NumSamples; ++SampleIdx)
				{
					Built->Samples[SampleIdx] = BaseSol;
				}

				FScopeLock Lock(&Mutex);
				if (const TSharedPtr<const FCharAnimAimPitchLut, ESPMode::ThreadSafe>* Existing = Tables.Find(Key))
				{
					Table = *Existing;
					++CacheHits;
				}
				else
				{
					if (Tables.Num() >= MaxCachedTables)
					{
						Tables.Reset();
					}
					Tables.Add(Key, Built);
					Table = Built;
					++CacheMisses;
				}
			}

			return Table->Sample(AimPitchDeg);
		}
	};

	FQuat CharAnim_AxisAngleDeg(const FVector& Axis, double AngleDeg)
	{
		return FQuat(Axis, FMath::DegreesToRadians(AngleDeg)).GetNormalized();
	}

	/** Builds all 15 measured right-hand finger delta_rest_hand_ue quaternions (order: thumb, index, middle, ring, pinky). */
	void CharAnim_BuildRightHandFingerQuats(
		const FOutpostTriggerFingerPoseConfig& Cfg,
		float TriggerBlend,
		float FirePull01,
		FQuat OutQuats[15])
	{
		// Measured static grip joints from origin/jam/3d-sturmgewehr@7a702c7 (identical across Rifle, Schleuse, Patience;
		// Pistol opens pinky_02_r / pinky_03_r via Cfg.PinkyGripFlexionDeg).
		// Thumb (thumb_01_r intrinsic ZYX: rx=-19.349, ry=5.466, rz=-9.150; thumb_02_r rz=-12.152; thumb_03_r rz=17.028)
		const FQuat Thumb1 = (CharAnim_AxisAngleDeg(FVector::UpVector, -9.150)
			* CharAnim_AxisAngleDeg(FVector::RightVector, 5.466)
			* CharAnim_AxisAngleDeg(FVector::ForwardVector, -19.349)).GetNormalized();
		OutQuats[0] = Thumb1;
		OutQuats[1] = CharAnim_AxisAngleDeg(FVector::UpVector, -12.152);
		OutQuats[2] = CharAnim_AxisAngleDeg(FVector::UpVector, 17.028);

		// Index (SLERP between ready_finger_off and fire_finger_on, verified 0 intersections across 21 steps)
		const FQuat Idx1Ready = (CharAnim_AxisAngleDeg(FVector::ForwardVector, Cfg.StraightFlexionDeg.X)
			* CharAnim_AxisAngleDeg(FVector::RightVector, static_cast<double>(Cfg.StraightSpreadDeg))).GetNormalized();
		const FQuat Idx1Fire = (CharAnim_AxisAngleDeg(FVector::ForwardVector, Cfg.TriggerFlexionDeg.X)
			* CharAnim_AxisAngleDeg(FVector::RightVector, static_cast<double>(Cfg.TriggerSpreadDeg))).GetNormalized();
		const FQuat Idx2Ready = CharAnim_AxisAngleDeg(FVector::ForwardVector, Cfg.StraightFlexionDeg.Y);
		const FQuat Idx2Fire = CharAnim_AxisAngleDeg(FVector::ForwardVector, Cfg.TriggerFlexionDeg.Y);
		const FQuat Idx3Ready = CharAnim_AxisAngleDeg(FVector::ForwardVector, Cfg.StraightFlexionDeg.Z);
		const FQuat Idx3Fire = CharAnim_AxisAngleDeg(FVector::ForwardVector, Cfg.TriggerFlexionDeg.Z);

		const float T = FMath::Clamp(TriggerBlend, 0.f, 1.f);
		FQuat Idx1 = FQuat::Slerp(Idx1Ready, Idx1Fire, T).GetNormalized();
		FQuat Idx2 = FQuat::Slerp(Idx2Ready, Idx2Fire, T).GetNormalized();
		FQuat Idx3 = FQuat::Slerp(Idx3Ready, Idx3Fire, T).GetNormalized();
		if (FirePull01 > KINDA_SMALL_NUMBER)
		{
			Idx1 = (CharAnim_AxisAngleDeg(FVector::ForwardVector, Cfg.FirePullDeltaDeg.X * static_cast<double>(FirePull01)) * Idx1).GetNormalized();
			Idx2 = (CharAnim_AxisAngleDeg(FVector::ForwardVector, Cfg.FirePullDeltaDeg.Y * static_cast<double>(FirePull01)) * Idx2).GetNormalized();
			Idx3 = (CharAnim_AxisAngleDeg(FVector::ForwardVector, Cfg.FirePullDeltaDeg.Z * static_cast<double>(FirePull01)) * Idx3).GetNormalized();
		}
		OutQuats[3] = Idx1;
		OutQuats[4] = Idx2;
		OutQuats[5] = Idx3;

		// Middle (middle_01_r rx=6.509, middle_02_r rx=-50.965, middle_03_r rx=-34.188)
		OutQuats[6] = CharAnim_AxisAngleDeg(FVector::ForwardVector, 6.509);
		OutQuats[7] = CharAnim_AxisAngleDeg(FVector::ForwardVector, -50.965);
		OutQuats[8] = CharAnim_AxisAngleDeg(FVector::ForwardVector, -34.188);

		// Ring (ring_01_r rx=-12.416, ring_02_r rx=-31.026, ring_03_r rx=-44.364)
		OutQuats[9] = CharAnim_AxisAngleDeg(FVector::ForwardVector, -12.416);
		OutQuats[10] = CharAnim_AxisAngleDeg(FVector::ForwardVector, -31.026);
		OutQuats[11] = CharAnim_AxisAngleDeg(FVector::ForwardVector, -44.364);

		// Pinky (from Cfg.PinkyGripFlexionDeg: long guns [-8.955, -39.414, -42.021], pistol [-8.955, -35.414, -36.021])
		OutQuats[12] = CharAnim_AxisAngleDeg(FVector::ForwardVector, Cfg.PinkyGripFlexionDeg.X);
		OutQuats[13] = CharAnim_AxisAngleDeg(FVector::ForwardVector, Cfg.PinkyGripFlexionDeg.Y);
		OutQuats[14] = CharAnim_AxisAngleDeg(FVector::ForwardVector, Cfg.PinkyGripFlexionDeg.Z);
	}

	FString CharAnim_ArmorPath(const FString& SetId, EOutpostCharacterArmorSlot Slot)
	{
		static const TCHAR* Suffixes[5] = { TEXT("Helmet"), TEXT("Chest"), TEXT("Gloves"), TEXT("Legs"), TEXT("Boots") };
		const int32 Idx = static_cast<int32>(Slot);
		if (Idx < 0 || Idx >= 5)
		{
			return FString();
		}
		if (SetId.IsEmpty() || SetId.Equals(TEXT("Base"), ESearchCase::IgnoreCase))
		{
			static const TCHAR* BaseNames[5] = { TEXT("Head"), TEXT("Torso"), TEXT("Hands"), TEXT("Hips"), TEXT("Feet") };
			return FString::Printf(TEXT("/Game/Characters/Spare/Modules/SK_Spare_%s.SK_Spare_%s"), BaseNames[Idx], BaseNames[Idx]);
		}
		return FString::Printf(TEXT("/Game/Characters/Spare/Modules/SK_Spare_%s_%s.SK_Spare_%s_%s"), *SetId, Suffixes[Idx], *SetId, Suffixes[Idx]);
	}
}

// ============================================================================
// OutpostCharacterAnimRules
// ============================================================================

namespace OutpostCharacterAnimRules
{
	FTransform GetSpareWeaponRRefCS()
	{
		// Verbatim from origin/jam/modelle:art-source/export/spare/Spare.json ue_reference_sockets.Weapon_R
		return FTransform(
			FQuat(0.19079104f, 0.73010182f, 0.22614557f, 0.61596131f).GetNormalized(),
			FVector(10.86566f, 51.59061f, 98.39449f),
			FVector::OneVector);
	}

	FTransform GetSparePalmLRefCS()
	{
		// Verbatim from origin/jam/modelle:art-source/export/spare/Spare.json ue_reference_sockets.Palm_L
		return FTransform(
			FQuat(-0.88476777f, 1e-08f, 1e-08f, 0.46603224f).GetNormalized(),
			FVector(3.72f, -49.64511f, 104.32877f),
			FVector::OneVector);
	}

	FTransform GetSpareShoulderRRefCS()
	{
		// Verbatim from origin/jam/modelle@ce823c7:art-source/export/spare/modules/sizes.json ue_reference_sockets.Shoulder_R (clavicle_r, A01)
		return FTransform(
			FQuat(0.0f, 0.0f, -0.46174869f, 0.88701081f).GetNormalized(),
			FVector(16.0f, 26.0f, 166.0f),
			FVector::OneVector);
	}

	FOutpostCharacterBodyMetrics GetDefaultAimBodyMetrics()
	{
		// Approved A01 Mittel 190 cm pectoral-pocket Shoulder_R = (12, 6, 162) cm (Round 5 / 7a702c7),
		// Eye_R = (8.239, 3.135, 176.89) cm from _bmad-output/3d-leitung/schulterpunkte.md, and
		// Round 7 measured A01 prone armor thicknesses from origin/jam/3d-sturmgewehr@b92e7e3.
		FOutpostCharacterBodyMetrics M;
		M.HeightCm = 190.0f;
		M.ShoulderRRefCS = FVector(12.0, 6.0, 162.0);
		M.EyeRefCS = FVector(8.239, 3.135, 176.89);
		M.PronePelvisHeightCm = PronePelvisRestZCm;
		M.ProneChestHeightCm = ProneChestRestZCm;
		M.ProneKneeHeightCm = ProneKneeRestZCm;
		M.ProneFootHeightCm = ProneFootSideRadiusCm;
		M.ProneElbowHeightCm = ProneElbowRestZCm;
		return M;
	}

	FTransform GetSpareRestHandRCS()
	{
		// Rest pose wrist location from spare.py (UE space: +X fwd, +Y right, +Z up)
		return FTransform(FQuat::Identity, FVector(2.0f, 51.0f, 112.0f), FVector::OneVector);
	}

	FTransform GetSpareRestHandLCS()
	{
		return FTransform(FQuat::Identity, FVector(2.0f, -51.0f, 112.0f), FVector::OneVector);
	}

	FTransform GetWeaponForegripLocal(bool bSidearm)
	{
		if (bSidearm)
		{
			// Two-handed pistol support palm just forward/under right grip.
			return FTransform(FQuat::Identity, FVector(4.5f, -1.8f, -2.5f), FVector::OneVector);
		}
		// Verbatim from Rifle.json ue_reference_sockets.Foregrip_L
		return FTransform(FQuat::Identity, FVector(29.54f, 0.0f, -1.37f), FVector::OneVector);
	}

	FTransform GetWeaponStockLocal(bool bSidearm)
	{
		if (bSidearm)
		{
			return FTransform::Identity;
		}
		// Verbatim from Rifle.json ue_reference_sockets.Stock
		return FTransform(FQuat::Identity, FVector(-30.7814f, -2.1f, 2.775f), FVector::OneVector);
	}

	FVector GetWeaponSightLocal(const FString& WeaponId, bool bSidearm)
	{
		if (bSidearm || WeaponId.Equals(TEXT("service_pistol"), ESearchCase::IgnoreCase) || WeaponId.Equals(TEXT("pistol"), ESearchCase::IgnoreCase))
		{
			// Measured from origin/jam/modelle:art-source/weapons/sidearms.py (pistol rear sight center)
			return FVector(-4.63, 0.0, 7.73);
		}
		if (WeaponId.Equals(TEXT("schrotflinte"), ESearchCase::IgnoreCase) || WeaponId.Equals(TEXT("schleuse"), ESearchCase::IgnoreCase))
		{
			// Verbatim from origin/jam/modelle:art-source/export/schleuse/Schleuse.json ue_reference_sockets.Sight
			return FVector(2.65, 0.0, 9.92);
		}
		if (WeaponId.Equals(TEXT("patience"), ESearchCase::IgnoreCase))
		{
			// Verbatim from origin/jam/modelle:art-source/export/patience/Patience.json ue_reference_sockets.Sight
			return FVector(0.5, 0.0, 13.89);
		}
		// Measured from origin/jam/modelle:art-source/weapons/sidearms.py (rifle optic aperture center)
		return FVector(7.61, 0.0, 12.43);
	}

	FOutpostTriggerFingerPoseConfig GetDefaultTriggerFingerConfig(bool bSidearm)
	{
		// Measured values from origin/jam/3d-sturmgewehr@7a702c7 (fingerwinkel-sturmgewehr.json / fingerwinkel-pistole.json).
		FOutpostTriggerFingerPoseConfig Cfg;
		Cfg.StraightFlexionDeg = FVector(18.0, 12.0, 15.0);
		Cfg.StraightSpreadDeg = -8.5f;
		Cfg.TriggerFlexionDeg = FVector(12.0, -12.0, -8.5);
		Cfg.TriggerSpreadDeg = -12.5f;
		Cfg.FirePullDeltaDeg = FVector(-1.5, -2.5, -1.5);
		Cfg.PinkyGripFlexionDeg = bSidearm
			? FVector(-8.955, -35.414, -36.021)
			: FVector(-8.955, -39.414, -42.021);
		Cfg.bFromWeaponExport = true;
		return Cfg;
	}

	FOutpostTriggerFingerPoseConfig GetMeasuredFingerConfigForWeapon(const FString& WeaponId, bool bSidearm)
	{
		FOutpostTriggerFingerPoseConfig Cfg = GetDefaultTriggerFingerConfig(bSidearm);
		if (WeaponId.Contains(TEXT("schrotflinte")) || WeaponId.Contains(TEXT("schleuse")) || WeaponId.Contains(TEXT("shotgun")))
		{
			// fingerwinkel-schrotflinte.json (7a702c7)
			Cfg.StraightFlexionDeg = FVector(18.0, 12.0, 15.0);
			Cfg.StraightSpreadDeg = 0.0f;
			Cfg.TriggerFlexionDeg = FVector(16.0, -14.0, -16.0);
			Cfg.TriggerSpreadDeg = -12.5f;
		}
		else if (WeaponId.Contains(TEXT("patience")))
		{
			// fingerwinkel-patience.json (7a702c7)
			Cfg.StraightFlexionDeg = FVector(18.0, 12.0, 15.0);
			Cfg.StraightSpreadDeg = 0.0f;
			Cfg.TriggerFlexionDeg = FVector(16.0, -16.0, -8.5);
			Cfg.TriggerSpreadDeg = -10.0f;
		}
		else if (bSidearm || WeaponId.Contains(TEXT("pistol")))
		{
			// fingerwinkel-pistole.json (7a702c7)
			Cfg.PinkyGripFlexionDeg = FVector(-8.955, -35.414, -36.021);
		}
		return Cfg;
	}

	FTransform GetWeaponMagTargetLocal(bool bSidearm)
	{
		if (bSidearm)
		{
			return FTransform(FQuat::Identity, FVector(-1.5f, 0.0f, -11.5f), FVector::OneVector);
		}
		return FTransform(FQuat::Identity, FVector(16.5f, 0.0f, -10.5f), FVector::OneVector);
	}

	float GetDefaultMaxForegripSlideRearCm(const FString& WeaponId, float PumpTravelCm)
	{
		// Fallback defaults matching Round 5 real-mesh clearance measurements (7a702c7);
		// authoritative per-weapon limits live in weapons.json -> model.maxForegripSlideRearCm.
		if (WeaponId.Contains(TEXT("pistol")))
		{
			return 0.f;
		}
		if (WeaponId.Contains(TEXT("patience")))
		{
			return PatienceMaxAimForegripSlideRearCm;
		}
		if (PumpTravelCm > KINDA_SMALL_NUMBER
			|| WeaponId.Contains(TEXT("schrotflinte"))
			|| WeaponId.Contains(TEXT("schleuse"))
			|| WeaponId.Contains(TEXT("shotgun")))
		{
			return ShotgunMaxAimForegripSlideRearCm;
		}
		if (WeaponId.Contains(TEXT("assault_rifle")) || WeaponId.Contains(TEXT("rifle")))
		{
			return RifleMaxAimForegripSlideRearCm;
		}
		return MaxAimForegripSlideRearCm;
	}

	FVector GetWeaponMuzzleLocal(bool bSidearm)
	{
		// Verbatim from Rifle.json / Pistol.json muzzle_cm
		return bSidearm ? FVector(21.04f, 0.0f, 5.03f) : FVector(59.0f, 0.0f, 4.96f);
	}

	FOutpostWeaponPoseParams BuildWeaponPoseParamsFromWeaponDef(const FOutpostWeaponDef& Def, bool bSidearm)
	{
		FOutpostWeaponPoseParams Out;
		Out.bHasExplicitData = true;
		Out.ForegripLocal = GetWeaponForegripLocal(bSidearm);
		Out.ForegripBone = FName(TEXT("root"));
		Out.PumpTravelCm = 0.f;
		Out.bHasStock = !bSidearm;
		Out.StockLocal = GetWeaponStockLocal(bSidearm);
		Out.SightLocal = GetWeaponSightLocal(Def.Id, bSidearm);
		Out.bHasExplicitSight = false;
		Out.TriggerFinger = GetMeasuredFingerConfigForWeapon(Def.Id, bSidearm);
		Out.MagTargetLocal = GetWeaponMagTargetLocal(bSidearm);
		Out.MagazineLocal = Out.MagTargetLocal;
		Out.MagazineBone = FName(TEXT("magazine"));
		Out.MuzzleLocal = GetWeaponMuzzleLocal(bSidearm);
		Out.bHasDualVisualMuzzles = false;
		Out.FireClipSeconds = bSidearm ? 0.233f : 0.133f;
		Out.FireEjectSeconds = 0.f;
		Out.ReloadClipSeconds = FMath::Max(0.1f, Def.ReloadSeconds);
		Out.ReloadInsertAt = FMath::Clamp(Def.ReloadInsertAt, 0.1f, 0.95f);

		const FOutpostWeaponModelDef& M = Def.Model;
		auto Vec3From = [](const TArray<float>& A, const FVector& Fallback) -> FVector
		{
			return A.Num() >= 3 ? FVector(A[0], A[1], A[2]) : Fallback;
		};
		auto QuatFrom = [](const TArray<float>& A, const FQuat& Fallback) -> FQuat
		{
			return A.Num() >= 4 ? FQuat(A[0], A[1], A[2], A[3]).GetNormalized() : Fallback;
		};

		if (M.ForegripPosCm.Num() >= 3 || M.ForegripRotXyzw.Num() >= 4)
		{
			Out.ForegripLocal = FTransform(
				QuatFrom(M.ForegripRotXyzw, Out.ForegripLocal.GetRotation()),
				Vec3From(M.ForegripPosCm, Out.ForegripLocal.GetLocation()),
				FVector::OneVector);
		}
		if (!M.ForegripBone.IsEmpty())
		{
			Out.ForegripBone = FName(*M.ForegripBone);
		}
		if (M.PumpTravelCm > 0.f)
		{
			Out.PumpTravelCm = M.PumpTravelCm;
		}
		// Data-driven rearward foregrip limit from weapons.json (falls back only when omitted by older/future entries).
		Out.MaxForegripSlideRearCm = (M.MaxForegripSlideRearCm >= 0.f)
			? FMath::Clamp(M.MaxForegripSlideRearCm, 0.f, MaxAimForegripSlideRearCm)
			: GetDefaultMaxForegripSlideRearCm(Def.Id, Out.PumpTravelCm);
		// Data-driven measured finger angles from weapons.json (compact subset of fingerwinkel-*.json).
		if (M.IndexReadyRxDeg.Num() >= 3 && M.IndexFireRxDeg.Num() >= 3)
		{
			Out.TriggerFinger.StraightFlexionDeg = Vec3From(M.IndexReadyRxDeg, Out.TriggerFinger.StraightFlexionDeg);
			Out.TriggerFinger.StraightSpreadDeg = M.IndexReadyRyDeg;
			Out.TriggerFinger.TriggerFlexionDeg = Vec3From(M.IndexFireRxDeg, Out.TriggerFinger.TriggerFlexionDeg);
			Out.TriggerFinger.TriggerSpreadDeg = M.IndexFireRyDeg;
			Out.TriggerFinger.bFromWeaponExport = true;
		}
		if (M.PinkyGripRxDeg.Num() >= 3)
		{
			Out.TriggerFinger.PinkyGripFlexionDeg = Vec3From(M.PinkyGripRxDeg, Out.TriggerFinger.PinkyGripFlexionDeg);
		}
		if (M.StockPosCm.Num() >= 3 || M.StockRotXyzw.Num() >= 4)
		{
			Out.bHasStock = true;
			Out.StockLocal = FTransform(
				QuatFrom(M.StockRotXyzw, Out.StockLocal.GetRotation()),
				Vec3From(M.StockPosCm, Out.StockLocal.GetLocation()),
				FVector::OneVector);
		}
		if (M.MagTargetPosCm.Num() >= 3)
		{
			Out.MagTargetLocal = FTransform(FQuat::Identity, Vec3From(M.MagTargetPosCm, Out.MagTargetLocal.GetLocation()), FVector::OneVector);
			Out.MagazineLocal = Out.MagTargetLocal;
		}
		if (M.MagazinePosCm.Num() >= 3)
		{
			Out.MagazineLocal = FTransform(FQuat::Identity, Vec3From(M.MagazinePosCm, Out.MagazineLocal.GetLocation()), FVector::OneVector);
		}
		if (!M.MagazineBone.IsEmpty())
		{
			Out.MagazineBone = FName(*M.MagazineBone);
		}
		if (M.MuzzleCm.Num() >= 3)
		{
			Out.MuzzleLocal = Vec3From(M.MuzzleCm, Out.MuzzleLocal);
		}
		if (M.MuzzleLeftCm.Num() >= 3 && M.MuzzleRightCm.Num() >= 3)
		{
			Out.bHasDualVisualMuzzles = true;
			Out.MuzzleLeftLocal = Vec3From(M.MuzzleLeftCm, Out.MuzzleLocal);
			Out.MuzzleRightLocal = Vec3From(M.MuzzleRightCm, Out.MuzzleLocal);
		}
		if (M.EjectPosCm.Num() >= 3)
		{
			Out.EjectLocal = Vec3From(M.EjectPosCm, FVector::ZeroVector);
		}
		if (M.FireClipSeconds > 0.f)
		{
			Out.FireClipSeconds = M.FireClipSeconds;
		}
		if (M.FireEjectSeconds > 0.f)
		{
			Out.FireEjectSeconds = M.FireEjectSeconds;
		}
		if (M.ReloadClipSeconds > 0.f)
		{
			Out.ReloadClipSeconds = M.ReloadClipSeconds;
		}
		Out.AmmoMaterialParam = M.AmmoMaterialParam.IsEmpty() ? FName(TEXT("Fill")) : FName(*M.AmmoMaterialParam);
		Out.StoryMarksStart = M.StoryMarksStart;
		Out.StoryMarksAfterStory = M.StoryMarksAfterStory;
		Out.StoryMarksMaterialSlot = M.StoryMarksMaterialSlot;
		Out.StoryMarksHiddenMaterialSlot = M.StoryMarksHiddenMaterialSlot;
		Out.StoryMarksParam = M.StoryMarksParam.IsEmpty() ? FName(TEXT("StoryMarks")) : FName(*M.StoryMarksParam);
		Out.StoryMark8Param = M.StoryMark8Param.IsEmpty() ? FName(TEXT("StoryMark8")) : FName(*M.StoryMark8Param);
		return Out;
	}

	bool ParseWeaponExportJson(const FString& JsonFilePath, FOutpostWeaponPoseParams& OutParams, FString* OutError)
	{
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *JsonFilePath))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Cannot read weapon export JSON '%s'"), *JsonFilePath); }
			return false;
		}
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
		if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Invalid JSON in '%s'"), *JsonFilePath); }
			return false;
		}

		OutParams = FOutpostWeaponPoseParams();
		OutParams.bHasExplicitData = true;
		OutParams.bHasStock = false;
		FString ItemId;
		if (!Root->TryGetStringField(TEXT("item_id"), ItemId) || ItemId.IsEmpty())
		{
			if (!Root->TryGetStringField(TEXT("id"), ItemId) || ItemId.IsEmpty())
			{
				ItemId = FPaths::GetBaseFilename(JsonFilePath);
			}
		}

		auto ReadVec3 = [](const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, FVector& InOut) -> bool
		{
			const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
			if (Obj.IsValid() && Obj->TryGetArrayField(Key, Arr) && Arr && Arr->Num() >= 3)
			{
				InOut = FVector(
					static_cast<float>((*Arr)[0]->AsNumber()),
					static_cast<float>((*Arr)[1]->AsNumber()),
					static_cast<float>((*Arr)[2]->AsNumber()));
				return true;
			}
			return false;
		};
		auto ReadQuat = [](const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, FQuat& InOut) -> bool
		{
			const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
			if (Obj.IsValid() && Obj->TryGetArrayField(Key, Arr) && Arr && Arr->Num() >= 4)
			{
				InOut = FQuat(
					static_cast<float>((*Arr)[0]->AsNumber()),
					static_cast<float>((*Arr)[1]->AsNumber()),
					static_cast<float>((*Arr)[2]->AsNumber()),
					static_cast<float>((*Arr)[3]->AsNumber())).GetNormalized();
				return true;
			}
			return false;
		};

		ReadVec3(Root, TEXT("muzzle_cm"), OutParams.MuzzleLocal);
		double PumpTravel = 0.0;
		if (Root->TryGetNumberField(TEXT("pump_travel_cm"), PumpTravel) && PumpTravel > 0.0)
		{
			OutParams.PumpTravelCm = static_cast<float>(PumpTravel);
		}
		OutParams.MaxForegripSlideRearCm = GetDefaultMaxForegripSlideRearCm(ItemId, OutParams.PumpTravelCm);
		double MaxSlideOverride = 0.0;
		if (Root->TryGetNumberField(TEXT("max_foregrip_slide_rear_cm"), MaxSlideOverride) && MaxSlideOverride >= 0.0)
		{
			OutParams.MaxForegripSlideRearCm = FMath::Clamp(static_cast<float>(MaxSlideOverride), 0.f, MaxAimForegripSlideRearCm);
		}

		const TSharedPtr<FJsonObject>* SocketsObj = nullptr;
		if (Root->TryGetObjectField(TEXT("ue_reference_sockets"), SocketsObj) && SocketsObj && SocketsObj->IsValid())
		{
			auto ReadSocket = [&](const TCHAR* Name, FTransform& InOut, FName* OutBone = nullptr) -> bool
			{
				const TSharedPtr<FJsonObject>* Sock = nullptr;
				if ((*SocketsObj)->TryGetObjectField(Name, Sock) && Sock && Sock->IsValid())
				{
					FVector Pos = InOut.GetLocation();
					FQuat Rot = InOut.GetRotation();
					ReadVec3(*Sock, TEXT("position_cm"), Pos);
					ReadQuat(*Sock, TEXT("rotation_xyzw"), Rot);
					InOut = FTransform(Rot, Pos, FVector::OneVector);
					if (OutBone)
					{
						FString BoneStr;
						if ((*Sock)->TryGetStringField(TEXT("bone"), BoneStr) && !BoneStr.IsEmpty())
						{
							*OutBone = FName(*BoneStr);
						}
					}
					return true;
				}
				return false;
			};
			ReadSocket(TEXT("Foregrip_L"), OutParams.ForegripLocal, &OutParams.ForegripBone);
			OutParams.bHasStock = ReadSocket(TEXT("Stock"), OutParams.StockLocal);
			FTransform SightSock = FTransform::Identity;
			if (ReadSocket(TEXT("Sight"), SightSock))
			{
				OutParams.SightLocal = SightSock.GetLocation();
				OutParams.bHasExplicitSight = true;
			}
			if (ReadSocket(TEXT("MagTarget"), OutParams.MagTargetLocal))
			{
				OutParams.MagazineLocal = OutParams.MagTargetLocal;
			}
			ReadSocket(TEXT("Magazine"), OutParams.MagazineLocal, &OutParams.MagazineBone);
			FTransform MuzzleSock(FQuat::Identity, OutParams.MuzzleLocal);
			ReadSocket(TEXT("Muzzle"), MuzzleSock);
			OutParams.MuzzleLocal = MuzzleSock.GetLocation();

			FTransform MuzzleLSock = FTransform::Identity;
			FTransform MuzzleRSock = FTransform::Identity;
			if (ReadSocket(TEXT("Muzzle_L"), MuzzleLSock) && ReadSocket(TEXT("Muzzle_R"), MuzzleRSock))
			{
				OutParams.bHasDualVisualMuzzles = true;
				OutParams.MuzzleLeftLocal = MuzzleLSock.GetLocation();
				OutParams.MuzzleRightLocal = MuzzleRSock.GetLocation();
			}

			FTransform EjectSock(FQuat::Identity, OutParams.EjectLocal);
			ReadSocket(TEXT("Eject"), EjectSock);
			OutParams.EjectLocal = EjectSock.GetLocation();
		}

		if (!OutParams.bHasExplicitSight)
		{
			OutParams.SightLocal = GetWeaponSightLocal(ItemId, !OutParams.bHasStock);
		}
		OutParams.TriggerFinger = GetMeasuredFingerConfigForWeapon(ItemId, !OutParams.bHasStock);

		const TSharedPtr<FJsonObject>* TriggerFingerObj = nullptr;
		if (Root->TryGetObjectField(TEXT("trigger_finger"), TriggerFingerObj) && TriggerFingerObj && TriggerFingerObj->IsValid())
		{
			ReadVec3(*TriggerFingerObj, TEXT("straight_flexion_deg"), OutParams.TriggerFinger.StraightFlexionDeg);
			ReadVec3(*TriggerFingerObj, TEXT("trigger_flexion_deg"), OutParams.TriggerFinger.TriggerFlexionDeg);
			ReadVec3(*TriggerFingerObj, TEXT("fire_pull_delta_deg"), OutParams.TriggerFinger.FirePullDeltaDeg);
			double StraightSpread = 0.0, TriggerSpread = 0.0;
			if ((*TriggerFingerObj)->TryGetNumberField(TEXT("straight_spread_deg"), StraightSpread))
			{
				OutParams.TriggerFinger.StraightSpreadDeg = static_cast<float>(StraightSpread);
			}
			if ((*TriggerFingerObj)->TryGetNumberField(TEXT("trigger_spread_deg"), TriggerSpread))
			{
				OutParams.TriggerFinger.TriggerSpreadDeg = static_cast<float>(TriggerSpread);
			}
			OutParams.TriggerFinger.bFromWeaponExport = true;
		}

		const TSharedPtr<FJsonObject>* AnimObj = nullptr;
		if (Root->TryGetObjectField(TEXT("animation"), AnimObj) && AnimObj && AnimObj->IsValid())
		{
			double InsertFrac = 0.0;
			if ((*AnimObj)->TryGetNumberField(TEXT("insert_fraction"), InsertFrac) && InsertFrac > 0.0)
			{
				OutParams.ReloadInsertAt = FMath::Clamp(static_cast<float>(InsertFrac), 0.1f, 0.95f);
			}
			const TSharedPtr<FJsonObject>* SecsObj = nullptr;
			if ((*AnimObj)->TryGetObjectField(TEXT("seconds"), SecsObj) && SecsObj && SecsObj->IsValid())
			{
				double FireSec = 0.0, ReloadSec = 0.0;
				if ((*SecsObj)->TryGetNumberField(TEXT("Fire"), FireSec) && FireSec > 0.0)
				{
					OutParams.FireClipSeconds = static_cast<float>(FireSec);
				}
				if ((*SecsObj)->TryGetNumberField(TEXT("Reload"), ReloadSec) && ReloadSec > 0.0)
				{
					OutParams.ReloadClipSeconds = static_cast<float>(ReloadSec);
				}
			}
			const TSharedPtr<FJsonObject>* EventsObj = nullptr;
			if ((*AnimObj)->TryGetObjectField(TEXT("events_seconds"), EventsObj) && EventsObj && EventsObj->IsValid())
			{
				const TSharedPtr<FJsonObject>* FireEvObj = nullptr;
				if ((*EventsObj)->TryGetObjectField(TEXT("Fire"), FireEvObj) && FireEvObj && FireEvObj->IsValid())
				{
					double EjectSec = 0.0;
					if ((*FireEvObj)->TryGetNumberField(TEXT("eject"), EjectSec) && EjectSec > 0.0)
					{
						OutParams.FireEjectSeconds = static_cast<float>(EjectSec);
					}
				}
			}
		}

		const TSharedPtr<FJsonObject>* AmmoObj = nullptr;
		if (Root->TryGetObjectField(TEXT("ammo"), AmmoObj) && AmmoObj && AmmoObj->IsValid())
		{
			FString ParamName;
			if ((*AmmoObj)->TryGetStringField(TEXT("parameter"), ParamName) && !ParamName.IsEmpty())
			{
				OutParams.AmmoMaterialParam = FName(*ParamName);
			}
		}

		const TArray<TSharedPtr<FJsonValue>>* MarksArr = nullptr;
		if (Root->TryGetArrayField(TEXT("story_marks"), MarksArr) && MarksArr && MarksArr->Num() >= 1)
		{
			OutParams.StoryMarksStart = static_cast<int32>((*MarksArr)[0]->AsNumber());
			OutParams.StoryMarksAfterStory = MarksArr->Num() >= 2
				? static_cast<int32>((*MarksArr)[1]->AsNumber())
				: OutParams.StoryMarksStart;
		}
		// Parse Patience.json (a81f9be) "story_switch": { "parameter": "StoryMarks", "default": 7, "material": "M_Patience_Eighth", "opacity_mask": "StoryMarks > 7.5" }
		const TSharedPtr<FJsonObject>* StorySwitchObj = nullptr;
		if (Root->TryGetObjectField(TEXT("story_switch"), StorySwitchObj) && StorySwitchObj && StorySwitchObj->IsValid())
		{
			FString SwitchMat;
			if ((*StorySwitchObj)->TryGetStringField(TEXT("material"), SwitchMat) && !SwitchMat.IsEmpty())
			{
				OutParams.StoryMarksMaterialSlot = SwitchMat;
			}
			FString SwitchParam;
			if ((*StorySwitchObj)->TryGetStringField(TEXT("parameter"), SwitchParam) && !SwitchParam.IsEmpty())
			{
				OutParams.StoryMarksParam = FName(*SwitchParam);
			}
			double DefaultMarks = 0.0;
			if ((*StorySwitchObj)->TryGetNumberField(TEXT("default"), DefaultMarks) && DefaultMarks > 0.0 && OutParams.StoryMarksStart <= 0)
			{
				OutParams.StoryMarksStart = static_cast<int32>(DefaultMarks);
			}
		}
		FString MarkSlot;
		if (OutParams.StoryMarksMaterialSlot.IsEmpty()
			&& (Root->TryGetStringField(TEXT("story_mark_8_material"), MarkSlot) || Root->TryGetStringField(TEXT("story_marks_material"), MarkSlot)))
		{
			OutParams.StoryMarksMaterialSlot = MarkSlot;
		}
		FString HiddenMarkSlot;
		if (Root->TryGetStringField(TEXT("story_marks_hidden_material"), HiddenMarkSlot))
		{
			OutParams.StoryMarksHiddenMaterialSlot = HiddenMarkSlot;
		}
		FString MarksParam;
		if (Root->TryGetStringField(TEXT("story_marks_parameter"), MarksParam) && !MarksParam.IsEmpty())
		{
			OutParams.StoryMarksParam = FName(*MarksParam);
		}
		return true;
	}

	float ComputePumpBoltTravelOffsetCm(
		float FireElapsedSeconds,
		float FireClipSeconds,
		float FireEjectSeconds,
		bool bReloading,
		float ReloadProgress01,
		float ReloadClipSeconds,
		float PumpTravelCm)
	{
		if (PumpTravelCm <= KINDA_SMALL_NUMBER)
		{
			return 0.f;
		}

		// Fire clip pump cycle (Schleuse.json: draw 0.17 s, eject 0.30 s, open 0.34 s, lock 0.52 s in 0.60 s clip).
		if (FireElapsedSeconds >= 0.f && FireClipSeconds > 0.05f && FireElapsedSeconds <= FireClipSeconds)
		{
			const float T = FireElapsedSeconds / FireClipSeconds;
			const float DrawT = 0.17f / 0.60f;
			const float PeakStartT = (FireEjectSeconds > 0.f)
				? FMath::Clamp(FireEjectSeconds / FireClipSeconds, DrawT + 0.05f, 0.70f)
				: (0.30f / 0.60f);
			const float PeakEndT = FMath::Min(0.75f, PeakStartT + (0.04f / 0.60f));
			const float LockT = 0.52f / 0.60f;
			if (T <= DrawT || T >= LockT)
			{
				return 0.f;
			}
			if (T < PeakStartT)
			{
				const float A = FMath::SmoothStep(0.f, 1.f, (T - DrawT) / FMath::Max(0.01f, PeakStartT - DrawT));
				return -PumpTravelCm * A;
			}
			if (T <= PeakEndT)
			{
				return -PumpTravelCm;
			}
			const float ReturnA = FMath::SmoothStep(0.f, 1.f, (T - PeakEndT) / FMath::Max(0.01f, LockT - PeakEndT));
			return -PumpTravelCm * (1.f - ReturnA);
		}

		// Reload chambering pump cycle (Schleuse.json: draw 1.74 s, open 1.98 s, lock 2.25 s in 2.40 s clip).
		if (bReloading && ReloadClipSeconds > 0.1f)
		{
			const float P = FMath::Clamp(ReloadProgress01, 0.f, 1.f);
			const float DrawP = 1.74f / 2.40f;
			const float OpenP = 1.98f / 2.40f;
			const float LockP = 2.25f / 2.40f;
			if (P <= DrawP || P >= LockP)
			{
				return 0.f;
			}
			if (P < OpenP)
			{
				const float A = FMath::SmoothStep(0.f, 1.f, (P - DrawP) / FMath::Max(0.01f, OpenP - DrawP));
				return -PumpTravelCm * A;
			}
			const float ReturnA = FMath::SmoothStep(0.f, 1.f, (P - OpenP) / FMath::Max(0.01f, LockP - OpenP));
			return -PumpTravelCm * (1.f - ReturnA);
		}

		return 0.f;
	}

	bool IsEighthStoryMarkMaterialSlot(FName SlotName, const FString& ExplicitSlotName)
	{
		if (SlotName.IsNone())
		{
			return false;
		}
		const FString S = SlotName.ToString();
		if (!ExplicitSlotName.IsEmpty() && S.Equals(ExplicitSlotName, ESearchCase::IgnoreCase))
		{
			return true;
		}
		return S.Contains(TEXT("Mark8"), ESearchCase::IgnoreCase)
			|| S.Contains(TEXT("Mark_8"), ESearchCase::IgnoreCase)
			|| S.Contains(TEXT("Notch8"), ESearchCase::IgnoreCase)
			|| S.Contains(TEXT("Notch_8"), ESearchCase::IgnoreCase)
			|| S.Contains(TEXT("Kerbe8"), ESearchCase::IgnoreCase)
			|| S.Contains(TEXT("Kerbe_8"), ESearchCase::IgnoreCase)
			|| S.Contains(TEXT("Eighth"), ESearchCase::IgnoreCase)
			|| S.Contains(TEXT("StoryMark8"), ESearchCase::IgnoreCase);
	}

	bool IsStoryMarkMaskCandidateSlot(FName SlotName, const FString& ExplicitSlotName)
	{
		if (SlotName.IsNone())
		{
			return false;
		}
		if (IsEighthStoryMarkMaterialSlot(SlotName, ExplicitSlotName))
		{
			return true;
		}
		const FString S = SlotName.ToString();
		if (S.Contains(TEXT("Ammo"), ESearchCase::IgnoreCase))
		{
			return false;
		}
		return S.Contains(TEXT("Stock"), ESearchCase::IgnoreCase)
			|| S.Contains(TEXT("Mark"), ESearchCase::IgnoreCase)
			|| S.Contains(TEXT("Notch"), ESearchCase::IgnoreCase)
			|| S.Contains(TEXT("Kerbe"), ESearchCase::IgnoreCase)
			|| S.Contains(TEXT("Brass"), ESearchCase::IgnoreCase)
			|| S.Contains(TEXT("Ceramic"), ESearchCase::IgnoreCase);
	}

	void ComputeStoryMarkVisualState(int32 CurrentMarks, int32 StartMarks, int32 AfterStoryMarks, bool& bOutShowEighth, float& OutEighthAlpha)
	{
		bOutShowEighth = (AfterStoryMarks > StartMarks) && (CurrentMarks >= AfterStoryMarks);
		OutEighthAlpha = bOutShowEighth ? 1.f : 0.f;
	}

	FTransform ComputeSocketLocalToBone(const FTransform& SocketRefCS, const FTransform& BoneRefCS)
	{
		return SocketRefCS.GetRelativeTransform(BoneRefCS);
	}

	FTransform ComputeLeftWristTargetForForegrip(
		const FTransform& PalmLocalToHandL,
		const FTransform& ForegripLocalToWeapon,
		const FTransform& WeaponInSpareCS)
	{
		// Exact formula from _bmad-output/modelle/stand.md:760:
		// ForegripInSpare = ForegripOnWeapon * WeaponInSpare
		// HandLTarget_CS  = PalmLocal.Inverse() * ForegripInSpare
		const FTransform ForegripInSpare = ForegripLocalToWeapon * WeaponInSpareCS;
		return PalmLocalToHandL.Inverse() * ForegripInSpare;
	}

	bool SolveAnalyticalLimbIk(
		const FVector& RootPos,
		float UpperLen,
		float LowerLen,
		const FVector& TargetPos,
		const FVector& BendHintDir,
		FVector& OutMidPos,
		FVector& OutEndPos)
	{
		if (UpperLen <= 1.f || LowerLen <= 1.f)
		{
			OutMidPos = RootPos;
			OutEndPos = TargetPos;
			return false;
		}
		const FVector ToTarget = TargetPos - RootPos;
		const float RawDist = ToTarget.Size();
		if (RawDist <= KINDA_SMALL_NUMBER)
		{
			OutMidPos = RootPos + BendHintDir.GetSafeNormal() * UpperLen;
			OutEndPos = RootPos;
			return false;
		}
		const float MinReach = FMath::Abs(UpperLen - LowerLen) + 1.5f;
		const float MaxReach = (UpperLen + LowerLen) * 0.996f;
		const float Dist = FMath::Clamp(RawDist, MinReach, MaxReach);
		const FVector Dir = ToTarget / RawDist;
		OutEndPos = RootPos + Dir * Dist;

		FVector BendNormal = BendHintDir - Dir * FVector::DotProduct(BendHintDir, Dir);
		if (!BendNormal.Normalize())
		{
			BendNormal = FVector::CrossProduct(Dir, FVector::RightVector).GetSafeNormal();
			if (BendNormal.IsNearlyZero())
			{
				BendNormal = FVector::UpVector;
			}
		}

		const float CosAngle = FMath::Clamp(
			(UpperLen * UpperLen + Dist * Dist - LowerLen * LowerLen) / (2.f * UpperLen * Dist),
			-1.f, 1.f);
		const float SinAngle = FMath::Sqrt(FMath::Max(0.f, 1.f - CosAngle * CosAngle));
		OutMidPos = RootPos + Dir * (UpperLen * CosAngle) + BendNormal * (UpperLen * SinAngle);
		return true;
	}

	static FOutpostSolvedCharacterPose SolveProceduralPoseInternal(
		const FOutpostCharacterAnimSnapshot& Snap,
		const FTransform& WeaponRLocalToHandR,
		const FTransform& PalmLLocalToHandL,
		bool bUseAimPitchLut)
	{
		FOutpostSolvedCharacterPose Out;
		const float TimeSec = static_cast<float>(Snap.WorldTime);
		const float Breath = FMath::Sin(TimeSec * 1.9f);
		const float AimPitch = FMath::Clamp(Snap.AimPitchDeg, -70.f, 70.f);
		const float AimYaw = FMath::Clamp(Snap.AimYawDeltaDeg, -55.f, 55.f);

		const bool bMoving = Snap.GroundSpeedCmS > 12.f;
		const bool bCrouched = (Snap.State == EOutpostCharacterLocomotionState::CrouchIdle
			|| Snap.State == EOutpostCharacterLocomotionState::CrouchWalk);
		const bool bProne = (Snap.State == EOutpostCharacterLocomotionState::Prone);
		const bool bSlide = (Snap.State == EOutpostCharacterLocomotionState::Slide);
		const bool bAir = (Snap.State == EOutpostCharacterLocomotionState::Jump);
		const bool bRoll = (Snap.State == EOutpostCharacterLocomotionState::DodgeRoll);
		const bool bClimb = (Snap.State == EOutpostCharacterLocomotionState::Climb);
		const bool bDowned = (Snap.State == EOutpostCharacterLocomotionState::Downed);
		const bool bStandUp = (Snap.State == EOutpostCharacterLocomotionState::StandUp);
		const bool bRunning = (Snap.State == EOutpostCharacterLocomotionState::Run);

		// 1. Base pelvis height & orientation for every stance
		float PelvisZ = RestPelvisZCm;
		float PelvisPitch = 0.f;
		float PelvisYaw = 0.f;
		float PelvisRoll = 0.f;
		float PelvisForwardX = 0.f;
		float PelvisRightY = 0.f;

		const float LeftGroundZ = Snap.bFootGroundValid[0] ? Snap.FootGroundDeltaZ[0] : 0.f;
		const float RightGroundZ = Snap.bFootGroundValid[1] ? Snap.FootGroundDeltaZ[1] : 0.f;
		const float LowestGroundZ = FMath::Min(LeftGroundZ, RightGroundZ);

		const float SafeStride = FMath::Clamp(Snap.StrideLengthCm, 60.f, 160.f);
		const float StrideHalf = SafeStride * 0.25f;

		const float HeightScale = FMath::Clamp(Snap.BodyMetrics.HeightCm / 190.0f, 0.75f, 1.25f);
		const float PronePelvisHeightCm = FMath::Clamp(Snap.BodyMetrics.PronePelvisHeightCm, 8.0f, 30.0f);
		const float ProneChestHeightCm = FMath::Clamp(Snap.BodyMetrics.ProneChestHeightCm, 8.0f, 35.0f);
		const float ProneKneeHeightCm = FMath::Clamp(Snap.BodyMetrics.ProneKneeHeightCm, 6.0f, 25.0f);
		const float ProneFootHeightCm = FMath::Clamp(Snap.BodyMetrics.ProneFootHeightCm, 4.0f, 20.0f);
		const float ProneElbowHeightCm = FMath::Clamp(Snap.BodyMetrics.ProneElbowHeightCm, 4.0f, 20.0f);

		if (bDowned)
		{
			PelvisZ = 19.f + LowestGroundZ;
			PelvisPitch = -86.f;
		}
		else if (bStandUp)
		{
			const float T = FMath::SmoothStep(0.f, 1.f, FMath::Clamp(Snap.StandUpProgress01, 0.f, 1.f));
			PelvisZ = FMath::Lerp(22.f, RestPelvisZCm, T) + LowestGroundZ;
			PelvisPitch = FMath::Lerp(-78.f, 0.f, T);
		}
		else if (bProne)
		{
			// Round 7 armor-calibrated flat prone: per-body pelvis/chest armor thicknesses keep A01 flush on Z = 0
			// (no push-up, <= 1 cm clearance/penetration); subtle torso roll while crawling.
			PelvisZ = PronePelvisHeightCm + LowestGroundZ;
			PelvisPitch = CharAnim_ComputePronePelvisPitchDeg(PronePelvisHeightCm, ProneChestHeightCm, HeightScale);
			if (bMoving)
			{
				PelvisRoll = FMath::Sin(Snap.GaitCycle01 * UE_TWO_PI) * 3.5f;
			}
		}
		else if (bSlide)
		{
			PelvisZ = 48.f + LowestGroundZ;
			PelvisPitch = 42.f;
			PelvisForwardX = -12.f;
		}
		else if (bRoll)
		{
			const float T = FMath::Clamp(Snap.RollProgress01, 0.f, 1.f);
			PelvisZ = 52.f + FMath::Sin(T * PI) * 14.f;
			PelvisPitch = -T * 360.f;
		}
		else if (bClimb)
		{
			PelvisZ = RestPelvisZCm - 6.f;
			PelvisPitch = 6.f;
		}
		else
		{
			if (bCrouched)
			{
				PelvisZ = 68.f;
				PelvisPitch = -10.f;
			}
			else if (bAir)
			{
				PelvisZ = 94.f;
			}
			else
			{
				// Subtle standing breathing + gait vertical bounce (never stretches legs past max reach).
				const float Bob = bMoving
					? FMath::Abs(FMath::Sin(Snap.GaitCycle01 * UE_TWO_PI)) * (bRunning ? 3.5f : 2.2f)
					: Breath * 0.65f;
				PelvisZ = (bRunning ? 85.f : 95.0f) - Bob - Snap.LandDip01 * 11.f;
			}
			// Drop pelvis on slopes/steps so the lower stance foot reaches ground without overextending.
			PelvisZ += FMath::Min(0.f, LowestGroundZ);
			// Finding 6: Account for full horizontal stride reach (StrideHalf + lateral stance offset) when clamping PelvisZ
			// so planted sprint feet reach GroundZ with 0 cm gap across the entire stance phase [0.0..0.5]!
			const float MaxLegTotal = (LegUpperLengthCm + LegLowerLengthCm) * 0.985f;
			const float HorizFootReach = bMoving ? (StrideHalf + 11.f) : 16.f;
			const float MaxVerticalLeg = FMath::Sqrt(FMath::Max(400.f, MaxLegTotal * MaxLegTotal - HorizFootReach * HorizFootReach));
			const float MaxReachZ = LowestGroundZ + AnkleToSoleHeightCm + MaxVerticalLeg;
			PelvisZ = FMath::Min(PelvisZ, MaxReachZ);

			if (bMoving && !bAir)
			{
				PelvisRoll = FMath::Sin(Snap.GaitCycle01 * UE_TWO_PI) * (bRunning ? 3.2f : 1.6f);
				PelvisRightY = FMath::Sin(Snap.GaitCycle01 * UE_TWO_PI) * (bRunning ? 2.8f : 1.5f);
			}
		}

		const float ArmUpperLen = ArmUpperLengthCm * HeightScale;
		const float ArmLowerLen = ArmLowerLengthCm * HeightScale;
		const float ArmTotalLen = ArmUpperLen + ArmLowerLen;
		const FVector RestClavL(0.0, -6.0 * HeightScale, 6.0 * HeightScale);
		const FVector RestClavR(0.0, 6.0 * HeightScale, 6.0 * HeightScale);
		const FVector RestUALFromClav(0.0, -16.0 * HeightScale, -4.0 * HeightScale);
		const FVector RestUARFromClav(0.0, 16.0 * HeightScale, -4.0 * HeightScale);
		const FVector RestNeck1FromS5(0.0, 0.0, 11.0 * HeightScale);
		const FVector RestNeck2FromN1(0.0, 0.0, 4.0 * HeightScale);
		const FVector RestHeadFromN2(0.0, 0.0, 4.0 * HeightScale);
		const FVector SpineSegmentOffsets[5] = {
			FVector(0.0, 0.0, 8.0 * HeightScale),
			FVector(0.0, 0.0, 11.0 * HeightScale),
			FVector(0.0, 0.0, 10.0 * HeightScale),
			FVector(0.0, 0.0, 11.0 * HeightScale),
			FVector(0.0, 0.0, 10.0 * HeightScale),
		};
		const FVector RestClavRWorld(0.0, 6.0 * HeightScale, 153.0 * HeightScale);
		const FVector RestHeadWorld(0.0, 0.0, 166.0 * HeightScale);
		const FVector ShoulderRFromClavR = Snap.BodyMetrics.ShoulderRRefCS - RestClavRWorld;
		const FVector EyeFromHead = Snap.BodyMetrics.EyeRefCS - RestHeadWorld;

		const bool bCanAimPose = Snap.bHasWeapon && !bDowned && !bRoll && !bClimb && !bSlide;
		const float RawAimBlend = (Snap.AimBlend01 >= 0.f)
			? FMath::Clamp(Snap.AimBlend01, 0.f, 1.f)
			: (Snap.bAiming ? 1.f : 0.f);
		const float EffectiveAimAlpha = bCanAimPose ? RawAimBlend : 0.f;
		const float AimSmooth = FMath::SmoothStep(0.f, 1.f, EffectiveAimAlpha);
		Out.EffectiveAimBlend01 = EffectiveAimAlpha;
		const bool bSimplifiedFar = (Snap.DetailTier == EOutpostCharacterAnimDetailTier::Far);
		Out.bUsedSimplifiedFarPose = bSimplifiedFar;

		// Slight athletic stance yaw (left shoulder forward) when holding a weapon; tracks AimYaw smoothly.
		if (Snap.bHasWeapon && !bDowned && !bRoll && !bClimb)
		{
			const float BaseStanceYaw = bProne
				? (Snap.bUsingSidearm ? 8.f : 14.f)
				: (Snap.bUsingSidearm ? 10.f : 18.f);
			const float AimYawShare = bProne
				? FMath::Clamp(AimYaw * 0.25f, -20.f, 20.f)
				: FMath::Clamp(AimYaw * 0.45f, -30.f, 30.f);
			PelvisYaw = BaseStanceYaw + AimYawShare * (bSimplifiedFar ? 0.5f : 1.f);
		}
		if (bProne)
		{
			// Offset pelvis rearward along body yaw so upper chest (spine_05) stays centered near X=0, Y=0.
			const float YawRad = FMath::DegreesToRadians(PelvisYaw);
			PelvisForwardX = -48.f * HeightScale * FMath::Cos(YawRad);
			PelvisRightY = -48.f * HeightScale * FMath::Sin(YawRad);
		}

		Out.PelvisPos = FVector(PelvisForwardX, PelvisRightY, PelvisZ);
		Out.PelvisRot = FRotator(PelvisPitch, PelvisYaw, PelvisRoll);
		Out.PelvisDeltaQuat = Out.PelvisRot.Quaternion().GetNormalized();

		// Resolve weapon sockets early so the aiming solver knows Stock, Foregrip_L and Sight.
		// Keep StaticForegripOnWeapon separate from moving pump/bolt delta so the pitch LUT stays independent of moving foregrips.
		const FTransform StaticForegripOnWeapon = Snap.WeaponPose.bHasExplicitData
			? Snap.WeaponPose.ForegripLocal
			: GetWeaponForegripLocal(Snap.bUsingSidearm);
		FTransform ForegripOnWeapon = StaticForegripOnWeapon;
		const bool bWeaponHasStock = Snap.WeaponPose.bHasExplicitData
			? (Snap.WeaponPose.bHasStock && !Snap.bUsingSidearm)
			: !Snap.bUsingSidearm;
		const FTransform StockOnWeapon = Snap.WeaponPose.bHasExplicitData
			? Snap.WeaponPose.StockLocal
			: GetWeaponStockLocal(Snap.bUsingSidearm);
		const FVector SightOnWeapon = Snap.WeaponPose.bHasExplicitData
			? Snap.WeaponPose.SightLocal
			: GetWeaponSightLocal(FString(), Snap.bUsingSidearm);
		const FTransform MagTargetOnWeapon = Snap.WeaponPose.bHasExplicitData
			? Snap.WeaponPose.MagTargetLocal
			: GetWeaponMagTargetLocal(Snap.bUsingSidearm);
		FTransform MagazineOnWeapon = Snap.WeaponPose.bHasExplicitData
			? Snap.WeaponPose.MagazineLocal
			: MagTargetOnWeapon;

		// Apply moving Foregrip_L offset on bolt bone (e.g. Door Opener / Schleuse up to -3.35 cm along -X).
		float ActivePumpOffsetCm = 0.f;
		if (Snap.bHasLiveForegripBoneDelta && !Snap.LiveForegripBoneDeltaCm.IsNearlyZero(0.01f))
		{
			FVector ClampedDelta = Snap.LiveForegripBoneDeltaCm;
			if (Snap.WeaponPose.PumpTravelCm > 0.f)
			{
				ClampedDelta.X = FMath::Clamp(static_cast<float>(ClampedDelta.X), -Snap.WeaponPose.PumpTravelCm, 0.5f);
			}
			ForegripOnWeapon.AddToTranslation(ClampedDelta);
			ActivePumpOffsetCm = static_cast<float>(ClampedDelta.X);
		}
		else if (Snap.WeaponPose.bHasExplicitData && Snap.WeaponPose.PumpTravelCm > 0.f)
		{
			ActivePumpOffsetCm = ComputePumpBoltTravelOffsetCm(
				Snap.FireElapsedSeconds,
				Snap.WeaponPose.FireClipSeconds,
				Snap.WeaponPose.FireEjectSeconds,
				Snap.bReloading,
				Snap.ReloadProgress01,
				Snap.WeaponPose.ReloadClipSeconds,
				Snap.WeaponPose.PumpTravelCm);
			ForegripOnWeapon.AddToTranslation(FVector(ActivePumpOffsetCm, 0.f, 0.f));
		}
		Out.ActivePumpTravelOffsetCm = ActivePumpOffsetCm;

		if (Snap.bHasLiveMagazineBoneDelta)
		{
			MagazineOnWeapon.AddToTranslation(Snap.LiveMagazineBoneDeltaCm);
		}
		Out.LeftHandForegripWeight = 0.f;

		// 2. Spine, Clavicles, Neck & Head orientation (exact quaternion chain shared with ApplySolvedPoseToCompactPose)
		const FRotator AimRot(AimPitch, AimYaw, 0.f);
		const FQuat AimQuat = AimRot.Quaternion().GetNormalized();
		const FVector AimFwd = AimQuat.RotateVector(FVector::ForwardVector);
		const FVector AimRight = AimQuat.RotateVector(FVector::RightVector);
		const FVector AimUp = AimQuat.RotateVector(FVector::UpVector);

		FQuat ChestDeltaQuat = Out.PelvisDeltaQuat;
		FQuat ClavLDeltaQuat = ChestDeltaQuat;
		FQuat ClavRDeltaQuat = ChestDeltaQuat;
		FQuat Neck1DeltaQuat = ChestDeltaQuat;
		FQuat Neck2DeltaQuat = ChestDeltaQuat;
		FQuat HeadDeltaQuat = ChestDeltaQuat;
		float SolvedHeadRollDeg = 0.f;
		float ActiveStockVerticalOffsetCm = 0.f;
		float ActiveStockLateralOffsetCm = 0.f;

		if (bDowned || bRoll)
		{
			Out.SpineRot = FRotator::ZeroRotator;
			Out.HeadRot = FRotator::ZeroRotator;
		}
		else if (bClimb)
		{
			Out.SpineRot = FRotator(5.f, 0.f, FMath::Sin(Snap.ClimbHeightCm * 0.045f) * 6.f);
			Out.HeadRot = FRotator(FMath::Clamp(AimPitch * 0.4f, -25.f, 35.f), 0.f, 0.f);
			ChestDeltaQuat = (Out.PelvisDeltaQuat * Out.SpineRot.Quaternion()).GetNormalized();
			ClavLDeltaQuat = ChestDeltaQuat;
			ClavRDeltaQuat = ChestDeltaQuat;
			Neck1DeltaQuat = (ChestDeltaQuat * FRotator(Out.HeadRot.Pitch * 0.4f, 0.f, 0.f).Quaternion()).GetNormalized();
			Neck2DeltaQuat = (ChestDeltaQuat * FRotator(Out.HeadRot.Pitch * 0.7f, 0.f, 0.f).Quaternion()).GetNormalized();
			HeadDeltaQuat = (ChestDeltaQuat * Out.HeadRot.Quaternion()).GetNormalized();
		}
		else if (bSimplifiedFar || !Snap.bHasWeapon || bSlide)
		{
			// Cheap distant / unarmed / slide upper body (no iterative solver on DetailTier::Far).
			const float SpineBreath = bMoving ? 0.4f * Breath : 1.2f * Breath;
			const float SpinePitchBase = bCrouched ? 6.f : 0.f;
			const float CombatTurnYaw = Snap.bHasWeapon ? (Snap.bUsingSidearm ? 12.f : 22.f) : 0.f;
			if (bProne)
			{
				// Distant / unarmed prone lies flat on belly with gently raised upper chest (no push-up, no chest dip).
				const float ProneFarYaw = Snap.bHasWeapon ? (Snap.bUsingSidearm ? 14.f : 28.f) : 0.f;
				ChestDeltaQuat = (AimQuat * FRotator(-12.f + SpineBreath * 0.5f, ProneFarYaw, 0.f).Quaternion()).GetNormalized();
				Out.SpineRot = (Out.PelvisDeltaQuat.Inverse() * ChestDeltaQuat).GetNormalized().Rotator();
				Out.HeadRot = (ChestDeltaQuat.Inverse() * AimQuat).GetNormalized().Rotator();
			}
			else if (bSlide)
			{
				// Keep chest upright enough during a baseball slide.
				Out.SpineRot = FRotator(SpinePitchBase + AimPitch * 0.55f + SpineBreath, AimYaw * 0.55f + CombatTurnYaw, 0.f);
				Out.HeadRot = FRotator(AimPitch * 0.45f, AimYaw * 0.45f - CombatTurnYaw * 0.65f, 0.f);
				ChestDeltaQuat = FRotator(14.f + AimPitch * 0.35f, AimYaw * 0.55f + CombatTurnYaw, 0.f).Quaternion().GetNormalized();
			}
			else
			{
				Out.SpineRot = FRotator(SpinePitchBase + AimPitch * 0.55f + SpineBreath, AimYaw * 0.55f + CombatTurnYaw, 0.f);
				Out.HeadRot = FRotator(AimPitch * 0.45f, AimYaw * 0.45f - CombatTurnYaw * 0.65f, 0.f);
				ChestDeltaQuat = (Out.PelvisDeltaQuat * Out.SpineRot.Quaternion()).GetNormalized();
			}
			ClavLDeltaQuat = ChestDeltaQuat;
			ClavRDeltaQuat = ChestDeltaQuat;
			Neck1DeltaQuat = FQuat::Slerp(ChestDeltaQuat, AimQuat, 0.4f).GetNormalized();
			Neck2DeltaQuat = FQuat::Slerp(ChestDeltaQuat, AimQuat, 0.75f).GetNormalized();
			HeadDeltaQuat = AimQuat;
		}
		else
		{
			// Full / Mid armed aiming & hip posture solver (smoothly blended by AimSmooth).
			const float BreathScale = (bMoving ? 0.35f : 1.0f) * (1.f - 0.85f * AimSmooth);
			const float SpineBreath = Breath * 0.8f * BreathScale;
			const float BaseChestPitch = bProne ? -12.f : (bCrouched ? -4.f : -2.f);

			float ChestYawInAim = bProne ? 28.f : 26.f;
			float ChestPitchInAim = BaseChestPitch + SpineBreath;
			float ChestRollInAim = 0.f;
			float ClavRYaw = bProne ? -8.f : 0.f;
			float ClavRPitch = bProne ? 4.f : 0.f;
			float ClavRRoll = bProne ? 14.f : 0.f;
			float ClavLYaw = bProne ? 26.f : 0.f;
			float ClavLPitch = bProne ? 4.f : 0.f;
			float ClavLRoll = bProne ? -20.f : 0.f;
			float NeckPitchInAim = bProne ? -14.f : 0.f;
			float Neck1PitchInAim = NeckPitchInAim * (bProne ? 0.65f : 0.5f);
			float HeadRollInAim = 0.f;

			if (bWeaponHasStock)
			{
				const float WeaponMaxSlideRearCm = FMath::Clamp(Snap.WeaponPose.MaxForegripSlideRearCm, 0.f, MaxAimForegripSlideRearCm);
				FCharAnimLongGunAimSolution AimSol;
				AimSol.ChestPitchDeg = BaseChestPitch;
				if (AimSmooth > KINDA_SMALL_NUMBER)
				{
					int32 EvalCount = 0;
					if (bUseAimPitchLut)
					{
						Out.bUsedAimPoseLut = true;
						AimSol = FCharAnimAimLutCache::Get().LookupOrBuildAndSample(
							AimPitch,
							BaseChestPitch,
							HeightScale,
							PronePelvisHeightCm,
							ProneChestHeightCm,
							ProneElbowHeightCm,
							ShoulderRFromClavR,
							EyeFromHead,
							StockOnWeapon,
							StaticForegripOnWeapon,
							SightOnWeapon,
							WeaponRLocalToHandR,
							PalmLLocalToHandL,
							WeaponMaxSlideRearCm,
							Snap.bUseSoftJointLimitPenalty,
							bProne,
							&EvalCount);
					}
					else
					{
						Out.bUsedAimPoseLut = false;
						AimSol = bProne
							? CharAnim_SolveProneLongGunAimParams(
								HeightScale,
								PronePelvisHeightCm,
								ProneChestHeightCm,
								ProneElbowHeightCm,
								ShoulderRFromClavR,
								EyeFromHead,
								StockOnWeapon,
								StaticForegripOnWeapon,
								SightOnWeapon,
								WeaponRLocalToHandR,
								PalmLLocalToHandL,
								WeaponMaxSlideRearCm,
								&EvalCount)
							: CharAnim_SolveLongGunAimParams(
								BaseChestPitch,
								HeightScale,
								ShoulderRFromClavR,
								EyeFromHead,
								StockOnWeapon,
								StaticForegripOnWeapon,
								SightOnWeapon,
								WeaponRLocalToHandR,
								PalmLLocalToHandL,
								WeaponMaxSlideRearCm,
								Snap.bUseSoftJointLimitPenalty,
								&EvalCount);
					}
					Out.AimSolverEvalCount = EvalCount;
				}
				const float ActiveSlideX = FMath::Lerp(0.f, FMath::Clamp(AimSol.ForegripSlideXCm, -WeaponMaxSlideRearCm, 0.f), AimSmooth);
				Out.ActiveForegripSlideXCm = ActiveSlideX;
				if (!FMath::IsNearlyZero(ActiveSlideX, 1e-4f))
				{
					ForegripOnWeapon.AddToTranslation(FVector(static_cast<double>(ActiveSlideX), 0.0, 0.0));
				}
				if (bProne)
				{
					ChestPitchInAim = FMath::Lerp(BaseChestPitch, AimSol.ChestPitchDeg, AimSmooth) + SpineBreath;
					ChestYawInAim = FMath::Lerp(28.f, AimSol.ChestYawDeg, AimSmooth);
					ChestRollInAim = FMath::Lerp(0.f, AimSol.ChestRollDeg, AimSmooth);
					ClavRYaw = FMath::Lerp(-8.f, AimSol.ClavicleRYawDeg, AimSmooth);
					ClavRPitch = FMath::Lerp(4.f, AimSol.ClavicleRPitchDeg, AimSmooth);
					ClavRRoll = FMath::Lerp(14.f, AimSol.ClavicleRRollDeg, AimSmooth);
					ClavLYaw = FMath::Lerp(26.f, AimSol.ClavicleLYawDeg, AimSmooth);
					ClavLPitch = FMath::Lerp(4.f, AimSol.ClavicleLPitchDeg, AimSmooth);
					ClavLRoll = FMath::Lerp(-20.f, AimSol.ClavicleLRollDeg, AimSmooth);
					NeckPitchInAim = FMath::Lerp(-14.f, AimSol.NeckPitchDeg, AimSmooth);
					Neck1PitchInAim = NeckPitchInAim * 0.65f;
					HeadRollInAim = FMath::Lerp(0.f, AimSol.HeadRollDeg, AimSmooth);
					ActiveStockVerticalOffsetCm = FMath::Lerp(0.f, AimSol.StockVerticalOffsetCm, AimSmooth);
					ActiveStockLateralOffsetCm = FMath::Lerp(0.f, AimSol.StockLateralOffsetCm, AimSmooth);
				}
				else
				{
					ChestYawInAim = FMath::Lerp(26.f, AimSol.ChestYawDeg, AimSmooth);
					ChestPitchInAim = BaseChestPitch + SpineBreath;
					ChestRollInAim = FMath::Lerp(0.f, AimSol.ChestRollDeg, AimSmooth);
					ClavRYaw = FMath::Lerp(0.f, AimSol.ClavicleRYawDeg, AimSmooth);
					ClavRPitch = FMath::Lerp(0.f, AimSol.ClavicleRPitchDeg, AimSmooth);
					ClavRRoll = FMath::Lerp(0.f, AimSol.ClavicleRRollDeg, AimSmooth);
					ClavLYaw = FMath::Lerp(0.f, AimSol.ClavicleLYawDeg, AimSmooth);
					ClavLPitch = 0.f;
					ClavLRoll = 0.f;
					NeckPitchInAim = FMath::Lerp(0.f, AimSol.NeckPitchDeg, AimSmooth);
					Neck1PitchInAim = NeckPitchInAim * 0.5f;
					HeadRollInAim = FMath::Lerp(0.f, AimSol.HeadRollDeg, AimSmooth);
				}
			}
			else if (bProne)
			{
				// Sidearm (Pistol) prone: chest pitched -12 deg (lifts lower chest armor plate +4.5 cm vs f6a4f5f's -20 deg)
				// with depressed shoulders and forward-craned neck planting BOTH elbows onto ProneElbowHeightCm (8.5 cm).
				ChestYawInAim = FMath::Lerp(14.f, 18.f, AimSmooth);
				ChestPitchInAim = FMath::Lerp(-10.f, -12.f, AimSmooth) + SpineBreath;
				ChestRollInAim = FMath::Lerp(0.f, -11.f, AimSmooth);
				ClavRYaw = FMath::Lerp(-8.f, -16.f, AimSmooth);
				ClavRPitch = FMath::Lerp(4.f, -14.f, AimSmooth);
				ClavRRoll = FMath::Lerp(14.f, 22.f, AimSmooth);
				ClavLYaw = FMath::Lerp(26.f, 34.f, AimSmooth);
				ClavLPitch = FMath::Lerp(4.f, 6.f, AimSmooth);
				ClavLRoll = FMath::Lerp(-20.f, -24.f, AimSmooth);
				Neck1PitchInAim = FMath::Lerp(-12.f, -34.f, AimSmooth);
				NeckPitchInAim = FMath::Lerp(-16.f, -44.f, AimSmooth);
				HeadRollInAim = 0.f;
			}
			else
			{
				// Sidearm (Pistol) upright: clean two-handed isosceles/Weaver stance with zero head roll.
				ChestYawInAim = FMath::Lerp(14.f, 12.f, AimSmooth);
				ChestPitchInAim = BaseChestPitch + SpineBreath;
				ChestRollInAim = 0.f;
				ClavRYaw = FMath::Lerp(0.f, -8.f, AimSmooth);
				ClavRPitch = 0.f;
				ClavRRoll = 0.f;
				ClavLYaw = FMath::Lerp(0.f, 8.f, AimSmooth);
				ClavLPitch = 0.f;
				ClavLRoll = 0.f;
				NeckPitchInAim = FMath::Lerp(0.f, -4.f, AimSmooth);
				Neck1PitchInAim = NeckPitchInAim * 0.5f;
				HeadRollInAim = 0.f;
			}

			SolvedHeadRollDeg = FMath::Clamp(HeadRollInAim, -MaxAimHeadRollDeg, MaxAimHeadRollDeg);

			const FQuat ChestInAim = FRotator(ChestPitchInAim, ChestYawInAim, ChestRollInAim).Quaternion().GetNormalized();
			ChestDeltaQuat = (AimQuat * ChestInAim).GetNormalized();
			ClavRDeltaQuat = (ChestDeltaQuat * FRotator(ClavRPitch, ClavRYaw, ClavRRoll).Quaternion()).GetNormalized();
			ClavLDeltaQuat = (ChestDeltaQuat * FRotator(ClavLPitch, ClavLYaw, ClavLRoll).Quaternion()).GetNormalized();
			Neck1DeltaQuat = (AimQuat * FRotator(Neck1PitchInAim, 0.f, SolvedHeadRollDeg * 0.5f).Quaternion()).GetNormalized();
			Neck2DeltaQuat = (AimQuat * FRotator(NeckPitchInAim, 0.f, SolvedHeadRollDeg).Quaternion()).GetNormalized();
			HeadDeltaQuat = (AimQuat * FRotator(0.f, 0.f, SolvedHeadRollDeg).Quaternion()).GetNormalized();

			Out.SpineRot = (Out.PelvisDeltaQuat.Inverse() * ChestDeltaQuat).GetNormalized().Rotator();
			Out.HeadRot = (ChestDeltaQuat.Inverse() * HeadDeltaQuat).GetNormalized().Rotator();
		}

		// Forward kinematics along pelvis -> spine_01..05 -> clavicles / upperarms & neck_01 -> neck_02 -> head -> Eye_R
		{
			// Prone uses a low lumbar arch so pelvis/belly (spine_01..03) rest flat on Z = 0 while upper chest lifts slightly.
			FVector CurPos = Out.PelvisPos;
			FQuat CurQuat = Out.PelvisDeltaQuat;
			for (int32 i = 0; i < 5; ++i)
			{
				const float Alpha = bProne ? CharAnim_ProneSpineAlphas[i] : (static_cast<float>(i + 1) / 5.0f);
				CurPos = CurPos + CurQuat.RotateVector(SpineSegmentOffsets[i]);
				Out.SpinePos[i] = CurPos;
				Out.SpineDeltaQuat[i] = FQuat::Slerp(Out.PelvisDeltaQuat, ChestDeltaQuat, Alpha).GetNormalized();
				CurQuat = Out.SpineDeltaQuat[i];
			}
			const FVector Spine05Pos = Out.SpinePos[4];
			Out.ClaviclePos[0] = Spine05Pos + ChestDeltaQuat.RotateVector(RestClavL);
			Out.ClaviclePos[1] = Spine05Pos + ChestDeltaQuat.RotateVector(RestClavR);
			Out.ClavicleDeltaQuat[0] = ClavLDeltaQuat;
			Out.ClavicleDeltaQuat[1] = ClavRDeltaQuat;

			Out.ShoulderPos[0] = Out.ClaviclePos[0] + ClavLDeltaQuat.RotateVector(RestUALFromClav);
			Out.ShoulderPos[1] = Out.ClaviclePos[1] + ClavRDeltaQuat.RotateVector(RestUARFromClav);
			Out.ShoulderRContactCS = Out.ClaviclePos[1] + ClavRDeltaQuat.RotateVector(ShoulderRFromClavR);

			Out.NeckPos[0] = Spine05Pos + ChestDeltaQuat.RotateVector(RestNeck1FromS5);
			Out.NeckDeltaQuat[0] = Neck1DeltaQuat;
			Out.NeckPos[1] = Out.NeckPos[0] + Neck1DeltaQuat.RotateVector(RestNeck2FromN1);
			Out.NeckDeltaQuat[1] = Neck2DeltaQuat;
			Out.HeadPos = Out.NeckPos[1] + Neck2DeltaQuat.RotateVector(RestHeadFromN2);
			Out.HeadDeltaQuat = HeadDeltaQuat;
			Out.EyePosCS = Out.HeadPos + HeadDeltaQuat.RotateVector(EyeFromHead);

			Out.HeadRollDeg = SolvedHeadRollDeg;
			const FRotator HeadVsChestRot = (ChestDeltaQuat.Inverse() * HeadDeltaQuat).GetNormalized().Rotator();
			Out.NeckHeadYawVsTorsoDeg = static_cast<float>(FMath::Abs(FRotator::NormalizeAxis(HeadVsChestRot.Yaw)));
			const FVector HeadFwd = HeadDeltaQuat.RotateVector(FVector::ForwardVector);
			const double GazeDot = FMath::Clamp(FVector::DotProduct(HeadFwd, AimFwd), -1.0, 1.0);
			Out.GazeErrorDeg = static_cast<float>(FMath::RadiansToDegrees(FMath::Acos(GazeDot)));
		}

		// 3. Legs & grounded Foot IK (no foot sliding, <= 2 cm ground error in all grounded stances)
		const float HalfHipY = 12.0f;
		const float StanceFootY = bCrouched ? 19.f : 17.f;

		FVector MoveDir2D(Snap.ForwardSpeedCmS, Snap.RightSpeedCmS, 0.f);
		if (!MoveDir2D.Normalize())
		{
			MoveDir2D = FVector::ForwardVector;
		}
		const float SpeedAlpha = FMath::Clamp(Snap.GroundSpeedCmS / 35.f, 0.f, 1.f);

		for (int32 Side = 0; Side < 2; ++Side)
		{
			const float Sign = (Side == 0) ? -1.f : 1.f; // 0 = left (-Y), 1 = right (+Y)
			const float GroundZ = Snap.bFootGroundValid[Side] ? Snap.FootGroundDeltaZ[Side] : 0.f;
			Out.FootGroundTargetZ[Side] = GroundZ;

			const FVector LocalHipOffset(0.f, Sign * HalfHipY, 0.f);
			Out.HipPos[Side] = Out.PelvisPos + Out.PelvisRot.RotateVector(LocalHipOffset);

			FVector TargetAnkle(0.f, Sign * StanceFootY, GroundZ + AnkleToSoleHeightCm);
			float StanceWeight = 1.f;

			if (bDowned)
			{
				TargetAnkle = FVector(-76.f, Sign * 16.f, GroundZ + AnkleToSoleHeightCm);
				StanceWeight = 1.f;
			}
			else if (bProne)
			{
				// Round 6 prone legs: thighs & knees lie flat on floor, legs slightly spread, feet flat pointing outward;
				// crawling uses an alternating horizontal frog-kick sweep along Z = 0.
				const float BodyYawRad = FMath::DegreesToRadians(PelvisYaw);
				const FVector BodyBack(-FMath::Cos(BodyYawRad), -FMath::Sin(BodyYawRad), 0.0);
				const FVector BodySide(-FMath::Sin(BodyYawRad), FMath::Cos(BodyYawRad), 0.0);
				const float CrawlPhase = bMoving ? FMath::Sin((Snap.GaitCycle01 + Side * 0.5f) * UE_TWO_PI) : 0.f;
				const float CrawlPull = FMath::Max(0.f, CrawlPhase);
				const float BackDist = 78.f - CrawlPull * 16.f;
				const float SpreadDist = 26.f + CrawlPull * 10.f;
				const FVector ProneFootXY = Out.PelvisPos + BodyBack * BackDist + BodySide * (Sign * SpreadDist);
				TargetAnkle = FVector(ProneFootXY.X, ProneFootXY.Y, GroundZ + ProneFootHeightCm);
				Out.FootDeltaQuat[Side] = CharAnim_MakeProneFootDeltaQuat(Sign, PelvisYaw);
				Out.bHasExplicitFootRotation = true;
				StanceWeight = 1.f;
			}
			else if (bSlide)
			{
				TargetAnkle = FVector(Side == 0 ? 52.f : 22.f, Sign * 16.f, GroundZ + AnkleToSoleHeightCm);
				StanceWeight = 1.f;
			}
			else if (bAir)
			{
				// Tucked airborne legs (no ground pin while jumping)
				TargetAnkle = FVector(Side == 0 ? 18.f : -16.f, Sign * 17.f, FMath::Max(AnkleToSoleHeightCm + 18.f, Out.PelvisPos.Z - 64.f));
				StanceWeight = 0.f;
			}
			else if (bRoll)
			{
				TargetAnkle = Out.PelvisPos + Out.PelvisRot.RotateVector(FVector(12.f, Sign * 16.f, -44.f));
				StanceWeight = 0.f;
			}
			else if (bClimb)
			{
				const float Phase = FMath::Fmod(FMath::Abs(Snap.ClimbHeightCm / 68.f) + Side * 0.5f, 1.f);
				const float StepZ = FMath::Sin(Phase * UE_TWO_PI) * 20.f;
				const float StepX = 16.f + FMath::Max(0.f, FMath::Cos(Phase * UE_TWO_PI)) * 8.f;
				TargetAnkle = FVector(StepX, Sign * 16.f, FMath::Max(AnkleToSoleHeightCm, 26.f + StepZ));
				StanceWeight = 0.f;
			}
			else
			{
				// Grounded standing / 360-deg walk / run / crouch / standup
				const float Phase = FMath::Fmod(FMath::Abs(Snap.GaitCycle01 + Side * 0.5f), 1.f);
				const float IdleFootX = (Side == 0) ? 10.f : -10.f; // Slight combat foot stagger at idle
				if (bMoving && SpeedAlpha > 0.05f)
				{
					// [0.0..0.5]: planted stance moving linearly from +StrideHalf to -StrideHalf (0 foot slide!)
					// [0.5..1.0]: smooth swing forward from -StrideHalf to +StrideHalf with parabolic foot lift.
					float Along = 0.f;
					float LiftZ = 0.f;
					if (Phase < 0.5f)
					{
						const float StanceT = Phase * 2.f;
						Along = FMath::Lerp(StrideHalf, -StrideHalf, StanceT);
						LiftZ = 0.f;
						StanceWeight = 1.f;
					}
					else
					{
						const float SwingT = (Phase - 0.5f) * 2.f;
						const float SmoothSwing = FMath::SmoothStep(0.f, 1.f, SwingT);
						Along = FMath::Lerp(-StrideHalf, StrideHalf, SmoothSwing);
						LiftZ = FMath::Sin(SwingT * PI) * (bRunning ? 22.f : (bCrouched ? 12.f : 15.f));
						StanceWeight = 0.f;
					}
					const FVector Horiz = MoveDir2D * (Along * SpeedAlpha);
					TargetAnkle = FVector(
						FMath::Lerp(IdleFootX, Horiz.X, SpeedAlpha),
						Sign * StanceFootY + Horiz.Y,
						GroundZ + AnkleToSoleHeightCm + LiftZ * SpeedAlpha);
				}
				else
				{
					TargetAnkle = FVector(IdleFootX, Sign * StanceFootY, GroundZ + AnkleToSoleHeightCm);
					StanceWeight = 1.f;
				}
			}

			// Knee bends forward/slightly outward upright, or rests at GroundZ + ProneKneeHeightCm flaring outward when prone.
			if (bProne)
			{
				const float BodyYawRad = FMath::DegreesToRadians(PelvisYaw);
				const FVector BodySide(-FMath::Sin(BodyYawRad), FMath::Cos(BodyYawRad), 0.0);
				CharAnim_SolveProneElbowOnFloorIk(
					Out.HipPos[Side],
					LegUpperLengthCm,
					LegLowerLengthCm,
					TargetAnkle,
					BodySide * Sign,
					GroundZ + ProneKneeHeightCm,
					Out.KneePos[Side],
					Out.FootPos[Side]);
			}
			else
			{
				const FVector KneeHint = (FVector(1.0f, Sign * 0.18f, 0.08f)).GetSafeNormal();
				SolveAnalyticalLimbIk(
					Out.HipPos[Side],
					LegUpperLengthCm,
					LegLowerLengthCm,
					TargetAnkle,
					KneeHint,
					Out.KneePos[Side],
					Out.FootPos[Side]);
			}

			const float FootGroundClearance = bProne ? ProneFootHeightCm : AnkleToSoleHeightCm;
			Out.FootSoleZ[Side] = Out.FootPos[Side].Z - FootGroundClearance;
			Out.FootStanceWeight[Side] = StanceWeight;

			if (StanceWeight > 0.5f)
			{
				const float Err = FMath::Abs(Out.FootSoleZ[Side] - GroundZ);
				Out.MaxStanceFootGroundErrorCm = FMath::Max(Out.MaxStanceFootGroundErrorCm, Err);
			}
		}

		// 4. Arms & Weapon Placement (exact stand.md left-hand formula: PalmLocal.Inverse() * ForegripInSpare)
		const FVector ChestCenter = Out.SpinePos[4];
		if (bDowned || bRoll)
		{
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const float Sign = (Side == 0) ? -1.f : 1.f;
				const FVector HandTgt = Out.ShoulderPos[Side] + FVector(bRoll ? 18.f : -6.f, Sign * 16.f, bRoll ? -10.f : -20.f);
				const FVector ElbowHint = FVector(-0.3f, Sign * 0.85f, -0.4f).GetSafeNormal();
				SolveAnalyticalLimbIk(Out.ShoulderPos[Side], ArmUpperLen, ArmLowerLen, HandTgt, ElbowHint, Out.ElbowPos[Side], Out.HandPos[Side]);
				Out.HandTransformCS[Side] = FTransform(ChestDeltaQuat, Out.HandPos[Side]);
			}
			Out.WeaponTransformCS = WeaponRLocalToHandR * Out.HandTransformCS[1];
			Out.WeaponGripRCS = Out.WeaponTransformCS;
			Out.WeaponForegripLCS = ForegripOnWeapon * Out.WeaponTransformCS;
			Out.WeaponMagTargetCS = MagTargetOnWeapon * Out.WeaponTransformCS;
			Out.WeaponMagazineCS = MagazineOnWeapon * Out.WeaponTransformCS;
			Out.PalmLCS = PalmLLocalToHandL * Out.HandTransformCS[0];
			return Out;
		}

		if (bClimb)
		{
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const float Sign = (Side == 0) ? -1.f : 1.f;
				const float Phase = FMath::Fmod(FMath::Abs(Snap.ClimbHeightCm / 68.f) + Side * 0.5f, 1.f);
				const float ReachZ = 12.f + FMath::Sin(Phase * UE_TWO_PI) * 20.f;
				const FVector HandTgt = Out.ShoulderPos[Side] + FVector(26.f, Sign * -4.f, ReachZ);
				const FVector ElbowHint = FVector(-0.2f, Sign * 0.85f, -0.45f).GetSafeNormal();
				SolveAnalyticalLimbIk(Out.ShoulderPos[Side], ArmUpperLen, ArmLowerLen, HandTgt, ElbowHint, Out.ElbowPos[Side], Out.HandPos[Side]);
				Out.HandTransformCS[Side] = FTransform(FRotator::ZeroRotator, Out.HandPos[Side]);
			}
			Out.WeaponTransformCS = WeaponRLocalToHandR * Out.HandTransformCS[1];
			Out.WeaponGripRCS = Out.WeaponTransformCS;
			Out.WeaponForegripLCS = ForegripOnWeapon * Out.WeaponTransformCS;
			Out.WeaponMagTargetCS = MagTargetOnWeapon * Out.WeaponTransformCS;
			Out.WeaponMagazineCS = MagazineOnWeapon * Out.WeaponTransformCS;
			Out.PalmLCS = PalmLLocalToHandL * Out.HandTransformCS[0];
			return Out;
		}

		if (!Snap.bHasWeapon)
		{
			// Unarmed NPC / worker / crate-carrying arms (uses workplace hand targets if provided)
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const float Sign = (Side == 0) ? -1.f : 1.f;
				FVector HandTgt;
				if (Snap.bHasNpcHandTargets)
				{
					HandTgt = (Side == 0) ? Snap.NpcLeftHandTargetCS : Snap.NpcRightHandTargetCS;
				}
				else if (Snap.NpcActivity == EOutpostNpcActivity::CarryingCrates)
				{
					HandTgt = ChestCenter + FVector(28.f, Sign * 18.f, -14.f);
				}
				else
				{
					const float ArmSwing = bMoving ? FMath::Sin((Snap.GaitCycle01 + Side * 0.5f) * UE_TWO_PI) * (bRunning ? 24.f : 13.f) : 0.f;
					HandTgt = Out.ShoulderPos[Side] + FVector(6.f - ArmSwing, Sign * 8.f, -38.f);
				}
				const FVector ElbowHint = FVector(-0.35f, Sign * 0.8f, -0.45f).GetSafeNormal();
				SolveAnalyticalLimbIk(Out.ShoulderPos[Side], ArmUpperLen, ArmLowerLen, HandTgt, ElbowHint, Out.ElbowPos[Side], Out.HandPos[Side]);
				Out.HandTransformCS[Side] = FTransform(ChestDeltaQuat, Out.HandPos[Side]);
			}
			Out.WeaponTransformCS = WeaponRLocalToHandR * Out.HandTransformCS[1];
			Out.WeaponGripRCS = Out.WeaponTransformCS;
			Out.WeaponForegripLCS = ForegripOnWeapon * Out.WeaponTransformCS;
			Out.WeaponMagTargetCS = MagTargetOnWeapon * Out.WeaponTransformCS;
			Out.WeaponMagazineCS = MagazineOnWeapon * Out.WeaponTransformCS;
			Out.PalmLCS = PalmLLocalToHandL * Out.HandTransformCS[0];
			return Out;
		}

		// --- Armed posture (Long Gun or Pistol): smooth Hip <-> Aim blend ---
		const float LongForegripPullback = (!Snap.bUsingSidearm && Snap.WeaponPose.bHasExplicitData)
			? FMath::Clamp(static_cast<float>(ForegripOnWeapon.GetLocation().X) - 30.0f, 0.f, 14.f)
			: 0.f;
		float HipForwardDist = Snap.bUsingSidearm ? 30.f : (16.5f - LongForegripPullback * 0.92f);
		float HipRightOffset = Snap.bUsingSidearm ? -7.f : (-4.5f - LongForegripPullback * 0.15f);
		float HipUpOffset = Snap.bUsingSidearm ? -10.f : -9.5f;

		if (bRunning && AimSmooth < 0.5f)
		{
			const float RunW = 1.f - AimSmooth * 2.f;
			HipForwardDist -= 2.5f * RunW;
			HipUpOffset -= 4.f * RunW;
		}
		else if (bProne)
		{
			// Low prone hip/crawl hold keeping BOTH armored elbows planted solidly at ProneElbowHeightCm (8.5 cm)
			// while keeping weapon and magazine well clear of Z = 0.
			const float CrawlArmShift = bMoving ? FMath::Sin(Snap.GaitCycle01 * UE_TWO_PI) * 2.0f : 0.f;
			HipForwardDist = (Snap.bUsingSidearm ? 18.f : (19.0f - LongForegripPullback * 0.50f)) + CrawlArmShift;
			HipRightOffset = Snap.bUsingSidearm ? -7.f : (-5.0f - LongForegripPullback * 0.15f);
			HipUpOffset = Snap.bUsingSidearm ? 1.0f : 2.0f;
		}

		const float BreathWeaponZ = Breath * 0.45f * (1.f - 0.85f * AimSmooth);
		const float KickBackCm = FMath::Clamp(Snap.RecoilKick, 0.f, 1.f) * 2.8f;

		const FVector HipGripPos = Out.ShoulderPos[1]
			+ AimFwd * (HipForwardDist - KickBackCm)
			+ AimRight * HipRightOffset
			+ AimUp * (HipUpOffset + BreathWeaponZ);

		FVector AimGripPos = HipGripPos;
		if (!bSimplifiedFar && AimSmooth > KINDA_SMALL_NUMBER)
		{
			if (bWeaponHasStock)
			{
				// Long gun aiming: place Stock at rotated Shoulder_R contact point (with <= 3.9 cm 2D pocket allowance in Prone).
				const FVector StockTargetCS = Out.ShoulderRContactCS
					+ AimRight * ActiveStockLateralOffsetCm
					+ AimUp * ActiveStockVerticalOffsetCm;
				AimGripPos = StockTargetCS
					- AimQuat.RotateVector(StockOnWeapon.GetLocation())
					- AimFwd * KickBackCm;
			}
			else if (bProne)
			{
				// Pistol prone aiming: bent-elbow floor-planted stance (<= 4 cm vertical eye-to-sight relaxation so both elbows rest on Z = 0).
				const float PronePistolRelief = 13.0f * HeightScale;
				const float PronePistolVertDrop = 3.8f * HeightScale;
				AimGripPos = Out.EyePosCS
					+ AimFwd * (PronePistolRelief - KickBackCm)
					- AimUp * PronePistolVertDrop
					- AimQuat.RotateVector(SightOnWeapon);
			}
			else
			{
				// Pistol upright aiming (no stock): place Sight directly on EyePosCS + AimFwd * Relief within comfortable arm reach!
				float ReliefCm = 40.f * HeightScale;
				const float ComfortLimit = ArmTotalLen * 0.88f;
				const FTransform WeaponRInv = WeaponRLocalToHandR.Inverse();
				const FTransform PalmLInv = PalmLLocalToHandL.Inverse();
				for (int32 Iter = 0; Iter < 4; ++Iter)
				{
					const FVector CandGrip = Out.EyePosCS + AimFwd * (ReliefCm - KickBackCm) - AimQuat.RotateVector(SightOnWeapon);
					const FTransform CandWep(AimQuat, CandGrip, FVector::OneVector);
					const FTransform CandHandR = WeaponRInv * CandWep;
					const FTransform CandHandL = PalmLInv * (ForegripOnWeapon * CandWep);
					const float MaxArmDist = FMath::Max(
						static_cast<float>(FVector::Dist(CandHandR.GetLocation(), Out.ShoulderPos[1])),
						static_cast<float>(FVector::Dist(CandHandL.GetLocation(), Out.ShoulderPos[0])));
					AimGripPos = CandGrip;
					if (MaxArmDist <= ComfortLimit)
					{
						break;
					}
					ReliefCm = FMath::Max(18.f * HeightScale, ReliefCm - (MaxArmDist - ComfortLimit) - 0.5f);
				}
			}
		}

		const FVector DesiredGripPos = FMath::Lerp(HipGripPos, AimGripPos, AimSmooth);

		FRotator WeaponRot = AimRot;
		if (bRunning && !Snap.bUsingSidearm && AimSmooth < 1.f)
		{
			const float SprintFactor = 1.f - AimSmooth;
			WeaponRot.Yaw -= 18.f * SprintFactor;
			WeaponRot.Pitch -= 10.f * SprintFactor;
		}
		if (Snap.bReloading)
		{
			const float Tilt = FMath::Sin(FMath::Clamp(Snap.ReloadProgress01, 0.f, 1.f) * PI);
			WeaponRot.Roll += Tilt * 24.f;
			WeaponRot.Pitch += Tilt * 12.f;
		}

		FTransform DesiredWeaponCS(WeaponRot.Quaternion().GetNormalized(), DesiredGripPos, FVector::OneVector);

		// Compute desired right wrist transform from Weapon_R local offset: Weapon_CS = WeaponRLocal * HandR_CS => HandR = WeaponRLocal^-1 * Weapon_CS
		FTransform DesiredHandRCS = WeaponRLocalToHandR.Inverse() * DesiredWeaponCS;
		const FVector RightElbowHint = (AimRight * 0.75f - AimUp * 0.55f - AimFwd * 0.35f).GetSafeNormal();
		const float ProneTargetElbowZ = LowestGroundZ + ProneElbowHeightCm;
		if (bProne)
		{
			const FVector RightOutDir = FVector(AimRight.X, AimRight.Y, 0.0).GetSafeNormal();
			CharAnim_SolveProneElbowOnFloorIk(
				Out.ShoulderPos[1],
				ArmUpperLen,
				ArmLowerLen,
				DesiredHandRCS.GetLocation(),
				RightOutDir.IsNearlyZero() ? FVector::RightVector : RightOutDir,
				ProneTargetElbowZ,
				Out.ElbowPos[1],
				Out.HandPos[1]);
		}
		else
		{
			SolveAnalyticalLimbIk(
				Out.ShoulderPos[1],
				ArmUpperLen,
				ArmLowerLen,
				DesiredHandRCS.GetLocation(),
				RightElbowHint,
				Out.ElbowPos[1],
				Out.HandPos[1]);
		}

		Out.HandTransformCS[1] = FTransform(DesiredHandRCS.GetRotation(), Out.HandPos[1], FVector::OneVector);

		// Final authoritative weapon transform attached rigidly to Weapon_R on hand_r (stand.md: "Nur hier das Gewehr fest anbringen").
		Out.WeaponTransformCS = WeaponRLocalToHandR * Out.HandTransformCS[1];
		Out.WeaponGripRCS = DesiredWeaponCS;
		Out.WeaponForegripLCS = ForegripOnWeapon * Out.WeaponTransformCS;
		Out.WeaponMagTargetCS = MagTargetOnWeapon * Out.WeaponTransformCS;
		Out.WeaponMagazineCS = MagazineOnWeapon * Out.WeaponTransformCS;
		Out.RightHandToGripErrorCm = static_cast<float>(FVector::Dist(Out.WeaponTransformCS.GetLocation(), DesiredWeaponCS.GetLocation()));

		// Guarantee left arm ALWAYS retains >= 4% reach reserve (auftrag-zielhaltung.md item 4).
		const FTransform RawLeftWristForForegrip = ComputeLeftWristTargetForForegrip(PalmLLocalToHandL, ForegripOnWeapon, Out.WeaponTransformCS);
		const float LeftReachDist = static_cast<float>(FVector::Dist(Out.ShoulderPos[0], RawLeftWristForForegrip.GetLocation()));
		const float SafeLeftReach = ArmTotalLen * (1.f - MinLeftArmReserveFraction);
		if (LeftReachDist > SafeLeftReach)
		{
			const float PullIn = LeftReachDist - SafeLeftReach + 0.5f;
			const FVector PullDir = (Out.ShoulderPos[0] - RawLeftWristForForegrip.GetLocation()).GetSafeNormal();
			const FVector AdjustedGrip = DesiredGripPos + PullDir * PullIn;
			DesiredWeaponCS.SetLocation(AdjustedGrip);
			DesiredHandRCS = WeaponRLocalToHandR.Inverse() * DesiredWeaponCS;
			if (bProne)
			{
				const FVector RightOutDir = FVector(AimRight.X, AimRight.Y, 0.0).GetSafeNormal();
				CharAnim_SolveProneElbowOnFloorIk(
					Out.ShoulderPos[1],
					ArmUpperLen,
					ArmLowerLen,
					DesiredHandRCS.GetLocation(),
					RightOutDir.IsNearlyZero() ? FVector::RightVector : RightOutDir,
					ProneTargetElbowZ,
					Out.ElbowPos[1],
					Out.HandPos[1]);
			}
			else
			{
				SolveAnalyticalLimbIk(
					Out.ShoulderPos[1],
					ArmUpperLen,
					ArmLowerLen,
					DesiredHandRCS.GetLocation(),
					RightElbowHint,
					Out.ElbowPos[1],
					Out.HandPos[1]);
			}
			Out.HandTransformCS[1] = FTransform(DesiredHandRCS.GetRotation(), Out.HandPos[1], FVector::OneVector);
			Out.WeaponTransformCS = WeaponRLocalToHandR * Out.HandTransformCS[1];
			Out.WeaponGripRCS = DesiredWeaponCS;
			Out.WeaponForegripLCS = ForegripOnWeapon * Out.WeaponTransformCS;
			Out.WeaponMagTargetCS = MagTargetOnWeapon * Out.WeaponTransformCS;
			Out.WeaponMagazineCS = MagazineOnWeapon * Out.WeaponTransformCS;
			Out.RightHandToGripErrorCm = static_cast<float>(FVector::Dist(Out.WeaponTransformCS.GetLocation(), DesiredWeaponCS.GetLocation()));
		}

		// Step 2: Left hand IK — stand.md exact formula for Foregrip_L, cleanly released to magazine during reload!
		float ForegripWeight = 1.f;
		FTransform DesiredLeftPalmTargetCS = Out.WeaponForegripLCS;

		auto BlendTransform = [](const FTransform& A, const FTransform& B, float Alpha) -> FTransform
		{
			const float T = FMath::Clamp(Alpha, 0.f, 1.f);
			return FTransform(
				FQuat::Slerp(A.GetRotation(), B.GetRotation(), T).GetNormalized(),
				FMath::Lerp(A.GetLocation(), B.GetLocation(), T),
				FVector::OneVector);
		};

		if (Snap.bReloading)
		{
			const float P = FMath::Clamp(Snap.ReloadProgress01, 0.f, 1.f);
			const float InsertAt = FMath::Clamp(Snap.ReloadInsertAt, 0.25f, 0.85f);
			// 0.00..0.15: release foregrip -> reach mag; 0.15..InsertAt: dip toward belt pouch & insert mag; InsertAt..1.0: return to foregrip.
			if (P < 0.15f)
			{
				const float Alpha = FMath::SmoothStep(0.f, 1.f, P / 0.15f);
				ForegripWeight = 1.f - Alpha;
				DesiredLeftPalmTargetCS = BlendTransform(Out.WeaponForegripLCS, Out.WeaponMagTargetCS, Alpha);
			}
			else if (P < InsertAt)
			{
				ForegripWeight = 0.f;
				const float MidT = (P - 0.15f) / FMath::Max(0.01f, InsertAt - 0.15f);
				const FTransform BeltPouchCS(
					Out.WeaponMagTargetCS.GetRotation(),
					Out.PelvisPos + FVector(12.f, -18.f, 4.f),
					FVector::OneVector);
				const float PouchBlend = FMath::Sin(MidT * PI);
				DesiredLeftPalmTargetCS = BlendTransform(Out.WeaponMagTargetCS, BeltPouchCS, PouchBlend * 0.85f);
			}
			else if (P < InsertAt + 0.18f)
			{
				// Hold firmly at magazine seat during insertion
				ForegripWeight = 0.f;
				DesiredLeftPalmTargetCS = Out.WeaponMagTargetCS;
			}
			else
			{
				const float ReturnT = FMath::Clamp((P - (InsertAt + 0.18f)) / FMath::Max(0.05f, 1.f - (InsertAt + 0.18f)), 0.f, 1.f);
				const float Alpha = FMath::SmoothStep(0.f, 1.f, ReturnT);
				ForegripWeight = Alpha;
				DesiredLeftPalmTargetCS = BlendTransform(Out.WeaponMagTargetCS, Out.WeaponForegripLCS, Alpha);
			}
		}

		Out.LeftHandForegripWeight = ForegripWeight;
		const FTransform DesiredHandLCS = PalmLLocalToHandL.Inverse() * DesiredLeftPalmTargetCS;
		if (bProne)
		{
			const FVector LeftOutDir = FVector(-AimRight.X, -AimRight.Y, 0.0).GetSafeNormal();
			CharAnim_SolveProneElbowOnFloorIk(
				Out.ShoulderPos[0],
				ArmUpperLen,
				ArmLowerLen,
				DesiredHandLCS.GetLocation(),
				LeftOutDir.IsNearlyZero() ? -FVector::RightVector : LeftOutDir,
				ProneTargetElbowZ,
				Out.ElbowPos[0],
				Out.HandPos[0]);
		}
		else
		{
			// Round 6: flare left elbow slightly further outward on long guns so lowerarm_l cuff clears magazine/box
			// while keeping hand_l position and rotation strictly unchanged.
			const FVector LeftElbowHint = Snap.bUsingSidearm
				? (-AimRight * 0.70f - AimUp * 0.62f - AimFwd * 0.35f).GetSafeNormal()
				: (-AimRight * 0.94f - AimUp * 0.22f - AimFwd * 0.25f).GetSafeNormal();
			SolveAnalyticalLimbIk(
				Out.ShoulderPos[0],
				ArmUpperLen,
				ArmLowerLen,
				DesiredHandLCS.GetLocation(),
				LeftElbowHint,
				Out.ElbowPos[0],
				Out.HandPos[0]);
		}

		Out.HandTransformCS[0] = FTransform(DesiredHandLCS.GetRotation(), Out.HandPos[0], FVector::OneVector);
		Out.PalmLCS = PalmLLocalToHandL * Out.HandTransformCS[0];

		Out.LeftPalmToForegripErrorCm = static_cast<float>(FVector::Dist(Out.PalmLCS.GetLocation(), Out.WeaponForegripLCS.GetLocation()));
		Out.LeftPalmToActiveTargetErrorCm = static_cast<float>(FVector::Dist(Out.PalmLCS.GetLocation(), DesiredLeftPalmTargetCS.GetLocation()));

		// 5. Arm reserve & aiming alignment diagnostics
		Out.LeftArmReachCm = static_cast<float>(FVector::Dist(Out.ShoulderPos[0], Out.HandPos[0]));
		Out.LeftArmReachReservePct = (1.f - Out.LeftArmReachCm / FMath::Max(1.f, ArmTotalLen)) * 100.f;
		Out.RightArmReachCm = static_cast<float>(FVector::Dist(Out.ShoulderPos[1], Out.HandPos[1]));
		Out.RightArmReachReservePct = (1.f - Out.RightArmReachCm / FMath::Max(1.f, ArmTotalLen)) * 100.f;

		Out.WeaponStockCS = bWeaponHasStock
			? Out.WeaponTransformCS.TransformPosition(StockOnWeapon.GetLocation())
			: Out.WeaponTransformCS.GetLocation();
		Out.StockToShoulderErrorCm = bWeaponHasStock
			? static_cast<float>(FVector::Dist(Out.WeaponStockCS, Out.ShoulderRContactCS))
			: 0.f;
		Out.WeaponSightCS = Out.WeaponTransformCS.TransformPosition(SightOnWeapon);

		const FVector WepFwd = Out.WeaponTransformCS.GetRotation().RotateVector(FVector::ForwardVector);
		const FVector WepRight = Out.WeaponTransformCS.GetRotation().RotateVector(FVector::RightVector);
		const FVector WepUp = Out.WeaponTransformCS.GetRotation().RotateVector(FVector::UpVector);
		const FVector EyeRelSight = Out.EyePosCS - Out.WeaponSightCS;
		Out.AimEyeAlongSightXCm = static_cast<float>(FVector::DotProduct(EyeRelSight, WepFwd));
		Out.AimEyeLateralErrorCm = static_cast<float>(FVector::DotProduct(EyeRelSight, WepRight));
		Out.AimEyeVerticalErrorCm = static_cast<float>(FVector::DotProduct(EyeRelSight, WepUp));
		Out.bAimEyeTargetReached = (FMath::Abs(Out.AimEyeLateralErrorCm) <= AimEyeToleranceCm)
			&& (FMath::Abs(Out.AimEyeVerticalErrorCm) <= AimEyeToleranceCm);

		// 6. Trigger finger pose (index_01_r..index_03_r): on trigger when aiming or firing, straight beside guard otherwise.
		const FOutpostTriggerFingerPoseConfig FingerCfg = Snap.WeaponPose.bHasExplicitData
			? Snap.WeaponPose.TriggerFinger
			: GetDefaultTriggerFingerConfig(Snap.bUsingSidearm);
		const bool bActivelyFiring = (Snap.FireElapsedSeconds >= 0.f
			&& Snap.FireElapsedSeconds <= FMath::Max(0.25f, Snap.WeaponPose.FireClipSeconds))
			|| (Snap.RecoilKick > 0.05f);
		const float AutoFingerBlend = (Snap.bHasWeapon && !Snap.bReloading && (EffectiveAimAlpha > 0.05f || bActivelyFiring))
			? (bActivelyFiring ? 1.f : EffectiveAimAlpha)
			: 0.f;
		const float TriggerBlend = (Snap.TriggerFingerBlend01 >= 0.f)
			? FMath::Clamp(Snap.TriggerFingerBlend01, 0.f, 1.f)
			: AutoFingerBlend;
		const float FirePull01 = (Snap.bHasWeapon && !Snap.bReloading && bActivelyFiring)
			? FMath::Clamp(
				(Snap.FireElapsedSeconds >= 0.f && Snap.FireElapsedSeconds < 0.12f)
					? FMath::Sin((Snap.FireElapsedSeconds / 0.12f) * PI)
					: Snap.RecoilKick,
				0.f, 1.f)
			: 0.f;
		Out.TriggerFingerBlend01 = TriggerBlend;
		Out.RightIndexFingerFlexionDeg = FMath::Lerp(FingerCfg.StraightFlexionDeg, FingerCfg.TriggerFlexionDeg, static_cast<double>(TriggerBlend))
			+ FingerCfg.FirePullDeltaDeg * static_cast<double>(FirePull01);
		Out.RightIndexFingerSpreadDeg = FMath::Lerp(FingerCfg.StraightSpreadDeg, FingerCfg.TriggerSpreadDeg, TriggerBlend);
		CharAnim_BuildRightHandFingerQuats(FingerCfg, TriggerBlend, FirePull01, Out.RightHandFingerDeltaQuats);
		return Out;
	}

	FOutpostSolvedCharacterPose SolveProceduralPose(
		const FOutpostCharacterAnimSnapshot& Snapshot,
		const FTransform& WeaponRLocalToHandR,
		const FTransform& PalmLLocalToHandL)
	{
		return SolveProceduralPoseInternal(Snapshot, WeaponRLocalToHandR, PalmLLocalToHandL, true);
	}

	FOutpostSolvedCharacterPose SolveProceduralPoseUncached(
		const FOutpostCharacterAnimSnapshot& Snapshot,
		const FTransform& WeaponRLocalToHandR,
		const FTransform& PalmLLocalToHandL)
	{
		return SolveProceduralPoseInternal(Snapshot, WeaponRLocalToHandR, PalmLLocalToHandL, false);
	}

	FOutpostAimLutStats GetAimPoseLutStats()
	{
		FCharAnimAimLutCache& Cache = FCharAnimAimLutCache::Get();
		FScopeLock Lock(&Cache.Mutex);
		FOutpostAimLutStats Stats;
		Stats.CachedTableCount = Cache.Tables.Num();
		Stats.CacheHits = Cache.CacheHits;
		Stats.CacheMisses = Cache.CacheMisses;
		return Stats;
	}

	void ResetAimPoseLutCache()
	{
		FCharAnimAimLutCache& Cache = FCharAnimAimLutCache::Get();
		FScopeLock Lock(&Cache.Mutex);
		Cache.Tables.Reset();
		Cache.CacheHits = 0;
		Cache.CacheMisses = 0;
	}

	EOutpostCharacterAnimDetailTier ComputeAnimDetailTier(float DistanceToCameraCm, bool bIsLocalPlayer, bool bIsDedicatedServer)
	{
		if (bIsDedicatedServer)
		{
			return EOutpostCharacterAnimDetailTier::None;
		}
		if (bIsLocalPlayer || DistanceToCameraCm <= 2500.f)
		{
			return EOutpostCharacterAnimDetailTier::Full;
		}
		if (DistanceToCameraCm <= 6000.f)
		{
			return EOutpostCharacterAnimDetailTier::Mid;
		}
		return EOutpostCharacterAnimDetailTier::Far;
	}

	void ConfigureCharacterUro(FAnimUpdateRateParameters* Params, bool bIsLocalPlayer)
	{
		if (!Params)
		{
			return;
		}
		Params->bShouldUseLodMap = true;
		Params->bInterpolateSkippedFrames = true;
		Params->MaxEvalRateForInterpolation = 4;
		Params->BaseNonRenderedUpdateRate = bIsLocalPlayer ? 2 : 8;
		Params->LODToFrameSkipMap.Reset();
		if (bIsLocalPlayer)
		{
			// Local player always evaluates smoothly at LOD0/LOD1.
			Params->LODToFrameSkipMap.Add(0, 0);
			Params->LODToFrameSkipMap.Add(1, 0);
			Params->LODToFrameSkipMap.Add(2, 1);
			Params->LODToFrameSkipMap.Add(3, 2);
		}
		else
		{
			// Distant players, companions and NPCs skip animation frames progressively by LOD.
			Params->LODToFrameSkipMap.Add(0, 0);
			Params->LODToFrameSkipMap.Add(1, 1);
			Params->LODToFrameSkipMap.Add(2, 2);
			Params->LODToFrameSkipMap.Add(3, 4);
		}
	}

	FOutpostCharacterAppearanceConfig BuildPlayerAppearanceConfig(const FString& EquippedArmorSetId)
	{
		FOutpostCharacterAppearanceConfig Cfg;
		const FString SetId = EquippedArmorSetId.IsEmpty() ? TEXT("A01") : EquippedArmorSetId;
		for (int32 i = 0; i < static_cast<int32>(EOutpostCharacterArmorSlot::Count); ++i)
		{
			Cfg.ArmorSlotMeshPaths[i] = CharAnim_ArmorPath(SetId, static_cast<EOutpostCharacterArmorSlot>(i));
		}
		Cfg.bAttachHolster = true;
		Cfg.bAttachPouches = true;
		Cfg.PrimaryArmorTint = FLinearColor(0.94f, 0.52f, 0.085f, 1.f); // Spare Ochre
		Cfg.AccentBronzeTint = FLinearColor(0.49f, 0.32f, 0.13f, 1.f);  // Spare Bronze
		return Cfg;
	}

	FOutpostCharacterAppearanceConfig BuildNpcAppearanceConfig(FName NpcId, EOutpostNpcRole Role, const FLinearColor& ArmorColor, const FLinearColor& AccentColor)
	{
		FOutpostCharacterAppearanceConfig Cfg;
		const uint32 Hash = GetTypeHash(NpcId);
		// Pick distinct modular armor silhouettes from spare/modules (A01, A03, A05, Base) per role/NPC until dedicated models land.
		FString ChestSet = TEXT("A01");
		FString HeadSet = TEXT("Base");
		FString LegsSet = TEXT("A01");
		FString HandsSet = TEXT("A01");
		FString FeetSet = TEXT("A01");

		if (Role == EOutpostNpcRole::PatrolSoldier)
		{
			ChestSet = (Hash % 2 == 0) ? TEXT("A03") : TEXT("A05");
			HeadSet = (Hash % 2 == 0) ? TEXT("A03") : TEXT("A01");
			LegsSet = TEXT("A03");
			HandsSet = TEXT("A03");
			FeetSet = TEXT("A03");
		}
		else if (Role == EOutpostNpcRole::Guard)
		{
			ChestSet = TEXT("A05");
			HeadSet = TEXT("A05");
			LegsSet = TEXT("A01");
			HandsSet = TEXT("A05");
			FeetSet = TEXT("A01");
		}
		else
		{
			// Workers and work-scene helpers wear open heads + lighter modular chest/legs combinations.
			ChestSet = (Hash % 2 == 0) ? TEXT("A01") : TEXT("Base");
			HeadSet = TEXT("Base");
			LegsSet = (Hash % 3 == 0) ? TEXT("A05") : TEXT("A01");
			HandsSet = TEXT("A01");
			FeetSet = TEXT("A01");
		}

		Cfg.ArmorSlotMeshPaths[static_cast<int32>(EOutpostCharacterArmorSlot::Head)] = CharAnim_ArmorPath(HeadSet, EOutpostCharacterArmorSlot::Head);
		Cfg.ArmorSlotMeshPaths[static_cast<int32>(EOutpostCharacterArmorSlot::Chest)] = CharAnim_ArmorPath(ChestSet, EOutpostCharacterArmorSlot::Chest);
		Cfg.ArmorSlotMeshPaths[static_cast<int32>(EOutpostCharacterArmorSlot::Hands)] = CharAnim_ArmorPath(HandsSet, EOutpostCharacterArmorSlot::Hands);
		Cfg.ArmorSlotMeshPaths[static_cast<int32>(EOutpostCharacterArmorSlot::Legs)] = CharAnim_ArmorPath(LegsSet, EOutpostCharacterArmorSlot::Legs);
		Cfg.ArmorSlotMeshPaths[static_cast<int32>(EOutpostCharacterArmorSlot::Feet)] = CharAnim_ArmorPath(FeetSet, EOutpostCharacterArmorSlot::Feet);
		Cfg.bAttachHolster = (Role == EOutpostNpcRole::PatrolSoldier || Role == EOutpostNpcRole::Guard);
		Cfg.bAttachPouches = true;
		Cfg.PrimaryArmorTint = ArmorColor;
		Cfg.AccentBronzeTint = AccentColor;
		return Cfg;
	}

	bool ShouldHideBaseBodyPartForSlot(EOutpostCharacterArmorSlot Slot, const FString& ArmorMeshPath)
	{
		if (ArmorMeshPath.IsEmpty())
		{
			return false;
		}
		static const TCHAR* BaseTokens[5] = { TEXT("SK_Spare_Head"), TEXT("SK_Spare_Torso"), TEXT("SK_Spare_Hands"), TEXT("SK_Spare_Hips"), TEXT("SK_Spare_Feet") };
		const int32 Idx = static_cast<int32>(Slot);
		if (Idx < 0 || Idx >= 5)
		{
			return false;
		}
		// Any armor mesh that is NOT the base undersuit part itself replaces/hides the base body part (matching SK_Spare_A01_*.json hides).
		return !ArmorMeshPath.Contains(BaseTokens[Idx], ESearchCase::IgnoreCase);
	}
}

// ============================================================================
// FOutpostCharacterAnimInstanceProxy
// ============================================================================

void FOutpostCharacterAnimInstanceProxy::Initialize(UAnimInstance* InAnimInstance)
{
	FAnimInstanceProxy::Initialize(InAnimInstance);
	WeaponRLocalToHandR = OutpostCharacterAnimRules::ComputeSocketLocalToBone(
		OutpostCharacterAnimRules::GetSpareWeaponRRefCS(),
		OutpostCharacterAnimRules::GetSpareRestHandRCS());
	PalmLLocalToHandL = OutpostCharacterAnimRules::ComputeSocketLocalToBone(
		OutpostCharacterAnimRules::GetSparePalmLRefCS(),
		OutpostCharacterAnimRules::GetSpareRestHandLCS());
	bRefSocketsCached = false;
	ClipTime = 0.f;
}

void FOutpostCharacterAnimInstanceProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	if (const UOutpostCharacterAnimInstance* CharAnim = Cast<UOutpostCharacterAnimInstance>(InAnimInstance))
	{
		Snapshot = CharAnim->GetLastSnapshot();
		Clips = CharAnim->GetClipSlots();
	}
}

void FOutpostCharacterAnimInstanceProxy::Update(float DeltaSeconds)
{
	FAnimInstanceProxy::Update(DeltaSeconds);
	ClipTime += FMath::Max(0.f, DeltaSeconds);
}

void FOutpostCharacterAnimInstanceProxy::PostUpdate(UAnimInstance* InAnimInstance) const
{
	FAnimInstanceProxy::PostUpdate(InAnimInstance);
	if (UOutpostCharacterAnimInstance* CharAnim = Cast<UOutpostCharacterAnimInstance>(InAnimInstance))
	{
		CharAnim->SyncResultsFromProxyOnGameThread(LastSolvedPose, WeaponRLocalToHandR);
	}
}

void FOutpostCharacterAnimInstanceProxy::CacheReferenceSocketsFromSkeleton(const FCompactPose& RefPose)
{
	if (bRefSocketsCached)
	{
		return;
	}
	bRefSocketsCached = true;
	FCSPose<FCompactPose> RefCS;
	RefCS.InitPose(RefPose);

	const FCompactPoseBoneIndex HandRIdx = CharAnim_FindCompactBone(RefPose, FName(TEXT("hand_r")));
	if (HandRIdx != INDEX_NONE)
	{
		WeaponRLocalToHandR = OutpostCharacterAnimRules::ComputeSocketLocalToBone(
			OutpostCharacterAnimRules::GetSpareWeaponRRefCS(),
			RefCS.GetComponentSpaceTransform(HandRIdx));
	}
	const FCompactPoseBoneIndex HandLIdx = CharAnim_FindCompactBone(RefPose, FName(TEXT("hand_l")));
	if (HandLIdx != INDEX_NONE)
	{
		PalmLLocalToHandL = OutpostCharacterAnimRules::ComputeSocketLocalToBone(
			OutpostCharacterAnimRules::GetSparePalmLRefCS(),
			RefCS.GetComponentSpaceTransform(HandLIdx));
	}
}

UAnimSequence* FOutpostCharacterAnimInstanceProxy::ResolveOverrideClip(EOutpostCharacterLocomotionState State) const
{
	switch (State)
	{
	case EOutpostCharacterLocomotionState::Idle: return Clips.Idle.Get();
	case EOutpostCharacterLocomotionState::Walk: return Clips.Walk.Get();
	case EOutpostCharacterLocomotionState::Run: return Clips.Run.Get();
	case EOutpostCharacterLocomotionState::CrouchIdle: return Clips.CrouchIdle.Get();
	case EOutpostCharacterLocomotionState::CrouchWalk: return Clips.CrouchWalk.Get();
	case EOutpostCharacterLocomotionState::Prone: return Clips.Prone.Get();
	case EOutpostCharacterLocomotionState::Jump: return Clips.Jump.Get();
	case EOutpostCharacterLocomotionState::Land: return Clips.Land.Get();
	case EOutpostCharacterLocomotionState::DodgeRoll: return Clips.DodgeRoll.Get();
	case EOutpostCharacterLocomotionState::Climb: return Clips.Climb.Get();
	case EOutpostCharacterLocomotionState::Downed: return Clips.Downed.Get();
	case EOutpostCharacterLocomotionState::StandUp: return Clips.StandUp.Get();
	default: return nullptr;
	}
}

bool FOutpostCharacterAnimInstanceProxy::Evaluate(FPoseContext& Output)
{
	Output.ResetToRefPose();
	CacheReferenceSocketsFromSkeleton(Output.Pose);

	if (Snapshot.DetailTier == EOutpostCharacterAnimDetailTier::None)
	{
		return true;
	}

	// If an authored clip has been plugged into this state's slot, sample it as base pose; otherwise start from ref pose.
	UAnimSequence* BaseClip = ResolveOverrideClip(Snapshot.State);
	if (BaseClip && BaseClip->GetPlayLength() > KINDA_SMALL_NUMBER)
	{
		const float PlayLen = BaseClip->GetPlayLength();
		const float SampleTime = FMath::Fmod(FMath::Max(0.f, ClipTime), PlayLen);
		FAnimationPoseData PoseData(Output);
		BaseClip->GetAnimationPose(PoseData, FAnimExtractContext(static_cast<double>(SampleTime), false));
	}

	LastSolvedPose = OutpostCharacterAnimRules::SolveProceduralPose(Snapshot, WeaponRLocalToHandR, PalmLLocalToHandL);
	ApplySolvedPoseToCompactPose(LastSolvedPose, Output.Pose);
	return true;
}

void FOutpostCharacterAnimInstanceProxy::ApplySolvedPoseToCompactPose(const FOutpostSolvedCharacterPose& Solved, FCompactPose& Pose) const
{
	FCSPose<FCompactPose> CSPose;
	CSPose.InitPose(Pose);

	// 1. Pelvis translation & orientation
	const FCompactPoseBoneIndex PelvisIdx = CharAnim_FindCompactBone(Pose, FName(TEXT("pelvis")));
	if (PelvisIdx != INDEX_NONE)
	{
		FTransform PelvisCS = CSPose.GetComponentSpaceTransform(PelvisIdx);
		PelvisCS.SetLocation(Solved.PelvisPos);
		PelvisCS.SetRotation((Solved.PelvisDeltaQuat * PelvisCS.GetRotation()).GetNormalized());
		CSPose.SetComponentSpaceTransform(PelvisIdx, PelvisCS);
	}

	// 2. Apply exact incremental quaternion chain across spine_01..spine_05, clavicles, neck_01, neck_02, head
	//    (independent of imported FBX bone roll; matches SolveProceduralPose forward kinematics bit-for-bit).
	static const FName SpineBones[5] = {
		FName(TEXT("spine_01")), FName(TEXT("spine_02")), FName(TEXT("spine_03")), FName(TEXT("spine_04")), FName(TEXT("spine_05"))
	};
	FQuat PrevQuat = Solved.PelvisDeltaQuat;
	for (int32 i = 0; i < 5; ++i)
	{
		const FQuat StepDelta = (Solved.SpineDeltaQuat[i] * PrevQuat.Inverse()).GetNormalized();
		CharAnim_ApplyIncrementalQuatCS(CSPose, Pose, SpineBones[i], StepDelta);
		PrevQuat = Solved.SpineDeltaQuat[i];
	}

	const FQuat Spine05Quat = Solved.SpineDeltaQuat[4];
	if (Snapshot.DetailTier >= EOutpostCharacterAnimDetailTier::Mid)
	{
		CharAnim_ApplyIncrementalQuatCS(CSPose, Pose, FName(TEXT("clavicle_l")), (Solved.ClavicleDeltaQuat[0] * Spine05Quat.Inverse()).GetNormalized());
		CharAnim_ApplyIncrementalQuatCS(CSPose, Pose, FName(TEXT("clavicle_r")), (Solved.ClavicleDeltaQuat[1] * Spine05Quat.Inverse()).GetNormalized());
	}

	CharAnim_ApplyIncrementalQuatCS(CSPose, Pose, FName(TEXT("neck_01")), (Solved.NeckDeltaQuat[0] * Spine05Quat.Inverse()).GetNormalized());
	CharAnim_ApplyIncrementalQuatCS(CSPose, Pose, FName(TEXT("neck_02")), (Solved.NeckDeltaQuat[1] * Solved.NeckDeltaQuat[0].Inverse()).GetNormalized());
	CharAnim_ApplyIncrementalQuatCS(CSPose, Pose, FName(TEXT("head")), (Solved.HeadDeltaQuat * Solved.NeckDeltaQuat[1].Inverse()).GetNormalized());

	// 3. Apply analytical 2-bone leg IK (skip on Far detail tier upright; keep for Prone so distant prone figures rest flat with outward feet)
	const bool bApplyLimbIk = (Snapshot.DetailTier >= EOutpostCharacterAnimDetailTier::Mid)
		|| (Snapshot.State == EOutpostCharacterLocomotionState::Prone);
	if (bApplyLimbIk)
	{
		static const FName HipNames[2] = { FName(TEXT("thigh_l")), FName(TEXT("thigh_r")) };
		static const FName KneeNames[2] = { FName(TEXT("calf_l")), FName(TEXT("calf_r")) };
		static const FName FootNames[2] = { FName(TEXT("foot_l")), FName(TEXT("foot_r")) };

		for (int32 Side = 0; Side < 2; ++Side)
		{
			const FCompactPoseBoneIndex HipIdx = CharAnim_FindCompactBone(Pose, HipNames[Side]);
			const FCompactPoseBoneIndex KneeIdx = CharAnim_FindCompactBone(Pose, KneeNames[Side]);
			const FCompactPoseBoneIndex FootIdx = CharAnim_FindCompactBone(Pose, FootNames[Side]);
			if (HipIdx == INDEX_NONE || KneeIdx == INDEX_NONE || FootIdx == INDEX_NONE)
			{
				continue;
			}
			const FVector OldKnee = CSPose.GetComponentSpaceTransform(KneeIdx).GetLocation();
			const FQuat RefFootRot = CSPose.GetComponentSpaceTransform(FootIdx).GetRotation();

			CharAnim_RotateBoneChainCS(CSPose, HipIdx, OldKnee, Solved.KneePos[Side]);

			FTransform NewKneeCS = CSPose.GetComponentSpaceTransform(KneeIdx);
			NewKneeCS.SetLocation(Solved.KneePos[Side]);
			CSPose.SetComponentSpaceTransform(KneeIdx, NewKneeCS);

			// Finding 6: Re-read FootIdx AFTER HipIdx rotation & KneeIdx placement (never use stale pre-rotation OldFoot!).
			const FVector CurrentFoot = CSPose.GetComponentSpaceTransform(FootIdx).GetLocation();
			CharAnim_RotateBoneChainCS(CSPose, KneeIdx, CurrentFoot, Solved.FootPos[Side]);

			FTransform NewFootCS = CSPose.GetComponentSpaceTransform(FootIdx);
			NewFootCS.SetLocation(Solved.FootPos[Side]);
			if (Solved.bHasExplicitFootRotation)
			{
				NewFootCS.SetRotation((Solved.FootDeltaQuat[Side] * RefFootRot).GetNormalized());
			}
			CSPose.SetComponentSpaceTransform(FootIdx, NewFootCS);
		}
	}

	// 4. Apply analytical 2-bone arm IK (right hand at Grip_R, left hand at Foregrip_L / MagTarget per stand.md; also on Far when Prone so elbows stay on floor)
	if (bApplyLimbIk)
	{
		static const FName UpperNames[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
		static const FName LowerNames[2] = { FName(TEXT("lowerarm_l")), FName(TEXT("lowerarm_r")) };
		static const FName HandNames[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };

		for (int32 Side = 0; Side < 2; ++Side)
		{
			const FCompactPoseBoneIndex UpperIdx = CharAnim_FindCompactBone(Pose, UpperNames[Side]);
			const FCompactPoseBoneIndex LowerIdx = CharAnim_FindCompactBone(Pose, LowerNames[Side]);
			const FCompactPoseBoneIndex HandIdx = CharAnim_FindCompactBone(Pose, HandNames[Side]);
			if (UpperIdx == INDEX_NONE || LowerIdx == INDEX_NONE || HandIdx == INDEX_NONE)
			{
				continue;
			}
			const FVector OldElbow = CSPose.GetComponentSpaceTransform(LowerIdx).GetLocation();

			CharAnim_RotateBoneChainCS(CSPose, UpperIdx, OldElbow, Solved.ElbowPos[Side]);

			FTransform NewElbowCS = CSPose.GetComponentSpaceTransform(LowerIdx);
			NewElbowCS.SetLocation(Solved.ElbowPos[Side]);
			CSPose.SetComponentSpaceTransform(LowerIdx, NewElbowCS);

			// Finding 6: Re-read HandIdx AFTER UpperIdx rotation & LowerIdx placement (never use stale pre-rotation OldHand!).
			const FVector CurrentHand = CSPose.GetComponentSpaceTransform(HandIdx).GetLocation();
			CharAnim_RotateBoneChainCS(CSPose, LowerIdx, CurrentHand, Solved.HandPos[Side]);

			FTransform NewHandCS = CSPose.GetComponentSpaceTransform(HandIdx);
			NewHandCS.SetLocation(Solved.HandPos[Side]);
			NewHandCS.SetRotation(Solved.HandTransformCS[Side].GetRotation());
			CSPose.SetComponentSpaceTransform(HandIdx, NewHandCS);
		}

		// 5. Apply measured right-hand finger poses (all 15 joints: thumb, index, middle, ring, pinky; skipped on Far tier)
		//    using the bone-roll-independent rest-aligned hand_r UE space formula from fingerwinkel-*.json:
		//      Q_cum(B) = Q_cum(Parent) * delta_rest_hand_ue(B)
		//      R_CS(B)  = HandDeltaCS * Q_cum(B) * R_ref_CS(B)
		if (Snapshot.DetailTier >= EOutpostCharacterAnimDetailTier::Mid
			&& Snapshot.bHasWeapon
			&& Snapshot.State != EOutpostCharacterLocomotionState::Downed
			&& Snapshot.State != EOutpostCharacterLocomotionState::DodgeRoll
			&& Snapshot.State != EOutpostCharacterLocomotionState::Climb)
		{
			static const FName RightFingerBones[15] = {
				FName(TEXT("thumb_01_r")), FName(TEXT("thumb_02_r")), FName(TEXT("thumb_03_r")),
				FName(TEXT("index_01_r")), FName(TEXT("index_02_r")), FName(TEXT("index_03_r")),
				FName(TEXT("middle_01_r")), FName(TEXT("middle_02_r")), FName(TEXT("middle_03_r")),
				FName(TEXT("ring_01_r")), FName(TEXT("ring_02_r")), FName(TEXT("ring_03_r")),
				FName(TEXT("pinky_01_r")), FName(TEXT("pinky_02_r")), FName(TEXT("pinky_03_r")),
			};
			const FQuat HandDeltaCS = Solved.HandTransformCS[1].GetRotation().GetNormalized();
			const FQuat HandDeltaInv = HandDeltaCS.Inverse();
			for (int32 FingerIdx = 0; FingerIdx < 5; ++FingerIdx)
			{
				FQuat QCum = FQuat::Identity;
				FQuat PrevTotalCS = FQuat::Identity;
				for (int32 Seg = 0; Seg < 3; ++Seg)
				{
					const int32 FlatIdx = FingerIdx * 3 + Seg;
					QCum = (QCum * Solved.RightHandFingerDeltaQuats[FlatIdx]).GetNormalized();
					const FQuat NewTotalCS = (HandDeltaCS * QCum * HandDeltaInv).GetNormalized();
					const FQuat StepCS = (NewTotalCS * PrevTotalCS.Inverse()).GetNormalized();
					CharAnim_ApplyIncrementalQuatCS(CSPose, Pose, RightFingerBones[FlatIdx], StepCS);
					PrevTotalCS = NewTotalCS;
				}
			}
		}
	}

	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPosesSafe(CSPose, Pose);
}

// ============================================================================
// UOutpostCharacterAnimInstance
// ============================================================================

FAnimInstanceProxy* UOutpostCharacterAnimInstance::CreateAnimInstanceProxy()
{
	return new FOutpostCharacterAnimInstanceProxy(this);
}

void UOutpostCharacterAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	delete InProxy;
}

void UOutpostCharacterAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	GaitDistanceCm = 0.f;
	SmoothedAimBlend01 = 0.f;
	SmoothedTriggerFingerBlend01 = 0.f;
	StandUpTimer = 1.f;
	bWasDowned = false;
	CachedWeaponRLocalOnGameThread = OutpostCharacterAnimRules::ComputeSocketLocalToBone(
		OutpostCharacterAnimRules::GetSpareWeaponRRefCS(),
		OutpostCharacterAnimRules::GetSpareRestHandRCS());
}

void UOutpostCharacterAnimInstance::ConfigureClips(const FOutpostCharacterClipSlots& InClips)
{
	ClipSlots = InClips;
}

void UOutpostCharacterAnimInstance::PushManualSnapshot(const FOutpostCharacterAnimSnapshot& InSnapshot)
{
	bManualSnapshotMode = true;
	LastSnapshot = InSnapshot;
	// Thread-safe access via UE 5.9 GetProxyOnGameThread (Finding 7).
	GetProxyOnGameThread<FOutpostCharacterAnimInstanceProxy>().ApplySnapshot(LastSnapshot);
}

void UOutpostCharacterAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	if (bManualSnapshotMode)
	{
		return;
	}
	const UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	AActor* Owner = TryGetPawnOwner();
	if (!Owner)
	{
		Owner = GetOwningActor();
	}
	if (!Owner)
	{
		return;
	}

	FOutpostCharacterAnimSnapshot Snap;
	Snap.WorldTime = World->GetTimeSeconds();

	if (const AOutpostCharacter* Char = Cast<AOutpostCharacter>(Owner))
	{
		BuildSnapshotFromCharacter(Char, DeltaSeconds, Snap);
	}
	else if (const AOutpostNpc* Npc = Cast<AOutpostNpc>(Owner))
	{
		BuildSnapshotFromNpc(Npc, DeltaSeconds, Snap);
	}

	LastSnapshot = Snap;
	// Proxy receives LastSnapshot & ClipSlots safely during PreUpdate() on the game thread (Finding 7).
}

void UOutpostCharacterAnimInstance::BuildSnapshotFromCharacter(const AOutpostCharacter* Char, float DeltaSeconds, FOutpostCharacterAnimSnapshot& OutSnap)
{
	const UWorld* World = Char->GetWorld();
	const bool bLocal = Char->IsLocallyControlled();
	float DistToCam = 0.f;
	if (!bLocal && World)
	{
		if (const APlayerController* PC = World->GetFirstPlayerController(); PC && PC->PlayerCameraManager)
		{
			DistToCam = static_cast<float>(FVector::Dist(Char->GetActorLocation(), PC->PlayerCameraManager->GetCameraLocation()));
		}
	}
	OutSnap.DetailTier = OutpostCharacterAnimRules::ComputeAnimDetailTier(DistToCam, bLocal, World && World->GetNetMode() == NM_DedicatedServer);
	OutSnap.bIsNpc = false;
	OutSnap.bHasWeapon = !Char->IsClimbing();
	OutSnap.bUsingSidearm = (Char->GetWeaponIndex() == 1);
	OutSnap.WeaponPose = OutpostCharacterAnimRules::BuildWeaponPoseParamsFromWeaponDef(Char->Weapon(), OutSnap.bUsingSidearm);
	OutSnap.bAiming = Char->IsAiming();
	OutSnap.bReloading = Char->IsReloadingForAnim();
	OutSnap.ReloadProgress01 = Char->GetReloadShareForAnim();
	OutSnap.ReloadInsertAt = OutSnap.WeaponPose.ReloadInsertAt;
	OutSnap.FireElapsedSeconds = Char->GetVisualShotElapsedSeconds();
	OutSnap.bHasLiveForegripBoneDelta = Char->GetActiveWeaponForegripLiveOffsetCm(OutSnap.LiveForegripBoneDeltaCm);
	OutSnap.bHasLiveMagazineBoneDelta = Char->GetActiveWeaponMagazineLiveOffsetCm(OutSnap.LiveMagazineBoneDeltaCm);
	OutSnap.RecoilKick = Char->GetVisualRecoilKick();
	OutSnap.BodyMetrics = OutpostCharacterAnimRules::GetDefaultAimBodyMetrics();

	const float SafeDt = FMath::Max(0.f, DeltaSeconds);
	const float TargetAimBlend = (OutSnap.bHasWeapon && OutSnap.bAiming && !OutSnap.bReloading) ? 1.f : 0.f;
	SmoothedAimBlend01 = (SafeDt > 0.f)
		? FMath::FInterpTo(SmoothedAimBlend01, TargetAimBlend, SafeDt, 12.f)
		: TargetAimBlend;
	OutSnap.AimBlend01 = SmoothedAimBlend01;

	const bool bCharFiring = (OutSnap.FireElapsedSeconds >= 0.f
		&& OutSnap.FireElapsedSeconds <= FMath::Max(0.25f, OutSnap.WeaponPose.FireClipSeconds))
		|| (OutSnap.RecoilKick > 0.05f);
	const float TargetFingerBlend = (OutSnap.bHasWeapon && !OutSnap.bReloading && (OutSnap.bAiming || bCharFiring)) ? 1.f : 0.f;
	SmoothedTriggerFingerBlend01 = (SafeDt > 0.f)
		? FMath::FInterpTo(SmoothedTriggerFingerBlend01, TargetFingerBlend, SafeDt, 16.f)
		: TargetFingerBlend;
	OutSnap.TriggerFingerBlend01 = SmoothedTriggerFingerBlend01;
	OutSnap.CapsuleHalfHeightCm = Char->GetCapsuleComponent() ? Char->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 92.f;

	const FRotator ActorRot = Char->GetActorRotation();
	const FRotator AimRot = bLocal ? Char->GetControlRotation() : Char->GetBaseAimRotation();
	OutSnap.AimPitchDeg = FRotator::NormalizeAxis(AimRot.Pitch);
	OutSnap.AimYawDeltaDeg = FRotator::NormalizeAxis(AimRot.Yaw - ActorRot.Yaw);

	const FVector Vel = Char->GetVelocity();
	const FVector LocalVel = ActorRot.UnrotateVector(Vel);
	OutSnap.ForwardSpeedCmS = LocalVel.X;
	OutSnap.RightSpeedCmS = LocalVel.Y;
	OutSnap.GroundSpeedCmS = Vel.Size2D();
	OutSnap.ClimbHeightCm = Char->GetActorLocation().Z;

	// Track downed -> stand-up transition smoothly
	if (!Char->IsAlive())
	{
		bWasDowned = true;
		StandUpTimer = 0.f;
	}
	else if (bWasDowned)
	{
		StandUpTimer = FMath::Min(1.f, StandUpTimer + FMath::Max(0.f, DeltaSeconds) / 0.65f);
		if (StandUpTimer >= 1.f)
		{
			bWasDowned = false;
		}
	}
	OutSnap.StandUpProgress01 = StandUpTimer;

	const bool bInAir = Char->IsFallingForAnim();
	if (!Char->IsAlive())
	{
		OutSnap.State = EOutpostCharacterLocomotionState::Downed;
	}
	else if (bWasDowned && StandUpTimer < 1.f)
	{
		OutSnap.State = EOutpostCharacterLocomotionState::StandUp;
	}
	else if (Char->IsClimbing())
	{
		OutSnap.State = EOutpostCharacterLocomotionState::Climb;
	}
	else if (Char->IsDodgingForAnim())
	{
		OutSnap.State = Char->IsSlidingForAnim() ? EOutpostCharacterLocomotionState::Slide : EOutpostCharacterLocomotionState::DodgeRoll;
		OutSnap.RollProgress01 = Char->GetActiveRollProgress01();
	}
	else if (Char->IsProne())
	{
		OutSnap.State = EOutpostCharacterLocomotionState::Prone;
	}
	else if (bInAir)
	{
		OutSnap.State = EOutpostCharacterLocomotionState::Jump;
	}
	else if (Char->IsCrouched())
	{
		OutSnap.State = (OutSnap.GroundSpeedCmS > 15.f) ? EOutpostCharacterLocomotionState::CrouchWalk : EOutpostCharacterLocomotionState::CrouchIdle;
	}
	else if (OutSnap.GroundSpeedCmS > 380.f)
	{
		OutSnap.State = EOutpostCharacterLocomotionState::Run;
	}
	else if (OutSnap.GroundSpeedCmS > 15.f)
	{
		OutSnap.State = EOutpostCharacterLocomotionState::Walk;
	}
	else
	{
		OutSnap.State = EOutpostCharacterLocomotionState::Idle;
	}

	OutSnap.StrideLengthCm = (OutSnap.State == EOutpostCharacterLocomotionState::Run) ? 152.f
		: (OutSnap.State == EOutpostCharacterLocomotionState::CrouchWalk ? 94.f : 126.f);

	if (OutSnap.GroundSpeedCmS > 12.f && !bInAir && !Char->IsClimbing())
	{
		GaitDistanceCm += OutSnap.GroundSpeedCmS * FMath::Max(0.f, DeltaSeconds);
		OutSnap.GaitCycle01 = FMath::Fmod(GaitDistanceCm / FMath::Max(40.f, OutSnap.StrideLengthCm), 1.f);
	}
	else
	{
		GaitDistanceCm = 0.f;
		OutSnap.GaitCycle01 = 0.f;
	}

	UpdateFootGroundTraces(Char, OutSnap.CapsuleHalfHeightCm, OutSnap.DetailTier, DeltaSeconds, OutSnap);
}

void UOutpostCharacterAnimInstance::BuildSnapshotFromNpc(const AOutpostNpc* Npc, float DeltaSeconds, FOutpostCharacterAnimSnapshot& OutSnap)
{
	const UWorld* World = Npc->GetWorld();
	float DistToCam = 4000.f;
	if (World)
	{
		if (const APlayerController* PC = World->GetFirstPlayerController(); PC && PC->PlayerCameraManager)
		{
			DistToCam = static_cast<float>(FVector::Dist(Npc->GetActorLocation(), PC->PlayerCameraManager->GetCameraLocation()));
		}
	}
	OutSnap.DetailTier = OutpostCharacterAnimRules::ComputeAnimDetailTier(DistToCam, false, World && World->GetNetMode() == NM_DedicatedServer);
	OutSnap.bIsNpc = true;
	const FOutpostNpcRepState& Rep = Npc->GetRepState();
	OutSnap.NpcActivity = Rep.Activity;
	OutSnap.bHasWeapon = Rep.bHasWeapon && !Rep.bDead;
	OutSnap.bUsingSidearm = false;
	OutSnap.bAiming = (Rep.Activity == EOutpostNpcActivity::Fighting);
	OutSnap.BodyMetrics = OutpostCharacterAnimRules::GetDefaultAimBodyMetrics();
	const float SafeNpcDt = FMath::Max(0.f, DeltaSeconds);
	const float TargetNpcAim = (OutSnap.bHasWeapon && OutSnap.bAiming) ? 1.f : 0.f;
	SmoothedAimBlend01 = (SafeNpcDt > 0.f)
		? FMath::FInterpTo(SmoothedAimBlend01, TargetNpcAim, SafeNpcDt, 10.f)
		: TargetNpcAim;
	OutSnap.AimBlend01 = SmoothedAimBlend01;
	SmoothedTriggerFingerBlend01 = (SafeNpcDt > 0.f)
		? FMath::FInterpTo(SmoothedTriggerFingerBlend01, TargetNpcAim, SafeNpcDt, 14.f)
		: TargetNpcAim;
	OutSnap.TriggerFingerBlend01 = SmoothedTriggerFingerBlend01;
	OutSnap.CapsuleHalfHeightCm = Npc->GetCapsuleComponent() ? Npc->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;

	const FVector Vel = Npc->GetVelocity();
	const FVector LocalVel = Npc->GetActorRotation().UnrotateVector(Vel);
	OutSnap.ForwardSpeedCmS = LocalVel.X;
	OutSnap.RightSpeedCmS = LocalVel.Y;
	OutSnap.GroundSpeedCmS = Vel.Size2D();
	OutSnap.AimYawDeltaDeg = FRotator::NormalizeAxis(Rep.TargetYaw - Npc->GetActorRotation().Yaw);

	if (Rep.bDead || Rep.Activity == EOutpostNpcActivity::Dead)
	{
		OutSnap.State = EOutpostCharacterLocomotionState::Downed;
	}
	else if (OutSnap.GroundSpeedCmS > 340.f)
	{
		OutSnap.State = EOutpostCharacterLocomotionState::Run;
	}
	else if (OutSnap.GroundSpeedCmS > 15.f)
	{
		OutSnap.State = EOutpostCharacterLocomotionState::Walk;
	}
	else
	{
		OutSnap.State = EOutpostCharacterLocomotionState::Idle;
	}

	OutSnap.StrideLengthCm = (OutSnap.State == EOutpostCharacterLocomotionState::Run) ? 160.f : 122.f;
	if (OutSnap.GroundSpeedCmS > 12.f)
	{
		GaitDistanceCm += OutSnap.GroundSpeedCmS * FMath::Max(0.f, DeltaSeconds);
		OutSnap.GaitCycle01 = FMath::Fmod(GaitDistanceCm / OutSnap.StrideLengthCm, 1.f);
	}
	else
	{
		GaitDistanceCm = 0.f;
		OutSnap.GaitCycle01 = 0.f;
	}

	if (Rep.bHasHandTargets)
	{
		const FTransform ActorToWorld = Npc->GetActorTransform();
		OutSnap.bHasNpcHandTargets = true;
		OutSnap.NpcLeftHandTargetCS = ActorToWorld.InverseTransformPosition(Rep.LeftHandTargetCm) + FVector(0.f, 0.f, OutSnap.CapsuleHalfHeightCm);
		OutSnap.NpcRightHandTargetCS = ActorToWorld.InverseTransformPosition(Rep.RightHandTargetCm) + FVector(0.f, 0.f, OutSnap.CapsuleHalfHeightCm);
	}

	UpdateFootGroundTraces(Npc, OutSnap.CapsuleHalfHeightCm, OutSnap.DetailTier, DeltaSeconds, OutSnap);
}

void UOutpostCharacterAnimInstance::UpdateFootGroundTraces(
	const AActor* OwnerActor,
	float CapsuleHalfHeight,
	EOutpostCharacterAnimDetailTier Tier,
	float DeltaSeconds,
	FOutpostCharacterAnimSnapshot& InOutSnap)
{
	const UWorld* World = OwnerActor ? OwnerActor->GetWorld() : nullptr;
	if (!World || Tier < EOutpostCharacterAnimDetailTier::Full || InOutSnap.State == EOutpostCharacterLocomotionState::Jump || InOutSnap.State == EOutpostCharacterLocomotionState::Climb)
	{
		InOutSnap.FootGroundDeltaZ[0] = 0.f;
		InOutSnap.FootGroundDeltaZ[1] = 0.f;
		InOutSnap.bFootGroundValid[0] = true;
		InOutSnap.bFootGroundValid[1] = true;
		return;
	}

	const FVector ActorLoc = OwnerActor->GetActorLocation();
	const FRotator ActorRot = OwnerActor->GetActorRotation();
	const float BaseFloorZ = ActorLoc.Z - CapsuleHalfHeight;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(OutpostCharFootIk), false, OwnerActor);

	for (int32 Side = 0; Side < 2; ++Side)
	{
		const float Sign = (Side == 0) ? -1.f : 1.f;
		const FVector FootXY = ActorLoc + ActorRot.RotateVector(FVector(0.f, Sign * 17.f, 0.f));
		const FVector Start(FootXY.X, FootXY.Y, BaseFloorZ + 45.f);
		const FVector End(FootXY.X, FootXY.Y, BaseFloorZ - 48.f);

		float TargetDelta = 0.f;
		FHitResult Hit;
		if (World->LineTraceSingleByChannel(Hit, Start, End, ECC_WorldStatic, Query))
		{
			TargetDelta = FMath::Clamp(static_cast<float>(Hit.ImpactPoint.Z - BaseFloorZ), -32.f, 28.f);
		}
		SmoothedFootDeltaZ[Side] = FMath::FInterpTo(SmoothedFootDeltaZ[Side], TargetDelta, FMath::Max(0.f, DeltaSeconds), 18.f);
		InOutSnap.FootGroundDeltaZ[Side] = SmoothedFootDeltaZ[Side];
		InOutSnap.bFootGroundValid[Side] = true;
	}
}
