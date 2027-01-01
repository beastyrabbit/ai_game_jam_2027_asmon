#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "OutpostCharacter.h"
#include "OutpostMap.h"
#include "Styling/SlateBrush.h"
#include "OutpostHud.generated.h"

class SOutpostHudWidget;
class UGameViewportClient;
class ULocalPlayer;
class UTexture2D;

/** Combat HUD presentation style. Additional styles ("Bar", painted) bind to the same FOutpostHudSnapshot. */
UENUM()
enum class EOutpostHudVariant : uint8
{
	Line,
	Bar,
};

/** Ammunition display mode supported by clean styles. */
UENUM()
enum class EOutpostHudAmmoMode : uint8
{
	Both,
	Number,
	Bars,
};

/** Movement posture shown in the HUD. */
UENUM()
enum class EOutpostHudStance : uint8
{
	Standing,
	Crouching,
	Prone,
};

UENUM()
enum class EOutpostHudSkillState : uint8
{
	Ready,
	Next,
	Cooldown,
	Done,
	Locked,
};

USTRUCT()
struct FOutpostHudColorConfig
{
	GENERATED_BODY()

	UPROPERTY() TArray<float> Ink = { 1.f, 0.973f, 0.918f, 1.f };
	UPROPERTY() TArray<float> Accent = { 1.f, 0.761f, 0.278f, 1.f };
	UPROPERTY() TArray<float> Danger = { 1.f, 0.384f, 0.282f, 1.f };
	UPROPERTY() TArray<float> Shadow = { 0.043f, 0.039f, 0.035f, 1.f };

	static FLinearColor ToLinearColor(const TArray<float>& Rgba, const FLinearColor& Fallback)
	{
		if (Rgba.Num() == 4)
		{
			return FLinearColor(Rgba[0], Rgba[1], Rgba[2], Rgba[3]);
		}
		if (Rgba.Num() == 3)
		{
			return FLinearColor(Rgba[0], Rgba[1], Rgba[2], 1.f);
		}
		return Fallback;
	}
};

USTRUCT()
struct FOutpostHudSizesConfig
{
	GENERATED_BODY()

	UPROPERTY() float HealthWidth = 372.f;
	UPROPERTY() float HealthHeight = 8.f;
	UPROPERTY() float AmmoWidth = 372.f;
	UPROPERTY() float AmmoBarHeight = 14.f;
	UPROPERTY() float AmmoContinuousHeight = 8.f;
	UPROPERTY() int32 AmmoIndividualMax = 40;
	UPROPERTY() float WeaponWidth = 210.f;
	UPROPERTY() float SecondWeaponWidth = 72.f;
	UPROPERTY() float PistolWidth = 32.f;
	UPROPERTY() float DodgeWidth = 44.f;
	UPROPERTY() float DodgeHeight = 5.f;
	UPROPERTY() float DodgeGap = 8.f;
	UPROPERTY() float StatusIconSize = 28.f;
	UPROPERTY() float StatusStep = 62.f;
	UPROPERTY() float SkillStep = 66.f;
	UPROPERTY() float SkillIconSize = 38.f;
	UPROPERTY() float SkillGroupGap = 14.f;
	UPROPERTY() float MinimapRadius = 88.f;
	UPROPERTY() float MinimapRangeCm = 4500.f;
	UPROPERTY() float DamageArcRadius = 190.f;
	UPROPERTY() float BottomShadeHeight = 280.f;
};

USTRUCT()
struct FOutpostHudSkillConfig
{
	GENERATED_BODY()

	UPROPERTY() int32 Slot = 1;
	UPROPERTY() FString KeyLabel;
	UPROPERTY() FString Icon;
	UPROPERTY() FString State = TEXT("ready");
	UPROPERTY() float CooldownSeconds = 0.f;
	UPROPERTY() int32 Charges = -1;
	UPROPERTY() int32 MaxCharges = 0;
};

USTRUCT()
struct FOutpostHudStatusConfig
{
	GENERATED_BODY()

	UPROPERTY() FString Icon;
	UPROPERTY() bool Good = true;
	UPROPERTY() float RemainingSeconds = 0.f;
};

USTRUCT()
struct FOutpostHudQuestConfig
{
	GENERATED_BODY()

	UPROPERTY() FString MainKey;
	UPROPERTY() FString SubKey;
	UPROPERTY() TArray<float> TargetWorldPos;
};

USTRUCT()
struct FOutpostHudLocEntry
{
	GENERATED_BODY()

	UPROPERTY() FString Key;
	UPROPERTY() FString En;
	UPROPERTY() FString De;
};

USTRUCT()
struct FOutpostHudConfig
{
	GENERATED_BODY()

