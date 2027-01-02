#include "OutpostScene.h"

#include "Algo/Sort.h"
#include "Algo/StableSort.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/LocalFogVolumeComponent.h"
#include "Components/LocalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "NavigationSystem.h"
#include "OutpostGameMode.h"
#include "OutpostGate.h"
#include "OutpostGraybox.h"
#include "OutpostLift.h"
#include "OutpostQuality.h"
#include "OutpostQuest.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

static TAutoConsoleVariable<FString> CVarVisualMode(
	TEXT("outpost.VisualMode"),
	FString(TEXT("real")),
	TEXT("Switches world visuals between 'real' (imported modular world, fallback to graybox per missing asset) and 'graybox' (comparison mode)"));

static TAutoConsoleVariable<int32> CVarLoadKernPlants(
	TEXT("outpost.LoadKernPlants"),
	0,
	TEXT("0 (default): skip supplementary kern forest & Wahrzeichen; 1: load dynamic Baumgruppen+Kernflecken (or fixed kern.json) + Wahrzeichen + Nebel.json"));

static TAutoConsoleVariable<int32> CVarKernForestDynamic(
	TEXT("outpost.KernForestDynamic"),
	1,
	TEXT("1 (default): when Baumgruppen.json and Kernflecken.json exist, stream trees & ground patches dynamically by camera and quality tier instead of fixed kern.json; 0: force fixed kern.json"));

static TAutoConsoleVariable<int32> CVarKernQualityTier(
	TEXT("outpost.KernQualityTier"),
	-1,
	TEXT("Kernwald quality tier: -1 = follow UOutpostQualitySubsystem (default: 0->0, 1->1, 2/3->2); 0 = Niedrig, 1 = Mittel, 2 = Hoch"));

static TAutoConsoleVariable<int32> CVarKernDegradeStage(
	TEXT("outpost.KernDegradeStage"),
	-1,
	TEXT("Kernwald frame-rate fallback stage: -1 = auto from frame time/AutoScale; 0 = none, 1 = drop attachments + trim fog, 2 = shorten far islands + hide fog, 3 = lower ground patch tier, 4 = tighten tree LODs"));

static TAutoConsoleVariable<int32> CVarKernMaxBucketUpdatesPerFrame(
	TEXT("outpost.KernMaxBucketUpdatesPerFrame"),
	6,
	TEXT("Max dynamic Kernwald HISM buckets updated per frame during normal movement to prevent frame hitches"));

static TAutoConsoleVariable<int32> CVarKernMaxInstancesPerFrame(
	TEXT("outpost.KernMaxInstancesPerFrame"),
	3500,
	TEXT("Soft instance-count budget per frame when staggering dynamic Kernwald HISM rebuilds"));

static TAutoConsoleVariable<int32> CVarKernFogEnabled(
	TEXT("outpost.KernFogEnabled"),
	1,
	TEXT("1 (default): show soft ground mist bands from Plants/Nebel.json; 0: hide"));

static TAutoConsoleVariable<float> CVarKernFogDensityScale(
	TEXT("outpost.KernFogDensityScale"),
	1.0f,
	TEXT("Global density multiplier for Plants/Nebel.json local fog volume bands for visual matching against Blender"));

static TAutoConsoleVariable<float> CVarPointLightScale(
	TEXT("outpost.PointLightScale"),
	1.0f,
	TEXT("Shared Candela multiplier for all W3 kind='point' lights (auftrag-licht.md: single factor for all point lights)"));

static TAutoConsoleVariable<float> CVarLegacyLightScale(
	TEXT("outpost.LegacyLightScale"),
	1.0f,
	TEXT("Shared intensity multiplier for legacy powerW scene lights"));

static TAutoConsoleVariable<int32> CVarEnablePointLights(
	TEXT("outpost.EnablePointLights"),
	1,
	TEXT("1 (default): enable W3 kind='point' per-lamp lights; 0: disable for before/after visual and performance comparison"));

static TAutoConsoleVariable<int32> CVarEnableWallSeamLights(
	TEXT("outpost.EnableWallSeamLights"),
	1,
	TEXT("1 (default): enable short Wandfuge wall-seam lights; 0: hide them to measure/reclaim GPU budget"));

static TAutoConsoleVariable<float> CVarPointLightMaxDrawScale(
	TEXT("outpost.PointLightMaxDrawScale"),
	1.0f,
	TEXT("Global multiplier applied to W3 point light maxDrawCm draw distances"));

static TAutoConsoleVariable<int32> CVarCandleFlicker(
	TEXT("outpost.CandleFlicker"),
	1,
	TEXT("1 (default): gentle independent client-side flicker on Kerze point lights; 0: steady"));

static TAutoConsoleVariable<int32> CVarCoreOscillation(
	TEXT("outpost.CoreOscillation"),
	0,
	TEXT("1: enable K1 oscillateRollDeg swinging on speaker flags and lamps; 0: rest pose"));

namespace
{
	bool SceneReadVec3Array(const TArray<TSharedPtr<FJsonValue>>& Arr, FVector& Out)
	{
		if (Arr.Num() != 3)
		{
			return false;
		}
		double X = 0.0, Y = 0.0, Z = 0.0;
		if (!Arr[0].IsValid() || !Arr[1].IsValid() || !Arr[2].IsValid()
			|| !Arr[0]->TryGetNumber(X) || !Arr[1]->TryGetNumber(Y) || !Arr[2]->TryGetNumber(Z)
			|| !FMath::IsFinite(X) || !FMath::IsFinite(Y) || !FMath::IsFinite(Z))
		{
			return false;
		}
		Out = FVector(X, Y, Z);
		return true;
	}

	bool SceneReadVec3Field(const FJsonObject& Obj, const TCHAR* Field, FVector& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		return Obj.TryGetArrayField(Field, Arr) && Arr && SceneReadVec3Array(*Arr, Out);
	}

	bool SceneReadColorField(const FJsonObject& Obj, const TCHAR* Field, FLinearColor& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (!Obj.TryGetArrayField(Field, Arr) || !Arr || Arr->Num() < 3)
		{
			return false;
		}
		double R = 1.0, G = 1.0, B = 1.0;
		if (!(*Arr)[0]->TryGetNumber(R) || !(*Arr)[1]->TryGetNumber(G) || !(*Arr)[2]->TryGetNumber(B))
		{
			return false;
		}
		Out = FLinearColor(static_cast<float>(R), static_cast<float>(G), static_cast<float>(B), 1.f);
		return true;
	}

	bool SceneParseInstanceObject(const FJsonObject& Obj, FOutpostSceneInstance& Out)
	{
		FString MeshStr;
		if (!Obj.TryGetStringField(TEXT("mesh"), MeshStr) || MeshStr.IsEmpty())
		{
			return false;
		}
		if (!SceneReadVec3Field(Obj, TEXT("cm"), Out.PosCm))
		{
			return false;
		}
		Out.Mesh = FName(*MeshStr);

		double Pitch = 0.0, Yaw = 0.0, Roll = 0.0;
		Obj.TryGetNumberField(TEXT("pitch"), Pitch);
		Obj.TryGetNumberField(TEXT("yaw"), Yaw);
		Obj.TryGetNumberField(TEXT("roll"), Roll);
		Out.Rotation = FRotator(static_cast<float>(Pitch), static_cast<float>(Yaw), static_cast<float>(Roll));

		FVector ScaleVec = FVector::OneVector;
		if (SceneReadVec3Field(Obj, TEXT("scale"), ScaleVec))
		{
			Out.Scale = ScaleVec;
		}
		else
		{
			double UniformScale = 1.0;
			if (Obj.TryGetNumberField(TEXT("scale"), UniformScale) && UniformScale > 0.0)
			{
				Out.Scale = FVector(static_cast<float>(UniformScale));
			}
		}

		FString ZoneStr;
		if (Obj.TryGetStringField(TEXT("zone"), ZoneStr) && !ZoneStr.IsEmpty())
		{
			Out.Zone = FName(*ZoneStr);
		}
		FString SwitchStr;
		if (Obj.TryGetStringField(TEXT("switch"), SwitchStr) && !SwitchStr.IsEmpty())
		{
			Out.SwitchName = FName(*SwitchStr);
		}
		FString MatStr;
		if (Obj.TryGetStringField(TEXT("material"), MatStr) && !MatStr.IsEmpty())
		{
			Out.MaterialOverride = FName(*MatStr);
		}

		bool bUcx = false;
		if (Obj.TryGetBoolField(TEXT("useUCX"), bUcx))
		{
			Out.bUseUCX = bUcx;
		}
		bool bExplicitCollision = false;
		if (Obj.TryGetBoolField(TEXT("collision"), bExplicitCollision))
		{
			Out.bUseUCX = bExplicitCollision;
		}
		bool bHidden = false;
		if (Obj.TryGetBoolField(TEXT("hidden"), bHidden))
		{
			Out.bHasHiddenField = true;
			Out.bHidden = bHidden;
		}
		if (SceneReadVec3Field(Obj, TEXT("openCm"), Out.OpenCm))
		{
			Out.bHasOpenCm = true;
		}

		int32 MinLod = 0;
		if (Obj.TryGetNumberField(TEXT("minLOD"), MinLod))
		{
			Out.MinLOD = FMath::Max(0, MinLod);
		}
		int32 ParentIdx = INDEX_NONE;
		if (Obj.TryGetNumberField(TEXT("parentIndex"), ParentIdx))
		{
			Out.ParentIndex = ParentIdx;
		}
		double StartDist = 0.0;
		if (Obj.TryGetNumberField(TEXT("startDistanceCm"), StartDist))
		{
			Out.StartDistanceCm = static_cast<float>(StartDist);
			Out.bHasStartDistance = true;
		}
		double Phase = 0.0;
		if (Obj.TryGetNumberField(TEXT("phaseRad"), Phase))
		{
			Out.PhaseRad = static_cast<float>(Phase);
			Out.bHasPhaseRad = true;
		}
		double OscRoll = 0.0;
		if (Obj.TryGetNumberField(TEXT("oscillateRollDeg"), OscRoll))
		{
			Out.OscillateRollDeg = FMath::Max(0.f, static_cast<float>(OscRoll));
		}
		return true;
	}

	void SceneParsePlantCatalogFileInto(const FString& FilePath, FOutpostPlantCatalog& InOutCatalog)
	{
		FString JsonText;
		if (!FFileHelper::LoadFileToString(JsonText, *FilePath))
		{
			return;
		}
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
		if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
		{
			return;
		}
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Root->Values)
		{
			const TSharedPtr<FJsonObject>* SpeciesObj = nullptr;
			if (!Pair.Value.IsValid() || !Pair.Value->TryGetObject(SpeciesObj) || !SpeciesObj || !SpeciesObj->IsValid())
			{
				continue;
			}
			FOutpostPlantSpeciesDef Def;
			Def.SpeciesName = FName(*Pair.Key);
			double HeightCm = 100.0;
			if ((*SpeciesObj)->TryGetNumberField(TEXT("height_cm"), HeightCm) && HeightCm > 0.0)
			{
				Def.HeightCm = static_cast<float>(HeightCm);
			}
			FString FarStr;
			if ((*SpeciesObj)->TryGetStringField(TEXT("far"), FarStr) && !FarStr.IsEmpty())
			{
				Def.FarMesh = FName(*FarStr);
			}
			const TArray<TSharedPtr<FJsonValue>>* PartsArr = nullptr;
			if ((*SpeciesObj)->TryGetArrayField(TEXT("parts"), PartsArr) && PartsArr)
			{
				Def.Parts.Reserve(PartsArr->Num());
				for (const TSharedPtr<FJsonValue>& Item : *PartsArr)
				{
					const TSharedPtr<FJsonObject>* PartObj = nullptr;
					if (!Item.IsValid() || !Item->TryGetObject(PartObj) || !PartObj || !PartObj->IsValid())
					{
						continue;
					}
					FOutpostSceneInstance Tmp;
					if (SceneParseInstanceObject(**PartObj, Tmp))
					{
						FOutpostPlantPartDef Part;
						Part.Mesh = Tmp.Mesh;
						Part.PosCm = Tmp.PosCm;
						Part.Rotation = Tmp.Rotation;
						Part.Scale = Tmp.Scale;
						Def.Parts.Add(Part);
					}
				}
			}
			InOutCatalog.Species.Add(Def.SpeciesName, MoveTemp(Def));
		}
	}
}

namespace OutpostSceneRules
{
	FTransform ComputeInstanceTransform(const FVector& PosCm, const FRotator& Rotation, const FVector& Scale)
	{
		// UE FTransform applies Scale first in local space, then Rotation (Pitch, Yaw, Roll), then Translation.
		return FTransform(Rotation, PosCm, Scale);
	}

	FTransform ComposeAssemblyTransform(const FTransform& MarkerWorldTransform, const FTransform& LocalPartTransform)
	{
		return LocalPartTransform * MarkerWorldTransform;
	}

	int32 ComputeEffectiveLod(float DistanceCm, const TArray<float>& LodDistancesCm, int32 MinLOD, int32 MaxAvailableLod)
	{
		int32 Exceeded = 0;
		for (float ThresholdCm : LodDistancesCm)
		{
			if (DistanceCm >= ThresholdCm)
			{
				Exceeded++;
			}
		}
		return FMath::Clamp(FMath::Max(MinLOD, Exceeded), 0, FMath::Max(0, MaxAvailableLod));
	}

	FName ResolveCourtyardDoorGateId(const FVector& DoorPosCm)
	{
		// Matches einbau.md section 4 ("Hof"): three SM_Hoch_Tuer instances map to the three courtyard gates.
		if (FVector::DistSquared(DoorPosCm, FVector(2235.f, 0.f, 0.f)) < FMath::Square(150.f))
		{
			return TEXT("sperre_osttor");
		}
		if (FVector::DistSquared(DoorPosCm, FVector(0.f, 2235.f, 0.f)) < FMath::Square(150.f))
		{
			return TEXT("sperre_suedtor");
		}
		if (FVector::DistSquared(DoorPosCm, FVector(1580.384f, 1580.384f, 600.f)) < FMath::Square(150.f))
		{
			return TEXT("sperre_dach");
		}
		return NAME_None;
	}

	FName ResolveSceneDoorGateId(FName MeshName, FName Zone, const FVector& WorldPosCm, bool bIsCourtyard, bool bZoneIsGate)
	{
		if (bIsCourtyard && MeshName == TEXT("SM_Hoch_Tuer"))
		{
			return ResolveCourtyardDoorGateId(WorldPosCm);
		}
		// Cave barrier eggs (3x SM_Brut_Ei in hoehle.json) correspond directly to graybox gate 'nest_letzte_eier'.
		if (MeshName == TEXT("SM_Brut_Ei"))
		{
			return TEXT("nest_letzte_eier");
		}
		if (!Zone.IsNone() && bZoneIsGate)
		{
			return Zone;
		}
		return NAME_None;
	}

	float ComputeOrbitAngleDegrees(double ServerWorldTimeSeconds, float DegreesPerSecond)
	{
		return static_cast<float>(FMath::Fmod(ServerWorldTimeSeconds * static_cast<double>(DegreesPerSecond), 360.0));
	}

	float ComputeCandlePhaseRad(const FVector& WorldPosCm)
	{
		// Hash world coordinates so multiple candles sharing one holder still flicker independently.
		const double Raw = FMath::Sin(WorldPosCm.X * 0.0371 + WorldPosCm.Y * 0.0713 + WorldPosCm.Z * 0.1197) * 43758.5453;
		const double Frac = Raw - FMath::FloorToDouble(Raw);
		return static_cast<float>(Frac * (2.0 * PI));
	}

	float ComputeCandleFlickerFactor(double TimeSeconds, float PhaseRad)
	{
		const double P = static_cast<double>(PhaseRad);
		const double Wave = 0.065 * FMath::Sin(TimeSeconds * 7.3 + P)
			+ 0.035 * FMath::Sin(TimeSeconds * 13.1 + P * 1.7)
			+ 0.020 * FMath::Sin(TimeSeconds * 21.7 + P * 2.9);
		return FMath::Clamp(static_cast<float>(1.0 + Wave), 0.88f, 1.12f);
	}

	float ComputeOscillateRollDegrees(double TimeSeconds, float AmplitudeDeg, float PhaseRad)
	{
		if (AmplitudeDeg <= 0.f)
		{
			return 0.f;
		}
		return AmplitudeDeg * static_cast<float>(FMath::Sin(TimeSeconds * 3.2 + static_cast<double>(PhaseRad)));
	}

	FName CourtyardStateToPhaseName(EOutpostCourtyardState State)
	{
		switch (State)
		{
		case EOutpostCourtyardState::Vorposten: return FName(TEXT("vorposten"));
		case EOutpostCourtyardState::Fertig:    return FName(TEXT("fertig"));
		default:                                return FName(TEXT("ruine"));
		}
	}

