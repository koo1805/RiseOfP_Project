#include "ROPBehaviorTreeEditorLibrary.h"

#include "AIGraphNode.h"
#include "AIGraphSchema.h"
#include "AIGraphTypes.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardData.h"
#include "BehaviorTree/BTCompositeNode.h"
#include "BehaviorTree/BTDecorator.h"
#include "BehaviorTree/BTService.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BehaviorTree/Composites/BTComposite_SimpleParallel.h"
#include "BehaviorTree/Tasks/BTTask_RunBehavior.h"
#include "BehaviorTreeGraph.h"
#include "BehaviorTreeGraphNode.h"
#include "BehaviorTreeGraphNode_Composite.h"
#include "BehaviorTreeGraphNode_Decorator.h"
#include "BehaviorTreeGraphNode_Root.h"
#include "BehaviorTreeGraphNode_Service.h"
#include "BehaviorTreeGraphNode_SimpleParallel.h"
#include "BehaviorTreeGraphNode_SubtreeTask.h"
#include "BehaviorTreeGraphNode_Task.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphSchema.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "UObject/PropertyAccessUtil.h"

namespace ROPBehaviorTreeEditor
{
	UBehaviorTreeGraph* GetGraph(UBehaviorTree* BehaviorTree)
	{
		return BehaviorTree ? Cast<UBehaviorTreeGraph>(BehaviorTree->BTGraph) : nullptr;
	}

	UEdGraphPin* FindPin(UEdGraphNode* Node, EEdGraphPinDirection Direction)
	{
		if (!Node)
		{
			return nullptr;
		}
		for (UEdGraphPin* Pin : Node->Pins)
		{
			if (Pin && Pin->Direction == Direction)
			{
				return Pin;
			}
		}
		return nullptr;
	}

	UBehaviorTreeGraphNode_Root* FindRoot(UEdGraph* Graph)
	{
		for (UEdGraphNode* Node : Graph->Nodes)
		{
			if (UBehaviorTreeGraphNode_Root* Root = Cast<UBehaviorTreeGraphNode_Root>(Node))
			{
				return Root;
			}
		}
		return nullptr;
	}

	/* Root node keeps the blackboard and pushes it to the asset; creating it picks "some" blackboard, so set ours back. */
	void SetRootBlackboard(UBehaviorTree* BehaviorTree, UBehaviorTreeGraphNode_Root* Root, UBlackboardData* Blackboard)
	{
		if (!Root)
		{
			return;
		}
		if (FObjectProperty* Prop = FindFProperty<FObjectProperty>(Root->GetClass(), TEXT("BlackboardAsset")))
		{
			Prop->SetObjectPropertyValue_InContainer(Root, Blackboard);
		}
		BehaviorTree->BlackboardAsset = Blackboard;
	}

	void CollectRuntime(const UBTCompositeNode* Node, int32 Depth, FString& Out)
	{
		if (!Node)
		{
			return;
		}
		FString Services;
		for (const UBTService* Service : Node->Services)
		{
			Services += FString::Printf(TEXT(" [svc %s]"), *GetNameSafe(Service ? Service->GetClass() : nullptr));
		}
		Out += FString::Printf(TEXT("%s%s \"%s\"%s\n"), *FString::ChrN(Depth * 2, TEXT(' ')),
			*Node->GetClass()->GetName(), *Node->GetNodeName(), *Services);

		for (const FBTCompositeChild& Child : Node->Children)
		{
			FString Decorators;
			for (const UBTDecorator* Decorator : Child.Decorators)
			{
				Decorators += FString::Printf(TEXT(" [deco %s \"%s\"]"), *GetNameSafe(Decorator ? Decorator->GetClass() : nullptr),
					Decorator ? *Decorator->GetStaticDescription().Replace(TEXT("\n"), TEXT(" / ")) : TEXT(""));
			}
			if (Child.ChildComposite)
			{
				if (!Decorators.IsEmpty())
				{
					Out += FString::Printf(TEXT("%s%s\n"), *FString::ChrN((Depth + 1) * 2, TEXT(' ')), *Decorators.TrimStart());
				}
				CollectRuntime(Child.ChildComposite, Depth + 1, Out);
			}
			else if (Child.ChildTask)
			{
				FString TaskServices;
				for (const UBTService* Service : Child.ChildTask->Services)
				{
					TaskServices += FString::Printf(TEXT(" [svc %s]"), *GetNameSafe(Service ? Service->GetClass() : nullptr));
				}
				Out += FString::Printf(TEXT("%s%s \"%s\"%s%s | %s\n"), *FString::ChrN((Depth + 1) * 2, TEXT(' ')),
					*Child.ChildTask->GetClass()->GetName(), *Child.ChildTask->GetNodeName(), *Decorators, *TaskServices,
					*Child.ChildTask->GetStaticDescription().Replace(TEXT("\n"), TEXT(" / ")));
			}
		}
	}
}

