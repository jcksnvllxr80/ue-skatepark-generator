#pragma once

#include "CoreMinimal.h"
#include "SkateparkTypes.h"

/** Decides what stands where in a park. Needs no world, and gives the same parts for the same settings on every machine. */
struct SKATEPARKGEN_API FSkateparkPlan
{
	static TArray<FSkateparkPart> Make(const FSkateparkSettings& Settings);
};
