#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DWTypes.h"
#include "DWInteractable.generated.h"

class ADWNpc;
class USphereComponent;
class UStaticMeshComponent;
class UTextRenderComponent;
class UPointLightComponent;

/**
 * A walk-up business: market stall, bank window, loan shark, stash, clinic, dealer.
 * Shows a floating label and can be used with the interact key.
 */
UCLASS()
class DRUGWARSCITY_API ADWInteractable : public AActor
{
	GENERATED_BODY()

public:
	ADWInteractable();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere) EDWSpot SpotType = EDWSpot::Market;
	UPROPERTY(EditAnywhere) int32 MarketIndex = 0;
	UPROPERTY(EditAnywhere) FText LabelText;
	UPROPERTY(EditAnywhere) FLinearColor AccentColor = FLinearColor(0.2f, 0.9f, 0.4f);
	// Talk spots only: the NPC this spot belongs to.
	UPROPERTY() TObjectPtr<ADWNpc> TalkNpc;

	FText GetPromptText() const;
	FText GetDistricLabel() const;

protected:
	void RefreshLabel();

	UPROPERTY(VisibleAnywhere) TObjectPtr<USphereComponent> Trigger;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Marker;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UTextRenderComponent> Label;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> Glow;
};
