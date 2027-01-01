#include "OutpostGraybox.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

static TAutoConsoleVariable<FString> CVarRoom(
	TEXT("outpost.Room"),
	FString(TEXT("graybox")),
	TEXT("Room to load on startup: graybox (default) or range (shooting room)"));

namespace
{
	const TCHAR* CubeMeshPath = TEXT("/Engine/BasicShapes/Cube.Cube");
	const TCHAR* BaseMaterialPath = TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial");

	bool ReadVector3(const TArray<TSharedPtr<FJsonValue>>& Arr, FVector& Out)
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

	bool ReadVector3Field(const FJsonObject& Obj, const TCHAR* Field, FVector& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		return Obj.TryGetArrayField(Field, Arr) && Arr && ReadVector3(*Arr, Out);
	}

	bool ReadVector3ListField(const FJsonObject& Obj, const TCHAR* Field, TArray<FVector>& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (!Obj.TryGetArrayField(Field, Arr) || !Arr)
		{
			return false;
		}
		Out.Reset(Arr->Num());
		for (const TSharedPtr<FJsonValue>& Item : *Arr)
		{
			const TArray<TSharedPtr<FJsonValue>>* VecArr = nullptr;
			FVector Point = FVector::ZeroVector;
			if (!Item.IsValid() || !Item->TryGetArray(VecArr) || !VecArr || !ReadVector3(*VecArr, Point))
			{
				return false;
			}
			Out.Add(Point);
		}
		return true;
	}

	bool ReadNameListField(const FJsonObject& Obj, const TCHAR* Field, TArray<FName>& Out)
	{
		TArray<FString> Strings;
		if (!Obj.TryGetStringArrayField(Field, Strings))
		{
			return false;
		}
		Out.Reset(Strings.Num());
		for (const FString& Value : Strings)
		{
			if (!Value.IsEmpty())
			{
				Out.Add(FName(*Value));
			}
		}
		return true;
	}

	bool IsExplicitGateName(const FString& Name)
	{
		if (Name.StartsWith(TEXT("sperre_"), ESearchCase::IgnoreCase)
			|| Name.StartsWith(TEXT("schleusentor_"), ESearchCase::IgnoreCase))
		{
			return true;
		}
		static const TCHAR* ExactNames[] = {
			TEXT("bodenplatte_porter"),
			TEXT("letzte_tuer"),
			TEXT("tuer_rueckweg"),
			TEXT("nest_letzte_eier"),
			TEXT("nest_sperre"),
			TEXT("porter_sperre"),
			TEXT("nest_einstieg"),
			TEXT("nest_ausstieg"),
		};
		for (const TCHAR* Known : ExactNames)
		{
			if (Name.Equals(Known, ESearchCase::IgnoreCase))
			{
				return true;
			}
		}
		return false;
	}
}

void UOutpostGrayboxData::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	bLoaded = LoadFromDisk();
	if (bLoaded)
	{
		int32 GateBoxCount = 0;
		for (const TPair<FName, TArray<FOutpostGrayboxBox>>& Pair : GateBoxMap)
		{
			GateBoxCount += Pair.Value.Num();
		}
		UE_LOG(LogTemp, Display, TEXT("outpost: loaded graybox.json (%d boxes: %d static, %d in %d gates; %d player spawns, %d enemies, %d lights)"),
			AllBoxes.Num(), AllBoxes.Num() - GateBoxCount, GateBoxCount, GateZoneList.Num(),
			PlayerSpawnList.Num(), EnemySpawnList.Num(), LightList.Num());
	}
}

const UOutpostGrayboxData* UOutpostGrayboxData::Find(const UObject* WorldContext)
{
	if (!WorldContext)
	{
		return nullptr;
	}
	const UWorld* World = WorldContext->GetWorld();
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UOutpostGrayboxData>() : nullptr;
}

