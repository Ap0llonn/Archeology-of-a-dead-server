#pragma once

#include "CoreMinimal.h"
#include "GameOverWidget.h"
#include "PauseMenuWidget.generated.h"

/** Esc menu over the paused office: Resume, Settings, New Game, Return to Menu. Same look as the Game Over screen. */
UCLASS()
class ARCH_OF_A_DEAD_SER_API UPauseMenuWidget : public UGameOverWidget
{
	GENERATED_BODY()

public:
	UPauseMenuWidget(const FObjectInitializer& ObjectInitializer);

	FSimpleDelegate OnResume;
	FSimpleDelegate OnNewGame;
	FSimpleDelegate OnSettings;

protected:
	virtual void BuildTree() override;
	virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& KeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& MouseEvent) override;

	UFUNCTION()
	void HandleResume();

	UFUNCTION()
	void HandleNewGame();

	UFUNCTION()
	void HandleSettings();
};
