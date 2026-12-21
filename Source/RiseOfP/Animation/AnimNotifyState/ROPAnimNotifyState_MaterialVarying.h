// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Animation/AnimNotifies/AnimNotifyState.h>
#include <Data/MaterialVarying/ROPMaterialVaryingData.h>
#include "ROPAnimNotifyState_MaterialVarying.generated.h"

class UROPMaterialVaryingComponent;

/*
 * 머티리얼 연출 구간 (원작 LAnimNotifyState_MaterialVarying 자리에 놓는다)
 *
 * 구간 동안 대상 메시의 머티리얼 파라미터를 MaterialVarying 데이터의 커브로 바꾼다.
 * 회복 아이템·페이블아츠의 몸 윤곽 빛남(CH_Fresnel_*), 분신 윤곽(Rose_*) 등.
 *
 * 노티파이는 상태를 갖지 않는다. 시작·끝에 캐릭터의 UROPMaterialVaryingComponent로 몽타주 인스턴스 ID를 넘긴다.
 * 분신 메시에서 불린 노티파이도 받는다 (대상은 그 분신). 몽타주가 재생되는 각 머신에서 따로 처리한다 (복제 없음).
 */
UCLASS(meta = (DisplayName = "Material Varying (ROP)"))
class RISEOFP_API UROPAnimNotifyState_MaterialVarying : public UAnimNotifyState
{
    GENERATED_BODY()

public:
    UROPAnimNotifyState_MaterialVarying();

public:
    virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
    virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
    virtual FString GetNotifyName_Implementation() const override;

public:
    /* 무엇을 어떻게 바꿀지 */
    UPROPERTY(EditAnywhere, Category = "MaterialVarying")
    TObjectPtr<UROPMaterialVaryingData> MaterialVarying;

    /* 어느 메시에 적용할지 (원작 SelectionType, 값이 없던 것은 All) */
    UPROPERTY(EditAnywhere, Category = "MaterialVarying")
    EROPMaterialVaryingTarget SelectionType = EROPMaterialVaryingTarget::All;

    /* 구간이 끝날 때 건드린 값을 즉시 원래 값으로 되돌린다. 꺼져 있으면 커브를 끝까지 재생하고 마지막 값을 남긴다 */
    UPROPERTY(EditAnywhere, Category = "MaterialVarying")
    bool bCleanNotifyEnd = false;

    /* 커브를 거꾸로 재생 (원작 PlayType = PlayReverse) */
    UPROPERTY(EditAnywhere, Category = "MaterialVarying")
    bool bPlayReverse = false;

    UPROPERTY(EditAnywhere, Category = "MaterialVarying")
    bool bEnabled = true;

private:
    static UROPMaterialVaryingComponent* GetOwnerComponent(const USkeletalMeshComponent* MeshComp);
};
