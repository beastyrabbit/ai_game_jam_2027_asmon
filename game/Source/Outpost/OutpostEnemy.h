#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "OutpostData.h"
#include "OutpostEnemyRules.h"
#include "OutpostEnemy.generated.h"

class AOutpostCharacter;
class AOutpostPlayerState;

USTRUCT()
struct FOutpostEnemyState
{
	GENERATED_BODY()

	/** Goes up with every respawn, so clients can tell a new enemy from the old body. */
	UPROPERTY() uint8 Generation = 0;
	/** Goes up whenever a returning enemy completes its reset/heal so clients restore parts and predicted health. */
	UPROPERTY() uint8 HealRevision = 0;
	UPROPERTY() uint8 DefIndex = 0;
	UPROPERTY() bool bDead = true;
	UPROPERTY() bool bInvulnerable = false;
	UPROPERTY() bool bAwake = false;
	UPROPERTY() float Health = 0.f;
	/** Optional replicated scale override for placeholder miniboss/boss enemies (<= 0 uses Def().Scale). */
	UPROPERTY() float ScaleOverride = 0.f;
	/** One bit per part that has been shot off. */
	UPROPERTY() uint16 BrokenParts = 0;
	UPROPERTY() FVector_NetQuantizeNormal LastHitDirection = FVector::ForwardVector;
};

/** A creature that runs at the nearest player. Values come from enemies.json. */
UCLASS()
class AOutpostEnemy : public ACharacter
{
	GENERATED_BODY()

public:
	AOutpostEnemy();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

	// Server
	void Activate(int32 DefIndex, const FVector& Location);
	void SetHomeLocation(const FVector& InHomeLocation);
	void SetQuestEnemyTag(FName InTag) { QuestEnemyTag = InTag; }
	void SetSoulValue(int32 InSoulValue) { SoulValue = FMath::Max(0, InSoulValue); }
	void SetWaveGoal(const FVector& InWaveGoal) { WaveGoal = InWaveGoal; bHasWaveGoal = true; }
	void ApplyStatOverrides(float InHealth, float InScale, float InSpeed, float InAttackDamage, float InAttackRange);
	void RecordDamageContributor(AOutpostCharacter* Contributor);
	/** Acknowledges a wave stuck rescue (resets stuck counter and tracks rescue attempts). */
	void AcknowledgeStuckRescue();
	/** Silently removes a permanently stuck wave enemy (counts as cleared for the wave, grants no soul/loot/kill). */
	void SilentDespawnStuckWaveEnemy();
	/** Returns true when this hit killed it. Only accepted damage on non-invulnerable enemies counts for combat/soul/loot. */
	bool ApplyHit(int32 Part, float Damage, const FVector& Direction, float Knockback, APawn* Attacker = nullptr, int64 WeaponInstanceId = 0);
	/** Server: hit dealt by a friendly patrol NPC (never steals quest/soul credit if no player contributed). */
	bool ApplyNpcHit(float Damage, const FVector& Direction, float Knockback);
	bool IsReusable() const;

	// Everywhere
	bool IsAlive() const { return !State.bDead; }
	bool IsAwake() const { return !State.bDead && State.bAwake; }
	bool IsInvulnerable() const { return State.bInvulnerable; }
	bool WasKilledByNpcOnly() const { return bLastHitByNpc && QuestDamageContributors.IsEmpty() && DamageByPlayerAndWeapon.IsEmpty(); }
	bool IsProtectedQuestEnemy() const;
	FName GetQuestEnemyTag() const { return QuestEnemyTag; }
	int32 GetSoulValue() const { return SoulValue > 0 ? SoulValue : (25 + static_cast<int32>(State.DefIndex) * 15); }
	float GetHealth() const { return State.Health; }
	float GetMaxHealth() const { return OverrideMaxHealth > 0.f ? OverrideMaxHealth : Def().Health; }
	float GetHealthFraction() const { return GetMaxHealth() > 0.f ? FMath::Clamp(State.Health / GetMaxHealth(), 0.f, 1.f) : 0.f; }
	float GetEffectiveScale() const { return State.ScaleOverride > 0.f ? State.ScaleOverride : Def().Scale; }
	float GetEffectiveSpeed() const { return OverrideSpeed > 0.f ? OverrideSpeed : Def().Speed; }
	float GetEffectiveAttackDamage() const { return OverrideAttackDamage > 0.f ? OverrideAttackDamage : Def().AttackDamage; }
	float GetEffectiveAttackRange() const { return OverrideAttackRange > 0.f ? OverrideAttackRange : Def().AttackRange; }
	EOutpostEnemyBrainState GetBrainState() const { return BrainState; }
	const AOutpostCharacter* GetClaimedTarget() const { return ClaimedTarget.Get(); }
	int32 GetStuckResetCount() const { return StuckResetCount; }
	int32 GetWaveRescueAttempts() const { return WaveRescueAttempts; }
	FName GetLastKillingWeaponDefId() const { return LastKillingWeaponDefId; }
	bool HasAttackLineOfSight(const AOutpostCharacter* Target) const;
	const FOutpostEnemyDef& Def() const;
	/** Corpse dismemberment hooks (implemented in jam/gegner Part 2 for Shepherd/dismemberment). */
	bool CanBeDismembered() const { return false; }
	void ApplyCorpseDamage(int32 /*Part*/, float /*Damage*/, const FVector& /*Direction*/) {}
	int32 FindPart(const UPrimitiveComponent* Component) const;
	bool IsWeakspot(int32 Part) const { return Part == HeadPart; }
	static constexpr int32 NumParts() { return PartCount; }
	uint8 GetGeneration() const { return State.Generation; }
	/** Immediate reaction on the shooter's screen. Returns true when the shot should count as a kill there. */
	bool ShowHit(int32 Part, const FVector& Point, const FVector& Direction, float Damage);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastHit(uint8 Part, FVector_NetQuantize Point, FVector_NetQuantizeNormal Direction, APawn* Shooter);

