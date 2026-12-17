#include "ROPAnimImportLibrary.h"

#include "Animation/AnimData/IAnimationDataController.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Dom/JsonObject.h"
#include "FileHelpers.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/ScopedSlowTask.h"
#include "ROPEditorSettings.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/Package.h"

namespace ROPPsa
{
	struct FSeq
	{
		FString Name;
		int32 NumBones = 0;
		float AnimRate = 0.f;
		int32 FirstRawFrame = 0;
		int32 NumRawFrames = 0;
	};

	struct FData
	{
		TArray<FString> Bones;
		TArray<FSeq> Seqs;
		TArray<float> Keys;      // per key: px py pz qx qy qz qw time
		TArray<float> ScaleKeys; // per key: sx sy sz time (optional)
	};

	static FString ReadName(const uint8* P, int32 Len)
	{
		FString S;
		for (int32 i = 0; i < Len && P[i]; ++i)
		{
			S.AppendChar(static_cast<TCHAR>(P[i]));
		}
		return S;
	}

	static bool Load(const FString& File, FData& Out)
	{
		TArray<uint8> B;
		if (!FFileHelper::LoadFileToArray(B, *File))
		{
			return false;
		}
		int64 Pos = 0;
		while (Pos + 32 <= B.Num())
		{
			const uint8* H = B.GetData() + Pos;
			const FString Id = ReadName(H, 20);
			const int32 Size = *reinterpret_cast<const int32*>(H + 24);
			const int32 Count = *reinterpret_cast<const int32*>(H + 28);
			const uint8* D = H + 32;
			if (Size < 0 || Count < 0 || Pos + 32 + int64(Size) * Count > B.Num())
			{
				return false;
			}
			if (Id.StartsWith(TEXT("BONENAMES")))
			{
				for (int32 i = 0; i < Count; ++i)
				{
					Out.Bones.Add(ReadName(D + i * Size, 64));
				}
			}
			else if (Id.StartsWith(TEXT("ANIMINFO")))
			{
				for (int32 i = 0; i < Count; ++i)
				{
					const uint8* R = D + i * Size;
					FSeq S;
					S.Name = ReadName(R, 64);
					S.NumBones = *reinterpret_cast<const int32*>(R + 128);
					S.AnimRate = *reinterpret_cast<const float*>(R + 152);
					S.FirstRawFrame = *reinterpret_cast<const int32*>(R + 160);
					S.NumRawFrames = *reinterpret_cast<const int32*>(R + 164);
					Out.Seqs.Add(S);
				}
			}
			else if (Id.StartsWith(TEXT("ANIMKEYS")) && Size == 32)
			{
				Out.Keys.SetNumUninitialized(Count * 8);
				FMemory::Memcpy(Out.Keys.GetData(), D, int64(Count) * 32);
			}
			else if (Id.StartsWith(TEXT("SCALEKEYS")) && Size == 16)
			{
				Out.ScaleKeys.SetNumUninitialized(Count * 4);
				FMemory::Memcpy(Out.ScaleKeys.GetData(), D, int64(Count) * 16);
			}
			Pos += 32 + int64(Size) * Count;
		}
		return Out.Bones.Num() > 0 && Out.Seqs.Num() > 0;
	}

	// UE 5.8 only accepts frame rates that are a multiple or a factor of 30 fps
	static bool IsUsableRate(float Rate, int32& OutWhole)
	{
		OutWhole = FMath::RoundToInt(Rate);
		return OutWhole > 0 && FMath::Abs(Rate - OutWhole) < 0.001f * Rate && (OutWhole % 30 == 0 || 30 % OutWhole == 0);
	}

	/** Target rate and key count: the source ones if usable, else 60 fps over the same length. */
	static int32 PlanKeys(float SrcRate, int32 SrcKeys, int32& OutRate)
	{
		if (SrcKeys < 2)
		{
			OutRate = 30;
			return SrcKeys;
		}
		if (IsUsableRate(SrcRate, OutRate))
		{
			return SrcKeys;
		}
		OutRate = 60;
		return FMath::Max(2, FMath::RoundToInt(double(SrcKeys - 1) / SrcRate * OutRate) + 1);
	}

	/** Per-track keys at the source rate -> N keys at OutRate (positions / scales linear, rotations slerp). */
	static void Resample(float SrcRate, int32 SrcKeys, int32 OutRate, int32 N, TArray<FVector3f>& P, TArray<FQuat4f>& Q, TArray<FVector3f>& S)
	{
		if (N == SrcKeys && FMath::IsNearlyEqual(SrcRate, float(OutRate), 0.001f * SrcRate))
		{
			return;
		}
		TArray<FVector3f> P2, S2;
		TArray<FQuat4f> Q2;
		P2.SetNum(N); S2.SetNum(N); Q2.SetNum(N);
		for (int32 i = 0; i < N; ++i)
		{
			const double F = FMath::Min(double(SrcKeys - 1), double(i) / OutRate * SrcRate);
			const int32 A = FMath::FloorToInt(F), B = FMath::Min(A + 1, SrcKeys - 1);
			const float T = float(F - A);
			P2[i] = FMath::Lerp(P[A], P[B], T);
			S2[i] = FMath::Lerp(S[A], S[B], T);
			Q2[i] = FQuat4f::Slerp(Q[A], Q[B], T).GetNormalized();
		}
		P = MoveTemp(P2); S = MoveTemp(S2); Q = MoveTemp(Q2);
	}
}

bool UROPAnimImportLibrary::GetPsaInfo(const FString& PsaFile, TArray<FString>& OutNames, TArray<int32>& OutFrames, TArray<float>& OutRates,
	TArray<FString>& OutBones)
{
	ROPPsa::FData D;
	if (!ROPPsa::Load(PsaFile, D))
	{
		return false;
	}
	for (const ROPPsa::FSeq& S : D.Seqs)
	{
		OutNames.Add(S.Name);
		OutFrames.Add(S.NumRawFrames);
		OutRates.Add(S.AnimRate);
	}
	OutBones = D.Bones;
	return true;
}

