#include "SkateparkGeometry.h"

namespace
{
	constexpr double CopingRadius = 3.;

	/** How far the pipe stands out of the ramp and the deck */
	constexpr double CopingOut = 0.8;

	/** Metal angle along the edges of ledges */
	constexpr double EdgeMetal = 5.;

	FVector To3D(const FVector2D& Flat, const double Z)
	{
		return FVector(Flat, Z);
	}

	/** The way out of a profile that goes over the top from front to back */
	FVector2D Outward(const FVector2D& Along)
	{
		return FVector2D(-Along.Y, Along.X).GetSafeNormal();
	}

	double LipAngle(const double Height, const double Radius)
	{
		return FMath::Acos(FMath::Clamp(1. - Height / Radius, -0.05, 1.));
	}
}

FBox2D FSkateparkPart::GetBounds() const
{
	const FVector2D Half(0.5 * Length, 0.5 * Width);
	const double Turn = FMath::DegreesToRadians(Yaw);
	const double C = FMath::Abs(FMath::Cos(Turn)), S = FMath::Abs(FMath::Sin(Turn));
	const FVector2D Turned(Half.X * C + Half.Y * S, Half.X * S + Half.Y * C);
	return FBox2D(Location - Turned, Location + Turned);
}

double FSkateparkGeometry::GetRampLength(const double Height, const double Radius, const double SteepestDegrees)
{
	const double Lip = LipAngle(Height, Radius);
	const double Steepest = FMath::DegreesToRadians(SteepestDegrees);
	if (Lip <= Steepest)
	{
		return Radius * FMath::Sin(Lip);
	}
	return Radius * FMath::Sin(Steepest) + (Height - Radius * (1. - FMath::Cos(Steepest))) / FMath::Tan(Steepest);
}

double FSkateparkGeometry::GetNeededLength(const FSkateparkPart& Part)
{
	const double Round = GetRampLength(Part.Height, Part.Radius, 90.);
	const double Flat = GetRampLength(Part.Height, Part.Radius, Part.Angle);
	switch (Part.Type)
	{
	case ESkateparkPart::QuarterPipe:
		return Round + Part.Deck;
	case ESkateparkPart::Bank:
		return Flat + Part.Deck;
	case ESkateparkPart::Kicker:
		return Flat;
	case ESkateparkPart::Stairs:
		return Flat + Part.Deck + FMath::Max(FMath::RoundToInt32(Part.Height / StepHeight) - 1, 1) * StepLength;
	case ESkateparkPart::Steps:
		return FMath::CeilToInt32(Part.Height / StepHeight) * StepLength + Part.Deck;
	default:
		return 0.;
	}
}

FSkateparkGeometry::FStrip FSkateparkGeometry::Ramp(const double Height, const double Radius, const double SteepestDegrees, const double Start)
{
	FStrip Strip;
	Strip.WearEnd = 0.6f;
	const double Lip = LipAngle(Height, Radius);
	const double Steepest = FMath::DegreesToRadians(SteepestDegrees);
	const double Last = FMath::Min(Lip, Steepest);
	// Fine enough that wheels don't feel the corners
	constexpr double Finest = 3.;
	const int32 Parts = FMath::Max(FMath::CeilToInt32(FMath::RadiansToDegrees(Last) / Finest), 2);
	for (int32 Part = 0; Part <= Parts; ++Part)
	{
		const double Angle = Last * Part / Parts;
		Strip.Points.Emplace(Start + Radius * FMath::Sin(Angle), Radius * (1. - FMath::Cos(Angle)));
	}
	if (Lip > Steepest)
	{
		Strip.Points.Emplace(Start + GetRampLength(Height, Radius, SteepestDegrees), Height);
	}
	else
	{
		Strip.Points.Last().Y = Height;
	}
	return Strip;
}

FSkateparkGeometry::FStrip FSkateparkGeometry::Line(const FVector2D& From, const FVector2D& To, const ESkateparkSurface Surface, const float WearStart, const float WearEnd)
{
	FStrip Strip;
	Strip.Points = { From, To };
	Strip.Surface = Surface;
	Strip.WearStart = WearStart;
	Strip.WearEnd = WearEnd;
	return Strip;
}

FSkateparkGeometry::FStrip FSkateparkGeometry::Mirrored(const FStrip& Strip, const double Around)
{
	FStrip Other = Strip;
	Algo::Reverse(Other.Points);
	for (FVector2D& Point : Other.Points)
	{
		Point.X = 2. * Around - Point.X;
	}
	Swap(Other.WearStart, Other.WearEnd);
	return Other;
}

FSkateparkGeometry::FPath FSkateparkGeometry::Across(const double X, const double Width, const bool bBackwards)
{
	const FVector2D Out(bBackwards ? -1. : 1., 0.);
	return { { FVector2D(X, -0.5 * Width), Out }, { FVector2D(X, 0.5 * Width), Out } };
}

