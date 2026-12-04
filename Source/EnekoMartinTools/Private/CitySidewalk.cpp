#include "CitySidewalk.h"

namespace
{
	int32 BlockKey(int32 X, int32 Y) { return X * 4096 + Y; }
}

int32 FCitySidewalkNetwork::SideFromYaw(float Yaw)
{
	// Mismo criterio que FCityLayoutBuilder: yaw 0 -> +X, 180 -> -X, 90 -> +Y, -90 -> -Y.
	const int32 Y = FMath::RoundToInt(FMath::UnwindDegrees(Yaw));
	if (Y == 0) { return 0; }
	if (FMath::Abs(Y) == 180) { return 1; }
	return Y > 0 ? 2 : 3;
}

void FCitySidewalkNetwork::SideCorners(int32 Side, int32& CornerA, int32& CornerB)
{
	switch (Side)
	{
	case 0: CornerA = 1; CornerB = 2; break;
	case 1: CornerA = 0; CornerB = 3; break;
	case 2: CornerA = 2; CornerB = 3; break;
	default: CornerA = 0; CornerB = 1; break;
	}
}

int32 FCitySidewalkNetwork::FindBlock(int32 X, int32 Y) const
{
	const int32* Found = BlockIndex.Find(BlockKey(X, Y));
	return Found ? *Found : INDEX_NONE;
}

FVector2D FCitySidewalkNetwork::CornerPos(const FCityBlock& Block, int32 Corner) const
{
	const float SX = (Corner == 1 || Corner == 2) ? 1.f : -1.f;
	const float SY = (Corner >= 2) ? 1.f : -1.f;
	const float InX = FMath::Min(Inset, Block.Size.X * 0.25f);
	const float InY = FMath::Min(Inset, Block.Size.Y * 0.25f);
	return FVector2D(Block.Center.X + SX * (Block.Size.X * 0.5f - InX), Block.Center.Y + SY * (Block.Size.Y * 0.5f - InY));
}

void FCitySidewalkNetwork::AddEdge(int32 A, int32 B, float ExtraCost, bool bCrossing)
{
	const float Cost = FVector2D::Distance(Nodes[A].Pos, Nodes[B].Pos) + ExtraCost;
	Nodes[A].Edges.Add({ B, Cost, bCrossing });
	Nodes[B].Edges.Add({ A, Cost, bCrossing });
}

void FCitySidewalkNetwork::GetCrossings(TArray<FCrossing>& OutCrossings) const
{
	OutCrossings.Reset();
	for (int32 A = 0; A < Nodes.Num(); ++A)
	{
		for (const FEdge& E : Nodes[A].Edges)
		{
			if (E.bCrossing && A < E.To)
			{
				FCrossing C;
				C.A = Nodes[A].Pos;
				C.B = Nodes[E.To].Pos;
				const FVector2D D = C.B - C.A;
				C.Axis = FMath::Abs(D.X) >= FMath::Abs(D.Y) ? 1 : 2;

				// Direccion a lo largo del lado de la manzana de A, alejandose de la esquina mas cercana.
				const int32 Local = A % NodesPerBlock;
				const int32 Block = A / NodesPerBlock;
				const int32 Side = (Local - 4) / 2;
				const int32 End = (Local - 4) % 2;
				int32 CA, CB;
				SideCorners(Side, CA, CB);
				const FVector2D Along = (Nodes[Block * NodesPerBlock + CB].Pos - Nodes[Block * NodesPerBlock + CA].Pos).GetSafeNormal();
				C.Inward = (End == 0) ? Along : -Along;
				OutCrossings.Add(C);
			}
		}
	}
}

