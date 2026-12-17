// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetPlayerNameplate.h"
#include <Components/TextBlock.h>
#include <GameFramework/Pawn.h>
#include <GameFramework/PlayerState.h>

void UROPWidgetPlayerNameplate::RefreshOwnerInfo()
{
    Super::RefreshOwnerInfo();

    if (nullptr == Text_PlayerName)
    {
        return;
    }

    const APawn* OwnerPawn = Cast<APawn>(GetHeadTagOwner());
    const APlayerState* OwnerPlayerState = OwnerPawn ? OwnerPawn->GetPlayerState() : nullptr;
    if (nullptr == OwnerPlayerState)
    {
        return;
    }

    const FString PlayerName = OwnerPlayerState->GetPlayerName();
    if (PlayerName.IsEmpty())
    {
        return;
    }

    Text_PlayerName->SetText(FText::FromString(PlayerName));
    bNameSet = true;
}

void UROPWidgetPlayerNameplate::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    if (!bNameSet)
    {
        RefreshOwnerInfo();
    }
}
