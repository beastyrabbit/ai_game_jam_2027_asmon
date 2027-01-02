#include "OutpostEvents.h"

#include "CollisionQueryParams.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameStateBase.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "NavigationSystem.h"
#include "OutpostAudio.h"
#include "OutpostGameMode.h"
#include "OutpostGate.h"
#include "OutpostScene.h"
#include "OutpostShapes.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	bool EventsReadVec3(const FJsonObject& Obj, const TCHAR* Field, FVector& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (!Obj.TryGetArrayField(Field, Arr) || !Arr || Arr->Num() != 3)
		{
			return false;
		}
		double X = 0.0, Y = 0.0, Z = 0.0;
		if (!(*Arr)[0]->TryGetNumber(X) || !(*Arr)[1]->TryGetNumber(Y) || !(*Arr)[2]->TryGetNumber(Z))
		{
			return false;
		}
		Out = FVector(X, Y, Z);
		return true;
	}

	bool IsSafeEvacuationSpot(
		UWorld* World,
		ACharacter* Char,
		const FVector& CurrentPos,
		FVector& InOutCandidate,
		const FBox& HazardBox)
	{
		if (!World || !Char)
		{
			return false;
		}
		if (!World->FindTeleportSpot(Char, InOutCandidate, Char->GetActorRotation()))
		{
			return false;
		}
		if (HazardBox.IsInside(InOutCandidate))
		{
			return false;
		}

		// 1. Ground check: candidate MUST have walkable static ground beneath it (never teleport into void/pit).
		FCollisionQueryParams GroundQuery(SCENE_QUERY_STAT(OutpostEventGround), false, Char);
		FHitResult GroundHit;
		const FVector TraceTop = InOutCandidate + FVector(0.f, 0.f, 60.f);
		const FVector TraceBottom = InOutCandidate - FVector(0.f, 0.f, 260.f);
		if (!World->LineTraceSingleByChannel(GroundHit, TraceTop, TraceBottom, ECC_WorldStatic, GroundQuery)
			|| !GroundHit.bBlockingHit
			|| GroundHit.ImpactNormal.Z < 0.5f)
		{
			return false;
		}

		// 2. Clear-path check: verify an unobstructed static path from CurrentPos to Candidate (direct or 2-segment corner step)
		//    so characters are never teleported through closed walls/doors into unreachable rooms.
		FCollisionQueryParams PathQuery(SCENE_QUERY_STAT(OutpostEventPath), false, Char);
		const FVector StartEye = CurrentPos + FVector(0.f, 0.f, 50.f);
		const FVector EndEye = InOutCandidate + FVector(0.f, 0.f, 50.f);
		if (!World->LineTraceTestByChannel(StartEye, EndEye, ECC_WorldStatic, PathQuery))
		{
			return true;
		}
		// Allow stepping around a partial obstacle via one orthogonal midpoint (e.g. stepping back then sideways).
		const FVector MidA(InOutCandidate.X, CurrentPos.Y, FMath::Max(StartEye.Z, EndEye.Z));
		const FVector MidB(CurrentPos.X, InOutCandidate.Y, FMath::Max(StartEye.Z, EndEye.Z));
		const bool bViaA = !World->LineTraceTestByChannel(StartEye, MidA, ECC_WorldStatic, PathQuery)
			&& !World->LineTraceTestByChannel(MidA, EndEye, ECC_WorldStatic, PathQuery);
		const bool bViaB = !World->LineTraceTestByChannel(StartEye, MidB, ECC_WorldStatic, PathQuery)
			&& !World->LineTraceTestByChannel(MidB, EndEye, ECC_WorldStatic, PathQuery);
		return bViaA || bViaB;
	}

	void CmdLukeOeffnen(const TArray<FString>&, UWorld* World)
	{
		if (!AOutpostEvents::luke_oeffnen(World))
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.luke_oeffnen must be executed on the server"));
		}
	}

	void CmdRaeumerSchieben(const TArray<FString>&, UWorld* World)
	{
		if (!AOutpostEvents::raeumer_schieben(World))
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.raeumer_schieben must be executed on the server"));
		}
	}

	void CmdUhrStarten(const TArray<FString>&, UWorld* World)
	{
		if (!AOutpostEvents::uhr_starten(World))
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.uhr_starten must be executed on the server"));
		}
	}

	void CmdGlockeSchlagen(const TArray<FString>& Args, UWorld* World)
	{
		const int32 Strikes = Args.Num() > 0 ? FMath::Clamp(FCString::Atoi(*Args[0]), 1, 3) : 1;
		if (!AOutpostEvents::glocke_schlagen(World, Strikes))
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.glocke_schlagen must be executed on the server"));
		}
	}

	void CmdBodenBrechen(const TArray<FString>&, UWorld* World)
	{
		if (!AOutpostEvents::boden_brechen(World))
		{
			UE_LOG(LogTemp, Warning, TEXT("outpost.boden_brechen must be executed on the server"));
		}
	}

	FAutoConsoleCommandWithWorldAndArgs CommandLukeOeffnen(
		TEXT("outpost.luke_oeffnen"),
		TEXT("Triggers the landing capsule hatch opening (39 keyframes) on the server"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdLukeOeffnen));

	FAutoConsoleCommandWithWorldAndArgs CommandRaeumerSchieben(
		TEXT("outpost.raeumer_schieben"),
		TEXT("Triggers the bulldozer pushing A1 tree west by a1PushCm on the server"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdRaeumerSchieben));

	FAutoConsoleCommandWithWorldAndArgs CommandUhrStarten(
		TEXT("outpost.uhr_starten"),
		TEXT("Starts the repaired clocktower hands from 04:10 and enables uhrlicht on the server"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdUhrStarten));

	FAutoConsoleCommandWithWorldAndArgs CommandGlockeSchlagen(
		TEXT("outpost.glocke_schlagen"),
		TEXT("Swings the clocktower bell clapper for 1..3 strikes on the server: outpost.glocke_schlagen [1|2|3]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdGlockeSchlagen));

	FAutoConsoleCommandWithWorldAndArgs CommandBodenBrechen(
		TEXT("outpost.boden_brechen"),
		TEXT("Collapses bodenplatte_porter, shows bruch debris, and rebuilds enemy NavMesh on the server"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CmdBodenBrechen));
}

namespace OutpostEventRules
{
	void EvaluateHatchPose(
		const TArray<FOutpostHatchKey>& Keys,
		bool bTriggered,
		double ElapsedSeconds,
		FVector& OutPosCm,
		float& OutRollDeg,
		bool& bOutCollisionActive)
	{
		if (Keys.IsEmpty())
		{
			OutPosCm = FVector(-3800.f, -21567.f, 835.3f);
			OutRollDeg = bTriggered ? 90.f : 0.f;
			bOutCollisionActive = bTriggered;
			return;
		}
		if (!bTriggered || ElapsedSeconds <= 0.0)
		{
			OutPosCm = Keys[0].PosCm;
			OutRollDeg = Keys[0].RollDeg;
			bOutCollisionActive = false;
			return;
		}
		const FOutpostHatchKey& Last = Keys.Last();
		if (ElapsedSeconds >= static_cast<double>(Last.Seconds))
		{
			OutPosCm = Last.PosCm;
			OutRollDeg = Last.RollDeg;
			bOutCollisionActive = true;
			return;
		}

		// Find surrounding keyframes and interpolate linearly.
		const float T = static_cast<float>(ElapsedSeconds);
		for (int32 i = 0; i + 1 < Keys.Num(); ++i)
		{
			const FOutpostHatchKey& A = Keys[i];
			const FOutpostHatchKey& B = Keys[i + 1];
			if (T >= A.Seconds && T <= B.Seconds)
			{
				const float Span = FMath::Max(1e-5f, B.Seconds - A.Seconds);
				const float Alpha = FMath::Clamp((T - A.Seconds) / Span, 0.f, 1.f);
				OutPosCm = FMath::Lerp(A.PosCm, B.PosCm, Alpha);
				OutRollDeg = FMath::Lerp(A.RollDeg, B.RollDeg, Alpha);
				bOutCollisionActive = false;
				return;
			}
		}

		OutPosCm = Last.PosCm;
		OutRollDeg = Last.RollDeg;
		bOutCollisionActive = true;
	}

	float EvaluateRaeumerPushProgress(bool bTriggered, double ElapsedSeconds, float DurationSeconds)
	{
		if (!bTriggered || ElapsedSeconds <= 0.0)
		{
			return 0.f;
		}
		const float Raw = FMath::Clamp(static_cast<float>(ElapsedSeconds) / FMath::Max(0.1f, DurationSeconds), 0.f, 1.f);
		return FMath::SmoothStep(0.f, 1.f, Raw);
	}

	void EvaluateTrackLinkPose(
		const FOutpostRaeumerTrackConfig& Track,
		float StartDistanceCm,
		float TravelDistanceCm,
		float& OutLocalXCm,
		float& OutLocalZCm,
		float& OutUnrealPitchDeg)
	{
		const float Straight = FMath::Max(1.f, Track.FrontXCm - Track.RearXCm);
		const float Radius = FMath::Max(1.f, Track.RadiusCm);
		const float Arc = PI * Radius;
		const float Loop = Track.LoopCm > 1.f ? Track.LoopCm : (2.f * Straight + 2.f * Arc);

		float S = FMath::Fmod(StartDistanceCm + TravelDistanceCm, Loop);
		if (S < 0.f)
		{
			S += Loop;
		}

		float AngleRad = 0.f;
		if (S <= Straight)
		{
			// Top straight: rear wheel to front wheel
			OutLocalXCm = Track.RearXCm + S;
			OutLocalZCm = Track.CenterZCm + Radius;
			AngleRad = 0.f;
		}
		else if (S <= Straight + Arc)
		{
			// Front semicircle: top -> bottom
			const float Theta = (S - Straight) / Radius;
			OutLocalXCm = Track.FrontXCm + Radius * FMath::Sin(Theta);
			OutLocalZCm = Track.CenterZCm + Radius * FMath::Cos(Theta);
			AngleRad = Theta;
		}
		else if (S <= 2.f * Straight + Arc)
		{
			// Bottom straight: front wheel to rear wheel
			const float Back = S - (Straight + Arc);
			OutLocalXCm = Track.FrontXCm - Back;
			OutLocalZCm = Track.CenterZCm - Radius;
			AngleRad = PI;
		}
		else
		{
			// Rear semicircle: bottom -> top
			const float Theta = PI + (S - (2.f * Straight + Arc)) / Radius;
			OutLocalXCm = Track.RearXCm + Radius * FMath::Sin(Theta);
			OutLocalZCm = Track.CenterZCm + Radius * FMath::Cos(Theta);
			AngleRad = Theta;
		}

		// Per raeumer.md: Unreal pitch equals negative total loop angle in degrees.
		OutUnrealPitchDeg = -FMath::RadiansToDegrees(AngleRad);
	}

	void EvaluateRaeumerLiftPose(
		const FOutpostRaeumerLiftConfig& Lift,
		float LiftRad,
		float& OutArmPitchDeg,
		float& OutBladeLocalXCm,
		float& OutBladeLocalZCm)
	{
		const float ClampedRad = FMath::Clamp(LiftRad, 0.f, Lift.MaxRad);
		OutArmPitchDeg = FMath::RadiansToDegrees(ClampedRad);
		OutBladeLocalXCm = Lift.PivotXCm + Lift.ArmLengthCm * FMath::Cos(ClampedRad);
		OutBladeLocalZCm = Lift.PivotZCm + Lift.ArmLengthCm * FMath::Sin(ClampedRad);
	}

	float EvaluatePrayerStripPitchDeg(const FOutpostRaeumerPaperConfig& Paper, double ServerTimeSeconds, float PhaseRad)
	{
		const double Period = FMath::Max(0.05, static_cast<double>(Paper.PeriodSeconds));
		const double AngleRad = static_cast<double>(Paper.BiasRad)
			+ static_cast<double>(Paper.AmplitudeRad) * FMath::Sin((2.0 * PI * ServerTimeSeconds) / Period + static_cast<double>(PhaseRad));
		return -FMath::RadiansToDegrees(static_cast<float>(AngleRad));
	}

	float EvaluateClapperAngleDeg(double ElapsedSeconds, int32 Strikes, float AmplitudeDeg, float CycleSeconds)
	{
		if (Strikes <= 0 || ElapsedSeconds < 0.0 || CycleSeconds <= 0.05f)
		{
			return 0.f;
		}
		const float ActiveDur = static_cast<float>(Strikes) * CycleSeconds;
		const float TailDur = CycleSeconds * 0.5f;
		const float TotalDur = ActiveDur + TailDur;
		const float T = static_cast<float>(ElapsedSeconds);
		if (T >= TotalDur)
		{
			return 0.f;
		}
		float Envelope = 1.f;
		if (T < CycleSeconds * 0.15f)
		{
			Envelope = T / (CycleSeconds * 0.15f);
		}
		else if (T > ActiveDur)
		{
			Envelope = 1.f - (T - ActiveDur) / TailDur;
		}
		return AmplitudeDeg * Envelope * FMath::Sin((2.f * PI * T) / CycleSeconds);
	}

	float EvaluateClockHandDeltaDeg(bool bStarted, double ElapsedSeconds, float RateDegPerSec)
	{
		if (!bStarted || ElapsedSeconds <= 0.0)
		{
			return 0.f;
		}
		return static_cast<float>(FMath::Fmod(ElapsedSeconds * static_cast<double>(RateDegPerSec), 360.0));
	}

	bool EvaluateCosmeticDebris(double ElapsedSeconds, int32 PieceIndex, FVector& OutRelativeOffsetCm, FRotator& OutRotation)
	{
		if (ElapsedSeconds < 0.0 || ElapsedSeconds >= static_cast<double>(FloorDebrisFallSeconds))
		{
			return false;
		}
		const float T = static_cast<float>(ElapsedSeconds);
		const float Seed = static_cast<float>((PieceIndex % 10) - 4.5f);
		const float Delay = (PieceIndex % 4) * 0.06f;
		const float FallT = FMath::Max(0.f, T - Delay);
		const float XOff = Seed * 75.f + FMath::Sin(PieceIndex * 1.7f) * 35.f * FallT;
		const float YOff = ((PieceIndex % 3) - 1.f) * 90.f + FMath::Cos(PieceIndex * 2.3f) * 30.f * FallT;
		const float ZOff = -0.5f * 980.f * FallT * FallT;
		OutRelativeOffsetCm = FVector(XOff, YOff, ZOff);
		OutRotation = FRotator(FallT * (140.f + PieceIndex * 19.f), FallT * (95.f - PieceIndex * 13.f), FallT * 110.f);
		return true;
	}

	FBox ComputeRaeumerHazardBox(const FVector& MarkerPosCm, const FVector& PushOffsetCm)
	{
		const FVector Center = MarkerPosCm + PushOffsetCm;
		return FBox(Center + FVector(-1400.f, -650.f, -100.f), Center + FVector(350.f, 650.f, 550.f));
	}

	FBox ComputeHatchRestHazardBox(const FVector& HatchRestPosCm)
	{
		return FBox(HatchRestPosCm + FVector(-190.f, -190.f, -130.f), HatchRestPosCm + FVector(190.f, 190.f, 170.f));
	}

	bool ParseLandingEventData(
		const FString& LandingJsonPath,
		TArray<FOutpostHatchKey>& OutHatchKeys,
		TArray<FOutpostLandingEffectAnchor>& OutEffects,
		FVector& OutA1PushCm,
		FString* OutError)
	{
		OutHatchKeys.Reset();
		OutEffects.Reset();
		OutA1PushCm = FVector(-350.f, 0.f, 0.f);

		FString JsonText;
		if (!FFileHelper::LoadFileToString(JsonText, *LandingJsonPath))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Cannot read '%s'"), *LandingJsonPath); }
			return false;
		}
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
		if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Invalid JSON in '%s'"), *LandingJsonPath); }
			return false;
		}

		const TSharedPtr<FJsonObject>* HatchObj = nullptr;
		const TArray<TSharedPtr<FJsonValue>>* KeysArr = nullptr;
		if (!Root->TryGetObjectField(TEXT("hatch"), HatchObj) || !HatchObj || !HatchObj->IsValid()
			|| !(*HatchObj)->TryGetArrayField(TEXT("keys"), KeysArr) || !KeysArr || KeysArr->IsEmpty())
		{
			if (OutError) { *OutError = TEXT("landing/szene.json missing hatch.keys"); }
			return false;
		}
		OutHatchKeys.Reserve(KeysArr->Num());
		for (const TSharedPtr<FJsonValue>& Val : *KeysArr)
		{
			const TSharedPtr<FJsonObject>* KObj = nullptr;
			if (!Val.IsValid() || !Val->TryGetObject(KObj) || !KObj || !KObj->IsValid())
			{
				continue;
			}
			FOutpostHatchKey Key;
			double Sec = 0.0, Roll = 0.0;
			if ((*KObj)->TryGetNumberField(TEXT("seconds"), Sec)
				&& EventsReadVec3(**KObj, TEXT("cm"), Key.PosCm)
				&& (*KObj)->TryGetNumberField(TEXT("roll"), Roll))
			{
				Key.Seconds = static_cast<float>(Sec);
				Key.RollDeg = static_cast<float>(Roll);
				OutHatchKeys.Add(Key);
			}
		}

		const TArray<TSharedPtr<FJsonValue>>* EffectsArr = nullptr;
		if (Root->TryGetArrayField(TEXT("effects"), EffectsArr) && EffectsArr)
		{
			OutEffects.Reserve(EffectsArr->Num());
			for (const TSharedPtr<FJsonValue>& Val : *EffectsArr)
			{
				const TSharedPtr<FJsonObject>* EObj = nullptr;
				if (!Val.IsValid() || !Val->TryGetObject(EObj) || !EObj || !EObj->IsValid())
				{
					continue;
				}
				FOutpostLandingEffectAnchor Anchor;
				FString TypeStr;
				double Yaw = 0.0;
				bool bPersist = false;
				if ((*EObj)->TryGetStringField(TEXT("type"), TypeStr) && EventsReadVec3(**EObj, TEXT("cm"), Anchor.PosCm))
				{
					Anchor.Type = FName(*TypeStr);
					(*EObj)->TryGetNumberField(TEXT("yaw"), Yaw);
					(*EObj)->TryGetBoolField(TEXT("persistent"), bPersist);
					Anchor.YawDeg = static_cast<float>(Yaw);
					Anchor.bPersistent = bPersist;
					OutEffects.Add(Anchor);
				}
			}
		}

		EventsReadVec3(*Root, TEXT("a1PushCm"), OutA1PushCm);
		return !OutHatchKeys.IsEmpty();
	}

	bool ParseRaeumerEventData(
		const FString& RaeumerJsonPath,
		FOutpostRaeumerTrackConfig& OutTrack,
		FOutpostRaeumerLiftConfig& OutLift,
		FOutpostRaeumerPaperConfig& OutPaper,
		FString* OutError)
	{
		FString JsonText;
		if (!FFileHelper::LoadFileToString(JsonText, *RaeumerJsonPath))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Cannot read '%s'"), *RaeumerJsonPath); }
			return false;
		}
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
		if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Invalid JSON in '%s'"), *RaeumerJsonPath); }
			return false;
		}

		const TSharedPtr<FJsonObject>* TrackObj = nullptr;
		if (Root->TryGetObjectField(TEXT("track"), TrackObj) && TrackObj && TrackObj->IsValid())
		{
			double V = 0.0;
			if ((*TrackObj)->TryGetNumberField(TEXT("rearXcm"), V)) { OutTrack.RearXCm = static_cast<float>(V); }
			if ((*TrackObj)->TryGetNumberField(TEXT("frontXcm"), V)) { OutTrack.FrontXCm = static_cast<float>(V); }
			if ((*TrackObj)->TryGetNumberField(TEXT("centerZcm"), V)) { OutTrack.CenterZCm = static_cast<float>(V); }
			if ((*TrackObj)->TryGetNumberField(TEXT("radiusCm"), V)) { OutTrack.RadiusCm = static_cast<float>(V); }
			if ((*TrackObj)->TryGetNumberField(TEXT("loopCm"), V)) { OutTrack.LoopCm = static_cast<float>(V); }
			int32 Links = 44;
			if ((*TrackObj)->TryGetNumberField(TEXT("linksPerSide"), Links)) { OutTrack.LinksPerSide = Links; }
		}

		const TSharedPtr<FJsonObject>* LiftObj = nullptr;
		if (Root->TryGetObjectField(TEXT("lift"), LiftObj) && LiftObj && LiftObj->IsValid())
		{
			double V = 0.0;
			if ((*LiftObj)->TryGetNumberField(TEXT("pivotXcm"), V)) { OutLift.PivotXCm = static_cast<float>(V); }
			if ((*LiftObj)->TryGetNumberField(TEXT("pivotZcm"), V)) { OutLift.PivotZCm = static_cast<float>(V); }
			if ((*LiftObj)->TryGetNumberField(TEXT("armLengthCm"), V)) { OutLift.ArmLengthCm = static_cast<float>(V); }
			if ((*LiftObj)->TryGetNumberField(TEXT("maxRad"), V)) { OutLift.MaxRad = static_cast<float>(V); }
		}

		const TSharedPtr<FJsonObject>* PaperObj = nullptr;
		if (Root->TryGetObjectField(TEXT("paper"), PaperObj) && PaperObj && PaperObj->IsValid())
		{
			double V = 0.0;
			if ((*PaperObj)->TryGetNumberField(TEXT("amplitudeRad"), V)) { OutPaper.AmplitudeRad = static_cast<float>(V); }
			if ((*PaperObj)->TryGetNumberField(TEXT("biasRad"), V)) { OutPaper.BiasRad = static_cast<float>(V); }
			if ((*PaperObj)->TryGetNumberField(TEXT("periodSeconds"), V)) { OutPaper.PeriodSeconds = static_cast<float>(V); }
		}
		return true;
	}

	bool ParseClockEventData(const FString& BastionJsonPath, FOutpostClockConfig& OutClock, FString* OutError)
	{
		FString JsonText;
		if (!FFileHelper::LoadFileToString(JsonText, *BastionJsonPath))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Cannot read '%s'"), *BastionJsonPath); }
			return false;
		}
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
		if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Invalid JSON in '%s'"), *BastionJsonPath); }
			return false;
		}
		const TSharedPtr<FJsonObject>* ClockObj = nullptr;
		if (!Root->TryGetObjectField(TEXT("clock"), ClockObj) || !ClockObj || !ClockObj->IsValid())
		{
			if (OutError) { *OutError = TEXT("bastion/szene.json missing clock"); }
			return false;
		}
		const TArray<TSharedPtr<FJsonValue>>* RatesArr = nullptr;
		if ((*ClockObj)->TryGetArrayField(TEXT("rateDegreesPerSecond"), RatesArr) && RatesArr && RatesArr->Num() >= 3)
		{
			double MinR = 0.1, HourR = 0.0083333333;
			if ((*RatesArr)[1]->TryGetNumber(MinR)) { OutClock.MinuteDegPerSec = static_cast<float>(MinR); }
			if ((*RatesArr)[2]->TryGetNumber(HourR)) { OutClock.HourDegPerSec = static_cast<float>(HourR); }
		}
		const TSharedPtr<FJsonObject>* ClapperObj = nullptr;
		if ((*ClockObj)->TryGetObjectField(TEXT("clapper"), ClapperObj) && ClapperObj && ClapperObj->IsValid())
		{
			double Amp = 24.0, Cyc = 1.68;
			if ((*ClapperObj)->TryGetNumberField(TEXT("amplitudeDegrees"), Amp)) { OutClock.ClapperAmplitudeDeg = static_cast<float>(Amp); }
			if ((*ClapperObj)->TryGetNumberField(TEXT("cycleSeconds"), Cyc)) { OutClock.ClapperCycleSeconds = static_cast<float>(Cyc); }
		}
		return true;
	}

	bool ParseCollapseEventData(const FString& DescentJsonPath, FOutpostCollapseConfig& OutCollapse, FString* OutError)
	{
		OutCollapse = FOutpostCollapseConfig();
		FString JsonText;
		if (!FFileHelper::LoadFileToString(JsonText, *DescentJsonPath))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Cannot read '%s'"), *DescentJsonPath); }
			return false;
		}
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
		if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Invalid JSON in '%s'"), *DescentJsonPath); }
			return false;
		}
		const TSharedPtr<FJsonObject>* ColObj = nullptr;
		if (!Root->TryGetObjectField(TEXT("collapse"), ColObj) || !ColObj || !ColObj->IsValid())
		{
			if (OutError) { *OutError = TEXT("descent/szene.json missing collapse"); }
			return false;
		}
		TArray<FString> Strings;
		if ((*ColObj)->TryGetStringArrayField(TEXT("hide"), Strings))
		{
			for (const FString& S : Strings) { OutCollapse.HideZones.Add(FName(*S)); }
		}
		Strings.Reset();
		if ((*ColObj)->TryGetStringArrayField(TEXT("show"), Strings))
		{
			for (const FString& S : Strings) { OutCollapse.ShowSwitches.Add(FName(*S)); }
		}
		Strings.Reset();
		if ((*ColObj)->TryGetStringArrayField(TEXT("disableCollision"), Strings))
		{
			for (const FString& S : Strings) { OutCollapse.DisableCollisionZones.Add(FName(*S)); }
		}
		return !OutCollapse.HideZones.IsEmpty();
	}
}

