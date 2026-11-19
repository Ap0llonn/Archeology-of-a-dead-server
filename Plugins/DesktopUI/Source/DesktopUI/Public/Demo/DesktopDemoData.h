#pragma once
#include "CoreMinimal.h"
#include "DesktopDemoData.generated.h"

USTRUCT(BlueprintType)
struct DESKTOPUI_API FDesktopEmail
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, Category="Mail") FName Id;
    UPROPERTY(BlueprintReadOnly, Category="Mail") FText Sender;
    UPROPERTY(BlueprintReadOnly, Category="Mail") FText Subject;
    UPROPERTY(BlueprintReadOnly, Category="Mail") FText Body;
    UPROPERTY(BlueprintReadOnly, Category="Mail") bool bRead=false;
};
USTRUCT()
struct FDesktopComputerData
{
    GENERATED_BODY()
    UPROPERTY() TArray<FDesktopEmail> Emails;
    UPROPERTY() FText Notes;
};
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDesktopDataChanged,FName,ComputerId);

UCLASS(BlueprintType,Blueprintable)
class DESKTOPUI_API UDesktopDemoDataProvider : public UObject
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable,Category="Demo Data") TArray<FDesktopEmail> GetEmails(FName ComputerId);
    UFUNCTION(BlueprintCallable,Category="Demo Data") void MarkEmailRead(FName ComputerId,FName EmailId);
    UFUNCTION(BlueprintCallable,Category="Demo Data") FText GetNotes(FName ComputerId);
    UFUNCTION(BlueprintCallable,Category="Demo Data") void SetNotes(FName ComputerId,const FText& Text);
    UPROPERTY(BlueprintAssignable,Category="Demo Data") FDesktopDataChanged OnDataChanged;
private:
    FDesktopComputerData& EnsureComputer(FName Id);
    UPROPERTY() TMap<FName,FDesktopComputerData> Computers;
};