FSkateparkGeometry::FPath FSkateparkGeometry::RoundedBox(const double Length, const double Width, const double CornerRadius, const bool bOpenFront)
{
	const double X = 0.5 * Length - CornerRadius;
	const double Y = 0.5 * Width - CornerRadius;
	FPath Path;
	const auto Corner = [&Path, CornerRadius](const double CornerX, const double CornerY, const double From)
	{
		constexpr int32 Parts = 20;
		for (int32 Part = 0; Part <= Parts; ++Part)
		{
			const double Angle = FMath::DegreesToRadians(From + 90. * Part / Parts);
			const FVector2D Out(FMath::Cos(Angle), FMath::Sin(Angle));
			Path.Add({ FVector2D(CornerX, CornerY) + Out * CornerRadius, Out });
		}
	};
	if (bOpenFront)
	{
		// From the front along one side, round the back and to the front again
		Path.Add({ FVector2D(-0.5 * Length, -0.5 * Width), FVector2D(0., -1.) });
		Corner(X, -Y, -90.);
		Corner(X, Y, 0.);
		Path.Add({ FVector2D(-0.5 * Length, 0.5 * Width), FVector2D(0., 1.) });
		return Path;
	}
	Corner(X, -Y, -90.);
	Corner(X, Y, 0.);
	Corner(-X, Y, 90.);
	Corner(-X, -Y, 180.);
	return Path;
}

void FSkateparkGeometry::AddQuad(const ESkateparkSurface Surface, const FVector (&Corners)[4], const FVector2D (&UVs)[4], const FVector& Normal, const float Wear, const bool bPainted)
{
	FSkateparkMesh& Mesh = Surfaces[static_cast<int32>(Surface)];
	const int32 First = Mesh.Positions.Num();
	const FVector Out = Frame.TransformVectorNoScale(Normal);
	for (int32 Corner = 0; Corner < 4; ++Corner)
	{
		Mesh.Positions.Add(Frame.TransformPosition(Corners[Corner]));
		Mesh.Normals.Add(Out);
		Mesh.Tangents.Add(Frame.TransformVectorNoScale((Corners[1] - Corners[0]).GetSafeNormal()));
		Mesh.UVs.Add(UVs[Corner]);
		const double Low = FMath::Abs(Normal.Z) < 0.5 ? FMath::Clamp(1. - Corners[Corner].Z / 60., 0., 1.) : 0.;
		Mesh.Colors.Add(FColor(FMath::RoundToInt32(Wear * 255.f), FMath::RoundToInt32(Low * 255.), Variation, bPainted ? 255 : 0));
	}
	// Either half can be empty
	const FVector Facing = FVector::CrossProduct(Corners[2] - Corners[0], Corners[1] - Corners[0]) + FVector::CrossProduct(Corners[3] - Corners[0], Corners[2] - Corners[0]);
	if (FVector::DotProduct(Facing, Normal) >= 0.)
	{
		Mesh.Triangles.Append({ First, First + 1, First + 2, First, First + 2, First + 3 });
	}
	else
	{
		Mesh.Triangles.Append({ First, First + 2, First + 1, First, First + 3, First + 2 });
	}
}

