#include "DWGameMode.h"
#include "DWPlayerController.h"
#include "DWCharacter.h"
#include "DWInteractable.h"
#include "DWNpc.h"
#include "Engine/World.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/TextRenderActor.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/Pawn.h"
#include "Components/StaticMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "TimerManager.h"
#include "UnrealClient.h"

namespace
{
	const FVector DistrictCenters[] = {
		FVector(0.f, 0.f, 1330.f),              // Old Town hub (round centre island plateau)
		FVector(32000.f, 32000.f, 1321.f),      // Market Square (NE corner island)
		FVector(32000.f, -32000.f, 1321.f),     // Riverside (SE corner island)
		FVector(-32000.f, -32000.f, 1321.f),    // Outskirts (SW corner island)
		FVector(-32000.f, 32000.f, 1321.f)      // Forge District (NW corner island, sculpted landscape)
	};

	UMaterialInterface* GetBaseMaterial()
	{
		static UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr,
			TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		return Mat;
	}

	UStaticMesh* GetCubeMesh()
	{
		static UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		return Mesh;
	}

	AStaticMeshActor* SpawnBox(UWorld* World, const FVector& Location, const FVector& Size,
		const FLinearColor& Color, const FRotator& Rotation = FRotator::ZeroRotator)
	{
		AStaticMeshActor* Actor = World->SpawnActor<AStaticMeshActor>(Location, Rotation);
		if (!Actor)
		{
			return nullptr;
		}
		UStaticMeshComponent* Mesh = Actor->GetStaticMeshComponent();
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetStaticMesh(GetCubeMesh());
		Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Actor->SetActorScale3D(Size / 100.f);

		if (UMaterialInterface* Base = GetBaseMaterial())
		{
			if (UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, Actor))
			{
				MID->SetVectorParameterValue(TEXT("Color"), Color);
				Mesh->SetMaterial(0, MID);
			}
		}
		return Actor;
	}

	UStaticMesh* GetCylinderMesh()
	{
		static UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		return Mesh;
	}

	// Coloured cylinder (islands, bridge pillars). Size is full dimensions in cm.
	AStaticMeshActor* SpawnCylinder(UWorld* World, const FVector& Location, const FVector& Size,
		const FLinearColor& Color, const FRotator& Rotation = FRotator::ZeroRotator)
	{
		AStaticMeshActor* Actor = World->SpawnActor<AStaticMeshActor>(Location, Rotation);
		if (!Actor)
		{
			return nullptr;
		}
		UStaticMeshComponent* Mesh = Actor->GetStaticMeshComponent();
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetStaticMesh(GetCylinderMesh());
		Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Actor->SetActorScale3D(Size / 100.f);

		if (UMaterialInterface* Base = GetBaseMaterial())
		{
			if (UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, Actor))
			{
				MID->SetVectorParameterValue(TEXT("Color"), Color);
				Mesh->SetMaterial(0, MID);
			}
		}
		return Actor;
	}

	// MedievalPack house bodies (/Game/Imported/MedievalPack/Buildings). Loaded once;
	// empty if the assets are missing, in which case BuildCity falls back to boxes.
	const TArray<UStaticMesh*>& GetMedievalHouseMeshes()
	{
		static TArray<UStaticMesh*> Meshes;
		static bool bLoaded = false;
		if (!bLoaded)
		{
			bLoaded = true;
			const TCHAR* Paths[] = {
				TEXT("/Game/Imported/MedievalPack/Buildings/SM_BLD_body_v01_01.SM_BLD_body_v01_01"),
				TEXT("/Game/Imported/MedievalPack/Buildings/SM_BLD_body_v02_01.SM_BLD_body_v02_01"),
				TEXT("/Game/Imported/MedievalPack/Buildings/SM_BLD_body_v03_01.SM_BLD_body_v03_01"),
				TEXT("/Game/Imported/MedievalPack/Buildings/SM_BLD_body_v04_01.SM_BLD_body_v04_01"),
				TEXT("/Game/Imported/MedievalPack/Buildings/SM_BLD_body_v05_01.SM_BLD_body_v05_01"),
				TEXT("/Game/Imported/MedievalPack/Buildings/SM_BLD_body_v06_01.SM_BLD_body_v06_01"),
				TEXT("/Game/Imported/MedievalPack/Buildings/SM_BLD_body_v07_01.SM_BLD_body_v07_01")
			};
			for (const TCHAR* Path : Paths)
			{
				if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Path))
				{
					Meshes.Add(Mesh);
				}
			}
		}
		return Meshes;
	}

	// Spawn one pack house at ground level, scaled to fit the 11 m building grid,
	// plus an invisible cube collider matching its footprint. Returns the house.
	AStaticMeshActor* SpawnMedievalHouse(UWorld* World, const FVector& Location, UStaticMesh* Mesh, float Yaw)
	{
		if (!World || !Mesh)
		{
			return nullptr;
		}
		const FBoxSphereBounds Bounds = Mesh->GetBounds();
		const FVector Extent = Bounds.BoxExtent;
		const float MaxHorizontal = FMath::Max(Extent.X, Extent.Y) * 2.f;
		const float Scale = FMath::Min(1.f, 980.f / FMath::Max(MaxHorizontal, 1.f));
		const float Height = Extent.Z * 2.f * Scale;
		const FRotator Rotation(0.f, Yaw, 0.f);

		AStaticMeshActor* Actor = World->SpawnActor<AStaticMeshActor>(Location, Rotation);
		if (!Actor)
		{
			return nullptr;
		}
		if (UStaticMeshComponent* Comp = Actor->GetStaticMeshComponent())
		{
			Comp->SetMobility(EComponentMobility::Static);
			Comp->SetStaticMesh(Mesh);
			Comp->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		}
		Actor->SetActorScale3D(FVector(Scale));

		// Invisible footprint collider (the pack meshes may not carry usable collision).
		const FVector CenterOffset = Rotation.RotateVector(FVector(Bounds.Origin.X, Bounds.Origin.Y, 0.f)) * Scale;
		const FVector ColliderSize(Extent.X * 2.f * Scale + 60.f, Extent.Y * 2.f * Scale + 60.f, Height);
		if (AStaticMeshActor* Collider = SpawnBox(World, Location + CenterOffset + FVector(0.f, 0.f, Height * 0.5f),
			ColliderSize, FLinearColor::Black, Rotation))
		{
			Collider->SetActorHiddenInGame(true);
			Collider->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
		}
		return Actor;
	}

	// AdvancedVillagePack trees (/Game/AdvancedVillagePack/Meshes/SM_Tree_Var01..05).
	const TArray<UStaticMesh*>& GetForestTreeMeshes()
	{
		static TArray<UStaticMesh*> Meshes;
		static bool bLoaded = false;
		if (!bLoaded)
		{
			bLoaded = true;
			const TCHAR* Paths[] = {
				TEXT("/Game/AdvancedVillagePack/Meshes/SM_Tree_Var01.SM_Tree_Var01"),
				TEXT("/Game/AdvancedVillagePack/Meshes/SM_Tree_Var02.SM_Tree_Var02"),
				TEXT("/Game/AdvancedVillagePack/Meshes/SM_Tree_Var03.SM_Tree_Var03"),
				TEXT("/Game/AdvancedVillagePack/Meshes/SM_Tree_Var04.SM_Tree_Var04"),
				TEXT("/Game/AdvancedVillagePack/Meshes/SM_Tree_Var05.SM_Tree_Var05")
			};
			for (const TCHAR* Path : Paths)
			{
				if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Path))
				{
					Meshes.Add(Mesh);
				}
			}
		}
		return Meshes;
	}

	// AdvancedVillagePack small props (barrels, crates, sacks, pots, hay, stones...).
	const TArray<UStaticMesh*>& GetSmallPropMeshes()
	{
		static TArray<UStaticMesh*> Meshes;
		static bool bLoaded = false;
		if (!bLoaded)
		{
			bLoaded = true;
			const TCHAR* Paths[] = {
				TEXT("/Game/AdvancedVillagePack/Meshes/SM_Barrel.SM_Barrel"),
				TEXT("/Game/AdvancedVillagePack/Meshes/SM_Crate_Closed.SM_Crate_Closed"),
				TEXT("/Game/AdvancedVillagePack/Meshes/SM_Sack_Var01.SM_Sack_Var01"),
				TEXT("/Game/AdvancedVillagePack/Meshes/SM_Pot_Var01.SM_Pot_Var01"),
				TEXT("/Game/AdvancedVillagePack/Meshes/SM_Hay_Small_Var01.SM_Hay_Small_Var01"),
				TEXT("/Game/AdvancedVillagePack/Meshes/SM_Stone_Medium_Var01.SM_Stone_Medium_Var01"),
				TEXT("/Game/AdvancedVillagePack/Meshes/SM_Flower_Var01.SM_Flower_Var01"),
				TEXT("/Game/AdvancedVillagePack/Meshes/SM_Mushroom_Var01.SM_Mushroom_Var01"),
				TEXT("/Game/AdvancedVillagePack/Meshes/SM_Log_Var01.SM_Log_Var01"),
				TEXT("/Game/AdvancedVillagePack/Meshes/SM_Pumpkin_Var01.SM_Pumpkin_Var01")
			};
			for (const TCHAR* Path : Paths)
			{
				if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Path))
				{
					Meshes.Add(Mesh);
				}
			}
		}
		return Meshes;
	}

	// One decorative forest tree, grounded by its bounds. No collision (canopy/trunk
	// are dressing; houses and landmarks keep the real colliders).
	AStaticMeshActor* SpawnForestTree(UWorld* World, const FVector& Location, UStaticMesh* Mesh, float Yaw, float Scale)
	{
		if (!World || !Mesh)
		{
			return nullptr;
		}
		const FBoxSphereBounds Bounds = Mesh->GetBounds();
		const float MinZ = Bounds.Origin.Z - Bounds.BoxExtent.Z;
		AStaticMeshActor* Actor = World->SpawnActor<AStaticMeshActor>(
			Location + FVector(0.f, 0.f, -MinZ * Scale), FRotator(0.f, Yaw, 0.f));
		if (!Actor)
		{
			return nullptr;
		}
		if (UStaticMeshComponent* Comp = Actor->GetStaticMeshComponent())
		{
			Comp->SetMobility(EComponentMobility::Static);
			Comp->SetStaticMesh(Mesh);
			Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		Actor->SetActorScale3D(FVector(Scale));
		return Actor;
	}

	void SpawnSign(UWorld* World, const FString& Text, const FVector& Location, const FLinearColor& Color,
		const FRotator& Rotation, float WorldSize = 180.f)
	{
		ATextRenderActor* Actor = World->SpawnActor<ATextRenderActor>(Location, Rotation);
		if (!Actor)
		{
			return;
		}
		UTextRenderComponent* Comp = Actor->GetTextRender();
		Comp->SetText(FText::FromString(Text));
		Comp->SetWorldSize(WorldSize);
		Comp->SetHorizontalAlignment(EHTA_Center);
		Comp->SetTextRenderColor(FColor(
			FMath::Clamp(Color.R, 0.f, 1.f) * 255,
			FMath::Clamp(Color.G, 0.f, 1.f) * 255,
			FMath::Clamp(Color.B, 0.f, 1.f) * 255));
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}

ADWGameMode::ADWGameMode()
{
	PrimaryActorTick.bCanEverTick = true;

	DefaultPawnClass = ADWCharacter::StaticClass();
	PlayerControllerClass = ADWPlayerController::StaticClass();

	// Classic Drug Wars starting line.
	Cash = 2000;
	Debt = 5500;
	Bank = 0;
	Heat = 0;
	Health = 20;
	MaxHealth = 20;
	CoatCapacity = 100;
	Day = 1;
	MaxDays = 30;
}

void ADWGameMode::StartPlay()
{
	Super::StartPlay();

	Rng.Initialize((int32)(FDateTime::UtcNow().GetTicks() & 0x7fffffff));
	BuildGoods();
	BuildCity();
	RollPrices();

	CurrentDistrictIndex = 0;
	CurrentDistrict = TEXT("Old Town");

	UE_LOG(LogTemp, Display, TEXT("[DW] StartPlay day=%d cash=%d debt=%d goods=%d markets=%d"),
		Day, Cash, Debt, Goods.Num(), Markets.Num());

	if (ADWPlayerController* PC = GetDWPlayerController())
	{
		PC->ShowToast(TEXT("Day 1. You owe the moneylender $5,500. Walk the town, buy low, sell high."), 8.f);
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("DWSmokeTest")))
	{
		FTimerHandle Handle;
		GetWorldTimerManager().SetTimer(Handle, this, &ADWGameMode::RunSmokeTest, 1.5f, false);
		UE_LOG(LogTemp, Display, TEXT("[DW] Smoke test scheduled."));
	}
}

void ADWGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bRunOver)
	{
		return;
	}

	ADWPlayerController* PC = GetDWPlayerController();
	if (!PC)
	{
		return;
	}

	// Don't let the world tick over while a menu is open.
	if (PC->Screen != EDWScreen::None)
	{
		return;
	}

	APawn* Pawn = PC->GetPawn();
	if (!Pawn)
	{
		return;
	}

	const FVector P = Pawn->GetActorLocation();

	// Open world: the five islands sit ~1330 up with the sea surface at z=-150.
	// Falling off an island into the water puts you back on the last shore.
	if (P.Z < -40.f)
	{
		Pawn->SetActorLocation(LastSafeGroundLocation);
		PC->ShowToast(TEXT("You slip into the shallows and wade back to shore."), 3.f);
		return;
	}
	if (P.Z > 800.f)
	{
		LastSafeGroundLocation = P;
	}

	// District = nearest island centre (hub or one of the four corner islands).
	int32 Idx = 0;
	float BestDist2 = BIG_NUMBER;
	for (int32 D = 0; D < 5; ++D)
	{
		const float Dist2 = FVector::DistSquared2D(P, DistrictCenters[D]);
		if (Dist2 < BestDist2)
		{
			BestDist2 = Dist2;
			Idx = D;
		}
	}

	if (Idx != CurrentDistrictIndex)
	{
		EnterDistrict(Idx);
	}
}

void ADWGameMode::BuildGoods()
{
	Goods.Empty();
	Goods.Add({ TEXT("acid"), FText::FromString(TEXT("Acid")), 1000, 4500,
		FLinearColor(0.75f, 0.95f, 0.25f), TEXT("Blotter tabs with a cartoon sun on them.") });
	Goods.Add({ TEXT("cocaine"), FText::FromString(TEXT("Cocaine")), 15000, 30000,
		FLinearColor(0.95f, 0.97f, 1.0f), TEXT("The white whale. Too rich for your blood. For now.") });
	Goods.Add({ TEXT("ecstasy"), FText::FromString(TEXT("Ecstasy")), 1000, 4000,
		FLinearColor(0.25f, 0.9f, 0.95f), TEXT("Smiley-faced pills from a guy named after a rodent.") });
	Goods.Add({ TEXT("heroin"), FText::FromString(TEXT("Heroin")), 5000, 14000,
		FLinearColor(0.85f, 0.7f, 0.45f), TEXT("Brown powder, heavy risk, heavier margins.") });
	Goods.Add({ TEXT("ludes"), FText::FromString(TEXT("Ludes")), 100, 600,
		FLinearColor(0.95f, 0.5f, 0.8f), TEXT("Quaaludes. The floor is a suggestion.") });
	Goods.Add({ TEXT("weed"), FText::FromString(TEXT("Weed")), 150, 600,
		FLinearColor(0.35f, 0.85f, 0.35f), TEXT("Brick weed in a sandwich bag. America's starter drug.") });

	DistrictNames = {
		FText::FromString(TEXT("Old Town")),
		FText::FromString(TEXT("Market Square")),
		FText::FromString(TEXT("Riverside")),
		FText::FromString(TEXT("Outskirts")),
		FText::FromString(TEXT("Forge District"))
	};

	DistrictColors = {
		FLinearColor(0.95f, 0.8f, 0.35f),
		FLinearColor(0.95f, 0.62f, 0.25f),
		FLinearColor(0.35f, 0.75f, 0.8f),
		FLinearColor(0.55f, 0.85f, 0.45f),
		FLinearColor(0.95f, 0.45f, 0.2f)
	};

	Markets.Empty();
	Markets.SetNum(4);
}

void ADWGameMode::RollPrices()
{
	// Per-district bias, goods order: Acid, Cocaine, Ecstasy, Heroin, Ludes, Weed.
	static const float Bias[4][DW_NumDrugs] = {
		{ 0.95f, 1.30f, 1.10f, 1.00f, 1.05f, 1.00f }, // Market Square
		{ 1.10f, 1.05f, 1.00f, 0.80f, 1.00f, 0.65f }, // Riverside
		{ 1.00f, 1.15f, 0.85f, 1.05f, 0.70f, 0.80f }, // Outskirts
		{ 0.80f, 1.10f, 1.05f, 1.10f, 1.00f, 1.00f }  // Forge District
	};

	const float Swing = 1.45f;

	for (int32 M = 0; M < Markets.Num(); ++M)
	{
		for (int32 G = 0; G < DW_NumDrugs; ++G)
		{
			const FGoodDef& Def = Goods[G];
			int32 Base = Rng.RandRange(Def.MinPrice, Def.MaxPrice);
			float Price = Base * Bias[M][G] * Rng.FRandRange(0.72f, Swing);
			Price = FMath::Max(25.f, Price);
			// Round to something that looks like a street price.
			int32 Rounded = FMath::RoundToInt(Price / 5.f) * 5;
			Markets[M].Prices[G] = Rounded;
		}
	}
}

int32 ADWGameMode::GetPrice(int32 MarketIdx, int32 GoodIdx) const
{
	if (!Markets.IsValidIndex(MarketIdx) || GoodIdx < 0 || GoodIdx >= DW_NumDrugs)
	{
		return 0;
	}
	return Markets[MarketIdx].Prices[GoodIdx];
}

int32 ADWGameMode::GetUsedCapacity() const
{
	int32 Used = 0;
	for (int32 G = 0; G < DW_NumDrugs; ++G)
	{
		Used += Inventory[G];
	}
	return Used;
}

int32 ADWGameMode::GetFreeCapacity() const
{
	return FMath::Max(0, CoatCapacity - GetUsedCapacity());
}

int32 ADWGameMode::GetInventoryValue() const
{
	int64 Total = 0;
	for (int32 G = 0; G < DW_NumDrugs; ++G)
	{
		int64 Sum = 0;
		for (int32 M = 0; M < Markets.Num(); ++M)
		{
			Sum += GetPrice(M, G);
		}
		const int32 Avg = Markets.Num() > 0 ? (int32)(Sum / Markets.Num()) : 0;
		Total += (int64)Avg * Inventory[G];
	}
	return (int32)FMath::Clamp<int64>(Total, 0, MAX_int32);
}

int32 ADWGameMode::GetNetWorth() const
{
	return Cash + Bank + GetInventoryValue() - Debt;
}

FString ADWGameMode::FormatMoney(int32 Amount) const
{
	const bool bNeg = Amount < 0;
	FString Digits = FString::FromInt(FMath::Abs(Amount));
	FString Out;
	int32 Count = 0;
	for (int32 i = Digits.Len() - 1; i >= 0; --i)
	{
		Out.InsertAt(0, Digits[i]);
		++Count;
		if (Count % 3 == 0 && i > 0)
		{
			Out.InsertAt(0, TEXT(','));
		}
	}
	return (bNeg ? TEXT("-$") : TEXT("$")) + Out;
}

FText ADWGameMode::SpotName(EDWSpot Spot, int32 MarketIdx) const
{
	switch (Spot)
	{
	case EDWSpot::Market:
		if (DistrictNames.IsValidIndex(MarketIdx + 1))
		{
			return FText::FromString(DistrictNames[MarketIdx + 1].ToString() + TEXT(" Bazaar"));
		}
		return FText::FromString(TEXT("Bazaar"));
	case EDWSpot::Bank: return FText::FromString(TEXT("Merchants' Guild"));
	case EDWSpot::LoanShark: return FText::FromString(TEXT("The Moneylender"));
	case EDWSpot::Stash: return FText::FromString(TEXT("Hidden Cache"));
	case EDWSpot::Clinic: return FText::FromString(TEXT("The Apothecary"));
	case EDWSpot::Dealer: return FText::FromString(TEXT("The Blacksmith"));
	case EDWSpot::Apartment: return FText::FromString(TEXT("Your Lodgings"));
	}
	return FText::FromString(TEXT("Spot"));
}

// ----------------------------------------------------------------------------- buys / sells

