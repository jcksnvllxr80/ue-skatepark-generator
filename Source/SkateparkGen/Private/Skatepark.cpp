#include "Skatepark.h"

#include "Components/DecalComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "SkateRail.h"
#include "SkateparkLayout.h"
#include "SkateparkPlan.h"
#include "UObject/ConstructorHelpers.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "EngineUtils.h"
#include "FileHelpers.h"
#include "Logging/MessageLog.h"
#include "Misc/MapErrors.h"
#include "Misc/UObjectToken.h"
#include "ScopedTransaction.h"

#define LOCTEXT_NAMESPACE "Skatepark"
#endif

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

ASkatepark* ASkatepark::SpawnLayout(const UObject* Context, const FTransform& Place, USkateparkLayout* Saved)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(Context, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
	ASkatepark* Park = World ? World->SpawnActorDeferred<ASkatepark>(StaticClass(), Place) : nullptr;
	if (Park)
	{
		Park->Layout = Saved;
		Park->FinishSpawning(Place);
	}
	return Park;
}

const FSkateparkSettings& ASkatepark::GetUsedSettings() const
{
	return !bByHand && Layout ? Layout->Settings : Settings;
}

TArray<FSkateparkPart> ASkatepark::GetParts() const
{
	if (bByHand)
	{
		return Parts;
	}
	return Layout ? Layout->Parts : FSkateparkPlan::Make(Settings);
}

void ASkatepark::MakeShape(FSkateparkGeometry& Shape) const
{
	const FSkateparkSettings& Used = GetUsedSettings();
	Shape.AddFloor(Used.Length, Used.Width, FloorDepth);
	for (const FSkateparkPart& Part : GetParts())
	{
		Shape.AddPart(Part);
	}
}

void ASkateparkPiece::MakeShape(FSkateparkGeometry& Shape) const
{
	Shape.AddPart(Part);
}

#if WITH_EDITOR
void ASkateparkPiece::PostEditMove(const bool bFinished)
{
	Super::PostEditMove(bFinished);
	const FVector Scale = GetActorScale3D();
	if (!bFinished || Scale.Equals(FVector::OneVector, 1.e-3))
	{
		return;
	}
	Modify();
	Part.Length = FMath::Max(Part.Length * FMath::Abs(Scale.X), 20.);
	Part.Width = FMath::Max(Part.Width * FMath::Abs(Scale.Y), 5.);
	Part.Height = FMath::Clamp(Part.Height * FMath::Abs(Scale.Z), 5., 500.);
	SetActorScale3D(FVector::OneVector);
	Rebuild();
}

void ASkatepark::PostEditChangeProperty(FPropertyChangedEvent& Event)
{
	// Changing it by hand starts from the park as it was
	if (Event.GetPropertyName() == GET_MEMBER_NAME_CHECKED(ASkatepark, bByHand) && bByHand && Parts.IsEmpty())
	{
		bByHand = false;
		Settings = GetUsedSettings();
		Parts = GetParts();
		bByHand = true;
	}
	Super::PostEditChangeProperty(Event);
}

TArray<ASkateparkPiece*> ASkatepark::FindPieces() const
{
	TArray<ASkateparkPiece*> Found;
	const FSkateparkSettings& Used = GetUsedSettings();
	const FBox2D Floor(FVector2D(-0.5 * Used.Length, -0.5 * Used.Width), FVector2D(0.5 * Used.Length, 0.5 * Used.Width));
	for (TActorIterator<ASkateparkPiece> It(GetWorld()); It; ++It)
	{
		const AActor* Holder = It->GetAttachParentActor();
		const FVector Local = GetActorTransform().InverseTransformPosition(It->GetActorLocation());
		if (Holder == this || (!Holder && Floor.IsInside(FVector2D(Local)) && FMath::Abs(Local.Z) < 300.))
		{
			Found.Add(*It);
		}
	}
	return Found;
}

FSkateparkPart ASkatepark::ToPart(const ASkateparkPiece& Piece) const
{
	const FTransform Local = Piece.GetActorTransform().GetRelativeTransform(GetActorTransform());
	FSkateparkPart Part = Piece.Part;
	Part.Location = FVector2D(Local.TransformPosition(FVector(Piece.Part.Location, 0.)));
	Part.Yaw = FRotator::NormalizeAxis(Local.Rotator().Yaw + Piece.Part.Yaw);
	const FVector Scale = Local.GetScale3D().GetAbs();
	Part.Length *= Scale.X;
	Part.Width *= Scale.Y;
	Part.Height = FMath::Min(Part.Height * Scale.Z, 500.);
	return Part;
}

TArray<FSkateparkPart> ASkatepark::GetAllParts() const
{
	TArray<FSkateparkPart> All = GetParts();
	for (const ASkateparkPiece* Piece : FindPieces())
	{
		All.Add(ToPart(*Piece));
	}
	return All;
}

void ASkatepark::RemovePieces()
{
	for (ASkateparkPiece* Piece : FindPieces())
	{
		Piece->Modify();
		GetWorld()->EditorDestroyActor(Piece, true);
	}
}

void ASkatepark::RandomPark()
{
	const FScopedTransaction Transaction(LOCTEXT("RandomPark", "Random Skatepark"));
	Modify();
	RemovePieces();
	bByHand = false;
	Layout = nullptr;
	Parts.Empty();
	Settings.Seed = FMath::Rand();
	Rebuild();
}