void FSkateparkGeometry::Sweep(const FPath& Path, const bool bClosed, const FProfile& Profile, const bool bCaps)
{
	const int32 Stations = Path.Num() + (bClosed ? 1 : 0);
	double Down = 0.;
	for (const FStrip& Strip : Profile)
	{
		FSkateparkMesh& Mesh = Surfaces[static_cast<int32>(Strip.Surface)];
		const int32 Rows = Strip.Points.Num();
		TArray<FVector2D> Ways;
		TArray<double> Lengths;
		double Total = 0.;
		for (int32 Row = 0; Row < Rows; ++Row)
		{
			const FVector2D Before = Row > 0 ? (Strip.Points[Row] - Strip.Points[Row - 1]).GetSafeNormal() : FVector2D::ZeroVector;
			const FVector2D After = Row + 1 < Rows ? (Strip.Points[Row + 1] - Strip.Points[Row]).GetSafeNormal() : FVector2D::ZeroVector;
			Ways.Add(Outward(Before + After));
			Total += Row > 0 ? FVector2D::Distance(Strip.Points[Row], Strip.Points[Row - 1]) : 0.;
			Lengths.Add(Total);
		}
		const int32 First = Mesh.Positions.Num();
		double Sideways = 0.;
		for (int32 Index = 0; Index < Stations; ++Index)
		{
			const FStation& Station = Path[Index % Path.Num()];
			const FStation& Before = Path[FMath::Max(Index - 1, 0)];
			const FStation& After = Path[(Index + 1) % Path.Num()];
			Sideways += Index > 0 ? FVector2D::Distance(Station.At + Station.Out * Strip.Points.Last().X, Before.At + Before.Out * Strip.Points.Last().X) : 0.;
			const FVector2D Way = Index + 1 < Stations ? After.At + After.Out - Station.At - Station.Out : Station.At + Station.Out - Before.At - Before.Out;
			const FVector Tangent = Frame.TransformVectorNoScale(To3D(Way.GetSafeNormal(), 0.));
			for (int32 Row = 0; Row < Rows; ++Row)
			{
				const FVector2D& Point = Strip.Points[Row];
				Mesh.Positions.Add(Frame.TransformPosition(To3D(Station.At + Station.Out * Point.X, Point.Y)));
				Mesh.Normals.Add(Frame.TransformVectorNoScale(To3D(Station.Out * Ways[Row].X, Ways[Row].Y)));
				Mesh.Tangents.Add(Tangent);
				Mesh.UVs.Emplace(Sideways / 100., (Down + Lengths[Row]) / 100.);
				const double Wear = FMath::Lerp(Strip.WearStart, Strip.WearEnd, Total > 0. ? FMath::Cube(Lengths[Row] / Total) : 0.);
				const double Low = FMath::Abs(Ways[Row].Y) < 0.3 ? FMath::Clamp(1. - Point.Y / 60., 0., 1.) : 0.;
				Mesh.Colors.Add(FColor(FMath::RoundToInt32(Wear * 255.), FMath::RoundToInt32(Low * 255.), Variation, Strip.bPainted ? 255 : 0));
			}
		}
		Down += Total;
		for (int32 Index = 0; Index + 1 < Stations; ++Index)
		{
			for (int32 Row = 0; Row + 1 < Rows; ++Row)
			{
				const int32 A = First + Index * Rows + Row;
				const int32 B = A + 1, C = A + Rows, D = C + 1;
				const auto Add = [&Mesh](const int32 I, const int32 J, const int32 K)
				{
					const FVector Facing = FVector::CrossProduct(Mesh.Positions[K] - Mesh.Positions[I], Mesh.Positions[J] - Mesh.Positions[I]);
					if (Facing.SizeSquared() < 1e-6)
					{
						return;
					}
					const bool bOut = FVector::DotProduct(Facing, Mesh.Normals[I] + Mesh.Normals[J] + Mesh.Normals[K]) > 0.;
					Mesh.Triangles.Append({ I, bOut ? J : K, bOut ? K : J });
				};
				Add(A, B, D);
				Add(A, D, C);
			}
		}
	}
	if (!bCaps || bClosed)
	{
		return;
	}
	for (const int32 End : { 0, Path.Num() - 1 })
	{
		const FStation& Station = Path[End];
		const FStation& Inner = Path[End == 0 ? 1 : End - 1];
		const FVector Out = To3D((Station.At - Inner.At).GetSafeNormal(), 0.);
		for (const FStrip& Strip : Profile)
		{
			for (int32 Row = 0; Row + 1 < Strip.Points.Num(); ++Row)
			{
				const FVector2D& P = Strip.Points[Row];
				const FVector2D& Q = Strip.Points[Row + 1];
				if (FMath::Abs(Q.X - P.X) < 0.01 || FMath::Max(P.Y, Q.Y) < 0.01)
				{
					continue;
				}
				const FVector2D From = Station.At + Station.Out * P.X, To = Station.At + Station.Out * Q.X;
				AddQuad(ESkateparkSurface::Concrete, { To3D(From, 0.), To3D(To, 0.), To3D(To, Q.Y), To3D(From, P.Y) },
					{ FVector2D(P.X, 0.) / 100., FVector2D(Q.X, 0.) / 100., FVector2D(Q.X, -Q.Y) / 100., FVector2D(P.X, -P.Y) / 100. }, Out, 0.f);
			}
		}
	}
}

void FSkateparkGeometry::AddBlock(const double X0, const double X1, const double Z0, const double Z1, const double Y0, const double Y1, const double EdgeWidth)
{
	const FVector Way = FVector(X1 - X0, 0., Z1 - Z0).GetSafeNormal();
	const FVector Over(-Way.Z, 0., Way.X);
	const double Long = FVector2D(X1 - X0, Z1 - Z0).Size();
	const auto Top = [&](const double From, const double To, const ESkateparkSurface Surface, const float Wear)
	{
		AddQuad(Surface, { FVector(X0, From, Z0), FVector(X1, From, Z1), FVector(X1, To, Z1), FVector(X0, To, Z0) },
			{ FVector2D(0., From) / 100., FVector2D(Long, From) / 100., FVector2D(Long, To) / 100., FVector2D(0., To) / 100. }, Over, Wear);
	};
	Top(Y0 + EdgeWidth, Y1 - EdgeWidth, ESkateparkSurface::Concrete, 0.2f);
	for (const double Side : { -1., 1. })
	{
		const double Y = Side < 0. ? Y0 : Y1;
		if (EdgeWidth > 0.)
		{
			Top(FMath::Min(Y, Y - Side * EdgeWidth), FMath::Max(Y, Y - Side * EdgeWidth), ESkateparkSurface::Metal, 1.f);
			AddQuad(ESkateparkSurface::Metal, { FVector(X0, Y, Z0 - EdgeWidth), FVector(X1, Y, Z1 - EdgeWidth), FVector(X1, Y, Z1), FVector(X0, Y, Z0) },
				{ FVector2D(0., EdgeWidth) / 100., FVector2D(Long, EdgeWidth) / 100., FVector2D(Long, 0.) / 100., FVector2D(0., 0.) / 100. }, FVector(0., Side, 0.), 1.f);
		}
		AddQuad(ESkateparkSurface::Concrete, { FVector(X0, Y, 0.), FVector(X1, Y, 0.), FVector(X1, Y, Z1 - EdgeWidth), FVector(X0, Y, Z0 - EdgeWidth) },
			{ FVector2D(X0, 0.) / 100., FVector2D(X1, 0.) / 100., FVector2D(X1, -Z1) / 100., FVector2D(X0, -Z0) / 100. }, FVector(0., Side, 0.), 0.1f);
	}
	for (const double Side : { -1., 1. })
	{
		const double X = Side < 0. ? X0 : X1;
		const double Z = Side < 0. ? Z0 : Z1;
		AddQuad(ESkateparkSurface::Concrete, { FVector(X, Y0, 0.), FVector(X, Y1, 0.), FVector(X, Y1, Z), FVector(X, Y0, Z) },
			{ FVector2D(Y0, 0.) / 100., FVector2D(Y1, 0.) / 100., FVector2D(Y1, -Z) / 100., FVector2D(Y0, -Z) / 100. }, FVector(Side, 0., 0.), 0.1f);
	}
}