AOutpostEvents::AOutpostEvents()
{
	OutpostShapes::RequireAssets();
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("EventsRoot"));
	RootComponent->SetMobility(EComponentMobility::Movable);
}

bool AOutpostEvents::IsAuthoritativeServer() const
{
	// AOutpostEvents is spawned locally per world by AOutpostArena (bReplicates=false), so HasAuthority() alone is true on NM_Client!
	// Explicitly exclude NM_Client so clients NEVER relocate characters or mutate authoritative collision/NavMesh.
	const UWorld* World = GetWorld();
	return World != nullptr && World->GetNetMode() != NM_Client && HasAuthority();
}

double AOutpostEvents::GetSharedServerTime() const
{
	const UWorld* World = GetWorld();
	const AGameStateBase* GS = World ? World->GetGameState() : nullptr;
	return GS ? GS->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
}

void AOutpostEvents::InitializeEvents(AOutpostScene* InScene)
{
	if (bInitialized)
	{
		return;
	}
	bInitialized = true;
	SceneRef = InScene;

	const FString WorldDir = FPaths::ProjectContentDir() / TEXT("Data/World");
	FString Err;
	if (!OutpostEventRules::ParseLandingEventData(WorldDir / TEXT("landing/szene.json"), HatchKeys, LandingEffects, A1PushCm, &Err))
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost events: %s"), *Err);
	}
	if (!OutpostEventRules::ParseRaeumerEventData(WorldDir / TEXT("raeumer/raeumer.json"), TrackCfg, LiftCfg, PaperCfg, &Err))
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost events: %s"), *Err);
	}
	if (!OutpostEventRules::ParseClockEventData(WorldDir / TEXT("bastion/szene.json"), ClockCfg, &Err))
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost events: %s"), *Err);
	}
	if (!OutpostEventRules::ParseCollapseEventData(WorldDir / TEXT("descent/szene.json"), CollapseCfg, &Err))
	{
		UE_LOG(LogTemp, Warning, TEXT("outpost events: %s"), *Err);
	}

	BuildEffectAnchors();

	if (const AOutpostGameState* GS = GetWorld() ? GetWorld()->GetGameState<AOutpostGameState>() : nullptr)
	{
		SyncFromReplicatedState(GS->GetWorldEventsState());
	}
	else
	{
		SyncFromReplicatedState(ReplicatedState);
	}
}

