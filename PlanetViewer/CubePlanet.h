#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PlanetCore/CubePlanetGenerator.h"
#include "CubePlanet.generated.h"

class UProceduralMeshComponent;
class UMaterialInterface;

UENUM(BlueprintType)
enum class EPlanetGenerationStageBP : uint8
{
	BaseShape UMETA(DisplayName = "0. Base Shape"),
	Climate UMETA(DisplayName = "1. Climate"),
	Biomes UMETA(DisplayName = "2. Biomes"),
	BiomeRelief UMETA(DisplayName = "3. Land Relief"),
	Mountains UMETA(DisplayName = "4. Mountains / Final")
};

UENUM(BlueprintType)
enum class EPlanetViewModeBP : uint8
{
	Normal UMETA(DisplayName = "0. Normal"),
	Height UMETA(DisplayName = "1. Height"),
	Temperature UMETA(DisplayName = "2. Temperature"),
	Moisture UMETA(DisplayName = "3. Moisture"),
	Biomes UMETA(DisplayName = "4. Biomes"),
	Continents UMETA(DisplayName = "5. Continents"),
	LandMask UMETA(DisplayName = "6. Land Mask"),
	MountainMask UMETA(DisplayName = "7. Mountain Mask"),
	MountainRidgeMask UMETA(DisplayName = "8. Mountain Ridge Mask"),
	OceanDepth UMETA(DisplayName = "9. Ocean Depth")
};

USTRUCT(BlueprintType)
struct FPlanetDebugLegend
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	bool bVisible = false;

	UPROPERTY(BlueprintReadOnly)
	FString Title;

	UPROPERTY(BlueprintReadOnly)
	float MinValue = 0.f;

	UPROPERTY(BlueprintReadOnly)
	float MaxValue = 1.f;

	UPROPERTY(BlueprintReadOnly)
	TArray<FLinearColor> GradientStops;
};

UCLASS()
class PLANETVIEWER_API ACubePlanet : public AActor
{
	GENERATED_BODY()

public:
	ACubePlanet();

protected:
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;

public:
	virtual void Tick(float DeltaTime) override;

	UPROPERTY(EditAnywhere, Category = "Planet|Projection")
	bool bUseEqualAreaCubeWarp = true;

	UPROPERTY(EditAnywhere, Category = "Planet|Mesh")
	double PlanetRadius = 500.0;

	UPROPERTY(EditAnywhere, Category = "Planet|LOD", meta = (ClampMin = "2"))
	int32 ChunkResolution = 31;

	UPROPERTY(EditAnywhere, Category = "Planet|LOD", meta = (ClampMin = "0"))
	int32 MaxLODLevel = 8;

	UPROPERTY(EditAnywhere, Category = "Planet|LOD", meta = (ClampMin = "0"))
	int32 MinLODLevel = 1;

	UPROPERTY(EditAnywhere, Category = "Planet|LOD", meta = (ClampMin = "6"))
	int32 TargetChunkBudget = 300;

