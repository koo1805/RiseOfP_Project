// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Animation/AnimNotifies/AnimNotifyState.h>
#include <Character/Defines/ROPHitCheckTypes.h>
#include <GameplayTagContainer.h>
#include "ROPAnimNotifyState_HitCheckBase.generated.h"

/*  공격 판정 구간 노티파이 공용 베이스
    - 소켓 도형 판정(UROPAnimNotifyState_HitCheck), 무기 캡슐 판정(UROPAnimNotifyState_WeaponHitCheck)이 상속
    
    판정 구간의 시작 / 끝을 서버에서만 GameplayEvent로 알림 (Event.HitCheck.Open / Close)
    - OptionalObject  = 이 노티파이 (도형 / 히트 데이터 값을 읽는 용도)
    - OptionalObject2 = 몽타주를 재생한 메시 컴포넌트

    실제 판정(매 틱 도형 계산, Hurtbox 비교, 중복 처리, 데미지)은 이벤트를 받은 히트 태스크가 함
    히트 태스크는 노티파이 종류와 상관없이 BuildWorldShapes()가 돌려주는 도형으로 판정함

    클라이언트에서는 아무것도 하지 않음 (판정은 서버 전용)
 */
UCLASS(Abstract)
class RISEOFP_API UROPAnimNotifyState_HitCheckBase : public UAnimNotifyState
{
	GENERATED_BODY()
	
public:
    UROPAnimNotifyState_HitCheckBase();

public:
    virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
    virtual void NotifyTick(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float FrameDeltaTime, const FAnimNotifyEventReference& EventReference) override;
    virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;

public:
    // 이번 틱의 공격 도형들 (월드 공간) -> 도형이 하나도 없으면 false (예 : 무기가 없음)
    virtual bool BuildWorldShapes(const USkeletalMeshComponent* MeshComp, TArray<FROPHitCheckWorldShape>& OutShapes) const { return false; }

    // 도형이 따라 움직이는 본 이름 -> 히트 태스크가 틱 사이의 도형 위치를 애니메이션에서 계산할 때 사용
    // None이면 이전 틱과 이번 틱 사이를 직선으로 이음
    virtual FName GetShapeBoneName(const USkeletalMeshComponent* MeshComp) const { return NAME_None; }

    // 공격자 몸과 무기 사이도 판정할지 (바짝 붙은 대상이 칼 안쪽에 들어와 빗나가는 것을 막음)
    virtual bool ShouldFillInnerArea() const { return false; }

    // 이전 틱 위치부터 스윕할지 (false = 매 틱 겹침 판정)
    virtual bool UseSweepTest() const { return false; }

    // 다단 히트 간격 (0 = 다단 히트 없음) / 최대 횟수 (0 = 제한 없음)
    virtual float GetTickInterval() const { return 0.0f; }
    virtual int32 GetTickIntervalMaxCount() const { return 0; }

    // 이 구간에서 벽 튕김 검사를 할지
    // 실제 튕김은 히트 데이터의 repulse 값이 있고 _ignore_repulse_env가 false일 때만
    virtual bool IsRepulseEnabled() const { return true; }

private:
    // 서버에서만 Mesh소유 액터의 ASC에 GameplayEvent 전송
    void SendHitCheckEvent(USkeletalMeshComponent* MeshComp, const FGameplayTag& EventTag) const;

public:
    // SkillHitRowName: 맞았을 때 쓸 히트 데이터 행 이름 (DT_SkillHit) -> 노티파이 가져오기에서 미리 정함
    UPROPERTY(EditAnywhere, Category = "HitData", meta = (GetOptions = "ROPSkillHitSettings.GetSkillHitRowNameOptions"))
    FName SkillHitRowName;

    // HitIndex
    UPROPERTY(EditAnywhere, Category = "HitData", meta = (ClampMin = "0"))
    int32 HitIndex = 1;

    // 같은 그룹은 판정 구간·대상당 1회, 0 = 묶음 없음
    UPROPERTY(EditAnywhere, Category = "HitData", meta = (ClampMin = "0"))
    int32 HitGroup = 0;

    // 같은 그룹의 여러 도형이 같은 틱에 닿으면 작은 숫자 우선
    UPROPERTY(EditAnywhere, Category = "HitData", meta = (ClampMin = "0"))
    int32 HitPriority = 0;

#if WITH_EDITORONLY_DATA
    // 애니메이션 에디터 미리보기에서 도형 그리기
    UPROPERTY(EditAnywhere, Category = "Debug")
    bool bDrawInEditorPreview = true;
#endif
};
