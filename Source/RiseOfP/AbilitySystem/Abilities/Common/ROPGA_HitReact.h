// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Abilities/ROPGameplayAbility.h>
#include <Character/Defines/ROPHitEnums.h>
#include <GlobalDefines/ROPGlobalEnums.h>
#include "ROPGA_HitReact.generated.h"

// 전방 선언
class UAnimMontage;
class UAbilityTask_PlayMontageAndWait;

struct FROPHitResult;
struct FROPSkillHitRow;

// 피격 리액션 판정 결과 (서버)
UENUM()
enum class EROPHitReactDecision : uint8
{
    Montage,        // 피격 몽타주 재생
    Blocked,        // 사망 / 기절 / ASC 없음
    NoMotion,       // 히트 모션 None · DisableMotion · Wire
    Endure,         // 히트 모션 Endure (움찔만, 4-5)
    SuperArmor,     // State.SuperArmor (히트 데이터 bIgnoreSuperArmor 아님)
    Immune,         // 모션 종류별 면역 State.Immune.HitAction.*
    ToughHeld,      // 강인도가 남음
    ToughImmune,    // State.Immune.Tough (강인도 안 깎임 -> 깨지지 않음)
    NoMontage,      // 맞는 몽타주 없음
};

/*  피격 리액션 Ability (플레이어·몬스터 공통)
    
    데미지가 확정되면 서버가 맞은 캐릭터에 Event.Character.Hit를 보내고, 이 Ability가 발동
    - 몬스터 > 플레이어 : 방어 유예 컴포넌트가 Hit로 확정할 때 (UROPPendingHitComponent)
    - 플레이어 > 몬스터 : 콤보 Ability가 데미지를 바로 적용할 때 (UROPGA_ComboAttackBase)

    이벤트 데이터는 작게 : EventMagnitude 하나에 피격 모션(히트 데이터 HitMotionType)과 피격 방향(HitDirection)을 담음
    서버가 발동하고 조작 중인 클라이언트도 실행한다(ServerInitiated) > 이벤트 데이터가 양쪽에 같이 감
    
    사망(State.Dead)/기절(State.Downed) 중에는 발동하지 않음
    쓰러지는 히트는 데미지 적용 때 기절/사망 Ability가 먼저 발동하므로 리액션 없이 넘어감

    몽타주 : 액션 그룹 동작 이름 Hit_F / KnockBack_Weak_L / Down_Drag_B 등 (플레이어는 캐릭터 BP의 CommonMontages, 몬스터는 액션 그룹)
    다시 맞으면 새 피격으로 다시 시작한다 (bRetriggerInstancedAbility)

    몽타주를 틀지는 서버의 ResolveHitReact가 정함 (슈퍼아머·면역·정면 L/R) > 이 어빌리티는 받은 모션/방향의 몽타주를 재생
 */
UCLASS()
class RISEOFP_API UROPGA_HitReact : public UROPGameplayAbility
{
	GENERATED_BODY()
	
public:
    UROPGA_HitReact();

public:
    virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

private:
    // 피격 리액션 판정 (서버) : 몽타주를 틀지 정하고, 틀면 보낼 모션/방향을 준다.
    // 순서 : 사망·기절 -> 모션(None·DisableMotion·Wire / Endure) -> 슈퍼아머 -> 모션 종류별 면역 -> 강인도 -> 몽타주 찾기
    // 정면인데 F 몽타주가 없으면 HitDirectionLocal.Y 부호로 Right(+, 0 포함) / Left
    static EROPHitReactDecision ResolveHitReact(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow, EROPHitMotionType& OutHitMotion, ELOPDirection& OutHitDirection);

    // 강인도 깎는 양 (임시 계산식 : 히트 ToughDamageRatio x 공격자 강인도 공격력) > 팀 결정 후 이 함수만 바꾼다
    static float CalculateToughDamage(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow);

    // 강인도 피해 적용 (서버, 메타 Attribute IncomingTough) > 깨지면 true
    static bool ApplyToughDamage(UAbilitySystemComponent* TargetASC, float ToughDamage);

    // 캐릭터의 액션 그룹에서 피격 몽타주 찾기 (서버 판정/어빌리티 공용) > 찾은 동작 이름은 OutActionName, 없으면 nullptr
    // 순서 : 모션 4방향 -> 모션 앞/뒤 -> (넉백 계열) 약한 넉백 -> 기본 피격 Hit
    static UAnimMontage* FindHitReactMontage(const AActor* Character, EROPHitMotionType HitMotion, ELOPDirection HitDirection, FName& OutActionName);

    // 피격 움찔 Cue 실행 (서버) : 맞은 캐릭터 ASC -> 모든 클라이언트 | State.Immune.EndureAnim이면 안 함
    static void ExecuteHitAdditiveCue(const FROPHitResult& HitResult);

    // 몽타주 끝 / 블렌드 아웃 / 끊김 -> Ability 종료
    UFUNCTION()
    void OnHitReactMontageEnded();

public:
    // 피격 이벤트 보내기 (서버) : 데미지를 적용한 뒤 부름 -> 움찔 Cue는 맞을 때마다(사망/기절/몽타주 없는 모션 제외), 피격 몽타주 이벤트는 판정이 Montage일 때만 보냄
    static void SendHitReactEvent(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow);

    // EventMagnitude <-> 피격 모션/방향 (모션 x 4 + 방향)
    static float PackHitReact(EROPHitMotionType HitMotion, ELOPDirection HitDirection);
    static void UnpackHitReact(float Magnitude, EROPHitMotionType& OutHitMotion, ELOPDirection& OutHitDirection);
};
