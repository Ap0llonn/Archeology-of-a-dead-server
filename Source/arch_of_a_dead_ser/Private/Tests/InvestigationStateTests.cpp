#include "InvestigationStateSubsystem.h"

#include "ContentTypes.h"

#include "Engine/GameInstance.h"
#include "GameplayTagContainer.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace InvestigationTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	FGameplayTag Tag(const TCHAR* Name) { return FGameplayTag::RequestGameplayTag(FName(Name)); }

	UInvestigationStateSubsystem* MakeState()
	{
		return NewObject<UInvestigationStateSubsystem>(NewObject<UGameInstance>());
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInvestigationAddTagTest, "ArchDeadServer.Investigation.AddTag", InvestigationTests::Flags)
bool FInvestigationAddTagTest::RunTest(const FString& Parameters)
{
	using namespace InvestigationTests;
	UInvestigationStateSubsystem* State = InvestigationTests::MakeState();
	int32 Fired = 0;
	State->OnTagAddedNative.AddLambda([&Fired](FGameplayTag) { ++Fired; });

	const FGameplayTag TestMail = Tag(TEXT("Incident.Debug.TestMail"));
	TestTrue(TEXT("First add returns true"), State->AddTag(TestMail));
	TestTrue(TEXT("HasTag after add"), State->HasTag(TestMail));
	TestFalse(TEXT("Second add returns false"), State->AddTag(TestMail));
	TestEqual(TEXT("OnTagAdded fired once"), Fired, 1);
	TestFalse(TEXT("Invalid tag rejected"), State->AddTag(FGameplayTag()));
	TestEqual(TEXT("Invalid tag fires nothing"), Fired, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInvestigationResetTest, "ArchDeadServer.Investigation.Reset", InvestigationTests::Flags)
bool FInvestigationResetTest::RunTest(const FString& Parameters)
{
	using namespace InvestigationTests;
	UInvestigationStateSubsystem* State = InvestigationTests::MakeState();
	const FGameplayTag TestMail = Tag(TEXT("Incident.Debug.TestMail"));
	const FGameplayTag Dave = Tag(TEXT("Computer.Dave"));
	State->AddTag(TestMail);
	State->MarkContentRead(ContentTypes::Mail, TEXT("StrangeNoises"), Dave);
	State->DeliverMail(TEXT("StrangeNoises"));
	int32 Resets = 0;
	State->OnResetNative.AddLambda([&Resets]() { ++Resets; });

	State->ResetProgress();
	TestEqual(TEXT("Listeners told once"), Resets, 1);
	TestFalse(TEXT("No tags"), State->HasTag(TestMail));
	TestFalse(TEXT("Nothing read"), State->IsContentReadAnywhere(ContentTypes::Mail, TEXT("StrangeNoises")));
	TestFalse(TEXT("No mail delivered"), State->IsMailDelivered(TEXT("StrangeNoises")));
	TestTrue(TEXT("A tag can be reached again"), State->AddTag(TestMail));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInvestigationMarkContentReadTest, "ArchDeadServer.Investigation.MarkContentRead", InvestigationTests::Flags)
bool FInvestigationMarkContentReadTest::RunTest(const FString& Parameters)
{
	using namespace InvestigationTests;
	UInvestigationStateSubsystem* State = InvestigationTests::MakeState();
	int32 Fired = 0;
	State->OnContentReadNative.AddLambda([&Fired](FName, FName, FGameplayTag) { ++Fired; });

	const FGameplayTag Dave = Tag(TEXT("Computer.Dave"));
	TestFalse(TEXT("Unread at start"), State->IsContentRead(ContentTypes::Mail, TEXT("StrangeNoises"), Dave));
	TestTrue(TEXT("First read returns true"), State->MarkContentRead(ContentTypes::Mail, TEXT("StrangeNoises"), Dave));
	TestTrue(TEXT("Read afterwards"), State->IsContentRead(ContentTypes::Mail, TEXT("StrangeNoises"), Dave));
	TestFalse(TEXT("Second read returns false"), State->MarkContentRead(ContentTypes::Mail, TEXT("StrangeNoises"), Dave));
	TestEqual(TEXT("OnContentRead fired once"), Fired, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInvestigationReadStatePerComputerTest, "ArchDeadServer.Investigation.ReadStateIsPerComputer", InvestigationTests::Flags)
bool FInvestigationReadStatePerComputerTest::RunTest(const FString& Parameters)
{
	using namespace InvestigationTests;
	UInvestigationStateSubsystem* State = InvestigationTests::MakeState();
	int32 Fired = 0;
	State->OnContentReadNative.AddLambda([&Fired](FName, FName, FGameplayTag) { ++Fired; });

	const FGameplayTag Dave = Tag(TEXT("Computer.Dave"));
	const FGameplayTag Other = Tag(TEXT("Computer.Test.Other"));
	State->MarkContentRead(ContentTypes::Mail, TEXT("MissingPersonnel"), Dave);
	TestFalse(TEXT("Other computer still unread"), State->IsContentRead(ContentTypes::Mail, TEXT("MissingPersonnel"), Other));
	TestTrue(TEXT("First read on other computer"), State->MarkContentRead(ContentTypes::Mail, TEXT("MissingPersonnel"), Other));
	TestEqual(TEXT("OnContentRead fired once per computer"), Fired, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInvestigationGlobalTypedReadTest, "ArchDeadServer.Investigation.GlobalAndTypedReadState", InvestigationTests::Flags)
bool FInvestigationGlobalTypedReadTest::RunTest(const FString& Parameters)
{
	UInvestigationStateSubsystem* State = InvestigationTests::MakeState();
	int32 Fired = 0;
	FName LastType;
	State->OnContentReadNative.AddLambda([&](FName Type, FName, FGameplayTag) { ++Fired; LastType = Type; });

	TestTrue(TEXT("First global wiki read"), State->MarkContentRead(ContentTypes::Wiki, TEXT("Home"), FGameplayTag()));
	TestTrue(TEXT("Global wiki read recorded"), State->IsContentRead(ContentTypes::Wiki, TEXT("Home"), FGameplayTag()));
	TestFalse(TEXT("Types are independent"), State->IsContentRead(ContentTypes::Mail, TEXT("Home"), FGameplayTag()));
	TestEqual(TEXT("Event fired once"), Fired, 1);
	TestEqual(TEXT("Event carries the type"), LastType, ContentTypes::Wiki);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInvestigationReadAnywhereTest, "ArchDeadServer.Investigation.ContentReadAnywhere", InvestigationTests::Flags)
bool FInvestigationReadAnywhereTest::RunTest(const FString& Parameters)
{
	UInvestigationStateSubsystem* State = InvestigationTests::MakeState();
	State->MarkContentRead(ContentTypes::Mail, TEXT("M1"), InvestigationTests::Tag(TEXT("Computer.Dan")));
	TestTrue(TEXT("Per-computer read counts"), State->IsContentReadAnywhere(ContentTypes::Mail, TEXT("M1")));
	TestFalse(TEXT("Unread mail"), State->IsContentReadAnywhere(ContentTypes::Mail, TEXT("M2")));
	State->MarkContentRead(ContentTypes::Wiki, TEXT("W1"), FGameplayTag());
	TestTrue(TEXT("Global read counts"), State->IsContentReadAnywhere(ContentTypes::Wiki, TEXT("W1")));
	TestFalse(TEXT("Type matters"), State->IsContentReadAnywhere(ContentTypes::Mail, TEXT("W1")));
	return true;
}

#endif