const UOutpostGrayboxData& UOutpostGrayboxData::Get(const UObject* WorldContext)
{
	const UOutpostGrayboxData* Data = Find(WorldContext);
	checkf(Data != nullptr, TEXT("UOutpostGrayboxData requested without a valid World/GameInstance"));
	return *Data;
}

bool UOutpostGrayboxData::LoadFromDisk()
{
	const FString Path = FPaths::ProjectContentDir() / TEXT("Data") / TEXT("graybox.json");
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *Path))
	{
		UE_LOG(LogTemp, Error, TEXT("Cannot read graybox data: %s"), *Path);
		return false;
	}

	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		UE_LOG(LogTemp, Error, TEXT("Cannot parse graybox JSON: %s"), *Path);
		return false;
	}

	Root->TryGetStringField(TEXT("units"), Units);

	const TSharedPtr<FJsonObject>* OutsideObj = nullptr;
	if (!Root->TryGetObjectField(TEXT("outside"), OutsideObj) || !OutsideObj || !OutsideObj->IsValid())
	{
		UE_LOG(LogTemp, Error, TEXT("graybox.json missing 'outside' object: %s"), *Path);
		return false;
	}
	FString RoofGateStr;
	if (!ReadNameListField(**OutsideObj, TEXT("arrivalOpen"), OutsideData.ArrivalOpen)
		|| !ReadNameListField(**OutsideObj, TEXT("openAfterH2"), OutsideData.OpenAfterH2)
		|| !ReadNameListField(**OutsideObj, TEXT("outerGates"), OutsideData.OuterGates)
		|| !(*OutsideObj)->TryGetStringField(TEXT("roofGate"), RoofGateStr)
		|| RoofGateStr.IsEmpty()
		|| !ReadVector3ListField(**OutsideObj, TEXT("ladder"), OutsideData.Ladder))
	{
		UE_LOG(LogTemp, Error, TEXT("graybox.json has incomplete 'outside' section: %s"), *Path);
		return false;
	}
	OutsideData.RoofGate = FName(*RoofGateStr);

	const TSharedPtr<FJsonObject>* LiftObj = nullptr;
	if (!Root->TryGetObjectField(TEXT("lift"), LiftObj) || !LiftObj || !LiftObj->IsValid())
	{
		UE_LOG(LogTemp, Error, TEXT("graybox.json missing 'lift' object: %s"), *Path);
		return false;
	}
	if (!(*LiftObj)->TryGetStringField(TEXT("activate"), LiftData.Activate)
		|| !ReadNameListField(**LiftObj, TEXT("movingZones"), LiftData.MovingZones)
		|| !ReadNameListField(**LiftObj, TEXT("openAtBottom"), LiftData.OpenAtBottom)
		|| !ReadNameListField(**LiftObj, TEXT("openAtTop"), LiftData.OpenAtTop)
		|| !ReadVector3ListField(**LiftObj, TEXT("path"), LiftData.Path))
	{
		UE_LOG(LogTemp, Error, TEXT("graybox.json has incomplete 'lift' section: %s"), *Path);
		return false;
	}

	const TArray<TSharedPtr<FJsonValue>>* BoxesArr = nullptr;
	if (!Root->TryGetArrayField(TEXT("boxes"), BoxesArr) || !BoxesArr || BoxesArr->IsEmpty())
	{
		UE_LOG(LogTemp, Error, TEXT("graybox.json missing or empty 'boxes' array: %s"), *Path);
		return false;
	}
	AllBoxes.Reset(BoxesArr->Num());
	GateBoxMap.Reset();
	for (int32 Index = 0; Index < BoxesArr->Num(); ++Index)
	{
		const TSharedPtr<FJsonObject>* BoxObj = nullptr;
		if (!(*BoxesArr)[Index].IsValid() || !(*BoxesArr)[Index]->TryGetObject(BoxObj) || !BoxObj || !BoxObj->IsValid())
		{
			UE_LOG(LogTemp, Error, TEXT("graybox.json boxes[%d] is not an object"), Index);
			return false;
		}
		FString ZoneStr;
		FOutpostGrayboxBox Box;
		if (!(*BoxObj)->TryGetStringField(TEXT("zone"), ZoneStr) || ZoneStr.IsEmpty()
			|| !(*BoxObj)->TryGetStringField(TEXT("kind"), Box.Kind) || Box.Kind.IsEmpty()
			|| !ReadVector3Field(**BoxObj, TEXT("center"), Box.Center)
			|| !ReadVector3Field(**BoxObj, TEXT("size"), Box.Size)
			|| !(*BoxObj)->TryGetNumberField(TEXT("yaw"), Box.Yaw)
			|| !(*BoxObj)->TryGetNumberField(TEXT("pitch"), Box.Pitch))
		{
			UE_LOG(LogTemp, Error, TEXT("graybox.json boxes[%d] has invalid fields"), Index);
			return false;
		}
		Box.Zone = FName(*ZoneStr);
		AllBoxes.Add(Box);
		if (ClassifyGateZone(Box.Zone))
		{
			GateBoxMap.FindOrAdd(Box.Zone).Add(Box);
		}
	}

	GateBoxMap.GetKeys(GateZoneList);
	GateZoneList.Sort([](FName A, FName B) { return A.ToString() < B.ToString(); });

	const TArray<TSharedPtr<FJsonValue>>* MarkersArr = nullptr;
	if (!Root->TryGetArrayField(TEXT("markers"), MarkersArr) || !MarkersArr || MarkersArr->IsEmpty())
	{
		UE_LOG(LogTemp, Error, TEXT("graybox.json missing or empty 'markers' array: %s"), *Path);
		return false;
	}
	AllMarkers.Reset(MarkersArr->Num());
	PlayerSpawnList.Reset();
	EnemySpawnList.Reset();
	LightList.Reset();
	for (int32 Index = 0; Index < MarkersArr->Num(); ++Index)
	{
		const TSharedPtr<FJsonObject>* MarkerObj = nullptr;
		if (!(*MarkersArr)[Index].IsValid() || !(*MarkersArr)[Index]->TryGetObject(MarkerObj) || !MarkerObj || !MarkerObj->IsValid())
		{
			UE_LOG(LogTemp, Error, TEXT("graybox.json markers[%d] is not an object"), Index);
			return false;
		}
		FOutpostGrayboxMarker Marker;
		if (!(*MarkerObj)->TryGetStringField(TEXT("kind"), Marker.Kind)
			|| !(*MarkerObj)->TryGetStringField(TEXT("name"), Marker.Name)
			|| !ReadVector3Field(**MarkerObj, TEXT("pos"), Marker.Pos))
		{
			UE_LOG(LogTemp, Error, TEXT("graybox.json markers[%d] has invalid fields"), Index);
			return false;
		}
		Marker.bHasYaw = (*MarkerObj)->TryGetNumberField(TEXT("yaw"), Marker.Yaw);
		AllMarkers.Add(Marker);

		if (Marker.Kind.Equals(TEXT("player"), ESearchCase::IgnoreCase))
		{
			PlayerSpawnList.Add(Marker);
		}
		else if (Marker.Kind.Equals(TEXT("enemy"), ESearchCase::IgnoreCase))
		{
			EnemySpawnList.Add(Marker);
		}
		else if (Marker.Kind.Equals(TEXT("light"), ESearchCase::IgnoreCase))
		{
			LightList.Add(Marker);
		}
	}

	return AllBoxes.Num() > 0 && PlayerSpawnList.Num() > 0;
}