UAnimSequence* UROPAnimImportLibrary::ImportPsaSequence(const FString& PsaFile, int32 SequenceIndex, USkeleton* Skeleton, const FString& AssetPath,
	float FrameRate, bool bReplaceExisting, const TArray<FString>& TrackBones, FString& OutReport)
{
	TSet<FString> Only(TrackBones);
	OutReport.Reset();
	ROPPsa::FData D;
	if (!Skeleton || !ROPPsa::Load(PsaFile, D) || !D.Seqs.IsValidIndex(SequenceIndex) || FrameRate <= 0.f)
	{
		OutReport = TEXT("bad input or unreadable psa");
		return nullptr;
	}
	const ROPPsa::FSeq& S = D.Seqs[SequenceIndex];
	const int32 NumBones = D.Bones.Num();
	if (S.NumRawFrames < 1 || int64(S.FirstRawFrame + S.NumRawFrames) * NumBones * 8 > D.Keys.Num())
	{
		OutReport = TEXT("key count does not match the sequence");
		return nullptr;
	}
	const bool bHasScale = D.ScaleKeys.Num() == D.Keys.Num() / 2;

	const FString Name = FPackageName::GetShortName(AssetPath);
	UPackage* Package = CreatePackage(*AssetPath);
	Package->FullyLoad();
	UAnimSequence* Seq = FindObject<UAnimSequence>(Package, *Name);
	const bool bNew = Seq == nullptr;
	if (!bNew && !bReplaceExisting)
	{
		OutReport = TEXT("exists");
		return Seq;
	}
	if (bNew)
	{
		Seq = NewObject<UAnimSequence>(Package, *Name, RF_Public | RF_Standalone | RF_Transactional);
	}
	Seq->SetSkeleton(Skeleton);

	const FReferenceSkeleton& Ref = Skeleton->GetReferenceSkeleton();
	const int32 NumFrames = S.NumRawFrames;
	int32 OutRate = 30;
	const int32 OutKeys = ROPPsa::PlanKeys(FrameRate, NumFrames, OutRate);
	IAnimationDataController& C = Seq->GetController();
	C.OpenBracket(NSLOCTEXT("ROPAnimImport", "ImportPsa", "Import PSA"), false);
	const FTimingSnapshot Timing = CaptureTiming(Seq);
	C.InitializeModel();
	C.ResetModel(false);
	C.SetFrameRate(FFrameRate(OutRate, 1), false);
	C.SetNumberOfFrames(FFrameNumber(FMath::Max(1, OutKeys - 1)), false);

	TArray<FVector3f> P;
	TArray<FQuat4f> Q;
	TArray<FVector3f> Sc;
	int32 Tracks = 0, Untracked = 0;
	TArray<FString> Missing;
	for (int32 b = 0; b < NumBones; ++b)
	{
		if (Only.Num() && !Only.Contains(D.Bones[b]))
		{
			++Untracked;
			continue;
		}
		const FName Bone(*D.Bones[b]);
		if (Ref.FindBoneIndex(Bone) == INDEX_NONE)
		{
			Missing.Add(D.Bones[b]);
			continue;
		}
		// psa stores the rotation of every bone except the root conjugated (ActorX convention). Mirroring Y then gives
		// (x, -y, z, w) for child bones and (-x, y, -z, w) for the root. The root only matters when it is not identity
		// (2026-12-03: Arlecchino chain sword, root BN_Handle pitch 90 came out as pitch -90 = weapon upside down).
		const bool bRootBone = Ref.GetParentIndex(Ref.FindBoneIndex(Bone)) == INDEX_NONE;
		P.SetNum(NumFrames);
		Q.SetNum(NumFrames);
		Sc.SetNum(NumFrames);
		for (int32 f = 0; f < NumFrames; ++f)
		{
			const int64 K = (int64(S.FirstRawFrame + f) * NumBones + b);
			const float* k = D.Keys.GetData() + K * 8;
			P[f] = FVector3f(k[0], -k[1], k[2]);
			FQuat4f R = bRootBone ? FQuat4f(-k[3], k[4], -k[5], k[6]) : FQuat4f(k[3], -k[4], k[5], k[6]);
			R.Normalize();
			Q[f] = R;
			if (bHasScale)
			{
				const float* s = D.ScaleKeys.GetData() + K * 4;
				Sc[f] = FVector3f(s[0], s[1], s[2]);
			}
			else
			{
				Sc[f] = FVector3f::OneVector;
			}
		}
		// make the rotation keys continuous (q and -q are the same rotation; flips break interpolation)
		for (int32 f = 1; f < NumFrames; ++f)
		{
			if ((Q[f] | Q[f - 1]) < 0.f)
			{
				Q[f] = Q[f] * -1.f;
			}
		}
		ROPPsa::Resample(FrameRate, NumFrames, OutRate, OutKeys, P, Q, Sc);
		C.AddBoneCurve(Bone, false);
		C.SetBoneTrackKeys(Bone, P, Q, Sc, false);
		++Tracks;
	}
	C.NotifyPopulated();
	C.CloseBracket(false);
	RestoreTiming(Seq, Timing);

	Seq->MarkPackageDirty();
	if (bNew)
	{
		FAssetRegistryModule::AssetCreated(Seq);
	}
	OutReport = FString::Printf(TEXT("frames %d rate %.3f -> keys %d at %d fps, tracks %d untracked %d missing %d%s%s"), NumFrames, FrameRate, OutKeys, OutRate,
		Tracks, Untracked, Missing.Num(),
		Missing.Num() ? TEXT(": ") : TEXT(""), *FString::Join(Missing, TEXT(",")));
	return Seq;
}

