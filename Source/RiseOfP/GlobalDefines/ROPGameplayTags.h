// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "NativeGameplayTags.h"

namespace ROPGameplayTags
{
#pragma region [Input Tags]
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input);

    /* Native 입력들(이동, 컨트롤러(카메라) 회전 등) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Native);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Native_Move);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Native_Look);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Native_QuickSlot_Upper);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Native_QuickSlot_Lower);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Native_GameMenu);

    /* Ability 입력들 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Ability);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Ability_Sprint);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Ability_SwitchWeapon);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Ability_Guard);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Ability_Dodge);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Ability_Attack_Light);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Ability_Attack_Heavy);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Ability_QuickSlot_Use);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Ability_TargetLock);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Ability_TargetLock_Switch);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Ability_Interact);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Ability_SelfRevive);
    /* 페이블아츠 (원작 F / 패드 Y). 날 페이블아츠 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Ability_FableArt);
    /* 가드 키를 누른 채 누른 페이블아츠 (손잡이 페이블). 입력 매핑의 코드 액션 트리거가 일반 페이블아츠 입력과 구분해 준다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Ability_FableHandle);
    /* 리전암 (원작 PC 왼쪽 Ctrl / 패드 LT). 누르면 차지, 일찍 떼면 짧은 공격 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Ability_LegionArm);
#pragma endregion

#pragma region [Monster]
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Monster);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Monster_Ability);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Monster_Ability_BasicAttack);

    /* 몬스터 스킬 세트의 후보 목록 이름 (UROPMonsterSkillSetData::Lists 키) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Monster_SkillList);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Monster_SkillList_Normal);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Monster_SkillList_Special);
#pragma endregion

#pragma region [Ability]
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability);
    /* 행동 : 캐릭터가 스스로 하는 것. 기절·사망·피격 등 Reaction이 통째로 취소·차단한다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Action);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Action_Sprint);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Action_SwitchWeapon);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Action_Guard);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Action_Attack);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Action_Attack_Combo);
    /* 리전암 (UROPGA_PlayerLegionArm). Attack 아래라 공격을 끊는 것(회피, 낙하)이 리전암도 끊는다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Action_Attack_LegionArm);
    /* 회피(대시) (UROPGA_Dodge) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Action_Dodge);
    /* 상호작용 어빌리티 (실행 중 State.Action.Interact). 종류별 하위 태그 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Action_Interact);
    /* 기절한 동료 소생 (살려 주는 쪽) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Action_Interact_Revive);
    /* 별바라기 사용 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Action_Interact_Stargazer);
    /* 리전 암 공작 기계 사용 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Action_Interact_LegionArmMachine);
    /* NPC 대화 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Action_Interact_NPC);
    /* 아이템 줍기 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Action_Interact_ItemPickup);
    /* 보물 상자 열기 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Action_Interact_TreasureChest);
    /* 보스방 입구의 막에 상호작용 (UROPGA_EnterBossGate) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Action_Interact_BossGate);
    /* 몬스터 등장(UROPGA_MonsterOpening) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Action_MonsterOpening);
    /* 퀵슬롯 아이템 사용(UROPGA_QuickSlotUse) : 기절 / 소생 / 상호작용이 끊고 막도록 Ability.Action 아래에 둔다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Action_Item);
    /* 페이블아츠 (UROPGA_PlayerFableArt, 실행 중 State.UseAbility.FableArt) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Action_FableArt);

    /* 모드 : 켜 두는 상태. 행동과 따로 끊을지 정한다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Mode);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Mode_TargetLock);

    /* 반응 : 몸에 일어나는 일. Action을 끊는 쪽 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Reaction);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Reaction_HealthDepleted);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Reaction_Revived);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Reaction_Death);
    /* 기절 중 스스로 일어나기 (기절 상태에서 발동하므로 Action이 아니라 Reaction 아래) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Reaction_SelfRevive);
    /* 피격 리액션 : 공격에 맞아 경직·넉백 등 (기절·사망 중에는 발동하지 않음) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Reaction_Hit);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Reaction_WirePulled);
    /* 낙하 : 바닥이 없어져 떨어지는 동안 (UROPGA_Falling) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Reaction_Falling);
    /* 착지 : 낙하 뒤 바닥에 닿았을 때의 착지 동작 (UROPGA_Land) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Reaction_Land);
    /* 비무장 구역에서 무기 넣고 꺼내기 (UROPGA_Peace) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Peace);
    /* 보스방 입장 동작 (UROPGA_BossEntryWalk / UROPGA_BossEntryFollow. 서버가 발동시킨다) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Reaction_BossEntry);
    /* 보스 페이즈 전환 때 플레이어를 정해진 자리에 다시 세움 (UROPGA_BossPhaseReset. 서버가 발동시킨다) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Reaction_BossPhaseReset);
    /* 맵 이동 연출 : 앉으며 사라짐 / 나타나며 일어섬 (UROPGA_TravelDeparture / UROPGA_TravelArrival. 서버가 발동시킨다) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Reaction_Travel);
    /* 낙하 피해 : 착지·낙사 때 서버가 피해를 계산해 적용 (UROPGA_FallDamage, 서버 전용) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Reaction_FallDamage);
#pragma endregion

#pragma region [State]
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Sprint);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Sprint_InputPress);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Sprint_Block);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Sprint_Block_Exhausted);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Sprint_Sprinting);
    /* 방금까지 질주 중이었음 (질주 공격 시작 조건). ASC에는 붙지 않는다 —
       플레이어 콤보 공격이 시작 동작을 고를 때만 캐릭터 태그 사본에 더한다 (UROPGA_PlayerComboAttack::ResolveStartAction) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Sprint_Recent);
    /* 스태미나 자연 회복 정지 (몽타주의 "Stamina Regen Block (ROP)" 구간 동안 콤보 어빌리티가 적용하는 GE_StaminaRegenBlock이 부여한다. GE_StaminaRegen이 이 태그가 있으면 멈춘다) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Stamina);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Stamina_RegenBlock);
    /* 가드 리게인 감소 대기 (가드로 쌓일 때마다 GE_GuardRegainDecayDelay가 부여한다. GE_GuardRegainDecay가 이 태그가 있으면 멈춘다) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_GuardRegain);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_GuardRegain_DecayDelay);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Guard);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Guard_InputPress);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Guard_Guarding);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Action);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Action_WeaponSwitch);
    /* 상호작용 중. State.Action 아래라 공격·무기 교체가 막히고 질주·가드 상태가 꺼진다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Action_Interact);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Action_Item);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Action_Item_PulseCell);
    /* 이동 제한 상태. Immobile = 이동·회전 불가 (이동 컴포넌트가 감시) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Movement);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Movement_Immobile);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_UseAbility);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_UseAbility_Attack);
    /* 회피 중 (UROPGA_Dodge 실행 중, ActivationOwnedTags). State.UseAbility 아래라 가드 / 질주 상태가 꺼진다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_UseAbility_Dodge);
    /* 페이블아츠 중 (ActivationOwnedTags). State.UseAbility 아래라 가드 / 질주 상태가 꺼진다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_UseAbility_FableArt);
    /* 반응 중 : 의지와 무관하게 몸에 일어나는 일을 겪는 동안 (Ability.Reaction 어빌리티가 붙임).
       State.Action(걸으며 하는 행동)·State.UseAbility(직접 쓴 전신 동작)와 구분되는 가지. 행동 어빌리티는 이 가지를 발동 차단에 넣는다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Reaction);
    /* 낙하 중 (UROPGA_Falling 실행 중, ActivationOwnedTags) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Reaction_Falling);
    /* 착지 동작 중 (UROPGA_Land 실행 중, ActivationOwnedTags) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Reaction_Landing);
    /* 보스방 입장 동작 중 (막을 걸어서 통과하거나, 무릎 꿇고 기다리다 안쪽에서 일어나는 동안). 이동 컴포넌트가 이 태그 동안 서버가 먼저 시작한 몽타주의 위치 차이를 한도 안에서 받아들인다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Reaction_BossEntry);
    /* 보스 페이즈 전환으로 자리에 다시 서는 중 (화면이 검은 동안. 이동·행동 불가) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Reaction_BossPhaseReset);
    /* 맵 이동 연출 중 (출발·도착). HUD가 숨는다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Reaction_Travel);
    /* 일어나는 중 : 소생되어 일어나는 몽타주 동안 (UROPGA_Revived) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Reaction_GettingUp);
    /* 피격 반응 동작 중 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Reaction_Hit);
    /* 퍼펫 스트링에 끌려오는 중. State.Reaction.Hit의 하위라 몬스터 AI가 피격 중과 똑같이 멈춘다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Reaction_Hit_WirePulled);
    /* 다운으로 넘어짐 / 누워 있는 중 (UROPGA_HitReact 다운 단계, 루즈 태그). 이때 다운이 아닌 히트는 움찔만 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Reaction_Down);
    /* 무적 (서버가 GE로 부여, 모든 클라이언트에 복제). 피격 판정이 맞는 순간에 본다.
       종류별 하위 태그 : Dodge = 회피 몽타주의 무적 구간 (타격 데이터의 bIgnoreDodge가 무시할 수 있는 무적).
       임시 이름 : 판정 담당과 합의되면 바꾼다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Invulnerable);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Invulnerable_Dodge);
    /* 뒤로 회피하는 중 (잠금 없는 뒤 대시, 뒤 구르기). 회피 -> 공격의 시작 동작을 고를 때 쓴다 (원작 E_BACK_DASH) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Dodge_Back);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_TargetLock);
    /* 표식 : 공격에 맞아 남은 표시 (서버가 맞은 쪽에 GE로 부여, 모든 클라이언트에 복제. 건 사람은 GE의 Instigator).
       RoseSword.Blade / Handle = 장미검 페이블아츠 날 / 손잡이가 남기는 장미 표식 (원작 발사체 Rosesword_Fable_BLD / HND) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Mark);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Mark_RoseSword_Blade);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Mark_RoseSword_Handle);

    // 무기 형태 변환 (변형 대검 : 펼친 형태일 때 붙는다. 형태 GE가 부여)
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Weapon_Transform);

    /* 버프 : GE가 부여하는 지속 효과의 표시.
       ConsumeOnMeleeHit = 근접 타격을 한 번 맞히면 사라지는 버프 (플레이어 콤보 어빌리티가 타격 직후 이 태그를 부여하는 GE를 지운다)
       Fable.StaminaUp / Fable.Resolve = 변형 대검 형태 변환 버프 (원작 Fable_Buff_StaminaUp / Fable_Resolve) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Buff);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Buff_ConsumeOnMeleeHit);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Buff_Fable_StaminaUp);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Buff_Fable_Resolve);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Downed);
    /* 기절 몽타주가 끝나 자리 잡음 (로컬 루즈 태그, 서버·조작 중인 클라이언트 각각). 이때부터 셀프 소생 가능. 기절이 끝나면 뗀다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Downed_Settled);
    /* 제자리 기절 : 쓰러짐 몽타주의 루트 이동을 쓰지 않는다 (낙사로 되돌려진 자리에서 쓰러질 때. 이동 컴포넌트가 배율 0으로 둔다) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Downed_InPlace);
    /* 동료가 일으키는 중 (서버가 소생 Ability 동안 기절한 쪽 ASC에 붙이고 모두에게 복제). 셀프 소생·다른 동료의 소생을 막는다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Downed_BeingRevived);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Dead);
    /* 몬스터 등장 중 (UROPGA_MonsterOpening 실행 중, ActivationOwnedTags) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Opening);
    /* 비무장 구역(호텔 안)에 있는 동안. 구역 볼륨이 서버에서 GE로 붙이고, 무기를 넣고 전투 행동을 막는 기준이 된다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Peace);

    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Monster_Fury);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Monster_Groggy);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Monster_Power);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Monster_Pulse);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Monster_TakeDamage);

    /* 쓰러진 방향 (체력 0 처리 Ability가 정한다). 몽타주 접미사 : Front = _F(앞에서 맞아 위를 보고 쓰러짐), Back = _B(엎드려 쓰러짐).
       기절 중 ASC에 붙고(소생 Ability가 읽고 뗀다), 사망 이벤트의 TargetTags에도 실린다.
       State.Downed 아래에 두지 않는다 (State.Downed 부모 검사에 걸려 일어난 뒤에도 기절로 판정되기 때문) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_FallDirection);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_FallDirection_Front);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_FallDirection_Back);

    /* 피격 몽타주를 막는 상태 (서버 판정용 루즈 태그, 복제 안 함).
       SuperArmor = 모든 피격 몽타주 막음 (히트 데이터 bIgnoreSuperArmor면 뚫림) / 원작 ActionStateInfo SuperArmor
       Immune.HitAction.* = 모션 종류별 면역 / 원작 ImmuneInfo _hit_action_dmg_stand·knock_back·down_away_up·down_drag_stamp
       Immune.Tough = 강인도가 깎이지 않음(4-4), Immune.EndureAnim = 움찔 애디티브도 안 함(4-5) / 원작 Immune_Tough, Ignore_Endure_Anim
       붙이는 곳 : 몽타주 구간 State Tags (ROP), 몬스터 스킬 데이터 ImmuneTags */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_SuperArmor);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Immune);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Immune_HitAction);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Immune_HitAction_Stand);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Immune_HitAction_KnockBack);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Immune_HitAction_DownAwayUp);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Immune_HitAction_DownDragStamp);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Immune_Tough);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Immune_EndureAnim);
