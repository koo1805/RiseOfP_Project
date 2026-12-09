// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPHUD.h"
#include <Blueprint/UserWidget.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystemInterface.h>
#include <GameFramework/PlayerState.h>
#include <MVVMGameSubsystem.h>
#include <Types/MVVMViewModelCollection.h>
#include <UI/Widget/HUD/ROPWidgetGameHUD.h>
#include <UI/ViewModel/ROPViewModelPlayerStatus.h>
#include <Player/Controller/ROPPlayerController.h>
#include <AbilitySystem/Attributes/ROPAttributeSetCommon.h>
#include <AbilitySystem/Attributes/ROPAttributeSetPlayer.h>
#include <GlobalDefines/ROPLogDefines.h>

AROPHUD::AROPHUD()
{

}

void AROPHUD::BeginPlay()
{
    Super::BeginPlay();

    APlayerController* PC = GetOwningPlayerController();
    if (nullptr == PC || !PC->IsLocalController())
    {
        return;
    }

    CreateViewModels();

    if (MainHUDWidgetClass)
    {
        MainHUDWidget = CreateWidget<UROPWidgetGameHUD>(PC, MainHUDWidgetClass);
        if (MainHUDWidget)
        {
            MainHUDWidget->AddToViewport();
        }
    }

    if (AROPPlayerController* ROPPC = Cast<AROPPlayerController>(PC))
    {
        PlayerStateChangedHandle = ROPPC->OnSetPlayerStateDelegate.AddUObject(this, &ThisClass::OnPlayerStateChanged);
    }

    /* 이벤트는 바뀌는 순간에만 오므로, 이미 설정된 PlayerState(리슨 서버·스탠드얼론, 또는 복제가 HUD보다 먼저 온 클라이언트)는 직접 처리 */
    OnPlayerStateChanged(nullptr, PC->PlayerState);
}

void AROPHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (AROPPlayerController* ROPPC = Cast<AROPPlayerController>(GetOwningPlayerController()))
    {
        ROPPC->OnSetPlayerStateDelegate.Remove(PlayerStateChangedHandle);
    }
    PlayerStateChangedHandle.Reset();

    UnbindAbilitySystem();
    ReleaseViewModels();

    Super::EndPlay(EndPlayReason);
}

#pragma region [ViewModel]
void AROPHUD::CreateViewModels()
{
    PlayerStatusViewModel = NewObject<UROPViewModelPlayerStatus>(this);

    UGameInstance* GameInstance = GetGameInstance();
    UMVVMGameSubsystem* MVVMSubsystem = GameInstance ? GameInstance->GetSubsystem<UMVVMGameSubsystem>() : nullptr;
    if (nullptr == MVVMSubsystem)
    {
        ROP_LOG(LogROPGame, Warning, TEXT("MVVM game subsystem not found"));
        return;
    }

    FMVVMViewModelContext Context;
    Context.ContextClass = UROPViewModelPlayerStatus::StaticClass();
    Context.ContextName = PlayerStatusViewModelName;
    MVVMSubsystem->GetViewModelCollection()->AddViewModelInstance(Context, PlayerStatusViewModel);
}

void AROPHUD::ReleaseViewModels()
{
    if (nullptr == PlayerStatusViewModel)
    {
        return;
    }

    UGameInstance* GameInstance = GetGameInstance();
    if (UMVVMGameSubsystem* MVVMSubsystem = GameInstance ? GameInstance->GetSubsystem<UMVVMGameSubsystem>() : nullptr)
    {
        FMVVMViewModelContext Context;
        Context.ContextClass = UROPViewModelPlayerStatus::StaticClass();
        Context.ContextName = PlayerStatusViewModelName;
        MVVMSubsystem->GetViewModelCollection()->RemoveViewModel(Context);
    }

    PlayerStatusViewModel = nullptr;
}
#pragma endregion

#pragma region [PlayerState Binding]
void AROPHUD::OnPlayerStateChanged(APlayerState* PrevState, APlayerState* CurrentState)
{
    const IAbilitySystemInterface* ASI = Cast<IAbilitySystemInterface>(CurrentState);
    UAbilitySystemComponent* ASC = ASI ? ASI->GetAbilitySystemComponent() : nullptr;

    if (BoundASC.Get() == ASC)
    {
        return;
    }

    UnbindAbilitySystem();

    if (ASC)
    {
        BindAbilitySystem(ASC);
    }
}

void AROPHUD::BindAbilitySystem(UAbilitySystemComponent* ASC)
{
    check(ASC);

    if (nullptr == PlayerStatusViewModel)
    {
        return;
    }

    BoundASC = ASC;

    auto Bind = [this, ASC](const FGameplayAttribute& Attribute, void (AROPHUD::*Callback)(const FOnAttributeChangeData&))
    {
        const FDelegateHandle Handle = ASC->GetGameplayAttributeValueChangeDelegate(Attribute).AddUObject(this, Callback);
        AttributeChangeHandles.Emplace(Attribute, Handle);
    };

    Bind(UROPAttributeSetCommon::GetHealthAttribute(), &ThisClass::OnHealthChanged);
    Bind(UROPAttributeSetCommon::GetMaxHealthAttribute(), &ThisClass::OnMaxHealthChanged);
    Bind(UROPAttributeSetPlayer::GetStaminaAttribute(), &ThisClass::OnStaminaChanged);
    Bind(UROPAttributeSetPlayer::GetMaxStaminaAttribute(), &ThisClass::OnMaxStaminaChanged);

    /* 현재 값으로 한 번 채움 (Max 먼저) */
    PlayerStatusViewModel->SetMaxHealth(ASC->GetNumericAttribute(UROPAttributeSetCommon::GetMaxHealthAttribute()));
    PlayerStatusViewModel->SetHealth(ASC->GetNumericAttribute(UROPAttributeSetCommon::GetHealthAttribute()));
    PlayerStatusViewModel->SetMaxStamina(ASC->GetNumericAttribute(UROPAttributeSetPlayer::GetMaxStaminaAttribute()));
    PlayerStatusViewModel->SetStamina(ASC->GetNumericAttribute(UROPAttributeSetPlayer::GetStaminaAttribute()));
}

void AROPHUD::UnbindAbilitySystem()
{
    if (UAbilitySystemComponent* ASC = BoundASC.Get())
    {
        for (const TPair<FGameplayAttribute, FDelegateHandle>& Pair : AttributeChangeHandles)
        {
            ASC->GetGameplayAttributeValueChangeDelegate(Pair.Key).Remove(Pair.Value);
        }
    }

    AttributeChangeHandles.Reset();
    BoundASC.Reset();
}

void AROPHUD::OnHealthChanged(const FOnAttributeChangeData& Data)
{
    PlayerStatusViewModel->SetHealth(Data.NewValue);
}

void AROPHUD::OnMaxHealthChanged(const FOnAttributeChangeData& Data)
{
    PlayerStatusViewModel->SetMaxHealth(Data.NewValue);
}

void AROPHUD::OnStaminaChanged(const FOnAttributeChangeData& Data)
{
    PlayerStatusViewModel->SetStamina(Data.NewValue);
}

void AROPHUD::OnMaxStaminaChanged(const FOnAttributeChangeData& Data)
{
    PlayerStatusViewModel->SetMaxStamina(Data.NewValue);
}
#pragma endregion
