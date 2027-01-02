#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "OutpostDroneData.generated.h"

/** Size class derived from largest blueprint dimension in cm (S <= 100, M <= 220, L <= 550). */
UENUM()
enum class EOutpostDroneSizeClass : uint8
{
	Small = 0,
	Medium = 1,
	Large = 2,
};

/** Implemented companion behaviors (D01 Mote, D14 Gleaner, D12 Watchbill; others remain data-ready). */
UENUM()
enum class EOutpostDroneBehavior : uint8
{
	None = 0,
	Mote = 1,
	Gleaner = 2,
	Watchbill = 3,
};

/** Validation result for a drone blueprint + part selection (drohnen.md & baukasten.md rules). */
UENUM()
enum class EOutpostDroneValidationError : uint8
{
	Valid = 0,
	UnknownBlueprint,
	MissingRequiredSlot,
	UnknownPart,
	FixedHullNotSwappable,
	WrongPartSeries,
	PartNotAllowedForBlueprint,
	WingPartOnRotorcraft,
	RotorDriveOnFixedWing,
	SizeClassMismatch,
	BellyConflict,
	OverweightForDrive,
	CenterOfMassOutOfBounds,
	ModelNotAvailable,
};

/** One chosen part for one swappable blueprint slot (replicated & serializable). */
USTRUCT()
struct FOutpostDroneSlotSelection
{
	GENERATED_BODY()

	UPROPERTY() FName SlotId = NAME_None;
	UPROPERTY() FName PartId = NAME_None;

	bool operator==(const FOutpostDroneSlotSelection& Other) const
	{
		return SlotId == Other.SlotId && PartId == Other.PartId;
	}
	bool operator!=(const FOutpostDroneSlotSelection& Other) const { return !(*this == Other); }
};

/** Static modular part definition from Content/Data/drones.json (F01..T10, 100 parts total). */
struct FOutpostDronePartDef
{
	FName Id = NAME_None;
	FName Series = NAME_None;
	FName Key = NAME_None;
	FString NameEn;
	FString NameDe;
	TArray<EOutpostDroneSizeClass> AllowedSizeClasses;
	float MassKg = 0.f;
	float LiftKg = 0.f;
	FVector LocalComCm = FVector::ZeroVector;
	bool bWingOnly = false;
	bool bRotorDrive = false;
	bool bIsWinch = false;
	bool bIsWeapon = false;
	FString ProEn;
	FString ProDe;
	FString ConEn;
	FString ConDe;
	TMap<FName, float> StatModifiers;
	FString MeshAssetPath;

	bool SupportsSizeClass(EOutpostDroneSizeClass SizeClass) const
	{
		return AllowedSizeClasses.Contains(SizeClass);
	}
};

/** One swappable attachment slot on a drone blueprint (2 to 4 visible swap slots per plan). */
struct FOutpostDroneSwapSlotDef
{
	FName SlotId = NAME_None;
	FName Series = NAME_None;
	FName DefaultPartId = NAME_None;
	TArray<FName> AllowedPartIds;
};

/** Original profession ingredient stored in data (for when Engineering/Mining/Analysis land). */
struct FOutpostDroneIngredientDef
{
	FName IngredientId = NAME_None;
	int32 Count = 1;
};

/** Current playable crafting cost using existing items.json supplies (e.g. eisen, kupfer, munition). */
struct FOutpostDroneProvisionalCostDef
{
	FName ItemDefId = NAME_None;
	int32 Count = 1;
};

/** Data-driven 3D model, modular follower parts, animations and socket hooks for one drone blueprint. */
struct FOutpostDroneModelDef
{
	bool bModelExported = false;
	FString FrameMeshPath;
	TMap<FName, FString> PartMeshPaths;
	/** Optional per-part-ID SkeletalMesh paths (e.g. "F01" -> "/Game/Drones/Mote/Parts/SK_MT_Face_LOD0..."). */
	TMap<FName, FString> VariantMeshPaths;
	TMap<FName, FString> ClipPaths;
	FString SkyMeshPath;
	FName LightSocketBone = NAME_None;
	FName MuzzleSocketBone = NAME_None;
	FString WeaponMeshPath;
};

