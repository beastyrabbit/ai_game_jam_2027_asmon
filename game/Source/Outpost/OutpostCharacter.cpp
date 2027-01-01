#include "OutpostCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Net/UnrealNetwork.h"
#include "OutpostAudio.h"
#include "OutpostEnemy.h"
#include "OutpostMovement.h"
#include "OutpostShapes.h"
#include "TimerManager.h"

static TAutoConsoleVariable<int32> CVarAutopilot(TEXT("outpost.Autopilot"), 0, TEXT("1: the local player aims and shoots on its own, for tests and load bots. 2: stands still and holds fire"));

static TAutoConsoleVariable<float> CVarCameraShake(TEXT("outpost.CameraShake"), 1.f, TEXT("Strength of view movement after landings and shots. 0 turns it off"));
static TAutoConsoleVariable<int32> CVarView(TEXT("outpost.View"), 0, TEXT("0: over the shoulder, aiming goes through the sight if it is one to look through. 1: first person"));
static TAutoConsoleVariable<int32> CVarSight(TEXT("outpost.Sight"), 2, TEXT("Number of the sight in weapons.json"));
static TAutoConsoleVariable<float> CVarMouseSpeed(TEXT("outpost.MouseSpeed"), 1.f, TEXT("Mouse speed, 0.1 to 4"));
static TAutoConsoleVariable<int32> CVarInvulnerable(TEXT("outpost.Invulnerable"), 0, TEXT("1: players take no damage, for trying out weapons"));
static TAutoConsoleVariable<int32> CVarAutopilotAim(TEXT("outpost.AutopilotAim"), 0, TEXT("With the autopilot: 1 keeps aiming"));
static TAutoConsoleVariable<int32> CVarAutopilotStance(TEXT("outpost.AutopilotStance"), 0, TEXT("With the autopilot: 0 standing, 1 crouched, 2 prone"));

namespace
{
	constexpr float HipFov = 90.f;
	constexpr float AimFov = 62.f;
	constexpr float HipArm = 310.f;
	constexpr float AimArm = 165.f;
	constexpr float FirstPersonFov = 100.f;
	constexpr float RollSeconds = 0.42f;
	const TCHAR* const SightPictures[] = {TEXT("iron"), TEXT("dot"), TEXT("scope")};
	const FVector ShoulderOffset(0, 88, 14);
	constexpr float MaxHealth = 100.f;
	constexpr float RespawnSeconds = 2.5f;
}