bool ADWGameMode::Buy(int32 MarketIdx, int32 GoodIdx, int32 Qty, FText& OutMsg)
{
	if (bRunOver || Qty <= 0 || !Markets.IsValidIndex(MarketIdx) || GoodIdx < 0 || GoodIdx >= DW_NumDrugs)
	{
		return false;
	}

	const int32 Price = GetPrice(MarketIdx, GoodIdx);
	const int64 Cost = (int64)Price * Qty;
	if (Cost > Cash)
	{
		OutMsg = FText::FromString(TEXT("You don't have that kind of cash."));
		return false;
	}
	if (GetUsedCapacity() + Qty > CoatCapacity)
	{
		OutMsg = FText::FromString(TEXT("Your trench coat can't hold that much."));
		return false;
	}

	Cash -= (int32)Cost;
	Inventory[GoodIdx] += Qty;
	OutMsg = FText::FromString(FString::Printf(TEXT("Bought %d %s for %s."),
		Qty, *Goods[GoodIdx].Name.ToString(), *FormatMoney((int32)Cost)));
	return true;
}

bool ADWGameMode::BuyMax(int32 MarketIdx, int32 GoodIdx, FText& OutMsg)
{
	const int32 Price = GetPrice(MarketIdx, GoodIdx);
	if (Price <= 0)
	{
		return false;
	}
	const int32 Afford = Cash / Price;
	const int32 Fit = GetFreeCapacity();
	const int32 Qty = FMath::Min(Afford, Fit);
	if (Qty <= 0)
	{
		OutMsg = FText::FromString(TEXT("You can't afford even one, or you have no room."));
		return false;
	}
	return Buy(MarketIdx, GoodIdx, Qty, OutMsg);
}

bool ADWGameMode::Sell(int32 MarketIdx, int32 GoodIdx, int32 Qty, FText& OutMsg)
{
	if (bRunOver || Qty <= 0 || !Markets.IsValidIndex(MarketIdx) || GoodIdx < 0 || GoodIdx >= DW_NumDrugs)
	{
		return false;
	}
	if (Inventory[GoodIdx] < Qty)
	{
		OutMsg = FText::FromString(TEXT("You don't have that many."));
		return false;
	}

	const int32 Price = GetPrice(MarketIdx, GoodIdx);
	const int32 Total = Price * Qty;
	Inventory[GoodIdx] -= Qty;
	Cash += Total;
	OutMsg = FText::FromString(FString::Printf(TEXT("Sold %d %s for %s."),
		Qty, *Goods[GoodIdx].Name.ToString(), *FormatMoney(Total)));
	return true;
}

bool ADWGameMode::SellAll(int32 MarketIdx, int32 GoodIdx, FText& OutMsg)
{
	return Sell(MarketIdx, GoodIdx, Inventory[GoodIdx], OutMsg);
}

// ----------------------------------------------------------------------------- bank / loan / stash

bool ADWGameMode::Deposit(int32 Amount, FText& OutMsg)
{
	Amount = FMath::Min(Amount, Cash);
	if (Amount <= 0)
	{
		OutMsg = FText::FromString(TEXT("Nothing to deposit."));
		return false;
	}
	Cash -= Amount;
	Bank += Amount;
	OutMsg = FText::FromString(FString::Printf(TEXT("Deposited %s. The teller doesn't look up."), *FormatMoney(Amount)));
	return true;
}

bool ADWGameMode::Withdraw(int32 Amount, FText& OutMsg)
{
	Amount = FMath::Min(Amount, Bank);
	if (Amount <= 0)
	{
		OutMsg = FText::FromString(TEXT("Nothing to withdraw."));
		return false;
	}
	Bank -= Amount;
	Cash += Amount;
	OutMsg = FText::FromString(FString::Printf(TEXT("Withdrew %s."), *FormatMoney(Amount)));
	return true;
}

bool ADWGameMode::Borrow(int32 Amount, FText& OutMsg)
{
	if (Amount <= 0)
	{
		return false;
	}
	if (Debt + Amount > 40000)
	{
		OutMsg = FText::FromString(TEXT("The shark laughs. 'You're already in too deep, pal.'"));
		return false;
	}
	Cash += Amount;
	Debt += Amount;
	OutMsg = FText::FromString(FString::Printf(TEXT("Borrowed %s. The interest clock starts now."), *FormatMoney(Amount)));
	return true;
}

bool ADWGameMode::Repay(int32 Amount, FText& OutMsg)
{
	Amount = FMath::Min3(Amount, Cash, Debt);
	if (Amount <= 0)
	{
		OutMsg = FText::FromString(TEXT("Nothing to repay."));
		return false;
	}
	Cash -= Amount;
	Debt -= Amount;
	OutMsg = FText::FromString(FString::Printf(TEXT("Paid back %s. Debt now %s."),
		*FormatMoney(Amount), *FormatMoney(Debt)));
	return true;
}

bool ADWGameMode::StoreToStash(int32 GoodIdx, int32 Qty, FText& OutMsg)
{
	if (GoodIdx < 0 || GoodIdx >= DW_NumDrugs || Inventory[GoodIdx] <= 0)
	{
		return false;
	}
	Qty = FMath::Min(Qty, Inventory[GoodIdx]);
	Inventory[GoodIdx] -= Qty;
	Stash[GoodIdx] += Qty;
	OutMsg = FText::FromString(FString::Printf(TEXT("Cached %d %s."), Qty, *Goods[GoodIdx].Name.ToString()));
	return true;
}

bool ADWGameMode::TakeFromStash(int32 GoodIdx, int32 Qty, FText& OutMsg)
{
	if (GoodIdx < 0 || GoodIdx >= DW_NumDrugs || Stash[GoodIdx] <= 0)
	{
		return false;
	}
	Qty = FMath::Min(Qty, Stash[GoodIdx]);
	if (GetUsedCapacity() + Qty > CoatCapacity)
	{
		Qty = GetFreeCapacity();
	}
	if (Qty <= 0)
	{
		OutMsg = FText::FromString(TEXT("Your satchel is already full."));
		return false;
	}
	Stash[GoodIdx] -= Qty;
	Inventory[GoodIdx] += Qty;
	OutMsg = FText::FromString(FString::Printf(TEXT("Took %d %s from the cache."), Qty, *Goods[GoodIdx].Name.ToString()));
	return true;
}

bool ADWGameMode::UpgradeCoat(FText& OutMsg)
{
	const int32 Cost = 1500;
	if (CoatCapacity >= 200)
	{
		OutMsg = FText::FromString(TEXT("This coat has no more pockets to sew."));
		return false;
	}
	if (Cash < Cost)
	{
		OutMsg = FText::FromString(TEXT("You need $1,500 for a bigger coat."));
		return false;
	}
	Cash -= Cost;
	CoatCapacity = FMath::Min(200, CoatCapacity + 25);
	OutMsg = FText::FromString(FString::Printf(TEXT("New coat, more pockets. Capacity now %d."), CoatCapacity));
	return true;
}

bool ADWGameMode::Heal(int32 Points, FText& OutMsg)
{
	const int32 Missing = MaxHealth - Health;
	Points = FMath::Clamp(Points, 0, Missing);
	const int32 Cost = Points * 150;
	if (Points <= 0)
	{
		OutMsg = FText::FromString(TEXT("You're already patched up."));
		return false;
	}
	if (Cash < Cost)
	{
		Points = Cash / 150;
	}
	const int32 ActualCost = Points * 150;
	if (Points <= 0)
	{
		OutMsg = FText::FromString(TEXT("You can't afford treatment."));
		return false;
	}
	Cash -= ActualCost;
	Health += Points;
	OutMsg = FText::FromString(FString::Printf(TEXT("Patched up %d HP for %s."), Points, *FormatMoney(ActualCost)));
	return true;
}

bool ADWGameMode::BuyGun(FText& OutMsg)
{
	if (Guns > 0)
	{
		OutMsg = FText::FromString(TEXT("You already carry an iron blade."));
		return false;
	}
	const int32 Cost = 2500;
	if (Cash < Cost)
	{
		OutMsg = FText::FromString(TEXT("The blacksmith shakes his head. 'Come back with real coin.'"));
		return false;
	}
	Cash -= Cost;
	Guns = 1;
	OutMsg = FText::FromString(TEXT("You bought a sturdy iron blade. Fight odds improved."));
	return true;
}

// ----------------------------------------------------------------------------- time & districts

void ADWGameMode::ApplyInterest()
{
	Debt = FMath::RoundToInt(Debt * 1.06f);
	Bank = FMath::RoundToInt(Bank * 1.03f);
}

void ADWGameMode::AdvanceDay(const FString& Reason)
{
	if (bRunOver)
	{
		return;
	}

	++Day;
	ApplyInterest();
	Heat = FMath::Clamp(Heat + 2, 0, 100);
	RollPrices();

	if (ADWPlayerController* PC = GetDWPlayerController())
	{
		PC->ShowToast(FString::Printf(TEXT("Day %d of %d. %s"), Day, MaxDays, *Reason), 6.f);
	}

	if (Day > MaxDays)
	{
		FinishRun(TEXT("Thirty days gone. The moneylender wants his coin, and the town moves on."));
		return;
	}

	MaybeTriggerEvent();
}

void ADWGameMode::EnterDistrict(int32 DistrictIndex)
{
	if (bRunOver || DistrictIndex == CurrentDistrictIndex)
	{
		return;
	}
	if (!DistrictNames.IsValidIndex(DistrictIndex))
	{
		return;
	}

	// Abandon any undelivered NPC-carried event from the previous area.
	if (EventNpc)
	{
		EventNpc->StopSeeking();
		EventNpc = nullptr;
		PendingEvent = 0;
	}

	CurrentDistrictIndex = DistrictIndex;
	CurrentDistrict = DistrictNames[DistrictIndex].ToString();

	AdvanceDay(FString::Printf(TEXT("You make your way into %s."), *CurrentDistrict));
}

// ----------------------------------------------------------------------------- events

int32 ADWGameMode::RandomInt(int32 Min, int32 Max) const
{
	return Rng.RandRange(Min, Max);
}

float ADWGameMode::RandomFloat() const
{
	return Rng.FRand();
}

void ADWGameMode::MaybeTriggerEvent()
{
	const float Chance = FMath::Clamp(0.42f + Heat / 260.f, 0.f, 0.85f);
	if (RandomFloat() > Chance)
	{
		return;
	}
	RollEvent();
}

