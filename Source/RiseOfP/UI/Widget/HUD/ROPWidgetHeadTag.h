// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include <GameplayEffectTypes.h>
#include "ROPWidgetHeadTag.generated.h"

class UAbilitySystemComponent;
class UTextBlock;
class USizeBox;
class UWidgetAnimation;

/**
 * 머리 위 체력바 위젯 베이스 클래스 (원작 LHeadTagWidget에 해당)
 *
 * 원작 위젯 블루프린트 UIW_HeadTag의 부모로 쓴다. 이 위젯은 표시만 맡고,
 * 언제 보일지·어디에 그릴지는 위젯 컴포넌트(UROPHeadTagComponent)가 정한다.
 *
 * 주인 액터의 ASC를 받아 Health / MaxHealth 변경을 직접 구독한다
 * (액터마다 하나씩 생기는 위젯이라 HUD처럼 전역 뷰모델을 쓰지 않는다).
 *
 * 연결되는 위젯 (이름이 같으면 자동 연결, 없어도 됨)
 *   - SizeBox     : 원작 128×128 상자. 원작은 HUD 캔버스에 옮겨 그려서 좌상단 기준 배치라,
 *                   위젯 컴포넌트 가운데에 오도록 NativeConstruct에서 가운데 기준으로 바꾼다
 *   - Gauge       : 게이지 위젯 (UIW_HUD_Gauge). 그 안의 "HP" 이미지 폭으로 비율을 그린다
 *   - Text_Damage : 로컬 플레이어가 준 피해 합계 (AddDealtDamage, DamageShowTime 동안 표시)
 * 연결되는 애니메이션 (위젯 BP에서 정의, 없어도 됨)
 *   - Ani_Show / Ani_Hide : 나타남 · 사라짐. 서로 거꾸로 된 모양으로 만든다 (도중에 바뀌면 그 비율에서 이어 감)
 *   - Ani_Damage : 피해 숫자가 갱신될 때마다 처음부터 재생
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetHeadTag : public UROPUserWidget
{
    GENERATED_BODY()

public:
    /* 이 위젯을 띄운 캐릭터 (컴포넌트 주인) */
    void SetHeadTagOwner(AActor* InOwner);

    /* 체력을 읽어 올 ASC 지정 (nullptr이면 구독 해제) */
    void SetAbilitySystem(UAbilitySystemComponent* InAbilitySystem);

    /* 보이기 / 숨기기 (위젯 Visibility. 컴포넌트는 늘 화면에 있다) */
    void SetHeadTagShown(bool bInShown);

    /**
     * 로컬 플레이어가 준 피해를 피해 숫자에 더한다 (원작 PrevDamage 합산).
     * 숫자가 떠 있는 동안(DamageShowTime) 또 오면 더하고, 사라진 뒤면 새로 시작한다.
     */
    void AddDealtDamage(float Damage);

protected:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

    /* 피해 숫자 표시 시간이 지나면 숨김 (위젯이 보이는 동안만 불린다) */
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

    /* Ani_Hide가 끝나면 Collapsed */
    virtual void OnAnimationFinished_Implementation(const UWidgetAnimation* Animation) override;

    /**
     * 주인 정보(이름 등)를 다시 채운다. 자식 위젯이 재정의 (기본 없음).
     * 주인·ASC가 바뀔 때와 보이게 될 때 불린다 (플레이어는 PlayerState가 늦게 복제되므로 여러 번 불릴 수 있다)
     */
    virtual void RefreshOwnerInfo() {}

    AActor* GetHeadTagOwner() const { return HeadTagOwner.Get(); }

private:
    void HandleHealthChanged(const FOnAttributeChangeData& Data);
    /* 기억한 ASC의 Health / MaxHealth 변경 구독 (이미 걸려 있으면 그대로) */
    void BindAttributeDelegates();
    void UnbindAttributeDelegates();

    /* 지금 체력 비율로 게이지를 다시 그린다 */
    void RefreshGauge();

    /* 피해 숫자 표시 시간이 지났으면 숨기고 합계를 비운다 */
    void ExpireDamageText();

protected:
    /* 원작 128×128 상자 */
    UPROPERTY(BlueprintReadOnly, Category = "HeadTag", meta = (BindWidgetOptional))
    TObjectPtr<USizeBox> SizeBox;

    /* 게이지 위젯 (UIW_HUD_Gauge) */
    UPROPERTY(BlueprintReadOnly, Category = "HeadTag", meta = (BindWidgetOptional))
    TObjectPtr<UUserWidget> Gauge;

    /* 피해 숫자 */
    UPROPERTY(BlueprintReadOnly, Category = "HeadTag", meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Damage;

    /* 게이지 전체 폭 (원작 UIW_HeadTag의 Gauge.InitSize = 128) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HeadTag")
    float GaugeWidth = 128.f;

    /* 게이지 채움 색 (원작은 실행 중 SetGaugeColor로 넣음, 값 없음 → 플레이어 체력바 색과 같게 둠) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HeadTag")
    FLinearColor FillColor = FLinearColor(0.223f, 0.027f, 0.027f, 1.f);

    /* 피해 숫자 표시 시간 (원작 UIDT_Time Show_Damage = 3초) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HeadTag")
    float DamageShowTime = 3.f;

    /* 피해 숫자가 갱신될 때마다 재생하는 연출 (위젯 BP에서 정의, 없어도 됨) */
    UPROPERTY(Transient, BlueprintReadOnly, Category = "HeadTag", meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_Damage;

    /* 나타나는 연출 (위젯 BP에서 정의, 없으면 바로 보임) */
    UPROPERTY(Transient, BlueprintReadOnly, Category = "HeadTag", meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_Show;

    /* 사라지는 연출 (위젯 BP에서 정의, 끝나면 Collapsed. 없으면 바로 숨김) */
    UPROPERTY(Transient, BlueprintReadOnly, Category = "HeadTag", meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_Hide;

private:
    TWeakObjectPtr<AActor> HeadTagOwner;
    TWeakObjectPtr<UAbilitySystemComponent> AbilitySystem;
    FDelegateHandle HealthChangedHandle;
    FDelegateHandle MaxHealthChangedHandle;
    FDelegateHandle HealthRegainChangedHandle;

    /* 보이는 중인지 (원작 UIW_HeadTag 기본값 = 숨김) */
    bool bShown = false;

    /* 지금 떠 있는 피해 숫자 합계 */
    float AccumulatedDamage = 0.f;

    /* 이 시각(월드 시간)까지 피해 숫자 표시 */
    double DamageShowUntil = -1.0;
};
