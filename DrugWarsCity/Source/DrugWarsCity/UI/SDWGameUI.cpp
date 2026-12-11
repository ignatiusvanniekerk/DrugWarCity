#include "SDWGameUI.h"
#include "DWPlayerController.h"
#include "DWGameMode.h"
#include "DWCharacter.h"
#include "DWInteractable.h"

#include "Styling/CoreStyle.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Engine/World.h"

namespace
{
	FSlateFontInfo DWFont(int32 Size, bool bBold = false)
	{
		return FCoreStyle::GetDefaultFontStyle(bBold ? TEXT("Bold") : TEXT("Regular"), Size);
	}

	TSharedRef<STextBlock> MakeText(const FText& Text, int32 Size, const FLinearColor& Color, bool bBold = false)
	{
		return SNew(STextBlock)
			.Text(Text)
			.Font(DWFont(Size, bBold))
			.ColorAndOpacity(FSlateColor(Color));
	}

	TSharedRef<SWidget> MakeSpacer(float Width)
	{
		return SNew(SSpacer).Size(FVector2D(Width, 1.f));
	}

}

void SDWGameUI::Construct(const FArguments& InArgs)
{
	PC = InArgs._OwningPC;

	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Top)
		[
			BuildTopBar()
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			BuildCrosshair()
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(FMargin(0.f, 0.f, 0.f, 64.f))
		[
			BuildPrompt()
		]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(FMargin(40.f, 0.f, 0.f, 120.f))
		[
			BuildToast()
		]
		+ SOverlay::Slot()[ BuildTrade() ]
		+ SOverlay::Slot()[ BuildBank() ]
		+ SOverlay::Slot()[ BuildLoan() ]
		+ SOverlay::Slot()[ BuildStash() ]
		+ SOverlay::Slot()[ BuildClinic() ]
		+ SOverlay::Slot()[ BuildDealer() ]
		+ SOverlay::Slot()[ BuildApartment() ]
		+ SOverlay::Slot()[ BuildTalk() ]
		+ SOverlay::Slot()[ BuildEvent() ]
		+ SOverlay::Slot()[ BuildSummary() ]
		+ SOverlay::Slot()[ BuildHelp() ]
	];
}

ADWGameMode* SDWGameUI::GetGM() const
{
	return PC.IsValid() ? PC->GetGameMode() : nullptr;
}

ADWPlayerController* SDWGameUI::GetPC() const
{
	return PC.Get();
}

bool SDWGameUI::IsScreen(EDWScreen Screen) const
{
	return PC.IsValid() && PC->Screen == Screen;
}

FLinearColor SDWGameUI::HeatColor() const
{
	const ADWGameMode* GM = GetGM();
	if (!GM)
	{
		return FLinearColor::White;
	}
	const float T = FMath::Clamp(GM->GetHeatPct() / 100.f, 0.f, 1.f);
	return FMath::Lerp(FLinearColor(0.85f, 0.85f, 0.85f), FLinearColor(1.f, 0.25f, 0.2f), T);
}

void SDWGameUI::Notify(const FText& Message)
{
	if (PC.IsValid())
	{
		PC->ShowToast(Message.ToString());
	}
}

TSharedRef<SWidget> SDWGameUI::SmallButton(const FText& Text, FOnClicked OnClicked, const FLinearColor& Tint)
{
	return SNew(SButton)
		.ButtonColorAndOpacity(FSlateColor(Tint))
		.ContentPadding(FMargin(10.f, 5.f))
		.OnClicked(OnClicked)
		[
			SNew(STextBlock)
			.Text(Text)
			.Font(DWFont(13, true))
			.ColorAndOpacity(FSlateColor(FLinearColor(0.93f, 0.94f, 0.88f)))
		];
}

TSharedRef<SWidget> SDWGameUI::CloseButton()
{
	return SmallButton(FText::FromString(TEXT("LEAVE (ESC)")),
		FOnClicked::CreateLambda([this]()
		{
			if (PC.IsValid())
			{
				PC->CloseScreen();
			}
			return FReply::Handled();
		}),
		FLinearColor(0.28f, 0.1f, 0.1f));
}

TSharedRef<SWidget> SDWGameUI::WrapModal(TSharedRef<SWidget> Content, EDWScreen ScreenID)
{
	return SNew(SBox)
		.Visibility_Lambda([this, ScreenID]()
		{
			return IsScreen(ScreenID) ? EVisibility::Visible : EVisibility::Collapsed;
		})
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.Padding(FMargin(40.f, 60.f))
		[
			SNew(SBorder)
			.BorderImage(&WhiteBrush)
			.BorderBackgroundColor(FSlateColor(FLinearColor(0.015f, 0.015f, 0.02f, 0.97f)))
			.Padding(FMargin(28.f, 22.f))
			[
				SNew(SBox)
				.WidthOverride(1120.f)
				[
					Content
				]
			]
		];
}

// ------------------------------------------------------------------------------------------ HUD

