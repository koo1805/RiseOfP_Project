// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameFramework/HUD.h>
#include <AttributeSet.h>
#include "ROPHUD.generated.h"

class UROPWidgetGameHUD;
class UROPViewModelPlayerStatus;
class UAbilitySystemComponent;
class APlayerState;
struct FOnAttributeChangeData;

/**
 * 게임 플레이 HUD. 로컬 플레이어 화면에 메인 HUD 위젯을 띄운다(AHUD는 로컬 플레이어 컨트롤러에만 생기므로 데디케이티드 서버에는 없다).
 * 뷰모델을 만들어 MVVM 전역 컬렉션에 등록하고, 컨트롤러의 PlayerState 변경 이벤트를 받아 PlayerState ASC의 속성 값을 뷰모델에 넣는다.
 */
UCLASS()
class RISEOFP_API AROPHUD : public AHUD
{
	GENERATED_BODY()

public:
    AROPHUD();

    UROPWidgetGameHUD* GetMainHUDWidget() const { return MainHUDWidget; }

    UROPViewModelPlayerStatus* GetPlayerStatusViewModel() const { return PlayerStatusViewModel; }

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

#pragma region [ViewModel]
private:
    /* 뷰모델 생성 + 전역 컬렉션 등록 (위젯 생성보다 먼저: 위젯이 생성될 때 컬렉션에서 찾는다) */
    void CreateViewModels();

    /* 전역 컬렉션에서 제거 */
    void ReleaseViewModels();
#pragma endregion

#pragma region [PlayerState Binding]
private:
    /* 컨트롤러 PlayerState 변경 이벤트 (Current가 nullptr이면 해제) */
    void OnPlayerStateChanged(APlayerState* PrevState, APlayerState* CurrentState);

    /* PlayerState의 ASC 속성 변경을 구독하고 현재 값으로 한 번 채운다 */
    void BindAbilitySystem(UAbilitySystemComponent* ASC);

    /* 구독 해제 */
    void UnbindAbilitySystem();

    void OnHealthChanged(const FOnAttributeChangeData& Data);
    void OnMaxHealthChanged(const FOnAttributeChangeData& Data);
    void OnStaminaChanged(const FOnAttributeChangeData& Data);
    void OnMaxStaminaChanged(const FOnAttributeChangeData& Data);
#pragma endregion

protected:
    /* 메인 HUD 위젯 클래스 */
    UPROPERTY(EditDefaultsOnly, Category = "UI")
    TSubclassOf<UROPWidgetGameHUD> MainHUDWidgetClass;

    /* 위젯이 전역 컬렉션(Global Viewmodel Collection)에서 플레이어 상태 뷰모델을 찾을 때 쓰는 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "UI|ViewModel")
    FName PlayerStatusViewModelName = TEXT("PlayerStatus");

private:
    UPROPERTY()
    TObjectPtr<UROPWidgetGameHUD> MainHUDWidget;

    UPROPERTY()
    TObjectPtr<UROPViewModelPlayerStatus> PlayerStatusViewModel;

    /* 구독 중인 ASC */
    TWeakObjectPtr<UAbilitySystemComponent> BoundASC;

    /* 구독한 속성과 핸들 */
    TArray<TPair<FGameplayAttribute, FDelegateHandle>> AttributeChangeHandles;

    /* 컨트롤러 PlayerState 변경 이벤트 핸들 */
    FDelegateHandle PlayerStateChangedHandle;
};
