#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "OutpostNpc.h"
#include "OutpostCharacterAnim.generated.h"

class AOutpostCharacter;
class AOutpostNpc;
class UAnimSequence;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USkeletalMesh;
class USkeletalMeshComponent;
struct FAnimUpdateRateParameters;
struct FOutpostWeaponDef;

/** High-level locomotion/action state driving procedural C++ animation and optional authored clip overrides. */
UENUM()
enum class EOutpostCharacterLocomotionState : uint8
{
	Idle = 0,
	Walk,
	Run,
	CrouchIdle,
	CrouchWalk,
	Prone,
	Slide,
	Jump,
	Land,
	DodgeRoll,
	Climb,
	Downed,
	StandUp,
};

/** Five modular armor slots on the shared SK_Spare skeleton (body + 5 armor slots remain separate components). */
UENUM()
enum class EOutpostCharacterArmorSlot : uint8
{
	Head = 0,
	Chest,
	Hands,
	Legs,
	Feet,
	Count UMETA(Hidden)
};

/** Distance-based animation compute tier (0 = disabled on Dedicated Server). */
UENUM()
enum class EOutpostCharacterAnimDetailTier : uint8
{
	None = 0,
	Far = 1,
	Mid = 2,
	Full = 3,
};

/**
 * Optional authored clip overrides per movement/action channel.
 * Any populated clip automatically replaces only its procedural counterpart while preserving IK and aim layers.
 */
USTRUCT()
struct FOutpostCharacterClipSlots
{
	GENERATED_BODY()

	UPROPERTY(Transient) TObjectPtr<UAnimSequence> FitReference = nullptr;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Idle = nullptr;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Walk = nullptr;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Run = nullptr;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> CrouchIdle = nullptr;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> CrouchWalk = nullptr;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Prone = nullptr;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Jump = nullptr;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Land = nullptr;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> DodgeRoll = nullptr;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Climb = nullptr;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Downed = nullptr;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> StandUp = nullptr;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> ReloadRifle = nullptr;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> ReloadPistol = nullptr;
};

/**
 * Modular appearance description for Spare, companions and NPCs.
 * Keeps body parts and the 5 armor slots separate on the same SK_Spare skeleton,
 * and reserves a MorphTargets map for future Character Editor body shapes (not populated yet).
 */
struct FOutpostCharacterAppearanceConfig
{
	FString BaseSkeletonMeshPath = TEXT("/Game/Characters/Spare/SK_Spare.SK_Spare");
	FString ArmorSlotMeshPaths[static_cast<int32>(EOutpostCharacterArmorSlot::Count)];
	bool bAttachHolster = true;
	bool bAttachPouches = true;
	FLinearColor PrimaryArmorTint = FLinearColor(0.94f, 0.52f, 0.085f, 1.f);
	FLinearColor AccentBronzeTint = FLinearColor(0.49f, 0.32f, 0.13f, 1.f);
	FLinearColor SkinTint = FLinearColor(2.54f, 2.04f, 1.74f, 1.f);
	/** Reserved for future Character Editor morph targets (thin/heavy/muscular); intentionally empty until approved. */
	TMap<FName, float> ReservedBodyMorphTargets;
};

/**
 * Right-hand measured finger joint angles in rest-aligned hand_r UE space (+X fwd, +Y right, +Z up)
 * from origin/jam/3d-sturmgewehr@7a702c7 (fingerwinkel-*.json):
 * negative rx_deg curls fingers inward toward palm (flexion), negative ry_deg lifts index radially (+Z weapon).
 * Stored compactly per weapon in weapons.json -> model (indexReadyRxDeg/RyDeg, indexFireRxDeg/RyDeg, pinkyGripRxDeg).
 */
struct FOutpostTriggerFingerPoseConfig
{
	/** Measured rx_deg [index_01_r, index_02_r, index_03_r] for ready_finger_off (trigger discipline). */
	FVector StraightFlexionDeg = FVector(18.0, 12.0, 15.0);
	/** Measured ry_deg radial lift on index_01_r for ready_finger_off (e.g. -8.5 deg Rifle/Pistol, 0 deg Schleuse/Patience). */
	float StraightSpreadDeg = -8.5f;

