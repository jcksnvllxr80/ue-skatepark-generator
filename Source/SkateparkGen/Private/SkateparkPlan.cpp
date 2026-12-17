#include "SkateparkPlan.h"

#include "SkateparkGeometry.h"

namespace
{
	/** Bare floor along the sides of the park */
	constexpr double Border = 120.;

	struct FPlanner
	{
		explicit FPlanner(const FSkateparkSettings& InSettings)
			: Settings(InSettings)
			, Random(HashCombineFast(GetTypeHash(InSettings.Seed), static_cast<uint32>(InSettings.Style) * 7919u + 17u))
			, Hard(FMath::Clamp(InSettings.Difficulty, 0., 1.))
			, Back(0.5 * InSettings.Length - Border)
			, Side(0.5 * InSettings.Width - Border)
		{
		}

		const FSkateparkSettings& Settings;
		FRandomStream Random;
		double Hard;

		/** How far the parts reach along and across */
		double Back;
		double Side;
		TArray<FSkateparkPart> Parts;

		double Between(const double Low, const double High)
		{
			return FMath::Lerp(Low, High, static_cast<double>(Random.FRand()));
		}

		bool Chance(const double Share)
		{
			return Random.FRand() < Share;
		}

		/** What suits the difficulty, give or take some */
		double ByLevel(const double Easy, const double Difficult)
		{
			return FMath::Lerp(Easy, Difficult, FMath::Clamp(Hard + Between(-0.2, 0.2), 0., 1.));
		}

		/** Ramps at one end of the park, all with their back on the same line. Gives how far they reach in. */
		double AddEnd(const bool bFar, const double From, const double To)
		{
			const double Way = bFar ? 1. : -1.;
			const double Height = FMath::RoundToDouble(ByLevel(80., 175.) / 5.) * 5.;
			const double Radius = FMath::Max(ByLevel(230., 200.), Height * 1.12);
			const double Angle = ByLevel(22., 34.);
			constexpr double Deck = 160., StairsWidth = 130.;

			FSkateparkPart Part;
			Part.Height = Height;
			Part.Radius = Radius;
			Part.Angle = Angle;
			Part.Deck = Deck;
			Part.Yaw = bFar ? 0. : 180.;
			double Deepest = 0.;
			const auto Put = [&](const ESkateparkPart Type, const double Start, const double End)
			{
				Part.Type = Type;
				Part.Width = End - Start;
				Part.Length = FSkateparkGeometry::GetNeededLength(Part);
				Part.Location = FVector2D(Way * (Back - 0.5 * Part.Length), 0.5 * (Start + End));
				Part.bPainted = Type != ESkateparkPart::Steps && Chance(0.3);
				Deepest = FMath::Max(Deepest, Part.Length);
				Parts.Add(Part);
			};

			// Steps up on one side, and one to three ramps in the rest
			const bool bStepsFirst = Chance(0.5);
			const double Start = bStepsFirst ? From + StairsWidth : From;
			const double End = bStepsFirst ? To : To - StairsWidth;
			Put(ESkateparkPart::Steps, bStepsFirst ? From : End, bStepsFirst ? Start : To);
			constexpr double LeastWidth = 380.;
			const int32 Most = FMath::Clamp(FMath::FloorToInt32((End - Start) / LeastWidth), 1, 3);
			const int32 Count = Random.RandRange(1, Most);
			bool bRound = Chance(0.7);
			double At = Start;
			for (int32 Index = 0; Index < Count; ++Index)
			{
				const double Left = End - At;
				const double Width = Index + 1 == Count ? Left : FMath::Clamp(Left / (Count - Index) * Between(0.8, 1.2), LeastWidth, Left - LeastWidth * (Count - Index - 1));
				Put(bRound ? ESkateparkPart::QuarterPipe : ESkateparkPart::Bank, At, At + Width);
				bRound = !bRound;
				At += Width;
			}
			return Deepest;
		}

		/** A round wall around one end. Gives how far it reaches in. */
		double AddOpenBowl(const bool bFar)
		{
			FSkateparkPart Part;
			Part.Type = ESkateparkPart::OpenBowl;
			Part.Height = FMath::RoundToDouble(ByLevel(90., 180.) / 5.) * 5.;
			Part.Radius = FMath::Max(ByLevel(230., 200.), Part.Height * 1.12);
			Part.Deck = 140.;
			Part.Width = 2. * Side;
			Part.Length = FSkateparkGeometry::GetRampLength(Part.Height, Part.Radius, 90.) + Part.Deck + Between(420., 560.);
			Part.Yaw = bFar ? 0. : 180.;
			Part.Location = FVector2D((bFar ? 1. : -1.) * (Back - 0.5 * Part.Length), 0.);
			Part.bPainted = Chance(0.4);
			Parts.Add(Part);
			return Part.Length;
		}

