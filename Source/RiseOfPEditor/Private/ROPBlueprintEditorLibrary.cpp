#include "ROPBlueprintEditorLibrary.h"

#include "Engine/Blueprint.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Engine/TimelineTemplate.h"
#include "Curves/CurveFloat.h"
#include "EdGraph/EdGraph.h"
#include "K2Node_Timeline.h"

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

FString UROPBlueprintEditorLibrary::AddOrUpdateFloatTimeline(UBlueprint* Blueprint, FName TimelineName, FName TrackName, float Length,
	const TArray<float>& Times, const TArray<float>& Values, bool bSmooth, int32 NodePosX, int32 NodePosY)
{
	if (!Blueprint || !Blueprint->GeneratedClass)
	{
		return TEXT("ERROR: invalid Blueprint");
	}
	if (TimelineName.IsNone() || TrackName.IsNone() || Times.Num() == 0 || Times.Num() != Values.Num())
	{
		return TEXT("ERROR: need a timeline name, a track name and the same number of times and values");
	}

	UEdGraph* EventGraph = FBlueprintEditorUtils::FindEventGraph(Blueprint);
	if (!EventGraph)
	{
		return TEXT("ERROR: Blueprint has no event graph");
	}

	Blueprint->Modify();

	/* Template : find or create (the same call the editor's "Add Timeline" action makes) */
	bool bCreatedTimeline = false;
	UTimelineTemplate* Template = Blueprint->FindTimelineTemplateByVariableName(TimelineName);
	if (!Template)
	{
		Template = FBlueprintEditorUtils::AddNewTimeline(Blueprint, TimelineName);
		bCreatedTimeline = true;
	}
	if (!Template)
	{
		return FString::Printf(TEXT("ERROR: could not create timeline '%s' (name already used by a variable or function?)"), *TimelineName.ToString());
	}

	/* Node : find or create. Created by hand instead of through the node spawner, which would pick its own unique name */
	bool bCreatedNode = false;
	UK2Node_Timeline* TimelineNode = FBlueprintEditorUtils::FindNodeForTimeline(Blueprint, Template);
	if (!TimelineNode)
	{
		TimelineNode = NewObject<UK2Node_Timeline>(EventGraph);
		TimelineNode->SetFlags(RF_Transactional);
		TimelineNode->CreateNewGuid();
		TimelineNode->TimelineName = TimelineName;
		TimelineNode->TimelineGuid = Template->TimelineGuid;
		TimelineNode->NodePosX = NodePosX;
		TimelineNode->NodePosY = NodePosY;
		EventGraph->AddNode(TimelineNode, false, false);
		TimelineNode->AllocateDefaultPins();
		bCreatedNode = true;
	}

	Template->Modify();
	TimelineNode->Modify();

	Template->TimelineLength = Length;

	/* Float track : find by name or add (same steps as STimelineEditor::CreateNewTrack) */
	bool bCreatedTrack = false;
	int32 TrackIndex = Template->FloatTracks.IndexOfByPredicate([&TrackName](const FTTFloatTrack& Track) { return Track.GetTrackName() == TrackName; });
	if (TrackIndex == INDEX_NONE)
	{
		if (!Template->IsNewTrackNameValid(TrackName))
		{
			return FString::Printf(TEXT("ERROR: track name '%s' is not valid for timeline '%s'"), *TrackName.ToString(), *TimelineName.ToString());
		}

		FTTTrackId NewTrackId;
		NewTrackId.TrackType = FTTTrackBase::TT_FloatInterp;
		NewTrackId.TrackIndex = Template->FloatTracks.Num();

		FTTFloatTrack NewTrack;
		NewTrack.SetTrackName(TrackName, Template);
		/* Public so that timeline instances in a level can reference it (same flag the timeline editor uses) */
		NewTrack.CurveFloat = NewObject<UCurveFloat>(Blueprint->GeneratedClass, NAME_None, RF_Public);
		TrackIndex = Template->FloatTracks.Add(NewTrack);
		Template->AddDisplayTrack(NewTrackId);
		bCreatedTrack = true;
	}

	UCurveFloat* Curve = Template->FloatTracks[TrackIndex].CurveFloat;
	if (!Curve)
	{
		return FString::Printf(TEXT("ERROR: track '%s' has no curve"), *TrackName.ToString());
	}

	Curve->Modify();
	Curve->FloatCurve.Reset();
	for (int32 KeyIndex = 0; KeyIndex < Times.Num(); ++KeyIndex)
	{
		const FKeyHandle KeyHandle = Curve->FloatCurve.AddKey(Times[KeyIndex], Values[KeyIndex]);
		Curve->FloatCurve.SetKeyInterpMode(KeyHandle, bSmooth ? RCIM_Cubic : RCIM_Linear);
		if (bSmooth)
		{
			Curve->FloatCurve.SetKeyTangentMode(KeyHandle, RCTM_Auto);
		}
	}
	Curve->FloatCurve.AutoSetTangents();

	/* New track = new output pin on the node */
	TimelineNode->ReconstructNode();
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);

	return FString::Printf(TEXT("ok timeline=%s (%s) node=%s (%s) track=%s (%s) keys=%d length=%.3f"),
		*TimelineName.ToString(), bCreatedTimeline ? TEXT("created") : TEXT("existing"),
		*TimelineNode->GetPathName(), bCreatedNode ? TEXT("created") : TEXT("existing"),
		*TrackName.ToString(), bCreatedTrack ? TEXT("created") : TEXT("existing"), Times.Num(), Length);
}
