#pragma once

#include <CoreMinimal.h>
#include <MVVMViewModelBase.h>
#include <GameplayTagContainer.h>
#include "ROPViewModelCurrency.generated.h"

class UROPCurrencyManagerComponent;

/* 에르고가 실제로 늘거나 줄었을 때 (연결 직후 값을 채울 때는 오지 않는다) */
DECLARE_MULTICAST_DELEGATE_OneParam(FROPOnErgoDelta, int32 /*Delta*/);

/**
 * 로컬 플레이어의 재화 ViewModel (전역 컬렉션 "Currency", 수명은 AROPHUD와 같다)
 * PlayerState의 재화 컴포넌트를 구독해 값을 최신으로 유지한다
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPViewModelCurrency : public UMVVMViewModelBase
{
    GENERATED_BODY()

public:
    /* 같은 양을 연속으로 얻어도 매번 알려야 하므로 FieldNotify 대신 이벤트를 쓴다 */
    FROPOnErgoDelta OnErgoDelta;
    
public:
    /* 재화 컴포넌트를 구독하고 현재 값으로 채운다. nullptr이면 해제만 한다 */
    void BindCurrency(UROPCurrencyManagerComponent* InCurrencyManager);

    /* 구독을 해제하고 값을 0으로 되돌린다 */
    void UnbindCurrency();

    int32 GetErgo() const { return Ergo; }

private:
    void SetErgo(int32 NewValue);
    void HandleCurrencyChanged(const FGameplayTag& CurrencyTag, int32 NewAmount, int32 OldAmount);

private:
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, meta = (AllowPrivateAccess = "true"))
        int32 Ergo = 0;

    TWeakObjectPtr<UROPCurrencyManagerComponent> BoundCurrencyManager;
    FDelegateHandle CurrencyChangedHandle;
};