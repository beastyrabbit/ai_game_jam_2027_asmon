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
#include "OutpostGameMode.h"
#include "OutpostMovement.h"
#include "OutpostShapes.h"
#include "TimerManager.h"

static TAutoConsoleVariable<int32> CVarAutopilot(TEXT("outpost.Autopilot"), 0, TEXT("1: the local player aims and shoots on its own, for tests and load bots. 2: stands still and holds fire"));

static TAutoConsoleVariable<int32> CVarAutopilotStance(TEXT("outpost.AutopilotStance"), 0, TEXT("With the autopilot: 0 standing, 1 crouched, 2 prone"));

namespace
{
	constexpr float HipFov = 90.f;
	constexpr float AimFov = 62.f;
	constexpr float HipArm = 310.f;
	constexpr float AimArm = 165.f;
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
	Arm->SocketOffset = FVector(0, 88, 14);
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
}

int32 AOutpostCharacter::ResolveWeaponReserve(const FOutpostWeaponDef& Def) const
{
	// Shooting range keeps unlimited rifle reserve from weapons.json; real rooms apply finite rifle reserve while pistols stay unlimited.
	if (Def.Reserve < 0 && !Def.Id.Contains(TEXT("pistol"), ESearchCase::IgnoreCase))
	{
		if (const AOutpostGameState* GS = GetWorld() ? GetWorld()->GetGameState<AOutpostGameState>() : nullptr; GS && GS->IsUsingGraybox())
		{
			return Def.Magazine * 8;
		}
	}
	return Def.Reserve;
}

void AOutpostCharacter::BeginPlay()
{
	Super::BeginPlay();
	for (const FOutpostWeaponDef& Def : UOutpostData::Get(this).Weapons())
	{
		Ammo.Add({Def.Magazine, ResolveWeaponReserve(Def)});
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
	Hold(EKeys::W, [this](bool b) { MoveInput.X += b ? 1 : -1; });
	Hold(EKeys::S, [this](bool b) { MoveInput.X -= b ? 1 : -1; });
	Hold(EKeys::D, [this](bool b) { MoveInput.Y += b ? 1 : -1; });
	Hold(EKeys::A, [this](bool b) { MoveInput.Y -= b ? 1 : -1; });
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
	Key(EKeys::PageUp, IE_Pressed, [this] { Sensitivity = FMath::Min(4.f, Sensitivity * 1.1f); });
	Key(EKeys::PageDown, IE_Pressed, [this] { Sensitivity = FMath::Max(0.1f, Sensitivity / 1.1f); });

	auto Toggle = [this](const TCHAR* Name, int32 On)
	{
		IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name);
		Var->Set(Var->GetInt() ? 0 : On, ECVF_SetByConsole);
	};
	Key(EKeys::F1, IE_Pressed, [Toggle] { Toggle(TEXT("r.VSync"), 1); });
	Key(EKeys::F2, IE_Pressed, [Toggle] { Toggle(TEXT("r.MotionBlurQuality"), 4); });
	Key(EKeys::F3, IE_Pressed, [Toggle] { Toggle(TEXT("outpost.HitEffects"), 1); });
	Key(EKeys::F10, IE_Pressed, [this] { UKismetSystemLibrary::QuitGame(this, GetController<APlayerController>(), EQuitPreference::Quit, false); });
}

void AOutpostCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsLocallyControlled())
	{
		APlayerController* Player = GetController<APlayerController>();
		if (Player && IsAlive())
		{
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
		if (It->IsAlive() && !It->IsInvulnerable() && Distance < Best)
		{
			Best = Distance;
			Target = *It;
		}
	}
	const bool bHoldFire = CVarAutopilot.GetValueOnGameThread() == 2;
	bTrigger = Target != nullptr && !bHoldFire;
	bCrouchHeld = CVarAutopilotStance.GetValueOnGameThread() == 1;
	bProneWanted = CVarAutopilotStance.GetValueOnGameThread() == 2;
	if (Target && Controller && !bHoldFire)
	{
		Controller->SetControlRotation((Target->GetActorLocation() - Camera->GetComponentLocation()).Rotation());
		AddMovementInput(GetActorRightVector(), FMath::Sin(GetWorld()->GetTimeSeconds() * 0.7f));
		if (Best < FMath::Square(220.f) && Movement()->CanDodge())
		{
			Dodge();
		}
	}
}

