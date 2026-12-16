#pragma once

#include "CoreMinimal.h"
#include "SkateparkTypes.generated.h"

UENUM(BlueprintType)
enum class ESkateparkStyle : uint8
{
	/** Ramps at both ends and ledges, rails, stairs and boxes between them */
	Street,
	/** A bowl, a half pipe and round walls */
	Bowl,
	/** Some of both */
	Mixed,
	/** For a hall: a big half pipe along one wall, a mini ramp, roll-ins from both ends and a box to jump between them */
	Indoor
};

UENUM(BlueprintType)
enum class ESkateparkPart : uint8
{
	/** A round ramp with a deck behind it */
	QuarterPipe,
	/** Two of them facing each other */
	HalfPipe,
	/** A round wall all the way around, with steps up to its deck */
	Bowl,
	/** A round wall around three sides */
	OpenBowl,
	/** A flat slope with a deck behind it */
	Bank,
	/** A slope up, a flat top and a slope down, with something to grind along the middle */
	Funbox,
	/** Slopes on all four sides */
	Pyramid,
	/** A small ramp to jump from */
	Kicker,
	/** A long box with metal edges */
	Ledge,
	/** A wide low box */
	ManualPad,
	/** A bank up to a deck, then stairs down with a handrail, and a ledge beside them */
	Stairs,
	/** A straight rail on posts */
	Rail,
	/** Steps to walk up to a deck */
	Steps,
	/** A half pipe like people build at home: plywood on a wooden frame, with a wooden flat bottom and stairs at the back */
	MiniRamp,
	/** A high platform with a long slope to pick up speed on, and stairs up beside it */
	RollIn,
	/** Smooth ground to put other parts on. Its sides go down by its height. */
	Floor
};

/** One part of a park. Riders come to it along +X. Everything is in cm. */
USTRUCT(BlueprintType)
struct SKATEPARKGEN_API FSkateparkPart
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark")
	ESkateparkPart Type = ESkateparkPart::QuarterPipe;

	/** The middle of the part on the ground */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark")
	FVector2D Location = FVector2D::ZeroVector;

	/** Degrees */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark")
	double Yaw = 0.;

	/** Along the way riders go. A ramp that doesn't fit in it is made steeper. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark", meta = (ClampMin = "20.0"))
	double Length = 400.;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark", meta = (ClampMin = "5.0"))
	double Width = 400.;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark", meta = (ClampMin = "5.0", ClampMax = "500.0"))
	double Height = 120.;

	/** Of the curve of a ramp. Flat slopes have it only at the bottom. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark", meta = (ClampMin = "50.0"))
	double Radius = 210.;

	/** How steep flat slopes are, in degrees */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark", meta = (ClampMin = "5.0", ClampMax = "60.0"))
	double Angle = 25.;

	/** From a ramp's edge to its back */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark", meta = (ClampMin = "0.0"))
	double Deck = 150.;

	/** Painted instead of bare concrete */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark")
	bool bPainted = false;

	/** The ground it stands on, as length and width. Turned parts lie across the park. */
	FBox2D GetBounds() const;
};

USTRUCT(BlueprintType)
struct SKATEPARKGEN_API FSkateparkSettings
{
	GENERATED_BODY()

	/** The same seed and settings always give the same park. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark")
	int32 Seed = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark")
	ESkateparkStyle Style = ESkateparkStyle::Mixed;

	/** In cm */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark", meta = (ClampMin = "2000.0", ClampMax = "10000.0"))
	double Length = 3600.;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark", meta = (ClampMin = "1200.0", ClampMax = "6000.0"))
	double Width = 2200.;

	/** 0 is low and gentle, 1 is high and steep */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	double Difficulty = 0.5;

	/** Share of the walls that are painted on */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skatepark", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	double Graffiti = 0.5;
};