	/** Measured rx_deg [index_01_r, index_02_r, index_03_r] for fire_finger_on (aiming / firing). */
	FVector TriggerFlexionDeg = FVector(12.0, -12.0, -8.5);
	/** Measured ry_deg radial lift on index_01_r for fire_finger_on (e.g. -12.5 deg Rifle/Schleuse/Pistol, -10.0 deg Patience). */
	float TriggerSpreadDeg = -12.5f;

	/** Subtle additional flexion rx_deg [index_01_r, index_02_r, index_03_r] during active trigger pull while firing (negative = curl). */
	FVector FirePullDeltaDeg = FVector(-1.5, -2.5, -1.5);

	/** Measured grip flexion rx_deg [pinky_01_r, pinky_02_r, pinky_03_r] (flared slightly open on Pistol for magazine base). */
	FVector PinkyGripFlexionDeg = FVector(-8.955, -39.414, -42.021);

	/** True when angles come from measured weapon data (weapons.json / fingerwinkel-*.json). */
	bool bFromWeaponExport = true;
};

/**
 * Per-character anatomical reference points in SK_Spare rest component space (UE cm: +X fwd, +Y right, +Z up).
 * Defaults use the approved A01 Mittel 190 cm pectoral-pocket Shoulder_R = (12, 6, 162) cm (Round 5 / 7a702c7)
 * and Eye_R = (8.239, 3.135, 176.89) cm from schulterpunkte.md.
 * Future Character Editor body-size tables populate this struct per character without changing solver math.
 */
struct FOutpostCharacterBodyMetrics
{
	/** Standing character height in cm (default 190 cm = A01 Mittel). */
	float HeightCm = 190.0f;
	/** Approved rest-pose Shoulder_R stock contact point on clavicle_r in component space (12, 6, 162 cm). */
	FVector ShoulderRRefCS = FVector(12.0, 6.0, 162.0);
	/** Rest-pose right-eye point on head in component space (schulterpunkte.md: (8.239, 3.135, h - 13.11)). */
	FVector EyeRefCS = FVector(8.239, 3.135, 176.89);
	/** Prone armor/body thickness below pelvis bone to ground Z=0 (cm; default 17.5 cm = A01 Mittel, measured 17.05 cm in b92e7e3). */
	float PronePelvisHeightCm = 17.5f;
	/** Prone armor/body thickness below lower chest / spine_02 to ground Z=0 (cm; default 18.3 cm = A01 Mittel, measured 18.2 cm in b92e7e3). */
	float ProneChestHeightCm = 18.3f;
	/** Prone armor/body thickness below knee (calf_l/r) to ground Z=0 (cm; default 14.0 cm = A01 Mittel, measured 13.87 cm in b92e7e3). */
	float ProneKneeHeightCm = 14.0f;
	/** Prone side-splayed boot radius below ankle (foot_l/r) to ground Z=0 (cm; default 10.7 cm = A01 Mittel, measured 10.62 cm in b92e7e3). */
	float ProneFootHeightCm = 10.7f;
	/** Prone armor/body thickness below elbow (lowerarm_l/r) to ground Z=0 (cm; default 8.5 cm = A01 Mittel, measured 8.45 cm in b92e7e3). */
	float ProneElbowHeightCm = 8.5f;
};

