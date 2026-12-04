#include "MapItemFinderScanner.h"

#include "EngineUtils.h"
#include "FGBuildableSubsystem.h"
#include "FGDropPod.h"
#include "FGInventoryComponent.h"
#include "FGItemPickup.h"
#include "FGItemPickup_Spawnable.h"
#include "FGRecipe.h"
#include "FGScannableSubsystem.h"
#include "ItemAmount.h"
#include "Buildables/FGBuildableManufacturer.h"
#include "Buildables/FGBuildableResourceExtractorBase.h"
#include "Buildables/FGBuildableStorage.h"
#include "Buildables/FGCentralStorageContainer.h"
#include "Resources/FGExtractableResourceInterface.h"
#include "Resources/FGResourceDeposit.h"
#include "Resources/FGResourceNode.h"
#include "Resources/FGResourceNodeBase.h"
#include "Resources/FGResourceNodeFrackingSatellite.h"

namespace
{
	struct FClusterAccumulator
	{
		FVector SumLocation = FVector::ZeroVector;
		EMapFinderResultKind Kind = EMapFinderResultKind::Produced;
		int32 BuildingCount = 0;
		int32 ActiveCount = 0;
		int32 ItemCount = 0;
		TMap<FString, int32> BuildingNames;

		FVector GetCentroid() const
		{
			return BuildingCount > 0 ? (SumLocation / static_cast<double>(BuildingCount)) : FVector::ZeroVector;
		}
	};

	void AddToClusters(
		TArray<FClusterAccumulator>& Clusters,
		const FVector& Location,
		EMapFinderResultKind Kind,
		const FString& BuildingName,
		bool bIsActive,
		int32 ItemCount,
		float ClusterRadiusSq)
	{
		for (FClusterAccumulator& Cluster : Clusters)
		{
			if (Cluster.Kind == Kind && FVector::DistSquared(Cluster.GetCentroid(), Location) <= ClusterRadiusSq)
			{
				Cluster.SumLocation += Location;
				Cluster.BuildingCount += 1;
				Cluster.ActiveCount += bIsActive ? 1 : 0;
				Cluster.ItemCount += ItemCount;
				Cluster.BuildingNames.FindOrAdd(BuildingName) += 1;
				return;
			}
		}

		FClusterAccumulator NewCluster;
		NewCluster.SumLocation = Location;
		NewCluster.Kind = Kind;
		NewCluster.BuildingCount = 1;
		NewCluster.ActiveCount = bIsActive ? 1 : 0;
		NewCluster.ItemCount = ItemCount;
		NewCluster.BuildingNames.Add(BuildingName, 1);
		Clusters.Add(MoveTemp(NewCluster));
	}

