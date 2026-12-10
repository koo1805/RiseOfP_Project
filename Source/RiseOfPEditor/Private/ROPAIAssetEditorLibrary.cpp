#include "ROPAIAssetEditorLibrary.h"

#include "AIGraphNode.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardData.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Enum.h"
#include "BehaviorTreeGraph.h"
#include "BehaviorTreeGraphNode_Root.h"
#include "EdGraph/EdGraph.h"

namespace ROPAIAssetEditor
{
	UBehaviorTreeGraph* GetGraph(UBehaviorTree* BehaviorTree)
	{
		return BehaviorTree ? Cast<UBehaviorTreeGraph>(BehaviorTree->BTGraph) : nullptr;
	}

	/* 키 배열이 바뀐 뒤 블랙보드에 알린다 (키 ID 갱신, 자식 블랙보드·열린 BT 에디터 갱신) */
	void NotifyKeysChanged(UBlackboardData* Blackboard)
	{
		FProperty* KeysProp = FindFProperty<FProperty>(UBlackboardData::StaticClass(), GET_MEMBER_NAME_CHECKED(UBlackboardData, Keys));
		FPropertyChangedEvent Event(KeysProp, EPropertyChangeType::ArrayRemove);
		Event.SetActiveMemberProperty(KeysProp);
		Blackboard->PostEditChangeProperty(Event);
		Blackboard->UpdateKeyIDs();
		Blackboard->MarkPackageDirty();
	}
}

FString UROPAIAssetEditorLibrary::DescribeBlackboard(UBlackboardData* Blackboard)
{
	if (!Blackboard)
	{
		return TEXT("(no blackboard)");
	}

	FString Out = FString::Printf(TEXT("%s  parent=%s\n"), *Blackboard->GetName(), *GetNameSafe(Blackboard->Parent));
	for (const FBlackboardEntry& Entry : Blackboard->Keys)
	{
		Out += FString::Printf(TEXT("%s : %s"), *Entry.EntryName.ToString(), Entry.KeyType ? *Entry.KeyType->GetClass()->GetName() : TEXT("None"));
		if (const UBlackboardKeyType_Enum* EnumKey = Cast<UBlackboardKeyType_Enum>(Entry.KeyType))
		{
			Out += FString::Printf(TEXT(" (%s, default %d)"), *GetNameSafe(EnumKey->EnumType), EnumKey->DefaultValue);
		}
		Out += TEXT("\n");
	}
	return Out;
}

bool UROPAIAssetEditorLibrary::SetBlackboardEnumKey(UBlackboardData* Blackboard, FName KeyName, UEnum* EnumType, int32 DefaultValue)
{
	if (!Blackboard || KeyName.IsNone() || !EnumType)
	{
		return false;
	}

	Blackboard->Modify();

	FBlackboardEntry* Entry = Blackboard->Keys.FindByPredicate([KeyName](const FBlackboardEntry& Key) { return Key.EntryName == KeyName; });
	if (!Entry)
	{
		Entry = &Blackboard->Keys.AddDefaulted_GetRef();
		Entry->EntryName = KeyName;
	}

	UBlackboardKeyType_Enum* EnumKey = Cast<UBlackboardKeyType_Enum>(Entry->KeyType);
	if (!EnumKey)
	{
		EnumKey = NewObject<UBlackboardKeyType_Enum>(Blackboard, NAME_None, RF_Transactional);
		Entry->KeyType = EnumKey;
	}

	EnumKey->Modify();
	EnumKey->EnumType = EnumType;
	EnumKey->EnumName.Reset();
	EnumKey->bIsEnumNameValid = false;
	EnumKey->DefaultValue = static_cast<uint8>(FMath::Clamp(DefaultValue, 0, 255));

	ROPAIAssetEditor::NotifyKeysChanged(Blackboard);
	return true;
}

bool UROPAIAssetEditorLibrary::RemoveBlackboardKey(UBlackboardData* Blackboard, FName KeyName)
{
	if (!Blackboard)
	{
		return false;
	}

	Blackboard->Modify();
	const int32 Removed = Blackboard->Keys.RemoveAll([KeyName](const FBlackboardEntry& Key) { return Key.EntryName == KeyName; });
	if (Removed == 0)
	{
		return false;
	}

	ROPAIAssetEditor::NotifyKeysChanged(Blackboard);
	return true;
}

TArray<UObject*> UROPAIAssetEditorLibrary::GetGraphNodeInstances(UBehaviorTree* BehaviorTree)
{
	TArray<UObject*> Result;
	UBehaviorTreeGraph* Graph = ROPAIAssetEditor::GetGraph(BehaviorTree);
	if (!Graph)
	{
		return Result;
	}

	for (UEdGraphNode* EdNode : Graph->Nodes)
	{
		const UAIGraphNode* Node = Cast<UAIGraphNode>(EdNode);
		if (!Node || Node->IsA<UBehaviorTreeGraphNode_Root>())
		{
			continue;
		}

		if (Node->NodeInstance)
		{
			Result.Add(Node->NodeInstance);
		}
		for (const UAIGraphNode* SubNode : Node->SubNodes)
		{
			if (SubNode && SubNode->NodeInstance)
			{
				Result.Add(SubNode->NodeInstance);
			}
		}
	}
	return Result;
}

bool UROPAIAssetEditorLibrary::RemoveGraphNode(UBehaviorTree* BehaviorTree, UObject* NodeInstance)
{
	UBehaviorTreeGraph* Graph = ROPAIAssetEditor::GetGraph(BehaviorTree);
	if (!Graph || !NodeInstance)
	{
		return false;
	}

	for (UEdGraphNode* EdNode : Graph->Nodes)
	{
		UAIGraphNode* Node = Cast<UAIGraphNode>(EdNode);
		if (!Node)
		{
			continue;
		}

		/* 컴포지트·태스크 노드 */
		if (Node->NodeInstance == NodeInstance)
		{
			Graph->Modify();
			Node->Modify();
			Node->BreakAllNodeLinks();
			Node->RemoveAllSubNodes();
			Graph->RemoveNode(Node);
			Graph->NotifyGraphChanged();
			return true;
		}

		/* 붙어 있는 데코레이터·서비스 */
		for (UAIGraphNode* SubNode : Node->SubNodes)
		{
			if (SubNode && SubNode->NodeInstance == NodeInstance)
			{
				Graph->Modify();
				Node->Modify();
				Node->RemoveSubNode(SubNode);
				Graph->NotifyGraphChanged();
				return true;
			}
		}
	}
	return false;
}
