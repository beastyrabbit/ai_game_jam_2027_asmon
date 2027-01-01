#include "OutpostGameMode.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "Net/UnrealNetwork.h"
#include "OutpostArena.h"
#include "OutpostCharacter.h"
#include "OutpostData.h"
#include "OutpostEnemy.h"
#include "OutpostGate.h"
#include "OutpostGraybox.h"
#include "UnrealClient.h"

static TAutoConsoleVariable<int32> CVarEnemies(TEXT("outpost.Enemies"), 0, TEXT("Overrides the number of living enemies. 0 uses data defaults, <0 disables spawning"));
static TAutoConsoleVariable<float> CVarShotEvery(TEXT("outpost.ShotEvery"), 0.f, TEXT("Saves a screenshot every so many seconds, for tests"));

namespace
{
	void CmdSetRoom(const TArray<FString>& Args, UWorld* World)
	{
		if (!World)
		{
			return;
		}
		AOutpostGameMode* Mode = World->GetAuthGameMode<AOutpostGameMode>();
		if (!Mode)
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.SetRoom must be executed on the server"));
			return;
		}
		if (Args.IsEmpty())
		{
			const AOutpostGameState* State = World->GetGameState<AOutpostGameState>();
			UE_LOG(LogTemp, Display, TEXT("outpost.SetRoom: current room is %s (use graybox or range)"),
				State && !State->IsUsingGraybox() ? TEXT("range") : TEXT("graybox"));
			return;
		}
		bool bUseGraybox = true;
		if (!OutpostGraybox::ParseRoomArg(Args[0], bUseGraybox))
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.SetRoom: expected graybox or range, got '%s'"), *Args[0]);
			return;
		}
		Mode->SetRoomMode(bUseGraybox);
	}

	void CmdSpawn(const TArray<FString>& Args, UWorld* World)
	{
		if (!World)
		{
			return;
		}
		const UOutpostGrayboxData& Data = UOutpostGrayboxData::Get(World);
		if (Args.IsEmpty() || Args[0].Equals(TEXT("list"), ESearchCase::IgnoreCase))
		{
			const TArray<FOutpostGrayboxMarker>& Spawns = Data.PlayerSpawns();
			for (int32 i = 0; i < Spawns.Num(); ++i)
			{
				UE_LOG(LogTemp, Display, TEXT("outpost.Spawn [%d]: %s @ (%.0f, %.0f, %.0f) yaw %.1f"),
					i, *Spawns[i].Name, Spawns[i].Pos.X, Spawns[i].Pos.Y, Spawns[i].Pos.Z, Spawns[i].Yaw);
			}
			return;
		}
		AOutpostGameMode* Mode = World->GetAuthGameMode<AOutpostGameMode>();
		if (!Mode)
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.Spawn must be executed on the server"));
			return;
		}
		const FString Query = FString::Join(Args, TEXT(" "));
		if (!Mode->SetActiveSpawnPoint(Query))
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.Spawn: unknown spawn '%s' (use 'outpost.Spawn list')"), *Query);
		}
	}

	FAutoConsoleCommandWithWorldAndArgs CommandSetRoom(
		TEXT("outpost.SetRoom"),
		TEXT("Switches between graybox and shooting range on the server: outpost.SetRoom <graybox|range>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdSetRoom));

	FAutoConsoleCommandWithWorldAndArgs CommandSpawn(
		TEXT("outpost.Spawn"),
		TEXT("Lists or selects a graybox player spawn marker: outpost.Spawn [list|<index>|<name>]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdSpawn));
}

void AOutpostGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOutpostGameState, RoomMode);
}

void AOutpostGameState::SetUseGraybox(bool bInUseGraybox)
{
	if (!HasAuthority())
	{
		return;
	}
	const uint8 NewMode = bInUseGraybox ? 2 : 1;
	if (RoomMode == NewMode)
	{
		return;
	}
	RoomMode = NewMode;
	if (HasActorBegunPlay())
	{
		SyncArena();
	}
	ForceNetUpdate();
}

void AOutpostGameState::OnRep_RoomMode()
{
	if (HasActorBegunPlay())
	{
		SyncArena();
	}
}

void AOutpostGameState::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority() && RoomMode == 0)
	{
		RoomMode = OutpostGraybox::ResolveUseGraybox(FString()) ? 2 : 1;
	}
	SyncArena();
}