void AOutpostEvents::BuildEffectAnchors()
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	for (int32 i = 0; i < LandingEffects.Num(); ++i)
	{
		const FOutpostLandingEffectAnchor& Def = LandingEffects[i];
		USceneComponent* Anchor = NewObject<USceneComponent>(this);
		Anchor->SetMobility(EComponentMobility::Static);
		Anchor->SetupAttachment(RootComponent);
		Anchor->SetWorldLocationAndRotation(Def.PosCm, FRotator(0.f, Def.YawDeg, 0.f));
		Anchor->ComponentTags.Add(FName(*(FString(TEXT("OutpostEffect:")) + Def.Type.ToString())));
		if (Def.bPersistent)
		{
			Anchor->ComponentTags.Add(TEXT("OutpostEffectPersistent"));
		}
		Anchor->SetVisibility(false);
		Anchor->RegisterComponent();
		EffectAnchorComponents.Add(Anchor);
	}
}

void AOutpostEvents::SpawnCosmeticDebris()
{
	if (GetNetMode() == NM_DedicatedServer || !CosmeticDebrisComponents.IsEmpty())
	{
		return;
	}
	const FLinearColor DebrisColor(0.36f, 0.34f, 0.31f);
	const FVector BaseOrigin(-4600.f, 0.f, -20.f);
	for (int32 i = 0; i < 10; ++i)
	{
		const FVector Size(38.f + (i % 3) * 18.f, 34.f + ((i + 1) % 3) * 16.f, 22.f + (i % 2) * 14.f);
		UStaticMeshComponent* Piece = OutpostShapes::Add(this, RootComponent, OutpostShapes::EShape::Cube, BaseOrigin, Size, DebrisColor);
		Piece->SetMobility(EComponentMobility::Movable);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCanEverAffectNavigation(false);
		Piece->SetVisibility(false);
		CosmeticDebrisComponents.Add(Piece);
	}
}

