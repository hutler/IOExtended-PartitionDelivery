#include "PartitionDeliveryProbe.h"
#include "Components/PointLightComponent.h"
#include "Components/WorldPartitionStreamingSourceComponent.h"
#include "EngineUtils.h"
#include "IOExtendedWorld.h"
#include "Kismet/GameplayStatics.h"
#include "SwitchLampActors.h"
#include "TimerManager.h"
#include "WorldPartition/WorldPartition.h"

namespace
{
const FVector RemoteLampLocation(400000, 10000, 100);
}

APartitionDeliveryProbe::APartitionDeliveryProbe()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	CreateDefaultSubobject<UWorldPartitionStreamingSourceComponent>(TEXT("StreamingSource"));
	IO = CreateDefaultSubobject<UIOExtendedComponent>(TEXT("IO"));
	IO->Outputs = {TEXT("Once"), TEXT("Direct"), TEXT("Off")};
#if WITH_EDITOR
	SetIsSpatiallyLoaded(false);
#endif
}

void APartitionDeliveryProbe::BeginPlay()
{
	Super::BeginPlay();
	if (!FParse::Param(FCommandLine::Get(), TEXT("IOPartitionProbe")) || !HasAuthority())
		return;
	const TCHAR *Previous = GetWorld()->URL.GetOption(TEXT("IOSlot="), nullptr);
	if (Previous)
	{
		Slot = Previous;
		Phase = 1;
	}
	else
		Slot = TEXT("IOExtended_Probe_") + FGuid::NewGuid().ToString();
	Started = FPlatformTime::Seconds();
	GetWorldTimerManager().SetTimer(Timer, this, &APartitionDeliveryProbe::Check, .1f, true);
}

void APartitionDeliveryProbe::Fail(const TCHAR *Reason)
{
	UE_LOG(LogTemp, Error, TEXT("IO_PARTITION failure in phase %d: %s"), Phase, Reason);
	GetWorldTimerManager().ClearTimer(Timer);
	FPlatformMisc::RequestExitWithStatus(false, 1);
}

void APartitionDeliveryProbe::Check()
{
	if (FPlatformTime::Seconds() - Started > 65)
		return Fail(TEXT("timed out waiting for cell or receipt"));
	auto *Registry = GetWorld()->GetSubsystem<UIOExtendedWorld>();
	AIODemoLamp *Lamp = nullptr;
	for (TActorIterator<AIODemoLamp> It(GetWorld()); It; ++It)
		if (It->HasActorBegunPlay())
			Lamp = *It;

	switch (Phase)
	{
	case 0: {
		if (!GetWorld()->GetWorldPartition() || !GetWorld()->GetWorldPartition()->IsStreamingEnabled() || Lamp)
			return Fail(TEXT("expected the remote cell to start unloaded"));
		if (IO->EmitOutput(TEXT("Once")) != 1 || IO->EmitOutput(TEXT("Direct")) != 1)
			return Fail(TEXT("unloaded group/direct acceptance"));
		auto *Snapshot = Registry->CaptureIOSave();
		if (!Snapshot || Snapshot->Pending.Num() != 2 || Snapshot->Pending[1].Remaining <= 0 || !Registry->SaveIOSlot(Slot))
			return Fail(TEXT("pending delay, durable snapshot or disk write"));
		Snapshot->Format++;
		if (Registry->RestoreIOSave(Snapshot))
			return Fail(TEXT("accepted incompatible format"));
		UE_LOG(LogTemp, Display, TEXT("IO_PARTITION saved two offline deliveries and remaining delay; reopening map"));
		GetWorldTimerManager().ClearTimer(Timer);
		UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/PartitionDelivery"), true, TEXT("IOSlot=") + Slot);
		return;
	}
	case 1:
		if (Lamp || !Registry->LoadIOSlot(Slot) || !Registry->LoadIOSlot(Slot) || IO->EmitOutput(TEXT("Once")) != 0)
			return Fail(TEXT("disk load, idempotent replacement or MaxFires after travel"));
		SetActorLocation(RemoteLampLocation);
		++Phase;
		return;
	case 2:
		if (!Lamp || Lamp->CommandsReceived == 0)
			return;
		if (Lamp->CommandsReceived == 1 && Lamp->Light->IsVisible())
			return Fail(TEXT("first queued group command"));
		if (Lamp->CommandsReceived < 2)
			return;
		if (Lamp->CommandsReceived != 2 || !Lamp->Light->IsVisible() || IO->EmitOutput(TEXT("Off")) != 1 ||
			Lamp->CommandsReceived != 3 || Lamp->Light->IsVisible())
			return Fail(TEXT("direct, ordering or duplicate delivery"));
		if (!Registry->SaveIOSlot(Slot) || IO->EmitOutput(TEXT("Direct")) != 1)
			return Fail(TEXT("saving the loaded lamp"));
		++Phase;
		return;
	case 3:
		if (!Lamp || Lamp->CommandsReceived != 4 || !Lamp->Light->IsVisible())
			return;
		if (!Registry->LoadIOSlot(Slot) || Lamp->CommandsReceived != 3 || Lamp->Light->IsVisible())
			return Fail(TEXT("SaveGame actor properties and restored presentation"));
		SetActorLocation(FVector::ZeroVector);
		++Phase;
		return;
	case 4:
		if (Lamp)
			return;
		if (IO->EmitOutput(TEXT("Direct")) != 1)
			return Fail(TEXT("direct queue after actual unload"));
		UE_LOG(LogTemp, Display, TEXT("IO_PARTITION verified unload; queued direct command with no live recipient"));
		SetActorLocation(RemoteLampLocation);
		++Phase;
		return;
	default:
		if (!Lamp || Lamp->CommandsReceived < 4)
			return;
		if (Lamp->CommandsReceived != 4 || !Lamp->Light->IsVisible())
			return Fail(TEXT("state across unload/load or replay"));
		UGameplayStatics::DeleteGameInSlot(Slot, 0);
		UE_LOG(LogTemp, Display,
			   TEXT("IO_PARTITION PASS group and direct, map reopen, MaxFires, delay, double restore, owner state and cell reload"));
		GetWorldTimerManager().ClearTimer(Timer);
		FPlatformMisc::RequestExitWithStatus(false, 0);
	}
}