	/** The attacked player decides on their own screen whether the bite lands. */
	UFUNCTION(NetMulticast, Reliable)
	void MulticastAttack(AOutpostCharacter* Target);

	/** Server: when the last bite was due, to check what clients report. */
	double LastBiteTime = -100.0;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	static constexpr int32 BodyPart = 0;
	static constexpr int32 HeadPart = 1;
	static constexpr int32 FirstPlate = 2;
	static constexpr int32 FirstLeg = 5;
	static constexpr int32 PartCount = 9;

	struct FPart
	{
		TObjectPtr<UStaticMeshComponent> Mesh;
		FTransform Home;
	};

	void BuildParts();
	void ResetParts();
	void ThrowPart(int32 Part, const FVector& Direction, float Speed);
	void SetClaimedTarget(AOutpostCharacter* NewTarget);
	void ResetProgressTracker();
	void Think(float DeltaSeconds);
	void EnterSleeping(double Now);
	void EnterReturning(double Now);
	void FinishReturning();
	void SetAwakeReplicated(bool bNewAwake);
	void TeleportToSafeHome();
	void FollowNavPathTo(const FVector& Goal, double Now);
	void RecoverFromStuck(const FVector& Goal, double Now);
	FLinearColor Color(const TArray<float>& Rgb) const;

	UFUNCTION()
	void OnRep_State(const FOutpostEnemyState& Old);

	UPROPERTY(ReplicatedUsing = OnRep_State)
	FOutpostEnemyState State;

	UPROPERTY()
	TObjectPtr<USceneComponent> Visual;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> PartMeshes;

	TArray<FPart> Parts;
	float PartHealth[PartCount] = {};
	/** Accepted server damage per contributing PlayerState and WeaponInstanceId (cleared on Activate & FinishReturning). */
	TMap<TWeakObjectPtr<AOutpostPlayerState>, TMap<int64, float>> DamageByPlayerAndWeapon;
	float PredictedHealth = 0.f;
	FVector Flinch = FVector::ZeroVector;
	float Windup = 0.f;
	float WindupLength = 0.f;
	float RunPhase = 0.f;
	double DeadSince = -100.0;
	double NextAttack = 0.0;
	double StaggeredUntil = 0.0;
	FTimerHandle PendingBiteTimer;

	// Server AI navigation and state
	EOutpostEnemyBrainState BrainState = EOutpostEnemyBrainState::Chasing;
	bool bAlerted = false;
	FVector HomeLocation = FVector::ZeroVector;
	TWeakObjectPtr<AOutpostCharacter> ClaimedTarget;
	TArray<FVector> PathPoints;
	int32 PathIndex = 0;
	FVector LastPathGoal = FVector::ZeroVector;
	double LastPathAttemptTime = -1.0;
	double NextPathUpdateTime = 0.0;
	bool bLastPathFailed = false;
	int32 ConsecutivePathFailures = 0;
	double NextWakeCheckTime = 0.0;
	double ReturnStartedTime = -1.0;
	FVector ProgressTrackedGoal = FVector::ZeroVector;
	float ProgressBestRemainingCm = TNumericLimits<float>::Max();
	double LastProgressTime = -1.0;
	int32 ConsecutiveStuckResets = 0;
	int32 StuckResetCount = 0;
	int32 WaveRescueAttempts = 0;

	// Quest & wave hooks (server-authoritative)
	FName QuestEnemyTag = NAME_None;
	FName LastKillingWeaponDefId = NAME_None;
	int32 SoulValue = 0;
	bool bLastHitByNpc = false;
	bool bHasWaveGoal = false;
	FVector WaveGoal = FVector::ZeroVector;
	float OverrideMaxHealth = 0.f;
	float OverrideSpeed = 0.f;
	float OverrideAttackDamage = 0.f;
	float OverrideAttackRange = 0.f;
	TArray<TWeakObjectPtr<AOutpostCharacter>> QuestDamageContributors;
};
