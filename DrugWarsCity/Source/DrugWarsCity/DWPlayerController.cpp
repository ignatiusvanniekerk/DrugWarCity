#include "DWPlayerController.h"
#include "DWGameMode.h"
#include "DWInteractable.h"
#include "DWCharacter.h"
#include "DWNpc.h"
#include "UI/SDWGameUI.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "Components/InputComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Widgets/SWidget.h"
#include "Framework/Application/SlateApplication.h"

ADWPlayerController::ADWPlayerController()
{
	bShowMouseCursor = false;
}

void ADWPlayerController::BeginPlay()
{
	Super::BeginPlay();
	CreateUI();
	SetScreen(EDWScreen::None);
}

void ADWPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (GameUI.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(GameUI.ToSharedRef());
	}
	GameUI.Reset();
	Super::EndPlay(EndPlayReason);
}

void ADWPlayerController::CreateUI()
{
	if (!IsLocalController() || !GEngine || !GEngine->GameViewport || GameUI.IsValid())
	{
		return;
	}

	GameUI = SNew(SDWGameUI).OwningPC(this);
	GEngine->GameViewport->AddViewportWidgetContent(GameUI.ToSharedRef(), 100);
}

void ADWPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	if (InputComponent)
	{
		InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ADWPlayerController::OnEscapePressed);
		InputComponent->BindKey(EKeys::H, IE_Pressed, this, &ADWPlayerController::OnHelpPressed);
	}
}

void ADWPlayerController::SetScreen(EDWScreen NewScreen)
{
	Screen = NewScreen;

	if (Screen == EDWScreen::None)
	{
		SetInputMode(FInputModeGameOnly());
		bShowMouseCursor = false;
	}
	else
	{
		FInputModeGameAndUI Mode;
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Mode.SetHideCursorDuringCapture(false);
		SetInputMode(Mode);
		bShowMouseCursor = true;
	}
}

void ADWPlayerController::CloseScreen()
{
	if (Screen == EDWScreen::Summary)
	{
		return;
	}
	SetScreen(EDWScreen::None);
}

void ADWPlayerController::OnEscapePressed()
{
	if (Screen == EDWScreen::Summary)
	{
		return;
	}
	if (Screen == EDWScreen::Event)
	{
		return;
	}
	if (Screen != EDWScreen::None)
	{
		SetScreen(EDWScreen::None);
	}
}

void ADWPlayerController::OnHelpPressed()
{
	if (Screen == EDWScreen::None)
	{
		SetScreen(EDWScreen::Help);
	}
	else if (Screen == EDWScreen::Help)
	{
		SetScreen(EDWScreen::None);
	}
}

void ADWPlayerController::OpenSpot(EDWSpot Spot, int32 MarketIdx)
{
	if (Screen != EDWScreen::None)
	{
		return;
	}

	TradeMarketIdx = MarketIdx;
	switch (Spot)
	{
	case EDWSpot::Market: SetScreen(EDWScreen::Trade); break;
	case EDWSpot::Bank: SetScreen(EDWScreen::Bank); break;
	case EDWSpot::LoanShark: SetScreen(EDWScreen::Loan); break;
	case EDWSpot::Stash: SetScreen(EDWScreen::Stash); break;
	case EDWSpot::Clinic: SetScreen(EDWScreen::Clinic); break;
	case EDWSpot::Dealer: SetScreen(EDWScreen::Dealer); break;
	case EDWSpot::Apartment: SetScreen(EDWScreen::Apartment); break;
	}
}

void ADWPlayerController::OpenTalk(ADWNpc* Npc)
{
	if (Screen != EDWScreen::None || !Npc)
	{
		return;
	}

	// If this NPC is carrying a district-arrival event, talking to them
	// plays the event instead of the usual chat.
	if (ADWGameMode* GM = GetGameMode())
	{
		if (GM->TryDeliverPendingEvent(Npc))
		{
			return;
		}
	}

	TalkTarget = Npc;
	TalkLineIndex = 0;
	SetScreen(EDWScreen::Talk);
}

FText ADWPlayerController::GetTalkNameText() const
{
	if (TalkTarget != nullptr)
	{
		return FText::FromString(TalkTarget->DisplayName + TEXT(" — ") + TalkTarget->RoleLabel);
	}
	return FText::GetEmpty();
}

FText ADWPlayerController::GetTalkLineText() const
{
	if (TalkTarget != nullptr && TalkTarget->StoryLines.IsValidIndex(TalkLineIndex))
	{
		return FText::FromString(TalkTarget->StoryLines[TalkLineIndex]);
	}
	return FText::FromString(TEXT("…"));
}

bool ADWPlayerController::HasMoreTalkLines() const
{
	return TalkTarget != nullptr && TalkLineIndex + 1 < TalkTarget->StoryLines.Num();
}

void ADWPlayerController::AdvanceTalkLine()
{
	if (HasMoreTalkLines())
	{
		++TalkLineIndex;
	}
	else
	{
		CloseScreen();
	}
}

void ADWPlayerController::TryInteract()
{
	if (Screen != EDWScreen::None)
	{
		return;
	}

	ADWCharacter* Char = Cast<ADWCharacter>(GetPawn());
	if (!Char)
	{
		return;
	}

	if (ADWInteractable* Spot = Char->GetFocusedSpot())
	{
		if (Spot->SpotType == EDWSpot::Talk && Spot->TalkNpc != nullptr)
		{
			OpenTalk(Spot->TalkNpc.Get());
		}
		else
		{
			OpenSpot(Spot->SpotType, Spot->MarketIndex);
		}
	}
}

FString ADWPlayerController::GetTradeDistrictName() const
{
	if (const ADWGameMode* GM = GetGameMode())
	{
		if (GM->DistrictNames.IsValidIndex(TradeMarketIdx + 1))
		{
			return GM->DistrictNames[TradeMarketIdx + 1].ToString();
		}
	}
	return TEXT("Bazaar");
}

void ADWPlayerController::BeginEvent(const FText& Title, const FText& Body, const TArray<FDWEventOption>& Options)
{
	EventTitle = Title;
	EventBody = Body;
	EventOptions = Options;
	SetScreen(EDWScreen::Event);
}

void ADWPlayerController::ShowEventResult(const FText& Result)
{
	EventBody = Result;
	EventOptions.Empty();
	FDWEventOption Ok;
	Ok.Label = FText::FromString(TEXT("OK"));
	Ok.Choice = -1;
	EventOptions.Add(Ok);
	SetScreen(EDWScreen::Event);
}

void ADWPlayerController::ShowToast(const FString& Message, float Seconds)
{
	ToastText = FText::FromString(Message);
	ToastUntil = GetWorld() ? GetWorld()->GetTimeSeconds() + Seconds : 0.0;
}

bool ADWPlayerController::HasToast() const
{
	return GetWorld() && GetWorld()->GetTimeSeconds() < ToastUntil;
}

FText ADWPlayerController::GetToastText() const
{
	return ToastText;
}

void ADWPlayerController::RestartRun()
{
	const FString LevelName = UGameplayStatics::GetCurrentLevelName(this, true);
	UGameplayStatics::OpenLevel(this, FName(*LevelName));
}

ADWGameMode* ADWPlayerController::GetGameMode() const
{
	return GetWorld() ? GetWorld()->GetAuthGameMode<ADWGameMode>() : nullptr;
}

FVector2D ADWPlayerController::GetGameUISize() const
{
	return GameUI.IsValid() ? GameUI->GetDesiredSize() : FVector2D::ZeroVector;
}