void AOutpostEvents::SyncFromReplicatedState(const FOutpostWorldEventsState& State)
{
	const FOutpostWorldEventsState Prev = ReplicatedState;
	ReplicatedState = State;
	if (GetNetMode() != NM_DedicatedServer)
	{
		if (Prev.HatchOpenStartTime < 0.0 && State.HatchOpenStartTime >= 0.0)
		{
			const FVector HatchLoc = HatchKeys.IsEmpty() ? GetActorLocation() : HatchKeys[0].PosCm;
			UOutpostAudio::PlayCue(this, FName(TEXT("world_door_open")), &HatchLoc);
		}
		if (Prev.RaeumerPushStartTime < 0.0 && State.RaeumerPushStartTime >= 0.0)
		{
			const FVector BulldozerLoc = GetActorLocation();
			UOutpostAudio::PlayCue(this, FName(TEXT("world_bulldozer")), &BulldozerLoc);
		}
		if (State.BellRingSeq != Prev.BellRingSeq && State.BellRingStrikes > 0)
		{
			const FVector BellLoc(4200.f, -1200.f, 700.f);
			UOutpostAudio::PlayCue(this, FName(TEXT("world_clock_bell")), &BellLoc);
		}
	}
	EvaluateAtServerTimeForTests(GetSharedServerTime());
}

