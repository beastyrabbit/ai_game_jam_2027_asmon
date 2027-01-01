#if WITH_DEV_AUTOMATION_TESTS

#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OutpostArena.h"
#include "OutpostCharacter.h"
#include "OutpostData.h"
#include "OutpostGameMode.h"
#include "OutpostGate.h"
#include "OutpostGraybox.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Tests/AutomationCommon.h"

namespace
{
	struct FFileGrayboxCounts
	{
		int32 TotalBoxes = 0;
		int32 GateBoxes = 0;
		TSet<FName> GateZones;
		TSet<FName> ArrivalOpen;
		TArray<FName> OpenAfterH2;
		FName RoofGate = NAME_None;
	};

	bool IsExpectedGateZoneName(const FString& ZoneStr, const TSet<FName>& DeclaredZones)
	{
		if (DeclaredZones.Contains(FName(*ZoneStr)))
		{
			return true;
		}
		if (ZoneStr.StartsWith(TEXT("sperre_"), ESearchCase::IgnoreCase)
			|| ZoneStr.StartsWith(TEXT("schleusentor_"), ESearchCase::IgnoreCase))
		{
			return true;
		}
		static const TCHAR* ExactNames[] = {
			TEXT("bodenplatte_porter"),
			TEXT("letzte_tuer"),
			TEXT("tuer_rueckweg"),
			TEXT("nest_letzte_eier"),
			TEXT("nest_sperre"),
			TEXT("porter_sperre"),
			TEXT("nest_einstieg"),
			TEXT("nest_ausstieg"),
		};
		for (const TCHAR* Known : ExactNames)
		{
			if (ZoneStr.Equals(Known, ESearchCase::IgnoreCase))
			{
				return true;
			}
		}
		return false;
	}

