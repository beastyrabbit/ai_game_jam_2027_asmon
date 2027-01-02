#pragma once

#include "CoreMinimal.h"
#include "OutpostAttack.h"
#include "OutpostBoss.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "OutpostData.generated.h"

/** Data-driven 3D weapon model, socket, clip timing and indicator config (weapons.json -> model). */
USTRUCT()
struct FOutpostWeaponModelDef
{
	GENERATED_BODY()

	/** Optional imported skeletal mesh asset path (e.g. /Game/Weapons/Patience/SK_Patience.SK_Patience); empty/missing keeps placeholder. */
	UPROPERTY() FString MeshAssetPath;
	UPROPERTY() FString FireAnimPath;
	UPROPERTY() FString ReloadAnimPath;
	/** Optional relative path to exported weapon metadata JSON (e.g. Rifle.json / Patience.json). */
	UPROPERTY() FString MetadataJsonPath;

	/** Model-local reference sockets in UE cm (+X fwd, +Y right, +Z up) and xyzw quaternions. */
	UPROPERTY() TArray<float> MuzzleCm;
	/** Optional dual visual muzzle sockets (e.g. Door Opener / Schleuse Muzzle_L & Muzzle_R); ballistics stay on MuzzleCm. */
	UPROPERTY() TArray<float> MuzzleLeftCm;
	UPROPERTY() TArray<float> MuzzleRightCm;
	UPROPERTY() TArray<float> ForegripPosCm;
	UPROPERTY() TArray<float> ForegripRotXyzw;
	/** Optional bone driving Foregrip_L (e.g. "bolt" on Door Opener / Schleuse for pump-action travel). */
	UPROPERTY() FString ForegripBone;
	/** Maximum rearward pump travel along -X in cm (e.g. 3.35 cm on Door Opener / Schleuse). */
	UPROPERTY() float PumpTravelCm = 0.f;
	/** Maximum rearward left-hand shift along weapon -X during aiming (cm; < 0 uses fallback). */
	UPROPERTY() float MaxForegripSlideRearCm = -1.f;
	/** Measured right-hand finger angles in rest-aligned hand_r UE space (rx_deg/ry_deg from fingerwinkel-*.json). */
	UPROPERTY() TArray<float> IndexReadyRxDeg;
	UPROPERTY() float IndexReadyRyDeg = 0.f;
	UPROPERTY() TArray<float> IndexFireRxDeg;
	UPROPERTY() float IndexFireRyDeg = 0.f;
	/** Optional pinky flexion override [pinky_01_r, pinky_02_r, pinky_03_r] rx_deg (e.g. Pistol flared magazine base). */
	UPROPERTY() TArray<float> PinkyGripRxDeg;
	UPROPERTY() TArray<float> StockPosCm;
	UPROPERTY() TArray<float> StockRotXyzw;
	/** Fixed receiver-side magazine insertion target on root bone (MagTarget). */
	UPROPERTY() TArray<float> MagTargetPosCm;
	/** Moving magazine attachment socket on magazine bone (Magazine). */
	UPROPERTY() TArray<float> MagazinePosCm;
	UPROPERTY() FString MagazineBone;
	UPROPERTY() TArray<float> EjectPosCm;

	/** Authored clip durations (seconds) used to scale PlayRate proportionally with reload/fire bonuses. */
	UPROPERTY() float FireClipSeconds = 0.f;
	/** Shell ejection event timestamp in seconds inside the Fire clip (e.g. 0.30 s on Door Opener / Schleuse). */
	UPROPERTY() float FireEjectSeconds = 0.f;
	UPROPERTY() float ReloadClipSeconds = 0.f;

	/** Dynamic material scalar parameter driven by saturate(rounds / capacity) on ammo indicator materials. */
	UPROPERTY() FString AmmoMaterialParam = TEXT("Fill");
	/** Story notch marks on stock: e.g. Patience starts at 7 on handover and reaches 8 after H7 wave story beat. */
	UPROPERTY() int32 StoryMarksStart = 0;
	UPROPERTY() int32 StoryMarksAfterStory = 0;
	/** Optional explicit material slot for the 8th story notch (or fallback mask parameter names). */
	UPROPERTY() FString StoryMarksMaterialSlot;
	UPROPERTY() FString StoryMarksHiddenMaterialSlot;
	UPROPERTY() FString StoryMarksParam = TEXT("StoryMarks");
	UPROPERTY() FString StoryMark8Param = TEXT("StoryMark8");

