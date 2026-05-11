#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"

struct FChunkId
{
	int32 Index = 0;

	FChunkId() = default;

	explicit FChunkId(uint8 InFaceIndex)
		: Index(InFaceIndex + 8)
	{
		check(InFaceIndex < 6);
	}

	FChunkId(const FChunkId& Parent, uint8 Number)
		: Index((Parent.Index << 2) + Number)
	{
		check(Number < 4);
	}

	bool operator==(const FChunkId& Other) const
	{
		return Index == Other.Index;
	}

	bool operator<(const FChunkId& Other) const
	{
		return Index < Other.Index;
	}
};

FORCEINLINE uint32 GetTypeHash(const FChunkId& Id)
{
	return GetTypeHash(Id.Index);
}

struct FChunk
{
	FChunkId Id;
	uint8 FaceIndex = 0;
	uint32 Depth = 0;
	FVector2D Center = FVector2D::ZeroVector;
	double Size2D = 1.0;
	double Priority = 0.0;

	FChunk() = default;

	explicit FChunk(uint8 InFaceIndex)
		: Id(InFaceIndex)
		, FaceIndex(InFaceIndex)
	{
	}

	FChunk(const FChunk& Parent, uint8 Number)
		: Id(Parent.Id, Number)
		, FaceIndex(Parent.FaceIndex)
		, Depth(Parent.Depth + 1)
		, Size2D(Parent.Size2D * 0.5)
	{
		Center = Parent.Center + FVector2D(
			(-1 + (Number % 2) * 2) * Size2D,
			(-1 + (Number / 2 % 2) * 2) * Size2D
		);
	}

	bool operator==(const FChunk& Other) const
	{
		return Id == Other.Id;
	}

	bool operator<(const FChunk& Other) const
	{
		return Id < Other.Id;
	}
};

FORCEINLINE uint32 GetTypeHash(const FChunk& Chunk)
{
	return GetTypeHash(Chunk.Id);
}

struct FChunkStitchInfo
{
	int8 TopLODDelta = 0;
	int8 BottomLODDelta = 0;
	int8 LeftLODDelta = 0;
	int8 RightLODDelta = 0;
};

enum class EPlanetGenerationStage : uint8
{
	BaseShape,
	Climate,
	Biomes,
	BiomeRelief,
	Mountains
};

enum class EPlanetViewMode : uint8
{
	Normal,
	Height,
	Temperature,
	Moisture,
	Biomes,
	Continents,
	LandMask,
	MountainMask,
	MountainRidgeMask,
	OceanDepth
};

enum class EBiomeType : uint8
{
	Ocean,
	Tundra,
	Taiga,
	Forest,
	Savanna,
	Desert,
	Tropics,
	Mountains
};

struct FPlanetSample
{
	FVector BaseP = FVector::ZeroVector;
	FVector P = FVector::ZeroVector;

	bool bAboveSea = false;

	float Continent = 0.f;

	float Temperature = 0.f;
	float Moisture = 0.f;

	EBiomeType Biome = EBiomeType::Ocean;

	float BaseHeight = 0.f;
	float BiomeHeight = 0.f;
	float MountainHeight = 0.f;
	float FinalHeight = 0.f;

	float OceanDepth01 = 0.f;
	float MountainRegionMask = 0.f;
	float MountainRidgeMask = 0.f;
	float MountainBiomeWeight = 0.f;
	
	float BeachMask = 0.f;
	float BiomeBorderMask = 0.f;

	float Land01 = 0.f;

	FLinearColor Color = FLinearColor::Black;
};

struct FPlanetGenerationSettings
{
	bool bUseEqualAreaCubeWarp = true;

	double PlanetRadius = 500.0;

	int32 ChunkResolution = 31;
	int32 MaxLODLevel = 8;
	int32 MinLODLevel = 1;
	int32 TargetChunkBudget = 300;

	float BacksidePrioritySuppression = 0.95f;
	float LowAltitudeMaxWeight = 0.80f;
	float LowAltitudeFocusPower = 5.0f;
	float HighAltitudeFocusPower = 2.f;
	float ScreenPriorityPower = 0.8f;

	float SkirtDepth = 4.f;

	bool bEnableOcean = true;
	float OceanRadiusOffset = 1.0f;

	EPlanetGenerationStage GenerationStage = EPlanetGenerationStage::Mountains;
	EPlanetViewMode ViewMode = EPlanetViewMode::Normal;

	float ContinentFrequency = 0.8f;
	float ContinentSharpness = 1.8f;
	float SeaLevel = 0.36f;
	float CoastWidth = 0.03f;