UEdGraphNode* UROPBehaviorTreeEditorLibrary::ResetGraph(UBehaviorTree* BehaviorTree)
{
	using namespace ROPBehaviorTreeEditor;
	if (!BehaviorTree)
	{
		return nullptr;
	}

	BehaviorTree->Modify();
	UBlackboardData* KeepBlackboard = BehaviorTree->BlackboardAsset;

	UBehaviorTreeGraph* Graph = GetGraph(BehaviorTree);
	if (!Graph)
	{
		/* Same steps as FBehaviorTreeEditor::RestoreBehaviorTree for a tree without a graph */
		const TSubclassOf<UEdGraphSchema> SchemaClass = GetDefault<UBehaviorTreeGraph>()->Schema;
		BehaviorTree->BTGraph = FBlueprintEditorUtils::CreateNewGraph(BehaviorTree, TEXT("Behavior Tree"), UBehaviorTreeGraph::StaticClass(), SchemaClass);
		Graph = GetGraph(BehaviorTree);
		if (!Graph)
		{
			return nullptr;
		}
		Graph->GetSchema()->CreateDefaultNodesForGraph(*Graph);
		Graph->OnCreated();
	}
	else
	{
		Graph->Modify();
		TArray<UEdGraphNode*> ToRemove;
		for (UEdGraphNode* Node : Graph->Nodes)
		{
			if (Node && !Node->IsA<UBehaviorTreeGraphNode_Root>())
			{
				ToRemove.Add(Node);
			}
		}
		for (UEdGraphNode* Node : ToRemove)
		{
			Node->BreakAllNodeLinks();
			Graph->RemoveNode(Node);
		}
	}

	Graph->Initialize();

	UBehaviorTreeGraphNode_Root* Root = FindRoot(Graph);
	SetRootBlackboard(BehaviorTree, Root, KeepBlackboard);
	if (UEdGraphPin* RootOut = FindPin(Root, EGPD_Output))
	{
		RootOut->BreakAllPinLinks();
	}

	Graph->UpdateAsset();
	BehaviorTree->MarkPackageDirty();
	return Root;
}

UEdGraphNode* UROPBehaviorTreeEditorLibrary::AddNode(UBehaviorTree* BehaviorTree, UEdGraphNode* ParentNode, UClass* NodeClass, float X, float Y)
{
	using namespace ROPBehaviorTreeEditor;
	UBehaviorTreeGraph* Graph = GetGraph(BehaviorTree);
	if (!Graph || !NodeClass)
	{
		return nullptr;
	}

	UClass* GraphNodeClass = nullptr;
	if (NodeClass->IsChildOf(UBTComposite_SimpleParallel::StaticClass()))
	{
		GraphNodeClass = UBehaviorTreeGraphNode_SimpleParallel::StaticClass();
	}
	else if (NodeClass->IsChildOf(UBTCompositeNode::StaticClass()))
	{
		GraphNodeClass = UBehaviorTreeGraphNode_Composite::StaticClass();
	}
	else if (NodeClass->IsChildOf(UBTTask_RunBehavior::StaticClass()))
	{
		GraphNodeClass = UBehaviorTreeGraphNode_SubtreeTask::StaticClass();
	}
	else if (NodeClass->IsChildOf(UBTTaskNode::StaticClass()))
	{
		GraphNodeClass = UBehaviorTreeGraphNode_Task::StaticClass();
	}
	else
	{
		return nullptr;
	}

	UAIGraphNode* Template = NewObject<UAIGraphNode>(Graph, GraphNodeClass);
	Template->ClassData = FGraphNodeClassData(NodeClass, FString());

	FAISchemaAction_NewNode Action;
	Action.NodeTemplate = Template;
	UEdGraphPin* FromPin = FindPin(ParentNode, EGPD_Output);
	UEdGraphNode* NewNode = Action.PerformAction(Graph, FromPin, FVector2f(X, Y), false);

	/* Autowire may skip a root pin that is already linked; make sure the link exists */
	UEdGraphPin* NewIn = FindPin(NewNode, EGPD_Input);
	if (FromPin && NewIn && !FromPin->LinkedTo.Contains(NewIn))
	{
		Graph->GetSchema()->TryCreateConnection(FromPin, NewIn);
	}
	return NewNode;
}

