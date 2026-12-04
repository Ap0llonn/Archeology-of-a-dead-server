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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOSNoPasswordTest, "ArchDeadServer.OS.NoPassword",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FOSNoPasswordTest::RunTest(const FString& Parameters)
{
	UOperatingSystemComponent* Locked = NewObject<UOperatingSystemComponent>();
	Locked->LoginPassword = TEXT("Sam123");
	Locked->StartOS();
	TestEqual(TEXT("A password station starts locked"), Locked->GetSessionState(), EComputerSessionState::Locked);
	TestFalse(TEXT("Empty password is refused"), Locked->TryLogin(TEXT("")));

	UOperatingSystemComponent* Open = NewObject<UOperatingSystemComponent>();
	Open->bNoPassword = true;
	Open->StartOS();
	TestEqual(TEXT("No Password starts signed in"), Open->GetSessionState(), EComputerSessionState::SignedIn);
	Open->LogOut();
	TestEqual(TEXT("Logging out keeps it signed in"), Open->GetSessionState(), EComputerSessionState::SignedIn);
	Open->ShutdownOS();
	TestEqual(TEXT("Shutdown still turns it off"), Open->GetSessionState(), EComputerSessionState::Off);
	return true;
}

#endif
