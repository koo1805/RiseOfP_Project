// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <Animation/AnimNotifies/AnimNotify.h>
#include "ROPAnimNotify_ConsumeFable.generated.h"

/*
 * 페이블 칸 차감 (원작 LAnimNotify_ConsumeFrenzyUnit)
 *
 * 원작 노티파이에는 속성이 없고 스킬의 소모 칸(_consume_frenzy_unit_count)을 뺀다.
 * 여기서도 같다 : 캐릭터의 지금 액션 그룹에서 이 몽타주를 쓰는 동작을 찾아 그 동작 속성 Fable Cost의 ConsumeUnits만큼 뺀다.
 * ConsumeUnitsOverride가 0보다 크면 그 값을 쓴다 (동작을 못 찾는 몽타주용).
 *
 *  - 서버에서만 뺀다 (페이블은 복제된다)
 *  - 끊겼거나 블렌드 아웃 중인 재생에서는 빼지 않는다 (시점 전에 캔슬하면 소모 없음)
 *  - 0 아래로는 내려가지 않는다
 */
UCLASS(meta = (DisplayName = "Consume Fable (ROP)"))
class RISEOFP_API UROPAnimNotify_ConsumeFable : public UAnimNotify
{
    GENERATED_BODY()

public:
    UROPAnimNotify_ConsumeFable();

    virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
    virtual FString GetNotifyName_Implementation() const override;

private:
    /* 이 몽타주를 쓰는 동작의 소모 칸 (지금 액션 그룹 기준). 못 찾으면 0 */
    static int32 FindConsumeUnits(const AActor* Owner, const UAnimSequenceBase* Animation);

private:
    /* 0보다 크면 동작의 Fable Cost 대신 이 칸 수를 뺀다 */
    UPROPERTY(EditAnywhere, Category = "Fable", meta = (ClampMin = "0", ClampMax = "6"))
    int32 ConsumeUnitsOverride = 0;
};