UObject* UROPBehaviorTreeEditorLibrary::AddSubNode(UBehaviorTree* BehaviorTree, UEdGraphNode* OwnerNode, UClass* NodeClass)
{
	using namespace ROPBehaviorTreeEditor;
	UBehaviorTreeGraph* Graph = GetGraph(BehaviorTree);
	UAIGraphNode* Owner = Cast<UAIGraphNode>(OwnerNode);
	if (!Graph || !Owner || !NodeClass)
	{
		return nullptr;
	}

	UClass* GraphNodeClass = nullptr;
	if (NodeClass->IsChildOf(UBTDecorator::StaticClass()))
	{
		GraphNodeClass = UBehaviorTreeGraphNode_Decorator::StaticClass();
	}
	else if (NodeClass->IsChildOf(UBTService::StaticClass()))
	{
		GraphNodeClass = UBehaviorTreeGraphNode_Service::StaticClass();
	}
	else
	{
		return nullptr;
	}

	UAIGraphNode* Template = NewObject<UAIGraphNode>(Graph, GraphNodeClass);
	Template->ClassData = FGraphNodeClassData(NodeClass, FString());

	FAISchemaAction_NewSubNode Action;
	Action.NodeTemplate = Template;
	Action.ParentNode = Owner;
	Action.PerformAction(Graph, nullptr, FVector2f::ZeroVector, false);
	return Template->NodeInstance;
}

UObject* UROPBehaviorTreeEditorLibrary::GetNodeInstance(UEdGraphNode* GraphNode)
{
	const UAIGraphNode* Node = Cast<UAIGraphNode>(GraphNode);
	return Node ? Node->NodeInstance.Get() : nullptr;
}

bool UROPBehaviorTreeEditorLibrary::SetNodeProperty(UObject* NodeInstance, const FString& PropertyPath, const FString& Value)
{
	if (!NodeInstance)
	{
		return false;
	}

	TArray<FString> Parts;
	PropertyPath.ParseIntoArray(Parts, TEXT("."));
	if (Parts.IsEmpty())
	{
		return false;
	}

	UStruct* Struct = NodeInstance->GetClass();
	void* Container = NodeInstance;
	FProperty* Prop = nullptr;
	for (int32 i = 0; i < Parts.Num(); ++i)
	{
		Prop = FindFProperty<FProperty>(Struct, FName(*Parts[i]));
		if (!Prop)
		{
			return false;
		}
		if (i < Parts.Num() - 1)
		{
			FStructProperty* StructProp = CastField<FStructProperty>(Prop);
			if (!StructProp)
			{
				return false;
			}
			Container = StructProp->ContainerPtrToValuePtr<void>(Container);
			Struct = StructProp->Struct;
		}
	}

	NodeInstance->Modify();
	void* ValuePtr = Prop->ContainerPtrToValuePtr<void>(Container);
	const TCHAR* Result = Prop->ImportText_Direct(*Value, ValuePtr, NodeInstance, PPF_None);
	if (!Result)
	{
		return false;
	}

	FPropertyChangedEvent Event(Prop, EPropertyChangeType::ValueSet);
	NodeInstance->PostEditChangeProperty(Event);
	return true;
}

bool UROPBehaviorTreeEditorLibrary::Finalize(UBehaviorTree* BehaviorTree)
{
	using namespace ROPBehaviorTreeEditor;
	UBehaviorTreeGraph* Graph = GetGraph(BehaviorTree);
	if (!Graph)
	{
		return false;
	}

	/* Key names may have been changed after creation: resolve them against the blackboard again */
	auto InitNode = [BehaviorTree](UAIGraphNode* Node)
	{
		if (UBTNode* BTNode = Node ? Cast<UBTNode>(Node->NodeInstance) : nullptr)
		{
			BTNode->InitializeFromAsset(*BehaviorTree);
		}
	};
	for (UEdGraphNode* EdNode : Graph->Nodes)
	{
		if (UAIGraphNode* Node = Cast<UAIGraphNode>(EdNode))
		{
			InitNode(Node);
			for (UAIGraphNode* SubNode : Node->SubNodes)
			{
				InitNode(SubNode);
			}
		}
	}

	Graph->UpdateAsset();
	Graph->NotifyGraphChanged();
	BehaviorTree->MarkPackageDirty();
	return BehaviorTree->RootNode != nullptr;
}

FString UROPBehaviorTreeEditorLibrary::DescribeTree(UBehaviorTree* BehaviorTree)
{
	if (!BehaviorTree)
	{
		return TEXT("(no tree)");
	}

	FString Out = FString::Printf(TEXT("%s  blackboard=%s\n"), *BehaviorTree->GetName(), *GetNameSafe(BehaviorTree->BlackboardAsset));
	for (const UBTDecorator* Decorator : BehaviorTree->RootDecorators)
	{
		Out += FString::Printf(TEXT("[root deco %s]\n"), *GetNameSafe(Decorator ? Decorator->GetClass() : nullptr));
	}
	ROPBehaviorTreeEditor::CollectRuntime(BehaviorTree->RootNode, 0, Out);
	return Out;
}