	bool ParseCoreFile(const FString& FilePath, FOutpostCoreConfig& OutConfig, FString* OutError)
	{
		OutConfig = FOutpostCoreConfig();
		FString JsonText;
		if (!FFileHelper::LoadFileToString(JsonText, *FilePath))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Could not read core file: %s"), *FilePath); }
			return false;
		}
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
		if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Invalid JSON in core file: %s"), *FilePath); }
			return false;
		}

		auto ReadNameArray = [](const FJsonObject& Obj, const TCHAR* Field, TArray<FName>& Out)
		{
			const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
			if (!Obj.TryGetArrayField(Field, Arr) || !Arr) { return; }
			for (const TSharedPtr<FJsonValue>& Val : *Arr)
			{
				FString S;
				if (Val.IsValid() && Val->TryGetString(S) && !S.IsEmpty())
				{
					Out.AddUnique(FName(*S));
				}
			}
		};

		auto ReadIntArray = [](const FJsonObject& Obj, const TCHAR* Field, TArray<int32>& Out)
		{
			const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
			if (!Obj.TryGetArrayField(Field, Arr) || !Arr) { return; }
			for (const TSharedPtr<FJsonValue>& Val : *Arr)
			{
				double Num = 0.0;
				if (Val.IsValid() && Val->TryGetNumber(Num))
				{
					Out.AddUnique(FMath::RoundToInt(Num));
				}
			}
		};

		auto ReadTimedPhase = [&](const FJsonObject& EvObj, const TCHAR* Field, FOutpostTimedEventPhaseDef& OutPhase)
		{
			const TSharedPtr<FJsonObject>* PObj = nullptr;
			if (!EvObj.TryGetObjectField(Field, PObj) || !PObj || !PObj->IsValid()) { return; }
			bool bIntactVal = true;
			if ((*PObj)->TryGetBoolField(TEXT("intact"), bIntactVal))
			{
				OutPhase.bIntact = bIntactVal;
			}
			ReadNameArray(**PObj, TEXT("show"), OutPhase.Show);
			ReadNameArray(**PObj, TEXT("hide"), OutPhase.Hide);
		};

		auto ParseKitObject = [&](const FJsonObject& KitObj)
		{
			const TSharedPtr<FJsonObject>* EventsObj = nullptr;
			if (KitObj.TryGetObjectField(TEXT("events"), EventsObj) && EventsObj && EventsObj->IsValid())
			{
				for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*EventsObj)->Values)
				{
					const TSharedPtr<FJsonObject>* EvObj = nullptr;
					if (!Pair.Value.IsValid() || !Pair.Value->TryGetObject(EvObj) || !EvObj || !EvObj->IsValid())
					{
						continue;
					}
					const FName EvName(*Pair.Key);
					const TArray<TSharedPtr<FJsonValue>>* TracksArr = nullptr;
					if ((*EvObj)->TryGetArrayField(TEXT("tracks"), TracksArr) && TracksArr && !TracksArr->IsEmpty())
					{
						FOutpostTimedTrackEventDef TrackEv;
						TrackEv.Name = EvName;
						double Dur = 0.0;
						if ((*EvObj)->TryGetNumberField(TEXT("durationSec"), Dur))
						{
							TrackEv.DurationSec = FMath::Max(0.f, static_cast<float>(Dur));
						}
						ReadIntArray(**EvObj, TEXT("caveIndices"), TrackEv.CaveIndices);
						ReadIntArray(**EvObj, TEXT("caveLightIndices"), TrackEv.CaveLightIndices);
						ReadTimedPhase(**EvObj, TEXT("reset"), TrackEv.ResetState);
						ReadTimedPhase(**EvObj, TEXT("release"), TrackEv.ReleaseState);
						ReadTimedPhase(**EvObj, TEXT("after"), TrackEv.AfterState);

						TrackEv.Tracks.Reserve(TracksArr->Num());
						for (const TSharedPtr<FJsonValue>& TrVal : *TracksArr)
						{
							const TSharedPtr<FJsonObject>* TrObj = nullptr;
							if (!TrVal.IsValid() || !TrVal->TryGetObject(TrObj) || !TrObj || !TrObj->IsValid()) { continue; }
							FOutpostTimedTrackDef Track;
							(*TrObj)->TryGetNumberField(TEXT("sourceIndex"), Track.SourceIndex);
							(*TrObj)->TryGetNumberField(TEXT("instanceIndex"), Track.InstanceIndex);
							(*TrObj)->TryGetNumberField(TEXT("groundIndex"), Track.GroundIndex);

							const TArray<TSharedPtr<FJsonValue>>* KeysArr = nullptr;
							if ((*TrObj)->TryGetArrayField(TEXT("keys"), KeysArr) && KeysArr)
							{
								Track.Keys.Reserve(KeysArr->Num());
								for (const TSharedPtr<FJsonValue>& KVal : *KeysArr)
								{
									const TSharedPtr<FJsonObject>* KObj = nullptr;
									if (!KVal.IsValid() || !KVal->TryGetObject(KObj) || !KObj || !KObj->IsValid()) { continue; }
									FOutpostTimedTrackKey Key;
									double TSec = 0.0, Pitch = 0.0, Yaw = 0.0, Roll = 0.0;
									if (!(*KObj)->TryGetNumberField(TEXT("timeSec"), TSec)
										|| !SceneReadVec3Field(**KObj, TEXT("cm"), Key.PosCm))
									{
										continue;
									}
									(*KObj)->TryGetNumberField(TEXT("pitch"), Pitch);
									(*KObj)->TryGetNumberField(TEXT("yaw"), Yaw);
									(*KObj)->TryGetNumberField(TEXT("roll"), Roll);
									Key.TimeSec = static_cast<float>(TSec);
									Key.Pitch = static_cast<float>(Pitch);
									Key.Yaw = static_cast<float>(Yaw);
									Key.Roll = static_cast<float>(Roll);
									Track.Keys.Add(Key);
								}
							}
							if (!Track.Keys.IsEmpty())
							{
								TrackEv.Tracks.Add(MoveTemp(Track));
							}
						}
						if (!TrackEv.Tracks.IsEmpty())
						{
							OutConfig.TimedTrackEvents.Add(EvName, MoveTemp(TrackEv));
						}
						continue;
					}

					FOutpostCoreEventDef& Def = OutConfig.Events.FindOrAdd(EvName);
					Def.Name = EvName;
					ReadNameArray(**EvObj, TEXT("hide"), Def.Hide);
					ReadNameArray(**EvObj, TEXT("show"), Def.Show);
					ReadNameArray(**EvObj, TEXT("externalHide"), Def.ExternalHide);
					ReadNameArray(**EvObj, TEXT("externalShow"), Def.ExternalShow);
				}
			}

			const TSharedPtr<FJsonObject>* PhasesObj = nullptr;
			if (KitObj.TryGetObjectField(TEXT("phases"), PhasesObj) && PhasesObj && PhasesObj->IsValid())
			{
				for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*PhasesObj)->Values)
				{
					const TSharedPtr<FJsonObject>* PhObj = nullptr;
					if (!Pair.Value.IsValid() || !Pair.Value->TryGetObject(PhObj) || !PhObj || !PhObj->IsValid())
					{
						continue;
					}
					const FName PhName(*Pair.Key.ToLower());
					FOutpostCorePhaseDef& Def = OutConfig.Phases.FindOrAdd(PhName);
					Def.PhaseName = PhName;
					ReadNameArray(**PhObj, TEXT("hide"), Def.Hide);
					ReadNameArray(**PhObj, TEXT("show"), Def.Show);
				}
			}

			const TArray<TSharedPtr<FJsonValue>>* ArtArr = nullptr;
			if (KitObj.TryGetArrayField(TEXT("articulation"), ArtArr) && ArtArr)
			{
				for (const TSharedPtr<FJsonValue>& Val : *ArtArr)
				{
					const TSharedPtr<FJsonObject>* AObj = nullptr;
					if (!Val.IsValid() || !Val->TryGetObject(AObj) || !AObj || !AObj->IsValid())
					{
						continue;
					}
					FOutpostCoreArticulationDef Art;
					FString StationStr, UnlockStr;
					if ((*AObj)->TryGetStringField(TEXT("station"), StationStr) && !StationStr.IsEmpty())
					{
						Art.Station = FName(*StationStr);
					}
					if ((*AObj)->TryGetStringField(TEXT("unlock"), UnlockStr) && !UnlockStr.IsEmpty())
					{
						Art.Unlock = FName(*UnlockStr);
					}
					(*AObj)->TryGetNumberField(TEXT("yawIndex"), Art.YawIndex);
					(*AObj)->TryGetNumberField(TEXT("pitchIndex"), Art.PitchIndex);

					const TArray<TSharedPtr<FJsonValue>>* LimArr = nullptr;
					if ((*AObj)->TryGetArrayField(TEXT("yawLimits"), LimArr) && LimArr && LimArr->Num() == 2)
					{
						double Lo = -65.0, Hi = 65.0;
						if ((*LimArr)[0]->TryGetNumber(Lo) && (*LimArr)[1]->TryGetNumber(Hi))
						{
							Art.YawLimitsDeg = FVector2D(FMath::Min(Lo, Hi), FMath::Max(Lo, Hi));
						}
					}
					LimArr = nullptr;
					if ((*AObj)->TryGetArrayField(TEXT("pitchLimits"), LimArr) && LimArr && LimArr->Num() == 2)
					{
						double Lo = -8.0, Hi = 20.0;
						if ((*LimArr)[0]->TryGetNumber(Lo) && (*LimArr)[1]->TryGetNumber(Hi))
						{
							Art.PitchLimitsDeg = FVector2D(FMath::Min(Lo, Hi), FMath::Max(Lo, Hi));
						}
					}
					if (!Art.Station.IsNone())
					{
						OutConfig.Articulations.Add(Art);
					}
				}
			}

			const TSharedPtr<FJsonObject>* EffectsObj = nullptr;
			if (KitObj.TryGetObjectField(TEXT("effects"), EffectsObj) && EffectsObj && EffectsObj->IsValid())
			{
				for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*EffectsObj)->Values)
				{
					const TSharedPtr<FJsonObject>* EffObj = nullptr;
					if (!Pair.Value.IsValid() || !Pair.Value->TryGetObject(EffObj) || !EffObj || !EffObj->IsValid())
					{
						continue;
					}
					const FName EffName(*Pair.Key);
					FVector BaseCm = FVector::ZeroVector;
					FVector TopCm = FVector::ZeroVector;
					if (SceneReadVec3Field(**EffObj, TEXT("baseCm"), BaseCm) && SceneReadVec3Field(**EffObj, TEXT("topCm"), TopCm))
					{
						FOutpostCoreSmokeEffectDef Smoke;
						Smoke.Name = EffName;
						Smoke.BaseCm = BaseCm;
						Smoke.TopCm = TopCm;
						double Rad = 200.0;
						(*EffObj)->TryGetNumberField(TEXT("radiusCm"), Rad);
						Smoke.RadiusCm = FMath::Max(10.f, static_cast<float>(Rad));
						OutConfig.SmokeEffects.Add(Smoke);
					}
					double Speed = 0.0;
					double Dur = 0.0;
					if ((*EffObj)->TryGetNumberField(TEXT("speedCmS"), Speed)
						&& (*EffObj)->TryGetNumberField(TEXT("durationSec"), Dur)
						&& Speed > 0.0 && Dur > 0.0)
					{
						FOutpostCoreMovingSwitchEffectDef Mov;
						Mov.SwitchName = EffName;
						Mov.SpeedCmS = static_cast<float>(Speed);
						Mov.DurationSec = static_cast<float>(Dur);
						OutConfig.MovingSwitchEffects.Add(Mov.SwitchName, Mov);
					}
				}
			}

			FVector FallbackVec = FVector::ZeroVector;
			if (SceneReadVec3Field(KitObj, TEXT("fallbackCm"), FallbackVec))
			{
				OutConfig.bHasFallbackCm = true;
				OutConfig.FallbackCm = FallbackVec;
			}
		};

		// Parse BOTH top-level sections (e.g. core_install.py top-level "events": { "h8_brood_release": ... })
		// AND every per-kit sub-object ("service", "altar", "passage", "outlook", and any future kit group).
		ParseKitObject(*Root);
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Root->Values)
		{
			if (Pair.Key == TEXT("events") || Pair.Key == TEXT("phases") || Pair.Key == TEXT("articulation")
				|| Pair.Key == TEXT("fallbackCm") || Pair.Key == TEXT("sky")
				|| Pair.Key == TEXT("attachments") || Pair.Key == TEXT("lift"))
			{
				continue;
			}
			const TSharedPtr<FJsonObject>* KitObj = nullptr;
			if (Pair.Value.IsValid() && Pair.Value->TryGetObject(KitObj) && KitObj && KitObj->IsValid())
			{
				ParseKitObject(**KitObj);
			}
		}
		return true;
	}

	void SampleTimedTrackEvent(
		const FOutpostTimedTrackEventDef& Event,
		float ElapsedSeconds,
		FOutpostTimedTrackSampleResult& OutSample)
	{
		OutSample = FOutpostTimedTrackSampleResult();
		if (ElapsedSeconds < 0.f)
		{
			OutSample.Phase = EOutpostTimedTrackPhase::Reset;
		}
		else if (ElapsedSeconds >= Event.DurationSec)
		{
			OutSample.Phase = EOutpostTimedTrackPhase::After;
		}
		else
		{
			OutSample.Phase = EOutpostTimedTrackPhase::Release;
		}

		const FOutpostTimedEventPhaseDef& PhaseState =
			(OutSample.Phase == EOutpostTimedTrackPhase::Reset) ? Event.ResetState
			: (OutSample.Phase == EOutpostTimedTrackPhase::After) ? Event.AfterState
			: Event.ReleaseState;
		OutSample.bIntact = PhaseState.bIntact;
		OutSample.ShowSwitches = PhaseState.Show;
		OutSample.HideSwitches = PhaseState.Hide;

		for (const FOutpostTimedTrackDef& Track : Event.Tracks)
		{
			const int32 KeyCount = Track.Keys.Num();
			if (KeyCount <= 0)
			{
				continue;
			}
			// Exact bisect_right(frames, seconds, key=timeSec) matching art-source/world/ring_state.py::sample.
			int32 Lo = 0;
			int32 Hi = KeyCount;
			while (Lo < Hi)
			{
				const int32 Mid = (Lo + Hi) / 2;
				if (Track.Keys[Mid].TimeSec <= ElapsedSeconds)
				{
					Lo = Mid + 1;
				}
				else
				{
					Hi = Mid;
				}
			}
			const int32 J = Lo;
			const bool bFlying = (J > 0) && (J < KeyCount);
			const bool bGround = (J == KeyCount);

			if (Track.InstanceIndex != INDEX_NONE)
			{
				OutSample.InstanceVisibility.Add(Track.InstanceIndex, bFlying);
			}
			if (Track.GroundIndex != INDEX_NONE)
			{
				OutSample.InstanceVisibility.Add(Track.GroundIndex, bGround);
			}
			if (bFlying && Track.InstanceIndex != INDEX_NONE)
			{
				const FOutpostTimedTrackKey& A = Track.Keys[J - 1];
				const FOutpostTimedTrackKey& B = Track.Keys[J];
				const float Span = B.TimeSec - A.TimeSec;
				const float T = Span > 1e-6f ? (ElapsedSeconds - A.TimeSec) / Span : 0.f;
				const FVector Pos = A.PosCm + (B.PosCm - A.PosCm) * static_cast<double>(T);
				const float Pitch = A.Pitch + (B.Pitch - A.Pitch) * T;
				const float Yaw = A.Yaw + (B.Yaw - A.Yaw) * T;
				const float Roll = A.Roll + (B.Roll - A.Roll) * T;
				OutSample.FlyingPoses.Add(
					Track.InstanceIndex,
					ComputeInstanceTransform(Pos, FRotator(Pitch, Yaw, Roll), FVector::OneVector));
			}
		}
	}

	FString ResolveMeshAssetPath(FName MeshName)
	{
		const FString Name = MeshName.ToString();
		if (Name.StartsWith(TEXT("SM_P_")))
		{
			return FString::Printf(TEXT("/Game/World/Plants/Parts/%s.%s"), *Name, *Name);
		}
		if (Name.StartsWith(TEXT("SM_F_")))
		{
			return FString::Printf(TEXT("/Game/World/Plants/Far/%s.%s"), *Name, *Name);
		}
		if (Name.StartsWith(TEXT("SM_A1_")))
		{
			return FString::Printf(TEXT("/Game/World/Plants/A1/%s.%s"), *Name, *Name);
		}
		if (Name.Equals(TEXT("SM_Totholz"), ESearchCase::IgnoreCase))
		{
			return TEXT("/Game/World/Plants/Wahrzeichen/SM_Totholz.SM_Totholz");
		}
		return FString::Printf(TEXT("/Game/World/Meshes/%s.%s"), *Name, *Name);
	}

	FString ResolveSpeciesAssetPath(FName SpeciesName)
	{
		const FString Name = SpeciesName.ToString();
		return FString::Printf(TEXT("/Game/World/Plants/Species/%s.%s"), *Name, *Name);
	}

	bool ParseCollisionCounts(const FString& MetadataJsonPath, TMap<FName, int32>& OutCounts)
	{
		OutCounts.Reset();
		FString JsonText;
		if (!FFileHelper::LoadFileToString(JsonText, *MetadataJsonPath))
		{
			return false;
		}
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
		if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
		{
			return false;
		}
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Root->Values)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (!Pair.Value.IsValid() || !Pair.Value->TryGetObject(Obj) || !Obj || !Obj->IsValid())
			{
				continue;
			}
			int32 CollCount = 0;
			if ((*Obj)->TryGetNumberField(TEXT("collision"), CollCount))
			{
				OutCounts.Add(FName(*Pair.Key), FMath::Max(0, CollCount));
			}
		}
		return !OutCounts.IsEmpty();
	}

	bool SplitBoxAroundCutout(
		const FOutpostGrayboxBox& Box,
		const FVector& CutoutWorldPos,
		float CutRadiusCm,
		TArray<FOutpostGrayboxBox>& OutPieces)
	{
		OutPieces.Reset();
		if (CutRadiusCm <= 1.f || Box.Size.X <= 10.f || Box.Size.Y <= 10.f || Box.Size.Z <= 1.f)
		{
			return false;
		}
		const FTransform BoxT(FRotator(Box.Pitch, Box.Yaw, 0.f), Box.Center);
		const FVector LocalCut = BoxT.InverseTransformPosition(CutoutWorldPos);
		const float HX = Box.Size.X * 0.5f;
		const float HY = Box.Size.Y * 0.5f;
		const float HZ = Box.Size.Z * 0.5f;

		if (FMath::Abs(LocalCut.Z) > HZ + 150.f)
		{
			return false;
		}
		const float CutMinX = FMath::Max(-HX, static_cast<float>(LocalCut.X) - CutRadiusCm);
		const float CutMaxX = FMath::Min(HX, static_cast<float>(LocalCut.X) + CutRadiusCm);
		const float CutMinY = FMath::Max(-HY, static_cast<float>(LocalCut.Y) - CutRadiusCm);
		const float CutMaxY = FMath::Min(HY, static_cast<float>(LocalCut.Y) + CutRadiusCm);

		if ((CutMaxX - CutMinX) < 10.f || (CutMaxY - CutMinY) < 10.f)
		{
			return false;
		}

		auto EmitStrip = [&](float MinX, float MaxX, float MinY, float MaxY)
		{
			const float LenX = MaxX - MinX;
			const float LenY = MaxY - MinY;
			if (LenX < 10.f || LenY < 10.f)
			{
				return;
			}
			FOutpostGrayboxBox Piece = Box;
			Piece.Center = BoxT.TransformPosition(FVector((MinX + MaxX) * 0.5f, (MinY + MaxY) * 0.5f, 0.f));
			Piece.Size = FVector(LenX, LenY, Box.Size.Z);
			OutPieces.Add(Piece);
		};

		// Four non-overlapping strips surrounding the square [CutMinX..CutMaxX] x [CutMinY..CutMaxY] pit opening.
		EmitStrip(-HX, CutMinX, -HY, HY);
		EmitStrip(CutMaxX, HX, -HY, HY);
		EmitStrip(CutMinX, CutMaxX, -HY, CutMinY);
		EmitStrip(CutMinX, CutMaxX, CutMaxY, HY);
		return !OutPieces.IsEmpty();
	}

	bool ParseSceneFile(const FString& FilePath, bool bUseFbxCollisionByDefault, FOutpostSceneFile& OutFile, FString* OutError)
	{
		OutFile = FOutpostSceneFile();
		OutFile.SectionName = FPaths::GetBaseFilename(FilePath);
		OutFile.bUseFbxCollisionByDefault = bUseFbxCollisionByDefault;

		FString JsonText;
		if (!FFileHelper::LoadFileToString(JsonText, *FilePath))
		{
			if (OutError)
			{
				*OutError = FString::Printf(TEXT("Cannot read scene file '%s'"), *FilePath);
			}
			return false;
		}
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
		if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
		{
			if (OutError)
			{
				*OutError = FString::Printf(TEXT("Invalid JSON in scene file '%s'"), *FilePath);
			}
			return false;
		}

		const TArray<TSharedPtr<FJsonValue>>* InstArr = nullptr;
		if (!Root->TryGetArrayField(TEXT("instances"), InstArr) || !InstArr)
		{
			if (OutError)
			{
				*OutError = FString::Printf(TEXT("Scene file '%s' missing 'instances' array"), *FilePath);
			}
			return false;
		}
		OutFile.Instances.Reserve(InstArr->Num());
		for (int32 i = 0; i < InstArr->Num(); ++i)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (!(*InstArr)[i].IsValid() || !(*InstArr)[i]->TryGetObject(Obj) || !Obj || !Obj->IsValid())
			{
				if (OutError)
				{
					*OutError = FString::Printf(TEXT("Scene '%s' instances[%d] is not an object"), *FilePath, i);
				}
				return false;
			}
			FOutpostSceneInstance Inst;
			if (!SceneParseInstanceObject(**Obj, Inst))
			{
				if (OutError)
				{
					*OutError = FString::Printf(TEXT("Scene '%s' instances[%d] has invalid mesh/cm"), *FilePath, i);
				}
				return false;
			}
			OutFile.Instances.Add(MoveTemp(Inst));
		}

		TArray<FString> ReplaceStrings;
		if (Root->TryGetStringArrayField(TEXT("replaceCollision"), ReplaceStrings))
		{
			for (const FString& Z : ReplaceStrings)
			{
				if (!Z.IsEmpty())
				{
					OutFile.ReplaceCollisionZones.Add(FName(*Z));
				}
			}
		}

		TArray<FString> NonBlockingStrings;
		if (Root->TryGetStringArrayField(TEXT("nonBlocking"), NonBlockingStrings))
		{
			for (const FString& M : NonBlockingStrings)
			{
				if (!M.IsEmpty())
				{
					OutFile.NonBlockingMeshes.Add(FName(*M));
				}
			}
		}

		const TSharedPtr<FJsonObject>* LodObj = nullptr;
		if (Root->TryGetObjectField(TEXT("lodDistanceCm"), LodObj) && LodObj && LodObj->IsValid())
		{
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*LodObj)->Values)
			{
				const TArray<TSharedPtr<FJsonValue>>* DistArr = nullptr;
				if (!Pair.Value.IsValid() || !Pair.Value->TryGetArray(DistArr) || !DistArr)
				{
					continue;
				}
				TArray<float> Dists;
				Dists.Reserve(DistArr->Num());
				for (const TSharedPtr<FJsonValue>& V : *DistArr)
				{
					double D = 0.0;
					if (V.IsValid() && V->TryGetNumber(D) && D > 0.0)
					{
						Dists.Add(static_cast<float>(D));
					}
				}
				if (!Dists.IsEmpty())
				{
					OutFile.LodDistanceCm.Add(FName(*Pair.Key), MoveTemp(Dists));
				}
			}
		}

		const TSharedPtr<FJsonObject>* MotionObj = nullptr;
		if (Root->TryGetObjectField(TEXT("motion"), MotionObj) && MotionObj && MotionObj->IsValid())
		{
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*MotionObj)->Values)
			{
				const TSharedPtr<FJsonObject>* DefObj = nullptr;
				if (!Pair.Value.IsValid() || !Pair.Value->TryGetObject(DefObj) || !DefObj || !DefObj->IsValid())
				{
					continue;
				}
				double Dps = 0.0;
				if ((*DefObj)->TryGetNumberField(TEXT("degreesPerSecond"), Dps))
				{
					FOutpostSceneMotionDef Motion;
					Motion.Mesh = FName(*Pair.Key);
					Motion.DegreesPerSecond = static_cast<float>(Dps);
					double Period = 0.0;
					if ((*DefObj)->TryGetNumberField(TEXT("periodSeconds"), Period))
					{
						Motion.PeriodSeconds = static_cast<float>(Period);
					}
					SceneReadVec3Field(**DefObj, TEXT("pivotCm"), Motion.PivotCm);
					OutFile.MotionByMesh.Add(Motion.Mesh, Motion);
				}
			}
		}

		const TArray<TSharedPtr<FJsonValue>>* AssembliesArr = nullptr;
		if (Root->TryGetArrayField(TEXT("assemblies"), AssembliesArr) && AssembliesArr)
		{
			for (const TSharedPtr<FJsonValue>& Item : *AssembliesArr)
			{
				const TSharedPtr<FJsonObject>* AObj = nullptr;
				if (!Item.IsValid() || !Item->TryGetObject(AObj) || !AObj || !AObj->IsValid())
				{
					continue;
				}
				FOutpostSceneAssemblyRef Ref;
				double Yaw = 0.0;
				if ((*AObj)->TryGetStringField(TEXT("source"), Ref.Source) && SceneReadVec3Field(**AObj, TEXT("cm"), Ref.PosCm))
				{
					(*AObj)->TryGetNumberField(TEXT("yaw"), Yaw);
					Ref.Yaw = static_cast<float>(Yaw);
					OutFile.Assemblies.Add(MoveTemp(Ref));
				}
			}
		}

		const TSharedPtr<FJsonObject>* A1Obj = nullptr;
		if (Root->TryGetObjectField(TEXT("a1Fixed"), A1Obj) && A1Obj && A1Obj->IsValid())
		{
			FString MeshStr;
			if ((*A1Obj)->TryGetStringField(TEXT("mesh"), MeshStr) && SceneReadVec3Field(**A1Obj, TEXT("cm"), OutFile.A1Fixed.PosCm))
			{
				OutFile.A1Fixed.bValid = true;
				OutFile.A1Fixed.Mesh = FName(*MeshStr);
				double Roll = 0.0, CutR = 0.0;
				(*A1Obj)->TryGetNumberField(TEXT("roll"), Roll);
				(*A1Obj)->TryGetNumberField(TEXT("cutRadiusCm"), CutR);
				OutFile.A1Fixed.Roll = static_cast<float>(Roll);
				OutFile.A1Fixed.CutRadiusCm = static_cast<float>(CutR);
			}
		}

		const TArray<TSharedPtr<FJsonValue>>* LightsArr = nullptr;
		if (Root->TryGetArrayField(TEXT("lights"), LightsArr) && LightsArr)
		{
			OutFile.Lights.Reserve(LightsArr->Num());
			for (const TSharedPtr<FJsonValue>& Item : *LightsArr)
			{
				const TSharedPtr<FJsonObject>* LObj = nullptr;
				if (!Item.IsValid() || !Item->TryGetObject(LObj) || !LObj || !LObj->IsValid())
				{
					continue;
				}
				FOutpostSceneLightDef L;
				if (!SceneReadVec3Field(**LObj, TEXT("cm"), L.PosCm))
				{
					continue;
				}
				SceneReadVec3Field(**LObj, TEXT("aimCm"), L.AimCm);
				SceneReadColorField(**LObj, TEXT("colorLinear"), L.ColorLinear);
				double Power = 0.0, Range = 0.0, Diam = 0.0;
				(*LObj)->TryGetNumberField(TEXT("powerW"), Power);
				(*LObj)->TryGetNumberField(TEXT("rangeCm"), Range);
				(*LObj)->TryGetNumberField(TEXT("diameterCm"), Diam);
				L.PowerW = static_cast<float>(Power);
				L.RangeCm = static_cast<float>(Range);
				L.DiameterCm = static_cast<float>(Diam);

				// Optional W3 per-lamp point/spot light fields (missing fields never invalidate the file).
				FString KindStr, SourceStr, SwitchStr;
				if ((*LObj)->TryGetStringField(TEXT("kind"), KindStr) && !KindStr.IsEmpty())
				{
					L.Kind = FName(*KindStr);
				}
				if ((*LObj)->TryGetStringField(TEXT("source"), SourceStr) && !SourceStr.IsEmpty())
				{
					L.Source = FName(*SourceStr);
				}
				if ((*LObj)->TryGetStringField(TEXT("switch"), SwitchStr) && !SwitchStr.IsEmpty())
				{
					L.SwitchName = FName(*SwitchStr);
				}
				double IntensityCd = 0.0, MaxDrawCm = 0.0, ConeRad = 0.0, BlendVal = 0.0;
				if ((*LObj)->TryGetNumberField(TEXT("intensityCd"), IntensityCd))
				{
					L.IntensityCd = static_cast<float>(IntensityCd);
				}
				if ((*LObj)->TryGetNumberField(TEXT("maxDrawCm"), MaxDrawCm))
				{
					L.MaxDrawCm = static_cast<float>(MaxDrawCm);
				}
				int32 OwnerIdx = INDEX_NONE;
				if ((*LObj)->TryGetNumberField(TEXT("ownerIndex"), OwnerIdx))
				{
					L.OwnerIndex = OwnerIdx;
				}
				bool bHiddenVal = false;
				if ((*LObj)->TryGetBoolField(TEXT("hidden"), bHiddenVal))
				{
					L.bHasHiddenField = true;
					L.bHidden = bHiddenVal;
				}
				if ((*LObj)->TryGetNumberField(TEXT("coneRadians"), ConeRad))
				{
					L.ConeRadians = static_cast<float>(ConeRad);
				}
				if ((*LObj)->TryGetNumberField(TEXT("blend"), BlendVal))
				{
					L.Blend = static_cast<float>(BlendVal);
				}
				OutFile.Lights.Add(L);
			}
		}

		const TSharedPtr<FJsonObject>* ClockObj = nullptr;
		if (Root->TryGetObjectField(TEXT("clock"), ClockObj) && ClockObj && ClockObj->IsValid())
		{
			const TArray<TSharedPtr<FJsonValue>>* FacesArr = nullptr;
			if ((*ClockObj)->TryGetArrayField(TEXT("faces"), FacesArr) && FacesArr)
			{
				for (const TSharedPtr<FJsonValue>& FaceVal : *FacesArr)
				{
					const TArray<TSharedPtr<FJsonValue>>* Triple = nullptr;
					if (!FaceVal.IsValid() || !FaceVal->TryGetArray(Triple) || !Triple || Triple->Num() != 3)
					{
						continue;
					}
					int32 D = INDEX_NONE, M = INDEX_NONE, H = INDEX_NONE;
					if ((*Triple)[0]->TryGetNumber(D) && (*Triple)[1]->TryGetNumber(M) && (*Triple)[2]->TryGetNumber(H))
					{
						FOutpostSceneClockFaceDef Face;
						Face.DialIndex = D;
						Face.MinuteIndex = M;
						Face.HourIndex = H;
						OutFile.ClockFaces.Add(Face);
					}
				}
			}
		}

		return true;
	}

	bool ParseA1File(const FString& FilePath, TArray<FOutpostSceneInstance>& OutInstances, FString* OutError)
	{
		OutInstances.Reset();
		FString JsonText;
		if (!FFileHelper::LoadFileToString(JsonText, *FilePath))
		{
			if (OutError)
			{
				*OutError = FString::Printf(TEXT("Cannot read A1 file '%s'"), *FilePath);
			}
			return false;
		}
		TArray<TSharedPtr<FJsonValue>> RootArr;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
		if (!FJsonSerializer::Deserialize(Reader, RootArr))
		{
			if (OutError)
			{
				*OutError = FString::Printf(TEXT("Invalid JSON array in A1 file '%s'"), *FilePath);
			}
			return false;
		}
		OutInstances.Reserve(RootArr.Num());
		for (int32 i = 0; i < RootArr.Num(); ++i)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (!RootArr[i].IsValid() || !RootArr[i]->TryGetObject(Obj) || !Obj || !Obj->IsValid())
			{
				return false;
			}
			FOutpostSceneInstance Inst;
			if (!SceneParseInstanceObject(**Obj, Inst))
			{
				return false;
			}
			OutInstances.Add(MoveTemp(Inst));
		}
		return true;
	}

	bool ParsePlantCatalog(const FString& PlantsJsonPath, const FString& VariantsJsonPath, FOutpostPlantCatalog& OutCatalog, FString* OutError)
	{
		OutCatalog.Species.Reset();
		SceneParsePlantCatalogFileInto(PlantsJsonPath, OutCatalog);
		if (OutCatalog.Species.IsEmpty())
		{
			if (OutError)
			{
				*OutError = FString::Printf(TEXT("No plant species loaded from '%s'"), *PlantsJsonPath);
			}
			return false;
		}
		if (!VariantsJsonPath.IsEmpty())
		{
			SceneParsePlantCatalogFileInto(VariantsJsonPath, OutCatalog);
		}
		return true;
	}

	bool ParseCourtyardState(const FString& Value, EOutpostCourtyardState& OutState)
	{
		if (Value.Equals(TEXT("ruine"), ESearchCase::IgnoreCase) || Value.Equals(TEXT("0")))
		{
			OutState = EOutpostCourtyardState::Ruine;
			return true;
		}
		if (Value.Equals(TEXT("vorposten"), ESearchCase::IgnoreCase) || Value.Equals(TEXT("1")))
		{
			OutState = EOutpostCourtyardState::Vorposten;
			return true;
		}
		if (Value.Equals(TEXT("fertig"), ESearchCase::IgnoreCase) || Value.Equals(TEXT("2")))
		{
			OutState = EOutpostCourtyardState::Fertig;
			return true;
		}
		return false;
	}

	FString CourtyardStateJsonPath(EOutpostCourtyardState State)
	{
		switch (State)
		{
		case EOutpostCourtyardState::Vorposten: return TEXT("zustaende/vorposten.json");
		case EOutpostCourtyardState::Fertig: return TEXT("zustaende/fertig.json");
		default: return TEXT("zustaende/ruine.json");
		}
	}

	static bool ParseTierMetersTable(const TArray<TSharedPtr<FJsonValue>>& Arr, TArray<FVector>& OutTable)
	{
		OutTable.Reset(Arr.Num());
		for (const TSharedPtr<FJsonValue>& RowVal : Arr)
		{
			const TArray<TSharedPtr<FJsonValue>>* Row = nullptr;
			if (!RowVal.IsValid() || !RowVal->TryGetArray(Row) || !Row || Row->Num() < 3)
			{
				return false;
			}
			double T0 = 0.0, T1 = 0.0, T2 = 0.0;
			if (!(*Row)[0]->TryGetNumber(T0) || !(*Row)[1]->TryGetNumber(T1) || !(*Row)[2]->TryGetNumber(T2))
			{
				return false;
			}
			OutTable.Add(FVector(T0, T1, T2));
		}
		return true;
	}

	static bool ParseKernTreePartObject(const FJsonObject& Obj, FOutpostKernTreePart& OutPart)
	{
		FString MeshStr;
		if (!Obj.TryGetStringField(TEXT("mesh"), MeshStr) || MeshStr.IsEmpty())
		{
			return false;
		}
		OutPart = FOutpostKernTreePart();
		OutPart.Mesh = FName(*MeshStr);
		if (!SceneReadVec3Field(Obj, TEXT("cm"), OutPart.PosCm))
		{
			return false;
		}
		double Yaw = 0.0, Pitch = 0.0, Roll = 0.0;
		Obj.TryGetNumberField(TEXT("yaw"), Yaw);
		Obj.TryGetNumberField(TEXT("pitch"), Pitch);
		Obj.TryGetNumberField(TEXT("roll"), Roll);
		OutPart.Yaw = static_cast<float>(Yaw);
		OutPart.Pitch = static_cast<float>(Pitch);
		OutPart.Roll = static_cast<float>(Roll);
		FVector ScaleVec = FVector::OneVector;
		if (SceneReadVec3Field(Obj, TEXT("scale"), ScaleVec))
		{
			OutPart.Scale = ScaleVec;
		}
		return true;
	}

	bool ParseKernPatchesFile(const FString& FilePath, FOutpostKernPatchesFile& OutFile, FString* OutError)
	{
		OutFile = FOutpostKernPatchesFile();
		FString JsonText;
		if (!FFileHelper::LoadFileToString(JsonText, *FilePath))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Cannot read Kernflecken file '%s'"), *FilePath); }
			return false;
		}
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
		if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Invalid JSON in Kernflecken file '%s'"), *FilePath); }
			return false;
		}

		const TArray<TSharedPtr<FJsonValue>>* RangeArr = nullptr;
		const TArray<TSharedPtr<FJsonValue>>* FarArr = nullptr;
		const TArray<TSharedPtr<FJsonValue>>* TplArr = nullptr;
		const TArray<TSharedPtr<FJsonValue>>* RowsArr = nullptr;
		if (!Root->TryGetArrayField(TEXT("rangeM"), RangeArr) || !RangeArr || !ParseTierMetersTable(*RangeArr, OutFile.RangeM)
			|| !Root->TryGetArrayField(TEXT("farM"), FarArr) || !FarArr || !ParseTierMetersTable(*FarArr, OutFile.FarM)
			|| !Root->TryGetArrayField(TEXT("templates"), TplArr) || !TplArr
			|| !Root->TryGetArrayField(TEXT("rows"), RowsArr) || !RowsArr)
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Kernflecken '%s' missing rangeM/farM/templates/rows"), *FilePath); }
			return false;
		}

		OutFile.Templates.Reserve(TplArr->Num());
		for (int32 Ti = 0; Ti < TplArr->Num(); ++Ti)
		{
			const TSharedPtr<FJsonObject>* TObj = nullptr;
			if (!(*TplArr)[Ti].IsValid() || !(*TplArr)[Ti]->TryGetObject(TObj) || !TObj || !TObj->IsValid())
			{
				continue;
			}
			FOutpostKernPatchTemplate Tpl;
			(*TObj)->TryGetNumberField(TEXT("rangeIndex"), Tpl.RangeIndex);
			FString FarMeshStr;
			if ((*TObj)->TryGetStringField(TEXT("farMesh"), FarMeshStr) && !FarMeshStr.IsEmpty())
			{
				Tpl.FarMesh = FName(*FarMeshStr);
			}
			else if (OutFile.FarM.IsValidIndex(Tpl.RangeIndex)
				&& (OutFile.FarM[Tpl.RangeIndex].X > 0.0 || OutFile.FarM[Tpl.RangeIndex].Y > 0.0 || OutFile.FarM[Tpl.RangeIndex].Z > 0.0))
			{
				Tpl.FarMesh = FName(*FString::Printf(TEXT("SM_Insel_%d"), Ti));
			}

			const TArray<TSharedPtr<FJsonValue>>* MembersArr = nullptr;
			if ((*TObj)->TryGetArrayField(TEXT("members"), MembersArr) && MembersArr)
			{
				Tpl.Members.Reserve(MembersArr->Num());
				for (const TSharedPtr<FJsonValue>& MVal : *MembersArr)
				{
					const TArray<TSharedPtr<FJsonValue>>* MArr = nullptr;
					if (!MVal.IsValid() || !MVal->TryGetArray(MArr) || !MArr || MArr->Num() < 6)
					{
						continue;
					}
					FString NameStr;
					double East = 0.0, South = 0.0, ScalePm = 1000.0, Yaw = 0.0, Tier = 0.0;
					if (!(*MArr)[0]->TryGetString(NameStr) || NameStr.IsEmpty()
						|| !(*MArr)[1]->TryGetNumber(East)
						|| !(*MArr)[2]->TryGetNumber(South)
						|| !(*MArr)[3]->TryGetNumber(ScalePm)
						|| !(*MArr)[4]->TryGetNumber(Yaw)
						|| !(*MArr)[5]->TryGetNumber(Tier))
					{
						continue;
					}
					if (!NameStr.StartsWith(TEXT("SM_")))
					{
						NameStr = FString(TEXT("SM_Fleck_")) + NameStr;
					}
					FOutpostKernPatchMember M;
					M.Mesh = FName(*NameStr);
					M.EastCm = static_cast<float>(East);
					M.SouthCm = static_cast<float>(South);
					M.ScalePermille = FMath::RoundToInt(ScalePm);
					M.YawDeg = static_cast<float>(Yaw);
					M.MinTier = FMath::Clamp(FMath::RoundToInt(Tier), 0, 2);
					Tpl.Members.Add(M);
				}
			}
			OutFile.Templates.Add(MoveTemp(Tpl));
		}

		OutFile.Rows.Reserve(RowsArr->Num());
		for (const TSharedPtr<FJsonValue>& RVal : *RowsArr)
		{
			const TArray<TSharedPtr<FJsonValue>>* RArr = nullptr;
			if (!RVal.IsValid() || !RVal->TryGetArray(RArr) || !RArr || RArr->Num() < 4)
			{
				continue;
			}
			double East = 0.0, South = 0.0, TplIdx = -1.0, Yaw = 0.0;
			if (!(*RArr)[0]->TryGetNumber(East) || !(*RArr)[1]->TryGetNumber(South)
				|| !(*RArr)[2]->TryGetNumber(TplIdx) || !(*RArr)[3]->TryGetNumber(Yaw))
			{
				continue;
			}
			FOutpostKernPatchRow Row;
			Row.EastCm = static_cast<float>(East);
			Row.SouthCm = static_cast<float>(South);
			Row.TemplateIndex = FMath::RoundToInt(TplIdx);
			Row.YawDeg = static_cast<float>(Yaw);
			if (RArr->Num() >= 5)
			{
				double Ground = 0.0;
				if ((*RArr)[4]->TryGetNumber(Ground))
				{
					Row.GroundCm = static_cast<float>(Ground);
				}
			}
			if (RArr->Num() >= 6)
			{
				const TArray<TSharedPtr<FJsonValue>>* DeltaArr = nullptr;
				if ((*RArr)[5].IsValid() && (*RArr)[5]->TryGetArray(DeltaArr) && DeltaArr)
				{
					Row.MemberDeltaCm.Reserve(DeltaArr->Num());
					for (const TSharedPtr<FJsonValue>& DVal : *DeltaArr)
					{
						double D = 0.0;
						DVal->TryGetNumber(D);
						Row.MemberDeltaCm.Add(static_cast<float>(D));
					}
				}
			}
			OutFile.Rows.Add(MoveTemp(Row));
		}
		return true;
	}

	bool ParseKernTreesFile(const FString& FilePath, FOutpostKernTreesFile& OutFile, FString* OutError)
	{
		OutFile = FOutpostKernTreesFile();
		OutFile.LodDistanceCm = { 1500.f, 3300.f, 6500.f, 9500.f };

		FString JsonText;
		if (!FFileHelper::LoadFileToString(JsonText, *FilePath))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Cannot read Baumgruppen file '%s'"), *FilePath); }
			return false;
		}
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
		if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Invalid JSON in Baumgruppen file '%s'"), *FilePath); }
			return false;
		}

		const TArray<TSharedPtr<FJsonValue>>* LodArr = nullptr;
		if (Root->TryGetArrayField(TEXT("lodDistanceCm"), LodArr) && LodArr && !LodArr->IsEmpty())
		{
			OutFile.LodDistanceCm.Reset(LodArr->Num());
			for (const TSharedPtr<FJsonValue>& V : *LodArr)
			{
				double D = 0.0;
				if (V.IsValid() && V->TryGetNumber(D) && D > 0.0)
				{
					OutFile.LodDistanceCm.Add(static_cast<float>(D));
				}
			}
		}

		const TSharedPtr<FJsonObject>* FormsObj = nullptr;
		if (Root->TryGetObjectField(TEXT("forms"), FormsObj) && FormsObj && FormsObj->IsValid())
		{
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*FormsObj)->Values)
			{
				const TSharedPtr<FJsonObject>* FObj = nullptr;
				if (!Pair.Value.IsValid() || !Pair.Value->TryGetObject(FObj) || !FObj || !FObj->IsValid())
				{
					continue;
				}
				FOutpostKernTreeForm Form;
				TArray<FString> WoodNames;
				if ((*FObj)->TryGetStringArrayField(TEXT("wood"), WoodNames))
				{
					for (const FString& W : WoodNames)
					{
						if (!W.IsEmpty()) { Form.Wood.Add(FName(*W)); }
					}
				}
				const TArray<TSharedPtr<FJsonValue>>* CanopyArr = nullptr;
				if ((*FObj)->TryGetArrayField(TEXT("canopy"), CanopyArr) && CanopyArr)
				{
					for (const TSharedPtr<FJsonValue>& CVal : *CanopyArr)
					{
						const TSharedPtr<FJsonObject>* CObj = nullptr;
						FOutpostKernTreePart Part;
						if (CVal.IsValid() && CVal->TryGetObject(CObj) && CObj && CObj->IsValid() && ParseKernTreePartObject(**CObj, Part))
						{
							Form.Canopy.Add(MoveTemp(Part));
						}
					}
				}
				const TArray<TSharedPtr<FJsonValue>>* LevelsArr = nullptr;
				if ((*FObj)->TryGetArrayField(TEXT("levels"), LevelsArr) && LevelsArr)
				{
					for (const TSharedPtr<FJsonValue>& LVal : *LevelsArr)
					{
						const TSharedPtr<FJsonObject>* LObj = nullptr;
						if (!LVal.IsValid() || !LVal->TryGetObject(LObj) || !LObj || !LObj->IsValid())
						{
							continue;
						}
						FOutpostKernTreeLevel Lvl;
						const TSharedPtr<FJsonObject>* CanopyMap = nullptr;
						if ((*LObj)->TryGetObjectField(TEXT("canopy"), CanopyMap) && CanopyMap && CanopyMap->IsValid())
						{
							for (const TPair<FString, TSharedPtr<FJsonValue>>& CP : (*CanopyMap)->Values)
							{
								double Detail = -1.0;
								if (CP.Value.IsValid() && CP.Value->TryGetNumber(Detail))
								{
									Lvl.CanopyLodByMesh.Add(FName(*CP.Key), FMath::RoundToInt(Detail));
								}
							}
						}
						const TArray<TSharedPtr<FJsonValue>>* OmitArr = nullptr;
						if ((*LObj)->TryGetArrayField(TEXT("omit"), OmitArr) && OmitArr)
						{
							for (const TSharedPtr<FJsonValue>& OVal : *OmitArr)
							{
								double Idx = -1.0;
								if (OVal.IsValid() && OVal->TryGetNumber(Idx))
								{
									Lvl.OmitIndices.Add(FMath::RoundToInt(Idx));
								}
							}
						}
						(*LObj)->TryGetNumberField(TEXT("attachmentBudget"), Lvl.AttachmentBudget);
						Form.Levels.Add(MoveTemp(Lvl));
					}
				}
				const TSharedPtr<FJsonObject>* GrowthObj = nullptr;
				if ((*FObj)->TryGetObjectField(TEXT("growth"), GrowthObj) && GrowthObj && GrowthObj->IsValid())
				{
					SceneReadVec3Field(**GrowthObj, TEXT("distance_cm"), Form.Growth.DistanceCm);
					(*GrowthObj)->TryGetNumberField(TEXT("max_lod0"), Form.Growth.MaxLod0);
					(*GrowthObj)->TryGetNumberField(TEXT("triangle_limit"), Form.Growth.TriangleLimit);

					const TArray<TSharedPtr<FJsonValue>>* SockArr = nullptr;
					if ((*GrowthObj)->TryGetArrayField(TEXT("sockets"), SockArr) && SockArr)
					{
						for (const TSharedPtr<FJsonValue>& SVal : *SockArr)
						{
							const TSharedPtr<FJsonObject>* SObj = nullptr;
							FOutpostKernTreePart Sock;
							if (SVal.IsValid() && SVal->TryGetObject(SObj) && SObj && SObj->IsValid() && ParseKernTreePartObject(**SObj, Sock))
							{
								Form.Growth.Sockets.Add(MoveTemp(Sock));
							}
						}
					}
					const TSharedPtr<FJsonObject>* CostsObj = nullptr;
					if ((*GrowthObj)->TryGetObjectField(TEXT("costs"), CostsObj) && CostsObj && CostsObj->IsValid())
					{
						for (const TPair<FString, TSharedPtr<FJsonValue>>& CostPair : (*CostsObj)->Values)
						{
							const TArray<TSharedPtr<FJsonValue>>* CostArr = nullptr;
							if (!CostPair.Value.IsValid() || !CostPair.Value->TryGetArray(CostArr) || !CostArr)
							{
								continue;
							}
							TArray<int32> CostList;
							CostList.Reserve(CostArr->Num());
							for (const TSharedPtr<FJsonValue>& CVal : *CostArr)
							{
								double Tris = 0.0;
								CVal->TryGetNumber(Tris);
								CostList.Add(FMath::Max(0, FMath::RoundToInt(Tris)));
							}
							Form.Growth.Costs.Add(FName(*CostPair.Key), MoveTemp(CostList));
						}
					}
				}
				OutFile.Forms.Add(FName(*Pair.Key), MoveTemp(Form));
			}
		}

		const TArray<TSharedPtr<FJsonValue>>* InstArr = nullptr;
		if (!Root->TryGetArrayField(TEXT("instances"), InstArr) || !InstArr)
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Baumgruppen '%s' missing 'instances'"), *FilePath); }
			return false;
		}
		OutFile.Instances.Reserve(InstArr->Num());
		for (const TSharedPtr<FJsonValue>& IVal : *InstArr)
		{
			const TSharedPtr<FJsonObject>* IObj = nullptr;
			if (!IVal.IsValid() || !IVal->TryGetObject(IObj) || !IObj || !IObj->IsValid())
			{
				continue;
			}
			FString MeshStr;
			FVector PosCm = FVector::ZeroVector;
			if (!(*IObj)->TryGetStringField(TEXT("mesh"), MeshStr) || MeshStr.IsEmpty() || !SceneReadVec3Field(**IObj, TEXT("cm"), PosCm))
			{
				continue;
			}
			FOutpostKernTreeInstance Inst;
			Inst.Mesh = FName(*MeshStr);
			Inst.PosCm = PosCm;
			double Yaw = 0.0, Pitch = 0.0, Roll = 0.0;
			(*IObj)->TryGetNumberField(TEXT("yaw"), Yaw);
			(*IObj)->TryGetNumberField(TEXT("pitch"), Pitch);
			(*IObj)->TryGetNumberField(TEXT("roll"), Roll);
			Inst.Yaw = static_cast<float>(Yaw);
			Inst.Pitch = static_cast<float>(Pitch);
			Inst.Roll = static_cast<float>(Roll);
			FVector ScaleVec = FVector::OneVector;
			if (SceneReadVec3Field(**IObj, TEXT("scale"), ScaleVec))
			{
				Inst.Scale = ScaleVec;
			}
			FString ZoneStr;
			if ((*IObj)->TryGetStringField(TEXT("zone"), ZoneStr) && !ZoneStr.IsEmpty())
			{
				Inst.Zone = FName(*ZoneStr);
			}
			const TArray<TSharedPtr<FJsonValue>>* SocksArr = nullptr;
			if ((*IObj)->TryGetArrayField(TEXT("sockets"), SocksArr) && SocksArr)
			{
				Inst.SocketIndices.Reserve(SocksArr->Num());
				for (const TSharedPtr<FJsonValue>& SV : *SocksArr)
				{
					double Idx = -1.0;
					if (SV.IsValid() && SV->TryGetNumber(Idx))
					{
						Inst.SocketIndices.Add(FMath::RoundToInt(Idx));
					}
				}
			}
			OutFile.Instances.Add(MoveTemp(Inst));
		}
		return true;
	}

	bool ParseFogBandsFile(const FString& FilePath, TArray<FOutpostFogBandDef>& OutBands, FString* OutError)
	{
		OutBands.Reset();
		FString JsonText;
		if (!FFileHelper::LoadFileToString(JsonText, *FilePath))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Cannot read Nebel file '%s'"), *FilePath); }
			return false;
		}
		TArray<TSharedPtr<FJsonValue>> Arr;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
		if (!FJsonSerializer::Deserialize(Reader, Arr))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Invalid JSON array in Nebel file '%s'"), *FilePath); }
			return false;
		}
		OutBands.Reserve(Arr.Num());
		for (const TSharedPtr<FJsonValue>& Val : Arr)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (!Val.IsValid() || !Val->TryGetObject(Obj) || !Obj || !Obj->IsValid())
			{
				continue;
			}
			FOutpostFogBandDef Band;
			double Peak = 0.0;
			if (!SceneReadVec3Field(**Obj, TEXT("cm"), Band.PosCm)
				|| !SceneReadVec3Field(**Obj, TEXT("radiusCm"), Band.RadiusCm)
				|| !SceneReadColorField(**Obj, TEXT("colorLinear"), Band.ColorLinear)
				|| !(*Obj)->TryGetNumberField(TEXT("peakOpacity"), Peak))
			{
				continue;
			}
			if (Band.RadiusCm.GetMin() <= 0.0 || Peak <= 0.0)
			{
				continue;
			}
			Band.PeakOpacity = FMath::Clamp(static_cast<float>(Peak), 0.0001f, 1.0f);
			OutBands.Add(Band);
		}
		return !OutBands.IsEmpty();
	}

	FTransform ComposeKernTreeChild(const FOutpostKernTreeInstance& Tree, const FOutpostKernTreePart& Child)
	{
		// Exact mirror-aware composition from art-source/plants/hain/stage_scene.py::compose.
		const float Mirror = Tree.Scale.X < 0.f ? -1.f : 1.f;
		const double X = Child.PosCm.X * Tree.Scale.X;
		const double Y = Child.PosCm.Y * Tree.Scale.Y;
		const double Z = Child.PosCm.Z * Tree.Scale.Z;
		const double Rad = FMath::DegreesToRadians(static_cast<double>(Tree.Yaw));
		const double C = FMath::Cos(Rad);
		const double S = FMath::Sin(Rad);
		const FVector WorldPos(
			Tree.PosCm.X + X * C - Y * S,
			Tree.PosCm.Y + X * S + Y * C,
			Tree.PosCm.Z + Z);
		const FRotator WorldRot(
			Mirror * Child.Pitch,
			Tree.Yaw + Mirror * Child.Yaw,
			Child.Roll);
		const FVector WorldScale(
			Tree.Scale.X * Child.Scale.X,
			Tree.Scale.Y * Child.Scale.Y,
			Tree.Scale.Z * Child.Scale.Z);
		return ComputeInstanceTransform(WorldPos, WorldRot, WorldScale);
	}

	FVector WorldToKernTreeLocal(const FOutpostKernTreeInstance& Tree, const FVector& WorldPosCm)
	{
		const double Dx = WorldPosCm.X - Tree.PosCm.X;
		const double Dy = WorldPosCm.Y - Tree.PosCm.Y;
		const double Dz = WorldPosCm.Z - Tree.PosCm.Z;
		const double Rad = FMath::DegreesToRadians(static_cast<double>(Tree.Yaw));
		const double C = FMath::Cos(Rad);
		const double S = FMath::Sin(Rad);
		const double Rx = Dx * C + Dy * S;
		const double Ry = -Dx * S + Dy * C;
		const double Sx = FMath::IsNearlyZero(Tree.Scale.X) ? 1.0 : Tree.Scale.X;
		const double Sy = FMath::IsNearlyZero(Tree.Scale.Y) ? 1.0 : Tree.Scale.Y;
		const double Sz = FMath::IsNearlyZero(Tree.Scale.Z) ? 1.0 : Tree.Scale.Z;
		return FVector(Rx / Sx, Ry / Sy, Dz / Sz);
	}

	void ChooseKernAttachments(
		const FOutpostKernTreeGrowth& Growth,
		const TArray<int32>& SocketIndices,
		const FVector& LocalCameraCm,
		int32 WoodLod,
		int32 AttachmentBudget,
		TArray<int32>& OutLevels)
	{
		const int32 Count = SocketIndices.Num();
		OutLevels.Init(-1, Count);
		if (Count == 0 || WoodLod >= 3)
		{
			return;
		}
		int32 Left = AttachmentBudget >= 0 ? AttachmentBudget : Growth.TriangleLimit;
		if (Left <= 0)
		{
			return;
		}

		TArray<double> Distances;
		Distances.SetNumUninitialized(Count);
		TArray<int32> Order;
		Order.SetNumUninitialized(Count);
		for (int32 k = 0; k < Count; ++k)
		{
			Order[k] = k;
			const int32 SockIdx = SocketIndices[k];
			Distances[k] = Growth.Sockets.IsValidIndex(SockIdx)
				? FVector::Dist(LocalCameraCm, Growth.Sockets[SockIdx].PosCm)
				: TNumericLimits<double>::Max();
		}
		Algo::StableSort(Order, [&Distances](int32 A, int32 B) { return Distances[A] < Distances[B]; });

		const double Near = Growth.DistanceCm.X;
		const double Middle = Growth.DistanceCm.Y;
		const double Far = Growth.DistanceCm.Z;

		for (int32 Rank = 0; Rank < Count; ++Rank)
		{
			const int32 k = Order[Rank];
			const int32 SockIdx = SocketIndices[k];
			if (!Growth.Sockets.IsValidIndex(SockIdx))
			{
				continue;
			}
			const double D = Distances[k];
			int32 Wanted = -1;
			if (D < Near && Rank < Growth.MaxLod0 && WoodLod == 0)
			{
				Wanted = 0;
			}
			else if (D < Middle)
			{
				Wanted = FMath::Max(1, WoodLod);
			}
			else if (D < Far)
			{
				Wanted = 2;
			}
			if (Wanted < 0)
			{
				continue;
			}
			const TArray<int32>* Costs = Growth.Costs.Find(Growth.Sockets[SockIdx].Mesh);
			if (!Costs)
			{
				continue;
			}
			int32 Chosen = -1;
			for (int32 L = Wanted; L <= 2 && Costs->IsValidIndex(L); ++L)
			{
				if ((*Costs)[L] <= Left)
				{
					Chosen = L;
					break;
				}
			}
			if (Chosen >= 0)
			{
				OutLevels[k] = Chosen;
				Left -= (*Costs)[Chosen];
			}
		}
	}
} // namespace OutpostSceneRules

