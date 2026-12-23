#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include <FieldNotificationId.h>
#include "ROPWidgetProfileErgo.generated.h"

class UTextBlock;
class UROPViewModelCurrency;

/**
 * 보유 에르고 표시 (원작 Common/UIW_ProfileItem_Ergo). HUD, 인벤토리, 장비 창이 같이 쓴다
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetProfileErgo : public UROPUserWidget
{
    GENERATED_BODY()

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
    void BindViewModel();
    void UnbindViewModel();
    void HandleErgoChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);
    void RefreshErgo();
    void HandleErgoDelta(int32 Delta);
    void UpdateChange();
    void HideChange();
    double GetNow() const;

protected:
    /* 보유 에르고 */
    UPROPERTY(meta = (BindWidgetOptional))
        TObjectPtr<UTextBlock> Text_Value;
    
    /* 증감량 (예 : +700) */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Change;

    /* 원작 UIDT_Color의 CL_Positive, CL_Negative */
    UPROPERTY(EditDefaultsOnly, Category = "Currency|Change")
    FLinearColor PositiveColor = FLinearColor(FColor(32, 164, 169));

    UPROPERTY(EditDefaultsOnly, Category = "Currency|Change")
    FLinearColor NegativeColor = FLinearColor(FColor(220, 124, 74));

    /* 나타나면서 이동하는 거리. 시작 위치는 Text_Value와 겹친다 */
    UPROPERTY(EditDefaultsOnly, Category = "Currency|Change")
    FVector2D ChangeOffset = FVector2D(0.0, 30.0);

    UPROPERTY(EditDefaultsOnly, Category = "Currency|Change", meta = (ClampMin = "0.01"))
    float ChangeShowTime = 0.25f;

    UPROPERTY(EditDefaultsOnly, Category = "Currency|Change", meta = (ClampMin = "0.0"))
    float ChangeHoldTime = 1.5f;

    UPROPERTY(EditDefaultsOnly, Category = "Currency|Change", meta = (ClampMin = "0.01"))
    float ChangeHideTime = 0.4f;

    /* AROPHUD::CurrencyViewModelName과 같아야 한다 */
    UPROPERTY(EditDefaultsOnly, Category = "Currency")
    FName ViewModelName = TEXT("Currency");

    /* 아직 쓰지 않는 원작 부품 (떨어뜨린 에르고, 레벨업 가능, 황금 열매). 초기화 때 숨긴다 */
    UPROPERTY(EditDefaultsOnly, Category = "Currency")
        TArray<FName> UnusedWidgetNames = {
        TEXT("Group_DropValue"),
        TEXT("Group_LevelupPossible"),
        TEXT("Group_AvailableLevel"),
        TEXT("Btn_GoldenTree")
    };

private:
    UPROPERTY(Transient)
    TObjectPtr<UROPViewModelCurrency> ViewModel;
    
    /* 표시 중인 증감량. 0이면 표시하지 않는 상태 */
    int64 ShownChange = 0;
    double ChangeStartTime = 0.0;
};