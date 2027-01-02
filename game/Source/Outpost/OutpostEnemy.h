#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "OutpostData.h"
#include "OutpostEnemyRules.h"
#include "OutpostEnemy.generated.h"

class AOutpostCharacter;
class AOutpostPlayerState;
class UCapsuleComponent;
class UOutpostBossComponent;
class UOutpostEnemyAnimInstance;
class UPointLightComponent;
class USkeletalMesh;
class USkeletalMeshComponent;

/** Server-authoritative lifecycle state for BroodEgg02 clusters (replicated to all clients & late joiners). */
UENUM()
enum class EOutpostEggState : uint8
{
	Whole = 0,
	Pulsing = 1,
	Open = 2,
	Broken = 3
};

USTRUCT()
struct FOutpostEnemyState
{
	GENERATED_BODY()

	/** Goes up with every respawn, so clients can tell a new enemy from the old body. */
	UPROPERTY() uint8 Generation = 0;
	/** Goes up whenever a returning enemy completes its reset/heal so clients restore parts and predicted health. */
	UPROPERTY() uint8 HealRevision = 0;
	UPROPERTY() uint8 DefIndex = 0;
	/** Replicated visual morph/dye variant index (e.g. Runner02: 0=Chalk, 1=Reed, 2=Flint) — identical on all clients! */
	UPROPERTY() uint8 VisualVariantIndex = 0;
	/** Server-authoritative brood egg state (Whole -> Pulsing -> Open / Broken). */
	UPROPERTY() EOutpostEggState EggState = EOutpostEggState::Whole;
	/** Shared server clock timestamp when a brood egg will hatch (drives pulsing speed across server & clients). */
	UPROPERTY() double EggHatchServerTime = -1.0;
	/** Shared server clock timestamp when a brood egg entered Open or Broken (drives synchronized fade-out). */
	UPROPERTY() double EggTerminalServerTime = -1.0;
	UPROPERTY() bool bDead = true;
	/** True once a fallen body has been dismembered (cannot be revived by a Shepherd). */
	UPROPERTY() bool bDismembered = false;
	UPROPERTY() bool bInvulnerable = false;
	UPROPERTY() bool bAwake = false;
	/** True while a cover-using Shooter is crouched/waiting in cover (replicated so clients play AS_Shooter02_Cover). */
	UPROPERTY() bool bInCover = false;
	/** True during the initial 32-frame Hatch stand-up clip (vulnerable to shots, does not move or attack yet). */
	UPROPERTY() bool bHatching = false;
	UPROPERTY() float Health = 0.f;
	/** Replicated max-health override so clients (HUD boss bars, prediction) always match server scaling (Finding 8). */
	UPROPERTY() float MaxHealthOverride = 0.f;
	/** Optional replicated scale override for placeholder miniboss/boss enemies (<= 0 uses Def().Scale). */
	UPROPERTY() float ScaleOverride = 0.f;
	/** One bit per part that has been shot off. */
	UPROPERTY() uint16 BrokenParts = 0;
	UPROPERTY() FVector_NetQuantizeNormal LastHitDirection = FVector::ForwardVector;
	/** Non-null on a Shepherd while channeling a golden revival beam onto a fallen ally. */
	UPROPERTY() TObjectPtr<AOutpostEnemy> ReviveTarget = nullptr;
	/** Replicated elite trait bitmask (bit 0=BackShield, bit 1=HighPitchTelegraph, bit 2=FastRevive, bit 3=MultiFlee). */
	UPROPERTY() uint8 EliteFlags = 0;
};

/** Data-driven elite combat traits configured from quests.json (e.g. N39 Known Offenders). */
struct FOutpostEnemyEliteTraits
{
	/** Reduces damage from shots striking the enemy's back (e.g. Old Tin carrying a church shield). */
	bool bHasBackShield = false;
	/** Plays a distinct high-pitched warning tone before every attack (e.g. The Choirboy). */
	bool bHighPitchAttackTelegraph = false;
	/** Faster shepherd revival channel time in seconds (<= 0 uses enemies.json default; e.g. Mother's Help). */
	float OverrideReviveSeconds = 0.f;
	/** Shorter shepherd revival cooldown in seconds (<= 0 uses enemies.json default). */
	float OverrideReviveCooldown = 0.f;
	/** Number of threshold flees before the enemy can finally fall (e.g. Nine Lives = 3). */
	int32 MaxFleeCount = 0;

