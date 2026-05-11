#include "CubePlanet.h"

#include "ProceduralMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SceneComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"

ACubePlanet::ACubePlanet()
{
	PrimaryActorTick.bCanEverTick = true;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	TerrainMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("TerrainMesh"));
	TerrainMesh->SetupAttachment(RootComponent);
	TerrainMesh->bUseAsyncCooking = true;

	SkirtMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("SkirtMesh"));
	SkirtMesh->SetupAttachment(RootComponent);
	SkirtMesh->bUseAsyncCooking = false;
	SkirtMesh->SetCastShadow(false);
	SkirtMesh->bAffectDistanceFieldLighting = false;
	SkirtMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ACubePlanet::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RebuildPlanet();
}

void ACubePlanet::BeginPlay()
{
	Super::BeginPlay();
	RebuildPlanet();
}

void ACubePlanet::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!(GetWorld() && (GetWorld()->IsPlayInEditor() || GetWorld()->IsGameWorld())))
	{
		return;
	}

	LODUpdateTimer += DeltaTime;

	FVector CameraLocation;
	if (!TryGetLODReferenceLocation(CameraLocation))
	{
		return;
	}

	const bool bTimeReached = LODUpdateTimer >= LODUpdateInterval;

	if (bForceLODUpdate || (bTimeReached && ShouldRefreshLOD(CameraLocation)))
	{
		UpdateLODTree();
		CacheLODReferenceLocation(CameraLocation);

		LODUpdateTimer = 0.f;
		bForceLODUpdate = false;
	}

	if (bShowChunks)
	{
		DrawChunkDebug();

		if (GEngine)
		{
			const uint64 MsgKey = reinterpret_cast<uint64>(this);

			const FString DebugText = FString::Printf(
				TEXT("Planet Chunks: %d | ChunkVerts: %d x %d | LOD: %d..%d | SoftBudget: %d"),
				CurrentChunkCount,
				ChunkResolution + 1,
				ChunkResolution + 1,
				MinLODLevel,
				MaxLODLevel,
				TargetChunkBudget
			);

			GEngine->AddOnScreenDebugMessage(
				MsgKey,
				0.0f,
				FColor::Yellow,
				DebugText
			);
		}
	}
}

void ACubePlanet::RebuildPlanet()
{
	if (TerrainMesh)
	{
		TerrainMesh->ClearAllMeshSections();
	}

	if (SkirtMesh)
	{
		SkirtMesh->ClearAllMeshSections();
	}

	FVector CameraLocation;
	TryGetLODReferenceLocation(CameraLocation);

	const FVector LocalCameraPos = GetTransform().InverseTransformPosition(CameraLocation);

	PlanetGenerator.SetSettings(MakePlanetSettings());

	FCreatePlanetMeshSectionCallback CreateCallback;
	FClearPlanetMeshSectionCallback ClearCallback;
	CreateMeshCallbacks(CreateCallback, ClearCallback);

	PlanetGenerator.Rebuild(
		LocalCameraPos,
		CreateCallback,
		ClearCallback
	);

	CurrentChunkCount = PlanetGenerator.GetCurrentChunkCount();

	bHasCachedCameraState = false;
	bForceLODUpdate = true;
	LODUpdateTimer = 0.f;

	CacheLODReferenceLocation(CameraLocation);
	bForceLODUpdate = false;
}

void ACubePlanet::UpdateLODTree()
{
	FVector CameraLocation;
	if (!TryGetLODReferenceLocation(CameraLocation))
	{
		return;
	}

	const FVector LocalCameraPos = GetTransform().InverseTransformPosition(CameraLocation);

	PlanetGenerator.SetSettings(MakePlanetSettings());

	FCreatePlanetMeshSectionCallback CreateCallback;
	FClearPlanetMeshSectionCallback ClearCallback;
	CreateMeshCallbacks(CreateCallback, ClearCallback);

	PlanetGenerator.UpdateLODTree(
		LocalCameraPos,
		CreateCallback,
		ClearCallback
	);

	CurrentChunkCount = PlanetGenerator.GetCurrentChunkCount();
}