TSharedRef<SWidget> SDWGameUI::BuildTopBar()
{
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);

	auto AddStat = [&Row](const TCHAR* LabelText, TAttribute<FText> Value, const FLinearColor& Color)
	{
		Row->AddSlot()
			.AutoWidth()
			.Padding(FMargin(0.f, 0.f, 30.f, 0.f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					MakeText(FText::FromString(LabelText), 10, FLinearColor(0.55f, 0.55f, 0.62f), true)
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock)
					.Text(Value)
					.Font(DWFont(19, true))
					.ColorAndOpacity(FSlateColor(Color))
				]
			];
	};

	AddStat(TEXT("DAY"), TAttribute<FText>::CreateLambda([this]()
	{
		ADWGameMode* GM = GetGM();
		return FText::FromString(GM ? FString::Printf(TEXT("%d / %d"), GM->Day, GM->MaxDays) : TEXT("-"));
	}), FLinearColor(0.92f, 0.92f, 0.92f));

	AddStat(TEXT("CASH"), TAttribute<FText>::CreateLambda([this]()
	{
		ADWGameMode* GM = GetGM();
		return FText::FromString(GM ? GM->FormatMoney(GM->Cash) : TEXT("$0"));
	}), FLinearColor(0.55f, 0.95f, 0.55f));

	AddStat(TEXT("DEBT"), TAttribute<FText>::CreateLambda([this]()
	{
		ADWGameMode* GM = GetGM();
		return FText::FromString(GM ? GM->FormatMoney(GM->Debt) : TEXT("$0"));
	}), FLinearColor(0.95f, 0.4f, 0.35f));

	AddStat(TEXT("GUILD"), TAttribute<FText>::CreateLambda([this]()
	{
		ADWGameMode* GM = GetGM();
		return FText::FromString(GM ? GM->FormatMoney(GM->Bank) : TEXT("$0"));
	}), FLinearColor(0.55f, 0.8f, 1.f));

	AddStat(TEXT("HEAT"), TAttribute<FText>::CreateLambda([this]()
	{
		ADWGameMode* GM = GetGM();
		return FText::FromString(GM ? FString::Printf(TEXT("%d%%"), GM->GetHeatPct()) : TEXT("0%"));
	}), HeatColor());

	AddStat(TEXT("SATCHEL"), TAttribute<FText>::CreateLambda([this]()
	{
		ADWGameMode* GM = GetGM();
		return FText::FromString(GM ? FString::Printf(TEXT("%d / %d"), GM->GetUsedCapacity(), GM->CoatCapacity) : TEXT("0 / 100"));
	}), FLinearColor(0.9f, 0.85f, 0.7f));

	AddStat(TEXT("HEALTH"), TAttribute<FText>::CreateLambda([this]()
	{
		ADWGameMode* GM = GetGM();
		return FText::FromString(GM ? FString::Printf(TEXT("%d / %d"), GM->Health, GM->MaxHealth) : TEXT("-"));
	}), FLinearColor(0.95f, 0.6f, 0.65f));

	Row->AddSlot().FillWidth(1.f)[ MakeSpacer(1.f) ];

	Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(0.f, 0.f, 10.f, 0.f))
	[
		SNew(STextBlock)
		.Text_Lambda([this]()
		{
			ADWGameMode* GM = GetGM();
			return FText::FromString(GM ? GM->CurrentDistrict.ToUpper() : TEXT("OLD TOWN"));
		})
		.Font(DWFont(15, true))
		.ColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.75f, 0.45f)))
	];

	Row->AddSlot().AutoWidth()
	[
		SmallButton(FText::FromString(TEXT("HELP")), FOnClicked::CreateLambda([this]()
		{
			if (PC.IsValid() && PC->Screen == EDWScreen::None)
			{
				PC->SetScreen(EDWScreen::Help);
			}
			return FReply::Handled();
		}), FLinearColor(0.16f, 0.17f, 0.22f))
	];

	return SNew(SBorder)
		.BorderImage(&WhiteBrush)
		.BorderBackgroundColor(FSlateColor(FLinearColor(0.01f, 0.01f, 0.015f, 0.88f)))
		.Padding(FMargin(28.f, 12.f, 20.f, 12.f))
		[
			Row
		];
}

TSharedRef<SWidget> SDWGameUI::BuildCrosshair()
{
	return SNew(STextBlock)
		.Text(FText::FromString(TEXT("+")))
		.Font(DWFont(26, true))
		.ColorAndOpacity(FSlateColor(FLinearColor(1.f, 1.f, 1.f, 0.55f)))
		.Visibility_Lambda([this]()
		{
			return IsScreen(EDWScreen::None) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
		});
}

TSharedRef<SWidget> SDWGameUI::BuildPrompt()
{
	return SNew(SBox)
		.Visibility_Lambda([this]()
		{
			if (!PC.IsValid() || PC->Screen != EDWScreen::None)
			{
				return EVisibility::Collapsed;
			}
			ADWCharacter* Char = Cast<ADWCharacter>(PC->GetPawn());
			return (Char && Char->GetFocusedSpot()) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
		})
		[
			SNew(SBorder)
			.BorderImage(&WhiteBrush)
			.BorderBackgroundColor(FSlateColor(FLinearColor(0.01f, 0.01f, 0.015f, 0.78f)))
			.Padding(FMargin(16.f, 8.f))
			[
				SNew(STextBlock)
				.Text_Lambda([this]()
				{
					ADWCharacter* Char = PC.IsValid() ? Cast<ADWCharacter>(PC->GetPawn()) : nullptr;
					if (Char)
					{
						if (ADWInteractable* Spot = Char->GetFocusedSpot())
						{
							return FText::FromString(FString::Printf(TEXT("E   %s"), *Spot->GetPromptText().ToString()));
						}
					}
					return FText::GetEmpty();
				})
				.Font(DWFont(16, true))
				.ColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.9f, 0.75f)))
			]
		];
}

TSharedRef<SWidget> SDWGameUI::BuildToast()
{
	return SNew(SBox)
		.MaxDesiredWidth(760.f)
		.Visibility_Lambda([this]()
		{
			return (PC.IsValid() && PC->HasToast()) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
		})
		[
			SNew(SBorder)
			.BorderImage(&WhiteBrush)
			.BorderBackgroundColor(FSlateColor(FLinearColor(0.02f, 0.03f, 0.02f, 0.9f)))
			.Padding(FMargin(14.f, 8.f))
			[
				SNew(STextBlock)
				.Text_Lambda([this]()
				{
					return PC.IsValid() ? PC->GetToastText() : FText::GetEmpty();
				})
				.Font(DWFont(14))
				.ColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.95f, 0.8f)))
				.AutoWrapText(true)
			]
		];
}

// ------------------------------------------------------------------------------------------ trade