	float LandRiseWidth = 0.045f;
	float ShoreReliefFadeWidth = 0.070f;
	float ShallowWaterWidth = 0.12f;
	float ShoreWaterLightening = 0.65f;
	float CoastalHeightBlendWidth = 0.16f;
	float BeachMaxHeight = 2.0f;
	float CoastalRisePower = 2.0f;
	float CoastalReliefFadeWidth = 0.18f;
	float CoastalMountainFadeWidth = 0.28f;

	float HeightAmplitude = 60.f;

	float TemperatureFrequency = 1.2f;
	float MoistureFrequency = 1.8f;
	float AltitudeTemperaturePenalty = 0.5f;

	float TemperatureLapsePerHeight = 0.012f;
	float SnowWeightFactor = 0.5f;

	float WarpStrength = 0.35f;
	float WarpFrequency = 2.0f;

	float TrenchFrequency = 1.2f;
	float OceanColorVariationFrequency = 12.0f;
	float OceanColorVariationStrength = 0.18f;

	FLinearColor ShoreWaterColor = FLinearColor(0.12f, 0.55f, 0.62f, 1.0f);

	float LandReliefAmplitude = 22.f;
	float LandReliefFrequency = 2.0f;
	float LandDetailFrequency = 7.0f;
	float LandDetailStrength = 0.35f;

	float BiomeColorBlendWidth = 0.04f;
	float BiomeColorBlendStrength = 0.45f;

	bool bEnableBeaches = true;
	float BeachWidth = 0.035f;
	float BeachChance = 0.65f;
	float BeachNoiseFrequency = 8.0f;
	float RockyBeachChance = 0.35f;

	float MountainRegionFrequency = 0.7f;
	float MountainRidgeFrequency = 4.0f;
	float MountainWarpStrength = 0.45f;
	float MountainLevel = 0.3f;
	float MountainBaseAmplitude = 150.f;
	float MountainPeakAmplitude = 300.f;
	float MountainBorder = 0.15f;
	float MountainLowPersistence = 0.38f;
	float MountainHighPersistence = 0.72f;
	float MountainRidgeGain = 1.8f;
	int32 MountainDetailOctaves = 5;

	float DetailFrequency = 6.0f;
	float DetailAmplitude = 12.f;
	int32 DetailOctaves = 5;
	float Lacunarity = 2.0f;
	float Persistence = 0.5f;

	int32 Seed = 1337;

	FLinearColor TropicsColor = FLinearColor(0.04f, 0.35f, 0.04f, 1.0f);
	FLinearColor TundraColor = FLinearColor(0.35f, 0.40f, 0.28f, 1.0f);
	FLinearColor TaigaColor = FLinearColor(0.12f, 0.32f, 0.18f, 1.0f);
	FLinearColor ForestColor = FLinearColor(0.10f, 0.48f, 0.16f, 1.0f);
	FLinearColor SavannaColor = FLinearColor(0.58f, 0.62f, 0.22f, 1.0f);
	FLinearColor ArcticColor = FLinearColor(0.9f, 0.95f, 1.0f, 1.0f);
	FLinearColor RockyCoastColor = FLinearColor(0.25f, 0.25f, 0.27f, 1.0f);
	FLinearColor DeepWaterColor = FLinearColor(0.02f, 0.08f, 0.22f, 1.0f);
	FLinearColor ShallowWaterColor = FLinearColor(0.08f, 0.35f, 0.55f, 1.0f);
	FLinearColor SandColor = FLinearColor(0.85f, 0.78f, 0.35f, 1.0f);
	FLinearColor PlainsColor = FLinearColor(0.12f, 0.65f, 0.12f, 1.0f);
	FLinearColor MountainColor = FLinearColor(0.3f, 0.3f, 0.3f, 1.0f);
};

struct FPlanetGeneratedMeshSection
{
	int32 SectionIndex = INDEX_NONE;

	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<FLinearColor> Colors;
	TArray<FProcMeshTangent> Tangents;
};

enum class EPlanetMeshSectionType : uint8
{
	Terrain,
	Skirt
};

using FCreatePlanetMeshSectionCallback = TFunction<void(
	EPlanetMeshSectionType SectionType,
	const FPlanetGeneratedMeshSection& MeshSection
)>;

using FClearPlanetMeshSectionCallback = TFunction<void(
	EPlanetMeshSectionType SectionType,
	int32 SectionIndex
)>;

class PLANETCORE_API FCubePlanetGenerator
{
public:
	FCubePlanetGenerator();

	void SetSettings(const FPlanetGenerationSettings& InSettings);
	const FPlanetGenerationSettings& GetSettings() const;

	void Rebuild(
		const FVector& LocalCameraPos,
		const FCreatePlanetMeshSectionCallback& CreateSectionCallback,
		const FClearPlanetMeshSectionCallback& ClearSectionCallback
	);

