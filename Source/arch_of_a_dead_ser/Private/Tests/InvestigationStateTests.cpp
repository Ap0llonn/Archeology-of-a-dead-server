#include "InvestigationStateSubsystem.h"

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInvestigationMarkMailReadTest, "ArchDeadServer.Investigation.MarkMailRead", InvestigationTests::Flags)
bool FInvestigationMarkMailReadTest::RunTest(const FString& Parameters)
{
	using namespace InvestigationTests;
	UInvestigationStateSubsystem* State = InvestigationTests::MakeState();
	int32 Fired = 0;
	State->OnMailReadNative.AddLambda([&Fired](FGameplayTag, FName) { ++Fired; });

	const FGameplayTag Dave = Tag(TEXT("Computer.Dave"));
	TestFalse(TEXT("Unread at start"), State->IsMailRead(Dave, TEXT("StrangeNoises")));
	TestTrue(TEXT("First read returns true"), State->MarkMailRead(Dave, TEXT("StrangeNoises")));
	TestTrue(TEXT("Read afterwards"), State->IsMailRead(Dave, TEXT("StrangeNoises")));
	TestFalse(TEXT("Second read returns false"), State->MarkMailRead(Dave, TEXT("StrangeNoises")));
	TestEqual(TEXT("OnMailRead fired once"), Fired, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInvestigationReadStatePerComputerTest, "ArchDeadServer.Investigation.ReadStateIsPerComputer", InvestigationTests::Flags)
bool FInvestigationReadStatePerComputerTest::RunTest(const FString& Parameters)
{
	using namespace InvestigationTests;
	UInvestigationStateSubsystem* State = InvestigationTests::MakeState();
	int32 Fired = 0;
	State->OnMailReadNative.AddLambda([&Fired](FGameplayTag, FName) { ++Fired; });

	const FGameplayTag Dave = Tag(TEXT("Computer.Dave"));
	const FGameplayTag Other = Tag(TEXT("Computer.Test.Other"));
	State->MarkMailRead(Dave, TEXT("MissingPersonnel"));
	TestFalse(TEXT("Other computer still unread"), State->IsMailRead(Other, TEXT("MissingPersonnel")));
	TestTrue(TEXT("First read on other computer"), State->MarkMailRead(Other, TEXT("MissingPersonnel")));
	TestEqual(TEXT("OnMailRead fired once per computer"), Fired, 2);
	return true;
}

#endif
