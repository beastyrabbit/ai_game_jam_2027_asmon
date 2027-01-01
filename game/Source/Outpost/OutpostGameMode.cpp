#include "OutpostGameMode.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "OutpostArena.h"
#include "OutpostCharacter.h"
#include "OutpostData.h"
#include "OutpostEnemy.h"
#include "UnrealClient.h"

static TAutoConsoleVariable<int32> CVarEnemies(TEXT("outpost.Enemies"), 0, TEXT("Overrides the number of living enemies. 0 uses enemies.json"));

static TAutoConsoleVariable<float> CVarShotEvery(TEXT("outpost.ShotEvery"), 0.f, TEXT("Saves a screenshot every so many seconds, for tests"));

void AOutpostGameState::BeginPlay()
{
	Super::BeginPlay();
	GetWorld()->SpawnActor<AOutpostArena>();
}

AOutpostGameMode::AOutpostGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = AOutpostCharacter::StaticClass();
	GameStateClass = AOutpostGameState::StaticClass();
	HUDClass = AOutpostHUD::StaticClass();
}

void AOutpostGameMode::RestartPlayer(AController* Player)
{
	if (Player)
	{
		const float Angle = FMath::FRandRange(0.f, 360.f);
		RestartPlayerAtTransform(Player, FTransform(FRotator(0, Angle, 0), FRotator(0, Angle, 0).Vector() * 300.f + FVector(0, 0, 110)));
	}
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
	if (Player->IsLookingThroughSight())
	{
		const FString& Picture = Player->Sight().Picture;
		if (Picture == TEXT("scope"))
		{
			// Black around a round view, drawn in strips because there is no picture file yet.
			const float R = H * 0.46f, Strip = 3.f * S;
			for (float Line = 0.f; Line < H; Line += Strip)
			{
				const float Dy = FMath::Abs(Line + Strip / 2 - Y);
				const float Open = Dy < R ? FMath::Sqrt(R * R - Dy * Dy) : 0.f;
				DrawRect(FLinearColor::Black, 0, Line, X - Open, Strip + 1.f);
				DrawRect(FLinearColor::Black, X + Open, Line, W - X - Open, Strip + 1.f);
			}
			DrawRect(FLinearColor(0, 0, 0, 0.85f), X - R, Y - T / 2, R - 12 * S, T);
			DrawRect(FLinearColor(0, 0, 0, 0.85f), X + 12 * S, Y - T / 2, R - 12 * S, T);
			DrawRect(FLinearColor(0, 0, 0, 0.85f), X - T / 2, Y + 12 * S, T, R - 12 * S);
			DrawRect(Red, X - T, Y - T, T * 2, T * 2);
		}
		else if (Picture == TEXT("dot"))
		{
			DrawRect(Red, X - 2.5f * S, Y - 2.5f * S, 5.f * S, 5.f * S);
			DrawRect(FLinearColor(0.9f, 0.16f, 0.1f, 0.3f), X - 5.f * S, Y - 5.f * S, 10.f * S, 10.f * S);
		}
		// Without a sight there is no mark at all.
	}
	else
	{
		DrawRect(Ink, X - Gap - L, Y - T / 2, L, T);
		DrawRect(Ink, X + Gap, Y - T / 2, L, T);
		DrawRect(Ink, X - T / 2, Y - Gap - L, T, L);
		DrawRect(Ink, X - T / 2, Y + Gap, T, L);
	}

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
	if (Player->IsCrouched())
	{
		DrawText(Player->IsProne() ? TEXT("liegt") : TEXT("geduckt"), Amber, 370 * S, H - 76 * S, Small, 1.3f * S);
	}
	DrawText(FString::Printf(TEXT("Abschüsse: %d"), Player->GetKills()), Ink, 50 * S, H - 110 * S, Small, 1.3f * S);

	const float Delta = FMath::Max(0.0001f, GetWorld()->GetDeltaSeconds());
	SmoothedFps = FMath::Lerp(SmoothedFps, 1.f / Delta, 0.05f);
	const float Ping = PlayerOwner->PlayerState ? PlayerOwner->PlayerState->GetPingInMilliseconds() : 0.f;
	DrawText(FString::Printf(TEXT("%.0f Bilder/s   %.0f ms   Maus %.2f"), SmoothedFps, Ping, Player->GetSensitivity()), Ink, 50 * S, 36 * S, Small, 1.1f * S);
	DrawText(TEXT("WASD laufen  Shift rennen  Leertaste springen  Strg hocken  Shift+Strg rutschen  Y hinlegen  Alt oder Daumentaste Rolle  Links schießen  Rechts zielen  R nachladen  Q oder X Waffe"), Ink, 50 * S, 62 * S, Small, 1.0f * S);
	DrawText(TEXT("Bild auf/ab Maustempo  F1 V-Sync  F2 Unschärfe  F3 Treffereffekte  F4 Kamerawackeln  V Ansicht  T Visier  F10 Ende"), Ink, 50 * S, 86 * S, Small, 1.0f * S);
	if (const FString Notice = Player->GetNotice(); !Notice.IsEmpty())
	{
		DrawText(Notice, Amber, X - 120 * S, H * 0.3f, Small, 1.6f * S);
	}
}
