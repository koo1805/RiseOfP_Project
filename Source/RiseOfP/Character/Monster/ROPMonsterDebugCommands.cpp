// 몬스터 스킬 테스트용 콘솔 명령 (출시 빌드 제외)

#include <CoreMinimal.h>

#if !UE_BUILD_SHIPPING

#include <AbilitySystem/Abilities/Monster/ROPGA_MonsterComboAttack.h>
#include <Character/Components/ROPActionGroupComponent.h>
#include <Character/Monster/AIController/ROPAIController.h>
#include <Character/Monster/ROPMonsterBase.h>
#include <Data/MonsterSkill/ROPMonsterSkillData.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>

#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <Engine/Engine.h>
#include <Engine/World.h>
#include <EngineUtils.h>
#include <GameFramework/PlayerController.h>
#include <HAL/IConsoleManager.h>

namespace ROPMonsterDebug
{
    // 번호로 부르는 스킬 (알레키노 P2 충격파)
    const TCHAR* const WaveSkills[] =
    {
        TEXT("ArlecchinoP2_Skill_01_2_New"),        // 1 : Fan240 (-45도)
        TEXT("ArlecchinoP2_Skill_07_1_New"),        // 2 : Fan240 (+45도)
        TEXT("ArlecchinoP1P2_Skill_07_3_New_2"),    // 3 : Fan240
        TEXT("ArlecchinoP1P2_Skill_10_2_New"),      // 4 : Fan240
        TEXT("ArlecchinoP1P2_Skill_11_1_New"),      // 5 : Fan60
        TEXT("ArlecchinoP2_Skill_11_New_2"),        // 6 : Fan60 2번
        TEXT("ArlecchinoP2_Skill_09_New_1"),        // 7 : Fan360
        TEXT("ArlecchinoP2_Skill_17_New_4"),        // 8 : Fan360 (8.4초 뒤)
    };

    // 콘솔은 클라이언트 월드에서 불릴 수 있음 -> 같은 프로세스의 서버 월드를 찾음
    UWorld* FindServerWorld()
    {
        if (nullptr == GEngine)
        {
            return nullptr;
        }

        for (const FWorldContext& Context : GEngine->GetWorldContexts())
        {
            UWorld* World = Context.World();
            if (World && World->IsGameWorld() && World->GetNetMode() != NM_Client)
            {
                return World;
            }
        }
        return nullptr;
    }

    // 이 동작의 몽타주를 가진 몬스터와 가장 가까운 플레이어를 찾음
    bool FindMonsterAndTarget(UWorld* World, FName ActionName, AROPMonsterBase*& OutMonster, APawn*& OutTarget)
    {
        double BestDistSq = TNumericLimits<double>::Max();

        for (TActorIterator<AROPMonsterBase> It(World); It; ++It)
        {
            const UROPActionGroupComponent* ActionGroup = UROPGameplayFunctionLibrary::GetActionGroupComponent(*It);
            if (It->IsDownedOrDead() || nullptr == ActionGroup || !ActionGroup->GetMontage(ActionName))
            {
                continue;
            }

            for (FConstPlayerControllerIterator PCIt = World->GetPlayerControllerIterator(); PCIt; ++PCIt)
            {
                APawn* Pawn = PCIt->IsValid() ? PCIt->Get()->GetPawn() : nullptr;
                if (nullptr == Pawn || UROPGameplayFunctionLibrary::IsDownedOrDead(Pawn))
                {
                    continue;
                }

                const double DistSq = FVector::DistSquared(It->GetActorLocation(), Pawn->GetActorLocation());
                if (DistSq < BestDistSq)
                {
                    BestDistSq = DistSq;
                    OutMonster = *It;
                    OutTarget = Pawn;
                }
            }
        }

        return nullptr != OutMonster && nullptr != OutTarget;
    }

    // 콤보 어빌리티 핸들 -> 없으면 테스트용으로 부여
    FGameplayAbilitySpecHandle GetComboAbility(UAbilitySystemComponent* ASC)
    {
        for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
        {
            if (Spec.Ability && Spec.Ability->IsA<UROPGA_MonsterComboAttack>())
            {
                return Spec.Handle;
            }
        }

        UClass* AbilityClass = LoadClass<UROPGA_MonsterComboAttack>(nullptr,
            TEXT("/Game/Data/Abilities/Monster/BPGA_MonsterComboAttack.BPGA_MonsterComboAttack_C"));
        if (nullptr == AbilityClass)
        {
            return FGameplayAbilitySpecHandle();
        }
        return ASC->GiveAbility(FGameplayAbilitySpec(AbilityClass, 1));
    }

