// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Animation/AnimNotifies/AnimNotifyState.h>
#include "ROPAnimNotifyState_HideMesh.generated.h"

class AROPCharacterBase;

/*
 * 메시 숨김 구간 (원작 LAnimNotifyState_HideMesh 자리에 놓는다)
 *
 * 구간 동안 캐릭터 메시(몸과 딸린 메시)와 장비 액터(무기 등)를 숨긴다.
 * 숨겨도 애니메이션과 노티파이는 계속 돈다 (캐릭터 메시는 화면과 상관없이 포즈를 갱신한다).
 * 장미검 손잡이 페이블 : 본체를 숨기고 분신(Play Copy Mesh Animation (ROP))이 대신 날아다닌다.
 *
 * 노티파이는 상태를 갖지 않는다. 시작·끝에 캐릭터로 몽타주 인스턴스 ID를 넘기고, 숨김·되돌림은 캐릭터가 한다.
 * 몽타주가 재생되는 모든 머신에서 각자 숨긴다 (복제 없음).
 */
UCLASS(meta = (DisplayName = "Hide Mesh (ROP)"))
class RISEOFP_API UROPAnimNotifyState_HideMesh : public UAnimNotifyState
{
    GENERATED_BODY()

public:
    UROPAnimNotifyState_HideMesh();

public:
    virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
    virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
    virtual FString GetNotifyName_Implementation() const override;

private:
    static AROPCharacterBase* GetOwnerCharacter(const USkeletalMeshComponent* MeshComp);
};
