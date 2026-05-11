#include "CubePlanetGenerator.h"

#include "KismetProceduralMeshLibrary.h"

#include <set>

namespace
{
	struct FBiomeClimateRect
	{
		EBiomeType Biome;

		float MinTemperature;
		float MaxTemperature;

		float MinMoisture;
		float MaxMoisture;

		bool Contains(float Temperature, float Moisture) const
		{
			return Temperature >= MinTemperature
				&& Temperature <= MaxTemperature
				&& Moisture >= MinMoisture
				&& Moisture <= MaxMoisture;
		}
	};

	static const TArray<FBiomeClimateRect>& GetBiomeClimateRects()
	{
		static const TArray<FBiomeClimateRect> Rects =
		{
			{EBiomeType::Tundra, 0.0f, 0.2f, 0.0f, 0.8f},
			{EBiomeType::Taiga, 0.0f, 0.2f, 0.8f, 1.0f},
			{EBiomeType::Tundra, 0.2f, 0.4f, 0.0f, 0.3f},
			{EBiomeType::Taiga, 0.2f, 0.4f, 0.3f, 1.0f},
			{EBiomeType::Desert, 0.4f, 0.7f, 0.0f, 0.2f},
			{EBiomeType::Savanna, 0.4f, 0.7f, 0.2f, 0.5f},
			{EBiomeType::Forest, 0.4f, 0.7f, 0.5f, 1.0f},
			{EBiomeType::Desert, 0.7f, 1.0f, 0.0f, 0.3f},
			{EBiomeType::Savanna, 0.7f, 1.0f, 0.3f, 0.6f},
			{EBiomeType::Tropics, 0.7f, 1.0f, 0.6f, 1.0f},
		};

		return Rects;
	}
}

FCubePlanetGenerator::FCubePlanetGenerator()
{
	InitializeFaces();
}

void FCubePlanetGenerator::InitializeFaces()
{
	Faces[0] = {FVector::ForwardVector, FVector::UpVector, FVector::RightVector};
	Faces[1] = {FVector::BackwardVector, FVector::UpVector, FVector::LeftVector};
	Faces[2] = {FVector::RightVector, FVector::UpVector, FVector::BackwardVector};
	Faces[3] = {FVector::LeftVector, FVector::UpVector, FVector::ForwardVector};
	Faces[4] = {FVector::UpVector, FVector::BackwardVector, FVector::RightVector};
	Faces[5] = {FVector::DownVector, FVector::ForwardVector, FVector::RightVector};
}

void FCubePlanetGenerator::SetSettings(const FPlanetGenerationSettings& InSettings)
{
	Settings = InSettings;
}

const FPlanetGenerationSettings& FCubePlanetGenerator::GetSettings() const
{
	return Settings;
}

int32 FCubePlanetGenerator::GetCurrentChunkCount() const
{
	return ActiveChunks.Num();
}

const TMap<FChunk, int32>& FCubePlanetGenerator::GetActiveChunks() const
{
	return ActiveChunks;
}

void FCubePlanetGenerator::ResetRuntimeState()
{
	ActiveChunks.Empty();
	FreeSectionIndices.Empty();
	ChunkStitchInfos.Empty();
	NextSectionIndex = 0;
}

void FCubePlanetGenerator::Rebuild(
	const FVector& LocalCameraPos,
	const FCreatePlanetMeshSectionCallback& CreateSectionCallback,
	const FClearPlanetMeshSectionCallback& ClearSectionCallback
)
{
	FRandomStream Rng(Settings.Seed);

	NoiseOffset = FVector(
		Rng.FRandRange(-10000.f, 10000.f),
		Rng.FRandRange(-10000.f, 10000.f),
		Rng.FRandRange(-10000.f, 10000.f)
	);

	ResetRuntimeState();

	UpdateLODTree(LocalCameraPos, CreateSectionCallback, ClearSectionCallback);
}

void FCubePlanetGenerator::UpdateLODTree(
	const FVector& LocalCameraPos,
	const FCreatePlanetMeshSectionCallback& CreateSectionCallback,
	const FClearPlanetMeshSectionCallback& ClearSectionCallback
)
{
	TMap<FChunkId, FChunk> Leaves;
	BuildLODLeaves(LocalCameraPos, Leaves);

	BuildChunkStitchData(Leaves);

	TArray<FChunk> NeededChunks;
	NeededChunks.Reserve(Leaves.Num());

	for (const auto& Pair : Leaves)
	{
		NeededChunks.Add(Pair.Value);
	}

	SyncActiveChunks(NeededChunks, CreateSectionCallback, ClearSectionCallback);
}

bool FCubePlanetGenerator::CanAffordRegularSplit(int32 CurrentLeafCount) const
{
	return (CurrentLeafCount + 3) <= Settings.TargetChunkBudget;
}

void FCubePlanetGenerator::BuildLODLeaves(const FVector& LocalCameraPos, TMap<FChunkId, FChunk>& OutLeaves) const
{
	OutLeaves.Reset();
	OutLeaves.Reserve(Settings.TargetChunkBudget + 100);

	std::set<std::pair<double, FChunk>, std::greater<std::pair<double, FChunk>>> SplitCandidates;

	for (uint8 FaceIdx = 0; FaceIdx < 6; ++FaceIdx)
	{
		FChunk Root(FaceIdx);
		Root.Priority = EvaluateChunkPriority(FaceIdx, FVector2D::ZeroVector, 0, LocalCameraPos);
		SplitCandidates.insert({Root.Priority, Root});
	}

	while (true)
	{
		if (!CanAffordRegularSplit(SplitCandidates.size() + OutLeaves.Num()))
		{
			break;
		}

		auto [Priority, Chunk] = *SplitCandidates.begin();
		SplitCandidates.erase(SplitCandidates.begin());

		if (Chunk.Depth >= static_cast<uint32>(Settings.MaxLODLevel))
		{
			OutLeaves.Add(Chunk.Id, Chunk);
			continue;
		}

		auto AddChunk = [&](const FChunk& Parent, const uint8 Number)
		{
			FChunk NewChunk(Parent, Number);
			RecomputeLeafPriority(NewChunk, LocalCameraPos);
			SplitCandidates.insert({NewChunk.Priority, NewChunk});
		};

		AddChunk(Chunk, 0);
		AddChunk(Chunk, 1);
		AddChunk(Chunk, 2);
		AddChunk(Chunk, 3);
	}

	for (const auto& Pair : SplitCandidates)
	{
		OutLeaves.Add(Pair.second.Id, Pair.second);
	}
}

