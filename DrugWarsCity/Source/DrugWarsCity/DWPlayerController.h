#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "DWTypes.h"
#include "DWPlayerController.generated.h"

class ADWGameMode;
class SDWGameUI;

/** Owns the Slate UI, input mode, focused hotspot and the active event. */
UCLASS()
class DRUGWARSCITY_API ADWPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ADWPlayerController();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupInputComponent() override;

	// ---------------------------------------------------------------- screens
	UPROPERTY(VisibleAnywhere) EDWScreen Screen = EDWScreen::None;

	void SetScreen(EDWScreen NewScreen);
	void CloseScreen();
	void OpenSpot(EDWSpot Spot, int32 MarketIdx);
	void RestartRun();

	int32 GetTradeMarketIdx() const { return TradeMarketIdx; }
	FString GetTradeDistrictName() const;

	// ---------------------------------------------------------------- events
	UPROPERTY() FText EventTitle;
	UPROPERTY() FText EventBody;
	UPROPERTY() TArray<FDWEventOption> EventOptions;

	void BeginEvent(const FText& Title, const FText& Body, const TArray<FDWEventOption>& Options);
	void ShowEventResult(const FText& Result);

	// ---------------------------------------------------------------- hud helpers
	void ShowToast(const FString& Message, float Seconds = 5.f);
	bool HasToast() const;
	FText GetToastText() const;

	void TryInteract();

	ADWGameMode* GetGameMode() const;

	bool HasGameUI() const { return GameUI.IsValid(); }
	FVector2D GetGameUISize() const;

protected:
	void OnEscapePressed();
	void OnHelpPressed();
	void CreateUI();

	UPROPERTY() int32 TradeMarketIdx = 0;

	TSharedPtr<SDWGameUI> GameUI;

	double ToastUntil = 0.0;
	FText ToastText;
};