/** Per-weapon socket, muzzle, clip timing and story-mark parameters resolved purely from weapons.json / export JSON. */
struct FOutpostWeaponPoseParams
{
	bool bHasExplicitData = false;
	FTransform ForegripLocal = FTransform::Identity;
	FName ForegripBone = FName(TEXT("root"));
	float PumpTravelCm = 0.f;
	/** Maximum rearward left-hand shift along weapon -X during aiming (data-driven from weapons.json: 6 cm Rifle/Shotgun, 2.5 cm Patience). */
	float MaxForegripSlideRearCm = 6.0f;
	/** True for long guns that shoulder a stock against Shoulder_R; false for sidearms (Pistol). */
	bool bHasStock = true;
	FTransform StockLocal = FTransform::Identity;
	/** Sight aperture / alignment point in weapon local space (+X fwd, +Y right, +Z up, cm). */
	FVector SightLocal = FVector(7.61, 0.0, 12.43);
	bool bHasExplicitSight = false;
	/** Trigger finger angles (straight beside trigger vs on trigger); uses clear placeholders until Rifle exports final angles. */
	FOutpostTriggerFingerPoseConfig TriggerFinger;
	/** Fixed receiver-side magazine insertion target on root bone (MagTarget). */
	FTransform MagTargetLocal = FTransform::Identity;
	/** Moving magazine socket on the magazine bone (Magazine). */
	FTransform MagazineLocal = FTransform::Identity;
	FName MagazineBone = FName(TEXT("magazine"));
	/** Central ballistic reference muzzle (Muzzle). */
	FVector MuzzleLocal = FVector(59.0f, 0.0f, 4.96f);
	/** Optional dual visual muzzle sockets (Muzzle_L / Muzzle_R, e.g. Door Opener / Schleuse). */
	bool bHasDualVisualMuzzles = false;
	FVector MuzzleLeftLocal = FVector::ZeroVector;
	FVector MuzzleRightLocal = FVector::ZeroVector;
	FVector EjectLocal = FVector::ZeroVector;
	float FireClipSeconds = 0.133f;
	float FireEjectSeconds = 0.f;
	float ReloadClipSeconds = 2.0f;
	float ReloadInsertAt = 0.65f;
	FName AmmoMaterialParam = FName(TEXT("Fill"));
	int32 StoryMarksStart = 0;
	int32 StoryMarksAfterStory = 0;
	FString StoryMarksMaterialSlot;
	FString StoryMarksHiddenMaterialSlot;
	FName StoryMarksParam = FName(TEXT("StoryMarks"));
	FName StoryMark8Param = FName(TEXT("StoryMark8"));
};

/** Plain POD snapshot copied from game thread to FOutpostCharacterAnimInstanceProxy for thread-safe evaluation. */
struct FOutpostCharacterAnimSnapshot
{
	double WorldTime = 0.0;
	EOutpostCharacterLocomotionState State = EOutpostCharacterLocomotionState::Idle;
	EOutpostCharacterAnimDetailTier DetailTier = EOutpostCharacterAnimDetailTier::Full;
	EOutpostNpcActivity NpcActivity = EOutpostNpcActivity::Idle;
	bool bIsNpc = false;
	bool bHasWeapon = true;
	bool bUsingSidearm = false;
	bool bAiming = false;
	/** Smooth hip-to-aim blend [0..1]; values < 0 fall back to bAiming ? 1 : 0 for direct/legacy snapshot callers. */
	float AimBlend01 = -1.f;
	/** Smooth straight-to-trigger finger blend [0..1]; values < 0 derive automatically from aiming/firing state. */
	float TriggerFingerBlend01 = -1.f;
	/** Per-character anatomical reference points (default: A01 Mittel 190 cm). */
	FOutpostCharacterBodyMetrics BodyMetrics;
	/** When true (default), applies a soft barrier near joint stops (HeadRoll / ClavicleL) trading up to ~2 cm lateral error for natural posture. */
	bool bUseSoftJointLimitPenalty = true;
	bool bReloading = false;
	float ReloadProgress01 = 0.f;
	float ReloadInsertAt = 0.55f;
	/** Seconds elapsed since the last fired shot (< 0 when idle) for pump-action / bolt-driven foregrip motion. */
	float FireElapsedSeconds = -1.f;
	/** Live weapon-space bone delta of ForegripBone (e.g. bolt) when real skeletal mesh animation is active. */
	FVector LiveForegripBoneDeltaCm = FVector::ZeroVector;
	bool bHasLiveForegripBoneDelta = false;
	/** Live weapon-space bone delta of MagazineBone when real skeletal mesh animation is active. */
	FVector LiveMagazineBoneDeltaCm = FVector::ZeroVector;
	bool bHasLiveMagazineBoneDelta = false;
	/** Per-weapon data-driven sockets & clip timings (populated from FOutpostWeaponDef / export JSON). */
	FOutpostWeaponPoseParams WeaponPose;
	float RecoilKick = 0.f;
	float AimPitchDeg = 0.f;
	float AimYawDeltaDeg = 0.f;
	float ForwardSpeedCmS = 0.f;
	float RightSpeedCmS = 0.f;
	float GroundSpeedCmS = 0.f;
	float GaitCycle01 = 0.f;
	float StrideLengthCm = 135.f;
	float RollProgress01 = 0.f;
	float StandUpProgress01 = 1.f;
	float LandDip01 = 0.f;
	float ClimbHeightCm = 0.f;
	float CapsuleHalfHeightCm = 92.f;

