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

	// 3. Exact shape geometry checks: Circle, Cone, Line, Ring, plus vertical floor isolation.
	FOutpostAttackAnnouncement Circle;
	Circle.Shape = EOutpostAttackShape::Circle;
	Circle.Origin = FVector(1000.f, 0.f, 0.f);
	Circle.Radius = 230.f;
	Circle.VerticalHalfHeight = 140.f;
	TestTrue(TEXT("Circle hits center"), OutpostAttackRules::IsPointInsideShape(Circle, FVector(1000.f, 0.f, 40.f)));
	TestFalse(TEXT("Circle misses outside radius"), OutpostAttackRules::IsPointInsideShape(Circle, FVector(1260.f, 0.f, 40.f)));
	TestFalse(TEXT("Circle misses gallery +6 m above"), OutpostAttackRules::IsPointInsideShape(Circle, FVector(1000.f, 0.f, 600.f)));

	FOutpostAttackAnnouncement Cone;
	Cone.Shape = EOutpostAttackShape::Cone;
	Cone.Origin = FVector::ZeroVector;
	Cone.Direction = FVector(1.f, 0.f, 0.f);
	Cone.Radius = 650.f;
	Cone.HalfAngleDegrees = 30.f;
	Cone.VerticalHalfHeight = 150.f;
	TestTrue(TEXT("Cone hits directly ahead"), OutpostAttackRules::IsPointInsideShape(Cone, FVector(400.f, 50.f, 20.f)));
	TestFalse(TEXT("Cone misses wide side"), OutpostAttackRules::IsPointInsideShape(Cone, FVector(200.f, 300.f, 20.f)));
	TestFalse(TEXT("Cone misses behind attacker"), OutpostAttackRules::IsPointInsideShape(Cone, FVector(-200.f, 0.f, 20.f)));

	FOutpostAttackAnnouncement Line;
	Line.Shape = EOutpostAttackShape::Line;
	Line.Origin = FVector::ZeroVector;
	Line.Direction = FVector(1.f, 0.f, 0.f);
	Line.Length = 2000.f;
	Line.HalfWidth = 65.f;
	Line.VerticalHalfHeight = 170.f;
	TestTrue(TEXT("Line hits along lane"), OutpostAttackRules::IsPointInsideShape(Line, FVector(1200.f, 40.f, 50.f)));
	TestFalse(TEXT("Line misses stepped sideways"), OutpostAttackRules::IsPointInsideShape(Line, FVector(1200.f, 120.f, 50.f)));
	TestFalse(TEXT("Line misses past length"), OutpostAttackRules::IsPointInsideShape(Line, FVector(2150.f, 0.f, 50.f)));

	FOutpostAttackAnnouncement Ring;
	Ring.Shape = EOutpostAttackShape::Ring;
	Ring.Origin = FVector::ZeroVector;
	Ring.InnerRadius = 310.f;
	Ring.Radius = 680.f;
	Ring.VerticalHalfHeight = 140.f;
	TestFalse(TEXT("Ring safe inside inner core"), OutpostAttackRules::IsPointInsideShape(Ring, FVector(150.f, 0.f, 20.f)));
	TestTrue(TEXT("Ring hits in hazard band"), OutpostAttackRules::IsPointInsideShape(Ring, FVector(500.f, 0.f, 20.f)));
	TestFalse(TEXT("Ring safe outside outer radius"), OutpostAttackRules::IsPointInsideShape(Ring, FVector(800.f, 0.f, 20.f)));

	// 4. Cross-check that every enemy attack reference in enemies.json exists in attacks.json.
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
	FOutpostAttackLagAndDodgeTest,
	"Outpost.Attack.Lag150msDodgeAndValidation",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostAttackLagAndDodgeTest::RunTest(const FString& Parameters)
{
	// Scenario: Spitter acid circle announced at T=10.0 s, impacts at T=11.15 s (1.15 s warning).
	FOutpostAttackAnnouncement Acid;
	Acid.AttackId = 42;
	Acid.Shape = EOutpostAttackShape::Circle;
	Acid.Origin = FVector(1000.f, 0.f, 0.f);
	Acid.Radius = 230.f;
	Acid.VerticalHalfHeight = 140.f;
	Acid.Damage = 16.f;
	Acid.StartServerTime = 10.0;
	Acid.ImpactServerTime = 11.15;
	Acid.bGroundTelegraph = true;

	// 1. At 150 ms lag: player visibly stepped outside on their screen (X=1320 > 1000+230+36) before T=11.15 s,
	//    while the server's lagging snapshot still saw them inside at X=1050. Client decides -> NOT hit!
	const FVector ClientDodgedOutPos(1320.f, 0.f, 40.f);
	TestFalse(TEXT("Visibly stepped out at 150 ms lag is NOT hit"),
		OutpostAttackRules::EvaluateClientHit(Acid, ClientDodgedOutPos, true, false, true));

	// 2. Player is inside the circle at impact, but actively dodge-rolling -> NOT hit!
	const FVector CenterPos(1010.f, 0.f, 40.f);
	TestFalse(TEXT("Dodge-rolling inside telegraph is NOT hit"),
		OutpostAttackRules::EvaluateClientHit(Acid, CenterPos, true, true, true));

	// 3. Player stayed inside without dodging -> client detects hit and sends report; arrives on server +150 ms later.
	TestTrue(TEXT("Stationary player inside circle is hit on client"),
		OutpostAttackRules::EvaluateClientHit(Acid, CenterPos, true, false, true));
	const double ServerReceiveTimeAt150msLag = Acid.ImpactServerTime + 0.15;
	const FVector ServerObservedSlightlyMoved(1090.f, 0.f, 40.f);
	TestTrue(TEXT("Server coarse validation accepts legitimate 150 ms lag hit report"),
		OutpostAttackRules::ValidateServerHit(Acid, ServerReceiveTimeAt150msLag, CenterPos, ServerObservedSlightlyMoved, true, false, true));

	// 4. Server rejects duplicate reports, expired reports, outside-shape spoofs, and impossible teleport drift.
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

	// 5. Line attack with RequireLineOfSight: hiding behind cover blocks the hit even inside the geometric lane.
	FOutpostAttackAnnouncement Shot;
	Shot.AttackId = 43;
	Shot.Shape = EOutpostAttackShape::Line;
	Shot.Origin = FVector::ZeroVector;
	Shot.Direction = FVector(1.f, 0.f, 0.f);
	Shot.Length = 2400.f;
	Shot.HalfWidth = 65.f;
	Shot.VerticalHalfHeight = 170.f;
	Shot.StartServerTime = 20.0;
	Shot.ImpactServerTime = 21.05;
	Shot.bRequireLineOfSight = true;
	TestFalse(TEXT("Line shot blocked by cover (no LOS) does not hit"),
		OutpostAttackRules::EvaluateClientHit(Shot, FVector(1000.f, 0.f, 40.f), true, false, false));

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
			const FOutpostAttackAnnouncement& Announced = AttackSys->GetActiveAttacks().Last().Data;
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

	// 2. Data-only 5th form proof: spitter_caustic is defined strictly in JSON (Ring + Cone + distinct silhouette) with zero C++ special-casing.
	const int32 FifthIdx = Data->FindEnemyIndex(TEXT("spitter_caustic"));
	AOutpostEnemy* FifthForm = World->SpawnActor<AOutpostEnemy>(FVector(950.f, 400.f, 100.f), FRotator::ZeroRotator, Params);
	if (TestTrue(TEXT("5th data-only form 'spitter_caustic' loaded from enemies.json"), FifthIdx != INDEX_NONE) && FifthForm)
	{
		FifthForm->Activate(FifthIdx, FVector(950.f, 400.f, 0.f));
		TestTrue(TEXT("5th form uses distinct visualStyle 'beetle_spores'"),
			FifthForm->Def().VisualStyle.Equals(TEXT("beetle_spores"), ESearchCase::IgnoreCase));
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
