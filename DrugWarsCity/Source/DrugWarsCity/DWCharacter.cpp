#include "DWCharacter.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "InputActionValue.h"
#include "DWInteractable.h"
#include "DWPlayerController.h"
#include "Engine/World.h"

ADWCharacter::ADWCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(34.f, 88.f);

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = true;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = false;
	Move->MaxWalkSpeed = WalkSpeed;
	Move->JumpZVelocity = 430.f;
	Move->AirControl = 0.25f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	Camera->SetupAttachment(GetCapsuleComponent());
	Camera->SetRelativeLocation(FVector(0.f, 0.f, 64.f));
	Camera->bUsePawnControlRotation = true;

	BaseEyeHeight = 64.f;
}

void ADWCharacter::BeginPlay()
{
	Super::BeginPlay();
	AddInputMapping();
}

void ADWCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	AddInputMapping();
}

void ADWCharacter::AddInputMapping()
{
	if (MappingContext)
	{
		return;
	}

	MappingContext = NewObject<UInputMappingContext>(this, TEXT("DW_MappingContext"));

	IA_Move = NewObject<UInputAction>(this, TEXT("IA_Move"));
	IA_Move->ValueType = EInputActionValueType::Axis2D;

	IA_Look = NewObject<UInputAction>(this, TEXT("IA_Look"));
	IA_Look->ValueType = EInputActionValueType::Axis2D;

	IA_Jump = NewObject<UInputAction>(this, TEXT("IA_Jump"));
	IA_Jump->ValueType = EInputActionValueType::Boolean;

	IA_Sprint = NewObject<UInputAction>(this, TEXT("IA_Sprint"));
	IA_Sprint->ValueType = EInputActionValueType::Boolean;

	IA_Interact = NewObject<UInputAction>(this, TEXT("IA_Interact"));
	IA_Interact->ValueType = EInputActionValueType::Boolean;

	// WASD -> Axis2D (X = strafe, Y = forward)
	FEnhancedActionKeyMapping& MW = MappingContext->MapKey(IA_Move, EKeys::W);
	MW.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(this));
	FEnhancedActionKeyMapping& MS = MappingContext->MapKey(IA_Move, EKeys::S);
	MS.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(this));
	MS.Modifiers.Add(NewObject<UInputModifierNegate>(this));
	MappingContext->MapKey(IA_Move, EKeys::D);
	FEnhancedActionKeyMapping& MA = MappingContext->MapKey(IA_Move, EKeys::A);
	MA.Modifiers.Add(NewObject<UInputModifierNegate>(this));

	MappingContext->MapKey(IA_Look, EKeys::Mouse2D);
	MappingContext->MapKey(IA_Jump, EKeys::SpaceBar);
	MappingContext->MapKey(IA_Sprint, EKeys::LeftShift);
	MappingContext->MapKey(IA_Interact, EKeys::E);

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
			ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Subsystem->AddMappingContext(MappingContext, 0);
		}
	}
}

void ADWCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (!IA_Move)
	{
		AddInputMapping();
	}

	UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	UE_LOG(LogTemp, Display, TEXT("[DW] Input component: %s (%s)"),
		*PlayerInputComponent->GetClass()->GetName(), EIC ? TEXT("enhanced") : TEXT("LEGACY - bindings will fail"));
	if (!EIC)
	{
		return;
	}

	EIC->BindAction(IA_Move, ETriggerEvent::Triggered, this, &ADWCharacter::Move);
	EIC->BindAction(IA_Look, ETriggerEvent::Triggered, this, &ADWCharacter::Look);
	EIC->BindAction(IA_Jump, ETriggerEvent::Started, this, &ACharacter::Jump);
	EIC->BindAction(IA_Jump, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
	EIC->BindAction(IA_Sprint, ETriggerEvent::Started, this, &ADWCharacter::StartSprint);
	EIC->BindAction(IA_Sprint, ETriggerEvent::Completed, this, &ADWCharacter::StopSprint);
	EIC->BindAction(IA_Interact, ETriggerEvent::Started, this, &ADWCharacter::DoInteract);
}

void ADWCharacter::Move(const FInputActionValue& Value)
{
	const ADWPlayerController* PC = Cast<ADWPlayerController>(GetController());
	if (PC && PC->Screen != EDWScreen::None)
	{
		return;
	}

	const FVector2D Axis = Value.Get<FVector2D>();
	if (Axis.SizeSquared() > 0.f)
	{
		static bool bLoggedMove = false;
		if (!bLoggedMove)
		{
			bLoggedMove = true;
			UE_LOG(LogTemp, Display, TEXT("[DW] MOVE input active axis=%s loc=%s"),
				*Axis.ToString(), *GetActorLocation().ToString());
		}
	}
	if (Controller && Axis.SizeSquared() > 0.f)
	{
		const FRotator YawRotation(0.f, Controller->GetControlRotation().Yaw, 0.f);
		const FRotationMatrix YawMatrix(YawRotation);
		AddMovementInput(YawMatrix.GetUnitAxis(EAxis::X), Axis.Y);
		AddMovementInput(YawMatrix.GetUnitAxis(EAxis::Y), Axis.X);
	}
}

void ADWCharacter::Look(const FInputActionValue& Value)
{
	const ADWPlayerController* PC = Cast<ADWPlayerController>(GetController());
	if (PC && PC->Screen != EDWScreen::None)
	{
		return;
	}

	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(-Axis.Y);
}

void ADWCharacter::StartSprint()
{
	GetCharacterMovement()->MaxWalkSpeed = SprintSpeed;
}

void ADWCharacter::StopSprint()
{
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
}

void ADWCharacter::DoInteract()
{
	if (ADWPlayerController* PC = Cast<ADWPlayerController>(GetController()))
	{
		UE_LOG(LogTemp, Display, TEXT("[DW] INTERACT pressed screen=%d focused=%s"),
			(int32)PC->Screen, FocusedSpot.IsValid() ? *FocusedSpot->GetName() : TEXT("none"));
		PC->TryInteract();
	}
}

void ADWCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	FocusedSpot = nullptr;

	FVector ViewLocation;
	FRotator ViewRotation;
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->GetPlayerViewPoint(ViewLocation, ViewRotation);
	}
	else
	{
		return;
	}

	const FVector End = ViewLocation + ViewRotation.Vector() * 520.f;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DWInteractTrace), false, this);
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, ViewLocation, End, ECC_Visibility, Params))
	{
		if (ADWInteractable* Spot = Cast<ADWInteractable>(Hit.GetActor()))
		{
			FocusedSpot = Spot;
		}
	}
}