void ADWGameMode::RollEvent()
{
	ADWPlayerController* PC = GetDWPlayerController();
	if (!PC || bRunOver)
	{
		return;
	}

	struct FWeighted { int32 Type; int32 Weight; };
	TArray<FWeighted> Pool = {
		{ 1, 18 + Heat / 2 }, // police
		{ 2, 15 },            // mugging
		{ 3, 10 },            // crash
		{ 4, 10 },            // spike
		{ 5, 10 },            // found stash
		{ 6, 12 },            // cheap offer
		{ 7, 8 }              // tip-off
	};

	int32 TotalWeight = 0;
	for (const FWeighted& W : Pool)
	{
		TotalWeight += W.Weight;
	}
	int32 Pick = RandomInt(0, TotalWeight - 1);
	int32 Type = 1;
	for (const FWeighted& W : Pool)
	{
		if (Pick < W.Weight)
		{
			Type = W.Type;
			break;
		}
		Pick -= W.Weight;
	}

	PendingEvent = Type;
	EventGood = RandomInt(0, DW_NumDrugs - 1);
	EventMarket = RandomInt(0, 3);
	EventQty = 0;
	EventPrice = 0;

	TArray<FDWEventOption> Options;
	FText Title;
	FText Body;

	switch (Type)
	{
	case 1:
	{
		Title = FText::FromString(TEXT("SHAKEDOWN"));
		EventPrice = 250 + Heat * 7 + RandomInt(0, 150);
		Body = FText::FromString(FString::Printf(
			TEXT("A cruiser rolls up on you. 'You look like you're carrying more than groceries,' the cop says, tapping his nightstick. His partner is already out of the car. You're carrying %d heat."),
			Heat));
		Options.Add({ FText::FromString(TEXT("RUN FOR IT")), 1 });
		Options.Add({ FText::FromString(FString::Printf(TEXT("BRIBE HIM (%s)"), *FormatMoney(EventPrice))), 2 });
		Options.Add({ FText::FromString(TEXT("FIGHT")), 3 });
		break;
	}
	case 2:
	{
		Title = FText::FromString(TEXT("AMBUSH"));
		Body = FText::FromString(TEXT("Two ruffians with cudgels step out of an alley. 'Empty the pockets, traveler.'"));
		Options.Add({ FText::FromString(TEXT("HAND OVER YOUR CASH")), 1 });
		Options.Add({ FText::FromString(TEXT("SWING FIRST")), 2 });
		break;
	}
	case 3:
	{
		const FString GoodName = Goods[EventGood].Name.ToString();
		const FString MarketName = DistrictNames[EventMarket + 1].ToString();
		Markets[EventMarket].Prices[EventGood] = FMath::Max(25,
			FMath::RoundToInt(Markets[EventMarket].Prices[EventGood] * 0.55f));
		Title = FText::FromString(TEXT("MARKET CRASH"));
		Body = FText::FromString(FString::Printf(
			TEXT("The town watch raided a smuggler's cellar and every peddler is dumping stock. %s prices just fell through the floor in %s."),
			*GoodName, *MarketName));
		Options.Add({ FText::FromString(TEXT("DAMN.")), 1 });
		break;
	}
	case 4:
	{
		const FString GoodName = Goods[EventGood].Name.ToString();
		const FString MarketName = DistrictNames[EventMarket + 1].ToString();
		Markets[EventMarket].Prices[EventGood] = FMath::RoundToInt(
			Markets[EventMarket].Prices[EventGood] * 1.65f);
		Title = FText::FromString(TEXT("MARKET SPIKE"));
		Body = FText::FromString(FString::Printf(
			TEXT("A river barge lost a shipment below the falls. %s is suddenly worth its weight in gold in %s."),
			*GoodName, *MarketName));
		Options.Add({ FText::FromString(TEXT("GOOD TO KNOW.")), 1 });
		break;
	}
	case 5:
	{
		const int32 Found = RandomInt(1, 4);
		const FString GoodName = Goods[EventGood].Name.ToString();
		const int32 Fit = FMath::Min(Found, GetFreeCapacity());
		Inventory[EventGood] += Fit;
		Title = FText::FromString(TEXT("FOUND CACHE"));
		Body = Fit > 0
			? FText::FromString(FString::Printf(TEXT("Behind a cellar barrel: a pouch with %d hits of %s. Finders keepers. You pocket %d."), Found, *GoodName, Fit))
			: FText::FromString(FString::Printf(TEXT("Behind a cellar barrel: %d hits of %s. Your satchel is too full to take any."), Found, *GoodName));
		Options.Add({ FText::FromString(TEXT("NICE.")), 1 });
		break;
	}
	case 6:
	{
		EventQty = RandomInt(5, 20);
		const int32 MarketPrice = GetPrice(EventMarket, EventGood);
		EventPrice = FMath::Max(10, FMath::RoundToInt(MarketPrice * 0.55f));
		const FString GoodName = Goods[EventGood].Name.ToString();
		Title = FText::FromString(TEXT("CHEAP OFFER"));
		Body = FText::FromString(FString::Printf(
			TEXT("A nervous guy in a tracksuit opens his jacket. '%d %s, %s each. No questions.'"),
			EventQty, *GoodName, *FormatMoney(EventPrice)));
		Options.Add({ FText::FromString(FString::Printf(TEXT("BUY (%s)"), *FormatMoney(EventPrice * EventQty))), 1 });
		Options.Add({ FText::FromString(TEXT("WALK AWAY")), 2 });
		break;
	}
	case 7:
	default:
	{
		int32 BestMarket = 0;
		for (int32 M = 1; M < Markets.Num(); ++M)
		{
			if (GetPrice(M, EventGood) > GetPrice(BestMarket, EventGood))
			{
				BestMarket = M;
			}
		}
		EventMarket = BestMarket;
		const FString GoodName = Goods[EventGood].Name.ToString();
		const FString MarketName = DistrictNames[BestMarket + 1].ToString();
		Title = FText::FromString(TEXT("TIP-OFF"));
		Body = FText::FromString(FString::Printf(
			TEXT("A guy at the bar leans in: '%s is paying top dollar in %s right now. Don't tell anyone I said so.'"),
			*GoodName, *MarketName));
		Options.Add({ FText::FromString(TEXT("APPRECIATE IT.")), 1 });
		break;
	}
	}

	// Deliver through an NPC when one is handy: the nearest townsperson on
	// this island seeks the player out, and talking to them plays the event
	// (see TryDeliverPendingEvent). Falls back to showing it directly.
	StoredEventTitle = Title;
	StoredEventBody = Body;
	StoredEventOptions = Options;
	EventNpc = FindEventNpc(PC->GetPawn() ? PC->GetPawn()->GetActorLocation() : FVector::ZeroVector);
	if (EventNpc)
	{
		EventNpc->SeekPlayer();
		PC->ShowToast(FString::Printf(TEXT("%s hurries after you — they want a word."),
			*EventNpc->DisplayName), 5.f);
		UE_LOG(LogTemp, Display, TEXT("[DW] Event %d assigned to NPC %s in %s"), Type,
			*EventNpc->DisplayName, *CurrentDistrict);
	}
	else
	{
		UE_LOG(LogTemp, Display, TEXT("[DW] Event %d: no NPC near, showing directly"), Type);
		PC->BeginEvent(Title, Body, Options);
	}
}

ADWNpc* ADWGameMode::FindEventNpc(const FVector& PlayerLoc)
{
	ADWNpc* Best = nullptr;
	float BestDist2 = 4000.f * 4000.f;
	for (TActorIterator<ADWNpc> It(GetWorld()); It; ++It)
	{
		ADWNpc* Npc = *It;
		const FVector Loc = Npc->GetActorLocation();

		// Same island only: NPC and player must share the nearest centre,
		// so the NPC can actually walk to the player over land.
		int32 NpcIdx = 0;
		float NpcBest = BIG_NUMBER;
		for (int32 D = 0; D < 5; ++D)
		{
			const float D2 = FVector::DistSquared2D(Loc, DistrictCenters[D]);
			if (D2 < NpcBest)
			{
				NpcBest = D2;
				NpcIdx = D;
			}
		}
		if (NpcIdx != CurrentDistrictIndex)
		{
			continue;
		}

		const float Dist2 = FVector::DistSquared2D(Loc, PlayerLoc);
		if (Dist2 < BestDist2)
		{
			BestDist2 = Dist2;
			Best = Npc;
		}
	}
	return Best;
}

bool ADWGameMode::TryDeliverPendingEvent(ADWNpc* Npc)
{
	if (!Npc || PendingEvent == 0 || EventNpc.Get() != Npc)
	{
		return false;
	}
	ADWPlayerController* PC = GetDWPlayerController();
	if (!PC)
	{
		return false;
	}

	const FString Body = FString::Printf(TEXT("%s hurries over and blocks your path. "), *Npc->DisplayName)
		+ StoredEventBody.ToString();
	Npc->StopSeeking();
	EventNpc = nullptr;
	PC->BeginEvent(StoredEventTitle, FText::FromString(Body), StoredEventOptions);
	return true;
}

