// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPViewModelMonologue.h"
#include <Sound/ROPSoundSubsystem.h>

#include UE_INLINE_GENERATED_CPP_BY_NAME(ROPViewModelMonologue)

void UROPViewModelMonologue::BindWorld(const UObject* WorldContextObject)
{
    Unbind();

    UROPSoundSubsystem* Subsystem = UROPSoundSubsystem::Get(WorldContextObject);
    if (!Subsystem)
    {
        return;
    }

    BoundSubsystem = Subsystem;
    MonologueChangedHandle = Subsystem->OnMonologueChanged.AddUObject(this, &ThisClass::HandleMonologueChanged);

    /* 이미 나오는 중이면 맞춘다 */
    HandleMonologueChanged(Subsystem->GetMonologueText(), Subsystem->IsMonologueActive());
}

void UROPViewModelMonologue::Unbind()
{
    if (UROPSoundSubsystem* Subsystem = BoundSubsystem.Get())
    {
        Subsystem->OnMonologueChanged.Remove(MonologueChangedHandle);
    }
    BoundSubsystem.Reset();
    MonologueChangedHandle.Reset();
}

void UROPViewModelMonologue::HandleMonologueChanged(const FText& InText, bool bActive)
{
    /* 문구를 먼저 넣는다 (위젯은 bVisible이 켜질 때 문구를 읽는다). 끝날 때는 문구를 그대로 둔다 (사라지는 동안 비지 않게) */
    if (bActive)
    {
        /* 같은 줄을 연달아 해도 알림이 가도록 직접 알린다 */
        Text = InText;
        UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(Text);
    }
    UE_MVVM_SET_PROPERTY_VALUE(bVisible, bActive);
}