	FString FormatClusterLabel(const FClusterAccumulator& Cluster)
	{
		FString PrimaryName = TEXT("Building");
		int32 PrimaryCount = 0;
		for (const TPair<FString, int32>& Pair : Cluster.BuildingNames)
		{
			if (Pair.Value > PrimaryCount)
			{
				PrimaryName = Pair.Key;
				PrimaryCount = Pair.Value;
			}
		}

		const FString CountPrefix = Cluster.BuildingNames.Num() > 1
			? FString::Printf(TEXT("%dx %s+"), Cluster.BuildingCount, *PrimaryName)
			: FString::Printf(TEXT("%dx %s"), Cluster.BuildingCount, *PrimaryName);

		switch (Cluster.Kind)
		{
		case EMapFinderResultKind::Produced:
			return FString::Printf(TEXT("[Produced] %s (%d/%d active)"), *CountPrefix, Cluster.ActiveCount, Cluster.BuildingCount);
		case EMapFinderResultKind::Extracted:
			return FString::Printf(TEXT("[Extracted] %s (%d/%d active)"), *CountPrefix, Cluster.ActiveCount, Cluster.BuildingCount);
		case EMapFinderResultKind::DimensionalDepot:
			return FString::Printf(TEXT("[Depot] %s (%d items)"), *CountPrefix, Cluster.ItemCount);
		case EMapFinderResultKind::Stored:
		default:
			return FString::Printf(TEXT("[Stored] %s (%d items)"), *CountPrefix, Cluster.ItemCount);
		}
	}
	bool ClassifyCollectibleItem(
		TSubclassOf<UFGItemDescriptor> ItemClass,
		EMapFinderCollectibleKind& OutKind)
	{
		if (!ItemClass)
		{
			return false;
		}

		const FString ClassName = ItemClass->GetName();
		const FString PathName = ItemClass->GetPathName();

		if (ClassName.Equals(TEXT("Desc_WAT2_C"), ESearchCase::IgnoreCase)
			|| ClassName.Contains(TEXT("WAT2"))
			|| PathName.Contains(TEXT("Desc_WAT2")))
		{
			OutKind = EMapFinderCollectibleKind::MercerSphere;
			return true;
		}
		if (ClassName.Equals(TEXT("Desc_WAT1_C"), ESearchCase::IgnoreCase)
			|| ClassName.Contains(TEXT("WAT1"))
			|| PathName.Contains(TEXT("Desc_WAT1")))
		{
			OutKind = EMapFinderCollectibleKind::Somersloop;
			return true;
		}
		if (ClassName.Equals(TEXT("Desc_Crystal_mk3_C"), ESearchCase::IgnoreCase)
			|| PathName.Contains(TEXT("Desc_Crystal_mk3.")))
		{
			OutKind = EMapFinderCollectibleKind::PowerSlugPurple;
			return true;
		}
		if (ClassName.Equals(TEXT("Desc_Crystal_mk2_C"), ESearchCase::IgnoreCase)
			|| PathName.Contains(TEXT("Desc_Crystal_mk2.")))
		{
			OutKind = EMapFinderCollectibleKind::PowerSlugYellow;
			return true;
		}
		if (ClassName.Equals(TEXT("Desc_Crystal_C"), ESearchCase::IgnoreCase)
			|| PathName.EndsWith(TEXT("/Desc_Crystal.Desc_Crystal_C"), ESearchCase::IgnoreCase))
		{
			OutKind = EMapFinderCollectibleKind::PowerSlugBlue;
			return true;
		}
		if (ClassName.Equals(TEXT("Desc_HardDrive_C"), ESearchCase::IgnoreCase)
			|| PathName.Contains(TEXT("Desc_HardDrive.")))
		{
			OutKind = EMapFinderCollectibleKind::CrashSite;
			return true;
		}
		if (ClassName.Equals(TEXT("Desc_Shroom_C"), ESearchCase::IgnoreCase)
			|| PathName.Contains(TEXT("Desc_Shroom.")))
		{
			OutKind = EMapFinderCollectibleKind::BaconAgaric;
			return true;
		}
		return false;
	}

	bool ClassifyCollectibleActorClass(
		UClass* ActorClass,
		EMapFinderCollectibleKind& OutKind)
	{
		if (!ActorClass)
		{
			return false;
		}

		const FString ClassName = ActorClass->GetName();
		if (ClassName.Contains(TEXT("WAT2")))
		{
			OutKind = EMapFinderCollectibleKind::MercerSphere;
			return true;
		}
		if (ClassName.Contains(TEXT("WAT1")))
		{
			OutKind = EMapFinderCollectibleKind::Somersloop;
			return true;
		}
		if (ClassName.Contains(TEXT("Crystal_mk3")))
		{
			OutKind = EMapFinderCollectibleKind::PowerSlugPurple;
			return true;
		}
		if (ClassName.Contains(TEXT("Crystal_mk2")))
		{
			OutKind = EMapFinderCollectibleKind::PowerSlugYellow;
			return true;
		}
		if (ClassName.Equals(TEXT("BP_Crystal_C"), ESearchCase::IgnoreCase))
		{
			OutKind = EMapFinderCollectibleKind::PowerSlugBlue;
			return true;
		}
		if (ClassName.Contains(TEXT("Shroom")))
		{
			OutKind = EMapFinderCollectibleKind::BaconAgaric;
			return true;
		}
		return false;
	}

