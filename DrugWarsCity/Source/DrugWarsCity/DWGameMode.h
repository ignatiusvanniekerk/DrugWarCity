#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "DWTypes.h"
#include "DWGameMode.generated.h"

class ADWPlayerController;
class ADWInteractable;
class ADWNpc;

/**
 * Owns the entire run: time, market prices, money, inventory, heat, events.
 * The city block itself is spawned procedurally in StartPlay().
 */
UCLASS()
class DRUGWARSCITY_API ADWGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ADWGameMode();

	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;

	// ------------------------------------------------------------------ run state
	UPROPERTY(VisibleAnywhere) int32 Day = 1;
	UPROPERTY(VisibleAnywhere) int32 MaxDays = 30;
	UPROPERTY(VisibleAnywhere) int32 Cash = 2000;
	UPROPERTY(VisibleAnywhere) int32 Debt = 5500;
	UPROPERTY(VisibleAnywhere) int32 Bank = 0;
	UPROPERTY(VisibleAnywhere) int32 Heat = 0;
	UPROPERTY(VisibleAnywhere) int32 Health = 20;
	UPROPERTY(VisibleAnywhere) int32 MaxHealth = 20;
	UPROPERTY(VisibleAnywhere) int32 CoatCapacity = 100;
	UPROPERTY(VisibleAnywhere) int32 Guns = 0;
	int32 Inventory[DW_NumDrugs] = { 0 };
	int32 Stash[DW_NumDrugs] = { 0 };

	UPROPERTY(VisibleAnywhere) bool bRunOver = false;
	UPROPERTY(VisibleAnywhere) FString RunOverReason;
	UPROPERTY(VisibleAnywhere) FString CurrentDistrict = TEXT("Old Town");
	UPROPERTY(VisibleAnywhere) int32 CurrentDistrictIndex = 0;
	// Last on-land pawn position; falling into the water puts you back here.
	UPROPERTY() FVector LastSafeGroundLocation = FVector(0.f, -1000.f, 1530.f);

	// ------------------------------------------------------------------ static data
	UPROPERTY() TArray<FGoodDef> Goods;
	UPROPERTY() TArray<FText> DistrictNames;
	UPROPERTY() TArray<FLinearColor> DistrictColors;
	UPROPERTY() TArray<FDWMarket> Markets;

	// ------------------------------------------------------------------ events
	UPROPERTY() int32 PendingEvent = 0;
	UPROPERTY() int32 EventGood = 0;
	UPROPERTY() int32 EventQty = 0;
	UPROPERTY() int32 EventPrice = 0;
	UPROPERTY() int32 EventMarket = 0;

	// Arrival events are delivered by an NPC when one is handy: RollEvent
	// stores the event here and the NPC seeks the player out; talking to
	// that NPC plays it (TryDeliverPendingEvent). Null = show directly.
	UPROPERTY(VisibleAnywhere) TObjectPtr<ADWNpc> EventNpc;
	UPROPERTY() FText StoredEventTitle;
	UPROPERTY() FText StoredEventBody;
	UPROPERTY() TArray<FDWEventOption> StoredEventOptions;

	// ------------------------------------------------------------------ queries
	int32 GetPrice(int32 MarketIdx, int32 GoodIdx) const;
	int32 GetUsedCapacity() const;
	int32 GetFreeCapacity() const;
	int32 GetNetWorth() const;
	int32 GetInventoryValue() const;
	int32 GetHeatPct() const { return FMath::Clamp(Heat, 0, 100); }
	FString FormatMoney(int32 Amount) const;
	FText SpotName(EDWSpot Spot, int32 MarketIdx) const;

	// ------------------------------------------------------------------ actions
	bool Buy(int32 MarketIdx, int32 GoodIdx, int32 Qty, FText& OutMsg);
	bool BuyMax(int32 MarketIdx, int32 GoodIdx, FText& OutMsg);
	bool Sell(int32 MarketIdx, int32 GoodIdx, int32 Qty, FText& OutMsg);
	bool SellAll(int32 MarketIdx, int32 GoodIdx, FText& OutMsg);
	bool Deposit(int32 Amount, FText& OutMsg);
	bool Withdraw(int32 Amount, FText& OutMsg);
	bool Borrow(int32 Amount, FText& OutMsg);
	bool Repay(int32 Amount, FText& OutMsg);
	bool StoreToStash(int32 GoodIdx, int32 Qty, FText& OutMsg);
	bool TakeFromStash(int32 GoodIdx, int32 Qty, FText& OutMsg);
	bool UpgradeCoat(FText& OutMsg);
	bool Heal(int32 Points, FText& OutMsg);
	bool BuyGun(FText& OutMsg);

	// ------------------------------------------------------------------ time / events
	void AdvanceDay(const FString& Reason);
	void EnterDistrict(int32 DistrictIndex);
	void ResolveEvent(int32 Choice);
	// If Npc is carrying a pending arrival event, play it now (called from
	// the player controller when the player talks to that NPC). Returns
	// true when the event screen was opened instead of normal talk.
	bool TryDeliverPendingEvent(ADWNpc* Npc);
	void FinishRun(const FString& Reason);
	void RestartRun();

	ADWPlayerController* GetDWPlayerController() const;

	// Dev-only self-test; runs when the game is launched with -DWSmokeTest.
	void RunSmokeTest();

protected:
	void SmokeStageTwo();
	void SmokeStageThree();
	void SmokeStageFour();

	void BuildCity();
	void BuildGoods();
	void RollPrices();
	void ApplyInterest();
	void MaybeTriggerEvent();
	void RollEvent();
	ADWNpc* FindEventNpc(const FVector& PlayerLoc);
	int32 RandomInt(int32 Min, int32 Max) const;
	float RandomFloat() const;

	FRandomStream Rng;
};
