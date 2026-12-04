#pragma once

#include "CoreMinimal.h"
#include "Engine/NetSerialization.h"
#include "Resources/FGItemDescriptor.h"
#include "MapItemFinderTypes.generated.h"

UENUM(BlueprintType)
enum class EMapFinderResultKind : uint8
{
	Produced,
	Extracted,
	Stored,
	DimensionalDepot
};

USTRUCT(BlueprintType)
struct MAPITEMFINDER_API FMapFinderCluster
{
	GENERATED_BODY()

	UPROPERTY()
	FVector_NetQuantize Location = FVector::ZeroVector;

	UPROPERTY()
	EMapFinderResultKind Kind = EMapFinderResultKind::Produced;

	UPROPERTY()
	int32 BuildingCount = 0;

	UPROPERTY()
	int32 ActiveCount = 0;

	UPROPERTY()
	int32 ItemCount = 0;

	UPROPERTY()
	FString Label;
};

USTRUCT(BlueprintType)
struct MAPITEMFINDER_API FMapFinderProducedItem
{
	GENERATED_BODY()

	UPROPERTY()
	TSubclassOf<UFGItemDescriptor> ItemClass;

	UPROPERTY()
	bool bFromManufacturer = false;
};

USTRUCT(BlueprintType)
struct MAPITEMFINDER_API FMapFinderResourceNode
{
	GENERATED_BODY()

	UPROPERTY()
	FVector_NetQuantize Location = FVector::ZeroVector;

	UPROPERTY()
	TSubclassOf<UFGItemDescriptor> ResourceClass;

	UPROPERTY()
	uint8 Purity = 3;

	UPROPERTY()
	bool bOccupied = false;
};

UENUM(BlueprintType)
enum class EMapFinderCollectibleKind : uint8
{
	MercerSphere,
	Somersloop,
	PowerSlugBlue,
	PowerSlugYellow,
	PowerSlugPurple,
	CrashSite,
	BaconAgaric
};

namespace MapFinderCollectibles
{
	constexpr int32 KindToMask(EMapFinderCollectibleKind Kind)
	{
		return 1 << static_cast<int32>(Kind);
	}

	constexpr int32 AllKindsMask =
		KindToMask(EMapFinderCollectibleKind::MercerSphere)
		| KindToMask(EMapFinderCollectibleKind::Somersloop)
		| KindToMask(EMapFinderCollectibleKind::PowerSlugBlue)
		| KindToMask(EMapFinderCollectibleKind::PowerSlugYellow)
		| KindToMask(EMapFinderCollectibleKind::PowerSlugPurple)
		| KindToMask(EMapFinderCollectibleKind::CrashSite)
		| KindToMask(EMapFinderCollectibleKind::BaconAgaric);
}

USTRUCT(BlueprintType)
struct MAPITEMFINDER_API FMapFinderCollectible
{
	GENERATED_BODY()

	UPROPERTY()
	FVector_NetQuantize Location = FVector::ZeroVector;

	UPROPERTY()
	TSubclassOf<UFGItemDescriptor> ItemClass;

	UPROPERTY()
	EMapFinderCollectibleKind Kind = EMapFinderCollectibleKind::MercerSphere;

	UPROPERTY()
	int32 Count = 1;

	UPROPERTY()
	bool bInStorage = false;

	UPROPERTY()
	bool bInDepot = false;

	UPROPERTY()
	bool bOpened = false;

	UPROPERTY()
	FString Detail;
};
