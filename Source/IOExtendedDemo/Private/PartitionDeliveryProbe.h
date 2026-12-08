#pragma once

#include "GameFramework/Actor.h"
#include "PartitionDeliveryProbe.generated.h"

class UIOExtendedComponent;

UCLASS()
class APartitionDeliveryProbe : public AActor
{
	GENERATED_BODY()
public:
	APartitionDeliveryProbe();
private:
	virtual void BeginPlay() override;
	void Check();
	void Fail(const TCHAR* Reason);
	UPROPERTY(VisibleAnywhere) TObjectPtr<UIOExtendedComponent> IO;
	FString Slot;
	int32 Phase = 0;
	double Started = 0;
	FTimerHandle Timer;
};
