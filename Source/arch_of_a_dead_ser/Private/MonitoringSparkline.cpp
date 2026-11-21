#include "MonitoringSparkline.h"

#include "Rendering/DrawElements.h"
#include "Widgets/SLeafWidget.h"

namespace MonitoringSparkline
{
	FSparklinePaths ComputePaths(const TArray<float>& Samples, int32 Capacity, FVector2D Size, float MinRange)
	{
		FSparklinePaths Paths;
		const int32 N = Samples.Num();
		if (N == 0 || Capacity < 1)
		{
			return Paths;
		}

		float Min = TNumericLimits<float>::Max();
		float Max = TNumericLimits<float>::Lowest();
		for (const float V : Samples)
		{
			if (FMath::IsFinite(V))
			{
				Min = FMath::Min(Min, V);
				Max = FMath::Max(Max, V);
			}
		}
		if (Min > Max)
		{
			return Paths;
		}
		Max = FMath::Max(Max, Min + FMath::Max(MinRange, KINDA_SMALL_NUMBER));
		const float Range = Max - Min;

		const double Denominator = FMath::Max(Capacity - 1, 1);
		// 1.5 px vertical padding so a line at the min or max is not half-clipped; shrinks for tiny heights.
		const double Pad = FMath::Min(1.5, FMath::Max(Size.Y, 0.0) * 0.25);
		const double DrawHeight = FMath::Max(Size.Y - 2.0 * Pad, 0.0);
		auto PointAt = [&](int32 Index, float Value)
		{
			const double X = Size.X * double(Capacity - N + Index) / Denominator;
			const double Y = Pad + DrawHeight * (1.0 - double(Value - Min) / Range);
			return FVector2D(X, Y);
		};

		bool bInRun = false;
		int32 LastValid = INDEX_NONE;
		for (int32 i = 0; i < N; ++i)
		{
			if (FMath::IsFinite(Samples[i]))
			{
				if (!bInRun)
				{
					Paths.Solid.AddDefaulted();
					bInRun = true;
				}
				Paths.Solid.Last().Add(PointAt(i, Samples[i]));
				LastValid = i;
			}
			else
			{
				bInRun = false;
				if (LastValid == INDEX_NONE)
				{
					continue;
				}
				// Extend the dashed segment over the whole NaN run.
				int32 End = i;
				while (End + 1 < N && !FMath::IsFinite(Samples[End + 1]))
				{
					++End;
				}
				const FVector2D Start = PointAt(LastValid, Samples[LastValid]);
				const FVector2D Finish = PointAt(End, Samples[LastValid]);
				Paths.Dashed.Add({Start, Finish});
				i = End;
			}
		}
		return Paths;
	}
}

class SMonitoringSparkline : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SMonitoringSparkline) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs) {}

	void Set(const TArray<float>& InSamples, int32 InCapacity, float InMinRange, const FLinearColor& InColor)
	{
		Samples = InSamples;
		Capacity = InCapacity;
		MinRange = InMinRange;
		Color = InColor;
		Invalidate(EInvalidateWidgetReason::Paint);
	}

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
	{
		const FVector2D Size = AllottedGeometry.GetLocalSize();
		const MonitoringSparkline::FSparklinePaths Paths = MonitoringSparkline::ComputePaths(Samples, Capacity, Size, MinRange);
		const ESlateDrawEffect Effect = bParentEnabled ? ESlateDrawEffect::None : ESlateDrawEffect::DisabledEffect;
		const FLinearColor Muted(0.42f, 0.50f, 0.56f, 1.f);

		for (const TArray<FVector2D>& Run : Paths.Solid)
		{
			if (Run.Num() >= 2)
			{
				FSlateDrawElement::MakeLines(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), Run, Effect, Color * InWidgetStyle.GetColorAndOpacityTint(), true, 1.5f);
			}
		}
		for (const TArray<FVector2D>& Segment : Paths.Dashed)
		{
			// 3 px on, 3 px off.
			const FVector2D From = Segment[0];
			const FVector2D To = Segment[1];
			const double Length = FVector2D::Distance(From, To);
			if (Length <= 0.0)
			{
				continue;
			}
			const FVector2D Dir = (To - From) / Length;
			for (double D = 0.0; D < Length; D += 6.0)
			{
				const TArray<FVector2D> Dash = {From + Dir * D, From + Dir * FMath::Min(D + 3.0, Length)};
				FSlateDrawElement::MakeLines(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), Dash, Effect, Muted * InWidgetStyle.GetColorAndOpacityTint(), true, 1.f);
			}
		}
		return LayerId;
	}

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(100.0, 24.0); }

private:
	TArray<float> Samples;
	int32 Capacity = 600;
	float MinRange = 5.f;
	FLinearColor Color = FLinearColor::White;
};

UMonitoringSparkline::UMonitoringSparkline()
{
}

void UMonitoringSparkline::SetSamples(const TArray<float>& InSamples)
{
	Samples = InSamples;
	SynchronizeProperties();
}

void UMonitoringSparkline::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	SlateSparkline.Reset();
}

TSharedRef<SWidget> UMonitoringSparkline::RebuildWidget()
{
	SlateSparkline = SNew(SMonitoringSparkline);
	SlateSparkline->Set(Samples, Capacity, MinRange, LineColor);
	return SlateSparkline.ToSharedRef();
}

void UMonitoringSparkline::SynchronizeProperties()
{
	Super::SynchronizeProperties();
	if (SlateSparkline.IsValid())
	{
		SlateSparkline->Set(Samples, Capacity, MinRange, LineColor);
	}
}