	bool HasAnyTrait() const
	{
		return bHasBackShield || bHighPitchAttackTelegraph
			|| OverrideReviveSeconds > 0.f || OverrideReviveCooldown > 0.f || MaxFleeCount > 0;
	}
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
	void SetQuestEnemyTag(FName InTag);
	void SetSoulValue(int32 InSoulValue) { SoulValue = FMath::Max(0, InSoulValue); }
	void SetSuppressLootAndSoul(bool bSuppress) { bSuppressLootAndSoul = bSuppress; }
	void ApplyEliteTraits(const FOutpostEnemyEliteTraits& InTraits);
	void SetWaveGoal(const FVector& InWaveGoal) { WaveGoal = InWaveGoal; bHasWaveGoal = true; }
	void ApplyStatOverrides(float InHealth, float InScale, float InSpeed, float InAttackDamage, float InAttackRange);
	void RecordDamageContributor(AOutpostCharacter* Contributor);
	/** True when Player has already dealt accepted damage to this enemy (used by D12 Watchbill target guard). */
	bool HasDamageContributionFrom(const AOutpostCharacter* Player) const;
	/** Acknowledges a wave stuck rescue (resets stuck counter and tracks rescue attempts). */
	void AcknowledgeStuckRescue();
	/** Clears stuck counters and path after quest relocation without incrementing WaveRescueAttempts. */
	void ResetStuckTrackingAfterRelocation();
	/** Silently removes a permanently stuck wave enemy (counts as cleared for the wave, grants no soul/loot/kill). */
	void SilentDespawnStuckWaveEnemy();
	/** Returns true when this hit killed it. Only accepted damage on non-invulnerable enemies counts for combat/soul/loot. */
	bool ApplyHit(int32 Part, float Damage, const FVector& Direction, float Knockback, APawn* Attacker = nullptr, int64 WeaponInstanceId = 0);
	/** Server: hit dealt by a friendly patrol NPC (never steals quest/soul credit if no player contributed). */
	bool ApplyNpcHit(float Damage, const FVector& Direction, float Knockback);
	/** Server: applies damage to a fallen corpse (called by ServerShoot); dismembers once DismemberDamage is reached. */
	bool ApplyCorpseDamage(int32 Part, float Damage, const FVector& Direction);
	/** Server: convenience overload applying corpse damage to BodyPart. */
	bool ApplyCorpseDamage(float Damage, const FVector& Direction) { return ApplyCorpseDamage(BodyPart, Damage, Direction); }
	/** Server: immediately dismembers a fallen body so no Shepherd can ever revive it. */
	bool DismemberCorpse(const FVector& Direction = FVector::UpVector);
	/** Server: revives this fallen, non-dismembered enemy when channeled by a Shepherd with an intact capsule. */
	bool ReviveFromShepherd(AOutpostEnemy* Shepherd, float HealthFraction = OutpostEnemyRules::DefaultReviveHealthFraction);
	bool IsReusable() const;

