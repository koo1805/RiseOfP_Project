// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGameInstance.h"
#include <OnlineSubsystem.h>
#include <OnlineSubsystemNames.h>
#include <OnlineSubsystemUtils.h>
#include <OnlineSubsystemModule.h>
#include <GlobalDefines/ROPLogDefines.h>

void UROPGameInstance::Shutdown()
{
    /* 서브시스템 정리(Super::Shutdown) 중에 EOS 인스턴스를 다시 찾는 코드가 있어, 키만 먼저 구하고 정리는 그 뒤에 한다 */
    const FName EOSInstanceKey = FindEOSInstanceKey();

    Super::Shutdown();

    /* 정리 중에 새로 만들어졌을 수도 있으므로 존재 여부는 여기서 본다 */
    if (!EOSInstanceKey.IsNone()
        && FModuleManager::GetModuleChecked<FOnlineSubsystemModule>(TEXT("OnlineSubsystem")).DoesInstanceExist(EOSInstanceKey))
    {
        UE_LOG(LogROPGame, Log, TEXT("[EOS] Destroy online subsystem on shutdown : %s"), *EOSInstanceKey.ToString());
        IOnlineSubsystem::Destroy(EOSInstanceKey);
    }
}

FName UROPGameInstance::FindEOSInstanceKey() const
{
    if (!IOnlineSubsystem::IsLoaded(EOS_SUBSYSTEM))
    {
        return NAME_None;
    }

    /* 이 게임 인스턴스의 월드에 붙은 EOS 인스턴스 이름 (에디터에서는 PIE 창마다 따로 있다) */
    FName Key = EOS_SUBSYSTEM;
#if UE_EDITOR
    if (const UWorld* World = GetWorld())
    {
        Key = Online::GetUtils()->GetOnlineIdentifier(World, EOS_SUBSYSTEM);
    }
#endif

    return Key;
}