UAnimSequence* UROPAnimImportLibrary::ImportPsaAdditiveSequence(const FString& PsaFile, int32 SequenceIndex, USkeleton* Skeleton,
	const FString& AssetPath, float FrameRate, bool bReplaceExisting, const TArray<FString>& TrackBones, int32 AdditiveType, FString& OutReport)
{
	OutReport.Reset();
	ROPPsa::FData D;
	if (!Skeleton || !ROPPsa::Load(PsaFile, D) || !D.Seqs.IsValidIndex(SequenceIndex) || FrameRate <= 0.f || (AdditiveType != 1 && AdditiveType != 2))
	{
		OutReport = TEXT("bad input or unreadable psa");
		return nullptr;
	}
	const ROPPsa::FSeq& S = D.Seqs[SequenceIndex];
	const int32 NumPsaBones = D.Bones.Num();
	if (S.NumRawFrames < 1 || int64(S.FirstRawFrame + S.NumRawFrames) * NumPsaBones * 8 > D.Keys.Num())
	{
		OutReport = TEXT("key count does not match the sequence");
		return nullptr;
	}
	const bool bHasScale = D.ScaleKeys.Num() == D.Keys.Num() / 2;
	const bool bMesh = AdditiveType == 2;
	TSet<FString> Only(TrackBones);

	const FReferenceSkeleton& Ref = Skeleton->GetReferenceSkeleton();
	const TArray<FTransform>& RefPose = Ref.GetRefBonePose();
	const int32 NumSk = Ref.GetNum();
	TArray<int32> PsaOf;  // skeleton bone -> psa bone (INDEX_NONE if absent)
	PsaOf.Init(INDEX_NONE, NumSk);
	TArray<FString> Missing;
	for (int32 b = 0; b < NumPsaBones; ++b)
	{
		const int32 Si = Ref.FindBoneIndex(FName(*D.Bones[b]));
		if (Si == INDEX_NONE)
		{
			Missing.Add(D.Bones[b]);
		}
		else
		{
			PsaOf[Si] = b;
		}
	}
	// a skeleton bone uses the psa delta only if it has a track in the original (local space) - mesh space: all psa bones
	TArray<bool> UseDelta;
	UseDelta.Init(false, NumSk);
	for (int32 i = 0; i < NumSk; ++i)
	{
		UseDelta[i] = PsaOf[i] != INDEX_NONE && (bMesh || !Only.Num() || Only.Contains(D.Bones[PsaOf[i]]));
	}
	// base mesh-space rotations (skeleton order is parent-first)
	TArray<FQuat> BaseMesh;
	BaseMesh.SetNum(NumSk);
	for (int32 i = 0; i < NumSk; ++i)
	{
		const int32 P = Ref.GetParentIndex(i);
		BaseMesh[i] = P == INDEX_NONE ? RefPose[i].GetRotation() : BaseMesh[P] * RefPose[i].GetRotation();
		BaseMesh[i].Normalize();
	}

	const int32 NumFrames = S.NumRawFrames;
	TArray<TArray<FVector3f>> Pos, Scl;
	TArray<TArray<FQuat4f>> Rot;
	Pos.SetNum(NumSk);
	Rot.SetNum(NumSk);
	Scl.SetNum(NumSk);
	TArray<FQuat> Mesh;
	Mesh.SetNum(NumSk);
	for (int32 f = 0; f < NumFrames; ++f)
	{
		for (int32 i = 0; i < NumSk; ++i)
		{
			FQuat DR = FQuat::Identity;
			FVector DT = FVector::ZeroVector, DS = FVector::OneVector;
			if (UseDelta[i])
			{
				const int64 K = int64(S.FirstRawFrame + f) * NumPsaBones + PsaOf[i];
				const float* k = D.Keys.GetData() + K * 8;
				DT = FVector(k[0], -k[1], k[2]);
				// root bone: not conjugated in the psa (see ImportPsaSequence)
				DR = Ref.GetParentIndex(i) == INDEX_NONE ? FQuat(-k[3], k[4], -k[5], k[6]) : FQuat(k[3], -k[4], k[5], k[6]);
				DR.Normalize();
				if (bHasScale)
				{
					const float* s = D.ScaleKeys.GetData() + K * 4;
					DS = FVector(s[0], s[1], s[2]);
				}
			}
			const FTransform& B = RefPose[i];
			FQuat R;
			if (bMesh)
			{
				Mesh[i] = DR * BaseMesh[i];
				Mesh[i].Normalize();
				const int32 P = Ref.GetParentIndex(i);
				R = P == INDEX_NONE ? Mesh[i] : Mesh[P].Inverse() * Mesh[i];
			}
			else
			{
				R = DR * B.GetRotation();
			}
			R.Normalize();
			Pos[i].Add(FVector3f(DT + B.GetTranslation()));
			Rot[i].Add(FQuat4f(R));
			Scl[i].Add(FVector3f(DS * B.GetScale3D()));
		}
	}

	const FString Name = FPackageName::GetShortName(AssetPath);
	UPackage* Package = CreatePackage(*AssetPath);
	Package->FullyLoad();
	UAnimSequence* Seq = FindObject<UAnimSequence>(Package, *Name);
	const bool bNew = Seq == nullptr;
	if (!bNew && !bReplaceExisting)
	{
		OutReport = TEXT("exists");
		return Seq;
	}
	if (bNew)
	{
		Seq = NewObject<UAnimSequence>(Package, *Name, RF_Public | RF_Standalone | RF_Transactional);
	}
	Seq->SetSkeleton(Skeleton);
	IAnimationDataController& C = Seq->GetController();
	C.OpenBracket(NSLOCTEXT("ROPAnimImport", "ImportPsaAdd", "Import additive PSA"), false);
	const FTimingSnapshot Timing = CaptureTiming(Seq);
	C.InitializeModel();
	C.ResetModel(false);
	int32 OutRate = 30;
	const int32 OutKeys = ROPPsa::PlanKeys(FrameRate, NumFrames, OutRate);
	C.SetFrameRate(FFrameRate(OutRate, 1), false);
	C.SetNumberOfFrames(FFrameNumber(FMath::Max(1, OutKeys - 1)), false);
	int32 Tracks = 0;
	for (int32 i = 0; i < NumSk; ++i)
	{
		// local space: bones without a delta keep the ref pose = no track; mesh space: every bone a parent change can move
		if (!bMesh && !UseDelta[i])
		{
			continue;
		}
		for (int32 f = 1; f < NumFrames; ++f)
		{
			if ((Rot[i][f] | Rot[i][f - 1]) < 0.f)
			{
				Rot[i][f] = Rot[i][f] * -1.f;
			}
		}
		ROPPsa::Resample(FrameRate, NumFrames, OutRate, OutKeys, Pos[i], Rot[i], Scl[i]);
		const FName Bone = Ref.GetBoneName(i);
		C.AddBoneCurve(Bone, false);
		C.SetBoneTrackKeys(Bone, Pos[i], Rot[i], Scl[i], false);
		++Tracks;
	}
	C.NotifyPopulated();
	C.CloseBracket(false);
	RestoreTiming(Seq, Timing);
	Seq->MarkPackageDirty();
	if (bNew)
	{
		FAssetRegistryModule::AssetCreated(Seq);
	}
	OutReport = FString::Printf(TEXT("additive %s frames %d rate %.3f -> keys %d at %d fps, tracks %d missing %d%s%s"), bMesh ? TEXT("mesh") : TEXT("local"),
		NumFrames, FrameRate, OutKeys, OutRate, Tracks, Missing.Num(), Missing.Num() ? TEXT(": ") : TEXT(""), *FString::Join(Missing, TEXT(",")));
	return Seq;
}

