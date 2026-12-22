// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <Animation/AnimNotifies/AnimNotify.h>
#include <GameplayTagContainer.h>
#include "ROPAnimNotify_DetonateMark.generated.h"

/*
 * 표식 기폭 노티파이 : 이 시점에 "내가 남긴 표식"을 터뜨린다.
 *
 * 표식 = 공격에 맞은 대상에게 서버가 건 GE (부여 태그 State.Mark.*). 이 노티파이는 값만 들고 있고,
 * 서버에서 Event.Ability.Mark.Detonate를 보내 실행 중인 어빌리티가 처리하게 한다 (OptionalObject = 이 노티파이).
 * 어빌리티는 MarkTag의 표식이 살아 있는 대상마다 그 위치에서 반경 Radius의 구 판정을 내고(SkillHitRowName의 히트 데이터)
 * 표식을 지운다. 표식이 하나도 없으면 아무 일도 없다.
 *
 * 원작 : LAnimNotifyState_Projectile이 기폭용 발사체(Rosesword_Fable_BLD_Trigger, 수명 0.01초)를 만들고,
 *        그 발사체가 대상에 붙어 있던 표식 발사체(Rosesword_Fable_BLD)를 터뜨린다. 판정 값은 표식 발사체의 설계 BP에 있다.
 *
 * 몽타주 타임라인에 직접 놓는다 (끊긴 재생의 노티파이를 거르는 데 몽타주 인스턴스가 필요하다).
 */
UCLASS(meta = (DisplayName = "Detonate Mark (ROP)"))
class RISEOFP_API UROPAnimNotify_DetonateMark : public UAnimNotify
{
    GENERATED_BODY()

public:
    virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
    virtual FString GetNotifyName_Implementation() const override;

public:
    /* 터뜨릴 표식 (표식 GE가 부여하는 태그) */
    UPROPERTY(EditAnywhere, Category = "Mark", meta = (Categories = "State.Mark"))
    FGameplayTag MarkTag;

    /* 폭발에 맞았을 때 쓸 히트 데이터 행 이름 (DT_SkillHit) */
    UPROPERTY(EditAnywhere, Category = "HitData", meta = (GetOptions = "ROPSkillHitSettings.GetSkillHitRowNameOptions"))
    FName SkillHitRowName;

    /* 폭발 반경 (cm). 표식이 붙은 대상의 조준점이 중심이다. 표식 대상 자신은 반경과 상관없이 맞는다 */
    UPROPERTY(EditAnywhere, Category = "HitData", meta = (ClampMin = "0.0"))
    float Radius = 150.f;

    /* 폭발 연출 (한 번 실행하는 GameplayCue). 폭발마다 표식이 붙어 있던 대상의 ASC에서 실행해 모든 클라이언트에 보인다
       (Location = 폭발 중심, RawMagnitude = 반경). 비우면 연출 없음 */
    UPROPERTY(EditAnywhere, Category = "Cue", meta = (Categories = "GameplayCue"))
    FGameplayTag ExplosionCueTag;
};
