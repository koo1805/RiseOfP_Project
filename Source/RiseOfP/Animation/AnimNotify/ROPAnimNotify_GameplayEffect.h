// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <Animation/AnimNotifies/AnimNotify.h>
#include <Templates/SubclassOf.h>
#include "ROPAnimNotify_GameplayEffect.generated.h"

class UGameplayEffect;

/* 이 노티파이가 GE를 거는지 푸는지 */
UENUM(BlueprintType)
enum class EROPNotifyGameplayEffectMode : uint8
{
    /* 자기 자신에게 적용한다 */
    Apply,
    /* 자기 자신에게 걸려 있는 이 GE를 전부 제거한다 */
    Remove,
};

/*
 * GE 적용 / 제거 노티파이 : 몽타주의 정해진 시각에 서버가 이 캐릭터의 GE를 걸거나 푼다.
 *
 * 원작 : LAnimNotify_Buff / LAnimNotify_Unbuff (버프 코드 이름으로 걸고 푼다).
 *        예) 변형 대검 형태 변환 : MT_TransformGreatSword_HND_1의 0.769초에 Fable_TransformGreatsword_Expend를 걸고,
 *            HND_2의 0.769초에 푼다.
 *
 * 서버만 처리한다. GE가 주는 태그 / 값은 GAS 복제로 클라이언트에 전달된다
 * (조작 중인 클라이언트에는 왕복 지연만큼 늦게 보인다).
 * 끊겼거나 블렌드 아웃 중인 재생의 노티파이는 무시한다. 몽타주 타임라인에 직접 놓는다.
 */
UCLASS(meta = (DisplayName = "Gameplay Effect (ROP)"))
class RISEOFP_API UROPAnimNotify_GameplayEffect : public UAnimNotify
{
    GENERATED_BODY()

public:
    virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
    virtual FString GetNotifyName_Implementation() const override;

public:
    /* 걸거나 풀 GE */
    UPROPERTY(EditAnywhere, Category = "GameplayEffect")
    TSubclassOf<UGameplayEffect> EffectClass;

    /* 걸지 풀지 */
    UPROPERTY(EditAnywhere, Category = "GameplayEffect")
    EROPNotifyGameplayEffectMode Mode = EROPNotifyGameplayEffectMode::Apply;

    /* 적용할 때의 레벨 */
    UPROPERTY(EditAnywhere, Category = "GameplayEffect", meta = (EditCondition = "Mode == EROPNotifyGameplayEffectMode::Apply"))
    float EffectLevel = 1.f;
};
