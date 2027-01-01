#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/World.h"
#include "JsonObjectConverter.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OutpostAttack.h"
#include "OutpostCharacter.h"
#include "OutpostData.h"
#include "OutpostEnemy.h"
#include "OutpostEnemyRules.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Tests/AutomationCommon.h"

namespace
{
	bool StrictParseAttackFile(const FString& JsonText, FOutpostAttackFile& OutFile, FString& OutError)
	{
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
		if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
		{
			OutError = TEXT("invalid JSON syntax");
			return false;
		}
		FText FailReason;
		TArray<FJsonImportDiagnostic> Diagnostics;
		const bool bOk = FJsonObjectConverter::JsonObjectToUStruct(
			Root.ToSharedRef(),
			&OutFile,
			0,
			0,
			true,
			&FailReason,
			nullptr,
			&Diagnostics,
			EJsonObjectImportFlags::StrictForImmutableStructs | EJsonObjectImportFlags::EnforceDeclaredBounds);
		if (!bOk)
		{
			OutError = FailReason.ToString();
			return false;
		}
		if (!Diagnostics.IsEmpty())
		{
			OutError = FString::Printf(TEXT("diagnostic key='%s'"), *Diagnostics[0].JsonKey);
			return false;
		}
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostAttackDataAndShapesTest,
	"Outpost.Attack.DataAndShapes",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostAttackDataAndShapesTest::RunTest(const FString& Parameters)
{
	// 1. Strictly load attacks.json and validate all four shapes and warning-time floor.
	const FString AttacksPath = FPaths::ProjectContentDir() / TEXT("Data") / TEXT("attacks.json");
	FString AttacksText;
	if (!TestTrue(TEXT("attacks.json can be read"), FFileHelper::LoadFileToString(AttacksText, *AttacksPath)))
	{
		return false;
	}

	FOutpostAttackFile AttackFile;
	FString ParseError;
	if (!TestTrue(FString::Printf(TEXT("attacks.json parses strictly (%s)"), *ParseError),
		StrictParseAttackFile(AttacksText, AttackFile, ParseError)))
	{
		return false;
	}

	TSet<FString> AttackIds;
	bool bHasCircle = false, bHasCone = false, bHasLine = false, bHasRing = false;
	for (const FOutpostAttackDef& Def : AttackFile.Attacks)
	{
		TestFalse(FString::Printf(TEXT("Attack Id non-empty (%s)"), *Def.Name), Def.Id.IsEmpty());
		TestFalse(FString::Printf(TEXT("Attack Id unique (%s)"), *Def.Id), AttackIds.Contains(Def.Id));
		AttackIds.Add(Def.Id);

		EOutpostAttackShape Shape = EOutpostAttackShape::Circle;
		TestTrue(FString::Printf(TEXT("%s has valid shape '%s'"), *Def.Id, *Def.Shape), OutpostAttackRules::ParseShape(Def.Shape, Shape));
		bHasCircle |= (Shape == EOutpostAttackShape::Circle);
		bHasCone |= (Shape == EOutpostAttackShape::Cone);
		bHasLine |= (Shape == EOutpostAttackShape::Line);
		bHasRing |= (Shape == EOutpostAttackShape::Ring);

		TestTrue(FString::Printf(TEXT("%s has positive damage"), *Def.Id), Def.Damage > 0.f);
		TestTrue(FString::Printf(TEXT("%s has cooldown >= warning"), *Def.Id), Def.CooldownSeconds >= Def.WarningSeconds);
		if (Def.GroundTelegraph)
		{
			TestTrue(FString::Printf(TEXT("%s ground telegraph warns >= 1.0 s (%.2f s)"), *Def.Id, Def.WarningSeconds),
				Def.WarningSeconds >= OutpostAttackRules::MinGroundWarningSeconds);
		}
		if (Shape == EOutpostAttackShape::Ring)
		{
			TestTrue(FString::Printf(TEXT("%s ring inner < outer"), *Def.Id), Def.InnerRadius > 0.f && Def.InnerRadius < Def.Radius);
		}
		TestEqual(FString::Printf(TEXT("%s color has 3 channels"), *Def.Id), Def.Color.Num(), 3);
	}
	TestTrue(TEXT("attacks.json covers Circle"), bHasCircle);
	TestTrue(TEXT("attacks.json covers Cone"), bHasCone);
	TestTrue(TEXT("attacks.json covers Line"), bHasLine);
	TestTrue(TEXT("attacks.json covers Ring"), bHasRing);

	// 2. Ground warning floor enforcement even if a def requests < 1.0 s.
	FOutpostAttackDef ShortGround;
	ShortGround.GroundTelegraph = true;
	ShortGround.WarningSeconds = 0.25f;
	TestTrue(TEXT("Ground warning floor enforces >= 1.0 s"),
		OutpostAttackRules::ComputeEffectiveWarningSeconds(ShortGround) >= OutpostAttackRules::MinGroundWarningSeconds);

	// 3. Unified geometry fairness: player CENTER decides (Margin=0), and visual footprint is always >= hit footprint.
	FOutpostAttackAnnouncement Circle;
	Circle.Shape = EOutpostAttackShape::Circle;
	Circle.Origin = FVector(1000.f, 0.f, 0.f);
	Circle.Radius = 230.f;
	Circle.VerticalHalfHeight = 140.f;
	TestTrue(TEXT("Circle hits center"), OutpostAttackRules::IsPointInsideShape(Circle, FVector(1000.f, 0.f, 40.f), 0.f));
	TestFalse(TEXT("Circle misses 5 cm outside radius"), OutpostAttackRules::IsPointInsideShape(Circle, FVector(1235.f, 0.f, 40.f), 0.f));
	TestFalse(TEXT("Circle misses gallery +6 m above"), OutpostAttackRules::IsPointInsideShape(Circle, FVector(1000.f, 0.f, 600.f), 0.f));
	TestTrue(TEXT("Circle visual radius >= real hit radius"),
		OutpostAttackRules::ComputeVisualFootprint(Circle).OuterRadius >= Circle.Radius);

	FOutpostAttackAnnouncement Cone;
	Cone.Shape = EOutpostAttackShape::Cone;
	Cone.Origin = FVector::ZeroVector;
	Cone.Direction = FVector(1.f, 0.f, 0.f);
	Cone.Radius = 650.f;
	Cone.HalfAngleDegrees = 30.f;
	Cone.VerticalHalfHeight = 150.f;
	TestTrue(TEXT("Cone hits directly ahead"), OutpostAttackRules::IsPointInsideShape(Cone, FVector(400.f, 50.f, 20.f), 0.f));
	TestFalse(TEXT("Cone misses wide side"), OutpostAttackRules::IsPointInsideShape(Cone, FVector(200.f, 300.f, 20.f), 0.f));
	TestFalse(TEXT("Cone misses behind attacker"), OutpostAttackRules::IsPointInsideShape(Cone, FVector(-200.f, 0.f, 20.f), 0.f));
	TestTrue(TEXT("Cone visual angle >= real hit angle"),
		OutpostAttackRules::ComputeVisualFootprint(Cone).HalfAngleDegrees >= Cone.HalfAngleDegrees);

	FOutpostAttackAnnouncement Line;
	Line.Shape = EOutpostAttackShape::Line;
	Line.Origin = FVector::ZeroVector;
	Line.Direction = FVector(1.f, 0.f, 0.f);
	Line.Length = 2000.f;
	Line.HalfWidth = 65.f;
	Line.VerticalHalfHeight = 170.f;
	TestTrue(TEXT("Line hits along lane"), OutpostAttackRules::IsPointInsideShape(Line, FVector(1200.f, 60.f, 50.f), 0.f));
	TestFalse(TEXT("Line NEVER hits 5 cm outside HalfWidth (player center outside)"),
		OutpostAttackRules::IsPointInsideShape(Line, FVector(1200.f, 70.f, 50.f), 0.f));
	TestFalse(TEXT("Line misses past length"), OutpostAttackRules::IsPointInsideShape(Line, FVector(2010.f, 0.f, 50.f), 0.f));
	TestTrue(TEXT("Line visual half-width >= real hit half-width"),
		OutpostAttackRules::ComputeVisualFootprint(Line).HalfWidth >= Line.HalfWidth);

	FOutpostAttackAnnouncement Ring;
	Ring.Shape = EOutpostAttackShape::Ring;
	Ring.Origin = FVector::ZeroVector;
	Ring.InnerRadius = 310.f;
	Ring.Radius = 680.f;
	Ring.VerticalHalfHeight = 140.f;
	TestFalse(TEXT("Ring safe 5 cm inside inner core (305 < 310 cm)"),
		OutpostAttackRules::IsPointInsideShape(Ring, FVector(305.f, 0.f, 20.f), 0.f));
	TestTrue(TEXT("Ring hits in hazard band (315 in [310, 680])"),
		OutpostAttackRules::IsPointInsideShape(Ring, FVector(315.f, 0.f, 20.f), 0.f));
	TestFalse(TEXT("Ring safe 5 cm outside outer radius (685 > 680)"),
		OutpostAttackRules::IsPointInsideShape(Ring, FVector(685.f, 0.f, 20.f), 0.f));
	const OutpostAttackRules::FVisualFootprint RingVis = OutpostAttackRules::ComputeVisualFootprint(Ring);
	TestTrue(TEXT("Ring visual danger band is at least as wide as hit band"),
		RingVis.InnerSafeRadius <= Ring.InnerRadius && RingVis.OuterRadius >= Ring.Radius);

	// 4. Relevance filtering: nearby players receive attacks, distant players do not.
	TestTrue(TEXT("Nearby player (15 m) receives attack announcement"),
		OutpostAttackRules::IsAttackRelevantToViewer(Circle, FVector(2500.f, 0.f, 0.f)));
	TestFalse(TEXT("Distant player (80 m) does not receive attack announcement"),
		OutpostAttackRules::IsAttackRelevantToViewer(Circle, FVector(9000.f, 0.f, 0.f)));

	// 5. Cross-check that every enemy attack reference in enemies.json exists in attacks.json.
	const FString EnemiesPath = FPaths::ProjectContentDir() / TEXT("Data") / TEXT("enemies.json");
	FString EnemiesText;
	FOutpostEnemyFile EnemyFile;
	if (TestTrue(TEXT("enemies.json readable for attack cross-check"), FFileHelper::LoadFileToString(EnemiesText, *EnemiesPath))
		&& TestTrue(TEXT("enemies.json parses for attack cross-check"), FJsonObjectConverter::JsonObjectStringToUStruct(EnemiesText, &EnemyFile)))
	{
		for (const FOutpostEnemyDef& Enemy : EnemyFile.Enemies)
		{
			for (const FString& RefAttackId : Enemy.Attacks)
			{
				TestTrue(FString::Printf(TEXT("Enemy '%s' attack '%s' exists in attacks.json"), *Enemy.Id, *RefAttackId),
					AttackIds.Contains(RefAttackId));
			}
		}
	}

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostAttackLatencyFairnessAndFallbackTest,
	"Outpost.Attack.Simulated150msLatencyLateWarningAndFallback",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostAttackLatencyFairnessAndFallbackTest::RunTest(const FString& Parameters)
{
	// 1. Simulated 150 ms one-way latency (300 ms RTT) timeline on a Spitter acid circle.
	//    Server starts at T=10.00 s, announces ImpactServerTime=11.15 s.
	//    Client receives at T=10.15 s -> 1.00 s of visible warning (>= 0.60 s minimum).
	FOutpostAttackAnnouncement Acid;
	Acid.AttackId = 42;
	Acid.Shape = EOutpostAttackShape::Circle;
	Acid.Origin = FVector(1000.f, 0.f, 0.f);
	Acid.Radius = 230.f;
	Acid.VerticalHalfHeight = 140.f;
	Acid.Damage = 16.f;
	Acid.StartServerTime = 10.00;
	Acid.ImpactServerTime = 11.15;
	Acid.bGroundTelegraph = true;

	const double ClientReceiveAt150ms = Acid.StartServerTime + 0.15;
	TestTrue(TEXT("150 ms delivery still leaves >= 0.60 s visible warning"),
		OutpostAttackRules::HasSufficientVisibleWarning(ClientReceiveAt150ms, Acid.ImpactServerTime));

	// 1a. Player visibly steps 10 cm outside the circle (X=1240 > 1230) before T=11.15 s -> NOT hit!
	const FVector ClientDodgedOutPos(1240.f, 0.f, 40.f);
	TestFalse(TEXT("Visibly stepped out at 150 ms lag is NOT hit"),
		OutpostAttackRules::EvaluateClientHit(Acid, ClientDodgedOutPos, true, false, true, ClientReceiveAt150ms));

	// 1b. Player actively dodge-rolling inside the circle at T=11.15 s -> NOT hit!
	const FVector CenterPos(1010.f, 0.f, 40.f);
	TestFalse(TEXT("Dodge-rolling inside telegraph is NOT hit"),
		OutpostAttackRules::EvaluateClientHit(Acid, CenterPos, true, true, true, ClientReceiveAt150ms));

	// 1c. Late-arriving packet (< 0.60 s visible warning, e.g. arrived 0.35 s before impact) -> auto-dodged, NEVER unfair!
	const double LateReceiveTime = Acid.ImpactServerTime - 0.35;
	TestFalse(TEXT("Late announcement with < 0.60 s visible warning fails sufficiency check"),
		OutpostAttackRules::HasSufficientVisibleWarning(LateReceiveTime, Acid.ImpactServerTime));
	TestFalse(TEXT("Late announcement (< 0.60 s warning) NEVER counts as hit"),
		OutpostAttackRules::EvaluateClientHit(Acid, CenterPos, true, false, true, LateReceiveTime));

	// 1d. Stationary player inside at T=11.15 s -> client reports hit, arrives on server at T=11.30 s (+150 ms).
	TestTrue(TEXT("Stationary player inside circle is hit on client"),
		OutpostAttackRules::EvaluateClientHit(Acid, CenterPos, true, false, true, ClientReceiveAt150ms));
	const double ServerReceiveTimeAt150msLag = Acid.ImpactServerTime + 0.15;
	const FVector ServerObservedSlightlyMoved(1090.f, 0.f, 40.f);
	TestTrue(TEXT("Server coarse validation accepts legitimate 150 ms lag hit report"),
		OutpostAttackRules::ValidateServerHit(Acid, ServerReceiveTimeAt150msLag, CenterPos, ServerObservedSlightlyMoved, true, false, true));

	// 1e. Server rejects duplicates, out-of-window timestamps, spoofed outside positions, and teleport drift.
	TestFalse(TEXT("Server rejects duplicate hit for same player"),
		OutpostAttackRules::ValidateServerHit(Acid, ServerReceiveTimeAt150msLag, CenterPos, ServerObservedSlightlyMoved, true, true, true));
	TestFalse(TEXT("Server rejects too-early report before warning elapses"),
		OutpostAttackRules::ValidateServerHit(Acid, Acid.ImpactServerTime - 0.40, CenterPos, CenterPos, true, false, true));
	TestFalse(TEXT("Server rejects stale report long after impact"),
		OutpostAttackRules::ValidateServerHit(Acid, Acid.ImpactServerTime + 1.10, CenterPos, CenterPos, true, false, true));
	TestFalse(TEXT("Server rejects spoofed location outside shape"),
		OutpostAttackRules::ValidateServerHit(Acid, ServerReceiveTimeAt150msLag, FVector(1500.f, 0.f, 40.f), FVector(1500.f, 0.f, 40.f), true, false, true));
	TestFalse(TEXT("Server rejects impossible lag drift (> 550 cm)"),
		OutpostAttackRules::ValidateServerHit(Acid, ServerReceiveTimeAt150msLag, CenterPos, FVector(2200.f, 0.f, 40.f), true, false, true));

	// 2. Generous server fallback for silent/non-responding clients:
	//    Solidly inside -> HIT (prevents silent-client invulnerability); near outer edge within 30 cm -> SPARED.
	TestTrue(TEXT("Silent client solidly in center IS hit by server fallback"),
		OutpostAttackRules::EvaluateServerFallbackHit(Acid, CenterPos, true, false, true));
	TestFalse(TEXT("Silent client within generous 30 cm outer margin (R=215 vs 230-30=200) is SPARED by fallback"),
		OutpostAttackRules::EvaluateServerFallbackHit(Acid, FVector(1215.f, 0.f, 40.f), true, false, true));
	TestFalse(TEXT("Silent client dodge-rolling is SPARED by fallback"),
		OutpostAttackRules::EvaluateServerFallbackHit(Acid, CenterPos, true, true, true));

	// 3. Live world test: ground projection ignores player capsule, dodge ack prevents fallback, silent client takes fallback hit.
	FTestConsoleVariable RoomCVar(TEXT("outpost.Room"));
	RoomCVar.Set(TEXT("range"));
	FTestConsoleVariable EnemiesCVar(TEXT("outpost.Enemies"));
	EnemiesCVar.Set(TEXT("-1"));

	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test Game world"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		WorldWrapper.ForwardErrorMessages(this);
		return false;
	}
	if (!TestTrue(TEXT("BeginPlay in test Game world"), WorldWrapper.BeginPlayInTestWorld()))
	{
		WorldWrapper.ForwardErrorMessages(this);
		return false;
	}

	UWorld* World = WorldWrapper.GetTestWorld();
	UOutpostAttackSubsystem* AttackSys = UOutpostAttackSubsystem::Find(World);
	if (TestNotNull(TEXT("AttackSubsystem active"), AttackSys))
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		AOutpostCharacter* Player = World->SpawnActor<AOutpostCharacter>(FVector(0.f, 0.f, 95.f), FRotator::ZeroRotator, Params);
		if (Player)
		{
			// Finding 3: ProjectToGround at player's exact XY must hit static floor (~Z=0), NEVER the player's head (~Z=187)!
			FVector Normal = FVector::ZeroVector;
			const FVector GroundPt = AttackSys->ProjectToGround(Player->GetActorLocation(), Normal);
			TestTrue(FString::Printf(TEXT("ProjectToGround hits static floor (Z=%.1f), not player capsule"), GroundPt.Z),
				GroundPt.Z < 25.f && Normal.Z > 0.9f);

			// Finding 6a: Client explicitly acknowledges dodge (e.g. after 150 ms lag) -> server fallback does NOT hit!
			const uint32 DodgedId = AttackSys->StartAttack(nullptr, TEXT("spitter_acid_pool"), Player->GetActorLocation(), FVector::ForwardVector);
			const float HealthBeforeDodge = Player->GetHealth();
			const double DodgeImpact = AttackSys->GetActiveAttacks().Last().Data.ImpactServerTime;
			while (AttackSys->GetSyncedServerTime() < DodgeImpact + 0.15)
			{
				WorldWrapper.TickTestWorld(0.05f);
			}
			AttackSys->ReceiveClientAttackOutcome(Player, DodgedId, false, Player->GetActorLocation() + FVector(300.f, 0.f, 0.f));
			while (AttackSys->GetSyncedServerTime() < DodgeImpact + OutpostAttackRules::ServerAckTimeoutSeconds + 0.2)
			{
				WorldWrapper.TickTestWorld(0.05f);
			}
			TestEqual(TEXT("Acknowledged dodge incurs zero damage even past fallback timeout"),
				Player->GetHealth(), HealthBeforeDodge, 0.01f);

			// Finding 6b: Silent client never acknowledges while standing solidly in center -> server fallback applies exact damage once!
			const uint32 SilentId = AttackSys->StartAttack(nullptr, TEXT("spitter_acid_pool"), Player->GetActorLocation(), FVector::ForwardVector);
			const float ExpectedDamage = AttackSys->GetActiveAttacks().Last().Data.Damage;
			const double SilentImpact = AttackSys->GetActiveAttacks().Last().Data.ImpactServerTime;
			const float HealthBeforeSilent = Player->GetHealth();
			const int32 FallbackBefore = AttackSys->GetTotalFallbackHitCount();
			while (AttackSys->GetSyncedServerTime() < SilentImpact + OutpostAttackRules::ServerAckTimeoutSeconds + 0.15)
			{
				WorldWrapper.TickTestWorld(0.05f);
			}
			TestTrue(TEXT("Silent client inside attack triggers server fallback"),
				AttackSys->GetTotalFallbackHitCount() > FallbackBefore);
			TestEqual(TEXT("Server fallback deducts exact Attack.Damage once"),
				HealthBeforeSilent - Player->GetHealth(), ExpectedDamage, 0.01f);
			TestFalse(TEXT("Late hit report after fallback is rejected (no double damage)"),
				AttackSys->ValidateAndApplyClientHit(Player, SilentId, Player->GetActorLocation()));

			Player->Destroy();
		}
	}

	WorldWrapper.DestroyTestWorld(false);
	WorldWrapper.ForwardErrorMessages(this);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostSpitterAndFifthFormTest,
	"Outpost.Attack.SpitterAndDataOnlyFifthForm",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostSpitterAndFifthFormTest::RunTest(const FString& Parameters)
{
	FTestConsoleVariable RoomCVar(TEXT("outpost.Room"));
	RoomCVar.Set(TEXT("range"));
	FTestConsoleVariable EnemiesCVar(TEXT("outpost.Enemies"));
	EnemiesCVar.Set(TEXT("-1"));

	FTestWorldWrapper WorldWrapper;
	if (!TestTrue(TEXT("Create test Game world"), WorldWrapper.CreateTestWorld(EWorldType::Game)))
	{
		WorldWrapper.ForwardErrorMessages(this);
		return false;
	}
	if (!TestTrue(TEXT("BeginPlay in test Game world"), WorldWrapper.BeginPlayInTestWorld()))
	{
		WorldWrapper.ForwardErrorMessages(this);
		return false;
	}

	UWorld* World = WorldWrapper.GetTestWorld();
	UOutpostAttackSubsystem* AttackSys = UOutpostAttackSubsystem::Find(World);
	const UOutpostData* Data = UOutpostData::Find(World);
	if (!TestNotNull(TEXT("OutpostAttackSubsystem active"), AttackSys) || !TestNotNull(TEXT("OutpostData active"), Data))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}

	// 1. Verify Spitter standoff rule: retreats when close, holds at mid-range, advances when far.
	TestEqual(TEXT("Spitter retreats inside PreferredMinRange"),
		OutpostEnemyRules::EvaluateStandoffMove(400.f, 750.f, 1650.f, true),
		OutpostEnemyRules::EStandoffMove::Retreat);
	TestEqual(TEXT("Spitter holds in PreferredMin..Max band"),
		OutpostEnemyRules::EvaluateStandoffMove(1150.f, 750.f, 1650.f, true),
		OutpostEnemyRules::EStandoffMove::HoldAndStrafe);
	TestEqual(TEXT("Spitter advances beyond PreferredMaxRange"),
		OutpostEnemyRules::EvaluateStandoffMove(2100.f, 750.f, 1650.f, true),
		OutpostEnemyRules::EStandoffMove::Advance);

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	AOutpostCharacter* Player = World->SpawnActor<AOutpostCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator, Params);
	AOutpostEnemy* Spitter = World->SpawnActor<AOutpostEnemy>(FVector(1200.f, 0.f, 100.f), FRotator::ZeroRotator, Params);
	const int32 SpitterIdx = Data->FindEnemyIndex(TEXT("spitter"));
	if (TestTrue(TEXT("spitter exists in UOutpostData"), SpitterIdx != INDEX_NONE) && Player && Spitter)
	{
		Spitter->Activate(SpitterIdx, FVector(1200.f, 0.f, 0.f));
		TestTrue(TEXT("Spitter has data-driven attacks"), Spitter->HasDataAttacks());
		TestTrue(TEXT("Spitter acid sac accessory is a weakspot"), Spitter->IsWeakspot(AOutpostEnemy::GetAccessoryPartIndex()));

		const int32 BeforeCount = AttackSys->GetTotalAnnouncedCount();
		for (int32 Step = 0; Step < 20; ++Step)
		{
			WorldWrapper.TickTestWorld(0.05f);
			if (AttackSys->GetTotalAnnouncedCount() > BeforeCount)
			{
				break;
			}
		}
		TestTrue(TEXT("Spitter announced its data-driven acid circle attack"), AttackSys->GetTotalAnnouncedCount() > BeforeCount);
		if (!AttackSys->GetActiveAttacks().IsEmpty())
		{
			const FOutpostAttackAnnouncement Announced = AttackSys->GetActiveAttacks().Last().Data;
			TestEqual(TEXT("Spitter attack shape is Circle"), Announced.Shape, EOutpostAttackShape::Circle);
			TestTrue(TEXT("Spitter ground warning >= 1.0 s"),
				(Announced.ImpactServerTime - Announced.StartServerTime) >= static_cast<double>(OutpostAttackRules::MinGroundWarningSeconds) - 0.001);

			// Verify one confirmed hit deducts exact Attack.Damage ONCE (no double damage) and rejects duplicates.
			const double ImpactNow = Announced.ImpactServerTime;
			while (AttackSys->GetSyncedServerTime() < ImpactNow)
			{
				WorldWrapper.TickTestWorld(0.05f);
			}
			const float HealthBefore = Player->GetHealth();
			const bool bAccepted = AttackSys->ValidateAndApplyClientHit(Player, Announced.AttackId, Player->GetActorLocation());
			TestTrue(TEXT("Server validates stationary player hit inside Spitter acid circle"), bAccepted);
			TestEqual(TEXT("Single confirmed hit deducts exact Attack.Damage exactly once (no double damage)"),
				HealthBefore - Player->GetHealth(), Announced.Damage, 0.01f);
			TestFalse(TEXT("Duplicate hit report for same AttackId is rejected"),
				AttackSys->ValidateAndApplyClientHit(Player, Announced.AttackId, Player->GetActorLocation()));
			TestEqual(TEXT("Duplicate hit report does not deduct health a second time"),
				HealthBefore - Player->GetHealth(), Announced.Damage, 0.01f);

			// Verify an attack still deals exact damage once even after SourceEnemy has already died.
			const uint32 PostMortemId = AttackSys->StartAttack(Spitter, TEXT("spitter_acid_pool"), Player->GetActorLocation(), FVector::ForwardVector);
			TestTrue(TEXT("Post-mortem Spitter attack announced"), PostMortemId != 0);
			Spitter->ApplyHit(0, 500.f, FVector::ForwardVector, 50.f);
			TestFalse(TEXT("Spitter killed before its acid pool lands"), Spitter->IsAlive());
			const double PostMortemImpact = AttackSys->GetActiveAttacks().Last().Data.ImpactServerTime;
			const float PostMortemDamage = AttackSys->GetActiveAttacks().Last().Data.Damage;
			while (AttackSys->GetSyncedServerTime() < PostMortemImpact)
			{
				WorldWrapper.TickTestWorld(0.05f);
			}
			const float HealthBeforePostMortem = Player->GetHealth();
			TestTrue(TEXT("Dead-caster acid pool hit is still validated"),
				AttackSys->ValidateAndApplyClientHit(Player, PostMortemId, Player->GetActorLocation()));
			TestEqual(TEXT("Dead-caster hit deducts exact Attack.Damage once via TakeDamage"),
				HealthBeforePostMortem - Player->GetHealth(), PostMortemDamage, 0.01f);
		}
		Spitter->Destroy();
	}

