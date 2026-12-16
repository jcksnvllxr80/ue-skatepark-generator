#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "SkateRail.generated.h"

/** A straight edge that a skateboard can grind along: a rail, a ledge or the lip of a ramp. It goes from here along its X. */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class SKATEPARKGEN_API USkateRail : public USceneComponent
{
	GENERATED_BODY()

public:
	/** In cm */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark", meta = (ClampMin = "1.0"))
	float Length = 200.f;

	/** Only for the sound. Otherwise it is concrete. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark")
	bool bMetal = true;

	/** The nearest one of this world within reach of a point, or null */
	static const USkateRail* FindNear(const UWorld* World, const FVector& Point, double Reach, FVector& OutStart, FVector& OutEnd);

protected:
	virtual void OnRegister() override;
	virtual void OnUnregister() override;
};