void FCubePlanetGenerator::RecomputeLeafPriority(FChunk& Leaf, const FVector& LocalCameraPos) const
{
	Leaf.Priority = EvaluateChunkPriority(Leaf.FaceIndex, Leaf.Center, Leaf.Depth, LocalCameraPos);
}

double FCubePlanetGenerator::EvaluateChunkPriority(
	uint8 FaceIndex,
	const FVector2D& Center2D,
	int32 Depth,
	const FVector& LocalCameraPos
) const
{
	const FVector CameraDir = LocalCameraPos.GetSafeNormal();

	if (CameraDir.IsNearlyZero())
	{
		return 0.0;
	}

	const double Size2D = FMath::Pow(0.5, Depth);

	TArray<FVector, TInlineAllocator<5>> SampleDirs;
	SampleDirs.Add(GetDirectionOnSphere(FaceIndex, Center2D));
	SampleDirs.Add(GetDirectionOnSphere(FaceIndex, Center2D + FVector2D(-Size2D, -Size2D)));
	SampleDirs.Add(GetDirectionOnSphere(FaceIndex, Center2D + FVector2D(Size2D, -Size2D)));
	SampleDirs.Add(GetDirectionOnSphere(FaceIndex, Center2D + FVector2D(-Size2D, Size2D)));
	SampleDirs.Add(GetDirectionOnSphere(FaceIndex, Center2D + FVector2D(Size2D, Size2D)));

	double SumVisible = 0.0;
	double MaxVisible = 0.0;

	for (const FVector& Dir : SampleDirs)
	{
		const double Dot = FVector::DotProduct(CameraDir, Dir);
		const double Visible = FMath::Clamp((Dot + 0.05) / 1.05, 0.0, 1.0);

		SumVisible += Visible;
		MaxVisible = FMath::Max(MaxVisible, Visible);
	}

	const double AvgVisible = SumVisible / static_cast<double>(SampleDirs.Num());

	const double VisibilityFactor = FMath::Lerp(
		AvgVisible,
		MaxVisible,
		0.65
	);

	const FVector ChunkCenterDir = GetDirectionOnSphere(FaceIndex, Center2D);
	const FVector ChunkCenterPos = ChunkCenterDir * Settings.PlanetRadius;

	const double DistanceToChunk = FVector::Dist(LocalCameraPos, ChunkCenterPos);
	const double WorldChunkSize = Settings.PlanetRadius * Size2D * 2.0;

	const double ScreenSizeApprox =
		WorldChunkSize / FMath::Max(DistanceToChunk + WorldChunkSize, 1.0);

	const double ScreenPriority = FMath::Pow(ScreenSizeApprox, Settings.ScreenPriorityPower);

	return ScreenPriority * VisibilityFactor;
}

void FCubePlanetGenerator::BuildChunkStitchData(const TMap<FChunkId, FChunk>& Leaves)
{
	ChunkStitchInfos.Reset();
	ChunkStitchInfos.Reserve(Leaves.Num());

	struct FNeighborRef
	{
		bool bExternal = true;
		FChunk Chunk = FChunk(0);

		FNeighborRef() = default;

		explicit FNeighborRef(const FChunk& InChunk)
			: bExternal(false)
			  , Chunk(InChunk)
		{
		}
	};

	struct FNeighborSet
	{
		FNeighborRef Top;
		FNeighborRef Bottom;
		FNeighborRef Left;
		FNeighborRef Right;
	};

	enum class EEdgeSide : uint8
	{
		Top,
		Bottom,
		Left,
		Right
	};

	enum class EQuadrant : uint8
	{
		TopLeft,
		TopRight,
		BottomLeft,
		BottomRight
	};

	auto IsLeaf = [&](const FChunk& Chunk) -> bool
	{
		return Leaves.Contains(Chunk.Id);
	};

	auto MakeExternal = []() -> FNeighborRef
	{
		return FNeighborRef();
	};

	auto MakeInternal = [](const FChunk& Chunk) -> FNeighborRef
	{
		return FNeighborRef(Chunk);
	};

	auto GetQuadrant = [](const FChunk& Parent, const FChunk& Child) -> EQuadrant
	{
		const bool bLeft = Child.Center.X < Parent.Center.X;
		const bool bTop = Child.Center.Y > Parent.Center.Y;

		if (bLeft && bTop)
		{
			return EQuadrant::TopLeft;
		}

		if (!bLeft && bTop)
		{
			return EQuadrant::TopRight;
		}

		if (bLeft && !bTop)
		{
			return EQuadrant::BottomLeft;
		}

		return EQuadrant::BottomRight;
	};

	auto BuildChildren = [&](const FChunk& Parent, FChunk& OutTL, FChunk& OutTR, FChunk& OutBL, FChunk& OutBR)
	{
		TArray<FChunk, TInlineAllocator<4>> Children;

		Children.Add(FChunk(Parent, 0));
		Children.Add(FChunk(Parent, 1));
		Children.Add(FChunk(Parent, 2));
		Children.Add(FChunk(Parent, 3));

		bool bHasTL = false;
		bool bHasTR = false;
		bool bHasBL = false;
		bool bHasBR = false;

		for (const FChunk& Child : Children)
		{
			switch (GetQuadrant(Parent, Child))
			{
			case EQuadrant::TopLeft:
				OutTL = Child;
				bHasTL = true;
				break;

			case EQuadrant::TopRight:
				OutTR = Child;
				bHasTR = true;
				break;

			case EQuadrant::BottomLeft:
				OutBL = Child;
				bHasBL = true;
				break;

			case EQuadrant::BottomRight:
				OutBR = Child;
				bHasBR = true;
				break;
			}
		}

		check(bHasTL && bHasTR && bHasBL && bHasBR);
	};

	auto SelectAdjacentChild =
		[&](const FNeighborRef& Neighbor, EEdgeSide EdgeFromCurrent, bool bUpperOrRightHalf) -> FNeighborRef
	{
		if (Neighbor.bExternal || IsLeaf(Neighbor.Chunk))
		{
			return Neighbor;
		}

		FChunk TL(0), TR(0), BL(0), BR(0);
		BuildChildren(Neighbor.Chunk, TL, TR, BL, BR);

		switch (EdgeFromCurrent)
		{
		case EEdgeSide::Top:
			return bUpperOrRightHalf ? MakeInternal(BR) : MakeInternal(BL);

		case EEdgeSide::Bottom:
			return bUpperOrRightHalf ? MakeInternal(TR) : MakeInternal(TL);

		case EEdgeSide::Left:
			return bUpperOrRightHalf ? MakeInternal(BR) : MakeInternal(TR);

		case EEdgeSide::Right:
			return bUpperOrRightHalf ? MakeInternal(BL) : MakeInternal(TL);

		default:
			return MakeExternal();
		}
	};

	TFunction<void(const FChunk&, const FNeighborSet&)> Traverse;

	Traverse = [&](const FChunk& Chunk, const FNeighborSet& Neighbors)
	{
		if (IsLeaf(Chunk))
		{
			FChunkStitchInfo StitchInfo;

			auto CalcDelta = [&](const FNeighborRef& Neighbor) -> int8
			{
				if (Neighbor.bExternal)
				{
					return 0;
				}

				const FChunk* NeighborLeaf = Leaves.Find(Neighbor.Chunk.Id);

				if (!NeighborLeaf)
				{
					return 0;
				}

				if (NeighborLeaf->Depth >= Chunk.Depth)
				{
					return 0;
				}

				return static_cast<int8>(Chunk.Depth - NeighborLeaf->Depth);
			};

			StitchInfo.TopLODDelta = CalcDelta(Neighbors.Top);
			StitchInfo.BottomLODDelta = CalcDelta(Neighbors.Bottom);
			StitchInfo.LeftLODDelta = CalcDelta(Neighbors.Left);
			StitchInfo.RightLODDelta = CalcDelta(Neighbors.Right);

			ChunkStitchInfos.Add(Chunk.Id, StitchInfo);
			return;
		}

		FChunk TL(0), TR(0), BL(0), BR(0);
		BuildChildren(Chunk, TL, TR, BL, BR);

		{
			FNeighborSet ChildNeighbors;
			ChildNeighbors.Top = SelectAdjacentChild(Neighbors.Top, EEdgeSide::Top, false);
			ChildNeighbors.Bottom = MakeInternal(BL);
			ChildNeighbors.Left = SelectAdjacentChild(Neighbors.Left, EEdgeSide::Left, false);
			ChildNeighbors.Right = MakeInternal(TR);
			Traverse(TL, ChildNeighbors);
		}

		{
			FNeighborSet ChildNeighbors;
			ChildNeighbors.Top = SelectAdjacentChild(Neighbors.Top, EEdgeSide::Top, true);
			ChildNeighbors.Bottom = MakeInternal(BR);
			ChildNeighbors.Left = MakeInternal(TL);
			ChildNeighbors.Right = SelectAdjacentChild(Neighbors.Right, EEdgeSide::Right, false);
			Traverse(TR, ChildNeighbors);
		}

		{
			FNeighborSet ChildNeighbors;
			ChildNeighbors.Top = MakeInternal(TL);
			ChildNeighbors.Bottom = SelectAdjacentChild(Neighbors.Bottom, EEdgeSide::Bottom, false);
			ChildNeighbors.Left = SelectAdjacentChild(Neighbors.Left, EEdgeSide::Left, true);
			ChildNeighbors.Right = MakeInternal(BR);
			Traverse(BL, ChildNeighbors);
		}

		{
			FNeighborSet ChildNeighbors;
			ChildNeighbors.Top = MakeInternal(TR);
			ChildNeighbors.Bottom = SelectAdjacentChild(Neighbors.Bottom, EEdgeSide::Bottom, true);
			ChildNeighbors.Left = MakeInternal(BL);
			ChildNeighbors.Right = SelectAdjacentChild(Neighbors.Right, EEdgeSide::Right, true);
			Traverse(BR, ChildNeighbors);
		}
	};

	for (uint8 FaceIdx = 0; FaceIdx < 6; ++FaceIdx)
	{
		FChunk Root(FaceIdx);

		FNeighborSet RootNeighbors;
		RootNeighbors.Top = MakeExternal();
		RootNeighbors.Bottom = MakeExternal();
		RootNeighbors.Left = MakeExternal();
		RootNeighbors.Right = MakeExternal();

		Traverse(Root, RootNeighbors);
	}
}

