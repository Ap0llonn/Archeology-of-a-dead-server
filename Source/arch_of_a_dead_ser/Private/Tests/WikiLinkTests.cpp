#include "WikiLinkDecorator.h"

#include "Engine/DataTable.h"
#include "Misc/AutomationTest.h"
#include "TestWikiWidgets.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace WikiLinkTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWikiLinkParseTest, "ArchDeadServer.Wiki.LinkParseReadsId", WikiLinkTests::Flags)
bool FWikiLinkParseTest::RunTest(const FString& Parameters)
{
	FName PageId;
	TestTrue(TEXT("id parsed"), WikiLink::ParseLink({{TEXT("id"), TEXT("Legacy")}}, PageId));
	TestEqual(TEXT("PageId"), PageId, FName(TEXT("Legacy")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWikiLinkParseMissingTest, "ArchDeadServer.Wiki.LinkParseRejectsMissingId", WikiLinkTests::Flags)
bool FWikiLinkParseMissingTest::RunTest(const FString& Parameters)
{
	FName PageId;
	TestFalse(TEXT("No id"), WikiLink::ParseLink({}, PageId));
	TestFalse(TEXT("Empty id"), WikiLink::ParseLink({{TEXT("id"), TEXT("  ")}}, PageId));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWikiLinkDispatchTest, "ArchDeadServer.Wiki.LinkDispatchFindsOuterHandler", WikiLinkTests::Flags)
bool FWikiLinkDispatchTest::RunTest(const FString& Parameters)
{
	UTestWikiLinkHandler* Handler = NewObject<UTestWikiLinkHandler>();
	UObject* Child = NewObject<UDataTable>(Handler);
	TestTrue(TEXT("Handler found through outer chain"), WikiLink::Dispatch(Child, TEXT("Legacy")));
	TestEqual(TEXT("Handler received the page"), Handler->LastPageId, FName(TEXT("Legacy")));
	TestFalse(TEXT("No handler in chain"), WikiLink::Dispatch(NewObject<UDataTable>(), TEXT("Legacy")));
	return true;
}

#endif
