// 몬스터 디버그 콘솔 명령 (출시 빌드 제외)

#include <CoreMinimal.h>

#if !UE_BUILD_SHIPPING

#include <AbilitySystem/Abilities/Monster/ROPGA_MonsterComboAttack.h>
#include <Character/Components/ROPActionGroupComponent.h>
#include <Character/Components/ROPMonsterSkillComponent.h>
#include <Character/Monster/AIController/ROPAIController.h>
#include <Character/Monster/ROPMonsterBase.h>
#include <Data/MonsterSkill/ROPMonsterSkillData.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>

#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <AI/Defines/ROPAIConsts.h>
#include <AI/Defines/ROPAIStructs.h>
#include <Animation/AnimInstance.h>
#include <Animation/AnimMontage.h>
#include <BehaviorTree/BehaviorTreeComponent.h>
#include <BehaviorTree/BlackboardComponent.h>
#include <BehaviorTree/BTNode.h>
#include <Components/CapsuleComponent.h>
#include <Components/SkeletalMeshComponent.h>
#include <DrawDebugHelpers.h>
#include <Engine/Engine.h>
#include <Engine/World.h>
#include <EngineUtils.h>
#include <GameFramework/PlayerController.h>
#include <HAL/IConsoleManager.h>
#include <NavigationData.h>
#include <NavigationSystem.h>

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

    static TAutoConsoleVariable<int32> CVarMonsterAI(
        TEXT("ROP.Debug.MonsterAI"), 0,
        TEXT("Show monster movement, target, navigation, chosen skill and BT state. 1: on, 0: off."));

    static FString GetMontageDebugText(const AROPMonsterBase& Monster)
    {
        const USkeletalMeshComponent* Mesh = Monster.GetMesh();
        const UAnimInstance* Anim = Mesh ? Mesh->GetAnimInstance() : nullptr;
        if (!Anim)
        {
            return TEXT("-");
        }

        // 여러 슬롯이 재생되면 실제 이동을 만드는 루트 모션 몽타주를 우선한다.
        const FAnimMontageInstance* RootMotion = Monster.GetRootMotionAnimMontageInstance();
        const UAnimMontage* Montage = RootMotion ? RootMotion->Montage.Get() : nullptr;
        if (!Montage || !Anim->Montage_IsPlaying(Montage))
        {
            Montage = Anim->GetCurrentActiveMontage();
        }
        if (!Montage || !Anim->Montage_IsPlaying(Montage))
        {
            return TEXT("-");
        }
        return FString::Printf(TEXT("x%.2f  %s"), Anim->Montage_GetEffectivePlayRate(Montage), *Montage->GetName());
    }

    struct FNavDebugSample
    {
        TWeakObjectPtr<AActor> Target;
        double NextUpdate = 0.0;
        FString Text;
    };

    static FString SampleNavigation(const AROPAIController& AI, const AROPMonsterBase& Monster, const AActor* Target)
    {
        const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(AI.GetWorld());
        const ANavigationData* Data = Nav ? Nav->GetNavDataForProps(AI.GetNavAgentPropertiesRef(), AI.GetNavAgentLocation()) : nullptr;
        if (!Data)
        {
            return TEXT("NavMesh NoData   PathExists -");
        }

        // 발밑 판정과 BT의 일반 경로 검사를 독립적으로 표시한다.
        auto OnMesh = [Nav, Data](const AActor& Actor)
        {
            const APawn* Pawn = Cast<APawn>(&Actor);
            const FVector Feet = Pawn ? Pawn->GetNavAgentLocation() : Actor.GetActorLocation();
            FNavLocation Point;
            return Nav->ProjectPointToNavigation(Feet, Point, FVector(10, 10, 50), Data)
                && FVector::DistSquared2D(Feet, Point.Location) <= 25.0
                && FMath::Abs(Feet.Z - Point.Location.Z) <= 50.0;
        };

        const TCHAR* Path = TEXT("-");
        if (Target)
        {
            const FPathFindingQuery Query(&AI, *Data, Monster.GetActorLocation(), Target->GetActorLocation());
            Path = Nav->TestPathSync(Query, EPathFindingMode::Regular) ? TEXT("O") : TEXT("X");
        }
        return FString::Printf(TEXT("NavMesh Self %s   Target %s   PathExists %s"),
            OnMesh(Monster) ? TEXT("O") : TEXT("X"), Target ? (OnMesh(*Target) ? TEXT("O") : TEXT("X")) : TEXT("-"), Path);
    }

    static void DrawMonsterAI(UWorld* World, ELevelTick TickType, float)
    {
        static TMap<TWeakObjectPtr<AROPMonsterBase>, FNavDebugSample> Samples;
        if (!CVarMonsterAI.GetValueOnGameThread())
        {
            if (!Samples.IsEmpty())
            {
                Samples.Empty();
            }
            return;
        }
        if (!World || !World->IsGameWorld() ||
            TickType == LEVELTICK_TimeOnly || World->GetNetMode() == NM_DedicatedServer ||
            !World->GetFirstLocalPlayerFromController())
        {
            return;
        }

        // PIE 클라이언트에는 AIController가 없어 같은 프로세스의 서버에서 읽는다.
        UWorld* AIWorld = World->GetNetMode() == NM_Client ? FindServerWorld() : World;
        for (auto It = Samples.CreateIterator(); It; ++It)
        {
            if (!It.Key().IsValid())
            {
                It.RemoveCurrent();
            }
        }
        const double Now = FPlatformTime::Seconds();
        for (TActorIterator<AROPMonsterBase> It(AIWorld ? AIWorld : World); It; ++It)
        {
            AROPMonsterBase* Monster = *It;
            if (!IsValid(Monster) || Monster->IsHidden())
            {
                continue;
            }

            const FVector Location = Monster->GetActorLocation();
            const AROPAIController* AI = Cast<AROPAIController>(Monster->GetController());
            const UBlackboardComponent* BB = AI ? AI->GetBlackboardComponent() : nullptr;
            const UBehaviorTreeComponent* Tree = AI ? Cast<UBehaviorTreeComponent>(AI->GetBrainComponent()) : nullptr;
            const UBTNode* Node = Tree && Tree->IsRunning() ? Tree->GetActiveNode() : nullptr;
            FString Home = TEXT("-");
            if (BB && BB->IsVectorValueSet(BBKey::HomeLocationKey))
            {
                const double Distance = FVector::Dist2D(Location, BB->GetValueAsVector(BBKey::HomeLocationKey));
                Home = FString::Printf(TEXT("%.0f cm"), Distance);
            }

            AActor* Target = BB ? Cast<AActor>(BB->GetValueAsObject(BBKey::TargetActorKey)) : nullptr;
            if (!IsValid(Target))
            {
                Target = nullptr;
            }
            FString TargetText = TEXT("TargetDist -   Angle -");
            if (Target)
            {
                TargetText = FString::Printf(TEXT("TargetDist %.2f cm   Angle %.2f deg"),
                    BB->GetValueAsFloat(BBKey::TargetDistanceKey), BB->GetValueAsFloat(BBKey::TargetAngleKey));
            }

            FString NavText = TEXT("NavMesh -   PathExists -");
            if (AI)
            {
                FNavDebugSample& Sample = Samples.FindOrAdd(Monster);
                if (Now >= Sample.NextUpdate || Sample.Target.Get() != Target || Sample.Target.IsStale())
                {
                    Sample.Target = Target;
                    Sample.NextUpdate = Now + 0.25;
                    Sample.Text = SampleNavigation(*AI, *Monster, Target);
                }
                NavText = Sample.Text;
            }

            const UROPMonsterSkillComponent* Skills = UROPGameplayFunctionLibrary::GetMonsterSkillComponent(Monster);
            const FROPSkillCandidate* Chosen = Skills ? Skills->GetChosenSkill() : nullptr;
            FString SkillText = TEXT("ChosenSkill -\nSkillRange -   InRange -");
            if (Chosen)
            {
                const UROPMonsterSkillData* Skill = Chosen->Skill.Get();
                const FString Max = Skill->DistanceMax > 0.f ? FString::Printf(TEXT("%.1f"), Skill->DistanceMax) : TEXT("inf");
                const TCHAR* Range = Skills->HasChosenSkillFor(Target)
                    ? (Skills->IsChosenSkillInRange(Target) ? TEXT("O") : TEXT("X")) : TEXT("OtherTarget");
                SkillText = FString::Printf(TEXT("ChosenSkill %s\nSkillRange %.1f~%s cm   InRange %s"),
                    *Skill->ActionName.ToString(), Skill->DistanceMin, *Max, Range);
            }
            const TCHAR* Fail = BB && BB->GetKeyID(BBKey::SkillRangeFailKey) != FBlackboard::InvalidKey
                ? (BB->GetValueAsBool(BBKey::SkillRangeFailKey) ? TEXT("True") : TEXT("False")) : TEXT("-");
            const FString Label = FString::Printf(TEXT("Speed %.0f cm/s   Home %s\nMontage %s\n%s\n%s\n%s\nbSkillRangeFail %s\nBT %s"),
                Monster->GetVelocity().Size2D(), *Home, *GetMontageDebugText(*Monster),
                *TargetText, *NavText, *SkillText, Fail,
                Node ? *Node->GetNodeName() : TEXT("-"));
            const float Height = Monster->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 45.f;
            DrawDebugString(World, Location + FVector(0.f, 0.f, Height), Label, nullptr, FColor::Cyan, 0.f, true);
        }
    }

    struct FMonsterAIDebugDisplay
    {
        FDelegateHandle TickHandle = FWorldDelegates::OnWorldPostActorTick.AddStatic(&DrawMonsterAI);

        ~FMonsterAIDebugDisplay()
        {
            FWorldDelegates::OnWorldPostActorTick.Remove(TickHandle);
        }
    };

    static FMonsterAIDebugDisplay MonsterAIDebugDisplay;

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
