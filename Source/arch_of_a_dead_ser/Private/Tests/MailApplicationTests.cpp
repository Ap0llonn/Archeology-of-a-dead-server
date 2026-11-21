#include "MailApplication.h"

#include "ContentTypes.h"

#include "Engine/GameInstance.h"
#include "InvestigationStateSubsystem.h"
#include "MailInbox.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "MailTestData.h"

namespace MailAppTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	UInvestigationStateSubsystem* MakeState()
	{
		return NewObject<UInvestigationStateSubsystem>(NewObject<UGameInstance>());
	}

	UMailApplication* MakeApp(UInvestigationStateSubsystem* State, int32& ChangedCount)
	{
		UMailApplication* App = NewObject<UMailApplication>();
		App->InitializeForTest(MailTestData::MakeTestMailTable(), MailTestData::Tag(TEXT("Computer.Dave")), State);
		App->OnInboxChangedNative.AddLambda([&ChangedCount]() { ++ChangedCount; });
		return App;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMailAppInboxAndOpenTest, "ArchDeadServer.Mail.AppInboxAndOpen", MailAppTests::Flags)
bool FMailAppInboxAndOpenTest::RunTest(const FString& Parameters)
{
	using namespace MailTestData;
	int32 Changed = 0;
	UMailApplication* App = MailAppTests::MakeApp(MailAppTests::MakeState(), Changed);

	TestEqual(TEXT("Inbox"), Ids(App->GetInbox()), TArray<FName>{TEXT("B"), TEXT("A")});
	TestEqual(TEXT("Two unread"), App->GetUnreadCount(), 2);
	App->OpenMail(TEXT("B"));
	TestEqual(TEXT("One unread after opening B"), App->GetUnreadCount(), 1);
	TestEqual(TEXT("OnInboxChanged fired once"), Changed, 1);

	FMailEntry Entry;
	TestTrue(TEXT("GetMail finds B"), App->GetMail(TEXT("B"), Entry));
	TestFalse(TEXT("GetMail rejects another computer's mail"), App->GetMail(TEXT("E"), Entry));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMailAppLiveArrivalTest, "ArchDeadServer.Mail.AppLiveArrival", MailAppTests::Flags)
bool FMailAppLiveArrivalTest::RunTest(const FString& Parameters)
{
	using namespace MailTestData;
	UInvestigationStateSubsystem* State = MailAppTests::MakeState();
	int32 Changed = 0;
	UMailApplication* App = MailAppTests::MakeApp(State, Changed);

	State->AddTag(Tag(TEXT("Incident.Debug.TestMail")));
	TestEqual(TEXT("Broadcast on arrival"), Changed, 1);
	TestTrue(TEXT("C arrived"), Ids(App->GetInbox()).Contains(FName(TEXT("C"))));

	State->AddTag(Tag(TEXT("Incident.Test.Unrelated")));
	TestEqual(TEXT("No broadcast for unrelated tag"), Changed, 1);

	State->MarkContentRead(ContentTypes::Mail, TEXT("E"), Tag(TEXT("Computer.Test.Other")));
	TestEqual(TEXT("No broadcast for another computer's read"), Changed, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMailUnreadCountWithoutAppTest, "ArchDeadServer.Mail.UnreadCountWithoutApp", MailAppTests::Flags)
bool FMailUnreadCountWithoutAppTest::RunTest(const FString& Parameters)
{
	using namespace MailTestData;
	UInvestigationStateSubsystem* State = MailAppTests::MakeState();
	UDataTable* Table = MakeTestMailTable();
	const FGameplayTag Dave = Tag(TEXT("Computer.Dave"));

	State->AddTag(Tag(TEXT("Incident.Debug.TestMail")));
	TestEqual(TEXT("Three unread after arrival"), MailInbox::CountUnread(MailInbox::BuildFor(Table, Dave, State)), 3);
	State->MarkContentRead(ContentTypes::Mail, TEXT("A"), Dave);
	TestEqual(TEXT("Two unread after reading A"), MailInbox::CountUnread(MailInbox::BuildFor(Table, Dave, State)), 2);
	return true;
}

#endif