void AOutpostEvents::EvaluateAtServerTimeForTests(double OverrideServerTime)
{
	UpdateHatch(OverrideServerTime);
	UpdateRaeumer(OverrideServerTime);
	UpdateClockAndBell(OverrideServerTime);
	UpdateFloorCollapse(OverrideServerTime);
}

bool AOutpostEvents::PushCharactersClearOfHatch(const FVector& HatchRestPosCm, const UStaticMeshComponent* HatchComp)
{
	UWorld* World = GetWorld();
	if (!World || !IsAuthoritativeServer())
	{
		return true;
	}

	FBox HazardBox = OutpostEventRules::ComputeHatchRestHazardBox(HatchRestPosCm);
	if (HatchComp && HatchComp->GetStaticMesh())
	{
		HazardBox += HatchComp->Bounds.GetBox().ExpandBy(FVector(70.f, 70.f, 100.f));
	}

	// Candidate safe exit spots around the open hatch (every spot is verified for FindTeleportSpot, ground, and clear path).
	const TArray<FVector> SafeOffsets = {
		FVector(0.f, -260.f, 60.f),
		FVector(0.f,  260.f, 60.f),
		FVector(260.f, 0.f, 60.f),
		FVector(-260.f, 0.f, 60.f),
		FVector(240.f, -240.f, 80.f),
		FVector(240.f,  240.f, 80.f),
		FVector(-240.f, -240.f, 80.f),
		FVector(-240.f,  240.f, 80.f),
		FVector(0.f, -380.f, 90.f),
		FVector(0.f,  380.f, 90.f),
	};

	bool bAllClear = true;
	for (TActorIterator<ACharacter> It(World); It; ++It)
	{
		ACharacter* Char = *It;
		if (!Char || !HazardBox.IsInside(Char->GetActorLocation()))
		{
			continue;
		}
		const FVector Current = Char->GetActorLocation();
		bool bMoved = false;
		for (const FVector& Offset : SafeOffsets)
		{
			FVector Candidate = HatchRestPosCm + Offset;
			if (IsSafeEvacuationSpot(World, Char, Current, Candidate, HazardBox))
			{
				Char->SetActorLocation(Candidate, false, nullptr, ETeleportType::TeleportPhysics);
				bMoved = true;
				break;
			}
		}
		if (!bMoved)
		{
			// Never force an unverified teleport: hold hatch collision OFF until this character clears!
			bAllClear = false;
		}
	}
	return bAllClear;
}

