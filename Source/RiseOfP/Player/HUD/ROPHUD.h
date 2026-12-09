// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameFramework/HUD.h>
#include <AttributeSet.h>
#include <GameplayTagContainer.h>
#include "ROPHUD.generated.h"

class UROPWidgetGameHUD;
class UROPViewModelPlayerStatus;
class UROPViewModelInteraction;
class UROPInteractorComponent;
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

    UROPViewModelInteraction* GetInteractionViewModel() const { return InteractionViewModel; }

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

    /* 기절 몽타주가 끝나 자리 잡음(State.Downed.Settled) 태그 변경 → 셀프 소생 안내 갱신 */
    void OnDownedSettledTagChanged(const FGameplayTag Tag, int32 NewCount);

    /* 기절·사망 태그 변경 → HUD 구역 숨김·표시 */
    void OnDownedOrDeadTagChanged(const FGameplayTag Tag, int32 NewCount);

    /* 지금 ASC가 기절·사망이면 HUD 구역을 숨기고 아니면 보인다 */
    void RefreshHUDHidden();
#pragma endregion

#pragma region [Interaction]
private:
    /* 컨트롤러가 조종하는 폰이 바뀜 (클라이언트는 Pawn 복제 시점) → 상호작용자 캡슐 구독을 다시 연결 */
    UFUNCTION()
    void OnPossessedPawnChanged(APawn* OldPawn, APawn* NewPawn);

    void BindInteractor(APawn* Pawn);
    void UnbindInteractor();

    /* 상호작용 대상이 바뀜 → 뷰모델 갱신 */
    UFUNCTION()
    void OnInteractionTargetChanged(AActor* OldTarget, AActor* NewTarget);

    void RefreshInteractionViewModel();

#pragma endregion

protected:
    /* 메인 HUD 위젯 클래스 */
    UPROPERTY(EditDefaultsOnly, Category = "UI")
    TSubclassOf<UROPWidgetGameHUD> MainHUDWidgetClass;

    /* 위젯이 전역 컬렉션(Global Viewmodel Collection)에서 플레이어 상태 뷰모델을 찾을 때 쓰는 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "UI|ViewModel")
    FName PlayerStatusViewModelName = TEXT("PlayerStatus");

    /* 위젯이 전역 컬렉션에서 상호작용 안내 뷰모델을 찾을 때 쓰는 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "UI|ViewModel")
    FName InteractionViewModelName = TEXT("Interaction");

    /**
     * 상호작용 종류(대상이 돌려주는 이벤트 태그)별 안내 문구.
     * {Name} 자리에 대상의 표시 이름(IROPInteractableInterface::GetInteractionDisplayName)이 들어간다. 예 : "{Name}와(과) 대화"
     * 문구는 String Table /Game/UI/StringTable/ST_Interaction 항목을 참조한다(FText 옆 깃발 → Referenced String Table).
     * 표에 없는 태그는 빈 문구로 표시하고 경고 로그를 남긴다.
     */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Interaction")
    TMap<FGameplayTag, FText> InteractionTexts;

    /* 상호작용 안내 문구에 씌우는 리치 텍스트 형식 ({0} = 위 표의 문구, 스타일 이름은 UIDT_TextStyle 행) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Interaction")
    FText InteractionTextFormat = FText::FromString(TEXT("<Info_M>{0}</>"));

    /**
     * 상호작용 키 아이콘 태그 형식 ({0} = 키 이름). 키를 못 찾으면 붙이지 않는다.
     * 키 = 입력 컴포넌트에서 Input.Ability.Interact에 지금 매핑된 키보드·마우스 키 (UROPInputComponent::FindMappedKey).
     * 원작 UIDT_TextImage 행 이름 = 언리얼 키 이름 (예 : E, LeftMouseButton)
     */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Interaction")
    FText InteractionKeyIconFormat = FText::FromString(TEXT("<img id=\"{0}\"/> "));

    /**
     * 셀프 소생 안내 문구 (기절 몽타주가 끝나 State.Downed.Settled가 붙어 있는 동안 상호작용 안내 대신 표시).
     * 키 아이콘은 Input.Ability.SelfRevive에 매핑된 키. String Table ST_Interaction 항목 Interact.SelfRevive를 참조한다
     */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Interaction")
    FText SelfReviveText;

private:
    UPROPERTY()
    TObjectPtr<UROPWidgetGameHUD> MainHUDWidget;

    UPROPERTY()
    TObjectPtr<UROPViewModelPlayerStatus> PlayerStatusViewModel;

    UPROPERTY()
    TObjectPtr<UROPViewModelInteraction> InteractionViewModel;

    /* 구독 중인 상호작용자 캡슐 */
    TWeakObjectPtr<UROPInteractorComponent> BoundInteractor;

    /* 구독 중인 ASC */
    TWeakObjectPtr<UAbilitySystemComponent> BoundASC;

    /* 구독한 속성과 핸들 */
    TArray<TPair<FGameplayAttribute, FDelegateHandle>> AttributeChangeHandles;

    /* 컨트롤러 PlayerState 변경 이벤트 핸들 */
    FDelegateHandle PlayerStateChangedHandle;

    /* State.Downed.Settled 태그 이벤트 핸들 */
    FDelegateHandle DownedSettledTagHandle;

    /* State.Downed / State.Dead 태그 이벤트 핸들 */
    FDelegateHandle DownedTagHandle;
    FDelegateHandle DeadTagHandle;
};
