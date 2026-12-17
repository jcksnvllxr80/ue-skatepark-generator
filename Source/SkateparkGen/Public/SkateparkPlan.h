#pragma once

#include "CoreMinimal.h"
#include "SkateparkTypes.h"

/** Decides what stands where in a park. Needs no world, and gives the same parts for the same settings on every machine. */
struct SKATEPARKGEN_API FSkateparkPlan
{
	static TArray<FSkateparkPart> Make(const FSkateparkSettings& Settings);

	/** What is wrong with a park: parts that overlap, and parts over the edge of a floor this long and wide. Floors are left out of the overlaps. */
	static TArray<FString> Check(const TArray<FSkateparkPart>& Parts, double Length, double Width);
};