TSharedRef<SWidget> SDWGameUI::BuildTrade()
{
	TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);

	Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 2.f))
	[
		SNew(STextBlock)
		.Text_Lambda([this]()
		{
			ADWPlayerController* C = GetPC();
			const FString Name = C ? C->GetTradeDistrictName() : TEXT("Bazaar");
			return FText::FromString(FString::Printf(TEXT("%s BAZAAR"), *Name.ToUpper()));
		})
		.Font(DWFont(28, true))
		.ColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.85f, 0.55f)))
	];

	Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 14.f))
	[
		SNew(STextBlock)
		.Text_Lambda([this]()
		{
			ADWGameMode* GM = GetGM();
			if (!GM)
			{
				return FText::GetEmpty();
			}
			return FText::FromString(FString::Printf(
				TEXT("Buy low, sell high. Prices reroll every day. Heat %d%%, coat %d/%d, cash %s."),
				GM->GetHeatPct(), GM->GetUsedCapacity(), GM->CoatCapacity, *GM->FormatMoney(GM->Cash)));
		})
		.Font(DWFont(13))
		.ColorAndOpacity(FSlateColor(FLinearColor(0.62f, 0.62f, 0.66f)))
	];

	// Header row.
	TSharedRef<SHorizontalBox> Head = SNew(SHorizontalBox);
	Head->AddSlot().FillWidth(1.4f)[ MakeText(FText::FromString(TEXT("GOOD")), 11, FLinearColor(0.5f, 0.5f, 0.55f), true) ];
	Head->AddSlot().AutoWidth().MinWidth(120.f).MaxWidth(120.f)[ MakeText(FText::FromString(TEXT("PRICE")), 11, FLinearColor(0.5f, 0.5f, 0.55f), true) ];
	Head->AddSlot().AutoWidth().MinWidth(80.f).MaxWidth(80.f)[ MakeText(FText::FromString(TEXT("COAT")), 11, FLinearColor(0.5f, 0.5f, 0.55f), true) ];
	Head->AddSlot().AutoWidth().MinWidth(300.f).MaxWidth(300.f)[ MakeText(FText::FromString(TEXT("BUY")), 11, FLinearColor(0.5f, 0.5f, 0.55f), true) ];
	Head->AddSlot().AutoWidth().MinWidth(280.f).MaxWidth(280.f)[ MakeText(FText::FromString(TEXT("SELL")), 11, FLinearColor(0.5f, 0.5f, 0.55f), true) ];
	Box->AddSlot().AutoHeight().Padding(FMargin(10.f, 0.f, 10.f, 4.f))[ Head ];

	auto BuyClick = [this](int32 Good, int32 Qty) -> FOnClicked
	{
		return FOnClicked::CreateLambda([this, Good, Qty]()
		{
			if (ADWGameMode* GM = GetGM())
			{
				if (ADWPlayerController* C = GetPC())
				{
					FText Msg;
					const bool bOk = Qty < 0
						? GM->BuyMax(C->GetTradeMarketIdx(), Good, Msg)
						: GM->Buy(C->GetTradeMarketIdx(), Good, Qty, Msg);
					Notify(Msg);
				}
			}
			return FReply::Handled();
		});
	};
	auto SellClick = [this](int32 Good, int32 Qty) -> FOnClicked
	{
		return FOnClicked::CreateLambda([this, Good, Qty]()
		{
			if (ADWGameMode* GM = GetGM())
			{
				if (ADWPlayerController* C = GetPC())
				{
					FText Msg;
					if (Qty < 0)
					{
						GM->SellAll(C->GetTradeMarketIdx(), Good, Msg);
					}
					else
					{
						GM->Sell(C->GetTradeMarketIdx(), Good, Qty, Msg);
					}
					Notify(Msg);
				}
			}
			return FReply::Handled();
		});
	};

	for (int32 G = 0; G < DW_NumDrugs; ++G)
	{
		const int32 Good = G;

		TSharedRef<SHorizontalBox> BuyRow = SNew(SHorizontalBox);
		BuyRow->AddSlot().AutoWidth().Padding(FMargin(0.f, 0.f, 4.f, 0.f))[ SmallButton(FText::FromString(TEXT("1")), BuyClick(Good, 1)) ];
		BuyRow->AddSlot().AutoWidth().Padding(FMargin(0.f, 0.f, 4.f, 0.f))[ SmallButton(FText::FromString(TEXT("5")), BuyClick(Good, 5)) ];
		BuyRow->AddSlot().AutoWidth().Padding(FMargin(0.f, 0.f, 4.f, 0.f))[ SmallButton(FText::FromString(TEXT("10")), BuyClick(Good, 10)) ];
		BuyRow->AddSlot().AutoWidth()[ SmallButton(FText::FromString(TEXT("MAX")), BuyClick(Good, -1)) ];

		TSharedRef<SHorizontalBox> SellRow = SNew(SHorizontalBox);
		SellRow->AddSlot().AutoWidth().Padding(FMargin(0.f, 0.f, 4.f, 0.f))[ SmallButton(FText::FromString(TEXT("1")), SellClick(Good, 1)) ];
		SellRow->AddSlot().AutoWidth().Padding(FMargin(0.f, 0.f, 4.f, 0.f))[ SmallButton(FText::FromString(TEXT("5")), SellClick(Good, 5)) ];
		SellRow->AddSlot().AutoWidth().Padding(FMargin(0.f, 0.f, 4.f, 0.f))[ SmallButton(FText::FromString(TEXT("10")), SellClick(Good, 10)) ];
		SellRow->AddSlot().AutoWidth()[ SmallButton(FText::FromString(TEXT("ALL")), SellClick(Good, -1)) ];

		Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 1.f))
		[
			SNew(SBorder)
			.BorderImage(&WhiteBrush)
			.BorderBackgroundColor(FSlateColor((G % 2 == 0)
				? FLinearColor(1.f, 1.f, 1.f, 0.035f)
				: FLinearColor(1.f, 1.f, 1.f, 0.012f)))
			.Padding(FMargin(10.f, 6.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.4f).VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Text_Lambda([this, Good]()
					{
						ADWGameMode* GM = GetGM();
						return GM ? GM->Goods[Good].Name : FText::GetEmpty();
					})
					.Font(DWFont(18, true))
					.ColorAndOpacity_Lambda([this, Good]()
					{
						ADWGameMode* GM = GetGM();
						return FSlateColor(GM ? GM->Goods[Good].Color : FLinearColor::White);
					})
				]
				+ SHorizontalBox::Slot().AutoWidth().MinWidth(120.f).MaxWidth(120.f).VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Text_Lambda([this, Good]()
					{
						ADWGameMode* GM = GetGM();
						ADWPlayerController* C = GetPC();
						if (GM && C)
						{
							return FText::FromString(GM->FormatMoney(GM->GetPrice(C->GetTradeMarketIdx(), Good)));
						}
						return FText::FromString(TEXT("$0"));
					})
					.Font(DWFont(17, true))
					.ColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.9f, 0.7f)))
				]
				+ SHorizontalBox::Slot().AutoWidth().MinWidth(80.f).MaxWidth(80.f).VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Text_Lambda([this, Good]()
					{
						ADWGameMode* GM = GetGM();
						return FText::FromString(GM ? FString::Printf(TEXT("%d"), GM->Inventory[Good]) : TEXT("0"));
					})
					.Font(DWFont(16))
					.ColorAndOpacity(FSlateColor(FLinearColor(0.8f, 0.8f, 0.85f)))
				]
				+ SHorizontalBox::Slot().AutoWidth().MinWidth(300.f).MaxWidth(300.f).VAlign(VAlign_Center)[ BuyRow ]
				+ SHorizontalBox::Slot().AutoWidth().MinWidth(280.f).MaxWidth(280.f).VAlign(VAlign_Center)[ SellRow ]
			]
		];
	}

	Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 18.f, 0.f, 0.f))
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
		[
			MakeText(FText::FromString(TEXT("Classic rules: the market swings hard. Bulk buys raise heat a little.")), 12, FLinearColor(0.5f, 0.5f, 0.55f))
		]
		+ SHorizontalBox::Slot().AutoWidth()[ CloseButton() ]
	];

	return WrapModal(Box, EDWScreen::Trade);
}