#pragma endregion

#pragma region [InputWindow]
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(InputWindow);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(InputWindow_Reserve);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(InputWindow_Apply);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(InputWindow_Apply_Attack);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(InputWindow_Apply_Attack_Light);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(InputWindow_Apply_Attack_Heavy);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(InputWindow_Apply_Attack_Charge);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(InputWindow_Apply_Link);
    /* 회피(대시) 입력 적용 구간 (원작 ApplyInput_Dash). 이 구간이 열려 있으면 실행 중인 동작을 끊고 회피할 수 있다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(InputWindow_Apply_Dodge);
    /* 연속 회피(구르기) 입력 적용 구간 (원작 ApplyInput_DoubleDash). 대시 초반의 짧은 구간. 이때 회피를 누르면 구르기로 이어진다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(InputWindow_Apply_DoubleDodge);
    /* 가드 입력 적용 구간 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(InputWindow_Apply_Guard);
    /* 페이블아츠 입력 적용 구간 (원작 ApplyInput_Frenzy). 일반 공격·대시 중이면 끊고 페이블아츠로, 페이블아츠 중이면 다음 타로 넘어간다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(InputWindow_Apply_FableArt);
    /* 손잡이 페이블아츠 입력 적용 구간 (원작 AllowInput_FableHandle). 이 구간이 열려 있으면 실행 중인 동작을 끊고 손잡이 페이블아츠를 쓸 수 있다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(InputWindow_Apply_FableHandle);
    /* 리전암 입력 적용 구간 (원작 ApplyInput_SlaveArm). 일반 공격·대시 중이면 끊고 리전암으로, 리전암 중이면 다음 타로 넘어간다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(InputWindow_Apply_LegionArm);
    /* 리전암 키를 계속 누르고 있는지 보는 구간. 누름이 아니라 눌려 있는 상태로 넘어간다 (퍼펫 스트링 : 누르고 있으면 끌어오지 않고 날아간다) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(InputWindow_Apply_LegionArmHold);
    /* 리전암 키를 떼었는지 보는 구간. 떼어져 있는 상태로 넘어간다 (퍼펫 스트링 : 떼었으면 끌어온다) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(InputWindow_Apply_LegionArmRelease);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(InputWindow_Apply_LegionArmRepulse);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(InputWindow_Apply_LegionArmSmash);
    /* 몽타주가 끝까지 재생된 순간 (몽타주에 노티파이로 놓지 않는다). 콤보 표에서 입력 없이 이 구간을 단 연결 = 끝나면 이어 재생할 동작 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(InputWindow_Apply_MontageEnd);
    /* 서버가 정하는 몽타주 끝 연결의 결정 시점 (몽타주에 이 태그의 입력 구간 노티파이를 놓는다. 입력과는 무관).
       이 구간이 열리는 순간 조건이 충족돼 있지 않으면 몽타주 끝을 기다리지 않고 바로 조건 없는 연결(실패 쪽)로 넘어간다.
       조건이 충족돼 있으면 몽타주를 끝까지 재생한 뒤 이어 간다. (원작 장미검 페이블 3타의 ApplyCommmand RoseSword_HitCheck 시점) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(InputWindow_Apply_FollowUpCheck);
    /* 이동 허용 구간 (원작 AllowInput_Move). 이 구간이 열려 있을 때 이동 입력이 있으면 실행 중인 동작을 끝내고 평소 이동으로 돌아간다.
       (넘어갈 다음 동작이 없다는 점이 Apply 구간과 다르다. UROPCharacterMovementComponent의 Move Cancel 참고) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(InputWindow_Allow);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(InputWindow_Allow_Move);
#pragma endregion

#pragma region [Combo]
    /* 콤보 표 종류 (액션 그룹 UROPActionGroupData::ComboTables의 키). 콤보 어빌리티는 자기 ComboTableTag의 표만 읽는다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Combo);
    /* 일반 공격 콤보 (플레이어 약·강·차지 공격, 몬스터 스킬 연결) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Combo_Attack);
    /* 페이블아츠 콤보 (입력 Input.Ability.FableArt) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Combo_FableArt);
    /* 리전암 콤보 (입력 Input.Ability.LegionArm). 액션 그룹이 아니라 리전암 아이템의 동작 데이터에 있다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Combo_LegionArm);
#pragma endregion

#pragma region [DefenseWindow]
    /* 방어 구간의 종류. InputWindow와 같이 ASC에 붙지 않고 구간을 구분하는 이름으로만 쓴다.
       몽타주의 방어 구간 노티파이(UROPAnimNotifyState_DefenseWindow)에 지정하고,
       서버의 방어 구간 기록(UROPDefenseWindowComponent)이 이 태그로 구간을 남긴다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(DefenseWindow);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(DefenseWindow_Dodge);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(DefenseWindow_Guard);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(DefenseWindow_Parry);
#pragma endregion

#pragma region [Data]
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Stat);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Stat_Common);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Stat_Common_Health);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Stat_Common_AttackPower);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Stat_Common_Defense);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Stat_Common_Tough);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Stat_Common_ToughRestore);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Stat_Common_ToughRecoveryDelay);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Stat_Player);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Stat_Player_Stamina);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Stat_Player_Fable);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Stat_Player_GuardRegain);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Stat_Monster);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Stat_Monster_GroggyGauge);
    /* 피해량 (피해 GE의 SetByCaller) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Damage);
    /* 회복량 비율 -> 최대 체력 비율 (회복 GE의 SetByCaller) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_HealRatio);
    /* 페이블 증감량 (GE_FableGain의 SetByCaller, 충전 양수 / 페이블아츠 소모 음수) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Fable_Gain);
    /* 리전 게이지 증감량 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Legion_Gain);
    /* 재화 아이템 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Currency);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Currency_Amount);
    /* 강화 보너스 (강화 GE의 SetByCaller) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Growth);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Growth_MaxHealth);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Growth_MaxStamina);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Growth_MaxLegionGauge);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Growth_Defense);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Growth_MaxGuardRegain);
#pragma endregion

#pragma region [Event]
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Character);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Character_Stamina);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Character_Stamina_Exhausted);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Character_Movement);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Character_Movement_SprintStart);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Character_Movement_SprintEnd);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Character_Movement_GuardStart);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Character_Movement_GuardEnd);
    /* 낙하 시작 : 바닥까지 일정 높이 이상인 낙하가 시작됨 (이동 컴포넌트가 보냄) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Character_Movement_FallStart);
    /* 착지 : 낙하 뒤 바닥에 닿음. EventMagnitude = 떨어진 높이(cm) (이동 컴포넌트가 보냄) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Character_Movement_Landed);
    /* 낙사 : 맵 밖(KillZ / KillZVolume)으로 떨어져 마지막 안전 지점으로 되돌려짐 (플레이어 캐릭터가 서버에서 보냄) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Character_Movement_FellOut);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Character_Health);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Character_Health_Depleted);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Character_Death);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Character_Revive);
    /* 보스방 입장 시작 (서버 GameMode → 플레이어) → 입장 동작 Ability 발동. OptionalObject = 막(AROPBossGate).
       Walk = 막에 상호작용한 플레이어 : 막을 걸어서 통과 (UROPGA_BossEntryWalk) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Character_BossEntry);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Character_BossEntry_Walk);
    /* Follow = 나머지 플레이어 : 무릎 꿇고 기다리다 안쪽에서 일어남 (UROPGA_BossEntryFollow). EventMagnitude = 등장 지점 번호(0부터) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Character_BossEntry_Follow);
    /* 보스 페이즈 전환 : 이 자리에 다시 서라 (서버 게임모드 → 각 플레이어. OptionalObject = 설 자리 컴포넌트) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Character_BossPhaseReset);
    /* 맵 이동 연출 시작 (서버 → 각 플레이어). Depart = 떠나기 전 앉으며 사라짐, Arrive = 도착해서 나타나며 일어섬 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Character_Travel);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Character_Travel_Depart);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Character_Travel_Arrive);
    /* 공격이 맞고 데미지가 확정됨 (서버) → 피격 리액션 Ability 발동. ContextHandle = 피격 모션·방향·시간 (FROPGameplayEffectContext) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Character_Hit);
    /* 퍼펫 스트링에 맞아 끌려온다 (서버). Instigator = 당기는 캐릭터, OptionalObject = 퍼펫 스트링 액터. UROPGA_WirePulled가 받는다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Character_WirePulled);
    /* 기절 몽타주 끝 노티파이가 보낸다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Character_Downed_Settled);

    /* 어빌리티 실행 중 조작 중인 클라이언트가 서버의 같은 어빌리티로 보내는 이벤트 (SendClientEventToServer) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Ability);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Ability_Combo);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Ability_Combo_Advance);
    /* 서버 -> 조작 중인 클라이언트 : 몽타주 끝에서 이어 갈 동작을 서버가 정했다 (서버만 아는 조건으로 갈리는 연결. FROPComboFollowUpPayload) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Ability_Combo_FollowUp);
    /* 표식 기폭 (UROPAnimNotify_DetonateMark, 서버) : OptionalObject = 보낸 노티파이 (표식 태그 / 히트 데이터 행 / 반경) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Ability_Mark_Detonate);
    /* 회피 중 다시 회피 / 구르기 요청 (조작 중인 클라이언트 -> 서버의 같은 어빌리티. FROPDodgeChainPayload) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Ability_Dodge_Chain);
    /* 별바라기 사용을 끝냄 (조작 중인 클라이언트 → 서버의 UROPGA_UseStargazer) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Ability_Stargazer_Close);
    /* 리전 암 교체 요청 (조작 중인 클라이언트 → 서버의 UROPGA_UseLegionArmMachine. Payload = FROPLegionArmExchangePayload) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Ability_LegionArmMachine_Exchange);
    /* NPC 상호작용에 대한 연출을 위한 태그 (플레이어 몽타주 재생용) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Ability_NPC_StartAction);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Ability_NPC_EndAction);
    /* 보스방 입장 : 통과 몽타주의 노티파이(Gameplay Event (ROP))가 보낸다 → 서버의 통과 Ability가 받아 막에 알린다.
       WallOpen = 손이 막에 닿는 순간, WalkerInside = 안쪽에 들어선 순간 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Ability_BossEntry);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Ability_BossEntry_WallOpen);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Ability_BossEntry_WalkerInside);
    /* 무기를 넣고 꺼내는 몽타주에서 무기가 손에서 사라지거나 나타나는 시점의 노티파이 (UROPGA_Peace) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Ability_Peace_SwitchWeapon);
    /* 별바라기에서 고른 지역으로 출발 준비를 요청 (조작 중인 클라이언트 → 서버의 UROPGA_UseStargazer. Payload = FROPTravelDestinationId) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Ability_Stargazer_Depart);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Ability_Item);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Ability_Item_UseItem);
    /* 보물 상자 : 여는 몽타주에서 뚜껑이 열리는 시점 (노티파이가 보낸다) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Ability_TreasureChest_Open);
    /* 투사체 발사 (UROPAnimNotify_FireProjectile, 서버) : OptionalObject = 보낸 노티파이, OptionalObject2 = 메시 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Ability_Projectile_Fire);
    /* 퍼펫 스트링이 줄을 쏘는 순간 (발사 몽타주의 Gameplay Event 노티파이). UROPGA_PuppetString이 받는다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Ability_LegionArm_LaunchWire);
    /* 줄에 끌려 날아갈 방향과 거리 (조작 중인 클라이언트 → 서버의 UROPGA_PuppetString. Payload = FROPWireFlyPayload) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Ability_LegionArm_WireFly);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Ability_LegionArm_WireHit);
    /* 몬스터 스킬(콤보) 발동 이벤트 (UROPGA_MonsterComboAttack의 트리거). 데이터 : Target = 대상, TargetData = 시작 동작 이름 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Ability_MonsterSkill);
    /* 몬스터 등장 Ability 발동 (MakeOpeningEventData : OptionalObject = 등장 몽타주, Target = 이미 있는 대상) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Ability_MonsterOpening);

    /* 몽타주의 입력 구간 노티파이(UROPAnimNotifyState_InputWindow)가 구간이 열리고 닫힐 때 보내는 이벤트.
       어떤 구간인지는 이벤트 데이터의 InstigatorTags(InputWindow.*), 보낸 몽타주는 OptionalObject로 온다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_InputWindow);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_InputWindow_Open);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_InputWindow_Close);

    /* 상호작용 이벤트. 상호작용 대상(IROPInteractableInterface)이 돌려주는 태그이자 실제 상호작용 어빌리티의 트리거.
       이벤트 데이터 : Instigator = 상호작용하는 캐릭터, Target = 상호작용 대상 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Interact);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Interact_Revive);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Interact_Stargazer);
    /* 출발 준비 중 : 시작한 플레이어가 별바라기를 다시 사용하면 출발을 취소한다 (하위 태그라 같은 사용 Ability가 발동한다) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Interact_Stargazer_CancelDeparture);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Interact_ItemPickup);
    /* 보물 상자 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Interact_TreasureChest);
    /* 리전 암 공작 기계(AROPLegionArmMachine)를 사용한다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Interact_LegionArmMachine);
    /* NPC에게 말을 건다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Interact_NPC);
    /* 보스방 입구의 막(AROPBossGate)에 상호작용했다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Interact_BossGate);
    /* 막 앞에 있지만 아직 입장할 수 없다 (전원이 모이지 않음). 안내 문구만 바뀌고, 받는 Ability가 없어 눌러도 아무 일이 없다.
       BossGate의 하위 태그로 두지 않는다 (하위 태그면 입장 상호작용 Ability가 같이 발동한다) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Interact_BossGateNotReady);

    /* AI 이벤트 (몬스터 ASC에 보낸다).
       Opening.Wake = 등장 대기 중인 몬스터를 깨운다 (대상 발견·피격 등). Event.Ability.MonsterOpening 아래에 두지 않는다
       (이벤트 발동 Ability는 상위 태그로 올라가며 찾으므로 깨우기 이벤트가 등장 Ability를 새로 발동시킬 수 있다) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_AI);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_AI_Opening);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_AI_Opening_Wake);

    /* 소켓 도형 공격 판정 노티파이(ROPAnimNotifyState_HitCheck)가 서버에서 구간 시작과 끝에 보내는 이벤트
       노티파이는 OptionalObject, 메시 컴포넌트는 OptionalObject2
       히트 태스크는 Event.HitCheck(부모) 하나로 Open / Close를 같이 받음 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_HitCheck);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_HitCheck_Open);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_HitCheck_Close);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_HitCheck_Repulse);

    /* 스태미나 회복 정지 구간 (UROPAnimNotifyState_StaminaRegenBlock, 서버) : OptionalObject = 보낸 몽타주 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_StaminaRegenBlock);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_StaminaRegenBlock_Open);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_StaminaRegenBlock_Close);

    /* 방어 구간 (UROPAnimNotifyState_DefenseWindow) : 구간 종류는 InstigatorTags(DefenseWindow.*), 보낸 몽타주는 OptionalObject */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_DefenseWindow);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_DefenseWindow_Open);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_DefenseWindow_Close);