	TSubclassOf<UFGItemDescriptor> ResolveFallbackCollectibleItemClass(
		EMapFinderCollectibleKind Kind,
		TMap<EMapFinderCollectibleKind, TSubclassOf<UFGItemDescriptor>>& KnownClasses)
	{
		if (const TSubclassOf<UFGItemDescriptor>* Existing = KnownClasses.Find(Kind))
		{
			return *Existing;
		}

		const TCHAR* AssetPath = nullptr;
		switch (Kind)
		{
		case EMapFinderCollectibleKind::MercerSphere:
			AssetPath = TEXT("/Game/FactoryGame/Prototype/WAT/Desc_WAT2.Desc_WAT2_C");
			break;
		case EMapFinderCollectibleKind::Somersloop:
			AssetPath = TEXT("/Game/FactoryGame/Prototype/WAT/Desc_WAT1.Desc_WAT1_C");
			break;
		case EMapFinderCollectibleKind::PowerSlugBlue:
			AssetPath = TEXT("/Game/FactoryGame/Resource/Environment/Crystal/Desc_Crystal.Desc_Crystal_C");
			break;
		case EMapFinderCollectibleKind::PowerSlugYellow:
			AssetPath = TEXT("/Game/FactoryGame/Resource/Environment/Crystal/Desc_Crystal_mk2.Desc_Crystal_mk2_C");
			break;
		case EMapFinderCollectibleKind::PowerSlugPurple:
			AssetPath = TEXT("/Game/FactoryGame/Resource/Environment/Crystal/Desc_Crystal_mk3.Desc_Crystal_mk3_C");
			break;
		case EMapFinderCollectibleKind::CrashSite:
			AssetPath = TEXT("/Game/FactoryGame/Resource/Environment/CrashSites/Desc_HardDrive.Desc_HardDrive_C");
			break;
		case EMapFinderCollectibleKind::BaconAgaric:
			AssetPath = TEXT("/Game/FactoryGame/Resource/Environment/DesertShroom/Desc_Shroom.Desc_Shroom_C");
			break;
		}

		TSubclassOf<UFGItemDescriptor> Loaded;
		if (AssetPath)
		{
			Loaded = LoadClass<UFGItemDescriptor>(nullptr, AssetPath);
		}
		KnownClasses.Add(Kind, Loaded);
		return Loaded;
	}

	bool IsNearAnyLocation(const TArray<FVector>& Locations, const FVector& Candidate, float RadiusSq)
	{
		for (const FVector& Existing : Locations)
		{
			if (FVector::DistSquared(Existing, Candidate) <= RadiusSq)
			{
				return true;
			}
		}
		return false;
	}

	FString FormatDropPodDetail(const AFGDropPod* DropPod)
	{
		if (!DropPod)
		{
			return FString();
		}
		if (DropPod->HasBeenOpened())
		{
			return TEXT("Opened — Hard Drive inside");
		}

		const FFGDropPodUnlockCost Cost = DropPod->GetUnlockCost();
		switch (Cost.CostType)
		{
		case EFGDropPodUnlockCostType::None:
			return TEXT("Free");
		case EFGDropPodUnlockCostType::Power:
			return FString::Printf(TEXT("Needs %d MW"), static_cast<int32>(FMath::RoundToInt(Cost.PowerConsumption)));
		case EFGDropPodUnlockCostType::Item:
			if (Cost.ItemCost.ItemClass)
			{
				const FString ReqName = UFGItemDescriptor::GetItemName(Cost.ItemCost.ItemClass).ToString();
				return FString::Printf(TEXT("Needs %dx %s"), FMath::Max(1, Cost.ItemCost.Amount), *ReqName);
			}
			return TEXT("Needs item");
		default:
			return FString();
		}
	}
}

