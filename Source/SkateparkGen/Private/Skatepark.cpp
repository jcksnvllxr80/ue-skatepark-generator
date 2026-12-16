#include "Skatepark.h"

#include "Components/DecalComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "SkateRail.h"
#include "SkateparkPlan.h"
#include "UObject/ConstructorHelpers.h"

ASkateparkBase::ASkateparkBase()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	struct FAssets
	{
		using FMaterial = ConstructorHelpers::FObjectFinder<UMaterialInterface>;
		FMaterial Floor{ TEXT("/SkateparkGen/Materials/MI_Skatepark_Floor") };
		FMaterial Concrete{ TEXT("/SkateparkGen/Materials/MI_Skatepark_Concrete") };
		FMaterial Wood{ TEXT("/SkateparkGen/Materials/MI_Skatepark_Wood") };
		FMaterial Metal{ TEXT("/SkateparkGen/Materials/MI_Skatepark_Metal") };
		TArray<UMaterialInterface*> Graffiti;

		FAssets()
		{
			constexpr int32 Tags = 8;
			for (int32 Tag = 1; Tag <= Tags; ++Tag)
			{
				Graffiti.Add(FMaterial(*FString::Printf(TEXT("/SkateparkGen/Graffiti/MI_Graffiti_%d"), Tag)).Object);
			}
		}
	};
	static FAssets Assets;
	Look.Floor = Assets.Floor.Object;
	Look.Concrete = Assets.Concrete.Object;
	Look.Wood = Assets.Wood.Object;
	Look.Metal = Assets.Metal.Object;
	for (UMaterialInterface* Tag : Assets.Graffiti)
	{
		Look.Graffiti.Add(Tag);
	}
	// Faded by the sun
	Look.Paints = { FLinearColor(0.07f, 0.16f, 0.27f), FLinearColor(0.32f, 0.075f, 0.05f), FLinearColor(0.08f, 0.2f, 0.16f), FLinearColor(0.42f, 0.25f, 0.06f), FLinearColor(0.14f, 0.12f, 0.22f) };
}

void ASkateparkBase::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Rebuild();
}

void ASkateparkBase::PostRegisterAllComponents()
{
	Super::PostRegisterAllComponents();
	// Loading a level in the editor constructs nothing
	const UWorld* World = GetWorld();
	if (Made.IsEmpty() && World && World->WorldType == EWorldType::Editor && HasAnyFlags(RF_WasLoaded))
	{
		Rebuild();
	}
}

void ASkateparkBase::BeginPlay()
{
	Super::BeginPlay();
	if (Made.IsEmpty())
	{
		Rebuild();
	}
}

USceneComponent* ASkateparkBase::AddMade(UClass* Class)
{
	USceneComponent* Component = NewObject<USceneComponent>(this, Class, NAME_None, RF_Transient);
	Component->SetupAttachment(RootComponent);
	Made.Add(Component);
	return Component;
}

void ASkateparkBase::Rebuild()
{
	for (USceneComponent* Component : Made)
	{
		if (Component)
		{
			Component->DestroyComponent();
		}
	}
	Made.Reset();
	if (IsTemplate() || !GetWorld())
	{
		return;
	}

	FSkateparkGeometry Shape;
	MakeShape(Shape);
	const FRandomStream Random(HashCombineFast(GetTypeHash(GetLookSeed()), 4241u));
	AddMesh(Shape, Random);
	for (const FSkateparkEdge& Edge : Shape.Edges)
	{
		USkateRail* Rail = CastChecked<USkateRail>(AddMade(USkateRail::StaticClass()));
		Rail->Length = static_cast<float>(FVector::Distance(Edge.Start, Edge.End));
		Rail->bMetal = Edge.bMetal;
		Rail->SetRelativeLocationAndRotation(Edge.Start, (Edge.End - Edge.Start).Rotation());
		Rail->RegisterComponent();
	}
	AddGraffiti(Shape, Random);
}