AOutpostCharacter::AOutpostCharacter(const FObjectInitializer& Initializer)
	: Super(Initializer.SetDefaultSubobjectClass<UOutpostMovement>(CharacterMovementComponentName))
{
	OutpostShapes::RequireAssets();
	PrimaryActorTick.bCanEverTick = true;
	SetNetUpdateFrequency(60.f);
	bUseControllerRotationYaw = true;

	GetCapsuleComponent()->InitCapsuleSize(36.f, 92.f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(OUTPOST_WEAPON_TRACE, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	Arm = CreateDefaultSubobject<USpringArmComponent>(TEXT("Arm"));
	Arm->SetupAttachment(GetCapsuleComponent());
	Arm->SetRelativeLocation(FVector(0, 0, 62));
	Arm->TargetArmLength = HipArm;
	Arm->SocketOffset = ShoulderOffset;
	Arm->bUsePawnControlRotation = true;
	// No camera lag on purpose: the view follows the mouse in the same frame.
	Arm->bEnableCameraLag = false;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Arm, USpringArmComponent::SocketName);
	Camera->SetFieldOfView(HipFov);

	Body = CreateDefaultSubobject<USceneComponent>(TEXT("Body"));
	Body->SetupAttachment(GetCapsuleComponent());
	Hand = CreateDefaultSubobject<USceneComponent>(TEXT("Hand"));
	Hand->SetupAttachment(GetCapsuleComponent());
	Hand->SetRelativeLocation(FVector(30, 42, 36));

	Flash = CreateDefaultSubobject<UPointLightComponent>(TEXT("Flash"));
	Flash->SetupAttachment(Hand);
	Flash->SetRelativeLocation(FVector(95, 0, 6));
	Flash->SetLightColor(FLinearColor(1.f, 0.72f, 0.35f));
	Flash->SetAttenuationRadius(700.f);
	Flash->SetCastShadows(false);
	Flash->SetIntensity(0.f);
}

void AOutpostCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOutpostCharacter, Health);
	DOREPLIFETIME(AOutpostCharacter, Kills);
	DOREPLIFETIME_CONDITION(AOutpostCharacter, WeaponIndex, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(AOutpostCharacter, bProneShown, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(AOutpostCharacter, ActionShown, COND_SkipOwner);
}

void AOutpostCharacter::BeginPlay()
{
	Super::BeginPlay();
	for (const FOutpostWeaponDef& Def : UOutpostData::Get(this).Weapons())
	{
		Ammo.Add({Def.Magazine, Def.Reserve});
	}
	if (GetNetMode() != NM_DedicatedServer)
	{
		BuildBody();
	}
}

void AOutpostCharacter::BuildBody()
{
	using namespace OutpostShapes;
	const FLinearColor Armor(0.20f, 0.21f, 0.19f), Cloth(0.07f, 0.07f, 0.08f), Brass(0.60f, 0.38f, 0.10f), Steel(0.10f, 0.10f, 0.11f);
	Add(this, Body, EShape::Cube, FVector(0, 0, 26), FVector(34, 50, 58), Armor);
	Add(this, Body, EShape::Cube, FVector(18, 0, 34), FVector(8, 22, 26), Brass);
	Add(this, Body, EShape::Sphere, FVector(0, 0, 74), FVector(30, 28, 34), Armor);
	Add(this, Body, EShape::Cube, FVector(13, 0, 75), FVector(8, 22, 7), Brass);
	Add(this, Body, EShape::Sphere, FVector(0, -33, 48), FVector(32, 26, 28), Armor);
	Add(this, Body, EShape::Sphere, FVector(0, 33, 48), FVector(32, 26, 28), Armor);
	Add(this, Body, EShape::Cube, FVector(0, -13, -45), FVector(20, 18, 90), Cloth);
	Add(this, Body, EShape::Cube, FVector(0, 13, -45), FVector(20, 18, 90), Cloth);

	for (int32 i = 0; i < Ammo.Num(); ++i)
	{
		USceneComponent* Model = NewObject<USceneComponent>(this);
		Model->SetupAttachment(Hand);
		Model->RegisterComponent();
		if (i == 0)
		{
			Add(this, Model, EShape::Cube, FVector(18, 0, 4), FVector(70, 7, 12), Steel);
			Add(this, Model, EShape::Cylinder, FVector(68, 0, 7), FVector(5, 5, 40), Steel, FRotator(90, 0, 0));
			Add(this, Model, EShape::Cube, FVector(22, 0, -12), FVector(9, 5, 24), Brass, FRotator(12, 0, 0));
			Add(this, Model, EShape::Cube, FVector(-24, 0, 0), FVector(24, 6, 14), Armor);
			Add(this, Model, EShape::Cube, FVector(20, 0, 14), FVector(16, 4, 6), Brass);
		}
		else
		{
			Add(this, Model, EShape::Cube, FVector(24, 0, 6), FVector(30, 5, 8), Steel);
			Add(this, Model, EShape::Cube, FVector(14, 0, -6), FVector(8, 5, 18), Brass, FRotator(12, 0, 0));
		}
		// Stand-ins for the sights. The red dot and the scope picture are drawn on the screen.
		const float Top = i == 0 ? 19.f : 16.f;
		USceneComponent* Sights[UE_ARRAY_COUNT(SightPictures)];
		for (USceneComponent*& Part : Sights)
		{
			Part = NewObject<USceneComponent>(this);
			Part->SetupAttachment(Model);
			Part->RegisterComponent();
			SightModels.Add(Part);
		}
		const float Front = i == 0 ? 60.f : 36.f;
		Add(this, Sights[0], EShape::Cube, FVector(Front, 0, Top - 4.f), FVector(1.5f, 0.9f, 8), Steel);
		for (int32 Side = -1; Side <= 1; Side += 2)
		{
			Add(this, Sights[0], EShape::Cube, FVector(0, Side * 1.9f, Top - 3.f), FVector(2, 2.2f, 6), Steel);
			Add(this, Sights[1], EShape::Cube, FVector(12, Side * 3.2f, Top), FVector(3, 0.6f, 6), Steel);
		}
		Add(this, Sights[1], EShape::Cube, FVector(12, 0, Top + 3.2f), FVector(3, 7, 0.6f), Steel);
		Add(this, Sights[1], EShape::Cube, FVector(12, 0, Top - 3.2f), FVector(5, 7, 0.8f), Steel);
		Add(this, Sights[2], EShape::Cylinder, FVector(12, 0, Top), FVector(6, 6, 26), Steel, FRotator(90, 0, 0));
		Add(this, Sights[2], EShape::Cube, FVector(12, 0, Top - 5.f), FVector(8, 3, 5), Steel);
		WeaponModels.Add(Model);
	}
}

UOutpostMovement* AOutpostCharacter::Movement() const
{
	return CastChecked<UOutpostMovement>(GetCharacterMovement());
}

bool AOutpostCharacter::IsDodging() const
{
	return Movement()->IsDodging();
}

bool AOutpostCharacter::IsProne() const
{
	return GetLocalRole() == ROLE_SimulatedProxy ? bProneShown && IsCrouched() : Movement()->IsProne();
}

EOutpostAction AOutpostCharacter::CurrentAction() const
{
	if (GetLocalRole() == ROLE_SimulatedProxy)
	{
		return ActionShown;
	}
	return Movement()->IsDodging() ? EOutpostAction::Roll : Movement()->IsSliding() ? EOutpostAction::Slide : EOutpostAction::None;
}

void AOutpostCharacter::Notify(const FString& Text)
{
	Notice = Text;
	NoticeTime = GetWorld()->GetTimeSeconds();
}

FString AOutpostCharacter::GetNotice() const
{
	return GetWorld()->GetTimeSeconds() - NoticeTime < 2.0 ? Notice : FString();
}

void AOutpostCharacter::Landed(const FHitResult& Hit)
{
	// Small steps down stay calm, a full jump or more is felt.
	const float Impact = FMath::GetMappedRangeValueClamped(FVector2D(250.f, 1100.f), FVector2D(0.f, 1.f), -GetVelocity().Z);
	Super::Landed(Hit);
	if (Impact > 0.f && GetNetMode() != NM_DedicatedServer)
	{
		const FVector Feet = GetActorLocation() - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		LandDip = FMath::Max(LandDip, Impact);
		UOutpostAudio::Play(this, TEXT("land"), IsLocallyControlled() ? nullptr : &Feet, 0.35f + 0.5f * Impact, 0.08f);
		OutpostShapes::Splash(GetWorld(), Feet + FVector(0, 0, 6), FVector::UpVector, FLinearColor(0.30f, 0.28f, 0.22f), 3 + FMath::RoundToInt(5 * Impact), 5.f);
	}
}

float AOutpostCharacter::StanceSteadiness() const
{
	return IsProne() ? 0.5f : IsCrouched() ? 0.72f : 1.f;
}

float AOutpostCharacter::NoticeRadius() const
{
	const bool bJustShot = GetWorld()->GetTimeSeconds() - ServerLastShot < 3.0;
	return bJustShot || !IsCrouched() ? 7000.f : IsProne() ? 500.f : 1100.f;
}

void AOutpostCharacter::StandUp()
{
	bProneWanted = false;
}

const FOutpostWeaponDef& AOutpostCharacter::Weapon() const
{
	return UOutpostData::Get(this).Weapons()[WeaponIndex];
}

void AOutpostCharacter::SetupPlayerInputComponent(UInputComponent* Input)
{
	auto Key = [Input](const FKey& K, EInputEvent Event, TFunction<void()> Action)
	{
		FInputKeyBinding Binding(FInputChord(K), Event);
		Binding.KeyDelegate.GetDelegateForManualSet().BindLambda(MoveTemp(Action));
		Binding.bConsumeInput = false;
		Input->KeyBindings.Add(MoveTemp(Binding));
	};
	auto Hold = [&Key](const FKey& K, TFunction<void(bool)> Action)
	{
		Key(K, IE_Pressed, [Action] { Action(true); });
		Key(K, IE_Released, [Action] { Action(false); });
	};
	Hold(EKeys::LeftShift, [this](bool b) { bSprint = b; if (b) { StandUp(); } });
	Hold(EKeys::RightMouseButton, [this](bool b) { bAim = b; });
	Hold(EKeys::LeftMouseButton, [this](bool b) { b ? StartFire() : StopFire(); });
	Key(EKeys::SpaceBar, IE_Pressed, [this] { IsCrouched() ? StandUp() : Jump(); });
	Hold(EKeys::LeftControl, [this](bool b) { bCrouchHeld = b; bProneWanted = false; });
	// The bottom left letter key is Z on US and Y on German keyboards.
	Key(EKeys::Z, IE_Pressed, [this] { bProneWanted = !bProneWanted; });
	Key(EKeys::Y, IE_Pressed, [this] { bProneWanted = !bProneWanted; });
	Key(EKeys::X, IE_Pressed, [this] { SelectWeapon(1 - WeaponIndex); });
	Key(EKeys::ThumbMouseButton, IE_Pressed, [this] { Dodge(); });
	Key(EKeys::LeftAlt, IE_Pressed, [this] { Dodge(); });
	Key(EKeys::R, IE_Pressed, [this] { StartReload(); });
	Key(EKeys::One, IE_Pressed, [this] { SelectWeapon(0); });
	Key(EKeys::Two, IE_Pressed, [this] { SelectWeapon(1); });
	Key(EKeys::Q, IE_Pressed, [this] { SelectWeapon(1 - WeaponIndex); });
	Key(EKeys::MouseScrollUp, IE_Pressed, [this] { SelectWeapon(1 - WeaponIndex); });
	Key(EKeys::MouseScrollDown, IE_Pressed, [this] { SelectWeapon(1 - WeaponIndex); });
	Key(EKeys::PageUp, IE_Pressed, [this] { CVarMouseSpeed->Set(FMath::Min(4.f, CVarMouseSpeed.GetValueOnGameThread() * 1.1f), ECVF_SetByConsole); });
	Key(EKeys::PageDown, IE_Pressed, [this] { CVarMouseSpeed->Set(FMath::Max(0.1f, CVarMouseSpeed.GetValueOnGameThread() / 1.1f), ECVF_SetByConsole); });

	auto Toggle = [this](const TCHAR* Name, int32 On, const TCHAR* OnText, const TCHAR* OffText)
	{
		IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name);
		const bool bTurnOn = Var->GetInt() == 0;
		Var->Set(bTurnOn ? On : 0, ECVF_SetByConsole);
		Notify(bTurnOn ? OnText : OffText);
	};
	Key(EKeys::F1, IE_Pressed, [Toggle] { Toggle(TEXT("r.VSync"), 1, TEXT("V-Sync: an"), TEXT("V-Sync: aus")); });
	Key(EKeys::F2, IE_Pressed, [Toggle] { Toggle(TEXT("r.MotionBlurQuality"), 4, TEXT("Bewegungsunschärfe: an"), TEXT("Bewegungsunschärfe: aus")); });
	Key(EKeys::F3, IE_Pressed, [Toggle] { Toggle(TEXT("outpost.HitEffects"), 1, TEXT("Treffereffekte: voll"), TEXT("Treffereffekte: reduziert")); });
	Key(EKeys::F4, IE_Pressed, [Toggle] { Toggle(TEXT("outpost.CameraShake"), 1, TEXT("Kamerawackeln: an"), TEXT("Kamerawackeln: aus")); });
	Key(EKeys::V, IE_Pressed, [this]
	{
		const TCHAR* Names[] = {TEXT("Schulterblick"), TEXT("Ich-Perspektive")};
		const int32 Next = CVarView.GetValueOnGameThread() == 0 ? 1 : 0;
		CVarView->Set(Next, ECVF_SetByConsole);
		Notify(Names[Next]);
	});
	Key(EKeys::T, IE_Pressed, [this]
	{
		CVarSight->Set((CVarSight.GetValueOnGameThread() + 1) % UOutpostData::Get(this).Sights().Num(), ECVF_SetByConsole);
		Notify(Sight().Name);
	});
	Key(EKeys::F10, IE_Pressed, [this] { UKismetSystemLibrary::QuitGame(this, GetController<APlayerController>(), EQuitPreference::Quit, false); });
}

void AOutpostCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsLocallyControlled())
	{
		APlayerController* Player = GetController<APlayerController>();
		if (Player && IsAlive() && !bControlsOff)
		{
			const float Sensitivity = CVarMouseSpeed.GetValueOnGameThread();
			auto Held = [Player](const FKey& Key) { return Player->IsInputKeyDown(Key) ? 1.f : 0.f; };
			MoveInput = FVector2D(Held(EKeys::W) - Held(EKeys::S), Held(EKeys::D) - Held(EKeys::A));
			float MouseX = 0.f, MouseY = 0.f;
			Player->GetInputMouseDelta(MouseX, MouseY);
			const float Zoom = Camera->FieldOfView / HipFov;
			FRotator View = Player->GetControlRotation();
			View.Yaw += MouseX * Sensitivity * Zoom;
			View.Pitch = FMath::ClampAngle(View.Pitch + MouseY * Sensitivity * Zoom, -80.f, 80.f);
			Player->SetControlRotation(View);
			// Pulling the mouse down against the recoil uses up what would return on its own.
			if (MouseY < 0.f)
			{
				RecoilToReturn.X = FMath::Max(0.f, RecoilToReturn.X + MouseY * Sensitivity * Zoom);
			}

			const FRotator Yaw(0, View.Yaw, 0);
			AddMovementInput(Yaw.Vector(), MoveInput.X);
			AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y), MoveInput.Y);
			if (CVarAutopilot.GetValueOnGameThread())
			{
				Autopilot(DeltaSeconds);
			}
			Movement()->SetAiming(bAim && !IsReloading());
			Movement()->SetSprinting(bSprint && MoveInput.X > 0 && !bTrigger && !bCrouchHeld);
			Movement()->SetStance(bCrouchHeld, bProneWanted);
			UpdateSight(DeltaSeconds);
			UpdateWeapon(DeltaSeconds);
			UpdateRecoil(DeltaSeconds);
		}
	}
	else if (HasAuthority() && IsAlive() && Health < MaxHealth && GetWorld()->GetTimeSeconds() - HurtTime > 4.0)
	{
		Health = FMath::Min(MaxHealth, Health + 20.f * DeltaSeconds);
	}
	if (HasAuthority() && IsLocallyControlled() && IsAlive() && Health < MaxHealth && GetWorld()->GetTimeSeconds() - HurtTime > 4.0)
	{
		Health = FMath::Min(MaxHealth, Health + 20.f * DeltaSeconds);
	}
	if (HasAuthority())
	{
		bProneShown = Movement()->IsProne();
		ActionShown = Movement()->IsDodging() ? EOutpostAction::Roll : Movement()->IsSliding() ? EOutpostAction::Slide : EOutpostAction::None;
	}
	if (GetNetMode() != NM_DedicatedServer)
	{
		UpdateVisuals(DeltaSeconds);
	}
}

