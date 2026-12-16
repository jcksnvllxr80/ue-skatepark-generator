#pragma once

#include "CoreMinimal.h"
#include "SkateparkTypes.h"

enum class ESkateparkSurface : uint8
{
	Floor,
	Concrete,
	Wood,
	Metal,
	Num
};

/** Triangles of one material */
struct SKATEPARKGEN_API FSkateparkMesh
{
	TArray<FVector> Positions;
	TArray<FVector> Normals;
	TArray<FVector> Tangents;

	/** In metres over the surface */
	TArray<FVector2D> UVs;

	/** R: how worn, at edges. G: how dirty, low on walls. B: differs from part to part. A: painted. */
	TArray<FColor> Colors;
	TArray<int32> Triangles;
};

/** An edge that a board can slide along */
struct FSkateparkEdge
{
	FVector Start = FVector::ZeroVector;
	FVector End = FVector::ZeroVector;
	bool bMetal = true;
};

/** A bare wall with room for graffiti. X points out of it. */
struct FSkateparkWall
{
	FTransform Place;
	double Width = 0.;
	double Height = 0.;
};

/** The shape of a park or of one part, in its own space. */
class SKATEPARKGEN_API FSkateparkGeometry
{
public:
	FSkateparkMesh Surfaces[static_cast<int32>(ESkateparkSurface::Num)];
	TArray<FSkateparkEdge> Edges;
	TArray<FSkateparkWall> Walls;

	void AddPart(const FSkateparkPart& Part);

	/** The ground of the whole park, which reaches a little further than this. Its sides go this far down. */
	void AddFloor(double Length, double Width, double Depth);

	/** How long the slope of a ramp is, seen from above */
	static double GetRampLength(double Height, double Radius, double SteepestDegrees);

	static constexpr double StepHeight = 16.;
	static constexpr double StepLength = 32.;

	/** How much of a roll-in's width is stairs, on its right */
	static constexpr double RollInStairs = 130.;

	/** How long the parts with a set shape have to be. 0 when any length will do. */
	static double GetNeededLength(const FSkateparkPart& Part);

private:
	/** One station of the line that a profile is moved along: where its 0 is, and which way it goes from there */
	struct FStation
	{
		FVector2D At;
		FVector2D Out;
	};

	/** Part of a profile that is smooth. X is along the station's way out, Y is up. It goes over the top from front to back. */
	struct FStrip
	{
		TArray<FVector2D> Points;
		ESkateparkSurface Surface = ESkateparkSurface::Concrete;
		float WearStart = 0.f;
		float WearEnd = 0.f;
		bool bPainted = false;
	};

	using FPath = TArray<FStation>;
	using FProfile = TArray<FStrip>;

	void Sweep(const FPath& Path, bool bClosed, const FProfile& Profile, bool bCaps);
	void AddQuad(ESkateparkSurface Surface, const FVector (&Corners)[4], const FVector2D (&UVs)[4], const FVector& Normal, float Wear, bool bPainted = false);

	/** Flat on top or sloping along X, with straight sides down to the ground */
	void AddBlock(double X0, double X1, double Z0, double Z1, double Y0, double Y1, double EdgeWidth);
	void AddTube(const TArray<FVector>& Line, bool bClosed, double TubeRadius);
	void AddPost(const FVector& Top, double Bottom, double PostRadius);
	void AddRail(const FVector& Start, const FVector& End, double BottomStart, double BottomEnd);

	/** A piece of wood from one point to another. High is how thick it is along Up. */
	void AddBeam(const FVector& From, const FVector& To, const FVector& Up, double Wide, double High);

	/** A fence at the back of a deck */
	void AddGuard(const TArray<FVector>& Line, bool bClosed);
	void AddEdge(const FVector& Start, const FVector& End, bool bMetal);
	void AddWall(const FVector& Middle, const FVector& Out, double Width, double Height);

	/** The metal pipe at the top of a ramp, and the edges to grind on where it is straight */
	void AddCoping(const FPath& Path, bool bClosed, double Lip, double Height);

	static FPath Across(double X, double Width, bool bBackwards = false);
	static FPath RoundedBox(double Length, double Width, double CornerRadius, bool bOpenFront);
	static FStrip Ramp(double Height, double Radius, double SteepestDegrees, double Start);
	static FStrip Line(const FVector2D& From, const FVector2D& To, ESkateparkSurface Surface = ESkateparkSurface::Concrete, float WearStart = 0.f, float WearEnd = 0.f);
	static FStrip Mirrored(const FStrip& Strip, double Around);

	void AddQuarterPipe(const FSkateparkPart& Part);
	void AddHalfPipe(const FSkateparkPart& Part);
	void AddBowl(const FSkateparkPart& Part, bool bOpen);
	void AddBank(const FSkateparkPart& Part);
	void AddFunbox(const FSkateparkPart& Part);
	void AddPyramid(const FSkateparkPart& Part);
	void AddKicker(const FSkateparkPart& Part);
	void AddMiniRamp(const FSkateparkPart& Part);
	void AddRollIn(const FSkateparkPart& Part);
	void AddStairs(const FSkateparkPart& Part);
	void AddSteps(double X, double Y, double Width, double Height, double DeckEnd);

	/** Where the part being added stands */
	FTransform Frame = FTransform::Identity;
	uint8 Variation = 0;
};
