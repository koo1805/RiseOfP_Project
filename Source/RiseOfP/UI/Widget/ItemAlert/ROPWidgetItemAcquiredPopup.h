// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Engine/TimerHandle.h>
#include <UI/Widget/ROPUserWidget.h>
#include <UI/ViewModel/ROPViewModelItemAcquired.h>
#include "ROPWidgetItemAcquiredPopup.generated.h"

class USoundBase;
class UVerticalBox;
class UROPWidgetItemAcquiredEntry;

/*
 * 아이템 획득 팝업 목록 (원작 Alert/UIW_Alert의 Reward)
 * 새 아이템은 아래에 쌓이고, 자리가 없으면 대기열에서 기다린다
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetItemAcquiredPopup : public UROPUserWidget
{
    GENERATED_BODY()

protected:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

private:
    void BindViewModel();
    void UnbindViewModel();

    void HandleItemAcquired(const FROPAcquiredItemInfo& Info);
    void HandleEntryFinished(UROPWidgetItemAcquiredEntry* Entry);
    void HandleShowInterval();

    /* 자리가 있고 간격이 지났으면 대기열에서 하나를 꺼내 표시한다 */
    void ShowNext();

protected:
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UVerticalBox> Reward;

    UPROPERTY(EditDefaultsOnly, Category = "ItemAcquired")
    TSubclassOf<UROPWidgetItemAcquiredEntry> EntryWidgetClass;

    /* 동시에 표시할 최대 줄 수 */
    UPROPERTY(EditDefaultsOnly, Category = "ItemAcquired", meta = (ClampMin = "1"))
    int32 MaxVisibleEntries = 4;

    /* 여러 개를 얻었을 때 다음 줄이 나올 때까지의 간격 */
    UPROPERTY(EditDefaultsOnly, Category = "ItemAcquired", meta = (ClampMin = "0.01"))
    float ShowInterval = 0.2f;

    /* 획득 효과음 (원작 UIDT_Sound SD_RewardItem). 한꺼번에 여러 개를 얻어도 한 번만 낸다 */
    UPROPERTY(EditDefaultsOnly, Category = "ItemAcquired")
    TObjectPtr<USoundBase> AcquiredSound;

    /* AROPHUD::ItemAcquiredViewModelName과 같아야 한다 */
    UPROPERTY(EditDefaultsOnly, Category = "ItemAcquired")
    FName ViewModelName = TEXT("ItemAcquired");

private:
    UPROPERTY(Transient)
    TObjectPtr<UROPViewModelItemAcquired> ViewModel;

    UPROPERTY(Transient)
    TArray<FROPAcquiredItemInfo> PendingItems;

    FTimerHandle ShowIntervalHandle;
};