	UPROPERTY() FString Variant = TEXT("line");
	UPROPERTY() FString AmmoDisplay = TEXT("both");
	UPROPERTY() float ScalePercent = 100.f;
	UPROPERTY() float ReferenceHeight = 1080.f;
	UPROPERTY() float SafeMarginX = 64.f;
	UPROPERTY() float SafeMarginY = 52.f;
	UPROPERTY() FString FontFile = TEXT("Fonts/LibreFranklin[wght].ttf");
	UPROPERTY() FOutpostHudColorConfig Colors;
	UPROPERTY() FOutpostHudSizesConfig Sizes;
	UPROPERTY() TArray<FOutpostHudSkillConfig> Skills;
	UPROPERTY() TArray<FOutpostHudStatusConfig> Statuses;
	UPROPERTY() FOutpostHudQuestConfig Quest;
	UPROPERTY() TArray<FOutpostHudLocEntry> Localization;
};

/** Style-independent skill slot state rendered by any HUD variant. */
struct FOutpostHudSkillSnapshot
{
	int32 Slot = 1;
	FString KeyLabel;
	FName Icon = NAME_None;
	EOutpostHudSkillState State = EOutpostHudSkillState::Ready;
	float CooldownSeconds = 0.f;
	int32 Charges = -1;
	int32 MaxCharges = 0;
};

/** Style-independent buff/debuff indicator rendered by any HUD variant. */
struct FOutpostHudStatusSnapshot
{
	FName Icon = NAME_None;
	bool bGood = true;
	float RemainingSeconds = 0.f;
};

/** Complete, variant-independent per-frame HUD and map data snapshot. */
struct FOutpostHudSnapshot
{
	bool bValid = false;
	bool bAlive = true;
	bool bUsingGraybox = true;
	bool bShowPlaceholders = false;

	// Health & posture
	float Health = 100.f;
	float MaxHealth = 100.f;
	float GhostHealth = 100.f;
	bool bLowHealth = false;
	EOutpostHudStance Stance = EOutpostHudStance::Standing;
	float DodgeCharges[2] = { 1.f, 1.f };

	// Active weapon & sets
	FName ActiveSilhouette = TEXT("carbine");
	FName SecondSilhouette = TEXT("heavy");
	FName PistolSilhouette = TEXT("pistol");
	int32 Magazine = 30;
	int32 MagazineCapacity = 30;
	int32 Reserve = 240;
	int32 SpareMagazines = 0;
	bool bLowAmmo = false;
	bool bReloading = false;
	float ReloadShare = 0.f;
	FText WeaponName;

	// Reticle, hits & damage direction
	float SpreadDegrees = 1.f;
	float FovDegrees = 90.f;
	EOutpostHitMark HitMark = EOutpostHitMark::None;
	float HitMarkAge = 100.f;
	float HurtAge = 100.f;
	float DamageAngleDegrees = 0.f;
	bool bHasDamageDirection = false;

	// Skills 1..9 & statuses (empty in Shipping until gameplay systems bind real data)
	TArray<FOutpostHudSkillSnapshot> Skills;
	TArray<FOutpostHudStatusSnapshot> Statuses;

	// Shared Minimap & World Map state (same layer, coordinates and markers)
	EOutpostMapLayer ActiveMapLayer = EOutpostMapLayer::Outside;
	FVector2f PlayerWorldXYCm = FVector2f::ZeroVector;
	float PlayerYawDegrees = 0.f;
	float MinimapDiameterCm = 17600.f;
	bool bWorldMapOpen = false;
	TArray<FOutpostMapEntityMarker> MapMarkers;

	// Quest readout (hidden in Shipping when no live quest exists)
	FText QuestMain;
	FText QuestSub;
	float ObjectiveDistanceMeters = 0.f;
	bool bHasObjective = false;

	// Presentation controls
	EOutpostHudVariant Variant = EOutpostHudVariant::Line;
	EOutpostHudAmmoMode AmmoMode = EOutpostHudAmmoMode::Both;
	float ScalePercent = 100.f;

	// Optional debug readout (only drawn when outpost.HudDebug 1)
	bool bShowDebug = false;
	float SmoothedFps = 60.f;
	float PingMs = 0.f;
	float MouseSensitivity = 1.f;
	int32 Kills = 0;
};

/** Pure, unit-testable layout metrics computed for any resolution (16:9, 4K, 21:9) and HUD scale %. */
struct FOutpostHudRect
{
	float Left = 0.f;
	float Top = 0.f;
	float Width = 0.f;
	float Height = 0.f;

	float Right() const { return Left + Width; }
	float Bottom() const { return Top + Height; }

	bool Contains(const FVector2f& Point) const
	{
		return Point.X >= Left && Point.X <= Right() && Point.Y >= Top && Point.Y <= Bottom();
	}

	bool Overlaps(const FOutpostHudRect& Other) const
	{
		return Left < Other.Right() && Right() > Other.Left && Top < Other.Bottom() && Bottom() > Other.Top;
	}
};