void AOutpostCharacter::Autopilot(float DeltaSeconds)
{
	AOutpostEnemy* Target = nullptr;
	float Best = TNumericLimits<float>::Max();
	for (TActorIterator<AOutpostEnemy> It(GetWorld()); It; ++It)
	{
		const float Distance = FVector::DistSquared(It->GetActorLocation(), GetActorLocation());
		if (It->IsAlive() && Distance < Best)
		{
			Best = Distance;
			Target = *It;
		}
	}
	const bool bHoldFire = CVarAutopilot.GetValueOnGameThread() == 2;
	bTrigger = Target != nullptr && !bHoldFire;
	bAim = CVarAutopilotAim.GetValueOnGameThread() == 1;
	bCrouchHeld = CVarAutopilotStance.GetValueOnGameThread() == 1;
	bProneWanted = CVarAutopilotStance.GetValueOnGameThread() == 2;
	if (Target && !bHoldFire)
	{
		Controller->SetControlRotation((Target->GetActorLocation() - Camera->GetComponentLocation()).Rotation());
		AddMovementInput(GetActorRightVector(), FMath::Sin(GetWorld()->GetTimeSeconds() * 0.7f));
		if (Best < FMath::Square(220.f) && Movement()->CanDodge())
		{
			Dodge();
		}
	}
}

void AOutpostCharacter::SetControlsOff(bool bOff)
{
	bControlsOff = bOff;
	bTrigger = bAim = bSprint = bCrouchHeld = false;
}

void AOutpostCharacter::StartFire()
{
	if (bControlsOff)
	{
		return;
	}
	bTrigger = true;
	if (GetMagazine() == 0 && !IsReloading())
	{
		UOutpostAudio::Play(this, TEXT("empty"), nullptr, 0.7f);
		StartReload();
	}
	// A click must never wait for the cadence of an earlier burst, only for this weapon's own interval.
	NextShot = FMath::Max(NextShot, LastShot + Weapon().ShotInterval());
}

bool AOutpostCharacter::CanShoot() const
{
	return IsAlive() && !IsReloading() && !IsDodging() && GetMagazine() > 0;
}

void AOutpostCharacter::UpdateWeapon(float DeltaSeconds)
{
	const FOutpostWeaponDef& Def = Weapon();
	const double Now = GetWorld()->GetTimeSeconds();

	if (IsReloading())
	{
		ReloadTime += DeltaSeconds;
		if (!bMagazineIn && ReloadTime >= Def.ReloadSeconds * Def.ReloadInsertAt)
		{
			InsertMagazine();
		}
		if (ReloadTime >= Def.ReloadSeconds)
		{
			ReloadTime = -1.f;
		}
	}

	if (!bTrigger || !CanShoot())
	{
		if (Now - LastShot > 0.25)
		{
			BurstShots = 0;
		}
		return;
	}
	// Keeps the exact rate of fire even when a frame takes longer than one shot.
	NextShot = FMath::Max(NextShot, Now - DeltaSeconds);
	while (NextShot <= Now && CanShoot())
	{
		Shoot();
		LastShot = NextShot;
		NextShot += Def.ShotInterval();
		if (!Def.Automatic)
		{
			bTrigger = false;
			break;
		}
	}
	if (GetMagazine() == 0)
	{
		StartReload();
	}
}

float AOutpostCharacter::CurrentSpread() const
{
	const FOutpostWeaponDef& Def = Weapon();
	const float Aimed = AimBlend;
	const float Moving = 1.f + 0.5f * FMath::Min(1.f, GetVelocity().Size2D() / 572.f) * (1.f - Aimed);
	return FMath::Lerp(Def.SpreadHipDegrees, Def.SpreadAimDegrees, Aimed) * Moving * StanceSteadiness();
}

FVector AOutpostCharacter::Muzzle() const
{
	return Hand->GetComponentTransform().TransformPosition(FVector(WeaponIndex == 0 ? 92.f : 44.f, 0, 7));
}

