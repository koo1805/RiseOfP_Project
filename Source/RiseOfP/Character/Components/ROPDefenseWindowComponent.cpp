// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPDefenseWindowComponent.h"
#include <Engine/World.h>
#include <Character/Components/ROPCharacterMovementComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>

UROPDefenseWindowComponent::UROPDefenseWindowComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

void UROPDefenseWindowComponent::BeginPlay()
{
    Super::BeginPlay();

    /* 기록은 서버에만 있다. 클라이언트 이동 시각이 되돌려질 때 기록의 시각도 같이 옮긴다 */
    if (HasOwnerAuthority())
    {
        if (UROPCharacterMovementComponent* MoveComp = GetOwnerMovementComponent())
        {
            TimeStampResetHandle = MoveComp->OnServerClientMoveTimeStampReset.AddUObject(this, &ThisClass::OnClientMoveTimeStampReset);
        }
    }
}

void UROPDefenseWindowComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (TimeStampResetHandle.IsValid())
    {
        if (UROPCharacterMovementComponent* MoveComp = GetOwnerMovementComponent())
        {
            MoveComp->OnServerClientMoveTimeStampReset.Remove(TimeStampResetHandle);
        }

        TimeStampResetHandle.Reset();
    }

    Records.Reset();

    Super::EndPlay(EndPlayReason);
}

#pragma region[Record]

void UROPDefenseWindowComponent::OpenDefenseWindow(const FGameplayTag& WindowTag)
{
    if (!WindowTag.IsValid() || !HasOwnerAuthority())
    {
        return;
    }

    const float Now = GetDefenseTimeNow();
    RefreshRecords(Now);

    AddOpenRecord(WindowTag, Now, Now);
}

void UROPDefenseWindowComponent::NotifyDefenseInputPressed(const FGameplayTag& WindowTag)
{
    if (!WindowTag.IsValid() || !HasOwnerAuthority())
    {
        return;
    }

    PressedWindowTag = WindowTag;
    PressedTime = GetDefenseTimeNow();
}

void UROPDefenseWindowComponent::OpenDefenseWindowFromInput(const FGameplayTag& WindowTag)
{
    if (!WindowTag.IsValid() || !HasOwnerAuthority())
    {
        return;
    }

    const float Now = GetDefenseTimeNow();
    RefreshRecords(Now);

    /* 방금 누른 키로 시작하는 구간이면 누른 시각부터. 오래전에 누른 키(동작이 끝나 저절로 이어진 방어)는 지금부터 */
    float StartTime = Now;
    if (PressedWindowTag == WindowTag)
    {
        const float Elapsed = Now - PressedTime;
        if (Elapsed > 0.f && Elapsed <= MaxInputBackdateTime)
        {
            StartTime = PressedTime;
        }

        PressedWindowTag = FGameplayTag();
    }

    AddOpenRecord(WindowTag, StartTime, Now);
}

void UROPDefenseWindowComponent::AddOpenRecord(const FGameplayTag& WindowTag, float StartTime, float Now)
{
    FDefenseWindowRecord& Record = Records.AddDefaulted_GetRef();
    Record.WindowTag = WindowTag;
    Record.StartTime = StartTime;
    Record.EndTime = Now;
    Record.bOpen = true;
}

void UROPDefenseWindowComponent::CloseDefenseWindow(const FGameplayTag& WindowTag, float ExtraTime)
{
    if (!WindowTag.IsValid() || !HasOwnerAuthority())
    {
        return;
    }

    const float Now = GetDefenseTimeNow();
    RefreshRecords(Now);

    /* 그 종류로 열려 있는 구간 중 가장 먼저 연 것 */
    for (FDefenseWindowRecord& Record : Records)
    {
        if (Record.bOpen && Record.WindowTag == WindowTag)
        {
            Record.bOpen = false;
            Record.EndTime = Now + FMath::Max(0.f, ExtraTime);
            return;
        }
    }
}

void UROPDefenseWindowComponent::RefreshRecords(float Now)
{
    /* 시각 기준이 바뀌었다 (첫 이동 패킷이 와서 월드 시각 → 클라이언트 이동 시각으로 바뀜).
       이전 기준의 시각과는 비교할 수 없으므로 닫힌 구간은 버리고, 열려 있는 구간은 지금 열린 것으로 다시 잡는다 */
    if (FMath::Abs(Now - LastRecordTime) > TimeJumpThreshold)
    {
        Records.RemoveAll([](const FDefenseWindowRecord& Record) { return !Record.bOpen; });

        for (FDefenseWindowRecord& Record : Records)
        {
            Record.StartTime = Now;
        }
    }

    LastRecordTime = Now;

    /* 오래된 닫힌 구간 삭제 */
    const float ExpireTime = Now - RecordLifetime;
    Records.RemoveAll([ExpireTime](const FDefenseWindowRecord& Record)
    {
        return !Record.bOpen && Record.EndTime < ExpireTime;
    });
}

void UROPDefenseWindowComponent::OnClientMoveTimeStampReset(float ResetAmount)
{
    /* 이후의 이동 시각은 ResetAmount만큼 작은 값으로 온다. 기록도 같은 양만큼 옮기면 앞뒤 관계가 그대로 유지된다 */
    for (FDefenseWindowRecord& Record : Records)
    {
        Record.StartTime -= ResetAmount;
        Record.EndTime -= ResetAmount;
    }

    LastRecordTime -= ResetAmount;
    PressedTime -= ResetAmount;
}

bool UROPDefenseWindowComponent::HasOwnerAuthority() const
{
    const AActor* OwnerActor = GetOwner();

    return OwnerActor && OwnerActor->HasAuthority();
}

UROPCharacterMovementComponent* UROPDefenseWindowComponent::GetOwnerMovementComponent() const
{
    return UROPGameplayFunctionLibrary::GetCharacterMovementComponent(GetOwner());
}

#pragma endregion

#pragma region[Query]

bool UROPDefenseWindowComponent::IsDefenseActive(FGameplayTag WindowTag) const
{
    if (!WindowTag.IsValid())
    {
        return false;
    }

    for (const FDefenseWindowRecord& Record : Records)
    {
        if (Record.bOpen && Record.WindowTag.MatchesTag(WindowTag))
        {
            return true;
        }
    }

    return false;
}

bool UROPDefenseWindowComponent::WasDefenseActiveAt(FGameplayTag WindowTag, float TimeStamp) const
{
    if (!WindowTag.IsValid())
    {
        return false;
    }

    for (const FDefenseWindowRecord& Record : Records)
    {
        if (!Record.WindowTag.MatchesTag(WindowTag) || TimeStamp < Record.StartTime)
        {
            continue;
        }

        /* 아직 열려 있는 구간은 끝이 정해지지 않았다 */
        if (Record.bOpen || TimeStamp <= Record.EndTime)
        {
            return true;
        }
    }

    return false;
}

float UROPDefenseWindowComponent::GetDefenseTimeNow() const
{
    /* 원격 플레이어의 캐릭터 : 서버가 지금 처리 중인 클라이언트 이동의 시각 */
    if (const UROPCharacterMovementComponent* MoveComp = GetOwnerMovementComponent())
    {
        float ClientMoveTimeStamp = 0.f;
        if (MoveComp->GetServerClientMoveTimeStamp(ClientMoveTimeStamp))
        {
            return ClientMoveTimeStamp;
        }
    }

    /* 서버가 직접 움직이는 캐릭터 */
    const UWorld* OwnerWorld = GetWorld();

    return OwnerWorld ? OwnerWorld->GetTimeSeconds() : 0.f;
}

#pragma endregion
