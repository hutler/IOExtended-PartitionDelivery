#include "SignalHall.h"
#include "IOVariables.h"
#include "IOExtendedWorld.h"
#include "Components/InputComponent.h"
#include "SwitchLampActors.h"
#include "Components/PointLightComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "InputKeyEventArgs.h"
#include "Misc/Paths.h"
#include "TimerManager.h"
#include "UnrealClient.h"

namespace
{
FString HallSlot(const UWorld* World)
{
	return TEXT("IOExtended_") + FPackageName::GetShortName(UIOExtendedWorld::MapId(World));
}
struct FHallState
{
	int32 Members = 0;
	int32 Lit = 0;
	bool Control = false;
	bool Door = false;
};
FHallState InspectHall(UWorld *World)
{
	FHallState Result;
	for (TActorIterator<AIODemoLamp> It(World); It; ++It)
	{
		if (It->ActorHasTag(TEXT("Control")))
		{
			Result.Control = It->Light->IsVisible();
		}
		else
		{
			++Result.Members;
			Result.Lit += It->Light->IsVisible() ? 1 : 0;
		}
	}
	for (TActorIterator<AIODemoDoor> Door(World); Door; ++Door)
	{
		Result.Door = Door->IsOpen();
	}
	return Result;
}
} // namespace

ASignalHallController::ASignalHallController()
{
	Commands = CreateDefaultSubobject<UIOExtendedComponent>(TEXT("PlayerIO"));
	Commands->Outputs = {TEXT("Use"), TEXT("Restore")};
	Commands->ClientRequestableOutputs = Commands->Outputs;
}

void ASignalHallController::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		for (TActorIterator<AIODemoSwitch> It(GetWorld()); It; ++It)
		{
			for (FName Output : Commands->Outputs)
			{
				auto &Row = Commands->Connections.AddDefaulted_GetRef();
				Row.Address = EIOAddress::DirectActor;
				Row.DirectActor = *It;
				Row.Output = Output;
				Row.Input = Output == TEXT("Use") ? TEXT("Press") : TEXT("Reset");
			}
			break;
		}
	}
}

void ASignalHallController::ReceivedPlayer()
{
	Super::ReceivedPlayer();
#if !UE_BUILD_SHIPPING
	if (GetNetMode() == NM_Client && FParse::Value(FCommandLine::Get(), TEXT("IONetProbe="), ProbeRole))
	{
		Started = FPlatformTime::Seconds();
		UE_LOG(LogTemp, Display, TEXT("IO_NET connected %s"), *ProbeRole);
		GetWorldTimerManager().SetTimer(ProbeTimer, this, &ASignalHallController::Probe, 0.2f, true);
	}
#endif
}

void ASignalHallController::SetupInputComponent()
{
	Super::SetupInputComponent();
	InputComponent->BindKey(EKeys::F5, IE_Pressed, this, &ASignalHallController::SaveHall);
	InputComponent->BindKey(EKeys::F9, IE_Pressed, this, &ASignalHallController::LoadHall);
}

void ASignalHallController::RequestSwitch(bool bReset)
{
	Commands->RequestOwnedOutput(bReset ? TEXT("Restore") : TEXT("Use"));
}

void ASignalHallController::SaveHall()
{
	if (HasAuthority())
		GetWorld()->GetSubsystem<UIOExtendedWorld>()->SaveIOSlot(HallSlot(GetWorld()), 0);
}
void ASignalHallController::LoadHall()
{
	if (HasAuthority())
		GetWorld()->GetSubsystem<UIOExtendedWorld>()->LoadIOSlot(HallSlot(GetWorld()), 0);
}

void ASignalHallController::Probe()
{
	if (FPlatformTime::Seconds() - Started > 75)
	{
		UE_LOG(LogTemp, Error, TEXT("IO_NET timeout %s phase %d"), *ProbeRole, Phase);
		FPlatformMisc::RequestExitWithStatus(false, 1);
		return;
	}
	const auto State = InspectHall(GetWorld());
	if (FPlatformTime::Seconds() - LastReport > 5)
	{
		LastReport = FPlatformTime::Seconds();
		UE_LOG(LogTemp, Display, TEXT("IO_NET %s phase %d lit %d/%d control %d door %d"), *ProbeRole, Phase, State.Lit, State.Members,
			   State.Control, State.Door);
	}
	if (State.Members != 20 || !State.Control || FPlatformTime::Seconds() - Started < 1.0)
		return;
	if (ProbeRole == TEXT("driver") && Phase == 0 && State.Lit == 20 && !State.Door)
	{
		if (Commands->EmitOutput(TEXT("Use")) != 0)
		{
			FPlatformMisc::RequestExitWithStatus(false, 1);
			return;
		}
		RequestSwitch(false);
		Phase = 1;
		return;
	}
	if (ProbeRole == TEXT("driver") && Phase == 1 && State.Lit == 0 && State.Door)
	{
		UE_LOG(LogTemp, Display, TEXT("IO_NET driver observed server state 0/20 OPEN"));
		Phase = 2;
		return;
	}
	if (ProbeRole == TEXT("late") && Phase == 0 && State.Lit == 0 && State.Door)
	{
		UE_LOG(LogTemp, Display, TEXT("IO_NET late join observed 0/20 OPEN"));
		RequestSwitch(true);
		Phase = 2;
		return;
	}
	if (Phase == 2 && State.Lit == 20 && !State.Door)
	{
		UE_LOG(LogTemp, Display, TEXT("IO_NET PASS %s 20/20 CLOSED"), *ProbeRole);
		GetWorldTimerManager().ClearTimer(ProbeTimer);
		FPlatformMisc::RequestExitWithStatus(false, 0);
	}
}

void ASignalHallHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas)
	{
		return;
	}
	const auto State = InspectHall(GetWorld());
	const float Scale = FMath::Clamp(Canvas->ClipX / 1280.f, 0.65f, 1.8f);
	const float Margin = 40 * Scale;
	const FLinearColor Ink(0.82f, 0.89f, 0.90f);
	const FLinearColor Muted(0.42f, 0.58f, 0.60f);
	const FLinearColor Accent(1.0f, 0.57f, 0.18f);
	DrawRect(FLinearColor(0.012f, 0.026f, 0.032f, 0.96f), 0, 0, Canvas->ClipX, 94 * Scale);
	const bool FusePuzzle = GetWorld()->GetMapName().EndsWith(TEXT("FuseBox"));
	FString Title=TEXT("IOExtended  /  Signal Hall");
	FString Subtitle=TEXT("OnPressed  >  Hall.Lights  >  TurnOff");
	FString Readout=FString::Printf(TEXT("%02d / %02d   LIT"), State.Lit, State.Members);
	FString Controls=TEXT("[ E ]  Switch off      [ R ]  Restore      [ F5 / F9 ]  Save / Load (host)");
	if (FusePuzzle)
	{
		Title=TEXT("IOExtended  /  Fuse Box");
		Controls=TEXT("[ E ]  Insert fuse      [ R ]  Toggle power      [ F5 / F9 ]  Save / Load (host)");
		TActorIterator<AIOVariables> Box(GetWorld());
		FIOValue Fuses,Required,Power;
		if (Box && Box->GetVariable(TEXT("Fuses"),Fuses) && Box->GetVariable(TEXT("Required"),Required) && Box->GetVariable(TEXT("PowerOn"),Power))
		{
			Subtitle=Power.BoolValue ? TEXT("Power ON   /   Fuse count enables the door") : TEXT("Power OFF   /   Interlock holds the door closed");
			Readout=FString::Printf(TEXT("%d / %d   FUSES"),Fuses.IntValue,Required.IntValue);
		}
	}
	DrawText(Title, Ink, Margin, 12 * Scale, GEngine->GetMediumFont(), 2.15f * Scale);
	DrawText(Subtitle, Muted, Margin, 57 * Scale, GEngine->GetMediumFont(), 1.05f * Scale);
	DrawText(Readout, Accent, Canvas->ClipX - 201 * Scale, 32 * Scale,
			 GEngine->GetMediumFont(), 1.65f * Scale);
	const float Bottom = Canvas->ClipY - 55 * Scale;
	DrawRect(FLinearColor(0.012f, 0.026f, 0.032f, 0.96f), 0, Bottom, Canvas->ClipX, 55 * Scale);
	DrawText(Controls, Ink, Margin, Bottom + 14 * Scale,
			 GEngine->GetMediumFont(), 1.12f * Scale);
	DrawText(State.Door ? TEXT("Door   /   OPEN") : TEXT("Door   /   CLOSED"), Muted, Canvas->ClipX - 201 * Scale, Bottom + 14 * Scale,
			 GEngine->GetMediumFont(), 1.12f * Scale);
}

ASignalHallMode::ASignalHallMode()
{
	PlayerControllerClass = ASignalHallController::StaticClass();
	HUDClass = ASignalHallHUD::StaticClass();
	DefaultPawnClass = nullptr;
}

void ASignalHallMode::BeginPlay()
{
	Super::BeginPlay();
#if !UE_BUILD_SHIPPING
	if (FParse::Value(FCommandLine::Get(), TEXT("IOPreviewDir="), PreviewDir) && !PreviewDir.IsEmpty())
	{
		IFileManager::Get().MakeDirectory(*PreviewDir, true);
		GetWorldTimerManager().SetTimer(PreviewTimer, this, &ASignalHallMode::PreviewStep, 2.0f, true);
	}
#endif
}

void ASignalHallMode::PreviewStep()
{
	const FHallState State = InspectHall(GetWorld());
	auto Expect = [&](int32 Lit, bool bDoor) {
		bPreviewPassed &= State.Members == 20 && State.Lit == Lit && State.Control && State.Door == bDoor;
		UE_LOG(LogTemp, Display, TEXT("IOPreview step=%d lit=%d/%d control=%d door=%d pass=%d"), Step, State.Lit, State.Members,
			   State.Control, State.Door, bPreviewPassed);
	};
	auto Key = [&](FKey InKey, EInputEvent Event) {
		if (auto *Player = GetWorld()->GetFirstPlayerController())
		{
			Player->InputKey(
				FInputKeyEventArgs(nullptr, FInputDeviceId::CreateFromInternalId(0), InKey, Event, FPlatformTime::Cycles64()));
		}
	};
	auto Capture = [&](const TCHAR *Name) { FScreenshotRequest::RequestScreenshot(FPaths::Combine(PreviewDir, Name), false, false); };
	switch (Step++)
	{
	case 0:
		Expect(20, false);
		Capture(TEXT("Before.png"));
		break;
	case 1:
		Key(EKeys::E, IE_Pressed);
		break;
	case 2:
		Expect(0, true);
		Capture(TEXT("After.png"));
		Key(EKeys::E, IE_Released);
		break;
	case 3:
		Key(EKeys::R, IE_Pressed);
		break;
	default:
		Expect(20, false);
		Key(EKeys::R, IE_Released);
		GetWorldTimerManager().ClearTimer(PreviewTimer);
		FPlatformMisc::RequestExitWithStatus(false, bPreviewPassed ? 0 : 1);
	}
}