void FOutpostKernPatchSpatialGrid::Reset()
{
	Cells.Reset();
	MaxVisibleRadiusCmPerTier = FVector::ZeroVector;
	IndexedRowCount = 0;
}

void FOutpostKernPatchSpatialGrid::BuildFrom(const FOutpostKernPatchesFile& File, float InCellSizeCm)
{
	Reset();
	CellSizeCm = FMath::Max(500.f, InCellSizeCm);

	double MaxR0 = 0.0, MaxR1 = 0.0, MaxR2 = 0.0;
	for (int32 GroupIdx = 0; GroupIdx < File.RangeM.Num(); ++GroupIdx)
	{
		const FVector& R = File.RangeM[GroupIdx];
		MaxR0 = FMath::Max(MaxR0, R.X * 100.0);
		MaxR1 = FMath::Max(MaxR1, R.Y * 100.0);
		MaxR2 = FMath::Max(MaxR2, R.Z * 100.0);
		if (File.FarM.IsValidIndex(GroupIdx))
		{
			const FVector& F = File.FarM[GroupIdx];
			MaxR0 = FMath::Max(MaxR0, F.X * 100.0);
			MaxR1 = FMath::Max(MaxR1, F.Y * 100.0);
			MaxR2 = FMath::Max(MaxR2, F.Z * 100.0);
		}
	}
	MaxVisibleRadiusCmPerTier = FVector(MaxR0, MaxR1, MaxR2);

	const float InvCell = 1.f / CellSizeCm;
	for (int32 RowIdx = 0; RowIdx < File.Rows.Num(); ++RowIdx)
	{
		const FOutpostKernPatchRow& Row = File.Rows[RowIdx];
		const FIntPoint Key(
			FMath::FloorToInt(Row.EastCm * InvCell),
			FMath::FloorToInt(Row.SouthCm * InvCell));
		Cells.FindOrAdd(Key).Add(RowIdx);
	}
	IndexedRowCount = File.Rows.Num();
}

float FOutpostKernPatchSpatialGrid::GetMaxVisibleRadiusCm(int32 QualityTier) const
{
	if (QualityTier <= 0) { return static_cast<float>(MaxVisibleRadiusCmPerTier.X); }
	if (QualityTier == 1) { return static_cast<float>(MaxVisibleRadiusCmPerTier.Y); }
	return static_cast<float>(MaxVisibleRadiusCmPerTier.Z);
}

int32 FOutpostKernPatchSpatialGrid::QueryCandidateRows(const FVector& CameraPosCm, float MaxRadiusCm, TArray<int32>& OutRowIndices) const
{
	OutRowIndices.Reset();
	if (Cells.IsEmpty() || MaxRadiusCm <= 0.f)
	{
		return 0;
	}
	const float InvCell = 1.f / CellSizeCm;
	const int32 MinX = FMath::FloorToInt((static_cast<float>(CameraPosCm.X) - MaxRadiusCm) * InvCell);
	const int32 MaxX = FMath::FloorToInt((static_cast<float>(CameraPosCm.X) + MaxRadiusCm) * InvCell);
	const int32 MinY = FMath::FloorToInt((static_cast<float>(CameraPosCm.Y) - MaxRadiusCm) * InvCell);
	const int32 MaxY = FMath::FloorToInt((static_cast<float>(CameraPosCm.Y) + MaxRadiusCm) * InvCell);

	int32 CellsVisited = 0;
	for (int32 Cy = MinY; Cy <= MaxY; ++Cy)
	{
		for (int32 Cx = MinX; Cx <= MaxX; ++Cx)
		{
			CellsVisited++;
			if (const TArray<int32>* Bucket = Cells.Find(FIntPoint(Cx, Cy)))
			{
				OutRowIndices.Append(*Bucket);
			}
		}
	}
	return CellsVisited;
}

void FOutpostKernVergeSpatialGrid::Reset()
{
	Cells.Reset();
	IndexedTuftCount = 0;
}

void FOutpostKernVergeSpatialGrid::BuildFrom(const FOutpostKernVergeData& Data, float InCellSizeCm)
{
	Reset();
	CellSizeCm = FMath::Max(500.f, InCellSizeCm);
	const float InvCell = 1.f / CellSizeCm;
	for (int32 i = 0; i < Data.Tufts.Num(); ++i)
	{
		const FOutpostKernVergeTuft& Tuft = Data.Tufts[i];
		const FIntPoint Key(
			FMath::FloorToInt(static_cast<float>(Tuft.PosCm.X) * InvCell),
			FMath::FloorToInt(static_cast<float>(Tuft.PosCm.Y) * InvCell));
		Cells.FindOrAdd(Key).Add(i);
	}
	IndexedTuftCount = Data.Tufts.Num();
}

int32 FOutpostKernVergeSpatialGrid::QueryCandidateTufts(const FVector& CameraPosCm, float MaxRadiusCm, TArray<int32>& OutIndices) const
{
	OutIndices.Reset();
	if (Cells.IsEmpty() || MaxRadiusCm <= 0.f || CellSizeCm <= 1.f)
	{
		return 0;
	}
	const float InvCell = 1.f / CellSizeCm;
	const int32 MinX = FMath::FloorToInt((static_cast<float>(CameraPosCm.X) - MaxRadiusCm) * InvCell);
	const int32 MaxX = FMath::FloorToInt((static_cast<float>(CameraPosCm.X) + MaxRadiusCm) * InvCell);
	const int32 MinY = FMath::FloorToInt((static_cast<float>(CameraPosCm.Y) - MaxRadiusCm) * InvCell);
	const int32 MaxY = FMath::FloorToInt((static_cast<float>(CameraPosCm.Y) + MaxRadiusCm) * InvCell);

	int32 CellsVisited = 0;
	for (int32 Cy = MinY; Cy <= MaxY; ++Cy)
	{
		for (int32 Cx = MinX; Cx <= MaxX; ++Cx)
		{
			CellsVisited++;
			if (const TArray<int32>* Bucket = Cells.Find(FIntPoint(Cx, Cy)))
			{
				OutIndices.Append(*Bucket);
			}
		}
	}
	return CellsVisited;
}

namespace OutpostSceneRules
{
	int32 MapOutpostQualityTierToKernTier(int32 QualityTierIndex)
	{
		if (QualityTierIndex <= 0) { return 0; } // Low -> Kern 0 (Niedrig)
		if (QualityTierIndex == 1) { return 1; } // Medium -> Kern 1 (Mittel)
		return 2;                                // High / VeryHigh -> Kern 2 (Hoch)
	}

	EOutpostKernDegradeStage StepKernDegradeStage(
		EOutpostKernDegradeStage Current,
		float DeltaSeconds,
		float AvgFrameMs,
		float TargetFrameMs,
		bool bAutoScaleReduced,
		float& InOutOverBudgetSeconds,
		float& InOutUnderBudgetSeconds)
	{
		const float Dt = FMath::Max(0.f, DeltaSeconds);
		const float SafeTarget = FMath::Max(4.f, TargetFrameMs);
		const bool bOverBudget = AvgFrameMs > SafeTarget * 1.25f || (bAutoScaleReduced && AvgFrameMs > SafeTarget * 1.10f);
		const bool bUnderBudget = !bAutoScaleReduced && AvgFrameMs > 0.f && AvgFrameMs < SafeTarget * 0.85f;

		if (bOverBudget)
		{
			InOutOverBudgetSeconds += Dt;
			InOutUnderBudgetSeconds = 0.f;
			if (InOutOverBudgetSeconds >= 3.0f && static_cast<uint8>(Current) < static_cast<uint8>(EOutpostKernDegradeStage::TightenTreeLods))
			{
				InOutOverBudgetSeconds = 0.f;
				return static_cast<EOutpostKernDegradeStage>(static_cast<uint8>(Current) + 1);
			}
		}
		else if (bUnderBudget)
		{
			InOutUnderBudgetSeconds += Dt;
			InOutOverBudgetSeconds = 0.f;
			if (InOutUnderBudgetSeconds >= 8.0f && static_cast<uint8>(Current) > 0)
			{
				InOutUnderBudgetSeconds = 0.f;
				return static_cast<EOutpostKernDegradeStage>(static_cast<uint8>(Current) - 1);
			}
		}
		else
		{
			InOutOverBudgetSeconds = FMath::Max(0.f, InOutOverBudgetSeconds - Dt * 0.5f);
			InOutUnderBudgetSeconds = FMath::Max(0.f, InOutUnderBudgetSeconds - Dt * 0.5f);
		}
		return Current;
	}

	void EvaluateKernTreesWithDegrade(
		const FOutpostKernTreesFile& File,
		const FVector& CameraPosCm,
		EOutpostKernDegradeStage DegradeStage,
		TArray<FOutpostKernEvaluatedInstance>& OutInstances,
		FOutpostKernEvalStats* OutStats)
	{
		const bool bDropAttachments = static_cast<uint8>(DegradeStage) >= static_cast<uint8>(EOutpostKernDegradeStage::DropAttachmentsAndTrimFog);
		const double LodDistMultiplier = (DegradeStage == EOutpostKernDegradeStage::TightenTreeLods) ? 0.75 : 1.0;

		TArray<int32> AttachmentLods;
		for (const FOutpostKernTreeInstance& Tree : File.Instances)
		{
			if (OutStats) { OutStats->VisibleTrees++; }
			const FOutpostKernTreeForm* Form = File.Forms.Find(Tree.Mesh);
			if (!Form)
			{
				FString MeshStr = Tree.Mesh.ToString();
				if (!MeshStr.StartsWith(TEXT("SM_")))
				{
					MeshStr = FString(TEXT("SM_Fleck_")) + MeshStr;
				}
				FOutpostKernEvaluatedInstance Eval;
				Eval.Mesh = FName(*MeshStr);
				Eval.Transform = ComputeInstanceTransform(Tree.PosCm, FRotator(Tree.Pitch, Tree.Yaw, Tree.Roll), Tree.Scale);
				Eval.MinLOD = 0;
				Eval.bCastShadow = false;
				Eval.Priority = 0;
				OutInstances.Add(Eval);
				if (OutStats) { OutStats->VisibleTreeParts++; }
				continue;
			}

			if (Form->Levels.IsEmpty())
			{
				continue;
			}
			const int32 MaxLevel = Form->Levels.Num() - 1;
			const int32 ThresholdCount = FMath::Min(MaxLevel, File.LodDistanceCm.Num());
			const double CamDistCm = FVector::Dist(CameraPosCm, Tree.PosCm);
			const double ScaleZ = FMath::Abs(Tree.Scale.Z);
			int32 WoodLod = 0;
			for (int32 i = 0; i < ThresholdCount; ++i)
			{
				if (CamDistCm > ScaleZ * static_cast<double>(File.LodDistanceCm[i]) * LodDistMultiplier)
				{
					WoodLod++;
				}
			}
			const FOutpostKernTreeLevel& Level = Form->Levels[WoodLod];
			const FTransform TreeTransform = ComputeInstanceTransform(Tree.PosCm, FRotator(Tree.Pitch, Tree.Yaw, Tree.Roll), Tree.Scale);
			const bool bTreeShadow = WoodLod < 3 && (DegradeStage != EOutpostKernDegradeStage::TightenTreeLods || WoodLod < 2);

			for (FName WoodMesh : Form->Wood)
			{
				FOutpostKernEvaluatedInstance Eval;
				Eval.Mesh = WoodMesh;
				Eval.Transform = TreeTransform;
				Eval.MinLOD = WoodLod;
				Eval.bCastShadow = bTreeShadow;
				Eval.Priority = 0;
				OutInstances.Add(Eval);
				if (OutStats) { OutStats->VisibleTreeParts++; }
			}

			for (int32 Ci = 0; Ci < Form->Canopy.Num(); ++Ci)
			{
				if (Level.OmitIndices.Contains(Ci))
				{
					continue;
				}
				const FOutpostKernTreePart& Child = Form->Canopy[Ci];
				const int32* DetailPtr = Level.CanopyLodByMesh.Find(Child.Mesh);
				if (!DetailPtr || *DetailPtr < 0)
				{
					continue;
				}
				FOutpostKernEvaluatedInstance Eval;
				Eval.Mesh = Child.Mesh;
				Eval.Transform = ComposeKernTreeChild(Tree, Child);
				Eval.MinLOD = *DetailPtr;
				Eval.bCastShadow = bTreeShadow;
				Eval.Priority = 0;
				OutInstances.Add(Eval);
				if (OutStats) { OutStats->VisibleTreeParts++; }
			}

			if (!bDropAttachments && !Tree.SocketIndices.IsEmpty() && Level.AttachmentBudget > 0 && WoodLod < 3)
			{
				const FVector LocalCam = WorldToKernTreeLocal(Tree, CameraPosCm);
				ChooseKernAttachments(Form->Growth, Tree.SocketIndices, LocalCam, WoodLod, Level.AttachmentBudget, AttachmentLods);
				for (int32 k = 0; k < Tree.SocketIndices.Num(); ++k)
				{
					const int32 Detail = AttachmentLods[k];
					const int32 SockIdx = Tree.SocketIndices[k];
					if (Detail < 0 || !Form->Growth.Sockets.IsValidIndex(SockIdx))
					{
						continue;
					}
					const FOutpostKernTreePart& Sock = Form->Growth.Sockets[SockIdx];
					FOutpostKernEvaluatedInstance Eval;
					Eval.Mesh = Sock.Mesh;
					Eval.Transform = ComposeKernTreeChild(Tree, Sock);
					Eval.MinLOD = Detail;
					Eval.bCastShadow = false;
					Eval.Priority = 0;
					OutInstances.Add(Eval);
					if (OutStats)
					{
						OutStats->VisibleTreeParts++;
						OutStats->VisibleAttachments++;
					}
				}
			}
		}
	}

	void EvaluateKernTrees(
		const FOutpostKernTreesFile& File,
		const FVector& CameraPosCm,
		TArray<FOutpostKernEvaluatedInstance>& OutInstances)
	{
		EvaluateKernTreesWithDegrade(File, CameraPosCm, EOutpostKernDegradeStage::None, OutInstances, nullptr);
	}

	void EvaluateKernPatchesSpatial(
		const FOutpostKernPatchesFile& File,
		const FOutpostKernPatchSpatialGrid& Grid,
		const FVector& CameraPosCm,
		int32 QualityTier,
		EOutpostKernDegradeStage DegradeStage,
		TArray<FOutpostKernEvaluatedInstance>& OutInstances,
		FOutpostKernEvalStats* OutStats)
	{
		int32 Tier = FMath::Clamp(QualityTier, 0, 2);
		double NearRangeScale = 1.0;
		double FarRangeScale = 1.0;
		if (DegradeStage == EOutpostKernDegradeStage::ShortenFarSilhouettes)
		{
			FarRangeScale = 0.60;
		}
		else if (DegradeStage == EOutpostKernDegradeStage::LowerGroundPatchTier)
		{
			Tier = FMath::Max(0, Tier - 1);
			FarRangeScale = 0.0;
		}
		else if (DegradeStage == EOutpostKernDegradeStage::TightenTreeLods)
		{
			Tier = FMath::Max(0, Tier - 1);
			NearRangeScale = 0.70;
			FarRangeScale = 0.0;
		}

		const int32 FarLod = 2 - Tier;
		const double CamX = CameraPosCm.X;
		const double CamY = CameraPosCm.Y;

		TArray<int32> CandidateRows;
		const bool bUseGrid = Grid.IndexedRowCount == File.Rows.Num() && !Grid.Cells.IsEmpty();
		int32 CellsVisited = 0;
		if (bUseGrid)
		{
			const float MaxRadiusCm = Grid.GetMaxVisibleRadiusCm(Tier) * static_cast<float>(FMath::Max(NearRangeScale, FarRangeScale));
			CellsVisited = Grid.QueryCandidateRows(CameraPosCm, MaxRadiusCm, CandidateRows);
		}
		else
		{
			CandidateRows.Reserve(File.Rows.Num());
			for (int32 i = 0; i < File.Rows.Num(); ++i)
			{
				CandidateRows.Add(i);
			}
		}

		if (OutStats)
		{
			OutStats->QualityTier = Tier;
			OutStats->DegradeStage = DegradeStage;
			OutStats->SpatialCellsVisited = CellsVisited;
			OutStats->SpatialCandidateGroups = CandidateRows.Num();
		}

		for (int32 RowIdx : CandidateRows)
		{
			if (!File.Rows.IsValidIndex(RowIdx))
			{
				continue;
			}
			const FOutpostKernPatchRow& Row = File.Rows[RowIdx];
			if (!File.Templates.IsValidIndex(Row.TemplateIndex))
			{
				continue;
			}
			const FOutpostKernPatchTemplate& Tpl = File.Templates[Row.TemplateIndex];
			if (!File.RangeM.IsValidIndex(Tpl.RangeIndex) || !File.FarM.IsValidIndex(Tpl.RangeIndex))
			{
				continue;
			}
			const double RangeM = static_cast<double>(FOutpostKernPatchesFile::GetTierMeters(File.RangeM[Tpl.RangeIndex], Tier)) * NearRangeScale;
			const double FarM = static_cast<double>(FOutpostKernPatchesFile::GetTierMeters(File.FarM[Tpl.RangeIndex], Tier)) * FarRangeScale;
			const double MaxDistCm = FMath::Max(RangeM, FarM) * 100.0;
			const double Dx = static_cast<double>(Row.EastCm) - CamX;
			const double Dy = static_cast<double>(Row.SouthCm) - CamY;
			if (FMath::Abs(Dx) > MaxDistCm || FMath::Abs(Dy) > MaxDistCm)
			{
				continue;
			}
			const double DistM = FMath::Sqrt(Dx * Dx + Dy * Dy) * 0.01;
			if (DistM <= RangeM)
			{
				const double Rad = FMath::DegreesToRadians(static_cast<double>(Row.YawDeg));
				const double C = FMath::Cos(Rad);
				const double S = FMath::Sin(Rad);
				int32 EmittedMembers = 0;
				for (int32 Mi = 0; Mi < Tpl.Members.Num(); ++Mi)
				{
					const FOutpostKernPatchMember& M = Tpl.Members[Mi];
					if (M.MinTier > Tier)
					{
						continue;
					}
					const double WorldX = static_cast<double>(Row.EastCm) + C * M.EastCm - S * M.SouthCm;
					const double WorldY = static_cast<double>(Row.SouthCm) + S * M.EastCm + C * M.SouthCm;
					const double WorldZ = static_cast<double>(Row.GroundCm) + (Row.MemberDeltaCm.IsValidIndex(Mi) ? Row.MemberDeltaCm[Mi] : 0.0);
					const float UniformScale = static_cast<float>(M.ScalePermille) * 0.001f;

					FOutpostKernEvaluatedInstance Eval;
					Eval.Mesh = M.Mesh;
					Eval.Transform = ComputeInstanceTransform(
						FVector(WorldX, WorldY, WorldZ),
						FRotator(0.f, Row.YawDeg + M.YawDeg, 0.f),
						FVector(UniformScale));
					Eval.MinLOD = 0;
					Eval.bCastShadow = false;
					Eval.Priority = 1;
					OutInstances.Add(Eval);
					EmittedMembers++;
				}
				if (OutStats && EmittedMembers > 0)
				{
					OutStats->VisibleNearGroups++;
					OutStats->VisibleNearPlants += EmittedMembers;
				}
			}
			else if (FarM > 0.0 && DistM <= FarM && !Tpl.FarMesh.IsNone())
			{
				FOutpostKernEvaluatedInstance Eval;
				Eval.Mesh = Tpl.FarMesh;
				Eval.Transform = ComputeInstanceTransform(
					FVector(Row.EastCm, Row.SouthCm, Row.GroundCm),
					FRotator(0.f, Row.YawDeg, 0.f),
					FVector::OneVector);
				Eval.MinLOD = FarLod;
				Eval.bCastShadow = false;
				Eval.Priority = 2;
				OutInstances.Add(Eval);
				if (OutStats)
				{
					OutStats->VisibleFarGroups++;
				}
			}
		}
	}

