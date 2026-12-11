#include "ObjectiveHudWidget.h"

#include "ObjectiveSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "ObjectiveHud"

namespace ObjectiveHud
{
	constexpr float PanelTextureSize = 48.f;
	constexpr float PanelSliceMargin = 16.f / PanelTextureSize; // keeps the 14px corner brackets intact
	constexpr float CheckSize = 14.f;

	FSlateBrush MakeBrush(UTexture2D* Texture, FVector2D Size, const FLinearColor& Tint = FLinearColor::White)
	{
		FSlateBrush Brush;
		Brush.SetResourceObject(Texture);
		Brush.ImageSize = Size;
		Brush.TintColor = Tint;
		return Brush;
	}
}

UObjectiveHudWidget::UObjectiveHudWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	static ConstructorHelpers::FObjectFinder<UTexture2D> Panel(TEXT("/Game/Ui/Hud/Textures/T_Hud_Objective_Panel"));
	static ConstructorHelpers::FObjectFinder<UTexture2D> CheckOpen(TEXT("/Game/Ui/Hud/Textures/T_Hud_Check_Open"));
	static ConstructorHelpers::FObjectFinder<UTexture2D> CheckDone(TEXT("/Game/Ui/Hud/Textures/T_Hud_Check_Done"));
	static ConstructorHelpers::FObjectFinder<UTexture2D> Bullet(TEXT("/Game/Ui/Hud/Textures/T_Hud_Bullet"));
	static ConstructorHelpers::FObjectFinder<UTexture2D> Line(TEXT("/Game/Ui/Hud/Textures/T_Hud_Line"));
	static ConstructorHelpers::FObjectFinder<UFont> Mono(TEXT("/Engine/EngineFonts/DroidSansMono"));
	PanelTexture = Panel.Object;
	CheckOpenTexture = CheckOpen.Object;
	CheckDoneTexture = CheckDone.Object;
	BulletTexture = Bullet.Object;
	LineTexture = Line.Object;
	Font = Mono.Object;
}

TSharedRef<SWidget> UObjectiveHudWidget::RebuildWidget()
{
	// The tree must exist before the base class turns it into Slate.
	BuildTree();
	return Super::RebuildWidget();
}

void UObjectiveHudWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildTree();

	if (UObjectiveSubsystem* Objectives = UObjectiveSubsystem::Get(this))
	{
		ObjectiveChangedHandle = Objectives->OnObjectiveChangedNative.AddUObject(this, &UObjectiveHudWidget::Refresh);
	}
	Refresh();
}

void UObjectiveHudWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	if (IsDesignTime())
	{
		// Sample content so the panel can be placed and styled in the designer.
		auto MakeTask = [](FName Id, const FText& Text, bool bCompleted)
		{
			FObjectiveTask Task;
			Task.Id = Id;
			Task.Text = Text;
			Task.bCompleted = bCompleted;
			return Task;
		};
		TArray<FObjectiveTask> Sample;
		Sample.Add(MakeTask(TEXT("Login"), LOCTEXT("SampleDone", "Log in to your workstation"), true));
		Sample.Add(MakeTask(TEXT("Mail"), LOCTEXT("SampleMail", "Read the welcome email"), false));
		Sample.Last().Hint = LOCTEXT("SampleHint", "Your desk has your name on it. Open Mail on its computer.");
		Sample.Add(MakeTask(TEXT("Wiki"), LOCTEXT("SampleWiki", "Open the internal wiki"), false));
		Populate(LOCTEXT("SampleTitle", "First shift"), Sample);
	}
}

void UObjectiveHudWidget::NativeDestruct()
{
	if (UObjectiveSubsystem* Objectives = UObjectiveSubsystem::Get(this))
	{
		Objectives->OnObjectiveChangedNative.Remove(ObjectiveChangedHandle);
	}
	ObjectiveChangedHandle.Reset();
	Super::NativeDestruct();
}

