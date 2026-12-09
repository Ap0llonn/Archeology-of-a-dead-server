#include "SLoadingScreen.h"

#include "Brushes/SlateColorBrush.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "LoadingScreen"

namespace LoadingScreenLook
{
	constexpr int32 NumLights = 24;
	/** Never comes on. */
	constexpr int32 DeadLight = 17;
	/** Faulty. */
	constexpr int32 AmberLight = 9;

	const FColor Dim(0x9a, 0xa3, 0xad);
	const FColor Bright(0xf2, 0xf4, 0xf6);
	const FColor Amber(0xff, 0x9a, 0x3c);
	const FColor Green(0x7f, 0xd6, 0xa8);
	const FColor Off(0x1c, 0x20, 0x24);

	FLinearColor Linear(const FColor& Color) { return FLinearColor::FromSRGBColor(Color); }

	const FSlateBrush* Fill()
	{
		static const FSlateColorBrush Brush(FLinearColor::White);
		return &Brush;
	}

	struct FLine
	{
		/** Progress it appears at. */
		float At;
		bool bWarning;
		FText Text;
	};

	TArray<FLine> Lines(bool bMenu)
	{
		if (bMenu)
		{
			return {
				{ 0.f, false, LOCTEXT("MenuPower", "Server room power") },
				{ 0.35f, false, LOCTEXT("MenuCooling", "Cooling") },
				{ 0.7f, true, LOCTEXT("MenuOperator", "No operator logged in") },
			};
		}
		return {
			{ 0.f, false, LOCTEXT("Power", "Building power") },
			{ 0.25f, true, LOCTEXT("Lights", "Ceiling lights: 2 not responding") },
			{ 0.5f, false, LOCTEXT("Badges", "Badge readers") },
			{ 0.75f, true, LOCTEXT("Staff", "Staff on site: 1") },
		};
	}
}

void SLoadingScreen::Construct(const FArguments& Args)
{
	using namespace LoadingScreenLook;

	auto Font = [](int32 Size, int32 Spacing)
	{
		FSlateFontInfo Info = FCoreStyle::GetDefaultFontStyle("Mono", Size);
		Info.LetterSpacing = Spacing;
		return Info;
	};

	TSharedRef<SVerticalBox> Log = SNew(SVerticalBox);
	for (const FLine& Line : Lines(Args._bMenu))
	{
		const FLinearColor TagColor = Linear(Line.bWarning ? Amber : Green);
		Log->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)
		[
			SNew(SHorizontalBox)
			.Visibility_Lambda([this, At = Line.At] { return Progress >= At ? EVisibility::HitTestInvisible : EVisibility::Hidden; })
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 18.f, 0.f)
			[
				SNew(SBox).WidthOverride(80.f)
				[
					SNew(STextBlock).Font(Font(18, 20)).ColorAndOpacity(TagColor)
					.Text(Line.bWarning ? LOCTEXT("Warn", "warn") : LOCTEXT("Ok", "ok"))
				]
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(STextBlock).Font(Font(18, 20)).ColorAndOpacity(Linear(Dim)).Text(Line.Text)
			]
		];
	}

	TSharedRef<SHorizontalBox> Lights = SNew(SHorizontalBox);
	for (int32 Index = 0; Index < NumLights; ++Index)
	{
		Lights->AddSlot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)
		[
			SNew(SBox).WidthOverride(20.f).HeightOverride(11.f)
			[
				SNew(SImage).Image(Fill())
				.ColorAndOpacity_Lambda([this, Index]() -> FSlateColor
				{
					// The first is always on: the screen stands still while the map itself loads.
					const bool bOn = Index != DeadLight && Index <= Progress * (NumLights - 1);
					const bool bAmberDip = Index == AmberLight && FMath::Frac(FPlatformTime::Seconds() * 1.3) < 0.3;
					return Linear(!bOn || bAmberDip ? Off : Index == AmberLight ? Amber : Green);
				})
			]
		];
	}

	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(Fill())
		.BorderBackgroundColor(FLinearColor::Black)
		.Cursor(EMouseCursor::None)
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(96.f, 0.f, 0.f, 88.f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 28.f)
			[
				Log
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 18.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(STextBlock).Font(Font(32, 60)).ColorAndOpacity(Linear(Bright))
					.Text(LOCTEXT("Loading", "Loading"))
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10.f, 0.f, 0.f, 0.f)
				[
					SNew(SBox).WidthOverride(18.f).HeightOverride(34.f)
					[
						SNew(SImage).Image(Fill())
						.ColorAndOpacity_Lambda([]() -> FSlateColor
						{
							return FMath::Frac(FPlatformTime::Seconds()) < 0.55 ? Linear(Bright) : FLinearColor::Transparent;
						})
					]
				]
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				Lights
			]
		]
	];
}

void SLoadingScreen::SetProgress(float NewProgress)
{
	Progress = FMath::Max(Progress, NewProgress);
}

#undef LOCTEXT_NAMESPACE
