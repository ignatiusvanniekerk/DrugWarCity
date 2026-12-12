#include "DWInteractable.h"
#include "DWNpc.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"

ADWInteractable::ADWInteractable()
{
	PrimaryActorTick.bCanEverTick = true;

	Trigger = CreateDefaultSubobject<USphereComponent>(TEXT("Trigger"));
	Trigger->InitSphereRadius(320.f);
	Trigger->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	SetRootComponent(Trigger);

	Marker = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Marker"));
	Marker->SetupAttachment(Trigger);
	Marker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Marker->SetRelativeLocation(FVector(0.f, 0.f, 110.f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderMesh.Succeeded())
	{
		Marker->SetStaticMesh(CylinderMesh.Object);
	}
	Marker->SetRelativeScale3D(FVector(0.9f, 0.9f, 2.2f));

	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(Trigger);
	Label->SetRelativeLocation(FVector(0.f, 0.f, 300.f));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetWorldSize(46.f);
	Label->SetTextRenderColor(FColor(255, 240, 200));
	Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Trigger);
	Glow->SetRelativeLocation(FVector(0.f, 0.f, 200.f));
	Glow->SetIntensity(4000.f);
	Glow->SetAttenuationRadius(900.f);
	Glow->SetCastShadows(false);
}

void ADWInteractable::BeginPlay()
{
	Super::BeginPlay();
	RefreshLabel();
}

void ADWInteractable::RefreshLabel()
{
	Label->SetText(LabelText);
	Label->SetTextRenderColor(FColor(
		FMath::Clamp(AccentColor.R, 0.f, 1.f) * 255,
		FMath::Clamp(AccentColor.G, 0.f, 1.f) * 255,
		FMath::Clamp(AccentColor.B, 0.f, 1.f) * 255));

	Glow->SetLightColor(AccentColor);

	if (UMaterialInstanceDynamic* MID = Marker->CreateAndSetMaterialInstanceDynamic(0))
	{
		MID->SetVectorParameterValue(TEXT("Color"), AccentColor);
	}
}

void ADWInteractable::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Make the label face the local player camera.
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (APawn* Pawn = PC->GetPawn())
		{
			const FVector ToCam = Pawn->GetPawnViewLocation() - Label->GetComponentLocation();
			if (ToCam.SizeSquared() > 1.f)
			{
				Label->SetWorldRotation(ToCam.Rotation());
			}
		}
	}

	// Gentle bob so hotspots read as interactive.
	const float T = GetWorld()->GetTimeSeconds();
	const float Bob = FMath::Sin(T * 2.f) * 10.f;
	Marker->SetRelativeLocation(FVector(0.f, 0.f, 110.f + Bob));
}

FText ADWInteractable::GetPromptText() const
{
	switch (SpotType)
	{
	case EDWSpot::Market:
		return FText::FromString(FString::Printf(TEXT("Trade at %s"), *LabelText.ToString()));
	case EDWSpot::Bank:
		return FText::FromString(TEXT("Enter the Merchants' Guild"));
	case EDWSpot::LoanShark:
		return FText::FromString(TEXT("Talk to the moneylender"));
	case EDWSpot::Stash:
		return FText::FromString(TEXT("Open your hidden cache"));
	case EDWSpot::Clinic:
		return FText::FromString(TEXT("Visit the apothecary"));
	case EDWSpot::Dealer:
		return FText::FromString(TEXT("See what the blacksmith has"));
	case EDWSpot::Apartment:
		return FText::FromString(TEXT("Return to your lodgings"));
	case EDWSpot::Talk:
		if (TalkNpc && TalkNpc->IsSeekingPlayer())
		{
			return FText::FromString(FString::Printf(TEXT("Talk to %s — they want a word"), *LabelText.ToString()));
		}
		return FText::FromString(FString::Printf(TEXT("Talk to %s"), *LabelText.ToString()));
	}
	return FText::FromString(TEXT("Interact"));
}