void AOutpostCharacter::Shoot()
{
	const FOutpostWeaponDef& Def = Weapon();
	Ammo[WeaponIndex].Magazine--;

	const FVector Eye = Camera->GetComponentLocation();
	const FVector Direction = FMath::VRandCone(Controller->GetControlRotation().Vector(), FMath::DegreesToRadians(CurrentSpread()));
	FCollisionQueryParams Query(SCENE_QUERY_STAT(OutpostShot), false, this);
	// Start beside the player, not at the camera, so nothing behind the player can be hit.
	const FVector Start = Eye + Direction * FMath::Max(0.f, FVector::DotProduct(GetActorLocation() - Eye, Direction));
	FVector End = Start + Direction * Def.RangeMeters * 100.f;
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, OUTPOST_WEAPON_TRACE, Query))
	{
		End = Hit.ImpactPoint;
		FHitResult Blocked;
		if (GetWorld()->LineTraceSingleByChannel(Blocked, Muzzle(), End + Direction * 2.f, OUTPOST_WEAPON_TRACE, Query))
		{
			Hit = Blocked;
			End = Hit.ImpactPoint;
		}
	}

	AOutpostEnemy* Enemy = Cast<AOutpostEnemy>(Hit.GetActor());
	const int32 Part = Enemy ? Enemy->FindPart(Hit.GetComponent()) : INDEX_NONE;
	if (Part != INDEX_NONE)
	{
		const bool bWasAlive = Enemy->IsAlive();
		const bool bWeak = Enemy->IsWeakspot(Part);
		const bool bKill = Enemy->ShowHit(Part, End, Direction, Def.Damage * (bWeak ? Def.WeakspotMultiplier : 1.f));
		if (bWasAlive)
		{
			HitMark = bKill ? EOutpostHitMark::Kill : bWeak ? EOutpostHitMark::Weakspot : EOutpostHitMark::Hit;
			HitMarkTime = GetWorld()->GetTimeSeconds();
			UOutpostAudio::Play(this, bKill ? TEXT("kill") : bWeak ? TEXT("hit_weak") : TEXT("hit"), nullptr, bKill ? 0.9f : 0.6f);
		}
	}
	else if (Hit.bBlockingHit)
	{
		OutpostShapes::Splash(GetWorld(), End, Hit.ImpactNormal, FLinearColor(0.35f, 0.33f, 0.30f), 3, 3.5f);
	}

	ShowShot(End);

	const float Pitch = Def.RecoilPitch.IsEmpty() ? 0.f : Def.RecoilPitch[FMath::Min(BurstShots, Def.RecoilPitch.Num() - 1)];
	const float Yaw = Def.RecoilYaw.IsEmpty() ? 0.f : Def.RecoilYaw[BurstShots % Def.RecoilYaw.Num()];
	RecoilPending += FVector2D(Pitch, Yaw) * (bAim ? 0.75f : 1.f) * StanceSteadiness();
	BurstShots++;

	ServerShoot(WeaponIndex, End, Part != INDEX_NONE ? Enemy : nullptr, Part != INDEX_NONE ? Part : 0, Enemy ? Enemy->GetGeneration() : 0);
}

void AOutpostCharacter::ShowShot(const FVector& End)
{
	const FVector From = Muzzle();
	Kick = 1.f;
	Jolt = 1.f;
	JoltSide = -JoltSide;
	Flash->SetIntensity(9000.f);
	OutpostShapes::Tracer(GetWorld(), From, End);
	UOutpostAudio::Play(this, Weapon().Sound, IsLocallyControlled() ? nullptr : &From, 0.85f, 0.03f);
}

void AOutpostCharacter::MulticastShot_Implementation(FVector_NetQuantize End)
{
	if (GetNetMode() != NM_DedicatedServer && !IsLocallyControlled() && WeaponModels.Num() > 0)
	{
		ShowShot(End);
	}
}

void AOutpostCharacter::ServerShoot_Implementation(uint8 Index, FVector_NetQuantize End, AOutpostEnemy* Enemy, uint8 Part, uint8 EnemyGeneration)
{
	const TArray<FOutpostWeaponDef>& Weapons = UOutpostData::Get(this).Weapons();
	if (!Weapons.IsValidIndex(Index) || !IsAlive())
	{
		return;
	}
	const FOutpostWeaponDef& Def = Weapons[Index];

	// Rate of fire with room for bundled packets: credit fills with time, each shot uses one interval.
	const double Now = GetWorld()->GetTimeSeconds();
	ServerShotCredit = FMath::Min(ServerShotCredit + Now - ServerCreditTime, 0.5);
	ServerCreditTime = Now;
	ServerLastShot = Now;
	// The local player's own count was already reduced in Shoot().
	FAmmo& Count = Ammo[Index];
	const bool bCounted = IsLocallyControlled();
	if (ServerShotCredit < Def.ShotInterval() * 0.9 || (!bCounted && Count.Magazine <= 0))
	{
		if (!bCounted)
		{
			ClientAmmo(Index, Count.Magazine, Count.Reserve);
		}
		return;
	}
	ServerShotCredit -= Def.ShotInterval() * 0.9;
	if (!bCounted)
	{
		Count.Magazine--;
	}
	WeaponIndex = Index;
	MulticastShot(End);

	if (!Enemy || !Enemy->IsAlive() || Enemy->GetGeneration() != EnemyGeneration || Part >= AOutpostEnemy::NumParts())
	{
		return;
	}
	const FVector From = GetActorLocation() + FVector(0, 0, 60);
	const float Slack = 250.f * Enemy->Def().Scale;
	FHitResult Wall;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(OutpostShotCheck), false, this);
	Query.AddIgnoredActor(Enemy);
	const bool bPlausible = FVector::Dist(From, End) <= Def.RangeMeters * 100.f + 300.f
		&& FVector::Dist(End, Enemy->GetActorLocation()) <= Slack
		&& !GetWorld()->LineTraceSingleByChannel(Wall, From, FVector(End) + FVector(0, 0, 10), ECC_WorldStatic, Query);
	if (!bPlausible)
	{
		UE_LOG(LogTemp, Verbose, TEXT("Shot rejected"));
		return;
	}
	const FVector Direction = (End - From).GetSafeNormal();
	const float Damage = Def.Damage * (Enemy->IsWeakspot(Part) ? Def.WeakspotMultiplier : 1.f);
	Enemy->MulticastHit(Part, End, Direction, this);
	if (Enemy->ApplyHit(Part, Damage, Direction, Def.Knockback))
	{
		Kills++;
	}
}