	bool ReadExpectedCountsFromFile(FFileGrayboxCounts& OutCounts)
	{
		const FString FilePath = FPaths::ProjectContentDir() / TEXT("Data") / TEXT("graybox.json");
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *FilePath))
		{
			return false;
		}
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
		if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
		{
			return false;
		}

		const TSharedPtr<FJsonObject>* OutsideObj = nullptr;
		const TSharedPtr<FJsonObject>* LiftObj = nullptr;
		const TArray<TSharedPtr<FJsonValue>>* BoxesArr = nullptr;
		if (!Root->TryGetObjectField(TEXT("outside"), OutsideObj) || !OutsideObj || !OutsideObj->IsValid()
			|| !Root->TryGetObjectField(TEXT("lift"), LiftObj) || !LiftObj || !LiftObj->IsValid()
			|| !Root->TryGetArrayField(TEXT("boxes"), BoxesArr) || !BoxesArr)
		{
			return false;
		}

		TSet<FName> DeclaredGateZones;
		auto CollectNames = [&DeclaredGateZones](const FJsonObject& Obj, const TCHAR* Field, TArray<FName>* OutList = nullptr, TSet<FName>* OutSet = nullptr)
		{
			TArray<FString> Strings;
			if (Obj.TryGetStringArrayField(Field, Strings))
			{
				for (const FString& Value : Strings)
				{
					const FName ZoneName(*Value);
					DeclaredGateZones.Add(ZoneName);
					if (OutList) OutList->Add(ZoneName);
					if (OutSet) OutSet->Add(ZoneName);
				}
			}
		};

		CollectNames(**OutsideObj, TEXT("arrivalOpen"), nullptr, &OutCounts.ArrivalOpen);
		CollectNames(**OutsideObj, TEXT("openAfterH2"), &OutCounts.OpenAfterH2);
		CollectNames(**OutsideObj, TEXT("outerGates"));
		CollectNames(**LiftObj, TEXT("openAtBottom"));
		CollectNames(**LiftObj, TEXT("openAtTop"));

		FString RoofStr;
		if ((*OutsideObj)->TryGetStringField(TEXT("roofGate"), RoofStr) && !RoofStr.IsEmpty())
		{
			OutCounts.RoofGate = FName(*RoofStr);
			DeclaredGateZones.Add(OutCounts.RoofGate);
		}

		OutCounts.TotalBoxes = BoxesArr->Num();
		for (const TSharedPtr<FJsonValue>& Item : *BoxesArr)
		{
			const TSharedPtr<FJsonObject>* BoxObj = nullptr;
			FString ZoneStr;
			if (Item.IsValid() && Item->TryGetObject(BoxObj) && BoxObj && BoxObj->IsValid()
				&& (*BoxObj)->TryGetStringField(TEXT("zone"), ZoneStr))
			{
				if (IsExpectedGateZoneName(ZoneStr, DeclaredGateZones))
				{
					OutCounts.GateBoxes++;
					OutCounts.GateZones.Add(FName(*ZoneStr));
				}
			}
		}
		return OutCounts.TotalBoxes > 0;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostGrayboxStartupTest,
	"Outpost.Graybox.StartupMatchesFile",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostGrayboxStartupTest::RunTest(const FString& Parameters)
{
	FFileGrayboxCounts Expected;
	if (!TestTrue(TEXT("Read expected box and gate counts directly from graybox.json"), ReadExpectedCountsFromFile(Expected)))
	{
		return false;
	}

	// Ensure graybox mode is selected for this test and restored afterwards.
	FTestConsoleVariable RoomCVar(TEXT("outpost.Room"));
	RoomCVar.Set(TEXT("graybox"));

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
	// Flush Chaos physics spatial acceleration after initial gate spawning.
	WorldWrapper.TickTestWorld(0.05f);

	UWorld* World = WorldWrapper.GetTestWorld();
	const UOutpostGrayboxData* Data = UOutpostGrayboxData::Find(World);
	if (!TestNotNull(TEXT("UOutpostGrayboxData subsystem exists"), Data))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}
	TestTrue(TEXT("UOutpostGrayboxData loaded graybox.json at startup"), Data->IsLoaded());
	TestEqual(TEXT("Loaded boxes count matches graybox.json"), Data->Boxes().Num(), Expected.TotalBoxes);
	TestEqual(TEXT("Loaded gate zone count matches graybox.json"), Data->GateZones().Num(), Expected.GateZones.Num());

	const AOutpostGameState* GameState = World->GetGameState<AOutpostGameState>();
	TestNotNull(TEXT("AOutpostGameState spawned"), GameState);
	if (GameState)
	{
		TestTrue(TEXT("GameState is in graybox mode"), GameState->IsUsingGraybox());
	}

	int32 ArenaCount = 0;
	int32 StaticBoxCount = 0;
	for (TActorIterator<AOutpostArena> It(World); It; ++It)
	{
		ArenaCount++;
		TestTrue(TEXT("Arena is using graybox"), It->IsUsingGraybox());
		StaticBoxCount += It->GetBuiltBoxCount();
	}
	TestEqual(TEXT("Exactly one AOutpostArena spawned"), ArenaCount, 1);
	TestEqual(TEXT("Static arena boxes match file total minus gate boxes"), StaticBoxCount, Expected.TotalBoxes - Expected.GateBoxes);

	int32 SpawnedGateCount = 0;
	int32 SpawnedGateBoxes = 0;
	TSet<FName> SpawnedGateIds;
	for (TActorIterator<AOutpostGate> It(World); It; ++It)
	{
		SpawnedGateCount++;
		SpawnedGateBoxes += It->GetBoxCount();
		SpawnedGateIds.Add(It->GetGateId());

		const bool bShouldBeOpen = Expected.ArrivalOpen.Contains(It->GetGateId());
		TestEqual(
			FString::Printf(TEXT("Gate '%s' initial arrival open state"), *It->GetGateId().ToString()),
			It->IsOpen(),
			bShouldBeOpen);
	}

	TestEqual(TEXT("Spawned AOutpostGate count matches graybox.json"), SpawnedGateCount, Expected.GateZones.Num());
	TestEqual(TEXT("Spawned gate boxes match graybox.json"), SpawnedGateBoxes, Expected.GateBoxes);
	TestEqual(TEXT("Total built boxes (arena + gates) match boxes.Num() in graybox.json"), StaticBoxCount + SpawnedGateBoxes, Expected.TotalBoxes);

	for (FName ExpectedGate : Expected.GateZones)
	{
		TestTrue(FString::Printf(TEXT("Expected gate '%s' was spawned"), *ExpectedGate.ToString()), SpawnedGateIds.Contains(ExpectedGate));
	}

	// Verify real physics/collision queries on static geometry and open/closed gates.
	const FOutpostGrayboxMarker* DefaultSpawn = Data->FindDefaultPlayerSpawn();
	if (TestNotNull(TEXT("Soft Landing spawn marker exists"), DefaultSpawn))
	{
		FHitResult FloorHit;
		const FVector TraceStart = DefaultSpawn->Pos + FVector(0.f, 0.f, 150.f);
		const FVector TraceEnd = DefaultSpawn->Pos - FVector(0.f, 0.f, 150.f);
		TestTrue(TEXT("Static floor exists under Soft Landing spawn"),
			World->LineTraceSingleByChannel(FloorHit, TraceStart, TraceEnd, ECC_Visibility));
		if (FloorHit.bBlockingHit)
		{
			TestEqual(TEXT("Floor height under Soft Landing matches spawn Z"),
				static_cast<float>(FloorHit.ImpactPoint.Z), static_cast<float>(DefaultSpawn->Pos.Z), 5.f);
		}
	}

	auto GateBlocksPassage = [World](const FOutpostGrayboxBox& Box, ECollisionChannel Channel) -> bool
	{
		// Sweep across the thin axis of the gate box so both simple convex and complex triangle meshes are tested identically to real movement/camera traces.
		const FTransform Transform(FRotator(Box.Pitch, Box.Yaw, 0.f), Box.Center);
		const FVector LocalSpan = Box.Size.X <= Box.Size.Y
			? FVector(Box.Size.X * 0.5f + 120.f, 0.f, 0.f)
			: FVector(0.f, Box.Size.Y * 0.5f + 120.f, 0.f);
		const FVector Start = Transform.TransformPosition(-LocalSpan);
		const FVector End = Transform.TransformPosition(LocalSpan);
		if (Channel == ECC_Camera)
		{
			return World->LineTraceTestByChannel(Start, End, ECC_Camera);
		}
		return World->SweepTestByChannel(Start, End, FQuat::Identity, Channel, FCollisionShape::MakeCapsule(36.f, 92.f));
	};

	const TArray<FOutpostGrayboxBox>* TorNordBoxes = Data->FindGateBoxes(TEXT("tor_nord"));
	if (TestTrue(TEXT("tor_nord boxes exist"), TorNordBoxes && !TorNordBoxes->IsEmpty()))
	{
		const FOutpostGrayboxBox& GateBox = (*TorNordBoxes)[0];
		TestFalse(TEXT("tor_nord allows pawn passage at arrival (open)"),
			GateBlocksPassage(GateBox, ECC_Pawn));
		TestTrue(TEXT("Close tor_nord"), AOutpostGate::SetGateOpenByName(World, TEXT("tor_nord"), false));
		WorldWrapper.TickTestWorld(0.05f);
		TestTrue(TEXT("tor_nord blocks pawns when closed"),
			GateBlocksPassage(GateBox, ECC_Pawn));
		TestTrue(TEXT("tor_nord blocks camera when closed"),
			GateBlocksPassage(GateBox, ECC_Camera));
		TestTrue(TEXT("Reopen tor_nord"), AOutpostGate::SetGateOpenByName(World, TEXT("tor_nord"), true));
		WorldWrapper.TickTestWorld(0.05f);
		TestFalse(TEXT("tor_nord clears pawn collision when reopened"),
			GateBlocksPassage(GateBox, ECC_Pawn));
	}

	// Verify server gate triggers and their collision state changes.
	const TArray<FOutpostGrayboxBox>* OsttorBoxes = Data->FindGateBoxes(TEXT("sperre_osttor"));
	if (TestTrue(TEXT("sperre_osttor boxes exist"), OsttorBoxes && !OsttorBoxes->IsEmpty()))
	{
		TestTrue(TEXT("sperre_osttor blocks pawns before H2"),
			GateBlocksPassage((*OsttorBoxes)[0], ECC_Pawn));
	}

	AOutpostGate::ApplyQuestH2(World, true);
	WorldWrapper.TickTestWorld(0.05f);
	for (FName GateName : Expected.OpenAfterH2)
	{
		const AOutpostGate* Gate = AOutpostGate::FindGate(World, GateName);
		TestTrue(FString::Printf(TEXT("Quest H2 opened gate '%s'"), *GateName.ToString()), Gate && Gate->IsOpen());
	}
	if (OsttorBoxes && !OsttorBoxes->IsEmpty())
	{
		TestFalse(TEXT("sperre_osttor has no pawn collision after H2"),
			GateBlocksPassage((*OsttorBoxes)[0], ECC_Pawn));
	}

	AOutpostGate::ApplyBossDead(World, true);
	const AOutpostGate* RoofGateActor = AOutpostGate::FindGate(World, Expected.RoofGate);
	TestTrue(FString::Printf(TEXT("BossDead opened roofGate '%s'"), *Expected.RoofGate.ToString()), RoofGateActor && RoofGateActor->IsOpen());

	AOutpostGate::ResetGatesToArrival(World);
	WorldWrapper.TickTestWorld(0.05f);
	for (TActorIterator<AOutpostGate> It(World); It; ++It)
	{
		const bool bShouldBeOpen = Expected.ArrivalOpen.Contains(It->GetGateId());
		TestEqual(
			FString::Printf(TEXT("Gate '%s' restored after arrival reset"), *It->GetGateId().ToString()),
			It->IsOpen(),
			bShouldBeOpen);
	}
	if (OsttorBoxes && !OsttorBoxes->IsEmpty())
	{
		TestTrue(TEXT("sperre_osttor blocks pawns again after reset"),
			GateBlocksPassage((*OsttorBoxes)[0], ECC_Pawn));
	}

	WorldWrapper.DestroyTestWorld(false);
	WorldWrapper.ForwardErrorMessages(this);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FOutpostGateTrappedCharacterTest,
	"Outpost.Graybox.GateTrappedCharacter",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FOutpostGateTrappedCharacterTest::RunTest(const FString& Parameters)
{
	// Verify UOutpostData::Find safely returns nullptr on invalid contexts.
	TestNull(TEXT("UOutpostData::Find returns nullptr for null context"), UOutpostData::Find(nullptr));

	FTestConsoleVariable RoomCVar(TEXT("outpost.Room"));
	RoomCVar.Set(TEXT("graybox"));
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
	// Flush Chaos physics spatial acceleration after initial gate spawning.
	WorldWrapper.TickTestWorld(0.05f);

	UWorld* World = WorldWrapper.GetTestWorld();
	const UOutpostGrayboxData* Data = UOutpostGrayboxData::Find(World);
	const TArray<FOutpostGrayboxBox>* TorNordBoxes = Data ? Data->FindGateBoxes(TEXT("tor_nord")) : nullptr;
	AOutpostGate* TorNord = AOutpostGate::FindGate(World, TEXT("tor_nord"));
	if (!TestNotNull(TEXT("tor_nord gate spawned"), TorNord)
		|| !TestTrue(TEXT("tor_nord boxes loaded"), TorNordBoxes && !TorNordBoxes->IsEmpty()))
	{
		WorldWrapper.DestroyTestWorld(false);
		return false;
	}

	const FOutpostGrayboxBox& GateBox = (*TorNordBoxes)[0];
	const FTransform BoxTransform(FRotator(GateBox.Pitch, GateBox.Yaw, 0.f), GateBox.Center);
	const FVector InsideGate = FVector(GateBox.Center.X, GateBox.Center.Y, GateBox.Center.Z - GateBox.Size.Z * 0.5f + 100.f);

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// 1. Unobstructed close: character inside open gate is pushed out cleanly and gate closes.
	TorNord->SetOpen(true);
	AOutpostCharacter* FreeChar = World->SpawnActor<AOutpostCharacter>(InsideGate, FRotator::ZeroRotator, SpawnParams);
	if (TestNotNull(TEXT("Spawned character inside tor_nord"), FreeChar))
	{
		TorNord->SetOpen(false);
		TestFalse(TEXT("tor_nord closes when character has a free push-out spot"), TorNord->IsOpen());
		TestFalse(TEXT("tor_nord is not pending close after clean push-out"), TorNord->IsPendingClose());
		const FVector LocalAfter = BoxTransform.InverseTransformPosition(FreeChar->GetActorLocation());
		const float Radius = FreeChar->GetCapsuleComponent()->GetScaledCapsuleRadius();
		const bool bStillInside = FMath::Abs(LocalAfter.X) < GateBox.Size.X * 0.5f + Radius
			&& FMath::Abs(LocalAfter.Y) < GateBox.Size.Y * 0.5f + Radius;
		TestFalse(TEXT("Character was pushed clear of closed tor_nord"), bStillInside);
		FreeChar->Destroy();
	}

	// 2. Trapped close: surrounding solid blockers deny every push-out spot -> gate stays open & retries until clear.
	TorNord->SetOpen(true);
	AOutpostCharacter* TrappedChar = World->SpawnActor<AOutpostCharacter>(InsideGate, FRotator::ZeroRotator, SpawnParams);
	AActor* CageActor = World->SpawnActor<AActor>(InsideGate, FRotator::ZeroRotator, SpawnParams);
	if (TestNotNull(TEXT("Spawned trapped character"), TrappedChar) && TestNotNull(TEXT("Spawned blocker cage"), CageActor))
	{
		UBoxComponent* CageRoot = NewObject<UBoxComponent>(CageActor);
		CageRoot->SetMobility(EComponentMobility::Static);
		CageRoot->SetCollisionProfileName(TEXT("BlockAll"));
		CageRoot->SetBoxExtent(FVector(2500.f, 2500.f, 2500.f));
		CageActor->SetRootComponent(CageRoot);
		CageRoot->SetWorldLocation(InsideGate);
		CageRoot->RegisterComponent();
		WorldWrapper.TickTestWorld(0.05f);

		// 2a. SetOpen(false) must defer while blocked.
		TorNord->SetOpen(false);
		AddInfo(FString::Printf(TEXT("After trapped SetOpen(false): open=%d pending=%d charLoc=(%.0f,%.0f,%.0f) cageOverlap=%d"),
			TorNord->IsOpen() ? 1 : 0, TorNord->IsPendingClose() ? 1 : 0,
			TrappedChar->GetActorLocation().X, TrappedChar->GetActorLocation().Y, TrappedChar->GetActorLocation().Z,
			World->OverlapBlockingTestByChannel(InsideGate, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(10.f)) ? 1 : 0));
		TestTrue(TEXT("tor_nord stays open when character is trapped"), TorNord->IsOpen());
		TestTrue(TEXT("tor_nord marks pending close while trapped"), TorNord->IsPendingClose());

		// 2b. Initial BeginPlay/RefreshGate on a newly spawned closed gate must use the same defer logic.
		AOutpostGate* FreshGate = World->SpawnActorDeferred<AOutpostGate>(
			AOutpostGate::StaticClass(),
			FTransform::Identity,
			nullptr,
			nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (TestNotNull(TEXT("Spawned fresh gate to test RefreshGate fallback"), FreshGate))
		{
			FreshGate->InitializeGate(TEXT("tor_nord"), false);
			FreshGate->FinishSpawning(FTransform::Identity);
			TestTrue(TEXT("Initial RefreshGate keeps gate open when character is trapped"), FreshGate->IsOpen());
			TestTrue(TEXT("Initial RefreshGate marks pending close when trapped"), FreshGate->IsPendingClose());
			FreshGate->Destroy();
		}

		// 2c. Once blockers are removed, the retry timer pushes the character out and closes the gate.
		CageActor->Destroy();
		WorldWrapper.TickTestWorld(0.05f);
		WorldWrapper.TickTestWorld(0.35f);
		TestFalse(TEXT("tor_nord closes automatically once trapped area clears"), TorNord->IsOpen());
		TestFalse(TEXT("tor_nord clears pending close after retry succeeds"), TorNord->IsPendingClose());

		TrappedChar->Destroy();
	}

	WorldWrapper.DestroyTestWorld(false);
	WorldWrapper.ForwardErrorMessages(this);
	return !HasAnyErrors();
}

#endif