FChunkStitchInfo FCubePlanetGenerator::GetChunkStitchInfo(const FChunk& Chunk) const
{
	if (const FChunkStitchInfo* Found = ChunkStitchInfos.Find(Chunk.Id))
	{
		return *Found;
	}

	return FChunkStitchInfo();
}

void FCubePlanetGenerator::SyncActiveChunks(
	const TArray<FChunk>& NeededChunks,
	const FCreatePlanetMeshSectionCallback& CreateSectionCallback,
	const FClearPlanetMeshSectionCallback& ClearSectionCallback
)
{
	TSet<FChunk> NeededSet;
	NeededSet.Reserve(NeededChunks.Num());

	for (const FChunk& Chunk : NeededChunks)
	{
		NeededSet.Add(Chunk);
	}

	TArray<FChunk> ChunksToRemove;
	ChunksToRemove.Reserve(ActiveChunks.Num());

	for (const TPair<FChunk, int32>& Pair : ActiveChunks)
	{
		if (!NeededSet.Contains(Pair.Key))
		{
			ChunksToRemove.Add(Pair.Key);

			if (ClearSectionCallback)
			{
				ClearSectionCallback(EPlanetMeshSectionType::Terrain, Pair.Value);
				ClearSectionCallback(EPlanetMeshSectionType::Skirt, Pair.Value);
			}

			FreeSectionIndices.Add(Pair.Value);
		}
	}

	for (const FChunk& Chunk : ChunksToRemove)
	{
		ActiveChunks.Remove(Chunk);
	}

	for (const FChunk& Chunk : NeededChunks)
	{
		if (!ActiveChunks.Contains(Chunk))
		{
			const int32 SectionIndex =
				FreeSectionIndices.Num() > 0
					? FreeSectionIndices.Pop()
					: NextSectionIndex++;

			ActiveChunks.Add(Chunk, SectionIndex);

			GenerateTerrainChunkMesh(Chunk, SectionIndex, CreateSectionCallback);
			GenerateSkirtChunkMesh(Chunk, SectionIndex, CreateSectionCallback);
		}
	}
}