		/** Something to jump or grind on, no longer than this */
		FSkateparkPart MakeObstacle(const double Longest, const double Widest)
		{
			FSkateparkPart Part;
			Part.Radius = 170.;
			Part.Deck = 220.;
			Part.Angle = ByLevel(17., 27.);
			Part.bPainted = Chance(0.35);
			const double Kind = Random.FRand();
			if (Widest > 400. && Kind < 0.55)
			{
				Part.Type = Kind < 0.2 ? ESkateparkPart::Stairs : Kind < 0.36 ? ESkateparkPart::Funbox : ESkateparkPart::Pyramid;
				constexpr double HubbaWidth = 72.;
				if (Part.Type == ESkateparkPart::Stairs)
				{
					Part.Height = FMath::RoundToInt32(ByLevel(3., 6.4)) * FSkateparkGeometry::StepHeight;
					Part.Length = FSkateparkGeometry::GetNeededLength(Part);
					Part.Width = FMath::Min(Widest - HubbaWidth, 460.);
				}
				else
				{
					Part.Height = ByLevel(38., 75.);
					const double Slope = FSkateparkGeometry::GetRampLength(Part.Height, Part.Radius, Part.Angle);
					Part.Length = 2. * Slope + Between(170., 320.);
					Part.Width = Part.Type == ESkateparkPart::Pyramid ? FMath::Min(Widest, 2. * Slope + Between(120., 220.)) : FMath::Min(Widest, Between(300., 420.));
				}
				if (Part.Length <= Longest)
				{
					return Part;
				}
			}
			const double Small = Random.FRand();
			if (Small < 0.32)
			{
				Part.Type = ESkateparkPart::Ledge;
				Part.Height = ByLevel(28., 48.);
				Part.Width = Between(45., 90.);
				Part.Length = FMath::Min(Between(260., 460.), Longest);
			}
			else if (Small < 0.66)
			{
				Part.Type = ESkateparkPart::Rail;
				Part.Height = ByLevel(26., 52.);
				Part.Width = 20.;
				Part.Length = FMath::Min(Between(320., 520.), Longest);
			}
			else if (Small < 0.84)
			{
				Part.Type = ESkateparkPart::ManualPad;
				Part.Height = ByLevel(14., 24.);
				Part.Width = FMath::Min(Between(160., 260.), Widest);
				Part.Length = FMath::Min(Between(280., 440.), Longest);
			}
			else
			{
				Part.Type = ESkateparkPart::Kicker;
				Part.Height = ByLevel(28., 62.);
				Part.Width = Between(130., 200.);
				Part.Length = FSkateparkGeometry::GetNeededLength(Part);
			}
			return Part;
		}

		/** Fills the middle with lanes, with room to roll between everything in them */
		void AddLanes(const double From, const double To, const double Low, const double High)
		{
			// One or two wide ones for the big things, and narrow ones for rails and ledges
			const double Width = High - Low;
			constexpr double Narrow = 360., Wide = 600.;
			TArray<double> Lanes;
			double Left = Width;
			for (const int32 WideLanes = Width > 1900. ? 2 : 1; Left >= Narrow;)
			{
				const double Next = Lanes.Num() < WideLanes && Left >= Wide ? Wide : Narrow;
				Lanes.Add(Next);
				Left -= Next;
			}
			if (Lanes.IsEmpty())
			{
				return;
			}
			const double Extra = Left / Lanes.Num();
			for (int32 Index = Lanes.Num() - 1; Index > 0; --Index)
			{
				Lanes.Swap(Index, Random.RandRange(0, Index));
			}
			double Edge = Low;
			for (const double Lane : Lanes)
			{
				const double LaneWidth = Lane + Extra;
				const double Middle = Edge + 0.5 * LaneWidth;
				Edge += LaneWidth;
				constexpr double Past = 70.;
				const double RunUp = FMath::Lerp(470., 360., Hard);
				double At = From + RunUp * Between(0.85, 1.15);
				while (To - RunUp * 0.85 - At > 250.)
				{
					FSkateparkPart Part = MakeObstacle(To - RunUp * 0.85 - At, LaneWidth - 2. * Past);
					// Both ways are ridden
					Part.Yaw = Chance(0.5) ? 0. : 180.;
					const double Room = 0.5 * (LaneWidth - Part.Width) - Past;
					Part.Location = FVector2D(At + 0.5 * Part.Length, Middle + (Part.Width < 150. ? Between(-Room, Room) : 0.));
					Parts.Add(Part);
					At += Part.Length + RunUp * Between(0.9, 1.3);
				}
			}
		}

