#include "WikiIndex.h"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "WikiTestData.h"

namespace WikiIndexTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	FGameplayTagContainer Reached(const TCHAR* TagName)
	{
		FGameplayTagContainer Tags;
		Tags.AddTag(WikiTestData::Tag(TagName));
		return Tags;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWikiIndexOrderTest, "ArchDeadServer.Wiki.IndexOrderAndCategories", WikiIndexTests::Flags)
bool FWikiIndexOrderTest::RunTest(const FString& Parameters)
{
	using namespace WikiTestData;
	const TArray<FWikiPageListItem> Pages = WikiIndex::ListPages(MakeTestWikiTable(), Tag(TEXT("Computer.Dave")),
		FGameplayTagContainer(), TEXT("Home"));
	TestEqual(TEXT("Sidebar order"), Ids(Pages), TArray<FName>{TEXT("Troubleshooting"), TEXT("Onboarding"),
		TEXT("Network"), TEXT("Migration"), TEXT("Restricted"), TEXT("Loose")});
	if (Pages.Num() == 6)
	{
		TestTrue(TEXT("Empty category labelled Uncategorized"), Pages[5].Category.EqualTo(WikiIndex::UncategorizedLabel()));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWikiIndexArrivalRestrictionTest, "ArchDeadServer.Wiki.IndexArrivalAndRestriction", WikiIndexTests::Flags)
bool FWikiIndexArrivalRestrictionTest::RunTest(const FString& Parameters)
{
	using namespace WikiTestData;
	UDataTable* Table = MakeTestWikiTable();
	TestEqual(TEXT("Arrived page moves Infrastructure first"),
		Ids(WikiIndex::ListPages(Table, Tag(TEXT("Computer.Dave")), WikiIndexTests::Reached(TEXT("Incident.Debug.TestWiki")), TEXT("Home"))),
		TArray<FName>{TEXT("Legacy"), TEXT("Network"), TEXT("Troubleshooting"), TEXT("Onboarding"), TEXT("Migration"),
			TEXT("Restricted"), TEXT("Loose")});
	TestFalse(TEXT("Restricted hidden on another computer"),
		Ids(WikiIndex::ListPages(Table, Tag(TEXT("Computer.Test.Other")), FGameplayTagContainer(), TEXT("Home"))).Contains(FName(TEXT("Restricted"))));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWikiIndexSearchTest, "ArchDeadServer.Wiki.IndexSearch", WikiIndexTests::Flags)
bool FWikiIndexSearchTest::RunTest(const FString& Parameters)
{
	using namespace WikiTestData;
	UDataTable* Table = MakeTestWikiTable();
	const FGameplayTag Dave = Tag(TEXT("Computer.Dave"));
	const FGameplayTagContainer None;
	TestEqual(TEXT("Keyword match"), Ids(WikiIndex::Search(Table, Dave, None, TEXT("badge"))), TArray<FName>{TEXT("Onboarding")});
	TestEqual(TEXT("Multi-word, case-insensitive"), Ids(WikiIndex::Search(Table, Dave, None, TEXT("SERVER trouble"))), TArray<FName>{TEXT("Troubleshooting")});
	TestEqual(TEXT("Unavailable pages not found"), Ids(WikiIndex::Search(Table, Dave, None, TEXT("server"))), TArray<FName>{TEXT("Troubleshooting")});
	TestEqual(TEXT("Empty query"), WikiIndex::Search(Table, Dave, None, TEXT("")).Num(), 0);
	TestEqual(TEXT("Whitespace query"), WikiIndex::Search(Table, Dave, None, TEXT("   ")).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWikiIndexFindTest, "ArchDeadServer.Wiki.IndexFindAvailablePage", WikiIndexTests::Flags)
bool FWikiIndexFindTest::RunTest(const FString& Parameters)
{
	using namespace WikiTestData;
	UDataTable* Table = MakeTestWikiTable();
	const FGameplayTag Dave = Tag(TEXT("Computer.Dave"));
	FWikiPage Page;
	TestTrue(TEXT("Available page"), WikiIndex::FindAvailablePage(Table, Dave, FGameplayTagContainer(), TEXT("Troubleshooting"), Page));
	TestTrue(TEXT("Returns the row"), Page.Title.ToString() == TEXT("Server Troubleshooting"));
	TestFalse(TEXT("Gated page before arrival"), WikiIndex::FindAvailablePage(Table, Dave, FGameplayTagContainer(), TEXT("Legacy"), Page));
	TestTrue(TEXT("Gated page after arrival"), WikiIndex::FindAvailablePage(Table, Dave, WikiIndexTests::Reached(TEXT("Incident.Debug.TestWiki")), TEXT("Legacy"), Page));
	TestFalse(TEXT("Missing page"), WikiIndex::FindAvailablePage(Table, Dave, FGameplayTagContainer(), TEXT("MissingPage"), Page));
	TestFalse(TEXT("Restricted on another computer"), WikiIndex::FindAvailablePage(Table, Tag(TEXT("Computer.Test.Other")), FGameplayTagContainer(), TEXT("Restricted"), Page));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWikiIndexBadTableTest, "ArchDeadServer.Wiki.IndexEmptyForBadTable", WikiIndexTests::Flags)
bool FWikiIndexBadTableTest::RunTest(const FString& Parameters)
{
	using namespace WikiTestData;
	AddExpectedError(TEXT("WikiIndex"), EAutomationExpectedErrorFlags::Contains, 0);
	FWikiPage Page;
	TestEqual(TEXT("Null table list"), WikiIndex::ListPages(nullptr, Tag(TEXT("Computer.Dave")), FGameplayTagContainer()).Num(), 0);
	TestFalse(TEXT("Null table find"), WikiIndex::FindAvailablePage(nullptr, Tag(TEXT("Computer.Dave")), FGameplayTagContainer(), TEXT("Home"), Page));
	return true;
}

#endif