bool UOutpostGrayboxData::ClassifyGateZone(FName Zone) const
{
	if (Zone.IsNone())
	{
		return false;
	}
	if (OutsideData.ArrivalOpen.Contains(Zone)
		|| OutsideData.OpenAfterH2.Contains(Zone)
		|| OutsideData.OuterGates.Contains(Zone)
		|| OutsideData.RoofGate == Zone
		|| LiftData.OpenAtBottom.Contains(Zone)
		|| LiftData.OpenAtTop.Contains(Zone))
	{
		return true;
	}
	return IsExplicitGateName(Zone.ToString());
}

bool UOutpostGrayboxData::IsGateZone(FName Zone) const
{
	return GateBoxMap.Contains(Zone);
}

bool UOutpostGrayboxData::IsOpenAtArrival(FName Zone) const
{
	return OutsideData.ArrivalOpen.Contains(Zone);
}

bool UOutpostGrayboxData::IsOuterGate(FName Zone) const
{
	return OutsideData.OuterGates.Contains(Zone);
}

const TArray<FOutpostGrayboxBox>* UOutpostGrayboxData::FindGateBoxes(FName Zone) const
{
	return GateBoxMap.Find(Zone);
}

const FOutpostGrayboxMarker* UOutpostGrayboxData::FindDefaultPlayerSpawn() const
{
	for (const FOutpostGrayboxMarker& Marker : PlayerSpawnList)
	{
		if (Marker.Name.Equals(TEXT("Soft Landing"), ESearchCase::IgnoreCase))
		{
			return &Marker;
		}
	}
	return PlayerSpawnList.Num() > 0 ? &PlayerSpawnList[0] : nullptr;
}

