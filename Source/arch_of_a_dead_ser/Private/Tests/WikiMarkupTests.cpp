#include "WikiMarkup.h"

#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Framework/Text/TextLayout.h"
#include "InvestigationStateSubsystem.h"
#include "Misc/AutomationTest.h"
#include "Components/RichTextBlock.h"
#include "WikiApplication.h"
#include "WikiTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace WikiMarkupTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	UDataTable* MakeStyles()
	{
		UDataTable* Styles = NewObject<UDataTable>();
		Styles->RowStruct = FRichTextStyleRow::StaticStruct();
		for (const TCHAR* Row : {TEXT("Default"), TEXT("h1"), TEXT("cmd")})
		{
			Styles->AddRow(Row, FRichTextStyleRow());
		}
		return Styles;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWikiMarkupKnownTagTest, "ArchDeadServer.Wiki.MarkupKnownTag", WikiMarkupTests::Flags)
bool FWikiMarkupKnownTagTest::RunTest(const FString& Parameters)
{
	UDataTable* Styles = WikiMarkupTests::MakeStyles();
	TestTrue(TEXT("Style row is known"), WikiMarkup::IsKnownTag(TEXT("h1"), Styles));
	TestTrue(TEXT("link is always known"), WikiMarkup::IsKnownTag(TEXT("link"), Styles));
	TestFalse(TEXT("Unknown tag"), WikiMarkup::IsKnownTag(TEXT("blink"), Styles));
	TestFalse(TEXT("No style table: only link is known"), WikiMarkup::IsKnownTag(TEXT("h1"), nullptr));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWikiMarkupValidateTest, "ArchDeadServer.Wiki.MarkupValidate", WikiMarkupTests::Flags)
bool FWikiMarkupValidateTest::RunTest(const FString& Parameters)
{
	UDataTable* Styles = WikiMarkupTests::MakeStyles();
	TestEqual(TEXT("Clean markup"), WikiMarkup::Validate(TEXT("<h1>Title</>\nText <cmd>ps aux</> and <link id=\"Home\">home</>"), Styles).Num(), 0);
	TestEqual(TEXT("Unknown tag"), WikiMarkup::Validate(TEXT("<blink>old</>"), Styles).Num(), 1);
	TestEqual(TEXT("Unclosed tag"), WikiMarkup::Validate(TEXT("<cmd>uptime"), Styles).Num(), 1);
	TestEqual(TEXT("Stray closing tag"), WikiMarkup::Validate(TEXT("text</>"), Styles).Num(), 1);
	TestEqual(TEXT("Link without id"), WikiMarkup::Validate(TEXT("<link>home</>"), Styles).Num(), 1);
	TestEqual(TEXT("Link with unquoted id"), WikiMarkup::Validate(TEXT("<link id=Home>home</>"), Styles).Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWikiContentValidatesTest, "ArchDeadServer.Wiki.ContentValidates", WikiMarkupTests::Flags)
bool FWikiContentValidatesTest::RunTest(const FString& Parameters)
{
	const UDataTable* Pages = LoadObject<UDataTable>(nullptr, TEXT("/Game/Features/Computers/DT_WikiPages.DT_WikiPages"));
	const UDataTable* Styles = LoadObject<UDataTable>(nullptr, TEXT("/Game/Features/Computers/DT_WikiTextStyles.DT_WikiTextStyles"));
	if (!TestNotNull(TEXT("Wiki pages table"), Pages) || !TestNotNull(TEXT("Wiki styles table"), Styles))
	{
		return false;
	}
	Pages->ForeachRow<FWikiPage>(TEXT("ContentValidates"), [&](const FName& PageId, const FWikiPage& Page)
	{
		for (const FString& Problem : WikiMarkup::Validate(Page.Body.ToString(), Styles))
		{
			AddError(FString::Printf(TEXT("Wiki page %s: %s"), *PageId.ToString(), *Problem));
		}
	});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWikiAppWarnsWithoutTableTest, "ArchDeadServer.Wiki.AppWarnsWithoutTable", WikiMarkupTests::Flags)
bool FWikiAppWarnsWithoutTableTest::RunTest(const FString& Parameters)
{
	AddExpectedError(TEXT("has no wiki table"), EAutomationExpectedErrorFlags::Contains, 1);
	UInvestigationStateSubsystem* State = NewObject<UInvestigationStateSubsystem>(NewObject<UGameInstance>());
	UWikiApplication* App = NewObject<UWikiApplication>();
	App->InitializeForTest(nullptr, FGameplayTag::RequestGameplayTag(TEXT("Computer.Dave")), State);
	FWikiPage Page;
	TestFalse(TEXT("No page without a table"), App->GetCurrentPage(Page));
	return true;
}

#endif