void AOutpostCharacter::StartReload()
{
	const FAmmo& Count = Ammo[WeaponIndex];
	if (IsReloading() || !IsAlive() || Count.Magazine >= Weapon().Magazine || Count.Reserve == 0)
	{
		return;
	}
	ReloadTime = 0.f;
	bMagazineIn = false;
	UOutpostAudio::Play(this, TEXT("mag_out"), nullptr, 0.7f);
}

void AOutpostCharacter::InsertMagazine()
{
	bMagazineIn = true;
	UOutpostAudio::Play(this, TEXT("mag_in"), nullptr, 0.8f);
	if (!HasAuthority())
	{
		FAmmo& Count = Ammo[WeaponIndex];
		const int32 Missing = Weapon().Magazine - Count.Magazine;
		const int32 Taken = Count.Reserve < 0 ? Missing : FMath::Min(Missing, Count.Reserve);
		Count.Magazine += Taken;
		Count.Reserve -= Count.Reserve < 0 ? 0 : Taken;
	}
	ServerInsertMagazine(WeaponIndex);
}

void AOutpostCharacter::ServerInsertMagazine_Implementation(uint8 Index)
{
	if (!Ammo.IsValidIndex(Index))
	{
		return;
	}
	FAmmo& Count = Ammo[Index];
	const int32 Missing = UOutpostData::Get(this).Weapons()[Index].Magazine - Count.Magazine;
	const int32 Taken = Count.Reserve < 0 ? Missing : FMath::Min(Missing, Count.Reserve);
	Count.Magazine += Taken;
	Count.Reserve -= Count.Reserve < 0 ? 0 : Taken;
}

void AOutpostCharacter::ClientAmmo_Implementation(uint8 Index, int32 Magazine, int32 Reserve)
{
	if (Ammo.IsValidIndex(Index))
	{
		Ammo[Index] = {Magazine, Reserve};
	}
}

void AOutpostCharacter::CancelReload()
{
	ReloadTime = -1.f;
}

void AOutpostCharacter::SelectWeapon(int32 Index)
{
	if (Ammo.IsValidIndex(Index) && Index != WeaponIndex && IsAlive())
	{
		CancelReload();
		WeaponIndex = Index;
		bTrigger = false;
		BurstShots = 0;
		NextShot = GetWorld()->GetTimeSeconds() + 0.12;
		Kick = 0.6f;
		UOutpostAudio::Play(this, TEXT("mag_out"), nullptr, 0.4f);
		ServerSelectWeapon(Index);
	}
}

void AOutpostCharacter::ServerSelectWeapon_Implementation(uint8 Index)
{
	if (Ammo.IsValidIndex(Index))
	{
		WeaponIndex = Index;
	}
}

void AOutpostCharacter::Dodge()
{
	if (IsAlive() && Movement()->CanDodge())
	{
		CancelReload();
		StandUp();
		Movement()->RequestDodge();
	}
}

void AOutpostCharacter::UpdateRecoil(float DeltaSeconds)
{
	FRotator View = Controller->GetControlRotation();
	const FVector2D Step = RecoilPending * FMath::Min(1.f, DeltaSeconds * 30.f);
	RecoilPending -= Step;
	RecoilToReturn += Step * Weapon().RecoilRecovery;
	FVector2D Back = FVector2D::ZeroVector;
	if (GetWorld()->GetTimeSeconds() - LastShot > 0.12)
	{
		Back = RecoilToReturn * FMath::Min(1.f, DeltaSeconds * 9.f);
		RecoilToReturn -= Back;
	}
	View.Pitch = FMath::ClampAngle(View.Pitch + Step.X - Back.X, -80.f, 80.f);
	View.Yaw += Step.Y - Back.Y;
	Controller->SetControlRotation(View);
}

