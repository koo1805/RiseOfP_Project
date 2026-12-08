#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ROPFxTestRunner.generated.h"

class UNiagaraSystem;
class USkeletalMesh;
class UAnimSequenceBase;

/** One capture of an FX test. Camera = boss root + offsets (world), or (if !bUseOffsets) a ring camera around the boss. */
USTRUCT(BlueprintType)
struct FROPFxTestShot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Test")
	FString Name = TEXT("shot");

	/** Ring camera: horizontal distance from the boss root, angle added to the boss yaw (0 = front), height above the root. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Test")
	float Distance = 1300.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Test")
	float SideDeg = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Test")
	float CamHeight = 170.f;

	/** Aim point = root + (0, 0, AimZ) for the ring camera. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Test")
	float AimZ = 450.f;

	/** Free camera: CamOffset / AtOffset are world offsets from the boss root. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Test")
	bool bUseOffsets = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Test")
	FVector CamOffset = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Test")
	FVector AtOffset = FVector::ZeroVector;

	/** Seconds after Simulate started to take this shot (< 0 = at WarmupSeconds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Test")
	float Time = -1.f;
};

/** Parameters of one boss-room FX test run (see UROPFxTestRunner). */
USTRUCT(BlueprintType)
struct FROPFxTestParams
{
	GENERATED_BODY()

	/** Map that must be open (substring of the editor world's path, empty = any). The runner does not load maps. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Test")
	FString RequiredMap = TEXT("DLC_LV_Zone_C_P");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Test")
	TObjectPtr<UNiagaraSystem> System = nullptr;

	/** false = do not spawn System; test the FX spawned by the animation's own notifies (e.g. Anim = a montage played from 0). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Test")
	bool bSpawnFx = true;

	/** Keep Simulate running this long (s, from its start) before ending; 0 = until the last shot. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Test")
	float RunSeconds = 0.f;

	/** Every LogInterval s (0 = off): anim position + every Niagara component attached to the boss mesh (asset, active,
	 *  socket, location relative to the boss root) into the report. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Test")
	float LogInterval = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Test")
	TObjectPtr<USkeletalMesh> Mesh = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Test")
	TObjectPtr<UAnimSequenceBase> Anim = nullptr;

	/** Animation position (s); bHoldAnim = freeze the pose there (same boss height on every capture). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Test")
	float AnimTime = 7.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Test")
	bool bHoldAnim = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Test")
	FVector Location = FVector(65774.f, 34009.f, 6458.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Test")
	float Yaw = 130.f;

	/** Socket / bone the FX attaches to (snap to target). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Test")
	FName AttachSocket = TEXT("Root");

	/** Real seconds to let Simulate run (FX age) before capturing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Test")
	float WarmupSeconds = 4.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Test")
	TArray<FROPFxTestShot> Shots;

	/** CPU emitter to dump to <OutDir>/<DumpName>.csv (None = no dump). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Test")
	FName DumpEmitter = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Test")
	FString DumpName = TEXT("_particle_dump");

	/** Bones whose world positions go into the report. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Test")
	TArray<FName> ReportBones;

	/** Output folder for PNGs, the dump and _fxtest_report.txt (absolute). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Test")
	FString OutDir;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Test")
	int32 Width = 1600;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Test")
	int32 Height = 900;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FX Test")
	float FOV = 90.f;
};

/**
 * Boss-room FX test in one call (2026-12-01): spawn a boss mesh (anim held at a frame) + the Niagara system attached to
 * a socket in the editor world -> start Simulate -> wait WarmupSeconds -> capture every shot to PNG (SceneCapture2D in
 * the Simulate world) -> dump a CPU emitter's particles -> end Simulate -> delete the test actors -> write the report.
 * Runs asynchronously on the core ticker: Start() returns at once, poll IsRunning() or wait for <OutDir>/_fxtest_done.txt.
 * Nothing is saved (the level is left dirty by the spawn/delete only).
 */
UCLASS()
class RISEOFPEDITOR_API UROPFxTestRunner : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Starts a run. Returns "" on success, otherwise why it did not start. */
	UFUNCTION(BlueprintCallable, Category = "ROP|FX Test")
	static FString StartFxTest(const FROPFxTestParams& Params);

	UFUNCTION(BlueprintCallable, Category = "ROP|FX Test")
	static bool IsFxTestRunning();

	/** Report of the last finished run (also written to <OutDir>/_fxtest_report.txt). */
	UFUNCTION(BlueprintCallable, Category = "ROP|FX Test")
	static FString GetLastFxTestReport();

	/** Aborts a run: ends Simulate and deletes the test actors. */
	UFUNCTION(BlueprintCallable, Category = "ROP|FX Test")
	static void CancelFxTest();
};