/** One drone blueprint D01..D30 parsed from Content/Data/drones.json. */
struct FOutpostDroneBlueprintDef
{
	FName Id = NAME_None;
	FName ItemDefId = NAME_None;
	FString Name;
	int32 Level = 10;
	int32 SizeCm = 24;
	EOutpostDroneSizeClass SizeClass = EOutpostDroneSizeClass::Small;
	FName DriveLayout = NAME_None;
	int32 DriveCount = 4;
	bool bFixedWing = false;
	FName FixedHullId = NAME_None;
	FName DefaultDriveId = NAME_None;
	FName FixedBellyId = NAME_None;
	TArray<FVector2D> DriveAnchorsCm;
	FString SignatureEn;
	FString SignatureDe;
	FString RoleEn;
	FString RoleDe;
	EOutpostDroneBehavior Behavior = EOutpostDroneBehavior::None;
	bool bImplementedCompanion = false;
	bool bHasRealLight = false;
	int32 MaxRealLights = 0;
	float CooldownSeconds = 20.f;
	FName UnlockSource = NAME_None;
	FString UnlockHintEn;
	FString UnlockHintDe;
	TArray<FOutpostDroneSwapSlotDef> SwapSlots;
	TArray<FOutpostDroneIngredientDef> OriginalIngredients;
	TArray<FOutpostDroneProvisionalCostDef> ProvisionalCost;
	FOutpostDroneModelDef Model;

	const FOutpostDroneSwapSlotDef* FindSwapSlot(FName SlotId) const
	{
		for (const FOutpostDroneSwapSlotDef& Slot : SwapSlots)
		{
			if (Slot.SlotId == SlotId)
			{
				return &Slot;
			}
		}
		return nullptr;
	}
};

/** Detailed result of validating a blueprint + part configuration on server or in the workbench UI. */
struct FOutpostDroneValidationResult
{
	bool bValid = false;
	EOutpostDroneValidationError Error = EOutpostDroneValidationError::UnknownBlueprint;
	FName OffendingSlotId = NAME_None;
	FName OffendingPartId = NAME_None;
	FString ReasonEn;
	FString ReasonDe;
	float TotalMassKg = 0.f;
	float TotalLiftKg = 0.f;
	float MassLiftRatio = 0.f;
	FVector2D CenterOfMassCm = FVector2D::ZeroVector;
	TMap<FName, float> EffectiveModifiers;
	/** Authoritative canonical selections ordered strictly by Blueprint.SwapSlots (never raw client input). */
	TArray<FOutpostDroneSlotSelection> CanonicalSelections;

	float GetModifier(FName Key, float DefaultValue = 0.f) const
	{
		const float* Found = EffectiveModifiers.Find(Key);
		return Found ? *Found : DefaultValue;
	}
};

class UOutpostDroneDatabase;
class UOutpostInventoryComponent;

/** Pure, unit-testable blueprint validation, mass/CoM balance, build-code and model-availability rules. */
namespace OutpostDroneRules
{
	/** Deterministic compact serialization, e.g. "D01|back=A01;foot=B01;nose=F01". */
	FString EncodeBuildCode(FName PlanId, const TArray<FOutpostDroneSlotSelection>& Selections);

	/** Parses a build code back into PlanId and sorted slot selections. */
	bool DecodeBuildCode(const FString& BuildCode, FName& OutPlanId, TArray<FOutpostDroneSlotSelection>& OutSelections);

	/** Builds the default valid slot selections for Blueprint. */
	TArray<FOutpostDroneSlotSelection> BuildDefaultSelections(const FOutpostDroneBlueprintDef& Blueprint);

	/** Returns true when a blueprint has a real imported 3D model package on disk (no placeholders in live game). */
	bool IsModelPackageAvailable(const FOutpostDroneModelDef& Model, bool bAllowUnimportedModelsForTests = false);

	/** Database-aware check for whether Blueprint's 3D model is installed (cached, honors test simulation hooks). */
	bool IsBlueprintModelInstalled(const UOutpostDroneDatabase& Db, const FOutpostDroneBlueprintDef& Blueprint);

