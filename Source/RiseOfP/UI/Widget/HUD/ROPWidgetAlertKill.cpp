// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetAlertKill.h"
#include <Animation/WidgetAnimation.h>
#include <Components/Image.h>
#include <Engine/GameInstance.h>
#include <Engine/Texture2D.h>
#include <Kismet/GameplayStatics.h>
#include <Materials/MaterialInstanceDynamic.h>
#include <Sound/SoundBase.h>
#include <MVVMGameSubsystem.h>
#include <Types/MVVMViewModelCollection.h>
#include <Types/MVVMViewModelContext.h>
#include <UI/ViewModel/ROPViewModelAlertKill.h>

#include UE_INLINE_GENERATED_CPP_BY_NAME(ROPWidgetAlertKill)

void UROPWidgetAlertKill::NativeConstruct()
{
    Super::NativeConstruct();

    if (Ani_Start)
    {
        FWidgetAnimationDynamicEvent FinishedEvent;
        FinishedEvent.BindDynamic(this, &ThisClass::HandleStartFinished);
        BindToAnimationFinished(Ani_Start, FinishedEvent);
    }

    BindViewModel();
}

void UROPWidgetAlertKill::NativeDestruct()
{
    UnbindViewModel();

    if (Ani_Start)
    {
        UnbindAllFromAnimationFinished(Ani_Start);
    }

    Super::NativeDestruct();
}

void UROPWidgetAlertKill::BindViewModel()
{
    UnbindViewModel();

    const UGameInstance* GameInstance = GetGameInstance();
    UMVVMGameSubsystem* MVVMSubsystem = GameInstance ? GameInstance->GetSubsystem<UMVVMGameSubsystem>() : nullptr;
    UMVVMViewModelCollectionObject* Collection = MVVMSubsystem ? MVVMSubsystem->GetViewModelCollection() : nullptr;
    if (Collection)
    {
        FMVVMViewModelContext Context;
        Context.ContextClass = UROPViewModelAlertKill::StaticClass();
        Context.ContextName = ViewModelName;
        ViewModel = Cast<UROPViewModelAlertKill>(Collection->FindViewModelInstance(Context));
    }

    if (!ViewModel)
    {
        return;
    }

    /* 알림을 보여 주고 끝났다고 알려 줄 위젯이 있음을 알린다 */
    ViewModel->AddView();

    ViewModel->AddFieldValueChangedDelegate(UROPViewModelAlertKill::FFieldNotificationClassDescriptor::bPlaying,
        INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandlePlayingChanged));
}

void UROPWidgetAlertKill::UnbindViewModel()
{
    if (ViewModel)
    {
        ViewModel->RemoveAllFieldValueChangedDelegates(this);
        ViewModel->RemoveView();
        ViewModel = nullptr;
    }
}

void UROPWidgetAlertKill::HandlePlayingChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    /* 꺼지는 쪽은 이 위젯이 스스로 끝내며 알린 것이라 할 일이 없다 */
    if (ViewModel && ViewModel->GetPlaying() && !bPlaying)
    {
        Play(ViewModel->GetMonsterKind());
    }
}

void UROPWidgetAlertKill::Play(EROPMonsterKind MonsterKind)
{
    const FROPAlertKillIcon* KindIcon = KindIcons.Find(MonsterKind);
    UTexture2D* Icon = KindIcon ? KindIcon->Icon.Get() : nullptr;
    UTexture2D* IconBackground = KindIcon ? KindIcon->Background.Get() : nullptr;

    /* 아이콘 : 크기는 위젯에 배치한 그대로 (텍스처 크기에 맞추지 않는다) */
    if (Img_Icon)
    {
        if (Icon)
        {
            Img_Icon->SetBrushFromTexture(Icon, false);
        }
        Img_Icon->SetVisibility(Icon ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }
    if (Img_BG)
    {
        if (IconBackground)
        {
            Img_BG->SetBrushFromTexture(IconBackground, false);
        }
        Img_BG->SetVisibility(IconBackground ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }

    /* 글자 : 브러시 머티리얼을 동적 인스턴스로 바꿔 글자 그림을 넣는다 (위젯 애니메이션의 머티리얼 트랙도 같은 인스턴스를 움직인다) */
    if (Img_Text_FX && TitleTexture)
    {
        if (UMaterialInstanceDynamic* TextMaterial = Img_Text_FX->GetDynamicMaterial())
        {
            TextMaterial->SetTextureParameterValue(TitleTextureParameterName, TitleTexture);
        }
    }

    SetVisibility(ESlateVisibility::HitTestInvisible);
    bPlaying = true;

    if (AlertSound)
    {
        UGameplayStatics::PlaySound2D(this, AlertSound);
    }

    if (Ani_Start)
    {
        PlayAnimation(Ani_Start);
    }
    else
    {
        /* 연출이 없으면 바로 끝낸다 (ViewModel의 bPlaying이 켜진 채 남지 않게) */
        Finish();
    }
}

void UROPWidgetAlertKill::HandleStartFinished()
{
    Finish();
}

void UROPWidgetAlertKill::Finish()
{
    if (!bPlaying)
    {
        return;
    }

    bPlaying = false;
    SetVisibility(ESlateVisibility::Collapsed);

    if (ViewModel)
    {
        ViewModel->NotifyFinished();
    }
}
