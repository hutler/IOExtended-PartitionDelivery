#include "SwitchLampActors.h"
#include "SignalHall.h"
#include "Net/UnrealNetwork.h"

#include "Components/InputComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "IOExtendedComponent.h"
#include "InputCoreTypes.h"
#include "UObject/ConstructorHelpers.h"

AIODemoSwitch::AIODemoSwitch()
{
	AutoReceiveInput = EAutoReceiveInput::Player0;
	auto *Button = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Button"));
	SetRootComponent(Button);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Button->SetStaticMesh(Cube.Object);
	IO = CreateDefaultSubobject<UIOExtendedComponent>(TEXT("IO"));
	IO->Inputs = {TEXT("Press"), TEXT("Reset")};
	IO->Outputs = {TEXT("OnPressed"), TEXT("OnReset")};
}

void AIODemoSwitch::EnableInput(APlayerController *PlayerController)
{
	const bool bNeedsBinding = !InputComponent;
	Super::EnableInput(PlayerController);
	if (bNeedsBinding && InputComponent)
	{
		InputComponent->BindKey(EKeys::E, IE_Pressed, this, &AIODemoSwitch::Press);
		InputComponent->BindKey(EKeys::R, IE_Pressed, this, &AIODemoSwitch::ResetLights);
	}
}

void AIODemoSwitch::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	IO->OnInputReceived.AddUniqueDynamic(this, &AIODemoSwitch::ReceiveCommand);
}
void AIODemoSwitch::ReceiveCommand(FName Input)
{
	if (Input == TEXT("Press"))
		IO->EmitOutput(TEXT("OnPressed"));
	else if (Input == TEXT("Reset"))
		IO->EmitOutput(TEXT("OnReset"));
}

void AIODemoSwitch::Press()
{
	if (GetNetMode() == NM_Client)
	{
		if (auto *PC = Cast<ASignalHallController>(GetWorld()->GetFirstPlayerController()))
			PC->RequestSwitch(false);
	}
	else
		IO->EmitOutput(TEXT("OnPressed"));
}
void AIODemoSwitch::ResetLights()
{
	if (GetNetMode() == NM_Client)
	{
		if (auto *PC = Cast<ASignalHallController>(GetWorld()->GetFirstPlayerController()))
			PC->RequestSwitch(true);
	}
	else
		IO->EmitOutput(TEXT("OnReset"));
}

AIODemoLamp::AIODemoLamp()
{
	bReplicates = true;
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	SetRootComponent(Light);
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetIntensity(5000);
	Light->SetAttenuationRadius(600);
	Light->SetLightColor(FLinearColor(1.0f, 0.65f, 0.3f));
	Lens = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Lens"));
	Lens->SetupAttachment(Light);
	Lens->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Lens->SetCastShadow(false);
	IO = CreateDefaultSubobject<UIOExtendedComponent>(TEXT("IO"));
	IO->bSaveOwnerProperties = true;
	IO->Inputs = {TEXT("TurnOff"), TEXT("TurnOn")};
}

void AIODemoLamp::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	if (!LitLens)
		LitLens = Lens->GetMaterial(0);
	IO->OnStateRestored.AddUniqueDynamic(this, &AIODemoLamp::ApplyLight);
	IO->OnInputReceived.AddUniqueDynamic(this, &AIODemoLamp::ReceiveInput);
}

void AIODemoLamp::ReceiveInput(FName Input)
{
	++CommandsReceived;
	bLit = Input == TEXT("TurnOn");
	ApplyLight();
}
void AIODemoLamp::ApplyLight()
{
	if (HasAuthority())
		ForceNetUpdate();
	Light->SetVisibility(bLit, false);
	if (DarkLens)
	{
		Lens->SetMaterial(0, bLit ? LitLens.Get() : DarkLens.Get());
	}
}

AIODemoDoor::AIODemoDoor()
{
	bReplicates = true;
	GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	IO = CreateDefaultSubobject<UIOExtendedComponent>(TEXT("IO"));
	IO->bSaveOwnerProperties = true;
	IO->Inputs.Add(TEXT("SetOpen"));
	IO->InputTypes.Add(TEXT("SetOpen"), EIOValueType::Bool);
}

void AIODemoDoor::BeginPlay()
{
	Super::BeginPlay();
	if (!bHasClosedLocation)
	{
		ClosedLocation = GetActorLocation();
		bHasClosedLocation = true;
	}
	IO->OnStateRestored.AddUniqueDynamic(this, &AIODemoDoor::ApplyDoor);
	ApplyDoor();
	IO->OnValueReceived.AddUniqueDynamic(this, &AIODemoDoor::ReceiveValue);
}

void AIODemoDoor::ReceiveValue(FName Input, const FIOValue &Value)
{
	if (Input == TEXT("SetOpen") && Value.Type == EIOValueType::Bool)
	{
		bOpen = Value.BoolValue;
		ApplyDoor();
	}
}

void AIODemoDoor::ApplyDoor()
{
	if (HasAuthority())
		ForceNetUpdate();
	SetActorTickEnabled(true);
}

void AIODemoLamp::GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AIODemoLamp, bLit);
}
void AIODemoDoor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AIODemoDoor, bOpen);
}

void AIODemoDoor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const FVector Goal = ClosedLocation + FVector(0, 0, bOpen ? 162 : 0);
	const FVector Position = FMath::VInterpConstantTo(GetActorLocation(), Goal, DeltaSeconds, 240);
	SetActorLocation(Position);
	if (Position.Equals(Goal))
	{
		SetActorTickEnabled(false);
	}
}