const FOutpostGrayboxMarker* UOutpostGrayboxData::FindPlayerSpawn(const FString& Query) const
{
	if (Query.IsNumeric())
	{
		const int32 Index = FCString::Atoi(*Query);
		if (PlayerSpawnList.IsValidIndex(Index))
		{
			return &PlayerSpawnList[Index];
		}
	}
	for (const FOutpostGrayboxMarker& Marker : PlayerSpawnList)
	{
		if (Marker.Name.Equals(Query, ESearchCase::IgnoreCase))
		{
			return &Marker;
		}
	}
	for (const FOutpostGrayboxMarker& Marker : PlayerSpawnList)
	{
		if (Marker.Name.Contains(Query, ESearchCase::IgnoreCase))
		{
			return &Marker;
		}
	}
	return nullptr;
}

FLinearColor OutpostGraybox::ColorForKind(const FString& Kind)
{
	if (Kind.Equals(TEXT("floor"), ESearchCase::IgnoreCase)) return FLinearColor(0.33f, 0.35f, 0.37f);
	if (Kind.Equals(TEXT("wall"), ESearchCase::IgnoreCase)) return FLinearColor(0.62f, 0.60f, 0.55f);
	if (Kind.Equals(TEXT("ceiling"), ESearchCase::IgnoreCase)) return FLinearColor(0.45f, 0.45f, 0.45f);
	if (Kind.Equals(TEXT("ramp"), ESearchCase::IgnoreCase)) return FLinearColor(0.75f, 0.62f, 0.30f);
	if (Kind.Equals(TEXT("cover"), ESearchCase::IgnoreCase)) return FLinearColor(0.30f, 0.45f, 0.33f);
	if (Kind.Equals(TEXT("door"), ESearchCase::IgnoreCase)) return FLinearColor(0.70f, 0.25f, 0.20f);
	if (Kind.Equals(TEXT("rail"), ESearchCase::IgnoreCase)) return FLinearColor(0.80f, 0.78f, 0.72f);
	if (Kind.Equals(TEXT("machine"), ESearchCase::IgnoreCase)) return FLinearColor(0.10f, 0.18f, 0.22f);
	if (Kind.Equals(TEXT("egg"), ESearchCase::IgnoreCase)) return FLinearColor(0.90f, 0.45f, 0.10f);
	return FLinearColor::Gray;
}

UStaticMesh* OutpostGraybox::LoadCubeMesh()
{
	return LoadObject<UStaticMesh>(nullptr, CubeMeshPath);
}