void FSkateparkGeometry::AddTube(const TArray<FVector>& Line, const bool bClosed, const double TubeRadius)
{
	constexpr int32 Sides = 12;
	FSkateparkMesh& Mesh = Surfaces[static_cast<int32>(ESkateparkSurface::Metal)];
	const int32 Stations = Line.Num() + (bClosed ? 1 : 0);
	const int32 First = Mesh.Positions.Num();
	const FColor Color(160, 0, Variation, 0);
	double Along = 0.;
	for (int32 Index = 0; Index < Stations; ++Index)
	{
		const int32 Count = Line.Num();
		const FVector& At = Line[Index % Count];
		const FVector& Before = bClosed ? Line[(Index + Count - 1) % Count] : Line[FMath::Max(Index - 1, 0)];
		const FVector& After = bClosed ? Line[(Index + 1) % Count] : Line[FMath::Min(Index + 1, Count - 1)];
		const FVector Way = ((At - Before).GetSafeNormal() + (After - At).GetSafeNormal()).GetSafeNormal();
		const FVector Side = FVector::CrossProduct(FMath::Abs(Way.Z) > 0.9 ? FVector::ForwardVector : FVector::UpVector, Way).GetSafeNormal();
		const FVector Up = FVector::CrossProduct(Way, Side);
		Along += Index > 0 ? FVector::Distance(At, Line[Index - 1]) : 0.;
		for (int32 Corner = 0; Corner <= Sides; ++Corner)
		{
			const double Angle = UE_DOUBLE_TWO_PI * Corner / Sides;
			const FVector Out = Side * FMath::Cos(Angle) + Up * FMath::Sin(Angle);
			Mesh.Positions.Add(Frame.TransformPosition(At + Out * TubeRadius));
			Mesh.Normals.Add(Frame.TransformVectorNoScale(Out));
			Mesh.Tangents.Add(Frame.TransformVectorNoScale(Way));
			Mesh.UVs.Emplace(Along / 100., UE_DOUBLE_TWO_PI * TubeRadius * Corner / Sides / 100.);
			Mesh.Colors.Add(Color);
		}
	}
	for (int32 Index = 0; Index + 1 < Stations; ++Index)
	{
		for (int32 Corner = 0; Corner < Sides; ++Corner)
		{
			const int32 A = First + Index * (Sides + 1) + Corner;
			const int32 B = A + 1, C = A + Sides + 1, D = C + 1;
			Mesh.Triangles.Append({ A, D, B, A, C, D });
		}
	}
	if (bClosed)
	{
		return;
	}
	for (const int32 End : { 0, Line.Num() - 1 })
	{
		const FVector Out = Frame.TransformVectorNoScale((Line[End] - Line[End == 0 ? 1 : End - 1]).GetSafeNormal());
		const int32 Ring = First + End * (Sides + 1);
		const int32 Cap = Mesh.Positions.Num();
		for (int32 Corner = 0; Corner < Sides; ++Corner)
		{
			Mesh.Positions.Add(FVector(Mesh.Positions[Ring + Corner]));
			Mesh.Normals.Add(Out);
			Mesh.Tangents.Add(FVector::CrossProduct(Out, FVector::UpVector).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector));
			Mesh.UVs.Add(FVector2D(Mesh.UVs[Ring + Corner]));
			Mesh.Colors.Add(Color);
		}
		for (int32 Corner = 1; Corner + 1 < Sides; ++Corner)
		{
			Mesh.Triangles.Append({ Cap, End == 0 ? Cap + Corner : Cap + Corner + 1, End == 0 ? Cap + Corner + 1 : Cap + Corner });
		}
	}
}

void FSkateparkGeometry::AddPost(const FVector& Top, const double Bottom, const double PostRadius)
{
	AddTube({ Top, FVector(Top.X, Top.Y, Bottom) }, false, PostRadius);
	// The plate it is bolted down with
	constexpr double Half = 7.;
	const double Z = Bottom + 0.8;
	AddQuad(ESkateparkSurface::Metal, { FVector(Top.X - Half, Top.Y - Half, Z), FVector(Top.X + Half, Top.Y - Half, Z), FVector(Top.X + Half, Top.Y + Half, Z), FVector(Top.X - Half, Top.Y + Half, Z) },
		{ FVector2D(0., 0.), FVector2D(0.14, 0.), FVector2D(0.14, 0.14), FVector2D(0., 0.14) }, FVector::UpVector, 0.3f);
}

