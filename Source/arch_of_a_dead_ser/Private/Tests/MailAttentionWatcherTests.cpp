#include "MailAttentionWatcher.h"

#include "ContentTypes.h"
#include "Engine/GameInstance.h"
#include "InvestigationStateSubsystem.h"
#include "MailNotificationSubsystem.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/DataTable.h"
#include "MailTestData.h"

namespace MailAttentionTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	/** Dave gets only C, which arrives on Incident.Debug.TestMail. */
	UDataTable* MakeArrivalOnlyTable()
	{
		UDataTable* Table = NewObject<UDataTable>();
		Table->RowStruct = FMailEntry::StaticStruct();
		MailTestData::AddMail(Table, TEXT("C"), {TEXT("Computer.Dave")}, 20, TEXT("Incident.Debug.TestMail"));
		MailTestData::AddMail(Table, TEXT("E"), {TEXT("Computer.Test.Other")}, 50);
		return Table;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMailAttentionArrivalAndReadTest, "ArchDeadServer.Mail.AttentionWatcher.ArrivalAndRead",
	MailAttentionTests::Flags)
bool FMailAttentionArrivalAndReadTest::RunTest(const FString& Parameters)
{
	using namespace MailTestData;
	UInvestigationStateSubsystem* State = NewObject<UInvestigationStateSubsystem>(NewObject<UGameInstance>());
	const FGameplayTag Dave = Tag(TEXT("Computer.Dave"));

	UMailAttentionWatcher* Watcher = NewObject<UMailAttentionWatcher>();
	TArray<bool> Changes;
	Watcher->OnChanged.AddLambda([&Changes](bool bHasUnread) { Changes.Add(bHasUnread); });
	Watcher->Bind(MailAttentionTests::MakeArrivalOnlyTable(), Dave, State);

	TestFalse(TEXT("Dark before any mail arrives"), Watcher->HasUnreadMail());
	TestEqual(TEXT("Bind doesn't broadcast"), Changes.Num(), 0);

	State->AddTag(Tag(TEXT("Incident.Test.Unrelated")));
	TestEqual(TEXT("Unrelated tag changes nothing"), Changes.Num(), 0);

	State->AddTag(Tag(TEXT("Incident.Debug.TestMail")));
	TestTrue(TEXT("Lit after mail arrives"), Watcher->HasUnreadMail());
	TestTrue(TEXT("One broadcast on arrival"), Changes == TArray<bool>{true});

	State->MarkContentRead(ContentTypes::Mail, TEXT("C"), Tag(TEXT("Computer.Test.Other")));
	TestTrue(TEXT("Read on another computer doesn't count"), Watcher->HasUnreadMail());

	State->MarkContentRead(ContentTypes::Mail, TEXT("C"), Dave);
	TestFalse(TEXT("Dark once read"), Watcher->HasUnreadMail());
	TestTrue(TEXT("Broadcast off once read"), Changes == TArray<bool>({true, false}));

	Watcher->Unbind();
	State->AddTag(Tag(TEXT("Incident.Test.Terminal")));
	TestEqual(TEXT("No broadcast after unbind"), Changes.Num(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMailAttentionStartsLitTest, "ArchDeadServer.Mail.AttentionWatcher.StartsLitAndStaysLit",
	MailAttentionTests::Flags)
bool FMailAttentionStartsLitTest::RunTest(const FString& Parameters)
{
	using namespace MailTestData;
	UInvestigationStateSubsystem* State = NewObject<UInvestigationStateSubsystem>(NewObject<UGameInstance>());
	const FGameplayTag Dave = Tag(TEXT("Computer.Dave"));

	UMailAttentionWatcher* Watcher = NewObject<UMailAttentionWatcher>();
	int32 Broadcasts = 0;
	Watcher->OnChanged.AddLambda([&Broadcasts](bool) { ++Broadcasts; });
	Watcher->Bind(MakeTestMailTable(), Dave, State);

	TestTrue(TEXT("Mail present at start lights the screen"), Watcher->HasUnreadMail());
	State->MarkContentRead(ContentTypes::Mail, TEXT("A"), Dave);
	TestTrue(TEXT("Still lit while B is unread"), Watcher->HasUnreadMail());
	TestEqual(TEXT("No broadcast while still unread"), Broadcasts, 0);
	State->MarkContentRead(ContentTypes::Mail, TEXT("B"), Dave);
	TestFalse(TEXT("Dark once all are read"), Watcher->HasUnreadMail());
	State->AddTag(Tag(TEXT("Incident.Debug.TestMail")));
	TestTrue(TEXT("Lit again when C arrives"), Watcher->HasUnreadMail());
	TestEqual(TEXT("Off then on"), Broadcasts, 2);

	UMailAttentionWatcher* NoTable = NewObject<UMailAttentionWatcher>();
	NoTable->Bind(nullptr, Dave, State);
	TestFalse(TEXT("No table: dark"), NoTable->HasUnreadMail());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMailAttentionArrivedEventTest, "ArchDeadServer.Mail.AttentionWatcher.ArrivedOnlyOnNewMail",
	MailAttentionTests::Flags)
bool FMailAttentionArrivedEventTest::RunTest(const FString& Parameters)
{
	using namespace MailTestData;
	UInvestigationStateSubsystem* State = NewObject<UInvestigationStateSubsystem>(NewObject<UGameInstance>());
	const FGameplayTag Dave = Tag(TEXT("Computer.Dave"));

	UMailAttentionWatcher* Watcher = NewObject<UMailAttentionWatcher>();
	TArray<FGameplayTag> Arrivals;
	Watcher->OnMailArrived.AddLambda([&Arrivals](FGameplayTag ArrivalTag) { Arrivals.Add(ArrivalTag); });
	Watcher->Bind(MakeTestMailTable(), Dave, State);

	TestEqual(TEXT("Mail present at start isn't an arrival"), Arrivals.Num(), 0);
	State->MarkContentRead(ContentTypes::Mail, TEXT("A"), Dave);
	State->AddTag(Tag(TEXT("Incident.Test.Unrelated")));
	TestEqual(TEXT("Reads and unrelated tags aren't arrivals"), Arrivals.Num(), 0);

	State->AddTag(Tag(TEXT("Incident.Debug.TestMail")));
	TestEqual(TEXT("One arrival when C arrives"), Arrivals.Num(), 1);
	TestTrue(TEXT("Arrival carries its tag"), Arrivals.Num() == 1 && Arrivals[0] == Tag(TEXT("Incident.Debug.TestMail")));

	UMailAttentionWatcher* Other = NewObject<UMailAttentionWatcher>();
	int32 OtherArrivals = 0;
	Other->OnMailArrived.AddLambda([&OtherArrivals](FGameplayTag) { ++OtherArrivals; });
	Other->Bind(MakeTestMailTable(), Tag(TEXT("Computer.Test.Other")), State);
	State->AddTag(Tag(TEXT("Incident.Test.Terminal")));
	TestEqual(TEXT("Station without new mail gets no arrival"), OtherArrivals, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMailNotificationOncePerTagTest, "ArchDeadServer.Mail.Notification.OncePerArrivalTag",
	MailAttentionTests::Flags)
bool FMailNotificationOncePerTagTest::RunTest(const FString& Parameters)
{
	using namespace MailTestData;
	UMailNotificationSubsystem* Notifications = NewObject<UMailNotificationSubsystem>();
	const FGameplayTag Arrival = Tag(TEXT("Incident.Debug.TestMail"));

	TestTrue(TEXT("First station reporting the arrival plays the sound"), Notifications->ClaimArrival(Arrival));
	TestFalse(TEXT("Second station for the same arrival stays quiet"), Notifications->ClaimArrival(Arrival));
	TestTrue(TEXT("A different arrival plays again"), Notifications->ClaimArrival(Tag(TEXT("Incident.Test.Terminal"))));
	TestFalse(TEXT("Invalid tag never plays"), Notifications->ClaimArrival(FGameplayTag()));
	return true;
}

#endif