void ACubePlanet::CreateMeshCallbacks(
	FCreatePlanetMeshSectionCallback& OutCreateCallback,
	FClearPlanetMeshSectionCallback& OutClearCallback
)
{
	OutCreateCallback = [this](
		EPlanetMeshSectionType SectionType,
		const FPlanetGeneratedMeshSection& MeshSection
	)
	{
		UProceduralMeshComponent* TargetMesh = nullptr;

		switch (SectionType)
		{
		case EPlanetMeshSectionType::Terrain:
			TargetMesh = TerrainMesh;
			break;

		case EPlanetMeshSectionType::Skirt:
			TargetMesh = SkirtMesh;
			break;

		default:
			break;
		}

		if (!TargetMesh)
		{
			return;
		}

		if (MeshSection.Vertices.Num() == 0)
		{
			TargetMesh->ClearMeshSection(MeshSection.SectionIndex);
			return;
		}

		TargetMesh->CreateMeshSection_LinearColor(
			MeshSection.SectionIndex,
			MeshSection.Vertices,
			MeshSection.Triangles,
			MeshSection.Normals,
			MeshSection.UVs,
			MeshSection.Colors,
			MeshSection.Tangents,
			false
		);

		if (SurfaceMaterial)
		{
			TargetMesh->SetMaterial(MeshSection.SectionIndex, SurfaceMaterial);
		}
	};

	OutClearCallback = [this](
		EPlanetMeshSectionType SectionType,
		int32 SectionIndex
	)
	{
		UProceduralMeshComponent* TargetMesh = nullptr;

		switch (SectionType)
		{
		case EPlanetMeshSectionType::Terrain:
			TargetMesh = TerrainMesh;
			break;

		case EPlanetMeshSectionType::Skirt:
			TargetMesh = SkirtMesh;
			break;

		default:
			break;
		}

		if (TargetMesh)
		{
			TargetMesh->ClearMeshSection(SectionIndex);
		}
	};
}