void FSkateparkGeometry::AddRail(const FVector& Start, const FVector& End, const double BottomStart, const double BottomEnd)
{
	constexpr double RailRadius = 2.6, Between = 170.;
	const FVector Down(0., 0., RailRadius);
	AddTube({ Start - Down, End - Down }, false, RailRadius);
	const double Long = FVector::Dist2D(Start, End);
	const int32 Posts = FMath::Max(FMath::RoundToInt32(Long / Between) + 1, 2);
	const double Inset = FMath::Min(25., 0.2 * Long) / Long;
	for (int32 Post = 0; Post < Posts; ++Post)
	{
		const double Share = FMath::Lerp(Inset, 1. - Inset, static_cast<double>(Post) / (Posts - 1));
		AddPost(FMath::Lerp(Start, End, Share) - Down, FMath::Lerp(BottomStart, BottomEnd, Share), 2.);
	}
	AddEdge(Start, End, true);
}

void FSkateparkGeometry::AddGuard(const TArray<FVector>& Line, const bool bClosed)
{
	constexpr double High = 100., Pipe = 2.1, Between = 160.;
	for (const double Share : { 1., 0.52 })
	{
		TArray<FVector> Raised = Line;
		for (FVector& Point : Raised)
		{
			Point.Z += High * Share;
		}
		AddTube(Raised, bClosed, Share < 1. ? 0.75 * Pipe : Pipe);
	}
	double Since = Between;
	const int32 Last = bClosed ? Line.Num() : Line.Num() - 1;
	for (int32 Index = 0; Index < Last; ++Index)
	{
		const FVector& From = Line[Index];
		const FVector& To = Line[(Index + 1) % Line.Num()];
		const double Long = FVector::Distance(From, To);
		if (Long > Between)
		{
			const int32 Parts = FMath::CeilToInt32(Long / Between);
			for (int32 Part = 0; Part < Parts; ++Part)
			{
				const FVector At = FMath::Lerp(From, To, static_cast<double>(Part) / Parts);
				AddPost(At + FVector(0., 0., High), At.Z, Pipe);
			}
			Since = Long / Parts;
			continue;
		}
		if (Since >= 0.8 * Between)
		{
			AddPost(From + FVector(0., 0., High), From.Z, Pipe);
			Since = 0.;
		}
		Since += Long;
	}
	if (!bClosed)
	{
		AddPost(Line.Last() + FVector(0., 0., High), Line.Last().Z, Pipe);
	}
}

void FSkateparkGeometry::AddEdge(const FVector& Start, const FVector& End, const bool bMetal)
{
	Edges.Add({ Frame.TransformPosition(Start), Frame.TransformPosition(End), bMetal });
}

void FSkateparkGeometry::AddWall(const FVector& Middle, const FVector& Out, const double Width, const double Height)
{
	constexpr double LeastWidth = 160., LeastHeight = 70.;
	if (Width >= LeastWidth && Height >= LeastHeight)
	{
		Walls.Add({ FTransform(FRotationMatrix::MakeFromXZ(Out, FVector::UpVector).ToQuat(), Middle) * Frame, Width, Height });
	}
}

void FSkateparkGeometry::AddCoping(const FPath& Path, const bool bClosed, const double Lip, const double Height)
{
	TArray<FVector> Line;
	for (const FStation& Station : Path)
	{
		Line.Add(To3D(Station.At + Station.Out * (Lip + CopingRadius - CopingOut), Height - CopingRadius + CopingOut));
	}
	AddTube(Line, bClosed, CopingRadius);
	constexpr double LeastStraight = 100.;
	const int32 Last = bClosed ? Line.Num() : Line.Num() - 1;
	for (int32 Index = 0; Index < Last; ++Index)
	{
		const int32 Next = (Index + 1) % Line.Num();
		if (FVector2D::DotProduct(Path[Index].Out, Path[Next].Out) > 0.9999 && FVector::Distance(Line[Index], Line[Next]) > LeastStraight)
		{
			const FVector Up(0., 0., CopingRadius);
			AddEdge(Line[Index] + Up, Line[Next] + Up, true);
		}
	}
}

void FSkateparkGeometry::AddFloor(const double Length, const double Width, const double Depth)
{
	Frame = FTransform::Identity;
	Variation = 128;
	const double X = 0.5 * Length, Y = 0.5 * Width;
	AddQuad(ESkateparkSurface::Floor, { FVector(-X, -Y, 0.), FVector(X, -Y, 0.), FVector(X, Y, 0.), FVector(-X, Y, 0.) },
		{ FVector2D(-X, -Y) / 100., FVector2D(X, -Y) / 100., FVector2D(X, Y) / 100., FVector2D(-X, Y) / 100. }, FVector::UpVector, 0.f);

	// Slopes a little at the edge, to roll on from the ground around it
	const FPath Around = { { FVector2D(X, -Y), FVector2D(1., -1.) }, { FVector2D(X, Y), FVector2D(1., 1.) }, { FVector2D(-X, Y), FVector2D(-1., 1.) }, { FVector2D(-X, -Y), FVector2D(-1., -1.) } };
	for (int32 Side = 0; Side < Around.Num(); ++Side)
	{
		const FStation& From = Around[Side];
		const FStation& To = Around[(Side + 1) % Around.Num()];
		const FVector2D Way = (To.At - From.At).GetSafeNormal();
		const FVector2D Out(Way.Y, -Way.X);
		const double Long = FVector2D::Distance(From.At, To.At);
		constexpr double Apron = 60., Drop = 6.;
		const FVector A = To3D(From.At, 0.), B = To3D(To.At, 0.);
		const FVector C = To3D(To.At + To.Out * Apron, -Drop), D = To3D(From.At + From.Out * Apron, -Drop);
		AddQuad(ESkateparkSurface::Concrete, { A, B, C, D }, { FVector2D(0., 0.), FVector2D(Long / 100., 0.), FVector2D(Long / 100., Apron / 100.), FVector2D(0., Apron / 100.) },
			FVector(Out.X * Drop, Out.Y * Drop, Apron).GetSafeNormal(), 0.f);
		const FVector Deep(0., 0., Drop - Depth);
		AddQuad(ESkateparkSurface::Concrete, { D, C, C + Deep, D + Deep }, { FVector2D(0., 0.), FVector2D(Long / 100., 0.), FVector2D(Long / 100., Depth / 100.), FVector2D(0., Depth / 100.) }, To3D(Out, 0.), 0.f);
	}
}