void AOutpostCharacter::UpdateVisuals(float DeltaSeconds)
{
	Kick = FMath::FInterpTo(Kick, 0.f, DeltaSeconds, 16.f);
	Flash->SetIntensity(Flash->Intensity > 50.f ? Flash->Intensity * FMath::Exp(-DeltaSeconds * 45.f) : 0.f);

	if (!IsAlive())
	{
		EyeBlend = 0.f;
		bSightUp = false;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const EOutpostAction Action = IsAlive() ? CurrentAction() : EOutpostAction::None;
	const float Half = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	if (Action != LastAction)
	{
		LastAction = Action;
		ActionStart = Now;
		const FVector Place = GetActorLocation();
		if (Action != EOutpostAction::None)
		{
			UOutpostAudio::Play(this, Action == EOutpostAction::Roll ? TEXT("dodge") : TEXT("slide"), IsLocallyControlled() ? nullptr : &Place, 0.55f);
		}
	}
	const bool bRoll = Action == EOutpostAction::Roll, bSlide = Action == EOutpostAction::Slide;
	if (bSlide && FMath::FRand() < DeltaSeconds * 30.f)
	{
		OutpostShapes::Splash(GetWorld(), GetActorLocation() - FVector(0, 0, Half - 6.f), FVector::UpVector, FLinearColor(0.30f, 0.28f, 0.22f), 1, 5.f);
	}

	const bool bOwnEyes = EyeBlend > 0.6f && IsLocallyControlled();
	Body->SetVisibility(!bOwnEyes, true);

	// Heights above the ground, so the view glides although the capsule shrinks at once.
	const bool bLow = IsCrouched(), bFlat = IsProne();
	EyeHeight = FMath::FInterpTo(EyeHeight, bFlat ? 62.f : bSlide ? 86.f : bLow ? 108.f : bRoll && bOwnEyes ? 105.f : 154.f, DeltaSeconds, 14.f);
	HandHeight = FMath::FInterpTo(HandHeight, bFlat ? 30.f : bSlide ? 62.f : bLow ? 88.f : 128.f, DeltaSeconds, 14.f);
	BodyScale = FMath::FInterpTo(BodyScale, bRoll ? 0.55f : bLow && !bFlat && !bSlide ? 0.68f : 1.f, DeltaSeconds, bRoll ? 30.f : 14.f);

	FRotator Pose = FRotator::ZeroRotator;
	FVector Place(0, 0, 90.f * BodyScale + 2.f - Half);
	if (!IsAlive())
	{
		Pose.Pitch = 85.f;
	}
	else if (bFlat)
	{
		Pose.Pitch = -86.f;
		Place = FVector(-60.f, 0, 24.f - Half);
	}
	else if (bSlide)
	{
		// Leaning back, feet first.
		Pose.Pitch = 58.f;
		Place = FVector(-20.f, 0, 52.f - Half);
	}
	Body->SetRelativeScale3D(FVector(1, 1, BodyScale));
	if (bRoll)
	{
		// One full turn in the direction of travel.
		const FVector Direction = GetActorRotation().UnrotateVector(GetVelocity().GetSafeNormal2D());
		const FVector Axis = FVector::CrossProduct(FVector::UpVector, Direction).GetSafeNormal();
		const float Share = FMath::Clamp(static_cast<float>(Now - ActionStart) / RollSeconds, 0.f, 1.f);
		Body->SetRelativeLocation(FVector(0, 0, 54.f - Half));
		Body->SetRelativeRotation(FQuat(Axis.IsNearlyZero() ? FVector::RightVector : Axis, Share * UE_TWO_PI));
	}
	else
	{
		Body->SetRelativeLocation(FMath::VInterpTo(Body->GetRelativeLocation(), Place, DeltaSeconds, 18.f));
		Body->SetRelativeRotation(FMath::RInterpTo(Body->GetRelativeRotation(), Pose, DeltaSeconds, 16.f));
	}

	// In first person the weapon hangs on the camera, otherwise it would lag one frame behind the view and tremble.
	USceneComponent* Holder = bOwnEyes ? static_cast<USceneComponent*>(Camera) : GetCapsuleComponent();
	if (Hand->GetAttachParent() != Holder)
	{
		Hand->AttachToComponent(Holder, FAttachmentTransformRules::KeepRelativeTransform);
	}
	const float Pitch = FRotator::NormalizeAxis(IsLocallyControlled() ? GetControlRotation().Pitch : GetBaseAimRotation().Pitch);
	const float Reload = IsReloading() ? FMath::Sin(ReloadShare() * PI) : 0.f;
	if (bOwnEyes)
	{
		const FVector Hold = FMath::Lerp(FVector(42, 20, -20), FVector(40, 0, WeaponIndex == 0 ? -19.f : -16.f), AimBlend) + FVector(-Kick * 7.f, 0, -Reload * 14.f - LandDip * 5.f);
		Hand->SetRelativeLocationAndRotation(Hold, FRotator(Kick * 2.5f - Reload * 30.f, 0, Reload * 28.f));
	}
	else
	{
		Hand->SetRelativeLocation(FVector((bFlat ? 62.f : 30.f) - Kick * 9.f, bFlat ? 26.f : 42.f, HandHeight - Half - Reload * 10.f));
		Hand->SetRelativeRotation(FRotator(Pitch + Kick * 3.5f - Reload * 34.f, 0, Reload * 28.f));
	}
	for (int32 i = 0; i < WeaponModels.Num(); ++i)
	{
		// A scope fills the view, the weapon would only cover it.
		const bool bShown = i == WeaponIndex && !bRoll && !(IsLookingThroughSight() && Sight().Magnification > 1.5f);
		WeaponModels[i]->SetVisibility(bShown, true);
		for (int32 k = 0; k < UE_ARRAY_COUNT(SightPictures); ++k)
		{
			SightModels[i * UE_ARRAY_COUNT(SightPictures) + k]->SetVisibility(bShown && Sight().Picture == SightPictures[k], true);
		}
	}
	if (IsLocallyControlled())
	{
		UpdateCamera(DeltaSeconds);
	}
	UpdateSteps();
}

void AOutpostCharacter::UpdateCamera(float DeltaSeconds)
{
	const bool bZoom = bAim && !IsReloading() && IsAlive();
	AimBlend = FMath::FInterpConstantTo(AimBlend, bZoom ? 1.f : 0.f, DeltaSeconds, 7.f);
	float AimedFov = AimFov;
	if (bSightUp && Sight().Magnification > 1.f)
	{
		AimedFov = FMath::RadiansToDegrees(2.f * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(HipFov * 0.5f)) / Sight().Magnification));
	}
	const float Wide = CVarView.GetValueOnGameThread() == 1 ? FirstPersonFov : HipFov;
	Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, bZoom ? AimedFov : Wide, DeltaSeconds, 20.f));
	const bool bShoulderAim = bZoom && !bSightUp;
	ShoulderArm = FMath::FInterpTo(ShoulderArm, bShoulderAim ? AimArm : HipArm, DeltaSeconds, 18.f);
	const float Smooth = FMath::SmoothStep(0.f, 1.f, EyeBlend);
	Arm->TargetArmLength = ShoulderArm * (1.f - Smooth);
	Arm->SocketOffset = ShoulderOffset * (1.f - Smooth);
	Arm->SetRelativeLocation(FVector(0, 0, EyeHeight - GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));

	// Moves only the picture, never the aim: shots follow the control rotation.
	LandDip = FMath::FInterpTo(LandDip, 0.f, DeltaSeconds, 9.f);
	Jolt = FMath::FInterpTo(Jolt, 0.f, DeltaSeconds, 22.f);
	const float Shake = CVarCameraShake.GetValueOnGameThread();
	Camera->SetRelativeLocation(FVector(-Jolt * 1.5f, 0, -LandDip * 16.f) * Shake);
	Camera->SetRelativeRotation(FRotator(0, 0, (Jolt * 0.35f * JoltSide + LandDip * 1.2f) * Shake));
}

