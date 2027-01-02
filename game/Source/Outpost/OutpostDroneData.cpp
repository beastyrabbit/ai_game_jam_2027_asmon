#include "OutpostDroneData.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "OutpostInventory.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	EOutpostDroneSizeClass ParseSizeClass(const FString& Raw)
	{
		if (Raw.Equals(TEXT("L"), ESearchCase::IgnoreCase) || Raw.Equals(TEXT("Large"), ESearchCase::IgnoreCase))
		{
			return EOutpostDroneSizeClass::Large;
		}
		if (Raw.Equals(TEXT("M"), ESearchCase::IgnoreCase) || Raw.Equals(TEXT("Medium"), ESearchCase::IgnoreCase))
		{
			return EOutpostDroneSizeClass::Medium;
		}
		return EOutpostDroneSizeClass::Small;
	}

	EOutpostDroneBehavior ParseBehavior(const FString& Raw)
	{
		if (Raw.Equals(TEXT("mote"), ESearchCase::IgnoreCase)) { return EOutpostDroneBehavior::Mote; }
		if (Raw.Equals(TEXT("gleaner"), ESearchCase::IgnoreCase)) { return EOutpostDroneBehavior::Gleaner; }
		if (Raw.Equals(TEXT("watchbill"), ESearchCase::IgnoreCase)) { return EOutpostDroneBehavior::Watchbill; }
		return EOutpostDroneBehavior::None;
	}

	bool DoesUnrealAssetPackageExist(const FString& ObjectOrPackagePath)
	{
		if (ObjectOrPackagePath.IsEmpty())
		{
			return false;
		}
		const FString PackagePath = FPackageName::ObjectPathToPackageName(ObjectOrPackagePath);
		if (PackagePath.IsEmpty() || !FPackageName::IsValidLongPackageName(PackagePath))
		{
			return false;
		}
		return FPackageName::DoesPackageExist(PackagePath);
	}
}

namespace OutpostDroneRules
{
	FString EncodeBuildCode(FName PlanId, const TArray<FOutpostDroneSlotSelection>& Selections)
	{
		if (PlanId.IsNone())
		{
			return FString();
		}
		TArray<FOutpostDroneSlotSelection> Sorted = Selections;
		Sorted.Sort([](const FOutpostDroneSlotSelection& A, const FOutpostDroneSlotSelection& B)
		{
			return A.SlotId.LexicalLess(B.SlotId);
		});

		FString Out = PlanId.ToString();
		if (!Sorted.IsEmpty())
		{
			Out += TEXT("|");
			for (int32 i = 0; i < Sorted.Num(); ++i)
			{
				if (i > 0)
				{
					Out += TEXT(";");
				}
				Out += Sorted[i].SlotId.ToString();
				Out += TEXT("=");
				Out += Sorted[i].PartId.ToString();
			}
		}
		return Out;
	}

	bool DecodeBuildCode(const FString& BuildCode, FName& OutPlanId, TArray<FOutpostDroneSlotSelection>& OutSelections)
	{
		OutPlanId = NAME_None;
		OutSelections.Reset();
		if (BuildCode.IsEmpty())
		{
			return false;
		}

		FString PlanPart;
		FString SlotsPart;
		if (BuildCode.Split(TEXT("|"), &PlanPart, &SlotsPart))
		{
			OutPlanId = FName(*PlanPart.TrimStartAndEnd());
			if (!SlotsPart.IsEmpty())
			{
				TArray<FString> Pairs;
				SlotsPart.ParseIntoArray(Pairs, TEXT(";"), true);
				for (const FString& Pair : Pairs)
				{
					FString Key;
					FString Val;
					if (!Pair.Split(TEXT("="), &Key, &Val))
					{
						return false;
					}
					Key = Key.TrimStartAndEnd();
					Val = Val.TrimStartAndEnd();
					if (Key.IsEmpty() || Val.IsEmpty())
					{
						return false;
					}
					FOutpostDroneSlotSelection Sel;
					Sel.SlotId = FName(*Key);
					Sel.PartId = FName(*Val);
					OutSelections.Add(Sel);
				}
			}
		}
		else
		{
			OutPlanId = FName(*BuildCode.TrimStartAndEnd());
		}

		return !OutPlanId.IsNone();
	}

	TArray<FOutpostDroneSlotSelection> BuildDefaultSelections(const FOutpostDroneBlueprintDef& Blueprint)
	{
		TArray<FOutpostDroneSlotSelection> Result;
		Result.Reserve(Blueprint.SwapSlots.Num());
		for (const FOutpostDroneSwapSlotDef& Slot : Blueprint.SwapSlots)
		{
			FOutpostDroneSlotSelection Sel;
			Sel.SlotId = Slot.SlotId;
			Sel.PartId = Slot.DefaultPartId;
			Result.Add(Sel);
		}
		return Result;
	}

	bool IsModelPackageAvailable(const FOutpostDroneModelDef& Model, bool bAllowUnimportedModelsForTests)
	{
		if (bAllowUnimportedModelsForTests)
		{
			return true;
		}
		if (!Model.bModelExported || Model.FrameMeshPath.IsEmpty())
		{
			return false;
		}
		return DoesUnrealAssetPackageExist(Model.FrameMeshPath);
	}

	bool IsBlueprintModelInstalled(const UOutpostDroneDatabase& Db, const FOutpostDroneBlueprintDef& Blueprint)
	{
		if (Db.AllowUnimportedModelsForTests() || Db.HasSimulatedInstalledModelForTests(Blueprint.Id))
		{
			return true;
		}
		if (!Blueprint.Model.bModelExported || Blueprint.Model.FrameMeshPath.IsEmpty())
		{
			return false;
		}
		return Db.DoesAssetPackageExistCached(Blueprint.Model.FrameMeshPath);
	}

	bool IsBlueprintPlayableInGame(const UOutpostDroneDatabase& Db, const FOutpostDroneBlueprintDef& Blueprint)
	{
		return Blueprint.bImplementedCompanion && IsBlueprintModelInstalled(Db, Blueprint);
	}