void FSkateparkGeometry::AddPart(const FSkateparkPart& InPart)
{
	FSkateparkPart Part = InPart;
	Frame = FTransform(FRotator(0., Part.Yaw, 0.), FVector(Part.Location, 0.));
	Variation = static_cast<uint8>(GetTypeHash(FIntPoint(FMath::RoundToInt32(Part.Location.X), FMath::RoundToInt32(Part.Location.Y))) & 0xFF);
	const double X = 0.5 * Part.Length, Y = 0.5 * Part.Width;
	switch (Part.Type)
	{
	case ESkateparkPart::QuarterPipe:
		AddQuarterPipe(Part);
		break;
	case ESkateparkPart::HalfPipe:
		AddHalfPipe(Part);
		break;
	case ESkateparkPart::Bowl:
		AddBowl(Part, false);
		break;
	case ESkateparkPart::OpenBowl:
		AddBowl(Part, true);
		break;
	case ESkateparkPart::Bank:
		AddBank(Part);
		break;
	case ESkateparkPart::Funbox:
		AddFunbox(Part);
		break;
	case ESkateparkPart::Pyramid:
		AddPyramid(Part);
		break;
	case ESkateparkPart::Kicker:
		AddKicker(Part);
		break;
	case ESkateparkPart::Ledge:
	case ESkateparkPart::ManualPad:
		AddBlock(-X, X, Part.Height, Part.Height, -Y, Y, EdgeMetal);
		for (const double Side : { -Y, Y })
		{
			AddEdge(FVector(-X, Side, Part.Height), FVector(X, Side, Part.Height), true);
		}
		break;
	case ESkateparkPart::Stairs:
		AddStairs(Part);
		break;
	case ESkateparkPart::Rail:
		AddRail(FVector(-X, 0., Part.Height), FVector(X, 0., Part.Height), 0., 0.);
		break;
	case ESkateparkPart::Steps:
		AddSteps(-X, 0., Part.Width, Part.Height, X);
		break;
	}
	Frame = FTransform::Identity;
}

void FSkateparkGeometry::AddQuarterPipe(const FSkateparkPart& Part)
{
	const double Lip = GetRampLength(Part.Height, Part.Radius, 90.);
	const double Back = FMath::Max(Part.Length, Lip + 10.);
	const FPath Path = Across(-0.5 * Part.Length, Part.Width);
	FStrip Curve = Ramp(Part.Height, Part.Radius, 90., 0.);
	Curve.bPainted = Part.bPainted;
	Sweep(Path, false, { Curve, Line({ Lip, Part.Height }, { Back, Part.Height }), Line({ Back, Part.Height }, { Back, 0. }) }, true);
	AddCoping(Path, false, Lip, Part.Height);

	const double X = Back - 0.5 * Part.Length;
	const double Y = 0.5 * Part.Width - 6.;
	constexpr double NeedsGuard = 90.;
	if (Part.Height >= NeedsGuard && Back - Lip > 60.)
	{
		AddGuard({ FVector(X - 6., -Y, Part.Height), FVector(X - 6., Y, Part.Height) }, false);
	}
	AddWall(FVector(X, 0., 0.5 * Part.Height), FVector::ForwardVector, Part.Width, Part.Height);
}

void FSkateparkGeometry::AddHalfPipe(const FSkateparkPart& Part)
{
	const double Lip = GetRampLength(Part.Height, Part.Radius, 90.);
	FSkateparkPart Side = Part;
	Side.Length = Lip + Part.Deck;
	const FTransform Whole = Frame;
	for (const double Yaw : { 0., 180. })
	{
		Frame = FTransform(FRotator(0., Yaw, 0.), FVector((Yaw > 0. ? -1. : 1.) * 0.5 * (Part.Length - Side.Length), 0., 0.)) * Whole;
		AddQuarterPipe(Side);
	}
	Frame = Whole;
}

