#include "ROPGameplayTags.h"

namespace ROPGameplayTags
{
    //입력 Tag들 정의
#pragma region [Input Tags]
    UE_DEFINE_GAMEPLAY_TAG(Input, "Input");

    /* Native 입력들(이동, 컨트롤러(카메라) 회전 등) */
    UE_DEFINE_GAMEPLAY_TAG(Input_Native, "Input.Native");
    UE_DEFINE_GAMEPLAY_TAG(Input_Native_Move, "Input.Native.Move");
    UE_DEFINE_GAMEPLAY_TAG(Input_Native_Look, "Input.Native.Look");

    /* Ability 입력들 */
    UE_DEFINE_GAMEPLAY_TAG(Input_Ability, "Input.Ability");
    UE_DEFINE_GAMEPLAY_TAG(Input_Ability_Sprint, "Input.Ability.Sprint");
    UE_DEFINE_GAMEPLAY_TAG(Input_Ability_SwitchWeapon, "Input.Ability.SwitchWeapon");
    UE_DEFINE_GAMEPLAY_TAG(Input_Ability_Guard, "Input.Ability.Guard");
    UE_DEFINE_GAMEPLAY_TAG(Input_Ability_Attack_Light, "Input.Ability.Attack.Light");
    UE_DEFINE_GAMEPLAY_TAG(Input_Ability_Attack_Heavy, "Input.Ability.Attack.Heavy");
    UE_DEFINE_GAMEPLAY_TAG(Input_Ability_QuickSlot_Use, "Input.Ability.QuickSlot.Use");
    UE_DEFINE_GAMEPLAY_TAG(Input_Ability_TargetLock, "Input.Ability.TargetLock");
    UE_DEFINE_GAMEPLAY_TAG(Input_Ability_TargetLock_Switch, "Input.Ability.TargetLock.Switch");
#pragma endregion

#pragma region [Monster]
    UE_DEFINE_GAMEPLAY_TAG(Monster, "Monster");
    UE_DEFINE_GAMEPLAY_TAG(Monster_Ability, "Monster.Ability");
    UE_DEFINE_GAMEPLAY_TAG(Monster_Ability_BasicAttack, "Monster.Ability.BasicAttack");
#pragma endregion

#pragma region [Ability]
    UE_DEFINE_GAMEPLAY_TAG(Ability, "Ability");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Sprint, "Ability.Sprint");
    UE_DEFINE_GAMEPLAY_TAG(Ability_SwitchWeapon, "Ability.SwitchWeapon");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Guard, "Ability.Guard");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Attack, "Ability.Attack");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Attack_Combo, "Ability.Attack.Combo");
    UE_DEFINE_GAMEPLAY_TAG(Ability_TargetLock, "Ability.TargetLock");
#pragma endregion

#pragma region [State]
    UE_DEFINE_GAMEPLAY_TAG(State, "State");
    UE_DEFINE_GAMEPLAY_TAG(State_Sprint, "State.Sprint");
    UE_DEFINE_GAMEPLAY_TAG(State_Sprint_InputPress, "State.Sprint.InputPress");
    UE_DEFINE_GAMEPLAY_TAG(State_Sprint_Block, "State.Sprint.Block");
    UE_DEFINE_GAMEPLAY_TAG(State_Sprint_Block_Exhausted, "State.Sprint.Block.Exhausted");
    UE_DEFINE_GAMEPLAY_TAG(State_Sprint_Sprinting, "State.Sprint.Sprinting");
    UE_DEFINE_GAMEPLAY_TAG(State_Guard, "State.Guard");
    UE_DEFINE_GAMEPLAY_TAG(State_Guard_InputPress, "State.Guard.InputPress");
    UE_DEFINE_GAMEPLAY_TAG(State_Guard_Guarding, "State.Guard.Guarding");
    UE_DEFINE_GAMEPLAY_TAG(State_Action, "State.Action");
    UE_DEFINE_GAMEPLAY_TAG(State_Action_WeaponSwitch, "State.Action.WeaponSwitch");
    UE_DEFINE_GAMEPLAY_TAG(State_UseAbility, "State.UseAbility");
    UE_DEFINE_GAMEPLAY_TAG(State_UseAbility_Attack, "State.UseAbility.Attack");
    UE_DEFINE_GAMEPLAY_TAG(State_TargetLock, "State.TargetLock");
#pragma endregion

#pragma region [InputWindow]
    UE_DEFINE_GAMEPLAY_TAG(InputWindow, "InputWindow");
    UE_DEFINE_GAMEPLAY_TAG(InputWindow_Reserve, "InputWindow.Reserve");
    UE_DEFINE_GAMEPLAY_TAG(InputWindow_Apply, "InputWindow.Apply");
    UE_DEFINE_GAMEPLAY_TAG(InputWindow_Apply_Attack, "InputWindow.Apply.Attack");
    UE_DEFINE_GAMEPLAY_TAG(InputWindow_Apply_Attack_Light, "InputWindow.Apply.Attack.Light");
    UE_DEFINE_GAMEPLAY_TAG(InputWindow_Apply_Attack_Heavy, "InputWindow.Apply.Attack.Heavy");
    UE_DEFINE_GAMEPLAY_TAG(InputWindow_Apply_Attack_Charge, "InputWindow.Apply.Attack.Charge");
    UE_DEFINE_GAMEPLAY_TAG(InputWindow_Apply_Link, "InputWindow.Apply.Link");