void UObjectiveHudWidget::Refresh()
{
	const UObjectiveSubsystem* Objectives = UObjectiveSubsystem::Get(this);
	if (!Objectives || !Objectives->HasObjective())
	{
		SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	Populate(Objectives->GetTitle(), Objectives->GetTasks());
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

FSlateFontInfo UObjectiveHudWidget::MakeFont(int32 Size, FName Typeface, int32 LetterSpacing) const
{
	FSlateFontInfo Info(Font, Size, Typeface);
	Info.LetterSpacing = LetterSpacing;
	return Info;
}

void UObjectiveHudWidget::BuildTree()
{
	if (!WidgetTree || WidgetTree->RootWidget)
	{
		return;
	}

	USizeBox* Root = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("ObjectiveRoot"));
	Root->SetWidthOverride(PanelWidth);
	WidgetTree->RootWidget = Root;

	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Panel"));
	FSlateBrush PanelBrush = ObjectiveHud::MakeBrush(PanelTexture, FVector2D(ObjectiveHud::PanelTextureSize));
	PanelBrush.DrawAs = ESlateBrushDrawType::Box;
	PanelBrush.Margin = FMargin(ObjectiveHud::PanelSliceMargin);
	Panel->SetBrush(PanelBrush);
	Panel->SetPadding(FMargin(18.f, 14.f, 18.f, 16.f));
	Root->AddChild(Panel);

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Column"));
	Panel->SetContent(Column);

	// Header: ■ OBJECTIVE ───────── 1/3
	UHorizontalBox* Header = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Header"));
	Column->AddChildToVerticalBox(Header);

	UImage* Bullet = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Bullet"));
	Bullet->SetBrush(ObjectiveHud::MakeBrush(BulletTexture, FVector2D(8.f)));
	Header->AddChildToHorizontalBox(Bullet)->SetVerticalAlignment(VAlign_Center);

	UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Label"));
	Label->SetText(LOCTEXT("Label", "OBJECTIVE"));
	Label->SetFont(MakeFont(9, NAME_None, 180));
	Label->SetColorAndOpacity(LabelColor);
	UHorizontalBoxSlot* LabelSlot = Header->AddChildToHorizontalBox(Label);
	LabelSlot->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
	LabelSlot->SetVerticalAlignment(VAlign_Center);

	UImage* Rule = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Rule"));
	Rule->SetBrush(ObjectiveHud::MakeBrush(LineTexture, FVector2D(1.f, 1.f), RuleColor));
	UHorizontalBoxSlot* RuleSlot = Header->AddChildToHorizontalBox(Rule);
	RuleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	RuleSlot->SetPadding(FMargin(8.f, 0.f));
	RuleSlot->SetVerticalAlignment(VAlign_Center);

	CountText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Count"));
	CountText->SetFont(MakeFont(9, NAME_None));
	CountText->SetColorAndOpacity(LabelColor);
	Header->AddChildToHorizontalBox(CountText)->SetVerticalAlignment(VAlign_Center);

	// Main objective title
	TitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Title"));
	TitleText->SetFont(MakeFont(14, NAME_None, 40));
	TitleText->SetColorAndOpacity(TitleColor);
	TitleText->SetAutoWrapText(true);
	Column->AddChildToVerticalBox(TitleText)->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));

	// Tasks
	TaskList = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Tasks"));
	Column->AddChildToVerticalBox(TaskList)->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
}

void UObjectiveHudWidget::Populate(const FText& Title, const TArray<FObjectiveTask>& Tasks)
{
	BuildTree();
	if (!TitleText || !TaskList || !CountText)
	{
		return;
	}

	TitleText->SetText(FText::FromString(Title.ToString().ToUpper()));

	// Only the next task to do shows its hint, and hardcore mode shows none.
	const UObjectiveSubsystem* Objectives = IsDesignTime() ? nullptr : UObjectiveSubsystem::Get(this);
	const bool bShowHints = !(Objectives && Objectives->IsHardcore());
	const int32 HintIndex = Tasks.IndexOfByPredicate([](const FObjectiveTask& T) { return !T.bCompleted; });

	int32 Completed = 0;
	TaskList->ClearChildren();
	for (int32 Index = 0; Index < Tasks.Num(); ++Index)
	{
		const FObjectiveTask& Task = Tasks[Index];
		Completed += Task.bCompleted ? 1 : 0;

		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UVerticalBoxSlot* RowSlot = TaskList->AddChildToVerticalBox(Row);
		RowSlot->SetPadding(FMargin(0.f, Index == 0 ? 0.f : 8.f, 0.f, 0.f));

		UImage* Check = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Check->SetBrush(ObjectiveHud::MakeBrush(Task.bCompleted ? CheckDoneTexture : CheckOpenTexture,
			FVector2D(ObjectiveHud::CheckSize)));
		UHorizontalBoxSlot* CheckSlot = Row->AddChildToHorizontalBox(Check);
		CheckSlot->SetVerticalAlignment(VAlign_Top);
		CheckSlot->SetPadding(FMargin(0.f, 2.f, 0.f, 0.f));

		UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Text->SetText(Task.Text);
		Text->SetFont(MakeFont(10, NAME_None));
		Text->SetAutoWrapText(true);
		Text->SetColorAndOpacity(Task.bCompleted ? DoneColor : TaskColor);
		if (Task.bCompleted)
		{
			Text->SetStrikeBrush(ObjectiveHud::MakeBrush(LineTexture, FVector2D(1.f, 1.f), DoneColor));
		}
		UVerticalBox* TextColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		TextColumn->AddChildToVerticalBox(Text);
		if (bShowHints && Index == HintIndex && !Task.Hint.IsEmpty())
		{
			UTextBlock* Hint = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			Hint->SetText(FText::Format(LOCTEXT("Hint", "> {0}"), Task.Hint));
			Hint->SetFont(MakeFont(9, NAME_None));
			Hint->SetAutoWrapText(true);
			Hint->SetColorAndOpacity(HintColor);
			TextColumn->AddChildToVerticalBox(Hint)->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
		}
		UHorizontalBoxSlot* TextSlot = Row->AddChildToHorizontalBox(TextColumn);
		TextSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		TextSlot->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
	}

	CountText->SetText(FText::Format(LOCTEXT("Count", "{0}/{1}"), Completed, Tasks.Num()));
}

#undef LOCTEXT_NAMESPACE