void FCubePlanetGenerator::GenerateTerrainChunkMesh(
	const FChunk& Chunk,
	int32 SectionIndex,
	const FCreatePlanetMeshSectionCallback& CreateSectionCallback
)
{
	if (!CreateSectionCallback)
	{
		return;
	}

	const int32 SafeChunkResolution = FMath::Max(Settings.ChunkResolution, 2);
	const int32 NumVerts = SafeChunkResolution + 1;
	const double Step = 1.0 / SafeChunkResolution;
	const double Size2D = FMath::Pow(0.5, Chunk.Depth);

	const FChunkStitchInfo StitchInfo = GetChunkStitchInfo(Chunk);
	const int32 MaxSupportedLODDelta = FMath::FloorLog2(static_cast<uint32>(SafeChunkResolution));

	auto CollapseCoord = [&](int32 Coord, int32 LODDelta) -> int32
	{
		const int32 ClampedDelta = FMath::Clamp(LODDelta, 0, MaxSupportedLODDelta);

		if (ClampedDelta <= 0)
		{
			return Coord;
		}

		return (Coord >> ClampedDelta) << ClampedDelta;
	};

	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FVector2D> UVs;
	TArray<FLinearColor> Colors;
	TArray<FVector> Normals;
	TArray<FProcMeshTangent> Tangents;

	const int32 VertexCount = NumVerts * NumVerts;

	Vertices.Reserve(VertexCount);
	UVs.Reserve(VertexCount);
	Colors.Reserve(VertexCount);
	Normals.Reserve(VertexCount);
	Tangents.Reserve(VertexCount);
	Triangles.Reserve(SafeChunkResolution * SafeChunkResolution * 6);

	for (int32 y = 0; y < NumVerts; y++)
	{
		for (int32 x = 0; x < NumVerts; x++)
		{
			int32 StitchX = x;
			int32 StitchY = y;

			if (y == 0)
			{
				StitchX = CollapseCoord(StitchX, StitchInfo.BottomLODDelta);
			}
			else if (y == NumVerts - 1)
			{
				StitchX = CollapseCoord(StitchX, StitchInfo.TopLODDelta);
			}

			if (x == 0)
			{
				StitchY = CollapseCoord(StitchY, StitchInfo.LeftLODDelta);
			}
			else if (x == NumVerts - 1)
			{
				StitchY = CollapseCoord(StitchY, StitchInfo.RightLODDelta);
			}

			if ((x == 0 || x == NumVerts - 1) && (y == 0 || y == NumVerts - 1))
			{
				StitchX = x;
				StitchY = y;
			}

			const double CurX = Chunk.Center.X + (StitchX * Step * 2.0 * Size2D) - Size2D;
			const double CurY = Chunk.Center.Y + (StitchY * Step * 2.0 * Size2D) - Size2D;

			const FVector2D FacePoint(CurX, CurY);
			const FVector UnitSphereDir = GetDirectionOnSphere(Chunk.FaceIndex, FacePoint);

			FLinearColor VertexColor;
			const float Height = ComputeHeightAndColor(UnitSphereDir, VertexColor);

			const FVector VertexPos = UnitSphereDir * (Settings.PlanetRadius + Height);

			Vertices.Add(VertexPos);
			Colors.Add(VertexColor);
			UVs.Add(FVector2D(x * Step, y * Step));
			Normals.Add(UnitSphereDir);

			FVector TangentDir = Faces[Chunk.FaceIndex].Right;
			TangentDir = (TangentDir - UnitSphereDir * FVector::DotProduct(TangentDir, UnitSphereDir)).GetSafeNormal();

			if (TangentDir.IsNearlyZero())
			{
				TangentDir = FVector::CrossProduct(Faces[Chunk.FaceIndex].Up, UnitSphereDir).GetSafeNormal();
			}

			Tangents.Add(FProcMeshTangent(TangentDir, false));
		}
	}

	for (int32 y = 0; y < SafeChunkResolution; y++)
	{
		for (int32 x = 0; x < SafeChunkResolution; x++)
		{
			const int32 i = x + y * NumVerts;

			Triangles.Add(i + NumVerts);
			Triangles.Add(i + NumVerts + 1);
			Triangles.Add(i);

			Triangles.Add(i + NumVerts + 1);
			Triangles.Add(i + 1);
			Triangles.Add(i);
		}
	}

	FPlanetGeneratedMeshSection MeshSection;
	MeshSection.SectionIndex = SectionIndex;
	MeshSection.Vertices = MoveTemp(Vertices);
	MeshSection.Triangles = MoveTemp(Triangles);
	MeshSection.Normals = MoveTemp(Normals);
	MeshSection.UVs = MoveTemp(UVs);
	MeshSection.Colors = MoveTemp(Colors);
	MeshSection.Tangents = MoveTemp(Tangents);

	CreateSectionCallback(EPlanetMeshSectionType::Terrain, MeshSection);
}

void FCubePlanetGenerator::GenerateSkirtChunkMesh(
	const FChunk& Chunk,
	int32 SectionIndex,
	const FCreatePlanetMeshSectionCallback& CreateSectionCallback
)
{
	if (!CreateSectionCallback)
	{
		return;
	}

	if (Settings.SkirtDepth <= 0.0f)
	{
		FPlanetGeneratedMeshSection EmptySection;
		EmptySection.SectionIndex = SectionIndex;
		CreateSectionCallback(EPlanetMeshSectionType::Skirt, EmptySection);
		return;
	}

	const int32 SafeChunkResolution = FMath::Max(Settings.ChunkResolution, 2);
	const int32 NumVerts = SafeChunkResolution + 1;
	const double Step = 1.0 / SafeChunkResolution;
	const double Size2D = FMath::Pow(0.5, Chunk.Depth);

	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FVector2D> UVs;
	TArray<FLinearColor> Colors;

	Vertices.Reserve(NumVerts * 4 * 2);
	UVs.Reserve(NumVerts * 4 * 2);
	Colors.Reserve(NumVerts * 4 * 2);
	Triangles.Reserve((NumVerts - 1) * 4 * 6);

	auto AddSkirtStrip = [&](const TArray<FVector2D>& EdgePoints)
	{
		const int32 BaseIndex = Vertices.Num();

		for (int32 i = 0; i < EdgePoints.Num(); ++i)
		{
			const FVector2D P2 = EdgePoints[i];
			const FVector UnitSphereDir = GetDirectionOnSphere(Chunk.FaceIndex, P2);

			FLinearColor VertexColor;
			const float Height = ComputeHeightAndColor(UnitSphereDir, VertexColor);

			const FVector TopVertex = UnitSphereDir * (Settings.PlanetRadius + Height);
			const FVector BottomVertex = TopVertex - UnitSphereDir * Settings.SkirtDepth;

			Vertices.Add(TopVertex);
			UVs.Add(FVector2D(static_cast<float>(i) / static_cast<float>(EdgePoints.Num() - 1), 0.f));
			Colors.Add(VertexColor);

			Vertices.Add(BottomVertex);
			UVs.Add(FVector2D(static_cast<float>(i) / static_cast<float>(EdgePoints.Num() - 1), 1.f));
			Colors.Add(VertexColor);
		}

		for (int32 i = 0; i < EdgePoints.Num() - 1; ++i)
		{
			const int32 Top0 = BaseIndex + i * 2;
			const int32 Bottom0 = BaseIndex + i * 2 + 1;
			const int32 Top1 = BaseIndex + (i + 1) * 2;
			const int32 Bottom1 = BaseIndex + (i + 1) * 2 + 1;

			Triangles.Add(Bottom1);
			Triangles.Add(Bottom0);
			Triangles.Add(Top0);

			Triangles.Add(Top1);
			Triangles.Add(Bottom1);
			Triangles.Add(Top0);
		}
	};

	TArray<FVector2D> EdgePoints;
	EdgePoints.Reserve(NumVerts);

	EdgePoints.Reset();
	for (int32 i = 0; i < NumVerts; ++i)
	{
		const double CurX = Chunk.Center.X + (i * Step * 2.0 * Size2D) - Size2D;
		const double CurY = Chunk.Center.Y - Size2D;
		EdgePoints.Add(FVector2D(CurX, CurY));
	}
	AddSkirtStrip(EdgePoints);

	EdgePoints.Reset();
	for (int32 i = 0; i < NumVerts; ++i)
	{
		const double CurX = Chunk.Center.X + Size2D;
		const double CurY = Chunk.Center.Y + (i * Step * 2.0 * Size2D) - Size2D;
		EdgePoints.Add(FVector2D(CurX, CurY));
	}
	AddSkirtStrip(EdgePoints);

	EdgePoints.Reset();
	for (int32 i = 0; i < NumVerts; ++i)
	{
		const double CurX = Chunk.Center.X + ((NumVerts - 1 - i) * Step * 2.0 * Size2D) - Size2D;
		const double CurY = Chunk.Center.Y + Size2D;
		EdgePoints.Add(FVector2D(CurX, CurY));
	}
	AddSkirtStrip(EdgePoints);

	EdgePoints.Reset();
	for (int32 i = 0; i < NumVerts; ++i)
	{
		const double CurX = Chunk.Center.X - Size2D;
		const double CurY = Chunk.Center.Y + ((NumVerts - 1 - i) * Step * 2.0 * Size2D) - Size2D;
		EdgePoints.Add(FVector2D(CurX, CurY));
	}
	AddSkirtStrip(EdgePoints);

	TArray<FVector> Normals;
	TArray<FProcMeshTangent> Tangents;

	UKismetProceduralMeshLibrary::CalculateTangentsForMesh(
		Vertices,
		Triangles,
		UVs,
		Normals,
		Tangents
	);

	FPlanetGeneratedMeshSection MeshSection;
	MeshSection.SectionIndex = SectionIndex;
	MeshSection.Vertices = MoveTemp(Vertices);
	MeshSection.Triangles = MoveTemp(Triangles);
	MeshSection.Normals = MoveTemp(Normals);
	MeshSection.UVs = MoveTemp(UVs);
	MeshSection.Colors = MoveTemp(Colors);
	MeshSection.Tangents = MoveTemp(Tangents);

	CreateSectionCallback(EPlanetMeshSectionType::Skirt, MeshSection);
}

