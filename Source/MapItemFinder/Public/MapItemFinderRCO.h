#pragma once

#include "CoreMinimal.h"
#include "FGRemoteCallObject.h"
#include "MapItemFinderTypes.h"
#include "Resources/FGItemDescriptor.h"
#include "MapItemFinderRCO.generated.h"

UCLASS()
class MAPITEMFINDER_API UMapItemFinderRCO : public UFGRemoteCallObject
{
	GENERATED_BODY()

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(Server, Reliable)
	void Server_RequestProducedItems(int32 RequestId);

	UFUNCTION(Client, Reliable)
	void Client_ReceiveProducedItems(
		int32 RequestId,
		const TArray<FMapFinderProducedItem>& ProducedItems);

	UFUNCTION(Server, Reliable)
	void Server_RequestResourceNodes(int32 RequestId);

	UFUNCTION(Client, Reliable)
	void Client_ReceiveResourceNodesChunk(
		int32 RequestId,
		const TArray<FMapFinderResourceNode>& NodesChunk,
		bool bReset,
		bool bIsFinal);

	UFUNCTION(Server, Reliable)
	void Server_RequestCollectibles(int32 RequestId, int32 KindMask);

	UFUNCTION(Client, Reliable)
	void Client_ReceiveCollectiblesChunk(
		int32 RequestId,
		const TArray<FMapFinderCollectible>& CollectiblesChunk,
		bool bReset,
		bool bIsFinal);

	UFUNCTION(Server, Reliable, WithValidation)
	void Server_SearchItem(TSubclassOf<UFGItemDescriptor> ItemClass, int32 RequestId);

	UFUNCTION(Client, Reliable)
	void Client_ReceiveSearchResults(
		TSubclassOf<UFGItemDescriptor> ItemClass,
		int32 RequestId,
		const TArray<FMapFinderCluster>& Results);

private:
	// Required so UE replicates this RCO to clients
	UPROPERTY(Replicated)
	bool bForceNetField = false;
};