namespace ROPFModel
{
	static bool LoadArray(const FString& File, TArray<TSharedPtr<FJsonValue>>& Out)
	{
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *File))
		{
			return false;
		}
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
		return FJsonSerializer::Deserialize(Reader, Out);
	}

	static TSharedPtr<FJsonObject> FindExport(const TArray<TSharedPtr<FJsonValue>>& Exports, const FString& Type)
	{
		for (const TSharedPtr<FJsonValue>& V : Exports)
		{
			const TSharedPtr<FJsonObject> O = V.IsValid() ? V->AsObject() : nullptr;
			FString T;
			if (O.IsValid() && O->TryGetStringField(TEXT("Type"), T) && T == Type)
			{
				return O;
			}
		}
		return nullptr;
	}

	/** "LiesofP/Content/A/B.12" -> "/Game/A/B", "Engine/Content/A/B.0" -> "/Engine/A/B" */
	static FString ToGamePath(FString P)
	{
		int32 Dot;
		if (P.FindLastChar(TEXT('.'), Dot))
		{
			P.LeftInline(Dot);
		}
		if (P.RemoveFromStart(TEXT("LiesofP/Content/")))
		{
			return TEXT("/Game/") + P;
		}
		if (P.RemoveFromStart(TEXT("Engine/Content/")))
		{
			return TEXT("/Engine/") + P;
		}
		return P;
	}

	static FString EnumTail(const FString& S)
	{
		int32 I = S.Find(TEXT("::"), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
		return I == INDEX_NONE ? S : S.Mid(I + 2);
	}

	/** Bone names of an original skeleton (index = BoneTreeIndex of TrackToSkeletonMapTable). */
	static const TArray<FString>* SkeletonBones(const FString& ObjectPath, TMap<FString, TArray<FString>>& Cache)
	{
		if (const TArray<FString>* Hit = Cache.Find(ObjectPath))
		{
			return Hit->Num() ? Hit : nullptr;
		}
		TArray<FString>& Names = Cache.Add(ObjectPath);
		FString Rel = ToGamePath(ObjectPath);
		if (!Rel.RemoveFromStart(TEXT("/Game/")))
		{
			return nullptr;
		}
		TArray<TSharedPtr<FJsonValue>> Exports;
		if (!LoadArray(FPaths::Combine(UROPEditorSettings::Get()->FModelContentRoot.Path, Rel + TEXT(".json")), Exports))
		{
			return nullptr;
		}
		const TSharedPtr<FJsonObject> Sk = FindExport(Exports, TEXT("Skeleton"));
		const TSharedPtr<FJsonObject>* RefSk = nullptr;
		if (!Sk.IsValid() || !Sk->TryGetObjectField(TEXT("ReferenceSkeleton"), RefSk))
		{
			return nullptr;
		}
		const TArray<TSharedPtr<FJsonValue>>* Info = nullptr;
		if ((*RefSk)->TryGetArrayField(TEXT("FinalRefBoneInfo"), Info))
		{
			for (const TSharedPtr<FJsonValue>& B : *Info)
			{
				Names.Add(B->AsObject()->GetStringField(TEXT("Name")));
			}
		}
		return Names.Num() ? &Names : nullptr;
	}
}