    void UseSkill(const TArray<FString>& Args)
    {
        if (Args.IsEmpty())
        {
            for (int32 Index = 0; Index < UE_ARRAY_COUNT(WaveSkills); ++Index)
            {
                UE_LOG(LogROPAbility, Display, TEXT("ROP.Debug.UseMonsterSkill %d : %s"), Index + 1, WaveSkills[Index]);
            }
            return;
        }

        // 번호 또는 스킬 이름 (DA_Skill_ 뺀 이름), 두 번째 값은 폴더
        FString SkillName = Args[0];
        if (SkillName.IsNumeric())
        {
            const int32 Index = FCString::Atoi(*SkillName) - 1;
            if (Index < 0 || Index >= UE_ARRAY_COUNT(WaveSkills))
            {
                UE_LOG(LogROPAbility, Warning, TEXT("MonsterSkill : number must be 1 ~ %d"), UE_ARRAY_COUNT(WaveSkills));
                return;
            }
            SkillName = WaveSkills[Index];
        }

        const FString Folder = Args.IsValidIndex(1) ? Args[1] : FString(TEXT("Arlecchino_Boss"));
        const FString Path = FString::Printf(TEXT("/Game/Data/MonsterSkill/%s/DA_Skill_%s.DA_Skill_%s"), *Folder, *SkillName, *SkillName);
        const UROPMonsterSkillData* Skill = LoadObject<UROPMonsterSkillData>(nullptr, *Path);
        UWorld* World = FindServerWorld();
        if (nullptr == Skill || nullptr == World)
        {
            UE_LOG(LogROPAbility, Warning, TEXT("MonsterSkill : no skill data or server world (%s)"), *Path);
            return;
        }

        AROPMonsterBase* Monster = nullptr;
        APawn* Target = nullptr;
        if (false == FindMonsterAndTarget(World, Skill->ActionName, Monster, Target))
        {
            UE_LOG(LogROPAbility, Warning, TEXT("MonsterSkill : no monster with action %s (or no player)"), *Skill->ActionName.ToString());
            return;
        }

        UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Monster);
        const FGameplayAbilitySpecHandle Handle = ASC ? GetComboAbility(ASC) : FGameplayAbilitySpecHandle();
        if (false == Handle.IsValid())
        {
            UE_LOG(LogROPAbility, Warning, TEXT("MonsterSkill : no combo ability (%s)"), *GetNameSafe(Monster));
            return;
        }

        // AI가 끼어들지 않게 멈추고, 하던 스킬을 끊고, 플레이어를 보게 함
        if (AROPAIController* AIController = Cast<AROPAIController>(Monster->GetController()))
        {
            AIController->StopAI();
        }
        ASC->CancelAbilityHandle(Handle);

        const FVector ToTarget = Target->GetActorLocation() - Monster->GetActorLocation();
        Monster->SetActorRotation(FRotator(0.0, ToTarget.Rotation().Yaw, 0.0));

        FGameplayEventData EventData = UROPGA_MonsterComboAttack::MakeSkillEventData(Skill, Target);
        EventData.Instigator = Monster;
        const bool bStarted = ASC->TriggerAbilityFromGameplayEvent(Handle, ASC->AbilityActorInfo.Get(),
            ROPGameplayTags::Event_Ability_MonsterSkill, &EventData, *ASC);

        UE_LOG(LogROPAbility, Display, TEXT("MonsterSkill : %s -> %s (Skill : %s, %s)"),
            *GetNameSafe(Monster), *GetNameSafe(Target), *SkillName, bStarted ? TEXT("Started") : TEXT("Failed"));
    }

    FAutoConsoleCommand UseSkillCommand(
        TEXT("ROP.Debug.UseMonsterSkill"),
        TEXT("Force a monster skill on the server. ROP.Debug.UseMonsterSkill <1~8 or skill name> [folder]"),
        FConsoleCommandWithArgsDelegate::CreateStatic(&UseSkill));
}

#endif