	// Everywhere
	bool IsAlive() const;
	bool IsStateDead() const { return State.bDead; }
	bool IsDismembered() const { return State.bDismembered; }
	bool CanBeDismembered() const { return State.bDead && !State.bDismembered; }
	bool IsReviveCapsuleIntact() const;
	bool CanReviveNow() const;
	bool CanBeRevived() const;
	bool IsChannelingRevive() const { return !State.bDead && State.ReviveTarget != nullptr; }
	AOutpostEnemy* GetReviveTarget() const { return State.ReviveTarget.Get(); }
	int32 GetReviveCount() const { return ReviveCount; }
	bool IsInCover() const { return State.bInCover || ShooterPhase == EShooterPhase::InCoverWait; }
	bool IsHatching() const { return State.bHatching && !State.bDead; }
	double GetHatchEndServerTime() const { return HatchEndServerTime; }
	void TickHatchStateForTest(double SimulatedNow);
	bool IsBroodEgg() const { return Def().Role.Equals(TEXT("boss_egg"), ESearchCase::IgnoreCase); }
	bool IsRangeTarget() const { return Def().Role.Equals(TEXT("range_target"), ESearchCase::IgnoreCase); }
	bool IsRangeTargetUsingRealStaticMesh() const { return bRangeTargetUsingRealStaticMesh; }
	UStaticMeshComponent* GetRangeTargetStaticMesh() const { return RangeTargetStaticMesh.Get(); }
	bool IsLootAndSoulSuppressed() const { return bSuppressLootAndSoul || IsRangeTarget(); }
	bool HasBackShield() const { return EliteTraits.bHasBackShield || (State.EliteFlags & 0x01u) != 0; }
	bool WasLastShotBlockedByBackShield() const { return bLastShotBlockedByBackShield; }
	bool HasHighPitchAttackTelegraph() const { return EliteTraits.bHighPitchAttackTelegraph || (State.EliteFlags & 0x02u) != 0; }
	int32 GetHighPitchTelegraphCount() const { return HighPitchTelegraphCount; }
	float GetEffectiveReviveSeconds() const { return EliteTraits.OverrideReviveSeconds > 0.f ? EliteTraits.OverrideReviveSeconds : Def().ReviveSeconds; }
	float GetEffectiveReviveCooldown() const { return EliteTraits.OverrideReviveCooldown > 0.f ? EliteTraits.OverrideReviveCooldown : Def().ReviveCooldown; }
	int32 GetMaxFleeCount() const { return EliteTraits.MaxFleeCount; }
	int32 GetFleeCount() const { return FleeCount; }
	bool IsFleeing() const;
	bool HasFleeGoal() const { return bHasFleeGoal; }
	FVector GetFleeGoalLocation() const { return FleeGoalLocation; }
	uint8 GetReplicatedEliteFlags() const { return State.EliteFlags; }
	/** Clears expired Nine-Lives flee invulnerability window immediately (also called each Tick). */
	void UpdateFleeState(double Now);
	FVector PickReachableFleeGoal(const FVector& ThreatLocation) const;
	void UpdateRangeTargetVisuals();
	void ApplyEliteBackShieldVisual();
	EOutpostEggState GetEggState() const { return State.EggState; }
	double GetEggHatchServerTime() const { return State.EggHatchServerTime; }
	double GetEggTerminalServerTime() const { return State.EggTerminalServerTime; }
	UCapsuleComponent* GetEggWeakspotZone() const { return EggWeakspotZone.Get(); }
	UStaticMeshComponent* GetEggStaticMesh() const { return EggStaticMesh.Get(); }
	float GetEggCurrentFadeScale() const { return LastEggFadeScale; }
	float GetEggCurrentPulseEmission() const { return LastEggEmission; }
	const FOutpostEnemyState& GetEnemyState() const { return State; }
	/** Server: initializes brood egg Whole state and replicated hatch timestamp. */
	void ConfigureEggLifecycleOnServer(double InHatchServerTime);
	/** Server: transitions an intact egg into Pulsing during its pre-hatch danger window. */
	void SetEggPulsingOnServer();
	/** Server: transitions a hatched egg into collision-free Open remains (fades out instead of instant deletion). */
	void TransitionEggToOpenOnServer(double ServerNow);
	/** Updates static egg mesh, pulse scale/emission, pulsing weakspot collider and terminal fade-out. */
	void UpdateEggVisuals(double ServerNowOverride = -1.0);
	/** Test helper: simulates a late-joining client receiving a replicated brood egg state snapshot. */
	void ApplyReplicatedEggStateForLateJoinerForTest(const FOutpostEnemyState& ServerSnapshot, double SimulatedServerNow);
	FVector ComputeMuzzleWorldLocation() const;
	void PlayShooterMuzzleEffects();
	void PlaySpitterMuzzleEffects();
	int32 GetShotsFromCurrentCover() const { return ShotsFromCurrentCover; }
	int32 GetRepositionCount() const { return RepositionCount; }
	FVector GetCurrentCoverSpot() const { return CurrentCoverSpot; }
	bool IsAwake() const { return !State.bDead && State.bAwake; }
	bool IsInvulnerable() const { return State.bInvulnerable; }
	bool WasKilledByNpcOnly() const { return bLastHitByNpc && QuestDamageContributors.IsEmpty() && DamageByPlayerAndWeapon.IsEmpty(); }
	bool IsProtectedQuestEnemy() const;
	FName GetQuestEnemyTag() const { return QuestEnemyTag; }
	int32 GetSoulValue() const { return SoulValue > 0 ? SoulValue : (25 + static_cast<int32>(State.DefIndex) * 15); }
	float GetHealth() const { return State.Health; }
	float GetMaxHealth() const { return State.MaxHealthOverride > 0.f ? State.MaxHealthOverride : (OverrideMaxHealth > 0.f ? OverrideMaxHealth : Def().Health); }
	float GetHealthFraction() const { return GetMaxHealth() > 0.f ? FMath::Clamp(State.Health / GetMaxHealth(), 0.f, 1.f) : 0.f; }
	float GetEffectiveScale() const { return State.ScaleOverride > 0.f ? State.ScaleOverride : Def().Scale; }
	float GetEffectiveSpeed() const { return OverrideSpeed > 0.f ? OverrideSpeed : Def().Speed; }
	float GetEffectiveAttackDamage() const { return OverrideAttackDamage > 0.f ? OverrideAttackDamage : Def().AttackDamage; }
	float GetEffectiveAttackRange() const { return OverrideAttackRange > 0.f ? OverrideAttackRange : Def().AttackRange; }
	EOutpostEnemyBrainState GetBrainState() const { return BrainState; }
	const AOutpostCharacter* GetClaimedTarget() const { return ClaimedTarget.Get(); }
	int32 GetStuckResetCount() const { return StuckResetCount; }
	void SetStuckResetCountForTest(int32 Count) { StuckResetCount = FMath::Max(0, Count); }
	int32 GetWaveRescueAttempts() const { return WaveRescueAttempts; }
	FName GetLastKillingWeaponDefId() const { return LastKillingWeaponDefId; }
	bool HasAttackLineOfSight(const AOutpostCharacter* Target) const;
	const FOutpostEnemyDef& Def() const;
	int32 FindPart(const UPrimitiveComponent* Component) const;
	bool IsWeakspot(int32 Part) const;
	bool IsAccessoryIntact() const;
	bool HasDataAttacks() const;
	UOutpostBossComponent* GetBossComponent() const { return Boss.Get(); }
	bool IsBoss() const;
	const TArray<TObjectPtr<UStaticMeshComponent>>& GetBossPartMeshes() const { return PartMeshes; }
	USceneComponent* GetBossVisualRoot() const { return Visual.Get(); }
	void SetBossPartHome(int32 PartIndex, const FTransform& Transform);
	void BossFollowNavPathTo(const FVector& Goal, double Now);
	void ApplyBossScaledMaxHealth(float NewMaxHealth, float NewCurrentHealth);
	void ApplyBossEncounterReset(const FVector& ResetLocation);
	/** Server: completes deferred Brood Mother death exactly upon ceiling-fall floor impact (Finding 7). */
	void CompleteDeferredBossDeath();
	/** Headless/playthrough helper (A4): advances an active Brood Mother CeilingFall step when world ticks are not driven. */
	bool StepFallingBossIfNeeded(float DeltaSeconds);
	/**
	 * Server hit-zone plausibility check for Programmierung / OutpostCharacter::ServerShoot (Finding 5):
	 * verifies ReportedPart is valid & still attached, ImpactPoint lies near that zone, and WorldStatic LOS is clear.
	 */
	bool ValidateReportedShotHit(const FVector& ShotOrigin, const FVector& ImpactPoint, int32 ReportedPart, float WeaponRangeCm, float LagSlackCm = 65.f) const;
	/** Auftrag I6b: true when Player is standing, alive, not a Rescue Drone, not downed, and not dialog-protected. */
	static bool IsTargetableCombatPlayer(const AOutpostCharacter* Player);
	/** Auftrag I6b: true when Actor must be completely ignored by all enemies & bosses (e.g. Rescue Drone or non-combat actor). */
	static bool IsActorIgnoredByEnemies(const AActor* Actor);
	static constexpr int32 NumParts() { return PartCount; }
	static constexpr int32 GetAccessoryPartIndex() { return AccessoryPart; }
	uint32 GetLastTriggeredAttackId() const { return LastTriggeredAttackId; }
	uint8 GetGeneration() const { return State.Generation; }
	uint16 GetBrokenPartsMask() const { return State.BrokenParts; }
	bool IsUsingRealModel() const { return bUsingRealModel; }
	uint8 GetVisualVariantIndex() const { return State.VisualVariantIndex; }
	const FOutpostEnemyMorphVariantDef* GetActiveMorphVariant() const { return Def().Model.FindMorphVariant(State.VisualVariantIndex); }
	/** Test helper: forces a specific replicated visual variant (0=Chalk, 1=Reed, 2=Flint) without changing stats or hit zones. */
	void SetVisualVariantForTest(uint8 InVariantIndex);
	USkeletalMeshComponent* GetRealMesh() const { return RealMesh.Get(); }
	UOutpostEnemyAnimInstance* GetEnemyAnimInstance() const;
	/** C9: Resolves the data-driven attack clip (Spit whenever Model.AnimSpit is set, else AttackLunge). */
	uint8 ResolveDataAttackActionClipRaw() const;
	/** C9: Client/ListenServer notification invoked when an attack announcement arrives via OutpostAttackSubsystem. */
	void NotifyClientDataAttackStarted();
	UCapsuleComponent* GetBoneHitZone(int32 Part) const { return BoneHitZones.IsValidIndex(Part) ? BoneHitZones[Part].Get() : nullptr; }
	UPointLightComponent* GetCapsulePointLight() const { return CapsulePointLight.Get(); }
	bool IsRealPartBrokenOrHidden(int32 Part) const;
	/** Test helper: enables bone hit-zone colliders without requiring imported .uasset files on disk. */
	void ActivateBoneHitZonesForTest();
	/** Immediate reaction on the shooter's screen. Returns true when the shot should count as a kill there. */
	bool ShowHit(int32 Part, const FVector& Point, const FVector& Direction, float Damage);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastHit(uint8 Part, FVector_NetQuantize Point, FVector_NetQuantizeNormal Direction, APawn* Shooter);

