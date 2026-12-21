// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Animation/AnimNotifies/AnimNotifyState.h>
#include "ROPAnimNotifyState_PlayCopyMeshAnimation.generated.h"

class AROPCharacterBase;
class UAnimMontage;
class UMaterialInterface;

/*
 * 분신 재생 구간 (원작 LAnimNotifyState_PlayCopyMeshAnimation 자리에 놓는다)
 *
 * 구간 시작에 캐릭터 몸 메시를 복사한 분신(딸린 메시·장비 메시 포함)을 만들어 MontageToPlay를 재생하고, 구간 끝에 없앤다.
 * 장미검 손잡이 페이블 : 본체는 숨기고(Hide Mesh (ROP)) 제자리에 두며(루트 모션 배율 0),
 * 분신이 애니메이션 안에서 골반이 크게 이동하는 동작(MT_Fable_RoseSword_HND_CopyMesh)으로 날아다닌다.
 *
 * 분신은 순수 연출이다 : 충돌 없음, 복제하지 않음(각 머신에서 따로 만듦), 데디케이티드 서버에서는 만들지 않는다.
 * 노티파이는 상태를 갖지 않는다. 분신은 캐릭터가 몽타주 인스턴스 ID로 관리한다.
 */
UCLASS(meta = (DisplayName = "Play Copy Mesh Animation (ROP)"))
class RISEOFP_API UROPAnimNotifyState_PlayCopyMeshAnimation : public UAnimNotifyState
{
    GENERATED_BODY()

public:
    UROPAnimNotifyState_PlayCopyMeshAnimation();

public:
    virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
    virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
    virtual FString GetNotifyName_Implementation() const override;

public:
    /* 분신이 재생할 몽타주 */
    UPROPERTY(EditAnywhere, Category = "CopyMesh")
    TObjectPtr<UAnimMontage> MontageToPlay;

    /* 분신의 모든 슬롯에 입힐 머티리얼. 비우면 본체와 같은 머티리얼 (원작에 없는 속성 : 원작이 분신 머티리얼을 정하는 곳은 데이터에 없다) */
    UPROPERTY(EditAnywhere, Category = "CopyMesh")
    TObjectPtr<UMaterialInterface> CopyMeshMaterial;

private:
    static AROPCharacterBase* GetOwnerCharacter(const USkeletalMeshComponent* MeshComp);
};
