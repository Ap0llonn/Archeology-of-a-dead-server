#include "WikiApplication.h"

#include "ContentTypes.h"
#include "Engine/GameInstance.h"
#include "InvestigationStateSubsystem.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "WikiTestData.h"

namespace WikiAppTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	struct FFixture
	{
		UInvestigationStateSubsystem* State = nullptr;
		UWikiApplication* App = nullptr;
		int32 PageChanged = 0;
		int32 ListChanged = 0;

		FFixture()
		{
			State = NewObject<UInvestigationStateSubsystem>(NewObject<UGameInstance>());
			App = NewObject<UWikiApplication>();
			App->InitializeForTest(WikiTestData::MakeTestWikiTable(), WikiTestData::Tag(TEXT("Computer.Dave")), State);
			App->OnPageChangedNative.AddLambda([this]() { ++PageChanged; });
			App->OnPageListChangedNative.AddLambda([this]() { ++ListChanged; });
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWikiAppOpensHomeTest, "ArchDeadServer.Wiki.AppOpensHomeAndRecordsRead", WikiAppTests::Flags)
bool FWikiAppOpensHomeTest::RunTest(const FString& Parameters)
{
	WikiAppTests::FFixture F;
	TestEqual(TEXT("Starts on Home"), F.App->GetCurrentPageId(), FName(TEXT("Home")));
	TestFalse(TEXT("No history yet"), F.App->CanGoBack());
	TestTrue(TEXT("Home recorded as read globally"), F.State->IsContentRead(ContentTypes::Wiki, TEXT("Home"), FGameplayTag()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWikiAppNavigateTest, "ArchDeadServer.Wiki.AppNavigateBackHome", WikiAppTests::Flags)
bool FWikiAppNavigateTest::RunTest(const FString& Parameters)
{
	WikiAppTests::FFixture F;
	F.App->OpenPage(TEXT("Troubleshooting"));
	F.App->OpenPage(TEXT("Onboarding"));
	F.App->GoBack();
	TestEqual(TEXT("Back to Troubleshooting"), F.App->GetCurrentPageId(), FName(TEXT("Troubleshooting")));
	F.App->GoHome();
	TestEqual(TEXT("Home"), F.App->GetCurrentPageId(), FName(TEXT("Home")));
	TestTrue(TEXT("Can go back from Home"), F.App->CanGoBack());
	F.App->OpenPage(TEXT("Home"));
	F.App->GoBack();
	TestEqual(TEXT("Re-opening Home added no history"), F.App->GetCurrentPageId(), FName(TEXT("Troubleshooting")));
	F.App->GoBack();
	TestEqual(TEXT("Then the start page"), F.App->GetCurrentPageId(), FName(TEXT("Home")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWikiAppDeadLinkTest, "ArchDeadServer.Wiki.AppDeadLinkAndBack", WikiAppTests::Flags)
bool FWikiAppDeadLinkTest::RunTest(const FString& Parameters)
{
	WikiAppTests::FFixture F;
	FWikiPage Page;
	F.App->OpenPage(TEXT("Troubleshooting"));
	F.App->OpenPage(TEXT("MissingPage"));
	TestFalse(TEXT("Missing page shows not-found"), F.App->GetCurrentPage(Page));
	TestEqual(TEXT("Keeps the requested id"), F.App->GetCurrentPageId(), FName(TEXT("MissingPage")));
	TestFalse(TEXT("Missing page not recorded as read"), F.State->IsContentRead(ContentTypes::Wiki, TEXT("MissingPage"), FGameplayTag()));
	F.App->GoBack();
	TestEqual(TEXT("Back works from not-found"), F.App->GetCurrentPageId(), FName(TEXT("Troubleshooting")));
	TestTrue(TEXT("Previous page shows again"), F.App->GetCurrentPage(Page));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWikiAppBackCapTest, "ArchDeadServer.Wiki.AppBackStackCap", WikiAppTests::Flags)
bool FWikiAppBackCapTest::RunTest(const FString& Parameters)
{
	WikiAppTests::FFixture F;
	for (int32 Index = 0; Index < 60; ++Index)
	{
		F.App->OpenPage(Index % 2 == 0 ? TEXT("Troubleshooting") : TEXT("Onboarding"));
	}
	int32 Backs = 0;
	while (F.App->CanGoBack() && Backs < 100)
	{
		F.App->GoBack();
		++Backs;
	}
	TestEqual(TEXT("History capped at 50"), Backs, 50);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWikiAppArrivalOnNotFoundTest, "ArchDeadServer.Wiki.AppArrivalOnNotFoundMarksRead", WikiAppTests::Flags)
bool FWikiAppArrivalOnNotFoundTest::RunTest(const FString& Parameters)
{
	WikiAppTests::FFixture F;
	F.App->OpenPage(TEXT("Legacy"));
	F.PageChanged = 0;
	F.ListChanged = 0;
	F.State->AddTag(WikiTestData::Tag(TEXT("Incident.Debug.TestWiki")));
	TestEqual(TEXT("List changed once"), F.ListChanged, 1);
	TestEqual(TEXT("Page changed once"), F.PageChanged, 1);
	FWikiPage Page;
	TestTrue(TEXT("Page now shows"), F.App->GetCurrentPage(Page));
	TestTrue(TEXT("Recorded as read on arrival"), F.State->IsContentRead(ContentTypes::Wiki, TEXT("Legacy"), FGameplayTag()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWikiAppUnrelatedTagTest, "ArchDeadServer.Wiki.AppUnrelatedTagNoBroadcast", WikiAppTests::Flags)
bool FWikiAppUnrelatedTagTest::RunTest(const FString& Parameters)
{
	WikiAppTests::FFixture F;
	F.State->AddTag(WikiTestData::Tag(TEXT("Incident.Test.Unrelated")));
	TestEqual(TEXT("No list broadcast"), F.ListChanged, 0);
	TestEqual(TEXT("No page broadcast"), F.PageChanged, 0);
	return true;
}

#endif