void FSkateparkGeometry::AddBowl(const FSkateparkPart& Part, const bool bOpen)
{
	const double Lip = GetRampLength(Part.Height, Part.Radius, 90.);
	const double Around = Lip + Part.Deck;
	constexpr double StairsWidth = 150.;
	const double StairsLength = bOpen ? 0. : FMath::CeilToInt32(Part.Height / StepHeight) * StepLength;

	// The flat bottom. The open side has no wall in front, and a closed bowl has its steps behind.
	const double Length = Part.Length - (bOpen ? Around : 2. * Around + StairsLength);
	const double Width = Part.Width - 2. * Around;
	const double Corner = FMath::Max(FMath::Min(FMath::Min(Length, Width) * 0.5 - 60., 160.), 20.);
	const FTransform Whole = Frame;
	Frame = FTransform(FVector(bOpen ? -0.5 * Around : -0.5 * StairsLength, 0., 0.)) * Whole;
	const FPath Path = RoundedBox(Length, Width, Corner, bOpen);

	FStrip Curve = Ramp(Part.Height, Part.Radius, 90., 0.);
	Curve.bPainted = Part.bPainted;
	Sweep(Path, !bOpen, { Curve, Line({ Lip, Part.Height }, { Around, Part.Height }), Line({ Around, Part.Height }, { Around, 0. }) }, true);
	AddCoping(Path, !bOpen, Lip, Part.Height);

	TArray<FVector> Fence;
	const double FenceOut = Around - 6.;
	for (const FStation& Station : Path)
	{
		const FVector At = To3D(Station.At + Station.Out * FenceOut, Part.Height);
		Fence.Add(At);
	}
	if (bOpen)
	{
		AddGuard(Fence, false);
	}
	else
	{
		// Open where the steps come up, at the back
		const double Back = 0.5 * Length + FenceOut;
		constexpr double Gap = 0.5 * StairsWidth + 6.;
		TArray<FVector> Open = { FVector(Back, Gap, Part.Height) };
		int32 First = 0;
		while (Path[First].Out.X < 0.9999)
		{
			++First;
		}
		for (int32 Index = 1; Index <= Fence.Num(); ++Index)
		{
			Open.Add(Fence[(First + Index) % Fence.Num()]);
		}
		Open.Add(FVector(Back, -Gap, Part.Height));
		AddGuard(Open, false);

		const FTransform Bowl = Frame;
		Frame = FTransform(FRotator(0., 180., 0.), FVector(0.5 * Length + Around, 0., 0.)) * Bowl;
		AddSteps(-StairsLength, 0., StairsWidth, Part.Height, 0.);
		Frame = Bowl;
	}
	const double Straight = Width - 2. * Corner;
	for (const double Side : { -1., 1. })
	{
		AddWall(FVector(0., Side * (0.5 * Width + Around), 0.5 * Part.Height), FVector(0., Side, 0.), Length - 2. * Corner, Part.Height);
	}
	if (bOpen)
	{
		AddWall(FVector(0.5 * Length + Around, 0., 0.5 * Part.Height), FVector::ForwardVector, Straight, Part.Height);
	}
	Frame = Whole;
}

void FSkateparkGeometry::AddBank(const FSkateparkPart& Part)
{
	const double Top = GetRampLength(Part.Height, Part.Radius, Part.Angle);
	const double Back = FMath::Max(Part.Length, Top + 10.);
	FStrip Slope = Ramp(Part.Height, Part.Radius, Part.Angle, 0.);
	Slope.bPainted = Part.bPainted;
	Sweep(Across(-0.5 * Part.Length, Part.Width), false,
		{ Slope, Line({ Top, Part.Height }, { Back, Part.Height }), Line({ Back, Part.Height }, { Back, 0. }) }, true);
	const double X = Back - 0.5 * Part.Length;
	const double Y = 0.5 * Part.Width - 6.;
	if (Part.Height >= 90. && Back - Top > 60.)
	{
		AddGuard({ FVector(X - 6., -Y, Part.Height), FVector(X - 6., Y, Part.Height) }, false);
	}
	AddWall(FVector(X, 0., 0.5 * Part.Height), FVector::ForwardVector, Part.Width, Part.Height);
}

void FSkateparkGeometry::AddFunbox(const FSkateparkPart& Part)
{
	const double Slope = GetRampLength(Part.Height, Part.Radius, Part.Angle);
	const double Length = FMath::Max(Part.Length, 2. * Slope + 60.);
	FStrip Up = Ramp(Part.Height, Part.Radius, Part.Angle, 0.);
	Up.bPainted = Part.bPainted;
	Sweep(Across(-0.5 * Length, Part.Width), false,
		{ Up, Line({ Slope, Part.Height }, { Length - Slope, Part.Height }), Mirrored(Up, 0.5 * Length) }, true);
	for (const double Side : { -1., 1. })
	{
		AddWall(FVector(0., Side * 0.5 * Part.Width, 0.5 * Part.Height), FVector(0., Side, 0.), Length - 2. * Slope, Part.Height);
	}

	// A rail or a ledge along one side of the top
	const double Flat = 0.5 * Length - Slope;
	constexpr double OnTop = 34.;
	const double Y = 0.5 * Part.Width - 35.;
	if (Variation & 1)
	{
		AddRail(FVector(-Flat, Y, Part.Height + OnTop), FVector(Flat, Y, Part.Height + OnTop), Part.Height, Part.Height);
	}
	else
	{
		AddBlock(-Flat, Flat, Part.Height + OnTop, Part.Height + OnTop, Y - 25., Y + 25., EdgeMetal);
		for (const double Edge : { -25., 25. })
		{
			AddEdge(FVector(-Flat, Y + Edge, Part.Height + OnTop), FVector(Flat, Y + Edge, Part.Height + OnTop), true);
		}
	}
}

