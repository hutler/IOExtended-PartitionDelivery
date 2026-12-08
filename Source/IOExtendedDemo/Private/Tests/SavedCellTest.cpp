#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "IOExtendedWorld.h"
#include "PartitionDeliveryProbe.h"
#include "SignalHall.h"
#include "SwitchLampActors.h"
#include "Components/PointLightComponent.h"
#include "Editor.h"
#include "EngineUtils.h"
#include "FileHelpers.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Docking/TabManager.h"
#include "ImageUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "Tests/AutomationEditorCommon.h"
#include "Widgets/Docking/SDockTab.h"
#include "WorldPartition/WorldPartition.h"

namespace
{
UWorld *PlayWorld(ENetMode Mode)
{
	for (const auto &Context : GEngine->GetWorldContexts())
		if (Context.WorldType == EWorldType::PIE && Context.World() && Context.World()->GetNetMode() == Mode &&
			Context.World()->HasBegunPlay())
			return Context.World();
	return nullptr;
}

class FCheckSavedCell : public IAutomationLatentCommand
{
  public:
	explicit FCheckSavedCell(FAutomationTestBase &T) : Test(T), Slot(TEXT("TracePIE_") + FGuid::NewGuid().ToString().Left(8)) {}
	~FCheckSavedCell()
	{
		if (UGameplayStatics::DoesSaveGameExist(Slot, 0))
			UGameplayStatics::DeleteGameInSlot(Slot, 0);
	}
	bool Update() override
	{
		if (GetCurrentRunTime() > 50)
		{
			Test.AddError(FString::Printf(TEXT("Partition timeout at step %d"), Step));
			return true;
		}
		auto *W = PlayWorld(NM_Standalone);
		if (!W || !W->GetWorldPartition() || W->GetTimeSeconds() < .45)
			return false;
		TActorIterator<APartitionDeliveryProbe> Probe(W);
		if (!Probe || !Probe->HasActorBegunPlay())
			return false;
		auto *IO = Probe->FindComponentByClass<UIOExtendedComponent>();
		auto *Registry = W->GetSubsystem<UIOExtendedWorld>();
		TActorIterator<AIODemoLamp> Lamp(W);
		if (Step == 0)
		{
			if (!Test.TestTrue(TEXT("Spatial lamp absent before emission"), !Lamp && W->GetWorldPartition()->IsStreamingEnabled()))
				return true;
			if (!Test.TestEqual(TEXT("Indexed lamp accepted"), IO->EmitOutput(TEXT("Once")), 1))
				return true;
			if (!Test.TestTrue(TEXT("Write pending queue to a real slot"), Registry->SaveIOSlot(Slot)))
				return true;
			for (const auto &E : FIOExtendedTrace::Events())
				if (E.Stage == EIOTraceStage::Saved)
				{
					Root = E.Route->Origin;
					Receipt = E.Receipt;
					Chain = E.Route->Chain;
				}
			Original = W;
			++Step;
			UGameplayStatics::OpenLevel(W, TEXT("/Game/Maps/PartitionDelivery"));
			return false;
		}
		if (Step == 1)
		{
			if (Original.Get() == W)
				return false;
			if (!Test.TestTrue(TEXT("Fresh world has no running queue or lamp"),
							   !Lamp && Registry->CaptureIOSave()->Pending.IsEmpty()))
				return true;
			if (!Test.TestTrue(TEXT("Read queue from disk in the new world"), Registry->LoadIOSlot(Slot)))
				return true;
			Probe->SetActorLocation(FVector(400000, 10000, 100));
			++Step;
			return false;
		}
		if (!Lamp || !Lamp->HasActorBegunPlay() || Lamp->CommandsReceived == 0)
			return false;
		int32 Count = 0;
		TArray<EIOTraceStage> Stages;
		for (const auto &E : FIOExtendedTrace::Events())
			if (E.Route->Origin == Root && E.Route->Chain == Chain && E.Receipt == Receipt)
			{
				Stages.Add(E.Stage);
				if (E.Stage == EIOTraceStage::Delivered)
					++Count;
			}
		const TArray<EIOTraceStage> Expected = {EIOTraceStage::Waiting, EIOTraceStage::Saved,	  EIOTraceStage::Restored,
												EIOTraceStage::Waiting, EIOTraceStage::CellReady, EIOTraceStage::Delivered};
		Test.TestTrue(TEXT("Same delivery survived disk and map travel in order"),
					  Root.IsValid() && Receipt.IsValid() && Stages == Expected);
		Test.TestTrue(TEXT("Lamp turned off exactly once"), Count == 1 && Lamp->CommandsReceived == 1 && !Lamp->Light->IsVisible());
		Test.AddInfo(FString::Printf(
			TEXT("PIE_CELL chain #%llu / %s: offline -> disk -> fresh PIE world -> restored -> streamed ready -> one TurnOff"), Chain,
			*Receipt.ToString()));
		return true;
	}

  private:
	FAutomationTestBase &Test;
	FString Slot;
	TWeakObjectPtr<UWorld> Original;
	int32 Step = 0;
	FGuid Root, Receipt;
	uint64 Chain = 0;
};

} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FExampleTraceTest, "IOExtended.PIE.TraceSavedCell",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FExampleTraceTest::RunTest(const FString &)
{
    const FString Map = FPackageName::LongPackageNameToFilename(TEXT("/Game/Maps/PartitionDelivery"), FPackageName::GetMapPackageExtension());
    if (!TestTrue(TEXT("Open the example map"), FEditorFileUtils::LoadMap(Map, false, false)))
        return false;
    auto* Settings = DuplicateObject<ULevelEditorPlaySettings>(GetDefault<ULevelEditorPlaySettings>(),GetTransientPackage());
    Settings->SetPlayNetMode(PIE_Standalone);
    Settings->SetRunUnderOneProcess(true);
    Settings->SetPlayNumberOfClients(1);
    FRequestPlaySessionParams Params;
    Params.EditorPlaySettings = Settings;
    Params.StartLocation = FVector(0,0,180);
    Params.bAllowOnlineSubsystem = false;
    GEditor->RequestPlaySession(Params);
    ADD_LATENT_AUTOMATION_COMMAND(FCheckSavedCell(*this));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
    return true;
}
#endif
