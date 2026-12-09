#include "ROPWidgetAnimEditorLibrary.h"

#include "WidgetBlueprint.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Widget.h"
#include "Animation/WidgetAnimation.h"
#include "Animation/MovieScene2DTransformTrack.h"
#include "Animation/MovieScene2DTransformSection.h"
#include "Tracks/MovieSceneFloatTrack.h"
#include "Tracks/MovieScenePropertyTrack.h"
#include "Sections/MovieSceneFloatSection.h"
#include "MovieScene.h"
#include "Kismet2/BlueprintEditorUtils.h"

namespace ROPWidgetAnim
{
	static UWidgetAnimation* FindAnimation(UWidgetBlueprint* WidgetBlueprint, FName AnimName)
	{
		if (nullptr == WidgetBlueprint)
		{
			return nullptr;
		}

		for (UWidgetAnimation* Animation : WidgetBlueprint->Animations)
		{
			if (Animation && Animation->GetFName() == AnimName)
			{
				return Animation;
			}
		}
		return nullptr;
	}

	static FFrameNumber ToFrame(const UMovieScene* MovieScene, float Seconds)
	{
		return (static_cast<double>(Seconds) * MovieScene->GetTickResolution()).RoundToFrame();
	}

	/* Possessable guid for the widget (reuses an existing binding of the same widget) */
	static FGuid FindOrAddBinding(UWidgetBlueprint* WidgetBlueprint, UWidgetAnimation* Animation, FName WidgetName)
	{
		for (const FWidgetAnimationBinding& Binding : Animation->AnimationBindings)
		{
			if (Binding.WidgetName == WidgetName && !Binding.bIsRootWidget)
			{
				return Binding.AnimationGuid;
			}
		}

		UWidget* Widget = WidgetBlueprint->WidgetTree ? WidgetBlueprint->WidgetTree->FindWidget(WidgetName) : nullptr;
		if (nullptr == Widget)
		{
			return FGuid();
		}

		const FGuid Guid = Animation->MovieScene->AddPossessable(WidgetName.ToString(), Widget->GetClass());

		FWidgetAnimationBinding NewBinding;
		NewBinding.AnimationGuid = Guid;
		NewBinding.WidgetName = WidgetName;
		NewBinding.bIsRootWidget = false;
		Animation->AnimationBindings.Add(NewBinding);

		return Guid;
	}

	static void AddKeys(FMovieSceneFloatChannel& Channel, const UMovieScene* MovieScene, const TArray<float>& Times, const TArray<float>& Values)
	{
		for (int32 Index = 0; Index < Times.Num(); ++Index)
		{
			Channel.AddCubicKey(ToFrame(MovieScene, Times[Index]), Values[Index], RCTM_Auto);
		}
	}

	static void MarkModified(UWidgetBlueprint* WidgetBlueprint)
	{
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WidgetBlueprint);
	}

	static FString DescribeChannel(const FMovieSceneFloatChannel& Channel, const UMovieScene* MovieScene)
	{
		TArray<FString> Keys;
		const TArrayView<const FFrameNumber> KeyTimes = Channel.GetTimes();
		const TArrayView<const FMovieSceneFloatValue> KeyValues = Channel.GetValues();
		for (int32 Index = 0; Index < KeyTimes.Num(); ++Index)
		{
			const double Seconds = MovieScene->GetTickResolution().AsSeconds(KeyTimes[Index]);
			Keys.Add(FString::Printf(TEXT("%.3f=%.3f"), Seconds, KeyValues[Index].Value));
		}
		return FString::Join(Keys, TEXT(" "));
	}
}

