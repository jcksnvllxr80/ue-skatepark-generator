#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SkateparkGeometry.h"
#include "SkateparkTypes.h"
#include "Skatepark.generated.h"

class UMaterialInterface;

/** What parks are made of. Anything left empty is the plugin's own. */
USTRUCT(BlueprintType)
struct SKATEPARKGEN_API FSkateparkLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark")
	TObjectPtr<UMaterialInterface> Floor;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark")
	TObjectPtr<UMaterialInterface> Concrete;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark")
	TObjectPtr<UMaterialInterface> Wood;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark")
	TObjectPtr<UMaterialInterface> Metal;

	/** Decals for the walls */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark")
	TArray<TObjectPtr<UMaterialInterface>> Graffiti;

	/** Of the painted ramps. One is picked for each park, for materials with the parameter "PaintColor". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark")
	TArray<FLinearColor> Paints;
};

/** Makes the mesh, the collision and the edges to grind on out of a shape. Nothing of that is saved: it is made again. */
UCLASS(Abstract)
class SKATEPARKGEN_API ASkateparkBase : public AActor
{
	GENERATED_BODY()

public:
	ASkateparkBase();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark")
	FSkateparkLook Look;

	/** After changing a setting while the game runs */
	UFUNCTION(BlueprintCallable, Category = "Skatepark")
	void Rebuild();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void PostRegisterAllComponents() override;

protected:
	virtual void BeginPlay() override;
	virtual void MakeShape(FSkateparkGeometry& Shape) const PURE_VIRTUAL(ASkateparkBase::MakeShape, );
	virtual int32 GetLookSeed() const { return 0; }
	virtual double GetGraffitiShare() const { return 0.; }

private:
	void AddMesh(const FSkateparkGeometry& Shape, const FRandomStream& Random);
	void AddGraffiti(const FSkateparkGeometry& Shape, const FRandomStream& Random);
	USceneComponent* AddMade(UClass* Class);

	UPROPERTY(Transient)
	TArray<TObjectPtr<USceneComponent>> Made;
};

/**
 * A whole skatepark. Place it in a level, or spawn it while the game runs. The same settings give the same park on every
 * machine, so in multiplayer each one spawns it for itself.
 */
UCLASS()
class SKATEPARKGEN_API ASkatepark : public ASkateparkBase
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark", meta = (ShowOnlyInnerProperties))
	FSkateparkSettings Settings;

	/** How far the sides of the floor go down, for ground that isn't quite level */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark", meta = (ClampMin = "10.0"))
	double FloorDepth = 60.;

	UFUNCTION(BlueprintCallable, Category = "Skatepark", meta = (WorldContext = "Context"))
	static ASkatepark* Spawn(const UObject* Context, const FTransform& Place, const FSkateparkSettings& Wanted);

protected:
	virtual void MakeShape(FSkateparkGeometry& Shape) const override;
	virtual int32 GetLookSeed() const override { return Settings.Seed; }
	virtual double GetGraffitiShare() const override { return Settings.Graffiti; }
};

/** One ramp, rail or other part, placed by hand */
UCLASS()
class SKATEPARKGEN_API ASkateparkPiece : public ASkateparkBase
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark", meta = (ShowOnlyInnerProperties))
	FSkateparkPart Part;

protected:
	virtual void MakeShape(FSkateparkGeometry& Shape) const override;
};
