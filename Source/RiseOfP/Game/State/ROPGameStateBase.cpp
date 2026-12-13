// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGameStateBase.h"
#include <GameFramework/PlayerState.h>

void AROPGameStateBase::AddPlayerState(APlayerState* PlayerState)
{
    Super::AddPlayerState(PlayerState);

    /* 비활성(관전·재접속 대기) PlayerState는 PlayerArray에 들어가지 않는다 */
    if (PlayerState && PlayerArray.Contains(PlayerState))
    {
        OnPlayerStateAdded.Broadcast(PlayerState);
    }
}

void AROPGameStateBase::RemovePlayerState(APlayerState* PlayerState)
{
    Super::RemovePlayerState(PlayerState);
    OnPlayerStateRemoved.Broadcast(PlayerState);
}