bool UROPWidgetAnimEditorLibrary::CreateOrResetWidgetAnimation(UWidgetBlueprint* WidgetBlueprint, FName AnimName, float Duration)
{
	if (nullptr == WidgetBlueprint || AnimName.IsNone())
	{
		return false;
	}

	WidgetBlueprint->Modify();

	UWidgetAnimation* Animation = ROPWidgetAnim::FindAnimation(WidgetBlueprint, AnimName);
	if (Animation)
	{
		Animation->Modify();

		/* Remove every binding and its tracks */
		for (const FWidgetAnimationBinding& Binding : Animation->AnimationBindings)
		{
			Animation->MovieScene->RemovePossessable(Binding.AnimationGuid);
		}
		Animation->AnimationBindings.Reset();
	}
	else
	{
		Animation = NewObject<UWidgetAnimation>(WidgetBlueprint, AnimName, RF_Transactional);
#if WITH_EDITOR
		Animation->SetDisplayLabel(AnimName.ToString());
#endif
		Animation->MovieScene = NewObject<UMovieScene>(Animation, AnimName, RF_Transactional);
		Animation->MovieScene->SetDisplayRate(FFrameRate(20, 1));
		WidgetBlueprint->Animations.Add(Animation);
	}

	/* The animation is also a Blueprint variable: register its GUID like the editor's "add animation" does
	   (otherwise the compiler ensures "Animation was added but did not get a GUID").
	   Also fixes animations made by an older version of this helper without a GUID. */
	if (!WidgetBlueprint->WidgetVariableNameToGuidMap.Contains(AnimName))
	{
		WidgetBlueprint->OnVariableAdded(AnimName);
	}

	UMovieScene* MovieScene = Animation->MovieScene;
	MovieScene->Modify();

	const FFrameNumber EndFrame = ROPWidgetAnim::ToFrame(MovieScene, Duration);
	MovieScene->SetPlaybackRange(TRange<FFrameNumber>(FFrameNumber(0), EndFrame + 1));
#if WITH_EDITORONLY_DATA
	MovieScene->GetEditorData().WorkStart = 0.0;
	MovieScene->GetEditorData().WorkEnd = Duration;
	MovieScene->GetEditorData().ViewStart = 0.0;
	MovieScene->GetEditorData().ViewEnd = Duration;
#endif

	ROPWidgetAnim::MarkModified(WidgetBlueprint);
	return true;
}

bool UROPWidgetAnimEditorLibrary::AddFloatTrack(UWidgetBlueprint* WidgetBlueprint, FName AnimName, FName WidgetName, FName PropertyName,
	const TArray<float>& Times, const TArray<float>& Values)
{
	UWidgetAnimation* Animation = ROPWidgetAnim::FindAnimation(WidgetBlueprint, AnimName);
	if (nullptr == Animation || PropertyName.IsNone() || Times.Num() == 0 || Times.Num() != Values.Num())
	{
		return false;
	}

	Animation->Modify();
	UMovieScene* MovieScene = Animation->MovieScene;
	MovieScene->Modify();

	const FGuid Guid = ROPWidgetAnim::FindOrAddBinding(WidgetBlueprint, Animation, WidgetName);
	if (!Guid.IsValid())
	{
		return false;
	}

	UMovieSceneFloatTrack* Track = MovieScene->AddTrack<UMovieSceneFloatTrack>(Guid);
	if (nullptr == Track)
	{
		return false;
	}
	Track->SetPropertyNameAndPath(PropertyName, PropertyName.ToString());

	UMovieSceneFloatSection* Section = Cast<UMovieSceneFloatSection>(Track->CreateNewSection());
	Section->SetRange(TRange<FFrameNumber>::All());
	Track->AddSection(*Section);

	ROPWidgetAnim::AddKeys(Section->GetChannel(), MovieScene, Times, Values);

	ROPWidgetAnim::MarkModified(WidgetBlueprint);
	return true;
}

bool UROPWidgetAnimEditorLibrary::AddRenderScaleTrack(UWidgetBlueprint* WidgetBlueprint, FName AnimName, FName WidgetName,
	const TArray<float>& Times, const TArray<float>& ScaleX, const TArray<float>& ScaleY)
{
	UWidgetAnimation* Animation = ROPWidgetAnim::FindAnimation(WidgetBlueprint, AnimName);
	if (nullptr == Animation || Times.Num() == 0 || Times.Num() != ScaleX.Num() || Times.Num() != ScaleY.Num())
	{
		return false;
	}

	Animation->Modify();
	UMovieScene* MovieScene = Animation->MovieScene;
	MovieScene->Modify();

	const FGuid Guid = ROPWidgetAnim::FindOrAddBinding(WidgetBlueprint, Animation, WidgetName);
	if (!Guid.IsValid())
	{
		return false;
	}

	UMovieScene2DTransformTrack* Track = MovieScene->AddTrack<UMovieScene2DTransformTrack>(Guid);
	if (nullptr == Track)
	{
		return false;
	}
	Track->SetPropertyNameAndPath(TEXT("RenderTransform"), TEXT("RenderTransform"));

	UMovieScene2DTransformSection* Section = Cast<UMovieScene2DTransformSection>(Track->CreateNewSection());
	Section->SetRange(TRange<FFrameNumber>::All());
	Section->SetMask(FMovieScene2DTransformMask(EMovieScene2DTransformChannel::Scale));
	Track->AddSection(*Section);

	ROPWidgetAnim::AddKeys(Section->Scale[0], MovieScene, Times, ScaleX);
	ROPWidgetAnim::AddKeys(Section->Scale[1], MovieScene, Times, ScaleY);

	ROPWidgetAnim::MarkModified(WidgetBlueprint);
	return true;
}