TArray<FMapFinderProducedItem> FMapItemFinderScanner::ScanProducedItems(UWorld* World)
{
	TArray<FMapFinderProducedItem> OutItems;
	if (!World)
	{
		return OutItems;
	}

	AFGBuildableSubsystem* BuildableSubsystem = AFGBuildableSubsystem::Get(World);
	if (!BuildableSubsystem)
	{
		return OutItems;
	}

	TMap<TSubclassOf<UFGItemDescriptor>, bool> ItemToIsCrafted;

	TArray<AFGBuildableManufacturer*> Manufacturers;
	BuildableSubsystem->GetTypedBuildable<AFGBuildableManufacturer>(Manufacturers);
	for (AFGBuildableManufacturer* Manufacturer : Manufacturers)
	{
		if (!IsValid(Manufacturer))
		{
			continue;
		}

		const TSubclassOf<UFGRecipe> Recipe = Manufacturer->GetCurrentRecipe();
		if (!Recipe)
		{
			continue;
		}

		const TArray<FItemAmount> Products = UFGRecipe::GetProducts(Recipe);
		for (const FItemAmount& Product : Products)
		{
			if (Product.ItemClass)
			{
				ItemToIsCrafted.Add(Product.ItemClass, true);
			}
		}
	}

	TArray<AFGBuildableResourceExtractorBase*> Extractors;
	BuildableSubsystem->GetTypedBuildable<AFGBuildableResourceExtractorBase>(Extractors);
	for (AFGBuildableResourceExtractorBase* Extractor : Extractors)
	{
		if (!IsValid(Extractor))
		{
			continue;
		}

		const TScriptInterface<IFGExtractableResourceInterface> Resource = Extractor->GetExtractableResource();
		if (Resource.GetInterface())
		{
			if (TSubclassOf<UFGResourceDescriptor> ResourceClass = Resource->GetResourceClass())
			{
				if (!ItemToIsCrafted.Contains(ResourceClass))
				{
					ItemToIsCrafted.Add(ResourceClass, false);
				}
			}
		}
	}

	OutItems.Reserve(ItemToIsCrafted.Num());
	for (const TPair<TSubclassOf<UFGItemDescriptor>, bool>& Pair : ItemToIsCrafted)
	{
		FMapFinderProducedItem Entry;
		Entry.ItemClass = Pair.Key;
		Entry.bFromManufacturer = Pair.Value;
		OutItems.Add(Entry);
	}
	return OutItems;
}

TArray<FMapFinderResourceNode> FMapItemFinderScanner::ScanResourceNodes(UWorld* World)
{
	TArray<FMapFinderResourceNode> OutNodes;
	if (!World)
	{
		return OutNodes;
	}

	for (TActorIterator<AFGResourceNodeBase> It(World); It; ++It)
	{
		AFGResourceNodeBase* Node = *It;
		if (!IsValid(Node) || Node->IsA<AFGResourceDeposit>() || Node->IsA<AFGResourceNodeFrackingSatellite>())
		{
			continue;
		}

		const TSubclassOf<UFGResourceDescriptor> ResourceClass = Node->GetResourceClass();
		if (!ResourceClass)
		{
			continue;
		}

		FMapFinderResourceNode Entry;
		Entry.Location = Node->GetActorLocation();
		Entry.ResourceClass = ResourceClass;
		Entry.bOccupied = Node->IsOccupied();

		if (AFGResourceNode* ConcreteNode = Cast<AFGResourceNode>(Node))
		{
			Entry.Purity = static_cast<uint8>(ConcreteNode->GetResourcePurity());
		}
		else
		{
			Entry.Purity = 3;
		}

		OutNodes.Add(Entry);
	}

	return OutNodes;
}

