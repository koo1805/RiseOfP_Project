// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAnimNotifyState_MaterialVarying.h"
#include <Components/SkeletalMeshComponent.h>
#include <Character/Components/ROPMaterialVaryingComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>

UROPAnimNotifyState_MaterialVarying::UROPAnimNotifyState_MaterialVarying()
{
#if WITH_EDITORONLY_DATA
    NotifyColor = FColor(90, 160, 230, 255);
#endif

    /* 같은 몽타주가 겹쳐 재생될 때 재생마다 시작 / 끝을 따로 받는다 (엔진 기본은 하나로 합침) */
    NotifyStateBehaviorFlags |= static_cast<uint8>(EAnimNotifyStateBehaviorFlags::NoMergeOnConcurrentPlay);
}

void UROPAnimNotifyState_MaterialVarying::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

    /* 끊겼거나 다른 재생에 밀려난 재생의 구간은 시작하지 않는다 */
    if (!bEnabled || !MaterialVarying || !UROPGameplayFunctionLibrary::IsNotifyMontageInstanceActive(MeshComp, EventReference))
    {
        return;
    }

    /* 애니메이션 에디터 미리보기처럼 우리 캐릭터가 아니면 아무것도 하지 않는다 */
    if (UROPMaterialVaryingComponent* Component = GetOwnerComponent(MeshComp))
    {
        Component->Play(UROPGameplayFunctionLibrary::GetNotifyMontageInstanceId(EventReference), this, MaterialVarying, MeshComp,
            SelectionType, bCleanNotifyEnd, bPlayReverse);
    }
}

void UROPAnimNotifyState_MaterialVarying::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyEnd(MeshComp, Animation, EventReference);

    /* 시작하지 않은 재생이면 컴포넌트 목록에 없어 아무 일도 없다.
       끝나는 시점에 그 몽타주 재생이 끊긴 상태면(다른 재생에 밀려남) 끊김으로 알린다 */
    if (UROPMaterialVaryingComponent* Component = GetOwnerComponent(MeshComp))
    {
        const bool bInterrupted = !UROPGameplayFunctionLibrary::IsNotifyMontageInstanceActive(MeshComp, EventReference);
        Component->Stop(UROPGameplayFunctionLibrary::GetNotifyMontageInstanceId(EventReference), this, bInterrupted);
    }
}

FString UROPAnimNotifyState_MaterialVarying::GetNotifyName_Implementation() const
{
    return FString::Printf(TEXT("Material Varying : %s"), *GetNameSafe(MaterialVarying));
}

UROPMaterialVaryingComponent* UROPAnimNotifyState_MaterialVarying::GetOwnerComponent(const USkeletalMeshComponent* MeshComp)
{
    /* 본체 몸 메시와 분신 메시 둘 다 소유 액터가 캐릭터다 */
    return MeshComp ? UROPGameplayFunctionLibrary::GetMaterialVaryingComponent(MeshComp->GetOwner()) : nullptr;
}