	// Ground height offsets in component space (0 = flat floor at capsule bottom).
	float FootGroundDeltaZ[2] = { 0.f, 0.f };
	bool bFootGroundValid[2] = { true, true };

	// Optional workplace hand targets for living-world NPCs (e.g. welding, cooking, tending).
	bool bHasNpcHandTargets = false;
	FVector NpcLeftHandTargetCS = FVector::ZeroVector;
	FVector NpcRightHandTargetCS = FVector::ZeroVector;
};

/** Solved procedural kinematics in component space (also directly unit-testable without needing imported FBX .uassets). */
struct FOutpostSolvedCharacterPose
{
	FVector PelvisPos = FVector::ZeroVector;
	FRotator PelvisRot = FRotator::ZeroRotator;
	FRotator SpineRot = FRotator::ZeroRotator;
	FRotator HeadRot = FRotator::ZeroRotator;

	// Exact component-space rest-relative delta rotations and joint positions along spine, clavicles, neck and head.
	FQuat PelvisDeltaQuat = FQuat::Identity;
	FVector SpinePos[5] = {};
	FQuat SpineDeltaQuat[5] = { FQuat::Identity, FQuat::Identity, FQuat::Identity, FQuat::Identity, FQuat::Identity };
	FVector ClaviclePos[2] = {};
	FQuat ClavicleDeltaQuat[2] = { FQuat::Identity, FQuat::Identity };
	FVector NeckPos[2] = {};
	FQuat NeckDeltaQuat[2] = { FQuat::Identity, FQuat::Identity };
	FVector HeadPos = FVector::ZeroVector;
	FQuat HeadDeltaQuat = FQuat::Identity;

	// Left (0) and right (1) leg joints in component space (sole is 15 cm below ankle upright, 9.5 cm flat-outward when prone).
	FVector HipPos[2] = {};
	FVector KneePos[2] = {};
	FVector FootPos[2] = {};
	/** Optional rest-relative component-space delta rotation for foot_l / foot_r (used in Prone for flat outward boots). */
	FQuat FootDeltaQuat[2] = { FQuat::Identity, FQuat::Identity };
	bool bHasExplicitFootRotation = false;
	float FootSoleZ[2] = {};
	float FootStanceWeight[2] = {};
	float FootGroundTargetZ[2] = {};

	// Left (0) and right (1) arm joints in component space.
	FVector ShoulderPos[2] = {};
	FVector ElbowPos[2] = {};
	FVector HandPos[2] = {};
	FTransform HandTransformCS[2];

	// Solved weapon transform and socket transforms in component space.
	FTransform WeaponTransformCS;
	FTransform WeaponGripRCS;
	FTransform WeaponForegripLCS;
	FTransform WeaponMagTargetCS;
	FTransform WeaponMagazineCS;
	FTransform PalmLCS;

	// Aiming alignment geometry & diagnostics in component space.
	FVector ShoulderRContactCS = FVector::ZeroVector;
	FVector WeaponStockCS = FVector::ZeroVector;
	FVector WeaponSightCS = FVector::ZeroVector;
	FVector EyePosCS = FVector::ZeroVector;
	float EffectiveAimBlend01 = 0.f;
	/** Signed lateral eye offset relative to weapon sight line (+Y = right of sight, -Y = left of sight). */
	float AimEyeLateralErrorCm = 0.f;
	/** Signed vertical eye offset relative to weapon sight line (+Z = above sight, -Z = below sight). */
	float AimEyeVerticalErrorCm = 0.f;
	/** Signed eye offset along weapon +X (< 0 = eye behind sight). */
	float AimEyeAlongSightXCm = 0.f;
	/** True when |AimEyeLateralErrorCm| <= 1.5 cm and |AimEyeVerticalErrorCm| <= 1.5 cm. */
	bool bAimEyeTargetReached = false;
	float StockToShoulderErrorCm = 0.f;
	float LeftArmReachCm = 0.f;
	float LeftArmReachReservePct = 0.f;
	float RightArmReachCm = 0.f;
	float RightArmReachReservePct = 0.f;
	float HeadRollDeg = 0.f;
	float NeckHeadYawVsTorsoDeg = 0.f;
	float GazeErrorDeg = 0.f;