int32 UROPAnimImportLibrary::ImportPsaPath(const FString& SourcePath, bool bReplaceExisting, USkeleton* FallbackSkeleton, FString& OutReport)
{
	const UROPEditorSettings* Settings = UROPEditorSettings::Get();
	FString Root = FPaths::ConvertRelativePathToFull(Settings->ExtractGameRoot.Path);
	FPaths::NormalizeDirectoryName(Root);
	FString Src = FPaths::ConvertRelativePathToFull(SourcePath);
	FPaths::NormalizeFilename(Src);

	TArray<FString> Files;
	if (Src.EndsWith(TEXT(".psa"), ESearchCase::IgnoreCase))
	{
		Files.Add(Src);
	}
	else
	{
		IFileManager::Get().FindFilesRecursive(Files, *Src, TEXT("*.psa"), true, false);
	}
	Files.Sort();

	TArray<FString> Lines;
	TMap<FString, TArray<FString>> SkeletonCache;
	TMap<FString, USkeleton*> Skeletons;
	int32 Imported = 0, Skipped = 0, Failed = 0;
	FScopedSlowTask Task(Files.Num(), NSLOCTEXT("ROPAnimImport", "BatchPsa", "Importing PSA"));
	Task.MakeDialog(true);
	for (FString File : Files)
	{
		if (Task.ShouldCancel())
		{
			Lines.Add(TEXT("cancelled"));
			break;
		}
		FPaths::NormalizeFilename(File);
		Task.EnterProgressFrame(1, FText::FromString(FPaths::GetBaseFilename(File)));
		FString Rel = File;
		if (!FPaths::MakePathRelativeTo(Rel, *(Root + TEXT("/"))) || Rel.StartsWith(TEXT("..")))
		{
			Lines.Add(FString::Printf(TEXT("SKIP %s: not under ExtractGameRoot %s"), *File, *Root));
			++Skipped;
			continue;
		}
		Rel = FPaths::GetBaseFilename(Rel, false);  // drop ".psa", keep the folders
		const FString AssetPath = TEXT("/Game/") + Rel;
		const FString Name = FPaths::GetBaseFilename(Rel);
		if (!bReplaceExisting && FPackageName::DoesPackageExist(AssetPath))
		{
			Lines.Add(FString::Printf(TEXT("EXISTS %s"), *AssetPath));
			++Skipped;
			continue;
		}

		// original settings (defaults when the cooked JSON omits them)
		USkeleton* Skeleton = FallbackSkeleton;
		float Rate = 30.f, RateScale = 1.f;
		bool bRoot = false, bForceLock = false;
		ERootMotionRootLock::Type Lock = ERootMotionRootLock::RefPose;
		int32 Additive = 0;
		TArray<FString> Tracks;
		bool bJson = false;
		TArray<TSharedPtr<FJsonValue>> Exports;
		if (ROPFModel::LoadArray(FPaths::Combine(Settings->FModelContentRoot.Path, Rel + TEXT(".json")), Exports))
		{
			const TSharedPtr<FJsonObject> A = ROPFModel::FindExport(Exports, TEXT("AnimSequence"));
			const TSharedPtr<FJsonObject>* PP = nullptr;
			if (A.IsValid() && A->TryGetObjectField(TEXT("Properties"), PP))
			{
				bJson = true;
				const TSharedPtr<FJsonObject>& P = *PP;
				double N = 0, Len = 0, D = 0;
				P->TryGetNumberField(TEXT("NumFrames"), N);
				P->TryGetNumberField(TEXT("SequenceLength"), Len);
				if (N > 1 && Len > 0)
				{
					Rate = float((N - 1) / Len);
				}
				if (P->TryGetNumberField(TEXT("RateScale"), D)) { RateScale = float(D); }
				P->TryGetBoolField(TEXT("bEnableRootMotion"), bRoot);
				P->TryGetBoolField(TEXT("bForceRootLock"), bForceLock);
				FString S;
				if (P->TryGetStringField(TEXT("RootMotionRootLock"), S))
				{
					S = ROPFModel::EnumTail(S);
					Lock = S == TEXT("AnimFirstFrame") ? ERootMotionRootLock::AnimFirstFrame : S == TEXT("Zero") ? ERootMotionRootLock::Zero : ERootMotionRootLock::RefPose;
				}
				if (P->TryGetStringField(TEXT("AdditiveAnimType"), S))
				{
					S = ROPFModel::EnumTail(S);
					Additive = S == TEXT("AAT_LocalSpaceBase") ? 1 : S == TEXT("AAT_RotationOffsetMeshSpace") ? 2 : 0;
				}
				const TSharedPtr<FJsonObject>* SkObj = nullptr;
				FString SkPath;
				if (P->TryGetObjectField(TEXT("Skeleton"), SkObj) && (*SkObj)->TryGetStringField(TEXT("ObjectPath"), SkPath))
				{
					const FString GamePath = ROPFModel::ToGamePath(SkPath);
					USkeleton*& Cached = Skeletons.FindOrAdd(GamePath);
					if (!Cached)
					{
						Cached = LoadObject<USkeleton>(nullptr, *(GamePath + TEXT(".") + FPackageName::GetShortName(GamePath)));
					}
					if (Cached)
					{
						Skeleton = Cached;
					}
					const TArray<FString>* Bones = ROPFModel::SkeletonBones(SkPath, SkeletonCache);
					const TArray<TSharedPtr<FJsonValue>>* Map = nullptr;
					if (Bones && P->TryGetArrayField(TEXT("TrackToSkeletonMapTable"), Map))
					{
						for (const TSharedPtr<FJsonValue>& T : *Map)
						{
							const int32 Bi = int32(T->AsObject()->GetNumberField(TEXT("BoneTreeIndex")));
							if (Bones->IsValidIndex(Bi))
							{
								Tracks.Add((*Bones)[Bi]);
							}
						}
					}
				}
			}
		}
		if (!Skeleton)
		{
			Lines.Add(FString::Printf(TEXT("SKIP %s: no skeleton (%s)"), *AssetPath, bJson ? TEXT("original skeleton not imported") : TEXT("no FModel JSON, no fallback skeleton")));
			++Skipped;
			continue;
		}

		int32 Index = 0;
		{
			TArray<FString> SeqNames, Bones;
			TArray<int32> Frames;
			TArray<float> Rates;
			if (GetPsaInfo(File, SeqNames, Frames, Rates, Bones))
			{
				Index = FMath::Max(0, SeqNames.IndexOfByKey(Name));
			}
		}
		FString Report;
		UAnimSequence* Seq = Additive
			? ImportPsaAdditiveSequence(File, Index, Skeleton, AssetPath, Rate, bReplaceExisting, Tracks, Additive, Report)
			: ImportPsaSequence(File, Index, Skeleton, AssetPath, Rate, bReplaceExisting, Tracks, Report);
		if (!Seq || Report == TEXT("exists"))
		{
			Lines.Add(FString::Printf(TEXT("%s %s: %s"), Seq ? TEXT("EXISTS") : TEXT("FAIL"), *AssetPath, *Report));
			(Seq ? Skipped : Failed)++;
			continue;
		}
		Seq->Modify();
		Seq->bEnableRootMotion = bRoot;
		Seq->RootMotionRootLock = Lock;
		Seq->bForceRootLock = bForceLock;
		Seq->RateScale = RateScale;
		// additive: original type on the ref pose (the delta was rebuilt on it); otherwise clears a previous additive setup
		SetAdditiveSettings(Seq, Additive, 1, nullptr, 0);
		UEditorLoadingAndSavingUtils::SavePackages({ Seq->GetPackage() }, false);
		++Imported;
		Lines.Add(FString::Printf(TEXT("OK %s: %s%s%s"), *AssetPath, *Report, bJson ? TEXT("") : TEXT(" (no FModel JSON: defaults)"),
			bRoot ? TEXT(", root motion") : TEXT("")));
	}
	Lines.Insert(FString::Printf(TEXT("PSA import %s: files %d, imported %d, skipped %d, failed %d"), *Src, Files.Num(), Imported, Skipped, Failed), 0);
	OutReport = FString::Join(Lines, TEXT("\n"));
	FFileHelper::SaveStringToFile(OutReport, *FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("ROPPsaImport"), TEXT("last_report.txt")),
		FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	UE_LOG(LogTemp, Display, TEXT("%s"), *Lines[0]);
	return Imported;
}

