#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "LoadingScreenSubsystem.generated.h"

class FLoadingInputBlocker;
class SLoadingScreen;
class UStreamableRenderAsset;
struct FWorldContext;

/**
 * Covers every map load with a loading screen, and keeps it up until the new map's textures are at full
 * quality. The game is paused under it, so no shift time is lost.
 */
UCLASS()
class ARCH_OF_A_DEAD_SER_API ULoadingScreenSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Give up waiting and show the map after this long. */
	static constexpr float MaxWaitSeconds = 30.f;
	/** Time for bounced light to settle once everything is ready. */
	static constexpr float SettleSeconds = 1.3f;
	static constexpr float FadeSeconds = 0.6f;
	/** How long the map's textures are asked to stay at full quality. */
	static constexpr float ResidentSeconds = 120.f;

	UFUNCTION(BlueprintPure, Category = "Loading Screen")
	bool IsShowing() const { return Screen.IsValid(); }

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	enum class EPhase : uint8 { Hidden, Loading, Waiting, Fading };

	EPhase Phase = EPhase::Hidden;
	TSharedPtr<SLoadingScreen> Screen;
	TSharedPtr<FLoadingInputBlocker> InputBlocker;
	TArray<TWeakObjectPtr<UStreamableRenderAsset>> Textures;
	TWeakObjectPtr<UWorld> LoadedWorld;
	FTSTicker::FDelegateHandle TickHandle;
	double PhaseStart = 0.0;
	double ReadySince = 0.0;
	float ShownProgress = 0.f;
	bool bPausedGame = false;

	void HandlePreLoadMap(const FWorldContext& Context, const FString& MapName);
	void HandlePostLoadMap(UWorld* World);
	bool Tick(float DeltaTime);
	void RequestTextures(UWorld& World);
	/** 0 to 1. Only 1 means ready. */
	float GetProgress() const;
	void SetGamePaused(bool bPause);
	void Hide();
};
