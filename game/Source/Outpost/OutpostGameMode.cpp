#include "OutpostGameMode.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "InputCoreTypes.h"
#include "Misc/App.h"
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
	if (AOutpostEnemy::AreFrozen())
	{
		// Targets at all distances, but not inside a block and not right at the player.
		for (int32 Try = 0; Try < 20; ++Try)
		{
			const FVector Point = FRotator(0, FMath::FRandRange(0.f, 360.f), 0).Vector() * FMath::FRandRange(900.f, AOutpostArena::HalfSize - 350.f);
			bool bFree = !GetWorld()->OverlapBlockingTestByChannel(Point + FVector(0, 0, 130), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(100.f));
			for (TActorIterator<AOutpostCharacter> It(GetWorld()); It; ++It)
			{
				bFree &= FVector::Dist2D(It->GetActorLocation(), Point) > 600.f;
			}
			if (bFree)
			{
				return Point;
			}
		}
	}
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
	if (CVarShotEvery.GetValueOnGameThread() > 0.f && GetWorld()->GetRealTimeSeconds() > NextShotTime)
	{
		NextShotTime = GetWorld()->GetRealTimeSeconds() + CVarShotEvery.GetValueOnGameThread();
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

	const FString Reserve = Player->GetReserve() < 0 ? TEXT("unendlich") : FString::FromInt(Player->GetReserve());
	Write(FString::FromInt(Player->GetMagazine()), W / S - 260, 935, 46, Player->GetMagazine() > 5 ? Ink : Red, false, true);
	Write(FString::Printf(TEXT("/ %s   %s"), *Reserve, *Player->Weapon().Name), W / S - 260, 1008, 17, Ink);
	DrawRect(FLinearColor(0, 0, 0, 0.5f), 50 * S, H - 70 * S, 300 * S, 16 * S);
	DrawRect(Player->GetHealth() > 30.f ? Amber : Red, 50 * S, H - 70 * S, 3 * S * Player->GetHealth(), 16 * S);
	if (Player->IsCrouched())
	{
		Write(Player->IsProne() ? TEXT("liegt") : TEXT("geduckt"), 370, 1003, 17, Amber);
	}
	Write(FString::Printf(TEXT("Abschüsse: %d"), Player->GetKills()), 50, 965, 17, Ink);

	const float Delta = FMath::Max(0.0001f, static_cast<float>(FApp::GetDeltaTime()));
	SmoothedFps = FMath::Lerp(SmoothedFps, 1.f / Delta, 0.05f);
	Write(FString::Printf(TEXT("%.0f Bilder/s"), SmoothedFps), 50, 32, 14, Ink);
	Write(TEXT("Esc   Einstellungen und Tasten"), 50, 60, 17, Ink, false, true);
	if (AOutpostEnemy::AreFrozen())
	{
		Write(TEXT("Gegner stehen still"), 50, 92, 15, Amber);
	}
	if (const FString Notice = Player->GetNotice(); !Notice.IsEmpty() && !bMenuOpen)
	{
		Write(Notice, W / S * 0.5f, 320, 24, Amber, true, true);
	}

	if (PlayerOwner->WasInputKeyJustPressed(EKeys::Escape))
	{
		OpenMenu(!bMenuOpen);
	}
	if (bMenuOpen)
	{
		DrawMenu();
	}
}
