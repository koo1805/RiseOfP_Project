#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include <FieldNotificationId.h>
#include "ROPWidgetQuickSlot.generated.h"

class UROPViewModelQuickSlot;
class UROPViewModelQuickSlotBeltGroup;
class UROPWidgetQuickSlotItem;

/**
 * HUD 퀵슬롯 (원작 HUD/UIW_HUD_QuickSlot). 지금은 상·하단 벨트만 표시한다
 * 칸 이름 배열의 0번 = 메인 칸, 1번부터 = 작은 사각형 (벨트 PreviewItems 순서)
 * ViewModel은 전역 컬렉션에서 ViewModelName으로 찾는다 (AROPHUD가 위젯보다 먼저 등록)
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetQuickSlot : public UROPUserWidget
{
    GENERATED_BODY()

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

private:
    void BindViewModel();
    void UnbindViewModel();
    void HandleBeltFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);

    void RefreshBelt(const UROPViewModelQuickSlotBeltGroup* BeltGroup, const TArray<TObjectPtr<UROPWidgetQuickSlotItem>>& Slots);
    /* 선택된 벨트의 사용 버튼만 보인다 */
    void RefreshUseButtons();
    void CollectSlots(const TArray<FName>& Names, TArray<TObjectPtr<UROPWidgetQuickSlotItem>>& OutSlots) const;

protected:
    /* 전역 컬렉션에서 퀵슬롯 ViewModel을 찾을 때 쓰는 이름 (AROPHUD::QuickSlotViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "QuickSlot")
    FName ViewModelName = TEXT("QuickSlot");

    UPROPERTY(EditDefaultsOnly, Category = "QuickSlot")
    TArray<FName> UpperSlotNames = { TEXT("Belt1_0"), TEXT("Belt1_1"), TEXT("Belt1_2") };

    UPROPERTY(EditDefaultsOnly, Category = "QuickSlot")
    TArray<FName> LowerSlotNames = { TEXT("Belt2_0"), TEXT("Belt2_1"), TEXT("Belt2_2") };
    
    /* 사용 키 안내 (UIW_Btn_Key). 선택된 벨트 쪽만 보인다 */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Btn_Use_Up;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Btn_Use_Down;

    /* 쓰지 않는 칸 / 보조가방 (초기화 때 숨긴다) */
    UPROPERTY(EditDefaultsOnly, Category = "QuickSlot")
    TArray<FName> UnusedWidgetNames = { TEXT("Belt1_3"), TEXT("Belt1_4"), TEXT("Belt2_3"), TEXT("Belt2_4"), TEXT("Pouch") };

private:
    UPROPERTY(Transient)
    TArray<TObjectPtr<UROPWidgetQuickSlotItem>> UpperSlots;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UROPWidgetQuickSlotItem>> LowerSlots;

    UPROPERTY(Transient)
    TObjectPtr<UROPViewModelQuickSlot> ViewModel;
};