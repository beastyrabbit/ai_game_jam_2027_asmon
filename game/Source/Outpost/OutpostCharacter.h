#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Character.h"
#include "OutpostData.h"
#include "OutpostDeathUi.h"
#include "OutpostItems.h"
#include "OutpostRescue.h"
#include "OutpostCharacter.generated.h"

class AOutpostEnemy;
class UAnimSequence;
class UCameraComponent;
class UMaterialInstanceDynamic;
class UOutpostInventoryComponent;
class UOutpostMovement;
class UPointLightComponent;
class USkeletalMeshComponent;
class USpringArmComponent;

/** What the body shows, also on other players' screens. */
UENUM()
enum class EOutpostAction : uint8 { None, Roll, Slide };

UENUM()
enum class EOutpostHitMark : uint8 { None, Hit, Weakspot, Kill };

/** Server-side decision for a shot RPC relative to weapon-swap sequence and cooldown. */
UENUM()
enum class EOutpostSwapShotDecision : uint8 { AllowNow, BufferUntilReady, Reject };

/** The player: camera, weapon handling and health. Shots are shown at once and checked by the server. */
UCLASS()
class AOutpostCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AOutpostCharacter(const FObjectInitializer& Initializer);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
	virtual void Jump() override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void UnPossessed() override;
	virtual void OnRep_Controller() override;
	virtual void OnRep_PlayerState() override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, class AController* EventInstigator, AActor* DamageCauser) override;

	bool IsAlive() const { return Health > 0.f && !IsDowned(); }
	bool IsDowned() const { return RescueRepState.Phase == EOutpostDeathUiPhase::Downed || RescueRepState.Phase == EOutpostDeathUiPhase::DroneFlight || RescueRepState.Phase == EOutpostDeathUiPhase::SerumInject; }
	bool IsSpawnProtected() const;
	/** True while the player is inside a safe-zone conversation scene (cannot take damage). */
	bool IsConversationProtected() const { return bConversationProtected; }
	/** True when protected from ALL damage paths (spawn/revive protection OR safe-zone conversation). */
	bool IsDamageProtected() const { return IsSpawnProtected() || bConversationProtected; }
	/** Server-authoritative toggle for safe-zone conversation damage protection (I6a). */
	void SetConversationProtected(bool bProtected);
	float GetSpawnProtectionRemaining() const;
	const FOutpostRescueRepState& GetRescueRepState() const { return RescueRepState; }
	/** Builds the FOutpostDeathUiState snapshot consumed by UOutpostDeathUiSubsystem (jam/menue ebb2ad5). */
	bool BuildDeathUiState(FOutpostDeathUiState& OutState) const;
	/** Server-only: updates replicated rescue state and updates camera/collision/tags/UI. */
	void ApplyServerRescueState(const FOutpostRescueRepState& NewState);
	/** Server-only: stands the downed character back up with HealthFraction of MaxHealth and ProtectionSeconds immunity. */
	void CompleteReviveAtLocation(
		const FVector& StandUpLocation,
		float HealthFraction,
		float ProtectionSeconds,
		bool bUsedSerum,
		const FString& RevivedByAllyName = FString());
	/** Records an incoming damage hit for the I6b death screen (fatal hit + up to 2 prior hits). */
	void RecordIncomingHit(FName AttackerTypeId, FName AttackId, float Damage);

	UFUNCTION(Server, Reliable)
	void ServerRequestSendDrone();
	UFUNCTION(Server, Unreliable)
	void ServerUpdateDroneControl(float Forward, float SteerYaw, float Vertical, bool bBoost);
	UFUNCTION(Server, Reliable)
	void ServerToggleDroneAutopilot();
	UFUNCTION(Server, Reliable)
	void ServerSetDroneSerumHold(bool bHolding);
	UFUNCTION(Server, Reliable)
	void ServerAllyReviveStep(AOutpostCharacter* DownedTarget, float DeltaSeconds);
	bool IsDodging() const;
	bool IsProne() const;
	bool IsClimbing() const;
	bool IsAiming() const;
	bool IsDodgingForAnim() const;
	bool IsFallingForAnim() const;
	bool IsSlidingForAnim() const;
	bool IsReloadingForAnim() const;
	float GetReloadShareForAnim() const;
	float GetVisualRecoilKick() const { return Kick; }
	float GetActiveRollProgress01() const;
	bool IsUsingRealCharacterModel() const { return bUsingRealCharacterModel; }
	bool HasModularArmorMeshes() const { return bHasModularArmorMeshes; }
	bool IsUsingRealWeaponModel(int32 SlotIndex) const;
	bool IsWeaponHiddenForSightView() const;
	bool CanMountNearbyLadder() const;
	bool CanShoot() const;
	/** How far away enemies notice this player, in cm. Sneaking helps until a shot gives the place away. */
	float NoticeRadius() const;
	float GetHealth() const { return Health; }
	float GetMaxHealth() const;
	int32 GetWeaponIndex() const { return WeaponIndex; }
	float GetDodgeCharge() const;
	EOutpostWeightClass GetWeightClass() const;
	int32 GetKills() const { return Kills; }
	const FOutpostWeaponDef& Weapon() const;
	/** True when the active weapon set carries a main weapon in inventory (or in the shooting range / tests without graybox). */
	bool HasEquippedMainWeapon() const;
	/** Resolves the weapon stats for slot 0 (equipped main weapon from inventory) or slot 1 (sidearm pistol). */
	const FOutpostWeaponDef& WeaponForSlot(int32 SlotIndex) const;
	/** Maps an inventory item DefId to the matching weapons.json Id (keeping assault_rifle for karabiner and gating patience). */
	static FName ResolveWeaponDefIdForInventoryItem(FName InventoryDefId, bool bSidearm, bool bPatienceUnlocked);
	int32 GetMagazine() const { return Ammo.IsValidIndex(WeaponIndex) ? Ammo[WeaponIndex].Magazine : 0; }
	int32 GetEffectiveMagazineCapacity(int32 Index) const;
	int32 GetReserve() const { return Ammo.IsValidIndex(WeaponIndex) ? Ammo[WeaponIndex].Reserve : 0; }
	bool IsReloading() const { return ReloadTime >= 0.f; }
	float GetEffectiveReloadSeconds() const;
	float ReloadShare() const { return IsReloading() ? ReloadTime / FMath::Max(0.1f, GetEffectiveReloadSeconds()) : 0.f; }
	float CurrentSpread() const;
	EOutpostHitMark GetHitMark(float& Age) const;
	float GetHurtAge() const;
	/** Returns the server-reported world position of the last damage source, or false if none/reset. */
	bool GetLastDamageOrigin(FVector& OutWorldLocation) const;
	/** Computes HUD-relative damage arc angle in degrees (0 = ahead, +90 = right, -90 = left, +/-180 = behind). */
	static float ComputeRelativeDamageAngleDegrees(const FVector& PlayerPos, float ViewYawDegrees, const FVector& SourcePos);
	float GetSensitivity() const { return Sensitivity; }
	int32 GetAttackerCount() const { return ActiveAttackerCount; }
	void AddAttacker() { ActiveAttackerCount++; }
	void RemoveAttacker() { ActiveAttackerCount = FMath::Max(0, ActiveAttackerCount - 1); }
	/** Short message after switching a setting. Empty when there is none. */
	FString GetNotice() const;
	const FOutpostSightDef& Sight() const;
	/** True when aiming in normal view should switch the camera through the mounted sight (Z2 data-driven rule). */
	bool ShouldLookThroughActiveSight() const;
	/** Pure Z2 resolver: derives sight picture, exact magnification and look-through flag from an items.json sight def. */
	static FOutpostSightDef ResolveSightForItemDef(const FOutpostItemDef* SightItemDef, const TArray<FOutpostSightDef>& BaseSights, bool& bOutLookThrough);
	/** True while the view sits at the sight of the weapon. */
	bool IsLookingThroughSight() const { return bSightUp && EyeBlend > 0.8f; }

	/** Quest/buff hooks (for Outpost.Buff.SpeakersMusic / H2b repair bonuses & Player.Weapon.Patience unlock). */
	float GetEffectiveReloadSecondsForSlot(int32 SlotIndex) const;
	void SetReloadSpeedMultiplier(float InMultiplier);
	float GetReloadSpeedMultiplier() const { return ReloadSpeedMultiplier; }
	/** Heavy-weapon handling scales from weapons.json (strictly 1.0 for normal weapons so 7f5a804 feel stays identical). */
	float GetActiveWeaponMoveSpeedScale() const;
	float GetActiveWeaponTurnSpeedScale() const;
	/** Awakened weapon soul & attachment modifiers (strictly 1.0 / 0.0 when no bonuses exist, preserving 7f5a804 base weapons). */
	float GetWeaponDamageMultiplierForSlot(int32 SlotIndex) const;
	float GetWeaponWeakspotBonusForSlot(int32 SlotIndex) const;
	float GetWeaponReloadBonusMultiplierForSlot(int32 SlotIndex) const;
	/** Quest unlock flag for Player.Weapon.Patience. */
	void SetPatienceUnlocked(bool bUnlocked);
	bool HasPatienceUnlocked() const { return bPatienceUnlocked; }
	/** Replicated ladder remount cooldown duration so client & server match (0.45s normal, 0.65s after hit). */
	void SetReplicatedLadderCooldownSeconds(float Seconds);
	float GetReplicatedLadderCooldownSeconds() const { return ReplicatedLadderCooldownSeconds; }

	/** Resolves Forward (+1/-1) and Right (+1/-1) movement axes from UOutpostInputRouter::GetCombinedMoveInput() (X=Forward, Y=Right). */
	static void ExtractMoveAxes(const FVector2f& CombinedMove, float& OutForward, float& OutRight);
	/** Computes the world-space horizontal movement vector for CombinedMove at a given controller yaw in degrees. */
	static FVector ComputeWorldMoveDirection(const FVector2f& CombinedMove, float ViewYawDegrees);

	/** Clears continuous fire, active reload and every held gameplay input (bound to UOutpostInputRouter::OnResetGameplayInput). */
	void ResetHeldInputs();

	/** Returns active story notch mark count for the equipped weapon (e.g. Patience: 7 on handover, 8 after H7 story beat). */
	int32 GetActiveWeaponStoryMarkCount() const;

	/** Seconds elapsed since the last visual shot on the active weapon (< 0 when idle). */
	float GetVisualShotElapsedSeconds() const;

	/** Reads live weapon-space bone displacement of ForegripBone (e.g. bolt on Door Opener / Schleuse) when a real skeletal mesh is active. */
	bool GetActiveWeaponForegripLiveOffsetCm(FVector& OutDeltaCm) const;

	/** Reads live weapon-space bone displacement of MagazineBone (e.g. moving Magazine on Schleuse/Patience) when a real skeletal mesh is active. */
	bool GetActiveWeaponMagazineLiveOffsetCm(FVector& OutDeltaCm) const;

	/** Returns all visual muzzle world positions (Muzzle_L & Muzzle_R for double-barrel weapons like Door Opener; central Muzzle otherwise). */
	void GetVisualMuzzleLocations(TArray<FVector>& OutMuzzles) const;

	/** Returns the world-space shell ejection port location from Eject socket data. */
	FVector GetActiveWeaponEjectWorldLocation() const;

	/** Synchronizes cached weapon magazine capacities with the active PlayerState inventory loadout. */
	void SyncAmmoWithInventory();

	/** Returns the effective maximum reserve ammo for SlotIndex (0=main, 1=sidearm), or -1 when unlimited. */
	int32 ResolveEffectiveMaxReserveForSlot(int32 SlotIndex) const;

	/** Server: refills reserve ammo of all carried weapons with finite reserve (used by boss arena ammo crates). */
	bool RefillCarriedWeaponReservesOnServer();

	/** Returns the inventory InstanceId currently backing slot 0 (main) or slot 1 (sidearm), or 0 without inventory. */
	int64 GetActiveWeaponInstanceId(int32 SlotIndex) const;

	/** Computes the required interval before the next shot, including Patience's 3-round spin-up ramp on both client and server. */
	static float ComputeEffectiveShotInterval(const FOutpostWeaponDef& Def, int32 PriorBurstShots);

	/**
	 * Server-authoritative shot-rate credit validator (also directly unit-testable).
	 * Enforces 100% of ComputeEffectiveShotInterval (no 10% speed allowance) while capping burst credit to
	 * at least one full shot interval + jitter buffer so slow weapons (sniper/shotgun) and bundled packets
	 * under 150 ms lag / 2% packet loss never drop honest shots.
	 */
	static bool ConsumeServerShotCredit(
		const FOutpostWeaponDef& Def,
		double ServerNow,
		double& InOutCredit,
		double& InOutCreditTime,
		double& InOutLastShot,
		int32& InOutBurstShots,
		double& InOutLastInterval,
		bool& InOutInitialized,
		bool* InOutAfterWeaponSwap = nullptr);

	/** Direct test helpers for exercising real weapon firing, switching and reloading in automation tests. */
	void FireOnceForTest();
	void StartReloadForTest() { StartReload(); }
	void SelectWeaponForTest(int32 Index) { SelectWeapon(Index); }
	void ServerSelectWeaponForTest(uint8 Index, uint16 SwapSeq = 0) { ServerSelectWeapon_Implementation(Index, SwapSeq); }
	void ServerShootForTest(uint8 Index, const FVector& End, uint16 SwapSeq = 0) { ServerShoot_Implementation(Index, SwapSeq, FVector_NetQuantize(End), nullptr, 0, 0); }
	uint16 GetServerWeaponSwapSeqForTest() const { return ServerWeaponSwapSeq; }
	uint16 GetClientWeaponSwapSeqForTest() const { return ClientWeaponSwapSeq; }
	void SetWeaponSwapSeqForTest(uint16 InClientSeq, uint16 InServerSeq) { ClientWeaponSwapSeq = InClientSeq; ServerWeaponSwapSeq = InServerSeq; }
	void SimulateClientOnRepWeaponSwapSeqForTest(uint16 ReplicatedSeq) { ServerWeaponSwapSeq = ReplicatedSeq; OnRep_ServerWeaponSwapSeq(); }
	void SimulateClientRejectionSyncForTest(uint16 AuthoritativeSeq, uint16 RejectedClientSeq) { ClientSyncWeaponSwapSeq_Implementation(AuthoritativeSeq, RejectedClientSeq); }
	double GetServerWeaponSwapReadyTimeForTest() const { return ServerWeaponSwapReadyTime; }
	bool HasPendingSwapShotForTest() const { return bHasPendingSwapShot; }
	void SetAimForTest(bool bNewAim) { bAim = bNewAim; }
	void UpdateSightAndCameraForTest(float DeltaSeconds);
	void UpdateVisualsForTest(float DeltaSeconds) { UpdateVisuals(DeltaSeconds); }
	float GetCameraFovForTest() const;
	float GetEyeBlendForTest() const { return EyeBlend; }
	bool IsSightUpForTest() const { return bSightUp; }
	FVector GetHandRelativeLocationForTest() const { return Hand ? Hand->GetRelativeLocation() : FVector::ZeroVector; }
	FVector GetBallisticMuzzleWorldForTest() const { return Muzzle(); }
	static FVector ComputeAcceptedFirstPersonHandHold(float CameraFov, float InKick = 0.f, float InReload = 0.f, float InLandDip = 0.f);

	/**
	 * Server-side weapon-swap cooldown, sequence & slot validator (Findings 1 & 2):
	 * - Wrong weapon slot (RequestedIndex != ActiveWeaponIndex) is ALWAYS rejected (never swaps weapon via shoot RPC).
	 * - Stale swap sequence (SwapSeq != 0 && SwapSeq != ActiveSwapSeq) is ALWAYS rejected.
	 * - Valid early shot arriving within swap cooldown due to network jitter is buffered (max 1) until SwapReadyTime.
	 */
	static constexpr double WeaponSwapCooldownSeconds = 0.12;
	/** Advances a non-zero cyclic weapon-swap sequence number (1..65535, wrapping 65535 -> 1). */
	static uint16 AdvanceWeaponSwapSeq(uint16 Seq);
	/** Wrap-safe cyclic comparison on 1..65535: true iff CandidateSeq is strictly newer than ReferenceSeq. */
	static bool IsWeaponSwapSeqNewer(uint16 CandidateSeq, uint16 ReferenceSeq);
	/** Server rule: strictly advances monotonically (adopts RequestedSwapSeq if newer, else +1) so ServerWeaponSwapSeq never regresses. */
	static uint16 ResolveNextServerWeaponSwapSeq(uint16 CurrentServerSeq, uint16 RequestedSwapSeq);
	/** Client OnRep rule: only advances forward (wrap-safe); delayed acks from earlier swaps never overwrite newer local swaps. */
	static uint16 ResolveClientWeaponSwapSeqOnRep(uint16 CurrentClientSeq, uint16 ReplicatedServerSeq);
	/** Client rejection-sync rule: reconciles a rejected swap RPC with AuthoritativeSeq iff no newer local swap was issued. */
	static uint16 ResolveClientWeaponSwapSeqOnRejection(uint16 CurrentClientSeq, uint16 AuthoritativeSeq, uint16 RejectedClientSeq);
	static EOutpostSwapShotDecision EvaluateServerShotSwapGuard(
		uint8 RequestedIndex,
		uint8 ActiveWeaponIndex,
		uint16 RequestedSwapSeq,
		uint16 ActiveSwapSeq,
		double ServerNow,
		double SwapReadyTime,
		bool bAlreadyHasPendingShot);

	/** Pure server-side reload insert validator (also directly unit-testable). */
	static bool IsServerReloadInsertAllowed(
		bool bAlive,
		bool bReloadPending,
		uint8 PendingIndex,
		uint8 RequestedIndex,
		uint8 ActiveWeaponIndex,
		double ServerNow,
		double ReloadStartTime,
		float EffectiveReloadSeconds,
		float ReloadInsertAtFraction);