	void EvaluateKernPatches(
		const FOutpostKernPatchesFile& File,
		const FVector& CameraPosCm,
		int32 QualityTier,
		TArray<FOutpostKernEvaluatedInstance>& OutInstances)
	{
		static const FOutpostKernPatchSpatialGrid EmptyGrid;
		EvaluateKernPatchesSpatial(File, EmptyGrid, CameraPosCm, QualityTier, EOutpostKernDegradeStage::None, OutInstances, nullptr);
	}

	bool ParseKernPathsFile(
		const FString& FilePath,
		FOutpostSceneFile& OutFile,
		FString* OutError,
		FOutpostKernVergeData* OutVergeData,
		FOutpostKernVergeData* OutShrubData)
	{
		// Path parts default to NO collision unless an individual instance explicitly sets useUCX:true or collision:true.
		if (!ParseSceneFile(FilePath, /*bUseFbxCollisionByDefault=*/false, OutFile, OutError))
		{
			return false;
		}
		OutFile.SectionName = TEXT("KernWege");
		for (FOutpostSceneInstance& Inst : OutFile.Instances)
		{
			if (Inst.Zone.IsNone())
			{
				Inst.Zone = TEXT("kern_wege");
			}
		}

		if (OutVergeData || OutShrubData)
		{
			if (OutVergeData) { *OutVergeData = FOutpostKernVergeData(); }
			if (OutShrubData) { *OutShrubData = FOutpostKernVergeData::MakeShrubDefaults(); }

			FString JsonText;
			TSharedPtr<FJsonObject> Root;
			if (FFileHelper::LoadFileToString(JsonText, *FilePath))
			{
				const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
				if (FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid())
				{
					auto ParsePlantStrip = [&](const TCHAR* ArrayKey, const TCHAR* LodKey, FName DefaultZone, FOutpostKernVergeData* Target)
					{
						if (!Target) { return; }

						const TArray<TSharedPtr<FJsonValue>>* LodArr = nullptr;
						if (Root->TryGetArrayField(LodKey, LodArr) && LodArr)
						{
							for (int32 Tier = 0; Tier < FMath::Min(3, LodArr->Num()); ++Tier)
							{
								const TArray<TSharedPtr<FJsonValue>>* TierVals = nullptr;
								if ((*LodArr)[Tier].IsValid() && (*LodArr)[Tier]->TryGetArray(TierVals) && TierVals && TierVals->Num() >= 3)
								{
									double T0 = 0.0, T1 = 0.0, T2 = 0.0;
									if ((*TierVals)[0]->TryGetNumber(T0) && (*TierVals)[1]->TryGetNumber(T1) && (*TierVals)[2]->TryGetNumber(T2)
										&& T0 > 0.0 && T1 >= T0 && T2 >= T1)
									{
										Target->LodThresholdsM[Tier] = FVector(T0, T1, T2);
									}
								}
							}
						}

						const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
						if (Root->TryGetArrayField(ArrayKey, Arr) && Arr)
						{
							Target->bHasVergeArray = true;
							Target->Tufts.Reserve(Arr->Num());
							for (const TSharedPtr<FJsonValue>& Val : *Arr)
							{
								const TSharedPtr<FJsonObject>* Obj = nullptr;
								if (!Val.IsValid() || !Val->TryGetObject(Obj) || !Obj || !Obj->IsValid())
								{
									continue;
								}
								FString MeshStr;
								if (!(*Obj)->TryGetStringField(TEXT("mesh"), MeshStr) || MeshStr.IsEmpty())
								{
									continue;
								}
								const TArray<TSharedPtr<FJsonValue>>* CmArr = nullptr;
								if (!(*Obj)->TryGetArrayField(TEXT("cm"), CmArr) || !CmArr || CmArr->Num() < 3)
								{
									continue;
								}
								double X = 0.0, Y = 0.0, Z = 0.0;
								if (!(*CmArr)[0]->TryGetNumber(X) || !(*CmArr)[1]->TryGetNumber(Y) || !(*CmArr)[2]->TryGetNumber(Z))
								{
									continue;
								}

								FOutpostKernVergeTuft Item;
								Item.Mesh = FName(*MeshStr);
								Item.PosCm = FVector(X, Y, Z);
								Item.Zone = DefaultZone;
								double Num = 0.0;
								if ((*Obj)->TryGetNumberField(TEXT("yaw"), Num)) { Item.Yaw = static_cast<float>(Num); }
								if ((*Obj)->TryGetNumberField(TEXT("pitch"), Num)) { Item.Pitch = static_cast<float>(Num); }
								if ((*Obj)->TryGetNumberField(TEXT("roll"), Num)) { Item.Roll = static_cast<float>(Num); }

								const TArray<TSharedPtr<FJsonValue>>* ScArr = nullptr;
								if ((*Obj)->TryGetArrayField(TEXT("scale"), ScArr) && ScArr && ScArr->Num() >= 3)
								{
									double Sx = 1.0, Sy = 1.0, Sz = 1.0;
									if ((*ScArr)[0]->TryGetNumber(Sx) && (*ScArr)[1]->TryGetNumber(Sy) && (*ScArr)[2]->TryGetNumber(Sz))
									{
										Item.Scale = FVector(Sx, Sy, Sz);
									}
								}
								FString ZoneStr;
								if ((*Obj)->TryGetStringField(TEXT("zone"), ZoneStr) && !ZoneStr.IsEmpty())
								{
									Item.Zone = FName(*ZoneStr);
								}
								Target->Tufts.Add(MoveTemp(Item));
							}
						}
					};

					// Optional roadside grass tufts ("verge" / "vergeLodM") and path/slope shrubs ("shrubs" / "shrubLodM").
					ParsePlantStrip(TEXT("verge"), TEXT("vergeLodM"), FName(TEXT("wegsaum")), OutVergeData);
					ParsePlantStrip(TEXT("shrubs"), TEXT("shrubLodM"), FName(TEXT("pfadsaum")), OutShrubData);
				}
			}
		}
		return true;
	}

	int32 ComputeVergeLod(double HorizontalDistM, const FVector& ThresholdsM)
	{
		// Exact bank_lod rule from origin/jam/pflanzen:art-source/plants/hain/verge.py:
		// compare horizontal distance in meters against the 3 thresholds; cull beyond the 3rd (32 / 48 / 72 m).
		if (HorizontalDistM > ThresholdsM.Z)
		{
			return -1;
		}
		int32 Lod = 0;
		if (HorizontalDistM > ThresholdsM.X) { ++Lod; }
		if (HorizontalDistM > ThresholdsM.Y) { ++Lod; }
		return Lod;
	}

	int32 ComputeShrubLod(double HorizontalDistM, const FVector& ThresholdsM, int32 MaxAvailableLod)
	{
		// Exact brush_lod_index rule from origin/jam/pflanzen@4f88ccb (trackside.py / stage_scene.py):
		// LOD0 <= T0, LOD1 <= T1, LOD2 <= T2, culled > T2; single-LOD models (MaxAvailableLod == 0) always stay at LOD0.
		const int32 RawLod = ComputeVergeLod(HorizontalDistM, ThresholdsM);
		if (RawLod < 0)
		{
			return -1;
		}
		return FMath::Clamp(RawLod, 0, FMath::Max(0, MaxAvailableLod));
	}

	void EvaluateKernVergeSpatial(
		const FOutpostKernVergeData& Data,
		const FOutpostKernVergeSpatialGrid& Grid,
		const FVector& CameraPosCm,
		int32 QualityTier,
		EOutpostKernDegradeStage DegradeStage,
		TArray<FOutpostKernEvaluatedInstance>& OutInstances,
		FOutpostKernEvalStats* OutStats)
	{
		if (Data.Tufts.IsEmpty())
		{
			return;
		}
		int32 EffectiveTier = FMath::Clamp(QualityTier, 0, 2);
		if (DegradeStage >= EOutpostKernDegradeStage::LowerGroundPatchTier)
		{
			EffectiveTier = FMath::Max(0, EffectiveTier - 1);
		}
		const FVector ThresholdsM = Data.GetThresholdsM(EffectiveTier);
		const double MaxDistCm = ThresholdsM.Z * 100.0;
		if (MaxDistCm <= 0.0)
		{
			return;
		}

		TArray<int32> Candidates;
		const bool bUseGrid = (Grid.IndexedTuftCount == Data.Tufts.Num()) && !Grid.Cells.IsEmpty();
		if (bUseGrid)
		{
			Grid.QueryCandidateTufts(CameraPosCm, static_cast<float>(MaxDistCm), Candidates);
		}
		else
		{
			Candidates.Reserve(Data.Tufts.Num());
			for (int32 i = 0; i < Data.Tufts.Num(); ++i)
			{
				Candidates.Add(i);
			}
		}

		const double CamX = CameraPosCm.X;
		const double CamY = CameraPosCm.Y;
		for (int32 Idx : Candidates)
		{
			if (!Data.Tufts.IsValidIndex(Idx))
			{
				continue;
			}
			const FOutpostKernVergeTuft& Tuft = Data.Tufts[Idx];
			const double Dx = Tuft.PosCm.X - CamX;
			const double Dy = Tuft.PosCm.Y - CamY;
			if (FMath::Abs(Dx) > MaxDistCm || FMath::Abs(Dy) > MaxDistCm)
			{
				continue;
			}
			const double HorizontalDistM = FMath::Sqrt(Dx * Dx + Dy * Dy) * 0.01;
			const int32 Lod = ComputeVergeLod(HorizontalDistM, ThresholdsM);
			if (Lod < 0)
			{
				continue;
			}
			FOutpostKernEvaluatedInstance Eval;
			Eval.Mesh = Tuft.Mesh;
			Eval.Transform = ComputeInstanceTransform(Tuft.PosCm, FRotator(Tuft.Pitch, Tuft.Yaw, Tuft.Roll), Tuft.Scale);
			Eval.MinLOD = Lod;
			Eval.bCastShadow = false;
			Eval.Priority = 1;
			OutInstances.Add(Eval);
			if (OutStats)
			{
				OutStats->VisibleVergeTufts++;
			}
		}
	}

	void EvaluateKernShrubsSpatial(
		const FOutpostKernVergeData& Data,
		const FOutpostKernVergeSpatialGrid& Grid,
		const FVector& CameraPosCm,
		int32 QualityTier,
		EOutpostKernDegradeStage DegradeStage,
		TArray<FOutpostKernEvaluatedInstance>& OutInstances,
		FOutpostKernEvalStats* OutStats,
		const TMap<FName, int32>* MeshMaxLodMap)
	{
		if (Data.Tufts.IsEmpty())
		{
			return;
		}
		int32 EffectiveTier = FMath::Clamp(QualityTier, 0, 2);
		if (DegradeStage >= EOutpostKernDegradeStage::LowerGroundPatchTier)
		{
			EffectiveTier = FMath::Max(0, EffectiveTier - 1);
		}
		const FVector ThresholdsM = Data.GetThresholdsM(EffectiveTier);
		const double MaxDistCm = ThresholdsM.Z * 100.0;
		if (MaxDistCm <= 0.0)
		{
			return;
		}

		TArray<int32> Candidates;
		const bool bUseGrid = (Grid.IndexedTuftCount == Data.Tufts.Num()) && !Grid.Cells.IsEmpty();
		if (bUseGrid)
		{
			Grid.QueryCandidateTufts(CameraPosCm, static_cast<float>(MaxDistCm), Candidates);
		}
		else
		{
			Candidates.Reserve(Data.Tufts.Num());
			for (int32 i = 0; i < Data.Tufts.Num(); ++i)
			{
				Candidates.Add(i);
			}
		}

		const double CamX = CameraPosCm.X;
		const double CamY = CameraPosCm.Y;
		for (int32 Idx : Candidates)
		{
			if (!Data.Tufts.IsValidIndex(Idx))
			{
				continue;
			}
			const FOutpostKernVergeTuft& Shrub = Data.Tufts[Idx];
			const double Dx = Shrub.PosCm.X - CamX;
			const double Dy = Shrub.PosCm.Y - CamY;
			if (FMath::Abs(Dx) > MaxDistCm || FMath::Abs(Dy) > MaxDistCm)
			{
				continue;
			}
			const double HorizontalDistM = FMath::Sqrt(Dx * Dx + Dy * Dy) * 0.01;
			int32 MaxLod = 2;
			if (MeshMaxLodMap)
			{
				if (const int32* FoundMax = MeshMaxLodMap->Find(Shrub.Mesh))
				{
					MaxLod = *FoundMax;
				}
			}
			const int32 Lod = ComputeShrubLod(HorizontalDistM, ThresholdsM, MaxLod);
			if (Lod < 0)
			{
				continue;
			}
			FOutpostKernEvaluatedInstance Eval;
			Eval.Mesh = Shrub.Mesh;
			Eval.Transform = ComputeInstanceTransform(Shrub.PosCm, FRotator(Shrub.Pitch, Shrub.Yaw, Shrub.Roll), Shrub.Scale);
			Eval.MinLOD = Lod;
			Eval.bCastShadow = false;
			Eval.Priority = 1;
			OutInstances.Add(MoveTemp(Eval));
			if (OutStats)
			{
				OutStats->VisibleShrubs++;
			}
		}
	}

	uint64 ComputeKernBucketHash(const TArray<FTransform>& Transforms)
	{
		uint64 Hash = 14695981039346656037ull;
		auto Mix = [&Hash](uint64 Val)
		{
			Hash ^= Val;
			Hash *= 1099511628211ull;
		};
		Mix(static_cast<uint64>(Transforms.Num()));
		for (const FTransform& T : Transforms)
		{
			const FVector Loc = T.GetLocation();
			const FRotator Rot = T.GetRotation().Rotator();
			const FVector Sc = T.GetScale3D();
			Mix(static_cast<uint64>(FMath::RoundToInt(Loc.X * 10.0)));
			Mix(static_cast<uint64>(FMath::RoundToInt(Loc.Y * 10.0)));
			Mix(static_cast<uint64>(FMath::RoundToInt(Loc.Z * 10.0)));
			Mix(static_cast<uint64>(FMath::RoundToInt(Rot.Yaw * 10.0)));
			Mix(static_cast<uint64>(FMath::RoundToInt(Sc.X * 100.0)));
		}
		return Hash;
	}
}

AOutpostScene::AOutpostScene()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent->SetMobility(EComponentMobility::Static);
}

bool AOutpostScene::IsDedicatedServerMode() const
{
	return GetNetMode() == NM_DedicatedServer;
}

bool AOutpostScene::IsGateDoorZone(FName Zone) const
{
	if (Zone.IsNone())
	{
		return false;
	}
	if (const UOutpostGrayboxData* Graybox = UOutpostGrayboxData::Find(this))
	{
		if (Graybox->IsGateZone(Zone))
		{
			return true;
		}
	}
	const FString S = Zone.ToString();
	return S.StartsWith(TEXT("tor_"), ESearchCase::IgnoreCase)
		|| S.StartsWith(TEXT("sperre_"), ESearchCase::IgnoreCase)
		|| S.StartsWith(TEXT("schleusentor_"), ESearchCase::IgnoreCase)
		|| S.Equals(TEXT("letzte_tuer"), ESearchCase::IgnoreCase)
		|| S.Equals(TEXT("tuer_rueckweg"), ESearchCase::IgnoreCase)
		|| S.Equals(TEXT("porter_sperre"), ESearchCase::IgnoreCase);
}

UStaticMesh* AOutpostScene::LoadMeshCached(FName MeshName)
{
	if (MeshName.IsNone())
	{
		return nullptr;
	}
	if (TObjectPtr<UStaticMesh>* Found = MeshCache.Find(MeshName))
	{
		return Found->Get();
	}
	const FString AssetPath = OutpostSceneRules::ResolveMeshAssetPath(MeshName);
	UStaticMesh* Loaded = LoadObject<UStaticMesh>(nullptr, *AssetPath);
	MeshCache.Add(MeshName, Loaded);
	if (Loaded)
	{
		LoadedMeshCount++;
	}
	else if (!MissingMeshNames.Contains(MeshName))
	{
		MissingMeshNames.Add(MeshName);
		UE_LOG(LogTemp, Warning, TEXT("outpost scene: missing mesh '%s' (%s); keeping graybox fallback visible"),
			*MeshName.ToString(), *AssetPath);
	}
	return Loaded;
}

UStaticMesh* AOutpostScene::LoadSpeciesMeshCached(FName SpeciesName)
{
	if (SpeciesName.IsNone())
	{
		return nullptr;
	}
	if (TObjectPtr<UStaticMesh>* Found = SpeciesMeshCache.Find(SpeciesName))
	{
		return Found->Get();
	}
	const FString AssetPath = OutpostSceneRules::ResolveSpeciesAssetPath(SpeciesName);
	UStaticMesh* Loaded = LoadObject<UStaticMesh>(nullptr, *AssetPath);
	SpeciesMeshCache.Add(SpeciesName, Loaded);
	if (Loaded)
	{
		LoadedMeshCount++;
	}
	return Loaded;
}

bool AOutpostScene::HasMetadataCollision(FName MeshName) const
{
	const int32* Count = PlantCollisionCounts.Find(MeshName);
	return Count && *Count > 0;
}

bool AOutpostScene::SpeciesHasCollision(const FOutpostPlantSpeciesDef& Species) const
{
	if (HasMetadataCollision(Species.SpeciesName))
	{
		return true;
	}
	for (const FOutpostPlantPartDef& Part : Species.Parts)
	{
		if (HasMetadataCollision(Part.Mesh))
		{
			return true;
		}
	}
	return false;
}

bool AOutpostScene::ShouldRealCollisionBeActive(FName Zone, bool bUseCollision) const
{
	if (!bUseCollision)
	{
		return false;
	}
	const bool bDedicated = IsDedicatedServerMode();
	if (!bDedicated && !bRealVisualsActive)
	{
		// In graybox comparison mode, graybox blocks are the sole collision source.
		return false;
	}
	if (!Zone.IsNone() && ZonesWithMissingMeshes.Contains(Zone))
	{
		// When a zone falls back to graybox because meshes are missing, keep only graybox collision active.
		return false;
	}
	return true;
}

void AOutpostScene::InitializeScene(
	const TMap<FName, TArray<TObjectPtr<UStaticMeshComponent>>>* InGrayboxZoneMeshes,
	EOutpostCourtyardState InitialCourtyardState,
	const TArray<TObjectPtr<UPointLightComponent>>* InGrayboxLights)
{
	if (bInitialized)
	{
		return;
	}
	bInitialized = true;
	GrayboxZoneMeshesPtr = InGrayboxZoneMeshes;
	GrayboxLightsPtr = InGrayboxLights;
	ActiveCourtyardState = InitialCourtyardState;

	// Load modular plant catalog (38 base + 102 variants = 140 species) and UCX collision metadata (plants + A1 + Wahrzeichen).
	const FString PlantsDir = FPaths::ProjectContentDir() / TEXT("Data/Plants");
	FString PlantErr;
	if (!OutpostSceneRules::ParsePlantCatalog(PlantsDir / TEXT("plants.json"), PlantsDir / TEXT("variants.json"), PlantCatalog, &PlantErr))
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost scene: %s"), *PlantErr);
	}
	if (!OutpostSceneRules::ParseCollisionCounts(PlantsDir / TEXT("models.json"), PlantCollisionCounts))
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost scene: plant/A1 collision metadata not found at %s"), *(PlantsDir / TEXT("models.json")));
	}

	BuildBaseWorldSections();
	BuildCourtyardSection(ActiveCourtyardState);
	ApplyCorePhaseForCourtyardState(ActiveCourtyardState);
	if (const AOutpostGameState* GS = GetWorld() ? GetWorld()->GetGameState<AOutpostGameState>() : nullptr)
	{
		for (const FOutpostSceneSwitchState& Sw : GS->GetSwitchOverrides())
		{
			ApplySwitchState(Sw.SwitchName, Sw.bVisible);
		}
	}
	BindCoreQuestStateListener();
	RefreshVisualMode();
	SyncAllGatesFromWorld();

	// Register newly populated HISM/single world geometry into the NavOctree immediately so courtyard debris (e.g. SM_Hoch_Bruch)
	// and cave meshes carve into the initial NavMesh right away rather than waiting for a later courtyard state switch.
	UNavigationSystemV1::UpdateActorAndComponentsInNavOctree(*this);

	UE_LOG(LogTemp, Display, TEXT("outpost scene: initialized (%s, loaded=%d unique meshes, missing=%d, HISM batches=%d, doors=%d, orbiting=%d, pitPieces=%d, lights=%d visible=%d)"),
		IsDedicatedServerMode() ? TEXT("dedicated-server collision-only") : TEXT("client/listen"),
		LoadedMeshCount, MissingMeshNames.Num(), GetHismBatchCount(), DoorEntries.Num(), CourtyardRotatingParts.Num(), PitCutoutPieces.Num(),
		GetTotalSceneLightCount(), GetVisibleSceneLightCount());
}

void AOutpostScene::CarvePitOpeningInGraybox(const FOutpostSceneA1Fixed& A1Fixed)
{
	if (!A1Fixed.bValid || A1Fixed.CutRadiusCm <= 1.f || !GrayboxZoneMeshesPtr)
	{
		return;
	}
	const UOutpostGrayboxData* GrayboxData = UOutpostGrayboxData::Find(this);
	const TArray<TObjectPtr<UStaticMeshComponent>>* AccessBoxes = GrayboxZoneMeshesPtr->Find(TEXT("aussen_zufahrt"));
	if (!GrayboxData || !AccessBoxes || AccessBoxes->IsEmpty())
	{
		return;
	}

	// Match the aussen_zufahrt floor box from graybox.json that contains A1Fixed.PosCm and split it into 4 cutout strips.
	UStaticMesh* CubeMesh = OutpostGraybox::LoadCubeMesh();
	if (!CubeMesh)
	{
		return;
	}

	int32 AccessIdx = 0;
	for (const FOutpostGrayboxBox& Box : GrayboxData->Boxes())
	{
		if (Box.Zone != TEXT("aussen_zufahrt") || GrayboxData->IsGateZone(Box.Zone))
		{
			continue;
		}
		UStaticMeshComponent* MatchedComp = AccessBoxes->IsValidIndex(AccessIdx) ? (*AccessBoxes)[AccessIdx].Get() : nullptr;
		AccessIdx++;

		if (!Box.Kind.Equals(TEXT("floor"), ESearchCase::IgnoreCase) || !MatchedComp)
		{
			continue;
		}
		TArray<FOutpostGrayboxBox> Pieces;
		if (!OutpostSceneRules::SplitBoxAroundCutout(Box, A1Fixed.PosCm, A1Fixed.CutRadiusCm, Pieces))
		{
			continue;
		}

		PitCutoutOriginalBox = MatchedComp;
		for (const FOutpostGrayboxBox& Piece : Pieces)
		{
			UStaticMeshComponent* StripComp = OutpostGraybox::AddBoxComponent(this, RootComponent, Piece, CubeMesh, nullptr);
			if (StripComp)
			{
				StripComp->SetVisibility(false);
				StripComp->SetHiddenInGame(true);
				StripComp->SetCastShadow(false);
				PitCutoutPieces.Add(StripComp);
			}
		}
		UE_LOG(LogTemp, Display, TEXT("outpost scene: carved %.0f cm pit opening in aussen_zufahrt floor at (%.0f, %.0f, %.0f) -> %d pieces"),
			A1Fixed.CutRadiusCm, A1Fixed.PosCm.X, A1Fixed.PosCm.Y, A1Fixed.PosCm.Z, PitCutoutPieces.Num());
		break;
	}
}

void AOutpostScene::BuildBaseWorldSections()
{
	const FString WorldDir = FPaths::ProjectContentDir() / TEXT("Data/World");
	const FString PlantsDir = FPaths::ProjectContentDir() / TEXT("Data/Plants");

	// 0. K1 data-driven core rules (World/core.json if installed by core_install.py; optional for older Data/World)
	const FString CoreJsonPath = WorldDir / TEXT("core.json");
	if (FPaths::FileExists(CoreJsonPath))
	{
		FString CoreErr;
		if (OutpostSceneRules::ParseCoreFile(CoreJsonPath, CoreConfig, &CoreErr))
		{
			UE_LOG(LogTemp, Display, TEXT("outpost scene K1: loaded core.json (events=%d, phases=%d, articulations=%d, smoke=%d, movingEffects=%d)"),
				CoreConfig.Events.Num(), CoreConfig.Phases.Num(), CoreConfig.Articulations.Num(),
				CoreConfig.SmokeEffects.Num(), CoreConfig.MovingSwitchEffects.Num());
			RebuildCoreSmokeEffects();
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost scene K1: %s"), *CoreErr);
		}
	}

	// 1. Start: landing/szene.json + assemblies (raeumer & A1) + a1Fixed
	FOutpostSceneFile LandingFile;
	FString Err;
	if (OutpostSceneRules::ParseSceneFile(WorldDir / TEXT("landing/szene.json"), false, LandingFile, &Err))
	{
		for (FName RepZone : LandingFile.ReplaceCollisionZones)
		{
			ReplacedCollisionZones.Add(RepZone);
		}
		BuildSectionFromFile(LandingFile, false, FTransform::Identity, NAME_None, BaseHismComponents, BaseHismEntries, BaseSingleComponents, BaseSingleEntries, BaseLights, BaseLightEntries);

		// Assemblies relative to their landing markers (raeumer.json and A1/A1.json)
		for (const FOutpostSceneAssemblyRef& Assembly : LandingFile.Assemblies)
		{
			const FTransform MarkerTransform(FRotator(0.f, Assembly.Yaw, 0.f), Assembly.PosCm, FVector::OneVector);
			if (Assembly.Source.Contains(TEXT("raeumer.json"), ESearchCase::IgnoreCase))
			{
				RaeumerMarkerTransform = MarkerTransform;
				FOutpostSceneFile RaeumerFile;
				if (OutpostSceneRules::ParseSceneFile(WorldDir / TEXT("raeumer/raeumer.json"), true, RaeumerFile))
				{
					BuildSectionFromFile(RaeumerFile, false, MarkerTransform, TEXT("Raeumer"), BaseHismComponents, BaseHismEntries, BaseSingleComponents, BaseSingleEntries, BaseLights, BaseLightEntries);
				}
			}
			else if (Assembly.Source.Contains(TEXT("A1.json"), ESearchCase::IgnoreCase))
			{
				TArray<FOutpostSceneInstance> A1Parts;
				if (OutpostSceneRules::ParseA1File(PlantsDir / TEXT("A1/A1.json"), A1Parts))
				{
					FOutpostSceneFile A1Scene;
					A1Scene.SectionName = TEXT("A1");
					// A1 trunk (7), canopy dish (1) and 4 branches (4x3=12) carry 20 UCX hulls according to A1.json; active on server too.
					A1Scene.bUseFbxCollisionByDefault = false;
					for (FOutpostSceneInstance Part : A1Parts)
					{
						// SM_A1_Grube is placed once via a1Fixed (world position + slope roll), never twice.
						if (LandingFile.A1Fixed.bValid && Part.Mesh == LandingFile.A1Fixed.Mesh)
						{
							continue;
						}
						if (Part.Zone.IsNone())
						{
							Part.Zone = TEXT("aussen_zufahrt");
						}
						Part.bUseUCX = HasMetadataCollision(Part.Mesh)
							|| Part.Mesh == TEXT("SM_A1_Stamm")
							|| Part.Mesh == TEXT("SM_A1_Teller")
							|| Part.Mesh == TEXT("SM_A1_Ast");
						A1Scene.Instances.Add(MoveTemp(Part));
					}
					BuildSectionFromFile(A1Scene, false, MarkerTransform, TEXT("A1Movable"), BaseHismComponents, BaseHismEntries, BaseSingleComponents, BaseSingleEntries, BaseLights, BaseLightEntries);
				}
			}
		}

		// SM_A1_Grube placed once at world position and slope roll from landing.a1Fixed, and carve its pit opening into aussen_zufahrt floor.
		if (LandingFile.A1Fixed.bValid)
		{
			CarvePitOpeningInGraybox(LandingFile.A1Fixed);

			FOutpostSceneFile FixedPitScene;
			FixedPitScene.SectionName = TEXT("A1Fixed");
			FOutpostSceneInstance Pit;
			Pit.Mesh = LandingFile.A1Fixed.Mesh;
			Pit.PosCm = LandingFile.A1Fixed.PosCm;
			Pit.Rotation = FRotator(0.f, 0.f, LandingFile.A1Fixed.Roll);
			Pit.Zone = TEXT("aussen_zufahrt");
			Pit.bUseUCX = HasMetadataCollision(Pit.Mesh);
			FixedPitScene.Instances.Add(Pit);
			BuildSectionFromFile(FixedPitScene, false, FTransform::Identity, NAME_None, BaseHismComponents, BaseHismEntries, BaseSingleComponents, BaseSingleEntries, BaseLights, BaseLightEntries);
		}
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost scene: %s"), *Err);
	}

	// 2. Bastion (context references already-loaded landing; never re-load landing; carries K1 core_install.py parts & articulations)
	FOutpostSceneFile BastionFile;
	if (OutpostSceneRules::ParseSceneFile(WorldDir / TEXT("bastion/szene.json"), false, BastionFile, &Err))
	{
		BuildSectionFromFile(BastionFile, false, FTransform::Identity, TEXT("Bastion"), BaseHismComponents, BaseHismEntries, BaseSingleComponents, BaseSingleEntries, BaseLights, BaseLightEntries);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost scene: %s"), *Err);
	}

	// 3. Descent (Porter, Quartier, Rueckweg, Schleuse, Wurzelschacht)
	FOutpostSceneFile DescentFile;
	if (OutpostSceneRules::ParseSceneFile(WorldDir / TEXT("descent/szene.json"), false, DescentFile, &Err))
	{
		BuildSectionFromFile(DescentFile, false, FTransform::Identity, NAME_None, BaseHismComponents, BaseHismEntries, BaseSingleComponents, BaseSingleEntries, BaseLights, BaseLightEntries);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost scene: %s"), *Err);
	}

	// 4. Cave (brut/hoehle.json replaces nest6_hoehle including collision)
	FOutpostSceneFile CaveFile;
	if (OutpostSceneRules::ParseSceneFile(WorldDir / TEXT("brut/hoehle.json"), true, CaveFile, &Err))
	{
		for (FOutpostSceneInstance& Inst : CaveFile.Instances)
		{
			if (Inst.Zone.IsNone())
			{
				Inst.Zone = TEXT("nest6_hoehle");
			}
		}
		ReplacedCollisionZones.Add(TEXT("nest6_hoehle"));
		BuildSectionFromFile(CaveFile, false, FTransform::Identity, TEXT("Cave"), BaseHismComponents, BaseHismEntries, BaseSingleComponents, BaseSingleEntries, BaseLights, BaseLightEntries);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost scene: %s"), *Err);
	}

	// 4b. Optional Kernwald path parts (Plants/Wege.json or World/wege.json):
	// Collision ONLY where explicitly marked (useUCX/collision = true). On dedicated server, BuildSectionFromFile
	// skips all non-blocking path parts automatically while retaining blocking bridges/walkways for movement/NavMesh.
	const FString KernPathsCandidates[] = {
		PlantsDir / TEXT("Wege.json"),
		WorldDir / TEXT("wege.json")
	};
	for (const FString& PathFile : KernPathsCandidates)
	{
		if (FPaths::FileExists(PathFile))
		{
			FOutpostSceneFile PathsScene;
			FString PathErr;
			FOutpostKernVergeData* VergeOut = IsDedicatedServerMode() ? nullptr : &KernVergeData;
			FOutpostKernVergeData* ShrubOut = IsDedicatedServerMode() ? nullptr : &KernShrubData;
			if (OutpostSceneRules::ParseKernPathsFile(PathFile, PathsScene, &PathErr, VergeOut, ShrubOut))
			{
				for (const FOutpostSceneInstance& Inst : PathsScene.Instances)
				{
					if (Inst.bUseUCX) { KernPathCollisionPartCount++; }
					else { KernPathVisualOnlyPartCount++; }
				}
				BuildSectionFromFile(PathsScene, false, FTransform::Identity, NAME_None, BaseHismComponents, BaseHismEntries, BaseSingleComponents, BaseSingleEntries, BaseLights, BaseLightEntries);
				if (!IsDedicatedServerMode() && !KernVergeData.Tufts.IsEmpty())
				{
					KernVergeGrid.BuildFrom(KernVergeData, 2000.f);
					bKernForestDirty = true;
				}
				if (!IsDedicatedServerMode() && !KernShrubData.Tufts.IsEmpty())
				{
					KernShrubGrid.BuildFrom(KernShrubData, 2000.f);
					KernShrubMeshMaxLodMap.Reset();
					for (const FOutpostKernVergeTuft& Shrub : KernShrubData.Tufts)
					{
						if (!Shrub.Mesh.IsNone() && !KernShrubMeshMaxLodMap.Contains(Shrub.Mesh))
						{
							if (const UStaticMesh* LoadedMesh = LoadMeshCached(Shrub.Mesh))
							{
								KernShrubMeshMaxLodMap.Add(Shrub.Mesh, FMath::Max(0, LoadedMesh->GetNumLODs() - 1));
							}
						}
					}
					bKernForestDirty = true;
				}
				UE_LOG(LogTemp, Display, TEXT("outpost scene K2: loaded path parts from %s (%d blocking, %d visual-only, %d verge tufts, %d shrubs)"),
					*PathFile, KernPathCollisionPartCount, KernPathVisualOnlyPartCount, KernVergeData.Tufts.Num(), KernShrubData.Tufts.Num());
			}
			else
			{
				UE_LOG(LogTemp, Warning, TEXT("outpost scene K2: %s"), *PathErr);
			}
			break;
		}
	}

	// 5. Optional Kernwald forest (dynamic Baumgruppen+Kernflecken OR fixed kern.json) + Wahrzeichen once + Nebel.json once (NEVER on dedicated server!)
	if (!IsDedicatedServerMode() && CVarLoadKernPlants.GetValueOnGameThread() != 0)
	{
		const bool bWantDynamic = CVarKernForestDynamic.GetValueOnGameThread() != 0;
		const FString TreesPath = PlantsDir / TEXT("Baumgruppen.json");
		const FString PatchesPath = PlantsDir / TEXT("Kernflecken.json");
		bool bLoadedDynamic = false;
		if (bWantDynamic && FPaths::FileExists(TreesPath) && FPaths::FileExists(PatchesPath))
		{
			FString TreesErr, PatchesErr;
			const bool bTreesOk = OutpostSceneRules::ParseKernTreesFile(TreesPath, KernTreesData, &TreesErr);
			const bool bPatchesOk = OutpostSceneRules::ParseKernPatchesFile(PatchesPath, KernPatchesData, &PatchesErr);
			if (bTreesOk && bPatchesOk)
			{
				KernPatchesGrid.BuildFrom(KernPatchesData, 4000.f);
				bKernForestDynamicActive = true;
				bKernForestDirty = true;
				bLoadedDynamic = true;
				UE_LOG(LogTemp, Display, TEXT("outpost scene K2: dynamic Kernwald loaded (%d trees, %d forms, %d patch templates, %d patch rows in %d spatial cells)"),
					KernTreesData.Instances.Num(), KernTreesData.Forms.Num(), KernPatchesData.Templates.Num(), KernPatchesData.Rows.Num(), KernPatchesGrid.Cells.Num());
				UpdateDynamicKernForest(1.0f, true);
			}
			else
			{
				UE_LOG(LogTemp, Warning, TEXT("outpost scene: dynamic Kernwald parse failed (trees='%s', patches='%s'), falling back to kern.json"), *TreesErr, *PatchesErr);
			}
		}

		if (!bLoadedDynamic)
		{
			FOutpostSceneFile KernFile;
			if (OutpostSceneRules::ParseSceneFile(PlantsDir / TEXT("kern.json"), false, KernFile))
			{
				// Fixed kern.json already bakes verge tufts & shrubs; clear dynamic lists to prevent duplicates.
				KernVergeData.Tufts.Reset();
				KernVergeGrid.Reset();
				KernShrubData.Tufts.Reset();
				KernShrubGrid.Reset();
				KernShrubMeshMaxLodMap.Reset();
				BuildSectionFromFile(KernFile, false, FTransform::Identity, NAME_None, BaseHismComponents, BaseHismEntries, BaseSingleComponents, BaseSingleEntries, BaseLights, BaseLightEntries);
			}
			else if (!KernVergeData.Tufts.IsEmpty() || !KernShrubData.Tufts.IsEmpty())
			{
				UpdateDynamicKernForest(1.0f, true);
			}
		}

		// Load Wahrzeichen landmark exactly once (shared between fixed and dynamic modes).
		FString LandmarkText;
		if (FFileHelper::LoadFileToString(LandmarkText, *(PlantsDir / TEXT("Wahrzeichen/Standort.json"))))
		{
			TSharedPtr<FJsonObject> LObj;
			const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(LandmarkText);
			if (FJsonSerializer::Deserialize(Reader, LObj) && LObj.IsValid())
			{
				FOutpostSceneInstance Landmark;
				if (SceneParseInstanceObject(*LObj, Landmark))
				{
					FOutpostSceneFile LandmarkScene;
					LandmarkScene.SectionName = TEXT("Wahrzeichen");
					LandmarkScene.Instances.Add(Landmark);
					BuildSectionFromFile(LandmarkScene, false, FTransform::Identity, NAME_None, BaseHismComponents, BaseHismEntries, BaseSingleComponents, BaseSingleEntries, BaseLights, BaseLightEntries);
				}
			}
		}

		// Load central ground mist bands (Nebel.json) exactly once (no double loading).
		const FString FogPath = PlantsDir / TEXT("Nebel.json");
		if (!bKernFogLoaded && FPaths::FileExists(FogPath))
		{
			TArray<FOutpostFogBandDef> FogBands;
			FString FogErr;
			if (OutpostSceneRules::ParseFogBandsFile(FogPath, FogBands, &FogErr))
			{
				BuildKernFogBands(FogBands);
			}
			else
			{
				UE_LOG(LogTemp, Warning, TEXT("outpost scene: %s"), *FogErr);
			}
		}
	}
}

