#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "CityLayout.generated.h"

/** Limites unicos de los parametros. Son los MISMOS que tienen las casillas del widget EUW_CityGenerator (Min/Max Value de cada SpinBox):
 *  los usan el panel de detalles (ClampMin/ClampMax), el sanitizado del plugin y el de la CityScene. */
namespace CityLimits
{
	constexpr int32 MinBlocks = 1;
	constexpr int32 MaxBlocks = 20;
	constexpr float MinStreetWidth = 200.f;
	constexpr float MaxStreetWidth = 1000.f;
	// Tamaño minimo de manzana (widget: 200-1500) y maximo (widget: 400-3000).
	constexpr float MinBlockSizeLow = 200.f;
	constexpr float MinBlockSizeHigh = 1500.f;
	constexpr float MaxBlockSizeLow = 400.f;
	constexpr float MaxBlockSizeHigh = 3000.f;
	constexpr float MinLotSize = 800.f;
	constexpr float MaxLotSize = 1500.f;
	constexpr float MinNoise = 0.01f;
	constexpr float MaxBlockNoise = 2.f;
	constexpr float MaxParkNoise = 1.f;
	constexpr float MaxHeightNoise = 1.f;
	constexpr float MaxParkThreshold = 1.f;
	// Sin casilla en el widget:
	constexpr float MinFootprint = 0.2f;
	constexpr float MaxFootprint = 0.9f;
	constexpr float MinHeight = 100.f;
	constexpr float MaxHeight = 10000.f;
	constexpr float MaxSurfaceHeight = 200.f;
}

USTRUCT(BlueprintType)
struct ENEKOMARTINTOOLS_API FCityLayoutParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout", meta = (ClampMin = "1", ClampMax = "20"))
	int32 BlocksX = 6;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout", meta = (ClampMin = "1", ClampMax = "20"))
	int32 BlocksY = 6;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout", meta = (ClampMin = "200", ClampMax = "1000"))
	float StreetWidth = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout", meta = (ClampMin = "200", ClampMax = "1500"))
	float MinBlockSize = 600.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout", meta = (ClampMin = "400", ClampMax = "3000"))
	float MaxBlockSize = 1800.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout", meta = (ClampMin = "800", ClampMax = "1500"))
	float TargetLotSize = 1000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout", meta = (ClampMin = "0.2", ClampMax = "0.9"))
	float MinFootprint = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout", meta = (ClampMin = "0.2", ClampMax = "0.9"))
	float MaxFootprint = 0.75f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout", meta = (ClampMin = "100", ClampMax = "10000"))
	float MinBuildingHeight = 600.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout", meta = (ClampMin = "100", ClampMax = "10000"))
	float MaxBuildingHeight = 2000.f;

	/** Altura de la acera: los edificios se colocan encima. Debe coincidir con SidewalkHeight del nodo Street Surfaces. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout", meta = (ClampMin = "0", ClampMax = "200"))
	float SurfaceHeight = 50.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Perlin")
	bool bUsePerlinNoise = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Perlin", meta = (ClampMin = "0.01", ClampMax = "2"))
	float BlockSizeNoiseScale = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Perlin", meta = (ClampMin = "0.01", ClampMax = "1"))
	float ParkNoiseScale = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Perlin", meta = (ClampMin = "0.01", ClampMax = "1"))
	float ParkThreshold = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Perlin", meta = (ClampMin = "0.01", ClampMax = "1"))
	float HeightNoiseScale = 0.2f;

	/** Probabilidad de parque cuando no se usa Perlin. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout", meta = (ClampMin = "0", ClampMax = "1"))
	float ParkChance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Layout")
	int32 Seed = 12345;
};

/** Rectangulo en el plano XY, en espacio local del actor (centrado en el origen). */
struct FCityRect
{
	FVector2D Center = FVector2D::ZeroVector;
	FVector2D Size = FVector2D::ZeroVector;
};

struct FCityBlock : FCityRect
{
	int32 X = 0;
	int32 Y = 0;
	bool bPark = false;
};

/** Parcela edificable. Location esta en espacio local y ya incluye SurfaceHeight. */
struct FCityLot
{
	FVector Location = FVector::ZeroVector;
	float Yaw = 0.f;
	float Depth = 0.f;   // eje X del edificio
	float Width = 0.f;   // eje Y del edificio
	float Height = 0.f;
	int32 BlockX = 0;
	int32 BlockY = 0;
};

struct FCityLayout
{
	FVector2D TotalSize = FVector2D::ZeroVector;
	TArray<FCityBlock> Blocks;   // todas las manzanas (parques incluidos)
	TArray<FCityRect> Roads;     // tiras de calle sin solapes (los cruces los cubre la calle vertical)
	TArray<FCityLot> Lots;       // edificios (solo manzanas que no son parque)
};

class ENEKOMARTINTOOLS_API FCityLayoutBuilder
{
public:
	/** Determinista: mismos parametros -> mismo resultado. Sin dependencias de editor ni del mundo. */
	static FCityLayout Build(const FCityLayoutParams& Params);

	/** Ajusta los parametros a CityLimits (la unica fuente de limites). */
	static FCityLayoutParams Sanitize(FCityLayoutParams P);
};

/** Lo implementa el actor que "posee" la ciudad (p.ej. ACityScene). El nodo PCG City Layout lee de aqui, asi actor y grafo siempre coinciden. */
UINTERFACE(MinimalAPI)
class UCityLayoutSource : public UInterface
{
	GENERATED_BODY()
};

class ENEKOMARTINTOOLS_API ICityLayoutSource
{
	GENERATED_BODY()

public:
	virtual FCityLayoutParams GetCityLayoutParams() const = 0;
};