TArray<FName> UROPAnimImportLibrary::RegisterSkeletonSlots(USkeleton* Skeleton, const TArray<FName>& SlotNames, FName GroupName)
{
	TArray<FName> Added;
	if (!Skeleton)
	{
		return Added;
	}
	Skeleton->Modify();
	if (!GroupName.IsNone())
	{
		Skeleton->AddSlotGroupName(GroupName);
	}
	for (const FName& Slot : SlotNames)
	{
		if (Slot.IsNone() || Skeleton->ContainsSlotName(Slot))
		{
			continue;
		}
		Skeleton->RegisterSlotNode(Slot);
		if (!GroupName.IsNone())
		{
			Skeleton->SetSlotGroupName(Slot, GroupName);
		}
		Added.Add(Slot);
	}
	Skeleton->MarkPackageDirty();
	return Added;
}

FName UROPAnimImportLibrary::AddVirtualBone(USkeleton* Skeleton, FName SourceBone, FName TargetBone, FName NewName)
{
	if (!Skeleton)
	{
		return NAME_None;
	}
	const FName Wanted(*(FString(TEXT("VB ")) + NewName.ToString()));
	for (const FVirtualBone& VB : Skeleton->GetVirtualBones())
	{
		if (VB.VirtualBoneName == Wanted)
		{
			return Wanted;
		}
	}
	Skeleton->Modify();
	FName Created;
	if (!Skeleton->AddNewVirtualBone(SourceBone, TargetBone, Created))
	{
		return NAME_None;
	}
	if (!NewName.IsNone())
	{
		Skeleton->RenameVirtualBone(Created, Wanted);
		Created = Wanted;
	}
	Skeleton->MarkPackageDirty();
	return Created;
}

bool UROPAnimImportLibrary::SetAdditiveSettings(UAnimSequence* Sequence, int32 AdditiveType, int32 BasePoseType, UAnimSequence* RefSequence,
	int32 RefFrameIndex)
{
	if (!Sequence || AdditiveType < 0 || AdditiveType >= AAT_MAX || BasePoseType < 0 || BasePoseType >= ABPT_MAX)
	{
		return false;
	}
	Sequence->Modify();
	Sequence->AdditiveAnimType = static_cast<EAdditiveAnimationType>(AdditiveType);
	Sequence->RefPoseType = static_cast<EAdditiveBasePoseType>(BasePoseType);
	Sequence->RefPoseSeq = RefSequence;
	Sequence->RefFrameIndex = RefFrameIndex;
	FProperty* Prop = FindFProperty<FProperty>(UAnimSequence::StaticClass(), GET_MEMBER_NAME_CHECKED(UAnimSequence, AdditiveAnimType));
	FPropertyChangedEvent Event(Prop);
	Sequence->PostEditChangeProperty(Event);
	Sequence->MarkPackageDirty();
	return true;
}

