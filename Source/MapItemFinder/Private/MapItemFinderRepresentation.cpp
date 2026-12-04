#include "MapItemFinderRepresentation.h"

#include "FGIconDatabaseSubsystem.h"

namespace
{
	FLinearColor ColorForKind(EMapFinderResultKind Kind)
	{
		switch (Kind)
		{
		case EMapFinderResultKind::Produced:
			return FLinearColor(0.20f, 0.85f, 0.35f, 1.0f);
		case EMapFinderResultKind::Extracted:
			return FLinearColor(0.20f, 0.78f, 0.95f, 1.0f);
		case EMapFinderResultKind::DimensionalDepot:
			return FLinearColor(0.72f, 0.35f, 0.98f, 1.0f);
		case EMapFinderResultKind::Stored:
		default:
			return FLinearColor(0.98f, 0.62f, 0.12f, 1.0f);
		}
	}

	FLinearColor ColorForCollectibleKind(EMapFinderCollectibleKind Kind)
	{
		switch (Kind)
		{
		case EMapFinderCollectibleKind::MercerSphere:
			return FLinearColor(0.85f, 0.35f, 0.98f, 1.0f);
		case EMapFinderCollectibleKind::Somersloop:
			return FLinearColor(0.95f, 0.25f, 0.45f, 1.0f);
		case EMapFinderCollectibleKind::PowerSlugBlue:
			return FLinearColor(0.25f, 0.72f, 1.00f, 1.0f);
		case EMapFinderCollectibleKind::PowerSlugYellow:
			return FLinearColor(1.00f, 0.84f, 0.20f, 1.0f);
		case EMapFinderCollectibleKind::PowerSlugPurple:
			return FLinearColor(0.76f, 0.32f, 1.00f, 1.0f);
		case EMapFinderCollectibleKind::CrashSite:
			return FLinearColor(1.00f, 0.55f, 0.15f, 1.0f);
		case EMapFinderCollectibleKind::BaconAgaric:
			return FLinearColor(0.92f, 0.48f, 0.38f, 1.0f);
		default:
			return FLinearColor::White;
		}
	}

	const TCHAR* DefaultNameForCollectibleKind(EMapFinderCollectibleKind Kind)
	{
		switch (Kind)
		{
		case EMapFinderCollectibleKind::MercerSphere:
			return TEXT("Mercer Sphere");
		case EMapFinderCollectibleKind::Somersloop:
			return TEXT("Somersloop");
		case EMapFinderCollectibleKind::PowerSlugBlue:
			return TEXT("Blue Power Slug");
		case EMapFinderCollectibleKind::PowerSlugYellow:
			return TEXT("Yellow Power Slug");
		case EMapFinderCollectibleKind::PowerSlugPurple:
			return TEXT("Purple Power Slug");
		case EMapFinderCollectibleKind::CrashSite:
			return TEXT("Hard Drive");
		case EMapFinderCollectibleKind::BaconAgaric:
			return TEXT("Bacon Agaric");
		default:
			return TEXT("Collectible");
		}
	}

	const TCHAR* CategoryForCollectibleKind(EMapFinderCollectibleKind Kind)
	{
		switch (Kind)
		{
		case EMapFinderCollectibleKind::MercerSphere:
			return TEXT("Mercer Spheres");
		case EMapFinderCollectibleKind::Somersloop:
			return TEXT("Somersloops");
		case EMapFinderCollectibleKind::PowerSlugBlue:
		case EMapFinderCollectibleKind::PowerSlugYellow:
		case EMapFinderCollectibleKind::PowerSlugPurple:
			return TEXT("Power Slugs");
		case EMapFinderCollectibleKind::CrashSite:
			return TEXT("Crash Sites");
		case EMapFinderCollectibleKind::BaconAgaric:
			return TEXT("Bacon Agaric");
		default:
			return TEXT("Collectibles");
		}
	}

	UTexture2D* GetItemIconTexture(TSubclassOf<UFGItemDescriptor> InItemClass)
	{
		if (!InItemClass)
		{
			return nullptr;
		}
		if (UTexture2D* BigIcon = UFGItemDescriptor::GetBigIcon(InItemClass))
		{
			return BigIcon;
		}
		return UFGItemDescriptor::GetSmallIcon(InItemClass);
	}
}

