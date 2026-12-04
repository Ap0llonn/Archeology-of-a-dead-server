#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "ContentAvailability.h"
#include "GameplayTagContainer.h"
#include "MailTypes.generated.h"

/** One email in DT_Mails. The row name is the MailId. */
USTRUCT(BlueprintType)
struct ARCH_OF_A_DEAD_SER_API FMailEntry : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mail")
	FText Sender;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mail")
	FText Subject;

	/** Display only; inbox order comes from SortOrder. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mail")
	FText Date;

	/** Higher is newer and listed first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mail")
	int32 SortOrder = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mail", meta = (MultiLine = true))
	FText Body;

	/** Which inboxes show this mail (ListedComputers; empty list = draft) and when it arrives. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mail")
	FContentAvailability Availability;

	/** Seconds after Availability's ArrivalTag is reached before this mail arrives. Ignored without an ArrivalTag. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mail", meta = (ClampMin = "0", Units = "s"))
	float ArrivalDelay = 0.f;

	/** True when this mail waits for a scheduled delivery after its arrival tag. */
	bool IsDelayed() const { return ArrivalDelay > 0.f && Availability.ArrivalTag.IsValid(); }
};

USTRUCT(BlueprintType)
struct ARCH_OF_A_DEAD_SER_API FMailListItem
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Mail")
	FName MailId;

	UPROPERTY(BlueprintReadOnly, Category = "Mail")
	FText Sender;

	UPROPERTY(BlueprintReadOnly, Category = "Mail")
	FText Subject;

	UPROPERTY(BlueprintReadOnly, Category = "Mail")
	FText Date;

	UPROPERTY(BlueprintReadOnly, Category = "Mail")
	bool bRead = false;
};
