#include "MapItemFinderRCO.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "MapItemFinderScanner.h"
#include "MapItemFinderSubsystem.h"
#include "Net/UnrealNetwork.h"

void UMapItemFinderRCO::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UMapItemFinderRCO, bForceNetField);
}

void UMapItemFinderRCO::Server_RequestProducedItems_Implementation(int32 RequestId)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const TArray<FMapFinderProducedItem> ProducedItems = FMapItemFinderScanner::ScanProducedItems(World);
	Client_ReceiveProducedItems(RequestId, ProducedItems);
}

void UMapItemFinderRCO::Client_ReceiveProducedItems_Implementation(
	int32 RequestId,
	const TArray<FMapFinderProducedItem>& ProducedItems)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (UGameInstance* GameInstance = World->GetGameInstance())
	{
		if (UMapItemFinderSubsystem* Subsystem = GameInstance->GetSubsystem<UMapItemFinderSubsystem>())
		{
			Subsystem->HandleProducedItems(RequestId, ProducedItems, true);
		}
	}
}

void UMapItemFinderRCO::Server_RequestResourceNodes_Implementation(int32 RequestId)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const TArray<FMapFinderResourceNode> AllNodes = FMapItemFinderScanner::ScanResourceNodes(World);
	constexpr int32 ChunkSize = 120;

	if (AllNodes.Num() == 0)
	{
		Client_ReceiveResourceNodesChunk(RequestId, AllNodes, true, true);
		return;
	}

	for (int32 Start = 0; Start < AllNodes.Num(); Start += ChunkSize)
	{
		const int32 Count = FMath::Min(ChunkSize, AllNodes.Num() - Start);
		TArray<FMapFinderResourceNode> Chunk;
		Chunk.Append(AllNodes.GetData() + Start, Count);
		const bool bReset = (Start == 0);
		const bool bIsFinal = (Start + Count >= AllNodes.Num());
		Client_ReceiveResourceNodesChunk(RequestId, Chunk, bReset, bIsFinal);
	}
}

void UMapItemFinderRCO::Client_ReceiveResourceNodesChunk_Implementation(
	int32 RequestId,
	const TArray<FMapFinderResourceNode>& NodesChunk,
	bool bReset,
	bool bIsFinal)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (UGameInstance* GameInstance = World->GetGameInstance())
	{
		if (UMapItemFinderSubsystem* Subsystem = GameInstance->GetSubsystem<UMapItemFinderSubsystem>())
		{
			Subsystem->HandleResourceNodesChunk(World, RequestId, NodesChunk, bReset, bIsFinal, true);
		}
	}
}

void UMapItemFinderRCO::Server_RequestCollectibles_Implementation(int32 RequestId, int32 KindMask)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const TArray<FMapFinderCollectible> AllCollectibles = FMapItemFinderScanner::ScanCollectibles(World, KindMask);
	constexpr int32 ChunkSize = 120;

	if (AllCollectibles.Num() == 0)
	{
		Client_ReceiveCollectiblesChunk(RequestId, AllCollectibles, true, true);
		return;
	}

	for (int32 Start = 0; Start < AllCollectibles.Num(); Start += ChunkSize)
	{
		const int32 Count = FMath::Min(ChunkSize, AllCollectibles.Num() - Start);
		TArray<FMapFinderCollectible> Chunk;
		Chunk.Append(AllCollectibles.GetData() + Start, Count);
		const bool bReset = (Start == 0);
		const bool bIsFinal = (Start + Count >= AllCollectibles.Num());
		Client_ReceiveCollectiblesChunk(RequestId, Chunk, bReset, bIsFinal);
	}
}

void UMapItemFinderRCO::Client_ReceiveCollectiblesChunk_Implementation(
	int32 RequestId,
	const TArray<FMapFinderCollectible>& CollectiblesChunk,
	bool bReset,
	bool bIsFinal)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (UGameInstance* GameInstance = World->GetGameInstance())
	{
		if (UMapItemFinderSubsystem* Subsystem = GameInstance->GetSubsystem<UMapItemFinderSubsystem>())
		{
			Subsystem->HandleCollectiblesChunk(World, RequestId, CollectiblesChunk, bReset, bIsFinal, true);
		}
	}
}

bool UMapItemFinderRCO::Server_SearchItem_Validate(TSubclassOf<UFGItemDescriptor> ItemClass, int32 RequestId)
{
	return ItemClass != nullptr;
}

void UMapItemFinderRCO::Server_SearchItem_Implementation(TSubclassOf<UFGItemDescriptor> ItemClass, int32 RequestId)
{
	UWorld* World = GetWorld();
	if (!World || !ItemClass)
	{
		return;
	}

	const TArray<FMapFinderCluster> Results = FMapItemFinderScanner::ScanWorldForItem(World, ItemClass);
	Client_ReceiveSearchResults(ItemClass, RequestId, Results);
}

void UMapItemFinderRCO::Client_ReceiveSearchResults_Implementation(
	TSubclassOf<UFGItemDescriptor> ItemClass,
	int32 RequestId,
	const TArray<FMapFinderCluster>& Results)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (UGameInstance* GameInstance = World->GetGameInstance())
	{
		if (UMapItemFinderSubsystem* Subsystem = GameInstance->GetSubsystem<UMapItemFinderSubsystem>())
		{
			Subsystem->HandleSearchResults(World, ItemClass, RequestId, Results);
		}
	}
}