// ------------------------------------------------------------------------------------------ bank

TSharedRef<SWidget> SDWGameUI::BuildBank()
{
	TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);

	Box->AddSlot().AutoHeight()[ MakeText(FText::FromString(TEXT("MERCHANTS' GUILD")), 28, FLinearColor(0.85f, 0.8f, 0.55f), true) ];
	Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 4.f, 0.f, 16.f))
	[
		MakeText(FText::FromString(TEXT("The teller looks through you. Savings earn 3% a day. Your debt earns a lot more.")), 13, FLinearColor(0.6f, 0.6f, 0.64f))
	];

	auto AddMoneyLine = [&Box](const FString& Label, TAttribute<FText> Value, const FLinearColor& Color)
	{
		Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 3.f))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)[ MakeText(FText::FromString(Label), 20, FLinearColor(0.8f, 0.8f, 0.85f)) ]
			+ SHorizontalBox::Slot().AutoWidth()[ SNew(STextBlock).Text(Value).Font(DWFont(24, true)).ColorAndOpacity(FSlateColor(Color)) ]
		];
	};

	AddMoneyLine(TEXT("Cash on hand"), TAttribute<FText>::CreateLambda([this]()
	{
		ADWGameMode* GM = GetGM();
		return FText::FromString(GM ? GM->FormatMoney(GM->Cash) : TEXT("$0"));
	}), FLinearColor(0.55f, 0.95f, 0.55f));

	AddMoneyLine(TEXT("Guild savings"), TAttribute<FText>::CreateLambda([this]()
	{
		ADWGameMode* GM = GetGM();
		return FText::FromString(GM ? GM->FormatMoney(GM->Bank) : TEXT("$0"));
	}), FLinearColor(0.55f, 0.8f, 1.f));

	Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 20.f, 0.f, 6.f))[ MakeText(FText::FromString(TEXT("DEPOSIT")), 12, FLinearColor(0.55f, 0.55f, 0.6f), true) ];
	{
		TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
		auto Add = [this, &Row](const FString& Label, int32 Amount)
		{
			Row->AddSlot().AutoWidth().Padding(FMargin(0.f, 0.f, 8.f, 0.f))
			[
				SmallButton(FText::FromString(Label), FOnClicked::CreateLambda([this, Amount]()
				{
					ADWGameMode* GM = GetGM();
					ADWPlayerController* C = GetPC();
					if (GM && C)
					{
						FText Msg;
						GM->Deposit(Amount < 0 ? GM->Cash : Amount, Msg);
						Notify(Msg);
					}
					return FReply::Handled();
				}))
			];
		};
		Add(TEXT("$100"), 100);
		Add(TEXT("$1,000"), 1000);
		Add(TEXT("ALL"), -1);
		Box->AddSlot().AutoHeight()[ Row ];
	}

	Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 16.f, 0.f, 6.f))[ MakeText(FText::FromString(TEXT("WITHDRAW")), 12, FLinearColor(0.55f, 0.55f, 0.6f), true) ];
	{
		TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
		auto Add = [this, &Row](const FString& Label, int32 Amount)
		{
			Row->AddSlot().AutoWidth().Padding(FMargin(0.f, 0.f, 8.f, 0.f))
			[
				SmallButton(FText::FromString(Label), FOnClicked::CreateLambda([this, Amount]()
				{
					ADWGameMode* GM = GetGM();
					if (GM)
					{
						FText Msg;
						GM->Withdraw(Amount < 0 ? GM->Bank : Amount, Msg);
						Notify(Msg);
					}
					return FReply::Handled();
				}))
			];
		};
		Add(TEXT("$100"), 100);
		Add(TEXT("$1,000"), 1000);
		Add(TEXT("ALL"), -1);
		Box->AddSlot().AutoHeight()[ Row ];
	}

	Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 22.f, 0.f, 0.f))
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f)
		[
			MakeText(FText::FromString(TEXT("Stored coin stays safe from thieves and cutthroats.")), 12, FLinearColor(0.55f, 0.55f, 0.6f))
		]
		+ SHorizontalBox::Slot().AutoWidth()[ CloseButton() ]
	];

	return WrapModal(Box, EDWScreen::Bank);
}

// ------------------------------------------------------------------------------------------ loan

