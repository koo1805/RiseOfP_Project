// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Animation/AnimNotifies/AnimNotifyState.h>
#include <GameplayTagContainer.h>
#include <Character/Defines/ROPHitCheckTypes.h>
#include "ROPAnimNotifyState_HitCheck.generated.h"

/*  소켓 도형 공격 판정 구간
    판정 구간의 시작 / 끝을 서버에서만 GameplayEvent로 알림 (Event.HitCheck.Open / Close)
    - OptionalObject  = 이 노티파이 (도형/히트 데이터 값을 읽는 용도)
    - OptionalObject2 = 몽타주를 재생한 메시 컴포넌트 (소켓 위치 계산용)
    - 노티파이가 들어 있는 몽타주는 노티파이의 Outer (GetTypedOuter<UAnimSequenceBase>())

    히트 태스크는 입력 구간처럼 부모 태그(Event.HitCheck) 하나로 Open / Close를 같이 받음

    실제 판정(매 틱 도형 계산, Hurtbox 비교, 중복 처리, 데미지)은 이벤트를 받은 히트 태스크가 함

    애니메이션 에디터 미리보기에서는 도형을 그려서 위치 및 크기를 확인할 수 있음

    클라이언트에서는 아무것도 하지 않는다 (판정은 서버 전용)
 */
UCLASS(meta = (DisplayName = "Hit Check (ROP)"))
class RISEOFP_API UROPAnimNotifyState_HitCheck : public UAnimNotifyState
{
	GENERATED_BODY()
	
public:
    UROPAnimNotifyState_HitCheck();

public:
    virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
    virtual void NotifyTick(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float FrameDeltaTime, const FAnimNotifyEventReference& EventReference) override;
    virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;

    // BlueprintNativeEvent 함수라서 cpp에서 사용하려면 _Implementation를 붙임
    // 애니메이션 타임라인에 표시할 이름 -> 한 공격에 여러 도형이 겹치므로 도형/소켓/번호로 구분 (에디터 표시용)
    virtual FString GetNotifyName_Implementation() const override;

private:
    // 서버에서만 메시 소유 액터의 ASC에 GameplayEvent 전송
    void SendHitCheckEvent(USkeletalMeshComponent* MeshComp, const FGameplayTag& EventTag) const;

public:
    // 판정 도형 정보
    // ShapeInfo: 소켓, 도형, 크기, 오프셋, 스윕 여부, 다단 히트
    UPROPERTY(EditAnywhere, Category = "HitCheck", meta = (ShowOnlyInnerProperties))
    FROPHitCheckShapeInfo ShapeInfo;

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
