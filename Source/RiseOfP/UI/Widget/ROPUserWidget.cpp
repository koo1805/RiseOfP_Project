// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPUserWidget.h"
#include <GameFramework/PlayerController.h>
#include <Player/HUD/ROPHUD.h>

FReply UROPUserWidget::BeginCharacterDrag(const FPointerEvent& InMouseEvent)
{
	if (InMouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
	{
		return FReply::Handled();
	}

	bDraggingCharacter = true;
	return FReply::Handled().CaptureMouse(TakeWidget());
}

FReply UROPUserWidget::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (!bDraggingCharacter)
	{
		return Super::NativeOnMouseMove(InGeometry, InMouseEvent);
	}

	/* 화면 배율이 달라도 같은 거리를 끌면 같은 각도만큼 돈다 */
	const APlayerController* PlayerController = GetOwningPlayer();
	if (AROPHUD* HUD = PlayerController ? PlayerController->GetHUD<AROPHUD>() : nullptr)
	{
		HUD->DragCharacterRoom(InMouseEvent.GetCursorDelta().X / FMath::Max(InGeometry.Scale, UE_KINDA_SMALL_NUMBER));
	}
	return FReply::Handled();
}

FReply UROPUserWidget::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (bDraggingCharacter && InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		bDraggingCharacter = false;
		return FReply::Handled().ReleaseMouseCapture();
	}
	return Super::NativeOnMouseButtonUp(InGeometry, InMouseEvent);
}

void UROPUserWidget::NativeOnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent)
{
	bDraggingCharacter = false;
	Super::NativeOnMouseCaptureLost(CaptureLostEvent);
}