TSharedRef<SWidget> SDWGameUI::BuildLoan()
{
	TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);

	Box->AddSlot().AutoHeight()[ MakeText(FText::FromString(TEXT("THE MONEYLENDER")), 28, FLinearColor(0.95f, 0.35f, 0.3f), true) ];
	Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 4.f, 0.f, 16.f))
	[
		MakeText(FText::FromString(TEXT("\"You're late, but I'm a generous man. I'm always hiring, and I always collect.\"")), 14, FLinearColor(0.8f, 0.6f, 0.55f))
	];

	Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 3.f))
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f)[ MakeText(FText::FromString(TEXT("Debt (6% daily interest)")), 20, FLinearColor(0.85f, 0.85f, 0.85f)) ]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(STextBlock)
			.Text_Lambda([this]()
			{
				ADWGameMode* GM = GetGM();
				return FText::FromString(GM ? GM->FormatMoney(GM->Debt) : TEXT("$0"));
			})
			.Font(DWFont(24, true))
			.ColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.35f, 0.3f)))
		]
	];
	Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 3.f, 0.f, 18.f))
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f)[ MakeText(FText::FromString(TEXT("Cash on hand")), 20, FLinearColor(0.85f, 0.85f, 0.85f)) ]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(STextBlock)
			.Text_Lambda([this]()
			{
				ADWGameMode* GM = GetGM();
				return FText::FromString(GM ? GM->FormatMoney(GM->Cash) : TEXT("$0"));
			})
			.Font(DWFont(24, true))
			.ColorAndOpacity(FSlateColor(FLinearColor(0.55f, 0.95f, 0.55f)))
		]
	];

	auto MakeButton = [this](const FString& Label, int32 Amount, bool bRepay) -> TSharedRef<SWidget>
	{
		return SNew(SButton)
			.ButtonColorAndOpacity(FSlateColor(FLinearColor(0.14f, 0.14f, 0.17f, 1.f)))
			.ContentPadding(FMargin(10.f, 5.f))
			.OnClicked_Lambda([this, Amount, bRepay]()
			{
				if (ADWGameMode* GM = GetGM())
				{
					FText Msg;
					if (bRepay)
					{
						GM->Repay(Amount < 0 ? FMath::Min(GM->Cash, GM->Debt) : Amount, Msg);
					}
					else
					{
						GM->Borrow(Amount < 0 ? 5000 : Amount, Msg);
					}
					Notify(Msg);
				}
				return FReply::Handled();
			})
			[
				MakeText(FText::FromString(Label), 13, FLinearColor(0.93f, 0.94f, 0.88f), true)
			];
	};

	Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 6.f, 0.f, 2.f))[ MakeText(FText::FromString(TEXT("BORROW")), 12, FLinearColor(0.55f, 0.55f, 0.6f), true) ];
	Box->AddSlot().AutoHeight()
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(0.f, 0.f, 8.f, 0.f))[ MakeButton(TEXT("+$500"), 500, false) ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(0.f, 0.f, 8.f, 0.f))[ MakeButton(TEXT("+$1,000"), 1000, false) ]
		+ SHorizontalBox::Slot().AutoWidth()[ MakeButton(TEXT("+$5,000"), -1, false) ]
	];

	Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 16.f, 0.f, 2.f))[ MakeText(FText::FromString(TEXT("REPAY")), 12, FLinearColor(0.55f, 0.55f, 0.6f), true) ];
	Box->AddSlot().AutoHeight()
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(0.f, 0.f, 8.f, 0.f))[ MakeButton(TEXT("$500"), 500, true) ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(0.f, 0.f, 8.f, 0.f))[ MakeButton(TEXT("$1,000"), 1000, true) ]
		+ SHorizontalBox::Slot().AutoWidth()[ MakeButton(TEXT("EVERYTHING"), -1, true) ]
	];

	Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 22.f, 0.f, 0.f))
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f)
		[
			MakeText(FText::FromString(TEXT("Debt compounds every day. Pay it off before day 30 for a clean score.")), 12, FLinearColor(0.55f, 0.55f, 0.6f))
		]
		+ SHorizontalBox::Slot().AutoWidth()[ CloseButton() ]
	];

	return WrapModal(Box, EDWScreen::Loan);
}

// ------------------------------------------------------------------------------------------ stash

TSharedRef<SWidget> SDWGameUI::BuildStash()
{
	TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);

	Box->AddSlot().AutoHeight()[ MakeText(FText::FromString(TEXT("YOUR HIDDEN CACHE")), 28, FLinearColor(0.7f, 0.7f, 0.85f), true) ];
	Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 4.f, 0.f, 14.f))
	[
		SNew(STextBlock)
		.Text_Lambda([this]()
		{
			ADWGameMode* GM = GetGM();
			return FText::FromString(GM ? FString::Printf(TEXT("Hidden under the floorboards. Coat capacity %d/%d. Cache contents are safe from thieves and cutthroats."),
				GM->GetUsedCapacity(), GM->CoatCapacity) : FText::GetEmpty().ToString());
		})
		.Font(DWFont(13))
		.ColorAndOpacity(FSlateColor(FLinearColor(0.6f, 0.6f, 0.64f)))
		.AutoWrapText(true)
	];

	TSharedRef<SHorizontalBox> Head = SNew(SHorizontalBox);
	Head->AddSlot().FillWidth(1.f)[ MakeText(FText::FromString(TEXT("GOOD")), 11, FLinearColor(0.5f, 0.5f, 0.55f), true) ];
	Head->AddSlot().AutoWidth().MinWidth(80.f).MaxWidth(80.f)[ MakeText(FText::FromString(TEXT("COAT")), 11, FLinearColor(0.5f, 0.5f, 0.55f), true) ];
	Head->AddSlot().AutoWidth().MinWidth(80.f).MaxWidth(80.f)[ MakeText(FText::FromString(TEXT("CACHE")), 11, FLinearColor(0.5f, 0.5f, 0.55f), true) ];
	Head->AddSlot().AutoWidth().MinWidth(300.f).MaxWidth(300.f)[ MakeText(FText::FromString(TEXT("MOVE")), 11, FLinearColor(0.5f, 0.5f, 0.55f), true) ];
	Box->AddSlot().AutoHeight().Padding(FMargin(10.f, 0.f, 10.f, 4.f))[ Head ];

	for (int32 G = 0; G < DW_NumDrugs; ++G)
	{
		const int32 Good = G;
		auto MoveClick = [this](int32 InGood, bool bToStash) -> FOnClicked
		{
			return FOnClicked::CreateLambda([this, InGood, bToStash]()
			{
				if (ADWGameMode* GM = GetGM())
				{
					FText Msg;
					if (bToStash)
					{
						GM->StoreToStash(InGood, GM->Inventory[InGood], Msg);
					}
					else
					{
						GM->TakeFromStash(InGood, GM->Stash[InGood], Msg);
					}
					Notify(Msg);
				}
				return FReply::Handled();
			});
		};

		Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 1.f))
		[
			SNew(SBorder)
			.BorderImage(&WhiteBrush)
			.BorderBackgroundColor(FSlateColor((G % 2 == 0)
				? FLinearColor(1.f, 1.f, 1.f, 0.035f)
				: FLinearColor(1.f, 1.f, 1.f, 0.012f)))
			.Padding(FMargin(10.f, 5.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Text_Lambda([this, Good]()
					{
						ADWGameMode* GM = GetGM();
						return GM ? GM->Goods[Good].Name : FText::GetEmpty();
					})
					.Font(DWFont(17, true))
					.ColorAndOpacity_Lambda([this, Good]()
					{
						ADWGameMode* GM = GetGM();
						return FSlateColor(GM ? GM->Goods[Good].Color : FLinearColor::White);
					})
				]
				+ SHorizontalBox::Slot().AutoWidth().MinWidth(80.f).MaxWidth(80.f)
				[
					SNew(STextBlock)
					.Text_Lambda([this, Good]()
					{
						ADWGameMode* GM = GetGM();
						return FText::FromString(GM ? FString::Printf(TEXT("%d"), GM->Inventory[Good]) : TEXT("0"));
					})
					.Font(DWFont(16))
					.ColorAndOpacity(FSlateColor(FLinearColor(0.8f, 0.8f, 0.85f)))
				]
				+ SHorizontalBox::Slot().AutoWidth().MinWidth(80.f).MaxWidth(80.f)
				[
					SNew(STextBlock)
					.Text_Lambda([this, Good]()
					{
						ADWGameMode* GM = GetGM();
						return FText::FromString(GM ? FString::Printf(TEXT("%d"), GM->Stash[Good]) : TEXT("0"));
					})
					.Font(DWFont(16))
					.ColorAndOpacity(FSlateColor(FLinearColor(0.8f, 0.8f, 0.85f)))
				]
				+ SHorizontalBox::Slot().AutoWidth().MinWidth(300.f).MaxWidth(300.f).VAlign(VAlign_Center)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(0.f, 0.f, 8.f, 0.f))[ SmallButton(FText::FromString(TEXT("STORE ALL")), MoveClick(Good, true)) ]
					+ SHorizontalBox::Slot().AutoWidth()[ SmallButton(FText::FromString(TEXT("TAKE ALL")), MoveClick(Good, false)) ]
				]
			]
		];
	}

	Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 18.f, 0.f, 0.f))
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(0.f, 0.f, 12.f, 0.f))
			[
				SmallButton(FText::FromString(TEXT("UPGRADE COAT ($1,500)")), FOnClicked::CreateLambda([this]()
				{
					if (ADWGameMode* GM = GetGM())
					{
						FText Msg;
						GM->UpgradeCoat(Msg);
						Notify(Msg);
					}
					return FReply::Handled();
				}), FLinearColor(0.2f, 0.26f, 0.18f))
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				MakeText(FText::FromString(TEXT("+25 capacity, up to 200")), 12, FLinearColor(0.55f, 0.55f, 0.6f))
			]
		]
		+ SHorizontalBox::Slot().AutoWidth()[ CloseButton() ]
	];

	return WrapModal(Box, EDWScreen::Stash);
}

