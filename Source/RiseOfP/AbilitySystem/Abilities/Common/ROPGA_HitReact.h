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
class UROPAbilityTask_TrackInputWindow;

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
    Falling,        // 낙하 중 (State.Reaction.Falling) : 움찔만, 강인도도 안 깎음
    Lying,          // 다운으로 누워 있는 중 (State.Reaction.Down)에 다운이 아닌 히트 : 움찔만, 강인도도 안 깎음
    ToughHeld,      // 강인도가 남음
    ToughImmune,    // State.Immune.Tough (강인도 안 깎임 -> 깨지지 않음)
    NoMontage,      // 맞는 몽타주 없음
};

// 다운 단계 : 넘어짐(Down_Drag/Stamp/Away/Up) -> 누워 있기(Down_Lying, 반복) -> 일어나기(Down_Getup)
enum class EROPDownStage : uint8
{
    None,
    Intro,
    Lying,
    Getup,
};

/*  피격 리액션 Ability (플레이어·몬스터 공통)
    
    데미지가 확정되면 서버가 맞은 캐릭터에 Event.Character.Hit를 보내고, 이 Ability가 발동
    - 몬스터 > 플레이어 : 방어 유예 컴포넌트가 Hit로 확정할 때 (UROPPendingHitComponent)
    - 플레이어 > 몬스터 : 콤보 Ability가 데미지를 바로 적용할 때 (UROPGA_ComboAttackBase)

    이벤트 데이터는 작게 : ContextHandle(FROPGameplayEffectContext)에 피격 모션(히트 데이터 HitMotionType)과 피격 방향(HitDirection)을 담음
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
    virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

    // 피격 몽타주의 입력 구간인지 확인하는 함수 (회피 캔슬 구간 InputWindow.Apply.Dodge, 이동 허용 InputWindow.Allow.Move 등)
    virtual bool IsInputWindowOpen(const FGameplayTag& WindowTag) const override;

    // 이동 허용 구간(일어나기 1.5초~)의 이동 입력으로 끝낸다 : 정상 종료와 같이 클라이언트는 서버에 알리지 않음
    virtual void EndByMoveInput() override;

private:
    // 피격 리액션 판정 (서버) : 몽타주를 틀지 정하고, 틀면 보낼 모션/방향을 준다.
    // 순서 : 사망·기절 -> 모션(None·DisableMotion·Wire / Endure) -> 슈퍼아머 -> 모션 종류별 면역 -> 낙하 -> 강인도 -> 몽타주 찾기
    // 정면인데 F 몽타주가 없으면 HitDirectionLocal.Y 부호로 Right(+, 0 포함) / Left
    static EROPHitReactDecision ResolveHitReact(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow, EROPHitMotionType& OutHitMotion, ELOPDirection& OutHitDirection);

    // 강인도 깎는 양 (임시 계산식 : 히트 ToughDamageRatio x 공격자 강인도 공격력) > 팀 결정 후 이 함수만 바꾼다
    static float CalculateToughDamage(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow);

    // 강인도 피해 적용 > 깨지면 true
    static bool ApplyToughDamage(UAbilitySystemComponent* TargetASC, float ToughDamage);

    // 캐릭터의 액션 그룹에서 피격 몽타주 찾기 (서버 판정/어빌리티 공용) > 찾은 동작 이름은 OutActionName, 없으면 nullptr
    // 순서 : 모션 4방향 -> 모션 앞/뒤 -> (넉백 계열) 약한 넉백 -> 기본 피격 Hit
    static UAnimMontage* FindHitReactMontage(const AActor* Character, EROPHitMotionType HitMotion, ELOPDirection HitDirection, FName& OutActionName);

    // 피격 Cue 실행 (서버) : 맞은 캐릭터 ASC -> 모든 클라이언트. 큐 하나에 피격 FX와 움찔을 같이 싣는다
    // - 피격 FX : 리액션 판정과 무관하게 맞을 때마다 (히트 데이터의 bIgnoreHitFx면 안 함)
    // - 움찔   : bPlayAdditive일 때만 (State.Immune.EndureAnim이면 안 함)
    // 둘 다 아니면 보내지 않는다
    static void ExecuteHitCue(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow, bool bPlayAdditive);

    // 가드 구간(InputWindow.Apply.Guard)에서 가드 입력(State.Guard.InputPress)이 있으면 끝낸다
    // 가드는 이동 컴포넌트 상태라 반응 중엔 켜지지 않음 -> 이 어빌리티가 끝나 State.Reaction.Hit이 떨어지면 바로 가드
    void OnInputWindowOpened(const FGameplayTag& WindowTag);
    void OnGuardInputTagChanged(const FGameplayTag Tag, int32 NewCount);
    void TryEndByGuardInput();

    // 피격 동작 시작 : 가드 유지, 몽타주 재생, 입력 구간·다운 단계 준비 (ActivateAbility에서 고른 몽타주)
    void StartHitReact();

    // 서버 : 줄에 끌려 날아가는(리전암 퍼펫 스트링) 원격 플레이어가 맞았으면 바로 멈추지 않고 기다림 > 기다리면 true
    // 클라이언트가 피격을 시작한 이동(Reaction 입력 플래그가 처음 실린 이동)에서 같이 시작해야 멈춘 자리가 맞음
    // 신호가 안 오면 WireFlyHitMaxWaitTime 뒤에 시작 (날아가기는 길어야 약 0.4초)
    bool WaitForWireFlyStop();
    void OnServerReactionInputStarted();
    UFUNCTION()
    void OnWireFlyWaitTimeout();
    void UnbindServerReactionInput();

    // 정상 종료 -> 서버만 클라이언트에 알림 (클라이언트는 자기 몽타주에서 스스로 끝냄)
    void EndHitReactNormally();

    // 다운 단계 준비 : 다운 모션이고 넘어짐 몽타주가 Down_ 이며 누워 있기/일어나기 몽타주가 있으면 true
    bool SetupDownStages(EROPHitMotionType HitMotion, const FName& IntroActionName);

    // 다운 태그(State.Reaction.Down) 붙이기/떼기 (서버·조작 중인 클라이언트 각자 루즈 태그)
    void SetDownTag(bool bAdd);

    // 전용 경직 중 면역 태그(State.SuperArmor, State.Immune.Tough) 붙이기/떼기 : 경직 중에 또 깨져 처음부터 다시 시작하지 않게 (원작과 같음)
    void SetSpecialToughTags(bool bAdd);

    // 가드 피격 상태 시작/끝 : 이동 정지(서버/클라이언트 각자) + 가드 구간 유지(서버만, 가드 브레이크 제외)
    void BeginGuardReact(EROPHitMotionType HitMotion);
    void EndGuardReact();

    // 가드 피격 시간이 끝남 -> 종료 (가드 키를 누르고 있으면 가드로 이어짐)
    UFUNCTION()
    void OnGuardReactTimeEnded();

    // 몽타주 끝 / 블렌드 아웃 / 끊김 -> Ability 종료
    UFUNCTION()
    void OnHitReactMontageEnded();

    // 넘어짐 몽타주가 블렌드 아웃을 시작함 -> 누워 있기
    UFUNCTION()
    void OnDownIntroFinished();

    // 넘어짐 / 누워 있기 몽타주가 밖에서 끊김(사망 등) -> 종료. 다음 단계로 넘어가며 끊긴 것은 무시
    UFUNCTION()
    void OnDownIntroInterrupted();

    UFUNCTION()
    void OnDownLyingInterrupted();

    // 누워 있는 시간이 끝남 -> 일어나기
    UFUNCTION()
    void StartDownGetup();

public:
    // 피격 이벤트 보내기 (서버) : 데미지를 적용한 뒤 부름 -> 움찔 Cue는 맞을 때마다(사망/기절/몽타주 없는 모션 제외), 피격 몽타주 이벤트는 판정이 Montage일 때만 보냄
    static void SendHitReactEvent(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow);

    // 가드 피격 이벤트 보내기 (서버) : 가드로 확정된 뒤 부름 -> 강인도/슈퍼아머 판정 없이 가드 피격 / 가드 브레이크 몽타주
    static void SendGuardReactEvent(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow, bool bGuardBroken, bool bPerfectGuard = false);

    // 튕김 이벤트 보내기 (서버) : 플레이어가 무기보다 단단한 부위를 때렸으면 공격자에게 튕김 몽타주
    static void SendRepulseEvent(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow);

    // 벽 튕김 이벤트 보내기 (서버) : 무기가 벽·물체에 닿았으면 공격자에게 벽 튕김 몽타주
    static void SendObjectRepulseEvent(AActor* Attacker, const AActor* HitObject);

    // EventMagnitude <-> 피격 모션/방향/시간 (모션 x 4 + 방향 + 128 x 밀리초), 시간은 가드 피격만 사용
    //static float PackHitReact(EROPHitMotionType HitMotion, ELOPDirection HitDirection, float Duration = 0.0f);
    //static void UnpackHitReact(float Magnitude, EROPHitMotionType& OutHitMotion, ELOPDirection& OutHitDirection, float& OutDuration);

    // 피격 모션/방향/시간을 담은 이펙트 컨텍스트 만들기 (이벤트의 ContextHandle로 보냄), 시간은 가드 피격만 사용
    static FGameplayEffectContextHandle MakeHitReactContext(EROPHitMotionType HitMotion, ELOPDirection HitDirection, float Duration = 0.0f, float KnockbackScale = 1.0f);

private:
    // 들고 있는 무기의 튕김 저항 : 내구도 단계(정상 / 경고 / 파손)에 따라 낮아짐. 무기가 없으면 false
    static bool GetWeaponRepulseLevel(const AActor* Attacker, int32& OutRepulseLevel);

private:
    UPROPERTY()
    TObjectPtr<UROPAbilityTask_TrackInputWindow> InputWindowTask;

    // 다운으로 누워 있는 시간(초) : 원작 누워 있기 몽타주는 반복만 하고 시간 값은 못 찾음 (다운 히트 _hit_anim_duration 대부분 0.65~1초)
    UPROPERTY(EditDefaultsOnly, Category = "Down", meta = (ClampMin = "0.0"))
    float DownLyingDuration = 1.0f;

    UPROPERTY()
    TObjectPtr<UAnimMontage> DownLyingMontage;

    UPROPERTY()
    TObjectPtr<UAnimMontage> DownGetupMontage;

    EROPDownStage DownStage = EROPDownStage::None;
    uint8 bDownTagAdded : 1 = false;
    uint8 bSpecialToughTagsAdded : 1 = false;

    uint8 bGuardImmobileAdded : 1 = false;
    uint8 bGuardWindowOpened : 1 = false;

    FDelegateHandle GuardInputTagHandle;

    // 이번 피격에서 재생할 것 (StartHitReact가 씀)
    UPROPERTY()
    TObjectPtr<UAnimMontage> ReactMontage;
    FName ReactActionName;
    EROPHitMotionType ReactMotion = EROPHitMotionType::Hit;
    float ReactDuration = 0.0f;

    float ReactKnockbackScale = 1.0f;

    FVector ReactKnockback = FVector::ZeroVector;
    float ReactKnockbackDuration = 0.0f;

    // 피격을 시작한 위치 (디버그 로그 : 실제로 밀려난 거리)
    FVector ReactStartLocation = FVector::ZeroVector;

    // 날아가는 중 맞았을 때 클라이언트를 기다리는 최대 시간(초)
    UPROPERTY(EditDefaultsOnly, Category = "WireFly", meta = (ClampMin = "0.0"))
    float WireFlyHitMaxWaitTime = 0.7f;

    FDelegateHandle ServerReactionInputHandle;
};
