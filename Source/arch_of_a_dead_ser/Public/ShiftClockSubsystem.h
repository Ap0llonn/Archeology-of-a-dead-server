#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/WorldSubsystem.h"
#include "ShiftClockSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FShiftClockMinuteChanged, int32, MinuteOfDay);
DECLARE_MULTICAST_DELEGATE_OneParam(FShiftClockMinuteChangedNative, int32);

/**
 * In-world time of Amino's shift. Runs from StartMinuteOfDay at SecondsPerGameMinute real
 * seconds per in-world minute. Shown on the OS screen; drives scheduled terminal broadcasts.
 */
UCLASS()
class ARCH_OF_A_DEAD_SER_API UShiftClockSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UShiftClockSubsystem* Get(const UObject* WorldContextObject);

	/** Whole minutes since midnight, e.g. 600 for 10:00. */
	UFUNCTION(BlueprintPure, Category = "Shift Clock")
	int32 GetMinuteOfDay() const { return CurrentMinute; }

	/** Like GetMinuteOfDay, but with the part of the current minute already played. */
	UFUNCTION(BlueprintPure, Category = "Shift Clock")
	float GetPreciseMinuteOfDay() const { return CurrentMinute + FMath::Clamp(SecondsIntoMinute / SecondsPerGameMinute, 0.f, 1.f); }

	/** 24-hour "HH:MM". */
	UFUNCTION(BlueprintPure, Category = "Shift Clock")
	FText GetTimeText() const { return FormatMinuteOfDay(GetMinuteOfDay()); }

	UFUNCTION(BlueprintPure, Category = "Shift Clock")
	static FText FormatMinuteOfDay(int32 MinuteOfDay);

	/** Jump the clock. Every minute crossed going forward is announced. */
	UFUNCTION(BlueprintCallable, Category = "Shift Clock")
	void SetMinuteOfDay(int32 MinuteOfDay);

	UFUNCTION(BlueprintCallable, Category = "Shift Clock")
	void SetSecondsPerGameMinute(float Seconds);

	UFUNCTION(BlueprintPure, Category = "Shift Clock")
	float GetSecondsPerGameMinute() const { return SecondsPerGameMinute; }

	UFUNCTION(BlueprintCallable, Category = "Shift Clock")
	void SetPaused(bool bInPaused) { bPaused = bInPaused; }

	UFUNCTION(BlueprintPure, Category = "Shift Clock")
	bool IsPaused() const { return bPaused; }

	/**
	 * Stop the clock at MinuteOfDay until ReleaseTag is reached (Guided mode's safety hold).
	 * Does nothing when the tag is already reached. One hold at a time; a new one replaces it.
	 */
	UFUNCTION(BlueprintCallable, Category = "Shift Clock")
	void HoldAt(int32 MinuteOfDay, FGameplayTag ReleaseTag);

	UFUNCTION(BlueprintCallable, Category = "Shift Clock")
	void ClearHold();

	UFUNCTION(BlueprintPure, Category = "Shift Clock")
	bool HasHold() const { return HoldMinute != INDEX_NONE; }

	/** Move the clock forward by RealSeconds of play. Tick calls this; tests call it directly. */
	void Advance(float RealSeconds);

	UPROPERTY(BlueprintAssignable, Category = "Shift Clock")
	FShiftClockMinuteChanged OnMinuteChanged;

	FShiftClockMinuteChangedNative OnMinuteChangedNative;

	/** First-pass tuning from the timeline doc: 07:34 start, Guided pace. */
	static constexpr int32 DefaultStartMinuteOfDay = 7 * 60 + 34;
	static constexpr float DefaultSecondsPerGameMinute = 15.f;

	// UTickableWorldSubsystem
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	int32 CurrentMinute = DefaultStartMinuteOfDay;
	/** Real seconds played since the current minute began. */
	float SecondsIntoMinute = 0.f;
	float SecondsPerGameMinute = DefaultSecondsPerGameMinute;
	bool bPaused = false;
	int32 HoldMinute = INDEX_NONE;
	FGameplayTag HoldReleaseTag;
	FDelegateHandle TagAddedHandle;

	void MoveTo(int32 NewMinuteOfDay);
	void HandleTagAdded(FGameplayTag Tag);
};
