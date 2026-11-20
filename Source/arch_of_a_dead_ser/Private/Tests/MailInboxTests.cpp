#include "MailInbox.h"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "MailTestData.h"

namespace MailInboxTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
	bool NeverRead(FName) { return false; }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMailInboxFiltersByComputerTest, "ArchDeadServer.Mail.InboxFiltersByComputer", MailInboxTests::Flags)
bool FMailInboxFiltersByComputerTest::RunTest(const FString& Parameters)
{
	using namespace MailTestData;
	const TArray<FMailListItem> Inbox = MailInbox::Build(MakeTestMailTable(), Tag(TEXT("Computer.Dave")),
		FGameplayTagContainer(), &MailInboxTests::NeverRead);
	TestEqual(TEXT("Dave's inbox without tags"), Ids(Inbox), TArray<FName>{TEXT("B"), TEXT("A")});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMailInboxArrivalTagGatesTest, "ArchDeadServer.Mail.InboxArrivalTagGates", MailInboxTests::Flags)
bool FMailInboxArrivalTagGatesTest::RunTest(const FString& Parameters)
{
	using namespace MailTestData;
	FGameplayTagContainer Reached;
	Reached.AddTag(Tag(TEXT("Incident.Debug.TestMail")));
	const TArray<FMailListItem> Inbox = MailInbox::Build(MakeTestMailTable(), Tag(TEXT("Computer.Dave")), Reached,
		&MailInboxTests::NeverRead);
	TestEqual(TEXT("Arrived mail included in order"), Ids(Inbox), TArray<FName>{TEXT("B"), TEXT("C"), TEXT("A")});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMailInboxSortTiesByNameTest, "ArchDeadServer.Mail.InboxSortTiesByName", MailInboxTests::Flags)
bool FMailInboxSortTiesByNameTest::RunTest(const FString& Parameters)
{
	using namespace MailTestData;
	UDataTable* Table = NewObject<UDataTable>();
	Table->RowStruct = FMailEntry::StaticStruct();
	AddMail(Table, TEXT("Zeta"), {TEXT("Computer.Dave")}, 5);
	AddMail(Table, TEXT("Alpha"), {TEXT("Computer.Dave")}, 5);
	const TArray<FMailListItem> Inbox = MailInbox::Build(Table, Tag(TEXT("Computer.Dave")), FGameplayTagContainer(),
		&MailInboxTests::NeverRead);
	TestEqual(TEXT("Ties sorted by row name"), Ids(Inbox), TArray<FName>{TEXT("Alpha"), TEXT("Zeta")});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMailInboxReadFlagAndCountTest, "ArchDeadServer.Mail.InboxReadFlagAndCount", MailInboxTests::Flags)
bool FMailInboxReadFlagAndCountTest::RunTest(const FString& Parameters)
{
	using namespace MailTestData;
	const TArray<FMailListItem> Inbox = MailInbox::Build(MakeTestMailTable(), Tag(TEXT("Computer.Dave")),
		FGameplayTagContainer(), [](FName MailId) { return MailId == TEXT("B"); });
	if (!TestEqual(TEXT("Two mails"), Inbox.Num(), 2))
	{
		return false;
	}
	TestTrue(TEXT("B is read"), Inbox[0].bRead);
	TestFalse(TEXT("A is unread"), Inbox[1].bRead);
	TestEqual(TEXT("Unread count"), MailInbox::CountUnread(Inbox), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMailInboxEmptyForMissingInputsTest, "ArchDeadServer.Mail.InboxEmptyForMissingInputs", MailInboxTests::Flags)
bool FMailInboxEmptyForMissingInputsTest::RunTest(const FString& Parameters)
{
	using namespace MailTestData;
	AddExpectedError(TEXT("MailInbox"), EAutomationExpectedErrorFlags::Contains, 0);
	TestEqual(TEXT("Null table gives empty inbox"),
		MailInbox::Build(nullptr, Tag(TEXT("Computer.Dave")), FGameplayTagContainer(), &MailInboxTests::NeverRead).Num(), 0);
	TestEqual(TEXT("Missing computer id gives empty inbox"),
		MailInbox::Build(MakeTestMailTable(), FGameplayTag(), FGameplayTagContainer(), &MailInboxTests::NeverRead).Num(), 0);
	return true;
}

#endif