UMaterialInterface* OutpostGraybox::GetKindMaterial(AActor* Owner, const FString& Kind, TMap<FString, UMaterialInterface*>& Cache)
{
	if (!Owner || Owner->GetNetMode() == NM_DedicatedServer)
	{
		return nullptr;
	}
	if (UMaterialInterface** Found = Cache.Find(Kind))
	{
		return *Found;
	}
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, BaseMaterialPath);
	UMaterialInstanceDynamic* Dynamic = Base ? UMaterialInstanceDynamic::Create(Base, Owner) : nullptr;
	if (Dynamic)
	{
		Dynamic->SetVectorParameterValue(TEXT("Color"), ColorForKind(Kind));
	}
	Cache.Add(Kind, Dynamic);
	return Dynamic;
}

FName OutpostGraybox::MakeZoneTag(FName Zone)
{
	if (Zone.IsNone())
	{
		return NAME_None;
	}
	return FName(*(FString(TEXT("OutpostZone:")) + Zone.ToString()));
}

FName OutpostGraybox::FindComponentZone(const UPrimitiveComponent* Component)
{
	if (!Component)
	{
		return NAME_None;
	}
	static const FString Prefix(TEXT("OutpostZone:"));
	for (const FName Tag : Component->ComponentTags)
	{
		const FString TagStr = Tag.ToString();
		if (TagStr.StartsWith(Prefix, ESearchCase::IgnoreCase))
		{
			return FName(*TagStr.RightChop(Prefix.Len()));
		}
	}
	return NAME_None;
}

UStaticMeshComponent* OutpostGraybox::AddBoxComponent(AActor* Owner, USceneComponent* Parent, const FOutpostGrayboxBox& Box, UStaticMesh* CubeMesh, UMaterialInterface* Material)
{
	UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(Owner);
	Mesh->SetStaticMesh(CubeMesh);
	Mesh->SetMobility(Parent->Mobility);
	Mesh->SetupAttachment(Parent);
	Mesh->SetRelativeTransform(FTransform(FRotator(Box.Pitch, Box.Yaw, 0.f), Box.Center, Box.Size / 100.f));
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
	const FName ZoneTag = MakeZoneTag(Box.Zone);
	if (!ZoneTag.IsNone())
	{
		Mesh->ComponentTags.Add(ZoneTag);
	}
	if (Material)
	{
		Mesh->SetMaterial(0, Material);
	}
	Mesh->RegisterComponent();
	return Mesh;
}

