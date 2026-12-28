// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include <FieldNotificationId.h>
#include "ROPWidgetMonologue.generated.h"

class URichTextBlock;
class UROPViewModelMonologue;
class UWidget;

/**
 * 대사 자막 위젯 베이스 (원작 UIW_Monologue의 부모. 화면 아래 반투명 띠 + 리치 텍스트)
 *
 * 대사 자막 ViewModel(UROPViewModelMonologue)의 View. 메인 HUD 위젯 안에 미리 배치해 두고,
 * ViewModel의 bVisible이 켜지면 문구를 넣고 띠를 보인다. 꺼지면 숨긴다.
 *  - ViewModel은 전역 컬렉션(Global Viewmodel Collection)에서 ViewModelName으로 찾는다 (AROPHUD가 위젯보다 먼저 등록)
 *  - 보기만 하는 위젯이다 (입력을 받지 않는다)
 *
 * 위젯 BP 구성 (이름이 같아야 연결된다, 없어도 동작)
 *  - Group_Text : 자막 띠 (원작 기본 Collapsed. 이 위젯이 보이고 숨긴다)
 *  - Text       : 문구 (리치 텍스트. 원작 문구의 <Monolog> 스타일을 쓰려면 Text Style Set = UIDT_TextStyle)
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetMonologue : public UROPUserWidget
{
    GENERATED_BODY()

private:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

private:
    void BindViewModel();
    void UnbindViewModel();

    /* ViewModel의 Text / bVisible이 바뀜 */
    void HandleViewModelFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);

    void Refresh();

protected:
    UPROPERTY(Transient, meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Group_Text;

    UPROPERTY(Transient, meta = (BindWidgetOptional))
    TObjectPtr<URichTextBlock> Text;

private:
    /* 전역 컬렉션에서 ViewModel을 찾을 때 쓰는 이름 (AROPHUD::MonologueViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "Monologue")
    FName ViewModelName = TEXT("Monologue");

    UPROPERTY(Transient)
    TObjectPtr<UROPViewModelMonologue> ViewModel;
};