	// Right-hand measured finger state (15 joints: thumb_01..03, index_01..03, middle_01..03, ring_01..03, pinky_01..03).
	float TriggerFingerBlend01 = 0.f;
	FVector RightIndexFingerFlexionDeg = FVector(18.0, 12.0, 15.0);
	float RightIndexFingerSpreadDeg = -8.5f;
	/** Rest-aligned hand_r UE space delta quaternions (delta_rest_hand_ue) for all 15 right-hand finger bones. */
	FQuat RightHandFingerDeltaQuats[15] = {
		FQuat::Identity, FQuat::Identity, FQuat::Identity,
		FQuat::Identity, FQuat::Identity, FQuat::Identity,
		FQuat::Identity, FQuat::Identity, FQuat::Identity,
		FQuat::Identity, FQuat::Identity, FQuat::Identity,
		FQuat::Identity, FQuat::Identity, FQuat::Identity,
	};

	bool bUsedSimplifiedFarPose = false;
	/** True when long-gun aiming parameters came from the thread-safe pitch LUT cache rather than running the multi-start search live. */
	bool bUsedAimPoseLut = false;
	/** Number of iterative aiming objective evaluations executed on this frame (0 on LUT cache hit). */
	int32 AimSolverEvalCount = 0;

	/** Rearward left-hand grip shift along weapon -X chosen by the aiming solver ([-10..0] cm). */
	float ActiveForegripSlideXCm = 0.f;
	float ActivePumpTravelOffsetCm = 0.f;
	float RightHandToGripErrorCm = 0.f;
	float LeftPalmToForegripErrorCm = 0.f;
	float LeftPalmToActiveTargetErrorCm = 0.f;
	float MaxStanceFootGroundErrorCm = 0.f;
	float LeftHandForegripWeight = 1.f;
};

/**
 * Pure, unit-testable reference socket definitions, stand.md left-hand IK formula,
 * analytical 2-bone limb IK, procedural gait/stance kinematics, modular slot rules and URO configuration.
 */
namespace OutpostCharacterAnimRules
{
	/** Rest-pose vertical distance from foot/ankle bone to sole bottom on SK_Spare (spare.py: ankle Z=15, sole Z=0). */
	inline constexpr float AnkleToSoleHeightCm = 15.0f;
	/** Rest-pose pelvis Z height on SK_Spare (spare.py: pelvis Z=97 cm). */
	inline constexpr float RestPelvisZCm = 97.0f;
	/** Upper arm + lower arm reach on SK_Spare (stand.md: 47.72 cm). */
	inline constexpr float ArmUpperLengthCm = 26.22f;
	inline constexpr float ArmLowerLengthCm = 21.50f;
	inline constexpr float ArmTotalReachCm = 47.72f;
	/** Upper leg + lower leg lengths on SK_Spare (spare.py: hip(0,12,97)->knee(3,17,59)->ankle(0,21,15)). */
	inline constexpr float LegUpperLengthCm = 38.44f;
	inline constexpr float LegLowerLengthCm = 44.28f;
	/** Human anatomical aiming limits (auftrag-zielhaltung.md). */
	inline constexpr float MaxAimHeadRollDeg = 25.0f;
	inline constexpr float MaxAimNeckHeadYawDeg = 50.0f;
	inline constexpr float MinLeftArmReserveFraction = 0.04f;
	inline constexpr float AimEyeToleranceCm = 1.5f;
	inline constexpr float AimEyeSurfaceLateralToleranceCm = 4.0f;
	/** Round 6/7 prone ground-contact allowances & A01 Mittel defaults (per-body overrides live in FOutpostCharacterBodyMetrics). */
	inline constexpr float ProneAimVerticalToleranceCm = 4.0f;
	inline constexpr float ProneStockVerticalToleranceCm = 4.0f;
	inline constexpr float PronePelvisRestZCm = 17.5f;
	inline constexpr float ProneChestRestZCm = 18.3f;
	inline constexpr float ProneKneeRestZCm = 14.0f;
	inline constexpr float ProneElbowRestZCm = 8.5f;
	inline constexpr float ProneFootSideRadiusCm = 10.7f;
	inline constexpr float MaxAimForegripSlideRearCm = 10.0f;
	inline constexpr float RifleMaxAimForegripSlideRearCm = 6.0f;
	inline constexpr float ShotgunMaxAimForegripSlideRearCm = 6.0f;
	inline constexpr float PatienceMaxAimForegripSlideRearCm = 2.5f;

