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
#include <UI/ViewModel/ROPViewModelInteraction.h>
#include <Character/Player/ROPPlayerCharacter.h>
#include <Character/Components/ROPInteractorComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Player/Controller/ROPPlayerController.h>
#include <AbilitySystem/Attributes/ROPAttributeSetCommon.h>
#include <AbilitySystem/Attributes/ROPAttributeSetPlayer.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <Player/Input/ROPInputComponent.h>

AROPHUD::AROPHUD()
{
    
}

void AROPHUD::BeginPlay()
{
    Super::BeginPlay();

    AROPPlayerController* ROPPC = Cast<AROPPlayerController>(GetOwningPlayerController());
    if (nullptr == ROPPC || !ROPPC->IsLocalController())
    {
        return;
    }

    CreateViewModels();

    /* Main HUD Widget 생성 */
    if (MainHUDWidgetClass)
    {
        MainHUDWidget = CreateWidget<UROPWidgetGameHUD>(ROPPC, MainHUDWidgetClass);
        if (MainHUDWidget)
        {
            MainHUDWidget->AddToViewport();
        }
    }

    /* 이벤트는 바뀌는 순간에만 오므로, 이미 설정된 PlayerState(리슨 서버·스탠드얼론, 또는 복제가 HUD보다 먼저 온 클라이언트)는 직접 처리 */
    PlayerStateChangedHandle = ROPPC->OnSetPlayerStateDelegate.AddUObject(this, &ThisClass::OnPlayerStateChanged);
    OnPlayerStateChanged(nullptr, ROPPC->PlayerState);

    /* 상호작용 안내 : 조종하는 폰의 상호작용자 캡슐을 구독 (폰이 바뀌면 다시 연결, 이미 있는 폰은 직접 처리) */
    ROPPC->OnPossessedPawnChanged.AddDynamic(this, &ThisClass::OnPossessedPawnChanged);
    BindInteractor(ROPPC->GetPawn());
}

void AROPHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (AROPPlayerController* ROPPC = Cast<AROPPlayerController>(GetOwningPlayerController()))
    {
        ROPPC->OnSetPlayerStateDelegate.Remove(PlayerStateChangedHandle);
        ROPPC->OnPossessedPawnChanged.RemoveDynamic(this, &ThisClass::OnPossessedPawnChanged);
    }

    PlayerStateChangedHandle.Reset();
    UnbindInteractor();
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

    /* 플레이어 기본상태(HP, 스태미나 등) */
    FMVVMViewModelContext PlayerStatusContext;
    PlayerStatusContext.ContextClass = UROPViewModelPlayerStatus::StaticClass();
    PlayerStatusContext.ContextName = PlayerStatusViewModelName;
    MVVMSubsystem->GetViewModelCollection()->AddViewModelInstance(PlayerStatusContext, PlayerStatusViewModel);

    /* 상호작용 안내 */
    InteractionViewModel = NewObject<UROPViewModelInteraction>(this);
    FMVVMViewModelContext InteractionContext;
    InteractionContext.ContextClass = UROPViewModelInteraction::StaticClass();
    InteractionContext.ContextName = InteractionViewModelName;
    MVVMSubsystem->GetViewModelCollection()->AddViewModelInstance(InteractionContext, InteractionViewModel);
}

void AROPHUD::ReleaseViewModels()
{
    UGameInstance* GameInstance = GetGameInstance();
    UMVVMGameSubsystem* MVVMSubsystem = GameInstance ? GameInstance->GetSubsystem<UMVVMGameSubsystem>() : nullptr;

    if (PlayerStatusViewModel && MVVMSubsystem)
    {
        FMVVMViewModelContext Context;
        Context.ContextClass = UROPViewModelPlayerStatus::StaticClass();
        Context.ContextName = PlayerStatusViewModelName;
        MVVMSubsystem->GetViewModelCollection()->RemoveViewModel(Context);
    }

    if (InteractionViewModel && MVVMSubsystem)
    {
        FMVVMViewModelContext Context;
        Context.ContextClass = UROPViewModelInteraction::StaticClass();
        Context.ContextName = InteractionViewModelName;
        MVVMSubsystem->GetViewModelCollection()->RemoveViewModel(Context);
    }

    PlayerStatusViewModel = nullptr;
    InteractionViewModel = nullptr;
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

    /* 셀프 소생 안내 (태그는 조작 중인 클라이언트에 로컬로 붙는다) */
    DownedSettledTagHandle = ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Downed_Settled, EGameplayTagEventType::NewOrRemoved)
        .AddUObject(this, &ThisClass::OnDownedSettledTagChanged);

    /* 기절·사망 중 HUD 구역 숨김 (태그는 서버에서 복제되거나 조작 중인 클라이언트에서 직접 붙는다) */
    DownedTagHandle = ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Downed, EGameplayTagEventType::NewOrRemoved)
        .AddUObject(this, &ThisClass::OnDownedOrDeadTagChanged);
    DeadTagHandle = ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Dead, EGameplayTagEventType::NewOrRemoved)
        .AddUObject(this, &ThisClass::OnDownedOrDeadTagChanged);
    RefreshHUDHidden();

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

        ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Downed_Settled, EGameplayTagEventType::NewOrRemoved).Remove(DownedSettledTagHandle);
        ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Downed, EGameplayTagEventType::NewOrRemoved).Remove(DownedTagHandle);
        ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Dead, EGameplayTagEventType::NewOrRemoved).Remove(DeadTagHandle);
    }

    DownedSettledTagHandle.Reset();
    DownedTagHandle.Reset();
    DeadTagHandle.Reset();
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

