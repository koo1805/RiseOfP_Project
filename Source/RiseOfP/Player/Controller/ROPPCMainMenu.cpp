// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPPCMainMenu.h"

void AROPPCMainMenu::BeginPlay()
{
    Super::BeginPlay();

    SetInputMode(FInputModeGameAndUI());
    SetShowMouseCursor(true);
}

void AROPPCMainMenu::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    SetInputMode(FInputModeGameOnly());
    SetShowMouseCursor(false);

    Super::EndPlay(EndPlayReason);
}

bool AROPPCMainMenu::ConnectToServer(const FString& HostAddress, int32 Port, const FString& PlayerName)
{
    if (!IsLocalPlayerController())
    {
        return false;
    }

    if (Port < 1 || Port > 65535)
    {
        return false;
    }

    const FString Host = HostAddress.TrimStartAndEnd();
    if (Host.IsEmpty())
    {
        return false;
    }

    // Host의 각 문자가 영숫자, 점, 하이픈인지 확인
    for (const TCHAR Letter : Host)
    {
        if (!FChar::IsAlnum(Letter) && Letter != TEXT('.') && Letter != TEXT('-'))
        {
            return false;
        }
    }

    const FString Name = PlayerName.TrimStartAndEnd();
    if (Name.IsEmpty() || Name.Contains(TEXT("?")) || Name.Contains(TEXT("#")) ||
        Name.Contains(TEXT("\r")) || Name.Contains(TEXT("\n")))
    {
        return false;
    }

    const FString TravelURL = FString::Printf(
        TEXT("%s:%d?PlayerCustomName=%s"),
        *Host,
        Port,
        *Name);

    ClientTravel(TravelURL, TRAVEL_Absolute);
    return true;
}
