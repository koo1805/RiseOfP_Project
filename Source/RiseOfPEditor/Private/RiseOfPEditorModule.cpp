#include "Animation/Skeleton.h"
#include "ContentBrowserModule.h"
#include "DesktopPlatformModule.h"
#include "Framework/Application/SlateApplication.h"
#include "IContentBrowserSingleton.h"
#include "IDesktopPlatform.h"
#include "ISettingsModule.h"
#include "Misc/MessageDialog.h"
#include "Modules/ModuleManager.h"
#include "ROPAnimImportLibrary.h"
#include "ROPEditorSettings.h"
#include "ToolMenus.h"

#define LOCTEXT_NAMESPACE "RiseOfPEditor"

/**
 * Editor module: "RiseOfP" main menu (Level Editor) with the restoration tools.
 *   Animation > Import PSA Folder...            every .psa under a folder of ExtractGameRoot, folder structure kept
 *   Animation > Import PSA Folder (Replace)...  same, rebuilding existing AnimSequences
 *   Animation > Import PSA Files...             chosen .psa files
 *   Settings...                                 Project Settings > Plugins > RiseOfP (paths)
 * A skeleton selected in the Content Browser is the fallback for psa files without an FModel JSON.
 */
class FRiseOfPEditorModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FRiseOfPEditorModule::RegisterMenus));
	}

	virtual void ShutdownModule() override
	{
		UToolMenus::UnRegisterStartupCallback(this);
		UToolMenus::UnregisterOwner(this);
	}

private:
	void RegisterMenus()
	{
		FToolMenuOwnerScoped Owner(this);
		UToolMenu* MainMenu = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu");
		UToolMenu* Rop = MainMenu->AddSubMenu(this, NAME_None, "RiseOfP", LOCTEXT("RopMenu", "RiseOfP"), LOCTEXT("RopMenuTip", "RiseOfP restoration tools"));

		FToolMenuSection& Anim = Rop->AddSection("Animation", LOCTEXT("AnimSection", "Animation"));
		Anim.AddMenuEntry("ImportPsaFolder", LOCTEXT("PsaFolder", "Import PSA Folder..."),
			LOCTEXT("PsaFolderTip", "Import every .psa under a folder of the extract root into /Game with the same structure and the original settings (FModel JSON). Existing AnimSequences are skipped."),
			FSlateIcon(), FUIAction(FExecuteAction::CreateRaw(this, &FRiseOfPEditorModule::ImportFolder, false)));
		Anim.AddMenuEntry("ImportPsaFolderReplace", LOCTEXT("PsaFolderReplace", "Import PSA Folder (Replace Existing)..."),
			LOCTEXT("PsaFolderReplaceTip", "Same as Import PSA Folder, but rebuilds AnimSequences that already exist."),
			FSlateIcon(), FUIAction(FExecuteAction::CreateRaw(this, &FRiseOfPEditorModule::ImportFolder, true)));
		Anim.AddMenuEntry("ImportPsaFiles", LOCTEXT("PsaFiles", "Import PSA Files..."),
			LOCTEXT("PsaFilesTip", "Import chosen .psa files (inside the extract root) with the original settings."),
			FSlateIcon(), FUIAction(FExecuteAction::CreateRaw(this, &FRiseOfPEditorModule::ImportFiles)));

		FToolMenuSection& Misc = Rop->AddSection("Settings", LOCTEXT("SettingsSection", "Settings"));
		Misc.AddMenuEntry("RopSettings", LOCTEXT("Settings", "Settings..."), LOCTEXT("SettingsTip", "Extract / FModel paths and PSA options"),
			FSlateIcon(), FUIAction(FExecuteAction::CreateLambda([]()
			{
				FModuleManager::LoadModuleChecked<ISettingsModule>("Settings").ShowViewer("Project", "Plugins", "RiseOfP");
			})));
	}

	static const void* ParentWindow()
	{
		return FSlateApplication::Get().FindBestParentWindowHandleForDialogs(nullptr);
	}

	static USkeleton* SelectedSkeleton()
	{
		TArray<FAssetData> Selected;
		FModuleManager::LoadModuleChecked<FContentBrowserModule>("ContentBrowser").Get().GetSelectedAssets(Selected);
		for (const FAssetData& A : Selected)
		{
			if (USkeleton* S = Cast<USkeleton>(A.GetAsset()))
			{
				return S;
			}
		}
		return nullptr;
	}

	static void ShowResult(const FString& Report)
	{
		TArray<FString> Lines;
		Report.ParseIntoArrayLines(Lines);
		FString Text = Lines.Num() ? Lines[0] : FString();
		int32 Shown = 0;
		for (int32 i = 1; i < Lines.Num() && Shown < 20; ++i)
		{
			if (!Lines[i].StartsWith(TEXT("OK ")) && !Lines[i].StartsWith(TEXT("EXISTS ")))
			{
				Text += TEXT("\n") + Lines[i];
				++Shown;
			}
		}
		Text += TEXT("\n\nFull report: Saved/ROPPsaImport/last_report.txt");
		FMessageDialog::Open(EAppMsgType::Ok, FText::FromString(Text), LOCTEXT("PsaResultTitle", "PSA import"));
	}

	void ImportFolder(bool bReplace)
	{
		IDesktopPlatform* DP = FDesktopPlatformModule::Get();
		FString Folder;
		if (!DP || !DP->OpenDirectoryDialog(ParentWindow(), TEXT("PSA folder (inside the extract root)"), UROPEditorSettings::Get()->ExtractGameRoot.Path, Folder))
		{
			return;
		}
		FString Report;
		UROPAnimImportLibrary::ImportPsaPath(Folder, bReplace || UROPEditorSettings::Get()->bReplaceExisting, SelectedSkeleton(), Report);
		ShowResult(Report);
	}

	void ImportFiles()
	{
		IDesktopPlatform* DP = FDesktopPlatformModule::Get();
		TArray<FString> Picked;
		if (!DP || !DP->OpenFileDialog(ParentWindow(), TEXT("PSA files (inside the extract root)"), UROPEditorSettings::Get()->ExtractGameRoot.Path, TEXT(""),
			TEXT("ActorX animation (*.psa)|*.psa"), EFileDialogFlags::Multiple, Picked))
		{
			return;
		}
		USkeleton* Fallback = SelectedSkeleton();
		FString All;
		for (const FString& F : Picked)
		{
			FString Report;
			UROPAnimImportLibrary::ImportPsaPath(F, UROPEditorSettings::Get()->bReplaceExisting, Fallback, Report);
			All += Report + TEXT("\n");
		}
		ShowResult(All);
	}
};

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FRiseOfPEditorModule, RiseOfPEditor);
