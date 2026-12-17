// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/HUD/ROPWidgetHeadTag.h>
#include "ROPWidgetPlayerNameplate.generated.h"

class UTextBlock;

/**
 * 다른 플레이어 머리 위 이름표 (이름 + 체력바)
 *
 * 체력 게이지·나타남/사라짐·구독은 부모(UROPWidgetHeadTag)를 그대로 쓰고, 주인 폰의 PlayerState 이름만 더한다.
 * 플레이어 캐릭터의 UROPHeadTagComponent(항상 표시, 내 캐릭터 숨김, 거리 제한)에 위젯 블루프린트를 지정한다.
 *
 * 연결되는 위젯 (이름이 같으면 자동 연결, 없어도 됨)
 *   - Text_PlayerName : 플레이어 이름
 * 부모의 Text_Damage(피해 숫자)는 플레이어끼리 서로 때리지 않으므로 쓰이지 않는다.
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetPlayerNameplate : public UROPWidgetHeadTag
{
    GENERATED_BODY()

protected:
    /* 주인 폰의 PlayerState 이름을 넣는다 */
    virtual void RefreshOwnerInfo() override;

    /* PlayerState가 늦게 복제되어 이름이 비어 있으면 채워질 때까지 다시 시도 (보이는 동안만 불린다) */
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

protected:
    /* 플레이어 이름 */
    UPROPERTY(BlueprintReadOnly, Category = "HeadTag", meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_PlayerName;

private:
    /* 이름을 한 번이라도 넣었는지 */
    bool bNameSet = false;
};