int32 UMapItemFinderRepresentation::ResolveIconID(
	UWorld* World,
	TSubclassOf<UFGItemDescriptor> InItemClass,
	UTexture2D* IconTexture)
{
	if (!World)
	{
		return INDEX_NONE;
	}

	AFGIconDatabaseSubsystem* IconDB = AFGIconDatabaseSubsystem::Get(World);
	if (!IconDB)
	{
		return INDEX_NONE;
	}

	if (IconTexture)
	{
		const int32 ByBigTex = IconDB->GetIconIDForTexture(IconTexture);
		if (ByBigTex != INDEX_NONE)
		{
			return ByBigTex;
		}
	}

	if (InItemClass)
	{
		if (UTexture2D* SmallIcon = UFGItemDescriptor::GetSmallIcon(InItemClass))
		{
			const int32 BySmallTex = IconDB->GetIconIDForTexture(SmallIcon);
			if (BySmallTex != INDEX_NONE)
			{
				return BySmallTex;
			}
		}

		const FSoftClassPath TargetPath(InItemClass.Get());
		for (const FIconData& Data : IconDB->GetAllIconData())
		{
			if (Data.ItemDescriptor.ToSoftObjectPath() == TargetPath)
			{
				return Data.ID;
			}
		}
	}

	return INDEX_NONE;
}

void UMapItemFinderRepresentation::InitializePin(
	UWorld* World,
	TSubclassOf<UFGItemDescriptor> InItemClass,
	const FMapFinderCluster& InCluster)
{
	ItemClass = InItemClass;
	CachedIconTexture = GetItemIconTexture(InItemClass);
	PinColor = ColorForKind(InCluster.Kind);
	PinScale = 1.25f;

	const FString ItemName = ItemClass ? UFGItemDescriptor::GetItemName(ItemClass).ToString() : TEXT("Item");
	const FString FullLabel = FString::Printf(TEXT("%s — %s"), *ItemName, *InCluster.Label);
	PinText = FText::FromString(FullLabel);

	const int32 ResolvedIconId = ResolveIconID(World, InItemClass, CachedIconTexture);

	FMapMarker Marker;
	Marker.MarkerGUID = FGuid::NewGuid();
	Marker.Location = InCluster.Location;
	Marker.Name = FullLabel;
	Marker.CategoryName = TEXT("Map Item Finder");
	Marker.MapMarkerType = ERepresentationType::RT_MapMarker;
	Marker.IconID = (ResolvedIconId != INDEX_NONE) ? ResolvedIconId : 0;
	Marker.Color = PinColor;
	Marker.Scale = PinScale;
	Marker.CompassViewDistance = ECompassViewDistance::CVD_Off;

	Init(Marker);

	mIsLocal = true;
	mIsStatic = true;
	mLocalActorLocation = InCluster.Location;
	mActorLocation = InCluster.Location;
	if (CachedIconTexture)
	{
		mRepresentationTexture = CachedIconTexture;
	}
	mRepresentationText = PinText;
	mRepresentationColor = PinColor;
	mShouldShowOnMap = true;
	mShouldShowInCompass = false;
	mFogOfWarRevealType = EFogOfWarRevealType::FOWRT_None;
	SetIsOnClient(true);
	SetRepresentationID(Marker.MarkerGUID);
}

void UMapItemFinderRepresentation::InitializeResourceNodePin(
	UWorld* World,
	const FMapFinderResourceNode& InNode)
{
	ItemClass = InNode.ResourceClass;
	CachedIconTexture = GetItemIconTexture(ItemClass);
	PinScale = 0.95f;
	PinColor = InNode.bOccupied
		? FLinearColor(0.45f, 0.45f, 0.45f, 1.0f)
		: FLinearColor(0.20f, 0.78f, 0.95f, 1.0f);

	const FString ResourceName = ItemClass
		? UFGItemDescriptor::GetItemName(ItemClass).ToString()
		: TEXT("Resource");

	const TCHAR* PurityText = TEXT("Well");
	switch (InNode.Purity)
	{
	case 0: PurityText = TEXT("Impure"); break;
	case 1: PurityText = TEXT("Normal"); break;
	case 2: PurityText = TEXT("Pure"); break;
	default: break;
	}

	const TCHAR* StateText = InNode.bOccupied ? TEXT("Occupied") : TEXT("Free");
	const FString FullLabel = FString::Printf(TEXT("%s — %s (%s)"), *ResourceName, PurityText, StateText);
	PinText = FText::FromString(FullLabel);

	const int32 ResolvedIconId = ResolveIconID(World, ItemClass, CachedIconTexture);

	FMapMarker Marker;
	Marker.MarkerGUID = FGuid::NewGuid();
	Marker.Location = InNode.Location;
	Marker.Name = FullLabel;
	Marker.CategoryName = TEXT("Resource Nodes");
	Marker.MapMarkerType = ERepresentationType::RT_MapMarker;
	Marker.IconID = (ResolvedIconId != INDEX_NONE) ? ResolvedIconId : 0;
	Marker.Color = PinColor;
	Marker.Scale = PinScale;
	Marker.CompassViewDistance = ECompassViewDistance::CVD_Off;

	Init(Marker);

	mIsLocal = true;
	mIsStatic = true;
	mLocalActorLocation = InNode.Location;
	mActorLocation = InNode.Location;
	if (CachedIconTexture)
	{
		mRepresentationTexture = CachedIconTexture;
	}
	mRepresentationText = PinText;
	mRepresentationColor = PinColor;
	mShouldShowOnMap = true;
	mShouldShowInCompass = false;
	mFogOfWarRevealType = EFogOfWarRevealType::FOWRT_None;
	SetIsOnClient(true);
	SetRepresentationID(Marker.MarkerGUID);
}