float FCubePlanetGenerator::WarpCubeCoord5(float x) const
{
	constexpr double k1 = 0.7456;
	constexpr double k2 = 0.0941;
	constexpr double k3 = 0.1603;

	const double x2 = x * x;
	const double x3 = x2 * x;
	const double x5 = x3 * x2;

	return k1 * x + k2 * x3 + k3 * x5;
}

FVector2D FCubePlanetGenerator::WarpCubeFaceCoords(const FVector2D& P) const
{
	return FVector2D(WarpCubeCoord5(P.X), WarpCubeCoord5(P.Y));
}

FVector FCubePlanetGenerator::GetPointOnCubeRaw(int32 FaceIndex, const FVector2D& Point2D) const
{
	return Faces[FaceIndex].Normal
		+ Faces[FaceIndex].Right * Point2D.X
		+ Faces[FaceIndex].Up * Point2D.Y;
}

FVector FCubePlanetGenerator::GetPointOnCubeWarped(int32 FaceIndex, const FVector2D& Point2D) const
{
	const FVector2D FaceCoords = Settings.bUseEqualAreaCubeWarp ? WarpCubeFaceCoords(Point2D) : Point2D;
	return GetPointOnCubeRaw(FaceIndex, FaceCoords);
}

FVector FCubePlanetGenerator::GetPointOnCube(int32 FaceIndex, const FVector2D& Point2D) const
{
	return GetPointOnCubeWarped(FaceIndex, Point2D);
}

FVector FCubePlanetGenerator::GetDirectionOnSphere(int32 FaceIndex, const FVector2D& Point2D) const
{
	return GetPointOnCubeWarped(FaceIndex, Point2D).GetSafeNormal();
}

FVector FCubePlanetGenerator::GetSurfacePointLocal(uint8 FaceIndex, const FVector2D& Point2D, float ExtraOffset,
                                                   int32 Depth) const
{
	const FVector UnitSphereDir = GetDirectionOnSphere(FaceIndex, Point2D);

	FLinearColor DummyColor;
	const float Height = ComputeHeightAndColor(UnitSphereDir, DummyColor);

	return UnitSphereDir * (Settings.PlanetRadius + Height + ExtraOffset);
}

FLinearColor FCubePlanetGenerator::GetBiomeBaseColor(EBiomeType Biome) const
{
	switch (Biome)
	{
	case EBiomeType::Ocean:
		return Settings.DeepWaterColor;

	case EBiomeType::Tundra:
		return Settings.TundraColor;

	case EBiomeType::Taiga:
		return Settings.TaigaColor;

	case EBiomeType::Forest:
		return Settings.ForestColor;

	case EBiomeType::Savanna:
		return Settings.SavannaColor;

	case EBiomeType::Desert:
		return Settings.SandColor;

	case EBiomeType::Tropics:
		return Settings.TropicsColor;

	case EBiomeType::Mountains:
		return Settings.MountainColor;

	default:
		return Settings.ForestColor;
	}
}

float FCubePlanetGenerator::SampleContinent(const FVector& P) const
{
	float C = FBm01(P * Settings.ContinentFrequency, 5);
	C = FMath::Pow(C, Settings.ContinentSharpness);
	return C;
}

float FCubePlanetGenerator::SampleTemperature(const FVector& P, float ApproxHeight01, const FVector& UnitDir) const
{
	const float Latitude = FMath::Abs(UnitDir.Z);

	float T = 1.0f - Latitude;
	T += FBmSigned(P * Settings.TemperatureFrequency, 3) * 0.20f;
	T -= ApproxHeight01 * Settings.AltitudeTemperaturePenalty;

	return FMath::Clamp(T, 0.0f, 1.0f);
}

float FCubePlanetGenerator::SampleMoisture(const FVector& P, float LandMask, const FVector& UnitDir) const
{
	float M = FBm01(P * Settings.MoistureFrequency, 4);

	M += (1.0f - FMath::Abs(UnitDir.Z)) * 0.10f;
	M += (1.0f - FMath::Abs(LandMask - 0.5f) * 2.0f) * 0.08f;

	return FMath::Clamp(M, 0.0f, 1.0f);
}