void ADWGameMode::ResolveEvent(int32 Choice)
{
	if (EventNpc)
	{
		EventNpc->StopSeeking();
		EventNpc = nullptr;
	}
	if (Choice == -1 || PendingEvent == 0)
	{
		PendingEvent = 0;
		return;
	}

	ADWPlayerController* PC = GetDWPlayerController();
	const int32 Type = PendingEvent;
	PendingEvent = 0;
	FText Result;

	switch (Type)
	{
	case 1: // police
	{
		if (Choice == 1) // run
		{
			if (RandomFloat() < 0.62f)
			{
				Heat = FMath::Clamp(Heat + 5, 0, 100);
				Result = FText::FromString(TEXT("You duck into a stairwell and keep moving. The cruiser rolls past. Heat +5."));
			}
			else
			{
				Heat = FMath::Clamp(Heat + 12, 0, 100);
				const int32 Lost = Cash / 3;
				Cash -= Lost;
				for (int32 G = 0; G < DW_NumDrugs; ++G)
				{
					if (Inventory[G] > 0 && RandomFloat() < 0.4f)
					{
						Inventory[G] -= Inventory[G] / 2;
					}
				}
				Health = FMath::Max(1, Health - 3);
				Result = FText::FromString(FString::Printf(
					TEXT("He catches your collar, cracks you across the ribs, and takes %s plus a handful of product. Heat +12, -3 HP."),
					*FormatMoney(Lost)));
			}
		}
		else if (Choice == 2) // bribe
		{
			if (Cash >= EventPrice)
			{
				Cash -= EventPrice;
				Heat = FMath::Clamp(Heat - 15, 0, 100);
				Result = FText::FromString(FString::Printf(
					TEXT("The cop pockets %s without counting it. 'Have a safe night.' Heat -15."),
					*FormatMoney(EventPrice)));
			}
			else
			{
				const int32 Lost = Cash;
				Cash = 0;
				Heat = FMath::Clamp(Heat + 10, 0, 100);
				Result = FText::FromString(FString::Printf(
					TEXT("You don't have the bribe. He takes the %s in your wallet and tells you to get lost. Heat +10."),
					*FormatMoney(Lost)));
			}
		}
		else // fight
		{
			const float Chance = 0.25f + (Guns > 0 ? 0.45f : 0.f);
			if (RandomFloat() < Chance)
			{
				Heat = FMath::Clamp(Heat + 25, 0, 100);
				Result = FText::FromString(TEXT("You catch him flush on the jaw. His partner drags him back to the cruiser. You walk away fast. Heat +25."));
			}
			else
			{
				Heat = FMath::Clamp(Heat + 18, 0, 100);
				const int32 Lost = Cash / 2;
				Cash -= Lost;
				Health -= 9;
				if (Health <= 0)
				{
					FinishRun(TEXT("You swung at a cop and lost. The street keeps what's left of you."));
					return;
				}
				Result = FText::FromString(FString::Printf(
					TEXT("He works you over with the nightstick and takes %s. You crawl home. -9 HP, Heat +18."),
					*FormatMoney(Lost)));
			}
		}
		break;
	}
	case 2: // mugging
	{
		if (Choice == 1)
		{
			const int32 Lost = Cash / 4;
			Cash -= Lost;
			Result = FText::FromString(FString::Printf(
				TEXT("You hand over %s. They jog off laughing. Cheap lesson."),
				*FormatMoney(Lost)));
		}
		else
		{
			if (RandomFloat() < 0.55f)
			{
				Health = FMath::Max(1, Health - 2);
				Result = FText::FromString(TEXT("You crack the first one with a right hook. They scatter. -2 HP, wallet intact."));
			}
			else
			{
				const int32 Lost = (Cash * 2) / 5;
				Cash -= Lost;
				Health = FMath::Max(1, Health - 4);
				Result = FText::FromString(FString::Printf(
					TEXT("A cudgel cracks your arm. They take %s and leave you bleeding. -4 HP."),
					*FormatMoney(Lost)));
			}
		}
		break;
	}
	case 6: // cheap offer
	{
		if (Choice == 1)
		{
			const int64 Cost = (int64)EventPrice * EventQty;
			if (Cost > Cash)
			{
				Result = FText::FromString(TEXT("You don't have enough cash. He melts back into the alley."));
			}
			else if (GetUsedCapacity() + EventQty > CoatCapacity)
			{
				Result = FText::FromString(TEXT("Your coat can't fit the whole lot. He's not splitting it. Deal's off."));
			}
			else
			{
				Cash -= (int32)Cost;
				Inventory[EventGood] += EventQty;
				Heat = FMath::Clamp(Heat + 6, 0, 100);
				Result = FText::FromString(FString::Printf(TEXT("You take all %d %s for %s. Heat +6."),
					EventQty, *Goods[EventGood].Name.ToString(), *FormatMoney((int32)Cost)));
			}
		}
		else
		{
			Result = FText::FromString(TEXT("You keep walking. He's gone before you turn the corner."));
		}
		break;
	}
	default:
		Result = FText::FromString(TEXT("The moment passes."));
		break;
	}

	if (!bRunOver)
	{
		PC->ShowEventResult(Result);
	}
}

// ----------------------------------------------------------------------------- end of run

void ADWGameMode::FinishRun(const FString& Reason)
{
	if (bRunOver)
	{
		return;
	}
	bRunOver = true;
	RunOverReason = Reason;

	if (ADWPlayerController* PC = GetDWPlayerController())
	{
		PC->BeginEvent(FText::FromString(TEXT("RUN OVER")), FText::FromString(Reason),
			{ { FText::FromString(TEXT("SEE THE NUMBERS")), 1 } });
		PC->SetScreen(EDWScreen::Summary);
	}
}

void ADWGameMode::RestartRun()
{
	if (ADWPlayerController* PC = GetDWPlayerController())
	{
		PC->RestartRun();
	}
}

ADWPlayerController* ADWGameMode::GetDWPlayerController() const
{
	return Cast<ADWPlayerController>(UGameplayStatics::GetPlayerController(this, 0));
}

// ----------------------------------------------------------------------------- city block