	void ResolvePartMeshPathsForConfiguration(
		const UOutpostDroneDatabase& Db,
		const FOutpostDroneBlueprintDef& Blueprint,
		const TArray<FOutpostDroneSlotSelection>& Selections,
		TMap<FName, FString>& OutPartMeshes,
		FString& OutWeaponMeshPath)
	{
		OutPartMeshes = Blueprint.Model.PartMeshPaths;
		OutWeaponMeshPath = Blueprint.Model.WeaponMeshPath;

		auto ResolveVisualSlotKey = [](FName SlotId, bool bIsWeaponPart) -> FName
		{
			if (SlotId == FName(TEXT("nose"))) { return FName(TEXT("Face")); }
			if (SlotId == FName(TEXT("back"))) { return FName(TEXT("Antenna")); }
			if (SlotId == FName(TEXT("drive"))) { return FName(TEXT("Drive")); }
			if (SlotId == FName(TEXT("wing"))) { return FName(TEXT("Wing")); }
			if (SlotId == FName(TEXT("tail"))) { return FName(TEXT("Tail")); }
			if (SlotId == FName(TEXT("side"))) { return FName(TEXT("Cargo")); }
			if (SlotId == FName(TEXT("foot"))) { return FName(TEXT("Foot")); }
			if (SlotId == FName(TEXT("belly"))) { return bIsWeaponPart ? FName(TEXT("Weapon")) : FName(TEXT("Tool")); }
			return SlotId;
		};

		for (const FOutpostDroneSlotSelection& Sel : Selections)
		{
			const FOutpostDronePartDef* PartDef = Db.FindPart(Sel.PartId);
			FString MeshPath = Db.GetSimulatedVariantMeshPathForTests(Blueprint.Id, Sel.PartId);
			if (MeshPath.IsEmpty())
			{
				if (const FString* BpVarPath = Blueprint.Model.VariantMeshPaths.Find(Sel.PartId); BpVarPath && !BpVarPath->IsEmpty())
				{
					MeshPath = *BpVarPath;
				}
				else if (PartDef && !PartDef->MeshAssetPath.IsEmpty())
				{
					MeshPath = PartDef->MeshAssetPath;
				}
			}
			if (MeshPath.IsEmpty())
			{
				continue;
			}
			const bool bIsWeapon = PartDef && PartDef->bIsWeapon;
			if (Sel.SlotId == FName(TEXT("belly")) && bIsWeapon)
			{
				OutWeaponMeshPath = MeshPath;
			}
			else
			{
				OutPartMeshes.Add(ResolveVisualSlotKey(Sel.SlotId, bIsWeapon), MeshPath);
			}
		}
	}

	bool IsSwapPartModelAvailable(
		const UOutpostDroneDatabase& Db,
		const FOutpostDroneBlueprintDef& Blueprint,
		FName SlotId,
		FName PartId)
	{
		const FOutpostDroneSwapSlotDef* Slot = Blueprint.FindSwapSlot(SlotId);
		if (!Slot || !Slot->AllowedPartIds.Contains(PartId))
		{
			return false;
		}
		if (Db.HasSimulatedInstalledPartModelForTests(Blueprint.Id, PartId))
		{
			return true;
		}

		FString VariantPath;
		if (const FString* BpVarPath = Blueprint.Model.VariantMeshPaths.Find(PartId); BpVarPath && !BpVarPath->IsEmpty())
		{
			VariantPath = *BpVarPath;
		}
		else if (const FOutpostDronePartDef* PartDef = Db.FindPart(PartId); PartDef && !PartDef->MeshAssetPath.IsEmpty())
		{
			VariantPath = PartDef->MeshAssetPath;
		}

		if (!VariantPath.IsEmpty())
		{
			if (Db.AllowUnimportedModelsForTests() || Db.HasSimulatedInstalledModelForTests(Blueprint.Id))
			{
				return true;
			}
			return Db.DoesAssetPackageExistCached(VariantPath);
		}

		// Default part without a separate variant mesh belongs to the blueprint's base Frame model.
		if (PartId == Slot->DefaultPartId)
		{
			return IsBlueprintModelInstalled(Db, Blueprint);
		}

		// Alternate swap parts without an installed 3D mesh are strictly unavailable in live play.
		return Db.AllowUnmodeledSwapPartsForTests();
	}

	TArray<FName> GetAvailableSwapPartsForSlot(
		const UOutpostDroneDatabase& Db,
		const FOutpostDroneBlueprintDef& Blueprint,
		FName SlotId,
		bool bIncludeMissingModels)
	{
		TArray<FName> Out;
		const FOutpostDroneSwapSlotDef* Slot = Blueprint.FindSwapSlot(SlotId);
		if (!Slot)
		{
			return Out;
		}
		for (FName PartId : Slot->AllowedPartIds)
		{
			if (bIncludeMissingModels || IsSwapPartModelAvailable(Db, Blueprint, SlotId, PartId))
			{
				Out.Add(PartId);
			}
		}
		return Out;
	}

	int32 SyncStoryBlueprintUnlocks(
		UOutpostInventoryComponent& Inventory,
		bool bPorterDefeated,
		bool bGreatWaveCompleted)
	{
		int32 NewlyUnlocked = 0;
		auto UnlockOnce = [&Inventory, &NewlyUnlocked](FName PlanId)
		{
			if (!Inventory.HasUnlockedDroneBlueprint(PlanId) && Inventory.ServerUnlockDroneBlueprint(PlanId))
			{
				NewlyUnlocked++;
			}
		};

		// Mote (D01) is always available at Bodkin's workbench from the beginning.
		UnlockOnce(FName(TEXT("D01")));
		// Gleaner (D14) drops guaranteed from The Porter (and catches up late-joiners who are past Porter).
		if (bPorterDefeated)
		{
			UnlockOnce(FName(TEXT("D14")));
		}
		// Watchbill (D12) unlocks after the Great Wave H7 (and catches up late-joiners who are past H7).
		if (bGreatWaveCompleted)
		{
			UnlockOnce(FName(TEXT("D12")));
		}
		return NewlyUnlocked;
	}

