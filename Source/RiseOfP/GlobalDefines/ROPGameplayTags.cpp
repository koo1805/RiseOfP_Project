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
    UE_DEFINE_GAMEPLAY_TAG(Input_Native_QuickSlot_Upper, "Input.Native.QuickSlot.Upper");
    UE_DEFINE_GAMEPLAY_TAG(Input_Native_QuickSlot_Lower, "Input.Native.QuickSlot.Lower");
    UE_DEFINE_GAMEPLAY_TAG(Input_Native_GameMenu, "Input.Native.GameMenu");

    /* Ability 입력들 */
    UE_DEFINE_GAMEPLAY_TAG(Input_Ability, "Input.Ability");
    UE_DEFINE_GAMEPLAY_TAG(Input_Ability_Sprint, "Input.Ability.Sprint");
    UE_DEFINE_GAMEPLAY_TAG(Input_Ability_SwitchWeapon, "Input.Ability.SwitchWeapon");
    UE_DEFINE_GAMEPLAY_TAG(Input_Ability_Guard, "Input.Ability.Guard");
    UE_DEFINE_GAMEPLAY_TAG(Input_Ability_Dodge, "Input.Ability.Dodge");
    UE_DEFINE_GAMEPLAY_TAG(Input_Ability_Attack_Light, "Input.Ability.Attack.Light");
    UE_DEFINE_GAMEPLAY_TAG(Input_Ability_Attack_Heavy, "Input.Ability.Attack.Heavy");
    UE_DEFINE_GAMEPLAY_TAG(Input_Ability_QuickSlot_Use, "Input.Ability.QuickSlot.Use");
    UE_DEFINE_GAMEPLAY_TAG(Input_Ability_TargetLock, "Input.Ability.TargetLock");
    UE_DEFINE_GAMEPLAY_TAG(Input_Ability_TargetLock_Switch, "Input.Ability.TargetLock.Switch");
    UE_DEFINE_GAMEPLAY_TAG(Input_Ability_Interact, "Input.Ability.Interact");
    UE_DEFINE_GAMEPLAY_TAG(Input_Ability_SelfRevive, "Input.Ability.SelfRevive");
    UE_DEFINE_GAMEPLAY_TAG(Input_Ability_FableArt, "Input.Ability.FableArt");
    UE_DEFINE_GAMEPLAY_TAG(Input_Ability_FableHandle, "Input.Ability.FableHandle");
    UE_DEFINE_GAMEPLAY_TAG(Input_Ability_LegionArm, "Input.Ability.LegionArm");
#pragma endregion

#pragma region [Monster]
    UE_DEFINE_GAMEPLAY_TAG(Monster, "Monster");
    UE_DEFINE_GAMEPLAY_TAG(Monster_Ability, "Monster.Ability");
    UE_DEFINE_GAMEPLAY_TAG(Monster_Ability_BasicAttack, "Monster.Ability.BasicAttack");

    UE_DEFINE_GAMEPLAY_TAG(Monster_SkillList, "Monster.SkillList");
    UE_DEFINE_GAMEPLAY_TAG(Monster_SkillList_Normal, "Monster.SkillList.Normal");
    UE_DEFINE_GAMEPLAY_TAG(Monster_SkillList_Special, "Monster.SkillList.Special");
#pragma endregion

#pragma region [Ability]
    UE_DEFINE_GAMEPLAY_TAG(Ability, "Ability");
    /* 행동 : 캐릭터가 스스로 하는 것. 기절·사망·피격 등 Reaction이 통째로 취소·차단한다 */
    UE_DEFINE_GAMEPLAY_TAG(Ability_Action, "Ability.Action");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Action_Sprint, "Ability.Action.Sprint");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Action_SwitchWeapon, "Ability.Action.SwitchWeapon");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Action_Guard, "Ability.Action.Guard");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Action_Attack, "Ability.Action.Attack");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Action_Attack_Combo, "Ability.Action.Attack.Combo");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Action_Attack_LegionArm, "Ability.Action.Attack.LegionArm");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Action_Dodge, "Ability.Action.Dodge");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Action_Interact, "Ability.Action.Interact");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Action_Interact_Revive, "Ability.Action.Interact.Revive");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Action_Interact_Stargazer, "Ability.Action.Interact.Stargazer");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Action_Interact_LegionArmMachine, "Ability.Action.Interact.LegionArmMachine");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Action_Interact_NPC, "Ability.Action.Interact.NPC");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Action_Interact_ItemPickup, "Ability.Action.Interact.ItemPickup");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Action_Interact_TreasureChest, "Ability.Action.Interact.TreasureChest");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Action_Interact_BossGate, "Ability.Action.Interact.BossGate");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Action_MonsterOpening, "Ability.Action.MonsterOpening");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Action_Item, "Ability.Action.Item");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Action_FableArt, "Ability.Action.FableArt");

    /* 모드 : 켜 두는 상태. 행동과 따로 끊을지 정한다 */
    UE_DEFINE_GAMEPLAY_TAG(Ability_Mode, "Ability.Mode");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Mode_TargetLock, "Ability.Mode.TargetLock");

    /* 반응 : 몸에 일어나는 일. Action을 끊는 쪽 */
    UE_DEFINE_GAMEPLAY_TAG(Ability_Reaction, "Ability.Reaction");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Reaction_HealthDepleted, "Ability.Reaction.HealthDepleted");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Reaction_Revived, "Ability.Reaction.Revived");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Reaction_Death, "Ability.Reaction.Death");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Reaction_SelfRevive, "Ability.Reaction.SelfRevive");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Reaction_Hit, "Ability.Reaction.Hit");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Reaction_WirePulled, "Ability.Reaction.WirePulled");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Reaction_Falling, "Ability.Reaction.Falling");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Reaction_Land, "Ability.Reaction.Land");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Peace, "Ability.Peace");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Reaction_BossEntry, "Ability.Reaction.BossEntry");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Reaction_BossPhaseReset, "Ability.Reaction.BossPhaseReset");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Reaction_Travel, "Ability.Reaction.Travel");
    UE_DEFINE_GAMEPLAY_TAG(Ability_Reaction_FallDamage, "Ability.Reaction.FallDamage");
