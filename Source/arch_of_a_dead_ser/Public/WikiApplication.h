#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UApplicationBase.h"
#include "WikiTypes.h"
#include "WikiApplication.generated.h"

class UDataTable;
class UInvestigationStateSubsystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FWikiChanged);
DECLARE_MULTICAST_DELEGATE(FWikiChangedNative);

/** Internal wiki logic: page availability, navigation history and reading record. */
UCLASS(Blueprintable)
class ARCH_OF_A_DEAD_SER_API UWikiApplication : public UApplicationBase
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, Category = "Wiki")
	TSoftObjectPtr<UDataTable> WikiTable;

	UPROPERTY(EditDefaultsOnly, Category = "Wiki")
	FName HomePageId = TEXT("Home");

	/** Sidebar pages (Home excluded). */
	UFUNCTION(BlueprintPure, Category = "Wiki")
	TArray<FWikiPageListItem> GetPageList() const;

	UFUNCTION(BlueprintPure, Category = "Wiki")
	TArray<FWikiPageListItem> Search(const FString& Query) const;

	/** False when the current page is missing or not available: show the not-found view. */
	UFUNCTION(BlueprintPure, Category = "Wiki")
	bool GetCurrentPage(FWikiPage& OutPage) const;

	UFUNCTION(BlueprintPure, Category = "Wiki")
	FName GetCurrentPageId() const { return CurrentPageId; }

	UFUNCTION(BlueprintPure, Category = "Wiki")
	bool CanGoBack() const { return !BackStack.IsEmpty(); }

	UFUNCTION(BlueprintCallable, Category = "Wiki")
	void OpenPage(FName PageId);

	UFUNCTION(BlueprintCallable, Category = "Wiki")
	void GoBack();

	UFUNCTION(BlueprintCallable, Category = "Wiki")
	void GoHome();

	UPROPERTY(BlueprintAssignable, Category = "Wiki")
	FWikiChanged OnPageChanged;

	UPROPERTY(BlueprintAssignable, Category = "Wiki")
	FWikiChanged OnPageListChanged;

	FWikiChangedNative OnPageChangedNative;
	FWikiChangedNative OnPageListChangedNative;

	/** Test seam: run without an OS or world. Opens Home like Initialize. */
	void InitializeForTest(UDataTable* Table, FGameplayTag InComputerId, UInvestigationStateSubsystem* InState);

	static constexpr int32 MaxHistory = 50;

protected:
	virtual void Initialize_Implementation() override;
	virtual void OnClosing_Implementation() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UDataTable> LoadedTable;

	UPROPERTY(Transient)
	TObjectPtr<UInvestigationStateSubsystem> State;

	FGameplayTag ComputerId;
	FName CurrentPageId;
	bool bCurrentAvailable = false;
	TArray<FName> BackStack;
	TSet<FName> KnownPageIds;
	FDelegateHandle TagAddedHandle;

	void Bind(UDataTable* Table, FGameplayTag InComputerId, UInvestigationStateSubsystem* InState);
	void Unbind();
	void ShowPage(FName PageId);
	bool IsAvailable(FName PageId) const;
	TSet<FName> AvailablePageIds() const;
	const FGameplayTagContainer& ReachedTags() const;
	void HandleTagAdded(FGameplayTag Tag);
	void BroadcastPageChanged();
	void BroadcastListChanged();
};
