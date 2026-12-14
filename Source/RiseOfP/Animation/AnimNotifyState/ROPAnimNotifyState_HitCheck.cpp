// Fill out your copyright notice in the Description page of Project Settings.


#include "Animation/AnimNotifyState/ROPAnimNotifyState_HitCheck.h"
#include <Components/SkeletalMeshComponent.h>

UROPAnimNotifyState_HitCheck::UROPAnimNotifyState_HitCheck()
{
#if WITH_EDITORONLY_DATA
    NotifyColor = FColor(255, 80, 80, 255);
#endif
}

bool UROPAnimNotifyState_HitCheck::BuildWorldShapes(const USkeletalMeshComponent* MeshComp, TArray<FROPHitCheckWorldShape>& OutShapes) const
{
    OutShapes.Reset();

    FROPHitCheckWorldShape Shape;
    if (false == ShapeInfo.BuildWorldShape(MeshComp, Shape))
    {
        return false;
    }

    OutShapes.Add(Shape);

    return true;
}

FString UROPAnimNotifyState_HitCheck::GetNotifyName_Implementation() const
{
    // 타임라인에서 구분되게 도형/소켓/번호를 이름으로 씀 (예: Hit Capsule [Bip001-R-Hand] #1)
    const FString ShapeName = UEnum::GetDisplayValueAsText(ShapeInfo.ShapeType).ToString();
    const FString SocketName = ShapeInfo.SocketName.IsNone() ? TEXT("-") : ShapeInfo.SocketName.ToString();

    return FString::Printf(TEXT("Hit %s [%s] #%d"), *ShapeName, *SocketName, HitIndex);
}