FString UROPAnimImportLibrary::ApplyBoneRetargetingModesFromFModel(USkeleton* Skeleton, const FString& FModelSkeletonJson, bool bApply)
{
	if (!Skeleton)
	{
		return TEXT("ERROR: no skeleton");
	}
	TArray<TSharedPtr<FJsonValue>> Exports;
	if (!ROPFModel::LoadArray(FModelSkeletonJson, Exports))
	{
		return FString::Printf(TEXT("ERROR: cannot read %s"), *FModelSkeletonJson);
	}
	const TSharedPtr<FJsonObject> Sk = ROPFModel::FindExport(Exports, TEXT("Skeleton"));
	const TSharedPtr<FJsonObject>* RefObj = nullptr;
	const TSharedPtr<FJsonObject>* Props = nullptr;
	const TArray<TSharedPtr<FJsonValue>>* Infos = nullptr;
	const TArray<TSharedPtr<FJsonValue>>* Tree = nullptr;
	if (!Sk.IsValid() || !Sk->TryGetObjectField(TEXT("ReferenceSkeleton"), RefObj) || !(*RefObj)->TryGetArrayField(TEXT("FinalRefBoneInfo"), Infos)
		|| !Sk->TryGetObjectField(TEXT("Properties"), Props) || !(*Props)->TryGetArrayField(TEXT("BoneTree"), Tree))
	{
		return FString::Printf(TEXT("ERROR: no Skeleton / FinalRefBoneInfo / BoneTree in %s"), *FModelSkeletonJson);
	}

	const UEnum* ModeEnum = StaticEnum<EBoneTranslationRetargetingMode::Type>();
	const FReferenceSkeleton& Ref = Skeleton->GetReferenceSkeleton();
	int32 Changed = 0, Same = 0, MissingBones = 0, BadModes = 0;
	TMap<FString, int32> Counts;
	TArray<FString> Lines;
	for (int32 i = 0; i < Infos->Num() && i < Tree->Num(); ++i)
	{
		const TSharedPtr<FJsonObject> Info = (*Infos)[i]->AsObject();
		const TSharedPtr<FJsonObject> Node = (*Tree)[i]->AsObject();
		FString BoneName, ModeText;
		if (!Info.IsValid() || !Info->TryGetStringField(TEXT("Name"), BoneName))
		{
			continue;
		}
		if (!Node.IsValid() || !Node->TryGetStringField(TEXT("TranslationRetargetingMode"), ModeText))
		{
			ModeText = TEXT("Animation"); // default values are not written by the exporter
		}
		ModeText = ROPFModel::EnumTail(ModeText);
		const int64 Value = ModeEnum ? ModeEnum->GetValueByNameString(ModeText) : INDEX_NONE;
		if (Value == INDEX_NONE)
		{
			++BadModes;
			Lines.Add(FString::Printf(TEXT("  unknown mode %s on %s"), *ModeText, *BoneName));
			continue;
		}
		Counts.FindOrAdd(ModeText)++;
		const int32 Bone = Ref.FindBoneIndex(FName(*BoneName));
		if (Bone == INDEX_NONE)
		{
			++MissingBones;
			continue;
		}
		const EBoneTranslationRetargetingMode::Type Want = static_cast<EBoneTranslationRetargetingMode::Type>(Value);
		if (Skeleton->GetBoneTranslationRetargetingMode(Bone) == Want)
		{
			++Same;
			continue;
		}
		++Changed;
		if (Lines.Num() < 40)
		{
			Lines.Add(FString::Printf(TEXT("  %s -> %s"), *BoneName, *ModeText));
		}
		if (bApply)
		{
			Skeleton->SetBoneTranslationRetargetingMode(Bone, Want, false);
		}
	}
	if (bApply && Changed > 0)
	{
		Skeleton->MarkPackageDirty();
	}
	FString CountText;
	for (const TPair<FString, int32>& C : Counts)
	{
		CountText += FString::Printf(TEXT(" %s %d"), *C.Key, C.Value);
	}
	return FString::Printf(TEXT("%s: original bones %d (%s ), %s %d, already equal %d, bones not in our skeleton %d, unknown modes %d\n%s"),
		*Skeleton->GetName(), Infos->Num(), *CountText, bApply ? TEXT("changed") : TEXT("would change"), Changed, Same, MissingBones, BadModes,
		*FString::Join(Lines, TEXT("\n")));
}
bool UROPAnimImportLibrary::BakeBoneMotionToRoot(UAnimSequence* Seq, FName SourceBone, bool bIncludeZ, FString& OutReport)
{
	OutReport.Reset();
	USkeleton* Skeleton = Seq ? Seq->GetSkeleton() : nullptr;
	if (!Seq || !Skeleton)
	{
		OutReport = TEXT("no sequence or skeleton");
		return false;
	}

	const FReferenceSkeleton& Ref = Skeleton->GetReferenceSkeleton();
	const int32 SourceIndex = Ref.FindBoneIndex(SourceBone);
	if (SourceIndex <= 0)
	{
		OutReport = FString::Printf(TEXT("bone %s not found (or is the root)"), *SourceBone.ToString());
		return false;
	}
	const FName RootBone = Ref.GetBoneName(0);

	// chain root -> ... -> parent of SourceBone
	TArray<int32> Chain;
	for (int32 i = Ref.GetParentIndex(SourceIndex); i != INDEX_NONE; i = Ref.GetParentIndex(i))
	{
		Chain.Insert(i, 0);
	}
	if (Chain.Num() == 0 || Chain[0] != 0)
	{
		OutReport = TEXT("SourceBone is not under the root bone");
		return false;
	}

	const IAnimationDataModel* Model = Seq->GetDataModel();
	const int32 NumKeys = Model ? Model->GetNumberOfKeys() : 0;
	if (NumKeys <= 0 || !Model->IsValidBoneTrackName(SourceBone))
	{
		OutReport = FString::Printf(TEXT("no keys or no track for %s"), *SourceBone.ToString());
		return false;
	}

	// local transforms per key (reference pose if the bone has no track)
	auto ReadTrack = [&](int32 BoneIndex, TArray<FTransform>& Out)
	{
		const FName Name = Ref.GetBoneName(BoneIndex);
		if (Model->IsValidBoneTrackName(Name))
		{
			Model->GetBoneTrackTransforms(Name, Out);
		}
		if (Out.Num() != NumKeys)
		{
			Out.Init(Ref.GetRefBonePose()[BoneIndex], NumKeys);
		}
	};

	TArray<TArray<FTransform>> ChainLocal;
	ChainLocal.SetNum(Chain.Num());
	for (int32 c = 0; c < Chain.Num(); ++c)
	{
		ReadTrack(Chain[c], ChainLocal[c]);
	}
	TArray<FTransform> SourceLocal;
	ReadTrack(SourceIndex, SourceLocal);

	TArray<FVector> RootPos, SourcePos;
	TArray<FQuat> RootRot, SourceRot;
	TArray<FVector> RootScl, SourceScl;
	RootPos.SetNum(NumKeys); RootRot.SetNum(NumKeys); RootScl.SetNum(NumKeys);
	SourcePos.SetNum(NumKeys); SourceRot.SetNum(NumKeys); SourceScl.SetNum(NumKeys);

	FVector FirstRoot = FVector::ZeroVector, LastRoot = FVector::ZeroVector;
	double MaxError = 0.0;
	for (int32 k = 0; k < NumKeys; ++k)
	{
		// old component-space transforms
		FTransform ParentCS = FTransform::Identity;
		for (int32 c = 0; c < Chain.Num(); ++c)
		{
			ParentCS = ChainLocal[c][k] * ParentCS;
		}
		const FTransform OldSourceCS = SourceLocal[k] * ParentCS;
		const FVector SourceCSPos = OldSourceCS.GetLocation();

		// new root : horizontal (and optionally vertical) position of the source bone, root rotation/scale kept
		FTransform NewRoot = ChainLocal[0][k];
		FVector NewRootPos = NewRoot.GetLocation();
		NewRootPos.X = SourceCSPos.X;
		NewRootPos.Y = SourceCSPos.Y;
		if (bIncludeZ)
		{
			NewRootPos.Z = SourceCSPos.Z;
		}
		NewRoot.SetLocation(NewRootPos);

		// new parent chain, then the source local translation that keeps the same component-space position
		FTransform NewParentCS = NewRoot;
		for (int32 c = 1; c < Chain.Num(); ++c)
		{
			NewParentCS = ChainLocal[c][k] * NewParentCS;
		}
		FTransform NewSourceLocal = SourceLocal[k];
		NewSourceLocal.SetLocation(NewParentCS.InverseTransformPosition(SourceCSPos));

		MaxError = FMath::Max(MaxError, ((NewSourceLocal * NewParentCS).GetLocation() - SourceCSPos).Size());

		RootPos[k] = NewRoot.GetLocation(); RootRot[k] = NewRoot.GetRotation(); RootScl[k] = NewRoot.GetScale3D();
		SourcePos[k] = NewSourceLocal.GetLocation(); SourceRot[k] = NewSourceLocal.GetRotation(); SourceScl[k] = NewSourceLocal.GetScale3D();
		if (k == 0) { FirstRoot = RootPos[k]; }
		LastRoot = RootPos[k];
	}

	IAnimationDataController& C = Seq->GetController();
	C.OpenBracket(NSLOCTEXT("ROPAnimImport", "BakeRootMotion", "Bake bone motion to root"), false);
	if (!Model->IsValidBoneTrackName(RootBone))
	{
		C.AddBoneCurve(RootBone, false);
	}
	const bool bRootOk = C.SetBoneTrackKeys(RootBone, RootPos, RootRot, RootScl, false);
	const bool bSourceOk = C.SetBoneTrackKeys(SourceBone, SourcePos, SourceRot, SourceScl, false);
	C.CloseBracket(false);
	Seq->MarkPackageDirty();

	OutReport = FString::Printf(TEXT("%s: keys %d, root %s (%.1f, %.1f, %.1f) -> (%.1f, %.1f, %.1f), max pose error %.4f cm, set root=%d source=%d"),
		*Seq->GetName(), NumKeys, *RootBone.ToString(), FirstRoot.X, FirstRoot.Y, FirstRoot.Z, LastRoot.X, LastRoot.Y, LastRoot.Z,
		MaxError, bRootOk ? 1 : 0, bSourceOk ? 1 : 0);
	return bRootOk && bSourceOk;
}

