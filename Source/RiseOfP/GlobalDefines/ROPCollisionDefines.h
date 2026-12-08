// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Engine/EngineTypes.h>

/**
 * 프로젝트 전용 콜리전 채널 이름표.
 * 번호는 Config/DefaultEngine.ini의 [/Script/Engine.CollisionProfile] DefaultChannelResponses와 반드시 같아야 한다.
 */
namespace ROPCollision
{
    /* 발 IK 트레이스 (기본 Block). 원작 LIK */
    constexpr ECollisionChannel LIK = ECC_GameTraceChannel1;

    /* 유체 바닥(피 웅덩이 등) 트레이스 (기본 Ignore). 원작 FluidTrace */
    constexpr ECollisionChannel FluidTrace = ECC_GameTraceChannel2;

    /**
     * 타겟잠금 가림 판정 트레이스 (기본 Block, 원작에 없는 채널).
     * 캐릭터(Pawn, CharacterMesh, Ragdoll, ROPNPCCapsule), 겹침·트리거 계열, 보이지 않는 벽, LIKOnly 프로필은 Ignore.
     * 즉 지형·벽·소품만 가린다. 숨긴 콜리전(블로킹 볼륨 등)은 타겟잠금 컴포넌트가 무시하고 다시 쏜다.
     */
    constexpr ECollisionChannel TargetOcclusion = ECC_GameTraceChannel3;
}
