// UROPAnimNotifyEditorLibrary::ImportHitCheckNotifiesFromFModel (2026-12-17): original hit check notifies -> ROP hit check notifies.
#include "ROPAnimNotifyEditorLibrary.h"

#include "ROPEditorSettings.h"
#include "Animation/AnimNotifyState/ROPAnimNotifyState_HitCheck.h"
#include "Animation/AnimNotifyState/ROPANS_WeaponHitCheck.h"
#include "Animation/AnimSequenceBase.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace ROPHitCheckImport
{
    // 원작 크기 필드 -> 우리 필드 배율
    // 에디터 미리보기에서 원작과 크기 기준이 다르면 여기만 바꾸고 다시 가져오기
    constexpr float CapsuleLengthScale = 1.f;  // 원작 Capsule_Length -> CapsuleLength (양 끝 반구 포함 전체 길이)
    constexpr float BoxExtentScale = 1.f;      // 원작 Box_Extend -> BoxHalfExtent (반 크기)

    double Num(const TSharedPtr<FJsonObject>& O, const TCHAR* F, double Def = 0)
    {
        double V = Def;
        return (O.IsValid() && O->TryGetNumberField(F, V)) ? V : Def;
    }

    bool Bool(const TSharedPtr<FJsonObject>& O, const TCHAR* F, bool Def)
    {
        bool B = Def;
        return (O.IsValid() && O->TryGetBoolField(F, B)) ? B : Def;
    }

    // 문자열 필드, "None"은 빈 문자열
    FString Str(const TSharedPtr<FJsonObject>& O, const TCHAR* F)
    {
        FString S;
        if (!O.IsValid() || !O->TryGetStringField(F, S) || S == TEXT("None"))
        {
            return FString();
        }
        return S;
    }

    TSharedPtr<FJsonObject> Obj(const TSharedPtr<FJsonObject>& O, const TCHAR* F)
    {
        const TSharedPtr<FJsonObject>* V = nullptr;
        return (O.IsValid() && O->TryGetObjectField(F, V)) ? *V : nullptr;
    }

    FVector Vec(const TSharedPtr<FJsonObject>& O, const TCHAR* F)
    {
        const TSharedPtr<FJsonObject> V = Obj(O, F);
        return V.IsValid() ? FVector(Num(V, TEXT("X")), Num(V, TEXT("Y")), Num(V, TEXT("Z"))) : FVector::ZeroVector;
    }

    FRotator Rot(const TSharedPtr<FJsonObject>& O, const TCHAR* F)
    {
        const TSharedPtr<FJsonObject> V = Obj(O, F);
        return V.IsValid() ? FRotator(Num(V, TEXT("Pitch")), Num(V, TEXT("Yaw")), Num(V, TEXT("Roll"))) : FRotator::ZeroRotator;
    }

    // "ELHitCollisionCheckType::Capsule" -> "Capsule"
    FString EnumValue(const FString& Full)
    {
        const int32 C = Full.Find(TEXT("::"));
        return C >= 0 ? Full.Mid(C + 2) : Full;
    }

    FString TypeOfRef(const TSharedPtr<FJsonObject>& Ref)
    {
        FString N;
        if (!Ref.IsValid() || !Ref->TryGetStringField(TEXT("ObjectName"), N))
        {
            return FString();
        }
        int32 Q = INDEX_NONE;
        return N.FindChar(TEXT('\''), Q) ? N.Left(Q) : FString();
    }

    // "Type'Outer:Name'" -> Name
    FString ShortRef(const TSharedPtr<FJsonObject>& Ref)
    {
        FString N;
        if (!Ref.IsValid() || !Ref->TryGetStringField(TEXT("ObjectName"), N))
        {
            return FString();
        }
        int32 Q = INDEX_NONE;
        if (N.FindChar(TEXT('\''), Q))
        {
            N = N.Mid(Q + 1);
            N.RemoveFromEnd(TEXT("'"));
        }
        const int32 Cut = FMath::Max(N.Find(TEXT("."), ESearchCase::IgnoreCase, ESearchDir::FromEnd), N.Find(TEXT(":"), ESearchCase::IgnoreCase, ESearchDir::FromEnd));
        return Cut >= 0 ? N.Mid(Cut + 1) : N;
    }

    // 원작 무기 위치 -> 우리 열거형. 값이 없으면 원작 기본값 E_R
    EROPWeaponAttachPoint AttachPointOf(const FString& Full)
    {
        const FString V = EnumValue(Full);
        if (V == TEXT("E_L")) { return EROPWeaponAttachPoint::Left; }
        if (V == TEXT("E_EX1")) { return EROPWeaponAttachPoint::EX01; }
        if (V == TEXT("E_EX2")) { return EROPWeaponAttachPoint::EX02; }
        return EROPWeaponAttachPoint::Right;
    }

    /* 원작 히트 데이터 표 (SkillInfo, HitIndexInfo)
       - 몽타주마다 다시 읽지 않도록 한 번 읽어서 보관 (FModelContentRoot가 바뀌면 다시 읽음)
       - 원작 JSON을 바꿨다면 에디터를 다시 켜서 읽게 할 것 */
    struct FHitIndexRow
    {
        FName SkillHitRow;
        int32 Group = 0;
        int32 Priority = 0;
    };

    struct FTables
    {
        FString Root;
        // 몽타주 이름 -> 스킬 코드들. [0] _anim_name / [1] _shorthandle_anim_name / [2] _longhandle_anim_name
        TMap<FString, TArray<FString>> SkillsByAnim[3];
        // "스킬 코드|HitIndex" -> 히트 데이터 행
        TMap<FString, FHitIndexRow> HitIndex;
    };

    FString HitIndexKey(const FString& Skill, int32 Index)
    {
        return FString::Printf(TEXT("%s|%d"), *Skill, Index);
    }

    // InfoAsset JSON의 Root[0].Properties.ContentInfoDB.<ArrayField>
    bool LoadInfoArray(const FString& Path, const TCHAR* ArrayField, TArray<TSharedPtr<FJsonValue>>& OutRows, FString& OutError)
    {
        FString Text;
        TArray<TSharedPtr<FJsonValue>> Root;
        if (!FFileHelper::LoadFileToString(Text, *Path) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || Root.IsEmpty())
        {
            OutError = TEXT("cannot read ") + Path;
            return false;
        }
        const TSharedPtr<FJsonObject> DB = Obj(Obj(Root[0]->AsObject(), TEXT("Properties")), TEXT("ContentInfoDB"));
        const TArray<TSharedPtr<FJsonValue>>* Rows = nullptr;
        if (!DB.IsValid() || !DB->TryGetArrayField(ArrayField, Rows))
        {
            OutError = FString::Printf(TEXT("%s not found in %s"), ArrayField, *Path);
            return false;
        }
        OutRows = *Rows;
        return true;
    }

    const FTables* GetTables(FString& OutError)
    {
        static TUniquePtr<FTables> Cached;

        const FString Root = UROPEditorSettings::Get()->FModelContentRoot.Path;
        if (Cached.IsValid() && Cached->Root == Root)
        {
            return Cached.Get();
        }

        const FString InfoDir = FPaths::Combine(Root, TEXT("ContentInfo/InfoAsset"));
        TArray<TSharedPtr<FJsonValue>> SkillRows, HitRows;
        if (!LoadInfoArray(FPaths::Combine(InfoDir, TEXT("SkillInfo.json")), TEXT("_Skill_array"), SkillRows, OutError)
            || !LoadInfoArray(FPaths::Combine(InfoDir, TEXT("HitIndexInfo.json")), TEXT("_HitIndexInfo_array"), HitRows, OutError))
        {
            return nullptr;
        }

        TUniquePtr<FTables> T = MakeUnique<FTables>();
        T->Root = Root;

        static const TCHAR* AnimFields[3] = { TEXT("_anim_name"), TEXT("_shorthandle_anim_name"), TEXT("_longhandle_anim_name") };
        for (const TSharedPtr<FJsonValue>& V : SkillRows)
        {
            const TSharedPtr<FJsonObject> Row = V->AsObject();
            const FString Code = Str(Row, TEXT("_code_name"));
            if (Code.IsEmpty())
            {
                continue;
            }
            for (int32 i = 0; i < 3; ++i)
            {
                const FString Anim = Str(Row, AnimFields[i]);
                if (!Anim.IsEmpty())
                {
                    T->SkillsByAnim[i].FindOrAdd(Anim).AddUnique(Code);
                }
            }
        }
        for (TMap<FString, TArray<FString>>& Map : T->SkillsByAnim)
        {
            for (TPair<FString, TArray<FString>>& Pair : Map)
            {
                Pair.Value.Sort();  // 같은 몽타주를 여러 스킬이 쓰면 이름순 첫 번째 (보고서에 표시)
            }
        }

        for (const TSharedPtr<FJsonValue>& V : HitRows)
        {
            const TSharedPtr<FJsonObject> Row = V->AsObject();
            const FString Skill = Str(Row, TEXT("_skill_code_name"));
            const FString HitRow = Str(Row, TEXT("_skill_hit_code_name"));
            if (Skill.IsEmpty() || HitRow.IsEmpty())
            {
                continue;
            }
            FHitIndexRow H;
            H.SkillHitRow = FName(*HitRow);
            H.Group = (int32)Num(Row, TEXT("_hit_group"));
            H.Priority = (int32)Num(Row, TEXT("_hit_prioty"));  // 원작 필드 이름 오타 그대로
            T->HitIndex.Add(HitIndexKey(Skill, (int32)Num(Row, TEXT("_hit_index"))), H);
        }

        Cached = MoveTemp(T);
        return Cached.Get();
    }

    struct FNew
    {
        UROPAnimNotifyState_HitCheckBase* Obj = nullptr;
        int32 Track = 0;
        int32 Slot = 0;
        double T = 0, D = 0, TO = 0, ETO = 0;
    };

    struct FCounts
    {
        int32 Shape = 0, Weapon = 0, Disabled = 0, NoneShape = 0;
        int32 RowDirect = 0, RowFound = 0, RowNoSkill = 0, RowNoIndex = 0;
        int32 BodyWeaponAlt = 0, NotAttached = 0;
    };
}