		void AddBowl(const double From, const double To)
		{
			FSkateparkPart Part;
			Part.Type = ESkateparkPart::Bowl;
			Part.Height = FMath::RoundToDouble(ByLevel(100., 190.) / 5.) * 5.;
			Part.Radius = FMath::Max(ByLevel(230., 200.), Part.Height * 1.1);
			Part.Deck = 140.;
			Part.Length = To - From;
			Part.Width = 2. * Side;
			Part.Yaw = 0.;
			Part.Location = FVector2D(0.5 * (From + To), 0.);
			Part.bPainted = Chance(0.5);
			Parts.Add(Part);
		}

		void AddHalfPipe(const double From, const double To)
		{
			FSkateparkPart Part;
			Part.Type = ESkateparkPart::HalfPipe;
			Part.Height = FMath::RoundToDouble(ByLevel(100., 190.) / 5.) * 5.;
			Part.Radius = FMath::Max(ByLevel(230., 200.), Part.Height * 1.1);
			Part.Deck = 140.;
			// It is ridden across the park
			Part.Yaw = 90.;
			const double Sides = 2. * (FSkateparkGeometry::GetRampLength(Part.Height, Part.Radius, 90.) + Part.Deck);
			Part.Length = FMath::Min(2. * Side, Sides + 420.);
			Part.Width = To - From;
			Part.Location = FVector2D(0.5 * (From + To), 0.);
			Part.bPainted = Chance(0.3);
			Parts.Add(Part);
		}

