#pragma once

#include "CoreMinimal.h"
#include "Components/Widget.h"
#include "MonitoringSparkline.generated.h"

namespace MonitoringSparkline
{
	struct FSparklinePaths
	{
		/** Runs of consecutive valid samples. */
		TArray<TArray<FVector2D>> Solid;
		/** Two-point segments bridging runs of missing samples, at the last valid height. */
		TArray<TArray<FVector2D>> Dashed;
	};

	/** Samples are oldest first and right-aligned in Capacity slots; NaN = no data. Y is inverted (higher is up). */
	ARCH_OF_A_DEAD_SER_API FSparklinePaths ComputePaths(const TArray<float>& Samples, int32 Capacity, FVector2D Size, float MinRange);
}

/** A small line chart of one metric's history. Gaps in the data are drawn dashed. */
UCLASS()
class ARCH_OF_A_DEAD_SER_API UMonitoringSparkline : public UWidget
{
	GENERATED_BODY()

public:
	UMonitoringSparkline();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Monitoring")
	FLinearColor LineColor = FLinearColor(0.24f, 0.81f, 0.56f, 1.f);

	/** The y axis spans at least this many units, so flat data stays flat. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Monitoring")
	float MinRange = 5.f;

	/** Number of sample slots across the width. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Monitoring")
	int32 Capacity = 600;

	UFUNCTION(BlueprintCallable, Category = "Monitoring")
	void SetSamples(const TArray<float>& InSamples);

	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void SynchronizeProperties() override;

private:
	TArray<float> Samples;
	TSharedPtr<class SMonitoringSparkline> SlateSparkline;
};