UROPAnimImportLibrary::FTimingSnapshot UROPAnimImportLibrary::CaptureTiming(const UAnimSequence* Sequence)
{
	FTimingSnapshot Snapshot;
	if (!Sequence)
	{
		return Snapshot;
	}
	for (const FAnimNotifyEvent& Notify : Sequence->Notifies)
	{
		Snapshot.NotifyTimes.Add(FVector2f(Notify.GetTime(), Notify.GetDuration()));
	}
	for (const FAnimSyncMarker& Marker : Sequence->AuthoredSyncMarkers)
	{
		Snapshot.SyncMarkerTimes.Add(Marker.Time);
	}
	return Snapshot;
}

void UROPAnimImportLibrary::RestoreTiming(UAnimSequence* Sequence, const FTimingSnapshot& Snapshot)
{
	if (!Sequence)
	{
		return;
	}
	const float Length = Sequence->GetPlayLength();
	const int32 NumNotifies = FMath::Min(Sequence->Notifies.Num(), Snapshot.NotifyTimes.Num());
	for (int32 i = 0; i < NumNotifies; ++i)
	{
		FAnimNotifyEvent& Notify = Sequence->Notifies[i];
		const float Time = FMath::Clamp(Snapshot.NotifyTimes[i].X, 0.f, Length);
		const float Duration = FMath::Clamp(Snapshot.NotifyTimes[i].Y, 0.f, Length - Time);
		Notify.Link(Sequence, Time);
		Notify.TriggerTimeOffset = GetTriggerTimeOffsetForType(Sequence->CalculateOffsetForNotify(Time));
		if (Notify.NotifyStateClass)
		{
			Notify.SetDuration(Duration);
			Notify.EndLink.Link(Sequence, Time + Duration);
			Notify.EndTriggerTimeOffset = GetTriggerTimeOffsetForType(Sequence->CalculateOffsetForNotify(Time + Duration));
		}
	}
	const int32 NumMarkers = FMath::Min(Sequence->AuthoredSyncMarkers.Num(), Snapshot.SyncMarkerTimes.Num());
	for (int32 i = 0; i < NumMarkers; ++i)
	{
		Sequence->AuthoredSyncMarkers[i].Time = FMath::Clamp(Snapshot.SyncMarkerTimes[i], 0.f, Length);
	}
	if (NumNotifies > 0 || NumMarkers > 0)
	{
		Sequence->RefreshCacheData();
	}
}