void AOutpostGameState::SyncArena()
{
	if (RoomMode == 0 || RoomMode == BuiltRoomMode)
	{
		return;
	}
	BuiltRoomMode = RoomMode;
	if (Arena)
	{
		Arena->Destroy();
		Arena = nullptr;
	}

	const bool bGraybox = RoomMode == 2;
	Arena = GetWorld()->SpawnActorDeferred<AOutpostArena>(
		AOutpostArena::StaticClass(),
		FTransform::Identity,
		nullptr,
		nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Arena)
	{
		Arena->SetUseGraybox(bGraybox);
		Arena->FinishSpawning(FTransform::Identity);
	}

	if (HasAuthority())
	{
		if (bGraybox)
		{
			const int32 GateBoxes = AOutpostGate::SpawnAllGates(GetWorld());
			const int32 StaticBoxes = Arena ? Arena->GetBuiltBoxCount() : 0;
			UE_LOG(LogTemp, Display, TEXT("outpost: graybox total built boxes = %d (%d static + %d gate)"),
				StaticBoxes + GateBoxes, StaticBoxes, GateBoxes);
		}
		else
		{
			AOutpostGate::DestroyAllGates(GetWorld());
		}
	}
}

AOutpostGameMode::AOutpostGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = AOutpostCharacter::StaticClass();
	GameStateClass = AOutpostGameState::StaticClass();
	HUDClass = AOutpostHUD::StaticClass();
}

void AOutpostGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	LastRoomCVar = OutpostGraybox::GetRoomCVar();
	bUseGraybox = OutpostGraybox::ResolveUseGraybox(Options);
}

void AOutpostGameMode::InitGameState()
{
	Super::InitGameState();
	if (AOutpostGameState* State = GetGameState<AOutpostGameState>())
	{
		State->SetUseGraybox(bUseGraybox);
	}
}

void AOutpostGameMode::SetRoomMode(bool bInUseGraybox)
{
	bUseGraybox = bInUseGraybox;
	if (AOutpostGameState* State = GetGameState<AOutpostGameState>())
	{
		State->SetUseGraybox(bUseGraybox);
	}
	for (AOutpostEnemy* Enemy : Pool)
	{
		if (Enemy)
		{
			Enemy->Destroy();
		}
	}
	Pool.Reset();
	bGrayboxEnemiesSpawned = false;
	GrayboxPlayerSlot = 0;
	NextGrayboxEnemyMarker = 0;
	SpawnTimer = 1.f;

	for (TActorIterator<APlayerController> It(GetWorld()); It; ++It)
	{
		APlayerController* PC = *It;
		if (APawn* Pawn = PC ? PC->GetPawn() : nullptr)
		{
			const FTransform Target = bUseGraybox
				? GrayboxSpawnTransform(GrayboxPlayerSlot++)
				: FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, 110.f));
			Pawn->TeleportTo(Target.GetLocation(), Target.GetRotation().Rotator(), false, true);
			PC->ClientSetRotation(Target.GetRotation().Rotator(), true);
			PC->SetControlRotation(Target.GetRotation().Rotator());
		}
	}
	UE_LOG(LogTemp, Display, TEXT("outpost: switched room to %s"), bUseGraybox ? TEXT("graybox") : TEXT("range"));
}

bool AOutpostGameMode::SetActiveSpawnPoint(const FString& Query)
{
	const UOutpostGrayboxData& Data = UOutpostGrayboxData::Get(this);
	const FOutpostGrayboxMarker* Found = Data.FindPlayerSpawn(Query);
	if (!Found)
	{
		return false;
	}
	const TArray<FOutpostGrayboxMarker>& Spawns = Data.PlayerSpawns();
	ActivePlayerSpawnIndex = static_cast<int32>(Found - Spawns.GetData());
	GrayboxPlayerSlot = 0;
	if (bUseGraybox)
	{
		for (TActorIterator<APlayerController> It(GetWorld()); It; ++It)
		{
			APlayerController* PC = *It;
			if (APawn* Pawn = PC ? PC->GetPawn() : nullptr)
			{
				const FTransform Target = GrayboxSpawnTransform(GrayboxPlayerSlot++);
				Pawn->TeleportTo(Target.GetLocation(), Target.GetRotation().Rotator(), false, true);
				PC->SetControlRotation(Target.GetRotation().Rotator());
			}
		}
	}
	UE_LOG(LogTemp, Display, TEXT("outpost.Spawn: selected [%d] %s"), ActivePlayerSpawnIndex, *Found->Name);
	return true;
}