	FOutpostDroneValidationResult ValidateConfiguration(
		const UOutpostDroneDatabase& Db,
		FName PlanId,
		const TArray<FOutpostDroneSlotSelection>& Selections,
		bool bRequireModelInstalled,
		bool bAllowUnimportedModelsForTests)
	{
		FOutpostDroneValidationResult Res;
		const FOutpostDroneBlueprintDef* Bp = Db.FindBlueprint(PlanId);
		if (!Bp)
		{
			Res.Error = EOutpostDroneValidationError::UnknownBlueprint;
			Res.ReasonEn = TEXT("Unknown drone blueprint.");
			Res.ReasonDe = TEXT("Unbekannter Drohnen-Bauplan.");
			return Res;
		}

		const FOutpostDronePartDef* Hull = Db.FindPart(Bp->FixedHullId);
		if (!Hull)
		{
			Res.Error = EOutpostDroneValidationError::UnknownPart;
			Res.OffendingPartId = Bp->FixedHullId;
			Res.ReasonEn = TEXT("Blueprint hull data is missing.");
			Res.ReasonDe = TEXT("Rumpfdaten des Bauplans fehlen.");
			return Res;
		}

		// Map provided selections and reject duplicate or disallowed fixed hull swaps.
		TMap<FName, FName> ChosenBySlot;
		for (const FOutpostDroneSlotSelection& Sel : Selections)
		{
			if (Sel.SlotId == FName(TEXT("hull")) || Sel.SlotId == FName(TEXT("frame")) || Sel.SlotId == FName(TEXT("K")))
			{
				Res.Error = EOutpostDroneValidationError::FixedHullNotSwappable;
				Res.OffendingSlotId = Sel.SlotId;
				Res.OffendingPartId = Sel.PartId;
				Res.ReasonEn = TEXT("The hull stays fixed to the blueprint.");
				Res.ReasonDe = TEXT("Der Rumpf bleibt fest am Bauplan.");
				return Res;
			}
			const FOutpostDronePartDef* ChosenPart = Db.FindPart(Sel.PartId);
			if (!ChosenPart)
			{
				Res.Error = EOutpostDroneValidationError::UnknownPart;
				Res.OffendingSlotId = Sel.SlotId;
				Res.OffendingPartId = Sel.PartId;
				Res.ReasonEn = FString::Printf(TEXT("Unknown part '%s'."), *Sel.PartId.ToString());
				Res.ReasonDe = FString::Printf(TEXT("Unbekanntes Teil „%s“."), *Sel.PartId.ToString());
				return Res;
			}
			if (ChosenPart->Series == FName(TEXT("K")))
			{
				Res.Error = EOutpostDroneValidationError::FixedHullNotSwappable;
				Res.OffendingSlotId = Sel.SlotId;
				Res.OffendingPartId = Sel.PartId;
				Res.ReasonEn = TEXT("Hull frames (K-series) cannot be swapped.");
				Res.ReasonDe = TEXT("Rümpfe (K-Reihe) lassen sich nicht tauschen.");
				return Res;
			}
			if (ChosenPart->bWingOnly && !Bp->bFixedWing)
			{
				Res.Error = EOutpostDroneValidationError::WingPartOnRotorcraft;
				Res.OffendingSlotId = Sel.SlotId;
				Res.OffendingPartId = Sel.PartId;
				Res.ReasonEn = TEXT("Wings and tailplanes fit fixed-wing blueprints only.");
				Res.ReasonDe = TEXT("Tragflächen und Leitwerke passen nur an Flügelpläne.");
				return Res;
			}
			if (ChosenPart->bRotorDrive && Bp->bFixedWing)
			{
				Res.Error = EOutpostDroneValidationError::RotorDriveOnFixedWing;
				Res.OffendingSlotId = Sel.SlotId;
				Res.OffendingPartId = Sel.PartId;
				Res.ReasonEn = TEXT("Field thruster drives cannot replace fixed-wing sails.");
				Res.ReasonDe = TEXT("Schubmodule ersetzen keine Flügel-Feldsegel.");
				return Res;
			}
			if (!ChosenPart->SupportsSizeClass(Bp->SizeClass))
			{
				Res.Error = EOutpostDroneValidationError::SizeClassMismatch;
				Res.OffendingSlotId = Sel.SlotId;
				Res.OffendingPartId = Sel.PartId;
				Res.ReasonEn = FString::Printf(TEXT("%s does not fit size class %s."), *ChosenPart->NameEn, *FormatSizeClassCode(Bp->SizeClass));
				Res.ReasonDe = FString::Printf(TEXT("%s passt nicht zu Größenklasse %s."), *ChosenPart->NameDe, *FormatSizeClassCode(Bp->SizeClass));
				return Res;
			}

			const FOutpostDroneSwapSlotDef* SlotDef = Bp->FindSwapSlot(Sel.SlotId);
			if (!SlotDef)
			{
				Res.Error = EOutpostDroneValidationError::PartNotAllowedForBlueprint;
				Res.OffendingSlotId = Sel.SlotId;
				Res.OffendingPartId = Sel.PartId;
				Res.ReasonEn = FString::Printf(TEXT("Slot '%s' is not swappable on %s."), *Sel.SlotId.ToString(), *Bp->Name);
				Res.ReasonDe = FString::Printf(TEXT("Anschluss „%s“ ist an %s nicht tauschbar."), *Sel.SlotId.ToString(), *Bp->Name);
				return Res;
			}
			if (ChosenPart->Series != SlotDef->Series)
			{
				Res.Error = EOutpostDroneValidationError::WrongPartSeries;
				Res.OffendingSlotId = Sel.SlotId;
				Res.OffendingPartId = Sel.PartId;
				Res.ReasonEn = FString::Printf(TEXT("%s belongs to series %s, slot requires %s."), *ChosenPart->NameEn, *ChosenPart->Series.ToString(), *SlotDef->Series.ToString());
				Res.ReasonDe = FString::Printf(TEXT("%s gehört zu Reihe %s, Anschluss braucht %s."), *ChosenPart->NameDe, *ChosenPart->Series.ToString(), *SlotDef->Series.ToString());
				return Res;
			}
			if (!SlotDef->AllowedPartIds.Contains(Sel.PartId))
			{
				Res.Error = EOutpostDroneValidationError::PartNotAllowedForBlueprint;
				Res.OffendingSlotId = Sel.SlotId;
				Res.OffendingPartId = Sel.PartId;
				Res.ReasonEn = FString::Printf(TEXT("%s is not cleared for %s."), *ChosenPart->NameEn, *Bp->Name);
				Res.ReasonDe = FString::Printf(TEXT("%s ist für %s nicht freigegeben."), *ChosenPart->NameDe, *Bp->Name);
				return Res;
			}

			ChosenBySlot.Add(Sel.SlotId, Sel.PartId);
		}

		// Verify every required swap slot is filled (empty required slot blocks build).
		for (const FOutpostDroneSwapSlotDef& SlotDef : Bp->SwapSlots)
		{
			if (!ChosenBySlot.Contains(SlotDef.SlotId))
			{
				Res.Error = EOutpostDroneValidationError::MissingRequiredSlot;
				Res.OffendingSlotId = SlotDef.SlotId;
				Res.ReasonEn = FString::Printf(TEXT("Required slot '%s' is empty."), *SlotDef.SlotId.ToString());
				Res.ReasonDe = FString::Printf(TEXT("Pflichtanschluss „%s“ ist leer."), *SlotDef.SlotId.ToString());
				return Res;
			}
		}

		// Evaluate belly exclusion (winch vs weapon), mass/lift <= 80%, center of mass, and aggregated stat tradeoffs.
		float TotalMassKg = Hull->MassKg;
		FVector2D WeightedCom(0.0, 0.0);
		FName ActiveDriveId = Bp->DefaultDriveId;
		bool bHasWinch = false;
		bool bHasWeapon = false;

		if (!Bp->FixedBellyId.IsNone())
		{
			if (const FOutpostDronePartDef* Belly = Db.FindPart(Bp->FixedBellyId))
			{
				TotalMassKg += Belly->MassKg;
				WeightedCom.X += Belly->MassKg * Belly->LocalComCm.X;
				WeightedCom.Y += Belly->MassKg * Belly->LocalComCm.Y;
				bHasWinch = bHasWinch || Belly->bIsWinch;
				bHasWeapon = bHasWeapon || Belly->bIsWeapon;
			}
		}

		for (const FOutpostDroneSwapSlotDef& SlotDef : Bp->SwapSlots)
		{
			const FName PartId = ChosenBySlot[SlotDef.SlotId];
			const FOutpostDronePartDef* Part = Db.FindPart(PartId);
			if (!Part)
			{
				continue;
			}
			bHasWinch = bHasWinch || Part->bIsWinch;
			bHasWeapon = bHasWeapon || Part->bIsWeapon;
			for (const TPair<FName, float>& Mod : Part->StatModifiers)
			{
				Res.EffectiveModifiers.FindOrAdd(Mod.Key) += Mod.Value;
			}
			if (SlotDef.SlotId == FName(TEXT("drive")))
			{
				ActiveDriveId = PartId;
			}
			else
			{
				TotalMassKg += Part->MassKg;
				WeightedCom.X += Part->MassKg * Part->LocalComCm.X;
				WeightedCom.Y += Part->MassKg * Part->LocalComCm.Y;
			}
		}

		if (bHasWinch && bHasWeapon)
		{
			Res.Error = EOutpostDroneValidationError::BellyConflict;
			Res.ReasonEn = TEXT("Cargo winch and belly weapon exclude each other.");
			Res.ReasonDe = TEXT("Winde und Bauchwaffe schließen einander aus.");
			return Res;
		}

		const FOutpostDronePartDef* DrivePart = Db.FindPart(ActiveDriveId);
		if (!DrivePart)
		{
			Res.Error = EOutpostDroneValidationError::UnknownPart;
			Res.OffendingPartId = ActiveDriveId;
			Res.ReasonEn = TEXT("Drive module definition missing.");
			Res.ReasonDe = TEXT("Antriebsmodul fehlt in den Daten.");
			return Res;
		}

		const int32 DriveUnits = FMath::Max(1, Bp->DriveCount);
		TotalMassKg += DrivePart->MassKg * static_cast<float>(DriveUnits);
		const float TotalLiftKg = DrivePart->LiftKg * static_cast<float>(DriveUnits);
		const float Ratio = (TotalLiftKg > KINDA_SMALL_NUMBER) ? (TotalMassKg / TotalLiftKg) : 99.f;
		const FVector2D ComCm = (TotalMassKg > KINDA_SMALL_NUMBER) ? (WeightedCom / TotalMassKg) : FVector2D::ZeroVector;

		Res.TotalMassKg = TotalMassKg;
		Res.TotalLiftKg = TotalLiftKg;
		Res.MassLiftRatio = Ratio;
		Res.CenterOfMassCm = ComCm;

		if (Ratio > Db.MaxMassLiftRatio() + KINDA_SMALL_NUMBER)
		{
			Res.Error = EOutpostDroneValidationError::OverweightForDrive;
			Res.OffendingPartId = ActiveDriveId;
			Res.ReasonEn = FString::Printf(TEXT("Overweight: %.1f kg exceeds 80%% of %.1f kg lift."), TotalMassKg, TotalLiftKg);
			Res.ReasonDe = FString::Printf(TEXT("Zu schwer: %.1f kg überschreitet 80 %% von %.1f kg Hubkraft."), TotalMassKg, TotalLiftKg);
			return Res;
		}

		// Center-of-mass check: weighted CoM must stay within the inner half of the drive anchor bounding polygon.
		if (!Bp->DriveAnchorsCm.IsEmpty())
		{
			double MinX = Bp->DriveAnchorsCm[0].X;
			double MaxX = Bp->DriveAnchorsCm[0].X;
			double MinY = Bp->DriveAnchorsCm[0].Y;
			double MaxY = Bp->DriveAnchorsCm[0].Y;
			for (const FVector2D& Anchor : Bp->DriveAnchorsCm)
			{
				MinX = FMath::Min(MinX, Anchor.X);
				MaxX = FMath::Max(MaxX, Anchor.X);
				MinY = FMath::Min(MinY, Anchor.Y);
				MaxY = FMath::Max(MaxY, Anchor.Y);
			}
			const double MidX = 0.5 * (MinX + MaxX);
			const double MidY = 0.5 * (MinY + MaxY);
			const double HalfSpanX = 0.25 * (MaxX - MinX);
			const double HalfSpanY = 0.25 * (MaxY - MinY);
			if (FMath::Abs(ComCm.X - MidX) > HalfSpanX + 0.05 || FMath::Abs(ComCm.Y - MidY) > HalfSpanY + 0.05)
			{
				Res.Error = EOutpostDroneValidationError::CenterOfMassOutOfBounds;
				Res.ReasonEn = TEXT("Center of mass lies outside the safe drive balance zone.");
				Res.ReasonDe = TEXT("Schwerpunkt liegt außerhalb der sicheren Antriebsmitte.");
				return Res;
			}
		}

		if (bRequireModelInstalled)
		{
			if (!Bp->bImplementedCompanion)
			{
				Res.Error = EOutpostDroneValidationError::ModelNotAvailable;
				Res.ReasonEn = TEXT("Blueprint is not yet active in the field.");
				Res.ReasonDe = TEXT("Bauplan ist im Einsatz noch nicht verfügbar.");
				return Res;
			}
			const bool bBlueprintOk = bAllowUnimportedModelsForTests || IsBlueprintModelInstalled(Db, *Bp);
			if (!bBlueprintOk)
			{
				Res.Error = EOutpostDroneValidationError::ModelNotAvailable;
				Res.ReasonEn = TEXT("Blueprint is currently unavailable.");
				Res.ReasonDe = TEXT("Bauplan ist derzeit nicht verfügbar.");
				return Res;
			}
			for (const FOutpostDroneSwapSlotDef& SlotDef : Bp->SwapSlots)
			{
				const FName PartId = ChosenBySlot[SlotDef.SlotId];
				if (!IsSwapPartModelAvailable(Db, *Bp, SlotDef.SlotId, PartId))
				{
					Res.Error = EOutpostDroneValidationError::ModelNotAvailable;
					Res.OffendingSlotId = SlotDef.SlotId;
					Res.OffendingPartId = PartId;
					Res.ReasonEn = TEXT("Selected part variant is not available.");
					Res.ReasonDe = TEXT("Gewählte Teile-Variante ist nicht verfügbar.");
					return Res;
				}
			}
		}

		// Build canonical selections strictly from validated blueprint swap slots (never raw client strings).
		Res.CanonicalSelections.Reset(Bp->SwapSlots.Num());
		for (const FOutpostDroneSwapSlotDef& SlotDef : Bp->SwapSlots)
		{
			FOutpostDroneSlotSelection Canonical;
			Canonical.SlotId = SlotDef.SlotId;
			Canonical.PartId = ChosenBySlot[SlotDef.SlotId];
			Res.CanonicalSelections.Add(Canonical);
		}

		Res.bValid = true;
		Res.Error = EOutpostDroneValidationError::Valid;
		Res.ReasonEn = TEXT("Configuration cleared for assembly.");
		Res.ReasonDe = TEXT("Kombination für den Bau freigegeben.");
		return Res;
	}