void ADWGameMode::BuildCity()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Open world: five real terrain islands in open water — the sculpted NW
	// landscape, static-mesh copies of it rotated to the other three corners,
	// and a round centre island for the Old Town hub (all saved in the map as
	// Island_* actors). The saved WATER_Plane_Saved actor (top at z=-150, no
	// collision) is the sea. No bridges: falling in the water teleports you
	// back to the last shore (see Tick).

	const FLinearColor RoadColor(0.34f, 0.30f, 0.23f);

	// Short dirt roads: hub spokes on the flat plateau, and a district approach
	// road from each bazaar toward the island's centre-facing shore.
	for (int32 D = 1; D < 5; ++D)
	{
		const FVector Center = DistrictCenters[D];
		const FVector Out = Center.GetSafeNormal2D();              // hub -> district
		const FRotator YawRot = Out.Rotation();

		SpawnBox(World, Out * 1800.f + FVector(0.f, 0.f, DistrictCenters[0].Z + 4.f), FVector(2000.f, 700.f, 8.f), RoadColor, YawRot);
		SpawnBox(World, Center - Out * 1800.f + FVector(0.f, 0.f, -10.f), FVector(2600.f, 700.f, 40.f), RoadColor, YawRot);
	}

	// Plazas under each district + the Old Town hub.
	for (int32 D = 0; D < 5; ++D)
	{
		const FVector Center = DistrictCenters[D];
		SpawnBox(World, Center + FVector(0.f, 0.f, 8.f), FVector(1800.f, 1800.f, 16.f),
			FLinearColor(0.38f, 0.34f, 0.28f));
	}

	// District signs.
	for (int32 D = 1; D < 5; ++D)
	{
		const FVector Center = DistrictCenters[D];
		const FVector ToCenter = (FVector(0.f, 0.f, 0.f) - Center).GetSafeNormal2D();
		const FVector SignPos = Center + ToCenter * 1050.f + FVector(0.f, 0.f, 420.f);
		SpawnSign(World, DistrictNames[D].ToString(), SignPos, DistrictColors[D],
			ToCenter.Rotation(), 230.f);
	}
	SpawnSign(World, TEXT("OLD TOWN"), FVector(0.f, 1250.f, 1750.f), DistrictColors[0],
		FRotator(0.f, 180.f, 0.f), 230.f);

	// Town houses: MedievalPack bodies on the building grid (square blocks are gone).
	// Falls back to plain boxes only if the pack assets are missing.
	const TArray<UStaticMesh*>& TownHouses = GetMedievalHouseMeshes();
	const TArray<UStaticMesh*>& ForestTrees = GetForestTreeMeshes();
	const TArray<UStaticMesh*>& SmallProps = GetSmallPropMeshes();

	// Runtime houses/trees spawn only where a downward trace finds real island
	// terrain well above the sea (hub plateau + the four corner islands).
	// ReservedCenters are the authored landmark footprints in world space
	// (map actors placed by Scripts/import_buildings.py, now on the islands).
	const FVector ReservedCenters[] = {
		FVector(-1500.f, 0.f, 1330.f),        // Merchants' Guild (hub)
		FVector(0.f, -1700.f, 1330.f),        // tavern / hideout (hub)
		FVector(32707.f, 32707.f, 1332.f),    // Market Square bazaar (NE)
		FVector(32707.f, -32707.f, 1332.f),   // Riverside bazaar (SE)
		FVector(-32707.f, -32707.f, 1332.f),  // Outskirts bazaar (SW)
		FVector(-32707.f, 32707.f, 1332.f),   // Forge District bazaar (NW)
		FVector(-33207.f, -33207.f, 1327.f),  // apothecary (SW)
		FVector(32207.f, -32207.f, 1323.f),   // blacksmith (SE)
		// Little-town cottage clusters around each bazaar (saved MED_House_* actors).
		FVector(33096.f, 34621.f, 0.f), FVector(34621.f, 33096.f, 0.f), FVector(33697.f, 37424.f, 0.f),     // NE town
		FVector(33096.f, -34621.f, 0.f), FVector(34621.f, -33096.f, 0.f), FVector(33697.f, -37424.f, 0.f), // SE town
		FVector(-33096.f, -34621.f, 0.f), FVector(-34621.f, -33096.f, 0.f), FVector(-33697.f, -37424.f, 0.f), // SW town
		FVector(-33096.f, 34621.f, 0.f), FVector(-34621.f, 33096.f, 0.f), FVector(-33697.f, 37424.f, 0.f)  // NW town
	};

	// Terrain height at a point, or false in the sea / off-island. Only real
	// terrain actors count (landscape + Island_* meshes), never a rooftop.
	auto TerrainHeightAt = [World](float X, float Y, float& OutZ) -> bool
	{
		FHitResult Hit;
		const FCollisionQueryParams Params(FName(TEXT("TerrainTrace")), false, nullptr);
		if (!World->LineTraceSingleByChannel(Hit, FVector(X, Y, 20000.f), FVector(X, Y, -1000.f), ECC_Visibility, Params))
		{
			return false;
		}
		if (Hit.ImpactPoint.Z < 300.f)
		{
			return false; // sea floor / below the waterline
		}
		const FString Label = Hit.GetActor() ? Hit.GetActor()->GetActorLabel() : TEXT("");
		if (!Label.StartsWith(TEXT("Island")) && Label != TEXT("Landscape"))
		{
			return false;
		}
		OutZ = Hit.ImpactPoint.Z;
		return true;
	};

	auto IsReserved = [&ReservedCenters](float X, float Y) -> bool
	{
		for (const FVector& Reserved : ReservedCenters)
		{
			if (FVector::Dist2D(FVector(X, Y, 0.f), Reserved) < 2300.f)
			{
				return true;
			}
		}
		return false;
	};

	// Per-island scatter on an 11 m grid. Cells keep clear of the plaza and of
	// the road toward the centre, and must sit on reasonably flat ground.
	for (int32 D = 0; D < 5; ++D)
	{
		const FVector Center = DistrictCenters[D];
		const float Extent = (D == 0) ? 3300.f : 8800.f;
		const FVector Out = (D == 0) ? FVector::ZeroVector : Center.GetSafeNormal2D();
		for (float LX = -Extent; LX <= Extent; LX += 1100.f)
		{
			for (float LY = -Extent; LY <= Extent; LY += 1100.f)
			{
				if (FVector(LX, LY, 0.f).Size2D() < 1450.f)
				{
					continue; // plaza
				}
				if (D == 0)
				{
					if (FMath::Abs(LY - LX) < 650.f || FMath::Abs(LY + LX) < 650.f)
					{
						continue; // hub road spokes
					}
				}
				else
				{
					const FVector Local(LX, LY, 0.f);
					const float Along = FVector::DotProduct(Local, -Out);
					const float Side = FMath::Abs(FVector::DotProduct(Local, FVector(-Out.Y, Out.X, 0.f)));
					if (Along > 0.f && Side < 650.f)
					{
						continue; // approach road
					}
				}
				const float X = Center.X + LX;
				const float Y = Center.Y + LY;
				if (IsReserved(X, Y))
				{
					continue;
				}
				float GroundZ = 0.f;
				if (!TerrainHeightAt(X, Y, GroundZ))
				{
					continue;
				}
				// Flat enough for a building footprint?
				bool bFlat = true;
				for (const FVector& Off : { FVector(500.f, 0.f, 0.f), FVector(-500.f, 0.f, 0.f), FVector(0.f, 500.f, 0.f), FVector(0.f, -500.f, 0.f) })
				{
					float Z = 0.f;
					if (!TerrainHeightAt(X + Off.X, Y + Off.Y, Z) || FMath::Abs(Z - GroundZ) > 300.f)
					{
						bFlat = false;
						break;
					}
				}
				if (!bFlat)
				{
					continue;
				}
				if (RandomFloat() < 0.22f)
				{
					// Gap in the housing: plant a forest tree instead of a house.
					if (!ForestTrees.IsEmpty() && RandomFloat() < 0.9f)
					{
						UStaticMesh* TreeMesh = ForestTrees[RandomInt(0, ForestTrees.Num() - 1)];
						const FVector TreeLoc(X + Rng.FRandRange(-350.f, 350.f), Y + Rng.FRandRange(-350.f, 350.f), GroundZ);
						SpawnForestTree(World, TreeLoc, TreeMesh, Rng.FRandRange(0.f, 360.f), Rng.FRandRange(0.55f, 0.9f));
					}
					continue;
				}
				if (!TownHouses.IsEmpty())
				{
					UStaticMesh* HouseMesh = TownHouses[RandomInt(0, TownHouses.Num() - 1)];
					const float Yaw = static_cast<float>(RandomInt(0, 3)) * 90.f;
					SpawnMedievalHouse(World, FVector(X, Y, GroundZ), HouseMesh, Yaw);
					// Small-assets clutter by the house (barrels, sacks, pots, hay...).
					if (!SmallProps.IsEmpty() && RandomFloat() < 0.55f)
					{
						UStaticMesh* PropMesh = SmallProps[RandomInt(0, SmallProps.Num() - 1)];
						const FVector PropLoc(X + Rng.FRandRange(-480.f, 480.f), Y + Rng.FRandRange(-480.f, 480.f), GroundZ);
						SpawnForestTree(World, PropLoc, PropMesh, Rng.FRandRange(0.f, 360.f), Rng.FRandRange(0.85f, 1.25f));
					}
				}
				else
				{
					const float Height = RandomInt(700, 3200);
					const float Width = RandomInt(600, 1000);
					const float Depth = RandomInt(600, 1000);
					const float Shade = Rng.FRandRange(0.05f, 0.22f);
					const FLinearColor Color = FLinearColor(Shade, Shade * Rng.FRandRange(0.95f, 1.1f), Shade * 1.15f);
					SpawnBox(World, FVector(X, Y, GroundZ + Height * 0.5f), FVector(Width, Depth, Height), Color);
				}
			}
		}
	}

	// Extra forest in the outer belts of each island (trees between the towns).
	if (!ForestTrees.IsEmpty())
	{
		for (int32 D = 0; D < 5; ++D)
		{
			const FVector Center = DistrictCenters[D];
			const float Extent = (D == 0) ? 3300.f : 11000.f;
			for (int32 Attempt = 0; Attempt < 160; ++Attempt)
			{
				const float LX = Rng.FRandRange(-Extent, Extent);
				const float LY = Rng.FRandRange(-Extent, Extent);
				if (FVector(LX, LY, 0.f).Size2D() < 2600.f)
				{
					continue; // keep the town clearings clear
				}
				if (D == 0 && (FMath::Abs(LY - LX) < 650.f || FMath::Abs(LY + LX) < 650.f))
				{
					continue;
				}
				const float X = Center.X + LX;
				const float Y = Center.Y + LY;
				if (IsReserved(X, Y))
				{
					continue;
				}
				float GroundZ = 0.f;
				if (!TerrainHeightAt(X, Y, GroundZ))
				{
					continue;
				}
				UStaticMesh* TreeMesh = ForestTrees[RandomInt(0, ForestTrees.Num() - 1)];
				SpawnForestTree(World, FVector(X, Y, GroundZ), TreeMesh, Rng.FRandRange(0.f, 360.f), Rng.FRandRange(0.7f, 1.15f));
			}
		}
	}

	// Open world: no boundary walls and no bridges. Island edges drop to the
	// water, and falling in returns you to the last shore (see Tick).

	// Hotspots.
	auto AddSpot = [World](EDWSpot Type, int32 Market, const FVector& Location, const FString& Label,
		const FLinearColor& Color)
	{
		FTransform Xf(FRotator::ZeroRotator, Location + FVector(0.f, 0.f, 20.f));
		ADWInteractable* Spot = World->SpawnActorDeferred<ADWInteractable>(
			ADWInteractable::StaticClass(), Xf);
		if (Spot)
		{
			Spot->SpotType = Type;
			Spot->MarketIndex = Market;
			Spot->LabelText = FText::FromString(Label);
			Spot->AccentColor = Color;
			Spot->FinishSpawning(Xf);
		}
	};

	AddSpot(EDWSpot::Bank, 0, FVector(-500.f, 0.f, 1330.f), TEXT("MERCHANTS GUILD"), FLinearColor(0.9f, 0.8f, 0.45f));
	AddSpot(EDWSpot::LoanShark, 0, FVector(500.f, 0.f, 1330.f), TEXT("MONEYLENDER"), FLinearColor(0.9f, 0.3f, 0.25f));
	AddSpot(EDWSpot::Stash, 0, FVector(0.f, 500.f, 1330.f), TEXT("HIDDEN CACHE"), FLinearColor(0.6f, 0.6f, 0.75f));
	AddSpot(EDWSpot::Apartment, 0, FVector(0.f, -500.f, 1330.f), TEXT("YOUR LODGINGS"), FLinearColor(0.95f, 0.78f, 0.42f));

	AddSpot(EDWSpot::Market, 0, DistrictCenters[1], TEXT("MARKET SQUARE BAZAAR"), DistrictColors[1]);
	AddSpot(EDWSpot::Market, 1, DistrictCenters[2], TEXT("RIVERSIDE BAZAAR"), DistrictColors[2]);
	AddSpot(EDWSpot::Market, 2, DistrictCenters[3], TEXT("OUTSKIRTS BAZAAR"), DistrictColors[3]);
	AddSpot(EDWSpot::Market, 3, DistrictCenters[4], TEXT("FORGE DISTRICT BAZAAR"), DistrictColors[4]);

	AddSpot(EDWSpot::Clinic, 0, DistrictCenters[3] + FVector(-1207.f, -1207.f, 6.f), TEXT("APOTHECARY"), FLinearColor(0.7f, 0.95f, 0.65f));
	AddSpot(EDWSpot::Dealer, 0, DistrictCenters[2] + FVector(207.f, -207.f, 2.f), TEXT("BLACKSMITH"), FLinearColor(0.95f, 0.55f, 0.2f));

	// Town NPCs: CR-pack characters (Manny skeleton) that wander near home and
	// can be talked to (E). Each has a name, a short story and a gameplay hint.
	int32 NpcCount = 0;
	auto AddNpc = [World, &NpcCount](const FString& Label, const FString& Name, const FString& RoleLabel,
		const TCHAR* MeshPath, const FVector& Loc, float Yaw, float Radius, const TArray<FString>& Lines)
	{
		FTransform Xf(FRotator(0.f, Yaw, 0.f), Loc);
		ADWNpc* Npc = World->SpawnActorDeferred<ADWNpc>(ADWNpc::StaticClass(), Xf);
		if (Npc)
		{
			Npc->SetActorLabel(Label);
			Npc->DisplayName = Name;
			Npc->RoleLabel = RoleLabel;
			Npc->MeshPath = MeshPath;
			Npc->StoryLines = Lines;
			Npc->WanderRadius = Radius;
			Npc->FinishSpawning(Xf);
			++NpcCount;
		}
	};

	AddNpc(TEXT("CHAR_CR_GrianGuild"), TEXT("Brother Anselm"), TEXT("Guild Guard"),
		TEXT("/Game/CR/LQ/CharacterModular/Modular_012_Grian01/Mesh/SKM_Grian01_1.SKM_Grian01_1"),
		FVector(-800.f, 550.f, 1330.f), -35.f, 500.f,
		{ TEXT("Easy there. The Guild counts its coin twice and its guards once — I am the once."),
		  TEXT("I carried a spear at the eastern tolls for twenty years. Now I watch ledgers instead."),
		  TEXT("These days I mostly watch the vault door and listen to Madam Voss's debtors learn arithmetic the hard way."),
		  TEXT("You'd be surprised how many fortunes walk through that door owing money. Some walk out owing more."),
		  TEXT("Guarding is mostly standing still where people can see you. Mind the square, traveler."),
		  TEXT("Hint: the Guild pays interest on deposits. Money under your mattress earns nothing.") });
	AddNpc(TEXT("CHAR_CR_GrianForge"), TEXT("Sera Quinn"), TEXT("Forge Guard"),
		TEXT("/Game/CR/LQ/CharacterModular/Modular_012_Grian02/Mesh/SKM_Grian02_1.SKM_Grian02_1"),
		FVector(32100.f, -31350.f, 1319.f), -165.f, 500.f,
		{ TEXT("Mind the sparks, traveler. This forge runs day and night."),
		  TEXT("My brother was lost at the old crossing. I keep watch so nobody else has to swim for the smithy."),
		  TEXT("The forge never really sleeps. Neither do I, some nights. You can hear the mountain breathing when the wind comes off it."),
		  TEXT("Tomaz back there has made blades for thirty years. Half the guards on these islands carry his steel."),
		  TEXT("Keep your hands off the quench barrel, mind the sparks, and you'll do fine."),
		  TEXT("Hint: a good blade doubles your odds in a fight. Tomaz the smith will see to that.") });
	AddNpc(TEXT("CHAR_CR_GrianSmith"), TEXT("Tomaz Brakk"), TEXT("Blacksmith"),
		TEXT("/Game/CR/LQ/CharacterModular/Modular_012_Grian03/Mesh/SKM_Grian03_1.SKM_Grian03_1"),
		FVector(31720.f, -31720.f, 1318.f), 135.f, 350.f,
		{ TEXT("Oi. Mind the coals. State your business."),
		  TEXT("Thirty years at this anvil. Every blade in the Forge District started as my scrap iron."),
		  TEXT("Started smithing at twelve. Burned my first commission, buried the evidence in the ash pit. Still got the scar."),
		  TEXT("A blade's mostly patience. Steel tells you when it's ready, if you're quiet enough to listen."),
		  TEXT("Every scar on me started as somebody else's lesson. Mind the coals and you'll keep yours few."),
		  TEXT("Hint: my blades cost 2500. Cheaper than a doctor, most days.") });
	AddNpc(TEXT("CHAR_CR_BergsTavern"), TEXT("Wren"), TEXT("Travelling Bard"),
		TEXT("/Game/CR/LQ/CharacterModular/Modular_001_Bergs01/Mesh/SKM_Bergs01_1.SKM_Bergs01_1"),
		FVector(-450.f, -1050.f, 1330.f), 50.f, 600.f,
		{ TEXT("A coin for a song? No? Then a song for free — I like you."),
		  TEXT("I walk all five islands collecting stories. The ferryman story is my favorite... ask Fenner."),
		  TEXT("The mountain folk don't get many songs. The fishing folk get the same three. The farmers get whatever I invent about rain."),
		  TEXT("Market Square sings of money, Riverside of fish and bargains, the Forge District hums like a struck anvil."),
		  TEXT("Every island tunes you a little. That's the toll for walking them."),
		  TEXT("Hint: sleep at your lodgings patches you up better than a tavern bench.") });
	AddNpc(TEXT("CHAR_CR_BergsOldTown"), TEXT("Old Fenner"), TEXT("Ferryman"),
		TEXT("/Game/CR/LQ/CharacterModular/Modular_001_Bergs02/Mesh/SKM_Bergs02_1.SKM_Bergs02_1"),
		FVector(1150.f, -250.f, 1330.f), 168.f, 600.f,
		{ TEXT("Careful on the wet stones. Bridges are slippery when the mist comes in."),
		  TEXT("I have poled this channel forty years, before the bridges. Still keep the pole, just in case."),
		  TEXT("Used to pole folk island to island for a copper. The bridges came, the fares dried up, but the pole stays by my door."),
		  TEXT("Mist takes the channels some mornings and hides the far shores. You'd swear the islands moved closer just to spite you."),
		  TEXT("Forty years I've poled this water. Still keep the pole, just in case the mist comes back for its toll."),
		  TEXT("Hint: if you fall in the shallows you will wade back to shore — dripping, but alive.") });
	AddNpc(TEXT("CHAR_CR_SuitMoneyA"), TEXT("Madam Voss"), TEXT("Moneylender"),
		TEXT("/Game/CR/LQ/CharacterModular/Modular_005_Suit01/Mesh/SKM_Suit01_1.SKM_Suit01_1"),
		FVector(-680.f, 0.f, 1330.f), 0.f, 300.f,
		{ TEXT("Ah. My favorite debtor. Do sit down — no, stand. Standing debtors pay faster."),
		  TEXT("I took over my father's ledger at sixteen. Every name in this book owes me something, Fenner included."),
		  TEXT("My father lent to fishermen and took boats when they could not pay. A boat is honest collateral. People lie; boats don't."),
		  TEXT("I keep the ledger because numbers don't flinch. You owe me, Fenner owes me, half this square owes me something."),
		  TEXT("Come back when you are rich, dear. Standing debtors pay faster, but rich ones pay sooner."),
		  TEXT("Hint: interest compounds daily against you. Sell something in a far bazaar and pay me sooner.") });
	AddNpc(TEXT("CHAR_CR_SuitMoneyB"), TEXT("Little Pip"), TEXT("Moneylender's Clerk"),
		TEXT("/Game/CR/LQ/CharacterModular/Modular_005_Suit02/Mesh/SKM_Suit02_1.SKM_Suit02_1"),
		FVector(680.f, 0.f, 1330.f), -180.f, 300.f,
		{ TEXT("M-Madam Voss keeps the book. I keep the abacus. I am not allowed to lend you money. Or sweets."),
		  TEXT("I count so fast the beads smoke. Last week I counted to nine thousand before lunch."),
		  TEXT("M-Madam Voss says a clerk who dreams of sweets gets no sweets. Fine. I'll dream in numbers instead. Numbers are sweeter."),
		  TEXT("Yesterday I added up the whole square before breakfast. The well's full of coins, did you know? Two hundred eleven. I counted from the rim."),
		  TEXT("Fenner owes twelve. Don't tell him I told. ...You won't tell, will you?"),
		  TEXT("Hint: the Guild vault is across the square. Pip thinks your savings will be safe there.") });
	AddNpc(TEXT("CHAR_CR_BergsMarketNE"), TEXT("Saffron Yusuf"), TEXT("Spice Merchant"),
		TEXT("/Game/CR/LQ/CharacterModular/Modular_001_Bergs03/Mesh/SKM_Bergs03_1.SKM_Bergs03_1"),
		FVector(32260.f, 32260.f, 1324.f), -135.f, 700.f,
		{ TEXT("Welcome, welcome! Saffron, pepper, river salt — smells like money, no?"),
		  TEXT("My grandfather built this stall from a ship's mast. It has survived three storms and one marriage."),
		  TEXT("My grandmother traded pepper from the back of a mule. My mother from a cart. I trade from a stall built out of a ship's mast."),
		  TEXT("Spice keeps a secret the way a sealed jar does — badly, and only until somebody opens it. Smell everything before you buy anything."),
		  TEXT("Riverside smells of fish and bargains. The Forge smells of coal and hot iron. Market Square, friend, smells of money."),
		  TEXT("Hint: bazaar prices swing hard between districts. Buy cheap here, sell dear at Riverside.") });
	AddNpc(TEXT("CHAR_CR_BergsMarketSE"), TEXT("Marta Gull"), TEXT("Fisherwife"),
		TEXT("/Game/CR/LQ/CharacterModular/Modular_001_Bergs04/Mesh/SKM_Bergs04_1.SKM_Bergs04_1"),
		FVector(32260.f, -32260.f, 1324.f), 135.f, 700.f,
		{ TEXT("Mind the fish crates, love. Fresh this morning, mostly."),
		  TEXT("My husband rows the dawn run. I sell his catch and his excuses."),
		  TEXT("My mother mended nets on this shore, and her mother before that. The sea gives you fish, gossip, and the odd bit of driftwood."),
		  TEXT("My husband's dawn run leaves before the fog lifts. He says the channel markers sing when the mist is right. I say he's been drinking."),
		  TEXT("Buy fish in the morning, gossip by noon, and never trust a calm sea or a smiling moneylender."),
		  TEXT("Hint: Riverside stock runs cheap some days. The bazaar board never lies — people do.") });
	AddNpc(TEXT("CHAR_CR_BergsMarketSW"), TEXT("Hob Bramble"), TEXT("Farmer"),
		TEXT("/Game/CR/LQ/CharacterModular/Modular_001_Bergs05/Mesh/SKM_Bergs05_1.SKM_Bergs05_1"),
		FVector(-32260.f, -32260.f, 1324.f), 45.f, 700.f,
		{ TEXT("Eh? Oh, a customer. Sorry, was counting cabbages."),
		  TEXT("Forty acres out past the treeline, all mud and stubborn. Best mud in the five islands."),
		  TEXT("My grandfather broke this ground with a wooden plow and strong opinions. Grandmother did the actual farming."),
		  TEXT("Out past the treeline the soil remembers every rain for a hundred years. Mud, stubborn mud — but it feeds five islands."),
		  TEXT("Cabbages, traveler. Say what you like — a full belly has no politics."),
		  TEXT("Hint: Outskirts stock is cheap when the harvest comes in. Watch for the rumours.") });
	AddNpc(TEXT("CHAR_CR_BergsMarketNW"), TEXT("Cola Ferreira"), TEXT("Coal Seller"),
		TEXT("/Game/CR/LQ/CharacterModular/Modular_001_Bergs06/Mesh/SKM_Bergs06_1.SKM_Bergs06_1"),
		FVector(-32260.f, 32260.f, 1324.f), -45.f, 700.f,
		{ TEXT("Black gold, friend! The Forge District runs on my coal. And my cousin's coal. Mostly mine."),
		  TEXT("I dig where my father dug, one seam further in. The mountain gives, eventually."),
		  TEXT("My father dug coal where the mountain's shadow falls longest. Said the seam runs under the Forge, under the bazaar, under everything."),
		  TEXT("Coal blackens your hands and your luck both. But try running a forge without it. Go on. Try to hammer cold iron."),
		  TEXT("The mountain gives, eventually. It also takes interest. Ask Madam Voss — no, don't."),
		  TEXT("Hint: the Forge District bazaar moves with the smithies. Busy forge, busy prices.") });
	AddNpc(TEXT("CHAR_CR_SuitApothecary"), TEXT("Sister Wrenna"), TEXT("Apothecary"),
		TEXT("/Game/CR/LQ/CharacterModular/Modular_005_Suit03/Mesh/SKM_Suit03_1.SKM_Suit03_1"),
		FVector(-32720.f, -32720.f, 1332.f), 45.f, 400.f,
		{ TEXT("Blessings, traveler. Mind the jars — the blue one bites."),
		  TEXT("I trained at the hill abbey, healing pilgrims with poultice and prayer. Mostly poultice."),
		  TEXT("The abbey taught me herbs; the roads taught me people. Poultice for the body, patience for the rest."),
		  TEXT("Every jar on that shelf has a name and a warning. The blue one bites. The green one forgives. The clear one... we don't sell the clear one."),
		  TEXT("Folk come to me patched and apologetic. Best medicine I know is a full purse and a quiet night."),
		  TEXT("Hint: I patch wounds for 150 a point. Cheaper than a funeral, and you keep the hat.") });
	UE_LOG(LogTemp, Display, TEXT("[DW] BuildCity: npcs=%d"), NpcCount);

	// Lighting / atmosphere — the map ships a saved daytime rig (Scripts\setup_lighting.py:
	// SUN_*, SKY_*, FOG_*, SUN_PostProcess). Only create what is missing so Play does
	// not double-light the level (an empty map still gets a full sun).
	bool bHasSun = false;
	bool bHasSkyLight = false;
	bool bHasSkyAtmo = false;
	bool bHasFog = false;
	for (TActorIterator<ADirectionalLight> It(World); It; ++It) { bHasSun = true; break; }
	for (TActorIterator<ASkyLight> It(World); It; ++It) { bHasSkyLight = true; break; }
	for (TActorIterator<ASkyAtmosphere> It(World); It; ++It) { bHasSkyAtmo = true; break; }
	for (TActorIterator<AExponentialHeightFog> It(World); It; ++It) { bHasFog = true; break; }

	if (!bHasSun)
	{
		const FTransform SunXf(FRotator(-48.f, 25.f, 0.f), FVector(0.f, 0.f, 3000.f));
		if (ADirectionalLight* Sun = World->SpawnActorDeferred<ADirectionalLight>(
			ADirectionalLight::StaticClass(), SunXf))
		{
			if (UDirectionalLightComponent* LightComp = Cast<UDirectionalLightComponent>(Sun->GetLightComponent()))
			{
				LightComp->SetMobility(EComponentMobility::Movable);
				LightComp->SetAtmosphereSunLight(true);
				LightComp->SetIntensity(10.f);
				LightComp->SetLightColor(FLinearColor(1.f, 0.96f, 0.9f));
			}
			UGameplayStatics::FinishSpawningActor(Sun, SunXf);
		}
		// Soft fill from the opposite side, no shadows, so shaded facades stay readable.
		const FTransform FillXf(FRotator(-55.f, -135.f, 0.f), FVector(0.f, 0.f, 3000.f));
		if (ADirectionalLight* Fill = World->SpawnActorDeferred<ADirectionalLight>(
			ADirectionalLight::StaticClass(), FillXf))
		{
			if (UDirectionalLightComponent* FillComp = Cast<UDirectionalLightComponent>(Fill->GetLightComponent()))
			{
				FillComp->SetMobility(EComponentMobility::Movable);
				FillComp->SetIntensity(1.5f);
				FillComp->SetCastShadows(false);
				FillComp->SetLightColor(FLinearColor(0.75f, 0.82f, 1.f));
			}
			UGameplayStatics::FinishSpawningActor(Fill, FillXf);
		}
	}
	if (!bHasSkyAtmo)
	{
		World->SpawnActor<ASkyAtmosphere>(FVector::ZeroVector, FRotator::ZeroRotator);
	}
	if (!bHasSkyLight)
	{
		const FTransform SkyXf(FRotator::ZeroRotator, FVector(0.f, 0.f, 1000.f));
		if (ASkyLight* SkyLight = World->SpawnActorDeferred<ASkyLight>(ASkyLight::StaticClass(), SkyXf))
		{
			if (USkyLightComponent* SkyComp = Cast<USkyLightComponent>(SkyLight->GetLightComponent()))
			{
				SkyComp->SetMobility(EComponentMobility::Movable);
				SkyComp->bRealTimeCapture = true;
				SkyComp->SetIntensity(1.f);
				SkyComp->bLowerHemisphereIsBlack = false;
			}
			UGameplayStatics::FinishSpawningActor(SkyLight, SkyXf);
		}
	}
	if (!bHasFog)
	{
		if (AExponentialHeightFog* Fog = World->SpawnActor<AExponentialHeightFog>(FVector::ZeroVector, FRotator::ZeroRotator))
		{
			Fog->GetComponent()->SetFogDensity(0.008f);
			Fog->GetComponent()->SetFogHeightFalloff(0.2f);
		}
	}
	UE_LOG(LogTemp, Display, TEXT("[DW] BuildCity: lighting sun=%d sky=%d atmosphere=%d fog=%d"),
		bHasSun ? 1 : 0, bHasSkyLight ? 1 : 0, bHasSkyAtmo ? 1 : 0, bHasFog ? 1 : 0);

	// Diagnostics so a headless/log-only smoke run can confirm the block spawned.
	int32 MeshCount = 0;
	int32 SignCount = 0;
	int32 SpotCount = 0;
	for (TActorIterator<AStaticMeshActor> It(World); It; ++It) { ++MeshCount; }
	for (TActorIterator<ATextRenderActor> It(World); It; ++It) { ++SignCount; }
	for (TActorIterator<ADWInteractable> It(World); It; ++It) { ++SpotCount; }
	UE_LOG(LogTemp, Display, TEXT("[DW] BuildCity: meshes=%d textSigns=%d hotspots=%d"),
		MeshCount, SignCount, SpotCount);
}

