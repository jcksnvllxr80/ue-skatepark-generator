#include "Algo/Count.h"
#include "Misc/AutomationTest.h"
#include "SkateparkGeometry.h"
#include "SkateparkPlan.h"

#if WITH_AUTOMATION_TESTS

namespace
{
	void ForManyParks(TFunctionRef<void(const FSkateparkSettings&, const TArray<FSkateparkPart>&)> Check)
	{
		for (int32 Seed = 0; Seed < 60; ++Seed)
		{
			for (const ESkateparkStyle Style : { ESkateparkStyle::Street, ESkateparkStyle::Bowl, ESkateparkStyle::Mixed, ESkateparkStyle::Indoor })
			{
				FSkateparkSettings Settings;
				Settings.Seed = Seed;
				Settings.Style = Style;
				Settings.Difficulty = (Seed % 5) / 4.;
				Settings.Length = 3000. + 500. * (Seed % 4);
				Settings.Width = 1600. + 400. * (Seed % 3);
				Check(Settings, FSkateparkPlan::Make(Settings));
			}
		}
	}

	FSkateparkGeometry Shape(const TArray<FSkateparkPart>& Parts)
	{
		FSkateparkGeometry Geometry;
		for (const FSkateparkPart& Part : Parts)
		{
			Geometry.AddPart(Part);
		}
		return Geometry;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkateparkPlanTest, "SkateparkGen.Plan", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSkateparkPlanTest::RunTest(const FString& Parameters)
{
	ForManyParks([this](const FSkateparkSettings& Settings, const TArray<FSkateparkPart>& Parts)
	{
		const FString Which = FString::Printf(TEXT("Seed %d, style %d: "), Settings.Seed, static_cast<int32>(Settings.Style));
		TestTrue(Which + TEXT("has parts"), Parts.Num() >= (Settings.Style == ESkateparkStyle::Bowl ? 2 : 4));
		const FBox2D Floor(FVector2D(-0.5 * Settings.Length, -0.5 * Settings.Width), FVector2D(0.5 * Settings.Length, 0.5 * Settings.Width));
		for (int32 Index = 0; Index < Parts.Num(); ++Index)
		{
			const FBox2D Bounds = Parts[Index].GetBounds();
			TestTrue(Which + FString::Printf(TEXT("part %d is on the floor"), Index), Floor.IsInside(Bounds));
			for (int32 Other = 0; Other < Index; ++Other)
			{
				const FBox2D Shrunk = Parts[Other].GetBounds().ExpandBy(-1.);
				TestFalse(Which + FString::Printf(TEXT("parts %d and %d overlap"), Other, Index), Shrunk.Intersect(Bounds));
			}
		}
		if (Settings.Style == ESkateparkStyle::Indoor)
		{
			const auto Count = [&Parts](const ESkateparkPart Type, const double Least)
			{
				return Algo::CountIf(Parts, [=](const FSkateparkPart& Part) { return Part.Type == Type && Part.Height >= Least; });
			};
			TestEqual(Which + TEXT("one big half pipe"), static_cast<int32>(Count(ESkateparkPart::HalfPipe, 300.)), 1);
			TestEqual(Which + TEXT("a roll-in at both ends"), static_cast<int32>(Count(ESkateparkPart::RollIn, 170.)), 2);
			TestEqual(Which + TEXT("a box to jump"), static_cast<int32>(Count(ESkateparkPart::Funbox, 0.)), 1);
		}
		const TArray<FSkateparkPart> Again = FSkateparkPlan::Make(Settings);
		bool bSame = Again.Num() == Parts.Num();
		for (int32 Index = 0; bSame && Index < Parts.Num(); ++Index)
		{
			bSame = FSkateparkPart::StaticStruct()->CompareScriptStruct(&Again[Index], &Parts[Index], PPF_None);
		}
		TestTrue(Which + TEXT("is the same again"), bSame);
	});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkateparkShapeTest, "SkateparkGen.Shape", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSkateparkShapeTest::RunTest(const FString& Parameters)
{
	ForManyParks([this](const FSkateparkSettings& Settings, const TArray<FSkateparkPart>& Parts)
	{
		const FString Which = FString::Printf(TEXT("Seed %d, style %d: "), Settings.Seed, static_cast<int32>(Settings.Style));
		const FSkateparkGeometry Park = Shape(Parts);
		TestTrue(Which + TEXT("has edges to grind"), Park.Edges.Num() > 0);
		for (const FSkateparkMesh& Mesh : Park.Surfaces)
		{
			bool bSound = Mesh.Triangles.Num() % 3 == 0 && Mesh.Normals.Num() == Mesh.Positions.Num() && Mesh.UVs.Num() == Mesh.Positions.Num()
				&& Mesh.Tangents.Num() == Mesh.Positions.Num() && Mesh.Colors.Num() == Mesh.Positions.Num();
			bool bUnderground = false, bInsideOut = false;
			for (const FVector& Position : Mesh.Positions)
			{
				bSound &= !Position.ContainsNaN();
				bUnderground |= Position.Z < -0.01;
			}
			for (int32 Index = 0; bSound && Index < Mesh.Triangles.Num(); Index += 3)
			{
				const int32 A = Mesh.Triangles[Index], B = Mesh.Triangles[Index + 1], C = Mesh.Triangles[Index + 2];
				const FVector Facing = FVector::CrossProduct(Mesh.Positions[C] - Mesh.Positions[A], Mesh.Positions[B] - Mesh.Positions[A]);
				bInsideOut |= Facing.Size() > 0.1 && FVector::DotProduct(Facing.GetSafeNormal(), Mesh.Normals[A] + Mesh.Normals[B] + Mesh.Normals[C]) < -0.1;
			}
			TestTrue(Which + TEXT("is sound"), bSound);
			TestFalse(Which + TEXT("goes under the floor"), bUnderground);
			TestFalse(Which + TEXT("is inside out"), bInsideOut);
		}
	});

	for (int32 Type = 0; Type <= static_cast<int32>(ESkateparkPart::Floor); ++Type)
	{
		FSkateparkPart Alone;
		Alone.Type = static_cast<ESkateparkPart>(Type);
		Alone.Length = Type == static_cast<int32>(ESkateparkPart::Bowl) ? 1800. : 900.;
		Alone.Width = 1200.;
		const FSkateparkGeometry Geometry = Shape({ Alone });
		for (int32 Surface = 0; Surface < UE_ARRAY_COUNT(Geometry.Surfaces); ++Surface)
		{
			const FSkateparkMesh& Mesh = Geometry.Surfaces[Surface];
			for (int32 Index = 0; Index < Mesh.Triangles.Num(); Index += 3)
			{
				const int32 A = Mesh.Triangles[Index], B = Mesh.Triangles[Index + 1], C = Mesh.Triangles[Index + 2];
				const FVector Facing = FVector::CrossProduct(Mesh.Positions[C] - Mesh.Positions[A], Mesh.Positions[B] - Mesh.Positions[A]).GetSafeNormal();
				if (FVector::DotProduct(Facing, Mesh.Normals[A] + Mesh.Normals[B] + Mesh.Normals[C]) < -0.1)
				{
					AddError(FString::Printf(TEXT("%s faces inwards at %s, surface %d"), *UEnum::GetValueAsString(Alone.Type), *Mesh.Positions[A].ToString(), Surface));
					break;
				}
			}
		}
	}

	// Ramps start level with the floor and bend a little at a time
	FSkateparkPart Part;
	Part.Type = ESkateparkPart::QuarterPipe;
	Part.Height = 150.;
	Part.Length = FSkateparkGeometry::GetNeededLength(Part);
	const FSkateparkGeometry Ramp = Shape({ Part });
	const FSkateparkMesh& Concrete = Ramp.Surfaces[static_cast<int32>(ESkateparkSurface::Concrete)];
	double Highest = 0., Steepest = 1., Lowest = 1.;
	for (int32 Index = 0; Index < Concrete.Positions.Num() && Concrete.Positions[Index].Y < -0.49 * Part.Width && Concrete.Positions[Index].Z < Part.Height - 0.01; ++Index)
	{
		Lowest = Index == 0 ? Concrete.Normals[0].Z : Lowest;
		Steepest = Concrete.Normals[Index].Z;
		Highest = Concrete.Positions[Index].Z;
	}
	TestTrue(TEXT("The ramp starts flat"), Lowest > 0.999);
	TestTrue(TEXT("It is steep at the top"), Steepest < 0.35 && Highest > 130.);
	TestEqual(TEXT("One edge along the top"), Ramp.Edges.Num(), 1);
	TestTrue(TEXT("It is at the top"), Ramp.Edges.Num() == 1 && FMath::IsNearlyEqual(Ramp.Edges[0].Start.Z, Part.Height, 1.5));

	// A roll-in goes from the floor to its platform without a corner that lifts wheels off
	FSkateparkPart High;
	High.Type = ESkateparkPart::RollIn;
	High.Height = 300.;
	High.Angle = 38.;
	High.Width = 430.;
	High.Length = FSkateparkGeometry::GetNeededLength(High);
	const FSkateparkGeometry RollIn = Shape({ High });
	const FSkateparkMesh& Slope = RollIn.Surfaces[static_cast<int32>(ESkateparkSurface::Concrete)];
	double Sharpest = 1., Reached = 0.;
	for (int32 Index = 1; Reached < High.Height - 0.01 && Index < Slope.Positions.Num(); ++Index)
	{
		Sharpest = FMath::Min(Sharpest, FVector::DotProduct(Slope.Normals[Index - 1], Slope.Normals[Index]));
		Reached = Slope.Positions[Index].Z;
	}
	TestTrue(TEXT("The roll-in starts flat"), Slope.Normals[0].Z > 0.999);
	TestTrue(TEXT("It bends a little at a time"), Sharpest > 0.99);
	TestTrue(TEXT("It ends at its platform"), FMath::IsNearlyEqual(Reached, High.Height, 0.1));

	// The wooden one is all wood but for its pipes, and fits on its ground
	FSkateparkPart Wooden;
	Wooden.Type = ESkateparkPart::MiniRamp;
	Wooden.Length = FSkateparkGeometry::GetNeededLength(Wooden);
	const FSkateparkGeometry MiniRamp = Shape({ Wooden });
	TestEqual(TEXT("No concrete in a wooden ramp"), MiniRamp.Surfaces[static_cast<int32>(ESkateparkSurface::Concrete)].Triangles.Num(), 0);
	TestEqual(TEXT("A pipe on both sides"), MiniRamp.Edges.Num(), 2);
	const FBox Space(MiniRamp.Surfaces[static_cast<int32>(ESkateparkSurface::Wood)].Positions);
	constexpr double Over = 6.;
	TestTrue(TEXT("The wooden ramp fits on its ground"), Space.Max.X - Space.Min.X < Wooden.Length + Over && FMath::Abs(Space.GetCenter().X) < Over && Space.GetSize().Y < Wooden.Width + Over);
	TestTrue(TEXT("It stands on the ground"), FMath::Abs(Space.Min.Z) < 0.01);
	TestTrue(TEXT("It has a fence on its deck"), Space.Max.Z > Wooden.Height + 100.);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkateparkCheckTest, "SkateparkGen.Check", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSkateparkCheckTest::RunTest(const FString& Parameters)
{
	int32 Wrong = 0;
	FString First;
	ForManyParks([&](const FSkateparkSettings& Settings, const TArray<FSkateparkPart>& Parts)
	{
		const TArray<FString> Problems = FSkateparkPlan::Check(Parts, Settings.Length, Settings.Width);
		if (!Problems.IsEmpty() && First.IsEmpty())
		{
			First = FString::Printf(TEXT("seed %d style %d: %s"), Settings.Seed, static_cast<int32>(Settings.Style), *Problems[0]);
		}
		Wrong += Problems.IsEmpty() ? 0 : 1;
	});
	TestEqual(TEXT("Made parks have nothing to warn of. First: ") + First, Wrong, 0);

	FSkateparkPart Box;
	Box.Type = ESkateparkPart::Funbox;
	Box.Length = 400.;
	Box.Width = 200.;
	FSkateparkPart Near = Box;
	Near.Location = FVector2D(399., 0.);
	TestEqual(TEXT("Parts that only touch are fine"), FSkateparkPlan::Check({ Box, Near }, 3000., 2000.).Num(), 0);
	Near.Location = FVector2D(300., 0.);
	TestEqual(TEXT("Parts that overlap are found"), FSkateparkPlan::Check({ Box, Near }, 3000., 2000.).Num(), 1);
	// Turned, the corner of one reaches into the other
	Near.Location = FVector2D(330., 150.);
	Near.Yaw = 45.;
	TestEqual(TEXT("A turned part that reaches in is found"), FSkateparkPlan::Check({ Box, Near }, 3000., 2000.).Num(), 1);
	// Their boxes along the park overlap, but the parts themselves don't
	Near.Location = FVector2D(400., 200.);
	TestEqual(TEXT("A turned part is checked by its real corners"), FSkateparkPlan::Check({ Box, Near }, 3000., 2000.).Num(), 0);
	Near.Location = FVector2D(1400., 0.);
	Near.Yaw = 0.;
	TestEqual(TEXT("A part over the edge is found"), FSkateparkPlan::Check({ Box, Near }, 3000., 2000.).Num(), 1);
	FSkateparkPart Floor = Box;
	Floor.Type = ESkateparkPart::Floor;
	Floor.Length = 1000.;
	TestEqual(TEXT("Parts may stand on a floor"), FSkateparkPlan::Check({ Floor, Box }, 3000., 2000.).Num(), 0);
	return true;
}

#endif