EBiomeType FCubePlanetGenerator::ResolveBiome(bool bAboveSea, float Temperature, float Moisture) const
{
	if (!bAboveSea)
	{
		return EBiomeType::Ocean;
	}

	Temperature = FMath::Clamp(Temperature, 0.0f, 1.0f);
	Moisture = FMath::Clamp(Moisture, 0.0f, 1.0f);

	const TArray<FBiomeClimateRect>& Rects = GetBiomeClimateRects();

	for (const FBiomeClimateRect& Rect : Rects)
	{
		if (Rect.Contains(Temperature, Moisture))
		{
			return Rect.Biome;
		}
	}

	return EBiomeType::Tundra;
}

float FCubePlanetGenerator::SampleOceanDepth01(const FVector& P, float Continent) const
{
	const float DistanceBelowSea = FMath::Max(Settings.SeaLevel - Continent, 0.0f);

	float Depth01 = SmoothStep(0.0f, Settings.ShallowWaterWidth, DistanceBelowSea);

	const float BroadDepthNoise = FBmSigned(P * 2.5f + FVector(17, 43, 91), 3) * 0.10f;
	const float DetailDepthNoise = FBmSigned(P * 9.0f + FVector(73, 11, 29), 3) * 0.035f;

	Depth01 += BroadDepthNoise * SmoothStep(0.15f, 0.85f, Depth01);
	Depth01 += DetailDepthNoise * SmoothStep(0.05f, 0.65f, Depth01);

	const float TrenchNoise = Ridged01(P * Settings.TrenchFrequency, 4);

	const float TrenchMask =
		SmoothStep(0.78f, 0.92f, TrenchNoise) *
		SmoothStep(0.45f, 0.90f, Depth01);

	Depth01 += TrenchMask * 0.25f;

	return FMath::Clamp(Depth01, 0.0f, 1.0f);
}

float FCubePlanetGenerator::ComputeCoastalBaseHeight(float Continent) const
{
	const float AboveSea = FMath::Max(Continent - Settings.SeaLevel, 0.0f);

	if (Continent < Settings.SeaLevel)
	{
		return 0.0f;
	}

	float Inland01 = SmoothStep(
		0.0f,
		FMath::Max(Settings.CoastalHeightBlendWidth, 0.0001f),
		AboveSea
	);

	Inland01 = FMath::Pow(Inland01, Settings.CoastalRisePower);

	const float NormalContinentHeight = AboveSea * Settings.HeightAmplitude;
	const float BeachHeight = Settings.BeachMaxHeight * Inland01;

	const float Height = FMath::Lerp(
		BeachHeight,
		NormalContinentHeight,
		Inland01
	);

	return FMath::Max(Height, 0.0f);
}

float FCubePlanetGenerator::SampleLandReliefHeight(const FVector& P, float Continent) const
{
	const float AboveSea = FMath::Max(Continent - Settings.SeaLevel, 0.0f);

	if (Continent < Settings.SeaLevel)
	{
		return 0.0f;
	}

	const float ReliefFade = SmoothStep(
		0.0f,
		FMath::Max(Settings.CoastalReliefFadeWidth, 0.0001f),
		AboveSea
	);

	const float Broad = FBmSigned(P * Settings.LandReliefFrequency, 4);
	const float Detail = FBmSigned(P * Settings.LandDetailFrequency, 4);

	const float Relief =
		Broad * Settings.LandReliefAmplitude +
		Detail * Settings.LandReliefAmplitude * Settings.LandDetailStrength;

	return Relief * ReliefFade;
}

float FCubePlanetGenerator::ComputeBeachMask(const FVector& P, float Continent) const
{
	if (!Settings.bEnableBeaches)
	{
		return 0.0f;
	}

	if (Continent < Settings.SeaLevel)
	{
		return 0.0f;
	}

	const float HeightAboveSea01 = FMath::Max(Continent - Settings.SeaLevel, 0.0f);

	const float BeachBand = 1.0f - SmoothStep(
		0.0f,
		Settings.BeachWidth,
		HeightAboveSea01
	);

	return FMath::Clamp(BeachBand, 0.0f, 1.0f);
}

float FCubePlanetGenerator::SampleMountainHeight(
	const FVector& P,
	float LandMask,
	float Continent,
	float& OutRegionMask,
	float& OutRidgeMask
) const
{
	OutRegionMask = 0.f;
	OutRidgeMask = 0.f;

	if (LandMask <= 0.0f)
	{
		return 0.0f;
	}

	float Region = FBm01(P * Settings.MountainRegionFrequency, 3);
	Region = SmoothStep(0.55f, 0.75f, Region);

	const float ContinentMask = SmoothStep(Settings.MountainLevel, 1.0f, Continent);
	const float RegionMask = LandMask * Region * ContinentMask;

	if (RegionMask <= 0.0f)
	{
		return 0.0f;
	}

	const FVector RidgeWarp = FVector(
		FBmSigned(P * 1.3f + FVector(31, 0, 0), 2),
		FBmSigned(P * 1.3f + FVector(0, 37, 0), 2),
		FBmSigned(P * 1.3f + FVector(0, 0, 41), 2)
	) * Settings.MountainWarpStrength;

	const FVector MacroP = P + RidgeWarp * 0.35f;

	const float MacroA = FBmSigned(MacroP * (Settings.MountainRidgeFrequency * 0.22f), 3);
	const float MacroB = FBmSigned(MacroP * (Settings.MountainRidgeFrequency * 0.45f) + FVector(17, 31, 11), 2);

	float MacroMass = FMath::Max(0.0f, 0.65f * MacroA + 0.35f * MacroB);
	MacroMass = SmoothStep(0.05f, 0.55f, MacroMass) * Settings.MountainBaseAmplitude;

	float Sum = 0.0f;
	float Amp = 1.0f;
	float Freq = Settings.MountainRidgeFrequency;
	float Weight = 1.0f;
	float Norm = 0.0f;

	for (int32 i = 0; i < Settings.MountainDetailOctaves; ++i)
	{
		const FVector RP = (P * Freq) + RidgeWarp * (0.75f + 0.15f * i);
		const float N = FMath::PerlinNoise3D(RP);

		float Ridge = 1.0f - FMath::Abs(N);
		Ridge *= Ridge;

		const float Peakness = SmoothStep(0.35f, 0.85f, Ridge);
		const float LocalPersistence = FMath::Lerp(Settings.MountainLowPersistence, Settings.MountainHighPersistence,
		                                           Peakness);

		const float Signal = Ridge * Weight;

		Sum += Signal * Amp;
		Norm += Amp;

		Weight = FMath::Clamp(Signal * Settings.MountainRidgeGain, 0.0f, 1.0f);
		Amp *= LocalPersistence;
		Freq *= 2.05f;
	}

	const float RidgeNorm = Norm > 0.0f ? Sum / Norm : 0.0f;
	const float RidgeBody = RidgeNorm * Settings.MountainPeakAmplitude;
	const float PeakBoostMask = SmoothStep(0.45f, 0.85f, RidgeNorm);
	const float PeakBoost = PeakBoostMask * PeakBoostMask * (Settings.MountainPeakAmplitude * 0.35f);

	OutRegionMask = RegionMask;
	OutRidgeMask = SmoothStep(0.35f, 0.70f, RidgeNorm) * RegionMask;

	return RegionMask * (MacroMass + RidgeBody + PeakBoost);
}

