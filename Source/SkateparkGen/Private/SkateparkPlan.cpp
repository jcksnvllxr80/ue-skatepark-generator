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
