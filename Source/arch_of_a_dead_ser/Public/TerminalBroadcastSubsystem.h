#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/WorldSubsystem.h"
#include "TerminalBroadcastSubsystem.generated.h"

/** A message pushed to every terminal connected to Host, like a Unix wall message. */
USTRUCT(BlueprintType)
struct FTerminalBroadcast
{
	GENERATED_BODY()

	/** Host the message comes from, e.g. legacy01. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terminal")
	FName Host;

	/** Process or user that sends it, e.g. patch-agent. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terminal")
	FString Sender;

	/** One or more lines separated by \n. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terminal", meta = (MultiLine = true))
	FString Message;
};

/** A broadcast sent once, when the shift clock reaches MinuteOfDay. */
USTRUCT(BlueprintType)
struct FScheduledTerminalBroadcast
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terminal")
	FTerminalBroadcast Broadcast;

	/** Minutes since midnight, e.g. 585 for 09:45. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terminal")
	int32 MinuteOfDay = 0;

	/** When valid, the broadcast is sent only if this tag has been reached by then. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terminal")
	FGameplayTag RequiredTag;

	/** When valid, reached as the broadcast is sent. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terminal")
	FGameplayTag TagOnSend;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTerminalBroadcastSent, const FTerminalBroadcast&, Broadcast);
DECLARE_MULTICAST_DELEGATE_OneParam(FTerminalBroadcastSentNative, const FTerminalBroadcast&);

/**
 * Pushes output to terminals that didn't ask for it. The incident logic sends broadcasts
 * directly or schedules them against the shift clock; terminals connected to the host show them.
 */
UCLASS()
class ARCH_OF_A_DEAD_SER_API UTerminalBroadcastSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UTerminalBroadcastSubsystem* Get(const UObject* WorldContextObject);

	UFUNCTION(BlueprintCallable, Category = "Terminal")
	void Broadcast(const FTerminalBroadcast& InBroadcast);

	/** Send after a real-time delay, e.g. the patch agent reverting a cancel 5 s later. */
	UFUNCTION(BlueprintCallable, Category = "Terminal")
	void BroadcastAfterDelay(const FTerminalBroadcast& InBroadcast, float DelaySeconds);

	/** Queue a broadcast for a clock minute. A minute already passed is not sent. */
	UFUNCTION(BlueprintCallable, Category = "Terminal")
	void Schedule(const FScheduledTerminalBroadcast& Scheduled);

	UFUNCTION(BlueprintCallable, Category = "Terminal")
	void ClearSchedule() { Pending.Reset(); }

	UFUNCTION(BlueprintPure, Category = "Terminal")
	int32 GetScheduledCount() const { return Pending.Num(); }

	/** Sends every scheduled broadcast due by MinuteOfDay. Bound to the shift clock; tests call it directly. */
	void HandleMinute(int32 MinuteOfDay);

	UPROPERTY(BlueprintAssignable, Category = "Terminal")
	FTerminalBroadcastSent OnBroadcast;

	FTerminalBroadcastSentNative OnBroadcastNative;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	UPROPERTY()
	TArray<FScheduledTerminalBroadcast> Pending;

	FDelegateHandle MinuteHandle;
	int32 LastMinute = INDEX_NONE;
};