	FString FormatValidationReason(const FOutpostDroneValidationResult& Result, bool bGerman)
	{
		return bGerman ? Result.ReasonDe : Result.ReasonEn;
	}

	FString FormatSizeClassCode(EOutpostDroneSizeClass SizeClass)
	{
		switch (SizeClass)
		{
		case EOutpostDroneSizeClass::Small: return TEXT("S");
		case EOutpostDroneSizeClass::Medium: return TEXT("M");
		case EOutpostDroneSizeClass::Large: return TEXT("L");
		default: return TEXT("S");
		}
	}

	FString FormatDriveBadge(const FOutpostDroneBlueprintDef& Blueprint)
	{
		if (Blueprint.bFixedWing)
		{
			return TEXT("F");
		}
		return FString::Printf(TEXT("%dR"), FMath::Max(1, Blueprint.DriveCount));
	}
}

// ============================================================================
// UOutpostDroneDatabase
// ============================================================================

void UOutpostDroneDatabase::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	const FString FilePath = FPaths::ProjectContentDir() / TEXT("Data/drones.json");
	FString Err;
	if (!LoadFromFile(FilePath, &Err))
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost drones: failed to load %s (%s)"), *FilePath, *Err);
	}
}

const UOutpostDroneDatabase* UOutpostDroneDatabase::Find(const UObject* WorldContext)
{
	return FindMutable(WorldContext);
}