	/** True iff Blueprint BOTH has an installed 3D model AND an implemented in-game companion behavior. */
	bool IsBlueprintPlayableInGame(const UOutpostDroneDatabase& Db, const FOutpostDroneBlueprintDef& Blueprint);

	/**
	 * Resolves the concrete SkeletalMesh paths for every modular visual slot + optional mounted weapon
	 * using the chosen swap parts in Selections (shared by workbench preview and replicated companion actors).
	 */
	void ResolvePartMeshPathsForConfiguration(
		const UOutpostDroneDatabase& Db,
		const FOutpostDroneBlueprintDef& Blueprint,
		const TArray<FOutpostDroneSlotSelection>& Selections,
		TMap<FName, FString>& OutPartMeshes,
		FString& OutWeaponMeshPath);

	/**
	 * Returns true iff PartId has an installed 3D model for Blueprint/SlotId.
	 * Alternate (non-default) swap parts without an installed 3D mesh are strictly hidden and unbuildable in live play.
	 */
	bool IsSwapPartModelAvailable(
		const UOutpostDroneDatabase& Db,
		const FOutpostDroneBlueprintDef& Blueprint,
		FName SlotId,
		FName PartId);

	/** Returns all parts for SlotId that may be offered (in shipping/live play strictly filtered to modeled parts). */
	TArray<FName> GetAvailableSwapPartsForSlot(
		const UOutpostDroneDatabase& Db,
		const FOutpostDroneBlueprintDef& Blueprint,
		FName SlotId,
		bool bIncludeMissingModels = false);

	/**
	 * Ensures story-driven blueprint unlocks on the server (idempotent, works for direct kills AND late-joiners):
	 * - D01 Mote: always unlocked at Bodkin's bench
	 * - D14 Gleaner: guaranteed after The Porter is defeated
	 * - D12 Watchbill: unlocked after the Great Wave (H7)
	 */
	int32 SyncStoryBlueprintUnlocks(
		UOutpostInventoryComponent& Inventory,
		bool bPorterDefeated,
		bool bGreatWaveCompleted);

	/**
	 * Validates Blueprint + Selections against all drohnen.md & baukasten.md rules:
	 * fixed hull, slot membership, series, wing/rotor compatibility, size class, belly winch/weapon exclusion,
	 * <= 80% mass-to-lift ratio, center of mass inside inner half of drive polygon, and optional live 3D model check.
	 */
	FOutpostDroneValidationResult ValidateConfiguration(
		const UOutpostDroneDatabase& Db,
		FName PlanId,
		const TArray<FOutpostDroneSlotSelection>& Selections,
		bool bRequireModelInstalled,
		bool bAllowUnimportedModelsForTests = false);

	/** Returns localized EN/DE explanation for any blocked or valid configuration. */
	FString FormatValidationReason(const FOutpostDroneValidationResult& Result, bool bGerman);

	/** Formats short size-class code ("S", "M", "L"). */
	FString FormatSizeClassCode(EOutpostDroneSizeClass SizeClass);

	/** Formats drive summary (e.g. "4R", "8R", "F"). */
	FString FormatDriveBadge(const FOutpostDroneBlueprintDef& Blueprint);
}

/**
 * Loads Content/Data/drones.json once per GameInstance (server and client)
 * and serves all 30 drone blueprints, 100 modular parts and build rules.
 */