	// 2. Data-only 5th form proof: spitter_caustic uses generic visualStyle "beetle" + JSON PartOverrides + JSON Ring/Cone attacks (ZERO C++ branch).
	const int32 FifthIdx = Data->FindEnemyIndex(TEXT("spitter_caustic"));
	AOutpostEnemy* FifthForm = World->SpawnActor<AOutpostEnemy>(FVector(950.f, 400.f, 100.f), FRotator::ZeroRotator, Params);
	if (TestTrue(TEXT("5th data-only form 'spitter_caustic' loaded from enemies.json"), FifthIdx != INDEX_NONE) && FifthForm)
	{
		FifthForm->Activate(FifthIdx, FVector(950.f, 400.f, 0.f));
		TestTrue(TEXT("5th form uses generic base visualStyle 'beetle' (no C++ silhouette branch)"),
			FifthForm->Def().VisualStyle.Equals(TEXT("beetle"), ESearchCase::IgnoreCase));
		TestTrue(TEXT("5th form defines its distinct silhouette via JSON PartOverrides"),
			FifthForm->Def().PartOverrides.Num() >= 3);
		TestTrue(TEXT("5th form defines multiple attacks (Ring + Cone) purely in JSON"), FifthForm->Def().Attacks.Num() >= 2);
		TestTrue(TEXT("5th form accessory weakspot intact on spawn"), FifthForm->IsAccessoryIntact());

		const int32 BeforeFifth = AttackSys->GetTotalAnnouncedCount();
		for (int32 Step = 0; Step < 25; ++Step)
		{
			WorldWrapper.TickTestWorld(0.05f);
			if (AttackSys->GetTotalAnnouncedCount() > BeforeFifth)
			{
				break;
			}
		}
		TestTrue(TEXT("5th data-only form executes its JSON-defined Ring/Cone attack without C++ code"),
			AttackSys->GetTotalAnnouncedCount() > BeforeFifth);
		if (!AttackSys->GetActiveAttacks().IsEmpty())
		{
			const EOutpostAttackShape FiredShape = AttackSys->GetActiveAttacks().Last().Data.Shape;
			TestTrue(TEXT("5th form fired Ring or Cone"),
				FiredShape == EOutpostAttackShape::Ring || FiredShape == EOutpostAttackShape::Cone);
		}
		FifthForm->Destroy();
	}

	if (Player)
	{
		Player->Destroy();
	}
	WorldWrapper.DestroyTestWorld(false);
	WorldWrapper.ForwardErrorMessages(this);
	return !HasAnyErrors();
}

#endif