FTransform AOutpostGameMode::GrayboxSpawnTransform(int32 Slot) const
{
	const UOutpostGrayboxData& Data = UOutpostGrayboxData::Get(this);
	const TArray<FOutpostGrayboxMarker>& Spawns = Data.PlayerSpawns();
	const FOutpostGrayboxMarker* Marker = Spawns.IsValidIndex(ActivePlayerSpawnIndex)
		? &Spawns[ActivePlayerSpawnIndex]
		: Data.FindDefaultPlayerSpawn();
	if (!Marker)
	{
		return FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, 110.f));
	}

	const FRotator Rot(0.f, Marker->bHasYaw ? Marker->Yaw : 0.f, 0.f);
	FVector Loc = Marker->Pos + FVector(0.f, 0.f, 95.f);
	const int32 OffsetSlot = Slot % 5;
	if (OffsetSlot > 0)
	{
		const int32 Step = (OffsetSlot + 1) / 2;
		const float Side = (OffsetSlot % 2 == 1) ? 1.f : -1.f;
		Loc += FRotationMatrix(Rot).GetUnitAxis(EAxis::Y) * (Side * Step * 110.f);
	}
	return FTransform(Rot, Loc);
}

void AOutpostGameMode::RestartPlayer(AController* Player)
{
	if (!Player)
	{
		return;
	}
	if (bUseGraybox && UOutpostGrayboxData::Get(this).IsLoaded())
	{
		RestartPlayerAtTransform(Player, GrayboxSpawnTransform(GrayboxPlayerSlot++));
		return;
	}
	const float Angle = FMath::FRandRange(0.f, 360.f);
	RestartPlayerAtTransform(Player, FTransform(FRotator(0, Angle, 0), FRotator(0, Angle, 0).Vector() * 300.f + FVector(0, 0, 110)));
}

FVector AOutpostGameMode::SpawnPoint() const
{
	// At the edge, and away from every player.
	FVector Best = FVector::ZeroVector;
	float BestDistance = -1.f;
	for (int32 Try = 0; Try < 6; ++Try)
	{
		const FVector Point = FRotator(0, FMath::FRandRange(0.f, 360.f), 0).Vector() * (AOutpostArena::HalfSize - 350.f);
		float Nearest = TNumericLimits<float>::Max();
		for (TActorIterator<AOutpostCharacter> It(GetWorld()); It; ++It)
		{
			Nearest = FMath::Min(Nearest, FVector::Dist2D(It->GetActorLocation(), Point));
		}
		if (Nearest > BestDistance)
		{
			BestDistance = Nearest;
			Best = Point;
		}
	}
	return Best;
}

void AOutpostGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const FString CurrentRoomCVar = OutpostGraybox::GetRoomCVar();
	if (CurrentRoomCVar != LastRoomCVar)
	{
		LastRoomCVar = CurrentRoomCVar;
		bool bRequestedGraybox = bUseGraybox;
		if (OutpostGraybox::ParseRoomArg(CurrentRoomCVar, bRequestedGraybox) && bRequestedGraybox != bUseGraybox)
		{
			SetRoomMode(bRequestedGraybox);
		}
	}

	WorstTick = FMath::Max(WorstTick, DeltaSeconds);
	ReportTimer += DeltaSeconds;
	if (ReportTimer > 10.f)
	{
		int32 Kills = 0, Alive = 0;
		float Lowest = 100.f;
		for (TActorIterator<AOutpostCharacter> It(GetWorld()); It; ++It)
		{
			Kills += It->GetKills();
			Lowest = FMath::Min(Lowest, It->GetHealth());
		}
		for (const AOutpostEnemy* Enemy : Pool)
		{
			Alive += Enemy->IsAlive();
		}
		UE_LOG(LogTemp, Display, TEXT("outpost: players %d, kills %d, lowest health %.0f, enemies %d of %d, worst tick %.1f ms"), GetNumPlayers(), Kills, Lowest, Alive, Pool.Num(), WorstTick * 1000.f);
		ReportTimer = WorstTick = 0.f;
	}

	if (GetNumPlayers() == 0)
	{
		return;
	}
	if (CVarEnemies.GetValueOnGameThread() < 0)
	{
		return;
	}
	if (bUseGraybox)
	{
		TickGrayboxEnemies(DeltaSeconds);
		return;
	}
	const FOutpostWaveDef& Wave = UOutpostData::Get(this).Wave();
	const int32 Wanted = CVarEnemies.GetValueOnGameThread() > 0 ? CVarEnemies.GetValueOnGameThread() : Wave.Alive + 4 * (GetNumPlayers() - 1);
	SpawnTimer -= DeltaSeconds;
	if (SpawnTimer > 0.f)
	{
		return;
	}

	int32 Alive = 0;
	AOutpostEnemy* Free = nullptr;
	for (AOutpostEnemy* Enemy : Pool)
	{
		Alive += Enemy->IsAlive();
		if (!Free && Enemy->IsReusable())
		{
			Free = Enemy;
		}
	}
	if (Alive >= Wanted)
	{
		return;
	}
	SpawnTimer = Alive < Wanted / 2 ? 0.15f : Wave.RespawnSeconds;
	if (!Free)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Free = GetWorld()->SpawnActor<AOutpostEnemy>(FVector(0, 0, -5000), FRotator::ZeroRotator, Params);
		Pool.Add(Free);
	}
	Spawned++;
	const bool bOld = Wave.OldEvery > 0 && Spawned % Wave.OldEvery == 0 && UOutpostData::Get(this).Enemies().Num() > 1;
	Free->Activate(bOld ? 1 : 0, SpawnPoint());
}

int32 AOutpostGameMode::ResolveEnemyDefIndex(const FString& MarkerName)
{
	const TArray<FOutpostEnemyDef>& Defs = UOutpostData::Get(this).Enemies();
	for (int32 i = 0; i < Defs.Num(); ++i)
	{
		if (Defs[i].Id.Equals(MarkerName, ESearchCase::IgnoreCase))
		{
			return i;
		}
	}
	// Fallback until Auftrag 4 defines spitter, shepherd and porter in enemies.json.
	const int32 FallbackIndex = Defs.Num() > 1 && !MarkerName.Equals(TEXT("runner"), ESearchCase::IgnoreCase) ? 1 : 0;
	const FString Key = MarkerName.ToLower();
	if (!WarnedMissingEnemyDefs.Contains(Key))
	{
		WarnedMissingEnemyDefs.Add(Key);
		const FString FallbackId = Defs.IsValidIndex(FallbackIndex) ? Defs[FallbackIndex].Id : TEXT("none");
		UE_LOG(LogTemp, Warning, TEXT("outpost: enemy type '%s' missing in enemies.json, falling back to '%s'"), *MarkerName, *FallbackId);
	}
	return FallbackIndex;
}

