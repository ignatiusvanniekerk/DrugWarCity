#pragma once

#include "CoreMinimal.h"
#include "DWTypes.generated.h"

/** The classic Drug Wars goods plus the one-off gun purchase. */
UENUM()
enum class EDWGood : uint8
{
	Acid,
	Cocaine,
	Ecstasy,
	Heroin,
	Ludes,
	Weed,
	Gun,
	Count UMETA(Hidden)
};

constexpr int32 DW_NumDrugs = 6;

/** What kind of business a hotspot offers. */
UENUM()
enum class EDWSpot : uint8
{
	Market,
	Bank,
	LoanShark,
	Stash,
	Clinic,
	Dealer,
	Apartment,
	Talk
};

/** Which full-screen panel is currently open. */
UENUM()
enum class EDWScreen : uint8
{
	None,
	Trade,
	Bank,
	Loan,
	Stash,
	Clinic,
	Dealer,
	Apartment,
	Event,
	Summary,
	Help,
	Talk
};

USTRUCT()
struct FGoodDef
{
	GENERATED_BODY()

	FString Key;
	FText Name;
	int32 MinPrice = 100;
	int32 MaxPrice = 1000;
	FLinearColor Color = FLinearColor::White;
	FString Flavor;
};

USTRUCT()
struct FDWEventOption
{
	GENERATED_BODY()

	FText Label;
	int32 Choice = 0;
};

/** Prices for one market district, indexed by EDWGood. */
USTRUCT()
struct FDWMarket
{
	GENERATED_BODY()

	int32 Prices[DW_NumDrugs] = { 0, 0, 0, 0, 0, 0 };
};