#pragma endregion

#pragma region [State]
    UE_DEFINE_GAMEPLAY_TAG(State, "State");
    UE_DEFINE_GAMEPLAY_TAG(State_Sprint, "State.Sprint");
    UE_DEFINE_GAMEPLAY_TAG(State_Sprint_InputPress, "State.Sprint.InputPress");
    UE_DEFINE_GAMEPLAY_TAG(State_Sprint_Block, "State.Sprint.Block");
    UE_DEFINE_GAMEPLAY_TAG(State_Sprint_Block_Exhausted, "State.Sprint.Block.Exhausted");
    UE_DEFINE_GAMEPLAY_TAG(State_Sprint_Sprinting, "State.Sprint.Sprinting");
    UE_DEFINE_GAMEPLAY_TAG(State_Sprint_Recent, "State.Sprint.Recent");
    UE_DEFINE_GAMEPLAY_TAG(State_Stamina, "State.Stamina");
    UE_DEFINE_GAMEPLAY_TAG(State_Stamina_RegenBlock, "State.Stamina.RegenBlock");
    UE_DEFINE_GAMEPLAY_TAG(State_GuardRegain, "State.GuardRegain");
    UE_DEFINE_GAMEPLAY_TAG(State_GuardRegain_DecayDelay, "State.GuardRegain.DecayDelay");
    UE_DEFINE_GAMEPLAY_TAG(State_Guard, "State.Guard");
    UE_DEFINE_GAMEPLAY_TAG(State_Guard_InputPress, "State.Guard.InputPress");
    UE_DEFINE_GAMEPLAY_TAG(State_Guard_Guarding, "State.Guard.Guarding");
    UE_DEFINE_GAMEPLAY_TAG(State_Action, "State.Action");
    UE_DEFINE_GAMEPLAY_TAG(State_Action_WeaponSwitch, "State.Action.WeaponSwitch");
    UE_DEFINE_GAMEPLAY_TAG(State_Action_Interact, "State.Action.Interact");
    UE_DEFINE_GAMEPLAY_TAG(State_Action_Item, "State.Action.Item");
    UE_DEFINE_GAMEPLAY_TAG(State_Action_Item_PulseCell, "State.Action.Item.PulseCell");
    UE_DEFINE_GAMEPLAY_TAG(State_Movement, "State.Movement");
    UE_DEFINE_GAMEPLAY_TAG(State_Movement_Immobile, "State.Movement.Immobile");
    UE_DEFINE_GAMEPLAY_TAG(State_UseAbility, "State.UseAbility");
    UE_DEFINE_GAMEPLAY_TAG(State_UseAbility_Attack, "State.UseAbility.Attack");
    UE_DEFINE_GAMEPLAY_TAG(State_UseAbility_Dodge, "State.UseAbility.Dodge");
    UE_DEFINE_GAMEPLAY_TAG(State_UseAbility_FableArt, "State.UseAbility.FableArt");
    UE_DEFINE_GAMEPLAY_TAG(State_Reaction, "State.Reaction");
    UE_DEFINE_GAMEPLAY_TAG(State_Reaction_Falling, "State.Reaction.Falling");
    UE_DEFINE_GAMEPLAY_TAG(State_Reaction_Landing, "State.Reaction.Landing");
    UE_DEFINE_GAMEPLAY_TAG(State_Reaction_BossEntry, "State.Reaction.BossEntry");
    UE_DEFINE_GAMEPLAY_TAG(State_Reaction_BossPhaseReset, "State.Reaction.BossPhaseReset");
    UE_DEFINE_GAMEPLAY_TAG(State_Reaction_Travel, "State.Reaction.Travel");
    UE_DEFINE_GAMEPLAY_TAG(State_Reaction_GettingUp, "State.Reaction.GettingUp");
    UE_DEFINE_GAMEPLAY_TAG(State_Reaction_Hit, "State.Reaction.Hit");
    UE_DEFINE_GAMEPLAY_TAG(State_Reaction_Hit_WirePulled, "State.Reaction.Hit.WirePulled");
    UE_DEFINE_GAMEPLAY_TAG(State_Reaction_Down, "State.Reaction.Down");
    UE_DEFINE_GAMEPLAY_TAG(State_Invulnerable, "State.Invulnerable");
    UE_DEFINE_GAMEPLAY_TAG(State_Invulnerable_Dodge, "State.Invulnerable.Dodge");
    UE_DEFINE_GAMEPLAY_TAG(State_Dodge_Back, "State.Dodge.Back");
    UE_DEFINE_GAMEPLAY_TAG(State_TargetLock, "State.TargetLock");
    UE_DEFINE_GAMEPLAY_TAG(State_Mark, "State.Mark");
    UE_DEFINE_GAMEPLAY_TAG(State_Mark_RoseSword_Blade, "State.Mark.RoseSword.Blade");
    UE_DEFINE_GAMEPLAY_TAG(State_Mark_RoseSword_Handle, "State.Mark.RoseSword.Handle");

    UE_DEFINE_GAMEPLAY_TAG(State_Weapon_Transform, "State.Weapon.Transform");
    UE_DEFINE_GAMEPLAY_TAG(State_Buff, "State.Buff");
    UE_DEFINE_GAMEPLAY_TAG(State_Buff_ConsumeOnMeleeHit, "State.Buff.ConsumeOnMeleeHit");
    UE_DEFINE_GAMEPLAY_TAG(State_Buff_Fable_StaminaUp, "State.Buff.Fable.StaminaUp");
    UE_DEFINE_GAMEPLAY_TAG(State_Buff_Fable_Resolve, "State.Buff.Fable.Resolve");
    UE_DEFINE_GAMEPLAY_TAG(State_Downed, "State.Downed");
    UE_DEFINE_GAMEPLAY_TAG(State_Downed_Settled, "State.Downed.Settled");
    UE_DEFINE_GAMEPLAY_TAG(State_Downed_InPlace, "State.Downed.InPlace");
    UE_DEFINE_GAMEPLAY_TAG(State_Downed_BeingRevived, "State.Downed.BeingRevived");
    UE_DEFINE_GAMEPLAY_TAG(State_Dead, "State.Dead");
    UE_DEFINE_GAMEPLAY_TAG(State_Opening, "State.Opening");
    UE_DEFINE_GAMEPLAY_TAG(State_Peace, "State.Peace");

    UE_DEFINE_GAMEPLAY_TAG(State_Monster_Fury, "State.Monster.Fury");
    UE_DEFINE_GAMEPLAY_TAG(State_Monster_Groggy, "State.Monster.Groggy");
    UE_DEFINE_GAMEPLAY_TAG(State_Monster_Power, "State.Monster.Power");
    UE_DEFINE_GAMEPLAY_TAG(State_Monster_Pulse, "State.Monster.Pulse");
    UE_DEFINE_GAMEPLAY_TAG(State_Monster_TakeDamage, "State.Monster.TakeDamage");
    UE_DEFINE_GAMEPLAY_TAG(State_Monster_FinalAttack, "State.Monster.FinalAttack");

    UE_DEFINE_GAMEPLAY_TAG(State_FallDirection, "State.FallDirection");
    UE_DEFINE_GAMEPLAY_TAG(State_FallDirection_Front, "State.FallDirection.Front");
    UE_DEFINE_GAMEPLAY_TAG(State_FallDirection_Back, "State.FallDirection.Back");
    UE_DEFINE_GAMEPLAY_TAG(State_SuperArmor, "State.SuperArmor");
    UE_DEFINE_GAMEPLAY_TAG(State_Immune, "State.Immune");
    UE_DEFINE_GAMEPLAY_TAG(State_Immune_HitAction, "State.Immune.HitAction");
    UE_DEFINE_GAMEPLAY_TAG(State_Immune_HitAction_Stand, "State.Immune.HitAction.Stand");
    UE_DEFINE_GAMEPLAY_TAG(State_Immune_HitAction_KnockBack, "State.Immune.HitAction.KnockBack");
    UE_DEFINE_GAMEPLAY_TAG(State_Immune_HitAction_DownAwayUp, "State.Immune.HitAction.DownAwayUp");
    UE_DEFINE_GAMEPLAY_TAG(State_Immune_HitAction_DownDragStamp, "State.Immune.HitAction.DownDragStamp");
    UE_DEFINE_GAMEPLAY_TAG(State_Immune_Tough, "State.Immune.Tough");
    UE_DEFINE_GAMEPLAY_TAG(State_Immune_EndureAnim, "State.Immune.EndureAnim");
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
    UE_DEFINE_GAMEPLAY_TAG(InputWindow_Apply_Dodge, "InputWindow.Apply.Dodge");
    UE_DEFINE_GAMEPLAY_TAG(InputWindow_Apply_DoubleDodge, "InputWindow.Apply.DoubleDodge");
    UE_DEFINE_GAMEPLAY_TAG(InputWindow_Apply_Guard, "InputWindow.Apply.Guard");
    UE_DEFINE_GAMEPLAY_TAG(InputWindow_Apply_FableArt, "InputWindow.Apply.FableArt");
    UE_DEFINE_GAMEPLAY_TAG(InputWindow_Apply_FableHandle, "InputWindow.Apply.FableHandle");
    UE_DEFINE_GAMEPLAY_TAG(InputWindow_Apply_LegionArm, "InputWindow.Apply.LegionArm");
    UE_DEFINE_GAMEPLAY_TAG(InputWindow_Apply_LegionArmHold, "InputWindow.Apply.LegionArmHold");
    UE_DEFINE_GAMEPLAY_TAG(InputWindow_Apply_LegionArmRelease, "InputWindow.Apply.LegionArmRelease");
    UE_DEFINE_GAMEPLAY_TAG(InputWindow_Apply_LegionArmRepulse, "InputWindow.Apply.LegionArmRepulse");
    UE_DEFINE_GAMEPLAY_TAG(InputWindow_Apply_LegionArmSmash, "InputWindow.Apply.LegionArmSmash");
    UE_DEFINE_GAMEPLAY_TAG(InputWindow_Apply_MontageEnd, "InputWindow.Apply.MontageEnd");
    UE_DEFINE_GAMEPLAY_TAG(InputWindow_Apply_FollowUpCheck, "InputWindow.Apply.FollowUpCheck");
    UE_DEFINE_GAMEPLAY_TAG(InputWindow_Allow, "InputWindow.Allow");
    UE_DEFINE_GAMEPLAY_TAG(InputWindow_Allow_Move, "InputWindow.Allow.Move");
