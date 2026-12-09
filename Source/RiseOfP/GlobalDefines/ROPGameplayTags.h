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

    /* Ability 입력들 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Ability);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Ability_Sprint);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Ability_SwitchWeapon);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Ability_Guard);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Ability_Attack_Light);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Ability_Attack_Heavy);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Ability_QuickSlot_Use);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Ability_TargetLock);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Ability_TargetLock_Switch);
#pragma endregion

#pragma region [Monster]
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Monster);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Monster_Ability);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Monster_Ability_BasicAttack);
#pragma endregion

#pragma region [Ability]
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Sprint);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_SwitchWeapon);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Guard);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Attack);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Attack_Combo);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_TargetLock);
#pragma endregion

#pragma region [State]
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Sprint);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Sprint_InputPress);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Sprint_Block);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Sprint_Block_Exhausted);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Sprint_Sprinting);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Guard);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Guard_InputPress);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Guard_Guarding);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Action);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Action_WeaponSwitch);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_UseAbility);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_UseAbility_Attack);
    /* 타겟잠금 중 (UROPGA_TargetLock). 이동 컴포넌트가 감시해 Focus 입력 플래그를 켠다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_TargetLock);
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
#pragma endregion

#pragma region [Data]
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Stat);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Stat_Common);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Stat_Common_Health);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Stat_Common_AttackPower);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Stat_Common_Defense);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Stat_Player);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Stat_Player_Stamina);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Stat_Player_Fable);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Stat_Monster);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Stat_Monster_GroggyGauge);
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

    /* 어빌리티 실행 중 조작 중인 클라이언트가 서버의 같은 어빌리티로 보내는 이벤트 (SendClientEventToServer) */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Ability);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Ability_Combo);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Ability_Combo_Advance);
    /* 몬스터 스킬(콤보) 발동 이벤트 (UROPGA_MonsterComboAttack의 트리거). 데이터 : Target = 대상, TargetData = 시작 동작 이름 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Ability_MonsterSkill);

    /* 몽타주의 입력 구간 노티파이(UROPAnimNotifyState_InputWindow)가 구간이 열리고 닫힐 때 보내는 이벤트.
       어떤 구간인지는 이벤트 데이터의 InstigatorTags(InputWindow.*), 보낸 몽타주는 OptionalObject로 온다 */
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_InputWindow);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_InputWindow_Open);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_InputWindow_Close);
#pragma endregion

#pragma region [Item]
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Categories);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Categories_Equipment);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Categories_Equipment_Weapon);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Categories_Equipment_LegionArm);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Categories_Consumable);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Categories_Consumable_PulseCell);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_EquipmentSlots);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_EquipmentSlots_Weapons);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_EquipmentSlots_Weapons_1);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_EquipmentSlots_Weapons_2);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_EquipmentSlots_LegionArm);
    RISEOFP_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_EquipmentSlots_LegionArm_1);
#pragma endregion

}