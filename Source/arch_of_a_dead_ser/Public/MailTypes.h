#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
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

	/** Inboxes this mail appears in. Empty means a draft shown nowhere. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mail", meta = (Categories = "Computer"))
	FGameplayTagContainer ComputerIds;

	/** Empty: present from the start. Otherwise appears once this investigation tag is reached. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mail", meta = (Categories = "Incident"))
	FGameplayTag ArrivalTag;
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