void FCitySidewalkNetwork::Build(const FCityLayout& Layout, float InInset, float InCrossingPenalty, float InCrossingShift)
{
	Nodes.Reset();
	Blocks = Layout.Blocks;
	BlockIndex.Reset();
	Inset = FMath::Max(InInset, 0.f);
	CrossingPenalty = FMath::Max(InCrossingPenalty, 0.f);
	CrossingShift = FMath::Max(InCrossingShift, 0.f);

	Nodes.SetNum(Blocks.Num() * NodesPerBlock);
	for (int32 I = 0; I < Blocks.Num(); ++I)
	{
		BlockIndex.Add(BlockKey(Blocks[I].X, Blocks[I].Y), I);
		for (int32 C = 0; C < 4; ++C)
		{
			Nodes[I * NodesPerBlock + C].Pos = CornerPos(Blocks[I], C);
		}
		// Puntos de cruce: a CrossingShift de cada esquina a lo largo del lado (maximo un 30% del lado).
		for (int32 Side = 0; Side < 4; ++Side)
		{
			int32 CA, CB;
			SideCorners(Side, CA, CB);
			const FVector2D PA = Nodes[I * NodesPerBlock + CA].Pos;
			const FVector2D PB = Nodes[I * NodesPerBlock + CB].Pos;
			const float Len = FVector2D::Distance(PA, PB);
			const FVector2D Dir = (PB - PA).GetSafeNormal();
			const float S = FMath::Min(CrossingShift, Len * 0.3f);
			Nodes[I * NodesPerBlock + 4 + Side * 2 + 0].Pos = PA + Dir * S;
			Nodes[I * NodesPerBlock + 4 + Side * 2 + 1].Pos = PB - Dir * S;
		}
	}

	auto Corner = [](int32 Block, int32 C) { return Block * NodesPerBlock + C; };
	auto Land = [](int32 Block, int32 Side, int32 End) { return Block * NodesPerBlock + 4 + Side * 2 + End; };

	for (int32 I = 0; I < Blocks.Num(); ++I)
	{
		const FCityBlock& B = Blocks[I];

		// Perimetro: cada lado es una cadena esquina A - cruce 0 - cruce 1 - esquina B.
		for (int32 Side = 0; Side < 4; ++Side)
		{
			int32 CA, CB;
			SideCorners(Side, CA, CB);
			AddEdge(Corner(I, CA), Land(I, Side, 0), 0.f);
			AddEdge(Land(I, Side, 0), Land(I, Side, 1), 0.f);
			AddEdge(Land(I, Side, 1), Corner(I, CB), 0.f);
		}

		// Cruce hacia la manzana vecina en +X: lado +X (0) con el lado -X (1) de la vecina, extremos bajo con bajo y alto con alto.
		const int32 RightIdx = FindBlock(B.X + 1, B.Y);
		if (RightIdx != INDEX_NONE)
		{
			AddEdge(Land(I, 0, 0), Land(RightIdx, 1, 0), CrossingPenalty, true);
			AddEdge(Land(I, 0, 1), Land(RightIdx, 1, 1), CrossingPenalty, true);
		}

		// Cruce hacia la manzana vecina en +Y: lado +Y (2) con el lado -Y (3) de la vecina.
		// Lado +Y: extremo 0 junto a la esquina (+,+) (x alta), extremo 1 junto a (-,+) (x baja). Lado -Y: extremo 0 en x baja, extremo 1 en x alta.
		const int32 UpIdx = FindBlock(B.X, B.Y + 1);
		if (UpIdx != INDEX_NONE)
		{
			AddEdge(Land(I, 2, 0), Land(UpIdx, 3, 1), CrossingPenalty, true);
			AddEdge(Land(I, 2, 1), Land(UpIdx, 3, 0), CrossingPenalty, true);
		}
	}
}

bool FCitySidewalkNetwork::GetFrontPoint(const FCityLot& Lot, FVector2D& OutPoint) const
{
	const int32 Idx = FindBlock(Lot.BlockX, Lot.BlockY);
	if (Idx == INDEX_NONE)
	{
		return false;
	}
	const FCityBlock& B = Blocks[Idx];
	const int32 Side = SideFromYaw(Lot.Yaw);
	const float InX = FMath::Min(Inset, B.Size.X * 0.25f);
	const float InY = FMath::Min(Inset, B.Size.Y * 0.25f);
	const float MinX = B.Center.X - B.Size.X * 0.5f + InX, MaxX = B.Center.X + B.Size.X * 0.5f - InX;
	const float MinY = B.Center.Y - B.Size.Y * 0.5f + InY, MaxY = B.Center.Y + B.Size.Y * 0.5f - InY;

	const float LX = FMath::Clamp(static_cast<float>(Lot.Location.X), MinX, MaxX);
	const float LY = FMath::Clamp(static_cast<float>(Lot.Location.Y), MinY, MaxY);
	switch (Side)
	{
	case 0: OutPoint = FVector2D(MaxX, LY); break;
	case 1: OutPoint = FVector2D(MinX, LY); break;
	case 2: OutPoint = FVector2D(LX, MaxY); break;
	default: OutPoint = FVector2D(LX, MinY); break;
	}
	return true;
}