#pragma endregion

#pragma region [Combo]
    UE_DEFINE_GAMEPLAY_TAG(Combo, "Combo");
    UE_DEFINE_GAMEPLAY_TAG(Combo_Attack, "Combo.Attack");
    UE_DEFINE_GAMEPLAY_TAG(Combo_FableArt, "Combo.FableArt");
    UE_DEFINE_GAMEPLAY_TAG(Combo_LegionArm, "Combo.LegionArm");
#pragma endregion

#pragma region [DefenseWindow]
    UE_DEFINE_GAMEPLAY_TAG(DefenseWindow, "DefenseWindow");
    UE_DEFINE_GAMEPLAY_TAG(DefenseWindow_Dodge, "DefenseWindow.Dodge");
    UE_DEFINE_GAMEPLAY_TAG(DefenseWindow_Guard, "DefenseWindow.Guard");
    UE_DEFINE_GAMEPLAY_TAG(DefenseWindow_Parry, "DefenseWindow.Parry");
#pragma endregion

#pragma region [Data]
    UE_DEFINE_GAMEPLAY_TAG(Data, "Data");
    UE_DEFINE_GAMEPLAY_TAG(Data_Stat, "Data.Stat");
    UE_DEFINE_GAMEPLAY_TAG(Data_Stat_Common, "Data.Stat.Common");
    UE_DEFINE_GAMEPLAY_TAG(Data_Stat_Common_Health, "Data.Stat.Common.Health");
    UE_DEFINE_GAMEPLAY_TAG(Data_Stat_Common_AttackPower, "Data.Stat.Common.AttackPower");
    UE_DEFINE_GAMEPLAY_TAG(Data_Stat_Common_Defense, "Data.Stat.Common.Defense");
    UE_DEFINE_GAMEPLAY_TAG(Data_Stat_Common_Tough, "Data.Stat.Common.Tough");
    UE_DEFINE_GAMEPLAY_TAG(Data_Stat_Common_ToughRestore, "Data.Stat.Common.ToughRestore");
    UE_DEFINE_GAMEPLAY_TAG(Data_Stat_Common_ToughRecoveryDelay, "Data.Stat.Common.ToughRecoveryDelay");
    UE_DEFINE_GAMEPLAY_TAG(Data_Stat_Player, "Data.Stat.Player");
    UE_DEFINE_GAMEPLAY_TAG(Data_Stat_Player_Stamina, "Data.Stat.Player.Stamina");
    UE_DEFINE_GAMEPLAY_TAG(Data_Stat_Player_Fable, "Data.Stat.Player.Fable");
    UE_DEFINE_GAMEPLAY_TAG(Data_Stat_Player_GuardRegain, "Data.Stat.Player.GuardRegain");
    UE_DEFINE_GAMEPLAY_TAG(Data_Stat_Monster, "Data.Stat.Monster");
    UE_DEFINE_GAMEPLAY_TAG(Data_Stat_Monster_GroggyGauge, "Data.Stat.Monster.GroggyGauge");
    UE_DEFINE_GAMEPLAY_TAG(Data_Damage, "Data.Damage");
    UE_DEFINE_GAMEPLAY_TAG(Data_HealRatio, "Data.HealRatio");
    UE_DEFINE_GAMEPLAY_TAG(Data_Fable_Gain, "Data.Fable.Gain");
    UE_DEFINE_GAMEPLAY_TAG(Data_Legion_Gain, "Data.Legion.Gain");
    UE_DEFINE_GAMEPLAY_TAG(Data_Currency, "Data.Currency");
    UE_DEFINE_GAMEPLAY_TAG(Data_Currency_Amount, "Data.Currency.Amount");
    UE_DEFINE_GAMEPLAY_TAG(Data_Growth, "Data.Growth");
    UE_DEFINE_GAMEPLAY_TAG(Data_Growth_MaxHealth, "Data.Growth.MaxHealth");
    UE_DEFINE_GAMEPLAY_TAG(Data_Growth_MaxStamina, "Data.Growth.MaxStamina");
    UE_DEFINE_GAMEPLAY_TAG(Data_Growth_MaxLegionGauge, "Data.Growth.MaxLegionGauge");
    UE_DEFINE_GAMEPLAY_TAG(Data_Growth_Defense, "Data.Growth.Defense");
    UE_DEFINE_GAMEPLAY_TAG(Data_Growth_MaxGuardRegain, "Data.Growth.MaxGuardRegain");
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
    UE_DEFINE_GAMEPLAY_TAG(Event_Character_Movement_FallStart, "Event.Character.Movement.FallStart");
    UE_DEFINE_GAMEPLAY_TAG(Event_Character_Movement_Landed, "Event.Character.Movement.Landed");
    UE_DEFINE_GAMEPLAY_TAG(Event_Character_Movement_FellOut, "Event.Character.Movement.FellOut");
    UE_DEFINE_GAMEPLAY_TAG(Event_Character_Health, "Event.Character.Health");
    UE_DEFINE_GAMEPLAY_TAG(Event_Character_Health_Depleted, "Event.Character.Health.Depleted");
    UE_DEFINE_GAMEPLAY_TAG(Event_Character_Death, "Event.Character.Death");
    UE_DEFINE_GAMEPLAY_TAG(Event_Character_Revive, "Event.Character.Revive");
    UE_DEFINE_GAMEPLAY_TAG(Event_Character_BossEntry, "Event.Character.BossEntry");
    UE_DEFINE_GAMEPLAY_TAG(Event_Character_BossEntry_Walk, "Event.Character.BossEntry.Walk");
    UE_DEFINE_GAMEPLAY_TAG(Event_Character_BossEntry_Follow, "Event.Character.BossEntry.Follow");
    UE_DEFINE_GAMEPLAY_TAG(Event_Character_BossPhaseReset, "Event.Character.BossPhaseReset");
    UE_DEFINE_GAMEPLAY_TAG(Event_Character_Travel, "Event.Character.Travel");
    UE_DEFINE_GAMEPLAY_TAG(Event_Character_Travel_Depart, "Event.Character.Travel.Depart");
    UE_DEFINE_GAMEPLAY_TAG(Event_Character_Travel_Arrive, "Event.Character.Travel.Arrive");
    UE_DEFINE_GAMEPLAY_TAG(Event_Character_Hit, "Event.Character.Hit");
    UE_DEFINE_GAMEPLAY_TAG(Event_Character_WirePulled, "Event.Character.WirePulled");
    UE_DEFINE_GAMEPLAY_TAG(Event_Character_Downed_Settled, "Event.Character.Downed.Settled");

    UE_DEFINE_GAMEPLAY_TAG(Event_Ability, "Event.Ability");
    UE_DEFINE_GAMEPLAY_TAG(Event_Ability_Combo, "Event.Ability.Combo");
    UE_DEFINE_GAMEPLAY_TAG(Event_Ability_Combo_Advance, "Event.Ability.Combo.Advance");
    UE_DEFINE_GAMEPLAY_TAG(Event_Ability_Combo_FollowUp, "Event.Ability.Combo.FollowUp");
    UE_DEFINE_GAMEPLAY_TAG(Event_Ability_Mark_Detonate, "Event.Ability.Mark.Detonate");
    UE_DEFINE_GAMEPLAY_TAG(Event_Ability_Dodge_Chain, "Event.Ability.Dodge.Chain");
    UE_DEFINE_GAMEPLAY_TAG(Event_Ability_Stargazer_Close, "Event.Ability.Stargazer.Close");
    UE_DEFINE_GAMEPLAY_TAG(Event_Ability_LegionArmMachine_Exchange, "Event.Ability.LegionArmMachine.Exchange");
    UE_DEFINE_GAMEPLAY_TAG(Event_Ability_NPC_StartAction, "Event.Ability.NPC.StartAction");
    UE_DEFINE_GAMEPLAY_TAG(Event_Ability_NPC_EndAction, "Event.Ability.NPC.EndAction");
    UE_DEFINE_GAMEPLAY_TAG(Event_Ability_BossEntry, "Event.Ability.BossEntry");
    UE_DEFINE_GAMEPLAY_TAG(Event_Ability_BossEntry_WallOpen, "Event.Ability.BossEntry.WallOpen");
    UE_DEFINE_GAMEPLAY_TAG(Event_Ability_BossEntry_WalkerInside, "Event.Ability.BossEntry.WalkerInside");
    UE_DEFINE_GAMEPLAY_TAG(Event_Ability_Peace_SwitchWeapon, "Event.Ability.Peace.SwitchWeapon");
    UE_DEFINE_GAMEPLAY_TAG(Event_Ability_Stargazer_Depart, "Event.Ability.Stargazer.Depart");
    UE_DEFINE_GAMEPLAY_TAG(Event_Ability_Item, "Event.Ability.Item");
    UE_DEFINE_GAMEPLAY_TAG(Event_Ability_Item_UseItem, "Event.Ability.Item.UseItem");
    UE_DEFINE_GAMEPLAY_TAG(Event_Ability_TreasureChest_Open, "Event.Ability.TreasureChest.Open");
    UE_DEFINE_GAMEPLAY_TAG(Event_Ability_Projectile_Fire, "Event.Ability.Projectile.Fire");
    UE_DEFINE_GAMEPLAY_TAG(Event_Ability_LegionArm_LaunchWire, "Event.Ability.LegionArm.LaunchWire");
    UE_DEFINE_GAMEPLAY_TAG(Event_Ability_LegionArm_WireFly, "Event.Ability.LegionArm.WireFly");
    UE_DEFINE_GAMEPLAY_TAG(Event_Ability_LegionArm_WireHit, "Event.Ability.LegionArm.WireHit");
    UE_DEFINE_GAMEPLAY_TAG(Event_Ability_MonsterSkill, "Event.Ability.MonsterSkill");
    UE_DEFINE_GAMEPLAY_TAG(Event_Ability_MonsterOpening, "Event.Ability.MonsterOpening");

    UE_DEFINE_GAMEPLAY_TAG(Event_InputWindow, "Event.InputWindow");
    UE_DEFINE_GAMEPLAY_TAG(Event_InputWindow_Open, "Event.InputWindow.Open");
    UE_DEFINE_GAMEPLAY_TAG(Event_InputWindow_Close, "Event.InputWindow.Close");

    UE_DEFINE_GAMEPLAY_TAG(Event_Interact, "Event.Interact");
    UE_DEFINE_GAMEPLAY_TAG(Event_Interact_Revive, "Event.Interact.Revive");
    UE_DEFINE_GAMEPLAY_TAG(Event_Interact_Stargazer, "Event.Interact.Stargazer");
    UE_DEFINE_GAMEPLAY_TAG(Event_Interact_Stargazer_CancelDeparture, "Event.Interact.Stargazer.CancelDeparture");
    UE_DEFINE_GAMEPLAY_TAG(Event_Interact_ItemPickup, "Event.Interact.ItemPickup");
    UE_DEFINE_GAMEPLAY_TAG(Event_Interact_TreasureChest, "Event.Interact.TreasureChest");
    UE_DEFINE_GAMEPLAY_TAG(Event_Interact_LegionArmMachine, "Event.Interact.LegionArmMachine");
    UE_DEFINE_GAMEPLAY_TAG(Event_Interact_NPC, "Event.Interact.NPC");
    UE_DEFINE_GAMEPLAY_TAG(Event_Interact_BossGate, "Event.Interact.BossGate");
    UE_DEFINE_GAMEPLAY_TAG(Event_Interact_BossGateNotReady, "Event.Interact.BossGateNotReady");

    UE_DEFINE_GAMEPLAY_TAG(Event_AI, "Event.AI");
    UE_DEFINE_GAMEPLAY_TAG(Event_AI_Opening, "Event.AI.Opening");
    UE_DEFINE_GAMEPLAY_TAG(Event_AI_Opening_Wake, "Event.AI.Opening.Wake");

    // 소켓 도형 공격 판정 노티파이(ROPAnimNotifyState_HitCheck)가 서버에서 구간 시작과 끝에 보내는 이벤트
    UE_DEFINE_GAMEPLAY_TAG(Event_HitCheck, "Event.HitCheck");
    UE_DEFINE_GAMEPLAY_TAG(Event_HitCheck_Open, "Event.HitCheck.Open");
    UE_DEFINE_GAMEPLAY_TAG(Event_HitCheck_Close, "Event.HitCheck.Close");
    UE_DEFINE_GAMEPLAY_TAG(Event_HitCheck_Repulse, "Event.HitCheck.Repulse");
    UE_DEFINE_GAMEPLAY_TAG(Event_StaminaRegenBlock, "Event.StaminaRegenBlock");
    UE_DEFINE_GAMEPLAY_TAG(Event_StaminaRegenBlock_Open, "Event.StaminaRegenBlock.Open");
    UE_DEFINE_GAMEPLAY_TAG(Event_StaminaRegenBlock_Close, "Event.StaminaRegenBlock.Close");

    UE_DEFINE_GAMEPLAY_TAG(Event_DefenseWindow, "Event.DefenseWindow");
    UE_DEFINE_GAMEPLAY_TAG(Event_DefenseWindow_Open, "Event.DefenseWindow.Open");
    UE_DEFINE_GAMEPLAY_TAG(Event_DefenseWindow_Close, "Event.DefenseWindow.Close");
