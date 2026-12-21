// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Animation/AnimNotifies/AnimNotifyState.h>
#include "ROPAnimNotifyState_MoveCollisionDisable.generated.h"

class AROPCharacterBase;

/*
 * 충돌 끄기 구간 (원작 LAnimNotifyState_MoveCollisionDisable 자리에 놓는다)
 *
 * 구간 동안 캐릭터 캡슐이 Pawn 채널을 무시한다 -> 다른 캐릭터(플레이어·몬스터)를 뚫고 지나간다.
 * 바닥·벽 판정, 메시 Hurtbox(피격 판정)는 그대로다.
 *
 * 원작 값과의 대응 (원작 로직은 덤프에 없어 이름으로 본 해석)
 *  - MainCapsuleDisable / MainCapsuleMoveOnly / MainCapsuleDisable_ChangePC_Profile : 모두 "메인 캡슐이 캐릭터를 막지 않음"으로 본다
 *  - DisableSubCapsuleName : 밀어내기 캡슐(LCharacterBlockCapsule*) 이름. 우리는 밀어내기 캡슐을 전부 NoCollision으로 두어(2026-12-10) 할 일이 없다
 *  - Enabled = false 인 원작 노티파이는 놓지 않는다
 *
 * 몽타주가 재생되는 모든 머신에서 각자 캡슐을 바꾼다 (복제 없음).
 * 같은 몽타주가 겹쳐 재생되어도 시작·끝을 재생마다 따로 받는다 (NoMergeOnConcurrentPlay).
 */
UCLASS(meta = (DisplayName = "Move Collision Disable (ROP)"))
class RISEOFP_API UROPAnimNotifyState_MoveCollisionDisable : public UAnimNotifyState
{
    GENERATED_BODY()

public:
    UROPAnimNotifyState_MoveCollisionDisable();

public:
    virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
    virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
    virtual FString GetNotifyName_Implementation() const override;

private:
    static AROPCharacterBase* GetOwnerCharacter(const USkeletalMeshComponent* MeshComp);
};
