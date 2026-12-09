#include "LoadingScreenSubsystem.h"

#include "Components/PrimitiveComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture.h"
#include "Engine/World.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "PipelineStateCache.h"
#include "SLoadingScreen.h"
#include "UObject/UObjectIterator.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogLoadingScreen, Log, All);

namespace LoadingScreen
{
	/** Above every other widget, the Game Over screen included. */
	constexpr int32 ZOrder = 10000;
}

/** Keeps keys and clicks from reaching the menu or game under the screen. */
class FLoadingInputBlocker : public IInputProcessor
{
	// In the editor this would also block the editor's own windows.
	bool Blocks() const { return !GIsEditor; }

public:
	virtual void Tick(const float, FSlateApplication&, TSharedRef<ICursor>) override {}
	virtual bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent&) override { return Blocks(); }
	virtual bool HandleAnalogInputEvent(FSlateApplication&, const FAnalogInputEvent&) override { return Blocks(); }
	virtual bool HandleMouseButtonDownEvent(FSlateApplication&, const FPointerEvent&) override { return Blocks(); }
	virtual bool HandleMouseButtonDoubleClickEvent(FSlateApplication&, const FPointerEvent&) override { return Blocks(); }
	// Releases go through, so nothing stays held down.
};

bool ULoadingScreenSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	return !IsRunningDedicatedServer() && FApp::CanEverRender();
}

void ULoadingScreenSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	FCoreUObjectDelegates::PreLoadMapWithContext.AddUObject(this, &ThisClass::HandlePreLoadMap);
	FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &ThisClass::HandlePostLoadMap);
}

void ULoadingScreenSubsystem::Deinitialize()
{
	FCoreUObjectDelegates::PreLoadMapWithContext.RemoveAll(this);
	FCoreUObjectDelegates::PostLoadMapWithWorld.RemoveAll(this);
	Hide();
	Super::Deinitialize();
}

void ULoadingScreenSubsystem::HandlePreLoadMap(const FWorldContext& Context, const FString& MapName)
{
	UGameViewportClient* Viewport = GetGameInstance()->GetGameViewportClient();
	if (Context.OwningGameInstance != GetGameInstance() || !Viewport || !FSlateApplication::IsInitialized())
	{
		return;
	}
	Hide();
	Phase = EPhase::Loading;
	PhaseStart = FPlatformTime::Seconds();
	Screen = SNew(SLoadingScreen).bMenu(MapName.Contains(TEXT("MainMenu")));
	Viewport->AddViewportWidgetContent(Screen.ToSharedRef(), LoadingScreen::ZOrder);
	InputBlocker = MakeShared<FLoadingInputBlocker>();
	FSlateApplication::Get().RegisterInputPreProcessor(InputBlocker, 0);
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &ThisClass::Tick));
	// Loading blocks the game thread, so draw the screen now.
	FSlateApplication::Get().Tick();
}

void ULoadingScreenSubsystem::HandlePostLoadMap(UWorld* World)
{
	if (Phase != EPhase::Loading)
	{
		return;
	}
	if (!World)
	{
		Hide();
		return;
	}
	if (World->GetGameInstance() != GetGameInstance())
	{
		return;
	}
	UE_LOG(LogLoadingScreen, Display, TEXT("%s loaded in %.2f s."), *World->GetName(), FPlatformTime::Seconds() - PhaseStart);
	Phase = EPhase::Waiting;
	PhaseStart = FPlatformTime::Seconds();
	ReadySince = 0.0;
	ShownProgress = 0.f;
	LoadedWorld = World;
	RequestTextures(*World);
	SetGamePaused(true);
}

