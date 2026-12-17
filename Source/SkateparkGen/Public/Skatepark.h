#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SkateparkGeometry.h"
#include "SkateparkTypes.h"
#include "Skatepark.generated.h"

class UMaterialInterface;
class ASkateparkPiece;
class USkateparkLayout;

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

	/** A park saved with Save Layout. When set, the park is made from it instead of the seed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark")
	TObjectPtr<USkateparkLayout> Layout;

	/** Made from Parts instead of the seed or the layout. Turning it on starts Parts from the park as it is. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark|By Hand")
	bool bByHand = false;

	/** Where each part is, from the middle of the floor */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark|By Hand", meta = (EditCondition = "bByHand"))
	TArray<FSkateparkPart> Parts;

	UFUNCTION(BlueprintCallable, Category = "Skatepark", meta = (WorldContext = "Context"))
	static ASkatepark* Spawn(const UObject* Context, const FTransform& Place, const FSkateparkSettings& Wanted);

	/** A park saved with Save Layout */
	UFUNCTION(BlueprintCallable, Category = "Skatepark", meta = (WorldContext = "Context"))
	static ASkatepark* SpawnLayout(const UObject* Context, const FTransform& Place, USkateparkLayout* Saved);

	/** What the park is made of now: by hand, from the layout or from the seed. Pieces pulled out of it aren't in it. */
	UFUNCTION(BlueprintCallable, Category = "Skatepark")
	TArray<FSkateparkPart> GetParts() const;

	/** The settings in use: the layout's when it is made from one */
	const FSkateparkSettings& GetUsedSettings() const;

#if WITH_EDITOR
	/** A new seed, and the park made from it again. Parts changed by hand are thrown away (Undo brings them back). */
	UFUNCTION(CallInEditor, Category = "Skatepark|Editor")
	void RandomPark();

	/** Every ramp, rail and box becomes a piece of its own, to move, turn, scale, copy or delete like any actor. New pieces dropped on the floor join the park. */
	UFUNCTION(CallInEditor, Category = "Skatepark|Editor")
	void PullApart();

	/** The pieces become one park again */
	UFUNCTION(CallInEditor, Category = "Skatepark|Editor")
	void PutTogether();

	/** Warns of parts that overlap or stick out over the edge of the floor, in the Map Check window */
	UFUNCTION(CallInEditor, Category = "Skatepark|Editor")
	void CheckParts();

	/** Saves the park as it is now, pieces included, in /Game/Skateparks (or over its Layout), to open again later */
	UFUNCTION(CallInEditor, Category = "Skatepark|Editor")
	void SaveLayout();

	/** Forgets the layout and the changes by hand: the park is made from its seed again */
	UFUNCTION(CallInEditor, Category = "Skatepark|Editor")
	void BackToSeed();

	virtual void PostEditChangeProperty(FPropertyChangedEvent& Event) override;
	virtual void CheckForErrors() override;
#endif

protected:
	virtual void MakeShape(FSkateparkGeometry& Shape) const override;
	virtual int32 GetLookSeed() const override { return GetUsedSettings().Seed; }
	virtual double GetGraffitiShare() const override { return GetUsedSettings().Graffiti; }

private:
#if WITH_EDITOR
	/** The pieces that belong to the park: those fixed to it, and loose ones standing on its floor */
	TArray<ASkateparkPiece*> FindPieces() const;
	FSkateparkPart ToPart(const ASkateparkPiece& Piece) const;
	/** The parts and the pieces together */
	TArray<FSkateparkPart> GetAllParts() const;
	void RemovePieces();
#endif
};

/** One ramp, rail or other part, placed by hand */
UCLASS()
class SKATEPARKGEN_API ASkateparkPiece : public ASkateparkBase
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark", meta = (ShowOnlyInnerProperties))
	FSkateparkPart Part;

	/** Its paint and graffiti come from this, like a park's from its seed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark")
	int32 LookSeed = 0;

	/** Share of its walls that are painted on */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	double Graffiti = 0.;

#if WITH_EDITOR
	/** Scaling it in the editor changes its length, width and height instead, so its curves keep their shape */
	virtual void PostEditMove(bool bFinished) override;
#endif

protected:
	virtual void MakeShape(FSkateparkGeometry& Shape) const override;
	virtual int32 GetLookSeed() const override { return LookSeed; }
	virtual double GetGraffitiShare() const override { return Graffiti; }
};