void ASkateparkBase::AddMesh(const FSkateparkGeometry& Shape, const FRandomStream& Random)
{
	UProceduralMeshComponent* Mesh = CastChecked<UProceduralMeshComponent>(AddMade(UProceduralMeshComponent::StaticClass()));
	Mesh->bUseComplexAsSimpleCollision = true;
	Mesh->bUseAsyncCooking = GetWorld()->IsGameWorld();
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
	Mesh->RegisterComponent();

	UMaterialInterface* const Materials[] = { Look.Floor, Look.Concrete, Look.Wood, Look.Metal };
	const FLinearColor Paint = Look.Paints.IsEmpty() ? FLinearColor::Gray : Look.Paints[Random.RandHelper(Look.Paints.Num())];
	int32 Section = 0;
	for (int32 Surface = 0; Surface < static_cast<int32>(ESkateparkSurface::Num); ++Surface)
	{
		const FSkateparkMesh& From = Shape.Surfaces[Surface];
		if (From.Triangles.IsEmpty())
		{
			continue;
		}
		TArray<FProcMeshTangent> Tangents;
		Tangents.Reserve(From.Tangents.Num());
		for (const FVector& Tangent : From.Tangents)
		{
			Tangents.Emplace(Tangent, false);
		}
		Mesh->CreateMeshSection(Section, From.Positions, From.Triangles, From.Normals, From.UVs, From.Colors, Tangents, true);
		UMaterialInterface* Material = Materials[Surface] ? Materials[Surface] : UMaterial::GetDefaultMaterial(MD_Surface);
		UMaterialInstanceDynamic* Own = UMaterialInstanceDynamic::Create(Material, this);
		Own->SetVectorParameterValue(TEXT("PaintColor"), Paint);
		Mesh->SetMaterial(Section, Own);
		++Section;
	}
}

void ASkateparkBase::AddGraffiti(const FSkateparkGeometry& Shape, const FRandomStream& Random)
{
	if (Look.Graffiti.IsEmpty())
	{
		return;
	}
	for (const FSkateparkWall& Wall : Shape.Walls)
	{
		constexpr double Between = 260.;
		const int32 Places = FMath::Max(FMath::FloorToInt32(Wall.Width / Between), 1);
		for (int32 Place = 0; Place < Places; ++Place)
		{
			// Always draws the same numbers, so that the share changes only how many there are
			const double Share = Random.FRand();
			UMaterialInterface* Tag = Look.Graffiti[Random.RandHelper(Look.Graffiti.Num())];
			const double Size = FMath::Min(Wall.Height * Random.FRandRange(0.6f, 0.92f), 170.);
			const double Along = ((Place + 0.5) / Places - 0.5) * Wall.Width + Random.FRandRange(-30.f, 30.f);
			const double Tilt = Random.FRandRange(-7.f, 7.f);
			if (Share >= GetGraffitiShare() || !Tag)
			{
				continue;
			}
			UDecalComponent* Decal = CastChecked<UDecalComponent>(AddMade(UDecalComponent::StaticClass()));
			constexpr double Deep = 12., Wide = 1.9;
			Decal->DecalSize = FVector(Deep, 0.5 * Size, 0.5 * Size * Wide);
			Decal->SetDecalMaterial(Tag);
			Decal->FadeScreenSize = 0.004f;
			// A decal looks along its X, into the wall, and its picture lies on its side
			const FVector Out = Wall.Place.GetUnitAxis(EAxis::X);
			Decal->SetRelativeTransform(FTransform(FRotationMatrix::MakeFromXZ(-Out, FVector::UpVector).ToQuat() * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(Tilt - 90.)),
				Wall.Place.TransformPosition(FVector(0., Along, 0.))));
			Decal->RegisterComponent();
		}
	}
}

ASkatepark* ASkatepark::Spawn(const UObject* Context, const FTransform& Place, const FSkateparkSettings& Wanted)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(Context, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
	ASkatepark* Park = World ? World->SpawnActorDeferred<ASkatepark>(StaticClass(), Place) : nullptr;
	if (Park)
	{
		Park->Settings = Wanted;
		Park->FinishSpawning(Place);
	}
	return Park;
}

void ASkatepark::MakeShape(FSkateparkGeometry& Shape) const
{
	Shape.AddFloor(Settings.Length, Settings.Width, FloorDepth);
	for (const FSkateparkPart& Part : FSkateparkPlan::Make(Settings))
	{
		Shape.AddPart(Part);
	}
}

void ASkateparkPiece::MakeShape(FSkateparkGeometry& Shape) const
{
	Shape.AddPart(Part);
}