FLinearColor FCubePlanetGenerator::MakeOceanColor(const FPlanetSample& S) const
{
	FLinearColor OceanColor = FMath::Lerp(
		Settings.ShallowWaterColor,
		Settings.DeepWaterColor,
		S.OceanDepth01
	);

	const float DistanceBelowSea = FMath::Max(Settings.SeaLevel - S.Continent, 0.0f);

	const float ShoreWaterMask = 1.0f - SmoothStep(
		0.0f,
		Settings.ShallowWaterWidth,
		DistanceBelowSea
	);

	OceanColor = FMath::Lerp(
		OceanColor,
		Settings.ShoreWaterColor,
		ShoreWaterMask * Settings.ShoreWaterLightening
	);

	const float BroadNoise = FBmSigned(S.P * Settings.OceanColorVariationFrequency + FVector(31, 7, 53), 3);
	const float DetailNoise = FBmSigned(S.P * (Settings.OceanColorVariationFrequency * 3.5f) + FVector(97, 13, 41), 2);

	const float ColorNoise = BroadNoise * 0.75f + DetailNoise * 0.25f;

	const FLinearColor Lighter = FLinearColor(
		OceanColor.R + 0.06f,
		OceanColor.G + 0.08f,
		OceanColor.B + 0.10f,
		1.0f
	);

	const FLinearColor Darker = FLinearColor(
		OceanColor.R * 0.75f,
		OceanColor.G * 0.80f,
		OceanColor.B * 0.90f,
		1.0f
	);

	const float NoiseAlpha = FMath::Abs(ColorNoise) * Settings.OceanColorVariationStrength;

	if (ColorNoise >= 0.0f)
	{
		OceanColor = FMath::Lerp(OceanColor, Lighter, NoiseAlpha);
	}
	else
	{
		OceanColor = FMath::Lerp(OceanColor, Darker, NoiseAlpha);
	}

	OceanColor.R = FMath::Clamp(OceanColor.R, 0.0f, 1.0f);
	OceanColor.G = FMath::Clamp(OceanColor.G, 0.0f, 1.0f);
	OceanColor.B = FMath::Clamp(OceanColor.B, 0.0f, 1.0f);
	OceanColor.A = 1.0f;

	return OceanColor;
}

float FCubePlanetGenerator::ComputeMountainColorWeight(const FPlanetSample& S) const
{
	if (S.Biome == EBiomeType::Ocean)
	{
		return 0.0f;
	}

	const float RidgeW = SmoothStep(Settings.MountainBorder - 0.10f, Settings.MountainBorder + 0.12f,
	                                S.MountainRidgeMask);
	const float RegionW = SmoothStep(0.30f, 0.75f, S.MountainRegionMask);
	const float HeightW = SmoothStep(180.0f, 650.0f, S.FinalHeight);

	float W = FMath::Max(RidgeW, RegionW * 0.60f);
	W = FMath::Max(W, HeightW * 0.35f);

	if (S.Biome == EBiomeType::Mountains)
	{
		W = FMath::Max(W, 0.72f);
	}

	W = FMath::Pow(FMath::Clamp(W, 0.0f, 1.0f), 0.70f);

	return W;
}

float FCubePlanetGenerator::ComputeSnowWeight(const FPlanetSample& S) const
{
	if (S.Biome == EBiomeType::Ocean)
	{
		return 0.0f;
	}

	const float HeightAboveSea = FMath::Max(S.FinalHeight, 0.0f);

	const float EffectiveTemp = S.Temperature - HeightAboveSea * Settings.TemperatureLapsePerHeight;
	const float Coldness = 1.0f - FMath::Clamp(EffectiveTemp, 0.0f, 1.0f);

	const float TempFactor = SmoothStep(0.65f, 0.85f, Coldness);
	const float HeightFactor = SmoothStep(80.0f, 450.0f, HeightAboveSea);

	const float MountainFactor = ComputeMountainColorWeight(S);

	float SnowW = HeightFactor * TempFactor * Settings.SnowWeightFactor;
	SnowW *= 1.0f + MountainFactor * 0.5f;

	return FMath::Clamp(SnowW, 0.0f, 1.0f);
}

FLinearColor FCubePlanetGenerator::MakeSurfaceColor(const FPlanetSample& S) const
{
	if (S.Biome == EBiomeType::Ocean)
	{
		return MakeOceanColor(S);
	}

	FLinearColor LandColor = GetBiomeBaseColor(S.Biome);

	if (S.BeachMask > 0.0f)
	{
		LandColor = FMath::Lerp(LandColor, Settings.SandColor, S.BeachMask);
	}

	const float RockW = ComputeMountainColorWeight(S);
	const float SnowW = ComputeSnowWeight(S);

	const FLinearColor RockColor = FLinearColor(0.48f, 0.47f, 0.45f, 1.0f);
	const FLinearColor SnowColor = FLinearColor(0.93f, 0.96f, 1.00f, 1.0f);

	FLinearColor Result = LandColor;

	Result = FMath::Lerp(Result, RockColor, RockW);
	Result = FMath::Lerp(Result, SnowColor, SnowW);

	Result.A = 1.0f;

	return Result;
}

