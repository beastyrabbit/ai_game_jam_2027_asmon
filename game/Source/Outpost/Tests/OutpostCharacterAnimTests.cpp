#include "CoreMinimal.h"
#include "Async/ParallelFor.h"
#include "Engine/EngineTypes.h"
#include <atomic>
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OutpostCharacter.h"
#include "OutpostCharacterAnim.h"
#include "OutpostData.h"
#include "OutpostInventory.h"
#include "OutpostNpc.h"
#include "Tests/AutomationCommon.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostCharacterAnimHandToGripTest,
	"Outpost.CharacterAnim.HandToGripUnder2CmAllStances",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostCharacterAnimHandToGripTest::RunTest(const FString&)
{
	using namespace OutpostCharacterAnimRules;

	const FTransform WeaponRLocal = ComputeSocketLocalToBone(GetSpareWeaponRRefCS(), GetSpareRestHandRCS());
	const FTransform PalmLLocal = ComputeSocketLocalToBone(GetSparePalmLRefCS(), GetSpareRestHandLCS());

	// 1. Direct mathematical verification of stand.md:760 formula: PalmLocal * (PalmLocal^-1 * ForegripInSpare) == ForegripInSpare
	const FTransform SampleWeaponCS(FRotator(15.f, -20.f, 5.f).Quaternion(), FVector(28.f, 12.f, 138.f), FVector::OneVector);
	const FTransform ForegripLocal = GetWeaponForegripLocal(false);
	const FTransform ForegripInSpare = ForegripLocal * SampleWeaponCS;
	const FTransform SolvedHandL = ComputeLeftWristTargetForForegrip(PalmLLocal, ForegripLocal, SampleWeaponCS);
	const FTransform ResultingPalmL = PalmLLocal * SolvedHandL;
	TestTrue(TEXT("stand.md left-hand formula aligns Palm_L exactly to Foregrip_L (< 0.01 cm)"),
		FVector::Dist(ResultingPalmL.GetLocation(), ForegripInSpare.GetLocation()) < 0.01);

	// 1b. Negative check proving the grip error metric is genuine (NOT measured against itself):
	//     an unreachable wrist target 30 cm outside the 47.72 cm arm envelope MUST produce > 20 cm error!
	{
		const FVector Shoulder(0.f, 22.f, 149.f);
		const FVector UnreachableTarget(80.f, 22.f, 149.f);
		FVector Mid, End;
		SolveAnalyticalLimbIk(Shoulder, ArmUpperLengthCm, ArmLowerLengthCm, UnreachableTarget, FVector(0.f, 1.f, -1.f), Mid, End);
		const float UnreachableErr = static_cast<float>(FVector::Dist(End, UnreachableTarget));
		TestTrue(TEXT("Negative check: out-of-reach grip target genuinely reports large error (> 20 cm)"), UnreachableErr > 20.f);
	}

	// 2. Test EVERY armed stance for both Rifle (Slot 0) and Pistol (Slot 1):
	//    RightHandToGripErrorCm measures actual IK WeaponTransformCS vs DesiredWeaponCS (WeaponGripRCS),
	//    LeftPalmToForegripErrorCm measures actual IK PalmLCS vs WeaponForegripLCS — both MUST stay < 2.0 cm!
	struct FStanceCase
	{
		const TCHAR* Name;
		EOutpostCharacterLocomotionState State;
		bool bAiming;
		float AimPitch;
		float AimYaw;
		float FwdSpeed;
		float RightSpeed;
	};
	const FStanceCase Cases[] = {
		{ TEXT("IdleHip"),        EOutpostCharacterLocomotionState::Idle,       false,   0.f,   0.f,    0.f,    0.f },
		{ TEXT("IdleAimLevel"),   EOutpostCharacterLocomotionState::Idle,       true,    0.f,   0.f,    0.f,    0.f },
		{ TEXT("IdleAimUp45"),    EOutpostCharacterLocomotionState::Idle,       true,   45.f,  15.f,    0.f,    0.f },
		{ TEXT("IdleAimDown45"),  EOutpostCharacterLocomotionState::Idle,       true,  -45.f, -15.f,    0.f,    0.f },
		{ TEXT("WalkForward"),    EOutpostCharacterLocomotionState::Walk,       false,   0.f,   0.f,  250.f,    0.f },
		{ TEXT("WalkBackward"),   EOutpostCharacterLocomotionState::Walk,       true,   -5.f,   0.f, -220.f,    0.f },
		{ TEXT("WalkStrafeLeft"), EOutpostCharacterLocomotionState::Walk,       true,    0.f, -20.f,    0.f, -220.f },
		{ TEXT("WalkStrafeRight"),EOutpostCharacterLocomotionState::Walk,       true,    0.f,  20.f,    0.f,  220.f },
		{ TEXT("RunSprint"),      EOutpostCharacterLocomotionState::Run,        false,   0.f,   0.f,  560.f,    0.f },
		{ TEXT("CrouchIdle"),     EOutpostCharacterLocomotionState::CrouchIdle, true,    5.f,   0.f,    0.f,    0.f },
		{ TEXT("CrouchWalk"),     EOutpostCharacterLocomotionState::CrouchWalk, true,  -10.f,  10.f,  160.f,   40.f },
		{ TEXT("ProneAim"),       EOutpostCharacterLocomotionState::Prone,      true,    0.f,   0.f,    0.f,    0.f },
		{ TEXT("Slide"),          EOutpostCharacterLocomotionState::Slide,      false,   0.f,   0.f,  480.f,    0.f },
		{ TEXT("JumpMidAir"),     EOutpostCharacterLocomotionState::Jump,       true,  -15.f,   0.f,  200.f,    0.f },
	};

	for (int32 WeaponType = 0; WeaponType < 2; ++WeaponType)
	{
		const bool bSidearm = (WeaponType == 1);
		for (const FStanceCase& Case : Cases)
		{
			FOutpostCharacterAnimSnapshot Snap;
			Snap.WorldTime = 3.2;
			Snap.State = Case.State;
			Snap.DetailTier = EOutpostCharacterAnimDetailTier::Full;
			Snap.bHasWeapon = true;
			Snap.bUsingSidearm = bSidearm;
			Snap.bAiming = Case.bAiming;
			Snap.AimPitchDeg = Case.AimPitch;
			Snap.AimYawDeltaDeg = Case.AimYaw;
			Snap.ForwardSpeedCmS = Case.FwdSpeed;
			Snap.RightSpeedCmS = Case.RightSpeed;
			Snap.GroundSpeedCmS = FVector2D(Case.FwdSpeed, Case.RightSpeed).Size();
			Snap.StrideLengthCm = (Case.State == EOutpostCharacterLocomotionState::Run) ? 152.f : 126.f;
			Snap.GaitCycle01 = 0.25f;

			const FOutpostSolvedCharacterPose Pose = SolveProceduralPose(Snap, WeaponRLocal, PalmLLocal);
			// Independent verification of right-hand grip distance from actual IK hand_r transform to desired grip target:
			const FTransform RecomputedWeapon = WeaponRLocal * Pose.HandTransformCS[1];
			const float VerifiedRightErr = static_cast<float>(FVector::Dist(RecomputedWeapon.GetLocation(), Pose.WeaponGripRCS.GetLocation()));
			TestTrue(
				*FString::Printf(TEXT("%s (%s): Right hand to Grip_R < 2.0 cm (actual %.3f cm)"),
					Case.Name, bSidearm ? TEXT("Pistol") : TEXT("Rifle"), VerifiedRightErr),
				VerifiedRightErr < 2.0f && Pose.RightHandToGripErrorCm < 2.0f);

			const FTransform RecomputedPalmL = PalmLLocal * Pose.HandTransformCS[0];
			const float VerifiedLeftErr = static_cast<float>(FVector::Dist(RecomputedPalmL.GetLocation(), Pose.WeaponForegripLCS.GetLocation()));
			TestTrue(
				*FString::Printf(TEXT("%s (%s): Left Palm_L to Foregrip_L < 2.0 cm (actual %.3f cm)"),
					Case.Name, bSidearm ? TEXT("Pistol") : TEXT("Rifle"), VerifiedLeftErr),
				VerifiedLeftErr < 2.0f && Pose.LeftPalmToForegripErrorCm < 2.0f);
		}
	}

	// 3. Reload releases left hand from Foregrip_L -> reaches magazine seat (< 2 cm) -> returns to Foregrip_L (< 2 cm)
	FOutpostCharacterAnimSnapshot ReloadSnap;
	ReloadSnap.State = EOutpostCharacterLocomotionState::Idle;
	ReloadSnap.bHasWeapon = true;
	ReloadSnap.bUsingSidearm = false;
	ReloadSnap.bReloading = true;
	ReloadSnap.ReloadInsertAt = 0.55f;

	ReloadSnap.ReloadProgress01 = 0.0f;
	const FOutpostSolvedCharacterPose ReloadStart = SolveProceduralPose(ReloadSnap, WeaponRLocal, PalmLLocal);
	TestTrue(TEXT("Reload start still grips Foregrip_L (< 2 cm)"), ReloadStart.LeftPalmToForegripErrorCm < 2.0f);

	ReloadSnap.ReloadProgress01 = 0.58f; // Magazine insertion phase
	const FOutpostSolvedCharacterPose ReloadInsert = SolveProceduralPose(ReloadSnap, WeaponRLocal, PalmLLocal);
	TestEqual(TEXT("Reload insertion releases Foregrip_L influence"), ReloadInsert.LeftHandForegripWeight, 0.f);
	const float PalmToMagCm = static_cast<float>(FVector::Dist(ReloadInsert.PalmLCS.GetLocation(), ReloadInsert.WeaponMagTargetCS.GetLocation()));
	TestTrue(*FString::Printf(TEXT("Left hand reaches rifle magazine seat during insert (< 2 cm, actual %.3f cm)"), PalmToMagCm),
		PalmToMagCm < 2.0f);
	TestTrue(TEXT("Left hand moved noticeably away from Foregrip_L during reload"), ReloadInsert.LeftPalmToForegripErrorCm > 5.0f);

	ReloadSnap.ReloadProgress01 = 1.0f;
	const FOutpostSolvedCharacterPose ReloadEnd = SolveProceduralPose(ReloadSnap, WeaponRLocal, PalmLLocal);
	TestTrue(TEXT("Reload end returns Palm_L to Foregrip_L (< 2 cm)"), ReloadEnd.LeftPalmToForegripErrorCm < 2.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostCharacterAnimFeetAndMotionTest,
	"Outpost.CharacterAnim.FeetGroundedWithin2CmNoSlide",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostCharacterAnimFeetAndMotionTest::RunTest(const FString&)
{
	using namespace OutpostCharacterAnimRules;

	const FTransform WeaponRLocal = ComputeSocketLocalToBone(GetSpareWeaponRRefCS(), GetSpareRestHandRCS());
	const FTransform PalmLLocal = ComputeSocketLocalToBone(GetSparePalmLRefCS(), GetSpareRestHandLCS());

	// 1. Feet stay within <= 2.0 cm of ground across standing, 4-direction walking, ALL sprint stance phases, crouching, standup, and slopes
	struct FGroundCase
	{
		const TCHAR* Name;
		EOutpostCharacterLocomotionState State;
		float Fwd;
		float Right;
		float Gait01;
		float LeftDeltaZ;
		float RightDeltaZ;
	};
	const FGroundCase GroundCases[] = {
		{ TEXT("IdleFlat"),       EOutpostCharacterLocomotionState::Idle,       0.f,    0.f, 0.00f,   0.f,   0.f },
		{ TEXT("IdleSlopeUp"),    EOutpostCharacterLocomotionState::Idle,       0.f,    0.f, 0.00f,  16.f, -14.f },
		{ TEXT("IdleStepDown"),   EOutpostCharacterLocomotionState::Idle,       0.f,    0.f, 0.00f, -18.f,  10.f },
		{ TEXT("WalkFwd"),        EOutpostCharacterLocomotionState::Walk,     250.f,    0.f, 0.20f,   0.f,   0.f },
		{ TEXT("WalkBack"),       EOutpostCharacterLocomotionState::Walk,    -220.f,    0.f, 0.70f,   0.f,   0.f },
		{ TEXT("WalkLeft"),       EOutpostCharacterLocomotionState::Walk,       0.f, -220.f, 0.15f,   8.f,  -8.f },
		{ TEXT("WalkRight"),      EOutpostCharacterLocomotionState::Walk,       0.f,  220.f, 0.65f,  -8.f,   8.f },
		{ TEXT("RunPhase00"),     EOutpostCharacterLocomotionState::Run,      560.f,    0.f, 0.00f,   0.f,   0.f },
		{ TEXT("RunPhase05"),     EOutpostCharacterLocomotionState::Run,      560.f,    0.f, 0.05f,   0.f,   0.f },
		{ TEXT("RunPhase25"),     EOutpostCharacterLocomotionState::Run,      560.f,    0.f, 0.25f,   0.f,   0.f },
		{ TEXT("RunPhase45"),     EOutpostCharacterLocomotionState::Run,      560.f,    0.f, 0.45f,   0.f,   0.f },
		{ TEXT("RunSlope"),       EOutpostCharacterLocomotionState::Run,      560.f,    0.f, 0.02f,  10.f, -12.f },
		{ TEXT("CrouchIdle"),     EOutpostCharacterLocomotionState::CrouchIdle, 0.f,    0.f, 0.00f,  12.f, -10.f },
		{ TEXT("CrouchWalk"),     EOutpostCharacterLocomotionState::CrouchWalk,160.f,   0.f, 0.30f,   0.f,   0.f },
		{ TEXT("StandUpMid"),     EOutpostCharacterLocomotionState::StandUp,    0.f,    0.f, 0.00f,   0.f,   0.f },
	};

	for (const FGroundCase& C : GroundCases)
	{
		FOutpostCharacterAnimSnapshot Snap;
		Snap.State = C.State;
		Snap.ForwardSpeedCmS = C.Fwd;
		Snap.RightSpeedCmS = C.Right;
		Snap.GroundSpeedCmS = FVector2D(C.Fwd, C.Right).Size();
		Snap.GaitCycle01 = C.Gait01;
		Snap.StrideLengthCm = (C.State == EOutpostCharacterLocomotionState::Run) ? 152.f : 126.f;
		Snap.StandUpProgress01 = 0.55f;
		Snap.FootGroundDeltaZ[0] = C.LeftDeltaZ;
		Snap.FootGroundDeltaZ[1] = C.RightDeltaZ;
		Snap.bFootGroundValid[0] = true;
		Snap.bFootGroundValid[1] = true;

		const FOutpostSolvedCharacterPose Pose = SolveProceduralPose(Snap, WeaponRLocal, PalmLLocal);
		TestTrue(
			*FString::Printf(TEXT("%s: Stance foot height within <= 2.0 cm of ground (actual %.3f cm)"), C.Name, Pose.MaxStanceFootGroundErrorCm),
			Pose.MaxStanceFootGroundErrorCm <= 2.0f);
	}

	// 2. Zero foot sliding & <= 2 cm ground contact across the ENTIRE planted stance phase for Walk & Run
	auto CheckNoFootSlide = [&](const TCHAR* Label, EOutpostCharacterLocomotionState State, float SpeedCmS, float StrideCm)
	{
		FVector FirstWorldFoot = FVector::ZeroVector;
		float MaxDriftCm = 0.f;
		float MaxHeightErrCm = 0.f;
		constexpr int32 Steps = 10;
		for (int32 i = 0; i < Steps; ++i)
		{
			const float Phase = 0.02f + (0.46f * static_cast<float>(i) / static_cast<float>(Steps - 1)); // Full left stance [0.02..0.48]
			const float BodyX = Phase * StrideCm;
			FOutpostCharacterAnimSnapshot Snap;
			Snap.State = State;
			Snap.ForwardSpeedCmS = SpeedCmS;
			Snap.GroundSpeedCmS = SpeedCmS;
			Snap.StrideLengthCm = StrideCm;
			Snap.GaitCycle01 = Phase;
			const FOutpostSolvedCharacterPose Pose = SolveProceduralPose(Snap, WeaponRLocal, PalmLLocal);
			MaxHeightErrCm = FMath::Max(MaxHeightErrCm, Pose.MaxStanceFootGroundErrorCm);
			const FVector WorldFoot = FVector(BodyX, 0.f, 0.f) + Pose.FootPos[0];
			if (i == 0)
			{
				FirstWorldFoot = WorldFoot;
			}
			else
			{
				MaxDriftCm = FMath::Max(MaxDriftCm, static_cast<float>(FVector::Dist2D(FirstWorldFoot, WorldFoot)));
			}
		}
		TestTrue(*FString::Printf(TEXT("%s: planted stance foot height <= 2.0 cm across full stance (actual %.3f cm)"), Label, MaxHeightErrCm),
			MaxHeightErrCm <= 2.0f);
		TestTrue(*FString::Printf(TEXT("%s: planted stance foot does not slide (< 2.0 cm drift, actual %.3f cm)"), Label, MaxDriftCm),
			MaxDriftCm < 2.0f);
	};
	CheckNoFootSlide(TEXT("Walk250"), EOutpostCharacterLocomotionState::Walk, 250.f, 126.f);
	CheckNoFootSlide(TEXT("Run560"), EOutpostCharacterLocomotionState::Run, 560.f, 152.f);

	// 3. Special states: DodgeRoll 360 deg, Climb full rung cycle (68 cm, > 25 cm stroke + opposite L/R hands), Downed & StandUp
	FOutpostCharacterAnimSnapshot RollSnap;
	RollSnap.State = EOutpostCharacterLocomotionState::DodgeRoll;
	RollSnap.RollProgress01 = 0.5f;
	const FOutpostSolvedCharacterPose RollMid = SolveProceduralPose(RollSnap, WeaponRLocal, PalmLLocal);
	TestTrue(TEXT("DodgeRoll rotates pelvis through mid-roll (-180 deg)"), FMath::Abs(RollMid.PelvisRot.Pitch + 180.f) < 5.f);

	// Climb sampled across one full 68 cm rung cycle (peaking at 17 cm and 51 cm, NOT sitting on sin=0 zero-crossings!)
	float MinLeftHandZ = TNumericLimits<float>::Max();
	float MaxLeftHandZ = TNumericLimits<float>::Lowest();
	float MaxOppositeDiffCm = 0.f;
	for (int32 s = 0; s < 8; ++s)
	{
		FOutpostCharacterAnimSnapshot ClimbSnap;
		ClimbSnap.State = EOutpostCharacterLocomotionState::Climb;
		ClimbSnap.bHasWeapon = false;
		ClimbSnap.ClimbHeightCm = 68.f * (static_cast<float>(s) / 8.f);
		const FOutpostSolvedCharacterPose CP = SolveProceduralPose(ClimbSnap, WeaponRLocal, PalmLLocal);
		MinLeftHandZ = FMath::Min(MinLeftHandZ, static_cast<float>(CP.HandPos[0].Z));
		MaxLeftHandZ = FMath::Max(MaxLeftHandZ, static_cast<float>(CP.HandPos[0].Z));
		MaxOppositeDiffCm = FMath::Max(MaxOppositeDiffCm, static_cast<float>(FMath::Abs(CP.HandPos[0].Z - CP.HandPos[1].Z)));
	}
	const float ClimbStrokeCm = MaxLeftHandZ - MinLeftHandZ;
	TestTrue(*FString::Printf(TEXT("Climbing left hand moves > 25 cm across one rung cycle (actual %.2f cm)"), ClimbStrokeCm),
		ClimbStrokeCm > 25.f);
	TestTrue(*FString::Printf(TEXT("Climbing alternates left & right hands out of phase (> 25 cm separation, actual %.2f cm)"), MaxOppositeDiffCm),
		MaxOppositeDiffCm > 25.f);

	FOutpostCharacterAnimSnapshot DownSnap;
	DownSnap.State = EOutpostCharacterLocomotionState::Downed;
	const FOutpostSolvedCharacterPose DownPose = SolveProceduralPose(DownSnap, WeaponRLocal, PalmLLocal);
	TestTrue(TEXT("Downed body lies flat near ground (PelvisZ < 28 cm)"), DownPose.PelvisPos.Z < 28.f);

	FOutpostCharacterAnimSnapshot StandSnap;
	StandSnap.State = EOutpostCharacterLocomotionState::StandUp;
	StandSnap.StandUpProgress01 = 0.9f;
	const FOutpostSolvedCharacterPose StandPose = SolveProceduralPose(StandSnap, WeaponRLocal, PalmLLocal);
	TestTrue(TEXT("StandUp rises back toward standing pelvis height"), StandPose.PelvisPos.Z > 80.f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostCharacterAnimWeaponSwapLagTest,
	"Outpost.CharacterAnim.WeaponSwapNoDoubleShot150msLag",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostCharacterAnimWeaponSwapLagTest::RunTest(const FString&)
{
	// 1. Pure server swap guard under 150 ms network latency (Findings 1 & 2)
	const double SwapAt = 10.010;
	const double ReadyAt = SwapAt + AOutpostCharacter::WeaponSwapCooldownSeconds; // 10.130

	TestEqual(TEXT("First honest early shot during swap cooldown is buffered (not dropped)"),
		AOutpostCharacter::EvaluateServerShotSwapGuard(1, 1, 2, 2, 10.050, ReadyAt, false),
		EOutpostSwapShotDecision::BufferUntilReady);
	TestEqual(TEXT("Second early shot while one is already buffered is rejected (no double shot)"),
		AOutpostCharacter::EvaluateServerShotSwapGuard(1, 1, 2, 2, 10.070, ReadyAt, true),
		EOutpostSwapShotDecision::Reject);
	TestEqual(TEXT("Second shot arriving right AFTER cooldown while buffered shot is still pending is ALSO rejected (no double shot)"),
		AOutpostCharacter::EvaluateServerShotSwapGuard(1, 1, 2, 2, 10.140, ReadyAt, true),
		EOutpostSwapShotDecision::Reject);
	TestEqual(TEXT("Stale old-weapon shot arriving 150 ms after swap is rejected"),
		AOutpostCharacter::EvaluateServerShotSwapGuard(0, 1, 1, 2, 10.160, ReadyAt, false),
		EOutpostSwapShotDecision::Reject);
	TestEqual(TEXT("Foreign slot shot even long after swap is ALWAYS rejected"),
		AOutpostCharacter::EvaluateServerShotSwapGuard(0, 1, 2, 2, 12.000, ReadyAt, false),
		EOutpostSwapShotDecision::Reject);
	TestEqual(TEXT("Legitimate new-weapon shot after swap cooldown allowed immediately"),
		AOutpostCharacter::EvaluateServerShotSwapGuard(1, 1, 2, 2, 10.140, ReadyAt, false),
		EOutpostSwapShotDecision::AllowNow);

	// 2. Real AOutpostCharacter world test with genuine 150 ms delayed RPC queue + jitter!
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create Game test world"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	WorldWrapper.BeginPlayInTestWorld();
	UWorld* World = WorldWrapper.GetTestWorld();

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostCharacter* Char = World->SpawnActor<AOutpostCharacter>(AOutpostCharacter::StaticClass(), FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("Spawned AOutpostCharacter"), Char))
	{
		WorldWrapper.DestroyTestWorld(true);
		return false;
	}

	const float SpreadBefore = Char->CurrentSpread();
	const FVector AimEnd = Char->GetActorLocation() + FVector(1500.f, 0.f, 40.f);

	// Simulate real 150 ms one-way client->server RPC queue with packet jitter:
	// Client timeline:
	//   t=0.000: Shoot(slot=0, seq=1)            -> arrives at server t=0.150 (150 ms lag)
	//   t=0.020: Swap(slot=1, seq=2)             -> delayed by +50 ms jitter -> arrives at server t=0.220
	//   t=0.150: Honest Shoot(slot=1, seq=2)     -> normal 150 ms lag -> arrives at server t=0.300 (80 ms after server swap!)
	//   t=0.170: Duplicate Shoot(slot=1, seq=2)  -> arrives at server t=0.320 (while buffered shot still waits!) -> MUST be rejected!
	//   t=0.100: Stale Shoot(slot=0, seq=1)      -> delayed by +100 ms jitter -> arrives at server t=0.350 -> MUST be rejected!
	struct FDelayedRpc
	{
		double DeliverAtSec = 0.0;
		bool bIsSwap = false;
		uint8 Slot = 0;
		uint16 Seq = 0;
		bool bDelivered = false;
	};
	const double T0 = World->GetTimeSeconds();
	TArray<FDelayedRpc> Queue = {
		{ T0 + 0.150, false, 0, 1, false }, // Shoot slot 0 (150 ms lag)
		{ T0 + 0.220, true,  1, 2, false }, // Swap to slot 1 (150 ms + 50 ms jitter)
		{ T0 + 0.300, false, 1, 2, false }, // Honest slot 1 shot arriving 80 ms after swap -> MUST buffer & fire at T0+0.340!
		{ T0 + 0.320, false, 1, 2, false }, // Extra shot while buffer active -> MUST reject (no double shot)!
		{ T0 + 0.350, false, 0, 1, false }, // Stale old slot 0 shot after swap -> MUST reject & NEVER swap back to 0!
	};

	const int32 Slot0MagStart = Char->GetMagazine();
	int32 Slot1MagAtSwap = -1;
	bool bObservedBufferedShot = false;

	for (int32 Step = 0; Step < 50; ++Step)
	{
		WorldWrapper.TickTestWorld(0.01f); // 10 ms steps up to +500 ms
		const double Now = World->GetTimeSeconds();
		for (FDelayedRpc& Rpc : Queue)
		{
			if (!Rpc.bDelivered && Now + 0.0005 >= Rpc.DeliverAtSec)
			{
				Rpc.bDelivered = true;
				if (Rpc.bIsSwap)
				{
					Char->ServerSelectWeaponForTest(Rpc.Slot, Rpc.Seq);
					Slot1MagAtSwap = Char->GetMagazine();
				}
				else
				{
					Char->ServerShootForTest(Rpc.Slot, AimEnd, Rpc.Seq);
				}
			}
		}
		if (Char->HasPendingSwapShotForTest())
		{
			bObservedBufferedShot = true;
		}
	}

	TestTrue(TEXT("Honest early shot under 150 ms + jitter was genuinely buffered (not dropped)"), bObservedBufferedShot);
	TestFalse(TEXT("Buffered swap shot flushed cleanly once 120 ms cooldown elapsed"), Char->HasPendingSwapShotForTest());
	TestEqual(TEXT("Stale 150 ms old-weapon shot never snapped WeaponIndex back to 0"), Char->GetWeaponIndex(), 1);
	TestTrue(TEXT("Slot 1 magazine was recorded at swap"), Slot1MagAtSwap > 0);
	TestEqual(TEXT("Exactly ONE shot fired on slot 1 after swap (honest shot kept, duplicate rejected)"),
		Char->GetMagazine(), Slot1MagAtSwap - 1);

	// Foreign slot shot long after swap (even 500 ms later) MUST still be rejected without changing WeaponIndex!
	Char->ServerShootForTest(0, AimEnd, Char->GetServerWeaponSwapSeqForTest());
	TestEqual(TEXT("Foreign slot shot long after swap never switches WeaponIndex"), Char->GetWeaponIndex(), 1);

	// Finding 2: Host/Standalone SelectWeaponForTest MUST also enforce the 120 ms server cooldown (never bypassed!).
	Char->SelectWeaponForTest(0);
	TestEqual(TEXT("Host SelectWeapon switched to slot 0"), Char->GetWeaponIndex(), 0);
	TestEqual(TEXT("Slot 0 still reflects only its single pre-swap shot"), Char->GetMagazine(), Slot0MagStart - 1);
	const int32 Slot0BeforeHostEarly = Char->GetMagazine();
	Char->ServerShootForTest(0, AimEnd, Char->GetServerWeaponSwapSeqForTest());
	TestTrue(TEXT("Host swap enforces the 120 ms cooldown (early shot buffered, not instant double-shot)"),
		Char->HasPendingSwapShotForTest() && Char->GetMagazine() == Slot0BeforeHostEarly);

	// Inventory weapon swap MUST renew sequence number, swap cooldown AND clear any pending buffered shot together!
	AOutpostPlayerState* SwapPS = World->SpawnActor<AOutpostPlayerState>(AOutpostPlayerState::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (TestNotNull(TEXT("Spawned PlayerState for inventory swap test"), SwapPS))
	{
		Char->SetPlayerState(SwapPS);
		UOutpostInventoryComponent* Inv = SwapPS->GetInventory();
		if (TestNotNull(TEXT("Inventory exists on PlayerState"), Inv))
		{
			Inv->InitializeLoadout(TEXT("swap_inv_test"), true);
			Inv->ServerGrantQuestItem(FName(TEXT("karabiner")), 1, 0, true);
			Char->SyncAmmoWithInventory();
			// Re-trigger swap + buffered shot so we verify inventory swap clears all 3 together.
			Char->SelectWeaponForTest(1);
			Char->SelectWeaponForTest(0);
			const uint16 SeqBeforeInvSwap = Char->GetServerWeaponSwapSeqForTest();
			Char->ServerShootForTest(0, AimEnd, SeqBeforeInvSwap);
			TestTrue(TEXT("Buffered shot armed before inventory weapon swap"), Char->HasPendingSwapShotForTest());

			const int64 ShotgunId = Inv->ServerGrantItem(TEXT("schrotflinte"), 1, 0, 1, true);
			TestTrue(TEXT("Granted shotgun for inventory swap"), ShotgunId > 0);
			TestEqual(TEXT("Equip shotgun into WeaponSet1Main"),
				static_cast<uint8>(Inv->RequestEquipItem(ShotgunId, EOutpostEquipSlot::WeaponSet1Main, Inv->GetTransactionSeq())),
				static_cast<uint8>(EOutpostInventoryOpResult::Success));
			Char->SyncAmmoWithInventory();

			TestFalse(TEXT("Inventory weapon swap cleared pending buffered shot"), Char->HasPendingSwapShotForTest());
			TestNotEqual(TEXT("Inventory weapon swap advanced ServerWeaponSwapSeq"), Char->GetServerWeaponSwapSeqForTest(), SeqBeforeInvSwap);
			TestTrue(TEXT("Inventory weapon swap renewed swap cooldown"),
				Char->GetServerWeaponSwapReadyTimeForTest() > World->GetTimeSeconds() + 0.05);
		}
		Char->SetPlayerState(nullptr);
		SwapPS->Destroy();
	}

	// Verify shooting-feel spread invariance
	TestTrue(TEXT("CurrentSpread remains unchanged by character animation/model layer"),
		FMath::IsNearlyEqual(Char->CurrentSpread(), SpreadBefore, 0.001f));

	WorldWrapper.DestroyTestWorld(true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostCharacterAnimNpcModulesAndUroTest,
	"Outpost.CharacterAnim.NpcModulesUroAndZeroServerCost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostCharacterAnimNpcModulesAndUroTest::RunTest(const FString&)
{
	using namespace OutpostCharacterAnimRules;

	// 1. Modular body + 5 armor slots with hides rule & reserved empty morph targets for future Character Editor
	const FOutpostCharacterAppearanceConfig PlayerCfg = BuildPlayerAppearanceConfig(TEXT("A01"));
	TestTrue(TEXT("ReservedBodyMorphTargets starts empty (body shapes deferred per Main)"), PlayerCfg.ReservedBodyMorphTargets.IsEmpty());
	for (int32 i = 0; i < static_cast<int32>(EOutpostCharacterArmorSlot::Count); ++i)
	{
		const EOutpostCharacterArmorSlot Slot = static_cast<EOutpostCharacterArmorSlot>(i);
		TestFalse(TEXT("Each of the 5 armor slots has a modular mesh path"), PlayerCfg.ArmorSlotMeshPaths[i].IsEmpty());
		TestTrue(TEXT("A01 armor slot hides its corresponding base body part"),
			ShouldHideBaseBodyPartForSlot(Slot, PlayerCfg.ArmorSlotMeshPaths[i]));
	}
	TestFalse(TEXT("Base undersuit Torso mesh does NOT hide base body part"),
		ShouldHideBaseBodyPartForSlot(EOutpostCharacterArmorSlot::Chest, TEXT("/Game/Characters/Spare/Modules/SK_Spare_Torso.SK_Spare_Torso")));

	// 2. Real world test with spawned AOutpostNpc Worker & PatrolSoldier (verifies Finding 5: replicated NpcId/Role & weapon fallback!)
	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create Game test world for NPC character test"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		return false;
	}
	WorldWrapper.BeginPlayInTestWorld();
	UWorld* World = WorldWrapper.GetTestWorld();

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AOutpostNpc* WorkerNpc = World->SpawnActor<AOutpostNpc>(AOutpostNpc::StaticClass(), FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator, SpawnParams);
	AOutpostNpc* PatrolNpc = World->SpawnActor<AOutpostNpc>(AOutpostNpc::StaticClass(), FVector(400.f, 0.f, 100.f), FRotator::ZeroRotator, SpawnParams);
	if (TestNotNull(TEXT("Spawned Worker NPC"), WorkerNpc) && TestNotNull(TEXT("Spawned Patrol NPC"), PatrolNpc))
	{
		FOutpostNpcDef WorkerDef;
		WorkerDef.Id = FName(TEXT("npc_cook_01"));
		WorkerDef.DisplayName = TEXT("Cook");
		WorkerDef.Role = EOutpostNpcRole::Worker;
		WorkerDef.WeaponId = FString();
		WorkerDef.ArmorColor = FLinearColor(0.25f, 0.30f, 0.22f);
		WorkerDef.AccentColor = FLinearColor(0.70f, 0.50f, 0.15f);
		WorkerNpc->InitializeWorker(WorkerDef, nullptr);

		FOutpostPatrolSquadDef SquadDef;
		SquadDef.Id = FName(TEXT("squad_north"));
		SquadDef.Health = 120.f;
		FOutpostPatrolMemberDef MemberDef;
		MemberDef.Id = FName(TEXT("patrol_01"));
		MemberDef.Callsign = TEXT("North-1");
		FOutpostPatrolRouteDef RouteDef;
		RouteDef.Id = FName(TEXT("route_north"));
		PatrolNpc->InitializePatrolSoldier(SquadDef, MemberDef, RouteDef, 0, 1);

		WorldWrapper.TickTestWorld(0.05f);

		// Verify Finding 5: NpcId and Role are replicated in RepState so clients build the right role modules!
		TestEqual(TEXT("Worker NpcId replicated in RepState"), WorkerNpc->GetRepState().NpcId, FName(TEXT("npc_cook_01")));
		TestEqual(TEXT("Worker Role replicated in RepState"), WorkerNpc->GetRepState().Role, EOutpostNpcRole::Worker);
		TestEqual(TEXT("Patrol NpcId replicated in RepState"), PatrolNpc->GetRepState().NpcId, FName(TEXT("patrol_01")));
		TestEqual(TEXT("Patrol Role replicated in RepState"), PatrolNpc->GetRepState().Role, EOutpostNpcRole::PatrolSoldier);
		TestFalse(TEXT("Unarmed Worker hides weapon visual"), WorkerNpc->HasVisibleWeaponVisual());
		TestTrue(TEXT("Armed Patrol keeps visible weapon visual (real SK_Rifle OR placeholder fallback)"), PatrolNpc->HasVisibleWeaponVisual());

		const FOutpostCharacterAppearanceConfig WorkerCfg = BuildNpcAppearanceConfig(
			WorkerNpc->GetRepState().NpcId, WorkerNpc->GetRepState().Role, WorkerNpc->GetRepState().ArmorColor, WorkerNpc->GetRepState().AccentColor);
		const FOutpostCharacterAppearanceConfig PatrolCfg = BuildNpcAppearanceConfig(
			PatrolNpc->GetRepState().NpcId, PatrolNpc->GetRepState().Role, PatrolNpc->GetRepState().ArmorColor, PatrolNpc->GetRepState().AccentColor);
		TestEqual(TEXT("NPCs share SK_Spare base skeleton"), WorkerCfg.BaseSkeletonMeshPath, PlayerCfg.BaseSkeletonMeshPath);
		TestNotEqual(TEXT("Worker and Patrol wear different modular helmets/heads"),
			WorkerCfg.ArmorSlotMeshPaths[static_cast<int32>(EOutpostCharacterArmorSlot::Head)],
			PatrolCfg.ArmorSlotMeshPaths[static_cast<int32>(EOutpostCharacterArmorSlot::Head)]);
	}
	WorldWrapper.DestroyTestWorld(true);

	// 3. Distance scaling & zero Dedicated Server animation cost
	TestEqual(TEXT("Dedicated server always gets DetailTier::None (zero bone work)"),
		ComputeAnimDetailTier(500.f, false, true), EOutpostCharacterAnimDetailTier::None);
	TestEqual(TEXT("Local player always gets DetailTier::Full"),
		ComputeAnimDetailTier(0.f, true, false), EOutpostCharacterAnimDetailTier::Full);
	TestEqual(TEXT("Nearby remote player (15 m) gets Full"),
		ComputeAnimDetailTier(1500.f, false, false), EOutpostCharacterAnimDetailTier::Full);
	TestEqual(TEXT("Mid-distance remote player (40 m) gets Mid"),
		ComputeAnimDetailTier(4000.f, false, false), EOutpostCharacterAnimDetailTier::Mid);
	TestEqual(TEXT("Distant remote player (80 m) gets Far"),
		ComputeAnimDetailTier(8000.f, false, false), EOutpostCharacterAnimDetailTier::Far);

	FAnimUpdateRateParameters LocalUro;
	FAnimUpdateRateParameters RemoteUro;
	ConfigureCharacterUro(&LocalUro, true);
	ConfigureCharacterUro(&RemoteUro, false);
	TestTrue(TEXT("Remote URO skips frames on LOD1 while local player evaluates every frame"),
		LocalUro.LODToFrameSkipMap.FindRef(1) == 0 && RemoteUro.LODToFrameSkipMap.FindRef(1) >= 1);
	TestTrue(TEXT("Remote URO skips aggressively on LOD3 (>= 4 frames)"),
		RemoteUro.LODToFrameSkipMap.FindRef(3) >= 4);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostDataDrivenWeaponsAndPatienceTest,
	"Outpost.CharacterAnim.DataDrivenWeaponsAndPatienceSockets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostDataDrivenWeaponsAndPatienceTest::RunTest(const FString&)
{
	using namespace OutpostCharacterAnimRules;

	// 1. Verify A01 Shoulder_R matches art-source/export/spare/modules/sizes.json (ce823c7)
	const FTransform ShoulderR = GetSpareShoulderRRefCS();
	TestTrue(TEXT("Shoulder_R matches modules/sizes.json (16, 26, 166)"),
		ShoulderR.GetLocation().Equals(FVector(16.0f, 26.0f, 166.0f), 0.01f));

	// 2. Verify ParseWeaponExportJson reads Patience.json schema (sockets, muzzle, clip timings, Fill, story_marks [7,8])
	const FString TempJsonPath = FPaths::ProjectIntermediateDir() / TEXT("WeaponExportTest/Patience.json");
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(TempJsonPath), true);
	const FString PatienceExportJson = TEXT(R"JSON({
		"muzzle_cm": [77.24, 0, 6.84],
		"ue_reference_sockets": {
			"Foregrip_L": { "bone": "root", "position_cm": [39.47, -1.3, -2.276], "rotation_xyzw": [-0.27563733, 0.0, 0.0, 0.96126175] },
			"Stock":      { "bone": "root", "position_cm": [-22.44, -3.38, 3.5],  "rotation_xyzw": [0.0, 0.0, 0.05233602, 0.99862957] },
			"MagTarget":  { "bone": "root", "position_cm": [19.42, 0.0, -18.14],  "rotation_xyzw": [0.0, 0.0, 0.0, 1.0] },
			"Eject":      { "bone": "root", "position_cm": [8.0, 7.16, 8.05],     "rotation_xyzw": [0.0, 0.0, 0.0, 1.0] }
		},
		"ammo": { "material": "M_Ammo_Patience", "parameter": "Fill", "capacity": 75 },
		"animation": { "seconds": { "Fire": 0.1, "Reload": 2.9 }, "insert_fraction": 0.72 },
		"story_marks": [7, 8],
		"story_switch": {
			"parameter": "StoryMarks",
			"default": 7,
			"material": "M_Patience_Eighth",
			"opacity_mask": "StoryMarks > 7.5"
		}
	})JSON");
	TestTrue(TEXT("Write Patience.json test fixture"), FFileHelper::SaveStringToFile(PatienceExportJson, *TempJsonPath));
	FOutpostWeaponPoseParams ParsedPatience;
	FString Err;
	const bool bParsed = ParseWeaponExportJson(TempJsonPath, ParsedPatience, &Err);
	IFileManager::Get().Delete(*TempJsonPath, false, true);
	TestTrue(FString::Printf(TEXT("ParseWeaponExportJson succeeded (%s)"), *Err), bParsed);
	TestTrue(TEXT("Parsed Patience muzzle == (77.24, 0, 6.84)"), ParsedPatience.MuzzleLocal.Equals(FVector(77.24f, 0.f, 6.84f), 0.01f));
	TestTrue(TEXT("Parsed Patience Foregrip_L == (39.47, -1.3, -2.276)"),
		ParsedPatience.ForegripLocal.GetLocation().Equals(FVector(39.47f, -1.3f, -2.276f), 0.01f));
	TestTrue(TEXT("Parsed Patience MagTarget == (19.42, 0, -18.14)"),
		ParsedPatience.MagTargetLocal.GetLocation().Equals(FVector(19.42f, 0.f, -18.14f), 0.01f));
	TestTrue(TEXT("Parsed Patience Fire == 0.10 s"), FMath::IsNearlyEqual(ParsedPatience.FireClipSeconds, 0.10f, 0.001f));
	TestTrue(TEXT("Parsed Patience Reload == 2.90 s"), FMath::IsNearlyEqual(ParsedPatience.ReloadClipSeconds, 2.90f, 0.001f));
	TestTrue(TEXT("Parsed Patience Insert == 72% (2.088 s)"),
		FMath::IsNearlyEqual(ParsedPatience.ReloadInsertAt, 0.72f, 0.001f)
		&& FMath::IsNearlyEqual(ParsedPatience.ReloadClipSeconds * ParsedPatience.ReloadInsertAt, 2.088f, 0.002f));
	TestEqual(TEXT("Parsed Patience ammo param == Fill"), ParsedPatience.AmmoMaterialParam, FName(TEXT("Fill")));
	TestEqual(TEXT("Parsed Patience story marks start == 7"), ParsedPatience.StoryMarksStart, 7);
	TestEqual(TEXT("Parsed Patience story marks after H7 == 8"), ParsedPatience.StoryMarksAfterStory, 8);
	TestEqual(TEXT("Parsed Patience story_switch material == M_Patience_Eighth"), ParsedPatience.StoryMarksMaterialSlot, FString(TEXT("M_Patience_Eighth")));
	TestEqual(TEXT("Parsed Patience story_switch parameter == StoryMarks"), ParsedPatience.StoryMarksParam, FName(TEXT("StoryMarks")));
	TestTrue(TEXT("M_Patience_Eighth recognized as 8th story notch slot"),
		IsEighthStoryMarkMaterialSlot(FName(TEXT("M_Patience_Eighth")), ParsedPatience.StoryMarksMaterialSlot));

	// 3. Verify Door Opener (Schleuse.json, 99467b5) parses cleanly: 6 rounds, 95 RPM, Fire 0.60 s, Eject 0.30 s,
	//    Reload 2.40 s / seat 1.56 s (65%), Foregrip_L on bolt with 3.35 cm pump travel, fixed MagTarget vs moving Magazine,
	//    central ballistic Muzzle + dual visual Muzzle_L / Muzzle_R!
	const FString SchleuseJsonPath = FPaths::ProjectIntermediateDir() / TEXT("WeaponExportTest/Schleuse.json");
	const FString SchleuseExportJson = TEXT(R"JSON({
		"item_id": "schrotflinte",
		"magazine": 6,
		"rounds_per_minute": 95,
		"muzzle_cm": [51, 0, 5.88],
		"pump_travel_cm": 3.35,
		"ue_reference_sockets": {
			"Foregrip_L": { "bone": "bolt",     "position_cm": [26.25, 2.44, -2.02], "rotation_xyzw": [0.0, 0.0, 0.0, 1.0] },
			"Stock":      { "bone": "root",     "position_cm": [-33.54, -2.38, -4.25], "rotation_xyzw": [0.0, 0.0, 0.06104855, 0.99813479] },
			"Muzzle":     { "bone": "bells",    "position_cm": [51.0, 0.0, 5.88],    "rotation_xyzw": [0.0, 0.0, 0.0, 1.0] },
			"Muzzle_L":   { "bone": "bells",    "position_cm": [51.0, -2.44, 5.88],  "rotation_xyzw": [0.0, 0.0, 0.0, 1.0] },
			"Muzzle_R":   { "bone": "bells",    "position_cm": [51.0, 2.44, 5.88],   "rotation_xyzw": [0.0, 0.0, 0.0, 1.0] },
			"Eject":      { "bone": "root",     "position_cm": [10.0, 4.45, 6.51],   "rotation_xyzw": [0.0, 0.0, 0.0, 1.0] },
			"Magazine":   { "bone": "magazine", "position_cm": [10.04, -2.84, -0.83],"rotation_xyzw": [0.0, 0.0, 0.0, 1.0] },
			"MagTarget":  { "bone": "root",     "position_cm": [10.04, 0.0, -2.66],  "rotation_xyzw": [0.0, 0.0, 0.0, 1.0] }
		},
		"ammo": { "material": "M_Ammo_Schleuse", "parameter": "Fill", "capacity": 6 },
		"animation": {
			"seconds": { "Fire": 0.6, "Reload": 2.4 },
			"events_seconds": { "Fire": { "eject": 0.3 } },
			"insert_fraction": 0.65
		}
	})JSON");
	TestTrue(TEXT("Write Schleuse.json test fixture"), FFileHelper::SaveStringToFile(SchleuseExportJson, *SchleuseJsonPath));
	FOutpostWeaponPoseParams SchleusePose;
	FString SchleuseErr;
	const bool bParsedSchleuse = ParseWeaponExportJson(SchleuseJsonPath, SchleusePose, &SchleuseErr);
	IFileManager::Get().Delete(*SchleuseJsonPath, false, true);
	TestTrue(FString::Printf(TEXT("ParseWeaponExportJson Schleuse succeeded (%s)"), *SchleuseErr), bParsedSchleuse);
	TestTrue(TEXT("Schleuse ballistic Muzzle == (51, 0, 5.88)"), SchleusePose.MuzzleLocal.Equals(FVector(51.f, 0.f, 5.88f), 0.01f));
	TestTrue(TEXT("Schleuse has dual visual muzzles Muzzle_L & Muzzle_R"),
		SchleusePose.bHasDualVisualMuzzles
		&& SchleusePose.MuzzleLeftLocal.Equals(FVector(51.f, -2.44f, 5.88f), 0.01f)
		&& SchleusePose.MuzzleRightLocal.Equals(FVector(51.f, 2.44f, 5.88f), 0.01f));
	TestEqual(TEXT("Schleuse Foregrip_L bone is bolt"), SchleusePose.ForegripBone, FName(TEXT("bolt")));
	TestTrue(TEXT("Schleuse pump_travel_cm == 3.35"), FMath::IsNearlyEqual(SchleusePose.PumpTravelCm, 3.35f, 0.005f));
	TestTrue(TEXT("Schleuse MaxForegripSlideRearCm == 6.0 cm while Patience uses 2.5 cm (measured clearance)"),
		FMath::IsNearlyEqual(SchleusePose.MaxForegripSlideRearCm, ShotgunMaxAimForegripSlideRearCm, 0.01f)
		&& FMath::IsNearlyEqual(ParsedPatience.MaxForegripSlideRearCm, PatienceMaxAimForegripSlideRearCm, 0.01f));
	TestTrue(TEXT("Schleuse Fire == 0.60 s, Eject == 0.30 s, Reload == 2.40 s, Seat == 1.56 s"),
		FMath::IsNearlyEqual(SchleusePose.FireClipSeconds, 0.60f, 0.001f)
		&& FMath::IsNearlyEqual(SchleusePose.FireEjectSeconds, 0.30f, 0.001f)
		&& FMath::IsNearlyEqual(SchleusePose.ReloadClipSeconds, 2.40f, 0.001f)
		&& FMath::IsNearlyEqual(SchleusePose.ReloadClipSeconds * SchleusePose.ReloadInsertAt, 1.56f, 0.002f));
	TestTrue(TEXT("Schleuse MagTarget fixed on receiver != moving Magazine socket"),
		SchleusePose.MagTargetLocal.GetLocation().Equals(FVector(10.04f, 0.f, -2.66f), 0.01f)
		&& SchleusePose.MagazineLocal.GetLocation().Equals(FVector(10.04f, -2.84f, -0.83f), 0.01f)
		&& SchleusePose.MagazineBone == FName(TEXT("magazine")));

	// 3b. Verify left hand tracks Foregrip_L on bolt back by 3.35 cm at eject/open (0.30 s) while MagTarget stays fixed!
	const FTransform WeaponRLocal = ComputeSocketLocalToBone(GetSpareWeaponRRefCS(), GetSpareRestHandRCS());
	const FTransform PalmLLocal = ComputeSocketLocalToBone(GetSparePalmLRefCS(), GetSpareRestHandLCS());
	{
		FOutpostCharacterAnimSnapshot RestSnap;
		RestSnap.WorldTime = 1.0;
		RestSnap.State = EOutpostCharacterLocomotionState::Idle;
		RestSnap.DetailTier = EOutpostCharacterAnimDetailTier::Full;
		RestSnap.bHasWeapon = true;
		RestSnap.WeaponPose = SchleusePose;
		RestSnap.FireElapsedSeconds = -1.f;
		const FOutpostSolvedCharacterPose RestPose = SolveProceduralPose(RestSnap, WeaponRLocal, PalmLLocal);

		FOutpostCharacterAnimSnapshot PumpSnap = RestSnap;
		PumpSnap.FireElapsedSeconds = 0.30f; // Eject peak
		PumpSnap.bHasLiveMagazineBoneDelta = true;
		PumpSnap.LiveMagazineBoneDeltaCm = FVector(0.f, 0.f, -8.f);
		const FOutpostSolvedCharacterPose PumpPose = SolveProceduralPose(PumpSnap, WeaponRLocal, PalmLLocal);

		TestTrue(TEXT("Schleuse pump travel reaches -3.35 cm at eject (0.30 s)"),
			FMath::IsNearlyEqual(PumpPose.ActivePumpTravelOffsetCm, -3.35f, 0.05f));
		const float ForegripShift = static_cast<float>(FVector::Dist(RestPose.WeaponForegripLCS.GetLocation(), PumpPose.WeaponForegripLCS.GetLocation()));
		TestTrue(TEXT("Left hand follows Foregrip_L rearward by ~3.35 cm"),
			FMath::IsNearlyEqual(ForegripShift, 3.35f, 0.15f) && PumpPose.LeftPalmToForegripErrorCm < 1.5f);
		TestTrue(TEXT("MagTarget remains fixed on receiver while Magazine moves independently"),
			RestPose.WeaponMagTargetCS.GetLocation().Equals(PumpPose.WeaponMagTargetCS.GetLocation(), 0.05f)
			&& FVector::Dist(RestPose.WeaponMagazineCS.GetLocation(), PumpPose.WeaponMagazineCS.GetLocation()) > 7.5f);
	}

	// 3c. Verify StoryMarks 7 -> 8 switching supports BOTH dedicated 8th-notch material slot AND mask parameters
	{
		TestTrue(TEXT("Dedicated 8th notch material slot recognized"),
			IsEighthStoryMarkMaterialSlot(FName(TEXT("M_Patience_Mark8")), FString()));
		TestTrue(TEXT("Explicit 8th notch slot recognized"),
			IsEighthStoryMarkMaterialSlot(FName(TEXT("M_Custom_Eighth")), TEXT("M_Custom_Eighth")));
		TestFalse(TEXT("Ammo slot excluded from story mark masks"),
			IsStoryMarkMaskCandidateSlot(FName(TEXT("M_Ammo_Patience")), FString()));
		bool bShow8 = true;
		float Alpha8 = 1.f;
		ComputeStoryMarkVisualState(7, 7, 8, bShow8, Alpha8);
		TestFalse(TEXT("7 marks hides 8th notch"), bShow8);
		TestTrue(TEXT("7 marks sets StoryMark8 alpha == 0"), FMath::IsNearlyZero(Alpha8));
		ComputeStoryMarkVisualState(8, 7, 8, bShow8, Alpha8);
		TestTrue(TEXT("8 marks shows 8th notch"), bShow8);
		TestTrue(TEXT("8 marks sets StoryMark8 alpha == 1"), FMath::IsNearlyEqual(Alpha8, 1.f));
	}

	// 4. Verify procedural Spare pose keeps BOTH hands < 2.0 cm on Patience (39.47 cm long Foregrip_L) across stances!
	const EOutpostCharacterLocomotionState TestStates[] = {
		EOutpostCharacterLocomotionState::Idle,
		EOutpostCharacterLocomotionState::Walk,
		EOutpostCharacterLocomotionState::Run,
		EOutpostCharacterLocomotionState::CrouchWalk,
		EOutpostCharacterLocomotionState::Prone,
	};
	for (EOutpostCharacterLocomotionState St : TestStates)
	{
		FOutpostCharacterAnimSnapshot Snap;
		Snap.WorldTime = 2.5;
		Snap.State = St;
		Snap.DetailTier = EOutpostCharacterAnimDetailTier::Full;
		Snap.bHasWeapon = true;
		Snap.bUsingSidearm = false;
		Snap.bAiming = (St == EOutpostCharacterLocomotionState::Idle || St == EOutpostCharacterLocomotionState::Prone);
		Snap.WeaponPose = ParsedPatience;
		Snap.ReloadInsertAt = ParsedPatience.ReloadInsertAt;

		const FOutpostSolvedCharacterPose Solved = SolveProceduralPose(Snap, WeaponRLocal, PalmLLocal);
		TestTrue(FString::Printf(TEXT("Patience stance %d: Right hand < 2.0 cm (%.3f)"), static_cast<int32>(St), Solved.RightHandToGripErrorCm),
			Solved.RightHandToGripErrorCm < 2.0f);
		TestTrue(FString::Printf(TEXT("Patience stance %d: Left palm on 39.47 cm Foregrip_L < 2.0 cm (%.3f)"), static_cast<int32>(St), Solved.LeftPalmToForegripErrorCm),
			Solved.LeftPalmToForegripErrorCm < 2.0f);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostCharacterAnimAimingPostureMatrixTest,
	"Outpost.CharacterAnim.AimingPostureAllWeaponsStancesAndAngles",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostCharacterAnimAimingPostureMatrixTest::RunTest(const FString&)
{
	using namespace OutpostCharacterAnimRules;

	const FTransform WeaponRLocal = ComputeSocketLocalToBone(GetSpareWeaponRRefCS(), GetSpareRestHandRCS());
	const FTransform PalmLLocal = ComputeSocketLocalToBone(GetSparePalmLRefCS(), GetSpareRestHandLCS());

	auto MakeWeaponPose = [](const TCHAR* Id, bool bSidearm, const FTransform& Foregrip, const FTransform& Stock, bool bHasStock) -> FOutpostWeaponPoseParams
	{
		FOutpostWeaponPoseParams P;
		P.bHasExplicitData = true;
		P.ForegripLocal = Foregrip;
		P.MaxForegripSlideRearCm = bSidearm ? 0.f : GetDefaultMaxForegripSlideRearCm(FString(Id), 0.f);
		P.bHasStock = bHasStock;
		P.StockLocal = Stock;
		P.SightLocal = GetWeaponSightLocal(FString(Id), bSidearm);
		P.bHasExplicitSight = true;
		P.TriggerFinger = GetMeasuredFingerConfigForWeapon(FString(Id), bSidearm);
		P.MagTargetLocal = GetWeaponMagTargetLocal(bSidearm);
		P.MagazineLocal = P.MagTargetLocal;
		return P;
	};

	struct FWeaponCase
	{
		const TCHAR* Name;
		bool bSidearm;
		FOutpostWeaponPoseParams Pose;
	};
	const FWeaponCase Weapons[] = {
		{
			TEXT("Rifle"), false,
			MakeWeaponPose(
				TEXT("assault_rifle"), false,
				FTransform(FQuat::Identity, FVector(29.54, 0.0, -1.37)),
				FTransform(FQuat::Identity, FVector(-30.7814, -2.1, 2.775)),
				true)
		},
		{
			TEXT("Schleuse"), false,
			MakeWeaponPose(
				TEXT("schrotflinte"), false,
				FTransform(FQuat::Identity, FVector(26.25, 2.44, -2.02)),
				FTransform(FQuat(0.0, 0.0, 0.06104855, 0.99813479).GetNormalized(), FVector(-33.54, -2.38, -4.25)),
				true)
		},
		{
			TEXT("Patience"), false,
			MakeWeaponPose(
				TEXT("patience"), false,
				FTransform(FQuat(-0.27563733, 0.0, 0.0, 0.96126175).GetNormalized(), FVector(39.47, -1.3, -2.276)),
				FTransform(FQuat(0.0, 0.0, 0.05233602, 0.99862957).GetNormalized(), FVector(-22.44, -3.38, 3.5)),
				true)
		},
		{
			TEXT("Pistol"), true,
			MakeWeaponPose(
				TEXT("service_pistol"), true,
				FTransform(FQuat::Identity, FVector(4.5, -1.8, -2.5)),
				FTransform::Identity,
				false)
		},
	};

	const EOutpostCharacterLocomotionState Stances[] = {
		EOutpostCharacterLocomotionState::Idle,
		EOutpostCharacterLocomotionState::CrouchIdle,
		EOutpostCharacterLocomotionState::Prone,
	};
	const float Pitches[] = { -60.f, -45.f, -30.f, 0.f, 30.f, 45.f, 60.f };
	const float Yaws[] = { -55.f, -30.f, 0.f, 30.f, 55.f };

	// Full 420-case sweep: 4 weapons x 3 stances x 7 pitches [-60..+60] x 5 yaws [-55..+55]
	for (const FWeaponCase& W : Weapons)
	{
		for (EOutpostCharacterLocomotionState St : Stances)
		{
			for (float Pitch : Pitches)
			{
				for (float Yaw : Yaws)
				{
					FOutpostCharacterAnimSnapshot Snap;
					Snap.WorldTime = 0.0;
					Snap.State = St;
					Snap.DetailTier = EOutpostCharacterAnimDetailTier::Full;
					Snap.bHasWeapon = true;
					Snap.bUsingSidearm = W.bSidearm;
					Snap.bAiming = true;
					Snap.AimBlend01 = 1.f;
					Snap.AimPitchDeg = Pitch;
					Snap.AimYawDeltaDeg = Yaw;
					Snap.WeaponPose = W.Pose;
					Snap.BodyMetrics = GetDefaultAimBodyMetrics();

					const FOutpostSolvedCharacterPose Pose = SolveProceduralPose(Snap, WeaponRLocal, PalmLLocal);
					const FString Tag = FString::Printf(TEXT("%s st=%d p=%.0f y=%.0f"), W.Name, static_cast<int32>(St), Pitch, Yaw);
					const bool bIsProne = (St == EOutpostCharacterLocomotionState::Prone);
					const float StockTolCm = bIsProne ? ProneStockVerticalToleranceCm : 0.05f;
					const float VertTolCm = bIsProne ? ProneAimVerticalToleranceCm : AimEyeToleranceCm;

					if (!W.bSidearm)
					{
						TestTrue(*FString::Printf(TEXT("%s: Stock touches rotated Shoulder_R (<= %.2f cm, actual %.4f)"), *Tag, StockTolCm, Pose.StockToShoulderErrorCm),
							Pose.StockToShoulderErrorCm <= StockTolCm);
					}
					TestTrue(*FString::Printf(TEXT("%s: Right hand on Grip_R (< 0.05 cm, actual %.4f)"), *Tag, Pose.RightHandToGripErrorCm),
						Pose.RightHandToGripErrorCm < 0.05f);
					TestTrue(*FString::Printf(TEXT("%s: Left palm on Foregrip_L (< 0.05 cm, actual %.4f)"), *Tag, Pose.LeftPalmToForegripErrorCm),
						Pose.LeftPalmToForegripErrorCm < 0.05f);
					TestTrue(*FString::Printf(TEXT("%s: Left arm reserve >= 4%% (actual %.2f%%)"), *Tag, Pose.LeftArmReachReservePct),
						Pose.LeftArmReachReservePct >= 4.0f);
					TestTrue(*FString::Printf(TEXT("%s: Head roll <= 25 deg (actual %.2f)"), *Tag, Pose.HeadRollDeg),
						FMath::Abs(Pose.HeadRollDeg) <= MaxAimHeadRollDeg + 0.01f);
					TestTrue(*FString::Printf(TEXT("%s: Neck+Head yaw vs torso <= 50 deg (actual %.2f)"), *Tag, Pose.NeckHeadYawVsTorsoDeg),
						Pose.NeckHeadYawVsTorsoDeg <= MaxAimNeckHeadYawDeg + 0.01f);
					TestTrue(*FString::Printf(TEXT("%s: Gaze remains on target (< 0.1 deg, actual %.3f)"), *Tag, Pose.GazeErrorDeg),
						Pose.GazeErrorDeg < 0.1f);
					TestTrue(*FString::Printf(TEXT("%s: Vertical eye-to-sight <= %.1f cm (actual %.3f)"), *Tag, VertTolCm, Pose.AimEyeVerticalErrorCm),
						FMath::Abs(Pose.AimEyeVerticalErrorCm) <= VertTolCm);
					TestTrue(*FString::Printf(TEXT("%s: Foregrip slide within [-%.1f..0] cm (actual %.3f)"), *Tag, W.Pose.MaxForegripSlideRearCm, Pose.ActiveForegripSlideXCm),
						Pose.ActiveForegripSlideXCm >= -W.Pose.MaxForegripSlideRearCm - 0.001f && Pose.ActiveForegripSlideXCm <= 0.001f);
					TestTrue(*FString::Printf(TEXT("%s: Stance feet grounded <= 2.0 cm (actual %.3f)"), *Tag, Pose.MaxStanceFootGroundErrorCm),
						Pose.MaxStanceFootGroundErrorCm <= 2.0f);

					if (W.bSidearm)
					{
						TestTrue(*FString::Printf(TEXT("%s: Pistol lateral eye-to-sight <= 1.5 cm (actual %.3f)"), *Tag, Pose.AimEyeLateralErrorCm),
							FMath::Abs(Pose.AimEyeLateralErrorCm) <= AimEyeToleranceCm && (bIsProne || Pose.bAimEyeTargetReached));
					}
					else
					{
						// Approved Round 5 shoulder point (12 / 6 / 162) cm with real magazine-clear slide caps (6 / 6 / 2.5 cm):
						// all 3 long guns must pass <= 4.0 cm lateral & <= 1.5 cm vertical upright (<= 4.0 cm prone).
						TestTrue(*FString::Printf(TEXT("%s: Long gun lateral eye-to-sight <= 4.0 cm at (12/6/162) (actual %.3f)"), *Tag, Pose.AimEyeLateralErrorCm),
							FMath::Abs(Pose.AimEyeLateralErrorCm) <= AimEyeSurfaceLateralToleranceCm);
					}
					if (bIsProne && FMath::IsNearlyZero(Pitch))
					{
						TestTrue(*FString::Printf(TEXT("%s: Prone armor-calibrated pelvis/chest/knees/feet/elbows (PelZ=%.1f s5Z=%.1f KnL=%.1f FtL=%.1f ElbL=%.1f ElbR=%.1f)"),
								*Tag, Pose.PelvisPos.Z, Pose.SpinePos[4].Z, Pose.KneePos[0].Z, Pose.FootPos[0].Z, Pose.ElbowPos[0].Z, Pose.ElbowPos[1].Z),
							Pose.PelvisPos.Z >= 16.5 && Pose.PelvisPos.Z <= 18.5
							&& Pose.SpinePos[4].Z <= 24.5
							&& Pose.KneePos[0].Z >= 13.0 && Pose.KneePos[0].Z <= 15.0
							&& Pose.FootPos[0].Z >= 10.0 && Pose.FootPos[0].Z <= 11.5
							&& Pose.ElbowPos[0].Z >= 8.0 && Pose.ElbowPos[0].Z <= 12.0
							&& Pose.ElbowPos[1].Z >= 8.0 && Pose.ElbowPos[1].Z <= 10.0
							&& Pose.bHasExplicitFootRotation);
					}
				}
			}
		}
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostCharacterAnimTransitionsFingerMetricsAndFarTest,
	"Outpost.CharacterAnim.AimingTransitionsTriggerFingerBodyMetricsAndFarTier",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostCharacterAnimTransitionsFingerMetricsAndFarTest::RunTest(const FString&)
{
	using namespace OutpostCharacterAnimRules;

	const FTransform WeaponRLocal = ComputeSocketLocalToBone(GetSpareWeaponRRefCS(), GetSpareRestHandRCS());
	const FTransform PalmLLocal = ComputeSocketLocalToBone(GetSparePalmLRefCS(), GetSpareRestHandLCS());

	// 1. Smooth Hip <-> Aim transition without jumps (20 steps of 5% blend) for Rifle and Pistol
	for (int32 Sidearm = 0; Sidearm < 2; ++Sidearm)
	{
		const bool bSidearm = (Sidearm == 1);
		FOutpostSolvedCharacterPose Prev;
		for (int32 Step = 0; Step <= 20; ++Step)
		{
			FOutpostCharacterAnimSnapshot Snap;
			Snap.WorldTime = 0.0;
			Snap.State = EOutpostCharacterLocomotionState::Idle;
			Snap.DetailTier = EOutpostCharacterAnimDetailTier::Full;
			Snap.bHasWeapon = true;
			Snap.bUsingSidearm = bSidearm;
			Snap.bAiming = (Step > 0);
			Snap.AimBlend01 = static_cast<float>(Step) / 20.f;
			Snap.BodyMetrics = GetDefaultAimBodyMetrics();

			const FOutpostSolvedCharacterPose Cur = SolveProceduralPose(Snap, WeaponRLocal, PalmLLocal);
			TestTrue(TEXT("Transition keeps right hand on Grip_R (< 0.5 cm)"), Cur.RightHandToGripErrorCm < 0.5f);
			TestTrue(TEXT("Transition keeps left palm on Foregrip_L (< 0.5 cm)"), Cur.LeftPalmToForegripErrorCm < 0.5f);
			TestTrue(TEXT("Transition preserves >= 4% left arm reserve"), Cur.LeftArmReachReservePct >= 4.0f);

			if (Step > 0)
			{
				const float WepStep = static_cast<float>(FVector::Dist(Cur.WeaponTransformCS.GetLocation(), Prev.WeaponTransformCS.GetLocation()));
				const float EyeStep = static_cast<float>(FVector::Dist(Cur.EyePosCS, Prev.EyePosCS));
				const float RollStep = FMath::Abs(Cur.HeadRollDeg - Prev.HeadRollDeg);
				TestTrue(*FString::Printf(TEXT("Smooth %s blend step %d: weapon delta < 4.5 cm (%.3f)"), bSidearm ? TEXT("Pistol") : TEXT("Rifle"), Step, WepStep),
					WepStep < 4.5f);
				TestTrue(*FString::Printf(TEXT("Smooth %s blend step %d: eye delta < 2.5 cm (%.3f)"), bSidearm ? TEXT("Pistol") : TEXT("Rifle"), Step, EyeStep),
					EyeStep < 2.5f);
				TestTrue(*FString::Printf(TEXT("Smooth %s blend step %d: head roll delta < 2.5 deg (%.3f)"), bSidearm ? TEXT("Pistol") : TEXT("Rifle"), Step, RollStep),
					RollStep < 2.5f);
			}
			Prev = Cur;
		}
	}

	// 2. Measured finger discipline (fingerwinkel-*.json @ 7a702c7) & data-driven weapons.json overrides
	{
		FOutpostCharacterAnimSnapshot BaseSnap;
		BaseSnap.WorldTime = 0.0;
		BaseSnap.State = EOutpostCharacterLocomotionState::Idle;
		BaseSnap.DetailTier = EOutpostCharacterAnimDetailTier::Full;
		BaseSnap.bHasWeapon = true;
		BaseSnap.bUsingSidearm = false;
		BaseSnap.bAiming = false;
		BaseSnap.AimBlend01 = 0.f;

		const FOutpostSolvedCharacterPose HipPose = SolveProceduralPose(BaseSnap, WeaponRLocal, PalmLLocal);
		TestTrue(TEXT("Hip idle keeps trigger finger off trigger (blend == 0)"), FMath::IsNearlyZero(HipPose.TriggerFingerBlend01));
		TestTrue(TEXT("Hip idle uses measured Rifle ready_finger_off rx (18, 12, 15) and ry -8.5"),
			HipPose.RightIndexFingerFlexionDeg.Equals(FVector(18.0, 12.0, 15.0), 0.01)
			&& FMath::IsNearlyEqual(HipPose.RightIndexFingerSpreadDeg, -8.5f, 0.01f));
		// Verify bit-exact delta_rest_hand_ue quaternion for index_01_r against fingerwinkel-sturmgewehr.json
		TestTrue(TEXT("Rifle ready index_01_r delta_rest_hand_ue quaternion matches fingerwinkel-sturmgewehr.json"),
			HipPose.RightHandFingerDeltaQuats[3].Equals(FQuat(0.15600425, -0.07319603, -0.01159311, 0.98497242), 1e-4));

		FOutpostCharacterAnimSnapshot AimSnap = BaseSnap;
		AimSnap.bAiming = true;
		AimSnap.AimBlend01 = 1.f;
		const FOutpostSolvedCharacterPose AimPose = SolveProceduralPose(AimSnap, WeaponRLocal, PalmLLocal);
		TestTrue(TEXT("Aiming places index finger on trigger (blend == 1)"), FMath::IsNearlyEqual(AimPose.TriggerFingerBlend01, 1.f, 0.01f));
		TestTrue(TEXT("Aiming uses measured Rifle fire_finger_on rx (12, -12, -8.5) and ry -12.5"),
			AimPose.RightIndexFingerFlexionDeg.Equals(FVector(12.0, -12.0, -8.5), 0.01)
			&& FMath::IsNearlyEqual(AimPose.RightIndexFingerSpreadDeg, -12.5f, 0.01f));
		TestTrue(TEXT("Rifle fire index_01_r delta_rest_hand_ue quaternion matches fingerwinkel-sturmgewehr.json"),
			AimPose.RightHandFingerDeltaQuats[3].Equals(FQuat(0.10390721, -0.10827050, -0.01137969, 0.98861086), 1e-4));

		FOutpostCharacterAnimSnapshot FireSnap = BaseSnap;
		FireSnap.FireElapsedSeconds = 0.06f; // mid trigger pull even from hip
		const FOutpostSolvedCharacterPose FirePose = SolveProceduralPose(FireSnap, WeaponRLocal, PalmLLocal);
		TestTrue(TEXT("Firing engages trigger finger and adds negative curl pull delta"),
			FirePose.TriggerFingerBlend01 > 0.99f && FirePose.RightIndexFingerFlexionDeg.Y < AimPose.RightIndexFingerFlexionDeg.Y - 1.0);

		FOutpostCharacterAnimSnapshot ReloadSnap = AimSnap;
		ReloadSnap.bReloading = true;
		ReloadSnap.ReloadProgress01 = 0.5f;
		const FOutpostSolvedCharacterPose ReloadPose = SolveProceduralPose(ReloadSnap, WeaponRLocal, PalmLLocal);
		TestTrue(TEXT("Reloading takes index finger off trigger"), FMath::IsNearlyZero(ReloadPose.TriggerFingerBlend01));

		// Verify measured weapon-specific finger differences (Schleuse, Patience, Pistol pinky clearance)
		const FOutpostTriggerFingerPoseConfig SchleuseF = GetMeasuredFingerConfigForWeapon(TEXT("schrotflinte"), false);
		const FOutpostTriggerFingerPoseConfig PatienceF = GetMeasuredFingerConfigForWeapon(TEXT("patience"), false);
		const FOutpostTriggerFingerPoseConfig PistolF = GetMeasuredFingerConfigForWeapon(TEXT("service_pistol"), true);
		TestTrue(TEXT("Schleuse measured fire angles match fingerwinkel-schrotflinte.json"),
			FMath::IsNearlyZero(SchleuseF.StraightSpreadDeg, 0.01f)
			&& SchleuseF.TriggerFlexionDeg.Equals(FVector(16.0, -14.0, -16.0), 0.01)
			&& FMath::IsNearlyEqual(SchleuseF.TriggerSpreadDeg, -12.5f, 0.01f));
		TestTrue(TEXT("Patience measured fire angles match fingerwinkel-patience.json"),
			FMath::IsNearlyZero(PatienceF.StraightSpreadDeg, 0.01f)
			&& PatienceF.TriggerFlexionDeg.Equals(FVector(16.0, -16.0, -8.5), 0.01)
			&& FMath::IsNearlyEqual(PatienceF.TriggerSpreadDeg, -10.0f, 0.01f));
		TestTrue(TEXT("Pistol opens pinky_02/03_r slightly for flared magazine base"),
			PistolF.PinkyGripFlexionDeg.Equals(FVector(-8.955, -35.414, -36.021), 0.01));

		// Verify BuildWeaponPoseParamsFromWeaponDef reads data-driven maxForegripSlideRearCm and finger angles from FOutpostWeaponDef
		FOutpostWeaponDef CustomDef;
		CustomDef.Id = TEXT("patience");
		CustomDef.Model.MaxForegripSlideRearCm = 8.5f; // future model with more forend room needs zero C++ change!
		CustomDef.Model.IndexReadyRxDeg = { 17.f, 11.f, 14.f };
		CustomDef.Model.IndexReadyRyDeg = -4.f;
		CustomDef.Model.IndexFireRxDeg = { 15.f, -15.f, -9.f };
		CustomDef.Model.IndexFireRyDeg = -11.f;
		CustomDef.Model.PinkyGripRxDeg = { -9.f, -36.f, -37.f };
		const FOutpostWeaponPoseParams CustomPose = BuildWeaponPoseParamsFromWeaponDef(CustomDef, false);
		TestTrue(TEXT("Data-driven MaxForegripSlideRearCm from weapons.json overrides default without code changes"),
			FMath::IsNearlyEqual(CustomPose.MaxForegripSlideRearCm, 8.5f, 0.01f));
		TestTrue(TEXT("Data-driven finger angles from weapons.json override defaults cleanly"),
			CustomPose.TriggerFinger.StraightFlexionDeg.Equals(FVector(17.0, 11.0, 14.0), 0.01)
			&& FMath::IsNearlyEqual(CustomPose.TriggerFinger.StraightSpreadDeg, -4.f, 0.01f)
			&& CustomPose.TriggerFinger.TriggerFlexionDeg.Equals(FVector(15.0, -15.0, -9.0), 0.01)
			&& CustomPose.TriggerFinger.PinkyGripFlexionDeg.Equals(FVector(-9.0, -36.0, -37.0), 0.01));

		// Verify ParseWeaponExportJson parses trigger_finger, Sight and max_foregrip_slide_rear_cm cleanly
		const FString TempPath = FPaths::ProjectIntermediateDir() / TEXT("WeaponExportTest/RifleTriggerFinger.json");
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(TempPath), true);
		const FString JsonText = TEXT(R"JSON({
			"item_id": "assault_rifle",
			"max_foregrip_slide_rear_cm": 6.0,
			"ue_reference_sockets": {
				"Foregrip_L": { "bone": "root", "position_cm": [29.54, 0.0, -1.37], "rotation_xyzw": [0, 0, 0, 1] },
				"Stock":      { "bone": "root", "position_cm": [-30.7814, -2.1, 2.775], "rotation_xyzw": [0, 0, 0, 1] },
				"Sight":      { "bone": "root", "position_cm": [7.61, 0.0, 12.43], "rotation_xyzw": [0, 0, 0, 1] }
			},
			"trigger_finger": {
				"straight_flexion_deg": [18.0, 12.0, 15.0],
				"straight_spread_deg": -8.5,
				"trigger_flexion_deg": [12.0, -12.0, -8.5],
				"trigger_spread_deg": -12.5,
				"fire_pull_delta_deg": [-1.5, -2.5, -1.5]
			}
		})JSON");
		TestTrue(TEXT("Write RifleTriggerFinger fixture"), FFileHelper::SaveStringToFile(JsonText, *TempPath));
		FOutpostWeaponPoseParams Parsed;
		const bool bOk = ParseWeaponExportJson(TempPath, Parsed);
		IFileManager::Get().Delete(*TempPath, false, true);
		TestTrue(TEXT("ParseWeaponExportJson parses trigger_finger, Sight and max_foregrip_slide_rear_cm"),
			bOk && Parsed.bHasStock && Parsed.bHasExplicitSight && Parsed.TriggerFinger.bFromWeaponExport
			&& FMath::IsNearlyEqual(Parsed.MaxForegripSlideRearCm, 6.0f, 0.01f));
		TestTrue(TEXT("Parsed custom Sight matches (7.61, 0, 12.43)"), Parsed.SightLocal.Equals(FVector(7.61, 0.0, 12.43), 0.01));
		TestTrue(TEXT("Parsed custom trigger_flexion_deg matches (12, -12, -8.5)"),
			Parsed.TriggerFinger.TriggerFlexionDeg.Equals(FVector(12.0, -12.0, -8.5), 0.01));
	}

	// 3. Per-character body metrics: approved M190 (12/6/162), F155 smaller body, and Round 5 clearance limits!
	{
		const FOutpostCharacterBodyMetrics DefaultM190 = GetDefaultAimBodyMetrics();
		TestTrue(TEXT("Default AimBodyMetrics uses approved A01 Mittel 190 cm Shoulder_R (12, 6, 162)"),
			FMath::IsNearlyEqual(DefaultM190.HeightCm, 190.f, 0.01f)
			&& DefaultM190.ShoulderRRefCS.Equals(FVector(12.0, 6.0, 162.0), 0.01)
			&& DefaultM190.EyeRefCS.Equals(FVector(8.239, 3.135, 176.89), 0.01));

		// Pectoral-pocket probe: raw mode hits <= 1.5 cm BOTH axes; natural soft-barrier mode trades up to ~2.1 cm lateral to relax HeadRoll (< 20 deg)
		FOutpostCharacterAnimSnapshot PocketSnap;
		PocketSnap.WorldTime = 0.0;
		PocketSnap.State = EOutpostCharacterLocomotionState::Idle;
		PocketSnap.DetailTier = EOutpostCharacterAnimDetailTier::Full;
		PocketSnap.bHasWeapon = true;
		PocketSnap.bUsingSidearm = false;
		PocketSnap.bAiming = true;
		PocketSnap.AimBlend01 = 1.f;
		PocketSnap.BodyMetrics.HeightCm = 190.f;
		PocketSnap.BodyMetrics.ShoulderRRefCS = FVector(6.0, 10.0, 164.0);
		PocketSnap.BodyMetrics.EyeRefCS = FVector(8.239, 3.135, 176.89);

		FOutpostCharacterAnimSnapshot RawPocketSnap = PocketSnap;
		RawPocketSnap.bUseSoftJointLimitPenalty = false;
		const FOutpostSolvedCharacterPose RawPocketPose = SolveProceduralPose(RawPocketSnap, WeaponRLocal, PalmLLocal);
		TestTrue(*FString::Printf(TEXT("Pectoral-pocket raw probe achieves <= 1.5 cm BOTH axes (lat=%.3f, vert=%.3f)"),
				RawPocketPose.AimEyeLateralErrorCm, RawPocketPose.AimEyeVerticalErrorCm),
			RawPocketPose.bAimEyeTargetReached
			&& FMath::Abs(RawPocketPose.AimEyeLateralErrorCm) <= AimEyeToleranceCm
			&& FMath::Abs(RawPocketPose.AimEyeVerticalErrorCm) <= AimEyeToleranceCm
			&& RawPocketPose.StockToShoulderErrorCm < 0.05f
			&& RawPocketPose.LeftArmReachReservePct >= 4.0f);

		const FOutpostSolvedCharacterPose NaturalPocketPose = SolveProceduralPose(PocketSnap, WeaponRLocal, PalmLLocal);
		TestTrue(*FString::Printf(TEXT("Pectoral-pocket natural mode relaxes HeadRoll (< 20 deg, actual %.2f) within <= 2.5 cm lat & <= 1.5 cm vert"),
				NaturalPocketPose.HeadRollDeg),
			NaturalPocketPose.HeadRollDeg < 20.0f
			&& FMath::Abs(NaturalPocketPose.AimEyeLateralErrorCm) <= 2.5f
			&& FMath::Abs(NaturalPocketPose.AimEyeVerticalErrorCm) <= AimEyeToleranceCm
			&& NaturalPocketPose.LeftArmReachReservePct >= 4.0f);

		// Round 5 fixed shoulder point (12 / 6 / 162) cm with real magazine-clear slide caps (Rifle 6.0, Schleuse 6.0, Patience 2.5 cm):
		// all 3 long guns must pass <= 4.0 cm lateral & <= 1.5 cm vertical, >= 4% reserve, and stay off the 25 deg HeadRoll stop while standing.
		struct FSurfaceWeapon
		{
			const TCHAR* Name;
			const TCHAR* Id;
			float MaxSlideCm;
			FTransform Foregrip;
			FTransform Stock;
		};
		const FSurfaceWeapon SurfaceWeapons[] = {
			{ TEXT("Rifle"), TEXT("assault_rifle"), RifleMaxAimForegripSlideRearCm, FTransform(FQuat::Identity, FVector(29.54, 0.0, -1.37)), FTransform(FQuat::Identity, FVector(-30.7814, -2.1, 2.775)) },
			{ TEXT("Schleuse"), TEXT("schrotflinte"), ShotgunMaxAimForegripSlideRearCm, FTransform(FQuat::Identity, FVector(26.25, 2.44, -2.02)), FTransform(FQuat(0.0, 0.0, 0.06104855, 0.99813479).GetNormalized(), FVector(-33.54, -2.38, -4.25)) },
			{ TEXT("Patience"), TEXT("patience"), PatienceMaxAimForegripSlideRearCm, FTransform(FQuat(-0.27563733, 0.0, 0.0, 0.96126175).GetNormalized(), FVector(39.47, -1.3, -2.276)), FTransform(FQuat(0.0, 0.0, 0.05233602, 0.99862957).GetNormalized(), FVector(-22.44, -3.38, 3.5)) },
		};
		for (const FSurfaceWeapon& SW : SurfaceWeapons)
		{
			FOutpostCharacterAnimSnapshot SurfSnap = PocketSnap;
			SurfSnap.WeaponPose.bHasExplicitData = true;
			SurfSnap.WeaponPose.ForegripLocal = SW.Foregrip;
			SurfSnap.WeaponPose.MaxForegripSlideRearCm = SW.MaxSlideCm;
			SurfSnap.WeaponPose.bHasStock = true;
			SurfSnap.WeaponPose.StockLocal = SW.Stock;
			SurfSnap.WeaponPose.SightLocal = GetWeaponSightLocal(FString(SW.Id), false);
			SurfSnap.WeaponPose.bHasExplicitSight = true;
			SurfSnap.WeaponPose.TriggerFinger = GetMeasuredFingerConfigForWeapon(FString(SW.Id), false);
			SurfSnap.BodyMetrics = GetDefaultAimBodyMetrics();

			const FOutpostSolvedCharacterPose SurfPose = SolveProceduralPose(SurfSnap, WeaponRLocal, PalmLLocal);
			TestTrue(*FString::Printf(TEXT("Round 5 (12/6/162) %s: <= 4 cm lat & <= 1.5 cm vert, slide >= -%.1f (lat=%.2f, vert=%.2f, hr=%.1f, slide=%.1f)"),
					SW.Name, SW.MaxSlideCm, SurfPose.AimEyeLateralErrorCm, SurfPose.AimEyeVerticalErrorCm, SurfPose.HeadRollDeg, SurfPose.ActiveForegripSlideXCm),
				FMath::Abs(SurfPose.AimEyeLateralErrorCm) <= AimEyeSurfaceLateralToleranceCm
				&& FMath::Abs(SurfPose.AimEyeVerticalErrorCm) <= AimEyeToleranceCm
				&& SurfPose.StockToShoulderErrorCm < 0.05f
				&& SurfPose.RightHandToGripErrorCm < 0.05f
				&& SurfPose.LeftPalmToForegripErrorCm < 0.05f
				&& SurfPose.LeftArmReachReservePct >= 4.0f
				&& FMath::Abs(SurfPose.HeadRollDeg) <= 24.0f
				&& SurfPose.NeckHeadYawVsTorsoDeg <= MaxAimNeckHeadYawDeg + 0.01f
				&& SurfPose.ActiveForegripSlideXCm >= -SW.MaxSlideCm - 0.001f
				&& SurfPose.ActiveForegripSlideXCm <= 0.001f);
		}

		// Smaller body F155 from schulterpunkte.md stays inside joint limits and >= 4% arm reserve
		FOutpostCharacterAnimSnapshot SmallSnap = PocketSnap;
		SmallSnap.BodyMetrics.HeightCm = 155.f;
		SmallSnap.BodyMetrics.ShoulderRRefCS = FVector(14.98589, 24.80831, 134.58434);
		SmallSnap.BodyMetrics.EyeRefCS = FVector(8.239, 3.135, 141.89);
		const FOutpostSolvedCharacterPose SmallPose = SolveProceduralPose(SmallSnap, WeaponRLocal, PalmLLocal);
		TestTrue(TEXT("F155 body keeps head roll <= 25 deg and neck+head yaw <= 50 deg"),
			FMath::Abs(SmallPose.HeadRollDeg) <= MaxAimHeadRollDeg + 0.01f
			&& SmallPose.NeckHeadYawVsTorsoDeg <= MaxAimNeckHeadYawDeg + 0.01f
			&& SmallPose.LeftArmReachReservePct >= 4.0f);
	}

	// 4. Distant DetailTier::Far keeps simplified cheap posture without iterative aim solve
	{
		FOutpostCharacterAnimSnapshot FarSnap;
		FarSnap.WorldTime = 0.0;
		FarSnap.State = EOutpostCharacterLocomotionState::Idle;
		FarSnap.DetailTier = EOutpostCharacterAnimDetailTier::Far;
		FarSnap.bHasWeapon = true;
		FarSnap.bAiming = true;
		const FOutpostSolvedCharacterPose FarPose = SolveProceduralPose(FarSnap, WeaponRLocal, PalmLLocal);
		TestTrue(TEXT("DetailTier::Far takes simplified cheap posture path"), FarPose.bUsedSimplifiedFarPose);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostCharacterAnimPythonParityTest,
	"Outpost.CharacterAnim.AimingPosturePythonReferenceParity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostCharacterAnimPythonParityTest::RunTest(const FString&)
{
	using namespace OutpostCharacterAnimRules;

	const FTransform WeaponRLocal = ComputeSocketLocalToBone(GetSpareWeaponRRefCS(), GetSpareRestHandRCS());
	const FTransform PalmLLocal = ComputeSocketLocalToBone(GetSparePalmLRefCS(), GetSpareRestHandLCS());

	// Golden reference values generated by game/tools/export_aim_pose.py -> _bmad-output/technik/zielhaltung-referenz.json
	// Ensures C++ SolveProceduralPose and Python Blender export never drift apart.
	struct FGoldenCase
	{
		const TCHAR* Name;
		const TCHAR* WeaponId;
		bool bSidearm;
		FTransform Foregrip;
		FTransform Stock;
		bool bHasStock;
		EOutpostCharacterLocomotionState State;
		float Pitch;
		float Yaw;
		float AimBlend;
		FVector ShoulderRRef;
		FVector ExpectedEyeCS;
		FVector ExpectedSightCS;
		FVector ExpectedShoulderRCS;
		float ExpectedLatCm;
		float ExpectedVertCm;
		float ExpectedLeftReservePct;
		float ExpectedHeadRollDeg;
		float ExpectedNeckYawDeg;
		float ExpectedSlideXCm;
	};

	const FVector ApprovedShR(12.0, 6.0, 162.0);
	const FGoldenCase Golden[] = {
		{
			TEXT("assault_rifle_idle_aim_p0_y0"), TEXT("assault_rifle"), false,
			FTransform(FQuat::Identity, FVector(29.54, 0.0, -1.37)),
			FTransform(FQuat::Identity, FVector(-30.7814, -2.1, 2.775)), true,
			EOutpostCharacterLocomotionState::Idle, 0.f, 0.f, 1.f, ApprovedShR,
			FVector(9.4315, 11.3080, 172.1786), FVector(44.0066, 12.2754, 170.9806), FVector(5.6152, 10.1754, 161.3256),
			-0.9674f, 1.1980f, 4.501f, 22.7345f, 41.4232f, -6.0f
		},
		{
			TEXT("assault_rifle_crouchidle_aim_p0_y0"), TEXT("assault_rifle"), false,
			FTransform(FQuat::Identity, FVector(29.54, 0.0, -1.37)),
			FTransform(FQuat::Identity, FVector(-30.7814, -2.1, 2.775)), true,
			EOutpostCharacterLocomotionState::CrouchIdle, 0.f, 0.f, 1.f, ApprovedShR,
			FVector(15.1214, 14.6519, 144.4000), FVector(49.3620, 15.4383, 143.2457), FVector(10.9706, 13.3383, 133.5907),
			-0.7864f, 1.1543f, 4.505f, 25.0f, 42.1745f, -6.0f
		},
		{
			TEXT("assault_rifle_prone_aim_p0_y0"), TEXT("assault_rifle"), false,
			FTransform(FQuat::Identity, FVector(29.54, 0.0, -1.37)),
			FTransform(FQuat::Identity, FVector(-30.7814, -2.1, 2.775)), true,
			EOutpostCharacterLocomotionState::Prone, 0.f, 0.f, 1.f, ApprovedShR,
			FVector(12.2197, 14.0459, 48.5771), FVector(37.2452, 15.7469, 45.7769), FVector(-1.1462, 16.1469, 39.1122),
			-1.7010f, 2.8002f, 27.681f, 25.0f, 47.8769f, -6.0f
		},
		{
			TEXT("assault_rifle_idle_aim_p60_y0"), TEXT("assault_rifle"), false,
			FTransform(FQuat::Identity, FVector(29.54, 0.0, -1.37)),
			FTransform(FQuat::Identity, FVector(-30.7814, -2.1, 2.775)), true,
			EOutpostCharacterLocomotionState::Idle, 60.f, 0.f, 1.f, ApprovedShR,
			FVector(-39.0993, 13.1419, 160.0936), FVector(-20.7743, 14.1093, 189.4376), FVector(-31.6085, 12.0093, 151.3621),
			-0.9674f, 1.1980f, 4.501f, 22.7345f, 41.4232f, -6.0f
		},
		{
			TEXT("schrotflinte_idle_aim_p0_y0"), TEXT("schrotflinte"), false,
			FTransform(FQuat::Identity, FVector(26.25, 2.44, -2.02)),
			FTransform(FQuat(0.0, 0.0, 0.06104855, 0.99813479).GetNormalized(), FVector(-33.54, -2.38, -4.25)), true,
			EOutpostCharacterLocomotionState::Idle, 0.f, 0.f, 1.f, ApprovedShR,
			FVector(5.3504, 13.3441, 172.8211), FVector(39.2564, 16.1109, 173.9729), FVector(3.0664, 13.7309, 159.8029),
			-2.7669f, -1.1517f, 4.497f, 15.7907f, 41.6706f, -6.0f
		},
		{
			TEXT("schrotflinte_crouchidle_aim_p0_y0"), TEXT("schrotflinte"), false,
			FTransform(FQuat::Identity, FVector(26.25, 2.44, -2.02)),
			FTransform(FQuat(0.0, 0.0, 0.06104855, 0.99813479).GetNormalized(), FVector(-33.54, -2.38, -4.25)), true,
			EOutpostCharacterLocomotionState::CrouchIdle, 0.f, 0.f, 1.f, ApprovedShR,
			FVector(10.7762, 15.9645, 145.5364), FVector(44.4175, 18.8515, 146.6947), FVector(8.2275, 16.4715, 132.5247),
			-2.8870f, -1.1583f, 4.497f, 15.5619f, 41.9862f, -6.0f
		},
		{
			TEXT("schrotflinte_prone_aim_p0_y0"), TEXT("schrotflinte"), false,
			FTransform(FQuat::Identity, FVector(26.25, 2.44, -2.02)),
			FTransform(FQuat(0.0, 0.0, 0.06104855, 0.99813479).GetNormalized(), FVector(-33.54, -2.38, -4.25)), true,
			EOutpostCharacterLocomotionState::Prone, 0.f, 0.f, 1.f, ApprovedShR,
			FVector(12.0338, 14.6218, 48.7384), FVector(32.0754, 18.4078, 48.4292), FVector(-4.1146, 18.5090, 37.2681),
			-3.7860f, 0.3092f, 30.615f, 25.0f, 48.4400f, -6.0f
		},
		{
			TEXT("patience_idle_aim_p0_y0"), TEXT("patience"), false,
			FTransform(FQuat(-0.27563733, 0.0, 0.0, 0.96126175).GetNormalized(), FVector(39.47, -1.3, -2.276)),
			FTransform(FQuat(0.0, 0.0, 0.05233602, 0.99862957).GetNormalized(), FVector(-22.44, -3.38, 3.5)), true,
			EOutpostCharacterLocomotionState::Idle, 0.f, 0.f, 1.f, ApprovedShR,
			FVector(6.0551, 14.6256, 172.0184), FVector(24.5953, 17.1947, 170.9067), FVector(1.6553, 13.8147, 160.5167),
			-2.5691f, 1.1116f, 4.483f, 20.5363f, 43.7155f, -2.5f
		},
		{
			TEXT("patience_crouchidle_aim_p0_y0"), TEXT("patience"), false,
			FTransform(FQuat(-0.27563733, 0.0, 0.0, 0.96126175).GetNormalized(), FVector(39.47, -1.3, -2.276)),
			FTransform(FQuat(0.0, 0.0, 0.05233602, 0.99862957).GetNormalized(), FVector(-22.44, -3.38, 3.5)), true,
			EOutpostCharacterLocomotionState::CrouchIdle, 0.f, 0.f, 1.f, ApprovedShR,
			FVector(11.7492, 17.6047, 144.4573), FVector(30.0596, 20.0569, 143.2905), FVector(7.1196, 16.6769, 132.9005),
			-2.4522f, 1.1668f, 4.482f, 22.0760f, 44.6644f, -2.5f
		},
		{
			TEXT("patience_prone_aim_p0_y0"), TEXT("patience"), false,
			FTransform(FQuat(-0.27563733, 0.0, 0.0, 0.96126175).GetNormalized(), FVector(39.47, -1.3, -2.276)),
			FTransform(FQuat(0.0, 0.0, 0.05233602, 0.99862957).GetNormalized(), FVector(-22.44, -3.38, 3.5)), true,
			EOutpostCharacterLocomotionState::Prone, 0.f, 0.f, 1.f, ApprovedShR,
			FVector(12.2702, 14.3128, 48.5858), FVector(18.4472, 18.0987, 46.0825), FVector(-4.4928, 18.0619, 37.7008),
			-3.7859f, 2.5032f, 25.969f, 25.0f, 48.1223f, -2.5f
		},
		{
			TEXT("service_pistol_idle_aim_p0_y0"), TEXT("service_pistol"), true,
			FTransform(FQuat::Identity, FVector(4.5, -1.8, -2.5)),
			FTransform::Identity, false,
			EOutpostCharacterLocomotionState::Idle, 0.f, 0.f, 1.f, ApprovedShR,
			FVector(9.7443, 3.3608, 174.7564), FVector(36.1996, 3.3608, 174.7564), FVector(11.9395, 6.9592, 159.4614),
			0.0f, 0.0f, 12.717f, 0.0f, 12.0071f, 0.0f
		},
		{
			TEXT("service_pistol_prone_aim_p0_y0"), TEXT("service_pistol"), true,
			FTransform(FQuat::Identity, FVector(4.5, -1.8, -2.5)),
			FTransform::Identity, false,
			EOutpostCharacterLocomotionState::Prone, 0.f, 0.f, 1.f, ApprovedShR,
			FVector(17.6670, 1.9702, 50.2320), FVector(30.6670, 1.9702, 46.4320), FVector(16.0892, 8.2413, 31.4326),
			0.0f, 3.8000f, 34.219f, 0.0f, 15.9350f, 0.0f
		},
	};

	for (const FGoldenCase& G : Golden)
	{
		FOutpostCharacterAnimSnapshot Snap;
		Snap.WorldTime = 0.0;
		Snap.State = G.State;
		Snap.DetailTier = EOutpostCharacterAnimDetailTier::Full;
		Snap.bHasWeapon = true;
		Snap.bUsingSidearm = G.bSidearm;
		Snap.bAiming = (G.AimBlend > 0.f);
		Snap.AimBlend01 = G.AimBlend;
		Snap.AimPitchDeg = G.Pitch;
		Snap.AimYawDeltaDeg = G.Yaw;
		Snap.WeaponPose.bHasExplicitData = true;
		Snap.WeaponPose.ForegripLocal = G.Foregrip;
		Snap.WeaponPose.MaxForegripSlideRearCm = G.bSidearm ? 0.f : GetDefaultMaxForegripSlideRearCm(FString(G.WeaponId), 0.f);
		Snap.WeaponPose.bHasStock = G.bHasStock;
		Snap.WeaponPose.StockLocal = G.Stock;
		Snap.WeaponPose.SightLocal = GetWeaponSightLocal(FString(G.WeaponId), G.bSidearm);
		Snap.WeaponPose.bHasExplicitSight = true;
		Snap.WeaponPose.TriggerFinger = GetMeasuredFingerConfigForWeapon(FString(G.WeaponId), G.bSidearm);
		Snap.BodyMetrics = GetDefaultAimBodyMetrics();
		Snap.BodyMetrics.ShoulderRRefCS = G.ShoulderRRef;

		const FOutpostSolvedCharacterPose Pose = SolveProceduralPose(Snap, WeaponRLocal, PalmLLocal);
		TestTrue(*FString::Printf(TEXT("%s: EyePosCS matches Python JSON (< 0.35 cm)"), G.Name),
			FVector::Dist(Pose.EyePosCS, G.ExpectedEyeCS) < 0.35);
		TestTrue(*FString::Printf(TEXT("%s: WeaponSightCS matches Python JSON (< 0.35 cm)"), G.Name),
			FVector::Dist(Pose.WeaponSightCS, G.ExpectedSightCS) < 0.35);
		TestTrue(*FString::Printf(TEXT("%s: ShoulderRContactCS matches Python JSON (< 0.35 cm)"), G.Name),
			FVector::Dist(Pose.ShoulderRContactCS, G.ExpectedShoulderRCS) < 0.35);
		TestTrue(*FString::Printf(TEXT("%s: AimEyeLateralErrorCm matches Python (%.3f vs %.3f)"), G.Name, Pose.AimEyeLateralErrorCm, G.ExpectedLatCm),
			FMath::IsNearlyEqual(Pose.AimEyeLateralErrorCm, G.ExpectedLatCm, 0.25f));
		TestTrue(*FString::Printf(TEXT("%s: AimEyeVerticalErrorCm matches Python (%.3f vs %.3f)"), G.Name, Pose.AimEyeVerticalErrorCm, G.ExpectedVertCm),
			FMath::IsNearlyEqual(Pose.AimEyeVerticalErrorCm, G.ExpectedVertCm, 0.15f));
		TestTrue(*FString::Printf(TEXT("%s: LeftArmReachReservePct matches Python (%.2f%% vs %.2f%%)"), G.Name, Pose.LeftArmReachReservePct, G.ExpectedLeftReservePct),
			FMath::IsNearlyEqual(Pose.LeftArmReachReservePct, G.ExpectedLeftReservePct, 0.30f));
		TestTrue(*FString::Printf(TEXT("%s: HeadRollDeg matches Python (%.2f vs %.2f)"), G.Name, Pose.HeadRollDeg, G.ExpectedHeadRollDeg),
			FMath::IsNearlyEqual(Pose.HeadRollDeg, G.ExpectedHeadRollDeg, 0.60f));
		TestTrue(*FString::Printf(TEXT("%s: NeckHeadYawVsTorsoDeg matches Python (%.2f vs %.2f)"), G.Name, Pose.NeckHeadYawVsTorsoDeg, G.ExpectedNeckYawDeg),
			FMath::IsNearlyEqual(Pose.NeckHeadYawVsTorsoDeg, G.ExpectedNeckYawDeg, 0.60f));
		TestTrue(*FString::Printf(TEXT("%s: ActiveForegripSlideXCm matches Python (%.2f vs %.2f)"), G.Name, Pose.ActiveForegripSlideXCm, G.ExpectedSlideXCm),
			FMath::IsNearlyEqual(Pose.ActiveForegripSlideXCm, G.ExpectedSlideXCm, 0.15f));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostCharacterAnimPitchLutAccuracyAndThreadSafetyTest,
	"Outpost.CharacterAnim.AimingPitchLutAccuracyAndThreadSafety",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostCharacterAnimPitchLutAccuracyAndThreadSafetyTest::RunTest(const FString&)
{
	using namespace OutpostCharacterAnimRules;

	const FTransform WeaponRLocal = ComputeSocketLocalToBone(GetSpareWeaponRRefCS(), GetSpareRestHandRCS());
	const FTransform PalmLLocal = ComputeSocketLocalToBone(GetSparePalmLRefCS(), GetSpareRestHandLCS());

	auto MakeLongGun = [](const TCHAR* Id, const FTransform& Foregrip, const FTransform& Stock, float PumpCm) -> FOutpostWeaponPoseParams
	{
		FOutpostWeaponPoseParams P;
		P.bHasExplicitData = true;
		P.ForegripLocal = Foregrip;
		P.bHasStock = true;
		P.StockLocal = Stock;
		P.SightLocal = GetWeaponSightLocal(FString(Id), false);
		P.bHasExplicitSight = true;
		P.PumpTravelCm = PumpCm;
		P.MaxForegripSlideRearCm = GetDefaultMaxForegripSlideRearCm(FString(Id), PumpCm);
		P.FireClipSeconds = (PumpCm > 0.f) ? 0.60f : 0.133f;
		P.FireEjectSeconds = (PumpCm > 0.f) ? 0.30f : 0.f;
		P.TriggerFinger = GetDefaultTriggerFingerConfig(false);
		P.MagTargetLocal = GetWeaponMagTargetLocal(false);
		P.MagazineLocal = P.MagTargetLocal;
		return P;
	};

	struct FLutWeaponCase
	{
		const TCHAR* Name;
		FOutpostWeaponPoseParams Pose;
	};
	const FLutWeaponCase LongGuns[] = {
		{
			TEXT("Rifle"),
			MakeLongGun(
				TEXT("assault_rifle"),
				FTransform(FQuat::Identity, FVector(29.54, 0.0, -1.37)),
				FTransform(FQuat::Identity, FVector(-30.7814, -2.1, 2.775)),
				0.f)
		},
		{
			TEXT("Schleuse"),
			MakeLongGun(
				TEXT("schrotflinte"),
				FTransform(FQuat::Identity, FVector(26.25, 2.44, -2.02)),
				FTransform(FQuat(0.0, 0.0, 0.06104855, 0.99813479).GetNormalized(), FVector(-33.54, -2.38, -4.25)),
				3.35f)
		},
		{
			TEXT("Patience"),
			MakeLongGun(
				TEXT("patience"),
				FTransform(FQuat(-0.27563733, 0.0, 0.0, 0.96126175).GetNormalized(), FVector(39.47, -1.3, -2.276)),
				FTransform(FQuat(0.0, 0.0, 0.05233602, 0.99862957).GetNormalized(), FVector(-22.44, -3.38, 3.5)),
				0.f)
		},
	};

	const EOutpostCharacterLocomotionState Stances[] = {
		EOutpostCharacterLocomotionState::Idle,
		EOutpostCharacterLocomotionState::CrouchIdle,
		EOutpostCharacterLocomotionState::Prone,
	};
	// Off-grid pitches between the 5-degree LUT samples (-60 .. +60)
	const float OffGridPitches[] = { -57.3f, -41.8f, -22.5f, -7.2f, 0.0f, 13.4f, 37.9f, 58.6f };

	ResetAimPoseLutCache();
	const FOutpostAimLutStats EmptyStats = GetAimPoseLutStats();
	TestEqual(TEXT("ResetAimPoseLutCache clears tables"), EmptyStats.CachedTableCount, 0);

	float MaxPosDiffCm = 0.f;
	for (const FLutWeaponCase& W : LongGuns)
	{
		for (EOutpostCharacterLocomotionState St : Stances)
		{
			for (int32 pIdx = 0; pIdx < UE_ARRAY_COUNT(OffGridPitches); ++pIdx)
			{
				FOutpostCharacterAnimSnapshot Snap;
				Snap.WorldTime = 0.0;
				Snap.State = St;
				Snap.DetailTier = EOutpostCharacterAnimDetailTier::Full;
				Snap.bHasWeapon = true;
				Snap.bUsingSidearm = false;
				Snap.bAiming = true;
				Snap.AimBlend01 = 1.f;
				Snap.AimPitchDeg = OffGridPitches[pIdx];
				Snap.AimYawDeltaDeg = (pIdx % 2 == 0) ? 18.5f : -27.2f;
				Snap.WeaponPose = W.Pose;
				Snap.BodyMetrics = GetDefaultAimBodyMetrics();

				const FOutpostSolvedCharacterPose Cached = SolveProceduralPose(Snap, WeaponRLocal, PalmLLocal);
				const FOutpostSolvedCharacterPose Full = SolveProceduralPoseUncached(Snap, WeaponRLocal, PalmLLocal);

				TestTrue(TEXT("Cached pose uses pitch LUT"), Cached.bUsedAimPoseLut);
				TestFalse(TEXT("Uncached pose bypasses pitch LUT"), Full.bUsedAimPoseLut);
				TestTrue(TEXT("Full uncached solve runs >= 400 objective evaluations"), Full.AimSolverEvalCount >= 400);
				if (pIdx > 0)
				{
					TestEqual(TEXT("LUT cache hit executes 0 iterative objective evaluations"), Cached.AimSolverEvalCount, 0);
				}

				const float CaseMaxDiff = FMath::Max3(
					static_cast<float>(FVector::Dist(Cached.EyePosCS, Full.EyePosCS)),
					static_cast<float>(FVector::Dist(Cached.WeaponSightCS, Full.WeaponSightCS)),
					static_cast<float>(FVector::Dist(Cached.WeaponStockCS, Full.WeaponStockCS)));
				const float HandDiff = FMath::Max(
					static_cast<float>(FVector::Dist(Cached.HandPos[0], Full.HandPos[0])),
					static_cast<float>(FVector::Dist(Cached.HandPos[1], Full.HandPos[1])));
				const float TotalDiff = FMath::Max(CaseMaxDiff, HandDiff);
				MaxPosDiffCm = FMath::Max(MaxPosDiffCm, TotalDiff);
				TestTrue(*FString::Printf(TEXT("%s st=%d p=%.1f: LUT vs full diff < 0.2 cm (actual %.4f cm)"),
						W.Name, static_cast<int32>(St), OffGridPitches[pIdx], TotalDiff),
					TotalDiff < 0.2f);
			}
		}
	}

	TestTrue(*FString::Printf(TEXT("Worst LUT vs full pose diff across all 72 off-grid cases < 0.2 cm (actual %.4f cm)"), MaxPosDiffCm),
		MaxPosDiffCm < 0.2f);

	const FOutpostAimLutStats AfterSweep = GetAimPoseLutStats();
	TestEqual(TEXT("3 weapons x 3 stances built exactly 9 cached pitch tables"), AfterSweep.CachedTableCount, 9);
	TestEqual(TEXT("Exactly 9 cache misses during sweep"), AfterSweep.CacheMisses, static_cast<int64>(9));
	TestEqual(TEXT("All remaining 63 off-grid lookups hit the LUT"), AfterSweep.CacheHits, static_cast<int64>(63));

	// Moving foregrip (Schleuse -3.35 cm pump) and recoil kick stay OUTSIDE the LUT (no cache miss, < 0.2 cm diff vs full)
	{
		FOutpostCharacterAnimSnapshot BaseSnap;
		BaseSnap.WorldTime = 0.0;
		BaseSnap.State = EOutpostCharacterLocomotionState::Idle;
		BaseSnap.DetailTier = EOutpostCharacterAnimDetailTier::Full;
		BaseSnap.bHasWeapon = true;
		BaseSnap.bAiming = true;
		BaseSnap.AimBlend01 = 1.f;
		BaseSnap.AimPitchDeg = 12.5f;
		BaseSnap.WeaponPose = LongGuns[1].Pose; // Schleuse
		BaseSnap.BodyMetrics = GetDefaultAimBodyMetrics();

		const FOutpostSolvedCharacterPose StillCached = SolveProceduralPose(BaseSnap, WeaponRLocal, PalmLLocal);

		FOutpostCharacterAnimSnapshot PumpRecoilSnap = BaseSnap;
		PumpRecoilSnap.FireElapsedSeconds = 0.30f; // -3.35 cm pump peak
		PumpRecoilSnap.RecoilKick = 0.75f;         // -2.10 cm recoil kickback
		const FOutpostSolvedCharacterPose PumpCached = SolveProceduralPose(PumpRecoilSnap, WeaponRLocal, PalmLLocal);
		const FOutpostSolvedCharacterPose PumpFull = SolveProceduralPoseUncached(PumpRecoilSnap, WeaponRLocal, PalmLLocal);

		const FOutpostAimLutStats AfterPump = GetAimPoseLutStats();
		TestEqual(TEXT("Moving foregrip and recoil cause 0 extra LUT cache misses"), AfterPump.CacheMisses, AfterSweep.CacheMisses);
		TestEqual(TEXT("Moving foregrip and recoil evaluate 0 solver iterations on cache hit"), PumpCached.AimSolverEvalCount, 0);
		TestTrue(TEXT("Pump + recoil LUT matches full solve within < 0.2 cm"),
			FVector::Dist(PumpCached.EyePosCS, PumpFull.EyePosCS) < 0.2
			&& FVector::Dist(PumpCached.WeaponSightCS, PumpFull.WeaponSightCS) < 0.2
			&& FVector::Dist(PumpCached.HandPos[0], PumpFull.HandPos[0]) < 0.2
			&& FVector::Dist(PumpCached.HandPos[1], PumpFull.HandPos[1]) < 0.2);
		TestTrue(TEXT("Moving foregrip still shifts left hand outside LUT (~3.35 cm + recoil)"),
			FVector::Dist(StillCached.WeaponForegripLCS.GetLocation(), PumpCached.WeaponForegripLCS.GetLocation()) > 4.5);
		TestTrue(TEXT("Recoil kick still shifts weapon rearward outside LUT (~2.1 cm)"),
			FVector::Dist(StillCached.WeaponTransformCS.GetLocation(), PumpCached.WeaponTransformCS.GetLocation()) > 1.8);
	}

	// Concurrent AnimWorker thread-safety check via UE ParallelFor
	{
		ResetAimPoseLutCache();
		std::atomic<int32> WorkerFailures(0);
		ParallelFor(64, [&](int32 WorkerIdx)
		{
			const FLutWeaponCase& W = LongGuns[WorkerIdx % 3];
			const EOutpostCharacterLocomotionState St = Stances[(WorkerIdx / 3) % 3];
			FOutpostCharacterAnimSnapshot Snap;
			Snap.WorldTime = 0.0;
			Snap.State = St;
			Snap.DetailTier = EOutpostCharacterAnimDetailTier::Full;
			Snap.bHasWeapon = true;
			Snap.bUsingSidearm = false;
			Snap.bAiming = true;
			Snap.AimBlend01 = 1.f;
			Snap.AimPitchDeg = -60.f + (120.f * static_cast<float>(WorkerIdx) / 63.f);
			Snap.AimYawDeltaDeg = -40.f + (80.f * static_cast<float>(WorkerIdx % 8) / 7.f);
			Snap.WeaponPose = W.Pose;
			Snap.BodyMetrics = GetDefaultAimBodyMetrics();

			const FOutpostSolvedCharacterPose Pose = SolveProceduralPose(Snap, WeaponRLocal, PalmLLocal);
			const bool bIsProneSt = (St == EOutpostCharacterLocomotionState::Prone);
			const float MaxStockErr = bIsProneSt ? ProneStockVerticalToleranceCm : 0.05f;
			const float MaxVertErr = bIsProneSt ? ProneAimVerticalToleranceCm : AimEyeToleranceCm;
			if (!Pose.bUsedAimPoseLut
				|| Pose.StockToShoulderErrorCm > MaxStockErr
				|| Pose.RightHandToGripErrorCm >= 0.05f
				|| Pose.LeftPalmToForegripErrorCm >= 0.05f
				|| Pose.LeftArmReachReservePct < 4.0f
				|| FMath::Abs(Pose.AimEyeVerticalErrorCm) > MaxVertErr)
			{
				WorkerFailures.fetch_add(1);
			}
		});
		TestEqual(TEXT("ParallelFor 64-worker concurrent LUT evaluation had 0 failures"), WorkerFailures.load(), 0);
		const FOutpostAimLutStats ConcurrentStats = GetAimPoseLutStats();
		TestTrue(TEXT("Concurrent workers shared cached tables cleanly (hits > 0, tables <= 9)"),
			ConcurrentStats.CacheHits > 0 && ConcurrentStats.CachedTableCount <= 9);
	}

	// Pitch continuity check across -60..+60 deg (step 5 deg): multi-start must NEVER jump between posture basins!
	{
		const FVector ContinuityPoints[] = {
			GetDefaultAimBodyMetrics().ShoulderRRefCS,
			FVector(12.0, 6.0, 161.0),
		};
		for (const FVector& ShPt : ContinuityPoints)
		{
			for (const FLutWeaponCase& W : LongGuns)
			{
				FOutpostSolvedCharacterPose PrevPose;
				for (int32 Step = 0; Step <= 24; ++Step)
				{
					FOutpostCharacterAnimSnapshot Snap;
					Snap.WorldTime = 0.0;
					Snap.State = EOutpostCharacterLocomotionState::Idle;
					Snap.DetailTier = EOutpostCharacterAnimDetailTier::Full;
					Snap.bHasWeapon = true;
					Snap.bUsingSidearm = false;
					Snap.bAiming = true;
					Snap.AimBlend01 = 1.f;
					Snap.AimPitchDeg = -60.f + static_cast<float>(Step) * 5.f;
					Snap.WeaponPose = W.Pose;
					Snap.BodyMetrics = GetDefaultAimBodyMetrics();
					Snap.BodyMetrics.ShoulderRRefCS = ShPt;

					const FOutpostSolvedCharacterPose CurPose = SolveProceduralPose(Snap, WeaponRLocal, PalmLLocal);
					if (Step > 0)
					{
						const float HeadRollJump = FMath::Abs(CurPose.HeadRollDeg - PrevPose.HeadRollDeg);
						const float NeckYawJump = FMath::Abs(CurPose.NeckHeadYawVsTorsoDeg - PrevPose.NeckHeadYawVsTorsoDeg);
						const float SlideJump = FMath::Abs(CurPose.ActiveForegripSlideXCm - PrevPose.ActiveForegripSlideXCm);
						const float LatJump = FMath::Abs(CurPose.AimEyeLateralErrorCm - PrevPose.AimEyeLateralErrorCm);
						TestTrue(*FString::Printf(TEXT("Pitch continuity %s step %d: no posture jump (hr=%.3f, ny=%.3f, slide=%.3f, lat=%.3f)"),
								W.Name, Step, HeadRollJump, NeckYawJump, SlideJump, LatJump),
							HeadRollJump < 0.5f && NeckYawJump < 0.5f && SlideJump < 0.2f && LatJump < 0.1f);
					}
					PrevPose = CurPose;
				}
			}
		}
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostCharacterAnimProneGroundContactAndElbowClearanceTest,
	"Outpost.CharacterAnim.ProneGroundContactElbowsFeetCrawlAndFar",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FOutpostCharacterAnimProneGroundContactAndElbowClearanceTest::RunTest(const FString&)
{
	using namespace OutpostCharacterAnimRules;

	const FTransform WeaponRLocal = ComputeSocketLocalToBone(GetSpareWeaponRRefCS(), GetSpareRestHandRCS());
	const FTransform PalmLLocal = ComputeSocketLocalToBone(GetSparePalmLRefCS(), GetSpareRestHandLCS());

	struct FProneWeaponCase
	{
		const TCHAR* Name;
		const TCHAR* Id;
		bool bSidearm;
		FTransform Foregrip;
		FTransform Stock;
		bool bHasStock;
	};
	const FProneWeaponCase Weapons[] = {
		{ TEXT("Rifle"),    TEXT("assault_rifle"),  false, FTransform(FQuat::Identity, FVector(29.54, 0.0, -1.37)), FTransform(FQuat::Identity, FVector(-30.7814, -2.1, 2.775)), true },
		{ TEXT("Schleuse"), TEXT("schrotflinte"),   false, FTransform(FQuat::Identity, FVector(26.25, 2.44, -2.02)), FTransform(FQuat(0.0, 0.0, 0.06104855, 0.99813479).GetNormalized(), FVector(-33.54, -2.38, -4.25)), true },
		{ TEXT("Patience"), TEXT("patience"),       false, FTransform(FQuat(-0.27563733, 0.0, 0.0, 0.96126175).GetNormalized(), FVector(39.47, -1.3, -2.276)), FTransform(FQuat(0.0, 0.0, 0.05233602, 0.99862957).GetNormalized(), FVector(-22.44, -3.38, 3.5)), true },
		{ TEXT("Pistol"),   TEXT("service_pistol"), true,  FTransform(FQuat::Identity, FVector(4.5, -1.8, -2.5)), FTransform::Identity, false },
	};

	struct FProneModeCase
	{
		const TCHAR* Label;
		float AimBlend;
		float FwdSpeed;
		float Gait01;
		EOutpostCharacterAnimDetailTier Tier;
	};
	const FProneModeCase Modes[] = {
		{ TEXT("Aim"),        1.f,   0.f, 0.00f, EOutpostCharacterAnimDetailTier::Full },
		{ TEXT("Hip"),        0.f,   0.f, 0.00f, EOutpostCharacterAnimDetailTier::Full },
		{ TEXT("Crawl00"),    0.f, 120.f, 0.00f, EOutpostCharacterAnimDetailTier::Full },
		{ TEXT("Crawl25"),    0.f, 120.f, 0.25f, EOutpostCharacterAnimDetailTier::Full },
		{ TEXT("Crawl50"),    0.f, 120.f, 0.50f, EOutpostCharacterAnimDetailTier::Full },
		{ TEXT("Crawl75"),    0.f, 120.f, 0.75f, EOutpostCharacterAnimDetailTier::Full },
		{ TEXT("FarTier"),    1.f,   0.f, 0.00f, EOutpostCharacterAnimDetailTier::Far  },
	};

	for (const FProneWeaponCase& W : Weapons)
	{
		for (const FProneModeCase& M : Modes)
		{
			FOutpostCharacterAnimSnapshot Snap;
			Snap.WorldTime = 0.0;
			Snap.State = EOutpostCharacterLocomotionState::Prone;
			Snap.DetailTier = M.Tier;
			Snap.bHasWeapon = true;
			Snap.bUsingSidearm = W.bSidearm;
			Snap.bAiming = (M.AimBlend > 0.f);
			Snap.AimBlend01 = M.AimBlend;
			Snap.ForwardSpeedCmS = M.FwdSpeed;
			Snap.GroundSpeedCmS = M.FwdSpeed;
			Snap.GaitCycle01 = M.Gait01;
			Snap.WeaponPose.bHasExplicitData = true;
			Snap.WeaponPose.ForegripLocal = W.Foregrip;
			Snap.WeaponPose.MaxForegripSlideRearCm = W.bSidearm ? 0.f : GetDefaultMaxForegripSlideRearCm(FString(W.Id), 0.f);
			Snap.WeaponPose.bHasStock = W.bHasStock;
			Snap.WeaponPose.StockLocal = W.Stock;
			Snap.WeaponPose.SightLocal = GetWeaponSightLocal(FString(W.Id), W.bSidearm);
			Snap.WeaponPose.bHasExplicitSight = true;
			Snap.WeaponPose.TriggerFinger = GetMeasuredFingerConfigForWeapon(FString(W.Id), W.bSidearm);
			Snap.BodyMetrics = GetDefaultAimBodyMetrics();

			const FOutpostSolvedCharacterPose Pose = SolveProceduralPose(Snap, WeaponRLocal, PalmLLocal);
			const FString Tag = FString::Printf(TEXT("Prone %s %s"), W.Name, M.Label);

			// 1. Pelvis, belly (spine_01..03) rest at A01 armor thickness on Z = 0; upper chest gently lifted (strictly no push-up!).
			TestTrue(*FString::Printf(TEXT("%s: Pelvis rests at A01 armor height [16.5..18.5] cm (%.2f)"), *Tag, Pose.PelvisPos.Z),
				Pose.PelvisPos.Z >= 16.5 && Pose.PelvisPos.Z <= 18.5);
			TestTrue(*FString::Printf(TEXT("%s: Lower chest (spine_02) clears A01 armor height [17.5..19.5] cm (%.2f)"), *Tag, Pose.SpinePos[1].Z),
				Pose.SpinePos[1].Z >= 17.5 && Pose.SpinePos[1].Z <= 19.5);
			TestTrue(*FString::Printf(TEXT("%s: Upper chest gently lifted (spine_05.Z in [20..24.5] cm, actual %.2f)"), *Tag, Pose.SpinePos[4].Z),
				Pose.SpinePos[4].Z >= 20.0 && Pose.SpinePos[4].Z <= 24.5);

			// 2. BOTH armored elbows target 8.5 cm above Z = 0 (strict <= 9.0 cm in Hip/Crawl, <= 12.0 L / <= 10.0 R in Aim/Far).
			const double MaxElbL = (M.Tier == EOutpostCharacterAnimDetailTier::Full && M.AimBlend <= 0.f) ? 9.0 : 12.0;
			const double MaxElbR = (M.Tier == EOutpostCharacterAnimDetailTier::Full && M.AimBlend <= 0.f) ? 9.0 : 10.0;
			TestTrue(*FString::Printf(TEXT("%s: Left elbow on floor [8.0..%.1f] cm (%.2f)"), *Tag, MaxElbL, Pose.ElbowPos[0].Z),
				Pose.ElbowPos[0].Z >= 8.0 && Pose.ElbowPos[0].Z <= MaxElbL);
			TestTrue(*FString::Printf(TEXT("%s: Right elbow on floor [8.0..%.1f] cm (%.2f)"), *Tag, MaxElbR, Pose.ElbowPos[1].Z),
				Pose.ElbowPos[1].Z >= 8.0 && Pose.ElbowPos[1].Z <= MaxElbR);

			// 3. Legs slightly spread at A01 knee/boot armor height (knees 14.0 cm, feet 10.7 cm), feet rotated flat pointing outward.
			TestTrue(*FString::Printf(TEXT("%s: Knees rest at A01 armor height [13.0..15.0] cm (L=%.2f, R=%.2f)"), *Tag, Pose.KneePos[0].Z, Pose.KneePos[1].Z),
				Pose.KneePos[0].Z >= 13.0 && Pose.KneePos[0].Z <= 15.0
				&& Pose.KneePos[1].Z >= 13.0 && Pose.KneePos[1].Z <= 15.0);
			TestTrue(*FString::Printf(TEXT("%s: Feet rest flat at A01 boot height [10.0..11.5] cm (L=%.2f, R=%.2f)"), *Tag, Pose.FootPos[0].Z, Pose.FootPos[1].Z),
				Pose.FootPos[0].Z >= 10.0 && Pose.FootPos[0].Z <= 11.5
				&& Pose.FootPos[1].Z >= 10.0 && Pose.FootPos[1].Z <= 11.5);
			TestTrue(*FString::Printf(TEXT("%s: Legs spread naturally (knee sep > 35 cm, foot sep > 45 cm)"), *Tag),
				FVector::Dist2D(Pose.KneePos[0], Pose.KneePos[1]) > 35.0
				&& FVector::Dist2D(Pose.FootPos[0], Pose.FootPos[1]) > 45.0);
			TestTrue(*FString::Printf(TEXT("%s: Feet carry explicit flat-outward rotation"), *Tag),
				Pose.bHasExplicitFootRotation
				&& FMath::Abs(Pose.FootDeltaQuat[0].RotateVector(FVector::ForwardVector).Z) < 0.05
				&& FMath::Abs(Pose.FootDeltaQuat[1].RotateVector(FVector::ForwardVector).Z) < 0.05
				&& Pose.FootDeltaQuat[0].RotateVector(FVector::ForwardVector).Y < -0.5
				&& Pose.FootDeltaQuat[1].RotateVector(FVector::ForwardVector).Y > 0.5);

			// 4. Both hands stay locked on weapon grips with >= 4% left arm reserve.
			TestTrue(*FString::Printf(TEXT("%s: Hands locked on weapon (< 0.05 cm, R=%.4f, L=%.4f)"), *Tag, Pose.RightHandToGripErrorCm, Pose.LeftPalmToForegripErrorCm),
				Pose.RightHandToGripErrorCm < 0.05f && Pose.LeftPalmToForegripErrorCm < 0.05f && Pose.LeftArmReachReservePct >= 4.0f);
		}
	}

	// 5. Smooth Prone Hip <-> Aim transition (20 steps, no jump) for Rifle and Pistol
	for (int32 Sidearm = 0; Sidearm < 2; ++Sidearm)
	{
		const bool bSidearm = (Sidearm == 1);
		FOutpostSolvedCharacterPose Prev;
		for (int32 Step = 0; Step <= 20; ++Step)
		{
			FOutpostCharacterAnimSnapshot Snap;
			Snap.WorldTime = 0.0;
			Snap.State = EOutpostCharacterLocomotionState::Prone;
			Snap.DetailTier = EOutpostCharacterAnimDetailTier::Full;
			Snap.bHasWeapon = true;
			Snap.bUsingSidearm = bSidearm;
			Snap.bAiming = (Step > 0);
			Snap.AimBlend01 = static_cast<float>(Step) / 20.f;
			Snap.BodyMetrics = GetDefaultAimBodyMetrics();

			const FOutpostSolvedCharacterPose Cur = SolveProceduralPose(Snap, WeaponRLocal, PalmLLocal);
			if (Step > 0)
			{
				const float WepStep = static_cast<float>(FVector::Dist(Cur.WeaponTransformCS.GetLocation(), Prev.WeaponTransformCS.GetLocation()));
				const float EyeStep = static_cast<float>(FVector::Dist(Cur.EyePosCS, Prev.EyePosCS));
				TestTrue(*FString::Printf(TEXT("Prone %s blend step %d smooth (wep=%.2f < 4.5, eye=%.2f < 2.5)"),
						bSidearm ? TEXT("Pistol") : TEXT("Rifle"), Step, WepStep, EyeStep),
					WepStep < 4.5f && EyeStep < 2.5f);
			}
			Prev = Cur;
		}
	}

	// 6. Standing & Crouching left-elbow outward cuff flare: elbow sits well outward of Hand_L while Hand_L stays exact on Foregrip_L
	for (EOutpostCharacterLocomotionState St : { EOutpostCharacterLocomotionState::Idle, EOutpostCharacterLocomotionState::CrouchIdle })
	{
		FOutpostCharacterAnimSnapshot Snap;
		Snap.WorldTime = 0.0;
		Snap.State = St;
		Snap.DetailTier = EOutpostCharacterAnimDetailTier::Full;
		Snap.bHasWeapon = true;
		Snap.bUsingSidearm = false;
		Snap.bAiming = true;
		Snap.AimBlend01 = 1.f;
		Snap.BodyMetrics = GetDefaultAimBodyMetrics();
		const FOutpostSolvedCharacterPose Pose = SolveProceduralPose(Snap, WeaponRLocal, PalmLLocal);
		TestTrue(TEXT("Outward left-elbow flare keeps lowerarm_l well left of Hand_L (> 12 cm outward in -Y) with 0 cm grip error"),
			(Pose.HandPos[0].Y - Pose.ElbowPos[0].Y) > 12.0 && Pose.LeftPalmToForegripErrorCm < 0.05f);
	}

	// 7. Data-driven per-body prone armor thicknesses: lighter/heavier armor sets adapt pelvis, chest, knee, foot, elbow heights & LUT keys without code edits
	{
		ResetAimPoseLutCache();
		FOutpostCharacterAnimSnapshot LightSnap;
		LightSnap.WorldTime = 0.0;
		LightSnap.State = EOutpostCharacterLocomotionState::Prone;
		LightSnap.DetailTier = EOutpostCharacterAnimDetailTier::Full;
		LightSnap.bHasWeapon = true;
		LightSnap.bAiming = true;
		LightSnap.AimBlend01 = 1.f;
		LightSnap.BodyMetrics = GetDefaultAimBodyMetrics();
		LightSnap.BodyMetrics.PronePelvisHeightCm = 14.5f;
		LightSnap.BodyMetrics.ProneChestHeightCm = 15.3f;
		LightSnap.BodyMetrics.ProneKneeHeightCm = 11.5f;
		LightSnap.BodyMetrics.ProneFootHeightCm = 9.0f;
		LightSnap.BodyMetrics.ProneElbowHeightCm = 7.0f;
		const FOutpostSolvedCharacterPose LightPose = SolveProceduralPose(LightSnap, WeaponRLocal, PalmLLocal);

		FOutpostCharacterAnimSnapshot HeavySnap = LightSnap;
		HeavySnap.BodyMetrics.PronePelvisHeightCm = 19.5f;
		HeavySnap.BodyMetrics.ProneChestHeightCm = 21.3f;
		HeavySnap.BodyMetrics.ProneKneeHeightCm = 16.0f;
		HeavySnap.BodyMetrics.ProneFootHeightCm = 12.0f;
		HeavySnap.BodyMetrics.ProneElbowHeightCm = 10.0f;
		const FOutpostSolvedCharacterPose HeavyPose = SolveProceduralPose(HeavySnap, WeaponRLocal, PalmLLocal);

		TestTrue(TEXT("Per-body prone armor thicknesses drive pelvis, chest, knee, foot and elbow heights directly"),
			FMath::IsNearlyEqual(static_cast<float>(LightPose.PelvisPos.Z), 14.5f, 0.05f)
			&& FMath::IsNearlyEqual(static_cast<float>(HeavyPose.PelvisPos.Z), 19.5f, 0.05f)
			&& HeavyPose.SpinePos[1].Z > LightPose.SpinePos[1].Z + 5.0
			&& FMath::IsNearlyEqual(static_cast<float>(LightPose.KneePos[0].Z), 11.5f, 0.1f)
			&& FMath::IsNearlyEqual(static_cast<float>(HeavyPose.KneePos[0].Z), 16.0f, 0.1f)
			&& FMath::IsNearlyEqual(static_cast<float>(LightPose.FootPos[0].Z), 9.0f, 0.05f)
			&& FMath::IsNearlyEqual(static_cast<float>(HeavyPose.FootPos[0].Z), 12.0f, 0.05f)
			&& FMath::IsNearlyEqual(static_cast<float>(LightPose.ElbowPos[1].Z), 7.0f, 0.25f)
			&& FMath::IsNearlyEqual(static_cast<float>(HeavyPose.ElbowPos[1].Z), 10.0f, 0.25f));
		const FOutpostAimLutStats ArmorLutStats = GetAimPoseLutStats();
		TestEqual(TEXT("Different prone armor thicknesses receive distinct LUT cache entries"), ArmorLutStats.CachedTableCount, 2);
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
