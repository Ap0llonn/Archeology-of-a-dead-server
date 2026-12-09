#include "WindowManager.h"

#include "Blueprint/UserWidget.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "TestWindowWidgets.h"
#include "WindowFrameWidget.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace WindowTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWindowClampTest, "ArchDeadServer.Windows.ClampKeepsTitleBarInside", WindowTests::Flags)
bool FWindowClampTest::RunTest(const FString& Parameters)
{
	const FVector2D Layer(1000, 600);
	const FVector2D Frame(400, 300);
	TestEqual(TEXT("Clamped to top-left"), WindowLayout::ClampFramePosition({-50, -20}, Frame, Layer, 32), FVector2D(0, 0));
	TestEqual(TEXT("Clamped so title bar stays inside"), WindowLayout::ClampFramePosition({900, 700}, Frame, Layer, 32), FVector2D(600, 568));
	TestEqual(TEXT("Inside position unchanged"), WindowLayout::ClampFramePosition({300, 200}, Frame, Layer, 32), FVector2D(300, 200));
	TestEqual(TEXT("Frame wider than layer pins x to 0"), WindowLayout::ClampFramePosition({100, 0}, {1200, 300}, Layer, 32).X, 0.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWindowHostSwapTest, "ArchDeadServer.Windows.HostSwapKeepsFrames", WindowTests::Flags)
bool FWindowHostSwapTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	UTestAppWidget* AppWidget = CreateWidget<UTestAppWidget>(World, UTestAppWidget::StaticClass());
	UTestAppWidget* Screen = CreateWidget<UTestAppWidget>(World, UTestAppWidget::StaticClass());
	UCanvasPanel* HostA = NewObject<UCanvasPanel>(Screen);
	UCanvasPanel* HostB = NewObject<UCanvasPanel>(Screen);

	UWindowManager* Manager = NewObject<UWindowManager>();
	Manager->FrameClass = UTestWindowFrame::StaticClass();
	TestFalse(TEXT("No host: AddWindow fails"),
		Manager->AddWindow(TEXT("Mail"), FText::FromString(TEXT("Mail")), AppWidget, {820, 520}, false));

	Manager->SetHost(HostA);
	TestTrue(TEXT("AddWindow with host"),
		Manager->AddWindow(TEXT("Mail"), FText::FromString(TEXT("Mail")), AppWidget, {820, 520}, false));
	TestEqual(TEXT("Host A holds the frame"), HostA->GetChildrenCount(), 1);
	UCanvasPanelSlot* SlotA = Cast<UCanvasPanelSlot>(Manager->FindFrame(TEXT("Mail"))->Slot);
	SlotA->SetPosition({37, 11});

	Manager->SetHost(nullptr);
	TestEqual(TEXT("Host A emptied"), HostA->GetChildrenCount(), 0);
	TestTrue(TEXT("Window still known"), Manager->FindWindow(TEXT("Mail")) == AppWidget);

	Manager->SetHost(HostB);
	TestEqual(TEXT("Host B holds exactly one frame"), HostB->GetChildrenCount(), 1);
	UCanvasPanelSlot* SlotB = Cast<UCanvasPanelSlot>(Manager->FindFrame(TEXT("Mail"))->Slot);
	TestTrue(TEXT("Frame slot in host B"), SlotB && SlotB->Parent == HostB);
	TestEqual(TEXT("Position preserved"), SlotB ? SlotB->GetPosition() : FVector2D::ZeroVector, FVector2D(37, 11));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWindowCaptureLostEndsDragTest, "ArchDeadServer.Windows.CaptureLostEndsDrag", WindowTests::Flags)
bool FWindowCaptureLostEndsDragTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	UTestWindowFrame* Frame = CreateWidget<UTestWindowFrame>(World, UTestWindowFrame::StaticClass());
	Frame->StartDragForTest();
	Frame->LoseCaptureForTest();
	TestFalse(TEXT("Losing mouse capture ends the drag"), Frame->IsDraggingForTest());
	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWindowMinimizeTest, "ArchDeadServer.Windows.MinimizeHidesAndSendsBack", WindowTests::Flags)
bool FWindowMinimizeTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	UTestAppWidget* MailWidget = CreateWidget<UTestAppWidget>(World, UTestAppWidget::StaticClass());
	UTestAppWidget* WikiWidget = CreateWidget<UTestAppWidget>(World, UTestAppWidget::StaticClass());
	UTestAppWidget* Screen = CreateWidget<UTestAppWidget>(World, UTestAppWidget::StaticClass());
	UCanvasPanel* Host = NewObject<UCanvasPanel>(Screen);

	UWindowManager* Manager = NewObject<UWindowManager>();
	Manager->FrameClass = UTestWindowFrame::StaticClass();
	Manager->SetHost(Host);
	Manager->AddWindow(TEXT("Mail"), FText::FromString(TEXT("Mail")), MailWidget, {820, 520}, false);
	Manager->AddWindow(TEXT("Wiki"), FText::FromString(TEXT("Wiki")), WikiWidget, {820, 520}, false);
	TestEqual(TEXT("Wiki is in front"), Manager->GetFrontVisibleWindowId(), FName(TEXT("Wiki")));

	Manager->MinimizeWindow(TEXT("Wiki"));
	TestTrue(TEXT("Wiki minimized"), Manager->IsMinimized(TEXT("Wiki")));
	TestEqual(TEXT("Frame collapsed"), Manager->FindFrame(TEXT("Wiki"))->GetVisibility(), ESlateVisibility::Collapsed);
	TestEqual(TEXT("Mail is now the front visible window"), Manager->GetFrontVisibleWindowId(), FName(TEXT("Mail")));
	TestTrue(TEXT("Window still known"), Manager->FindWindow(TEXT("Wiki")) == WikiWidget);

	Manager->MinimizeWindow(TEXT("Mail"));
	TestTrue(TEXT("Nothing visible left"), Manager->GetFrontVisibleWindowId().IsNone());

	Manager->CloseWindow(TEXT("Wiki"));
	Manager->CloseWindow(TEXT("Mail"));
	TestFalse(TEXT("Closing clears minimized state"), Manager->IsMinimized(TEXT("Wiki")));
	return true;
}

#endif
