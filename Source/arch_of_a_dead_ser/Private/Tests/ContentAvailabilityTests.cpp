#include "ContentAvailability.h"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace ContentAvailabilityTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	FGameplayTag Tag(const TCHAR* Name) { return FGameplayTag::RequestGameplayTag(FName(Name)); }

	FContentAvailability Listed(std::initializer_list<const TCHAR*> Computers)
	{
		FContentAvailability Rule;
		Rule.Scope = EContentScope::ListedComputers;
		for (const TCHAR* Computer : Computers)
		{
			Rule.ComputerIds.AddTag(Tag(Computer));
		}
		return Rule;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FContentAvailabilityListedTest, "ArchDeadServer.Content.AvailabilityListedComputers", ContentAvailabilityTests::Flags)
bool FContentAvailabilityListedTest::RunTest(const FString& Parameters)
{
	using namespace ContentAvailabilityTests;
	const FGameplayTagContainer NoTags;
	const FContentAvailability DaveOnly = Listed({TEXT("Computer.Dave")});
	TestTrue(TEXT("Listed computer sees it"), DaveOnly.IsAvailable(Tag(TEXT("Computer.Dave")), NoTags));
	TestFalse(TEXT("Other computer doesn't"), DaveOnly.IsAvailable(Tag(TEXT("Computer.Test.Other")), NoTags));
	TestFalse(TEXT("Empty list is a draft"), Listed({}).IsAvailable(Tag(TEXT("Computer.Dave")), NoTags));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FContentAvailabilityAllWithoutIdTest, "ArchDeadServer.Content.AvailabilityAllComputersWithoutId", ContentAvailabilityTests::Flags)
bool FContentAvailabilityAllWithoutIdTest::RunTest(const FString& Parameters)
{
	using namespace ContentAvailabilityTests;
	const FGameplayTagContainer NoTags;
	FContentAvailability Everyone;
	Everyone.Scope = EContentScope::AllComputers;
	TestTrue(TEXT("All computers: no id still sees it"), Everyone.IsAvailable(FGameplayTag(), NoTags));
	TestTrue(TEXT("All computers: any id sees it"), Everyone.IsAvailable(Tag(TEXT("Computer.Test.Other")), NoTags));
	TestFalse(TEXT("Listed: no id never sees it"), Listed({TEXT("Computer.Dave")}).IsAvailable(FGameplayTag(), NoTags));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FContentAvailabilityArrivalTest, "ArchDeadServer.Content.AvailabilityArrivalGate", ContentAvailabilityTests::Flags)
bool FContentAvailabilityArrivalTest::RunTest(const FString& Parameters)
{
	using namespace ContentAvailabilityTests;
	FContentAvailability Later;
	Later.Scope = EContentScope::AllComputers;
	Later.ArrivalTag = Tag(TEXT("Incident.Debug.TestWiki"));
	TestFalse(TEXT("Hidden before arrival"), Later.IsAvailable(FGameplayTag(), FGameplayTagContainer()));
	FGameplayTagContainer Reached;
	Reached.AddTag(Tag(TEXT("Incident.Debug.TestWiki")));
	TestTrue(TEXT("Visible after arrival"), Later.IsAvailable(FGameplayTag(), Reached));
	return true;
}

#endif
