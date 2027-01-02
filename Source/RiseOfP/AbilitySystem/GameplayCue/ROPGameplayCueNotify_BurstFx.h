// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Burst.h"
#include <Data/MaterialVarying/ROPMaterialVaryingData.h>
#include "ROPGameplayCueNotify_BurstFx.generated.h"

/*  한 번 재생하는 FX Cue + 캐릭터 머티리얼 연출

    엔진 UGameplayCueNotify_Burst 그대로 (입자 / 소리 / 카메라 흔들림은 엔진 속성 Burst Effects에 지정) 에
    "대상 캐릭터의 머티리얼 연출 한 번 재생"만 더한 것 (예: 펄스전지 충전 = 몸이 빛났다 사라짐)
    - 머티리얼 연출의 커브는 마지막 값이 원래 값(세기 0)으로 끝나야 한다. 끝까지 재생하고 마지막 값이 남는다
    - Cue 매니저는 블루프린트 Cue만 찾으므로 이 클래스를 부모로 한 BP를 콘텐츠(/Game/Blueprints/GameplayCueBP)에 둔다
 */
UCLASS()
class RISEOFP_API UROPGameplayCueNotify_BurstFx : public UGameplayCueNotify_Burst
{
    GENERATED_BODY()

protected:
    virtual bool OnExecute_Implementation(AActor* Target, const FGameplayCueParameters& Parameters) const override;

protected:
    /* 대상 캐릭터에 재생할 머티리얼 연출 (비우면 없음) */
    UPROPERTY(EditDefaultsOnly, Category = "GCN Material Varying")
    TObjectPtr<UROPMaterialVaryingData> MaterialVarying;

    /* 머티리얼 연출을 적용할 메시 */
    UPROPERTY(EditDefaultsOnly, Category = "GCN Material Varying")
    EROPMaterialVaryingTarget MaterialVaryingTarget = EROPMaterialVaryingTarget::Character;
};
