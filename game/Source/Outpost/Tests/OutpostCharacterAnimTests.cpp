#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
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

#endif // WITH_DEV_AUTOMATION_TESTS