// ------------------------------------------------------------------------------------------ clinic

TSharedRef<SWidget> SDWGameUI::BuildClinic()
{
	TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);

	Box->AddSlot().AutoHeight()[ MakeText(FText::FromString(TEXT("THE APOTHECARY")), 28, FLinearColor(0.95f, 0.6f, 0.65f), true) ];
	Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 4.f, 0.f, 16.f))
	[
		MakeText(FText::FromString(TEXT("\"No insurance, no problem. Cash up front. Bite down on this.\"")), 14, FLinearColor(0.8f, 0.7f, 0.7f))
	];

	Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 3.f, 0.f, 18.f))
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f)[ MakeText(FText::FromString(TEXT("Health")), 20, FLinearColor(0.85f, 0.85f, 0.85f)) ]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(STextBlock)
			.Text_Lambda([this]()
			{
				ADWGameMode* GM = GetGM();
				return FText::FromString(GM ? FString::Printf(TEXT("%d / %d"), GM->Health, GM->MaxHealth) : TEXT("-"));
			})
			.Font(DWFont(24, true))
			.ColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.55f, 0.6f)))
		]
	];

	auto HealBtn = [this](const FString& Label, int32 Points) -> TSharedRef<SWidget>
	{
		return SmallButton(FText::FromString(Label), FOnClicked::CreateLambda([this, Points]()
		{
			if (ADWGameMode* GM = GetGM())
			{
				FText Msg;
				GM->Heal(Points, Msg);
				Notify(Msg);
			}
			return FReply::Handled();
		}));
	};

	Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 8.f))[ MakeText(FText::FromString(TEXT("$150 per hit point")), 12, FLinearColor(0.55f, 0.55f, 0.6f), true) ];
	Box->AddSlot().AutoHeight()
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(0.f, 0.f, 8.f, 0.f))[ HealBtn(TEXT("PATCH 1 HP"), 1) ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(0.f, 0.f, 8.f, 0.f))[ HealBtn(TEXT("PATCH 5 HP"), 5) ]
		+ SHorizontalBox::Slot().AutoWidth()[ HealBtn(TEXT("FULL PATCH"), 99) ]
	];

	Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 24.f, 0.f, 0.f))
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f)
		[
			MakeText(FText::FromString(TEXT("Cutthroats, ambushes and bad decisions cost HP. Zero HP ends the run.")), 12, FLinearColor(0.55f, 0.55f, 0.6f))
		]
		+ SHorizontalBox::Slot().AutoWidth()[ CloseButton() ]
	];

	return WrapModal(Box, EDWScreen::Clinic);
}

// ------------------------------------------------------------------------------------------ dealer

TSharedRef<SWidget> SDWGameUI::BuildDealer()
{
	TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);

	Box->AddSlot().AutoHeight()[ MakeText(FText::FromString(TEXT("THE BLACKSMITH")), 28, FLinearColor(0.95f, 0.85f, 0.35f), true) ];
	Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 4.f, 0.f, 16.f))
	[
		MakeText(FText::FromString(TEXT("\"You want protection? Good iron changes the odds when the watch turns a blind eye.\"")), 14, FLinearColor(0.8f, 0.75f, 0.6f))
	];

	Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 3.f, 0.f, 18.f))
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f)[ MakeText(FText::FromString(TEXT("Iron blade, castle-forged")), 20, FLinearColor(0.85f, 0.85f, 0.85f)) ]
		+ SHorizontalBox::Slot().AutoWidth()[ MakeText(FText::FromString(TEXT("$2,500")), 24, FLinearColor(0.95f, 0.85f, 0.35f), true) ]
	];
	Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 3.f, 0.f, 18.f))
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f)[ MakeText(FText::FromString(TEXT("Currently owned")), 20, FLinearColor(0.85f, 0.85f, 0.85f)) ]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(STextBlock)
			.Text_Lambda([this]()
			{
				ADWGameMode* GM = GetGM();
				return FText::FromString(GM ? (GM->Guns > 0 ? TEXT("YES") : TEXT("NO")) : TEXT("NO"));
			})
			.Font(DWFont(22, true))
			.ColorAndOpacity(FSlateColor(FLinearColor(0.8f, 0.8f, 0.85f)))
		]
	];

	Box->AddSlot().AutoHeight()
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SmallButton(FText::FromString(TEXT("BUY THE BLADE")), FOnClicked::CreateLambda([this]()
			{
				if (ADWGameMode* GM = GetGM())
				{
					FText Msg;
					GM->BuyGun(Msg);
					Notify(Msg);
				}
				return FReply::Handled();
			}), FLinearColor(0.34f, 0.28f, 0.1f))
		]
	];

	Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 24.f, 0.f, 0.f))
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f)
		[
			MakeText(FText::FromString(TEXT("A blade roughly doubles your odds in a fight, and doubles the trouble if you lose.")), 12, FLinearColor(0.55f, 0.55f, 0.6f))
		]
		+ SHorizontalBox::Slot().AutoWidth()[ CloseButton() ]
	];

	return WrapModal(Box, EDWScreen::Dealer);
}

