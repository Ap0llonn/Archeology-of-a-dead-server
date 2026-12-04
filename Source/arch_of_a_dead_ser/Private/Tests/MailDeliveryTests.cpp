#include "InvestigationStateSubsystem.h"
#include "MailApplication.h"
#include "MailInbox.h"

#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "MailTestData.h"

namespace MailDeliveryTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	UInvestigationStateSubsystem* MakeState()
	{
		return NewObject<UInvestigationStateSubsystem>(NewObject<UGameInstance>());
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMailInboxDelayedNeedsDeliveryTest, "ArchDeadServer.Mail.InboxDelayedNeedsDelivery", MailDeliveryTests::Flags)
bool FMailInboxDelayedNeedsDeliveryTest::RunTest(const FString& Parameters)
{
	using namespace MailTestData;
	UDataTable* Table = MakeDelayedMailTable();
	const FGameplayTag Dave = Tag(TEXT("Computer.Dave"));
	FGameplayTagContainer Reached;
	Reached.AddTag(Tag(TEXT("Incident.Debug.TestMail")));
	auto NeverRead = [](FName) { return false; };

	TestEqual(TEXT("Delayed mail waits for delivery"),
		Ids(MailInbox::Build(Table, Dave, Reached, NeverRead, [](FName) { return false; })),
		TArray<FName>{TEXT("Now"), TEXT("Untagged")});
	TestEqual(TEXT("Delivered mail shows"),
		Ids(MailInbox::Build(Table, Dave, Reached, NeverRead, [](FName Id) { return Id == TEXT("Late"); })),
		TArray<FName>{TEXT("Late"), TEXT("Now"), TEXT("Untagged")});
	TestEqual(TEXT("Delivery alone is not enough without the tag"),
		Ids(MailInbox::Build(Table, Dave, FGameplayTagContainer(), NeverRead, [](FName) { return true; })),
		TArray<FName>{TEXT("Untagged")});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMailDeliveryScheduleTest, "ArchDeadServer.Mail.DeliverySchedule", MailDeliveryTests::Flags)
bool FMailDeliveryScheduleTest::RunTest(const FString& Parameters)
{
	using namespace MailTestData;
	UInvestigationStateSubsystem* State = MailDeliveryTests::MakeState();
	State->RegisterMailTable(MakeDelayedMailTable());
	TArray<FName> Delivered;
	State->OnMailDeliveredNative.AddLambda([&Delivered](FName MailId) { Delivered.Add(MailId); });

	State->TickDeliveries(60.f);
	TestEqual(TEXT("Nothing scheduled before the tag"), Delivered.Num(), 0);

	State->AddTag(Tag(TEXT("Incident.Debug.TestMail")));
	State->TickDeliveries(1.9f);
	TestEqual(TEXT("Nothing due at 1.9 s"), Delivered.Num(), 0);
	State->TickDeliveries(0.2f);
	TestEqual(TEXT("Soon delivered at 2 s"), Delivered, TArray<FName>{TEXT("Soon")});
	TestTrue(TEXT("Soon marked delivered"), State->IsMailDelivered(TEXT("Soon")));
	State->TickDeliveries(10.f);
	TestEqual(TEXT("Late delivered, untagged and immediate rows never scheduled"), Delivered,
		TArray<FName>{TEXT("Soon"), TEXT("Late")});
	TestFalse(TEXT("Delivering twice is a no-op"), State->DeliverMail(TEXT("Late")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMailDeliveryOverdueOrderTest, "ArchDeadServer.Mail.DeliveryOverdueOrder", MailDeliveryTests::Flags)
bool FMailDeliveryOverdueOrderTest::RunTest(const FString& Parameters)
{
	using namespace MailTestData;
	UInvestigationStateSubsystem* State = MailDeliveryTests::MakeState();
	// Tag reached before the table is known: registering still schedules its rows.
	State->AddTag(Tag(TEXT("Incident.Debug.TestMail")));
	State->RegisterMailTable(MakeDelayedMailTable());
	TArray<FName> Delivered;
	State->OnMailDeliveredNative.AddLambda([&Delivered](FName MailId) { Delivered.Add(MailId); });

	State->TickDeliveries(30.f);
	TestEqual(TEXT("A long frame delivers in scheduled order"), Delivered, TArray<FName>{TEXT("Soon"), TEXT("Late")});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMailAppDelayedArrivalTest, "ArchDeadServer.Mail.AppDelayedArrival", MailDeliveryTests::Flags)
bool FMailAppDelayedArrivalTest::RunTest(const FString& Parameters)
{
	using namespace MailTestData;
	UInvestigationStateSubsystem* State = MailDeliveryTests::MakeState();
	UDataTable* Table = MakeDelayedMailTable();
	State->RegisterMailTable(Table);
	UMailApplication* App = NewObject<UMailApplication>();
	App->InitializeForTest(Table, Tag(TEXT("Computer.Dave")), State);
	int32 Changed = 0;
	App->OnInboxChangedNative.AddLambda([&Changed]() { ++Changed; });

	State->AddTag(Tag(TEXT("Incident.Debug.TestMail")));
	TestEqual(TEXT("Immediate mail broadcasts once"), Changed, 1);
	State->TickDeliveries(2.f);
	TestEqual(TEXT("Delayed delivery broadcasts"), Changed, 2);
	TestTrue(TEXT("Soon in inbox"), Ids(App->GetInbox()).Contains(FName(TEXT("Soon"))));
	TestEqual(TEXT("Unread count includes delivered mail"), App->GetUnreadCount(), 3);
	return true;
}

#endif