		/** The big things stand along one wall, and the line from roll-in to roll-in is beside them */
		void MakeIndoor()
		{
			constexpr double Gap = 10., StepsWidth = 130., RollInWidth = 300. + FSkateparkGeometry::RollInStairs, LeastQuarter = 250.;
			const double End = 0.5 * Settings.Length - Gap;
			const double Wall = 0.5 * Settings.Width - Gap;
			const double Column = FMath::Clamp(0.39 * Settings.Width, 520., 800.);
			const double Inner = Wall - Column;

			// Puts a part with its back at one end and one side on this line, and gives how far it reaches in
			const auto Put = [&](FSkateparkPart Part, const bool bFar, const double High)
			{
				Part.Length = Part.Length > 0. ? Part.Length : FSkateparkGeometry::GetNeededLength(Part);
				Part.Yaw = bFar ? 0. : 180.;
				Part.Location = FVector2D((bFar ? 1. : -1.) * (End - 0.5 * Part.Length), High - 0.5 * Part.Width);
				Parts.Add(Part);
				return Part.Length;
			};
			const auto Round = [](const double Size) { return FMath::RoundToDouble(Size / 5.) * 5.; };

			FSkateparkPart Pipe;
			Pipe.Type = ESkateparkPart::HalfPipe;
			Pipe.Height = Round(ByLevel(300., 360.));
			Pipe.Radius = 1.06 * Pipe.Height;
			Pipe.Deck = 150.;
			Pipe.Width = Column;
			Pipe.Length = 2. * (FSkateparkGeometry::GetRampLength(Pipe.Height, Pipe.Radius, 90.) + Pipe.Deck) + 440.;
			Pipe.bPainted = Chance(0.3);
			Put(Pipe, true, Wall);

			FSkateparkPart Steps = Pipe;
			Steps.Type = ESkateparkPart::Steps;
			Steps.Width = StepsWidth;
			Steps.Length = 0.;
			Steps.bPainted = false;
			Put(Steps, true, Inner);

			FSkateparkPart Mini;
			Mini.Type = ESkateparkPart::HalfPipe;
			Mini.Height = Round(ByLevel(90., 130.));
			Mini.Radius = ByLevel(210., 190.);
			Mini.Deck = 110.;
			Mini.Width = Column;
			Mini.Length = 2. * (FSkateparkGeometry::GetRampLength(Mini.Height, Mini.Radius, 90.) + Mini.Deck) + 280.;
			Mini.bPainted = Chance(0.3);
			constexpr double Passage = 350.;
			const bool bMini = 2. * End - Pipe.Length - Mini.Length >= Passage;
			if (bMini)
			{
				Put(Mini, false, Wall);
			}

			// A quarter pipe as high as the mini ramp, so that one can walk over to it, then the roll-in
			double Edge = Inner, Near = 0., Far = 0.;
			FSkateparkPart Quarter;
			Quarter.Height = Mini.Height;
			Quarter.Radius = Mini.Radius;
			Quarter.Deck = 160.;
			Quarter.Width = FMath::Min(Edge + Side - RollInWidth - StepsWidth, 460.);
			Quarter.Length = 0.;
			if (bMini && Quarter.Width >= LeastQuarter)
			{
				Near = Put(Quarter, false, Edge);
				Edge -= Quarter.Width;
				Steps.Height = Quarter.Height;
				Steps.Deck = Quarter.Deck;
				Near = FMath::Max(Near, Put(Steps, false, Edge));
				Edge -= StepsWidth;
			}
			FSkateparkPart RollIn;
			RollIn.Type = ESkateparkPart::RollIn;
			RollIn.Height = Round(ByLevel(260., 320.));
			RollIn.Radius = 260.;
			RollIn.Angle = ByLevel(34., 42.);
			RollIn.Deck = 180.;
			RollIn.Width = RollInWidth;
			RollIn.Length = 0.;
			RollIn.bPainted = Chance(0.5);
			Near = FMath::Max(Near, Put(RollIn, false, Edge));
			const double Middle = Edge - 0.5 * (RollInWidth - FSkateparkGeometry::RollInStairs);

			// A lower one the other way, with a quarter pipe beside it
			Edge = Inner - StepsWidth;
			constexpr double Clear = 150.;
			if (Middle > Edge - RollInWidth - Clear)
			{
				// No room for the line from the high one to pass it, so they are right across from each other
				Edge = FMath::Min(Edge, Middle + 0.5 * (RollInWidth - FSkateparkGeometry::RollInStairs) + FSkateparkGeometry::RollInStairs);
			}
			RollIn.Height = Round(ByLevel(170., 210.));
			RollIn.bPainted = !RollIn.bPainted;
			Far = Put(RollIn, true, Edge);
			Edge -= RollInWidth;
			Quarter.Height = Round(ByLevel(120., 180.));
			Quarter.Radius = FMath::Max(200., 1.12 * Quarter.Height);
			Quarter.Width = Edge + Side;
			if (Quarter.Width >= LeastQuarter)
			{
				Far = FMath::Max(Far, Put(Quarter, true, Edge));
			}

			// Between them a box to jump, right in front of the high one, and something to grind on both sides of it
			const double From = Near - End, To = End - Far;
			constexpr double RunUp = 350.;
			FSkateparkPart Box;
			Box.Type = ESkateparkPart::Funbox;
			Box.Height = ByLevel(50., 80.);
			Box.Radius = 170.;
			Box.Angle = ByLevel(18., 26.);
			Box.Width = 360.;
			Box.Length = 2. * FSkateparkGeometry::GetRampLength(Box.Height, Box.Radius, Box.Angle) + Between(200., 300.);
			Box.Location = FVector2D(0.5 * (From + To), Middle);
			Box.bPainted = Chance(0.5);
			if (To - From < Box.Length + 2. * RunUp)
			{
				return;
			}
			Parts.Add(Box);
			for (const bool bLow : { true, false })
			{
				const double Low = bLow ? -Side : Middle + 0.5 * Box.Width;
				const double High = bLow ? Middle - 0.5 * Box.Width : Inner - StepsWidth;
				constexpr double LeastRoom = 160.;
				if (High - Low < LeastRoom)
				{
					continue;
				}
				FSkateparkPart Grind;
				Grind.Type = bLow ? ESkateparkPart::Rail : ESkateparkPart::Ledge;
				Grind.Height = ByLevel(28., 48.);
				Grind.Width = Grind.Type == ESkateparkPart::Rail ? 20. : 60.;
				Grind.Length = Between(320., 460.);
				Grind.Location = FVector2D(Box.Location.X + (bLow ? -1. : 1.) * Between(0., 120.), 0.5 * (Low + High));
				Parts.Add(Grind);
			}
		}

		void Make()
		{
			const double Long = 2. * Back;
			switch (Settings.Style)
			{
			case ESkateparkStyle::Street:
			{
				const double Near = AddEnd(false, -Side, Side);
				const double Far = AddEnd(true, -Side, Side);
				AddLanes(-Back + Near, Back - Far, -Side, Side);
				break;
			}
			case ESkateparkStyle::Bowl:
			{
				// The bowl, a way past it, and a half pipe when there is room
				const double Whole = FMath::Clamp(0.5 * Long, 1500., 2400.);
				constexpr double Way = 350., HalfPipeWidth = 520.;
				AddBowl(Back - Whole, Back);
				double Start = -Back;
				if (Long - Whole > HalfPipeWidth + Way + 900.)
				{
					AddHalfPipe(Start, Start + HalfPipeWidth);
					Start += HalfPipeWidth + Way;
				}
				else
				{
					Start += AddEnd(false, -Side, Side);
				}
				AddLanes(Start, Back - Whole, -Side, Side);
				break;
			}
			case ESkateparkStyle::Mixed:
			{
				const double Near = AddEnd(false, -Side, Side);
				const double Far = AddOpenBowl(true);
				AddLanes(-Back + Near, Back - Far, -Side, Side);
				break;
			}
			case ESkateparkStyle::Indoor:
				MakeIndoor();
				break;
			}
		}
	};
}