void AOutpostScene::ClearCourtyardSection()
{
	for (UHierarchicalInstancedStaticMeshComponent* Comp : CourtyardHismComponents)
	{
		if (Comp)
		{
			Comp->DestroyComponent();
		}
	}
	CourtyardHismComponents.Reset();
	CourtyardHismEntries.Reset();

	for (UStaticMeshComponent* Comp : CourtyardSingleComponents)
	{
		if (Comp)
		{
			Comp->DestroyComponent();
		}
	}
	CourtyardSingleComponents.Reset();
	CourtyardSingleEntries.Reset();

	for (ULocalLightComponent* Light : CourtyardLights)
	{
		if (Light)
		{
			Light->DestroyComponent();
		}
	}
	CourtyardLights.Reset();
	CourtyardLightEntries.Reset();
	CourtyardRotatingParts.Reset();

	DoorEntries.RemoveAll([](const FDynamicDoorEntry& Entry) { return Entry.bIsCourtyard; });
	ZonesWithMissingMeshes.Remove(TEXT("raum4_innenhof"));
}

void AOutpostScene::BuildCourtyardSection(EOutpostCourtyardState State)
{
	ClearCourtyardSection();
	ActiveCourtyardState = State;

	const FString FilePath = FPaths::ProjectContentDir() / TEXT("Data/World") / OutpostSceneRules::CourtyardStateJsonPath(State);
	FOutpostSceneFile CourtyardFile;
	FString Err;
	if (!OutpostSceneRules::ParseSceneFile(FilePath, true, CourtyardFile, &Err))
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost scene: %s"), *Err);
		return;
	}
	for (FOutpostSceneInstance& Inst : CourtyardFile.Instances)
	{
		if (Inst.Zone.IsNone())
		{
			Inst.Zone = TEXT("raum4_innenhof");
		}
	}
	ReplacedCollisionZones.Add(TEXT("raum4_innenhof"));
	BuildSectionFromFile(CourtyardFile, true, FTransform::Identity, NAME_None, CourtyardHismComponents, CourtyardHismEntries, CourtyardSingleComponents, CourtyardSingleEntries, CourtyardLights, CourtyardLightEntries);
	UpdateOrbitingParts();
}

void AOutpostScene::SetCourtyardState(EOutpostCourtyardState NewState)
{
	if (!bInitialized)
	{
		ActiveCourtyardState = NewState;
		return;
	}
	if (ActiveCourtyardState == NewState && (!CourtyardHismComponents.IsEmpty() || !CourtyardSingleComponents.IsEmpty()))
	{
		return;
	}
	BuildCourtyardSection(NewState);
	ApplyCorePhaseForCourtyardState(NewState);
	RefreshVisualMode();
	SyncAllGatesFromWorld();

	if (HasAuthority())
	{
		UNavigationSystemV1::UpdateActorAndComponentsInNavOctree(*this);
	}
}

void AOutpostScene::AppendModularPlant(
	const FOutpostPlantSpeciesDef& Species,
	const FTransform& PlantWorldTransform,
	const FOutpostSceneInstance& SourceInstance,
	const TArray<float>* LodDistances,
	bool bIsDedicatedServer,
	TMap<FBatchGroupKey, TArray<FTransform>>& InOutBatches,
	TArray<TObjectPtr<UStaticMeshComponent>>& OutSingles,
	bool& bOutAnyLoaded,
	bool& bOutAnyMissing)
{
	const bool bSpeciesHasCollision = SpeciesHasCollision(Species);
	// Limit shadows to tall trees/structures (>= 200 cm); low bushes & ground cover skip dynamic shadow casting.
	const bool bCastPlantShadow = !bIsDedicatedServer && Species.HeightCm >= 200.f;

	// Preferred path (W1 optimization): single pre-merged StaticMesh per species (/Game/World/Plants/Species/<Name>)
	// containing LOD0..2 + convex root UCX collision + scaled far mesh as LOD3 -> 1 HISM instance per plant, zero near/far overlap.
	if (UStaticMesh* CombinedMesh = LoadSpeciesMeshCached(Species.SpeciesName))
	{
		bOutAnyLoaded = true;
		if (!bIsDedicatedServer || bSpeciesHasCollision)
		{
			FBatchGroupKey Key;
			Key.Mesh = Species.SpeciesName;
			Key.Zone = SourceInstance.Zone;
			Key.MinLOD = SourceInstance.MinLOD;
			Key.bBlockingCollision = bSpeciesHasCollision;
			Key.bCastShadow = bCastPlantShadow;
			Key.bIsSpeciesMesh = true;
			InOutBatches.FindOrAdd(Key).Add(PlantWorldTransform);
		}
		return;
	}

	// Dedicated server fallback when species mesh is not built yet: still load root/trunk parts that carry UCX collision!
	if (bIsDedicatedServer)
	{
		for (const FOutpostPlantPartDef& Part : Species.Parts)
		{
			if (!HasMetadataCollision(Part.Mesh))
			{
				continue;
			}
			UStaticMesh* Mesh = LoadMeshCached(Part.Mesh);
			if (!Mesh)
			{
				bOutAnyMissing = true;
				continue;
			}
			bOutAnyLoaded = true;
			const FTransform LocalPart = OutpostSceneRules::ComputeInstanceTransform(Part.PosCm, Part.Rotation, Part.Scale);
			const FTransform WorldPart = OutpostSceneRules::ComposeAssemblyTransform(PlantWorldTransform, LocalPart);
			FBatchGroupKey Key;
			Key.Mesh = Part.Mesh;
			Key.Zone = SourceInstance.Zone;
			Key.bBlockingCollision = true;
			Key.bCastShadow = false;
			InOutBatches.FindOrAdd(Key).Add(WorldPart);
		}
		return;
	}

	// Client modular fallback (when pre-merged species mesh is absent):
	// Collision-carrying root parts stay active in HISM batches permanently; visual near/far switching uses ComputeEffectiveLod
	// strictly exclusively so near parts and far SM_F_* billboards are never shown simultaneously.
	const bool bHasExclusiveFarSwitch = !Species.FarMesh.IsNone() && LodDistances && !LodDistances->IsEmpty();
	FPlantLodEntry LodEntry;
	LodEntry.WorldPos = PlantWorldTransform.GetLocation();
	LodEntry.Zone = SourceInstance.Zone;
	LodEntry.MinLOD = SourceInstance.MinLOD;
	if (LodDistances)
	{
		LodEntry.LodDistances = *LodDistances;
	}

	for (const FOutpostPlantPartDef& Part : Species.Parts)
	{
		UStaticMesh* Mesh = LoadMeshCached(Part.Mesh);
		if (!Mesh)
		{
			bOutAnyMissing = true;
			continue;
		}
		bOutAnyLoaded = true;
		const FTransform LocalPart = OutpostSceneRules::ComputeInstanceTransform(Part.PosCm, Part.Rotation, Part.Scale);
		const FTransform WorldPart = OutpostSceneRules::ComposeAssemblyTransform(PlantWorldTransform, LocalPart);
		const bool bPartHasCollision = HasMetadataCollision(Part.Mesh);

		if (bHasExclusiveFarSwitch)
		{
			UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this);
			Comp->SetStaticMesh(Mesh);
			Comp->SetMobility(EComponentMobility::Static);
			Comp->SetupAttachment(RootComponent);
			Comp->SetWorldTransform(WorldPart);
			Comp->SetCollisionProfileName(bPartHasCollision ? TEXT("BlockAll") : TEXT("NoCollision"));
			Comp->SetCanEverAffectNavigation(bPartHasCollision);
			Comp->SetCastShadow(bCastPlantShadow);
			if (SourceInstance.MinLOD > 0)
			{
				Comp->bOverrideMinLOD = true;
				Comp->MinLOD = SourceInstance.MinLOD;
			}
			Comp->RegisterComponent();
			OutSingles.Add(Comp);
			LodEntry.NearVisuals.Add(Comp);
			LodEntry.NearHasCollision.Add(bPartHasCollision);
		}
		else
		{
			FBatchGroupKey Key;
			Key.Mesh = Part.Mesh;
			Key.Zone = SourceInstance.Zone;
			Key.MinLOD = SourceInstance.MinLOD;
			Key.bBlockingCollision = bPartHasCollision;
			Key.bCastShadow = bCastPlantShadow;
			InOutBatches.FindOrAdd(Key).Add(WorldPart);
		}
	}

	if (bHasExclusiveFarSwitch)
	{
		if (UStaticMesh* FarMesh = LoadMeshCached(Species.FarMesh))
		{
			const float FarScale = FMath::Max(0.1f, Species.HeightCm / 100.f);
			const FTransform LocalFar = OutpostSceneRules::ComputeInstanceTransform(FVector::ZeroVector, FRotator::ZeroRotator, FVector(FarScale));
			const FTransform WorldFar = OutpostSceneRules::ComposeAssemblyTransform(PlantWorldTransform, LocalFar);

			UStaticMeshComponent* FarComp = NewObject<UStaticMeshComponent>(this);
			FarComp->SetStaticMesh(FarMesh);
			FarComp->SetMobility(EComponentMobility::Static);
			FarComp->SetupAttachment(RootComponent);
			FarComp->SetWorldTransform(WorldFar);
			FarComp->SetCollisionProfileName(TEXT("NoCollision"));
			FarComp->SetCanEverAffectNavigation(false);
			FarComp->SetCastShadow(false);
			FarComp->SetVisibility(false); // Starts hidden until camera crosses FarSwitch distance
			FarComp->RegisterComponent();
			OutSingles.Add(FarComp);
			LodEntry.FarVisual = FarComp;
		}
		if (!LodEntry.NearVisuals.IsEmpty() || LodEntry.FarVisual)
		{
			ModularPlantLods.Add(MoveTemp(LodEntry));
		}
	}
}

void AOutpostScene::FlushHismBatches(
	const TMap<FBatchGroupKey, TArray<FTransform>>& Batches,
	bool bIsDedicatedServer,
	TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>>& OutHisms,
	TArray<FHismComponentEntry>& OutHismEntries)
{
	for (const TPair<FBatchGroupKey, TArray<FTransform>>& Pair : Batches)
	{
		const FBatchGroupKey& Key = Pair.Key;
		const TArray<FTransform>& Transforms = Pair.Value;
		if (Transforms.IsEmpty())
		{
			continue;
		}
		if (bIsDedicatedServer && !Key.bBlockingCollision)
		{
			continue;
		}
		UStaticMesh* Mesh = Key.bIsSpeciesMesh ? LoadSpeciesMeshCached(Key.Mesh) : LoadMeshCached(Key.Mesh);
		if (!Mesh)
		{
			continue;
		}

		UHierarchicalInstancedStaticMeshComponent* Hism = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		Hism->SetStaticMesh(Mesh);
		Hism->SetMobility(EComponentMobility::Static);
		Hism->SetupAttachment(RootComponent);
		Hism->SetCollisionProfileName(Key.bBlockingCollision ? TEXT("BlockAll") : TEXT("NoCollision"));
		Hism->SetCanEverAffectNavigation(Key.bBlockingCollision);

		if (bIsDedicatedServer)
		{
			Hism->SetVisibility(false);
			Hism->SetHiddenInGame(true);
			Hism->SetCastShadow(false);
		}
		else
		{
			Hism->SetCastShadow(Key.bCastShadow);
			if (Key.MinLOD > 0)
			{
				Hism->bOverrideMinLOD = true;
				Hism->MinLOD = Key.MinLOD;
			}
			if (Key.CullEndCm > 0)
			{
				Hism->SetCullDistances(Key.CullStartCm, Key.CullEndCm);
			}
		}

		Hism->RegisterComponent();
		Hism->AddInstances(Transforms, false, true, Key.bBlockingCollision);
		if (Key.bBlockingCollision)
		{
			UNavigationSystemV1::UpdateComponentInNavOctree(*Hism);
		}
		OutHisms.Add(Hism);

		FHismComponentEntry Entry;
		Entry.Mesh = Hism;
		Entry.Zone = Key.Zone;
		Entry.bUseCollision = Key.bBlockingCollision;
		OutHismEntries.Add(Entry);
	}
}

void AOutpostScene::BuildSectionFromFile(
	const FOutpostSceneFile& File,
	bool bIsCourtyard,
	const FTransform& SectionTransform,
	FName ForcedDoorPrefixZone,
	TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>>& OutHisms,
	TArray<FHismComponentEntry>& OutHismEntries,
	TArray<TObjectPtr<UStaticMeshComponent>>& OutSingles,
	TArray<FSingleComponentEntry>& OutSingleEntries,
	TArray<TObjectPtr<ULocalLightComponent>>& OutLights,
	TArray<FSceneLightEntry>& OutLightEntries)
{
	const bool bDedicated = IsDedicatedServerMode();
	TMap<FBatchGroupKey, TArray<FTransform>> StaticBatches;
	TMap<int32, UStaticMeshComponent*> SpawnedByIndex;
	TArray<TPair<int32, int32>> PendingAttachments; // (ChildIndex, ParentIndex)

	// Pre-scan which indices are referenced by parentIndex (e.g. rotating rings carrying 76 vines) or clock hands.
	TSet<int32> ParentIndices;
	for (const FOutpostSceneInstance& Inst : File.Instances)
	{
		if (Inst.ParentIndex != INDEX_NONE)
		{
			ParentIndices.Add(Inst.ParentIndex);
		}
	}
	TSet<int32> ClockMinuteIndices;
	TSet<int32> ClockHourIndices;
	for (const FOutpostSceneClockFaceDef& Face : File.ClockFaces)
	{
		if (Face.MinuteIndex != INDEX_NONE) { ClockMinuteIndices.Add(Face.MinuteIndex); }
		if (Face.HourIndex != INDEX_NONE) { ClockHourIndices.Add(Face.HourIndex); }
	}
	const bool bIsRaeumerSection = ForcedDoorPrefixZone == TEXT("Raeumer");
	const bool bIsA1MovableSection = ForcedDoorPrefixZone == TEXT("A1Movable");
	const bool bIsBastionSection = ForcedDoorPrefixZone == TEXT("Bastion");
	const bool bIsCaveSection = ForcedDoorPrefixZone == TEXT("Cave");

	TSet<int32> ArticulationIndices;
	TSet<int32> TimedTrackBastionMovingIndices;
	TSet<int32> TimedTrackBastionGroundIndices;
	TSet<int32> TimedTrackCaveIndices;
	if (bIsBastionSection)
	{
		for (const FOutpostCoreArticulationDef& Art : CoreConfig.Articulations)
		{
			if (Art.YawIndex != INDEX_NONE) { ArticulationIndices.Add(Art.YawIndex); }
			if (Art.PitchIndex != INDEX_NONE) { ArticulationIndices.Add(Art.PitchIndex); }
		}
		for (const TPair<FName, FOutpostTimedTrackEventDef>& EvPair : CoreConfig.TimedTrackEvents)
		{
			for (const FOutpostTimedTrackDef& Tr : EvPair.Value.Tracks)
			{
				if (Tr.InstanceIndex != INDEX_NONE) { TimedTrackBastionMovingIndices.Add(Tr.InstanceIndex); }
				if (Tr.GroundIndex != INDEX_NONE) { TimedTrackBastionGroundIndices.Add(Tr.GroundIndex); }
			}
		}
	}
	if (bIsCaveSection)
	{
		for (const TPair<FName, FOutpostTimedTrackEventDef>& EvPair : CoreConfig.TimedTrackEvents)
		{
			for (int32 CaveIdx : EvPair.Value.CaveIndices)
			{
				TimedTrackCaveIndices.Add(CaveIdx);
			}
		}
	}
	TArray<int32> OscillatingIndices;

	for (int32 Idx = 0; Idx < File.Instances.Num(); ++Idx)
	{
		const FOutpostSceneInstance& Inst = File.Instances[Idx];
		const FTransform LocalT = OutpostSceneRules::ComputeInstanceTransform(Inst.PosCm, Inst.Rotation, Inst.Scale);
		const FTransform WorldT = OutpostSceneRules::ComposeAssemblyTransform(SectionTransform, LocalT);

		const bool bRawBlocking = File.bUseFbxCollisionByDefault
			? !File.NonBlockingMeshes.Contains(Inst.Mesh)
			: Inst.bUseUCX;

		// Modular plant species from plants.json / variants.json
		if (const FOutpostPlantSpeciesDef* Species = PlantCatalog.Species.Find(Inst.Mesh))
		{
			const TArray<float>* LodDist = File.LodDistanceCm.Find(Inst.Mesh);
			bool bAnyLoaded = false, bAnyMissing = false;
			AppendModularPlant(*Species, WorldT, Inst, LodDist, bDedicated, StaticBatches, OutSingles, bAnyLoaded, bAnyMissing);
			if (!Inst.Zone.IsNone())
			{
				if (bAnyLoaded) { CoveredKeepCollisionZones.Add(Inst.Zone); }
				if (bAnyMissing) { ZonesWithMissingMeshes.Add(Inst.Zone); }
			}
			continue;
		}

		// Identify door-linked, barrier-egg (SM_Brut_Ei), switchable, hidden or animated parts.
		const bool bZoneIsGate = !Inst.Zone.IsNone() && IsGateDoorZone(Inst.Zone);
		const FName DoorGateId = OutpostSceneRules::ResolveSceneDoorGateId(
			Inst.Mesh, Inst.Zone, WorldT.GetLocation(), bIsCourtyard, bZoneIsGate);

		// Gate-linked visible doors & cave eggs NEVER carry duplicate collision; AOutpostGate provides the single authoritative barrier collision.
		// Timed-track falling pieces & ground debris piles (e.g. h8_brood_release) NEVER carry collision or physics.
		const bool bIsTimedTrackMoving = bIsBastionSection && TimedTrackBastionMovingIndices.Contains(Idx);
		const bool bIsTimedTrackGround = bIsBastionSection && TimedTrackBastionGroundIndices.Contains(Idx);
		const bool bIsTimedTrackCave = bIsCaveSection && TimedTrackCaveIndices.Contains(Idx);
		const bool bIsBlocking = (bIsTimedTrackMoving || bIsTimedTrackGround) ? false : (DoorGateId.IsNone() ? bRawBlocking : false);

		// Dedicated server only loads collision-relevant parts.
		if (bDedicated && !bIsBlocking)
		{
			continue;
		}

		const FOutpostSceneMotionDef* MotionDef = File.MotionByMesh.Find(Inst.Mesh);
		const bool bIsClockHand = ClockMinuteIndices.Contains(Idx) || ClockHourIndices.Contains(Idx);
		const bool bIsOscillating = Inst.OscillateRollDeg > 0.f;
		const bool bIsArticulated = ArticulationIndices.Contains(Idx);
		const bool bIsAnimated = MotionDef != nullptr || Inst.ParentIndex != INDEX_NONE || ParentIndices.Contains(Idx)
			|| bIsClockHand || bIsRaeumerSection || bIsA1MovableSection || bIsOscillating || bIsArticulated || bIsTimedTrackMoving
			|| Inst.SwitchName == TEXT("luke") || Inst.SwitchName == TEXT("glocke");
		const bool bIsDynamic = !DoorGateId.IsNone() || !Inst.SwitchName.IsNone() || Inst.bHasHiddenField || Inst.bHasOpenCm || bIsAnimated
			|| bIsTimedTrackGround || bIsTimedTrackCave || Inst.Zone == TEXT("bodenplatte_porter");

		UStaticMesh* Mesh = LoadMeshCached(Inst.Mesh);
		if (!Mesh)
		{
			if (!Inst.Zone.IsNone())
			{
				ZonesWithMissingMeshes.Add(Inst.Zone);
			}
			continue;
		}
		if (!Inst.Zone.IsNone() && !ReplacedCollisionZones.Contains(Inst.Zone))
		{
			CoveredKeepCollisionZones.Add(Inst.Zone);
		}

		if (!bIsDynamic)
		{
			FBatchGroupKey Key;
			Key.Mesh = Inst.Mesh;
			Key.MaterialOverride = Inst.MaterialOverride;
			Key.Zone = Inst.Zone;
			Key.MinLOD = Inst.MinLOD;
			Key.bBlockingCollision = bIsBlocking;
			Key.bCastShadow = !Inst.Mesh.ToString().StartsWith(TEXT("SM_F_"));
			StaticBatches.FindOrAdd(Key).Add(WorldT);
			continue;
		}

		UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this);
		Comp->SetStaticMesh(Mesh);
		Comp->SetMobility(bIsAnimated || Inst.bHasOpenCm ? EComponentMobility::Movable : EComponentMobility::Static);
		Comp->SetupAttachment(RootComponent);
		Comp->SetWorldTransform(WorldT);
		Comp->SetCollisionProfileName(bIsBlocking ? TEXT("BlockAll") : TEXT("NoCollision"));
		Comp->SetCanEverAffectNavigation(bIsBlocking && !bIsAnimated);

		if (bDedicated)
		{
			Comp->SetVisibility(false);
			Comp->SetHiddenInGame(true);
			Comp->SetCastShadow(false);
		}
		else
		{
			if (Inst.MinLOD > 0)
			{
				Comp->bOverrideMinLOD = true;
				Comp->MinLOD = Inst.MinLOD;
			}
			if (Inst.bHasHiddenField && Inst.bHidden)
			{
				Comp->SetVisibility(false);
				Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
		}

		if (!Inst.Zone.IsNone())
		{
			const FName ZoneTag = OutpostGraybox::MakeZoneTag(Inst.Zone);
			if (!ZoneTag.IsNone())
			{
				Comp->ComponentTags.Add(ZoneTag);
			}
		}
		if (!Inst.SwitchName.IsNone())
		{
			Comp->ComponentTags.Add(FName(*(FString(TEXT("OutpostSwitch:")) + Inst.SwitchName.ToString())));
		}

		Comp->RegisterComponent();
		OutSingles.Add(Comp);
		FSingleComponentEntry SingleEntry;
		SingleEntry.Mesh = Comp;
		SingleEntry.Zone = Inst.Zone;
		SingleEntry.SwitchName = Inst.SwitchName;
		SingleEntry.bUseCollision = bIsBlocking;
		SingleEntry.bLogicalVisible = !(Inst.bHasHiddenField && Inst.bHidden);
		SingleEntry.bInitialLogicalVisible = SingleEntry.bLogicalVisible;
		SingleEntry.bIsDoorVisual = !DoorGateId.IsNone();
		SingleEntry.MinLOD = Inst.MinLOD;
		if (const TArray<float>* MeshLodDists = File.LodDistanceCm.Find(Inst.Mesh))
		{
			SingleEntry.LodDistances = *MeshLodDists;
		}
		const int32 SingleEntryIdx = OutSingleEntries.Add(MoveTemp(SingleEntry));
		SpawnedByIndex.Add(Idx, Comp);
		if (bIsTimedTrackMoving || bIsTimedTrackGround)
		{
			Comp->SetSimulatePhysics(false);
			BastionTimedTrackComps.Add(Idx, Comp);
		}
		else if (bIsTimedTrackCave)
		{
			CaveTimedTrackSingleEntryByFileIndex.Add(Idx, SingleEntryIdx);
		}

		// Register event handles for W2 (AOutpostEvents)
		if (Inst.SwitchName == TEXT("luke"))
		{
			HatchComponent = Comp;
		}
		else if (Inst.SwitchName == TEXT("glocke"))
		{
			ClapperComponent = Comp;
			ClapperBaseQuat = WorldT.GetRotation();
		}
		if (bIsClockHand)
		{
			FClockHandHandle Hand;
			Hand.Mesh = Comp;
			Hand.BaseQuat = WorldT.GetRotation();
			Hand.bIsMinute = ClockMinuteIndices.Contains(Idx);
			ClockHandHandles.Add(Hand);
		}
		if (bIsRaeumerSection)
		{
			FRaeumerPartHandle Part;
			Part.Mesh = Comp;
			Part.MeshName = Inst.Mesh;
			Part.LocalTransform = LocalT;
			Part.StartDistanceCm = Inst.StartDistanceCm;
			Part.PhaseRad = Inst.PhaseRad;
			RaeumerPartHandles.Add(Part);
		}
		else if (bIsA1MovableSection)
		{
			FA1PartHandle Part;
			Part.Mesh = Comp;
			Part.BaseWorldTransform = WorldT;
			A1MovablePartHandles.Add(Part);
		}

		if (Inst.ParentIndex != INDEX_NONE)
		{
			PendingAttachments.Emplace(Idx, Inst.ParentIndex);
		}
		if (bIsOscillating && !bDedicated)
		{
			OscillatingIndices.Add(Idx);
		}

		if (!DoorGateId.IsNone())
		{
			FDynamicDoorEntry Door;
			Door.GateId = DoorGateId;
			Door.Mesh = Comp;
			Door.ClosedPosCm = WorldT.GetLocation();
			Door.OpenPosCm = Inst.bHasOpenCm ? SectionTransform.TransformPosition(Inst.OpenCm) : WorldT.GetLocation();
			Door.bHasOpenPos = Inst.bHasOpenCm;
			Door.bUseCollision = false; // AOutpostGate carries authoritative barrier collision.
			Door.bIsCourtyard = bIsCourtyard;
			DoorEntries.Add(Door);
		}

		// Rotate courtyard spindle and rings on BOTH server and clients using shared server time so collision stays in sync.
		if (bIsCourtyard && MotionDef && (!bDedicated || bIsBlocking))
		{
			FRotatingPartEntry RotEntry;
			RotEntry.Mesh = Comp;
			RotEntry.BaseQuat = WorldT.GetRotation();
			RotEntry.DegreesPerSecond = MotionDef->DegreesPerSecond;
			CourtyardRotatingParts.Add(RotEntry);
		}
	}

	// Attach child parts (e.g. 76 vines on rotating courtyard rings, K1 turret cradles/flags/lids) keeping their world placement.
	for (const TPair<int32, int32>& Pair : PendingAttachments)
	{
		UStaticMeshComponent* Child = SpawnedByIndex.FindRef(Pair.Key);
		UStaticMeshComponent* Parent = SpawnedByIndex.FindRef(Pair.Value);
		if (Child && Parent)
		{
			Child->AttachToComponent(Parent, FAttachmentTransformRules::KeepWorldTransform);
		}
	}

	// Capture post-attachment local base rotations for K1 oscillating parts (oscillateRollDeg) and articulations.
	for (int32 OscIdx : OscillatingIndices)
	{
		if (UStaticMeshComponent* OscComp = SpawnedByIndex.FindRef(OscIdx))
		{
			const FOutpostSceneInstance& OscInst = File.Instances[OscIdx];
			FOscillatingPartEntry OscEntry;
			OscEntry.Mesh = OscComp;
			OscEntry.BaseLocalQuat = OscComp->GetRelativeRotation().Quaternion();
			OscEntry.AmplitudeDeg = OscInst.OscillateRollDeg;
			OscEntry.PhaseRad = OutpostSceneRules::ComputeCandlePhaseRad(OscComp->GetComponentLocation());
			OscEntry.SwitchName = OscInst.SwitchName;
			OscillatingParts.Add(OscEntry);
		}
	}
	if (bIsBastionSection)
	{
		BindCoreArticulations(SpawnedByIndex);
	}

	FlushHismBatches(StaticBatches, bDedicated, OutHisms, OutHismEntries);

	// Section lights (client/listen only; never spawned on dedicated servers)
	if (!bDedicated)
	{
		SpawnSectionLights(File, SectionTransform, SpawnedByIndex, OutLights, OutLightEntries, bIsCaveSection);
	}
}