	void UpdateLODTree(
		const FVector& LocalCameraPos,
		const FCreatePlanetMeshSectionCallback& CreateSectionCallback,
		const FClearPlanetMeshSectionCallback& ClearSectionCallback
	);

	int32 GetCurrentChunkCount() const;
	const TMap<FChunk, int32>& GetActiveChunks() const;

	FVector GetSurfacePointLocal(uint8 FaceIndex, const FVector2D& Point2D, float ExtraOffset, int32 Depth) const;

	float GetDebugMinHeight() const;
	float GetDebugMaxHeight() const;

private:
	struct FFaceBasis
	{
		FVector Normal = FVector::ZeroVector;
		FVector Up = FVector::ZeroVector;
		FVector Right = FVector::ZeroVector;
	};

	FPlanetGenerationSettings Settings;

	FVector NoiseOffset = FVector::ZeroVector;
	FFaceBasis Faces[6];

	TMap<FChunkId, FChunkStitchInfo> ChunkStitchInfos;

	TMap<FChunk, int32> ActiveChunks;
	TArray<int32> FreeSectionIndices;
	int32 NextSectionIndex = 0;

private:
	void InitializeFaces();
	void ResetRuntimeState();

	void SyncActiveChunks(
		const TArray<FChunk>& NeededChunks,
		const FCreatePlanetMeshSectionCallback& CreateSectionCallback,
		const FClearPlanetMeshSectionCallback& ClearSectionCallback
	);

	void BuildLODLeaves(const FVector& LocalCameraPos, TMap<FChunkId, FChunk>& OutLeaves) const;
	void RecomputeLeafPriority(FChunk& Leaf, const FVector& LocalCameraPos) const;

	double EvaluateChunkPriority(
		uint8 FaceIndex,
		const FVector2D& Center2D,
		int32 Depth,
		const FVector& LocalCameraPos
	) const;

	void BuildChunkStitchData(const TMap<FChunkId, FChunk>& Leaves);
	FChunkStitchInfo GetChunkStitchInfo(const FChunk& Chunk) const;

	bool CanAffordRegularSplit(int32 CurrentLeafCount) const;

	void GenerateTerrainChunkMesh(
		const FChunk& Chunk,
		int32 SectionIndex,
		const FCreatePlanetMeshSectionCallback& CreateSectionCallback
	);

	void GenerateSkirtChunkMesh(
		const FChunk& Chunk,
		int32 SectionIndex,
		const FCreatePlanetMeshSectionCallback& CreateSectionCallback
	);

	float ComputeHeightAndColor(const FVector& UnitDir, FLinearColor& OutColor) const;

	FPlanetSample SamplePlanet(const FVector& UnitDir) const;

	float SampleContinent(const FVector& P) const;
	float SampleTemperature(const FVector& P, float ApproxHeight01, const FVector& UnitDir) const;
	float SampleMoisture(const FVector& P, float LandMask, const FVector& UnitDir) const;

	EBiomeType ResolveBiome(bool bAboveSea, float Temperature, float Moisture) const;

	float SampleOceanDepth01(const FVector& P, float Continent) const;
	float ComputeCoastalBaseHeight(float Continent) const;
	float SampleLandReliefHeight(const FVector& P, float Continent) const;
	float ComputeBeachMask(const FVector& P, float Continent) const;

	float SampleMountainHeight(
		const FVector& P,
		float LandMask,
		float Continent,
		float& OutRegionMask,
		float& OutRidgeMask
	) const;

	float ComputeMountainColorWeight(const FPlanetSample& S) const;
	float ComputeSnowWeight(const FPlanetSample& S) const;

	FLinearColor GetBiomeBaseColor(EBiomeType Biome) const;
	FLinearColor MakeOceanColor(const FPlanetSample& S) const;
	FLinearColor MakeSurfaceColor(const FPlanetSample& S) const;
	FLinearColor MakeDebugColor(const FPlanetSample& Sample) const;

	float WarpCubeCoord5(float T) const;
	FVector2D WarpCubeFaceCoords(const FVector2D& P) const;

	FVector GetPointOnCubeRaw(int32 FaceIndex, const FVector2D& Point2D) const;
	FVector GetPointOnCubeWarped(int32 FaceIndex, const FVector2D& Point2D) const;
	FVector GetPointOnCube(int32 FaceIndex, const FVector2D& Point2D) const;
	FVector GetDirectionOnSphere(int32 FaceIndex, const FVector2D& Point2D) const;

	float FBmSigned(const FVector& P, int32 Octaves) const;
	float FBm01(const FVector& P, int32 Octaves) const;
	float Ridged01(const FVector& P, int32 Octaves) const;

	static float SmoothStep(float a, float b, float x);
};
