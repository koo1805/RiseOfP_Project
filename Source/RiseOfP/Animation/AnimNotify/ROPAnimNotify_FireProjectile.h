// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Animation/AnimNotifies/AnimNotify.h>
#include "ROPAnimNotify_FireProjectile.generated.h"

// 전방 선언
class UROPProjectileData;

/*  투사체 발사 노티파이
    서버에서만 Event.Ability.Projectile.Fire를 보냄 (OptionalObject = 이 노티파이, OptionalObject2 = 메시)
    -> 실행 중인 콤보 어빌리티가 받아 투사체를 생성*/
UCLASS(meta = (DisplayName = "Fire Projectile (ROP)"))
class RISEOFP_API UROPAnimNotify_FireProjectile : public UAnimNotify
{
	GENERATED_BODY()
	
public:
    virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
    virtual FString GetNotifyName_Implementation() const override;

    // 생성 위치 = 소켓 위치, 회전 = 캐릭터 방향 -> 여기에 오프셋을 더함
    FTransform GetSpawnTransform(const USkeletalMeshComponent* MeshComp) const;

public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile")
    TObjectPtr<UROPProjectileData> ProjectileData;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile")
    FVector OffsetLocation = FVector::ZeroVector;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile")
    FRotator OffsetRotation = FRotator::ZeroRotator;
};