FPlanetGenerationSettings ACubePlanet::MakePlanetSettings() const
{
	FPlanetGenerationSettings S;

	S.bUseEqualAreaCubeWarp = bUseEqualAreaCubeWarp;

	S.PlanetRadius = PlanetRadius;

	S.ChunkResolution = ChunkResolution;
	S.MaxLODLevel = MaxLODLevel;
	S.MinLODLevel = MinLODLevel;
	S.TargetChunkBudget = TargetChunkBudget;

	S.BacksidePrioritySuppression = BacksidePrioritySuppression;
	S.LowAltitudeMaxWeight = LowAltitudeMaxWeight;
	S.LowAltitudeFocusPower = LowAltitudeFocusPower;
	S.HighAltitudeFocusPower = HighAltitudeFocusPower;
	S.ScreenPriorityPower = ScreenPriorityPower;

	S.SkirtDepth = SkirtDepth;

	S.bEnableOcean = bEnableOcean;
	S.OceanRadiusOffset = OceanRadiusOffset;

	S.GenerationStage = ConvertGenerationStage(GenerationStage);
	S.ViewMode = ConvertViewMode(ViewMode);

	S.ContinentFrequency = ContinentFrequency;
	S.ContinentSharpness = ContinentSharpness;
	S.SeaLevel = SeaLevel;
	S.CoastWidth = CoastWidth;

	S.LandRiseWidth = LandRiseWidth;
	S.ShoreReliefFadeWidth = ShoreReliefFadeWidth;
	S.ShallowWaterWidth = ShallowWaterWidth;
	S.ShoreWaterLightening = ShoreWaterLightening;
	S.CoastalHeightBlendWidth = CoastalHeightBlendWidth;
	S.BeachMaxHeight = BeachMaxHeight;
	S.CoastalRisePower = CoastalRisePower;
	S.CoastalReliefFadeWidth = CoastalReliefFadeWidth;
	S.CoastalMountainFadeWidth = CoastalMountainFadeWidth;

	S.HeightAmplitude = HeightAmplitude;

	S.TemperatureFrequency = TemperatureFrequency;
	S.MoistureFrequency = MoistureFrequency;
	S.AltitudeTemperaturePenalty = AltitudeTemperaturePenalty;

	S.TemperatureLapsePerHeight = TemperatureLapsePerHeight;
	S.SnowWeightFactor = SnowWeightFactor;

	S.WarpStrength = WarpStrength;
	S.WarpFrequency = WarpFrequency;

	S.TrenchFrequency = TrenchFrequency;
	S.OceanColorVariationFrequency = OceanColorVariationFrequency;
	S.OceanColorVariationStrength = OceanColorVariationStrength;

	S.ShoreWaterColor = ShoreWaterColor;

	S.LandReliefAmplitude = LandReliefAmplitude;
	S.LandReliefFrequency = LandReliefFrequency;
	S.LandDetailFrequency = LandDetailFrequency;
	S.LandDetailStrength = LandDetailStrength;

	S.BiomeColorBlendWidth = BiomeColorBlendWidth;
	S.BiomeColorBlendStrength = BiomeColorBlendStrength;

	S.bEnableBeaches = bEnableBeaches;
	S.BeachWidth = BeachWidth;
	S.BeachChance = BeachChance;
	S.BeachNoiseFrequency = BeachNoiseFrequency;
	S.RockyBeachChance = RockyBeachChance;

	S.MountainRegionFrequency = MountainRegionFrequency;
	S.MountainRidgeFrequency = MountainRidgeFrequency;
	S.MountainWarpStrength = MountainWarpStrength;
	S.MountainLevel = MountainLevel;
	S.MountainBaseAmplitude = MountainBaseAmplitude;
	S.MountainPeakAmplitude = MountainPeakAmplitude;
	S.MountainBorder = MountainBorder;
	S.MountainLowPersistence = MountainLowPersistence;
	S.MountainHighPersistence = MountainHighPersistence;
	S.MountainRidgeGain = MountainRidgeGain;
	S.MountainDetailOctaves = MountainDetailOctaves;

	S.DetailFrequency = DetailFrequency;
	S.DetailAmplitude = DetailAmplitude;
	S.DetailOctaves = DetailOctaves;
	S.Lacunarity = Lacunarity;
	S.Persistence = Persistence;

	S.Seed = Seed;

	S.TropicsColor = TropicsColor;
	S.TundraColor = TundraColor;
	S.TaigaColor = TaigaColor;
	S.ForestColor = ForestColor;
	S.SavannaColor = SavannaColor;
	S.ArcticColor = ArcticColor;
	S.RockyCoastColor = RockyCoastColor;
	S.DeepWaterColor = DeepWaterColor;
	S.ShallowWaterColor = ShallowWaterColor;
	S.SandColor = SandColor;
	S.PlainsColor = PlainsColor;
	S.MountainColor = MountainColor;

	return S;
}

bool ACubePlanet::TryGetLODReferenceLocation(FVector& OutCameraLocation) const
{
	if (APlayerCameraManager* CamManager = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		OutCameraLocation = CamManager->GetCameraLocation();
		return true;
	}

	OutCameraLocation = GetActorLocation() + FVector(PlanetRadius * 4.0, 0.0, 0.0);
	return true;
}

bool ACubePlanet::ShouldRefreshLOD(const FVector& CameraLocation) const
{
	if (!bHasCachedCameraState)
	{
		return true;
	}

	const double MoveDistSq = FVector::DistSquared(CameraLocation, LastCameraLocation);
	return MoveDistSq >= FMath::Square(static_cast<double>(CameraMoveThreshold));
}

void ACubePlanet::CacheLODReferenceLocation(const FVector& CameraLocation)
{
	LastCameraLocation = CameraLocation;
	bHasCachedCameraState = true;
}

void ACubePlanet::DrawChunkDebug() const
{
	if (!bShowChunks || !GetWorld())
	{
		return;
	}

	for (const TPair<FChunk, int32>& Pair : PlanetGenerator.GetActiveChunks())
	{
		const FChunk& Chunk = Pair.Key;
		const double Size2D = FMath::Pow(0.5, Chunk.Depth);

		const FVector2D BottomLeft = Chunk.Center + FVector2D(-Size2D, -Size2D);
		const FVector2D BottomRight = Chunk.Center + FVector2D(Size2D, -Size2D);
		const FVector2D TopRight = Chunk.Center + FVector2D(Size2D, Size2D);
		const FVector2D TopLeft = Chunk.Center + FVector2D(-Size2D, Size2D);

		DrawChunkEdge(Chunk.FaceIndex, BottomLeft, BottomRight, Chunk.Depth);
		DrawChunkEdge(Chunk.FaceIndex, BottomRight, TopRight, Chunk.Depth);
		DrawChunkEdge(Chunk.FaceIndex, TopRight, TopLeft, Chunk.Depth);
		DrawChunkEdge(Chunk.FaceIndex, TopLeft, BottomLeft, Chunk.Depth);
	}
}