// ------------------------------------------------------------------------------------------ apartment

TSharedRef<SWidget> SDWGameUI::BuildApartment()
{
	TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);

	Box->AddSlot().AutoHeight()[ MakeText(FText::FromString(TEXT("YOUR LODGINGS")), 28, FLinearColor(0.95f, 0.82f, 0.5f), true) ];
	Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 4.f, 0.f, 16.f))
	[
		MakeText(FText::FromString(TEXT("A mattress, a hot plate, and a view of a brick wall. Home sweet home.")), 14, FLinearColor(0.75f, 0.72f, 0.65f))
	];

	Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 3.f))
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f)[ MakeText(FText::FromString(TEXT("Net worth")), 20, FLinearColor(0.85f, 0.85f, 0.85f)) ]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(STextBlock)
			.Text_Lambda([this]()
			{
				ADWGameMode* GM = GetGM();
				return FText::FromString(GM ? GM->FormatMoney(GM->GetNetWorth()) : TEXT("$0"));
			})
			.Font(DWFont(24, true))
			.ColorAndOpacity(FSlateColor(FLinearColor(0.55f, 0.95f, 0.55f)))
		]
	];

	Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 12.f, 0.f, 6.f))
	[
		MakeText(FText::FromString(TEXT("Sleeping passes a day and patches 3 HP. The market moves while you sleep.")), 13, FLinearColor(0.6f, 0.6f, 0.64f))
	];

	Box->AddSlot().AutoHeight()
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(0.f, 0.f, 8.f, 0.f))
		[
			SmallButton(FText::FromString(TEXT("SLEEP UNTIL TOMORROW")), FOnClicked::CreateLambda([this]()
			{
				if (ADWGameMode* GM = GetGM())
				{
					if (PC.IsValid())
					{
						PC->CloseScreen();
					}
					GM->Health = FMath::Min(GM->MaxHealth, GM->Health + 3);
					GM->AdvanceDay(TEXT("You sleep it off in your own bed. +3 HP."));
				}
				return FReply::Handled();
			}), FLinearColor(0.16f, 0.2f, 0.28f))
		]
		+ SHorizontalBox::Slot().AutoWidth()[ CloseButton() ]
	];

	return WrapModal(Box, EDWScreen::Apartment);
}

// ------------------------------------------------------------------------------------------ talk

TSharedRef<SWidget> SDWGameUI::BuildTalk()
{
	TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);

	Box->AddSlot().AutoHeight()
	[
		SNew(STextBlock)
		.Text_Lambda([this]()
		{
			return PC.IsValid() ? PC->GetTalkNameText() : FText::GetEmpty();
		})
		.Font(DWFont(28, true))
		.ColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.85f, 0.55f)))
	];

	Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 12.f, 0.f, 18.f))
	[
		SNew(STextBlock)
		.Text_Lambda([this]()
		{
			return PC.IsValid() ? PC->GetTalkLineText() : FText::GetEmpty();
		})
		.Font(DWFont(17))
		.ColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.85f, 0.8f)))
		.AutoWrapText(true)
	];

	Box->AddSlot().AutoHeight()
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(0.f, 0.f, 8.f, 0.f))
		[
			SNew(SButton)
			.ButtonColorAndOpacity(FSlateColor(FLinearColor(0.16f, 0.2f, 0.28f)))
			.ContentPadding(FMargin(14.f, 9.f))
			.OnClicked_Lambda([this]()
			{
				if (PC.IsValid())
				{
					PC->AdvanceTalkLine();
				}
				return FReply::Handled();
			})
			[
				SNew(STextBlock)
				.Text_Lambda([this]()
				{
					return FText::FromString((PC.IsValid() && PC->HasMoreTalkLines()) ? TEXT("CONTINUE") : TEXT("FAREWELL"));
				})
				.Font(DWFont(13, true))
				.ColorAndOpacity(FSlateColor(FLinearColor(0.93f, 0.94f, 0.88f)))
			]
		]
		+ SHorizontalBox::Slot().AutoWidth()[ CloseButton() ]
	];

	return WrapModal(Box, EDWScreen::Talk);
}

// ------------------------------------------------------------------------------------------ events

TSharedRef<SWidget> SDWGameUI::BuildEvent()
{
	TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);

	Box->AddSlot().AutoHeight()
	[
		SNew(STextBlock)
		.Text_Lambda([this]()
		{
			return PC.IsValid() ? PC->EventTitle : FText::GetEmpty();
		})
		.Font(DWFont(30, true))
		.ColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.4f, 0.32f)))
	];

	Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 12.f, 0.f, 18.f))
	[
		SNew(STextBlock)
		.Text_Lambda([this]()
		{
			return PC.IsValid() ? PC->EventBody : FText::GetEmpty();
		})
		.Font(DWFont(17))
		.ColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.85f, 0.8f)))
		.AutoWrapText(true)
	];

	for (int32 I = 0; I < 3; ++I)
	{
		const int32 OptionIndex = I;
		Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 4.f))
		[
			SNew(SButton)
			.Visibility_Lambda([this, OptionIndex]()
			{
				return (PC.IsValid() && PC->EventOptions.IsValidIndex(OptionIndex))
					? EVisibility::Visible : EVisibility::Collapsed;
			})
			.ButtonColorAndOpacity(FSlateColor(FLinearColor(0.18f, 0.14f, 0.12f, 1.f)))
			.ContentPadding(FMargin(14.f, 9.f))
			.OnClicked_Lambda([this, OptionIndex]()
			{
				if (PC.IsValid() && PC->EventOptions.IsValidIndex(OptionIndex))
				{
					const int32 Choice = PC->EventOptions[OptionIndex].Choice;
					if (Choice == -1)
					{
						PC->CloseScreen();
					}
					else if (ADWGameMode* GM = GetGM())
					{
						GM->ResolveEvent(Choice);
					}
				}
				return FReply::Handled();
			})
			[
				SNew(STextBlock)
				.Text_Lambda([this, OptionIndex]()
				{
					return (PC.IsValid() && PC->EventOptions.IsValidIndex(OptionIndex))
						? PC->EventOptions[OptionIndex].Label : FText::GetEmpty();
				})
				.Font(DWFont(16, true))
				.ColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.88f, 0.7f)))
			]
		];
	}

	return WrapModal(Box, EDWScreen::Event);
}