bool OutpostGraybox::BuildStaticArena(
	AActor* Owner,
	USceneComponent* Root,
	int32& OutStaticBoxCount,
	TMap<FName, TArray<TObjectPtr<UStaticMeshComponent>>>* OutZoneMeshes,
	TArray<TObjectPtr<UPointLightComponent>>* OutGrayboxLights)
{
	OutStaticBoxCount = 0;
	if (OutZoneMeshes)
	{
		OutZoneMeshes->Reset();
	}
	if (OutGrayboxLights)
	{
		OutGrayboxLights->Reset();
	}
	const UOutpostGrayboxData* Data = UOutpostGrayboxData::Find(Owner);
	if (!Data || !Data->IsLoaded())
	{
		UE_LOG(LogTemp, Error, TEXT("outpost: graybox.json is missing or invalid; falling back to shooting range"));
		return false;
	}

	UStaticMesh* CubeMesh = LoadCubeMesh();
	TMap<FString, UMaterialInterface*> Materials;
	int32 StaticBoxCount = 0;
	for (const FOutpostGrayboxBox& Box : Data->Boxes())
	{
		if (Data->IsGateZone(Box.Zone))
		{
			continue;
		}
		UMaterialInterface* Material = GetKindMaterial(Owner, Box.Kind, Materials);
		UStaticMeshComponent* Comp = AddBoxComponent(Owner, Root, Box, CubeMesh, Material);
		if (OutZoneMeshes && Comp)
		{
			OutZoneMeshes->FindOrAdd(Box.Zone).Add(Comp);
		}
		StaticBoxCount++;
	}

	int32 LightCount = 0;
	if (Owner->GetNetMode() != NM_DedicatedServer)
	{
		auto Register = [Root](USceneComponent* Component)
		{
			Component->SetMobility(EComponentMobility::Movable);
			Component->SetupAttachment(Root);
			Component->RegisterComponent();
		};

		UDirectionalLightComponent* Sun = NewObject<UDirectionalLightComponent>(Owner);
		Sun->SetRelativeRotation(FRotator(-38.f, 35.f, 0.f));
		Sun->SetIntensity(7.f);
		Sun->SetLightColor(FLinearColor(1.f, 0.90f, 0.74f));
		Sun->SetAtmosphereSunLight(true);
		Register(Sun);
		Register(NewObject<USkyAtmosphereComponent>(Owner));
		USkyLightComponent* Sky = NewObject<USkyLightComponent>(Owner);
		Sky->SetRealTimeCapture(true);
		Register(Sky);
		UExponentialHeightFogComponent* Fog = NewObject<UExponentialHeightFogComponent>(Owner);
		Fog->SetFogDensity(0.005f);
		Register(Fog);

		for (const FOutpostGrayboxMarker& LightMarker : Data->Lights())
		{
			UPointLightComponent* Light = NewObject<UPointLightComponent>(Owner);
			Light->SetRelativeLocation(LightMarker.Pos);
			Light->SetUseInverseSquaredFalloff(false);
			Light->SetLightFalloffExponent(2.0f);
			Light->SetIntensity(10.f);
			Light->SetAttenuationRadius(2400.f);
			Light->SetCastShadows(false);
			const bool bCableless = LightMarker.Name.Contains(TEXT("ohne Kabel"), ESearchCase::IgnoreCase);
			Light->SetLightColor(bCableless ? FLinearColor(0.85f, 0.95f, 1.f) : FLinearColor(1.f, 0.86f, 0.64f));
			Register(Light);
			if (OutGrayboxLights)
			{
				OutGrayboxLights->Add(Light);
			}
			LightCount++;
		}
	}

	OutStaticBoxCount = StaticBoxCount;
	UE_LOG(LogTemp, Display, TEXT("outpost: graybox arena built (%d static boxes of %d total, %d lights)"),
		StaticBoxCount, Data->Boxes().Num(), LightCount);
	return true;
}

bool OutpostGraybox::ParseRoomArg(const FString& Value, bool& bOutUseGraybox)
{
	if (Value.Equals(TEXT("graybox"), ESearchCase::IgnoreCase)
		|| Value.Equals(TEXT("raeume"), ESearchCase::IgnoreCase)
		|| Value.Equals(TEXT("1"), ESearchCase::IgnoreCase))
	{
		bOutUseGraybox = true;
		return true;
	}
	if (Value.Equals(TEXT("range"), ESearchCase::IgnoreCase)
		|| Value.Equals(TEXT("shootingrange"), ESearchCase::IgnoreCase)
		|| Value.Equals(TEXT("schiessraum"), ESearchCase::IgnoreCase)
		|| Value.Equals(TEXT("0"), ESearchCase::IgnoreCase))
	{
		bOutUseGraybox = false;
		return true;
	}
	return false;
}

bool OutpostGraybox::ResolveUseGraybox(const FString& OptionsString)
{
	const FString Option = UGameplayStatics::ParseOption(OptionsString, TEXT("room"));
	bool bUseGraybox = true;
	if (!Option.IsEmpty() && ParseRoomArg(Option, bUseGraybox))
	{
		return bUseGraybox;
	}
	const FString CVarValue = CVarRoom.GetValueOnGameThread();
	if (ParseRoomArg(CVarValue, bUseGraybox))
	{
		return bUseGraybox;
	}
	return true;
}

FString OutpostGraybox::GetRoomCVar()
{
	return CVarRoom.GetValueOnGameThread();
}