	/** Optional world-drop pickup query box (center & half-extents in cm from weapon export JSON). */
	UPROPERTY() TArray<float> PickupCenterCm;
	UPROPERTY() TArray<float> PickupHalfExtentsCm;
};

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
	/** Movement speed scale while this weapon is active (1.0 for normal weapons; < 1.0 for heavy weapons like Patience). */
	UPROPERTY() float MoveSpeedScale = 1.f;
	/** Turn/look speed scale while this weapon is active (1.0 for normal weapons; < 1.0 for heavy weapons like Patience). */
	UPROPERTY() float TurnSpeedScale = 1.f;
	/** True for heavy weapons (e.g. Patience) with slow spin-up, own weapon set slot and heavier handling. */
	UPROPERTY() bool HeavyWeapon = false;
	/** Optional data-driven 3D model, socket & animation timings so new weapons require only a data entry. */
	UPROPERTY() FOutpostWeaponModelDef Model;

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

/** Purely data-driven placeholder part transform/color override so new enemy forms need zero C++ code. */
USTRUCT()
struct FOutpostEnemyPartOverride
{
	GENERATED_BODY()

	UPROPERTY() int32 Part = 0;
	UPROPERTY() TArray<float> Location;
	UPROPERTY() TArray<float> Rotation;
	UPROPERTY() TArray<float> Scale;
	UPROPERTY() TArray<float> Color;
	UPROPERTY() bool Visible = true;
};

/** Bone-attached hit zone and breakable limb mapping for real skeletal enemy models (Auftrag 6b / U5). */
USTRUCT()
struct FOutpostEnemyBoneHitZoneDef
{
	GENERATED_BODY()

	UPROPERTY() int32 Part = 0;
	UPROPERTY() FString BoneName;
	UPROPERTY() float CapsuleRadius = 24.f;
	UPROPERTY() float CapsuleHalfHeight = 36.f;
	UPROPERTY() TArray<float> Offset;
	UPROPERTY() TArray<float> Rotation;
	UPROPERTY() bool Weakspot = false;
	UPROPERTY() bool Breakable = false;
	UPROPERTY() float PartHealth = 0.f;
	UPROPERTY() FString DetachedMeshPath;
	/** Optional fallback detached mesh (e.g. SM_Beetle_Runner_* while SM_Runner02_* is pending import). */
	UPROPERTY() FString FallbackDetachedMeshPath;
	UPROPERTY() bool SlowsOnBreak = false;
};

/** One leg chain for nearby analytical 2-bone Foot IK on uneven terrain (U5). */
USTRUCT()
struct FOutpostEnemyFootIkLegDef
{
	GENERATED_BODY()

	UPROPERTY() FString HipBone;
	UPROPERTY() FString KneeBone;
	UPROPERTY() FString FootBone;
	/** Part index of this leg (if broken, IK skips this leg cleanly). */
	UPROPERTY() int32 BreakablePart = -1;
	UPROPERTY() float FootSoleHeightCm = 14.f;
	UPROPERTY() float GaitPhaseOffset = 0.f;
};

/** Named authored animation clip with exact frame, cue and locomotion speed metadata (e.g. Mater.json 19 clips @ 30 fps). */
USTRUCT()
struct FOutpostEnemyNamedClipDef
{
	GENERATED_BODY()

	UPROPERTY() FString ClipId;
	UPROPERTY() FString AssetPath;
	UPROPERTY() int32 LastFrame = 0;
	UPROPERTY() int32 CueFrame = -1;
	UPROPERTY() float Fps = 30.f;
	UPROPERTY() bool Loop = false;
	UPROPERTY() bool Hanging = false;
	UPROPERTY() float SpeedCmS = 0.f;

	float GetDurationSeconds() const { return LastFrame > 0 && Fps > 0.f ? static_cast<float>(LastFrame) / Fps : 0.f; }
	float GetCueSeconds() const { return CueFrame >= 0 && Fps > 0.f ? static_cast<float>(CueFrame) / Fps : -1.f; }
};

/** Data-only material scalar parameter override for a model variant (e.g. Roughness, EmissiveScale). */
USTRUCT()
struct FOutpostMaterialScalarParam
{
	GENERATED_BODY()

