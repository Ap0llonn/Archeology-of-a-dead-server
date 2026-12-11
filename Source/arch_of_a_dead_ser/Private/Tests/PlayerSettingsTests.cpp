#if WITH_DEV_AUTOMATION_TESTS

#include "DeadServerUserSettings.h"
#include "DifficultyWidget.h"
#include "InputAction.h"
#include "InputModifierLookSettings.h"
#include "Misc/AutomationTest.h"
#include "SettingsWidget.h"
#include "Sound/AudioSettings.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerSettingsLookTest, "ArchDeadServer.Settings.Look",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayerSettingsLookTest::RunTest(const FString&)
{
	const FVector Look(2.f, 3.f, 0.f);
	TestEqual(TEXT("1x leaves look alone"), UDeadServerUserSettings::ApplyLook(Look, 1.f, false), Look);
	TestEqual(TEXT("2x doubles both axes"), UDeadServerUserSettings::ApplyLook(Look, 2.f, false), FVector(4.f, 6.f, 0.f));
	TestEqual(TEXT("Invert Y flips only Y"), UDeadServerUserSettings::ApplyLook(Look, 1.f, true), FVector(2.f, -3.f, 0.f));
	TestEqual(TEXT("Sensitivity is clamped low"), UDeadServerUserSettings::ApplyLook(Look, 0.f, false).X, double(2.f * UDeadServerUserSettings::MinSensitivity));
	TestEqual(TEXT("Sensitivity is clamped high"), UDeadServerUserSettings::ApplyLook(Look, 100.f, false).X, double(2.f * UDeadServerUserSettings::MaxSensitivity));
	TestEqual(TEXT("Level 2 is High"), USettingsWidget::QualityName(2).ToString(), FString(TEXT("High")));
	TestEqual(TEXT("-1 is Custom"), USettingsWidget::QualityName(-1).ToString(), FString(TEXT("Custom")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerSettingsSetupTest, "ArchDeadServer.Settings.ProjectSetup",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayerSettingsSetupTest::RunTest(const FString&)
{
	// The engine must create our settings class, or nothing is saved.
	TestNotNull(TEXT("GameUserSettingsClassName is UDeadServerUserSettings"), UDeadServerUserSettings::Get());

	USoundClass* Music = LoadObject<USoundClass>(nullptr, TEXT("/Game/Sounds/Classes/SC_Music.SC_Music"));
	USoundClass* Effects = LoadObject<USoundClass>(nullptr, TEXT("/Game/Sounds/Classes/SC_Effects.SC_Effects"));
	TestNotNull(TEXT("SC_Music"), Music);
	TestNotNull(TEXT("SC_Effects"), Effects);
	TestNotNull(TEXT("SMX_PlayerVolume"), LoadObject<USoundMix>(nullptr, TEXT("/Game/Sounds/Classes/SMX_PlayerVolume.SMX_PlayerVolume")));
	TestEqual(TEXT("Unclassed sounds fall in SC_Effects"), GetDefault<UAudioSettings>()->GetDefaultSoundClass(), Effects);

	if (USoundBase* MenuMusic = LoadObject<USoundBase>(nullptr, TEXT("/Game/Features/MainMenu/S_MenuMusic.S_MenuMusic")))
	{
		TestEqual(TEXT("Menu music follows the Music slider"), MenuMusic->GetSoundClass(), Music);
	}
	else
	{
		AddError(TEXT("S_MenuMusic not found"));
	}

	for (const TCHAR* Path : { TEXT("/Game/Input/Actions/IA_MouseLook.IA_MouseLook"), TEXT("/Game/Input/Actions/IA_Look.IA_Look") })
	{
		const UInputAction* Action = LoadObject<UInputAction>(nullptr, Path);
		if (!TestNotNull(Path, Action))
		{
			continue;
		}
		const bool bHasModifier = Action->Modifiers.ContainsByPredicate([](const UInputModifier* Modifier)
		{
			return Modifier && Modifier->IsA<UInputModifierLookSettings>();
		});
		TestTrue(FString::Printf(TEXT("%s has Player Look Settings"), Path), bHasModifier);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerSettingsDifficultyTest, "ArchDeadServer.Settings.Difficulty",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayerSettingsDifficultyTest::RunTest(const FString&)
{
	UDeadServerUserSettings* Settings = UDeadServerUserSettings::Get();
	if (!TestNotNull(TEXT("Settings"), Settings))
	{
		return false;
	}
	const bool bWas = Settings->bHardcore;
	int32 Changes = 0;
	const FDelegateHandle Handle = UDeadServerUserSettings::OnHardcoreChanged.AddLambda([&Changes] { ++Changes; });

	// bSave false: the test must not write the player's settings file.
	UDifficultyWidget::ApplyDifficulty(true, false);
	TestTrue(TEXT("Hardcore choice sets bHardcore"), Settings->bHardcore);
	UDifficultyWidget::ApplyDifficulty(false, false);
	TestFalse(TEXT("Normal choice clears bHardcore"), Settings->bHardcore);
	TestEqual(TEXT("Objectives are told about each change"), Changes, bWas ? 1 : 2);

	UDeadServerUserSettings::OnHardcoreChanged.Remove(Handle);
	Settings->SetHardcore(bWas);
	TestNull(TEXT("No player, no screen"), UDifficultyWidget::OpenDifficultyMenu(nullptr));
	TestTrue(TEXT("New Game opens the office"), FString(UDifficultyWidget::GameMap).EndsWith(TEXT("MainOffice")));
	return true;
}

#endif