#pragma endregion

#pragma region [Data]
    UE_DEFINE_GAMEPLAY_TAG(Data, "Data");
    UE_DEFINE_GAMEPLAY_TAG(Data_Stat, "Data.Stat");
    UE_DEFINE_GAMEPLAY_TAG(Data_Stat_Common, "Data.Stat.Common");
    UE_DEFINE_GAMEPLAY_TAG(Data_Stat_Common_Health, "Data.Stat.Common.Health");
    UE_DEFINE_GAMEPLAY_TAG(Data_Stat_Common_AttackPower, "Data.Stat.Common.AttackPower");
    UE_DEFINE_GAMEPLAY_TAG(Data_Stat_Common_Defense, "Data.Stat.Common.Defense");
    UE_DEFINE_GAMEPLAY_TAG(Data_Stat_Player, "Data.Stat.Player");
    UE_DEFINE_GAMEPLAY_TAG(Data_Stat_Player_Stamina, "Data.Stat.Player.Stamina");
    UE_DEFINE_GAMEPLAY_TAG(Data_Stat_Player_Fable, "Data.Stat.Player.Fable");
    UE_DEFINE_GAMEPLAY_TAG(Data_Stat_Monster, "Data.Stat.Monster");
    UE_DEFINE_GAMEPLAY_TAG(Data_Stat_Monster_GroggyGauge, "Data.Stat.Monster.GroggyGauge");
#pragma endregion

#pragma region [Event]
    UE_DEFINE_GAMEPLAY_TAG(Event, "Event");
    UE_DEFINE_GAMEPLAY_TAG(Event_Character, "Event.Character");
    UE_DEFINE_GAMEPLAY_TAG(Event_Character_Stamina, "Event.Character.Stamina");
    UE_DEFINE_GAMEPLAY_TAG(Event_Character_Stamina_Exhausted, "Event.Character.Stamina.Exhausted");
    UE_DEFINE_GAMEPLAY_TAG(Event_Character_Movement, "Event.Character.Movement");
    UE_DEFINE_GAMEPLAY_TAG(Event_Character_Movement_SprintStart, "Event.Character.Movement.SprintStart");
    UE_DEFINE_GAMEPLAY_TAG(Event_Character_Movement_SprintEnd, "Event.Character.Movement.SprintEnd");
    UE_DEFINE_GAMEPLAY_TAG(Event_Character_Movement_GuardStart, "Event.Character.Movement.GuardStart");
    UE_DEFINE_GAMEPLAY_TAG(Event_Character_Movement_GuardEnd, "Event.Character.Movement.GuardEnd");

    UE_DEFINE_GAMEPLAY_TAG(Event_Ability, "Event.Ability");
    UE_DEFINE_GAMEPLAY_TAG(Event_Ability_Combo, "Event.Ability.Combo");
    UE_DEFINE_GAMEPLAY_TAG(Event_Ability_Combo_Advance, "Event.Ability.Combo.Advance");
    UE_DEFINE_GAMEPLAY_TAG(Event_Ability_MonsterSkill, "Event.Ability.MonsterSkill");

    UE_DEFINE_GAMEPLAY_TAG(Event_InputWindow, "Event.InputWindow");
    UE_DEFINE_GAMEPLAY_TAG(Event_InputWindow_Open, "Event.InputWindow.Open");
    UE_DEFINE_GAMEPLAY_TAG(Event_InputWindow_Close, "Event.InputWindow.Close");
#pragma endregion

#pragma region [Item]
    UE_DEFINE_GAMEPLAY_TAG(Item, "Item");
    UE_DEFINE_GAMEPLAY_TAG(Item_Categories, "Item.Categories");
    UE_DEFINE_GAMEPLAY_TAG(Item_Categories_Equipment, "Item.Categories.Equipment");
    UE_DEFINE_GAMEPLAY_TAG(Item_Categories_Equipment_Weapon, "Item.Categories.Equipment.Weapon");
    UE_DEFINE_GAMEPLAY_TAG(Item_Categories_Equipment_LegionArm, "Item.Categories.Equipment.LegionArm");
    UE_DEFINE_GAMEPLAY_TAG(Item_Categories_Consumable, "Item.Categories.Consumable");
    UE_DEFINE_GAMEPLAY_TAG(Item_Categories_Consumable_PulseCell, "Item.Categories.Consumable.PulseCell");
    UE_DEFINE_GAMEPLAY_TAG(Item_EquipmentSlots, "Item.EquipmentSlots");
    UE_DEFINE_GAMEPLAY_TAG(Item_EquipmentSlots_Weapons, "Item.EquipmentSlots.Weapons");
    UE_DEFINE_GAMEPLAY_TAG(Item_EquipmentSlots_Weapons_1, "Item.EquipmentSlots.Weapons.1");
    UE_DEFINE_GAMEPLAY_TAG(Item_EquipmentSlots_Weapons_2, "Item.EquipmentSlots.Weapons.2");
    UE_DEFINE_GAMEPLAY_TAG(Item_EquipmentSlots_LegionArm, "Item.EquipmentSlots.LegionArm");
    UE_DEFINE_GAMEPLAY_TAG(Item_EquipmentSlots_LegionArm_1, "Item.EquipmentSlots.LegionArm.1");
#pragma endregion
}