void AOutpostScene::SpawnSectionLights(
	const FOutpostSceneFile& File,
	const FTransform& SectionTransform,
	const TMap<int32, UStaticMeshComponent*>& SpawnedByIndex,
	TArray<TObjectPtr<ULocalLightComponent>>& OutLights,
	TArray<FSceneLightEntry>& OutLightEntries,
	bool bRecordCaveLightIndices)
{
	const float PointScale = FMath::Max(0.f, CVarPointLightScale.GetValueOnGameThread());
	const float LegacyScale = FMath::Max(0.f, CVarLegacyLightScale.GetValueOnGameThread());
	const float MaxDrawScale = FMath::Max(0.f, CVarPointLightMaxDrawScale.GetValueOnGameThread());
	const bool bEnableW3Point = CVarEnablePointLights.GetValueOnGameThread() != 0;
	const bool bEnableWallSeams = CVarEnableWallSeamLights.GetValueOnGameThread() != 0;
	const bool bShowReal = !IsDedicatedServerMode() && bRealVisualsActive;

	for (int32 LightFileIdx = 0; LightFileIdx < File.Lights.Num(); ++LightFileIdx)
	{
		const FOutpostSceneLightDef& L = File.Lights[LightFileIdx];
		const FOutpostSceneInstance* OwnerInst = File.Instances.IsValidIndex(L.OwnerIndex) ? &File.Instances[L.OwnerIndex] : nullptr;
		const FVector WorldLightPos = SectionTransform.TransformPosition(L.PosCm);

		FSceneLightEntry Entry;
		Entry.Source = L.Source;
		Entry.SwitchName = !L.SwitchName.IsNone() ? L.SwitchName : (OwnerInst ? OwnerInst->SwitchName : NAME_None);
		Entry.Zone = OwnerInst ? OwnerInst->Zone : NAME_None;
		const bool bHiddenByDef = L.bHasHiddenField ? L.bHidden : (OwnerInst && OwnerInst->bHasHiddenField && OwnerInst->bHidden);
		Entry.bLogicalVisible = !bHiddenByDef;
		Entry.bInitialLogicalVisible = Entry.bLogicalVisible;
		Entry.bIsCandle = L.Source.ToString().Equals(TEXT("Kerze"), ESearchCase::IgnoreCase);
		Entry.bIsWallSeam = L.Source.ToString().Equals(TEXT("Wandfuge"), ESearchCase::IgnoreCase);
		Entry.BaseMaxDrawCm = FMath::Max(0.f, L.MaxDrawCm);
		if (Entry.bIsCandle)
		{
			Entry.FlickerPhaseRad = OutpostSceneRules::ComputeCandlePhaseRad(WorldLightPos);
		}

		ULocalLightComponent* LocalLight = nullptr;
		if (L.IsW3PointLight())
		{
			// W3 per-lamp point light: exact Candela intensity, inverse-squared falloff, exact RangeCm (even < 100 cm),
			// SourceRadius = diameterCm / 2, MaxDrawDistance = maxDrawCm with soft fade. No realtime shadows on candles/seams.
			UPointLightComponent* PointLight = NewObject<UPointLightComponent>(this);
			PointLight->SetMobility(EComponentMobility::Movable);
			PointLight->SetupAttachment(RootComponent);
			PointLight->SetWorldLocation(WorldLightPos);
			PointLight->SetLightColor(L.ColorLinear);
			PointLight->SetIntensityUnits(ELightUnits::Candelas);
			PointLight->SetUseInverseSquaredFalloff(true);
			Entry.bIsW3Point = true;
			Entry.BaseIntensity = L.IntensityCd;
			PointLight->SetIntensity(Entry.BaseIntensity * PointScale);
			PointLight->SetSourceRadius(FMath::Max(0.f, L.DiameterCm * 0.5f));
			PointLight->SetAttenuationRadius(FMath::Max(1.f, L.RangeCm));
			if (Entry.BaseMaxDrawCm > 0.f)
			{
				const float ScaledDraw = Entry.BaseMaxDrawCm * MaxDrawScale;
				PointLight->MaxDrawDistance = ScaledDraw;
				PointLight->MaxDistanceFadeRange = FMath::Clamp(ScaledDraw * 0.25f, 50.f, 500.f);
			}
			PointLight->SetCastShadows(false);
			LocalLight = PointLight;
		}
		else if (L.IsSpotLight())
		{
			// Directional light cone (e.g. brut/hoehle.json nest light shaft with full coneRadians opening angle).
			USpotLightComponent* SpotLight = NewObject<USpotLightComponent>(this);
			SpotLight->SetMobility(EComponentMobility::Movable);
			SpotLight->SetupAttachment(RootComponent);
			const FVector WorldAimPos = SectionTransform.TransformPosition(L.AimCm);
			const FVector AimDir = (WorldAimPos - WorldLightPos).GetSafeNormal();
			SpotLight->SetWorldLocationAndRotation(WorldLightPos, AimDir.IsNearlyZero() ? FRotator(-90.f, 0.f, 0.f) : AimDir.Rotation());
			SpotLight->SetLightColor(L.ColorLinear);
			const float HalfConeDeg = FMath::Clamp(FMath::RadiansToDegrees(L.ConeRadians) * 0.5f, 1.f, 89.f);
			SpotLight->SetOuterConeAngle(HalfConeDeg);
			SpotLight->SetInnerConeAngle(HalfConeDeg * (1.f - FMath::Clamp(L.Blend, 0.f, 0.95f)));
			SpotLight->SetSourceRadius(FMath::Max(0.f, L.DiameterCm * 0.5f));
			SpotLight->SetAttenuationRadius(L.RangeCm > 0.f ? L.RangeCm : 2400.f);
			SpotLight->SetUseInverseSquaredFalloff(false);
			SpotLight->SetLightFalloffExponent(2.0f);
			Entry.bIsSpot = true;
			Entry.BaseIntensity = FMath::Clamp(L.PowerW * 0.008f, 2.f, 25.f);
			SpotLight->SetIntensity(Entry.BaseIntensity * LegacyScale);
			if (Entry.BaseMaxDrawCm > 0.f)
			{
				const float ScaledDraw = Entry.BaseMaxDrawCm * MaxDrawScale;
				SpotLight->MaxDrawDistance = ScaledDraw;
				SpotLight->MaxDistanceFadeRange = FMath::Clamp(ScaledDraw * 0.25f, 50.f, 500.f);
			}
			SpotLight->SetCastShadows(false);
			LocalLight = SpotLight;
		}
		else
		{
			// Legacy powerW entry: keep exact original behavior.
			UPointLightComponent* PointLight = NewObject<UPointLightComponent>(this);
			PointLight->SetMobility(EComponentMobility::Movable);
			PointLight->SetupAttachment(RootComponent);
			PointLight->SetWorldLocation(WorldLightPos);
			PointLight->SetLightColor(L.ColorLinear);
			PointLight->SetUseInverseSquaredFalloff(false);
			PointLight->SetLightFalloffExponent(2.0f);
			Entry.BaseIntensity = FMath::Clamp(L.PowerW * 0.008f, 2.f, 25.f);
			PointLight->SetIntensity(Entry.BaseIntensity * LegacyScale);
			PointLight->SetAttenuationRadius(L.RangeCm > 100.f ? L.RangeCm : 2000.f);
			PointLight->SetCastShadows(false);
			LocalLight = PointLight;
		}

		if (!LocalLight)
		{
			continue;
		}

		const bool bAllowedByCVar = !Entry.bIsW3Point || (bEnableW3Point && (!Entry.bIsWallSeam || bEnableWallSeams));
		LocalLight->SetVisibility(bShowReal && Entry.bLogicalVisible && bAllowedByCVar);
		LocalLight->RegisterComponent();

		// Attach to movable owner component (e.g. Raeumer vehicle parts) while preserving world position.
		if (L.OwnerIndex != INDEX_NONE)
		{
			if (UStaticMeshComponent* OwnerComp = SpawnedByIndex.FindRef(L.OwnerIndex))
			{
				if (OwnerComp->Mobility == EComponentMobility::Movable)
				{
					LocalLight->AttachToComponent(OwnerComp, FAttachmentTransformRules::KeepWorldTransform);
				}
			}
		}

		Entry.Light = LocalLight;
		OutLights.Add(LocalLight);
		const int32 LightEntryIdx = OutLightEntries.Add(MoveTemp(Entry));
		if (bRecordCaveLightIndices)
		{
			CaveLightEntryByFileIndex.Add(LightFileIdx, LightEntryIdx);
		}
	}
}

void AOutpostScene::SpawnSectionLightsForTests(
	const FOutpostSceneFile& File,
	const FTransform& SectionTransform,
	const TMap<int32, UStaticMeshComponent*>& OwnerComponents)
{
	SpawnSectionLights(File, SectionTransform, OwnerComponents, BaseLights, BaseLightEntries);
}

void AOutpostScene::SetGrayboxLightsForTests(
	const TArray<TObjectPtr<UPointLightComponent>>* InGrayboxLights,
	int32 FakeLoadedMeshCount)
{
	GrayboxLightsPtr = InGrayboxLights;
	LoadedMeshCount = FakeLoadedMeshCount;
	RefreshVisualMode();
}

int32 AOutpostScene::GetVisibleSceneLightCount() const
{
	int32 Count = 0;
	for (const ULocalLightComponent* Light : BaseLights)
	{
		if (Light && Light->IsVisible()) { Count++; }
	}
	for (const ULocalLightComponent* Light : CourtyardLights)
	{
		if (Light && Light->IsVisible()) { Count++; }
	}
	return Count;
}

void AOutpostScene::UpdateSceneLightStates()
{
	const bool bDedicated = IsDedicatedServerMode();
	const bool bShowReal = !bDedicated && bRealVisualsActive;
	const float PointScale = FMath::Max(0.f, CVarPointLightScale.GetValueOnGameThread());
	const float LegacyScale = FMath::Max(0.f, CVarLegacyLightScale.GetValueOnGameThread());
	const float MaxDrawScale = FMath::Max(0.f, CVarPointLightMaxDrawScale.GetValueOnGameThread());
	const bool bEnableW3Point = CVarEnablePointLights.GetValueOnGameThread() != 0;
	const bool bEnableWallSeams = CVarEnableWallSeamLights.GetValueOnGameThread() != 0;

	LastPointLightScaleCVar = PointScale;
	LastLegacyLightScaleCVar = LegacyScale;
	LastMaxDrawScaleCVar = MaxDrawScale;
	LastEnablePointLightsCVar = bEnableW3Point ? 1 : 0;
	LastEnableWallSeamLightsCVar = bEnableWallSeams ? 1 : 0;

	auto SyncList = [&](TArray<FSceneLightEntry>& Entries)
	{
		for (FSceneLightEntry& Entry : Entries)
		{
			if (!Entry.Light)
			{
				continue;
			}
			const bool bAllowedByCVar = !Entry.bIsW3Point || (bEnableW3Point && (!Entry.bIsWallSeam || bEnableWallSeams));
			const bool bVis = bShowReal && Entry.bLogicalVisible && bAllowedByCVar;
			Entry.Light->SetVisibility(bVis);
			const float Scale = Entry.bIsW3Point ? PointScale : LegacyScale;
			if (!Entry.bIsCandle || CVarCandleFlicker.GetValueOnGameThread() == 0)
			{
				Entry.Light->SetIntensity(Entry.BaseIntensity * Scale);
			}
			if (Entry.BaseMaxDrawCm > 0.f)
			{
				const float ScaledDraw = Entry.BaseMaxDrawCm * MaxDrawScale;
				Entry.Light->MaxDrawDistance = ScaledDraw;
				Entry.Light->MaxDistanceFadeRange = FMath::Clamp(ScaledDraw * 0.25f, 50.f, 500.f);
			}
		}
	};
	SyncList(BaseLightEntries);
	SyncList(CourtyardLightEntries);
}

void AOutpostScene::UpdateCandleFlicker()
{
	if (IsDedicatedServerMode() || !bRealVisualsActive || CVarCandleFlicker.GetValueOnGameThread() == 0)
	{
		return;
	}
	const UWorld* World = GetWorld();
	const double TimeSec = World ? World->GetTimeSeconds() : 0.0;
	const float PointScale = FMath::Max(0.f, CVarPointLightScale.GetValueOnGameThread());

	auto FlickerList = [TimeSec, PointScale](TArray<FSceneLightEntry>& Entries)
	{
		for (FSceneLightEntry& Entry : Entries)
		{
			if (!Entry.bIsCandle || !Entry.Light || !Entry.Light->IsVisible())
			{
				continue;
			}
			const float Mod = OutpostSceneRules::ComputeCandleFlickerFactor(TimeSec, Entry.FlickerPhaseRad);
			Entry.Light->SetIntensity(Entry.BaseIntensity * PointScale * Mod);
		}
	};
	FlickerList(BaseLightEntries);
	FlickerList(CourtyardLightEntries);
}