#pragma endregion

#pragma region [Item]
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Categories);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Categories_Equipment);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Categories_Equipment_Weapon);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Categories_Equipment_LegionArm);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Categories_Equipment_Costume);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Categories_Equipment_Costume_Body);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Categories_Equipment_Costume_Head);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Categories_Equipment_Costume_Eyewear);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Categories_Consumable);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Categories_Consumable_Basic);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Categories_Consumable_Basic_PulseCell);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Categories_Consumable_Basic_Grinder);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Categories_Consumable_Throwable);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Categories_Consumable_General);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Categories_Consumable_General_FableCatalyst);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Categories_Consumable_General_LegionMagazine);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Categories_Consumable_Ergo);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Categories_Consumable_Ergo_S);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Categories_Consumable_Ergo_M);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Categories_Consumable_Ergo_L);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Categories_Consumable_Ergo_XL);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_EquipmentSlots);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_EquipmentSlots_Weapons);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_EquipmentSlots_Weapons_1);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_EquipmentSlots_Weapons_2);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_EquipmentSlots_WeaponSub);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_EquipmentSlots_LegionArm);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_EquipmentSlots_LegionArm_1);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_EquipmentSlots_Costume);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_EquipmentSlots_Costume_Body);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_EquipmentSlots_Costume_Body_1);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_EquipmentSlots_Costume_Head);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_EquipmentSlots_Costume_Head_1);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_EquipmentSlots_Costume_Eyewear);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_EquipmentSlots_Costume_Eyewear_1);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_EquipmentSlots_QuickSlots);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_EquipmentSlots_QuickSlots_UpperSlots);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_EquipmentSlots_QuickSlots_UpperSlots_1);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_EquipmentSlots_QuickSlots_UpperSlots_2);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_EquipmentSlots_QuickSlots_UpperSlots_3);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_EquipmentSlots_QuickSlots_LowerSlots);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_EquipmentSlots_QuickSlots_LowerSlots_1);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_EquipmentSlots_QuickSlots_LowerSlots_2);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_EquipmentSlots_QuickSlots_LowerSlots_3);
#pragma endregion
    
