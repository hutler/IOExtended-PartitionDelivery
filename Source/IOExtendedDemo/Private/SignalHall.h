#pragma once

#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "SignalHall.generated.h"

class UIOExtendedComponent;

UCLASS()
class ASignalHallController : public APlayerController
{
	GENERATED_BODY()
public:
	ASignalHallController();
	void RequestSwitch(bool bReset);
protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	virtual void ReceivedPlayer() override;
private:
	UPROPERTY() TObjectPtr<UIOExtendedComponent> Commands;
	void SaveHall();
	void LoadHall();
	void Probe();
	FString ProbeRole;
	int32 Phase=0;
	double Started=0;
	double LastReport=0;
	FTimerHandle ProbeTimer;
};

UCLASS()
class ASignalHallHUD : public AHUD
{
	GENERATED_BODY()
public:
	virtual void DrawHUD() override;
};

UCLASS()
class ASignalHallMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	ASignalHallMode();
protected:
	virtual void BeginPlay() override;
private:
	void PreviewStep();
	int32 Step = 0;
	bool bPreviewPassed = true;
	FString PreviewDir;
	FTimerHandle PreviewTimer;
};
