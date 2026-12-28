// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <MVVMViewModelBase.h>
#include "ROPViewModelMonologue.generated.h"

class UROPSoundSubsystem;

/**
 * 대사 자막 ViewModel
 *
 * 스스로 채운다 : 월드의 대사 서브시스템(UROPSoundSubsystem)에 붙어(BindWorld) 지금 나오는 대사를 본다.
 *                 AROPHUD는 만들고 월드를 알려 주기만 한다.
 * 보는 쪽 : 자막 위젯 (UROPWidgetMonologue)
 *
 *  - Text     : 자막 문구 (리치 텍스트)
 *  - bVisible : 대사가 나오는 중
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPViewModelMonologue : public UMVVMViewModelBase
{
    GENERATED_BODY()

public:
    /* 그 월드의 대사 서브시스템에 붙는다 */
    void BindWorld(const UObject* WorldContextObject);
    void Unbind();

    const FText& GetText() const { return Text; }
    bool GetVisible() const { return bVisible; }

private:
    void HandleMonologueChanged(const FText& InText, bool bActive);

private:
    TWeakObjectPtr<UROPSoundSubsystem> BoundSubsystem;
    FDelegateHandle MonologueChangedHandle;

private:
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetText, meta = (AllowPrivateAccess = "true"))
    FText Text;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetVisible, meta = (AllowPrivateAccess = "true"))
    bool bVisible = false;
};
