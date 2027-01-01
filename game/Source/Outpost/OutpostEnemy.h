#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "OutpostData.h"
#include "OutpostEnemy.generated.h"

class AOutpostCharacter;

USTRUCT()
struct FOutpostEnemyState
{
	GENERATED_BODY()

	/** Goes up with every respawn, so clients can tell a new enemy from the old body. */
	UPROPERTY() uint8 Generation = 0;
	UPROPERTY() uint8 DefIndex = 0;
	UPROPERTY() bool bDead = true;
	UPROPERTY() float Health = 0.f;
	/** One bit per part that has been shot off. */
	UPROPERTY() uint16 BrokenParts = 0;
	UPROPERTY() FVector_NetQuantizeNormal LastHitDirection = FVector::ForwardVector;
};

/** A creature that runs at the nearest player. Values come from enemies.json. */
UCLASS()
class AOutpostEnemy : public ACharacter
{
	GENERATED_BODY()

public:
	AOutpostEnemy();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

	// Server
	void Activate(int32 DefIndex, const FVector& Location);
	/** Returns true when this hit killed it. */
	bool ApplyHit(int32 Part, float Damage, const FVector& Direction, float Knockback);
	bool IsReusable() const;

	// Everywhere
	/** Test switch: enemies stand still and do not attack. */
	static bool AreFrozen();
	bool IsAlive() const { return !State.bDead; }
	const FOutpostEnemyDef& Def() const;
	int32 FindPart(const UPrimitiveComponent* Component) const;
	bool IsWeakspot(int32 Part) const { return Part == HeadPart; }
	static constexpr int32 NumParts() { return PartCount; }
	uint8 GetGeneration() const { return State.Generation; }
	/** Immediate reaction on the shooter's screen. Returns true when the shot should count as a kill there. */
	bool ShowHit(int32 Part, const FVector& Point, const FVector& Direction, float Damage);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastHit(uint8 Part, FVector_NetQuantize Point, FVector_NetQuantizeNormal Direction, APawn* Shooter);

	/** The attacked player decides on their own screen whether the bite lands. */
	UFUNCTION(NetMulticast, Reliable)
	void MulticastAttack(AOutpostCharacter* Target);

	/** Server: when the last bite was due, to check what clients report. */
	double LastBiteTime = -100.0;

private:
	static constexpr int32 BodyPart = 0;
	static constexpr int32 HeadPart = 1;
	static constexpr int32 FirstPlate = 2;
	static constexpr int32 FirstLeg = 5;
	static constexpr int32 PartCount = 9;

	struct FPart
	{
		TObjectPtr<UStaticMeshComponent> Mesh;
		FTransform Home;
	};

	virtual void BeginPlay() override;
	void BuildParts();
	void ResetParts();
	void ThrowPart(int32 Part, const FVector& Direction, float Speed);
	void Think(float DeltaSeconds);
	FLinearColor Color(const TArray<float>& Rgb) const;

	UFUNCTION()
	void OnRep_State(const FOutpostEnemyState& Old);

	UPROPERTY(ReplicatedUsing = OnRep_State)
	FOutpostEnemyState State;

	UPROPERTY()
	TObjectPtr<USceneComponent> Visual;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> PartMeshes;

	TArray<FPart> Parts;
	float PartHealth[PartCount] = {};
	float PredictedHealth = 0.f;
	FVector Flinch = FVector::ZeroVector;
	float Windup = 0.f;
	float WindupLength = 0.f;
	float RunPhase = 0.f;
	double DeadSince = -100.0;
	double NextAttack = 0.0;
	double StaggeredUntil = 0.0;
	bool bAlerted = false;
};