#pragma endregion

#pragma region [Item]
    UE_DEFINE_GAMEPLAY_TAG(Item, "Item");
    UE_DEFINE_GAMEPLAY_TAG(Item_Categories, "Item.Categories");
    UE_DEFINE_GAMEPLAY_TAG(Item_Categories_Equipment, "Item.Categories.Equipment");
    UE_DEFINE_GAMEPLAY_TAG(Item_Categories_Equipment_Weapon, "Item.Categories.Equipment.Weapon");
    UE_DEFINE_GAMEPLAY_TAG(Item_Categories_Equipment_LegionArm, "Item.Categories.Equipment.LegionArm");
    UE_DEFINE_GAMEPLAY_TAG(Item_Categories_Equipment_Costume, "Item.Categories.Equipment.Costume");
    UE_DEFINE_GAMEPLAY_TAG(Item_Categories_Equipment_Costume_Body, "Item.Categories.Equipment.Costume.Body");
    UE_DEFINE_GAMEPLAY_TAG(Item_Categories_Equipment_Costume_Head, "Item.Categories.Equipment.Costume.Head");
    UE_DEFINE_GAMEPLAY_TAG(Item_Categories_Equipment_Costume_Eyewear, "Item.Categories.Equipment.Costume.Eyewear");
    UE_DEFINE_GAMEPLAY_TAG(Item_Categories_Consumable, "Item.Categories.Consumable");
    UE_DEFINE_GAMEPLAY_TAG(Item_Categories_Consumable_Basic, "Item.Categories.Consumable.Basic");
    UE_DEFINE_GAMEPLAY_TAG(Item_Categories_Consumable_Basic_PulseCell, "Item.Categories.Consumable.Basic.PulseCell");
    UE_DEFINE_GAMEPLAY_TAG(Item_Categories_Consumable_Basic_Grinder, "Item.Categories.Consumable.Basic.Grinder");
    UE_DEFINE_GAMEPLAY_TAG(Item_Categories_Consumable_Throwable, "Item.Categories.Consumable.Throwable");
    UE_DEFINE_GAMEPLAY_TAG(Item_Categories_Consumable_General, "Item.Categories.Consumable.General");
    UE_DEFINE_GAMEPLAY_TAG(Item_Categories_Consumable_General_FableCatalyst, "Item.Categories.Consumable.General.FableCatalyst");
    UE_DEFINE_GAMEPLAY_TAG(Item_Categories_Consumable_General_LegionMagazine, "Item.Categories.Consumable.General.LegionMagazine");
    UE_DEFINE_GAMEPLAY_TAG(Item_Categories_Consumable_Ergo, "Item.Categories.Consumable.Ergo");
    UE_DEFINE_GAMEPLAY_TAG(Item_Categories_Consumable_Ergo_S, "Item.Categories.Consumable.Ergo.S");
    UE_DEFINE_GAMEPLAY_TAG(Item_Categories_Consumable_Ergo_M, "Item.Categories.Consumable.Ergo.M");
    UE_DEFINE_GAMEPLAY_TAG(Item_Categories_Consumable_Ergo_L, "Item.Categories.Consumable.Ergo.L");
    UE_DEFINE_GAMEPLAY_TAG(Item_Categories_Consumable_Ergo_XL, "Item.Categories.Consumable.Ergo.XL");
    UE_DEFINE_GAMEPLAY_TAG(Item_EquipmentSlots, "Item.EquipmentSlots");
    UE_DEFINE_GAMEPLAY_TAG(Item_EquipmentSlots_Weapons, "Item.EquipmentSlots.Weapons");
    UE_DEFINE_GAMEPLAY_TAG(Item_EquipmentSlots_Weapons_1, "Item.EquipmentSlots.Weapons.1");
    UE_DEFINE_GAMEPLAY_TAG(Item_EquipmentSlots_Weapons_2, "Item.EquipmentSlots.Weapons.2");
    /* 보조 손 무기 (원작 몬스터의 왼손 무기처럼 주무기와 따로 드는 무기). Weapons의 하위가 아닌 형제 태그라
       인벤토리 묶음·무기 전환·액션 그룹(Weapons 기준)에 섞이지 않는다 */
    UE_DEFINE_GAMEPLAY_TAG(Item_EquipmentSlots_WeaponSub, "Item.EquipmentSlots.WeaponSub");
    UE_DEFINE_GAMEPLAY_TAG(Item_EquipmentSlots_LegionArm, "Item.EquipmentSlots.LegionArm");
    UE_DEFINE_GAMEPLAY_TAG(Item_EquipmentSlots_LegionArm_1, "Item.EquipmentSlots.LegionArm.1");
    UE_DEFINE_GAMEPLAY_TAG(Item_EquipmentSlots_Costume, "Item.EquipmentSlots.Costume");
    UE_DEFINE_GAMEPLAY_TAG(Item_EquipmentSlots_Costume_Body, "Item.EquipmentSlots.Costume.Body");
    UE_DEFINE_GAMEPLAY_TAG(Item_EquipmentSlots_Costume_Body_1, "Item.EquipmentSlots.Costume.Body.1");
    UE_DEFINE_GAMEPLAY_TAG(Item_EquipmentSlots_Costume_Head, "Item.EquipmentSlots.Costume.Head");
    UE_DEFINE_GAMEPLAY_TAG(Item_EquipmentSlots_Costume_Head_1, "Item.EquipmentSlots.Costume.Head.1");
    UE_DEFINE_GAMEPLAY_TAG(Item_EquipmentSlots_Costume_Eyewear, "Item.EquipmentSlots.Costume.Eyewear");
    UE_DEFINE_GAMEPLAY_TAG(Item_EquipmentSlots_Costume_Eyewear_1, "Item.EquipmentSlots.Costume.Eyewear.1");
    UE_DEFINE_GAMEPLAY_TAG(Item_EquipmentSlots_QuickSlots, "Item.EquipmentSlots.QuickSlots");
    UE_DEFINE_GAMEPLAY_TAG(Item_EquipmentSlots_QuickSlots_UpperSlots, "Item.EquipmentSlots.QuickSlots.UpperSlots");
    UE_DEFINE_GAMEPLAY_TAG(Item_EquipmentSlots_QuickSlots_UpperSlots_1, "Item.EquipmentSlots.QuickSlots.UpperSlots.1");
    UE_DEFINE_GAMEPLAY_TAG(Item_EquipmentSlots_QuickSlots_UpperSlots_2, "Item.EquipmentSlots.QuickSlots.UpperSlots.2");
    UE_DEFINE_GAMEPLAY_TAG(Item_EquipmentSlots_QuickSlots_UpperSlots_3, "Item.EquipmentSlots.QuickSlots.UpperSlots.3");
    UE_DEFINE_GAMEPLAY_TAG(Item_EquipmentSlots_QuickSlots_LowerSlots, "Item.EquipmentSlots.QuickSlots.LowerSlots");
    UE_DEFINE_GAMEPLAY_TAG(Item_EquipmentSlots_QuickSlots_LowerSlots_1, "Item.EquipmentSlots.QuickSlots.LowerSlots.1");
    UE_DEFINE_GAMEPLAY_TAG(Item_EquipmentSlots_QuickSlots_LowerSlots_2, "Item.EquipmentSlots.QuickSlots.LowerSlots.2");
    UE_DEFINE_GAMEPLAY_TAG(Item_EquipmentSlots_QuickSlots_LowerSlots_3, "Item.EquipmentSlots.QuickSlots.LowerSlots.3");
