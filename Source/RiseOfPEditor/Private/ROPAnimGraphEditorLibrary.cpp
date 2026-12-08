#include "ROPAnimGraphEditorLibrary.h"

#include "AnimGraphNode_Base.h"
#include "AnimGraphNode_SaveCachedPose.h"
#include "AnimGraphNode_StateMachineBase.h"
#include "AnimGraphNode_UseCachedPose.h"
#include "AnimStateConduitNode.h"
#include "AnimStateEntryNode.h"
#include "AnimStateNode.h"
#include "AnimStateNodeBase.h"
#include "AnimStateTransitionNode.h"
#include "AnimationStateMachineGraph.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraph/EdGraphSchema.h"
#include "K2Node_VariableGet.h"
#include "Kismet2/BlueprintEditorUtils.h"

namespace
{
	UEdGraphPin* FindPinByName(UEdGraphNode* Node, FName Name, EEdGraphPinDirection Dir)
	{
		if (!Node)
		{
			return nullptr;
		}
		for (UEdGraphPin* Pin : Node->Pins)
		{
			if (Pin && Pin->Direction == Dir && (Pin->PinName == Name || Pin->GetDisplayName().ToString() == Name.ToString()))
			{
				return Pin;
			}
		}
		// single pin of that direction when the name is None
		if (Name.IsNone())
		{
			for (UEdGraphPin* Pin : Node->Pins)
			{
				if (Pin && Pin->Direction == Dir && !Pin->bHidden)
				{
					return Pin;
				}
			}
		}
		return nullptr;
	}

	void PlaceNode(UEdGraph* Graph, UEdGraphNode* Node, int32 X, int32 Y)
	{
		Node->SetFlags(RF_Transactional);
		Graph->AddNode(Node, /*bFromUI*/ false, /*bSelectNewNode*/ false);
		Node->CreateNewGuid();
		Node->PostPlacedNewNode();
		Node->AllocateDefaultPins();
		Node->NodePosX = X;
		Node->NodePosY = Y;
	}
}

UEdGraphNode* UROPAnimGraphEditorLibrary::AddNode(UEdGraph* Graph, UClass* NodeClass, int32 X, int32 Y)
{
	if (!Graph || !NodeClass || !NodeClass->IsChildOf(UEdGraphNode::StaticClass()) || NodeClass->HasAnyClassFlags(CLASS_Abstract))
	{
		return nullptr;
	}
	Graph->Modify();
	UEdGraphNode* Node = NewObject<UEdGraphNode>(Graph, NodeClass, NAME_None, RF_Transactional);
	PlaceNode(Graph, Node, X, Y);
	return Node;
}

UEdGraphNode* UROPAnimGraphEditorLibrary::AddVariableGet(UEdGraph* Graph, FName VariableName, int32 X, int32 Y)
{
	if (!Graph)
	{
		return nullptr;
	}
	Graph->Modify();
	UK2Node_VariableGet* Node = NewObject<UK2Node_VariableGet>(Graph, NAME_None, RF_Transactional);
	Node->VariableReference.SetSelfMember(VariableName);
	PlaceNode(Graph, Node, X, Y);
	return Node;
}

bool UROPAnimGraphEditorLibrary::ConnectPins(UEdGraphNode* From, FName FromPin, UEdGraphNode* To, FName ToPin)
{
	UEdGraphPin* A = FindPinByName(From, FromPin, EGPD_Output);
	UEdGraphPin* B = FindPinByName(To, ToPin, EGPD_Input);
	if (!A || !B)
	{
		return false;
	}
	const UEdGraphSchema* Schema = To->GetGraph()->GetSchema();
	return Schema && Schema->TryCreateConnection(A, B);
}

bool UROPAnimGraphEditorLibrary::SetPinDefault(UEdGraphNode* Node, FName PinName, const FString& Value)
{
	UEdGraphPin* Pin = FindPinByName(Node, PinName, EGPD_Input);
	if (!Pin)
	{
		return false;
	}
	const UEdGraphSchema* Schema = Node->GetGraph()->GetSchema();
	Node->Modify();
	if (Schema)
	{
		Schema->TrySetDefaultValue(*Pin, Value);
	}
	else
	{
		Pin->DefaultValue = Value;
	}
	return true;
}

