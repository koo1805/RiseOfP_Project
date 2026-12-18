// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Static.h"
#include "ROPGameplayCueNotify_HitAdditive.generated.h"

/*  피격 움찔 애디티브 Cue (GameplayCue.Character.HitAdditive)

    맞을 때마다 서버가 실행 -> 각 클라이언트가 맞은 캐릭터 메시의 UROPAnimInstance::PlayHitAdditive 호출
    - Normal : (X 오른쪽, Y 앞, 0) BS_Endure 축 그대로 / RawMagnitude : 재생 속도 (0 이하면 1)
    - 몽타주 위에도 겹친다 (ABP가 몽타주 슬롯 다음에 애디티브를 얹음, 원작 두 층 구조)
    - Cue 매니저는 블루프린트 Cue만 찾으므로 이 클래스를 부모로 한 BP(GC_Character_HitAdditive)를 콘텐츠에 둠
 */
UCLASS()
class RISEOFP_API UROPGameplayCueNotify_HitAdditive : public UGameplayCueNotify_Static
{
	GENERATED_BODY()
	
public:
    UROPGameplayCueNotify_HitAdditive();

public:
    virtual bool OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const override;
};