struct FOutpostHudLayoutMetrics
{
	FVector2f Viewport = FVector2f(1920.f, 1080.f);
	float Scale = 1.f;
	float SafeLeft = 64.f;
	float SafeRight = 1856.f;
	float SafeTop = 52.f;
	float SafeBottom = 1028.f;
	float BaseLineY = 1004.f;

	FOutpostHudRect CenterClearZone;
	FOutpostHudRect HealthBlock;
	FOutpostHudRect SkillsBlock;
	FOutpostHudRect AmmoBlock;
	FOutpostHudRect MinimapBlock;
	FOutpostHudRect QuestBlock;
};

namespace OutpostHudLayout
{
	inline constexpr float MinScalePercent = 50.f;
	inline constexpr float MaxScalePercent = 150.f;

	/** True when the magazine should be rendered as individual round bars rather than a continuous line. */
	inline bool UseIndividualAmmoBars(int32 MagazineCapacity, int32 IndividualMax = 40)
	{
		return MagazineCapacity > 0 && MagazineCapacity <= IndividualMax;
	}

	/** Advances the red ghost-health trail smoothly after damage and resets immediately on heal/respawn. */
	inline float StepGhostHealth(float CurrentGhost, float CurrentHealth, float MaxHealth, float DeltaSeconds)
	{
		if (CurrentHealth >= CurrentGhost || (CurrentHealth <= 0.f && CurrentGhost <= 0.f))
		{
			return CurrentHealth;
		}
		const float Decay = FMath::Max(1.f, MaxHealth) * 0.28f * FMath::Max(0.f, DeltaSeconds);
		return FMath::Max(CurrentHealth, CurrentGhost - Decay);
	}

	/** Computes resolution-independent anchored layout boxes for 1080p, 1440p, 4K and 21:9 ultrawide. */
	FOutpostHudLayoutMetrics ComputeLayoutMetrics(const FVector2f& ViewportSize, const FOutpostHudConfig& Config, float ScalePercentOverride = -1.f);

	/** Registers all EN/DE localization keys from Config into Unreal's FTextLocalizationManager. */
	void RegisterLocalization(const FOutpostHudConfig& Config);

	/** Resolves a key in the "Outpost.Hud" namespace using Unreal's localization manager. */
	FText GetLocalizedText(const FString& Key, const FString& FallbackEnglish);

	/** Parses hud.json into OutConfig; returns false on missing/invalid JSON. */
	bool LoadConfigFromFile(const FString& FilePath, FOutpostHudConfig& OutConfig, FString* OutError = nullptr);
}

/**
 * Clean combat HUD ("Linie" default) + shared Minimap and full World Map ("M") in pure Slate (no binary .uasset files).
 * Reads game state into FOutpostHudSnapshot so later styles ("Leiste", painted) share the same data.
 */
UCLASS()
class AOutpostHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void DrawHUD() override;

	const FOutpostHudSnapshot& GetSnapshot() const { return Snapshot; }
	const FOutpostHudConfig& GetConfig() const { return Config; }
	const FOutpostMapConfig& GetMapConfig() const { return MapConfig; }
	bool IsWorldMapOpen() const { return bWorldMapOpen; }
	bool IsWorldMapInputActive() const;
	void SetWorldMapOpen(bool bOpen);

private:
	void LoadMapResources();
	void EnsureSlateHudAttached();
	void RemoveSlateHud();
	void PopulatePlaceholderSlots();
	void UpdateSnapshot(float DeltaSeconds);
	FName ResolveWeaponSilhouette(const FString& WeaponId) const;
	bool ResolveActorLayer(const AActor* Actor, EOutpostMapLayer& OutLayer) const;

	FOutpostHudConfig Config;
	FOutpostMapConfig MapConfig;
	FOutpostHudSnapshot Snapshot;
	FOutpostMapViewState WorldMapView;
	TSharedPtr<SOutpostHudWidget> HudWidget;
	TWeakObjectPtr<UGameViewportClient> AttachedViewport;
	TWeakObjectPtr<ULocalPlayer> AttachedLocalPlayer;

	UPROPERTY()
	TArray<TObjectPtr<UTexture2D>> LoadedMapTextures;

	FSlateBrush MapBrushes[static_cast<int32>(EOutpostMapLayer::Count)];

	EOutpostMapLayer ActiveMapLayer = EOutpostMapLayer::Outside;
	bool bHasInitialLayer = false;
	bool bWorldMapOpen = false;
	bool bPlaceholdersPopulated = false;

	float SmoothedFps = 60.f;
	float GhostHealth = 100.f;
	bool bWasDodging = false;
	float DodgeCooldownRemaining = 0.f;
	double NextShotTime = 3.0;
	FString LastAppliedCulture;
};