FString UROPAnimNotifyEditorLibrary::ImportHitCheckNotifiesFromFModel(UAnimSequenceBase* Anim, const FString& JsonPath, bool bApply)
{
    using namespace ROPHitCheckImport;
    if (!Anim)
    {
        return TEXT("no animation");
    }

    FString TableError;
    const FTables* Tables = GetTables(TableError);
    if (!Tables)
    {
        return TEXT("hit data tables: ") + TableError;
    }

    FString Text;
    TArray<TSharedPtr<FJsonValue>> Root;
    if (!FFileHelper::LoadFileToString(Text, *JsonPath) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root))
    {
        return TEXT("cannot read ") + JsonPath;
    }
    TMap<FString, TSharedPtr<FJsonObject>> ByName;
    TSharedPtr<FJsonObject> Main;
    for (const TSharedPtr<FJsonValue>& V : Root)
    {
        const TSharedPtr<FJsonObject> O = V->AsObject();
        FString Type, Name;
        O->TryGetStringField(TEXT("Type"), Type);
        O->TryGetStringField(TEXT("Name"), Name);
        ByName.Add(Name, O);
        if (!Main.IsValid() && (Type == TEXT("AnimMontage") || Type == TEXT("AnimSequence") || Type == TEXT("AnimComposite")))
        {
            Main = O;
        }
    }
    const TSharedPtr<FJsonObject> P = Obj(Main, TEXT("Properties"));
    if (!P.IsValid())
    {
        return TEXT("no animation export in ") + JsonPath;
    }

    FString R = FString::Printf(TEXT("%s%s\n"), *Anim->GetName(), bApply ? TEXT(" (apply)") : TEXT(" (dry)"));

    /* 트랙 위치 맞추기
       - 원작 트랙 이름 목록이 우리 트랙 안에 같은 순서로 이어져 있는 위치(TrackOffset)를 찾음
       - 우리 몽타주는 앞뒤에 트랙이 덧붙어 있을 수 있음 (예: 맨 앞 "1", 맨 뒤 "Combo" / "Skill Rotation")
       - 원작 트랙 i -> 우리 트랙 TrackOffset + i. 못 찾으면 건너뜀 */
    TArray<FName> OrigTracks;
    const TArray<TSharedPtr<FJsonValue>>* TA = nullptr;
    if (P->TryGetArrayField(TEXT("AnimNotifyTracks"), TA))
    {
        for (const TSharedPtr<FJsonValue>& T : *TA)
        {
            OrigTracks.Add(FName(*Str(T->AsObject(), TEXT("TrackName"))));
        }
    }
    int32 TrackOffset = INDEX_NONE;
    for (int32 Offset = 0; Offset + OrigTracks.Num() <= Anim->AnimNotifyTracks.Num(); ++Offset)
    {
        bool bSame = true;
        for (int32 i = 0; bSame && i < OrigTracks.Num(); ++i)
        {
            bSame = Anim->AnimNotifyTracks[Offset + i].TrackName == OrigTracks[i];
        }
        if (bSame)
        {
            TrackOffset = Offset;
            break;
        }
    }
    if (TrackOffset == INDEX_NONE)
    {
        return R + FString::Printf(TEXT("  SKIP: original %d tracks not found in order in our %d tracks - run SyncNotifiesWithFModel first\n"),
            OrigTracks.Num(), Anim->AnimNotifyTracks.Num());
    }
    if (TrackOffset > 0 || OrigTracks.Num() != Anim->AnimNotifyTracks.Num())
    {
        R += FString::Printf(TEXT("  tracks: original %d at our %d..%d (ours %d)\n"),
            OrigTracks.Num(), TrackOffset, TrackOffset + OrigTracks.Num() - 1, Anim->AnimNotifyTracks.Num());
    }

    // 이 몽타주의 스킬 코드 (SkillInfo._anim_name -> short -> long 순서)
    const FString AnimName = Anim->GetName();
    FString AnimSkill;
    for (const TMap<FString, TArray<FString>>& Map : Tables->SkillsByAnim)
    {
        if (const TArray<FString>* Skills = Map.Find(AnimName))
        {
            AnimSkill = (*Skills)[0];
            if (Skills->Num() > 1)
            {
                R += FString::Printf(TEXT("  AMBIGUOUS skill: %s -> using %s\n"), *FString::Join(*Skills, TEXT(", ")), *AnimSkill);
            }
            break;
        }
    }
    R += FString::Printf(TEXT("  skill: %s\n"), AnimSkill.IsEmpty() ? TEXT("(none)") : *AnimSkill);

    TArray<FNew> News;
    FCounts C;
    const TArray<TSharedPtr<FJsonValue>>* NA = nullptr;
    if (P->TryGetArrayField(TEXT("Notifies"), NA))
    {
        for (const TSharedPtr<FJsonValue>& NV : *NA)
        {
            const TSharedPtr<FJsonObject> NO = NV->AsObject();
            const TSharedPtr<FJsonObject>* Ref = nullptr;
            if (!NO->TryGetObjectField(TEXT("Notify"), Ref) || TypeOfRef(*Ref).IsEmpty())
            {
                if (!NO->TryGetObjectField(TEXT("NotifyStateClass"), Ref))
                {
                    continue;
                }
            }
            const FString Type = TypeOfRef(*Ref);
            const bool bShape = Type == TEXT("LAnimNotify_HitCheck");
            const bool bWeapon = Type == TEXT("LAnimNotifyState_WeaponHitCheck");
            if (!bShape && !bWeapon)
            {
                continue;
            }

            // 값이 전부 기본값이면 Properties가 없을 수 있음 -> 빈 객체로 처리
            const TSharedPtr<FJsonObject>* Exp = ByName.Find(ShortRef(*Ref));
            TSharedPtr<FJsonObject> Pr = Exp ? Obj(*Exp, TEXT("Properties")) : nullptr;
            if (!Pr.IsValid())
            {
                Pr = MakeShared<FJsonObject>();
            }
            // 소켓 도형은 Info 안에, 무기는 바로 아래에 값이 있음
            TSharedPtr<FJsonObject> Info = bShape ? Obj(Pr, TEXT("Info")) : Pr;
            if (!Info.IsValid())
            {
                Info = MakeShared<FJsonObject>();
            }

            FNew N;
            N.Track = TrackOffset + (int32)Num(NO, TEXT("TrackIndex"));  // 우리 트랙 번호
            N.Slot = (int32)Num(NO, TEXT("SlotIndex"));
            N.T = Num(NO, TEXT("LinkValue"));
            N.D = Num(NO, TEXT("Duration"));
            N.TO = Num(NO, TEXT("TriggerTimeOffset"));
            N.ETO = Num(NO, TEXT("EndTriggerTimeOffset"));

            if (!Bool(Pr, TEXT("Enabled"), true))
            {
                C.Disabled++;
                R += FString::Printf(TEXT("  - disabled in original: %.4f track %d\n"), N.T, N.Track);
                continue;
            }

            // 도형 종류 (값이 없으면 원작 기본값 Box)
            EROPHitCheckShapeType ShapeType = EROPHitCheckShapeType::Box;
            if (bShape)
            {
                const FString ShapeName = EnumValue(Str(Info, TEXT("HitCheckType")));
                if (ShapeName == TEXT("Capsule"))
                {
                    ShapeType = EROPHitCheckShapeType::Capsule;
                }
                else if (ShapeName == TEXT("Sphere"))
                {
                    ShapeType = EROPHitCheckShapeType::Sphere;
                }
                else if (!ShapeName.IsEmpty() && ShapeName != TEXT("Box"))
                {
                    C.NoneShape++;
                    R += FString::Printf(TEXT("  - no shape (%s): %.4f track %d\n"), *ShapeName, N.T, N.Track);
                    continue;
                }
            }

            // HitIndex: 값이 없으면 원작 기본값 1 (일부는 Info 밖에 있음)
            const int32 HitIndex = (int32)Num(Info, TEXT("HitIndex"), Num(Pr, TEXT("HitIndex"), 1));

            /* 히트 데이터 행
               1. 노티파이의 HitIndexInfoOverride (행 이름을 직접 지정)
               2. 스킬 코드 (Info.SkillCodeNameOverride, 없으면 몽타주의 스킬) + HitIndex -> HitIndexInfo
               못 찾으면 이 판정은 넣지 않음 (보고서에만 남김)
               -> 원작에서 행이 없는 판정은 데미지를 주는 공격이 아니었던 것으로 보임 (준비 동작, 스텝, 튕김 등)
               -> 우리 런타임은 행이 비면 배율 1.0으로 데미지를 주므로, 넣으면 원작에 없던 데미지가 생김 */
            FName RowName;
            int32 Group = 0, Priority = 0;
            FString RowNote;
            const TSharedPtr<FJsonObject> Ov = Obj(Pr, TEXT("HitIndexInfoOverride"));
            const FString OvRow = Str(Ov, TEXT("SkillHitCodeName"));
            if (!OvRow.IsEmpty())
            {
                RowName = FName(*OvRow);
                Group = (int32)Num(Ov, TEXT("HitGroup"));
                Priority = (int32)Num(Ov, TEXT("HitPrioty"), Num(Ov, TEXT("HitPriority")));
                RowNote = TEXT(" (override)");
                C.RowDirect++;
            }
            else
            {
                FString Skill = Str(Info, TEXT("SkillCodeNameOverride"));
                if (Skill.IsEmpty())
                {
                    Skill = AnimSkill;
                }
                if (Skill.IsEmpty())
                {
                    C.RowNoSkill++;
                    R += FString::Printf(TEXT("  - NO ROW, skipped (no skill for this animation): %.4f track %d @%s #%d\n"),
                        N.T, N.Track, *Str(Info, TEXT("SocketName")), HitIndex);
                    continue;
                }
                if (const FHitIndexRow* H = Tables->HitIndex.Find(HitIndexKey(Skill, HitIndex)))
                {
                    RowName = H->SkillHitRow;
                    Group = H->Group;
                    Priority = H->Priority;
                    C.RowFound++;
                }
                else
                {
                    C.RowNoIndex++;
                    R += FString::Printf(TEXT("  - NO ROW, skipped (%s #%d not in HitIndexInfo): %.4f track %d @%s\n"),
                        *Skill, HitIndex, N.T, N.Track, *Str(Info, TEXT("SocketName")));
                    continue;
                }
            }

            // 우리 노티파이에 없는 기능 (보고만)
            if (Pr->HasField(TEXT("InfoOnBodyWeaponDestoryed")))
            {
                C.BodyWeaponAlt++;
            }
            if (bShape && !Bool(Info, TEXT("AttachToInstigator"), false))
            {
                C.NotAttached++;
                RowNote += TEXT(" [AttachToInstigator=false]");
            }

            const FString Socket = Str(Info, TEXT("SocketName"));
            if (bApply)
            {
                if (bShape)
                {
                    UROPAnimNotifyState_HitCheck* S = NewObject<UROPAnimNotifyState_HitCheck>(Anim, NAME_None, RF_Transactional);
                    FROPHitCheckShapeInfo& SI = S->ShapeInfo;
                    SI.SocketName = Socket.IsEmpty() ? NAME_None : FName(*Socket);
                    SI.ShapeType = ShapeType;
                    // 원작에서 생략된 크기는 우리 기본값 유지
                    SI.CapsuleRadius = (float)Num(Info, TEXT("Capsule_Radius"), SI.CapsuleRadius);
                    if (Info->HasField(TEXT("Capsule_Length")))
                    {
                        SI.CapsuleLength = (float)Num(Info, TEXT("Capsule_Length")) * CapsuleLengthScale;
                    }
                    SI.SphereRadius = (float)Num(Info, TEXT("Sphere_Radius"), SI.SphereRadius);
                    if (Info->HasField(TEXT("Box_Extend")))
                    {
                        SI.BoxHalfExtent = Vec(Info, TEXT("Box_Extend")) * BoxExtentScale;
                    }
                    SI.OffsetLocation = Vec(Info, TEXT("Offset_Location"));
                    SI.OffsetRotation = Rot(Info, TEXT("Offset_Rotation"));
                    SI.bUseSweepTest = Bool(Info, TEXT("UseSweepTest"), false);
                    SI.TickInterval = (float)Num(Info, TEXT("TickInterval"));
                    SI.TickIntervalMaxCount = (int32)Num(Info, TEXT("TickInterval_MaxCount"));
                    N.Obj = S;
                }
                else
                {
                    UROPANS_WeaponHitCheck* W = NewObject<UROPANS_WeaponHitCheck>(Anim, NAME_None, RF_Transactional);
                    W->WeaponAttachPoint = AttachPointOf(Str(Pr, TEXT("WeaponAttachPointType")));
                    W->bEnableRepulse = Bool(Pr, TEXT("bEnableRepulse"), true);
                    W->TickInterval = (float)Num(Pr, TEXT("TickInterval"));
                    W->TickIntervalMaxCount = (int32)Num(Pr, TEXT("TickInterval_MaxCount"));
                    N.Obj = W;
                }
                N.Obj->SkillHitRowName = RowName;
                N.Obj->HitIndex = HitIndex;
                N.Obj->HitGroup = Group;
                N.Obj->HitPriority = Priority;
            }

            if (bShape)
            {
                C.Shape++;
                static const TCHAR* ShapeNames[] = { TEXT("Box"), TEXT("Capsule"), TEXT("Sphere") };
                R += FString::Printf(TEXT("  + %.4f dur %.4f track %d %s @%s #%d -> %s g%d p%d%s\n"), N.T, N.D, N.Track,
                    ShapeNames[(int32)ShapeType], *Socket, HitIndex, *RowName.ToString(), Group, Priority, *RowNote);
            }
            else
            {
                C.Weapon++;
                R += FString::Printf(TEXT("  + %.4f dur %.4f track %d weapon %s #%d -> %s g%d p%d%s\n"), N.T, N.D, N.Track,
                    *EnumValue(Str(Pr, TEXT("WeaponAttachPointType"))), HitIndex, *RowName.ToString(), Group, Priority, *RowNote);
            }
            News.Add(N);
        }
    }

    int32 Removed = 0;
    if (bApply)
    {
        // 다시 돌려도 같은 결과가 되도록 기존 판정 노티파이를 먼저 지움
        bool bModified = false;
        for (int32 i = Anim->Notifies.Num() - 1; i >= 0; --i)
        {
            const FAnimNotifyEvent& E = Anim->Notifies[i];
            const UObject* O = E.NotifyStateClass;
            if (O && O->IsA<UROPAnimNotifyState_HitCheckBase>())
            {
                if (!bModified)
                {
                    Anim->Modify();
                    bModified = true;
                }
                Anim->Notifies.RemoveAt(i);
                Removed++;
            }
        }
        if (!bModified && News.Num() > 0)
        {
            Anim->Modify();
            bModified = true;
        }
        for (const FNew& N : News)
        {
            FAnimNotifyEvent& E = Anim->Notifies.AddDefaulted_GetRef();
            E.NotifyStateClass = N.Obj;
            E.NotifyName = FName(N.Obj->GetClass()->GetName());
            E.Guid = FGuid::NewGuid();
            E.TrackIndex = Anim->AnimNotifyTracks.IsValidIndex(N.Track) ? N.Track : 0;
            E.Link(Anim, (float)N.T, N.Slot);
            E.TriggerTimeOffset = (float)N.TO;
            E.SetDuration((float)N.D);
            E.EndLink.Link(Anim, (float)(N.T + N.D), N.Slot);
            E.EndTriggerTimeOffset = (float)N.ETO;
            // 원작의 bTriggerOnDedicatedServer(일부 false)는 복사하지 않음 -> 판정은 서버에서 돌아야 하므로 기본값(true) 유지
        }
        if (bModified)
        {
            Anim->RefreshCacheData();
            Anim->PostEditChange();
            Anim->MarkPackageDirty();
        }
    }

    // 마지막 줄은 실행 스크립트가 합계를 내는 데 씀 (형식을 바꾸면 스크립트도 같이 바꿀 것)
    R += FString::Printf(TEXT("  hit check notifies: add %d (shape %d, weapon %d), removed %d, disabled %d, no shape %d, ")
        TEXT("row override %d / found %d, no row skipped (no skill %d / no index %d), body-weapon alt %d, not attached %d\n"),
        News.Num(), C.Shape, C.Weapon, Removed, C.Disabled, C.NoneShape,
        C.RowDirect, C.RowFound, C.RowNoSkill, C.RowNoIndex, C.BodyWeaponAlt, C.NotAttached);
    return R;
}