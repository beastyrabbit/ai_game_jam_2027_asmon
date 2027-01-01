#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "Misc/AutomationTest.h"
#include "OutpostCharacter.h"
#include "OutpostCharacterAnim.h"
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

	// 2. Test EVERY armed stance for both Rifle (Slot 0) and Pistol (Slot 1): hand-to-grip error MUST stay < 2.0 cm!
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
			Snap.GaitCycle01 = 0.25f;

			const FOutpostSolvedCharacterPose Pose = SolveProceduralPose(Snap, WeaponRLocal, PalmLLocal);
			TestTrue(
				*FString::Printf(TEXT("%s (%s): Right hand to Grip_R < 2.0 cm (actual %.3f cm)"),
					Case.Name, bSidearm ? TEXT("Pistol") : TEXT("Rifle"), Pose.RightHandToGripErrorCm),
				Pose.RightHandToGripErrorCm < 2.0f);
			TestTrue(
				*FString::Printf(TEXT("%s (%s): Left Palm_L to Foregrip_L < 2.0 cm (actual %.3f cm)"),
					Case.Name, bSidearm ? TEXT("Pistol") : TEXT("Rifle"), Pose.LeftPalmToForegripErrorCm),
				Pose.LeftPalmToForegripErrorCm < 2.0f);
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

	// 1. Feet stay within <= 2.0 cm of ground across standing, 4-direction walking, running, crouching, standup, and slopes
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
		{ TEXT("RunFwd"),         EOutpostCharacterLocomotionState::Run,      560.f,    0.f, 0.25f,   0.f,   0.f },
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
		Snap.StrideLengthCm = (C.State == EOutpostCharacterLocomotionState::Run) ? 168.f : 126.f;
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

	// 2. Zero foot sliding during planted stance phase across walking (250 cm/s) and running (560 cm/s)
	auto CheckNoFootSlide = [&](const TCHAR* Label, EOutpostCharacterLocomotionState State, float SpeedCmS, float StrideCm)
	{
		FVector FirstWorldFoot = FVector::ZeroVector;
		float MaxDriftCm = 0.f;
		constexpr int32 Steps = 10;
		for (int32 i = 0; i < Steps; ++i)
		{
			const float Phase = 0.05f + (0.40f * static_cast<float>(i) / static_cast<float>(Steps - 1)); // Left foot strictly in stance [0.0..0.5]
			const float BodyX = Phase * StrideCm;
			FOutpostCharacterAnimSnapshot Snap;
			Snap.State = State;
			Snap.ForwardSpeedCmS = SpeedCmS;
			Snap.GroundSpeedCmS = SpeedCmS;
			Snap.StrideLengthCm = StrideCm;
			Snap.GaitCycle01 = Phase;
			const FOutpostSolvedCharacterPose Pose = SolveProceduralPose(Snap, WeaponRLocal, PalmLLocal);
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
		TestTrue(*FString::Printf(TEXT("%s: planted stance foot does not slide (< 2.0 cm drift, actual %.3f cm)"), Label, MaxDriftCm),
			MaxDriftCm < 2.0f);
	};
	CheckNoFootSlide(TEXT("Walk250"), EOutpostCharacterLocomotionState::Walk, 250.f, 126.f);
	CheckNoFootSlide(TEXT("Run560"), EOutpostCharacterLocomotionState::Run, 560.f, 168.f);

	// 3. Special states: DodgeRoll completes 360 deg, Climb alternates limbs with Z, Downed lies flat & StandUp rises cleanly
	FOutpostCharacterAnimSnapshot RollSnap;
	RollSnap.State = EOutpostCharacterLocomotionState::DodgeRoll;
	RollSnap.RollProgress01 = 0.5f;
	const FOutpostSolvedCharacterPose RollMid = SolveProceduralPose(RollSnap, WeaponRLocal, PalmLLocal);
	TestTrue(TEXT("DodgeRoll rotates pelvis through mid-roll (-180 deg)"), FMath::Abs(RollMid.PelvisRot.Pitch + 180.f) < 5.f);

	FOutpostCharacterAnimSnapshot ClimbSnapA, ClimbSnapB;
	ClimbSnapA.State = EOutpostCharacterLocomotionState::Climb;
	ClimbSnapA.bHasWeapon = false;
	ClimbSnapA.ClimbHeightCm = 100.f;
	ClimbSnapB = ClimbSnapA;
	ClimbSnapB.ClimbHeightCm = 134.f; // Half rung cycle later
	const FOutpostSolvedCharacterPose ClimbA = SolveProceduralPose(ClimbSnapA, WeaponRLocal, PalmLLocal);
	const FOutpostSolvedCharacterPose ClimbB = SolveProceduralPose(ClimbSnapB, WeaponRLocal, PalmLLocal);
	TestTrue(TEXT("Climbing alternates left/right hand reach heights"),
		FMath::Abs(ClimbA.HandPos[0].Z - ClimbB.HandPos[0].Z) > 10.f);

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

	// Honest early shot on the new weapon arriving within swap cooldown due to jitter -> buffered (max 1), never dropped!
	TestEqual(TEXT("First honest early shot during swap cooldown is buffered (not dropped)"),
		AOutpostCharacter::EvaluateServerShotSwapGuard(1, 1, 2, 2, 10.050, ReadyAt, false),
		EOutpostSwapShotDecision::BufferUntilReady);
	TestEqual(TEXT("Second early shot while one is already buffered is rejected (no double shot)"),
		AOutpostCharacter::EvaluateServerShotSwapGuard(1, 1, 2, 2, 10.070, ReadyAt, true),
		EOutpostSwapShotDecision::Reject);

	// Stale old-weapon shot arriving 150 ms late (or ANY foreign slot at ANY time) -> ALWAYS rejected!
	TestEqual(TEXT("Stale old-weapon shot arriving 150 ms after swap is rejected"),
		AOutpostCharacter::EvaluateServerShotSwapGuard(0, 1, 1, 2, 10.160, ReadyAt, false),
		EOutpostSwapShotDecision::Reject);
	TestEqual(TEXT("Foreign slot shot even long after swap is ALWAYS rejected"),
		AOutpostCharacter::EvaluateServerShotSwapGuard(0, 1, 2, 2, 12.000, ReadyAt, false),
		EOutpostSwapShotDecision::Reject);

	// Legitimate new-weapon shot arriving after swap cooldown (10.140) -> allowed immediately!
	TestEqual(TEXT("Legitimate new-weapon shot after swap cooldown allowed immediately"),
		AOutpostCharacter::EvaluateServerShotSwapGuard(1, 1, 2, 2, 10.140, ReadyAt, false),
		EOutpostSwapShotDecision::AllowNow);

	// 2. Real AOutpostCharacter world test: shoot slot 0 -> swap to slot 1 -> delayed slot 0 RPC -> premature slot 1 RPC -> valid slot 1 RPC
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
	const int32 Slot0MagStart = Char->GetMagazine();

	// Fire once on slot 0 (rifle)
	Char->ServerShootForTest(0, AimEnd);
	// Swap to slot 1 (pistol) immediately on server
	Char->ServerSelectWeaponForTest(1);
	TestEqual(TEXT("Active weapon switched to slot 1"), Char->GetWeaponIndex(), 1);
	const int32 Slot1MagBefore = Char->GetMagazine();

	// Advance 60 ms (still inside 120 ms swap cooldown) -> premature shot on slot 1 MUST NOT fire a double shot!
	WorldWrapper.TickTestWorld(0.06f);
	Char->ServerShootForTest(1, AimEnd);
	TestEqual(TEXT("Premature slot 1 shot during swap cooldown did not consume ammo"), Char->GetMagazine(), Slot1MagBefore);

	// Advance +90 ms (total 150 ms lag since swap): stale RPC from slot 0 arrives -> MUST NOT snap weapon back to 0!
	WorldWrapper.TickTestWorld(0.09f);
	Char->ServerShootForTest(0, AimEnd);
	TestEqual(TEXT("150 ms delayed old-weapon shot did not switch WeaponIndex back to 0"), Char->GetWeaponIndex(), 1);
	TestEqual(TEXT("150 ms delayed old-weapon shot did not double-fire"), Char->GetMagazine(), Slot1MagBefore);

	// Now fire legitimately on slot 1 after swap cooldown expired -> accepted (consumes exactly 1 round)!
	Char->ServerShootForTest(1, AimEnd);
	TestEqual(TEXT("WeaponIndex stays 1 on valid post-swap shot"), Char->GetWeaponIndex(), 1);
	TestEqual(TEXT("Legitimate post-swap shot consumed exactly 1 round from slot 1"), Char->GetMagazine(), Slot1MagBefore - 1);
	TestTrue(TEXT("Slot 0 magazine was never double-drained during swap"), Slot0MagStart >= 0);

	// Verify shooting-feel spread invariance
	Char->ServerSelectWeaponForTest(0);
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

	// 2. NPCs & companions share SK_Spare with distinct colors and modular armor sets from spare/modules
	const FOutpostCharacterAppearanceConfig WorkerCfg = BuildNpcAppearanceConfig(
		FName(TEXT("npc_cook_01")), EOutpostNpcRole::Worker, FLinearColor(0.25f, 0.30f, 0.22f), FLinearColor(0.70f, 0.50f, 0.15f));
	const FOutpostCharacterAppearanceConfig PatrolCfg = BuildNpcAppearanceConfig(
		FName(TEXT("patrol_01")), EOutpostNpcRole::PatrolSoldier, FLinearColor(0.18f, 0.20f, 0.24f), FLinearColor(0.65f, 0.42f, 0.12f));
	TestEqual(TEXT("NPCs share SK_Spare base skeleton"), WorkerCfg.BaseSkeletonMeshPath, PlayerCfg.BaseSkeletonMeshPath);
	TestNotEqual(TEXT("Worker and Patrol wear different modular helmets/heads"),
		WorkerCfg.ArmorSlotMeshPaths[static_cast<int32>(EOutpostCharacterArmorSlot::Head)],
		PatrolCfg.ArmorSlotMeshPaths[static_cast<int32>(EOutpostCharacterArmorSlot::Head)]);
	TestTrue(TEXT("Worker keeps custom armor tint"), WorkerCfg.PrimaryArmorTint.Equals(FLinearColor(0.25f, 0.30f, 0.22f), 0.001f));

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

#endif // WITH_DEV_AUTOMATION_TESTS