void AOutpostCharacter::StartFire()
{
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
	const int32 ShotsDue = Def.ComputeDueShots(Now, DeltaSeconds, NextShot, LastShot, GetMagazine());
	for (int32 i = 0; i < ShotsDue && CanShoot(); ++i)
	{
		Shoot();
	}
	if (ShotsDue > 0 && !Def.Automatic)
	{
		bTrigger = false;
	}
	if (GetMagazine() == 0)
	{
		StartReload();
	}
}

float AOutpostCharacter::CurrentSpread() const
{
	const FOutpostWeaponDef& Def = Weapon();
	const float Aimed = FMath::GetRangePct(HipFov, AimFov, Camera->FieldOfView);
	const float Moving = 1.f + 0.5f * FMath::Min(1.f, GetVelocity().Size2D() / 520.f) * (1.f - Aimed);
	return FMath::Lerp(Def.SpreadHipDegrees, Def.SpreadAimDegrees, FMath::Clamp(Aimed, 0.f, 1.f)) * Moving * StanceSteadiness();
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
		UOutpostAudio::Play(this, TEXT("dodge"), nullptr, 0.5f);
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

	const float Pitch = FRotator::NormalizeAxis(IsLocallyControlled() ? GetControlRotation().Pitch : GetBaseAimRotation().Pitch);
	const float Reload = IsReloading() ? FMath::Sin(ReloadShare() * PI) : 0.f;
	// Heights above the ground, so the view glides although the capsule shrinks at once.
	const bool bLow = IsCrouched(), bFlat = IsProne();
	const float Half = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	EyeHeight = FMath::FInterpTo(EyeHeight, bFlat ? 62.f : bLow ? 108.f : 154.f, DeltaSeconds, 14.f);
	HandHeight = FMath::FInterpTo(HandHeight, bFlat ? 30.f : bLow ? 88.f : 128.f, DeltaSeconds, 14.f);
	BodyScale = FMath::FInterpTo(BodyScale, bLow && !bFlat ? 0.68f : 1.f, DeltaSeconds, 14.f);
	Arm->SetRelativeLocation(FVector(0, 0, EyeHeight - Half));
	Body->SetRelativeScale3D(FVector(1, 1, BodyScale));
	Body->SetRelativeLocation(FMath::VInterpTo(Body->GetRelativeLocation(), FVector(bFlat ? -60.f : 0.f, 0, (bFlat ? 24.f : 90.f * BodyScale + 2.f) - Half), DeltaSeconds, 18.f));
	Hand->SetRelativeLocation(FVector((bFlat ? 62.f : 30.f) - Kick * 9.f, bFlat ? 26.f : 42.f, HandHeight - Half - Reload * 10.f));
	Hand->SetRelativeRotation(FRotator(Pitch + Kick * 3.5f - Reload * 34.f, 0, Reload * 28.f));
	Body->SetRelativeRotation(FMath::RInterpTo(Body->GetRelativeRotation(), IsAlive() ? FRotator(bFlat ? -86.f : IsDodging() ? -22.f : 0.f, 0, 0) : FRotator(85.f, 0, 0), DeltaSeconds, 14.f));
	for (int32 i = 0; i < WeaponModels.Num(); ++i)
	{
		WeaponModels[i]->SetVisibility(i == WeaponIndex, true);
	}
	if (IsLocallyControlled())
	{
		const bool bZoom = bAim && !IsReloading() && IsAlive();
		Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, bZoom ? AimFov : HipFov, DeltaSeconds, 20.f));
		Arm->TargetArmLength = FMath::FInterpTo(Arm->TargetArmLength, bZoom ? AimArm : HipArm, DeltaSeconds, 18.f);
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
	// Only a bite that the server itself announced counts, once, from nearby, with clear line of sight.
	if (!Enemy || !Enemy->IsAlive() || Enemy->IsInvulnerable() || !IsAlive()
		|| FMath::Abs(Now - Enemy->LastBiteTime) > 0.6
		|| FVector::Dist(Enemy->GetActorLocation(), GetActorLocation()) > Enemy->Def().AttackRange + 350.f
		|| !Enemy->HasAttackLineOfSight(this))
	{
		return;
	}
	Enemy->LastBiteTime = -100.0;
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
		const int32 Reserve = ResolveWeaponReserve(Def);
		Ammo[i] = {Def.Magazine, Reserve};
		ClientAmmo(i, Def.Magazine, Reserve);
	}
}