TArray<FMapFinderCollectible> FMapItemFinderScanner::ScanCollectibles(UWorld* World, int32 KindMask)
{
	TArray<FMapFinderCollectible> OutCollectibles;
	if (!World || KindMask == 0)
	{
		return OutCollectibles;
	}

	const bool bHasAuthority = (World->GetNetMode() != NM_Client);
	AFGScannableSubsystem* ScannableSubsystem = bHasAuthority ? AFGScannableSubsystem::Get(World) : nullptr;
	constexpr float DedupRadiusSq = 50.0f * 50.0f;

	TMap<EMapFinderCollectibleKind, TSubclassOf<UFGItemDescriptor>> KnownItemClasses;

	const int32 PickupKindsMask = KindMask & ~MapFinderCollectibles::KindToMask(EMapFinderCollectibleKind::CrashSite);
	if (PickupKindsMask != 0)
	{
		TSet<FGuid> HandledPickupGuids;
		TArray<FVector> HandledPickupLocations;

		for (TActorIterator<AFGItemPickup> It(World); It; ++It)
		{
			AFGItemPickup* Pickup = *It;
			if (!IsValid(Pickup) || Pickup->IsA<AFGItemPickup_Spawnable>())
			{
				continue;
			}

			const FGuid PickupGuid = Pickup->GetItemPickupGuid();
			if (PickupGuid.IsValid())
			{
				HandledPickupGuids.Add(PickupGuid);
			}
			const FVector Location = Pickup->GetActorLocation();
			HandledPickupLocations.Add(Location);

			if (Pickup->IsPickedUp())
			{
				continue;
			}

			const TSubclassOf<UFGItemDescriptor> ItemClass = Pickup->GetPickupItemClass();
			EMapFinderCollectibleKind Kind;
			if (!ClassifyCollectibleItem(ItemClass, Kind))
			{
				continue;
			}
			if ((PickupKindsMask & MapFinderCollectibles::KindToMask(Kind)) == 0)
			{
				continue;
			}

			KnownItemClasses.Add(Kind, ItemClass);

			FMapFinderCollectible Entry;
			Entry.Location = Location;
			Entry.ItemClass = ItemClass;
			Entry.Kind = Kind;
			Entry.Count = FMath::Max(1, Pickup->GetNumItems());
			OutCollectibles.Add(MoveTemp(Entry));
		}

		if (ScannableSubsystem)
		{
			for (const FWorldScannableData& Data : ScannableSubsystem->GetAvailableItemPickups())
			{
				if (Data.ActorGuid.IsValid() && HandledPickupGuids.Contains(Data.ActorGuid))
				{
					continue;
				}
				if (Data.ActorGuid.IsValid() && !ScannableSubsystem->DoesPickupExist(Data.ActorGuid))
				{
					continue;
				}
				if (AActor* LoadedActor = Data.Actor.Get())
				{
					if (const AFGItemPickup* LoadedPickup = Cast<AFGItemPickup>(LoadedActor))
					{
						if (LoadedPickup->IsPickedUp() || LoadedPickup->IsA<AFGItemPickup_Spawnable>())
						{
							continue;
						}
					}
				}
				if (Data.ActorClass && Data.ActorClass->IsChildOf(AFGItemPickup_Spawnable::StaticClass()))
				{
					continue;
				}

				TSubclassOf<UFGItemDescriptor> ItemClass;
				if (Data.ActorClass)
				{
					if (const AFGItemPickup* PickupCDO = Cast<AFGItemPickup>(Data.ActorClass->GetDefaultObject()))
					{
						ItemClass = PickupCDO->GetPickupItemClass();
					}
				}

				EMapFinderCollectibleKind Kind;
				const bool bClassified = ItemClass
					? ClassifyCollectibleItem(ItemClass, Kind)
					: ClassifyCollectibleActorClass(Data.ActorClass.Get(), Kind);
				if (!bClassified || (PickupKindsMask & MapFinderCollectibles::KindToMask(Kind)) == 0)
				{
					continue;
				}

				if (IsNearAnyLocation(HandledPickupLocations, Data.ActorLocation, DedupRadiusSq))
				{
					continue;
				}
				HandledPickupLocations.Add(Data.ActorLocation);

				if (ItemClass)
				{
					KnownItemClasses.Add(Kind, ItemClass);
				}
				else
				{
					ItemClass = ResolveFallbackCollectibleItemClass(Kind, KnownItemClasses);
				}

				FMapFinderCollectible Entry;
				Entry.Location = Data.ActorLocation;
				Entry.ItemClass = ItemClass;
				Entry.Kind = Kind;
				Entry.Count = 1;
				OutCollectibles.Add(MoveTemp(Entry));
			}
		}

		// Cluster dense world Bacon Agaric patches (within 50m) so toggling doesn't create/destroy 1500+ overlapping pins
		if ((PickupKindsMask & MapFinderCollectibles::KindToMask(EMapFinderCollectibleKind::BaconAgaric)) != 0)
		{
			struct FBaconPatch
			{
				FVector SumLocation = FVector::ZeroVector;
				int32 NodeCount = 0;
				int32 ItemCount = 0;
				TSubclassOf<UFGItemDescriptor> ItemClass;
			};

			constexpr float PatchRadiusSq = 5000.0f * 5000.0f;
			TArray<FBaconPatch> Patches;
			TArray<FMapFinderCollectible> NonBacon;
			NonBacon.Reserve(OutCollectibles.Num());

			for (FMapFinderCollectible& Item : OutCollectibles)
			{
				if (Item.Kind != EMapFinderCollectibleKind::BaconAgaric || Item.bInStorage)
				{
					NonBacon.Add(MoveTemp(Item));
					continue;
				}

				const FVector Loc = FVector(Item.Location);
				bool bMerged = false;
				for (FBaconPatch& Patch : Patches)
				{
					const FVector Centroid = Patch.SumLocation / static_cast<double>(Patch.NodeCount);
					if (FVector::DistSquared(Centroid, Loc) <= PatchRadiusSq)
					{
						Patch.SumLocation += Loc;
						Patch.NodeCount += 1;
						Patch.ItemCount += FMath::Max(1, Item.Count);
						if (!Patch.ItemClass && Item.ItemClass)
						{
							Patch.ItemClass = Item.ItemClass;
						}
						bMerged = true;
						break;
					}
				}

				if (!bMerged)
				{
					FBaconPatch NewPatch;
					NewPatch.SumLocation = Loc;
					NewPatch.NodeCount = 1;
					NewPatch.ItemCount = FMath::Max(1, Item.Count);
					NewPatch.ItemClass = Item.ItemClass;
					Patches.Add(MoveTemp(NewPatch));
				}
			}

			OutCollectibles = MoveTemp(NonBacon);
			OutCollectibles.Reserve(OutCollectibles.Num() + Patches.Num());
			for (const FBaconPatch& Patch : Patches)
			{
				FMapFinderCollectible Entry;
				Entry.Location = Patch.SumLocation / static_cast<double>(Patch.NodeCount);
				Entry.ItemClass = Patch.ItemClass;
				Entry.Kind = EMapFinderCollectibleKind::BaconAgaric;
				Entry.Count = Patch.ItemCount;
				OutCollectibles.Add(MoveTemp(Entry));
			}
		}
	}

	if ((KindMask & MapFinderCollectibles::KindToMask(EMapFinderCollectibleKind::CrashSite)) != 0)
	{
		TSet<FGuid> HandledDropPodGuids;
		TArray<FVector> HandledDropPodLocations;

		for (TActorIterator<AFGDropPod> It(World); It; ++It)
		{
			AFGDropPod* DropPod = *It;
			if (!IsValid(DropPod))
			{
				continue;
			}

			const FGuid PodGuid = DropPod->GetDropPodGuid();
			if (PodGuid.IsValid())
			{
				HandledDropPodGuids.Add(PodGuid);
			}
			const FVector Location = DropPod->GetActorLocation();
			HandledDropPodLocations.Add(Location);

			if (DropPod->HasBeenLooted()
				|| (ScannableSubsystem && PodGuid.IsValid() && ScannableSubsystem->HasDropPodBeenLooted(PodGuid)))
			{
				continue;
			}

			TSubclassOf<UFGItemDescriptor> RewardClass = DropPod->GetUnlockRewardClass();
			if (RewardClass)
			{
				KnownItemClasses.Add(EMapFinderCollectibleKind::CrashSite, RewardClass);
			}
			else
			{
				RewardClass = ResolveFallbackCollectibleItemClass(EMapFinderCollectibleKind::CrashSite, KnownItemClasses);
			}

			FMapFinderCollectible Entry;
			Entry.Location = Location;
			Entry.ItemClass = RewardClass;
			Entry.Kind = EMapFinderCollectibleKind::CrashSite;
			Entry.Count = 1;
			Entry.bOpened = DropPod->HasBeenOpened();
			Entry.Detail = FormatDropPodDetail(DropPod);
			OutCollectibles.Add(MoveTemp(Entry));
		}

		if (ScannableSubsystem)
		{
			for (const FWorldScannableData& Data : ScannableSubsystem->GetAvailableDropPods())
			{
				if (Data.ActorGuid.IsValid() && HandledDropPodGuids.Contains(Data.ActorGuid))
				{
					continue;
				}
				if (Data.ActorGuid.IsValid() && ScannableSubsystem->HasDropPodBeenLooted(Data.ActorGuid))
				{
					continue;
				}
				if (AActor* LoadedActor = Data.Actor.Get())
				{
					if (const AFGDropPod* LoadedPod = Cast<AFGDropPod>(LoadedActor))
					{
						if (LoadedPod->HasBeenLooted())
						{
							continue;
						}
					}
				}
				if (IsNearAnyLocation(HandledDropPodLocations, Data.ActorLocation, DedupRadiusSq))
				{
					continue;
				}
				HandledDropPodLocations.Add(Data.ActorLocation);

				TSubclassOf<UFGItemDescriptor> RewardClass;
				if (Data.ActorClass)
				{
					if (const AFGDropPod* PodCDO = Cast<AFGDropPod>(Data.ActorClass->GetDefaultObject()))
					{
						RewardClass = PodCDO->GetUnlockRewardClass();
					}
				}
				if (RewardClass)
				{
					KnownItemClasses.Add(EMapFinderCollectibleKind::CrashSite, RewardClass);
				}
				else
				{
					RewardClass = ResolveFallbackCollectibleItemClass(EMapFinderCollectibleKind::CrashSite, KnownItemClasses);
				}

				FMapFinderCollectible Entry;
				Entry.Location = Data.ActorLocation;
				Entry.ItemClass = RewardClass;
				Entry.Kind = EMapFinderCollectibleKind::CrashSite;
				Entry.Count = 1;
				OutCollectibles.Add(MoveTemp(Entry));
			}
		}
	}

	if (AFGBuildableSubsystem* BuildableSubsystem = AFGBuildableSubsystem::Get(World))
	{
		TArray<AFGBuildableStorage*> Storages;
		BuildableSubsystem->GetTypedBuildable<AFGBuildableStorage>(Storages);
		for (AFGBuildableStorage* Storage : Storages)
		{
			if (!IsValid(Storage))
			{
				continue;
			}

			UFGInventoryComponent* Inventory = Storage->GetStorageInventory();
			if (!IsValid(Inventory))
			{
				continue;
			}

			TMap<EMapFinderCollectibleKind, TPair<TSubclassOf<UFGItemDescriptor>, int32>> StorageTotals;
			TArray<FInventoryStack> Stacks;
			Inventory->GetInventoryStacks(Stacks);
			for (const FInventoryStack& Stack : Stacks)
			{
				if (Stack.NumItems <= 0)
				{
					continue;
				}

				const TSubclassOf<UFGItemDescriptor> StackClass = Stack.Item.GetItemClass();
				EMapFinderCollectibleKind Kind;
				if (!ClassifyCollectibleItem(StackClass, Kind))
				{
					continue;
				}
				if ((KindMask & MapFinderCollectibles::KindToMask(Kind)) == 0)
				{
					continue;
				}

				TPair<TSubclassOf<UFGItemDescriptor>, int32>& Total = StorageTotals.FindOrAdd(Kind);
				if (!Total.Key)
				{
					Total.Key = StackClass;
				}
				Total.Value += Stack.NumItems;
			}

			if (StorageTotals.Num() == 0)
			{
				continue;
			}

			const FVector StorageLocation = Storage->GetActorLocation();
			const bool bIsDepot = Storage->IsA<AFGCentralStorageContainer>();
			for (const TPair<EMapFinderCollectibleKind, TPair<TSubclassOf<UFGItemDescriptor>, int32>>& Pair : StorageTotals)
			{
				FMapFinderCollectible Entry;
				Entry.Location = StorageLocation;
				Entry.ItemClass = Pair.Value.Key;
				Entry.Kind = Pair.Key;
				Entry.Count = Pair.Value.Value;
				Entry.bInStorage = true;
				Entry.bInDepot = bIsDepot;
				OutCollectibles.Add(MoveTemp(Entry));
			}
		}
	}

	OutCollectibles.Sort([](const FMapFinderCollectible& A, const FMapFinderCollectible& B)
	{
		if (A.Kind != B.Kind)
		{
			return static_cast<uint8>(A.Kind) < static_cast<uint8>(B.Kind);
		}
		if (A.bInStorage != B.bInStorage)
		{
			return !A.bInStorage && B.bInStorage;
		}
		if (A.bInDepot != B.bInDepot)
		{
			return !A.bInDepot && B.bInDepot;
		}
		if (!FMath::IsNearlyEqual(A.Location.X, B.Location.X, 1.0))
		{
			return A.Location.X < B.Location.X;
		}
		if (!FMath::IsNearlyEqual(A.Location.Y, B.Location.Y, 1.0))
		{
			return A.Location.Y < B.Location.Y;
		}
		return A.Location.Z < B.Location.Z;
	});

	return OutCollectibles;
}