	UPROPERTY() FString Name;
	UPROPERTY() float Value = 0.f;
};

/** Data-only material vector/color parameter override for a model variant. */
USTRUCT()
struct FOutpostMaterialVectorParam
{
	GENERATED_BODY()

	UPROPERTY() FString Name;
	UPROPERTY() TArray<float> Value;
};

/** Data-only morph target name + weight pair so variants can combine multiple morph targets purely from JSON. */
USTRUCT()
struct FOutpostMorphWeightDef
{
	GENERATED_BODY()

	UPROPERTY() FString Name;
	UPROPERTY() float Weight = 1.f;
};

/** Single pulse keyframe from BroodEgg02.json (30 Hz, 24 frames = 0.8 s): XY scale, Z scale and Germ emission. */
USTRUCT()
struct FOutpostEggPulseKeyDef
{
	GENERATED_BODY()

	UPROPERTY() int32 Frame = 0;
	UPROPERTY() float ScaleXY = 1.f;
	UPROPERTY() float ScaleZ = 1.f;
	UPROPERTY() float Emission = 1.6f;
};

/** Visual morph-target, scale and material-parameter variant inside a shared skeletal mesh (e.g. Runner02 Chalk/Reed/Flint, OldRunner, CausticSpitter, Hatchling). */
USTRUCT()
struct FOutpostEnemyMorphVariantDef
{
	GENERATED_BODY()

	UPROPERTY() FString VariantId;
	UPROPERTY() FString MorphTargetName;
	UPROPERTY() float MorphWeight = 1.f;
	/** Additional morph targets to activate together with MorphTargetName (purely data-driven). */
	UPROPERTY() TArray<FOutpostMorphWeightDef> ExtraMorphs;
	/** Visual mesh scale multiplier ONLY; collision capsule, bone hit zones and combat stats stay identical across variants. */
	UPROPERTY() float VisualScale = 1.f;
	/** Linear RGB multiplier applied to DyeMaterialSlots (e.g. Carapace, Ivory, Lining). */
	UPROPERTY() TArray<float> DyeColor;
	/** Optional arbitrary material scalar overrides applied on DyeMaterialSlots (zero C++ needed for new variants). */
	UPROPERTY() TArray<FOutpostMaterialScalarParam> ScalarParams;
	/** Optional arbitrary material vector overrides applied on DyeMaterialSlots (zero C++ needed for new variants). */
	UPROPERTY() TArray<FOutpostMaterialVectorParam> VectorParams;
};

/** Data-driven real skeletal model, animations, bone hit zones and Foot IK config (falls back to placeholders if absent). */
USTRUCT()
struct FOutpostEnemyModelDef
{
	GENERATED_BODY()

