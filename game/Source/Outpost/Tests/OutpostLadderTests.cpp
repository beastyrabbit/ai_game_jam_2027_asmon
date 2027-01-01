#if WITH_DEV_AUTOMATION_TESTS

#include "Components/CapsuleComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "OutpostCharacter.h"
#include "OutpostGraybox.h"
#include "OutpostLadder.h"
#include "OutpostMovement.h"

namespace OutpostLadderTestHelpers
{
	struct FLadderTestRig
	{
		UGameInstance* GI = nullptr;
		UWorld* World = nullptr;
		UOutpostLadderSubsystem* LadderSub = nullptr;

		bool Setup(const TCHAR* WorldName)
		{
			GI = NewObject<UGameInstance>(GEngine);
			GI->AddToRoot();
			GI->Init();

			World = UWorld::CreateWorld(EWorldType::Game, false, WorldName);
			if (!World)
			{
				Teardown();
				return false;
			}
			World->SetGameInstance(GI);
			FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
			WorldContext.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());

			LadderSub = World->GetSubsystem<UOutpostLadderSubsystem>();
			if (LadderSub)
			{
				LadderSub->LoadFromGraybox();
			}
			return LadderSub != nullptr;
		}

		void Teardown()
		{
			if (World)
			{
				GEngine->DestroyWorldContext(World);
				World->DestroyWorld(false);
				World = nullptr;
			}
			if (GI)
			{
				GI->Shutdown();
				GI->RemoveFromRoot();
				GI = nullptr;
			}
		}
	};

	AOutpostCharacter* SpawnTestPlayer(UWorld* World, const FVector& Location)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World ? World->SpawnActor<AOutpostCharacter>(Location, FRotator::ZeroRotator, Params) : nullptr;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostLadderGrayboxAndCameraTest,
	"Outpost.Ladder.GrayboxAndCameraOutsideTower",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostLadderGrayboxAndCameraTest::RunTest(const FString&)
{
	OutpostLadderTestHelpers::FLadderTestRig Rig;
	if (!TestTrue(TEXT("Setup ladder test rig"), Rig.Setup(TEXT("OutpostLadderGrayboxWorld"))))
	{
		return false;
	}

	const TArray<FOutpostLadderDef>& Ladders = Rig.LadderSub->GetLadders();
	TestEqual(TEXT("graybox.json outside.ladder registers 1 clock-tower ladder"), Ladders.Num(), 1);
	if (Ladders.Num() == 1)
	{
		const FOutpostLadderDef& Def = Ladders[0];
		TestTrue(TEXT("Bottom matches [3160, -1200, 0]"), Def.BottomPoint.Equals(FVector(3160.f, -1200.f, 0.f), 1.f));
		TestTrue(TEXT("Top matches [3350, -1200, 5600]"), Def.TopPoint.Equals(FVector(3350.f, -1200.f, 5600.f), 1.f));
		TestEqual(TEXT("Clock-tower walkway height is 5600 cm (56 m)"), FMath::RoundToInt(Def.HeightCm()), 5600);
		TestTrue(TEXT("ClimbForward points east (+X) toward tower"), Def.ClimbForward.Equals(FVector(1.f, 0.f, 0.f), 0.01f));
		TestTrue(TEXT("ClimbOutNormal points west (-X) away from tower"), Def.ClimbOutNormal.Equals(FVector(-1.f, 0.f, 0.f), 0.01f));

		const float UpSec = OutpostLadderRules::ComputeClimbDurationSeconds(Def, true);
		const float DownSec = OutpostLadderRules::ComputeClimbDurationSeconds(Def, false);
		TestTrue(TEXT("Climb up duration is 16.0 s"), FMath::IsNearlyEqual(UpSec, 16.f, 0.05f));
		TestTrue(TEXT("Climb down duration is ~13.33 s"), FMath::IsNearlyEqual(DownSec, 5600.f / 420.f, 0.05f));

		// Climb line stays safely outside the ladder box (X = 3222.5..3247.5) with capsule radius 36 cm (3160 + 36 = 3196 < 3222.5).
		const FVector MidLoc = OutpostLadderRules::ComputeClimbLocationForFeetZ(Def, 2800.f, 92.f);
		TestTrue(TEXT("Climb line stays outside ladder mesh"), MidLoc.X + 36.f < 3222.5f);

		// Top exit lands cleanly on the west walkway (X in [3250..3700], railing gap Y in [-1320..-1080]).
		const FVector TopExit = OutpostLadderRules::ComputeTopExitLocation(Def, 92.f);
		TestTrue(TEXT("Top exit X on walkway"), TopExit.X > 3300.f && TopExit.X < 3650.f);
		TestTrue(TEXT("Top exit Y in railing gap"), TopExit.Y > -1300.f && TopExit.Y < -1100.f);
		TestTrue(TEXT("Top exit feet clear walkway at Z=5600"), TopExit.Z - 92.f >= 5600.f);

		// Camera clamp invariant across all 360 deg yaw and pitch angles: camera NEVER crosses the ladder plane toward the tower.
		const FVector Pivot(Def.BottomPoint.X, Def.BottomPoint.Y, 2800.f + 154.f);
		const float LadderPlaneX = Def.BottomPoint.X + OutpostLadderRules::LadderPlaneForwardOffsetCm;
		for (int32 YawDeg = 0; YawDeg < 360; YawDeg += 15)
		{
			for (int32 PitchDeg = -60; PitchDeg <= 60; PitchDeg += 30)
			{
				const FVector LookDir = FRotator(static_cast<float>(PitchDeg), static_cast<float>(YawDeg), 0.f).Vector();
				const FVector ArmDir = -LookDir;
				const float ClampedLen = OutpostLadderRules::ClampCameraArmOutsideTower(Def, Pivot, ArmDir, 310.f);
				const FVector CamWorld = Pivot + ArmDir * ClampedLen;
				TestTrue(
					FString::Printf(TEXT("Camera stays outside tower at yaw=%d pitch=%d (CamX=%.1f < PlaneX=%.1f)"), YawDeg, PitchDeg, CamWorld.X, LadderPlaneX),
					CamWorld.X <= LadderPlaneX - OutpostLadderRules::CameraOutsideClearanceCm + 0.5f);
			}
		}
	}

	Rig.Teardown();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostLadderClimbBothWaysAndLagTest,
	"Outpost.Ladder.ClimbUpDownTopEntryAndLagSteps",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostLadderClimbBothWaysAndLagTest::RunTest(const FString&)
{
	OutpostLadderTestHelpers::FLadderTestRig Rig;
	if (!TestTrue(TEXT("Setup climb test rig"), Rig.Setup(TEXT("OutpostLadderClimbWorld"))))
	{
		return false;
	}

	const FOutpostLadderDef* Def = Rig.LadderSub->FindLadderById(0);
	if (!TestNotNull(TEXT("Ladder 0 exists"), Def))
	{
		Rig.Teardown();
		return false;
	}

	AOutpostCharacter* Player = OutpostLadderTestHelpers::SpawnTestPlayer(Rig.World, Def->BottomPoint + FVector(0.f, 0.f, 94.f));
	if (!TestNotNull(TEXT("Player spawned"), Player))
	{
		Rig.Teardown();
		return false;
	}
	UOutpostMovement* Move = Cast<UOutpostMovement>(Player->GetCharacterMovement());
	if (!TestNotNull(TEXT("OutpostMovement exists"), Move))
	{
		Rig.Teardown();
		return false;
	}

	// 1. Mount from bottom via explicit Use input and verify MOVE_Custom / Ladder.
	Move->RequestLadderUse();
	Move->UpdateCharacterStateBeforeMovement(0.016f);
	TestTrue(TEXT("Player mounted ladder from bottom"), Player->IsClimbing());
	TestEqual(TEXT("MovementMode is MOVE_Custom"), static_cast<uint8>(Move->MovementMode), static_cast<uint8>(MOVE_Custom));
	TestEqual(TEXT("CustomMovementMode is Ladder"), Move->CustomMovementMode, static_cast<uint8>(EOutpostCustomMovement::Ladder));
	TestEqual(TEXT("Two-player overlap enabled on ladder (ECC_Pawn == ECR_Overlap)"),
		static_cast<uint8>(Player->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Pawn)),
		static_cast<uint8>(ECR_Overlap));

	// 2. Climb all 56 m up using large lag-spike steps (0.20 s per tick) -> must exit cleanly onto top walkway without sticking!
	Move->SetClimbInput(1.f);
	for (int32 Step = 0; Step < 120 && Player->IsClimbing(); ++Step)
	{
		Move->UpdateCharacterStateBeforeMovement(0.20f);
		if (Player->IsClimbing())
		{
			Move->PhysCustom(0.20f, 0);
		}
	}
	TestFalse(TEXT("Player exited cleanly at top of 56 m ladder"), Player->IsClimbing());
	TestEqual(TEXT("Mode switched back to MOVE_Walking on top walkway"), static_cast<uint8>(Move->MovementMode), static_cast<uint8>(MOVE_Walking));
	TestTrue(TEXT("Player stands on top walkway near TopPoint"), FVector::Dist2D(Player->GetActorLocation(), Def->TopPoint) < 120.f);
	TestTrue(TEXT("Player feet are at walkway height (~5600 cm)"), Player->GetActorLocation().Z - 92.f >= 5590.f);
	TestEqual(TEXT("Pawn collision restored to ECR_Block after exit"),
		static_cast<uint8>(Player->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Pawn)),
		static_cast<uint8>(ECR_Block));
	TestTrue(TEXT("Remount cooldown prevents instant re-grab"), Move->GetLadderRemountCooldown() > 0.1f);

	// 3. Let remount cooldown expire, then mount cleanly from the top walkway via Use and climb all the way down!
	Move->SetClimbInput(0.f);
	Move->UpdateCharacterStateBeforeMovement(1.0f);
	TestTrue(TEXT("Cooldown expired"), Move->GetLadderRemountCooldown() <= 0.f);

	Move->RequestLadderUse();
	Move->UpdateCharacterStateBeforeMovement(0.016f);
	TestTrue(TEXT("Player mounted ladder cleanly from top walkway"), Player->IsClimbing());
	TestTrue(TEXT("Top mount places player safely below top exit margin"), Player->GetActorLocation().Z - 92.f < Def->TopPoint.Z - 30.f);

	Move->SetClimbInput(-1.f);
	for (int32 Step = 0; Step < 120 && Player->IsClimbing(); ++Step)
	{
		Move->UpdateCharacterStateBeforeMovement(0.20f);
		if (Player->IsClimbing())
		{
			Move->PhysCustom(0.20f, 0);
		}
	}
	TestFalse(TEXT("Player exited cleanly at bottom of ladder"), Player->IsClimbing());
	TestEqual(TEXT("Mode switched back to MOVE_Walking at bottom"), static_cast<uint8>(Move->MovementMode), static_cast<uint8>(MOVE_Walking));
	TestTrue(TEXT("Player stands near BottomPoint"), FVector::Dist2D(Player->GetActorLocation(), Def->BottomPoint) < 120.f);

	Rig.Teardown();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostLadderJumpOffCombatAndKnockOffTest,
	"Outpost.Ladder.JumpOffCombatBlockAndEnemyKnockOff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOutpostLadderJumpOffCombatAndKnockOffTest::RunTest(const FString&)
{
	OutpostLadderTestHelpers::FLadderTestRig Rig;
	if (!TestTrue(TEXT("Setup combat/knockoff test rig"), Rig.Setup(TEXT("OutpostLadderCombatWorld"))))
	{
		return false;
	}

	const FOutpostLadderDef* Def = Rig.LadderSub->FindLadderById(0);
	if (!TestNotNull(TEXT("Ladder 0 exists"), Def))
	{
		Rig.Teardown();
		return false;
	}

	AOutpostCharacter* Player = OutpostLadderTestHelpers::SpawnTestPlayer(Rig.World, Def->BottomPoint + FVector(0.f, 0.f, 94.f));
	if (!TestNotNull(TEXT("Player spawned"), Player))
	{
		Rig.Teardown();
		return false;
	}
	UOutpostMovement* Move = Cast<UOutpostMovement>(Player->GetCharacterMovement());
	if (!TestNotNull(TEXT("OutpostMovement exists"), Move))
	{
		Rig.Teardown();
		return false;
	}

	// 1. Mount and climb to mid-ladder; verify weapons/reloading/dodging are strictly disabled while climbing.
	TestTrue(TEXT("Mount ladder"), Move->TryMountLadderImmediate(0, EOutpostLadderEntrySide::Bottom));
	Move->SetClimbInput(1.f);
	Move->PhysCustom(3.0f, 0);
	TestTrue(TEXT("Mid-ladder climbing"), Player->IsClimbing());
	TestFalse(TEXT("Cannot shoot while climbing"), Player->CanShoot());
	TestFalse(TEXT("Cannot dodge-roll while climbing"), Move->CanDodge());

	// 2. Jump dismounts immediately into MOVE_Falling with outward velocity away from the tower.
	Player->Jump();
	Move->UpdateCharacterStateBeforeMovement(0.016f);
	TestFalse(TEXT("Jump dismounted from ladder"), Player->IsClimbing());
	TestEqual(TEXT("Jump dismount enters MOVE_Falling"), static_cast<uint8>(Move->MovementMode), static_cast<uint8>(MOVE_Falling));
	TestTrue(TEXT("Jump-off pushes outward along ClimbOutNormal"),
		FVector::DotProduct(Move->Velocity, Def->ClimbOutNormal) > 150.f);

	// 3. Re-mount after cooldown and test Enemy Knock-Off via TakeDamage!
	Move->UpdateCharacterStateBeforeMovement(1.0f);
	TestTrue(TEXT("Re-mount ladder"), Move->TryMountLadderImmediate(0, EOutpostLadderEntrySide::Bottom));
	Move->SetClimbInput(1.f);
	Move->PhysCustom(2.0f, 0);
	TestTrue(TEXT("Climbing before hit"), Player->IsClimbing());

	FDamageEvent DamageEvent;
	const float Taken = Player->TakeDamage(15.f, DamageEvent, nullptr, nullptr);
	TestTrue(TEXT("TakeDamage applied damage"), Taken > 0.f);
	TestFalse(TEXT("Enemy hit knocks player off the ladder"), Player->IsClimbing());
	TestEqual(TEXT("Knocked-off player enters MOVE_Falling"), static_cast<uint8>(Move->MovementMode), static_cast<uint8>(MOVE_Falling));
	TestTrue(TEXT("Knock-off pushes player away from tower"),
		FVector::DotProduct(Move->Velocity, Def->ClimbOutNormal) > 200.f);
	TestTrue(TEXT("Knock-off applies extended remount cooldown"), Move->GetLadderRemountCooldown() >= 0.5f);

	Rig.Teardown();
	return true;
}

#endif