// ------------------------------------------------------------------------------------------ summary

TSharedRef<SWidget> SDWGameUI::BuildSummary()
{
	TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);

	Box->AddSlot().AutoHeight()[ MakeText(FText::FromString(TEXT("RUN OVER")), 34, FLinearColor(0.95f, 0.35f, 0.3f), true) ];
	Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 6.f, 0.f, 20.f))
	[
		SNew(STextBlock)
		.Text_Lambda([this]()
		{
			ADWGameMode* GM = GetGM();
			return FText::FromString(GM ? GM->RunOverReason : FText::GetEmpty().ToString());
		})
		.Font(DWFont(16))
		.ColorAndOpacity(FSlateColor(FLinearColor(0.8f, 0.8f, 0.76f)))
		.AutoWrapText(true)
	];

	auto ScoreLine = [&Box](const FString& Label, TAttribute<FText> Value, const FLinearColor& Color)
	{
		Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 3.f))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)[ MakeText(FText::FromString(Label), 19, FLinearColor(0.8f, 0.8f, 0.85f)) ]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(STextBlock)
				.Text(Value)
				.Font(DWFont(22, true))
				.ColorAndOpacity(FSlateColor(Color))
			]
		];
	};

	ScoreLine(TEXT("Cash on hand"), TAttribute<FText>::CreateLambda([this]() -> FText
	{
		ADWGameMode* GM = GetGM();
		return FText::FromString(GM ? GM->FormatMoney(GM->Cash) : TEXT("$0"));
	}), FLinearColor(0.55f, 0.95f, 0.55f));

	ScoreLine(TEXT("Guild savings"), TAttribute<FText>::CreateLambda([this]() -> FText
	{
		ADWGameMode* GM = GetGM();
		return FText::FromString(GM ? GM->FormatMoney(GM->Bank) : TEXT("$0"));
	}), FLinearColor(0.55f, 0.8f, 1.f));

	ScoreLine(TEXT("Product value"), TAttribute<FText>::CreateLambda([this]() -> FText
	{
		ADWGameMode* GM = GetGM();
		return FText::FromString(GM ? GM->FormatMoney(GM->GetInventoryValue()) : TEXT("$0"));
	}), FLinearColor(0.9f, 0.85f, 0.6f));

	ScoreLine(TEXT("Debt"), TAttribute<FText>::CreateLambda([this]() -> FText
	{
		ADWGameMode* GM = GetGM();
		return FText::FromString(GM ? (TEXT("-") + GM->FormatMoney(GM->Debt)) : TEXT("$0"));
	}), FLinearColor(0.95f, 0.4f, 0.35f));

	Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 12.f, 0.f, 4.f))
	[
		SNew(SBorder)
		.BorderImage(&WhiteBrush)
		.BorderBackgroundColor(FSlateColor(FLinearColor(1.f, 1.f, 1.f, 0.08f)))
		.Padding(FMargin(12.f, 8.f))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)[ MakeText(FText::FromString(TEXT("NET WORTH")), 22, FLinearColor(0.95f, 0.9f, 0.7f), true) ]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(STextBlock)
				.Text_Lambda([this]()
				{
					ADWGameMode* GM = GetGM();
					return FText::FromString(GM ? GM->FormatMoney(GM->GetNetWorth()) : TEXT("$0"));
				})
				.Font(DWFont(28, true))
				.ColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.9f, 0.4f)))
			]
		]
	];

	Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 22.f, 0.f, 0.f))
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(0.f, 0.f, 10.f, 0.f))
		[
			SmallButton(FText::FromString(TEXT("RUN IT BACK")), FOnClicked::CreateLambda([this]()
			{
				if (PC.IsValid())
				{
					PC->RestartRun();
				}
				return FReply::Handled();
			}), FLinearColor(0.2f, 0.32f, 0.16f))
		]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SmallButton(FText::FromString(TEXT("QUIT")), FOnClicked::CreateLambda([this]()
			{
				if (PC.IsValid())
				{
					UKismetSystemLibrary::QuitGame(PC.Get(), PC.Get(), EQuitPreference::Quit, false);
				}
				return FReply::Handled();
			}), FLinearColor(0.3f, 0.12f, 0.12f))
		]
	];

	return WrapModal(Box, EDWScreen::Summary);
}

// ------------------------------------------------------------------------------------------ help

TSharedRef<SWidget> SDWGameUI::BuildHelp()
{
	TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);

	Box->AddSlot().AutoHeight()[ MakeText(FText::FromString(TEXT("HOW TO RUN THE BLOCK")), 28, FLinearColor(0.9f, 0.85f, 0.6f), true) ];

	auto Line = [&Box](const FString& Text)
	{
		Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 3.f))
		[
			MakeText(FText::FromString(Text), 14, FLinearColor(0.78f, 0.78f, 0.74f))
		];
	};

	Line(TEXT("WASD move  •  Mouse look  •  Shift sprint  •  Space jump  •  E interact  •  Esc back  •  H help"));
	Line(TEXT(""));
	Line(TEXT("You start with $2,000 cash and $5,500 of debt to the moneylender. You have 30 days."));
	Line(TEXT("Walk between districts to burn a day and reroll the market. Buy low in one district, sell high in another."));
	Line(TEXT("Old Town (center) has the Merchants' Guild, the moneylender, your hidden cache and your lodgings."));
	Line(TEXT("Market Square, Riverside, the Outskirts and the Forge District each run their own bazaar with their own price biases."));
	Line(TEXT("Heat rises as days pass and as you take risks. High heat means more watch shakedowns."));
	Line(TEXT("The apothecary in the Outskirts heals for $150 per HP. The blacksmith in Riverside sells an iron blade for $2,500."));
	Line(TEXT("Your satchel holds 100 units. Upgrade it at the cache for $1,500."));
	Line(TEXT("Score is net worth at the end: coin + guild savings + goods value - debt."));
	Line(TEXT(""));
	Line(TEXT("Lose conditions: death, the gallows, or running out of days. You can limp to day 30 if you're broke."));

	Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 24.f, 0.f, 0.f))
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f)[ MakeText(FText::FromString(TEXT("Based on the classic 1984 Drug Wars by John E. Dell.")), 11, FLinearColor(0.5f, 0.5f, 0.55f)) ]
		+ SHorizontalBox::Slot().AutoWidth()[ CloseButton() ]
	];

	return WrapModal(Box, EDWScreen::Help);
}
