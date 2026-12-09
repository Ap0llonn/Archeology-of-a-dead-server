#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

/** A console starting up, over a row of server lights that fills as the map gets ready. */
class SLoadingScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SLoadingScreen) {}
		/** Going to the main menu rather than the office. */
		SLATE_ARGUMENT(bool, bMenu)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);
	/** Never goes back down. */
	void SetProgress(float NewProgress);

private:
	/** 0 to 1. */
	float Progress = 0.f;
};