void UMapItemFinderRepresentation::InitializeCollectiblePin(
	UWorld* World,
	const FMapFinderCollectible& InCollectible)
{
	ItemClass = InCollectible.ItemClass;
	CachedIconTexture = GetItemIconTexture(ItemClass);

	const FString ItemName = ItemClass
		? UFGItemDescriptor::GetItemName(ItemClass).ToString()
		: FString(DefaultNameForCollectibleKind(InCollectible.Kind));

	FString FullLabel;
	if (InCollectible.bInStorage)
	{
		PinScale = 1.15f;
		PinColor = InCollectible.bInDepot
			? ColorForKind(EMapFinderResultKind::DimensionalDepot)
			: ColorForKind(EMapFinderResultKind::Stored);
		const TCHAR* Tag = InCollectible.bInDepot ? TEXT("[Depot]") : TEXT("[Stored]");
		FullLabel = FString::Printf(TEXT("%s — %s (%d)"), *ItemName, Tag, InCollectible.Count);
	}
	else if (InCollectible.Kind == EMapFinderCollectibleKind::CrashSite)
	{
		PinScale = 1.05f;
		PinColor = ColorForCollectibleKind(InCollectible.Kind);
		const FString StatusDetail = InCollectible.Detail.IsEmpty() ? TEXT("Unlooted") : InCollectible.Detail;
		FullLabel = FString::Printf(TEXT("Crash Site (%s)"), *StatusDetail);
	}
	else
	{
		PinScale = 1.0f;
		PinColor = ColorForCollectibleKind(InCollectible.Kind);
		FullLabel = InCollectible.Count > 1
			? FString::Printf(TEXT("%s (%dx Uncollected)"), *ItemName, InCollectible.Count)
			: FString::Printf(TEXT("%s (Uncollected)"), *ItemName);
	}

	PinText = FText::FromString(FullLabel);

	const int32 ResolvedIconId = ResolveIconID(World, ItemClass, CachedIconTexture);

	FMapMarker Marker;
	Marker.MarkerGUID = FGuid::NewGuid();
	Marker.Location = InCollectible.Location;
	Marker.Name = FullLabel;
	Marker.CategoryName = CategoryForCollectibleKind(InCollectible.Kind);
	Marker.MapMarkerType = ERepresentationType::RT_MapMarker;
	Marker.IconID = (ResolvedIconId != INDEX_NONE) ? ResolvedIconId : 0;
	Marker.Color = PinColor;
	Marker.Scale = PinScale;
	Marker.CompassViewDistance = ECompassViewDistance::CVD_Off;

	Init(Marker);

	mIsLocal = true;
	mIsStatic = true;
	mLocalActorLocation = InCollectible.Location;
	mActorLocation = InCollectible.Location;
	if (CachedIconTexture)
	{
		mRepresentationTexture = CachedIconTexture;
	}
	mRepresentationText = PinText;
	mRepresentationColor = PinColor;
	mShouldShowOnMap = true;
	mShouldShowInCompass = false;
	mFogOfWarRevealType = EFogOfWarRevealType::FOWRT_None;
	SetIsOnClient(true);
	SetRepresentationID(Marker.MarkerGUID);
}

FVector UMapItemFinderRepresentation::GetActorLocation() const
{
	return mLocalActorLocation;
}

UTexture2D* UMapItemFinderRepresentation::GetRepresentationTexture() const
{
	if (CachedIconTexture)
	{
		return CachedIconTexture;
	}
	return Super::GetRepresentationTexture();
}

FText UMapItemFinderRepresentation::GetRepresentationText() const
{
	return PinText;
}

FLinearColor UMapItemFinderRepresentation::GetRepresentationColor() const
{
	return PinColor;
}

void UMapItemFinderRepresentation::ApplyCompassViewDistance(ECompassViewDistance InDistance)
{
	mMapMarker.CompassViewDistance = InDistance;
	mCompassViewDistance = InDistance;
	mShouldShowInCompass = (InDistance != ECompassViewDistance::CVD_Off);
}

bool UMapItemFinderRepresentation::GetShouldShowInCompass() const
{
	return mMapMarker.CompassViewDistance != ECompassViewDistance::CVD_Off;
}

bool UMapItemFinderRepresentation::GetShouldShowOnMap() const
{
	return true;
}

float UMapItemFinderRepresentation::GetScaleOnMap() const
{
	return PinScale;
}