void ASkatepark::BackToSeed()
{
	const FScopedTransaction Transaction(LOCTEXT("BackToSeed", "Skatepark Back To Seed"));
	Modify();
	RemovePieces();
	bByHand = false;
	Layout = nullptr;
	Parts.Empty();
	Rebuild();
}

void ASkatepark::PullApart()
{
	const FScopedTransaction Transaction(LOCTEXT("PullApart", "Pull Skatepark Apart"));
	Modify();
	const TArray<FSkateparkPart> All = GetParts();
	Settings = GetUsedSettings();
	// The floors stay with the park, to put the pieces on
	TArray<FSkateparkPart> Kept;
	int32 Count = 0;
	for (const FSkateparkPart& Part : All)
	{
		if (Part.Type == ESkateparkPart::Floor)
		{
			Kept.Add(Part);
			continue;
		}
		const FTransform Place = FTransform(FRotator(0., Part.Yaw, 0.), FVector(Part.Location, 0.)) * GetActorTransform();
		FActorSpawnParameters How;
		How.OverrideLevel = GetLevel();
		How.bDeferConstruction = true;
		ASkateparkPiece* Piece = GetWorld()->SpawnActor<ASkateparkPiece>(ASkateparkPiece::StaticClass(), Place, How);
		if (!Piece)
		{
			continue;
		}
		Piece->Part = Part;
		Piece->Part.Location = FVector2D::ZeroVector;
		Piece->Part.Yaw = 0.;
		Piece->Look = Look;
		Piece->LookSeed = Settings.Seed;
		Piece->Graffiti = Settings.Graffiti;
		Piece->FinishSpawning(Place);
		Piece->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
		Piece->SetActorLabel(FString::Printf(TEXT("%s %s %d"), *GetActorLabel(), *StaticEnum<ESkateparkPart>()->GetDisplayNameTextByValue(static_cast<int64>(Part.Type)).ToString(), ++Count));
	}
	bByHand = true;
	Parts = Kept;
	Rebuild();
}

void ASkatepark::PutTogether()
{
	const FScopedTransaction Transaction(LOCTEXT("PutTogether", "Put Skatepark Together"));
	Modify();
	const TArray<FSkateparkPart> All = GetAllParts();
	Settings = GetUsedSettings();
	RemovePieces();
	bByHand = true;
	Parts = All;
	Rebuild();
}

void ASkatepark::CheckParts()
{
	FMessageLog Log(TEXT("MapCheck"));
	Log.NewPage(FText::Format(LOCTEXT("CheckPage", "Skatepark {0}"), FText::FromString(GetActorLabel())));
	const FSkateparkSettings& Used = GetUsedSettings();
	const TArray<FString> Problems = FSkateparkPlan::Check(GetAllParts(), Used.Length, Used.Width);
	for (const FString& Problem : Problems)
	{
		Log.Warning()->AddToken(FUObjectToken::Create(this))->AddToken(FTextToken::Create(FText::FromString(Problem)));
	}
	if (Problems.IsEmpty())
	{
		Log.Info()->AddToken(FUObjectToken::Create(this))->AddToken(FTextToken::Create(LOCTEXT("NoProblems", "Nothing overlaps and nothing sticks out over the edge")));
	}
	Log.Open(EMessageSeverity::Info, true);
}

void ASkatepark::CheckForErrors()
{
	Super::CheckForErrors();
	const FSkateparkSettings& Used = GetUsedSettings();
	for (const FString& Problem : FSkateparkPlan::Check(GetAllParts(), Used.Length, Used.Width))
	{
		FMessageLog(TEXT("MapCheck")).Warning()->AddToken(FUObjectToken::Create(this))->AddToken(FTextToken::Create(FText::FromString(Problem)));
	}
}

void ASkatepark::SaveLayout()
{
	USkateparkLayout* Saved = Layout;
	if (!Saved)
	{
		const FString Name = TEXT("SP_") + FPaths::MakeValidFileName(GetActorLabel().Replace(TEXT(" "), TEXT("_")), TEXT('_'));
		const FString PackageName = TEXT("/Game/Skateparks/") + Name;
		UPackage* Package = CreatePackage(*PackageName);
		Saved = FindObject<USkateparkLayout>(Package, *Name);
		if (!Saved)
		{
			Saved = NewObject<USkateparkLayout>(Package, *Name, RF_Public | RF_Standalone | RF_Transactional);
			FAssetRegistryModule::AssetCreated(Saved);
		}
	}
	const FScopedTransaction Transaction(LOCTEXT("SaveLayout", "Save Skatepark Layout"));
	Saved->Modify();
	Saved->Settings = GetUsedSettings();
	Saved->Parts = GetAllParts();
	Saved->MarkPackageDirty();
	UEditorLoadingAndSavingUtils::SavePackages({ Saved->GetPackage() }, false);

	Modify();
	Layout = Saved;
	// With no pieces out, the park is now made from the layout, which is the same
	if (FindPieces().IsEmpty())
	{
		bByHand = false;
		Parts.Empty();
	}
	FMessageLog(TEXT("MapCheck")).Info()->AddToken(FUObjectToken::Create(Saved))->AddToken(FTextToken::Create(LOCTEXT("Saved", "Saved the skatepark")));
	Rebuild();
}

#undef LOCTEXT_NAMESPACE
#endif