void ULoadingScreenSubsystem::RequestTextures(UWorld& World)
{
	Textures.Reset();
	TSet<UTexture*> Found;
	for (TObjectIterator<UPrimitiveComponent> It; It; ++It)
	{
		if (It->GetWorld() != &World || !It->IsRegistered())
		{
			continue;
		}
		TArray<UTexture*> Used;
		It->GetUsedTextures(Used, EMaterialQualityLevel::Num);
		Found.Append(Used);
	}
	for (UTexture* Texture : Found)
	{
		if (Texture && Texture->IsStreamable())
		{
			Texture->SetForceMipLevelsToBeResident(ResidentSeconds);
			Textures.Add(Texture);
		}
	}
}

float ULoadingScreenSubsystem::GetProgress() const
{
#if WITH_EDITOR
	if (FAssetCompilingManager::Get().GetNumRemainingAssets() > 0)
	{
		return 0.f;
	}
#endif
	int32 Ready = 0;
	for (const TWeakObjectPtr<UStreamableRenderAsset>& Texture : Textures)
	{
		Ready += !Texture.IsValid() || Texture->IsFullyStreamedIn();
	}
	const bool bShadersReady = PipelineStateCache::NumActivePrecacheRequests() == 0;
	return (Ready + (bShadersReady ? 1.f : 0.f)) / (Textures.Num() + 1.f);
}

bool ULoadingScreenSubsystem::Tick(float DeltaTime)
{
	const double Now = FPlatformTime::Seconds();
	const double Elapsed = Now - PhaseStart;
	if (Phase == EPhase::Loading || (Phase == EPhase::Waiting && !LoadedWorld.IsValid()))
	{
		// Loading blocks, so a tick here means it never finished.
		TickHandle.Reset();
		Hide();
		return false;
	}
	if (Phase == EPhase::Waiting)
	{
		const float Progress = GetProgress();
		// Creeps while shaders compile, which has no count to show, and never jumps.
		const float Target = FMath::Max(Progress, 0.4f * (1.f - FMath::Exp(-static_cast<float>(Elapsed) / 4.f)));
		ShownProgress = FMath::FInterpConstantTo(ShownProgress, Target, FMath::Min(DeltaTime, 0.1f), 1.f);
		Screen->SetProgress(ShownProgress);
		if (Progress < 1.f)
		{
			ReadySince = 0.0;
		}
		else if (ReadySince == 0.0)
		{
			ReadySince = Now;
		}
		const bool bReady = ReadySince > 0.0 && Now - ReadySince >= SettleSeconds;
		if (bReady || Elapsed >= MaxWaitSeconds)
		{
			UE_LOG(LogLoadingScreen, Display, TEXT("%s after %.2f s: %d textures, progress %.2f."),
				bReady ? TEXT("Ready") : TEXT("Gave up"), Elapsed, Textures.Num(), Progress);
			SetGamePaused(false);
			Phase = EPhase::Fading;
			PhaseStart = Now;
		}
	}
	else if (Elapsed < FadeSeconds)
	{
		Screen->SetRenderOpacity(1.f - Elapsed / FadeSeconds);
	}
	else
	{
		TickHandle.Reset();
		Hide();
		return false;
	}
	return true;
}

void ULoadingScreenSubsystem::SetGamePaused(bool bPause)
{
	UWorld* World = LoadedWorld.Get();
	APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
	if (!Player || bPause == bPausedGame || (bPause && World->IsPaused()))
	{
		return;
	}
	bPausedGame = Player->SetPause(bPause) && bPause;
}

void ULoadingScreenSubsystem::Hide()
{
	SetGamePaused(false);
	bPausedGame = false;
	if (TickHandle.IsValid())
	{
		FTSTicker::RemoveTicker(TickHandle);
		TickHandle.Reset();
	}
	if (InputBlocker && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(InputBlocker);
	}
	InputBlocker.Reset();
	if (UGameViewportClient* Viewport = Screen ? GetGameInstance()->GetGameViewportClient() : nullptr)
	{
		Viewport->RemoveViewportWidgetContent(Screen.ToSharedRef());
	}
	Screen.Reset();
	Textures.Reset();
	LoadedWorld.Reset();
	Phase = EPhase::Hidden;
}