#pragma region [Curreny]
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Currency);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Currency_Ergo);
#pragma endregion
    
#pragma region [Growth]
    /* 강화 스탯 (생명력, 지구력, 적재량, 동력, 기술, 진보) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Growth);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Growth_Stat);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Growth_Stat_Vitality);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Growth_Stat_Vigor);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Growth_Stat_Capacity);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Growth_Stat_Motivity);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Growth_Stat_Technique);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Growth_Stat_Advance);
#pragma endregion

#pragma region [Damage]
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Type);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Type_Physical);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Type_Physical_Slash);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Type_Physical_Strike);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Type_Physical_Pierce);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Type_Element);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Type_Element_Fire);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Type_Element_Electric);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Type_Element_Acid);
    /* 낙하 피해 (피해 GE Spec에 동적으로 붙는다). Heavy = 강착지 높이 이상, OutOfWorld = 낙사 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Type_Fall);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Type_Fall_Heavy);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Type_Fall_OutOfWorld);
#pragma endregion

#pragma region [UI]
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(UI);
    /* 메뉴 항목. 메뉴 종류(별바라기, NPC 등)별 하위 태그 아래에 항목을 둔다. 메뉴에서 고르면 이 태그가 전달된다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(UI_Menu);
    /* 별바라기 메뉴 항목 (AROPStargazer::MenuEntries의 ActionTag) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(UI_Menu_Stargazer);
    /* 다른 지역으로 이동한다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(UI_Menu_Stargazer_Travel);
    /* 리전 암 공작 기계 메뉴 항목 (AROPLegionArmMachine::MenuEntries의 ActionTag) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(UI_Menu_LegionArmMachine);
    /* 리전 암을 교체한다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(UI_Menu_LegionArmMachine_Exchange);
    /* NPC 메뉴 항목 (AROPNPCBase::MenuEntries의 ActionTag) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(UI_Menu_NPC);
    /* 나간다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(UI_Menu_NPC_Leave);
    /* 특정 NPC의 상호작용에 대한 태그 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(UI_Menu_NPC_Sophia);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(UI_Menu_NPC_Sophia_Upgrade);
#pragma endregion

#pragma region [HitZone]
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(HitZone);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(HitZone_Part);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(HitZone_Part_Head);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(HitZone_Part_Torso);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(HitZone_Part_Arm);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(HitZone_Part_Leg);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(HitZone_Part_WeakPoint);
#pragma endregion

#pragma region [HitFx]
    /* 피격 FX 큐에 실어 보내는 상황 표시 : 일반 가드로 막음 (없으면 그대로 맞음) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(HitFx_Event_Guard);
    /* 일반 가드로 막았지만 가드가 깨짐 (HitFx.Event.Guard에 덧붙는 하위 태그) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(HitFx_Event_Guard_Break);
    /* 일반 가드로 강한 공격(GuardAttackType Strong / Heavy)을 막음 (HitFx.Event.Guard에 덧붙는 하위 태그) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(HitFx_Event_Guard_Strong);
    /* 퍼펙트 가드로 막음 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(HitFx_Event_PerfectGuard);
    /* 퓨리 공격을 퍼펙트 가드로 막음 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(HitFx_Event_PerfectGuard_Fury);
    /* 피격 FX 큐에 실어 보내는 선택 : 맞은 캐릭터가 움찔한다 (방향 = NormalizedMagnitude 오른쪽, RawMagnitude 앞) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(HitFx_Option_Additive);
    /* 피격 FX 큐에 실어 보내는 선택 : FX는 띄우지 않는다 (움찔만) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(HitFx_Option_NoFx);
    /* 피격 FX 큐에 실어 보내는 선택 : 이 타격으로 쓰러졌다 (기절·사망) -> 막타 소리를 덧붙인다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(HitFx_Option_Dead);
#pragma endregion

#pragma region [GameplayCue]
    /* 피격 움찔 애디티브 (BS_Endure). 서버가 맞은 캐릭터 ASC로 실행 -> 각 클라이언트가 PlayHitAdditive
       파라미터 : Normal = (오른쪽, 앞, 0) 피격 방향, RawMagnitude = 재생 속도 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Character_HitAdditive);
    /* 퍼펙트 가드 성공 (이펙트·사운드·카메라 흔들림). Location = 막은 위치 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Character_PerfectGuard);
    /* 퓨리 공격을 퍼펙트 가드 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Character_PerfectGuard_Fury);
    /* 장미 표식 폭발 (날 페이블 마무리). 한 번 실행하는 큐 : Location = 폭발 중심, RawMagnitude = 반경(cm). 대상(표식이 붙어 있던 캐릭터)의 ASC에서 실행한다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Mark_RoseSword_Explode);
    /* 장미 표식 폭발 (손잡이 페이블). 원작은 FX 없이 소리만 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Mark_RoseSword_ExplodeHandle);
    /* 피격 FX (타격이 확정될 때 서버가 맞은 캐릭터 ASC에서 실행). 클라이언트가 피격 FX 표를 보고 FX를 고른다 : Location = 맞은 지점, Normal = 공격 쪽 방향, GameplayEffectLevel = 세기, AggregatedSourceTags = 공격 종류 (+ HitFx.Event.Guard) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Character_HitFx);
    // 스태미나 버프의 오른팔 녹색 기운 (버프 GE가 유지하는 동안 켜짐)
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Buff_Fable_StaminaUp);
    /* 기본 소모품(펄스전지) 충전. 실제로 수량이 늘어난 플레이어의 ASC에서 서버가 한 번 실행 (몸 빛남, 입자, 본인에게만 충전음) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Item_Recharge);
#pragma endregion
}
