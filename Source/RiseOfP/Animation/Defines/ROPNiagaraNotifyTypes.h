// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>

class UFXSystemComponent;
class UMeshComponent;
class USkeletalMeshComponent;

/*
 * 원작 L 나이아가라 노티파이 공통 처리 (ROPAnimNotify_PlayNiagaraEffect / ROPAnimNotifyState_TimedNiagaraEffect).
 * 원작은 노티파이마다 나이아가라 User 파라미터를 덮어쓴다(ApplyVariableFloat / ApplyVariableVector3).
 */
namespace ROPNiagaraNotify
{
    /* 활성화 전에 User 파라미터를 넣는다. 이름은 원작처럼 "User." 없이 (예: "All_Scale", "EndPostion"). */
    void ApplyVariables(UFXSystemComponent* Component, const TMap<FName, float>& Floats, const TMap<FName, FVector>& Vectors);

    /*
     * 소켓 이름으로 나이아가라를 붙일 메시 컴포넌트를 찾는다.
     * 캐릭터 몸 메시에 없는 소켓(예: 장미검 날 메시의 Weapon_Spark)이면 장착 무기 액터(UROPEquipmentActorComponent → AROPWeaponBase 날·손잡이 메시),
     * 소유 액터의 무기 태그 컴포넌트(ROPWeapon_R / ROPWeapon_L) 및 부착 액터의 메시에서 해당 소켓을 가진 컴포넌트를 찾아 돌려준다.
     * 어디에도 없으면 nullptr.
     */
    UMeshComponent* ResolveSocketMeshComponent(USkeletalMeshComponent* MeshComp, const FName& SocketName);

    /*
     * 원작 EnableWhenWeaponInListBroken / DisableWhenWeaponInListBroken 판정.
     * 원작은 무기 파손 상태에 따라 같은 시각에 두 벌의 노티파이를 넣어 둔다(예: 알레키노 Trail_03 = 무기 멀쩡, Trail_07 = 파손).
     * Enable 목록이 있으면 목록의 무기 중 하나라도 파손됐을 때만 재생, Disable 목록이 있으면 하나라도 파손됐으면 재생 안 함.
     * 무기 시스템이 아직 없어서, 메시 소유 액터의 태그 "ROPWeaponBroken_<목록 이름>"(예: ROPWeaponBroken_E_R)이 있으면 파손으로 본다.
     * 태그가 없으면 전부 멀쩡 → Enable 쪽 노티파이는 재생하지 않는다. 무기 시스템이 생기면 이 함수만 바꾸면 된다.
     */
    bool PassesWeaponBrokenCondition(const USkeletalMeshComponent* MeshComp, const TArray<FName>& EnableWhenBroken, const TArray<FName>& DisableWhenBroken);
}