#pragma endregion
    
#pragma region [Currency]
    UE_DEFINE_GAMEPLAY_TAG(Currency, "Currency");
    UE_DEFINE_GAMEPLAY_TAG(Currency_Ergo, "Currency.Ergo");
#pragma endregion 

#pragma region [Growth]
    UE_DEFINE_GAMEPLAY_TAG(Growth, "Growth");
    UE_DEFINE_GAMEPLAY_TAG(Growth_Stat, "Growth.Stat");
    UE_DEFINE_GAMEPLAY_TAG(Growth_Stat_Vitality, "Growth.Stat.Vitality");
    UE_DEFINE_GAMEPLAY_TAG(Growth_Stat_Vigor, "Growth.Stat.Vigor");
    UE_DEFINE_GAMEPLAY_TAG(Growth_Stat_Capacity, "Growth.Stat.Capacity");
    UE_DEFINE_GAMEPLAY_TAG(Growth_Stat_Motivity, "Growth.Stat.Motivity");
    UE_DEFINE_GAMEPLAY_TAG(Growth_Stat_Technique, "Growth.Stat.Technique");
    UE_DEFINE_GAMEPLAY_TAG(Growth_Stat_Advance, "Growth.Stat.Advance");
#pragma endregion
    
    // 데미지 판정에 사용할 태그