	/** Asset content paths imported from origin/jam/modelle@f38c051 via import_manifest.json. */
	inline const TCHAR* SpareMeshPath = TEXT("/Game/Characters/Spare/SK_Spare.SK_Spare");
	inline const TCHAR* SpareFitAnimPath = TEXT("/Game/Characters/Spare/Animations/AS_Spare_Fit.AS_Spare_Fit");
	inline const TCHAR* RifleMeshPath = TEXT("/Game/Weapons/Rifle/SK_Rifle.SK_Rifle");
	inline const TCHAR* RifleFireAnimPath = TEXT("/Game/Weapons/Rifle/Animations/AS_Rifle_Fire.AS_Rifle_Fire");
	inline const TCHAR* RifleReloadAnimPath = TEXT("/Game/Weapons/Rifle/Animations/AS_Rifle_Reload.AS_Rifle_Reload");
	inline const TCHAR* PistolMeshPath = TEXT("/Game/Weapons/Pistol/SK_Pistol.SK_Pistol");
	inline const TCHAR* PistolFireAnimPath = TEXT("/Game/Weapons/Pistol/Animations/AS_Pistol_Fire.AS_Pistol_Fire");
	inline const TCHAR* PistolReloadAnimPath = TEXT("/Game/Weapons/Pistol/Animations/AS_Pistol_Reload.AS_Pistol_Reload");

	/** Reference sockets copied verbatim from Spare.json / Rifle.json / Pistol.json (UE space: +X fwd, +Y right, +Z up). */
	FTransform GetSpareWeaponRRefCS();
	FTransform GetSparePalmLRefCS();
	FTransform GetSpareShoulderRRefCS();
	FOutpostCharacterBodyMetrics GetDefaultAimBodyMetrics();
	FTransform GetSpareRestHandRCS();
	FTransform GetSpareRestHandLCS();
	FTransform GetWeaponForegripLocal(bool bSidearm);
	FTransform GetWeaponStockLocal(bool bSidearm);
	FVector GetWeaponSightLocal(const FString& WeaponId, bool bSidearm);
	float GetDefaultMaxForegripSlideRearCm(const FString& WeaponId, float PumpTravelCm);
	FOutpostTriggerFingerPoseConfig GetDefaultTriggerFingerConfig(bool bSidearm);
	FOutpostTriggerFingerPoseConfig GetMeasuredFingerConfigForWeapon(const FString& WeaponId, bool bSidearm);
	FTransform GetWeaponMagTargetLocal(bool bSidearm);
	FVector GetWeaponMuzzleLocal(bool bSidearm);

	/** Builds per-weapon pose/socket/timing parameters purely from FOutpostWeaponDef (falls back to Rifle/Pistol defaults if omitted). */
	FOutpostWeaponPoseParams BuildWeaponPoseParamsFromWeaponDef(const FOutpostWeaponDef& Def, bool bSidearm);

	/** Parses a weapon export JSON (e.g. Rifle.json, Pistol.json, Patience.json, Schleuse.json) directly into FOutpostWeaponPoseParams. */
	bool ParseWeaponExportJson(const FString& JsonFilePath, FOutpostWeaponPoseParams& OutParams, FString* OutError = nullptr);

	/**
	 * Computes rearward pump-action foregrip travel along -X in cm (e.g. Door Opener / Schleuse: 0 .. -3.35 cm)
	 * during the Fire pump cycle (eject at 0.30 s / open at 0.34 s) and Reload chambering cycle.
	 */
	float ComputePumpBoltTravelOffsetCm(
		float FireElapsedSeconds,
		float FireClipSeconds,
		float FireEjectSeconds,
		bool bReloading,
		float ReloadProgress01,
		float ReloadClipSeconds,
		float PumpTravelCm);

	/** Returns true when a weapon skeletal mesh material slot is the dedicated 8th story notch slot. */
	bool IsEighthStoryMarkMaterialSlot(FName SlotName, const FString& ExplicitSlotName);

	/** Returns true when a material slot should receive StoryMarks / StoryMark8 mask parameters. */
	bool IsStoryMarkMaskCandidateSlot(FName SlotName, const FString& ExplicitSlotName);