UOutpostDroneDatabase* UOutpostDroneDatabase::FindMutable(const UObject* WorldContext)
{
	if (!WorldContext)
	{
		return nullptr;
	}
	if (const UGameInstance* DirectGI = Cast<UGameInstance>(WorldContext))
	{
		return DirectGI->GetSubsystem<UOutpostDroneDatabase>();
	}
	const UWorld* World = WorldContext->GetWorld();
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UOutpostDroneDatabase>() : nullptr;
}

const FOutpostDroneBlueprintDef* UOutpostDroneDatabase::FindBlueprint(FName PlanId) const
{
	const int32* Idx = BlueprintIndexById.Find(PlanId);
	return (Idx && BlueprintList.IsValidIndex(*Idx)) ? &BlueprintList[*Idx] : nullptr;
}

const FOutpostDroneBlueprintDef* UOutpostDroneDatabase::FindBlueprintByItemDefId(FName ItemDefId) const
{
	const int32* Idx = BlueprintIndexByItemDefId.Find(ItemDefId);
	return (Idx && BlueprintList.IsValidIndex(*Idx)) ? &BlueprintList[*Idx] : nullptr;
}

bool UOutpostDroneDatabase::DoesAssetPackageExistCached(const FString& ObjectOrPackagePath) const
{
	if (ObjectOrPackagePath.IsEmpty())
	{
		return false;
	}
	if (const bool* Cached = PackageExistsCache.Find(ObjectOrPackagePath))
	{
		return *Cached;
	}
	const bool bExists = DoesUnrealAssetPackageExist(ObjectOrPackagePath);
	PackageExistsCache.Add(ObjectOrPackagePath, bExists);
	return bExists;
}