void AROPHUD::OnDownedSettledTagChanged(const FGameplayTag Tag, int32 NewCount)
{
    RefreshInteractionViewModel();
}

void AROPHUD::OnDownedOrDeadTagChanged(const FGameplayTag Tag, int32 NewCount)
{
    RefreshHUDHidden();
}

void AROPHUD::RefreshHUDHidden()
{
    const UAbilitySystemComponent* ASC = BoundASC.Get();
    if (MainHUDWidget)
    {
        const bool bShouldHide = ASC && (ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Downed) || ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Dead));
        MainHUDWidget->SetHUDHidden(bShouldHide);
    }
}
#pragma endregion

#pragma region [Interaction]
void AROPHUD::OnPossessedPawnChanged(APawn* OldPawn, APawn* NewPawn)
{
    BindInteractor(NewPawn);
}

void AROPHUD::BindInteractor(APawn* Pawn)
{
    UROPInteractorComponent* Interactor = UROPGameplayFunctionLibrary::GetInteractorComponent(Pawn);
    if (BoundInteractor.Get() != Interactor)
    {
        UnbindInteractor();

        if (Interactor)
        {
            Interactor->OnInteractionTargetChanged.AddDynamic(this, &ThisClass::OnInteractionTargetChanged);
            BoundInteractor = Interactor;
        }
    }

    RefreshInteractionViewModel();
}

void AROPHUD::UnbindInteractor()
{
    if (UROPInteractorComponent* Interactor = BoundInteractor.Get())
    {
        Interactor->OnInteractionTargetChanged.RemoveDynamic(this, &ThisClass::OnInteractionTargetChanged);
    }
    BoundInteractor.Reset();

    RefreshInteractionViewModel();
}

void AROPHUD::OnInteractionTargetChanged(AActor* OldTarget, AActor* NewTarget)
{
    RefreshInteractionViewModel();
}

void AROPHUD::RefreshInteractionViewModel()
{
    if (nullptr == InteractionViewModel)
    {
        return;
    }

    /* 스타일을 씌우고 앞에 입력 태그에 매핑된 키 아이콘을 붙인다 (UIDT_TextImage 행 = 키 이름) */
    auto Decorate = [this](const FText& Body, const FGameplayTag& InputTag)
    {
        FText Result = FText::Format(InteractionTextFormat, Body);

        const UROPInputComponent* ROPInputComponent = UROPGameplayFunctionLibrary::GetInputComponent(GetOwningPlayerController());
        const FKey Key = ROPInputComponent ? ROPInputComponent->FindMappedKey(InputTag) : EKeys::Invalid;
        if (Key.IsValid())
        {
            Result = FText::Format(FText::FromString(TEXT("{0}{1}")),
                FText::Format(InteractionKeyIconFormat, FText::FromName(Key.GetFName())), Result);
        }
        return Result;
    };

    /* 셀프 소생 : 기절 몽타주가 끝나 자리 잡은 동안은 상호작용 대상 대신 표시 (기절 중에는 상호작용 감지가 꺼져 있다) */
    const UAbilitySystemComponent* ASC = BoundASC.Get();
    if (ASC && ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Downed_Settled) && !SelfReviveText.IsEmpty())
    {
        InteractionViewModel->SetInteractionText(Decorate(SelfReviveText, ROPGameplayTags::Input_Ability_SelfRevive));
        InteractionViewModel->SetHasTarget(true);
        return;
    }

    const UROPInteractorComponent* Interactor = BoundInteractor.Get();
    const bool bHasTarget = Interactor && Interactor->GetCurrentTarget();

    /* 문구 : 이벤트 태그로 표에서 찾고 {Name}에 대상 이름을 넣은 뒤 스타일을 씌운다 */
    FText Text = FText::GetEmpty();
    if (bHasTarget)
    {
        const FGameplayTag EventTag = Interactor->GetCurrentEventTag();
        if (const FText* Template = InteractionTexts.Find(EventTag))
        {
            FFormatNamedArguments Args;
            Args.Add(TEXT("Name"), Interactor->GetCurrentDisplayName());
            Text = Decorate(FText::Format(*Template, Args), ROPGameplayTags::Input_Ability_Interact);
        }
        else
        {
            ROP_LOG(LogROPGame, Warning, TEXT("No interaction text for %s (AROPHUD::InteractionTexts)"), *EventTag.ToString());
        }
    }

    /* 문구를 먼저 바꾼 뒤 표시 (보이는 순간 이전 문구가 한 프레임 나오지 않게) */
    InteractionViewModel->SetInteractionText(Text);
    InteractionViewModel->SetHasTarget(bHasTarget);
}
#pragma endregion