bool UROPWidgetAnimEditorLibrary::AddRenderTranslationTrack(UWidgetBlueprint* WidgetBlueprint, FName AnimName, FName WidgetName,
	const TArray<float>& Times, const TArray<float>& X, const TArray<float>& Y)
{
	UWidgetAnimation* Animation = ROPWidgetAnim::FindAnimation(WidgetBlueprint, AnimName);
	if (nullptr == Animation || Times.Num() == 0 || Times.Num() != X.Num() || Times.Num() != Y.Num())
	{
		return false;
	}

	Animation->Modify();
	UMovieScene* MovieScene = Animation->MovieScene;
	MovieScene->Modify();

	const FGuid Guid = ROPWidgetAnim::FindOrAddBinding(WidgetBlueprint, Animation, WidgetName);
	if (!Guid.IsValid())
	{
		return false;
	}

	UMovieScene2DTransformTrack* Track = MovieScene->AddTrack<UMovieScene2DTransformTrack>(Guid);
	if (nullptr == Track)
	{
		return false;
	}
	Track->SetPropertyNameAndPath(TEXT("RenderTransform"), TEXT("RenderTransform"));

	UMovieScene2DTransformSection* Section = Cast<UMovieScene2DTransformSection>(Track->CreateNewSection());
	Section->SetRange(TRange<FFrameNumber>::All());
	Section->SetMask(FMovieScene2DTransformMask(EMovieScene2DTransformChannel::Translation));
	Track->AddSection(*Section);

	ROPWidgetAnim::AddKeys(Section->Translation[0], MovieScene, Times, X);
	ROPWidgetAnim::AddKeys(Section->Translation[1], MovieScene, Times, Y);

	ROPWidgetAnim::MarkModified(WidgetBlueprint);
	return true;
}

FString UROPWidgetAnimEditorLibrary::DescribeWidgetAnimations(UWidgetBlueprint* WidgetBlueprint)
{
	if (nullptr == WidgetBlueprint)
	{
		return TEXT("no blueprint");
	}

	TArray<FString> Lines;
	for (const UWidgetAnimation* Animation : WidgetBlueprint->Animations)
	{
		if (nullptr == Animation || nullptr == Animation->MovieScene)
		{
			continue;
		}

		const UMovieScene* MovieScene = Animation->MovieScene;
		const TRange<FFrameNumber> Range = MovieScene->GetPlaybackRange();
		Lines.Add(FString::Printf(TEXT("%s range %.3f..%.3f s, bindings %d"), *Animation->GetName(),
			MovieScene->GetTickResolution().AsSeconds(Range.GetLowerBoundValue()),
			MovieScene->GetTickResolution().AsSeconds(Range.GetUpperBoundValue()),
			Animation->AnimationBindings.Num()));

		for (const FWidgetAnimationBinding& Binding : Animation->AnimationBindings)
		{
			const FMovieSceneBinding* SceneBinding = MovieScene->FindBinding(Binding.AnimationGuid);
			Lines.Add(FString::Printf(TEXT("  widget %s (root %d) tracks %d"), *Binding.WidgetName.ToString(), Binding.bIsRootWidget,
				SceneBinding ? SceneBinding->GetTracks().Num() : -1));
			if (nullptr == SceneBinding)
			{
				continue;
			}

			for (const UMovieSceneTrack* Track : SceneBinding->GetTracks())
			{
				for (const UMovieSceneSection* Section : Track->GetAllSections())
				{
					if (const UMovieSceneFloatSection* FloatSection = Cast<UMovieSceneFloatSection>(Section))
					{
						const UMovieScenePropertyTrack* PropertyTrack = Cast<UMovieScenePropertyTrack>(Track);
						Lines.Add(FString::Printf(TEXT("    float %s : %s"), PropertyTrack ? *PropertyTrack->GetPropertyName().ToString() : TEXT("?"),
							*ROPWidgetAnim::DescribeChannel(FloatSection->GetChannel(), MovieScene)));
					}
					else if (const UMovieScene2DTransformSection* TransformSection = Cast<UMovieScene2DTransformSection>(Section))
					{
						Lines.Add(FString::Printf(TEXT("    scaleX : %s"), *ROPWidgetAnim::DescribeChannel(TransformSection->Scale[0], MovieScene)));
						Lines.Add(FString::Printf(TEXT("    scaleY : %s"), *ROPWidgetAnim::DescribeChannel(TransformSection->Scale[1], MovieScene)));
					}
				}
			}
		}
	}

	return Lines.Num() ? FString::Join(Lines, TEXT("\n")) : TEXT("no animations");
}
