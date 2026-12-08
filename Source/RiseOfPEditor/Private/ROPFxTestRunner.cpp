#include "ROPFxTestRunner.h"

#include "Animation/AnimSequenceBase.h"
#include "Animation/SkeletalMeshActor.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Containers/Ticker.h"
#include "Editor.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Kismet/GameplayStatics.h"
#include "LevelEditorSubsystem.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "NiagaraActor.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "ROPNiagaraEditorLibrary.h"
#include "TextureResource.h"

namespace ROPFxTest
{
	static const FName Tag(TEXT("ROP_FXTest"));

	enum class EStage : uint8 { Idle, WaitSimulate, Warmup, Capture, WaitEnd, Done };

	struct FRun
	{
		FROPFxTestParams P;
		EStage Stage = EStage::Idle;
		double StageStart = 0.0;
		double NextLog = 0.0;
		double T0 = 0.0;  // timeline start (real seconds): FX activated + anim restarted here
		bool bPrepared = false;
		TArray<bool> ShotDone;
		TArray<TWeakObjectPtr<AActor>> EditorActors;
		FString Report;
		FTSTicker::FDelegateHandle Ticker;
	};

	static TUniquePtr<FRun> Run;
	static FString LastReport;

	UWorld* EditorWorld() { return GEditor ? GEditor->GetEditorWorldContext().World() : nullptr; }

	void Log(const FString& S)
	{
		Run->Report += S + TEXT("\n");
		UE_LOG(LogTemp, Log, TEXT("[fxtest] %s"), *S);
	}

	void DestroyEditorActors()
	{
		UWorld* W = EditorWorld();
		for (const TWeakObjectPtr<AActor>& A : Run->EditorActors)
		{
			if (A.IsValid() && W)
			{
				W->EditorDestroyActor(A.Get(), true);
			}
		}
		Run->EditorActors.Reset();
	}

