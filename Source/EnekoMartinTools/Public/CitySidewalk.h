#pragma once

#include "CoreMinimal.h"
#include "CityLayout.h"

/**
 * Red de aceras de la ciudad: cada manzana aporta 4 esquinas (dentro de la manzana, a Inset cm del borde) unidas por su perimetro,
 * y las esquinas enfrentadas de manzanas vecinas se unen con un "cruce" de calle con coste extra.
 * Los cruces son los puntos donde mas adelante iran los pasos de cebra y los semaforos.
 *
 * Todo en el espacio local de la ciudad (el mismo que FCityLayout). No depende del mundo ni del navmesh.
 */
class ENEKOMARTINTOOLS_API FCitySidewalkNetwork
{
public:
	/** Inset: distancia desde el borde de la manzana a la linea por la que se camina. CrossingPenalty: coste (cm) de cruzar una calle. */
	/** CrossingShift: distancia (cm) desde la esquina de la manzana, a lo largo de su lado, a la que se sitúa el paso de peatones (alli van cebra y semaforos). */
	void Build(const FCityLayout& Layout, float InInset = 60.f, float InCrossingPenalty = 1500.f, float InCrossingShift = 220.f);

	bool IsValid() const { return Nodes.Num() > 0; }

	/** Punto de acera justo delante de la parcela (lado del edificio que mira a la calle). */
	bool GetFrontPoint(const FCityLot& Lot, FVector2D& OutPoint) const;

	/** Ruta por las aceras entre las fachadas de dos parcelas. OutPath incluye ambos puntos de fachada. */
	bool FindRoute(const FCityLot& From, const FCityLot& To, TArray<FVector2D>& OutPath, TArray<uint8>* OutCrossAxis = nullptr) const;

	/** Un cruce de calle: de A a B (espacio local). Axis: 1 = se cruza caminando en X, 2 = en Y. */
	struct FCrossing
	{
		FVector2D A = FVector2D::ZeroVector;
		FVector2D B = FVector2D::ZeroVector;
		uint8 Axis = 1;
		/** Direccion unitaria paralela al borde de la manzana y hacia dentro de su acera (perpendicular al cruce). */
		FVector2D Inward = FVector2D(0.f, 1.f);
	};

	/** Todos los cruces de la red (cada uno una sola vez). Aqui van los pasos de cebra y los semaforos. */
	void GetCrossings(TArray<FCrossing>& OutCrossings) const;

private:
	struct FEdge
	{
		int32 To = 0;
		float Cost = 0.f;
		bool bCrossing = false;
	};

	struct FNode
	{
		FVector2D Pos = FVector2D::ZeroVector;
		TArray<FEdge> Edges;
	};

	// Lados de una manzana: 0 = +X, 1 = -X, 2 = +Y, 3 = -Y. Esquinas: 0 = (-,-), 1 = (+,-), 2 = (+,+), 3 = (-,+).
	static int32 SideFromYaw(float Yaw);
	static void SideCorners(int32 Side, int32& CornerA, int32& CornerB);

	int32 FindBlock(int32 X, int32 Y) const;
	FVector2D CornerPos(const FCityBlock& Block, int32 Corner) const;
	void AddEdge(int32 A, int32 B, float ExtraCost, bool bCrossing = false);

	TArray<FNode> Nodes;
	TArray<FCityBlock> Blocks;
	TMap<int32, int32> BlockIndex;
	float Inset = 60.f;
	float CrossingPenalty = 1500.f;
	float CrossingShift = 220.f;

	// Nodos por manzana: 4 esquinas + 2 puntos de cruce por lado (8). Indice de punto de cruce: 4 + Lado * 2 + Extremo.
	static constexpr int32 NodesPerBlock = 12;
};
