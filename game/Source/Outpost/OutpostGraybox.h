#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "OutpostGraybox.generated.h"

class AActor;
class UMaterialInterface;
class UPointLightComponent;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;

struct FOutpostGrayboxBox
{
	FName Zone = NAME_None;
	FString Kind;
	FVector Center = FVector::ZeroVector;
	FVector Size = FVector::ZeroVector;
	float Yaw = 0.f;
	float Pitch = 0.f;
};

struct FOutpostGrayboxMarker
{
	FString Kind;
	FString Name;
	FVector Pos = FVector::ZeroVector;
	float Yaw = 0.f;
	bool bHasYaw = false;
};

struct FOutpostGrayboxOutside
{
	TArray<FName> ArrivalOpen;
	TArray<FName> OpenAfterH2;
	TArray<FName> OuterGates;
	FName RoofGate = NAME_None;
	TArray<FVector> Ladder;
};

struct FOutpostGrayboxLift
{
	FString Activate;
	TArray<FName> MovingZones;
	TArray<FName> OpenAtBottom;
	TArray<FName> OpenAtTop;
	TArray<FVector> Path;
};

/** Loads Content/Data/graybox.json on server and client and indexes boxes, gates and markers. */
UCLASS()
class UOutpostGrayboxData : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	static const UOutpostGrayboxData* Find(const UObject* WorldContext);
	static const UOutpostGrayboxData& Get(const UObject* WorldContext);

	bool IsLoaded() const { return bLoaded; }
	const TArray<FOutpostGrayboxBox>& Boxes() const { return AllBoxes; }
	const TArray<FOutpostGrayboxMarker>& Markers() const { return AllMarkers; }
	const TArray<FOutpostGrayboxMarker>& PlayerSpawns() const { return PlayerSpawnList; }
	const TArray<FOutpostGrayboxMarker>& EnemySpawns() const { return EnemySpawnList; }
	const TArray<FOutpostGrayboxMarker>& Lights() const { return LightList; }
	const FOutpostGrayboxOutside& Outside() const { return OutsideData; }
	const FOutpostGrayboxLift& Lift() const { return LiftData; }
	const TArray<FName>& GateZones() const { return GateZoneList; }

	bool IsGateZone(FName Zone) const;
	bool IsOpenAtArrival(FName Zone) const;
	bool IsOuterGate(FName Zone) const;
	const TArray<FOutpostGrayboxBox>* FindGateBoxes(FName Zone) const;
	const FOutpostGrayboxMarker* FindDefaultPlayerSpawn() const;
	const FOutpostGrayboxMarker* FindPlayerSpawn(const FString& Query) const;

private:
	bool LoadFromDisk();
	bool ClassifyGateZone(FName Zone) const;

	bool bLoaded = false;
	FString Units;
	FOutpostGrayboxOutside OutsideData;
	FOutpostGrayboxLift LiftData;
	TArray<FOutpostGrayboxBox> AllBoxes;
	TArray<FOutpostGrayboxMarker> AllMarkers;
	TArray<FOutpostGrayboxMarker> PlayerSpawnList;
	TArray<FOutpostGrayboxMarker> EnemySpawnList;
	TArray<FOutpostGrayboxMarker> LightList;
	TArray<FName> GateZoneList;
	TMap<FName, TArray<FOutpostGrayboxBox>> GateBoxMap;
};

namespace OutpostGraybox
{
	/** Color scheme matching art-source/world/build_graybox.py. */
	FLinearColor ColorForKind(const FString& Kind);

	/** Loads the basic cube mesh used for graybox blocks. */
	UStaticMesh* LoadCubeMesh();

	/** Creates or reuses a per-kind dynamic material owned by Owner. Returns null on dedicated servers. */
	UMaterialInterface* GetKindMaterial(AActor* Owner, const FString& Kind, TMap<FString, UMaterialInterface*>& Cache);

	/** Adds one box mesh with BlockAll collision, exact graybox transform, and Box.Zone tagged on the component. */
	UStaticMeshComponent* AddBoxComponent(AActor* Owner, USceneComponent* Parent, const FOutpostGrayboxBox& Box, UStaticMesh* CubeMesh, UMaterialInterface* Material);

	/** Formats the component tag storing Box.Zone on graybox mesh components. */
	FName MakeZoneTag(FName Zone);

	/** Extracts Box.Zone from a graybox component's tags, or NAME_None if not tagged. */
	FName FindComponentZone(const UPrimitiveComponent* Component);

	/** Builds all non-gate boxes, outdoor atmosphere and room lights onto Owner/Root. Optionally indexes box meshes by zone and collects placeholder room lights. */
	bool BuildStaticArena(
		AActor* Owner,
		USceneComponent* Root,
		int32& OutStaticBoxCount,
		TMap<FName, TArray<TObjectPtr<UStaticMeshComponent>>>* OutZoneMeshes = nullptr,
		TArray<TObjectPtr<UPointLightComponent>>* OutGrayboxLights = nullptr);

	/** Resolves whether to load the graybox (true) or the shooting range (false) from URL options and outpost.Room. */
	bool ResolveUseGraybox(const FString& OptionsString);

	/** Parses a room name ("graybox" or "range") into true (graybox) / false (shooting range). */
	bool ParseRoomArg(const FString& Value, bool& bOutUseGraybox);

	/** Returns the current value of the outpost.Room console variable. */
	FString GetRoomCVar();
}