void ADWGameMode::RunSmokeTest()
{
	UWorld* World = GetWorld();
	ADWPlayerController* PC = GetDWPlayerController();
	if (!World || !PC || !PC->GetPawn())
	{
		UE_LOG(LogTemp, Error, TEXT("[DW] Smoke test FAILED: missing world/controller/pawn"));
		return;
	}

	UE_LOG(LogTemp, Display,
		TEXT("[DW] SMOKE 1: pawn=%s loc=%s screen=%d ui=%s uisize=%.0fx%.0f cash=%d debt=%d"),
		*PC->GetPawn()->GetName(), *PC->GetPawn()->GetActorLocation().ToString(), (int32)PC->Screen,
		PC->HasGameUI() ? TEXT("yes") : TEXT("NO"), PC->GetGameUISize().X, PC->GetGameUISize().Y,
		Cash, Debt);

	// Plain HUD shot (includes Slate so the HUD itself is verifiable).
	FScreenshotRequest::RequestScreenshot(true, false);
	UE_LOG(LogTemp, Display, TEXT("[DW] SMOKE shot: HUD+UI requested"));

	// Open the Downtown market and make a small trade.
	PC->OpenSpot(EDWSpot::Market, 0);
	FText Msg;
	const bool bBought = Buy(0, 4, 2, Msg);
	UE_LOG(LogTemp, Display, TEXT("[DW] SMOKE trade-open: screen=%d buy=%d msg=%s cash=%d ludes=%d"),
		(int32)PC->Screen, bBought ? 1 : 0, *Msg.ToString(), Cash, Inventory[4]);

	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, this, &ADWGameMode::SmokeStageTwo, 1.2f, false);
}