	UPROPERTY() FString SkeletalMeshPath;
	/** Optional fallback skeletal mesh (e.g. SK_Beetle_Runner while SK_Runner02 is pending import, or SK_Mater vs SK_Mater_LOD0). */
	UPROPERTY() FString FallbackSkeletalMeshPath;
	UPROPERTY() FString MaterialPath;
	UPROPERTY() FString FallbackMaterialPath;
	/** When true, RealMesh stays at Identity relative to the Actor so authored world matrices (Mater.json) apply strictly ONCE. */
	UPROPERTY() bool UseWorldMatrixPlacement = false;
	UPROPERTY() float MeshScale = 1.f;
	UPROPERTY() float MeshOffsetZ = -60.f;
	UPROPERTY() float MeshYawOffset = 0.f;
	UPROPERTY() FString AnimIdle;
	UPROPERTY() FString AnimWalk;
	UPROPERTY() FString AnimRun;
	UPROPERTY() FString AnimChargeWarn;
	UPROPERTY() FString AnimChargeRun;
	UPROPERTY() FString AnimAttackLunge;
	UPROPERTY() FString AnimSpit;
	UPROPERTY() FString AnimRamStuck;
	UPROPERTY() FString AnimHitFront;
	UPROPERTY() FString AnimHitLeft;
	UPROPERTY() FString AnimHitRight;
	UPROPERTY() FString AnimStagger;
	UPROPERTY() FString AnimDeath;
	UPROPERTY() FString AnimSnap;
	UPROPERTY() FString AnimBlink;
	UPROPERTY() float WalkRefSpeedCmS = 107.f;
	UPROPERTY() float RunRefSpeedCmS = 492.f;
	UPROPERTY() float ChargeRefSpeedCmS = 656.f;
	UPROPERTY() FString JawBone;
	UPROPERTY() TArray<FString> TuskBones;
	UPROPERTY() TArray<FString> LidBones;
	UPROPERTY() TArray<FString> AntennaBones;
	UPROPERTY() float FootIkFadeStartCm = 1200.f;
	UPROPERTY() float FootIkMaxDistCm = 1800.f;
	/** Optional rest-pose local cm coordinates of the weakspot capsule (e.g. Shepherd02.json "capsule": [-6, 38, 144]). */
	UPROPERTY() TArray<float> CapsuleLocalPos;
	/** Optional bone & local offset for ranged/revive beam emission (e.g. Shepherd02 "gear" tip offset [6.7, 5.4, 63.4]). */
	UPROPERTY() FString BeamOriginBone;
	UPROPERTY() TArray<float> BeamOriginOffset;
	/** Optional point light for glowing weakspot capsules (read from JSON when present; off when capsule breaks or dies). */
	UPROPERTY() bool HasCapsuleLight = false;
	UPROPERTY() FString CapsuleLightBone;
	UPROPERTY() TArray<float> CapsuleLightOffset;
	UPROPERTY() TArray<float> CapsuleLightColor;
	UPROPERTY() float CapsuleLightIntensity = 375.f;
	UPROPERTY() float CapsuleLightRadiusCm = 115.f;
	UPROPERTY() float CapsuleLightSourceRadiusCm = 4.f;
	UPROPERTY() bool CapsuleLightInverseSquared = true;
	/** Optional distance-driven skeletal LOD switches in cm (e.g. Shepherd02/Shooter02: 12/40 m; Runner02: 25/40/80 m). */
	UPROPERTY() float Lod1DistanceCm = 0.f;
	UPROPERTY() float Lod2DistanceCm = 0.f;
	UPROPERTY() float Lod3DistanceCm = 0.f;
	/** Optional linear-RGB dye material parameter & slot names for morph variants (Runner02: "Dye" on M_Husk_Carapace/Ivory/Lining). */
	UPROPERTY() FString DyeParameterName = TEXT("Dye");
	UPROPERTY() TArray<FString> DyeMaterialSlots;
	UPROPERTY() TArray<FOutpostEnemyMorphVariantDef> MorphVariants;
	/** Optional firearm muzzle & single-shot sequence metadata (Shooter02.json: gear bone, muzzle [164.3, -24, 96], shot frame 32, reload 1.8 s). */
	UPROPERTY() FString MuzzleBone;
	UPROPERTY() TArray<float> MuzzleBoneOffset;
	UPROPERTY() TArray<float> MuzzleLocalPos;
	UPROPERTY() int32 ShotFrame = 0;
	UPROPERTY() float ReloadSeconds = 0.f;
	/** Optional static mesh path for non-skeletal props/targets (e.g. N17 range_target SM_Side_RangeTarget). */
	UPROPERTY() FString StaticMeshPath;
	/** Optional static egg-cluster state meshes, weakspot & pulse curve (BroodEgg02.json: Whole/Open/Broken, weak (0,0,73) r=13 before 1.5x). */
	UPROPERTY() FString EggMeshWholePath;
	UPROPERTY() FString EggMeshOpenPath;
	UPROPERTY() FString EggMeshBrokenPath;
	UPROPERTY() TArray<float> EggWeakspotLocalPos;
	UPROPERTY() float EggWeakspotRadiusCm = 0.f;
	UPROPERTY() float EggPulseFps = 30.f;
	UPROPERTY() float EggPulseWindowSeconds = 2.4f;
	UPROPERTY() float EggRemainsLifetimeSeconds = 3.2f;
	UPROPERTY() float EggRemainsFadeSeconds = 1.5f;
	UPROPERTY() FString EggGermMaterialSlot = TEXT("M_Brood_Germ");
	UPROPERTY() FString EggEmissionParamName = TEXT("Emission");
	UPROPERTY() TArray<FOutpostEggPulseKeyDef> EggPulseKeys;
	/** C11: Expected number of authored bone hit zones for this model (0 when placeholder-only). */
	UPROPERTY() int32 ExpectedPartCount = 0;
	UPROPERTY() TArray<FOutpostEnemyNamedClipDef> NamedClips;
	UPROPERTY() TArray<FOutpostEnemyBoneHitZoneDef> HitZones;
	UPROPERTY() TArray<FOutpostEnemyFootIkLegDef> FootIkLegs;