void AOutpostEvents::UpdateHatch(double ServerTime)
{
	const bool bTriggered = ReplicatedState.HatchOpenStartTime >= 0.0;
	const double Elapsed = bTriggered ? FMath::Max(0.0, ServerTime - ReplicatedState.HatchOpenStartTime) : 0.0;

	FVector PosCm = FVector::ZeroVector;
	float RollDeg = 0.f;
	bool bWantCollision = false;
	OutpostEventRules::EvaluateHatchPose(HatchKeys, bTriggered, Elapsed, PosCm, RollDeg, bWantCollision);

	AOutpostScene* Scene = SceneRef.Get();
	UStaticMeshComponent* Hatch = Scene ? Scene->GetHatchComponent() : nullptr;

	if (Hatch)
	{
		Hatch->SetWorldLocationAndRotation(PosCm, FRotator(0.f, 0.f, RollDeg), false, nullptr, ETeleportType::TeleportPhysics);
	}

	// On the authoritative server ONLY (never NM_Client), evacuate characters BEFORE enabling hatch collision.
	// If no verified safe ground spot is free, defer enabling hatch collision until the area clears!
	bool bCanEnableCollision = bWantCollision;
	if (bWantCollision && !bHatchCollisionEnabled && IsAuthoritativeServer())
	{
		bCanEnableCollision = PushCharactersClearOfHatch(PosCm, Hatch);
	}

	bHatchCollisionEnabled = bCanEnableCollision;
	if (Hatch)
	{
		Hatch->SetCollisionEnabled(bCanEnableCollision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	}

	// Update steam/soot anchor visibility: transient steam fades after 4 s, persistent soot stays active.
	for (int32 i = 0; i < EffectAnchorComponents.Num() && i < LandingEffects.Num(); ++i)
	{
		if (USceneComponent* Anchor = EffectAnchorComponents[i])
		{
			const bool bActive = bTriggered && (LandingEffects[i].bPersistent || Elapsed < 4.0);
			Anchor->SetVisibility(bActive);
		}
	}
}

bool AOutpostEvents::PushCharactersClearOfRaeumer(const FVector& PushOffsetCm)
{
	UWorld* World = GetWorld();
	if (!World || !IsAuthoritativeServer())
	{
		return true;
	}
	const AOutpostScene* Scene = SceneRef.Get();
	if (!Scene)
	{
		return true;
	}
	const FVector BaseMarkerPos = Scene->GetRaeumerMarkerTransform().GetLocation();
	const FVector MarkerPos = BaseMarkerPos + PushOffsetCm;
	const FBox HazardBox = OutpostEventRules::ComputeRaeumerHazardBox(BaseMarkerPos, PushOffsetCm);

	bool bAllClear = true;
	for (TActorIterator<ACharacter> It(World); It; ++It)
	{
		ACharacter* Char = *It;
		if (!Char || !HazardBox.IsInside(Char->GetActorLocation()))
		{
			continue;
		}
		const FVector Current = Char->GetActorLocation();
		const float SideSign = (Current.Y >= MarkerPos.Y) ? 1.f : -1.f;
		const float OtherSign = -SideSign;

		// Try preferred side, opposite side, behind the bulldozer (+X east), then fixed roadside spots.
		// Every candidate MUST pass FindTeleportSpot + walkable ground + clear path!
		const TArray<FVector> Candidates = {
			FVector(Current.X, MarkerPos.Y + SideSign * 720.f, Current.Z + 30.f),
			FVector(Current.X, MarkerPos.Y + SideSign * 860.f, Current.Z + 40.f),
			FVector(Current.X, MarkerPos.Y + OtherSign * 720.f, Current.Z + 30.f),
			FVector(Current.X, MarkerPos.Y + OtherSign * 860.f, Current.Z + 40.f),
			MarkerPos + FVector(460.f, 0.f, 40.f),
			MarkerPos + FVector(560.f, SideSign * 240.f, 40.f),
			MarkerPos + FVector(560.f, OtherSign * 240.f, 40.f),
			BaseMarkerPos + FVector(520.f, SideSign * 850.f, 60.f),
			BaseMarkerPos + FVector(520.f, OtherSign * 850.f, 60.f),
		};

		bool bRelocated = false;
		for (FVector Candidate : Candidates)
		{
			if (IsSafeEvacuationSpot(World, Char, Current, Candidate, HazardBox))
			{
				Char->SetActorLocation(Candidate, false, nullptr, ETeleportType::TeleportPhysics);
				bRelocated = true;
				break;
			}
		}

		if (!bRelocated)
		{
			// Never force an unverified teleport: pause the bulldozer until a safe path opens!
			bAllClear = false;
		}
	}
	return bAllClear;
}

void AOutpostEvents::UpdateRaeumer(double ServerTime)
{
	AOutpostScene* Scene = SceneRef.Get();
	if (!Scene)
	{
		return;
	}
	const bool bTriggered = ReplicatedState.RaeumerPushStartTime >= 0.0;
	if (!bTriggered)
	{
		bRaeumerFinalPushCleared = false;
		bRaeumerPausedForSafety = false;
		RaeumerAppliedProgress = 0.f;
	}
	const double Elapsed = bTriggered ? FMath::Max(0.0, ServerTime - ReplicatedState.RaeumerPushStartTime) : 0.0;
	const float TargetProgress = OutpostEventRules::EvaluateRaeumerPushProgress(bTriggered, Elapsed);
	float EffectiveProgress = TargetProgress;

	if (bTriggered && TargetProgress > 0.f)
	{
		const bool bNeedsClearance = (TargetProgress < 1.f) || !bRaeumerFinalPushCleared;
		if (bNeedsClearance && IsAuthoritativeServer())
		{
			const FVector TargetOffsetCm = A1PushCm * TargetProgress;
			if (!PushCharactersClearOfRaeumer(TargetOffsetCm))
			{
				// Safety stop: hold bulldozer at its previous safe progress rather than pushing through a pinned player!
				bRaeumerPausedForSafety = true;
				EffectiveProgress = RaeumerAppliedProgress;
			}
			else
			{
				bRaeumerPausedForSafety = false;
				RaeumerAppliedProgress = TargetProgress;
				if (TargetProgress >= 1.f)
				{
					bRaeumerFinalPushCleared = true;
				}
			}
		}
		else
		{
			bRaeumerPausedForSafety = false;
			RaeumerAppliedProgress = TargetProgress;
		}
	}

	const FVector PushOffsetCm = A1PushCm * EffectiveProgress;
	const float TravelCm = static_cast<float>(PushOffsetCm.Size());

	// Smooth blade lift during push (raises cleanly up to maxRad while advancing, then settles slightly in cleared pose).
	const float LiftFactor = bTriggered ? FMath::Sin(EffectiveProgress * PI * 0.75f) : 0.f;
	const float LiftRad = LiftCfg.MaxRad * FMath::Clamp(LiftFactor, 0.f, 1.f);
	float ArmPitchDeg = 0.f, BladeX = 0.f, BladeZ = 0.f;
	OutpostEventRules::EvaluateRaeumerLiftPose(LiftCfg, LiftRad, ArmPitchDeg, BladeX, BladeZ);

	FTransform MovedMarker = Scene->GetRaeumerMarkerTransform();
	MovedMarker.AddToTranslation(PushOffsetCm);

	const bool bDedicated = GetNetMode() == NM_DedicatedServer;
	for (const AOutpostScene::FRaeumerPartHandle& Part : Scene->GetRaeumerParts())
	{
		if (!Part.Mesh)
		{
			continue;
		}
		FTransform LocalT = Part.LocalTransform;
		if (Part.MeshName == TEXT("SM_Raeumer_Kettenglied"))
		{
			if (bDedicated)
			{
				continue;
			}
			float LinkX = 0.f, LinkZ = 0.f, LinkPitch = 0.f;
			OutpostEventRules::EvaluateTrackLinkPose(TrackCfg, Part.StartDistanceCm, TravelCm, LinkX, LinkZ, LinkPitch);
			const FVector BaseLoc = LocalT.GetLocation();
			LocalT.SetLocation(FVector(LinkX, BaseLoc.Y, LinkZ));
			LocalT.SetRotation(FRotator(LinkPitch, 0.f, 0.f).Quaternion());
		}
		else if (Part.MeshName == TEXT("SM_Raeumer_Hubarm"))
		{
			LocalT.SetRotation(FRotator(ArmPitchDeg, 0.f, 0.f).Quaternion());
		}
		else if (Part.MeshName == TEXT("SM_Raeumer_Schild"))
		{
			const FVector BaseLoc = LocalT.GetLocation();
			LocalT.SetLocation(FVector(BladeX, BaseLoc.Y, BladeZ));
			LocalT.SetRotation(FQuat::Identity); // Blade stays upright per raeumer.md
		}
		else if (Part.MeshName == TEXT("SM_Raeumer_Gebet"))
		{
			if (bDedicated)
			{
				continue;
			}
			const float PitchDeg = OutpostEventRules::EvaluatePrayerStripPitchDeg(PaperCfg, ServerTime, Part.PhaseRad);
			FRotator R = LocalT.GetRotation().Rotator();
			R.Pitch = PitchDeg;
			LocalT.SetRotation(R.Quaternion());
		}

		const FTransform WorldT = LocalT * MovedMarker;
		Part.Mesh->SetWorldTransform(WorldT, false, nullptr, ETeleportType::TeleportPhysics);
	}

	// Move A1 trunk, root plate, crown and branches by PushOffsetCm; SM_A1_Grube stays fixed at a1Fixed.
	for (const AOutpostScene::FA1PartHandle& A1Part : Scene->GetA1MovableParts())
	{
		if (!A1Part.Mesh)
		{
			continue;
		}
		FTransform Moved = A1Part.BaseWorldTransform;
		Moved.AddToTranslation(PushOffsetCm);
		A1Part.Mesh->SetWorldTransform(Moved, false, nullptr, ETeleportType::TeleportPhysics);
	}
}

void AOutpostEvents::UpdateClockAndBell(double ServerTime)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	AOutpostScene* Scene = SceneRef.Get();
	if (!Scene)
	{
		return;
	}

	const bool bClockStarted = ReplicatedState.ClockStartTime >= 0.0;
	const double ClockElapsed = bClockStarted ? FMath::Max(0.0, ServerTime - ReplicatedState.ClockStartTime) : 0.0;
	const float MinDeltaDeg = OutpostEventRules::EvaluateClockHandDeltaDeg(bClockStarted, ClockElapsed, ClockCfg.MinuteDegPerSec);
	const float HourDeltaDeg = OutpostEventRules::EvaluateClockHandDeltaDeg(bClockStarted, ClockElapsed, ClockCfg.HourDegPerSec);

	for (const AOutpostScene::FClockHandHandle& Hand : Scene->GetClockHands())
	{
		if (!Hand.Mesh)
		{
			continue;
		}
		const float DeltaDeg = Hand.bIsMinute ? MinDeltaDeg : HourDeltaDeg;
		const FQuat Spin(FVector::UpVector, FMath::DegreesToRadians(DeltaDeg));
		Hand.Mesh->SetWorldRotation(Hand.BaseQuat * Spin);
	}

	if (UStaticMeshComponent* Clapper = Scene->GetClapperComponent())
	{
		const bool bBellTriggered = ReplicatedState.BellRingStartTime >= 0.0 && ReplicatedState.BellRingStrikes > 0;
		const double BellElapsed = bBellTriggered ? FMath::Max(0.0, ServerTime - ReplicatedState.BellRingStartTime) : -1.0;
		const float SwingDeg = bBellTriggered
			? OutpostEventRules::EvaluateClapperAngleDeg(BellElapsed, ReplicatedState.BellRingStrikes, ClockCfg.ClapperAmplitudeDeg, ClockCfg.ClapperCycleSeconds)
			: 0.f;
		const FQuat Swing(FVector::ForwardVector, FMath::DegreesToRadians(SwingDeg));
		Clapper->SetWorldRotation(Scene->GetClapperBaseQuat() * Swing);
	}
}