void ACubePlanet::DrawChunkEdge(uint8 FaceIndex, const FVector2D& A, const FVector2D& B, int32 Depth) const
{
	if (!GetWorld())
	{
		return;
	}

	const int32 Segments = FMath::Max(1, DebugChunkEdgeSubdivisions);
	const FColor LineColor = DebugChunkLineColor.ToFColor(true);

	FVector Prev = GetSurfacePointWorld(FaceIndex, A, DebugChunkLineOffset, Depth);

	for (int32 i = 1; i <= Segments; ++i)
	{
		const float Alpha = static_cast<float>(i) / static_cast<float>(Segments);
		const FVector2D P = FMath::Lerp(A, B, Alpha);
		const FVector Curr = GetSurfacePointWorld(FaceIndex, P, DebugChunkLineOffset, Depth);

		DrawDebugLine(
			GetWorld(),
			Prev,
			Curr,
			LineColor,
			false,
			0.0f,
			0,
			DebugChunkLineThickness * FMath::Pow(0.5, Depth)
		);

		Prev = Curr;
	}
}

FVector ACubePlanet::GetSurfacePointWorld(uint8 FaceIndex, const FVector2D& Point2D, float ExtraOffset, int32 Depth) const
{
	const FVector LocalPos = PlanetGenerator.GetSurfacePointLocal(
		FaceIndex,
		Point2D,
		ExtraOffset,
		Depth
	);

	return GetTransform().TransformPosition(LocalPos);
}

double ACubePlanet::GetRadius() const
{
	return PlanetRadius;
}

