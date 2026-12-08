#pragma once

#include "GameFramework/Actor.h"
#include "Engine/StaticMeshActor.h"
#include "SwitchLampActors.generated.h"

class UIOExtendedComponent;
class UPointLightComponent;
class UStaticMeshComponent;
struct FIOValue;

UCLASS()
class AIODemoSwitch : public AActor
{
	GENERATED_BODY()
public:
	AIODemoSwitch();
	virtual void EnableInput(APlayerController* PlayerController) override;
private:
	virtual void PostInitializeComponents() override;
	UFUNCTION() void ReceiveCommand(FName Input);
	void Press();
	void ResetLights();
	UPROPERTY(VisibleAnywhere, Category="Demo")
	TObjectPtr<UIOExtendedComponent> IO;
};

UCLASS()
class AIODemoLamp : public AActor
{
	GENERATED_BODY()
public:
	AIODemoLamp();
	UPROPERTY(SaveGame) int32 CommandsReceived = 0;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
	UPROPERTY(VisibleAnywhere, Category="Demo")
	TObjectPtr<UPointLightComponent> Light;
	UPROPERTY(VisibleAnywhere, Category="Demo")
	TObjectPtr<UStaticMeshComponent> Lens;
	UPROPERTY(EditAnywhere, Category="Demo")
	TObjectPtr<UMaterialInterface> DarkLens;
protected:
	virtual void PostInitializeComponents() override;
private:
	UFUNCTION()
	void ReceiveInput(FName Input);
	UPROPERTY(VisibleAnywhere, Category="Demo")
	TObjectPtr<UIOExtendedComponent> IO;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> LitLens;
	UPROPERTY(SaveGame, ReplicatedUsing=ApplyLight) bool bLit = true;
	UFUNCTION() void ApplyLight();
};

UCLASS()
class AIODemoDoor : public AStaticMeshActor
{
	GENERATED_BODY()
public:
	AIODemoDoor();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
	virtual void Tick(float DeltaSeconds) override;
	bool IsOpen() const { return bOpen; }
protected:
	virtual void BeginPlay() override;
private:
	UFUNCTION()
	void ReceiveValue(FName Input, const FIOValue& Value);
	UPROPERTY(VisibleAnywhere, Category="Demo")
	TObjectPtr<UIOExtendedComponent> IO;
	FVector ClosedLocation;
	bool bHasClosedLocation=false;
	UPROPERTY(SaveGame, ReplicatedUsing=ApplyDoor) bool bOpen = false;
	UFUNCTION() void ApplyDoor();
};