AOutpostEnemy* AOutpostGameMode::AcquirePooledEnemy()
{
	for (AOutpostEnemy* Enemy : Pool)
	{
		if (Enemy && Enemy->IsReusable())
		{
			return Enemy;
		}
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOutpostEnemy* SpawnedEnemy = GetWorld()->SpawnActor<AOutpostEnemy>(FVector(0, 0, -5000), FRotator::ZeroRotator, Params);
	if (SpawnedEnemy)
	{
		Pool.Add(SpawnedEnemy);
	}
	return SpawnedEnemy;
}

void AOutpostGameMode::ActivateEnemyAtMarker(AOutpostEnemy* Enemy, const FOutpostGrayboxMarker& Marker)
{
	if (!Enemy)
	{
		return;
	}
	const int32 DefIndex = ResolveEnemyDefIndex(Marker.Name);
	Enemy->Activate(DefIndex, Marker.Pos);
	// Guard against markers slightly intersecting cover boxes until graybox.json is adjusted.
	FVector SafeLocation = Enemy->GetActorLocation();
	if (GetWorld()->FindTeleportSpot(Enemy, SafeLocation, Enemy->GetActorRotation()))
	{
		Enemy->SetActorLocation(SafeLocation, false, nullptr, ETeleportType::TeleportPhysics);
	}
}

void AOutpostGameMode::TickGrayboxEnemies(float DeltaSeconds)
{
	const UOutpostGrayboxData& Data = UOutpostGrayboxData::Get(this);
	const TArray<FOutpostGrayboxMarker>& EnemySpawns = Data.EnemySpawns();
	if (!Data.IsLoaded() || EnemySpawns.IsEmpty())
	{
		return;
	}

	const int32 OverrideWanted = CVarEnemies.GetValueOnGameThread();
	if (OverrideWanted == 0)
	{
		if (bGrayboxEnemiesSpawned)
		{
			return;
		}
		bGrayboxEnemiesSpawned = true;
		int32 FallbackCount = 0;
		const TArray<FOutpostEnemyDef>& Defs = UOutpostData::Get(this).Enemies();
		for (const FOutpostGrayboxMarker& Marker : EnemySpawns)
		{
			const bool bExact = Defs.ContainsByPredicate([&Marker](const FOutpostEnemyDef& D)
			{
				return D.Id.Equals(Marker.Name, ESearchCase::IgnoreCase);
			});
			if (!bExact)
			{
				FallbackCount++;
			}
			ActivateEnemyAtMarker(AcquirePooledEnemy(), Marker);
		}
		UE_LOG(LogTemp, Display, TEXT("outpost: spawned %d graybox enemies (%d using fallback enemy def)"),
			EnemySpawns.Num(), FallbackCount);
		return;
	}

	SpawnTimer -= DeltaSeconds;
	if (SpawnTimer > 0.f)
	{
		return;
	}
	int32 Alive = 0;
	for (AOutpostEnemy* Enemy : Pool)
	{
		Alive += Enemy && Enemy->IsAlive();
	}
	if (Alive >= OverrideWanted)
	{
		return;
	}
	const FOutpostWaveDef& Wave = UOutpostData::Get(this).Wave();
	SpawnTimer = Alive < OverrideWanted / 2 ? 0.15f : Wave.RespawnSeconds;
	const FOutpostGrayboxMarker& Marker = EnemySpawns[NextGrayboxEnemyMarker % EnemySpawns.Num()];
	NextGrayboxEnemyMarker++;
	ActivateEnemyAtMarker(AcquirePooledEnemy(), Marker);
}

void AOutpostHUD::DrawHUD()
{
	Super::DrawHUD();
	const AOutpostCharacter* Player = Cast<AOutpostCharacter>(GetOwningPawn());
	if (!Player || !Canvas)
	{
		return;
	}
	if (CVarShotEvery.GetValueOnGameThread() > 0.f && GetWorld()->GetTimeSeconds() > NextShotTime)
	{
		NextShotTime = GetWorld()->GetTimeSeconds() + CVarShotEvery.GetValueOnGameThread();
		FScreenshotRequest::RequestScreenshot(true);
	}
	const float W = Canvas->ClipX, H = Canvas->ClipY, X = W * 0.5f, Y = H * 0.5f, S = H / 1080.f;
	const FLinearColor Ink(0.95f, 0.92f, 0.82f), Amber(1.f, 0.62f, 0.12f), Red(0.9f, 0.16f, 0.1f);

	const float Fov = PlayerOwner->PlayerCameraManager ? PlayerOwner->PlayerCameraManager->GetFOVAngle() : 90.f;
	const float Gap = FMath::Max(4.f * S, FMath::Tan(FMath::DegreesToRadians(Player->CurrentSpread())) / FMath::Tan(FMath::DegreesToRadians(Fov * 0.5f)) * X);
	const float L = 9.f * S, T = 2.f * S;
	DrawRect(Ink, X - Gap - L, Y - T / 2, L, T);
	DrawRect(Ink, X + Gap, Y - T / 2, L, T);
	DrawRect(Ink, X - T / 2, Y - Gap - L, T, L);
	DrawRect(Ink, X - T / 2, Y + Gap, T, L);

	float Age = 0.f;
	const EOutpostHitMark Mark = Player->GetHitMark(Age);
	const float Life = Mark == EOutpostHitMark::Kill ? 0.32f : 0.16f;
	if (Mark != EOutpostHitMark::None && Age < Life)
	{
		FLinearColor Color = Mark == EOutpostHitMark::Kill ? Red : Mark == EOutpostHitMark::Weakspot ? Amber : Ink;
		Color.A = 1.f - Age / Life;
		const float Inner = (Mark == EOutpostHitMark::Kill ? 11.f : 7.f) * S, Outer = Inner + (Mark == EOutpostHitMark::Kill ? 17.f : 10.f) * S;
		for (int32 i = 0; i < 4; ++i)
		{
			const float Dx = i & 1 ? 1.f : -1.f, Dy = i & 2 ? 1.f : -1.f;
			DrawLine(X + Dx * Inner, Y + Dy * Inner, X + Dx * Outer, Y + Dy * Outer, Color, 2.5f * S);
		}
	}

	if (Player->IsReloading())
	{
		DrawRect(FLinearColor(0, 0, 0, 0.5f), X - 70 * S, Y + 60 * S, 140 * S, 6 * S);
		DrawRect(Amber, X - 70 * S, Y + 60 * S, 140 * S * Player->ReloadShare(), 6 * S);
	}
	if (Player->GetHurtAge() < 0.35f)
	{
		DrawRect(FLinearColor(0.7f, 0.05f, 0.02f, 0.28f * (1.f - Player->GetHurtAge() / 0.35f)), 0, 0, W, H);
	}

	UFont* Big = GEngine->GetLargeFont();
	UFont* Small = GEngine->GetMediumFont();
	const FString Reserve = Player->GetReserve() < 0 ? TEXT("unendlich") : FString::FromInt(Player->GetReserve());
	DrawText(FString::Printf(TEXT("%d"), Player->GetMagazine()), Player->GetMagazine() > 5 ? Ink : Red, W - 250 * S, H - 130 * S, Big, 2.6f * S);
	DrawText(FString::Printf(TEXT("/ %s   %s"), *Reserve, *Player->Weapon().Name), Ink, W - 250 * S, H - 65 * S, Small, 1.3f * S);
	DrawRect(FLinearColor(0, 0, 0, 0.5f), 50 * S, H - 70 * S, 300 * S, 16 * S);
	DrawRect(Player->GetHealth() > 30.f ? Amber : Red, 50 * S, H - 70 * S, 3 * S * Player->GetHealth(), 16 * S);
	DrawText(FString::Printf(TEXT("Abschuesse: %d"), Player->GetKills()), Ink, 50 * S, H - 110 * S, Small, 1.3f * S);

	const float Delta = FMath::Max(0.0001f, GetWorld()->GetDeltaSeconds());
	SmoothedFps = FMath::Lerp(SmoothedFps, 1.f / Delta, 0.05f);
	const float Ping = PlayerOwner->PlayerState ? PlayerOwner->PlayerState->GetPingInMilliseconds() : 0.f;
	DrawText(FString::Printf(TEXT("%.0f Bilder/s   %.0f ms   Maus %.2f"), SmoothedFps, Ping, Player->GetSensitivity()), Ink, 50 * S, 36 * S, Small, 1.1f * S);
	DrawText(TEXT("WASD laufen  Shift rennen  Leertaste springen  Strg oder Alt ausweichen  Links schiessen  Rechts zielen  R nachladen  Q Waffe"), Ink, 50 * S, 62 * S, Small, 1.0f * S);
	DrawText(TEXT("Bild auf/ab Maustempo  F1 V-Sync  F2 Unschaerfe  F3 Treffereffekte  F10 Ende"), Ink, 50 * S, 86 * S, Small, 1.0f * S);
}