void AOutpostEvents::UpdateFloorCollapse(double ServerTime)
{
	const bool bCollapsed = ReplicatedState.FloorBreakStartTime >= 0.0;
	if (!bCollapsed)
	{
		if (bFloorCollapseApplied)
		{
			bFloorCollapseApplied = false;
			bNavRebuiltForCollapse = false;
			if (AOutpostScene* Scene = SceneRef.Get())
			{
				for (FName Zone : CollapseCfg.HideZones)
				{
					Scene->SetZoneSuppressed(Zone, false, false);
				}
			}
			for (UStaticMeshComponent* Piece : CosmeticDebrisComponents)
			{
				if (Piece)
				{
					Piece->SetVisibility(false);
				}
			}
		}
		return;
	}
	const double Elapsed = FMath::Max(0.0, ServerTime - ReplicatedState.FloorBreakStartTime);

	if (!bFloorCollapseApplied)
	{
		bFloorCollapseApplied = true;
		if (AOutpostScene* Scene = SceneRef.Get())
		{
			for (FName Zone : CollapseCfg.HideZones)
			{
				const bool bDisableCol = CollapseCfg.DisableCollisionZones.Contains(Zone);
				Scene->SetZoneSuppressed(Zone, true, bDisableCol);
			}
			for (FName Sw : CollapseCfg.ShowSwitches)
			{
				Scene->ApplySwitchState(Sw, true);
			}
		}

		if (IsAuthoritativeServer())
		{
			for (FName Zone : CollapseCfg.DisableCollisionZones)
			{
				AOutpostGate::SetGateOpenByName(GetWorld(), Zone, true);
			}
			if (!bNavRebuiltForCollapse)
			{
				bNavRebuiltForCollapse = true;
				if (UWorld* World = GetWorld())
				{
					if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
					{
						NavSys->Build();
					}
				}
			}
		}
	}

	// Short purely cosmetic debris fall only during [0..1.8 s] on clients/listen-server (late joiners skip straight to settled state).
	if (GetNetMode() != NM_DedicatedServer)
	{
		if (Elapsed < static_cast<double>(OutpostEventRules::FloorDebrisFallSeconds))
		{
			SpawnCosmeticDebris();
			const FVector BaseOrigin(-4600.f, 0.f, -20.f);
			for (int32 i = 0; i < CosmeticDebrisComponents.Num(); ++i)
			{
				if (UStaticMeshComponent* Piece = CosmeticDebrisComponents[i])
				{
					FVector Offset;
					FRotator Rot;
					const bool bVis = OutpostEventRules::EvaluateCosmeticDebris(Elapsed, i, Offset, Rot);
					Piece->SetVisibility(bVis);
					if (bVis)
					{
						Piece->SetWorldLocationAndRotation(BaseOrigin + Offset, Rot, false, nullptr, ETeleportType::TeleportPhysics);
					}
				}
			}
		}
		else
		{
			for (UStaticMeshComponent* Piece : CosmeticDebrisComponents)
			{
				if (Piece)
				{
					Piece->SetVisibility(false);
				}
			}
		}
	}
}

