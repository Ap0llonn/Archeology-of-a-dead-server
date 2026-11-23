#include "OperatingSystemComponent.h"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOSEmailAddressTest, "ArchDeadServer.OS.EmailAddress",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FOSEmailAddressTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Single name"), UOperatingSystemComponent::MakeEmailAddress(TEXT("Dave")), FString(TEXT("dave@bcl.com")));
	TestEqual(TEXT("Full name joins with a dot"), UOperatingSystemComponent::MakeEmailAddress(TEXT("  Dave   Ingram ")), FString(TEXT("dave.ingram@bcl.com")));
	TestEqual(TEXT("No user, no address"), UOperatingSystemComponent::MakeEmailAddress(TEXT("   ")), FString());

	UOperatingSystemComponent* OS = NewObject<UOperatingSystemComponent>();
	OS->StationUserName = TEXT("Dave");
	TestEqual(TEXT("Component uses its station user"), OS->GetEmailAddress(), FString(TEXT("dave@bcl.com")));
	return true;
}

#endif