bool FCitySidewalkNetwork::FindRoute(const FCityLot& From, const FCityLot& To, TArray<FVector2D>& OutPath, TArray<uint8>* OutCrossAxis) const
{
	OutPath.Reset();
	if (OutCrossAxis) { OutCrossAxis->Reset(); }
	FVector2D StartPos, EndPos;
	if (!IsValid() || !GetFrontPoint(From, StartPos) || !GetFrontPoint(To, EndPos))
	{
		return false;
	}

	const int32 FromBlock = FindBlock(From.BlockX, From.BlockY);
	const int32 ToBlock = FindBlock(To.BlockX, To.BlockY);
	const int32 FromSide = SideFromYaw(From.Yaw);
	const int32 ToSide = SideFromYaw(To.Yaw);

	// Misma fachada: se va directo por la acera.
	if (FromBlock == ToBlock && FromSide == ToSide)
	{
		OutPath = { StartPos, EndPos };
		if (OutCrossAxis) { OutCrossAxis->Add(0); }
		return true;
	}

	const int32 N = Nodes.Num();
	const int32 S = N;      // nodo virtual de salida
	const int32 T = N + 1;  // nodo virtual de llegada

	// Nodos del lado de salida/llegada: las dos esquinas y los dos puntos de cruce de ese lado.
	int32 SA, SB, TA, TB;
	SideCorners(FromSide, SA, SB);
	SideCorners(ToSide, TA, TB);
	const int32 StartCorners[4] = { FromBlock * NodesPerBlock + SA, FromBlock * NodesPerBlock + SB,
		FromBlock * NodesPerBlock + 4 + FromSide * 2, FromBlock * NodesPerBlock + 4 + FromSide * 2 + 1 };
	const int32 EndCorners[4] = { ToBlock * NodesPerBlock + TA, ToBlock * NodesPerBlock + TB,
		ToBlock * NodesPerBlock + 4 + ToSide * 2, ToBlock * NodesPerBlock + 4 + ToSide * 2 + 1 };

	TArray<float> Dist;
	TArray<int32> Prev;
	Dist.Init(TNumericLimits<float>::Max(), N + 2);
	Prev.Init(INDEX_NONE, N + 2);

	typedef TPair<float, int32> FQueueItem;
	TArray<FQueueItem> Heap;
	auto Less = [](const FQueueItem& A, const FQueueItem& B) { return A.Key < B.Key; };

	Dist[S] = 0.f;
	Heap.HeapPush(FQueueItem(0.f, S), Less);

	auto Relax = [&](int32 U, int32 V, float Cost)
	{
		const float ND = Dist[U] + Cost;
		if (ND < Dist[V])
		{
			Dist[V] = ND;
			Prev[V] = U;
			Heap.HeapPush(FQueueItem(ND, V), Less);
		}
	};

	while (Heap.Num() > 0)
	{
		FQueueItem Top;
		Heap.HeapPop(Top, Less);
		const int32 U = Top.Value;
		if (Top.Key > Dist[U])
		{
			continue;
		}
		if (U == T)
		{
			break;
		}
		if (U == S)
		{
			for (int32 C : StartCorners)
			{
				Relax(S, C, FVector2D::Distance(StartPos, Nodes[C].Pos));
			}
			continue;
		}
		for (const FEdge& E : Nodes[U].Edges)
		{
			Relax(U, E.To, E.Cost);
		}
		for (int32 C : EndCorners)
		{
			if (C == U)
			{
				Relax(U, T, FVector2D::Distance(Nodes[U].Pos, EndPos));
			}
		}
	}

	if (Prev[T] == INDEX_NONE)
	{
		return false;
	}

	TArray<int32> Ids;
	for (int32 Cur = T; Cur != INDEX_NONE; Cur = Prev[Cur])
	{
		Ids.Add(Cur);
	}
	for (int32 I = Ids.Num() - 1; I >= 0; --I)
	{
		const int32 Id = Ids[I];
		OutPath.Add(Id == S ? StartPos : (Id == T ? EndPos : Nodes[Id].Pos));
	}
	if (OutCrossAxis)
	{
		// Un tramo es cruce si une dos nodos reales con una arista marcada como cruce.
		for (int32 I = Ids.Num() - 1; I > 0; --I)
		{
			const int32 U = Ids[I], V = Ids[I - 1];
			uint8 Axis = 0;
			if (U < N && V < N)
			{
				for (const FEdge& E : Nodes[U].Edges)
				{
					if (E.To == V && E.bCrossing)
					{
						const FVector2D D = Nodes[V].Pos - Nodes[U].Pos;
						Axis = FMath::Abs(D.X) >= FMath::Abs(D.Y) ? 1 : 2;
						break;
					}
				}
			}
			OutCrossAxis->Add(Axis);
		}
	}
	return OutPath.Num() >= 2;
}