FPlanetDebugLegend ACubePlanet::GetDebugLegend() const
{
	FPlanetDebugLegend Legend;

	const FPlanetGenerationSettings Settings = MakePlanetSettings();

	switch (ViewMode)
	{
	case EPlanetViewModeBP::Temperature:
		{
			Legend.bVisible = true;
			Legend.Title = TEXT("Temperature");
			Legend.MinValue = 0.0f;
			Legend.MaxValue = 1.0f;
			Legend.GradientStops = {
				FLinearColor(0.f, 0.f, 1.f, 1.f),
				FLinearColor(1.f, 0.f, 0.f, 1.f)
			};
			break;
		}

	case EPlanetViewModeBP::Moisture:
		{
			Legend.bVisible = true;
			Legend.Title = TEXT("Moisture");
			Legend.MinValue = 0.0f;
			Legend.MaxValue = 1.0f;
			Legend.GradientStops = {
				FLinearColor(0.f, 0.f, 1.f, 1.f),
				FLinearColor(0.f, 1.f, 0.f, 1.f)
			};
			break;
		}

	case EPlanetViewModeBP::Height:
		{
			Legend.bVisible = true;
			Legend.Title = TEXT("Height");
			Legend.MinValue = PlanetGenerator.GetDebugMinHeight();
			Legend.MaxValue = PlanetGenerator.GetDebugMaxHeight();
			Legend.GradientStops = {
				FLinearColor(0.f, 0.f, 0.f, 1.f),
				FLinearColor(0.5f, 0.5f, 0.5f, 1.f),
				FLinearColor(1.f, 1.f, 1.f, 1.f)
			};
			break;
		}

	case EPlanetViewModeBP::Continents:
		{
			Legend.bVisible = true;
			Legend.Title = TEXT("Continents");
			Legend.MinValue = 0.0f;
			Legend.MaxValue = 1.0f;
			Legend.GradientStops = {
				FLinearColor::Black,
				FLinearColor::White
			};
			break;
		}

	case EPlanetViewModeBP::LandMask:
		{
			Legend.bVisible = true;
			Legend.Title = TEXT("Land Mask");
			Legend.MinValue = 0.0f;
			Legend.MaxValue = 1.0f;
			Legend.GradientStops = {
				FLinearColor::Black,
				FLinearColor::White
			};
			break;
		}

	case EPlanetViewModeBP::MountainMask:
		{
			Legend.bVisible = true;
			Legend.Title = TEXT("Mountain Mask");
			Legend.MinValue = 0.0f;
			Legend.MaxValue = 1.0f;
			Legend.GradientStops = {
				FLinearColor::Black,
				FLinearColor(0.5f, 0.5f, 0.5f, 1.f),
				FLinearColor::White
			};
			break;
		}

	case EPlanetViewModeBP::MountainRidgeMask:
		{
			Legend.bVisible = true;
			Legend.Title = TEXT("Mountain Ridge Mask");
			Legend.MinValue = 0.0f;
			Legend.MaxValue = 1.0f;
			Legend.GradientStops = {
				FLinearColor::Black,
				FLinearColor(0.5f, 0.5f, 0.5f, 1.f),
				FLinearColor::White
			};
			break;
		}

	case EPlanetViewModeBP::OceanDepth:
		{
			Legend.bVisible = true;
			Legend.Title = TEXT("Ocean Depth");
			Legend.MinValue = 0.0f;
			Legend.MaxValue = 1.0f;
			Legend.GradientStops = {
				Settings.ShallowWaterColor,
				Settings.DeepWaterColor
			};
			break;
		}

	case EPlanetViewModeBP::Biomes:
		{
			Legend.bVisible = true;
			Legend.Title = TEXT("Biomes");
			Legend.MinValue = 0.0f;
			Legend.MaxValue = 7.0f;
			Legend.GradientStops = {
				FLinearColor(0.0f, 0.2f, 0.8f, 1.f),
				FLinearColor(0.75f, 0.8f, 0.85f, 1.f),
				FLinearColor(0.12f, 0.32f, 0.18f, 1.f),
				FLinearColor(0.10f, 0.48f, 0.16f, 1.f),
				FLinearColor(0.58f, 0.62f, 0.22f, 1.f),
				FLinearColor(0.9f, 0.8f, 0.3f, 1.f),
				FLinearColor(0.05f, 0.7f, 0.15f, 1.f),
				FLinearColor(0.6f, 0.6f, 0.6f, 1.f)
			};
			break;
		}

	case EPlanetViewModeBP::Normal:
	default:
		{
			Legend.bVisible = false;
			break;
		}
	}

	return Legend;
}

EPlanetGenerationStage ACubePlanet::ConvertGenerationStage(EPlanetGenerationStageBP Stage)
{
	switch (Stage)
	{
	case EPlanetGenerationStageBP::BaseShape:
		return EPlanetGenerationStage::BaseShape;

	case EPlanetGenerationStageBP::Climate:
		return EPlanetGenerationStage::Climate;

	case EPlanetGenerationStageBP::Biomes:
		return EPlanetGenerationStage::Biomes;

	case EPlanetGenerationStageBP::BiomeRelief:
		return EPlanetGenerationStage::BiomeRelief;

	case EPlanetGenerationStageBP::Mountains:
	default:
		return EPlanetGenerationStage::Mountains;
	}
}

EPlanetViewMode ACubePlanet::ConvertViewMode(EPlanetViewModeBP Mode)
{
	switch (Mode)
	{
	case EPlanetViewModeBP::Normal:
		return EPlanetViewMode::Normal;

	case EPlanetViewModeBP::Height:
		return EPlanetViewMode::Height;

	case EPlanetViewModeBP::Temperature:
		return EPlanetViewMode::Temperature;

	case EPlanetViewModeBP::Moisture:
		return EPlanetViewMode::Moisture;

	case EPlanetViewModeBP::Biomes:
		return EPlanetViewMode::Biomes;

	case EPlanetViewModeBP::Continents:
		return EPlanetViewMode::Continents;

	case EPlanetViewModeBP::LandMask:
		return EPlanetViewMode::LandMask;

	case EPlanetViewModeBP::MountainMask:
		return EPlanetViewMode::MountainMask;

	case EPlanetViewModeBP::MountainRidgeMask:
		return EPlanetViewMode::MountainRidgeMask;

	case EPlanetViewModeBP::OceanDepth:
		return EPlanetViewMode::OceanDepth;

	default:
		return EPlanetViewMode::Normal;
	}
}