private:
	struct FAmmo
	{
		int32 Magazine = 0;
		int32 Reserve = 0;
	};

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Landed(const FHitResult& Hit) override;
	void BuildBody();
	void TryBuildRealCharacterAndWeapons();
	void EnsureRealWeaponModelForSlot(int32 SlotIndex);
	void UpdateRealCharacterAndWeaponVisuals(bool bOwnEyes, bool bRoll, bool bClimbing, float FirstPersonAimed);
	void RefreshCharacterArmorModules(const FString& ArmorSetId);
	void PlayRealWeaponAnim(int32 SlotIndex, bool bReload);
	void BindInputRouter();
	void UnbindInputRouter();
	void BindInventoryUpdates();
	void UnbindInventoryUpdates();
	void CyclePerspectiveView();
	void ToggleCameraShakeViaSettings();
	void AdjustSensitivityStep(int32 DeltaSlider);
	UFUNCTION()
	void OnRep_Health();
	UFUNCTION()
	void OnRep_RescueRepState();
	UFUNCTION()
	void OnRep_ServerWeaponSwapSeq();
	void BindDeathUiDelegates();
	void UnbindDeathUiDelegates();
	void PushDeathUiState();
	void UpdateRescueCameraAndCollision();
	void HandleCharacterDownedOnServer();
	void TickDroneControls(APlayerController* Player, float DeltaSeconds);
	void TickTeammateReviveAttempt(APlayerController* Player, float DeltaSeconds);

	void StartFire();
	void StopFire() { bTrigger = false; }
	void StartReload();
	void InsertMagazine();
	void CancelReload();
	void SelectWeapon(int32 Index);
	void Dodge();
	void TryUseLadder();
	void StandUp();
	float StanceSteadiness() const;
	void UpdateWeapon(float DeltaSeconds);
	void UpdateRecoil(float DeltaSeconds);
	void UpdateVisuals(float DeltaSeconds);
	void UpdateCamera(float DeltaSeconds);
	void UpdateSteps();
	void UpdateSight(float DeltaSeconds);
	/** Turns the view so that it keeps pointing at the same spot from another eye position. */
	void KeepTarget(const FVector& OldEye, const FVector& NewEye);
	FVector EyePlace() const;
	FVector ComputeShoulderCameraLocation() const;
	EOutpostAction CurrentAction() const;
	void Notify(const FString& Text);
	void Autopilot(float DeltaSeconds);
	void Shoot();
	void ShowShot(const FVector& End);
	FVector Muzzle() const;
	/** Visual-only muzzle position from the active skeletal weapon mesh (never alters Shoot() / Muzzle() ballistics!). */
	FVector GetVisualMuzzleLocation() const;
	int32 ResolveWeaponReserve(const FOutpostWeaponDef& Def, bool bIsSidearm) const;
	void SaveAmmoToInstanceCache(int32 SlotIndex);
	void ResetBurstAndReloadForWeaponSwap();

	void ApplyAuthoritativeWeaponSwap(uint8 Index, uint16 SwapSeq);
	void AdvanceWeaponSwapStateForInventory(uint8 TargetSlot);
	void ExecuteValidatedServerShot(uint8 Index, FVector_NetQuantize End, AOutpostEnemy* Enemy, uint8 Part, uint8 EnemyGeneration, double ExplicitShotTime = -1.0);
	void FlushPendingSwapShot();

	UFUNCTION(Server, Reliable)
	void ServerShoot(uint8 Index, uint16 SwapSeq, FVector_NetQuantize End, AOutpostEnemy* Enemy, uint8 Part, uint8 EnemyGeneration);
	UFUNCTION(Server, Reliable)
	void ServerStartReload(uint8 Index);
	UFUNCTION(Server, Reliable)
	void ServerInsertMagazine(uint8 Index);
	UFUNCTION(Server, Reliable)
	void ServerSelectWeapon(uint8 Index, uint16 SwapSeq);
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastShot(FVector_NetQuantize End);
	/** Puts the client right when the server counted differently (scoped to exact WeaponInstanceId). */
	UFUNCTION(Client, Reliable)
	void ClientAmmo(uint8 Index, int64 WeaponInstanceId, int32 Magazine, int32 Reserve);
	/** Re-syncs the client swap sequence when a raced swap RPC is rejected on the server (e.g. empty slot after inventory unequip). */
	UFUNCTION(Client, Reliable)
	void ClientSyncWeaponSwapSeq(uint16 AuthoritativeSeq, uint16 RejectedClientSeq);
	UFUNCTION(Client, Reliable)
	void ClientHurt(FVector_NetQuantize AttackerLocation);

	void Respawn();

	UOutpostMovement* Movement() const;

	UPROPERTY(VisibleAnywhere) TObjectPtr<USpringArmComponent> Arm;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TObjectPtr<USceneComponent> Body;
	UPROPERTY() TObjectPtr<USceneComponent> Hand;
	UPROPERTY() TObjectPtr<UPointLightComponent> Flash;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> WeaponModels;
	// U1+6b real character (body + 5 separate modular armor slots on shared SK_Spare skeleton) & real weapon meshes.
	UPROPERTY() TArray<TObjectPtr<USkeletalMeshComponent>> BaseBodySlotMeshes;
	UPROPERTY() TArray<TObjectPtr<USkeletalMeshComponent>> ArmorSlotMeshes;
	UPROPERTY() TArray<TObjectPtr<USkeletalMeshComponent>> GearSlotMeshes;
	UPROPERTY() TArray<TObjectPtr<USkeletalMeshComponent>> RealWeaponMeshes;
	UPROPERTY(Transient) TArray<TObjectPtr<UAnimSequence>> RealWeaponFireAnims;
	UPROPERTY(Transient) TArray<TObjectPtr<UAnimSequence>> RealWeaponReloadAnims;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> AmmoFillMaterials;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> StoryMarksMaterials;
	TArray<int32> StoryMarksMaterialOwnerSlot;
	TArray<int32> EighthMarkSlotIndexPerWeapon;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInterface>> EighthMarkVisibleMaterialPerWeapon;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInterface>> EighthMarkHiddenMaterialPerWeapon;
	TArray<FName> LoadedRealWeaponDefIds;
	TArray<FName> LoadedAmmoFillParamNames;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> HealthFillMaterial;
	bool bUsingRealCharacterModel = false;
	bool bHasModularArmorMeshes = false;
	FString ActiveArmorVisualSetId;

	UPROPERTY(ReplicatedUsing = OnRep_Health) float Health = 100.f;
	UPROPERTY(ReplicatedUsing = OnRep_RescueRepState) FOutpostRescueRepState RescueRepState;
	UPROPERTY(Replicated) double SpawnProtectionUntil = -100.0;
	UPROPERTY(Replicated) bool bConversationProtected = false;
	UPROPERTY(Replicated) int32 Kills = 0;
	UPROPERTY(Replicated) uint8 WeaponIndex = 0;
	/** For other players' screens. The owner and the server read it from the movement. */
	UPROPERTY(Replicated) bool bProneShown = false;
	UPROPERTY(Replicated) bool bAimShown = false;
	UPROPERTY(Replicated) bool bReloadShown = false;
	UPROPERTY(Replicated) double ReplicatedReloadStartServerTime = -100.0;
	UPROPERTY(Replicated) EOutpostAction ActionShown = EOutpostAction::None;
	UPROPERTY(Replicated) double ReplicatedActionStartServerTime = -100.0;
	/** Quest buff reload speed multiplier (e.g. > 1.0 when Outpost.Buff.SpeakersMusic is active). */
	UPROPERTY(Replicated) float ReloadSpeedMultiplier = 1.f;
	/** Quest unlock flag for Player.Weapon.Patience. */
	UPROPERTY(Replicated) bool bPatienceUnlocked = false;
	/** Replicated ladder remount cooldown duration (0.45s normal, 0.65s damage knock-off) so client & server stay identical. */
	UPROPERTY(Replicated) float ReplicatedLadderCooldownSeconds = 0.45f;

	TArray<FAmmo> Ammo;
	/** Per-inventory-item ammo persistence so swapping weapons never refills magazines and two identical guns keep separate ammo. */
	TMap<int64, FAmmo> AmmoByInstanceId;
	FName CachedMainWeaponDefId;
	int64 CachedMainWeaponInstanceId = 0;
	int64 CachedSidearmInstanceId = 0;
	bool bHadEquippedMainWeapon = false;
	bool bTrigger = false;
	bool bAim = false;
	bool bSprint = false;
	bool bCrouchHeld = false;
	bool bProneWanted = false;
	float EyeHeight = 154.f;
	float HandHeight = 128.f;
	float BodyScale = 1.f;
	/** 0 over the shoulder, 1 at the eyes. */
	float EyeBlend = 0.f;
	float ShoulderArm = 310.f;
	bool bSightUp = false;
	mutable FOutpostSightDef ResolvedSightCache;
	FVector2D Sway = FVector2D::ZeroVector;
	EOutpostAction LastAction = EOutpostAction::None;
	double ActionStart = -100.0;
	/** Dip of the view after a landing, and the jolt of a shot. Both fade out on their own. */
	float LandDip = 0.f;
	float Jolt = 0.f;
	float JoltSide = 1.f;
	float StepDistance = 0.f;
	FVector LastStepPlace = FVector::ZeroVector;
	FString Notice;
	double NoticeTime = -100.0;
	double NextShot = 0.0;
	double LastShot = -100.0;
	int32 BurstShots = 0;
	float ReloadTime = -1.f;
	bool bMagazineIn = false;
	FVector2D RecoilPending = FVector2D::ZeroVector;
	FVector2D RecoilToReturn = FVector2D::ZeroVector;
	float Kick = 0.f;
	float Sensitivity = 1.f;
	FVector2D MoveInput = FVector2D::ZeroVector;
	EOutpostHitMark HitMark = EOutpostHitMark::None;
	double HitMarkTime = -100.0;
	double LastVisualShotWorldTime = -100.0;
	bool bPendingVisualEject = false;
	double PendingVisualEjectTime = -100.0;
	int32 PendingVisualEjectSlot = 0;
	double HurtTime = -100.0;
	FVector LastDamageOrigin = FVector::ZeroVector;
	bool bHasLastDamageOrigin = false;

	FDelegateHandle InputResetHandle;
	TArray<TPair<FName, FDelegateHandle>> RouterActionHandles;
	FDelegateHandle InventoryChangedHandle;
	TWeakObjectPtr<UOutpostInventoryComponent> BoundInventory;
	FDelegateHandle DeathUiSendDroneHandle;
	FDelegateHandle DeathUiAutopilotHandle;
	FDelegateHandle DeathUiSerumHoldHandle;

	struct FRecordedHitEntry
	{
		FOutpostDamageHitEntry Data;
		double Timestamp = 0.0;
	};
	TArray<FRecordedHitEntry> RecentHits;
	bool bDroneSerumHoldSent = false;
	bool bPushedActiveDeathUi = false;

	// Server only
	double ServerShotCredit = 0.0;
	double ServerCreditTime = 0.0;
	int32 ServerBurstShots = 0;
	double ServerLastRequiredInterval = 0.0;
	bool bServerCreditInitialized = false;
	bool bServerWeaponSwapCreditPending = false;
	int32 ActiveAttackerCount = 0;
	double ServerLastShot = -100.0;
	bool bServerReloadPending = false;
	uint8 ServerReloadWeaponIndex = 0;
	double ServerReloadStartTime = -100.0;
	uint16 ClientWeaponSwapSeq = 1;
	UPROPERTY(ReplicatedUsing = OnRep_ServerWeaponSwapSeq)
	uint16 ServerWeaponSwapSeq = 1;
	double ServerWeaponSwapReadyTime = -100.0;
	double ServerLastWeaponSwapTime = -100.0;

	struct FPendingSwapShot
	{
		uint8 WeaponIndex = 0;
		uint16 SwapSeq = 0;
		FVector_NetQuantize End = FVector::ZeroVector;
		TWeakObjectPtr<AOutpostEnemy> Enemy;
		uint8 Part = 0;
		uint8 EnemyGeneration = 0;
	};
	bool bHasPendingSwapShot = false;
	FPendingSwapShot PendingSwapShot;
};