	/** The attacked player decides on their own screen whether the bite lands. */
	UFUNCTION(NetMulticast, Reliable)
	void MulticastAttack(AOutpostCharacter* Target);

	/** Broadcasts an elite attack telegraph cue (e.g. The Choirboy's high note) so every connected player hears it. */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlayTelegraphCue(FName CueId, FVector_NetQuantize Location);

	static constexpr int32 BodyPart = 0;
	static constexpr int32 HeadPart = 1;
	static constexpr int32 FirstPlate = 2;
	static constexpr int32 FirstLeg = 5;
	static constexpr int32 AccessoryPart = 9;
	static constexpr int32 GearPart = 10;
	static constexpr int32 RearLegLeftPart = 11;
	static constexpr int32 RearLegRightPart = 12;
	static constexpr int32 PartCount = 13;

	/** Server: when the last bite was due, to check what clients report. */
	double LastBiteTime = -100.0;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	struct FPart
	{
		TObjectPtr<UStaticMeshComponent> Mesh;
		FTransform Home;
		FTransform CurrentHome;
	};

	enum class EShooterPhase : uint8
	{
		SeekingCover,
		InCoverWait,
		PeekingToFire,
		Repositioning,
	};

	void BuildParts();
	void ResetParts();
	void ConfigureVisualSilhouette();
	void ConfigureRealModelOrFallback();
	void ApplyVisualMorphVariant();
	void SetPlaceholderVisualVisible(bool bVisible);
	void BindBoneHitZones(bool bAttachToRealMesh);
	void SyncBrokenPartsOnRealModel(uint16 NewlyBrokenMask, const FVector& Direction);
	void ThrowPart(int32 Part, const FVector& Direction, float Speed);
	void ThrowRealPart(int32 Part, const FVector& Direction, float Speed);
	void BurstAllRemainingDebrisOnDeath(const FVector& Direction);
	bool IsLegPart(int32 Part) const;
	bool IsBreakablePart(int32 Part) const;
	void InitPartHealthFromDef();
	void SetClaimedTarget(AOutpostCharacter* NewTarget);
	void ResetProgressTracker();
	void Think(float DeltaSeconds);
	const FOutpostAttackDef* SelectReadyDataAttack(float TargetDistance, bool bHasLos) const;
	uint32 TriggerDataAttack(const FOutpostAttackDef& AttackDef, AOutpostCharacter* Target, double Now);
	void ThinkDataDrivenRanged(AOutpostCharacter* Target, float Distance, const FVector& Forward, bool bHasLos, bool bHasAttackSlot, double Now, float DeltaSeconds);
	bool ThinkShepherd(AOutpostCharacter* Target, float Distance, const FVector& Forward, bool bHasLos, bool bHasAttackSlot, double Now, float DeltaSeconds);
	void CancelReviveChannel();
	bool IsActivelyBeingRevived() const;
	void UpdateShepherdBeamVisual(double Now);
	void UpdateCapsulePointLight();
	void UpdateDistanceBasedSkeletalLod(double Now);
	void SetShooterPhase(EShooterPhase NewPhase, double Now);
	void GetAttackRangeBounds(float& OutMinRange, float& OutMaxRange) const;
	void ThinkShooter(AOutpostCharacter* Target, float Distance, const FVector& Forward, bool bHasLos, bool bHasAttackSlot, double Now, float DeltaSeconds);
	bool FindBestCoverSpot(const AOutpostCharacter* Target, bool bForceRelocate, FVector& OutCoverPos, FVector& OutPeekPos) const;
	FVector ComputeFlankGoal(const FVector& TargetLocation) const;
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

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> ReviveBeamMesh;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> ReviveHoseMesh;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> CapsulePointLight;

