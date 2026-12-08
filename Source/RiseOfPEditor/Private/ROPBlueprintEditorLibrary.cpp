#include "ROPBlueprintEditorLibrary.h"

#include "Engine/Blueprint.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "Kismet2/BlueprintEditorUtils.h"

bool UROPBlueprintEditorLibrary::SetComponentAttachSocket(UBlueprint* Blueprint, FName ComponentName, FName SocketName)
{
	if (!Blueprint || !Blueprint->SimpleConstructionScript)
	{
		return false;
	}
	for (USCS_Node* Node : Blueprint->SimpleConstructionScript->GetAllNodes())
	{
		if (Node && Node->GetVariableName() == ComponentName)
		{
			Node->Modify();
			Node->AttachToName = SocketName;
			FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
			return true;
		}
	}
	return false;
}

FString UROPBlueprintEditorLibrary::DescribeAddedComponents(UBlueprint* Blueprint)
{
	FString R;
	if (!Blueprint || !Blueprint->SimpleConstructionScript)
	{
		return R;
	}
	for (const USCS_Node* Node : Blueprint->SimpleConstructionScript->GetAllNodes())
	{
		if (!Node)
		{
			continue;
		}
		R += FString::Printf(TEXT("%s | %s | parent=%s | socket=%s\n"), *Node->GetVariableName().ToString(),
			Node->ComponentClass ? *Node->ComponentClass->GetName() : TEXT("None"),
			*Node->ParentComponentOrVariableName.ToString(), *Node->AttachToName.ToString());
	}
	return R;
}