#pragma region [Damage]
    UE_DEFINE_GAMEPLAY_TAG(Damage, "Damage");
    UE_DEFINE_GAMEPLAY_TAG(Damage_Type, "Damage.Type");
    UE_DEFINE_GAMEPLAY_TAG(Damage_Type_Physical, "Damage.Type.Physical");
    UE_DEFINE_GAMEPLAY_TAG(Damage_Type_Physical_Slash, "Damage.Type.Physical.Slash");
    UE_DEFINE_GAMEPLAY_TAG(Damage_Type_Physical_Strike, "Damage.Type.Physical.Strike");
    UE_DEFINE_GAMEPLAY_TAG(Damage_Type_Physical_Pierce, "Damage.Type.Physical.Pierce");
    UE_DEFINE_GAMEPLAY_TAG(Damage_Type_Element, "Damage.Type.Element");
    UE_DEFINE_GAMEPLAY_TAG(Damage_Type_Element_Fire, "Damage.Type.Element.Fire");
    UE_DEFINE_GAMEPLAY_TAG(Damage_Type_Element_Electric, "Damage.Type.Element.Electric");
    UE_DEFINE_GAMEPLAY_TAG(Damage_Type_Element_Acid, "Damage.Type.Element.Acid");
    UE_DEFINE_GAMEPLAY_TAG(Damage_Type_Fall, "Damage.Type.Fall");
    UE_DEFINE_GAMEPLAY_TAG(Damage_Type_Fall_Heavy, "Damage.Type.Fall.Heavy");
    UE_DEFINE_GAMEPLAY_TAG(Damage_Type_Fall_OutOfWorld, "Damage.Type.Fall.OutOfWorld");