void ADWGameMode::SmokeStageTwo()
{
	ADWPlayerController* PC = GetDWPlayerController();
	if (!PC)
	{
		return;
	}

	UE_LOG(LogTemp, Display, TEXT("[DW] SMOKE 2: trade screen=%d ui=%s"),
		(int32)PC->Screen, PC->HasGameUI() ? TEXT("yes") : TEXT("NO"));
	// Trade panel + HUD, with Slate included.
	FScreenshotRequest::RequestScreenshot(true, false);

	FText Msg;
	const bool bSold = Sell(0, 4, 1, Msg);
	UE_LOG(LogTemp, Display, TEXT("[DW] SMOKE sell=%d msg=%s cash=%d ludes=%d"),
		bSold ? 1 : 0, *Msg.ToString(), Cash, Inventory[4]);

	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, this, &ADWGameMode::SmokeStageThree, 1.0f, false);
}

void ADWGameMode::SmokeStageThree()
{
	ADWPlayerController* PC = GetDWPlayerController();
	if (!PC || !PC->GetPawn())
	{
		return;
	}

	PC->CloseScreen();

	// Exercise the real district-crossing path: move to Downtown and let Tick notice.
	PC->GetPawn()->SetActorLocation(FVector(32000.f, 32000.f, 1500.f));
	UE_LOG(LogTemp, Display, TEXT("[DW] SMOKE 3: closed screen=%d, moved pawn to %s"),
		(int32)PC->Screen, *PC->GetPawn()->GetActorLocation().ToString());

	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, this, &ADWGameMode::SmokeStageFour, 2.5f, false);
}

void ADWGameMode::SmokeStageFour()
{
	ADWPlayerController* PC = GetDWPlayerController();
	if (!PC)
	{
		return;
	}

	UE_LOG(LogTemp, Display, TEXT("[DW] SMOKE 4: day=%d district=%s idx=%d screen=%d heat=%d debt=%d"),
		Day, *CurrentDistrict, CurrentDistrictIndex, (int32)PC->Screen, Heat, Debt);

	// Deterministic coverage: if the district-entry roll missed, force one
	// event through the same RollEvent path the game uses.
	if (PendingEvent == 0 && PC->Screen != EDWScreen::Event)
	{
		RollEvent();
	}

	// NPC-delivered arrival event: if one is pending with an NPC, talk to
	// them (deliver it) and resolve the first choice through the new path.
	if (PC->Screen != EDWScreen::Event && PendingEvent != 0 && EventNpc)
	{
		const FString NpcName = EventNpc->DisplayName;
		const bool bDelivered = TryDeliverPendingEvent(EventNpc.Get());
		UE_LOG(LogTemp, Display, TEXT("[DW] SMOKE npc-event: delivered=%d npc=%s screen=%d"),
			bDelivered ? 1 : 0, *NpcName, (int32)PC->Screen);
		if (PC->Screen == EDWScreen::Event)
		{
			FScreenshotRequest::RequestScreenshot(true, false);
			ResolveEvent(1);
			UE_LOG(LogTemp, Display, TEXT("[DW] SMOKE npc-event resolved: pending=%d cash=%d"),
				PendingEvent, Cash);
			PC->CloseScreen();
		}
	}

	if (PC->Screen == EDWScreen::Event)
	{
		UE_LOG(LogTemp, Display, TEXT("[DW] SMOKE event: title=%s options=%d"),
			*PC->EventTitle.ToString(), PC->EventOptions.Num());
		FScreenshotRequest::RequestScreenshot(true, false);
		ResolveEvent(1);
		UE_LOG(LogTemp, Display, TEXT("[DW] SMOKE event resolved: screen=%d pending=%d cash=%d"),
			(int32)PC->Screen, PendingEvent, Cash);
		PC->CloseScreen();
	}

	UE_LOG(LogTemp, Display, TEXT("[DW] SMOKE DONE. Requesting exit."));
	PC->ConsoleCommand(TEXT("quit"));
}

AActor* ADWGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	AActor* Start = Super::ChoosePlayerStart_Implementation(Player);
	if (!Start)
	{
		if (UWorld* World = GetWorld())
		{
			Start = World->SpawnActor<APlayerStart>(APlayerStart::StaticClass(),
				FVector(0.f, -1000.f, 1530.f), FRotator(0.f, 90.f, 0.f));
		}
	}
	return Start;
}
