#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Brushes/SlateColorBrush.h"
#include "Input/Reply.h"
#include "DWTypes.h"

class ADWPlayerController;
class ADWGameMode;

/** The whole game UI: persistent HUD plus the modal trading/bank/event panels. */
class SDWGameUI : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SDWGameUI) {}
		SLATE_ARGUMENT(TWeakObjectPtr<ADWPlayerController>, OwningPC)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	ADWGameMode* GetGM() const;
	ADWPlayerController* GetPC() const;
	bool IsScreen(EDWScreen Screen) const;
	FLinearColor HeatColor() const;
	void Notify(const FText& Message);

	TSharedRef<SWidget> BuildTopBar();
	TSharedRef<SWidget> BuildCrosshair();
	TSharedRef<SWidget> BuildPrompt();
	TSharedRef<SWidget> BuildToast();
	TSharedRef<SWidget> BuildTrade();
	TSharedRef<SWidget> BuildBank();
	TSharedRef<SWidget> BuildLoan();
	TSharedRef<SWidget> BuildStash();
	TSharedRef<SWidget> BuildClinic();
	TSharedRef<SWidget> BuildDealer();
	TSharedRef<SWidget> BuildApartment();
	TSharedRef<SWidget> BuildTalk();
	TSharedRef<SWidget> BuildEvent();
	TSharedRef<SWidget> BuildSummary();
	TSharedRef<SWidget> BuildHelp();

	TSharedRef<SWidget> WrapModal(TSharedRef<SWidget> Content, EDWScreen ScreenID);
	TSharedRef<SWidget> SmallButton(const FText& Text, FOnClicked OnClicked, const FLinearColor& Tint = FLinearColor(0.14f, 0.14f, 0.17f, 1.f));
	TSharedRef<SWidget> CloseButton();

	TWeakObjectPtr<ADWPlayerController> PC;
	FSlateColorBrush WhiteBrush{ FLinearColor::White };
};