UCLASS()
class UOutpostDroneDatabase : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	static const UOutpostDroneDatabase* Find(const UObject* WorldContext);
	static UOutpostDroneDatabase* FindMutable(const UObject* WorldContext);

	bool LoadFromFile(const FString& FilePath, FString* OutError = nullptr);
	bool IsLoaded() const { return bLoaded; }

	int32 BlueprintCount() const { return BlueprintList.Num(); }
	int32 PartCount() const { return PartsById.Num(); }

	const FOutpostDroneBlueprintDef* FindBlueprint(FName PlanId) const;
	const FOutpostDroneBlueprintDef* FindBlueprintByItemDefId(FName ItemDefId) const;
	const FOutpostDronePartDef* FindPart(FName PartId) const { return PartsById.Find(PartId); }

	const TArray<FOutpostDroneBlueprintDef>& Blueprints() const { return BlueprintList; }
	const TArray<FName>& DefaultUnlockedBlueprints() const { return DefaultUnlockedList; }
	float MaxMassLiftRatio() const { return MaxMassLiftRatioValue; }
	int32 MaxRealLightsPerDrone() const { return MaxRealLightsValue; }

	/** Cached package existence probe so DoesPackageExist is queried at most once per asset path. */
	bool DoesAssetPackageExistCached(const FString& ObjectOrPackagePath) const;
	int32 GetPackageExistsCacheSizeForTests() const { return PackageExistsCache.Num(); }

	/**
	 * Strictly false in gameplay & Shipping so drones without real imported UE packages cannot be crafted.
	 * Automation tests without cooked .uasset files may toggle these explicitly to test companion & filtering rules.
	 */
	void SetAllowUnimportedModelsForTests(bool bAllow) { bAllowUnimportedModelsForTests = bAllow; }
	bool AllowUnimportedModelsForTests() const { return bAllowUnimportedModelsForTests; }
	void SetAllowUnmodeledSwapPartsForTests(bool bAllow) { bAllowUnmodeledSwapPartsForTests = bAllow; }
	bool AllowUnmodeledSwapPartsForTests() const { return bAllowUnmodeledSwapPartsForTests; }
	void SetSimulatedInstalledModelPlansForTests(const TSet<FName>& PlanIds) { SimulatedInstalledModelPlansForTests = PlanIds; }
	bool HasSimulatedInstalledModelForTests(FName PlanId) const { return SimulatedInstalledModelPlansForTests.Contains(PlanId); }
	void SetSimulatedInstalledPartModelsForTests(FName PlanId, const TSet<FName>& PartIds) { SimulatedInstalledPartsByPlanForTests.Add(PlanId, PartIds); }
	bool HasSimulatedInstalledPartModelForTests(FName PlanId, FName PartId) const
	{
		const TSet<FName>* Found = SimulatedInstalledPartsByPlanForTests.Find(PlanId);
		return Found != nullptr && Found->Contains(PartId);
	}
	void SetSimulatedVariantMeshPathForTests(FName PlanId, FName PartId, const FString& MeshPath)
	{
		SimulatedVariantMeshPathsForTests.Add(FString::Printf(TEXT("%s|%s"), *PlanId.ToString(), *PartId.ToString()), MeshPath);
	}
	FString GetSimulatedVariantMeshPathForTests(FName PlanId, FName PartId) const
	{
		const FString* Found = SimulatedVariantMeshPathsForTests.Find(FString::Printf(TEXT("%s|%s"), *PlanId.ToString(), *PartId.ToString()));
		return Found ? *Found : FString();
	}
	void ClearSimulatedModelsForTests()
	{
		SimulatedInstalledModelPlansForTests.Reset();
		SimulatedInstalledPartsByPlanForTests.Reset();
		SimulatedVariantMeshPathsForTests.Reset();
		PackageExistsCache.Reset();
	}

private:
	bool bLoaded = false;
	bool bAllowUnimportedModelsForTests = false;
	bool bAllowUnmodeledSwapPartsForTests = false;
	TSet<FName> SimulatedInstalledModelPlansForTests;
	TMap<FName, TSet<FName>> SimulatedInstalledPartsByPlanForTests;
	TMap<FString, FString> SimulatedVariantMeshPathsForTests;
	mutable TMap<FString, bool> PackageExistsCache;
	float MaxMassLiftRatioValue = 0.80f;
	int32 MaxRealLightsValue = 1;

	TArray<FOutpostDroneBlueprintDef> BlueprintList;
	TMap<FName, int32> BlueprintIndexById;
	TMap<FName, int32> BlueprintIndexByItemDefId;
	TMap<FName, FOutpostDronePartDef> PartsById;
	TArray<FName> DefaultUnlockedList;
};