	void Finish()
	{
		DestroyEditorActors();
		Log(TEXT("done"));
		LastReport = Run->Report;
		const FString Dir = Run->P.OutDir;
		FFileHelper::SaveStringToFile(LastReport, *(Dir / TEXT("_fxtest_report.txt")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		FFileHelper::SaveStringToFile(TEXT("done"), *(Dir / TEXT("_fxtest_done.txt")));
		FTSTicker::GetCoreTicker().RemoveTicker(Run->Ticker);
		Run.Reset();
	}

	bool SpawnEditorActors()
	{
		const FROPFxTestParams& P = Run->P;
		UWorld* W = EditorWorld();
		const FRotator Rot(0.f, P.Yaw, 0.f);
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		ASkeletalMeshActor* Boss = W->SpawnActor<ASkeletalMeshActor>(P.Location, Rot, SP);
		if (!Boss)
		{
			return false;
		}
		Boss->SetActorLabel(TEXT("ROP_FXTest_Boss"));
		Boss->Tags.Add(Tag);
		USkeletalMeshComponent* Comp = Boss->GetSkeletalMeshComponent();
		Comp->SetSkeletalMeshAsset(P.Mesh);
		if (P.Anim)
		{
			Comp->SetAnimationMode(EAnimationMode::AnimationSingleNode);
			Comp->OverrideAnimationData(P.Anim, false, !P.bHoldAnim, P.AnimTime, P.bHoldAnim ? 0.f : 1.f);
		}
		Run->EditorActors.Add(Boss);
		if (!P.bSpawnFx)
		{
			return true;
		}

		ANiagaraActor* Fx = W->SpawnActor<ANiagaraActor>(P.Location, Rot, SP);
		if (!Fx)
		{
			return false;
		}
		Fx->SetActorLabel(TEXT("ROP_FXTest_FX"));
		Fx->Tags.Add(Tag);
		UNiagaraComponent* NC = Fx->GetNiagaraComponent();
		// activated by the timeline at t = 0 (the first ~1-2 s of Simulate hitch, so auto-activate made times unreliable)
		NC->SetAutoActivate(false);
		NC->SetAsset(P.System);
		NC->AttachToComponent(Comp, FAttachmentTransformRules::SnapToTargetNotIncludingScale, P.AttachSocket);
		Run->EditorActors.Add(Fx);
		return true;
	}

	template <class T>
	T* FindPlayActor(UWorld* W)
	{
		TArray<AActor*> Found;
		UGameplayStatics::GetAllActorsWithTag(W, Tag, Found);
		for (AActor* A : Found)
		{
			if (T* Typed = Cast<T>(A))
			{
				return Typed;
			}
		}
		return nullptr;
	}

	bool CaptureShot(UWorld* W, ASkeletalMeshActor* Boss, const FROPFxTestShot& S)
	{
		const FROPFxTestParams& P = Run->P;
		const FVector B = Boss->GetActorLocation();
		FVector Cam, At;
		if (S.bUseOffsets)
		{
			Cam = B + S.CamOffset;
			At = B + S.AtOffset;
		}
		else
		{
			const float Ang = FMath::DegreesToRadians(P.Yaw + S.SideDeg);
			Cam = B + FVector(FMath::Cos(Ang) * S.Distance, FMath::Sin(Ang) * S.Distance, S.CamHeight);
			At = B + FVector(0.f, 0.f, S.AimZ);
		}
		const FRotator Rot = (At - Cam).Rotation();

		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ASceneCapture2D* Cap = W->SpawnActor<ASceneCapture2D>(Cam, Rot, SP);
		if (!Cap)
		{
			return false;
		}
		UTextureRenderTarget2D* RT = NewObject<UTextureRenderTarget2D>(GetTransientPackage());
		RT->RenderTargetFormat = RTF_RGBA8_SRGB;
		RT->ClearColor = FLinearColor::Black;
		RT->InitAutoFormat(P.Width, P.Height);
		RT->UpdateResourceImmediate(true);

		USceneCaptureComponent2D* C = Cap->GetCaptureComponent2D();
		C->bCaptureEveryFrame = false;
		C->bCaptureOnMovement = false;
		C->TextureTarget = RT;
		C->CaptureSource = ESceneCaptureSource::SCS_FinalToneCurveHDR;
		C->FOVAngle = P.FOV;
		C->CaptureScene();

		TArray<FColor> Pixels;
		bool bOk = false;
		if (FTextureRenderTargetResource* Res = RT->GameThread_GetRenderTargetResource())
		{
			bOk = Res->ReadPixels(Pixels);
		}
		if (bOk && Pixels.Num() == P.Width * P.Height)
		{
			for (FColor& Px : Pixels)
			{
				Px.A = 255;
			}
			TArray64<uint8> Png;
			FImageUtils::PNGCompressImageArray(P.Width, P.Height, TArrayView64<const FColor>(Pixels.GetData(), Pixels.Num()), Png);
			bOk = FFileHelper::SaveArrayToFile(Png, *(P.OutDir / (S.Name + TEXT(".png"))));
		}
		W->DestroyActor(Cap);
		Log(FString::Printf(TEXT("shot %s %s cam=(%.0f,%.0f,%.0f) at=(%.0f,%.0f,%.0f)"), *S.Name, bOk ? TEXT("ok") : TEXT("FAILED"),
			Cam.X - B.X, Cam.Y - B.Y, Cam.Z - B.Z, At.X - B.X, At.Y - B.Y, At.Z - B.Z));
		return bOk;
	}

	float ShotTime(const FROPFxTestShot& S) { return S.Time < 0.f ? Run->P.WarmupSeconds : S.Time; }

	float EndTime()
	{
		float T = FMath::Max(Run->P.RunSeconds, 0.f);
		for (const FROPFxTestShot& S : Run->P.Shots)
		{
			T = FMath::Max(T, ShotTime(S));
		}
		return T;
	}

	// every Niagara component under the boss mesh (spawned FX + notify FX)
	TArray<UNiagaraComponent*> BossFx(ASkeletalMeshActor* Boss)
	{
		TArray<UNiagaraComponent*> Out;
		TArray<USceneComponent*> Children;
		Boss->GetSkeletalMeshComponent()->GetChildrenComponents(true, Children);
		for (USceneComponent* C : Children)
		{
			if (UNiagaraComponent* N = Cast<UNiagaraComponent>(C))
			{
				Out.Add(N);
			}
		}
		if (Run->P.bSpawnFx)
		{
			if (ANiagaraActor* Fx = FindPlayActor<ANiagaraActor>(Boss->GetWorld()))
			{
				Out.AddUnique(Fx->GetNiagaraComponent());
			}
		}
		return Out;
	}

	void LogState(ASkeletalMeshActor* Boss, double Elapsed)
	{
		USkeletalMeshComponent* SK = Boss->GetSkeletalMeshComponent();
		const FVector B = Boss->GetActorLocation();
		FString S = FString::Printf(TEXT("t=%.2f anim=%.2f"), Elapsed, SK->GetPosition());
		const FVector Cape = SK->GetSocketLocation(TEXT("BN_Cape_G_01"));
		S += FString::Printf(TEXT(" cape=(%.0f,%.0f,%.0f)"), Cape.X - B.X, Cape.Y - B.Y, Cape.Z - B.Z);
		TArray<UNiagaraComponent*> All = BossFx(Boss);
		S += FString::Printf(TEXT(" fx=%d"), All.Num());
		for (UNiagaraComponent* N : All)
		{
			const FVector L = N->GetComponentLocation();
			S += FString::Printf(TEXT(" [%s active=%d complete=%d socket=%s at=(%.0f,%.0f,%.0f)]"),
				N->GetAsset() ? *N->GetAsset()->GetName() : TEXT("None"), N->IsActive() ? 1 : 0, N->IsComplete() ? 1 : 0,
				*N->GetAttachSocketName().ToString(), L.X - B.X, L.Y - B.Y, L.Z - B.Z);
		}
		Log(S);
	}

	void Prepare(ASkeletalMeshActor* Boss)
	{
		USkeletalMeshComponent* SK = Boss->GetSkeletalMeshComponent();
		for (const FName& Bone : Run->P.ReportBones)
		{
			const FVector L = SK->GetSocketLocation(Bone);
			Log(FString::Printf(TEXT("bone %s = (%.0f, %.0f, %.0f)"), *Bone.ToString(), L.X, L.Y, L.Z));
		}
	}

	// returns true when the timeline is over
	bool RunTimeline(double Elapsed)
	{
		const FROPFxTestParams& P = Run->P;
		UWorld* W = GEditor->PlayWorld;
		ASkeletalMeshActor* Boss = W ? FindPlayActor<ASkeletalMeshActor>(W) : nullptr;
		if (!Boss)
		{
			Log(TEXT("ERROR boss not found in the Simulate world"));
			return true;
		}
		if (!Run->bPrepared)
		{
			Run->bPrepared = true;
			Run->ShotDone.Init(false, P.Shots.Num());
			Run->T0 = FPlatformTime::Seconds();
			// t = 0: restart the animation at AnimTime and activate the spawned FX
			USkeletalMeshComponent* SK = Boss->GetSkeletalMeshComponent();
			SK->SetPosition(P.AnimTime, false);
			if (!P.bHoldAnim)
			{
				SK->Play(false);
			}
			if (P.bSpawnFx)
			{
				if (ANiagaraActor* Fx = FindPlayActor<ANiagaraActor>(W))
				{
					Fx->GetNiagaraComponent()->Activate(true);
				}
			}
			Prepare(Boss);
			return false;
		}
		Elapsed = FPlatformTime::Seconds() - Run->T0;
		if (P.LogInterval > 0.f && Elapsed >= Run->NextLog)
		{
			LogState(Boss, Elapsed);
			Run->NextLog = Elapsed + P.LogInterval;
		}
		for (int32 i = 0; i < P.Shots.Num(); ++i)
		{
			if (!Run->ShotDone[i] && Elapsed >= ShotTime(P.Shots[i]))
			{
				Run->ShotDone[i] = true;
				Log(FString::Printf(TEXT("t=%.2f anim=%.2f"), Elapsed, Boss->GetSkeletalMeshComponent()->GetPosition()));
				CaptureShot(W, Boss, P.Shots[i]);
			}
		}
		if (Elapsed < EndTime())
		{
			return false;
		}
		if (!P.DumpEmitter.IsNone())
		{
			for (UNiagaraComponent* N : BossFx(Boss))
			{
				if (!P.bSpawnFx || N->GetOwner() != Boss)
				{
					Log(UROPNiagaraEditorLibrary::DumpParticleData(N, P.DumpEmitter, P.OutDir / (P.DumpName + TEXT(".csv"))));
					break;
				}
			}
		}
		LogState(Boss, Elapsed);
		return true;
	}

	bool Tick(float)
	{
		if (!Run.IsValid())
		{
			return false;
		}
		const double Now = FPlatformTime::Seconds();
		const double InStage = Now - Run->StageStart;
		ULevelEditorSubsystem* LES = GEditor->GetEditorSubsystem<ULevelEditorSubsystem>();
		switch (Run->Stage)
		{
		case EStage::WaitSimulate:
			if (GEditor->PlayWorld)
			{
				Log(FString::Printf(TEXT("simulate started after %.1f s"), InStage));
				Run->Stage = EStage::Warmup;
				Run->StageStart = Now;
			}
			else if (InStage > 30.0)
			{
				Log(TEXT("ERROR simulate did not start within 30 s"));
				Finish();
				return false;
			}
			break;
		case EStage::Warmup:  // timeline: periodic log + timed shots until EndTime(); starts after 1 s of settling
			if (InStage >= 1.0 && RunTimeline(InStage))
			{
				LES->EditorRequestEndPlay();
				Run->Stage = EStage::WaitEnd;
				Run->StageStart = Now;
			}
			break;
		case EStage::WaitEnd:
			if (!GEditor->PlayWorld && !GEditor->IsPlaySessionInProgress())
			{
				Finish();
				return false;
			}
			if (InStage > 30.0)
			{
				Log(TEXT("ERROR simulate did not end within 30 s"));
				Finish();
				return false;
			}
			break;
		default:
			break;
		}
		return true;
	}
}

FString UROPFxTestRunner::StartFxTest(const FROPFxTestParams& Params)
{
	using namespace ROPFxTest;
	if (Run.IsValid())
	{
		return TEXT("a test is already running");
	}
	if (!GEditor || GEditor->PlayWorld || GEditor->IsPlaySessionInProgress())
	{
		return TEXT("a play / simulate session is in progress - stop it first");
	}
	UWorld* W = EditorWorld();
	if (!W || (!Params.RequiredMap.IsEmpty() && !W->GetPathName().Contains(Params.RequiredMap)))
	{
		return FString::Printf(TEXT("open map %s first (current %s)"), *Params.RequiredMap, W ? *W->GetPathName() : TEXT("none"));
	}
	if ((Params.bSpawnFx && !Params.System) || !Params.Mesh || Params.OutDir.IsEmpty())
	{
		return TEXT("Mesh, OutDir (and System when bSpawnFx) are required");
	}
	IFileManager::Get().MakeDirectory(*Params.OutDir, true);
	IFileManager::Get().Delete(*(Params.OutDir / TEXT("_fxtest_done.txt")));

	Run = MakeUnique<FRun>();
	Run->P = Params;
	Log(FString::Printf(TEXT("fx %s, anim %s at %.2f s%s, warmup %.1f s"),
		Params.bSpawnFx && Params.System ? *Params.System->GetPathName() : TEXT("(not spawned - anim notifies only)"),
		Params.Anim ? *Params.Anim->GetName() : TEXT("none"), Params.AnimTime, Params.bHoldAnim ? TEXT(" (held)") : TEXT(""), Params.WarmupSeconds));

	// leftovers of an aborted run
	TArray<AActor*> Old;
	UGameplayStatics::GetAllActorsWithTag(W, Tag, Old);
	for (AActor* A : Old)
	{
		W->EditorDestroyActor(A, true);
	}
	if (!SpawnEditorActors())
	{
		Log(TEXT("ERROR spawn failed"));
		Finish();
		return TEXT("spawn failed");
	}
	GEditor->GetEditorSubsystem<ULevelEditorSubsystem>()->EditorPlaySimulate();
	Run->Stage = EStage::WaitSimulate;
	Run->StageStart = FPlatformTime::Seconds();
	Run->Ticker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&ROPFxTest::Tick), 0.0f);
	return FString();
}

bool UROPFxTestRunner::IsFxTestRunning()
{
	return ROPFxTest::Run.IsValid();
}

FString UROPFxTestRunner::GetLastFxTestReport()
{
	return ROPFxTest::LastReport;
}

void UROPFxTestRunner::CancelFxTest()
{
	using namespace ROPFxTest;
	if (!Run.IsValid())
	{
		return;
	}
	if (GEditor && GEditor->PlayWorld)
	{
		GEditor->GetEditorSubsystem<ULevelEditorSubsystem>()->EditorRequestEndPlay();
	}
	Log(TEXT("cancelled"));
	Finish();
}