	const FOutpostEnemyNamedClipDef* FindNamedClip(FName ClipId) const
	{
		if (ClipId.IsNone())
		{
			return nullptr;
		}
		const FString Wanted = ClipId.ToString();
		return NamedClips.FindByPredicate([&Wanted](const FOutpostEnemyNamedClipDef& Entry)
		{
			return Entry.ClipId.Equals(Wanted, ESearchCase::IgnoreCase);
		});
	}

	const FOutpostEnemyMorphVariantDef* FindMorphVariant(uint8 Index) const
	{
		if (MorphVariants.IsEmpty())
		{
			return nullptr;
		}
		return &MorphVariants[static_cast<int32>(Index) % MorphVariants.Num()];
	}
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
	/** Behavior role: "melee", "spitter", "shepherd", "shooter", "ranged", "boss", or "boss_egg". */
	UPROPERTY() FString Role = TEXT("melee");
	/** Placeholder silhouette preset: "beetle", "spitter", "humanoid_staff", "humanoid_rifle", "porter", "broodmother". */
	UPROPERTY() FString VisualStyle = TEXT("beetle");
	/** Secondary RGB accent color for role silhouettes (acid sac, amber capsule, staff/rifle, custom parts). */
	UPROPERTY() TArray<float> AccentColor;
	/** Optional data-only part transforms/colors for defining new visual forms purely in enemies.json. */
	UPROPERTY() TArray<FOutpostEnemyPartOverride> PartOverrides;
	/** Optional real skeletal model + animations + bone hit zones + U5 Foot IK; absent assets fall back to placeholders. */
	UPROPERTY() FOutpostEnemyModelDef Model;
	/** Attack IDs referencing Content/Data/attacks.json. Empty uses classic melee bite. */
	UPROPERTY() TArray<FString> Attacks;
	/** Preferred combat standoff distance band in cm (0 = melee close-in). */
	UPROPERTY() float PreferredMinRange = 0.f;
	UPROPERTY() float PreferredMaxRange = 0.f;
	/** True when this enemy seeks cover between bursts and repositions after ShotsBeforeReposition shots. */
	UPROPERTY() bool UsesCover = false;
	UPROPERTY() int32 ShotsBeforeReposition = 0;
	/** True when this enemy can channel revival on non-dismembered fallen allies. */
	UPROPERTY() bool CanRevive = false;
	UPROPERTY() float ReviveRange = 0.f;
	UPROPERTY() float ReviveSeconds = 0.f;
	UPROPERTY() float ReviveCooldown = 0.f;
	/** True when Part 9 (role accessory, e.g. Shepherd amber capsule or Spitter acid sac) is a destructible weakspot. */
	UPROPERTY() bool HasWeakspotAccessory = false;
	UPROPERTY() float AccessoryHealth = 0.f;
	/** Lateral flanking tendency during approach (0 = straight chase, 1 = wide flanking arc). */
	UPROPERTY() float FlankWeight = 0.65f;
	/** Corpse damage or killing-blow overkill required to dismember a fallen body so a Shepherd cannot revive it. */
	UPROPERTY() float DismemberDamage = 45.f;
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
	const TArray<FOutpostAttackDef>& Attacks() const { return AttackFile.Attacks; }
	const FOutpostAttackDef* FindAttack(const FString& AttackId) const;
	const TArray<FOutpostBossDef>& Bosses() const { return BossFile.Bosses; }
	const FOutpostBossDef* FindBossById(const FString& BossId) const;
	int32 FindBossIndexById(const FString& BossId) const;
	int32 FindBossIndexByQuestTag(FName QuestTag) const;
	int32 FindEnemyIndex(const FString& EnemyId) const;

private:
	UPROPERTY() FOutpostWeaponFile WeaponFile;
	UPROPERTY() FOutpostEnemyFile EnemyFile;
	UPROPERTY() FOutpostAttackFile AttackFile;
	UPROPERTY() FOutpostBossFile BossFile;
};