	UPROPERTY()
	TObjectPtr<UOutpostBossComponent> Boss;

	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> RealMesh;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> EggStaticMesh;

	UPROPERTY()
	TObjectPtr<UCapsuleComponent> EggWeakspotZone;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> RangeTargetStaticMesh;
	bool bRangeTargetUsingRealStaticMesh = false;

	UPROPERTY()
	TArray<TObjectPtr<UCapsuleComponent>> BoneHitZones;

	EOutpostEggState LastAppliedEggVisualState = EOutpostEggState::Whole;
	bool bEggVisualInitialized = false;
	bool bEggUsingRealStaticMesh = false;
	float LastEggFadeScale = 1.f;
	float LastEggEmission = 1.6f;

	bool bUsingRealModel = false;
	bool bUsedFallbackRealMesh = false;
	bool bHasCachedMuzzleBoneOffset = false;
	FVector CachedMuzzleBoneLocalOffset = FVector::ZeroVector;
	bool bSyntheticBoneZonesActive = false;
	FString LoadedRealMeshPath;
	uint16 RealHiddenPartsMask = 0;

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
	double HatchEndServerTime = -1.0;
	double NextAttack = 0.0;
	double StaggeredUntil = 0.0;
	uint32 LastTriggeredAttackId = 0;
	float CorpseDamageTaken = 0.f;
	TWeakObjectPtr<AOutpostEnemy> ActiveReviver;
	int32 ReviveCount = 0;
	double ReviveCompleteTime = -1.0;
	double NextReviveTime = 0.0;
	EShooterPhase ShooterPhase = EShooterPhase::SeekingCover;
	double ShooterPhaseEnteredTime = 0.0;
	double PendingMuzzleShotTime = -1.0;
	double NextLodCheckTime = 0.0;
	int32 LastForcedLodArg = -1;
	double NextCoverSearchTime = 0.0;
	FVector CurrentCoverSpot = FVector::ZeroVector;
	FVector CurrentPeekSpot = FVector::ZeroVector;
	FVector LastCoverSpot = FVector::ZeroVector;
	bool bHasCoverSpot = false;
	int32 ShotsFromCurrentCover = 0;
	int32 RepositionCount = 0;
	double CoverWaitUntil = 0.0;
	TWeakObjectPtr<AOutpostCharacter> CachedNearestPlayer;
	TWeakObjectPtr<AOutpostCharacter> CachedNoticedTarget;
	double NextTargetScanTime = 0.0;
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
	bool bSuppressLootAndSoul = false;
	FOutpostEnemyEliteTraits EliteTraits;
	bool bLastShotBlockedByBackShield = false;
	int32 HighPitchTelegraphCount = 0;
	int32 FleeCount = 0;
	double FleeUntilTime = -100.0;
	double FleeInvulnUntilTime = -100.0;
	FVector FleeGoalLocation = FVector::ZeroVector;
	bool bHasFleeGoal = false;
	bool bLastHitByNpc = false;
	bool bHasWaveGoal = false;
	FVector WaveGoal = FVector::ZeroVector;
	float OverrideMaxHealth = 0.f;
	float OverrideSpeed = 0.f;
	float OverrideAttackDamage = 0.f;
	float OverrideAttackRange = 0.f;
	TArray<TWeakObjectPtr<AOutpostCharacter>> QuestDamageContributors;
};