	/** Computes whether the 8th story notch should be visible and its mask alpha (0.0 for 7 marks, 1.0 for 8 marks). */
	void ComputeStoryMarkVisualState(int32 CurrentMarks, int32 StartMarks, int32 AfterStoryMarks, bool& bOutShowEighth, float& OutEighthAlpha);

	/**
	 * stand.md step 2: converts a model-space reference socket into bone-local space via SocketRef.GetRelativeTransform(BoneRef).
	 */
	FTransform ComputeSocketLocalToBone(const FTransform& SocketRefCS, const FTransform& BoneRefCS);

	/**
	 * stand.md step 3 (exact formula):
	 * Given the final right-hand weapon transform in Spare component space, computes the exact left wrist target:
	 *   ForegripInSpare = ForegripOnWeapon * WeaponInSpare
	 *   HandLTarget_CS  = PalmLocal.Inverse() * ForegripInSpare
	 */
	FTransform ComputeLeftWristTargetForForegrip(
		const FTransform& PalmLocalToHandL,
		const FTransform& ForegripLocalToWeapon,
		const FTransform& WeaponInSpareCS);

	/** Analytical 2-bone law-of-cosines IK solver with explicit bend-hint direction (knee forward, elbow out-down). */
	bool SolveAnalyticalLimbIk(
		const FVector& RootPos,
		float UpperLen,
		float LowerLen,
		const FVector& TargetPos,
		const FVector& BendHintDir,
		FVector& OutMidPos,
		FVector& OutEndPos);

	/** Thread-safe statistics for the per-(weapon, body, stance) aiming pitch LUT cache. */
	struct FOutpostAimLutStats
	{
		int32 CachedTableCount = 0;
		int64 CacheHits = 0;
		int64 CacheMisses = 0;
	};

	/**
	 * Evaluates complete procedural Spare pose (breathing, 360-deg non-sliding gait, crouch, prone, slide,
	 * jump/land, dodge roll, climb, downed/standup, aim spine distribution, right-hand weapon mount,
	 * stand.md left-hand foregrip/reload IK, and grounded foot IK).
	 * Uses the thread-safe aiming pitch LUT cache for long guns (0 iterative solver evals per frame on cache hit).
	 */
	FOutpostSolvedCharacterPose SolveProceduralPose(
		const FOutpostCharacterAnimSnapshot& Snapshot,
		const FTransform& WeaponRLocalToHandR,
		const FTransform& PalmLLocalToHandL);

	/**
	 * Evaluates the same procedural pose bypassing the aiming pitch LUT cache (runs the full 14x8 solver directly).
	 * Used by automation tests to verify LUT interpolation stays within < 0.2 cm of the full solve.
	 */
	FOutpostSolvedCharacterPose SolveProceduralPoseUncached(
		const FOutpostCharacterAnimSnapshot& Snapshot,
		const FTransform& WeaponRLocalToHandR,
		const FTransform& PalmLLocalToHandL);

	/** Returns current thread-safe aim pitch LUT cache statistics. */
	FOutpostAimLutStats GetAimPoseLutStats();

	/** Clears the aiming pitch LUT cache and resets hit/miss counters (intended for unit tests). */
	void ResetAimPoseLutCache();

	/** Selects distance-based animation compute tier (0 on Dedicated Server, cheaper on distant players/NPCs). */
	EOutpostCharacterAnimDetailTier ComputeAnimDetailTier(float DistanceToCameraCm, bool bIsLocalPlayer, bool bIsDedicatedServer);

	/** Configures UE 5.9 Update Rate Optimizations (URO) so distant players and NPCs skip animation frames cheaply. */
	void ConfigureCharacterUro(FAnimUpdateRateParameters* Params, bool bIsLocalPlayer);

	/** Builds default modular appearance (body + 5 armor slots) for Spare or for a living-world NPC / companion. */
	FOutpostCharacterAppearanceConfig BuildPlayerAppearanceConfig(const FString& EquippedArmorSetId = TEXT("A01"));
	FOutpostCharacterAppearanceConfig BuildNpcAppearanceConfig(FName NpcId, EOutpostNpcRole Role, const FLinearColor& ArmorColor, const FLinearColor& AccentColor);

	/** Resolves which base body mesh (Head/Torso/Hands/Hips/Feet) should be hidden when an armor piece occupies a slot. */
	bool ShouldHideBaseBodyPartForSlot(EOutpostCharacterArmorSlot Slot, const FString& ArmorMeshPath);
}