bool UROPAnimGraphEditorLibrary::SetNodeProperty(UEdGraphNode* Node, const FString& PropertyPath, const FString& Value)
{
	if (!Node)
	{
		return false;
	}
	TArray<FString> Parts;
	PropertyPath.ParseIntoArray(Parts, TEXT("."));
	UStruct* Struct = Node->GetClass();
	void* Container = Node;
	FProperty* Prop = nullptr;
	for (int32 i = 0; i < Parts.Num(); ++i)
	{
		Prop = Struct->FindPropertyByName(FName(*Parts[i]));
		if (!Prop)
		{
			return false;
		}
		if (i < Parts.Num() - 1)
		{
			FStructProperty* SP = CastField<FStructProperty>(Prop);
			if (!SP)
			{
				return false;
			}
			Container = SP->ContainerPtrToValuePtr<void>(Container);
			Struct = SP->Struct;
		}
	}
	Node->Modify();
	void* ValuePtr = Prop->ContainerPtrToValuePtr<void>(Container);
	const TCHAR* Result = Prop->ImportText_Direct(*Value, ValuePtr, Node, PPF_None);
	return Result != nullptr;
}

bool UROPAnimGraphEditorLibrary::SetShowPin(UEdGraphNode* Node, FName PropertyName, bool bShow)
{
	UAnimGraphNode_Base* AnimNode = Cast<UAnimGraphNode_Base>(Node);
	if (!AnimNode)
	{
		return false;
	}
	for (FOptionalPinFromProperty& Opt : AnimNode->ShowPinForProperties)
	{
		if (Opt.PropertyName == PropertyName)
		{
			AnimNode->Modify();
			Opt.bShowPin = bShow;
			AnimNode->ReconstructNode();
			return true;
		}
	}
	return false;
}

void UROPAnimGraphEditorLibrary::ReconstructNode(UEdGraphNode* Node)
{
	if (Node)
	{
		Node->ReconstructNode();
	}
}

bool UROPAnimGraphEditorLibrary::SetCachedPoseName(UEdGraphNode* SaveNode, const FString& CacheName)
{
	UAnimGraphNode_SaveCachedPose* Save = Cast<UAnimGraphNode_SaveCachedPose>(SaveNode);
	if (!Save)
	{
		return false;
	}
	Save->Modify();
	Save->OnRenameNode(CacheName);
	return true;
}

bool UROPAnimGraphEditorLibrary::LinkUseCachedPose(UEdGraphNode* UseNode, UEdGraphNode* SaveNode)
{
	UAnimGraphNode_UseCachedPose* Use = Cast<UAnimGraphNode_UseCachedPose>(UseNode);
	UAnimGraphNode_SaveCachedPose* Save = Cast<UAnimGraphNode_SaveCachedPose>(SaveNode);
	if (!Use || !Save)
	{
		return false;
	}
	Use->Modify();
	Use->SaveCachedPoseNode = Save;
	Use->ReconstructNode();
	return true;
}

TArray<UEdGraphNode*> UROPAnimGraphEditorLibrary::GetNodes(UEdGraph* Graph, UClass* NodeClass)
{
	TArray<UEdGraphNode*> Out;
	if (Graph)
	{
		for (UEdGraphNode* N : Graph->Nodes)
		{
			if (N && (!NodeClass || N->IsA(NodeClass)))
			{
				Out.Add(N);
			}
		}
	}
	return Out;
}

UEdGraph* UROPAnimGraphEditorLibrary::GetBoundGraph(UEdGraphNode* Node)
{
	if (UAnimStateNodeBase* State = Cast<UAnimStateNodeBase>(Node))
	{
		return State->GetBoundGraph();
	}
	if (UAnimGraphNode_StateMachineBase* SM = Cast<UAnimGraphNode_StateMachineBase>(Node))
	{
		return SM->EditorStateMachineGraph;
	}
	return nullptr;
}

