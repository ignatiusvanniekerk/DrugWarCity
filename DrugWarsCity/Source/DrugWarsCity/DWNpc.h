#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DWNpc.generated.h"

class USkeletalMeshComponent;
class UAnimationAsset;

/**
 * A wandering town NPC (CR-pack Manny-skeleton characters).
 * Idles (MM_Idle), strolls around its home point (MM_Walk_InPlace), and can be
 * talked to: it spawns an attached Talk interactable, and the dialogue panel
 * reads DisplayName / RoleLabel / StoryLines via the player controller.
 */
UCLASS()
class DRUGWARSCITY_API ADWNpc : public AActor
{
	GENERATED_BODY()

public:
	ADWNpc();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	// Dialogue data (set by BuildCity before FinishSpawning).
	UPROPERTY(EditAnywhere) FString DisplayName;
	UPROPERTY(EditAnywhere) FString RoleLabel;
	UPROPERTY() TArray<FString> StoryLines;

	// Skeletal mesh asset path (CR pack, Manny skeleton).
	UPROPERTY(EditAnywhere) FString MeshPath;

	UPROPERTY(EditAnywhere) float WanderRadius = 700.f;
	UPROPERTY(EditAnywhere) float WalkSpeed = 110.f;

	// Arrival-event delivery: when the game mode assigns a district-entry
	// event to this NPC, it hurries after the player and waits to be talked
	// to (see ADWGameMode::TryDeliverPendingEvent).
	void SeekPlayer();
	void StopSeeking();
	bool IsSeekingPlayer() const { return bSeekingPlayer; }

protected:
	void PickNewTarget();
	bool IsWalkableTarget(const FVector& Target) const;
	void SetWalkingAnim(bool bWalking);
	void ApplyWalkAnimRate();
	void FaceTowards(const FVector& TargetLocation, float DeltaSeconds);
	void SnapToGround();

	UPROPERTY(VisibleAnywhere) TObjectPtr<USkeletalMeshComponent> Body;

	UPROPERTY() TObjectPtr<UAnimationAsset> IdleAnim;
	UPROPERTY() TObjectPtr<UAnimationAsset> WalkAnim;

	FVector HomeLocation = FVector::ZeroVector;
	FVector WanderTarget = FVector::ZeroVector;
	float IdleTimer = 0.f;
	bool bWalking = false;
	bool bSeekingPlayer = false;
	// Smoothed ground speed (cm/s): actual movement eases toward the desired
	// speed so starts, stops and arrivals look natural, and the walk-cycle
	// playback rate tracks it to avoid foot-slide.
	float CurrentSpeed = 0.f;
};