/** Native UE 5.9 FAnimInstanceProxy evaluating clip overrides + procedural C++ locomotion, aim, arm IK & foot IK. */
USTRUCT()
struct FOutpostCharacterAnimInstanceProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()

	FOutpostCharacterAnimInstanceProxy() = default;
	explicit FOutpostCharacterAnimInstanceProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual void Initialize(UAnimInstance* InAnimInstance) override;
	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual void Update(float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;
	virtual void PostUpdate(UAnimInstance* InAnimInstance) const override;

	void ApplySnapshot(const FOutpostCharacterAnimSnapshot& InSnapshot) { Snapshot = InSnapshot; }
	void SetClipSlots(const FOutpostCharacterClipSlots& InClips) { Clips = InClips; }

	const FOutpostSolvedCharacterPose& GetLastSolvedPose() const { return LastSolvedPose; }
	const FTransform& GetWeaponRLocalToHandR() const { return WeaponRLocalToHandR; }
	const FTransform& GetPalmLLocalToHandL() const { return PalmLLocalToHandL; }

private:
	void CacheReferenceSocketsFromSkeleton(const FCompactPose& RefPose);
	UAnimSequence* ResolveOverrideClip(EOutpostCharacterLocomotionState State) const;
	void ApplySolvedPoseToCompactPose(const FOutpostSolvedCharacterPose& Solved, FCompactPose& Pose) const;

	FOutpostCharacterAnimSnapshot Snapshot;
	FOutpostCharacterClipSlots Clips;
	FOutpostSolvedCharacterPose LastSolvedPose;
	FTransform WeaponRLocalToHandR = FTransform::Identity;
	FTransform PalmLLocalToHandL = FTransform::Identity;
	bool bRefSocketsCached = false;
	float ClipTime = 0.f;
};

/**
 * Pure C++ AnimInstance (zero Blueprints) driving SK_Spare on AOutpostCharacter and AOutpostNpc.
 * Supports seamless future replacement of individual states by authored UAnimSequence clips.
 */
UCLASS()
class UOutpostCharacterAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	void ConfigureClips(const FOutpostCharacterClipSlots& InClips);
	void PushManualSnapshot(const FOutpostCharacterAnimSnapshot& InSnapshot);

	const FOutpostCharacterAnimSnapshot& GetLastSnapshot() const { return LastSnapshot; }
	const FOutpostCharacterClipSlots& GetClipSlots() const { return ClipSlots; }
	const FOutpostSolvedCharacterPose& GetLastSolvedPose() const { return CachedSolvedPoseOnGameThread; }
	FTransform GetWeaponRLocalToHandR() const { return CachedWeaponRLocalOnGameThread; }

	/** Thread-safe mirror updated exclusively in FOutpostCharacterAnimInstanceProxy::PostUpdate on the game thread. */
	void SyncResultsFromProxyOnGameThread(const FOutpostSolvedCharacterPose& InPose, const FTransform& InWeaponRLocal)
	{
		CachedSolvedPoseOnGameThread = InPose;
		CachedWeaponRLocalOnGameThread = InWeaponRLocal;
	}

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

private:
	void BuildSnapshotFromCharacter(const AOutpostCharacter* Char, float DeltaSeconds, FOutpostCharacterAnimSnapshot& OutSnap);
	void BuildSnapshotFromNpc(const AOutpostNpc* Npc, float DeltaSeconds, FOutpostCharacterAnimSnapshot& OutSnap);
	void UpdateFootGroundTraces(const AActor* OwnerActor, float CapsuleHalfHeight, EOutpostCharacterAnimDetailTier Tier, float DeltaSeconds, FOutpostCharacterAnimSnapshot& InOutSnap);

	FOutpostCharacterAnimSnapshot LastSnapshot;
	FOutpostCharacterClipSlots ClipSlots;
	FOutpostSolvedCharacterPose CachedSolvedPoseOnGameThread;
	FTransform CachedWeaponRLocalOnGameThread = FTransform::Identity;

	float GaitDistanceCm = 0.f;
	float SmoothedFootDeltaZ[2] = { 0.f, 0.f };
	float SmoothedAimBlend01 = 0.f;
	float SmoothedTriggerFingerBlend01 = 0.f;
	float StandUpTimer = 1.f;
	bool bWasDowned = false;
	bool bManualSnapshotMode = false;
};