void AOutpostScene::ApplyGrayboxVisibilityAndCollision()
{
	const bool bDedicated = IsDedicatedServerMode();
	const bool bShowReal = !bDedicated && bRealVisualsActive;
	const bool bUseRealCollision = bDedicated || bRealVisualsActive;

	// Moving lift zones (nest_aufzug, nest_einstieg, nest_ausstieg) are exclusively owned by AOutpostLift once spawned;
	// courtyard transitions (H2/H8) and visual mode refreshes must NEVER re-enable static clones in the lift shaft!
	TSet<FName> LiftOwnedZones;
	if (AOutpostLift::FindLift(GetWorld(), 0) != nullptr)
	{
		LiftOwnedZones.Add(TEXT("nest_aufzug"));
		LiftOwnedZones.Add(TEXT("nest_einstieg"));
		LiftOwnedZones.Add(TEXT("nest_ausstieg"));
		if (const UOutpostGrayboxData* GrayboxData = UOutpostGrayboxData::Find(this))
		{
			for (const FName& MovingZone : GrayboxData->Lift().MovingZones)
			{
				if (!MovingZone.IsNone())
				{
					LiftOwnedZones.Add(MovingZone);
				}
			}
		}
	}

	// 1. Update graybox zone visibility & collision (strictly one collision source per zone).
	if (GrayboxZoneMeshesPtr)
	{
		for (const TPair<FName, TArray<TObjectPtr<UStaticMeshComponent>>>& Pair : *GrayboxZoneMeshesPtr)
		{
			const FName Zone = Pair.Key;
			if (LiftOwnedZones.Contains(Zone))
			{
				for (UStaticMeshComponent* BoxComp : Pair.Value)
				{
					if (BoxComp)
					{
						BoxComp->SetVisibility(false);
						BoxComp->SetHiddenInGame(true);
						BoxComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
						BoxComp->SetCanEverAffectNavigation(false);
					}
				}
				continue;
			}
			const bool bHasMissing = ZonesWithMissingMeshes.Contains(Zone);
			const bool bReplaced = ReplacedCollisionZones.Contains(Zone) && !bHasMissing && (LoadedMeshCount > 0);
			const bool bCoveredVisual = CoveredKeepCollisionZones.Contains(Zone) && !bHasMissing && (LoadedMeshCount > 0);

			for (UStaticMeshComponent* BoxComp : Pair.Value)
			{
				if (!BoxComp)
				{
					continue;
				}
				// Pit-cutout floor box is replaced by its 4 carved strips whenever real collision is active.
				if (BoxComp == PitCutoutOriginalBox && !PitCutoutPieces.IsEmpty())
				{
					BoxComp->SetCollisionEnabled(bUseRealCollision ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
					BoxComp->SetVisibility(!bShowReal && !bDedicated);
					continue;
				}

				// 12 m south roof parapet at aussen_dach [0, 2390, 2450]: hide visually when real world is shown, keep collision (einbau.md).
				if (Zone == TEXT("aussen_dach") && bShowReal && LoadedMeshCount > 0
					&& BoxComp->GetRelativeLocation().Equals(FVector(0.f, 2390.f, 2450.f), 25.f))
				{
					BoxComp->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
					BoxComp->SetVisibility(false);
					continue;
				}

				if (bReplaced)
				{
					// Graybox block replaced by full real geometry + FBX collision (e.g. aussen_kapsel, raum4_innenhof, nest6_hoehle).
					BoxComp->SetCollisionEnabled(bUseRealCollision ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
					BoxComp->SetVisibility(!bShowReal && !bDedicated);
				}
				else if (bCoveredVisual)
				{
					// Real visuals cover this zone while graybox keeps acting as invisible collision.
					BoxComp->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
					BoxComp->SetVisibility(!bShowReal && !bDedicated);
				}
				else
				{
					// Graybox stays visible (either unbuilt zone or fallback for missing imported mesh).
					BoxComp->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
					BoxComp->SetVisibility(!bDedicated);
				}
			}
		}
	}

	// 2. Toggle carved pit floor strips exclusively opposite to PitCutoutOriginalBox.
	for (UStaticMeshComponent* Strip : PitCutoutPieces)
	{
		if (Strip)
		{
			Strip->SetCollisionEnabled(bUseRealCollision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
			Strip->SetVisibility(false);
		}
	}

	// 3. Enforce single collision source on all imported HISM & single components:
	//    disable imported collision in graybox comparison mode or in any zone with missing meshes.
	auto SyncHismEntries = [this, bShowReal, &LiftOwnedZones](const TArray<FHismComponentEntry>& Entries)
	{
		for (const FHismComponentEntry& Entry : Entries)
		{
			if (!Entry.Mesh)
			{
				continue;
			}
			if (LiftOwnedZones.Contains(Entry.Zone))
			{
				Entry.Mesh->SetVisibility(false);
				Entry.Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Entry.Mesh->SetCanEverAffectNavigation(false);
				continue;
			}
			const bool bZoneFallback = !Entry.Zone.IsNone() && ZonesWithMissingMeshes.Contains(Entry.Zone);
			const bool bActiveColl = ShouldRealCollisionBeActive(Entry.Zone, Entry.bUseCollision);
			Entry.Mesh->SetVisibility(bShowReal && !bZoneFallback);
			Entry.Mesh->SetCollisionEnabled(bActiveColl ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		}
	};
	SyncHismEntries(BaseHismEntries);
	SyncHismEntries(CourtyardHismEntries);

	auto SyncSingleEntries = [this, bShowReal, &LiftOwnedZones](const TArray<FSingleComponentEntry>& Entries)
	{
		for (const FSingleComponentEntry& Entry : Entries)
		{
			if (!Entry.Mesh)
			{
				continue;
			}
			if (LiftOwnedZones.Contains(Entry.Zone))
			{
				Entry.Mesh->SetVisibility(false);
				Entry.Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Entry.Mesh->SetCanEverAffectNavigation(false);
				continue;
			}
			const bool bZoneFallback = !Entry.Zone.IsNone() && ZonesWithMissingMeshes.Contains(Entry.Zone);
			const bool bActiveColl = Entry.bLogicalVisible && ShouldRealCollisionBeActive(Entry.Zone, Entry.bUseCollision);
			if (!Entry.bIsDoorVisual)
			{
				Entry.Mesh->SetVisibility(bShowReal && Entry.bLogicalVisible && !bZoneFallback);
				Entry.Mesh->SetCollisionEnabled(bActiveColl ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
			}
		}
	};
	SyncSingleEntries(BaseSingleEntries);
	SyncSingleEntries(CourtyardSingleEntries);

	// 4. Disable graybox placeholder room lights whenever real world visuals are active (auftrag-licht.md #7).
	const bool bShowGrayboxLights = !bDedicated && (!bShowReal || LoadedMeshCount == 0);
	if (GrayboxLightsPtr)
	{
		for (UPointLightComponent* GrayLight : *GrayboxLightsPtr)
		{
			if (GrayLight)
			{
				GrayLight->SetVisibility(bShowGrayboxLights);
			}
		}
	}

	// 5. Sync dynamic Kernwald HISM & Nebel.json mist band visibility with real vs. graybox mode.
	for (TPair<FKernHismKey, TObjectPtr<UHierarchicalInstancedStaticMeshComponent>>& Pair : KernDynamicHisms)
	{
		if (Pair.Value)
		{
			Pair.Value->SetVisibility(bShowReal);
		}
	}
	UpdateKernFogBands();
}

void AOutpostScene::RefreshVisualMode()
{
	const FString ModeStr = CVarVisualMode.GetValueOnGameThread();
	LastVisualModeCVar = ModeStr;
	bRealVisualsActive = !ModeStr.Equals(TEXT("graybox"), ESearchCase::IgnoreCase)
		&& !ModeStr.Equals(TEXT("grau"), ESearchCase::IgnoreCase)
		&& !ModeStr.Equals(TEXT("0"));

	const bool bDedicated = IsDedicatedServerMode();
	const bool bShowReal = !bDedicated && bRealVisualsActive;

	UpdateSceneLightStates();
	for (FPlantLodEntry& Plant : ModularPlantLods)
	{
		Plant.bHasInitializedLod = false;
		const bool bZoneFallback = !Plant.Zone.IsNone() && ZonesWithMissingMeshes.Contains(Plant.Zone);
		for (int32 i = 0; i < Plant.NearVisuals.Num(); ++i)
		{
			UStaticMeshComponent* NearComp = Plant.NearVisuals[i];
			if (!NearComp)
			{
				continue;
			}
			const bool bWantColl = Plant.NearHasCollision.IsValidIndex(i)
				&& ShouldRealCollisionBeActive(Plant.Zone, Plant.NearHasCollision[i]);
			NearComp->SetCollisionEnabled(bWantColl ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
			if (!bShowReal || bZoneFallback)
			{
				NearComp->SetVisibility(false);
			}
		}
		if (Plant.FarVisual && (!bShowReal || bZoneFallback))
		{
			Plant.FarVisual->SetVisibility(false);
		}
	}

	ApplyGrayboxVisibilityAndCollision();
	SyncAllGatesFromWorld();
	UpdateDynamicLods(1.0f);
}

void AOutpostScene::SyncGateVisual(FName GateId, bool bOpen)
{
	if (GateId.IsNone())
	{
		return;
	}
	const bool bDedicated = IsDedicatedServerMode();
	const bool bShowReal = !bDedicated && bRealVisualsActive;
	bool bAnyRealDoorForGate = false;

	for (const FDynamicDoorEntry& Door : DoorEntries)
	{
		if (Door.GateId != GateId || !Door.Mesh)
		{
			continue;
		}
		bAnyRealDoorForGate = true;
		// Authoritative barrier collision belongs solely to AOutpostGate; visible door/egg meshes never collide.
		Door.Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (Door.bHasOpenPos)
		{
			// Outer gate wings move between closed cm and openCm and stay visible in both states.
			Door.Mesh->SetWorldLocation(bOpen ? Door.OpenPosCm : Door.ClosedPosCm);
			Door.Mesh->SetVisibility(bShowReal);
		}
		else
		{
			Door.Mesh->SetVisibility(bShowReal && !bOpen);
		}
	}

	if (AOutpostGate* Gate = AOutpostGate::FindGate(GetWorld(), GateId))
	{
		Gate->SetVisualsSuppressedByScene(bShowReal && bAnyRealDoorForGate);
	}
}

void AOutpostScene::SyncAllGatesFromWorld()
{
	if (!GetWorld())
	{
		return;
	}
	for (TActorIterator<AOutpostGate> It(GetWorld()); It; ++It)
	{
		if (AOutpostGate* Gate = *It)
		{
			SyncGateVisual(Gate->GetGateId(), Gate->IsOpen());
		}
	}
}

void AOutpostScene::SetZoneSuppressed(FName Zone, bool bSuppressed, bool bDisableCollision)
{
	if (Zone.IsNone())
	{
		return;
	}
	const bool bDedicated = IsDedicatedServerMode();
	const bool bShowReal = !bDedicated && bRealVisualsActive;
	for (FSingleComponentEntry& Entry : BaseSingleEntries)
	{
		if (Entry.Zone == Zone && Entry.Mesh)
		{
			Entry.bLogicalVisible = !bSuppressed;
			Entry.Mesh->SetVisibility(bShowReal && !bSuppressed);
			if (bDisableCollision && bSuppressed)
			{
				Entry.Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
			else if (!bSuppressed && Entry.bUseCollision)
			{
				Entry.Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			}
		}
	}
	bool bAnyLightChanged = false;
	for (FSceneLightEntry& LEntry : BaseLightEntries)
	{
		if (LEntry.Zone == Zone)
		{
			LEntry.bLogicalVisible = !bSuppressed;
			bAnyLightChanged = true;
		}
	}
	if (bAnyLightChanged)
	{
		UpdateSceneLightStates();
	}
	if (GrayboxZoneMeshesPtr)
	{
		if (const TArray<TObjectPtr<UStaticMeshComponent>>* GrayList = GrayboxZoneMeshesPtr->Find(Zone))
		{
			for (UStaticMeshComponent* Box : *GrayList)
			{
				if (Box)
				{
					if (bSuppressed)
					{
						Box->SetVisibility(false);
						if (bDisableCollision)
						{
							Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
						}
					}
				}
			}
		}
	}
}

void AOutpostScene::ApplySwitchState(FName SwitchName, bool bVisible)
{
	if (SwitchName.IsNone())
	{
		return;
	}
	SwitchVisibilityState.Add(SwitchName, bVisible);

	// Replicated K1 core event marker switches ("CoreEvent:<EventName>") restore AppliedCoreEvents for late joiners.
	const FString SwStr = SwitchName.ToString();
	if (bVisible && SwStr.StartsWith(TEXT("CoreEvent:")))
	{
		const FName EvName(*SwStr.RightChop(10));
		if (!EvName.IsNone())
		{
			AppliedCoreEvents.Add(EvName);
		}
	}
	else if (bVisible && SwStr.StartsWith(TEXT("TimedEventStart:")))
	{
		// Format: TimedEventStart:<EventName>:<StartServerTimeMs>
		const FString Rest = SwStr.RightChop(16);
		FString EvPart, MsPart;
		if (Rest.Split(TEXT(":"), &EvPart, &MsPart, ESearchCase::CaseSensitive, ESearchDir::FromEnd)
			&& !EvPart.IsEmpty() && !MsPart.IsEmpty() && MsPart.IsNumeric())
		{
			const int64 StartMs = FCString::Atoi64(*MsPart);
			if (StartMs >= 0)
			{
				const double StartSec = static_cast<double>(StartMs) * 0.001;
				TriggerTimedTrackEvent(FName(*EvPart), false, StartSec);
				return;
			}
		}
	}
	else if (bVisible && SwStr.StartsWith(TEXT("TimedEventReset:")))
	{
		const FName EvName(*SwStr.RightChop(16));
		if (!EvName.IsNone())
		{
			ResetTimedTrackEvent(EvName);
			return;
		}
	}

	const bool bDedicated = IsDedicatedServerMode();
	const bool bShowReal = !bDedicated && bRealVisualsActive;
	auto ApplyTo = [&](TArray<FSingleComponentEntry>& Entries)
	{
		for (FSingleComponentEntry& Entry : Entries)
		{
			if (Entry.SwitchName == SwitchName && Entry.Mesh)
			{
				Entry.bLogicalVisible = bVisible;
				Entry.Mesh->SetVisibility(bShowReal && bVisible);
				Entry.Mesh->SetCollisionEnabled((bVisible && Entry.bUseCollision) ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
			}
		}
	};
	ApplyTo(BaseSingleEntries);
	ApplyTo(CourtyardSingleEntries);

	auto ApplyLights = [&](TArray<FSceneLightEntry>& LightEntries)
	{
		for (FSceneLightEntry& Entry : LightEntries)
		{
			if (Entry.SwitchName == SwitchName)
			{
				Entry.bLogicalVisible = bVisible;
			}
		}
	};
	ApplyLights(BaseLightEntries);
	ApplyLights(CourtyardLightEntries);
	UpdateSceneLightStates();
	RefreshArticulationUnlocks();

	// Generic data-driven moving switch effects (e.g. props.effects.streaks on overflight):
	if (CoreConfig.MovingSwitchEffects.Contains(SwitchName))
	{
		if (bVisible)
		{
			StartMovingSwitchEffect(SwitchName);
		}
		else
		{
			ResetMovingSwitchEffect(SwitchName, false);
		}
	}
}

void AOutpostScene::ResetAllSwitchesToInitial()
{
	// Auftrag F2 A.4: stop and rewind all moving switch effects (e.g. streaks) BEFORE restoring initial visibility/transforms.
	TArray<FName> MovingSwitchKeys;
	MovingSwitchStates.GetKeys(MovingSwitchKeys);
	for (FName Key : MovingSwitchKeys)
	{
		ResetMovingSwitchEffect(Key, false);
	}

	SwitchVisibilityState.Reset();
	AppliedCoreEvents.Reset();
	TimedTrackStates.Reset();

	const bool bDedicated = IsDedicatedServerMode();
	const bool bShowReal = !bDedicated && bRealVisualsActive;
	auto RestoreEntries = [&](TArray<FSingleComponentEntry>& Entries)
	{
		for (FSingleComponentEntry& Entry : Entries)
		{
			if (Entry.bIsDoorVisual)
			{
				continue;
			}
			Entry.bLogicalVisible = Entry.bInitialLogicalVisible;
			if (Entry.Mesh)
			{
				const bool bActiveColl = Entry.bLogicalVisible && ShouldRealCollisionBeActive(Entry.Zone, Entry.bUseCollision);
				Entry.Mesh->SetCollisionEnabled(bActiveColl ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
				Entry.Mesh->SetVisibility(bShowReal && Entry.bLogicalVisible);
			}
		}
	};
	RestoreEntries(BaseSingleEntries);
	RestoreEntries(CourtyardSingleEntries);

	auto RestoreLights = [&](TArray<FSceneLightEntry>& LightEntries)
	{
		for (FSceneLightEntry& Entry : LightEntries)
		{
			Entry.bLogicalVisible = Entry.bInitialLogicalVisible;
		}
	};
	RestoreLights(BaseLightEntries);
	RestoreLights(CourtyardLightEntries);

	for (const TPair<FName, FOutpostTimedTrackEventDef>& Pair : CoreConfig.TimedTrackEvents)
	{
		ApplyTimedTrackEventAtElapsed(Pair.Key, -1.f);
	}

	ApplyCorePhaseForCourtyardState(ActiveCourtyardState);
	UpdateSceneLightStates();
	RefreshArticulationUnlocks();
	SetCoreOscillationActive(false);
}

bool AOutpostScene::ApplyCoreEvent(FName EventName, bool bImmediate)
{
	if (EventName.IsNone())
	{
		return false;
	}
	if (CoreConfig.TimedTrackEvents.Contains(EventName))
	{
		return TriggerTimedTrackEvent(EventName, bImmediate);
	}
	const FOutpostCoreEventDef* Def = CoreConfig.Events.Find(EventName);
	if (!Def)
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost scene K1: unknown core event '%s' (non-blocking)"), *EventName.ToString());
		return false;
	}
	for (FName Sw : Def->Hide)         { ApplySwitchState(Sw, false); }
	for (FName Sw : Def->ExternalHide) { ApplySwitchState(Sw, false); }
	for (FName Sw : Def->Show)
	{
		// Transient moving switch effects (e.g. 2s streaks) finish immediately on save-load/immediate restore.
		if (bImmediate && CoreConfig.MovingSwitchEffects.Contains(Sw))
		{
			ResetMovingSwitchEffect(Sw, true);
		}
		else
		{
			ApplySwitchState(Sw, true);
		}
	}
	for (FName Sw : Def->ExternalShow)
	{
		if (bImmediate && CoreConfig.MovingSwitchEffects.Contains(Sw))
		{
			ResetMovingSwitchEffect(Sw, true);
		}
		else
		{
			ApplySwitchState(Sw, true);
		}
	}
	AppliedCoreEvents.Add(EventName);
	RefreshArticulationUnlocks();
	if (bImmediate)
	{
		UpdateCoreArticulations(0.f);
	}
	return true;
}

double AOutpostScene::GetSharedServerTimeSeconds() const
{
	const UWorld* World = GetWorld();
	const AGameStateBase* GS = World ? World->GetGameState() : nullptr;
	return GS ? GS->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
}

bool AOutpostScene::ApplyTimedTrackEventAtElapsed(FName EventName, float ElapsedSeconds)
{
	const FOutpostTimedTrackEventDef* Def = CoreConfig.TimedTrackEvents.Find(EventName);
	if (!Def)
	{
		return false;
	}
	FOutpostTimedTrackSampleResult Sample;
	OutpostSceneRules::SampleTimedTrackEvent(*Def, ElapsedSeconds, Sample);

	// 1. Apply phase switches (e.g. ring_torn, ring_falling, ring_ground) first.
	for (FName Sw : Sample.HideSwitches) { ApplySwitchState(Sw, false); }
	for (FName Sw : Sample.ShowSwitches) { ApplySwitchState(Sw, true); }

	const bool bDedicated = IsDedicatedServerMode();
	const bool bShowReal = !bDedicated && bRealVisualsActive;

	// 2. Apply exact per-track flying/ground visibility and linear world pose (no physics, no collision).
	for (const TPair<int32, bool>& Pair : Sample.InstanceVisibility)
	{
		if (TObjectPtr<UStaticMeshComponent>* CompPtr = BastionTimedTrackComps.Find(Pair.Key); CompPtr && *CompPtr)
		{
			UStaticMeshComponent* Comp = CompPtr->Get();
			Comp->SetSimulatePhysics(false);
			Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Comp->SetVisibility(bShowReal && Pair.Value);
			for (FSingleComponentEntry& SE : BaseSingleEntries)
			{
				if (SE.Mesh == Comp)
				{
					SE.bLogicalVisible = Pair.Value;
					SE.bUseCollision = false;
					break;
				}
			}
		}
	}
	for (const TPair<int32, FTransform>& PosePair : Sample.FlyingPoses)
	{
		if (TObjectPtr<UStaticMeshComponent>* CompPtr = BastionTimedTrackComps.Find(PosePair.Key); CompPtr && *CompPtr)
		{
			(*CompPtr)->SetWorldTransform(PosePair.Value, false, nullptr, ETeleportType::TeleportPhysics);
		}
	}

	// 3. Toggle intact cave arch pieces (e.g. hoehle.json 133..136) WITH their collision, plus the 24 cave lights (50..73).
	bool bCaveCollisionChanged = false;
	for (int32 CaveIdx : Def->CaveIndices)
	{
		if (const int32* EntryIdxPtr = CaveTimedTrackSingleEntryByFileIndex.Find(CaveIdx);
			EntryIdxPtr && BaseSingleEntries.IsValidIndex(*EntryIdxPtr))
		{
			FSingleComponentEntry& Entry = BaseSingleEntries[*EntryIdxPtr];
			Entry.bLogicalVisible = Sample.bIntact;
			if (Entry.Mesh)
			{
				Entry.Mesh->SetVisibility(bShowReal && Sample.bIntact);
				const bool bWantColl = Sample.bIntact && ShouldRealCollisionBeActive(Entry.Zone, Entry.bUseCollision);
				Entry.Mesh->SetCollisionEnabled(bWantColl ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
				bCaveCollisionChanged = true;
			}
		}
	}
	bool bAnyLightChanged = false;
	for (int32 LightIdx : Def->CaveLightIndices)
	{
		if (const int32* EntryIdxPtr = CaveLightEntryByFileIndex.Find(LightIdx);
			EntryIdxPtr && BaseLightEntries.IsValidIndex(*EntryIdxPtr))
		{
			BaseLightEntries[*EntryIdxPtr].bLogicalVisible = Sample.bIntact;
			bAnyLightChanged = true;
		}
	}
	if (bAnyLightChanged)
	{
		UpdateSceneLightStates();
	}
	if (bCaveCollisionChanged && HasAuthority())
	{
		UNavigationSystemV1::UpdateActorAndComponentsInNavOctree(*this);
	}

	FTimedTrackRuntimeState& Runtime = TimedTrackStates.FindOrAdd(EventName);
	Runtime.Phase = Sample.Phase;
	return true;
}

bool AOutpostScene::TriggerTimedTrackEvent(FName EventName, bool bImmediate, double OverrideStartServerTime)
{
	const FOutpostTimedTrackEventDef* Def = CoreConfig.TimedTrackEvents.Find(EventName);
	if (!Def)
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost scene K1: unknown timed-track event '%s' (non-blocking)"), *EventName.ToString());
		return false;
	}
	FTimedTrackRuntimeState& Runtime = TimedTrackStates.FindOrAdd(EventName);
	AppliedCoreEvents.Add(EventName);

	const double ServerNow = GetSharedServerTimeSeconds();
	// Finding 2 (28441c8): a valid replicated start timestamp ALWAYS takes precedence over instant end state
	// so clients synced mid-fall compute elapsed time from the shared server clock instead of snapping to the end.
	if (OverrideStartServerTime >= 0.0)
	{
		Runtime.StartServerTime = OverrideStartServerTime;
		const float Elapsed = FMath::Max(0.f, static_cast<float>(ServerNow - Runtime.StartServerTime));
		Runtime.bPlaying = (Elapsed < Def->DurationSec);
		ApplyTimedTrackEventAtElapsed(EventName, Elapsed);
		return true;
	}

	if (bImmediate)
	{
		if (Runtime.StartServerTime >= 0.0)
		{
			const float ExistingElapsed = FMath::Max(0.f, static_cast<float>(ServerNow - Runtime.StartServerTime));
			if (ExistingElapsed < Def->DurationSec)
			{
				Runtime.bPlaying = true;
				ApplyTimedTrackEventAtElapsed(EventName, ExistingElapsed);
				return true;
			}
		}
		Runtime.bPlaying = false;
		Runtime.StartServerTime = -1.0;
		ApplyTimedTrackEventAtElapsed(EventName, Def->DurationSec);
		return true;
	}

	if (!Runtime.bPlaying || Runtime.StartServerTime < 0.0)
	{
		Runtime.StartServerTime = ServerNow;
		// Authority replicates exact server start timestamp so late joiners mid-fall compute the exact same elapsed time.
		if (AOutpostGameState* GS = GetWorld() ? GetWorld()->GetGameState<AOutpostGameState>() : nullptr; GS && GS->HasAuthority())
		{
			GS->ClearSceneSwitchesWithPrefix(FString::Printf(TEXT("TimedEventReset:%s"), *EventName.ToString()));
			GS->ClearSceneSwitchesWithPrefix(FString::Printf(TEXT("TimedEventStart:%s:"), *EventName.ToString()));
			const int64 StartMs = FMath::Max<int64>(0, FMath::RoundToInt64(Runtime.StartServerTime * 1000.0));
			GS->SetSceneSwitch(FName(*FString::Printf(TEXT("TimedEventStart:%s:%lld"), *EventName.ToString(), StartMs)), true);
		}
	}

	const float Elapsed = static_cast<float>(ServerNow - Runtime.StartServerTime);
	Runtime.bPlaying = (Elapsed < Def->DurationSec);
	ApplyTimedTrackEventAtElapsed(EventName, Elapsed);
	return true;
}

bool AOutpostScene::ResetTimedTrackEvent(FName EventName)
{
	if (!CoreConfig.TimedTrackEvents.Contains(EventName))
	{
		return false;
	}
	FTimedTrackRuntimeState& Runtime = TimedTrackStates.FindOrAdd(EventName);
	Runtime.bPlaying = false;
	Runtime.StartServerTime = -1.0;
	AppliedCoreEvents.Remove(EventName);
	ApplyTimedTrackEventAtElapsed(EventName, -1.f);
	return true;
}

bool AOutpostScene::TriggerTimedTrackEventOnServer(UWorld* World, FName EventName)
{
	if (!World || EventName.IsNone())
	{
		return false;
	}
	AOutpostScene* Scene = FindScene(World);
	if (!Scene || !Scene->GetCoreConfig().TimedTrackEvents.Contains(EventName))
	{
		return false;
	}
	const double ServerNow = Scene->GetSharedServerTimeSeconds();
	if (AOutpostGameState* GS = World->GetGameState<AOutpostGameState>(); GS && GS->HasAuthority())
	{
		GS->ClearSceneSwitchesWithPrefix(FString::Printf(TEXT("TimedEventReset:%s"), *EventName.ToString()));
		GS->ClearSceneSwitchesWithPrefix(FString::Printf(TEXT("TimedEventStart:%s:"), *EventName.ToString()));
		const int64 StartMs = FMath::Max<int64>(0, FMath::RoundToInt64(ServerNow * 1000.0));
		GS->SetSceneSwitch(FName(*FString::Printf(TEXT("TimedEventStart:%s:%lld"), *EventName.ToString(), StartMs)), true);
		return true;
	}
	return Scene->TriggerTimedTrackEvent(EventName, false, ServerNow);
}

bool AOutpostScene::ResetTimedTrackEventOnServer(UWorld* World, FName EventName)
{
	if (!World || EventName.IsNone())
	{
		return false;
	}
	AOutpostScene* Scene = FindScene(World);
	if (!Scene || !Scene->GetCoreConfig().TimedTrackEvents.Contains(EventName))
	{
		return false;
	}
	if (AOutpostGameState* GS = World->GetGameState<AOutpostGameState>(); GS && GS->HasAuthority())
	{
		GS->ClearSceneSwitchesWithPrefix(FString::Printf(TEXT("TimedEventStart:%s:"), *EventName.ToString()));
		GS->SetSceneSwitch(FName(*FString::Printf(TEXT("TimedEventReset:%s"), *EventName.ToString())), true);
	}
	return Scene->ResetTimedTrackEvent(EventName);
}

EOutpostTimedTrackPhase AOutpostScene::GetTimedTrackPhase(FName EventName) const
{
	if (const FTimedTrackRuntimeState* St = TimedTrackStates.Find(EventName))
	{
		return St->Phase;
	}
	return EOutpostTimedTrackPhase::Reset;
}

bool AOutpostScene::HasActiveTimedTrackMeshes(FName EventName) const
{
	const FOutpostTimedTrackEventDef* Def = CoreConfig.TimedTrackEvents.Find(EventName);
	if (!Def || BastionTimedTrackComps.IsEmpty())
	{
		return false;
	}
	for (const FOutpostTimedTrackDef& Tr : Def->Tracks)
	{
		if (BastionTimedTrackComps.Contains(Tr.InstanceIndex) || BastionTimedTrackComps.Contains(Tr.GroundIndex))
		{
			return true;
		}
	}
	return false;
}

void AOutpostScene::UpdateTimedTrackEvents()
{
	if (TimedTrackStates.IsEmpty())
	{
		return;
	}
	const double ServerNow = GetSharedServerTimeSeconds();
	TArray<FName> PlayingEvents;
	for (const TPair<FName, FTimedTrackRuntimeState>& Pair : TimedTrackStates)
	{
		if (Pair.Value.bPlaying && Pair.Value.StartServerTime >= 0.0)
		{
			PlayingEvents.Add(Pair.Key);
		}
	}
	for (FName EvName : PlayingEvents)
	{
		const FOutpostTimedTrackEventDef* Def = CoreConfig.TimedTrackEvents.Find(EvName);
		FTimedTrackRuntimeState* St = TimedTrackStates.Find(EvName);
		if (!Def || !St)
		{
			continue;
		}
		const float Elapsed = static_cast<float>(ServerNow - St->StartServerTime);
		ApplyTimedTrackEventAtElapsed(EvName, Elapsed);
		if (Elapsed >= Def->DurationSec)
		{
			St->bPlaying = false;
		}
	}
}

void AOutpostScene::RegisterTimedTrackSetupForTests(
	const FOutpostCoreConfig& InConfig,
	const TMap<int32, UStaticMeshComponent*>& BastionComps,
	const TMap<int32, UStaticMeshComponent*>& CaveComps,
	const TMap<int32, ULocalLightComponent*>& CaveLightComps,
	const TMap<FName, TArray<UStaticMeshComponent*>>& SwitchComps)
{
	CoreConfig = InConfig;
	for (const TPair<int32, UStaticMeshComponent*>& Pair : BastionComps)
	{
		if (Pair.Value)
		{
			Pair.Value->SetSimulatePhysics(false);
			Pair.Value->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			BastionTimedTrackComps.Add(Pair.Key, Pair.Value);
		}
	}
	for (const TPair<int32, UStaticMeshComponent*>& Pair : CaveComps)
	{
		if (Pair.Value)
		{
			FSingleComponentEntry SE;
			SE.Mesh = Pair.Value;
			SE.Zone = TEXT("nest6_hoehle");
			SE.bUseCollision = true;
			SE.bLogicalVisible = true;
			SE.bInitialLogicalVisible = true;
			const int32 Idx = BaseSingleEntries.Add(SE);
			CaveTimedTrackSingleEntryByFileIndex.Add(Pair.Key, Idx);
		}
	}
	for (const TPair<int32, ULocalLightComponent*>& Pair : CaveLightComps)
	{
		if (Pair.Value)
		{
			FSceneLightEntry LE;
			LE.Light = Pair.Value;
			LE.Zone = TEXT("nest6_hoehle");
			LE.bLogicalVisible = true;
			LE.bInitialLogicalVisible = true;
			LE.BaseIntensity = Pair.Value->Intensity;
			BaseLights.Add(Pair.Value);
			const int32 Idx = BaseLightEntries.Add(LE);
			CaveLightEntryByFileIndex.Add(Pair.Key, Idx);
		}
	}
	for (const TPair<FName, TArray<UStaticMeshComponent*>>& SwPair : SwitchComps)
	{
		for (UStaticMeshComponent* Comp : SwPair.Value)
		{
			if (!Comp) { continue; }
			FSingleComponentEntry SE;
			SE.Mesh = Comp;
			SE.SwitchName = SwPair.Key;
			SE.bUseCollision = false;
			SE.bLogicalVisible = false;
			SE.bInitialLogicalVisible = false;
			Comp->SetVisibility(false);
			BaseSingleEntries.Add(SE);
		}
	}
}

bool AOutpostScene::TriggerCoreEventOnServer(UWorld* World, FName EventName)
{
	if (!World || EventName.IsNone())
	{
		return false;
	}
	AOutpostScene* Scene = FindScene(World);
	if (!Scene)
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost scene K1: no active AOutpostScene for event '%s' (non-blocking)"), *EventName.ToString());
		return false;
	}
	const FOutpostCoreEventDef* Def = Scene->GetCoreConfig().Events.Find(EventName);
	if (!Def)
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost scene K1: unknown core event '%s' (non-blocking)"), *EventName.ToString());
		return false;
	}

	// Server replicates all resulting switches + CoreEvent marker so connected clients and late joiners get the exact state immediately.
	if (AOutpostGameState* GS = World->GetGameState<AOutpostGameState>(); GS && GS->HasAuthority())
	{
		for (FName Sw : Def->Hide)         { GS->SetSceneSwitch(Sw, false); }
		for (FName Sw : Def->ExternalHide) { GS->SetSceneSwitch(Sw, false); }
		for (FName Sw : Def->Show)         { GS->SetSceneSwitch(Sw, true); }
		for (FName Sw : Def->ExternalShow) { GS->SetSceneSwitch(Sw, true); }
		GS->SetSceneSwitch(FName(*(FString(TEXT("CoreEvent:")) + EventName.ToString())), true);
		return true;
	}

	// Standalone/test fallback without GameState.
	return Scene->ApplyCoreEvent(EventName, true);
}

void AOutpostScene::ApplyCorePhaseForCourtyardState(EOutpostCourtyardState State)
{
	const FName PhaseKey = OutpostSceneRules::CourtyardStateToPhaseName(State);
	const FOutpostCorePhaseDef* TargetPhase = CoreConfig.Phases.Find(PhaseKey);
	// Hide switches introduced exclusively by other courtyard phases (e.g. stores, convoy) when leaving those phases.
	for (const TPair<FName, FOutpostCorePhaseDef>& Pair : CoreConfig.Phases)
	{
		if (Pair.Key == PhaseKey)
		{
			continue;
		}
		for (FName Sw : Pair.Value.Show)
		{
			if (!TargetPhase || !TargetPhase->Show.Contains(Sw))
			{
				ApplySwitchState(Sw, false);
			}
		}
	}
	if (TargetPhase)
	{
		for (FName Sw : TargetPhase->Hide) { ApplySwitchState(Sw, false); }
		for (FName Sw : TargetPhase->Show) { ApplySwitchState(Sw, true); }
	}
	RefreshArticulationUnlocks();
}

bool AOutpostScene::IsMovingSwitchEffectActiveForTest(FName SwitchName) const
{
	const FMovingSwitchRuntimeState* St = MovingSwitchStates.Find(SwitchName);
	return St != nullptr && St->bActive;
}

void AOutpostScene::StartMovingSwitchEffect(FName SwitchName)
{
	const FOutpostCoreMovingSwitchEffectDef* Def = CoreConfig.MovingSwitchEffects.Find(SwitchName);
	if (!Def || Def->SpeedCmS <= 0.f || Def->DurationSec <= 0.f)
	{
		return;
	}
	FMovingSwitchRuntimeState& Runtime = MovingSwitchStates.FindOrAdd(SwitchName);
	Runtime.SpeedCmS = Def->SpeedCmS;
	Runtime.DurationSec = Def->DurationSec;

	// Capture rest positions and local +X forward axes once so repeated triggers always start from origin.
	if (Runtime.Comps.IsEmpty() && Runtime.Lights.IsEmpty())
	{
		TSet<const USceneComponent*> MovedParents;
		auto CollectComps = [&](const TArray<FSingleComponentEntry>& Entries)
		{
			for (const FSingleComponentEntry& E : Entries)
			{
				if (E.SwitchName == SwitchName && E.Mesh)
				{
					FMovingSwitchCompAnchor Anchor;
					Anchor.Comp = E.Mesh;
					Anchor.BaseLocation = E.Mesh->GetComponentLocation();
					Anchor.ForwardAxis = E.Mesh->GetComponentTransform().GetUnitAxis(EAxis::X).GetSafeNormal();
					if (Anchor.ForwardAxis.IsNearlyZero())
					{
						Anchor.ForwardAxis = FVector::ForwardVector;
					}
					Runtime.Comps.Add(Anchor);
					MovedParents.Add(E.Mesh);
				}
			}
		};
		CollectComps(BaseSingleEntries);
		CollectComps(CourtyardSingleEntries);

		auto CollectLights = [&](const TArray<FSceneLightEntry>& LightEntries)
		{
			for (const FSceneLightEntry& LE : LightEntries)
			{
				if (LE.SwitchName != SwitchName || !LE.Light)
				{
					continue;
				}
				// Skip lights already attached to a moved mesh so we never double-translate them.
				if (MovedParents.Contains(LE.Light->GetAttachParent()))
				{
					continue;
				}
				FMovingSwitchLightAnchor Anchor;
				Anchor.Light = LE.Light;
				Anchor.BaseLocation = LE.Light->GetComponentLocation();
				Anchor.ForwardAxis = LE.Light->GetComponentTransform().GetUnitAxis(EAxis::X).GetSafeNormal();
				// Pair standalone point lights with the nearest mesh of the same switch for its exact local +X heading.
				double BestDistSq = TNumericLimits<double>::Max();
				for (const FMovingSwitchCompAnchor& C : Runtime.Comps)
				{
					const double DistSq = FVector::DistSquared(Anchor.BaseLocation, C.BaseLocation);
					if (DistSq < BestDistSq)
					{
						BestDistSq = DistSq;
						Anchor.ForwardAxis = C.ForwardAxis;
					}
				}
				if (Anchor.ForwardAxis.IsNearlyZero())
				{
					Anchor.ForwardAxis = FVector::ForwardVector;
				}
				Runtime.Lights.Add(Anchor);
			}
		};
		CollectLights(BaseLightEntries);
		CollectLights(CourtyardLightEntries);
	}

	// Reset to rest positions before starting fresh flight.
	for (const FMovingSwitchCompAnchor& C : Runtime.Comps)
	{
		if (C.Comp)
		{
			C.Comp->SetWorldLocation(C.BaseLocation);
		}
	}
	for (const FMovingSwitchLightAnchor& L : Runtime.Lights)
	{
		if (L.Light)
		{
			L.Light->SetWorldLocation(L.BaseLocation);
		}
	}
	Runtime.ElapsedSec = 0.f;
	Runtime.bActive = true;
}

void AOutpostScene::ResetMovingSwitchEffect(FName SwitchName, bool bHideSwitch)
{
	if (FMovingSwitchRuntimeState* Runtime = MovingSwitchStates.Find(SwitchName))
	{
		Runtime->bActive = false;
		Runtime->ElapsedSec = 0.f;
		for (const FMovingSwitchCompAnchor& C : Runtime->Comps)
		{
			if (C.Comp)
			{
				C.Comp->SetWorldLocation(C.BaseLocation);
			}
		}
		for (const FMovingSwitchLightAnchor& L : Runtime->Lights)
		{
			if (L.Light)
			{
				L.Light->SetWorldLocation(L.BaseLocation);
			}
		}
	}
	if (bHideSwitch)
	{
		ApplySwitchState(SwitchName, false);
	}
}

void AOutpostScene::UpdateMovingSwitchEffects(float DeltaSeconds)
{
	if (MovingSwitchStates.IsEmpty() || DeltaSeconds <= 0.f)
	{
		return;
	}
	TArray<FName> FinishedSwitches;
	for (TPair<FName, FMovingSwitchRuntimeState>& Pair : MovingSwitchStates)
	{
		FMovingSwitchRuntimeState& Runtime = Pair.Value;
		if (!Runtime.bActive)
		{
			continue;
		}
		Runtime.ElapsedSec += DeltaSeconds;
		if (Runtime.ElapsedSec >= Runtime.DurationSec)
		{
			FinishedSwitches.Add(Pair.Key);
			continue;
		}
		const float DistCm = Runtime.SpeedCmS * Runtime.ElapsedSec;
		for (const FMovingSwitchCompAnchor& C : Runtime.Comps)
		{
			if (C.Comp)
			{
				C.Comp->SetWorldLocation(C.BaseLocation + C.ForwardAxis * DistCm);
			}
		}
		for (const FMovingSwitchLightAnchor& L : Runtime.Lights)
		{
			if (L.Light)
			{
				L.Light->SetWorldLocation(L.BaseLocation + L.ForwardAxis * DistCm);
			}
		}
	}
	for (FName Sw : FinishedSwitches)
	{
		ResetMovingSwitchEffect(Sw, true);
	}
}

void AOutpostScene::RebuildCoreSmokeEffects()
{
	for (UStaticMeshComponent* Comp : CoreSmokeComponents)
	{
		if (Comp)
		{
			Comp->DestroyComponent();
		}
	}
	CoreSmokeComponents.Reset();
	SmokePlumes.Reset();

	if (CoreConfig.SmokeEffects.IsEmpty())
	{
		return;
	}
	const bool bDedicated = IsDedicatedServerMode();
	UStaticMesh* SphereMesh = bDedicated ? nullptr : LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	constexpr int32 PuffsPerPlume = 8;
	for (const FOutpostCoreSmokeEffectDef& Def : CoreConfig.SmokeEffects)
	{
		FSmokePlumeEntry Entry;
		Entry.Def = Def;
		if (!bDedicated && SphereMesh && RootComponent)
		{
			Entry.Puffs.Reserve(PuffsPerPlume);
			for (int32 i = 0; i < PuffsPerPlume; ++i)
			{
				UStaticMeshComponent* Puff = NewObject<UStaticMeshComponent>(this);
				Puff->SetStaticMesh(SphereMesh);
				Puff->SetMobility(EComponentMobility::Movable);
				Puff->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Puff->SetGenerateOverlapEvents(false);
				Puff->SetCastShadow(false);
				Puff->SetupAttachment(RootComponent);
				Puff->RegisterComponent();
				CoreSmokeComponents.Add(Puff);
				Entry.Puffs.Add(Puff);
			}
		}
		SmokePlumes.Add(MoveTemp(Entry));
	}
	UpdateCoreSmokeEffects(0.f);
}

void AOutpostScene::UpdateCoreSmokeEffects(float DeltaSeconds)
{
	if (SmokePlumes.IsEmpty())
	{
		return;
	}
	const bool bShow = !IsDedicatedServerMode() && bRealVisualsActive;
	constexpr float CycleDurationSec = 14.f;
	for (FSmokePlumeEntry& Plume : SmokePlumes)
	{
		Plume.ElapsedSec = FMath::Fmod(Plume.ElapsedSec + FMath::Max(0.f, DeltaSeconds), CycleDurationSec);
		const int32 N = Plume.Puffs.Num();
		if (N <= 0)
		{
			continue;
		}
		const FVector Delta = Plume.Def.TopCm - Plume.Def.BaseCm;
		for (int32 i = 0; i < N; ++i)
		{
			UStaticMeshComponent* Puff = Plume.Puffs[i];
			if (!Puff)
			{
				continue;
			}
			Puff->SetVisibility(bShow);
			if (!bShow)
			{
				continue;
			}
			const float T = FMath::Frac((Plume.ElapsedSec / CycleDurationSec) + (static_cast<float>(i) / static_cast<float>(N)));
			const float DriftX = FMath::Sin(T * PI * 2.f + static_cast<float>(i)) * Plume.Def.RadiusCm * (0.25f + 1.1f * T);
			const float DriftY = FMath::Cos(T * PI * 1.5f + static_cast<float>(i)) * Plume.Def.RadiusCm * (0.20f + 0.9f * T);
			const FVector Pos = Plume.Def.BaseCm + Delta * T + FVector(DriftX, DriftY, 0.f);
			const float RadiusScale = (Plume.Def.RadiusCm * (0.75f + 1.85f * T)) / 50.f; // BasicShapes/Sphere radius = 50 cm
			Puff->SetWorldLocation(Pos);
			Puff->SetWorldScale3D(FVector(RadiusScale, RadiusScale, RadiusScale * 0.72f));
		}
	}
}

void AOutpostScene::ApplyCoreStateImmediate(const TArray<FName>& CompletedEvents, EOutpostCourtyardState CourtyardState)
{
	SetCourtyardState(CourtyardState);
	ApplyCorePhaseForCourtyardState(CourtyardState);
	for (FName Ev : CompletedEvents)
	{
		ApplyCoreEvent(Ev, true);
	}
	UpdateSceneLightStates();
	RefreshArticulationUnlocks();
	UpdateCoreArticulations(0.f);
}

void AOutpostScene::BindCoreQuestStateListener()
{
	if (BoundCoreQuestState.IsValid() && CoreQuestEventHandle.IsValid())
	{
		return;
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	AOutpostQuestState* QuestState = AOutpostQuestState::Find(World);
	if (!QuestState)
	{
		return;
	}
	BoundCoreQuestState = QuestState;
	CoreQuestEventHandle = QuestState->OnCoreWorldEvent().AddWeakLambda(this, [this](FName EventName, bool bInstant)
	{
		ApplyCoreEvent(EventName, bInstant);
	});
	CoreQuestEventResetHandle = QuestState->OnCoreWorldEventReset().AddWeakLambda(this, [this](FName EventName)
	{
		if (CoreConfig.TimedTrackEvents.Contains(EventName))
		{
			ResetTimedTrackEvent(EventName);
		}
		else
		{
			AppliedCoreEvents.Remove(EventName);
		}
	});
	// Replay any already-applied core events immediately without replaying animations (save load / late join).
	for (const FName Ev : QuestState->GetAppliedCoreEvents())
	{
		if (!AppliedCoreEvents.Contains(Ev))
		{
			ApplyCoreEvent(Ev, true);
		}
	}
}

void AOutpostScene::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AOutpostQuestState* QuestState = BoundCoreQuestState.Get())
	{
		if (CoreQuestEventHandle.IsValid())
		{
			QuestState->OnCoreWorldEvent().Remove(CoreQuestEventHandle);
		}
		if (CoreQuestEventResetHandle.IsValid())
		{
			QuestState->OnCoreWorldEventReset().Remove(CoreQuestEventResetHandle);
		}
	}
	CoreQuestEventHandle.Reset();
	CoreQuestEventResetHandle.Reset();
	BoundCoreQuestState.Reset();
	Super::EndPlay(EndPlayReason);
}

void AOutpostScene::BindCoreArticulations(const TMap<int32, UStaticMeshComponent*>& SpawnedByIndex)
{
	Articulations.Reset();
	for (const FOutpostCoreArticulationDef& Def : CoreConfig.Articulations)
	{
		UStaticMeshComponent* YawComp = SpawnedByIndex.FindRef(Def.YawIndex);
		UStaticMeshComponent* PitchComp = SpawnedByIndex.FindRef(Def.PitchIndex);
		if (!YawComp && !PitchComp)
		{
			continue;
		}
		FArticulationRuntimeEntry Entry;
		Entry.Def = Def;
		Entry.YawMesh = YawComp;
		Entry.PitchMesh = PitchComp;
		Entry.BaseYawLocalQuat = YawComp ? YawComp->GetRelativeRotation().Quaternion() : FQuat::Identity;
		Entry.BasePitchLocalQuat = PitchComp ? PitchComp->GetRelativeRotation().Quaternion() : FQuat::Identity;
		Articulations.Add(Entry);
	}
	RefreshArticulationUnlocks();
	RebuildCoreSmokeEffects();
}

void AOutpostScene::RefreshArticulationUnlocks()
{
	for (FArticulationRuntimeEntry& Entry : Articulations)
	{
		if (Entry.Def.Unlock.IsNone())
		{
			Entry.bUnlocked = true;
			continue;
		}
		const bool bEventApplied = AppliedCoreEvents.Contains(Entry.Def.Unlock);
		const bool* SwPtr = SwitchVisibilityState.Find(Entry.Def.Unlock);
		const bool bSwitchOn = SwPtr && *SwPtr;
		Entry.bUnlocked = bEventApplied || bSwitchOn;
	}
}

bool AOutpostScene::IsArticulationUnlocked(FName Station) const
{
	for (const FArticulationRuntimeEntry& Entry : Articulations)
	{
		if (Entry.Def.Station == Station)
		{
			return Entry.bUnlocked;
		}
	}
	return false;
}

bool AOutpostScene::SetArticulationAngles(FName Station, float YawDeg, float PitchDeg, bool bImmediate)
{
	for (FArticulationRuntimeEntry& Entry : Articulations)
	{
		if (Entry.Def.Station != Station)
		{
			continue;
		}
		if (!Entry.bUnlocked)
		{
			return false;
		}
		Entry.TargetYawDeg = FMath::Clamp(YawDeg, static_cast<float>(Entry.Def.YawLimitsDeg.X), static_cast<float>(Entry.Def.YawLimitsDeg.Y));
		Entry.TargetPitchDeg = FMath::Clamp(PitchDeg, static_cast<float>(Entry.Def.PitchLimitsDeg.X), static_cast<float>(Entry.Def.PitchLimitsDeg.Y));
		if (bImmediate)
		{
			Entry.CurrentYawDeg = Entry.TargetYawDeg;
			Entry.CurrentPitchDeg = Entry.TargetPitchDeg;
			if (Entry.YawMesh)
			{
				const FQuat DeltaYaw(FVector::UpVector, FMath::DegreesToRadians(Entry.CurrentYawDeg));
				Entry.YawMesh->SetRelativeRotation(Entry.BaseYawLocalQuat * DeltaYaw);
			}
			if (Entry.PitchMesh)
			{
				const FQuat DeltaPitch = FRotator(Entry.CurrentPitchDeg, 0.f, 0.f).Quaternion();
				Entry.PitchMesh->SetRelativeRotation(Entry.BasePitchLocalQuat * DeltaPitch);
			}
		}
		return true;
	}
	return false;
}

void AOutpostScene::UpdateCoreArticulations(float DeltaSeconds)
{
	if (Articulations.IsEmpty())
	{
		return;
	}
	const float MaxStep = FMath::Max(0.f, DeltaSeconds) * 90.f;
	for (FArticulationRuntimeEntry& Entry : Articulations)
	{
		if (!Entry.bUnlocked)
		{
			continue;
		}
		const float NewYaw = MaxStep > 0.f ? FMath::FInterpConstantTo(Entry.CurrentYawDeg, Entry.TargetYawDeg, DeltaSeconds, 90.f) : Entry.CurrentYawDeg;
		const float NewPitch = MaxStep > 0.f ? FMath::FInterpConstantTo(Entry.CurrentPitchDeg, Entry.TargetPitchDeg, DeltaSeconds, 60.f) : Entry.CurrentPitchDeg;
		if (!FMath::IsNearlyEqual(NewYaw, Entry.CurrentYawDeg) || MaxStep == 0.f)
		{
			Entry.CurrentYawDeg = NewYaw;
			if (Entry.YawMesh)
			{
				const FQuat DeltaYaw(FVector::UpVector, FMath::DegreesToRadians(Entry.CurrentYawDeg));
				Entry.YawMesh->SetRelativeRotation(Entry.BaseYawLocalQuat * DeltaYaw);
			}
		}
		if (!FMath::IsNearlyEqual(NewPitch, Entry.CurrentPitchDeg) || MaxStep == 0.f)
		{
			Entry.CurrentPitchDeg = NewPitch;
			if (Entry.PitchMesh)
			{
				const FQuat DeltaPitch = FRotator(Entry.CurrentPitchDeg, 0.f, 0.f).Quaternion();
				Entry.PitchMesh->SetRelativeRotation(Entry.BasePitchLocalQuat * DeltaPitch);
			}
		}
	}
}

void AOutpostScene::SetCoreOscillationActive(bool bActive)
{
	if (bCoreOscillationActive == bActive)
	{
		return;
	}
	bCoreOscillationActive = bActive;
	if (!bCoreOscillationActive && CVarCoreOscillation.GetValueOnGameThread() == 0)
	{
		for (const FOscillatingPartEntry& Entry : OscillatingParts)
		{
			if (Entry.Mesh)
			{
				Entry.Mesh->SetRelativeRotation(Entry.BaseLocalQuat);
			}
		}
	}
}

void AOutpostScene::UpdateOscillatingParts()
{
	if (IsDedicatedServerMode() || !bRealVisualsActive || OscillatingParts.IsEmpty())
	{
		return;
	}
	const bool bActive = bCoreOscillationActive || (CVarCoreOscillation.GetValueOnGameThread() != 0);
	if (!bActive)
	{
		return;
	}
	const UWorld* World = GetWorld();
	const double TimeSec = World ? World->GetTimeSeconds() : 0.0;
	for (const FOscillatingPartEntry& Entry : OscillatingParts)
	{
		if (!Entry.Mesh || !Entry.Mesh->IsVisible())
		{
			continue;
		}
		const float RollDeg = OutpostSceneRules::ComputeOscillateRollDegrees(TimeSec, Entry.AmplitudeDeg, Entry.PhaseRad);
		const FQuat RollQuat = FRotator(0.f, 0.f, RollDeg).Quaternion();
		Entry.Mesh->SetRelativeRotation(Entry.BaseLocalQuat * RollQuat);
	}
}

void AOutpostScene::RegisterCoreSetupForTests(
	const FOutpostCoreConfig& InConfig,
	const FOutpostSceneFile& File,
	const TMap<int32, UStaticMeshComponent*>& SpawnedComps)
{
	CoreConfig = InConfig;
	for (int32 Idx = 0; Idx < File.Instances.Num(); ++Idx)
	{
		UStaticMeshComponent* Comp = SpawnedComps.FindRef(Idx);
		if (!Comp) { continue; }
		const FOutpostSceneInstance& Inst = File.Instances[Idx];
		if (Inst.ParentIndex != INDEX_NONE)
		{
			if (UStaticMeshComponent* Parent = SpawnedComps.FindRef(Inst.ParentIndex))
			{
				Comp->AttachToComponent(Parent, FAttachmentTransformRules::KeepWorldTransform);
			}
		}
		FSingleComponentEntry SE;
		SE.Mesh = Comp;
		SE.Zone = Inst.Zone;
		SE.SwitchName = Inst.SwitchName;
		SE.bUseCollision = Inst.bUseUCX;
		SE.bLogicalVisible = !(Inst.bHasHiddenField && Inst.bHidden);
		SE.bInitialLogicalVisible = SE.bLogicalVisible;
		Comp->SetVisibility(SE.bLogicalVisible);
		Comp->SetCollisionEnabled((SE.bLogicalVisible && SE.bUseCollision) ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		BaseSingleEntries.Add(SE);

		if (Inst.OscillateRollDeg > 0.f)
		{
			FOscillatingPartEntry Osc;
			Osc.Mesh = Comp;
			Osc.BaseLocalQuat = Comp->GetRelativeRotation().Quaternion();
			Osc.AmplitudeDeg = Inst.OscillateRollDeg;
			Osc.PhaseRad = OutpostSceneRules::ComputeCandlePhaseRad(Comp->GetComponentLocation());
			Osc.SwitchName = Inst.SwitchName;
			OscillatingParts.Add(Osc);
		}
	}
	BindCoreArticulations(SpawnedComps);
	SpawnSectionLights(File, FTransform::Identity, SpawnedComps, BaseLights, BaseLightEntries);
}

AOutpostScene* AOutpostScene::FindScene(UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AOutpostScene> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

bool AOutpostScene::SetCourtyardStateOnServer(UWorld* World, EOutpostCourtyardState NewState)
{
	AOutpostGameState* GS = World ? World->GetGameState<AOutpostGameState>() : nullptr;
	if (!GS || !GS->HasAuthority())
	{
		return false;
	}
	GS->SetCourtyardState(NewState);
	return true;
}

EOutpostCourtyardState AOutpostScene::GetCourtyardState(const UWorld* World)
{
	const AOutpostGameState* GS = World ? World->GetGameState<AOutpostGameState>() : nullptr;
	return GS ? GS->GetCourtyardState() : EOutpostCourtyardState::Ruine;
}

bool AOutpostScene::SetSceneSwitchOnServer(UWorld* World, FName SwitchName, bool bVisible)
{
	AOutpostGameState* GS = World ? World->GetGameState<AOutpostGameState>() : nullptr;
	if (!GS || !GS->HasAuthority() || SwitchName.IsNone())
	{
		return false;
	}
	GS->SetSceneSwitch(SwitchName, bVisible);
	return true;
}

bool AOutpostScene::IsSceneSwitchActive(const UWorld* World, FName SwitchName)
{
	const AOutpostGameState* GS = World ? World->GetGameState<AOutpostGameState>() : nullptr;
	if (!GS || SwitchName.IsNone())
	{
		return false;
	}
	for (const FOutpostSceneSwitchState& Entry : GS->GetSwitchOverrides())
	{
		if (Entry.SwitchName == SwitchName)
		{
			return Entry.bVisible;
		}
	}
	return false;
}

void AOutpostScene::NotifyGateStateChanged(UWorld* World, FName GateId, bool bOpen)
{
	if (!World || GateId.IsNone())
	{
		return;
	}
	for (TActorIterator<AOutpostScene> It(World); It; ++It)
	{
		if (AOutpostScene* Scene = *It)
		{
			Scene->SyncGateVisual(GateId, bOpen);
		}
	}
}

void AOutpostScene::UpdateOrbitingParts()
{
	if (CourtyardRotatingParts.IsEmpty())
	{
		return;
	}
	const UWorld* World = GetWorld();
	const AGameStateBase* GS = World ? World->GetGameState() : nullptr;
	const double ServerTime = GS ? GS->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);

	for (const FRotatingPartEntry& Entry : CourtyardRotatingParts)
	{
		if (!Entry.Mesh)
		{
			continue;
		}
		const float AngleDeg = OutpostSceneRules::ComputeOrbitAngleDegrees(ServerTime, Entry.DegreesPerSecond);
		const FQuat Spin(FVector::UpVector, FMath::DegreesToRadians(AngleDeg));
		Entry.Mesh->SetWorldRotation(Entry.BaseQuat * Spin);
	}
}

void AOutpostScene::UpdateDynamicLods(float DeltaSeconds)
{
	if (IsDedicatedServerMode() || !bRealVisualsActive)
	{
		return;
	}
	LodUpdateAccumulator += DeltaSeconds;
	if (LodUpdateAccumulator < 0.25f)
	{
		return;
	}
	LodUpdateAccumulator = 0.f;

	const UWorld* World = GetWorld();
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (!PC)
	{
		return;
	}
	FVector ViewLoc = FVector::ZeroVector;
	FRotator ViewRot = FRotator::ZeroRotator;
	PC->GetPlayerViewPoint(ViewLoc, ViewRot);

	// 1. Exclusive near/far switching for modular fallback plants using OutpostSceneRules::ComputeEffectiveLod.
	for (FPlantLodEntry& Plant : ModularPlantLods)
	{
		const bool bZoneFallback = !Plant.Zone.IsNone() && ZonesWithMissingMeshes.Contains(Plant.Zone);
		if (bZoneFallback)
		{
			continue;
		}
		const float DistCm = static_cast<float>(FVector::Dist(ViewLoc, Plant.WorldPos));
		const int32 FarLodIndex = FMath::Max(1, Plant.LodDistances.Num());
		const int32 EffLod = OutpostSceneRules::ComputeEffectiveLod(DistCm, Plant.LodDistances, Plant.MinLOD, FarLodIndex);
		const bool bWantFar = Plant.FarVisual != nullptr && EffLod >= FarLodIndex;

		if (!Plant.bHasInitializedLod || Plant.bShowingFar != bWantFar)
		{
			Plant.bHasInitializedLod = true;
			Plant.bShowingFar = bWantFar;
			for (UStaticMeshComponent* NearComp : Plant.NearVisuals)
			{
				if (NearComp)
				{
					NearComp->SetVisibility(!bWantFar);
				}
			}
			if (Plant.FarVisual)
			{
				Plant.FarVisual->SetVisibility(bWantFar);
			}
		}
		if (!bWantFar)
		{
			const int32 ForcedLodModel = FMath::Clamp(EffLod, 0, 2) + 1;
			for (UStaticMeshComponent* NearComp : Plant.NearVisuals)
			{
				if (NearComp && NearComp->ForcedLodModel != ForcedLodModel)
				{
					NearComp->SetForcedLodModel(ForcedLodModel);
				}
			}
		}
	}

	// 2. Apply lodDistanceCm thresholds to single-component world meshes that define them.
	auto ApplySingleLods = [&ViewLoc](TArray<FSingleComponentEntry>& Entries)
	{
		for (FSingleComponentEntry& Entry : Entries)
		{
			if (!Entry.Mesh || Entry.LodDistances.IsEmpty())
			{
				continue;
			}
			const float DistCm = static_cast<float>(FVector::Dist(ViewLoc, Entry.Mesh->GetComponentLocation()));
			const int32 EffLod = OutpostSceneRules::ComputeEffectiveLod(DistCm, Entry.LodDistances, Entry.MinLOD, 2);
			const int32 ForcedLodModel = EffLod + 1;
			if (Entry.LastForcedLod != ForcedLodModel)
			{
				Entry.LastForcedLod = ForcedLodModel;
				Entry.Mesh->SetForcedLodModel(ForcedLodModel);
			}
		}
	};
	ApplySingleLods(BaseSingleEntries);
	ApplySingleLods(CourtyardSingleEntries);
}

void AOutpostScene::BuildKernFogBands(const TArray<FOutpostFogBandDef>& Bands)
{
	if (IsDedicatedServerMode() || bKernFogLoaded || Bands.IsEmpty())
	{
		return;
	}
	bKernFogLoaded = true;
	const bool bShowReal = bRealVisualsActive;
	const bool bEnabled = CVarKernFogEnabled.GetValueOnGameThread() != 0;
	const float DensityScale = FMath::Max(0.f, CVarKernFogDensityScale.GetValueOnGameThread());
	const float BaseVolRadius = FMath::Max(1.f, ULocalFogVolumeComponent::GetBaseVolumeSize());

	for (const FOutpostFogBandDef& Band : Bands)
	{
		ULocalFogVolumeComponent* FogComp = NewObject<ULocalFogVolumeComponent>(this);
		FogComp->SetMobility(EComponentMobility::Movable);
		FogComp->SetupAttachment(RootComponent);
		FogComp->SetWorldLocation(Band.PosCm);
		FogComp->SetWorldScale3D(Band.RadiusCm / BaseVolRadius);
		FogComp->SetFogAlbedo(Band.ColorLinear);
		FogComp->SetFogEmissive(FLinearColor::Black);
		FogComp->SetHeightFogExtinction(0.0f);
		FogComp->SetRadialFogExtinction(Band.PeakOpacity * DensityScale);
		FogComp->SetVisibility(bShowReal && bEnabled);
		FogComp->RegisterComponent();

		KernFogComponents.Add(FogComp);
		FKernFogEntry Entry;
		Entry.Fog = FogComp;
		Entry.BasePeakOpacity = Band.PeakOpacity;
		KernFogEntries.Add(Entry);
	}
	LastKernFogEnabledCVar = bEnabled ? 1 : 0;
	LastKernFogDensityScaleCVar = DensityScale;
	UE_LOG(LogTemp, Display, TEXT("outpost scene: spawned %d local mist bands from Nebel.json"), KernFogEntries.Num());
}

void AOutpostScene::BuildKernFogBandsForTests(const TArray<FOutpostFogBandDef>& Bands)
{
	BuildKernFogBands(Bands);
}

void AOutpostScene::UpdateKernFogBands()
{
	const bool bEnabled = CVarKernFogEnabled.GetValueOnGameThread() != 0;
	float DegradeFogMultiplier = 1.0f;
	if (ActiveKernDegradeStage == EOutpostKernDegradeStage::DropAttachmentsAndTrimFog)
	{
		DegradeFogMultiplier = 0.5f;
	}
	else if (static_cast<uint8>(ActiveKernDegradeStage) >= static_cast<uint8>(EOutpostKernDegradeStage::ShortenFarSilhouettes))
	{
		DegradeFogMultiplier = 0.0f;
	}
	const float DensityScale = FMath::Max(0.f, CVarKernFogDensityScale.GetValueOnGameThread()) * DegradeFogMultiplier;
	const bool bVis = !IsDedicatedServerMode() && bRealVisualsActive && bEnabled && DensityScale > 0.001f;

	LastKernFogEnabledCVar = bEnabled ? 1 : 0;
	LastKernFogDensityScaleCVar = CVarKernFogDensityScale.GetValueOnGameThread();

	for (const FKernFogEntry& Entry : KernFogEntries)
	{
		if (!Entry.Fog)
		{
			continue;
		}
		Entry.Fog->SetRadialFogExtinction(Entry.BasePeakOpacity * DensityScale);
		Entry.Fog->SetVisibility(bVis);
	}
}

int32 AOutpostScene::ResolveEffectiveKernQualityTier() const
{
	const int32 OverrideTier = CVarKernQualityTier.GetValueOnGameThread();
	if (OverrideTier >= 0)
	{
		return FMath::Clamp(OverrideTier, 0, 2);
	}
	if (const UOutpostQualitySubsystem* Quality = UOutpostQualitySubsystem::Get(this))
	{
		return OutpostSceneRules::MapOutpostQualityTierToKernTier(Quality->GetActiveTierIndex());
	}
	return 1;
}

void AOutpostScene::UpdateKernDegradeStage(float DeltaSeconds)
{
	const int32 ForcedDegrade = CVarKernDegradeStage.GetValueOnGameThread();
	if (ForcedDegrade >= 0)
	{
		ActiveKernDegradeStage = static_cast<EOutpostKernDegradeStage>(
			FMath::Clamp(ForcedDegrade, 0, static_cast<int32>(EOutpostKernDegradeStage::TightenTreeLods)));
		return;
	}
	if (const UOutpostQualitySubsystem* Quality = UOutpostQualitySubsystem::Get(this))
	{
		const FOutpostPerfSummary Perf = Quality->GetCurrentPerfSummary();
		const float TargetMs = Quality->GetConfig().AutoScale.DefaultTargetFrameMs;
		ActiveKernDegradeStage = OutpostSceneRules::StepKernDegradeStage(
			ActiveKernDegradeStage,
			DeltaSeconds,
			Perf.AvgFrameMs,
			TargetMs,
			Quality->IsAutoScaleReduced(),
			KernDegradeOverBudgetSeconds,
			KernDegradeUnderBudgetSeconds);
	}
}

void AOutpostScene::QueueKernForestEvaluation(
	const FVector& ViewLoc,
	int32 QualityTier,
	EOutpostKernDegradeStage DegradeStage,
	bool bFlushAll)
{
	TArray<FOutpostKernEvaluatedInstance> Evaluated;
	Evaluated.Reserve(4096);
	FOutpostKernEvalStats Stats;
	OutpostSceneRules::EvaluateKernTreesWithDegrade(KernTreesData, ViewLoc, DegradeStage, Evaluated, &Stats);
	OutpostSceneRules::EvaluateKernPatchesSpatial(KernPatchesData, KernPatchesGrid, ViewLoc, QualityTier, DegradeStage, Evaluated, &Stats);
	OutpostSceneRules::EvaluateKernVergeSpatial(KernVergeData, KernVergeGrid, ViewLoc, QualityTier, DegradeStage, Evaluated, &Stats);
	OutpostSceneRules::EvaluateKernShrubsSpatial(KernShrubData, KernShrubGrid, ViewLoc, QualityTier, DegradeStage, Evaluated, &Stats, &KernShrubMeshMaxLodMap);
	LastKernEvalStats = Stats;

	struct FBucketBuild
	{
		TArray<FTransform> Transforms;
		uint8 Priority = 2;
	};
	TMap<FKernHismKey, FBucketBuild> Buckets;
	for (const FOutpostKernEvaluatedInstance& Ev : Evaluated)
	{
		if (Ev.Mesh.IsNone())
		{
			continue;
		}
		FKernHismKey Key;
		Key.Mesh = Ev.Mesh;
		Key.MinLOD = Ev.MinLOD;
		Key.bCastShadow = Ev.bCastShadow;
		FBucketBuild& Build = Buckets.FindOrAdd(Key);
		Build.Transforms.Add(Ev.Transform);
		Build.Priority = FMath::Min(Build.Priority, Ev.Priority);
	}

	PendingKernBucketUpdates.Reset();

	// Queue clears for previously populated HISMs whose bucket is now empty.
	for (const TPair<FKernHismKey, TObjectPtr<UHierarchicalInstancedStaticMeshComponent>>& Pair : KernDynamicHisms)
	{
		const uint64* PrevHash = KernDynamicBucketHashes.Find(Pair.Key);
		if (!Buckets.Contains(Pair.Key) && (!PrevHash || *PrevHash != 0))
		{
			FKernPendingBucketUpdate Upd;
			Upd.Key = Pair.Key;
			Upd.Hash = 0;
			Upd.Priority = 3;
			Upd.bClearOnly = true;
			PendingKernBucketUpdates.Add(MoveTemp(Upd));
		}
	}

	// Queue updates ONLY for buckets whose transform hash actually changed!
	for (TPair<FKernHismKey, FBucketBuild>& Pair : Buckets)
	{
		const FKernHismKey& Key = Pair.Key;
		TArray<FTransform>& Transforms = Pair.Value.Transforms;
		if (Transforms.IsEmpty())
		{
			continue;
		}
		const uint64 NewHash = OutpostSceneRules::ComputeKernBucketHash(Transforms);
		const uint64* PrevHash = KernDynamicBucketHashes.Find(Key);
		if (PrevHash && *PrevHash == NewHash && KernDynamicHisms.Contains(Key))
		{
			continue;
		}
		FKernPendingBucketUpdate Upd;
		Upd.Key = Key;
		Upd.Transforms = MoveTemp(Transforms);
		Upd.Hash = NewHash;
		Upd.Priority = Pair.Value.Priority;
		Upd.bClearOnly = false;
		PendingKernBucketUpdates.Add(MoveTemp(Upd));
	}

	// Trees first (0), near patches second (1), far islands third (2), clears last (3).
	Algo::Sort(PendingKernBucketUpdates, [](const FKernPendingBucketUpdate& A, const FKernPendingBucketUpdate& B)
	{
		return A.Priority < B.Priority;
	});

	FlushPendingKernBucketUpdates(bFlushAll);
}

void AOutpostScene::FlushPendingKernBucketUpdates(bool bFlushAll)
{
	if (PendingKernBucketUpdates.IsEmpty())
	{
		return;
	}
	const bool bShowReal = bRealVisualsActive;
	const int32 MaxBuckets = bFlushAll ? PendingKernBucketUpdates.Num() : FMath::Max(1, CVarKernMaxBucketUpdatesPerFrame.GetValueOnGameThread());
	const int32 MaxInstances = bFlushAll ? MAX_int32 : FMath::Max(256, CVarKernMaxInstancesPerFrame.GetValueOnGameThread());

	int32 ProcessedBuckets = 0;
	int32 ProcessedInstances = 0;
	int32 ConsumeIndex = 0;

	while (ConsumeIndex < PendingKernBucketUpdates.Num())
	{
		if (!bFlushAll && ProcessedBuckets > 0 && (ProcessedBuckets >= MaxBuckets || ProcessedInstances >= MaxInstances))
		{
			break;
		}

		const FKernPendingBucketUpdate& Upd = PendingKernBucketUpdates[ConsumeIndex];
		if (Upd.bClearOnly)
		{
			if (TObjectPtr<UHierarchicalInstancedStaticMeshComponent>* ExistingPtr = KernDynamicHisms.Find(Upd.Key))
			{
				if (UHierarchicalInstancedStaticMeshComponent* Hism = ExistingPtr->Get())
				{
					if (Hism->GetInstanceCount() > 0)
					{
						Hism->ClearInstances();
					}
					Hism->SetVisibility(false);
				}
			}
			KernDynamicBucketHashes.Add(Upd.Key, 0);
		}
		else
		{
			TObjectPtr<UHierarchicalInstancedStaticMeshComponent>* ExistingPtr = KernDynamicHisms.Find(Upd.Key);
			UHierarchicalInstancedStaticMeshComponent* Hism = ExistingPtr ? ExistingPtr->Get() : nullptr;
			if (!Hism)
			{
				if (UStaticMesh* Mesh = LoadMeshCached(Upd.Key.Mesh))
				{
					Hism = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
					Hism->SetStaticMesh(Mesh);
					Hism->SetMobility(EComponentMobility::Static);
					Hism->SetupAttachment(RootComponent);
					Hism->SetCollisionProfileName(TEXT("NoCollision"));
					Hism->SetCanEverAffectNavigation(false);
					Hism->SetCastShadow(Upd.Key.bCastShadow);
					const int32 ClampedMinLod = FMath::Clamp(Upd.Key.MinLOD, 0, FMath::Max(0, Mesh->GetNumLODs() - 1));
					if (ClampedMinLod > 0)
					{
						Hism->bOverrideMinLOD = true;
						Hism->MinLOD = ClampedMinLod;
					}
					Hism->SetVisibility(bShowReal);
					Hism->RegisterComponent();
					KernDynamicHismComponents.Add(Hism);
					KernDynamicHisms.Add(Upd.Key, Hism);
				}
			}
			if (Hism)
			{
				Hism->ClearInstances();
				Hism->AddInstances(Upd.Transforms, false, true, false);
				Hism->SetVisibility(bShowReal);
			}
			KernDynamicBucketHashes.Add(Upd.Key, Upd.Hash);
			ProcessedInstances += Upd.Transforms.Num();
		}

		ProcessedBuckets++;
		ConsumeIndex++;
	}

	if (ConsumeIndex > 0)
	{
		PendingKernBucketUpdates.RemoveAt(0, ConsumeIndex);
	}
}

void AOutpostScene::SetKernForestForTests(const FOutpostKernTreesFile& InTrees, const FOutpostKernPatchesFile& InPatches)
{
	KernTreesData = InTrees;
	KernPatchesData = InPatches;
	KernPatchesGrid.BuildFrom(KernPatchesData, 4000.f);
	bKernForestDynamicActive = true;
	bKernForestDirty = true;
	KernDynamicBucketHashes.Reset();
	PendingKernBucketUpdates.Reset();
}

void AOutpostScene::StepKernForestUpdateForTests(const FVector& CameraPosCm, int32 QualityTier, bool bFlushAll)
{
	if (!bKernForestDynamicActive)
	{
		return;
	}
	LastKernCameraPos = CameraPosCm;
	LastKernQualityTier = FMath::Clamp(QualityTier, 0, 2);
	bKernForestDirty = false;
	QueueKernForestEvaluation(CameraPosCm, LastKernQualityTier, ActiveKernDegradeStage, bFlushAll);
}

void AOutpostScene::FlushKernPendingUpdatesForTests(bool bFlushAll)
{
	FlushPendingKernBucketUpdates(bFlushAll);
}

void AOutpostScene::UpdateDynamicKernForest(float DeltaSeconds, bool bForceUpdate)
{
	if ((!bKernForestDynamicActive && KernVergeData.Tufts.IsEmpty() && KernShrubData.Tufts.IsEmpty()) || IsDedicatedServerMode())
	{
		return;
	}

	// Keep draining staggered HISM updates every frame so walking smoothly applies buckets without spikes.
	if (!PendingKernBucketUpdates.IsEmpty() && !bForceUpdate)
	{
		FlushPendingKernBucketUpdates(false);
	}

	UpdateKernDegradeStage(DeltaSeconds);
	if (ActiveKernDegradeStage != LastAppliedKernDegradeStage)
	{
		LastAppliedKernDegradeStage = ActiveKernDegradeStage;
		bKernForestDirty = true;
		UpdateKernFogBands();
	}

	const int32 QualityTier = ResolveEffectiveKernQualityTier();
	const bool bTierChanged = QualityTier != LastKernQualityTier;

	KernForestUpdateAccumulator += DeltaSeconds;
	if (!bForceUpdate && !bKernForestDirty && !bTierChanged && KernForestUpdateAccumulator < 0.25f)
	{
		return;
	}

	FVector ViewLoc = FVector::ZeroVector;
	if (const UWorld* World = GetWorld())
	{
		if (const APlayerController* PC = World->GetFirstPlayerController())
		{
			FRotator ViewRot = FRotator::ZeroRotator;
			PC->GetPlayerViewPoint(ViewLoc, ViewRot);
		}
	}

	const double MoveDistSq = FVector::DistSquared(ViewLoc, LastKernCameraPos);
	const bool bCameraMoved = MoveDistSq >= (250.0 * 250.0);
	const bool bTeleported = MoveDistSq >= (10000.0 * 10000.0);
	if (!bForceUpdate && !bKernForestDirty && !bTierChanged && !bCameraMoved)
	{
		KernForestUpdateAccumulator = 0.f;
		return;
	}

	KernForestUpdateAccumulator = 0.f;
	bKernForestDirty = false;
	LastKernQualityTier = QualityTier;
	LastKernCameraPos = ViewLoc;

	// Flush all buckets immediately on initial load, quality switch, or big teleport; stagger across frames while walking!
	const bool bFlushAll = bForceUpdate || bTierChanged || bTeleported;
	QueueKernForestEvaluation(ViewLoc, QualityTier, ActiveKernDegradeStage, bFlushAll);
}

void AOutpostScene::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const FString CurrentMode = CVarVisualMode.GetValueOnGameThread();
	if (!CurrentMode.Equals(LastVisualModeCVar, ESearchCase::IgnoreCase))
	{
		RefreshVisualMode();
	}
	else if (!FMath::IsNearlyEqual(CVarPointLightScale.GetValueOnGameThread(), LastPointLightScaleCVar)
		|| !FMath::IsNearlyEqual(CVarLegacyLightScale.GetValueOnGameThread(), LastLegacyLightScaleCVar)
		|| !FMath::IsNearlyEqual(CVarPointLightMaxDrawScale.GetValueOnGameThread(), LastMaxDrawScaleCVar)
		|| (CVarEnablePointLights.GetValueOnGameThread() != 0 ? 1 : 0) != LastEnablePointLightsCVar
		|| (CVarEnableWallSeamLights.GetValueOnGameThread() != 0 ? 1 : 0) != LastEnableWallSeamLightsCVar)
	{
		UpdateSceneLightStates();
	}

	if ((CVarKernFogEnabled.GetValueOnGameThread() != 0 ? 1 : 0) != LastKernFogEnabledCVar
		|| !FMath::IsNearlyEqual(CVarKernFogDensityScale.GetValueOnGameThread(), LastKernFogDensityScaleCVar))
	{
		UpdateKernFogBands();
	}

	UpdateOrbitingParts();
	UpdateDynamicLods(DeltaSeconds);
	UpdateDynamicKernForest(DeltaSeconds);
	if (!BoundCoreQuestState.IsValid())
	{
		BindCoreQuestStateListener();
	}
	UpdateCandleFlicker();
	UpdateCoreArticulations(DeltaSeconds);
	UpdateOscillatingParts();
	UpdateTimedTrackEvents();
	UpdateMovingSwitchEffects(DeltaSeconds);
	UpdateCoreSmokeEffects(DeltaSeconds);
}
