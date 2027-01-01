#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "OutpostData.generated.h"

/** One weapon from Content/Data/weapons.json. Field names match the JSON keys. */
USTRUCT()
struct FOutpostWeaponDef
{
	GENERATED_BODY()

	UPROPERTY() FString Id;
	UPROPERTY() FString Name;
	UPROPERTY() bool Automatic = true;
	UPROPERTY() float Damage = 10.f;
	UPROPERTY() float RoundsPerMinute = 600.f;
	UPROPERTY() int32 Magazine = 30;
	/** -1 means unlimited. */
	UPROPERTY() int32 Reserve = 0;
	UPROPERTY() float ReloadSeconds = 2.f;
	/** Share of the reload after which the new magazine counts. Cancelling later keeps it. */
	UPROPERTY() float ReloadInsertAt = 0.65f;
	UPROPERTY() float WeakspotMultiplier = 2.f;
	UPROPERTY() float RangeMeters = 100.f;
	UPROPERTY() float SpreadHipDegrees = 1.f;
	UPROPERTY() float SpreadAimDegrees = 0.1f;
	UPROPERTY() float Knockback = 100.f;
	/** Fixed pattern in degrees per shot, so recoil can be learned. The last pitch value repeats, yaw loops. */
	UPROPERTY() TArray<float> RecoilPitch;
	UPROPERTY() TArray<float> RecoilYaw;
	UPROPERTY() float RecoilRecovery = 0.5f;
	UPROPERTY() FString Sound;

	float ShotInterval() const { return 60.f / FMath::Max(1.f, RoundsPerMinute); }

	/** Advances weapon fire timing independently of frame rate and returns how many shots are due this frame. */
	int32 ComputeDueShots(double Now, float DeltaSeconds, double& InOutNextShot, double& InOutLastShot, int32 AvailableAmmo) const
	{
		InOutNextShot = FMath::Max(InOutNextShot, Now - static_cast<double>(DeltaSeconds));
		int32 Fired = 0;
		const double Interval = static_cast<double>(ShotInterval());
		while (InOutNextShot <= Now && Fired < AvailableAmmo)
		{
			InOutLastShot = InOutNextShot;
			InOutNextShot += Interval;
			Fired++;
			if (!Automatic)
			{
				break;
			}
		}
		return Fired;
	}
};

/** What you look through when aiming. Sway is how far the aim drifts, so a better sight is calmer, not luckier. */
USTRUCT()
struct FOutpostSightDef
{
	GENERATED_BODY()

	UPROPERTY() FString Id;
	UPROPERTY() FString Name;
	/** none, dot or scope */
	UPROPERTY() FString Picture;
	UPROPERTY() float Magnification = 1.f;
	UPROPERTY() float SwayDegrees = 0.f;
};

USTRUCT()
struct FOutpostEnemyDef
{
	GENERATED_BODY()

	UPROPERTY() FString Id;
	UPROPERTY() FString Name;
	UPROPERTY() float Health = 100.f;
	UPROPERTY() float Scale = 1.f;
	UPROPERTY() float Speed = 500.f;
	UPROPERTY() float AttackDamage = 10.f;
	UPROPERTY() float AttackRange = 180.f;
	UPROPERTY() float AttackWindup = 0.5f;
	UPROPERTY() float AttackInterval = 1.f;
	UPROPERTY() TArray<float> PlateColor;
	UPROPERTY() TArray<float> FleshColor;
	UPROPERTY() float CorpseSeconds = 6.f;
};

USTRUCT()
struct FOutpostWaveDef
{
	GENERATED_BODY()

	UPROPERTY() int32 Alive = 10;
	UPROPERTY() float RespawnSeconds = 2.f;
	UPROPERTY() int32 OldEvery = 0;
};

USTRUCT()
struct FOutpostWeaponFile
{
	GENERATED_BODY()
	UPROPERTY() TArray<FOutpostWeaponDef> Weapons;
	UPROPERTY() TArray<FOutpostSightDef> Sights;
};

USTRUCT()
struct FOutpostEnemyFile
{
	GENERATED_BODY()
	UPROPERTY() TArray<FOutpostEnemyDef> Enemies;
	UPROPERTY() FOutpostWaveDef Wave;
};

/** Loads all game values from text files, on server and client. */
UCLASS()
class UOutpostData : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	static const UOutpostData* Find(const UObject* WorldContext);
	static const UOutpostData& Get(const UObject* WorldContext);

	const TArray<FOutpostWeaponDef>& Weapons() const { return WeaponFile.Weapons; }
	const TArray<FOutpostSightDef>& Sights() const { return WeaponFile.Sights; }
	const TArray<FOutpostEnemyDef>& Enemies() const { return EnemyFile.Enemies; }
	const FOutpostWaveDef& Wave() const { return EnemyFile.Wave; }

private:
	UPROPERTY() FOutpostWeaponFile WeaponFile;
	UPROPERTY() FOutpostEnemyFile EnemyFile;
};