void AOutpostEvents::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bInitialized)
	{
		return;
	}
	const double ServerTime = GetSharedServerTime();
	UpdateHatch(ServerTime);
	UpdateRaeumer(ServerTime);
	UpdateClockAndBell(ServerTime);
	UpdateFloorCollapse(ServerTime);
}

AOutpostEvents* AOutpostEvents::FindEvents(UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AOutpostEvents> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

bool AOutpostEvents::luke_oeffnen(UWorld* World)
{
	AOutpostGameState* GS = World ? World->GetGameState<AOutpostGameState>() : nullptr;
	return GS && GS->TriggerLukeOeffnen();
}

bool AOutpostEvents::raeumer_schieben(UWorld* World)
{
	AOutpostGameState* GS = World ? World->GetGameState<AOutpostGameState>() : nullptr;
	return GS && GS->TriggerRaeumerSchieben();
}

bool AOutpostEvents::uhr_starten(UWorld* World)
{
	AOutpostGameState* GS = World ? World->GetGameState<AOutpostGameState>() : nullptr;
	return GS && GS->TriggerUhrStarten();
}

bool AOutpostEvents::glocke_schlagen(UWorld* World, int32 Strikes)
{
	AOutpostGameState* GS = World ? World->GetGameState<AOutpostGameState>() : nullptr;
	return GS && GS->TriggerGlockeSchlagen(FMath::Clamp(Strikes, 1, 3));
}

bool AOutpostEvents::boden_brechen(UWorld* World)
{
	AOutpostGameState* GS = World ? World->GetGameState<AOutpostGameState>() : nullptr;
	return GS && GS->TriggerBodenBrechen();
}