void FSkateparkGeometry::AddPyramid(const FSkateparkPart& Part)
{
	const double Slope = GetRampLength(Part.Height, Part.Radius, Part.Angle);
	const double X = FMath::Max(0.5 * Part.Length - Slope, 30.);
	const double Y = FMath::Max(0.5 * Part.Width - Slope, 30.);
	AddQuad(ESkateparkSurface::Concrete, { FVector(-X, -Y, Part.Height), FVector(X, -Y, Part.Height), FVector(X, Y, Part.Height), FVector(-X, Y, Part.Height) },
		{ FVector2D(-X, -Y) / 100., FVector2D(X, -Y) / 100., FVector2D(X, Y) / 100., FVector2D(-X, Y) / 100. }, FVector::UpVector, 0.2f, Part.bPainted);
	// The corners are cut out of a cone, so that nothing is sharp
	FStrip Down = Mirrored(Ramp(Part.Height, Part.Radius, Part.Angle, 0.), 0.5 * Slope);
	Down.bPainted = Part.bPainted;
	Sweep(RoundedBox(2. * X, 2. * Y, 0., false), true, { Down }, false);
}

void FSkateparkGeometry::AddKicker(const FSkateparkPart& Part)
{
	const double Length = GetRampLength(Part.Height, Part.Radius, Part.Angle);
	FStrip Up = Ramp(Part.Height, Part.Radius, Part.Angle, 0.);
	Up.Surface = ESkateparkSurface::Wood;
	Sweep(Across(-0.5 * Length, Part.Width), false, { Up, Line({ Length, Part.Height }, { Length, 0. }) }, true);
}

void FSkateparkGeometry::AddSteps(const double X, const double Y, const double Width, const double Height, const double DeckEnd)
{
	const int32 Count = FMath::CeilToInt32(Height / StepHeight);
	const double Rise = Height / Count;
	FProfile Profile;
	for (int32 Step = 0; Step < Count; ++Step)
	{
		const double At = Step * StepLength;
		Profile.Add(Line({ At, Step * Rise }, { At, (Step + 1) * Rise }));
		const double End = Step + 1 < Count ? At + StepLength : FMath::Max(DeckEnd - X, At + 5.);
		Profile.Add(Line({ At, (Step + 1) * Rise }, { End, (Step + 1) * Rise }, ESkateparkSurface::Concrete, 0.5f, 0.f));
		if (Step + 1 == Count)
		{
			Profile.Add(Line({ End, Height }, { End, 0. }));
		}
	}
	FPath Path = Across(X, Width);
	for (FStation& Station : Path)
	{
		Station.At.Y += Y;
	}
	Sweep(Path, false, Profile, true);
}

void FSkateparkGeometry::AddStairs(const FSkateparkPart& Part)
{
	const int32 Count = FMath::Max(FMath::RoundToInt32(Part.Height / StepHeight), 2);
	const double Rise = Part.Height / Count;
	const double Top = GetRampLength(Part.Height, Part.Radius, Part.Angle);
	const double X = -0.5 * Part.Length;
	const double StairsAt = Top + Part.Deck;
	const double StairsEnd = StairsAt + (Count - 1) * StepLength;

	FStrip Slope = Ramp(Part.Height, Part.Radius, Part.Angle, 0.);
	Slope.bPainted = Part.bPainted;
	FProfile Profile = { Slope, Line({ Top, Part.Height }, { StairsAt, Part.Height }, ESkateparkSurface::Concrete, 0.f, 0.7f) };
	for (int32 Step = 0; Step < Count; ++Step)
	{
		const double At = StairsAt + Step * StepLength;
		const double Z = Part.Height - (Step + 1) * Rise;
		Profile.Add(Line({ At, Z + Rise }, { At, Z }));
		if (Step + 1 < Count)
		{
			Profile.Add(Line({ At, Z }, { At + StepLength, Z }, ESkateparkSurface::Concrete, 0.f, 0.6f));
		}
	}
	Sweep(Across(X, Part.Width), false, Profile, true);

	// A ledge slopes down along both sides, and a rail down the middle
	constexpr double LedgeWidth = 36., LedgeHigh = 34., RailHigh = 46.;
	const double From = X + StairsAt - 20., To = X + StairsEnd;
	const double Fall = (Part.Height - Rise) / FMath::Max(StairsEnd - StairsAt, 1.);
	const double ZFrom = Part.Height + LedgeHigh, ZTo = ZFrom - Fall * (To - From);
	for (const double Side : { -1., 1. })
	{
		const double Inner = Side * (0.5 * Part.Width), Outer = Side * (0.5 * Part.Width + LedgeWidth);
		AddBlock(From, To, ZFrom, ZTo, FMath::Min(Inner, Outer), FMath::Max(Inner, Outer), EdgeMetal);
		for (const double Edge : { Inner, Outer })
		{
			AddEdge(FVector(From, Edge, ZFrom), FVector(To, Edge, ZTo), true);
		}
	}
	AddRail(FVector(From, 0., Part.Height + RailHigh), FVector(To, 0., ZTo - LedgeHigh + RailHigh), Part.Height, FMath::Max(ZTo - LedgeHigh, 0.));
}
