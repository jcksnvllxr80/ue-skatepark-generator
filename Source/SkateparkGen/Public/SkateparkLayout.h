#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "SkateparkTypes.h"
#include "SkateparkLayout.generated.h"

/** A park saved from the editor with Save Layout: its floor and every part as they were placed. Give it to a park's Layout to make that park. */
UCLASS(BlueprintType)
class SKATEPARKGEN_API USkateparkLayout : public UDataAsset
{
	GENERATED_BODY()

public:
	/** The floor's size, and the seed its paint and graffiti come from */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark")
	FSkateparkSettings Settings;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark")
	TArray<FSkateparkPart> Parts;
};