TArray<FMapFinderCluster> FMapItemFinderScanner::ScanWorldForItem(
	UWorld* World,
	TSubclassOf<UFGItemDescriptor> ItemClass,
	float ClusterRadiusCm,
	int32 MaxClusters)
{
	TArray<FMapFinderCluster> OutClusters;
	if (!World || !ItemClass)
	{
		return OutClusters;
	}

	AFGBuildableSubsystem* BuildableSubsystem = AFGBuildableSubsystem::Get(World);
	if (!BuildableSubsystem)
	{
		return OutClusters;
	}

	const float ClusterRadiusSq = FMath::Square(ClusterRadiusCm);
	TArray<FClusterAccumulator> Accumulators;

	TArray<AFGBuildableManufacturer*> Manufacturers;
	BuildableSubsystem->GetTypedBuildable<AFGBuildableManufacturer>(Manufacturers);
	for (AFGBuildableManufacturer* Manufacturer : Manufacturers)
	{
		if (!IsValid(Manufacturer))
		{
			continue;
		}

		const TSubclassOf<UFGRecipe> Recipe = Manufacturer->GetCurrentRecipe();
		if (!Recipe)
		{
			continue;
		}

		bool bProducesItem = false;
		const TArray<FItemAmount> Products = UFGRecipe::GetProducts(Recipe);
		for (const FItemAmount& Product : Products)
		{
			if (Product.ItemClass == ItemClass)
			{
				bProducesItem = true;
				break;
			}
		}

		if (bProducesItem)
		{
			const FString Name = Manufacturer->mDisplayName.IsEmpty()
				? Manufacturer->GetName()
				: Manufacturer->mDisplayName.ToString();
			AddToClusters(
				Accumulators,
				Manufacturer->GetActorLocation(),
				EMapFinderResultKind::Produced,
				Name,
				Manufacturer->IsProducing(),
				0,
				ClusterRadiusSq);
		}
	}

	TArray<AFGBuildableResourceExtractorBase*> Extractors;
	BuildableSubsystem->GetTypedBuildable<AFGBuildableResourceExtractorBase>(Extractors);
	for (AFGBuildableResourceExtractorBase* Extractor : Extractors)
	{
		if (!IsValid(Extractor))
		{
			continue;
		}

		const TScriptInterface<IFGExtractableResourceInterface> Resource = Extractor->GetExtractableResource();
		if (!Resource.GetInterface())
		{
			continue;
		}

		if (Resource->GetResourceClass() == ItemClass)
		{
			const FString Name = Extractor->mDisplayName.IsEmpty()
				? Extractor->GetName()
				: Extractor->mDisplayName.ToString();
			AddToClusters(
				Accumulators,
				Extractor->GetActorLocation(),
				EMapFinderResultKind::Extracted,
				Name,
				Extractor->IsProducing(),
				0,
				ClusterRadiusSq);
		}
	}

	TArray<AFGBuildableStorage*> Storages;
	BuildableSubsystem->GetTypedBuildable<AFGBuildableStorage>(Storages);
	for (AFGBuildableStorage* Storage : Storages)
	{
		if (!IsValid(Storage))
		{
			continue;
		}

		UFGInventoryComponent* Inventory = Storage->GetStorageInventory();
		if (!IsValid(Inventory))
		{
			continue;
		}

		const int32 Count = Inventory->GetNumItems(ItemClass);
		if (Count <= 0)
		{
			continue;
		}

		const bool bIsDepot = Storage->IsA<AFGCentralStorageContainer>();
		const FString Name = Storage->mDisplayName.IsEmpty()
			? Storage->GetName()
			: Storage->mDisplayName.ToString();
		AddToClusters(
			Accumulators,
			Storage->GetActorLocation(),
			bIsDepot ? EMapFinderResultKind::DimensionalDepot : EMapFinderResultKind::Stored,
			Name,
			true,
			Count,
			ClusterRadiusSq);
	}

	Accumulators.Sort([](const FClusterAccumulator& A, const FClusterAccumulator& B)
	{
		if (A.BuildingCount != B.BuildingCount)
		{
			return A.BuildingCount > B.BuildingCount;
		}
		return A.ItemCount > B.ItemCount;
	});

	const int32 ResultCount = FMath::Min(Accumulators.Num(), MaxClusters);
	OutClusters.Reserve(ResultCount);

	for (int32 Index = 0; Index < ResultCount; ++Index)
	{
		const FClusterAccumulator& Acc = Accumulators[Index];
		FMapFinderCluster Cluster;
		Cluster.Location = Acc.GetCentroid();
		Cluster.Kind = Acc.Kind;
		Cluster.BuildingCount = Acc.BuildingCount;
		Cluster.ActiveCount = Acc.ActiveCount;
		Cluster.ItemCount = Acc.ItemCount;
		Cluster.Label = FormatClusterLabel(Acc);
		OutClusters.Add(MoveTemp(Cluster));
	}

	return OutClusters;
}
