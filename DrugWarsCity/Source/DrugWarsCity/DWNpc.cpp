#include "DWNpc.h"

#include "DWInteractable.h"
#include "DWPlayerController.h"
#include "DWTypes.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"

namespace
{
	const TCHAR* IdleAnimPath = TEXT("/Game/CR/Demo/Animations/Manny/MM_Idle.MM_Idle");
	const TCHAR* WalkAnimPath = TEXT("/Game/CR/Demo/Animations/Manny/MM_Walk_InPlace.MM_Walk_InPlace");
	const TCHAR* DefaultMeshPath = TEXT("/Game/CR/LQ/CharacterModular/Modular_001_Bergs01/Mesh/SKM_Bergs01_1.SKM_Bergs01_1");
}

ADWNpc::ADWNpc()
{
	PrimaryActorTick.bCanEverTick = true;

	Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body"));
	SetRootComponent(Body);
	Body->SetMobility(EComponentMobility::Movable);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetCastShadow(true);
}

void ADWNpc::BeginPlay()
{
	Super::BeginPlay();

	HomeLocation = GetActorLocation();
	WanderTarget = HomeLocation;
	IdleTimer = FMath::FRandRange(1.f, 3.f);

	if (USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr,
		MeshPath.IsEmpty() ? DefaultMeshPath : *MeshPath))
	{
		Body->SetSkeletalMesh(Mesh);
	}
	Body->SetAnimationMode(EAnimationMode::AnimationSingleNode);

	IdleAnim = LoadObject<UAnimationAsset>(nullptr, IdleAnimPath);
	WalkAnim = LoadObject<UAnimationAsset>(nullptr, WalkAnimPath);
	SetWalkingAnim(false);

	// Talk spot that follows this NPC (hidden marker/label/glow: the NPC is the visual).
	if (ADWInteractable* Spot = GetWorld()->SpawnActor<ADWInteractable>(GetActorLocation(), FRotator::ZeroRotator))
	{
		Spot->SpotType = EDWSpot::Talk;
		Spot->MarketIndex = 0;
		Spot->LabelText = FText::FromString(DisplayName);
		Spot->TalkNpc = this;
		Spot->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);

		TArray<UStaticMeshComponent*> Statics;
		Spot->GetComponents(Statics);
		for (UStaticMeshComponent* Comp : Statics)
		{
			Comp->SetVisibility(false);
		}
		TArray<UTextRenderComponent*> Texts;
		Spot->GetComponents(Texts);
		for (UTextRenderComponent* Comp : Texts)
		{
			Comp->SetVisibility(false);
		}
		TArray<UPointLightComponent*> Lights;
		Spot->GetComponents(Lights);
		for (UPointLightComponent* Comp : Lights)
		{
			Comp->SetVisibility(false);
			Comp->SetIntensity(0.f);
		}
	}
}

void ADWNpc::SetWalkingAnim(bool bWalkingNow)
{
	if (UAnimationAsset* Anim = bWalkingNow ? WalkAnim.Get() : IdleAnim.Get())
	{
		Body->PlayAnimation(Anim, true);
	}
	bWalking = bWalkingNow;
}

void ADWNpc::PickNewTarget()
{
	const float Angle = FMath::DegreesToRadians(FMath::FRandRange(0.f, 360.f));
	const float Dist = FMath::FRandRange(120.f, WanderRadius);
	WanderTarget = HomeLocation + FVector(FMath::Cos(Angle) * Dist, FMath::Sin(Angle) * Dist, 0.f);
	SetWalkingAnim(true);
}

void ADWNpc::SeekPlayer()
{
	bSeekingPlayer = true;
}

void ADWNpc::StopSeeking()
{
	if (!bSeekingPlayer)
	{
		return;
	}
	bSeekingPlayer = false;
	WanderTarget = HomeLocation;
	if (bWalking)
	{
		SetWalkingAnim(false);
	}
	IdleTimer = 1.f;
}

void ADWNpc::SnapToGround()
{
	if (UWorld* World = GetWorld())
	{
		const FVector Now = GetActorLocation();
		FHitResult GroundHit;
		const FCollisionQueryParams Params(FName(TEXT("NpcGround")), false, this);
		if (World->LineTraceSingleByChannel(GroundHit, Now + FVector(0.f, 0.f, 500.f),
			Now + FVector(0.f, 0.f, -500.f), ECC_Visibility, Params))
		{
			SetActorLocation(FVector(Now.X, Now.Y, GroundHit.ImpactPoint.Z), false);
		}
	}
}

void ADWNpc::FaceTowards(const FVector& TargetLocation, float DeltaSeconds)
{
	const FVector ToTarget = TargetLocation - GetActorLocation();
	if (ToTarget.SizeSquared2D() < 1.f)
	{
		return;
	}
	const float DesiredYaw = ToTarget.Rotation().Yaw;
	const FRotator NewRot = FMath::RInterpTo(GetActorRotation(), FRotator(0.f, DesiredYaw, 0.f), DeltaSeconds, 6.f);
	SetActorRotation(NewRot);
}

void ADWNpc::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	ADWPlayerController* PC = Cast<ADWPlayerController>(GetWorld()->GetFirstPlayerController());
	if (PC && PC->Screen == EDWScreen::Talk && PC->GetTalkTarget() == this)
	{
		// Talking: stand still and face the player.
		if (bWalking)
		{
			SetWalkingAnim(false);
		}
		if (APawn* PlayerPawn = PC->GetPawn())
		{
			FaceTowards(PlayerPawn->GetActorLocation(), DeltaSeconds);
		}
		return;
	}
	if (PC && PC->Screen != EDWScreen::None)
	{
		if (bWalking)
		{
			SetWalkingAnim(false);
		}
		return;
	}

	// Carrying an arrival event: hurry after the player, then wait to be
	// talked to (talking delivers the event; see ADWGameMode).
	if (bSeekingPlayer)
	{
		APawn* PlayerPawn = PC ? PC->GetPawn() : nullptr;
		if (!PlayerPawn)
		{
			StopSeeking();
			return;
		}
		const FVector PlayerLoc = PlayerPawn->GetActorLocation();
		const FVector Loc = GetActorLocation();
		const float Dist = FVector::Dist2D(Loc, PlayerLoc);
		if (Dist < 260.f)
		{
			if (bWalking)
			{
				SetWalkingAnim(false);
			}
			FaceTowards(PlayerLoc, DeltaSeconds);
			return;
		}
		if (!bWalking)
		{
			SetWalkingAnim(true);
		}
		FaceTowards(PlayerLoc, DeltaSeconds);
		const FVector Dir = (PlayerLoc - Loc).GetSafeNormal2D();
		SetActorLocation(Loc + Dir * FMath::Min(300.f * DeltaSeconds, Dist), false);
		SnapToGround();
		return;
	}

	if (!bWalking)
	{
		IdleTimer -= DeltaSeconds;
		if (IdleTimer <= 0.f)
		{
			PickNewTarget();
		}
		return;
	}

	const FVector Loc = GetActorLocation();
	const FVector ToTarget = WanderTarget - Loc;
	const float Dist = ToTarget.Size2D();
	if (Dist < 60.f)
	{
		SetWalkingAnim(false);
		IdleTimer = FMath::FRandRange(2.f, 5.f);
		return;
	}

	const FVector Dir = ToTarget.GetSafeNormal2D();
	FaceTowards(WanderTarget, DeltaSeconds);
	SetActorLocation(Loc + Dir * FMath::Min(WalkSpeed * DeltaSeconds, Dist), false);

	// Follow terrain height so walkers stay grounded on the island slopes.
	SnapToGround();
}
