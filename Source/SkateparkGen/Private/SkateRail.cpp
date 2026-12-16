#include "SkateRail.h"

#include "Engine/World.h"

namespace
{
	TArray<TWeakObjectPtr<const USkateRail>> Rails;
}

void USkateRail::OnRegister()
{
	Super::OnRegister();
	Rails.AddUnique(this);
}

void USkateRail::OnUnregister()
{
	Rails.RemoveSwap(this);
	Super::OnUnregister();
}

const USkateRail* USkateRail::FindNear(const UWorld* World, const FVector& Point, const double Reach, FVector& OutStart, FVector& OutEnd)
{
	const USkateRail* Found = nullptr;
	double Nearest = Reach;
	for (const TWeakObjectPtr<const USkateRail>& Each : Rails)
	{
		const USkateRail* Rail = Each.Get();
		if (!Rail || Rail->GetWorld() != World)
		{
			continue;
		}
		const FTransform& At = Rail->GetComponentTransform();
		const FVector Start = At.GetLocation();
		const FVector End = At.TransformPosition(FVector(Rail->Length, 0., 0.));
		const double Distance = FMath::PointDistToSegment(Point, Start, End);
		if (Distance < Nearest)
		{
			Found = Rail;
			Nearest = Distance;
			OutStart = Start;
			OutEnd = End;
		}
	}
	return Found;
}