#pragma endregion

#pragma region [UI]
    UE_DEFINE_GAMEPLAY_TAG(UI, "UI");
    UE_DEFINE_GAMEPLAY_TAG(UI_Menu, "UI.Menu");
    UE_DEFINE_GAMEPLAY_TAG(UI_Menu_Stargazer, "UI.Menu.Stargazer");
    UE_DEFINE_GAMEPLAY_TAG(UI_Menu_Stargazer_Travel, "UI.Menu.Stargazer.Travel");
    UE_DEFINE_GAMEPLAY_TAG(UI_Menu_LegionArmMachine, "UI.Menu.LegionArmMachine");
    UE_DEFINE_GAMEPLAY_TAG(UI_Menu_LegionArmMachine_Exchange, "UI.Menu.LegionArmMachine.Exchange");
    UE_DEFINE_GAMEPLAY_TAG(UI_Menu_NPC, "UI.Menu.NPC");
    UE_DEFINE_GAMEPLAY_TAG(UI_Menu_NPC_Leave, "UI.Menu.NPC.Leave");
    UE_DEFINE_GAMEPLAY_TAG(UI_Menu_NPC_Sophia, "UI.Menu.NPC.Sophia");
    UE_DEFINE_GAMEPLAY_TAG(UI_Menu_NPC_Sophia_Upgrade, "UI.Menu.NPC.Sophia.Upgrade");