const FOutpostSightDef& AOutpostCharacter::Sight() const
{
	const TArray<FOutpostSightDef>& All = UOutpostData::Get(this).Sights();
	return All[FMath::Clamp(CVarSight.GetValueOnGameThread(), 0, All.Num() - 1)];
}

FVector AOutpostCharacter::EyePlace() const
{
	return GetActorLocation() + FVector(0, 0, EyeHeight - GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
}

void AOutpostCharacter::KeepTarget(const FVector& OldEye, const FVector& NewEye)
{
	const FVector Direction = Controller->GetControlRotation().Vector();
	// From the player onwards, so a wall behind the back does not count.
	const FVector Start = OldEye + Direction * FMath::Max(0.f, FVector::DotProduct(GetActorLocation() - OldEye, Direction));
	FVector Target = Start + Direction * 6000.f;
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(OutpostKeepTarget), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, Target, OUTPOST_WEAPON_TRACE, Query))
	{
		Target = Hit.ImpactPoint;
	}
	if (FVector::DistSquared(Target, NewEye) > FMath::Square(150.f))
	{
		Controller->SetControlRotation((Target - NewEye).Rotation());
	}
}

void AOutpostCharacter::UpdateSight(float DeltaSeconds)
{
	const bool bOwnEyes = CVarView.GetValueOnGameThread() == 1;
	const bool bWasUp = bSightUp;
	bSightUp = (bOwnEyes || Sight().LookThrough) && bAim && !IsReloading() && !IsDodging();
	if (!bOwnEyes && bSightUp && !bWasUp)
	{
		KeepTarget(Camera->GetComponentLocation(), EyePlace());
	}
	EyeBlend = FMath::FInterpConstantTo(EyeBlend, bOwnEyes || bSightUp ? 1.f : 0.f, DeltaSeconds, 8.f);

	// The sway moves the real aim, so what you see is where the shot goes.
	const float Time = GetWorld()->GetTimeSeconds();
	const float Size = bSightUp ? Sight().SwayDegrees * StanceSteadiness() * (1.f + GetVelocity().Size2D() / 400.f) : 0.f;
	const FVector2D Wanted = FVector2D(FMath::Sin(Time * 1.9f), FMath::Sin(Time * 1.1f + 0.7f)) * Size;
	const FVector2D Next = FMath::Vector2DInterpTo(Sway, Wanted, DeltaSeconds, 6.f);
	FRotator Aim = Controller->GetControlRotation();
	Aim.Pitch = FMath::ClampAngle(Aim.Pitch + Next.X - Sway.X, -80.f, 80.f);
	Aim.Yaw += Next.Y - Sway.Y;
	Sway = Next;
	Controller->SetControlRotation(Aim);
}

void AOutpostCharacter::UpdateSteps()
{
	const FVector Here = GetActorLocation();
	if (!GetCharacterMovement()->IsMovingOnGround() || CurrentAction() != EOutpostAction::None || IsCrouched())
	{
		LastStepPlace = Here;
		return;
	}
	StepDistance += FVector::Dist2D(Here, LastStepPlace);
	LastStepPlace = Here;
	if (StepDistance > 185.f)
	{
		StepDistance = 0.f;
		UOutpostAudio::Play(this, TEXT("step"), IsLocallyControlled() ? nullptr : &Here, GetVelocity().Size2D() > 650.f ? 0.34f : 0.22f, 0.12f);
	}
}

EOutpostHitMark AOutpostCharacter::GetHitMark(float& Age) const
{
	Age = GetWorld()->GetTimeSeconds() - HitMarkTime;
	return HitMark;
}

float AOutpostCharacter::GetHurtAge() const
{
	return GetWorld()->GetTimeSeconds() - HurtTime;
}

void AOutpostCharacter::ServerBitten_Implementation(AOutpostEnemy* Enemy)
{
	const double Now = GetWorld()->GetTimeSeconds();
	// Only a bite that the server itself announced counts, once, and from nearby.
	if (!Enemy || !IsAlive() || FMath::Abs(Now - Enemy->LastBiteTime) > 0.6
		|| FVector::Dist(Enemy->GetActorLocation(), GetActorLocation()) > Enemy->Def().AttackRange + 350.f)
	{
		return;
	}
	Enemy->LastBiteTime = -100.0;
	if (CVarInvulnerable.GetValueOnGameThread() != 0)
	{
		return;
	}
	Health = FMath::Max(0.f, Health - Enemy->Def().AttackDamage);
	HurtTime = Now;
	ClientHurt();
	if (!IsAlive())
	{
		FTimerHandle Handle;
		GetWorldTimerManager().SetTimer(Handle, this, &AOutpostCharacter::Respawn, RespawnSeconds, false);
	}
}

void AOutpostCharacter::ClientHurt_Implementation()
{
	HurtTime = GetWorld()->GetTimeSeconds();
	UOutpostAudio::Play(this, TEXT("bite"), nullptr, 0.8f);
	UOutpostAudio::Play(this, TEXT("hurt"), nullptr, 0.6f);
}

void AOutpostCharacter::Respawn()
{
	Health = MaxHealth;
	ServerLastShot = -100.0;
	TeleportTo(FVector(0, 0, 100), FRotator::ZeroRotator, false, true);
	for (int32 i = 0; i < Ammo.Num(); ++i)
	{
		const FOutpostWeaponDef& Def = UOutpostData::Get(this).Weapons()[i];
		Ammo[i] = {Def.Magazine, Def.Reserve};
		ClientAmmo(i, Def.Magazine, Def.Reserve);
	}
}
