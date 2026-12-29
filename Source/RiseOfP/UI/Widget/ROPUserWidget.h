// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Blueprint/UserWidget.h>
#include "ROPUserWidget.generated.h"

/**
 * 게임 내 위젯 베이스 클래스
 */
UCLASS()
class RISEOFP_API UROPUserWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent) override;

	/**
	 * 화면 뒤 캐릭터 방(AROPCharacterRoom)의 캐릭터를 끌어서 돌리기 시작한다.
	 * 빈 곳을 왼쪽 버튼으로 눌렀을 때 자식이 NativeOnMouseButtonDown에서 부르고 결과를 그대로 돌려준다. 버튼을 떼면 끝난다.
	 */
	FReply BeginCharacterDrag(const FPointerEvent& InMouseEvent);

private:
	bool bDraggingCharacter = false;
};