#pragma endregion

    // 피격 부위 판정에 사용할 태그
#pragma region [HitZone]
    UE_DEFINE_GAMEPLAY_TAG(HitZone, "HitZone");
    UE_DEFINE_GAMEPLAY_TAG(HitZone_Part, "HitZone.Part");
    UE_DEFINE_GAMEPLAY_TAG(HitZone_Part_Head, "HitZone.Part.Head");
    UE_DEFINE_GAMEPLAY_TAG(HitZone_Part_Torso, "HitZone.Part.Torso");
    UE_DEFINE_GAMEPLAY_TAG(HitZone_Part_Arm, "HitZone.Part.Arm");
    UE_DEFINE_GAMEPLAY_TAG(HitZone_Part_Leg, "HitZone.Part.Leg");
    UE_DEFINE_GAMEPLAY_TAG(HitZone_Part_WeakPoint, "HitZone.Part.WeakPoint");
#pragma endregion


#pragma region [HitFx]
    UE_DEFINE_GAMEPLAY_TAG(HitFx_Event_Guard, "HitFx.Event.Guard");
    UE_DEFINE_GAMEPLAY_TAG(HitFx_Event_Guard_Break, "HitFx.Event.Guard.Break");
    UE_DEFINE_GAMEPLAY_TAG(HitFx_Event_Guard_Strong, "HitFx.Event.Guard.Strong");
    UE_DEFINE_GAMEPLAY_TAG(HitFx_Event_PerfectGuard, "HitFx.Event.PerfectGuard");
    UE_DEFINE_GAMEPLAY_TAG(HitFx_Event_PerfectGuard_Fury, "HitFx.Event.PerfectGuard.Fury");
    UE_DEFINE_GAMEPLAY_TAG(HitFx_Option_Additive, "HitFx.Option.Additive");
    UE_DEFINE_GAMEPLAY_TAG(HitFx_Option_NoFx, "HitFx.Option.NoFx");
    UE_DEFINE_GAMEPLAY_TAG(HitFx_Option_Dead, "HitFx.Option.Dead");
#pragma endregion

#pragma region [GameplayCue]
    UE_DEFINE_GAMEPLAY_TAG(GameplayCue_Character_HitAdditive, "GameplayCue.Character.HitAdditive");
    UE_DEFINE_GAMEPLAY_TAG(GameplayCue_Character_PerfectGuard, "GameplayCue.Character.PerfectGuard");
    UE_DEFINE_GAMEPLAY_TAG(GameplayCue_Character_PerfectGuard_Fury, "GameplayCue.Character.PerfectGuard.Fury");
    UE_DEFINE_GAMEPLAY_TAG(GameplayCue_Mark_RoseSword_Explode, "GameplayCue.Mark.RoseSword.Explode");
    UE_DEFINE_GAMEPLAY_TAG(GameplayCue_Mark_RoseSword_ExplodeHandle, "GameplayCue.Mark.RoseSword.ExplodeHandle");
    UE_DEFINE_GAMEPLAY_TAG(GameplayCue_Character_HitFx, "GameplayCue.Character.HitFx");
    UE_DEFINE_GAMEPLAY_TAG(GameplayCue_Buff_Fable_StaminaUp, "GameplayCue.Buff.Fable.StaminaUp");
    UE_DEFINE_GAMEPLAY_TAG(GameplayCue_Item_Recharge, "GameplayCue.Item.Recharge");
#pragma endregion
}