	UPROPERTY(EditAnywhere, Category = "Planet|LOD", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BacksidePrioritySuppression = 0.95f;

	UPROPERTY(EditAnywhere, Category = "Planet|LOD", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float LowAltitudeMaxWeight = 0.80f;

	UPROPERTY(EditAnywhere, Category = "Planet|LOD", meta = (ClampMin = "1.0"))
	float LowAltitudeFocusPower = 5.0f;

	UPROPERTY(EditAnywhere, Category = "Planet|LOD", meta = (ClampMin = "1.0"))
	float HighAltitudeFocusPower = 2.f;

	UPROPERTY(EditAnywhere, Category = "Planet|LOD")
	float ScreenPriorityPower = 0.8f;

	UPROPERTY(EditAnywhere, Category = "Planet|LOD|Update", meta = (ClampMin = "0.01"))
	float LODUpdateInterval = 0.10f;

	UPROPERTY(EditAnywhere, Category = "Planet|LOD|Update", meta = (ClampMin = "0.0"))
	float CameraMoveThreshold = 10.f;

	UPROPERTY(EditAnywhere, Category = "Planet|LOD|Stitching", meta = (ClampMin = "0.0"))
	float SkirtDepth = 4.f;

	UPROPERTY(EditAnywhere, Category = "Planet|Ocean")
	bool bEnableOcean = true;

	UPROPERTY(EditAnywhere, Category = "Planet|Ocean", meta = (ClampMin = "0.0"))
	float OceanRadiusOffset = 1.0f;

	UPROPERTY(EditAnywhere, Category = "Planet|Debug")
	EPlanetGenerationStageBP GenerationStage = EPlanetGenerationStageBP::Mountains;

	UPROPERTY(EditAnywhere, Category = "Planet|Debug")
	EPlanetViewModeBP ViewMode = EPlanetViewModeBP::Normal;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Continents")
	float ContinentFrequency = 0.8f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Continents")
	float ContinentSharpness = 1.8f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Continents")
	float SeaLevel = 0.36f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Continents")
	float CoastWidth = 0.03f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Coast", meta = (ClampMin = "0.001", ClampMax = "0.5"))
	float LandRiseWidth = 0.045f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Coast", meta = (ClampMin = "0.001", ClampMax = "0.5"))
	float ShoreReliefFadeWidth = 0.070f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Coast", meta = (ClampMin = "0.001", ClampMax = "0.5"))
	float ShallowWaterWidth = 0.12f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Coast", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ShoreWaterLightening = 0.65f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Coast", meta = (ClampMin = "0.001", ClampMax = "0.5"))
	float CoastalHeightBlendWidth = 0.16f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Coast", meta = (ClampMin = "0.0"))
	float BeachMaxHeight = 2.0f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Coast", meta = (ClampMin = "0.2", ClampMax = "5.0"))
	float CoastalRisePower = 2.0f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Coast", meta = (ClampMin = "0.001", ClampMax = "0.5"))
	float CoastalReliefFadeWidth = 0.18f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Coast", meta = (ClampMin = "0.001", ClampMax = "0.5"))
	float CoastalMountainFadeWidth = 0.28f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Continents")
	float HeightAmplitude = 60.f;

	UPROPERTY(EditAnywhere, Category = "Planet|Biomes|Climate")
	float TemperatureFrequency = 1.2f;

	UPROPERTY(EditAnywhere, Category = "Planet|Biomes|Climate")
	float MoistureFrequency = 1.8f;

	UPROPERTY(EditAnywhere, Category = "Planet|Biomes|Climate")
	float AltitudeTemperaturePenalty = 0.5f;

	UPROPERTY(EditAnywhere, Category = "Planet|Snow")
	float TemperatureLapsePerHeight = 0.012f;

	UPROPERTY(EditAnywhere, Category = "Planet|Snow")
	float SnowWeightFactor = 0.5f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Warp")
	float WarpStrength = 0.35f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Warp")
	float WarpFrequency = 2.0f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Ocean")
	float TrenchFrequency = 1.2f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Ocean")
	float OceanColorVariationFrequency = 12.0f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Ocean")
	float OceanColorVariationStrength = 0.18f;

	UPROPERTY(EditAnywhere, Category = "Planet|Colors")
	FLinearColor ShoreWaterColor = FLinearColor(0.12f, 0.55f, 0.62f, 1.0f);

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Land")
	float LandReliefAmplitude = 22.f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Land")
	float LandReliefFrequency = 2.0f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Land")
	float LandDetailFrequency = 7.0f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Land")
	float LandDetailStrength = 0.35f;

	UPROPERTY(EditAnywhere, Category = "Planet|Biome|Borders", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BiomeColorBlendWidth = 0.04f;

	UPROPERTY(EditAnywhere, Category = "Planet|Biome|Borders", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BiomeColorBlendStrength = 0.45f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Beaches")
	bool bEnableBeaches = true;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Beaches", meta = (ClampMin = "0.001", ClampMax = "0.25"))
	float BeachWidth = 0.035f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Beaches", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BeachChance = 0.65f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Beaches")
	float BeachNoiseFrequency = 8.0f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Beaches", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float RockyBeachChance = 0.35f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Mountains")
	float MountainRegionFrequency = 0.7f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Mountains")
	float MountainRidgeFrequency = 4.0f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Mountains")
	float MountainWarpStrength = 0.45f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Mountains")
	float MountainLevel = 0.3f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Mountains")
	float MountainBaseAmplitude = 150.f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Mountains")
	float MountainPeakAmplitude = 300.f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Mountains")
	float MountainBorder = 0.15f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Mountains")
	float MountainLowPersistence = 0.38f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Mountains")
	float MountainHighPersistence = 0.72f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Mountains")
	float MountainRidgeGain = 1.8f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Mountains")
	int32 MountainDetailOctaves = 5;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Legacy")
	float DetailFrequency = 6.0f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Legacy")
	float DetailAmplitude = 12.f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Legacy")
	int32 DetailOctaves = 5;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Legacy")
	float Lacunarity = 2.0f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain|Legacy")
	float Persistence = 0.5f;

	UPROPERTY(EditAnywhere, Category = "Planet|Terrain")
	int32 Seed = 1337;

	UPROPERTY(EditAnywhere, Category = "Planet|Colors")
	FLinearColor TropicsColor = FLinearColor(0.04f, 0.35f, 0.04f, 1.0f);

	UPROPERTY(EditAnywhere, Category = "Planet|Colors")
	FLinearColor TundraColor = FLinearColor(0.35f, 0.40f, 0.28f, 1.0f);

	UPROPERTY(EditAnywhere, Category = "Planet|Colors")
	FLinearColor TaigaColor = FLinearColor(0.12f, 0.32f, 0.18f, 1.0f);

	UPROPERTY(EditAnywhere, Category = "Planet|Colors")
	FLinearColor ForestColor = FLinearColor(0.10f, 0.48f, 0.16f, 1.0f);

	UPROPERTY(EditAnywhere, Category = "Planet|Colors")
	FLinearColor SavannaColor = FLinearColor(0.58f, 0.62f, 0.22f, 1.0f);

	UPROPERTY(EditAnywhere, Category = "Planet|Colors")
	FLinearColor ArcticColor = FLinearColor(0.9f, 0.95f, 1.0f, 1.0f);

	UPROPERTY(EditAnywhere, Category = "Planet|Colors")
	FLinearColor RockyCoastColor = FLinearColor(0.25f, 0.25f, 0.27f, 1.0f);

	UPROPERTY(EditAnywhere, Category = "Planet|Colors")
	FLinearColor DeepWaterColor = FLinearColor(0.02f, 0.08f, 0.22f, 1.0f);

	UPROPERTY(EditAnywhere, Category = "Planet|Colors")
	FLinearColor ShallowWaterColor = FLinearColor(0.08f, 0.35f, 0.55f, 1.0f);

	UPROPERTY(EditAnywhere, Category = "Planet|Colors")
	FLinearColor SandColor = FLinearColor(0.85f, 0.78f, 0.35f, 1.0f);

	UPROPERTY(EditAnywhere, Category = "Planet|Colors")
	FLinearColor PlainsColor = FLinearColor(0.12f, 0.65f, 0.12f, 1.0f);

	UPROPERTY(EditAnywhere, Category = "Planet|Colors")
	FLinearColor MountainColor = FLinearColor(0.3f, 0.3f, 0.3f, 1.0f);

	UPROPERTY(EditAnywhere, Category = "Planet|Materials")
	UMaterialInterface* SurfaceMaterial = nullptr;

	UPROPERTY(EditAnywhere, Category = "Planet|Debug")
	bool bShowChunks = false;

	UPROPERTY(EditAnywhere, Category = "Planet|Debug", meta = (ClampMin = "1", ClampMax = "64"))
	int32 DebugChunkEdgeSubdivisions = 8;

	UPROPERTY(EditAnywhere, Category = "Planet|Debug", meta = (ClampMin = "0.0"))
	float DebugChunkLineOffset = 1.5f;

	UPROPERTY(EditAnywhere, Category = "Planet|Debug", meta = (ClampMin = "0.1"))
	float DebugChunkLineThickness = 2.0f;

	UPROPERTY(EditAnywhere, Category = "Planet|Debug")
	FLinearColor DebugChunkLineColor = FLinearColor::Red;

	UPROPERTY(VisibleAnywhere, Category = "Planet|Debug")
	int32 CurrentChunkCount = 0;

	UFUNCTION(CallInEditor, Category = "Planet|Debug")
	void RebuildPlanet();

	UFUNCTION(BlueprintCallable, Category = "Planet|Debug")
	FPlanetDebugLegend GetDebugLegend() const;

	double GetRadius() const;

private:
	UPROPERTY(VisibleAnywhere, Category = "Planet")
	UProceduralMeshComponent* TerrainMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Planet")
	UProceduralMeshComponent* SkirtMesh = nullptr;

	FCubePlanetGenerator PlanetGenerator;

	bool bHasCachedCameraState = false;
	bool bForceLODUpdate = true;
	float LODUpdateTimer = 0.f;
	FVector LastCameraLocation = FVector::ZeroVector;

private:
	FPlanetGenerationSettings MakePlanetSettings() const;

	void CreateMeshCallbacks(
		FCreatePlanetMeshSectionCallback& OutCreateCallback,
		FClearPlanetMeshSectionCallback& OutClearCallback
	);

	bool TryGetLODReferenceLocation(FVector& OutCameraLocation) const;
	bool ShouldRefreshLOD(const FVector& CameraLocation) const;
	void CacheLODReferenceLocation(const FVector& CameraLocation);

	void UpdateLODTree();

	void DrawChunkDebug() const;
	void DrawChunkEdge(uint8 FaceIndex, const FVector2D& A, const FVector2D& B, int32 Depth) const;
	FVector GetSurfacePointWorld(uint8 FaceIndex, const FVector2D& Point2D, float ExtraOffset, int32 Depth) const;

	static EPlanetGenerationStage ConvertGenerationStage(EPlanetGenerationStageBP Stage);
	static EPlanetViewMode ConvertViewMode(EPlanetViewModeBP Mode);
};
