#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "DWTypes.h"
#include "DWCharacter.generated.h"

class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class ADWInteractable;
struct FInputActionValue;

/** First-person city walker: walk, sprint, jump, look, interact. */
UCLASS()
class DRUGWARSCITY_API ADWCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ADWCharacter();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PossessedBy(AController* NewController) override;

	ADWInteractable* GetFocusedSpot() const { return FocusedSpot.Get(); }

protected:
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void StartSprint();
	void StopSprint();
	void DoInteract();

	void AddInputMapping();

	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> Camera;

	UPROPERTY() TObjectPtr<UInputMappingContext> MappingContext;
	UPROPERTY() TObjectPtr<UInputAction> IA_Move;
	UPROPERTY() TObjectPtr<UInputAction> IA_Look;
	UPROPERTY() TObjectPtr<UInputAction> IA_Jump;
	UPROPERTY() TObjectPtr<UInputAction> IA_Sprint;
	UPROPERTY() TObjectPtr<UInputAction> IA_Interact;

	TWeakObjectPtr<ADWInteractable> FocusedSpot;

	float WalkSpeed = 340.f;
	float SprintSpeed = 640.f;
};