TArray<FSkateparkPart> FSkateparkPlan::Make(const FSkateparkSettings& Settings)
{
	FPlanner Planner(Settings);
	Planner.Make();
	return MoveTemp(Planner.Parts);
}

namespace
{
	/** The corners of a part's ground, round its middle */
	TStaticArray<FVector2D, 4> Corners(const FSkateparkPart& Part)
	{
		const FVector2D Half(0.5 * Part.Length, 0.5 * Part.Width);
		const double Turn = FMath::DegreesToRadians(Part.Yaw);
		const FVector2D Along(FMath::Cos(Turn), FMath::Sin(Turn)), Across(-Along.Y, Along.X);
		TStaticArray<FVector2D, 4> Out;
		Out[0] = Part.Location + Along * Half.X + Across * Half.Y;
		Out[1] = Part.Location - Along * Half.X + Across * Half.Y;
		Out[2] = Part.Location - Along * Half.X - Across * Half.Y;
		Out[3] = Part.Location + Along * Half.X - Across * Half.Y;
		return Out;
	}

	/** How far two turned rectangles reach into each other, the least along any of their sides; 0 or less when they don't */
	double Overlap(const TStaticArray<FVector2D, 4>& A, const TStaticArray<FVector2D, 4>& B)
	{
		double Least = TNumericLimits<double>::Max();
		for (const TStaticArray<FVector2D, 4>* Box : { &A, &B })
		{
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const FVector2D Axis = ((*Box)[Side + 1] - (*Box)[Side]).GetSafeNormal();
				double MinA = TNumericLimits<double>::Max(), MaxA = -MinA, MinB = MinA, MaxB = -MinA;
				for (int32 Corner = 0; Corner < 4; ++Corner)
				{
					const double OnA = FVector2D::DotProduct(A[Corner], Axis), OnB = FVector2D::DotProduct(B[Corner], Axis);
					MinA = FMath::Min(MinA, OnA);
					MaxA = FMath::Max(MaxA, OnA);
					MinB = FMath::Min(MinB, OnB);
					MaxB = FMath::Max(MaxB, OnB);
				}
				Least = FMath::Min(Least, FMath::Min(MaxA, MaxB) - FMath::Max(MinA, MinB));
			}
		}
		return Least;
	}

	FString Name(const FSkateparkPart& Part, const int32 Index)
	{
		return FString::Printf(TEXT("%s %d"), *StaticEnum<ESkateparkPart>()->GetDisplayNameTextByValue(static_cast<int64>(Part.Type)).ToString(), Index + 1);
	}
}

TArray<FString> FSkateparkPlan::Check(const TArray<FSkateparkPart>& Parts, const double Length, const double Width)
{
	// Parts that only touch are fine
	constexpr double Allowed = 2.;
	TArray<FString> Problems;
	TArray<TStaticArray<FVector2D, 4>> Ground;
	for (const FSkateparkPart& Part : Parts)
	{
		Ground.Add(Corners(Part));
	}
	const FVector2D Half(0.5 * Length, 0.5 * Width);
	for (int32 Index = 0; Index < Parts.Num(); ++Index)
	{
		double Out = 0.;
		for (const FVector2D& Corner : Ground[Index])
		{
			Out = FMath::Max3(Out, FMath::Abs(Corner.X) - Half.X, FMath::Abs(Corner.Y) - Half.Y);
		}
		if (Out > Allowed)
		{
			Problems.Add(FString::Printf(TEXT("%s sticks out %.0f cm over the edge of the floor"), *Name(Parts[Index], Index), Out));
		}
		if (Parts[Index].Type == ESkateparkPart::Floor)
		{
			continue;
		}
		for (int32 Other = Index + 1; Other < Parts.Num(); ++Other)
		{
			const double Into = Parts[Other].Type == ESkateparkPart::Floor ? 0. : Overlap(Ground[Index], Ground[Other]);
			if (Into > Allowed)
			{
				Problems.Add(FString::Printf(TEXT("%s and %s overlap by %.0f cm"), *Name(Parts[Index], Index), *Name(Parts[Other], Other), Into));
			}
		}
	}
	return Problems;
}