FLinearColor FCubePlanetGenerator::MakeDebugColor(const FPlanetSample& S) const
{
	switch (Settings.ViewMode)
	{
	case EPlanetViewMode::Height:
		{
			const float MinH = GetDebugMinHeight();
			const float MaxH = GetDebugMaxHeight();
			const float h = FMath::Clamp((S.FinalHeight - MinH) / FMath::Max(MaxH - MinH, 1.0f), 0.f, 1.f);
			return FLinearColor(h, h, h, 1.f);
		}

	case EPlanetViewMode::Temperature:
		return FLinearColor(S.Temperature, 0.f, 1.0f - S.Temperature, 1.f);

	case EPlanetViewMode::Moisture:
		return FLinearColor(0.f, S.Moisture, 1.0f - S.Moisture, 1.f);

	case EPlanetViewMode::Biomes:
		{
			if (S.Biome == EBiomeType::Ocean)
			{
				return MakeOceanColor(S);
			}

			return GetBiomeBaseColor(S.Biome);
		}

	case EPlanetViewMode::Continents:
		return FLinearColor(S.Continent, S.Continent, S.Continent, 1.f);

	case EPlanetViewMode::LandMask:
		return FLinearColor(S.Land01, S.Land01, S.Land01, 1.f);

	case EPlanetViewMode::MountainMask:
		return FLinearColor(S.MountainRegionMask, S.MountainRegionMask, S.MountainRegionMask, 1.f);

	case EPlanetViewMode::MountainRidgeMask:
		return FLinearColor(S.MountainRidgeMask, S.MountainRidgeMask, S.MountainRidgeMask, 1.f);

	case EPlanetViewMode::OceanDepth:
		return MakeOceanColor(S);

	case EPlanetViewMode::Normal:
	default:
		break;
	}

	return MakeSurfaceColor(S);
}

FPlanetSample FCubePlanetGenerator::SamplePlanet(const FVector& UnitDir) const
{
	FPlanetSample S;

	S.BaseP = UnitDir + NoiseOffset * 0.0001f;

	const FVector Warp = FVector(
		FBmSigned(S.BaseP * Settings.WarpFrequency + FVector(11, 0, 0), 3),
		FBmSigned(S.BaseP * Settings.WarpFrequency + FVector(0, 17, 0), 3),
		FBmSigned(S.BaseP * Settings.WarpFrequency + FVector(0, 0, 23), 3)
	) * Settings.WarpStrength;

	S.P = S.BaseP + Warp;

	S.Continent = SampleContinent(S.P);
	S.bAboveSea = S.Continent > Settings.SeaLevel;

	S.Land01 = SmoothStep(
		Settings.SeaLevel,
		Settings.SeaLevel + Settings.LandRiseWidth,
		S.Continent
	);

	S.OceanDepth01 = SampleOceanDepth01(S.P, S.Continent);

	S.BaseHeight = ComputeCoastalBaseHeight(S.Continent);
	S.FinalHeight = S.BaseHeight;

	if (Settings.GenerationStage == EPlanetGenerationStage::BaseShape)
	{
		S.Biome = S.bAboveSea ? EBiomeType::Forest : EBiomeType::Ocean;
		S.Color = MakeDebugColor(S);
		return S;
	}

	const float ApproxHeight01 = FMath::Max(S.BaseHeight, 0.0f) / FMath::Max(Settings.HeightAmplitude, 1.0f);

	S.Temperature = SampleTemperature(S.P, ApproxHeight01, UnitDir);
	S.Moisture = SampleMoisture(S.P, S.Land01, UnitDir);

	if (Settings.GenerationStage == EPlanetGenerationStage::Climate)
	{
		S.Biome = S.bAboveSea ? EBiomeType::Forest : EBiomeType::Ocean;
		S.Color = MakeDebugColor(S);
		return S;
	}

	S.Biome = ResolveBiome(S.bAboveSea, S.Temperature, S.Moisture);

	if (Settings.GenerationStage == EPlanetGenerationStage::Biomes)
	{
		S.Color = MakeDebugColor(S);
		return S;
	}

	if (S.bAboveSea)
	{
		S.BiomeHeight = SampleLandReliefHeight(S.P, S.Continent);
		S.FinalHeight += S.BiomeHeight;

		S.BeachMask = ComputeBeachMask(S.P, S.Continent);

		S.FinalHeight = FMath::Max(S.FinalHeight, 0.0f);
	}

	if (Settings.GenerationStage == EPlanetGenerationStage::BiomeRelief)
	{
		S.Color = MakeDebugColor(S);
		return S;
	}

	if (S.bAboveSea)
	{
		S.MountainHeight = SampleMountainHeight(
			S.P,
			S.Land01,
			S.Continent,
			S.MountainRegionMask,
			S.MountainRidgeMask
		);

		S.FinalHeight += S.MountainHeight;

		S.MountainBiomeWeight = S.MountainRidgeMask;

		if (S.MountainRidgeMask > Settings.MountainBorder)
		{
			S.Biome = EBiomeType::Mountains;
		}
	}

	S.Color = MakeDebugColor(S);

	return S;
}

float FCubePlanetGenerator::ComputeHeightAndColor(const FVector& UnitDir, FLinearColor& OutColor) const
{
	const FPlanetSample Sample = SamplePlanet(UnitDir);
	OutColor = Sample.Color;
	return Sample.FinalHeight;
}

float FCubePlanetGenerator::GetDebugMinHeight() const
{
	return 0.0f;
}

float FCubePlanetGenerator::GetDebugMaxHeight() const
{
	return Settings.HeightAmplitude + Settings.LandReliefAmplitude + Settings.MountainBaseAmplitude + Settings.
		MountainPeakAmplitude * 1.35f;
}

float FCubePlanetGenerator::FBmSigned(const FVector& P, int32 Octaves) const
{
	float Sum = 0.f;
	float Amp = 1.f;
	float Freq = 1.f;
	float Norm = 0.f;

	for (int32 i = 0; i < Octaves; ++i)
	{
		Sum += FMath::PerlinNoise3D(P * Freq) * Amp;
		Norm += Amp;
		Amp *= Settings.Persistence;
		Freq *= Settings.Lacunarity;
	}

	return Norm > 0.f ? Sum / Norm : 0.f;
}

float FCubePlanetGenerator::FBm01(const FVector& P, int32 Octaves) const
{
	return FBmSigned(P, Octaves) * 0.5f + 0.5f;
}

float FCubePlanetGenerator::Ridged01(const FVector& P, int32 Octaves) const
{
	float Sum = 0.f;
	float Amp = 1.f;
	float Freq = 1.f;
	float Norm = 0.f;

	for (int32 i = 0; i < Octaves; ++i)
	{
		const float n = 1.f - FMath::Abs(FMath::PerlinNoise3D(P * Freq));
		Sum += n * n * Amp;
		Norm += Amp;
		Amp *= Settings.Persistence;
		Freq *= Settings.Lacunarity;
	}

	return Norm > 0.f ? Sum / Norm : 0.f;
}

float FCubePlanetGenerator::SmoothStep(float a, float b, float x)
{
	const float Den = b - a;

	if (FMath::IsNearlyZero(Den))
	{
		return x < a ? 0.f : 1.f;
	}

	const float t = FMath::Clamp((x - a) / Den, 0.f, 1.f);

	return t * t * (3.f - 2.f * t);
}
