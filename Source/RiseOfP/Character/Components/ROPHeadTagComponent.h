// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Components/WidgetComponent.h>
#include <GameplayEffectTypes.h>
#include <GameplayTagContainer.h>
#include <Character/Defines/ROPCharacterEnums.h>
#include "ROPHeadTagComponent.generated.h"

class UAbilitySystemComponent;

/**
 * 머리 위 체력바 (원작 LNPCCharacterBP의 HeadTagComponent / LHeadTagComponent에 해당)
 *
 * 화면 공간 위젯 컴포넌트. 띄울 위젯은 Widget Class(UROPWidgetHeadTag 자식, 원작 UIW_HeadTag)로 지정한다.
 * 위치 : 메시 소켓 TargetSocketName(원작 HeadTagTargetBone = LockOn_Base) + 월드 위쪽 OffsetHeight
 *        (원작 HeadTagOffsetHeight, 기본 70, 몬스터 BP마다 다름). 소켓이 없으면 캡슐 중심 + 절반 높이 × 0.4 기준.
 *
 * 컴포넌트는 늘 화면에 두고 보이고 숨기는 것은 위젯(UROPWidgetHeadTag::SetHeadTagShown)이 한다
 * (컴포넌트를 숨기면 Slate 트리가 버려졌다 다시 만들어져 사라지는 연출을 못 한다).
 *
 * 보이는 규칙 (각 머신이 스스로 판단, 복제 없음)
 *   - 평소 숨김
 *   - 체력이 줄면(누가 때렸든) ShowTimeAfterDamage초 동안 표시, 또 줄면 다시 그 시간으로 연장
 *   - 이 머신의 로컬 플레이어가 잠근 대상이면 잠금 동안 계속 표시 (원작 StartLockOn / FinishLockOn)
 *   - State.Dead가 붙으면 숨김
 *   - 로컬 HUD가 숨겨져 있으면(기절·사망, 메뉴 등) 숨김 (원작 CheckHUD)
 *   - SetDisplayRules로 항상 표시 / 내 캐릭터 숨김 / 거리 제한을 켤 수 있다 (플레이어 이름표)
 * 데디케이티드 서버에서는 위젯을 만들지 않고 아무 일도 하지 않는다.
 * 시험용 : 콘솔 ROP.Debug.HeadTagAlwaysShow 1 = 항상 표시
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class RISEOFP_API UROPHeadTagComponent : public UWidgetComponent
{
    GENERATED_BODY()

public:
    UROPHeadTagComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

public:
    /* 이 머신의 로컬 플레이어가 이 캐릭터를 잠갔는지 (잠근 플레이어 머신에서만 불림). 잠금 동안 계속 표시 */
    void SetLockedOn(bool bInLockedOn);

    /* 이 머신의 로컬 플레이어가 준 피해 (서버가 가해자에게만 보냄). 위젯의 피해 숫자에 더한다 */
    void AddDealtDamage(float Damage);

    /**
     * 표시 규칙 설정 (생성자에서). 플레이어 이름표 = (true, true, 4000)
     *   bInAlwaysShow               : 피해·잠금과 상관없이 항상 표시
     *   bInHideWhenLocallyControlled : 이 머신이 조종하는 캐릭터면 숨김
     *   InMaxShowDistance           : 로컬 카메라에서 이보다 멀면 숨김 (0 = 제한 없음)
     */
    void SetDisplayRules(bool bInAlwaysShow, bool bInHideWhenLocallyControlled, float InMaxShowDistance);

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
    virtual void InitWidget() override;

private:
    /* 주인 액터의 ASC를 찾아 구독 (아직 없으면 false, Tick에서 다시 시도) */
    bool TryBindAbilitySystem();
    void UnbindAbilitySystem();

    void HandleHealthChanged(const FOnAttributeChangeData& Data);
    void HandleDeadTagChanged(const FGameplayTag Tag, int32 NewCount);

    /* 위젯에 주인 액터·ASC 넘기기 */
    void PassAbilitySystemToWidget();

    /* 주인이 이 머신에서 조종하는 캐릭터인지 / 로컬 카메라에서 너무 먼지 */
    bool IsOwnerLocallyControlled() const;
    bool IsTooFarFromLocalView() const;

    /* 로컬 플레이어 HUD가 숨겨져 있는지 (HUD를 아직 못 찾았으면 false) */
    bool IsLocalHUDHidden();

    /* 플래그 켜기 / 끄기 */
    void SetFlag(EROPHeadTagFlags Flag, bool bEnable);

    /* 보일지 다시 판단해 바뀌었으면 위젯에 알림 */
    void RefreshVisibility();

    /* 그릴 위치 (소켓 + 위쪽 오프셋) */
    FVector ComputeHeadTagLocation() const;

private:
    /* 이 캐릭터에 머리 위 바를 쓸지 (원작 NPCInfo _hp_ui_type이 E_FLOATING이 아닌 보스 등은 끈다) */
    UPROPERTY(EditAnywhere, Category = "HeadTag")
    bool bHeadTagEnabled = true;

    /* 기준 소켓 (원작 HeadTagTargetBone) */
    UPROPERTY(EditAnywhere, Category = "HeadTag")
    FName TargetSocketName = TEXT("LockOn_Base");

    /* 기준 소켓에서 월드 위쪽으로 올리는 높이 cm (원작 HeadTagOffsetHeight) */
    UPROPERTY(EditAnywhere, Category = "HeadTag")
    float OffsetHeight = 70.f;

    /* 체력이 줄어든 뒤 보이는 시간 (원작 UIDT_Time Show_Damage = 3초) */
    UPROPERTY(EditAnywhere, Category = "HeadTag")
    float ShowTimeAfterDamage = 3.f;

    /* 항상 표시 (플레이어 이름표, 원작 조력자 E_ALWAYS) */
    UPROPERTY(EditAnywhere, Category = "HeadTag")
    bool bAlwaysShow = false;

    /* 이 머신이 조종하는 캐릭터면 숨김 (내 머리 위에는 안 띄움) */
    UPROPERTY(EditAnywhere, Category = "HeadTag")
    bool bHideWhenLocallyControlled = false;

    /* 로컬 카메라에서 이 거리(cm)보다 멀면 숨김. 0 = 제한 없음 */
    UPROPERTY(EditAnywhere, Category = "HeadTag")
    float MaxShowDistance = 0.f;

private:
    TWeakObjectPtr<UAbilitySystemComponent> AbilitySystem;
    FDelegateHandle HealthChangedHandle;
    FDelegateHandle DeadTagHandle;

    /* 이 시각(월드 시간)까지 표시 */
    double ShowUntilTime = -1.0;

    /* 보일 이유 · 숨길 이유 · 표시 상태 */
    EROPHeadTagFlags Flags = EROPHeadTagFlags::Unbound;

    /* 로컬 플레이어 HUD (숨김 상태를 읽는다) */
    TWeakObjectPtr<class AROPHUD> LocalHUD;
};
