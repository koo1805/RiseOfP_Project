// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Animation/AnimNotifies/AnimNotifyState.h>
#include <GameplayTagContainer.h>
#include "ROPAnimNotifyState_StateTags.generated.h"

// 전방 선언
class UAbilitySystemComponent;

/*  몽타주 구간 동안 상태 태그를 붙이는 노티파이 (슈퍼아머, 피격 면역 등)
    
    구간이 열리면 메시 소유 액터의 ASC에 Tags를 루즈 태그로 붙이고, 닫히면 제거
    - 서버만 붙인다 : 피격 판정(UROPGA_HitReact::ResolveHitReact)이 서버에서만 봄 -> 복제하지 않음
    - 몽타주가 끊겨도 닫힘은 불리므로 Tag제거 (붙인 횟수를 메시별로 세서 붙인 만큼만 제거)
    - 끊겼거나 블렌드 아웃 중인 재생의 시작은 무시
 */
UCLASS(Blueprintable, meta = (DisplayName = "State Tags (ROP)"))
class RISEOFP_API UROPAnimNotifyState_StateTags : public UAnimNotifyState
{
	GENERATED_BODY()
	
public:
    UROPAnimNotifyState_StateTags();

public:
    virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
    virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
    virtual FString GetNotifyName_Implementation() const override;

private:
    // 서버의 메시 소유 액터 ASC (클라이언트/미리보기면 nullptr)
    static UAbilitySystemComponent* GetServerAbilitySystemComponent(const USkeletalMeshComponent* MeshComp);

private:
    // 구간 동안 붙일 태그 (State.SuperArmor, State.Immune.* 등)
    UPROPERTY(EditAnywhere, Category = "StateTags", meta = (Categories = "State"))
    FGameplayTagContainer Tags;

    // 메시별로 붙인 횟수 (노티파이는 몽타주 에셋에 하나라 여러 캐릭터/겹친 재생이 같이 사용 -> 저장하지 않음)
    TMap<TWeakObjectPtr<const USkeletalMeshComponent>, int32> AppliedCounts;
};