bool UOutpostDroneDatabase::LoadFromFile(const FString& FilePath, FString* OutError)
{
	bLoaded = false;
	BlueprintList.Reset();
	BlueprintIndexById.Reset();
	BlueprintIndexByItemDefId.Reset();
	PartsById.Reset();
	DefaultUnlockedList.Reset();
	PackageExistsCache.Reset();

	FString JsonText;
	if (!FFileHelper::LoadFileToString(JsonText, *FilePath))
	{
		if (OutError) { *OutError = FString::Printf(TEXT("Could not read %s"), *FilePath); }
		return false;
	}

	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		if (OutError) { *OutError = TEXT("Invalid JSON syntax"); }
		return false;
	}

	double RatioD = 0.80;
	if (Root->TryGetNumberField(TEXT("maxMassLiftRatio"), RatioD))
	{
		MaxMassLiftRatioValue = FMath::Clamp(static_cast<float>(RatioD), 0.1f, 1.0f);
	}
	int32 MaxLightsInt = 1;
	if (Root->TryGetNumberField(TEXT("maxRealLightsPerDrone"), MaxLightsInt))
	{
		MaxRealLightsValue = FMath::Clamp(MaxLightsInt, 0, 1);
	}

	TArray<FString> DefaultUnlockedStrings;
	if (Root->TryGetStringArrayField(TEXT("defaultUnlockedBlueprints"), DefaultUnlockedStrings))
	{
		for (const FString& S : DefaultUnlockedStrings)
		{
			if (!S.IsEmpty())
			{
				DefaultUnlockedList.AddUnique(FName(*S));
			}
		}
	}

	// Parse parts
	const TArray<TSharedPtr<FJsonValue>>* PartsArr = nullptr;
	if (!Root->TryGetArrayField(TEXT("parts"), PartsArr) || !PartsArr)
	{
		if (OutError) { *OutError = TEXT("Missing 'parts' array"); }
		return false;
	}

	for (const TSharedPtr<FJsonValue>& Val : *PartsArr)
	{
		const TSharedPtr<FJsonObject>* ObjPtr = nullptr;
		if (!Val.IsValid() || !Val->TryGetObject(ObjPtr) || !ObjPtr || !ObjPtr->IsValid())
		{
			continue;
		}
		const FJsonObject& Obj = *(*ObjPtr);
		FString IdStr;
		if (!Obj.TryGetStringField(TEXT("id"), IdStr) || IdStr.IsEmpty())
		{
			continue;
		}

		FOutpostDronePartDef Part;
		Part.Id = FName(*IdStr);
		FString SeriesStr;
		if (Obj.TryGetStringField(TEXT("series"), SeriesStr)) { Part.Series = FName(*SeriesStr); }
		FString KeyStr;
		if (Obj.TryGetStringField(TEXT("key"), KeyStr)) { Part.Key = FName(*KeyStr); }
		Obj.TryGetStringField(TEXT("nameEn"), Part.NameEn);
		Obj.TryGetStringField(TEXT("nameDe"), Part.NameDe);
		Obj.TryGetStringField(TEXT("proEn"), Part.ProEn);
		Obj.TryGetStringField(TEXT("proDe"), Part.ProDe);
		Obj.TryGetStringField(TEXT("conEn"), Part.ConEn);
		Obj.TryGetStringField(TEXT("conDe"), Part.ConDe);
		Obj.TryGetStringField(TEXT("meshAssetPath"), Part.MeshAssetPath);

		double MassD = 0.0, LiftD = 0.0;
		if (Obj.TryGetNumberField(TEXT("massKg"), MassD)) { Part.MassKg = static_cast<float>(MassD); }
		if (Obj.TryGetNumberField(TEXT("liftKg"), LiftD)) { Part.LiftKg = static_cast<float>(LiftD); }
		Obj.TryGetBoolField(TEXT("wingOnly"), Part.bWingOnly);
		Obj.TryGetBoolField(TEXT("rotorDrive"), Part.bRotorDrive);
		Obj.TryGetBoolField(TEXT("isWinch"), Part.bIsWinch);
		Obj.TryGetBoolField(TEXT("isWeapon"), Part.bIsWeapon);

		TArray<FString> SizeStrings;
		if (Obj.TryGetStringArrayField(TEXT("sizeClasses"), SizeStrings))
		{
			for (const FString& S : SizeStrings)
			{
				Part.AllowedSizeClasses.AddUnique(ParseSizeClass(S));
			}
		}

		const TArray<TSharedPtr<FJsonValue>>* ComArr = nullptr;
		if (Obj.TryGetArrayField(TEXT("localComCm"), ComArr) && ComArr && ComArr->Num() >= 3)
		{
			Part.LocalComCm = FVector(
				(*ComArr)[0]->AsNumber(),
				(*ComArr)[1]->AsNumber(),
				(*ComArr)[2]->AsNumber());
		}

		const TSharedPtr<FJsonObject>* ModsObj = nullptr;
		if (Obj.TryGetObjectField(TEXT("statModifiers"), ModsObj) && ModsObj && ModsObj->IsValid())
		{
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*ModsObj)->Values)
			{
				double V = 0.0;
				if (Pair.Value.IsValid() && Pair.Value->TryGetNumber(V))
				{
					Part.StatModifiers.Add(FName(*Pair.Key), static_cast<float>(V));
				}
			}
		}

		PartsById.Add(Part.Id, MoveTemp(Part));
	}

	// Parse blueprints
	const TArray<TSharedPtr<FJsonValue>>* BpArr = nullptr;
	if (!Root->TryGetArrayField(TEXT("blueprints"), BpArr) || !BpArr)
	{
		if (OutError) { *OutError = TEXT("Missing 'blueprints' array"); }
		return false;
	}

	for (const TSharedPtr<FJsonValue>& Val : *BpArr)
	{
		const TSharedPtr<FJsonObject>* ObjPtr = nullptr;
		if (!Val.IsValid() || !Val->TryGetObject(ObjPtr) || !ObjPtr || !ObjPtr->IsValid())
		{
			continue;
		}
		const FJsonObject& Obj = *(*ObjPtr);
		FString IdStr;
		if (!Obj.TryGetStringField(TEXT("id"), IdStr) || IdStr.IsEmpty())
		{
			continue;
		}

		FOutpostDroneBlueprintDef Bp;
		Bp.Id = FName(*IdStr);
		FString ItemDefStr;
		if (Obj.TryGetStringField(TEXT("itemDefId"), ItemDefStr)) { Bp.ItemDefId = FName(*ItemDefStr); }
		Obj.TryGetStringField(TEXT("name"), Bp.Name);
		Obj.TryGetNumberField(TEXT("level"), Bp.Level);
		Obj.TryGetNumberField(TEXT("sizeCm"), Bp.SizeCm);
		FString SizeClassStr;
		if (Obj.TryGetStringField(TEXT("sizeClass"), SizeClassStr)) { Bp.SizeClass = ParseSizeClass(SizeClassStr); }
		FString LayoutStr;
		if (Obj.TryGetStringField(TEXT("driveLayout"), LayoutStr)) { Bp.DriveLayout = FName(*LayoutStr); }
		Obj.TryGetNumberField(TEXT("driveCount"), Bp.DriveCount);
		Obj.TryGetBoolField(TEXT("fixedWing"), Bp.bFixedWing);
		FString HullStr;
		if (Obj.TryGetStringField(TEXT("fixedHullId"), HullStr)) { Bp.FixedHullId = FName(*HullStr); }
		FString DefDriveStr;
		if (Obj.TryGetStringField(TEXT("defaultDriveId"), DefDriveStr)) { Bp.DefaultDriveId = FName(*DefDriveStr); }
		FString FixedBellyStr;
		if (Obj.TryGetStringField(TEXT("fixedBellyId"), FixedBellyStr) && !FixedBellyStr.IsEmpty())
		{
			Bp.FixedBellyId = FName(*FixedBellyStr);
		}
		Obj.TryGetStringField(TEXT("signatureEn"), Bp.SignatureEn);
		Obj.TryGetStringField(TEXT("signatureDe"), Bp.SignatureDe);
		Obj.TryGetStringField(TEXT("roleEn"), Bp.RoleEn);
		Obj.TryGetStringField(TEXT("roleDe"), Bp.RoleDe);
		FString BehaviorStr;
		if (Obj.TryGetStringField(TEXT("behavior"), BehaviorStr)) { Bp.Behavior = ParseBehavior(BehaviorStr); }
		Obj.TryGetBoolField(TEXT("implementedCompanion"), Bp.bImplementedCompanion);
		Obj.TryGetBoolField(TEXT("hasRealLight"), Bp.bHasRealLight);
		Obj.TryGetNumberField(TEXT("maxRealLights"), Bp.MaxRealLights);
		Bp.MaxRealLights = FMath::Clamp(Bp.MaxRealLights, 0, MaxRealLightsValue);
		double CooldownD = 20.0;
		if (Obj.TryGetNumberField(TEXT("cooldownSeconds"), CooldownD)) { Bp.CooldownSeconds = static_cast<float>(CooldownD); }
		FString UnlockStr;
		if (Obj.TryGetStringField(TEXT("unlockSource"), UnlockStr)) { Bp.UnlockSource = FName(*UnlockStr); }
		Obj.TryGetStringField(TEXT("unlockHintEn"), Bp.UnlockHintEn);
		Obj.TryGetStringField(TEXT("unlockHintDe"), Bp.UnlockHintDe);

		const TArray<TSharedPtr<FJsonValue>>* AnchorsArr = nullptr;
		if (Obj.TryGetArrayField(TEXT("driveAnchorsCm"), AnchorsArr) && AnchorsArr)
		{
			for (const TSharedPtr<FJsonValue>& AVal : *AnchorsArr)
			{
				const TArray<TSharedPtr<FJsonValue>>* PairArr = nullptr;
				if (AVal.IsValid() && AVal->TryGetArray(PairArr) && PairArr && PairArr->Num() >= 2)
				{
					Bp.DriveAnchorsCm.Add(FVector2D((*PairArr)[0]->AsNumber(), (*PairArr)[1]->AsNumber()));
				}
			}
		}

		const TArray<TSharedPtr<FJsonValue>>* SwapsArr = nullptr;
		if (Obj.TryGetArrayField(TEXT("swapSlots"), SwapsArr) && SwapsArr)
		{
			for (const TSharedPtr<FJsonValue>& SVal : *SwapsArr)
			{
				const TSharedPtr<FJsonObject>* SObjPtr = nullptr;
				if (!SVal.IsValid() || !SVal->TryGetObject(SObjPtr) || !SObjPtr || !SObjPtr->IsValid())
				{
					continue;
				}
				const FJsonObject& SObj = *(*SObjPtr);
				FOutpostDroneSwapSlotDef Slot;
				FString SlotIdStr, SeriesStr, DefPartStr;
				if (SObj.TryGetStringField(TEXT("slotId"), SlotIdStr)) { Slot.SlotId = FName(*SlotIdStr); }
				if (SObj.TryGetStringField(TEXT("series"), SeriesStr)) { Slot.Series = FName(*SeriesStr); }
				if (SObj.TryGetStringField(TEXT("defaultPartId"), DefPartStr)) { Slot.DefaultPartId = FName(*DefPartStr); }
				TArray<FString> AllowedStrs;
				if (SObj.TryGetStringArrayField(TEXT("allowedPartIds"), AllowedStrs))
				{
					for (const FString& AS : AllowedStrs)
					{
						if (!AS.IsEmpty()) { Slot.AllowedPartIds.AddUnique(FName(*AS)); }
					}
				}
				if (!Slot.SlotId.IsNone())
				{
					Bp.SwapSlots.Add(MoveTemp(Slot));
				}
			}
		}

		const TArray<TSharedPtr<FJsonValue>>* OrigArr = nullptr;
		if (Obj.TryGetArrayField(TEXT("originalIngredients"), OrigArr) && OrigArr)
		{
			for (const TSharedPtr<FJsonValue>& IVal : *OrigArr)
			{
				const TSharedPtr<FJsonObject>* IObjPtr = nullptr;
				if (IVal.IsValid() && IVal->TryGetObject(IObjPtr) && IObjPtr && IObjPtr->IsValid())
				{
					FString IngId;
					int32 Cnt = 1;
					if ((*IObjPtr)->TryGetStringField(TEXT("id"), IngId) && !IngId.IsEmpty())
					{
						(*IObjPtr)->TryGetNumberField(TEXT("count"), Cnt);
						Bp.OriginalIngredients.Add({ FName(*IngId), FMath::Max(1, Cnt) });
					}
				}
			}
		}

		const TArray<TSharedPtr<FJsonValue>>* CostArr = nullptr;
		if (Obj.TryGetArrayField(TEXT("provisionalCost"), CostArr) && CostArr)
		{
			for (const TSharedPtr<FJsonValue>& CVal : *CostArr)
			{
				const TSharedPtr<FJsonObject>* CObjPtr = nullptr;
				if (CVal.IsValid() && CVal->TryGetObject(CObjPtr) && CObjPtr && CObjPtr->IsValid())
				{
					FString DefId;
					int32 Cnt = 1;
					if ((*CObjPtr)->TryGetStringField(TEXT("defId"), DefId) && !DefId.IsEmpty())
					{
						(*CObjPtr)->TryGetNumberField(TEXT("count"), Cnt);
						Bp.ProvisionalCost.Add({ FName(*DefId), FMath::Max(1, Cnt) });
					}
				}
			}
		}

		const TSharedPtr<FJsonObject>* ModelObj = nullptr;
		if (Obj.TryGetObjectField(TEXT("model"), ModelObj) && ModelObj && ModelObj->IsValid())
		{
			const FJsonObject& MObj = *(*ModelObj);
			MObj.TryGetBoolField(TEXT("modelExported"), Bp.Model.bModelExported);
			MObj.TryGetStringField(TEXT("frameMeshPath"), Bp.Model.FrameMeshPath);
			MObj.TryGetStringField(TEXT("skyMeshPath"), Bp.Model.SkyMeshPath);
			FString LightBone, MuzzleBone;
			if (MObj.TryGetStringField(TEXT("lightSocketBone"), LightBone) && !LightBone.IsEmpty())
			{
				Bp.Model.LightSocketBone = FName(*LightBone);
			}
			if (MObj.TryGetStringField(TEXT("muzzleSocketBone"), MuzzleBone) && !MuzzleBone.IsEmpty())
			{
				Bp.Model.MuzzleSocketBone = FName(*MuzzleBone);
			}
			MObj.TryGetStringField(TEXT("weaponMeshPath"), Bp.Model.WeaponMeshPath);

			const TSharedPtr<FJsonObject>* PartMeshesObj = nullptr;
			if (MObj.TryGetObjectField(TEXT("partMeshPaths"), PartMeshesObj) && PartMeshesObj && PartMeshesObj->IsValid())
			{
				for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*PartMeshesObj)->Values)
				{
					FString PathStr;
					if (Pair.Value.IsValid() && Pair.Value->TryGetString(PathStr) && !PathStr.IsEmpty())
					{
						Bp.Model.PartMeshPaths.Add(FName(*Pair.Key), PathStr);
					}
				}
			}

			const TSharedPtr<FJsonObject>* VarMeshesObj = nullptr;
			if (MObj.TryGetObjectField(TEXT("variantMeshPaths"), VarMeshesObj) && VarMeshesObj && VarMeshesObj->IsValid())
			{
				for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*VarMeshesObj)->Values)
				{
					FString PathStr;
					if (Pair.Value.IsValid() && Pair.Value->TryGetString(PathStr) && !PathStr.IsEmpty())
					{
						Bp.Model.VariantMeshPaths.Add(FName(*Pair.Key), PathStr);
					}
				}
			}

			const TSharedPtr<FJsonObject>* ClipsObj = nullptr;
			if (MObj.TryGetObjectField(TEXT("clipPaths"), ClipsObj) && ClipsObj && ClipsObj->IsValid())
			{
				for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*ClipsObj)->Values)
				{
					FString PathStr;
					if (Pair.Value.IsValid() && Pair.Value->TryGetString(PathStr) && !PathStr.IsEmpty())
					{
						Bp.Model.ClipPaths.Add(FName(*Pair.Key), PathStr);
					}
				}
			}
		}

		const int32 NewIdx = BlueprintList.Add(MoveTemp(Bp));
		BlueprintIndexById.Add(BlueprintList[NewIdx].Id, NewIdx);
		if (!BlueprintList[NewIdx].ItemDefId.IsNone())
		{
			BlueprintIndexByItemDefId.Add(BlueprintList[NewIdx].ItemDefId, NewIdx);
		}
	}

	bLoaded = BlueprintList.Num() > 0 && PartsById.Num() > 0;
	if (!bLoaded && OutError)
	{
		*OutError = TEXT("No drone blueprints or parts loaded");
	}
	return bLoaded;
}