UEdGraphNode* UROPAnimGraphEditorLibrary::AddState(UEdGraph* StateMachineGraph, const FString& Name, int32 X, int32 Y, bool bConduit)
{
	if (!Cast<UAnimationStateMachineGraph>(StateMachineGraph))
	{
		return nullptr;
	}
	StateMachineGraph->Modify();
	UAnimStateNodeBase* Node = bConduit
		? static_cast<UAnimStateNodeBase*>(NewObject<UAnimStateConduitNode>(StateMachineGraph, NAME_None, RF_Transactional))
		: static_cast<UAnimStateNodeBase*>(NewObject<UAnimStateNode>(StateMachineGraph, NAME_None, RF_Transactional));
	PlaceNode(StateMachineGraph, Node, X, Y);
	if (!Name.IsEmpty())
	{
		Node->OnRenameNode(Name);
	}
	return Node;
}

UEdGraphNode* UROPAnimGraphEditorLibrary::FindState(UEdGraph* StateMachineGraph, const FString& Name)
{
	if (!StateMachineGraph)
	{
		return nullptr;
	}
	for (UEdGraphNode* N : StateMachineGraph->Nodes)
	{
		UAnimStateNodeBase* S = Cast<UAnimStateNodeBase>(N);
		if (S && !S->IsA<UAnimStateTransitionNode>() && S->GetStateName() == Name)
		{
			return S;
		}
	}
	return nullptr;
}

bool UROPAnimGraphEditorLibrary::SetEntryState(UEdGraph* StateMachineGraph, UEdGraphNode* State)
{
	UAnimationStateMachineGraph* SMG = Cast<UAnimationStateMachineGraph>(StateMachineGraph);
	UAnimStateNodeBase* S = Cast<UAnimStateNodeBase>(State);
	if (!SMG || !SMG->EntryNode || !S)
	{
		return false;
	}
	UEdGraphPin* Out = SMG->EntryNode->GetOutputPin();
	UEdGraphPin* In = S->GetInputPin();
	if (!Out || !In)
	{
		return false;
	}
	Out->BreakAllPinLinks();
	return SMG->GetSchema()->TryCreateConnection(Out, In);
}

UEdGraphNode* UROPAnimGraphEditorLibrary::AddTransition(UEdGraph* StateMachineGraph, UEdGraphNode* FromState, UEdGraphNode* ToState,
	float CrossfadeDuration, EAlphaBlendOption BlendOption)
{
	UAnimStateNodeBase* From = Cast<UAnimStateNodeBase>(FromState);
	UAnimStateNodeBase* To = Cast<UAnimStateNodeBase>(ToState);
	if (!Cast<UAnimationStateMachineGraph>(StateMachineGraph) || !From || !To)
	{
		return nullptr;
	}
	StateMachineGraph->Modify();
	UAnimStateTransitionNode* T = NewObject<UAnimStateTransitionNode>(StateMachineGraph, NAME_None, RF_Transactional);
	PlaceNode(StateMachineGraph, T, (From->NodePosX + To->NodePosX) / 2, (From->NodePosY + To->NodePosY) / 2);
	T->CreateConnections(From, To);
	T->CrossfadeDuration = CrossfadeDuration;
	T->BlendMode = BlendOption;
	return T;
}

bool UROPAnimGraphEditorLibrary::RemoveNode(UEdGraphNode* Node)
{
	if (!Node || !Node->GetGraph())
	{
		return false;
	}
	UEdGraph* Graph = Node->GetGraph();
	Graph->Modify();
	Node->Modify();
	Node->BreakAllNodeLinks();
	FBlueprintEditorUtils::RemoveNode(FBlueprintEditorUtils::FindBlueprintForGraph(Graph), Node, true);
	return true;
}

void UROPAnimGraphEditorLibrary::MarkModified(UEdGraph* AnyGraphInBlueprint)
{
	if (UBlueprint* BP = FBlueprintEditorUtils::FindBlueprintForGraph(AnyGraphInBlueprint))
	{
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
	}
}

TArray<FString> UROPAnimGraphEditorLibrary::GetPinNames(UEdGraphNode* Node)
{
	TArray<FString> Out;
	if (Node)
	{
		for (UEdGraphPin* Pin : Node->Pins)
		{
			if (Pin)
			{
				Out.Add(FString::Printf(TEXT("%s:%s%s"), Pin->Direction == EGPD_Input ? TEXT("in") : TEXT("out"),
					*Pin->PinName.ToString(), Pin->bHidden ? TEXT(" (hidden)") : TEXT("")));
			}
		}
	}
	return Out;
}
