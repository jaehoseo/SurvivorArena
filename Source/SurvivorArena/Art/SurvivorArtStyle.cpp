// Fill out your copyright notice in the Description page of Project Settings.

#include "SurvivorArtStyle.h"

#include "Animation/Skeleton.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Options/SurvivorGameUserSettings.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/Package.h"
#include "UObject/SoftObjectPath.h"
#include "UObject/UObjectIterator.h"
#include "UObject/UnrealType.h"
#include "Weapons/SurvivorSkillDatabase.h"

#define LOCTEXT_NAMESPACE "SurvivorArtStyle"

DEFINE_LOG_CATEGORY_STATIC(LogSurvivorArt, Log, All);

namespace SurvivorArtStylePrivate
{
	/** 바꾸기 전 값 (오브젝트 속성 하나) */
	struct FSnapshot
	{
		TWeakObjectPtr<UObject> Object;
		FProperty* Property = nullptr;
		void* Data = nullptr;
	};

	struct FState
	{
		int32 RefCount = 0;
		bool bApplied = false;
		ESurvivorArtStyle AppliedStyle = ESurvivorArtStyle::Realistic;
		TArray<FSnapshot> Snapshots;
		TSharedPtr<FJsonObject> StyleJson;
		/** 정규화한 원래 경로 → 바꿀 경로 */
		TMap<FString, FString> Redirects;
		/** 접두사 → 바꿀 접두사(끝이 /) 또는 에셋 하나. 긴 접두사부터 */
		TArray<TPair<FString, FString>> PrefixRedirects;
		TMap<FString, bool> PackageExists;
		int32 NumRedirected = 0;
		int32 NumMissing = 0;
	};

	/** 바꿀 경로 자리에 쓰면 원래 경로를 비운다 (그 에셋을 쓰지 않는다) */
	const TCHAR* const NoneTarget = TEXT("None");

	FState& State()
	{
		static FState Instance;
		return Instance;
	}

	UPackage* GetModulePackage()
	{
		static UPackage* ModulePackage = FindObject<UPackage>(nullptr, TEXT("/Script/SurvivorArena"));
		return ModulePackage;
	}

	/** 에셋 경로를 "/Game/A/B.B" 형식으로 (Class'/Game/A/B.B' 와 패키지 경로도 받는다). 경로가 아니면 빈 문자열 */
	FString NormalizeAssetPath(const FString& InPath)
	{
		FString Path = InPath.TrimStartAndEnd();
		int32 FirstQuote = INDEX_NONE;
		int32 LastQuote = INDEX_NONE;
		if (Path.FindChar(TEXT('\''), FirstQuote) && Path.FindLastChar(TEXT('\''), LastQuote) && LastQuote > FirstQuote)
		{
			Path = Path.Mid(FirstQuote + 1, LastQuote - FirstQuote - 1);
		}
		if (!Path.StartsWith(TEXT("/")) || Path.EndsWith(TEXT("/")))
		{
			return FString();
		}
		int32 DotIndex = INDEX_NONE;
		if (!Path.FindLastChar(TEXT('.'), DotIndex) || DotIndex < Path.Find(TEXT("/"), ESearchCase::CaseSensitive, ESearchDir::FromEnd))
		{
			Path += TEXT(".") + FPackageName::GetShortName(Path);
		}
		return Path;
	}

	bool DoesTargetExist(const FString& ObjectPath)
	{
		FState& S = State();
		const FString PackageName = FPackageName::ObjectPathToPackageName(ObjectPath);
		if (const bool* Cached = S.PackageExists.Find(PackageName))
		{
			return *Cached;
		}
		const bool bExists = FPackageName::DoesPackageExist(PackageName);
		S.PackageExists.Add(PackageName, bExists);
		return bExists;
	}

	/** 바꿀 경로를 찾는다. 규칙이 없거나 대상 에셋이 프로젝트에 없으면 false */
	bool FindRedirect(const FString& InPath, FString& OutPath)
	{
		FState& S = State();
		const FString Path = NormalizeAssetPath(InPath);
		if (Path.IsEmpty())
		{
			return false;
		}

		FString Target;
		if (const FString* Exact = S.Redirects.Find(Path))
		{
			Target = *Exact;
		}
		else
		{
			for (const TPair<FString, FString>& Prefix : S.PrefixRedirects)
			{
				if (Path.StartsWith(Prefix.Key))
				{
					Target = Prefix.Value.EndsWith(TEXT("/")) ? Prefix.Value + Path.Mid(Prefix.Key.Len()) : Prefix.Value;
					break;
				}
			}
		}

		if (Target == NoneTarget)
		{
			OutPath.Reset();
			++S.NumRedirected;
			return true;
		}
		if (Target.IsEmpty() || Target.Equals(Path, ESearchCase::IgnoreCase))
		{
			return false;
		}
		if (!DoesTargetExist(Target))
		{
			if (S.NumMissing++ < 20)
			{
				UE_LOG(LogSurvivorArt, Warning, TEXT("Art style target '%s' (for '%s') is not in this project. Keeping the original."), *Target, *Path);
			}
			return false;
		}

		OutPath = Target;
		++S.NumRedirected;
		return true;
	}

	bool RemapStruct(const UStruct* Struct, void* Data);

	bool RemapValue(FProperty* Property, void* Value)
	{
		bool bChanged = false;
		FString NewPath;

		if (FSoftObjectProperty* SoftProperty = CastField<FSoftObjectProperty>(Property))
		{
			// TSoftObjectPtr / TSoftClassPtr
			const FSoftObjectPtr& Current = SoftProperty->GetPropertyValue(Value);
			if (!Current.IsNull() && FindRedirect(Current.ToSoftObjectPath().ToString(), NewPath))
			{
				SoftProperty->SetPropertyValue(Value, FSoftObjectPtr(FSoftObjectPath(NewPath)));
				bChanged = true;
			}
		}
		else if (FStructProperty* StructProperty = CastField<FStructProperty>(Property))
		{
			UScriptStruct* Struct = StructProperty->Struct;
			if (Struct == TBaseStructure<FSoftObjectPath>::Get() || Struct == TBaseStructure<FSoftClassPath>::Get())
			{
				FSoftObjectPath* Path = static_cast<FSoftObjectPath*>(Value);
				if (Path->IsValid() && FindRedirect(Path->ToString(), NewPath))
				{
					*Path = FSoftObjectPath(NewPath);
					bChanged = true;
				}
			}
			else
			{
				bChanged = RemapStruct(Struct, Value);
			}
		}
		else if (FArrayProperty* ArrayProperty = CastField<FArrayProperty>(Property))
		{
			FScriptArrayHelper Helper(ArrayProperty, Value);
			for (int32 Index = 0; Index < Helper.Num(); ++Index)
			{
				bChanged |= RemapValue(ArrayProperty->Inner, Helper.GetRawPtr(Index));
			}
		}
		else if (FMapProperty* MapProperty = CastField<FMapProperty>(Property))
		{
			// 값만 (키는 해시가 바뀌므로 건드리지 않는다)
			FScriptMapHelper Helper(MapProperty, Value);
			for (int32 Index = 0; Index < Helper.GetMaxIndex(); ++Index)
			{
				if (Helper.IsValidIndex(Index))
				{
					bChanged |= RemapValue(MapProperty->ValueProp, Helper.GetValuePtr(Index));
				}
			}
		}
		else if (FStrProperty* StrProperty = CastField<FStrProperty>(Property))
		{
			// 무기 데이터 JSON 처럼 경로를 문자열로 들고 있는 경우
			FString* Str = StrProperty->GetPropertyValuePtr(Value);
			if (Str->StartsWith(TEXT("/")) && FindRedirect(*Str, NewPath))
			{
				*Str = NewPath;
				bChanged = true;
			}
		}

		return bChanged;
	}

	bool RemapStruct(const UStruct* Struct, void* Data)
	{
		bool bChanged = false;
		for (TFieldIterator<FProperty> It(Struct); It; ++It)
		{
			for (int32 ArrayIndex = 0; ArrayIndex < It->ArrayDim; ++ArrayIndex)
			{
				bChanged |= RemapValue(*It, It->ContainerPtrToValuePtr<void>(Data, ArrayIndex));
			}
		}
		return bChanged;
	}

	void* CopyValue(const FProperty* Property, const void* Source)
	{
		void* Copy = FMemory::Malloc(Property->GetSize(), Property->GetMinAlignment());
		Property->InitializeValue(Copy);
		Property->CopyCompleteValue(Copy, Source);
		return Copy;
	}

	void FreeValue(const FProperty* Property, void* Data)
	{
		Property->DestroyValue(Data);
		FMemory::Free(Data);
	}

	void TakeSnapshot(UObject* Object, FProperty* Property)
	{
		FState& S = State();
		for (const FSnapshot& Existing : S.Snapshots)
		{
			if (Existing.Property == Property && Existing.Object.Get() == Object)
			{
				return;
			}
		}
		FSnapshot& Snapshot = S.Snapshots.AddDefaulted_GetRef();
		Snapshot.Object = Object;
		Snapshot.Property = Property;
		Snapshot.Data = CopyValue(Property, Property->ContainerPtrToValuePtr<void>(Object));
	}

	void RestoreSnapshots()
	{
		FState& S = State();
		for (int32 Index = S.Snapshots.Num() - 1; Index >= 0; --Index)
		{
			FSnapshot& Snapshot = S.Snapshots[Index];
			if (UObject* Object = Snapshot.Object.Get())
			{
				Snapshot.Property->CopyCompleteValue(Snapshot.Property->ContainerPtrToValuePtr<void>(Object), Snapshot.Data);
			}
			FreeValue(Snapshot.Property, Snapshot.Data);
		}
		S.Snapshots.Reset();
	}

	bool IsModuleProperty(const FProperty* Property)
	{
		const UClass* OwnerClass = Property->GetOwnerClass();
		return OwnerClass && OwnerClass->GetOutermost() == GetModulePackage();
	}

	/** 오브젝트의 (이 모듈이 선언한) 속성들에서 경로 바꾸기 */
	void RemapObject(UObject* Object)
	{
		for (TFieldIterator<FProperty> It(Object->GetClass()); It; ++It)
		{
			FProperty* Property = *It;
			// 경로가 들어 있을 수 없는 속성은 건너뛴다 (하드 참조도 그대로)
			const bool bHardReference = Property->IsA<FObjectPropertyBase>() && !Property->IsA<FSoftObjectProperty>();
			if (!IsModuleProperty(Property) || Property->IsA<FBoolProperty>() || Property->IsA<FNumericProperty>() || bHardReference)
			{
				continue;
			}

			void* Value = Property->ContainerPtrToValuePtr<void>(Object);
			void* Temp = CopyValue(Property, Value);
			bool bChanged = false;
			for (int32 ArrayIndex = 0; ArrayIndex < Property->ArrayDim; ++ArrayIndex)
			{
				bChanged |= RemapValue(Property, static_cast<uint8*>(Temp) + ArrayIndex * Property->ElementSize);
			}
			if (bChanged)
			{
				TakeSnapshot(Object, Property);
				Property->CopyCompleteValue(Value, Temp);
			}
			FreeValue(Property, Temp);
		}
	}

	/** 이 모듈 클래스들의 기본 오브젝트와 (이 모듈 클래스인) 기본 하위 오브젝트 */
	void ForEachModuleObject(TFunctionRef<void(UObject*)> Func)
	{
		UPackage* ModulePackage = GetModulePackage();
		for (TObjectIterator<UClass> It; It; ++It)
		{
			UClass* Class = *It;
			if (Class->GetOutermost() != ModulePackage || Class->HasAnyClassFlags(CLASS_NewerVersionExists | CLASS_Deprecated))
			{
				continue;
			}
			UObject* DefaultObject = Class->GetDefaultObject(false);
			if (!DefaultObject)
			{
				continue;
			}
			Func(DefaultObject);

			TArray<UObject*> Subobjects;
			DefaultObject->GetDefaultSubobjects(Subobjects);
			for (UObject* Subobject : Subobjects)
			{
				if (Subobject && Subobject->GetClass()->GetOutermost() == ModulePackage)
				{
					Func(Subobject);
				}
			}
		}
	}

	/** 구조체 배열에서 키가 같은 원소만 부분 덮어쓰기 (없는 키는 추가) */
	void MergeKeyedArray(FArrayProperty* ArrayProperty, void* ArrayValue, const FString& KeyName, const TSharedPtr<FJsonObject>& Items, const FString& Context)
	{
		FStructProperty* Inner = CastField<FStructProperty>(ArrayProperty->Inner);
		FProperty* KeyProperty = Inner ? FindFProperty<FProperty>(Inner->Struct, *KeyName) : nullptr;
		if (!KeyProperty)
		{
			UE_LOG(LogSurvivorArt, Warning, TEXT("%s: '%s' is not an array of structs with key '%s'."), *Context, *ArrayProperty->GetName(), *KeyName);
			return;
		}

		FScriptArrayHelper Helper(ArrayProperty, ArrayValue);
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Item : Items->Values)
		{
			const TSharedPtr<FJsonObject>* ItemObject = nullptr;
			if (Item.Key.StartsWith(TEXT("$")) || Item.Key.StartsWith(TEXT("_")) || !Item.Value.IsValid() || !Item.Value->TryGetObject(ItemObject))
			{
				continue;
			}

			int32 FoundIndex = INDEX_NONE;
			for (int32 Index = 0; Index < Helper.Num(); ++Index)
			{
				FString KeyText;
				KeyProperty->ExportTextItem(KeyText, KeyProperty->ContainerPtrToValuePtr<void>(Helper.GetRawPtr(Index)), nullptr, nullptr, PPF_None);
				if (KeyText.Equals(Item.Key, ESearchCase::IgnoreCase))
				{
					FoundIndex = Index;
					break;
				}
			}
			if (FoundIndex == INDEX_NONE)
			{
				FoundIndex = Helper.AddValue();
				KeyProperty->ImportText(*Item.Key, KeyProperty->ContainerPtrToValuePtr<void>(Helper.GetRawPtr(FoundIndex)), PPF_None, nullptr);
			}
			if (!FJsonObjectConverter::JsonObjectToUStruct(ItemObject->ToSharedRef(), Inner->Struct, Helper.GetRawPtr(FoundIndex), 0, 0))
			{
				UE_LOG(LogSurvivorArt, Warning, TEXT("%s: failed to apply '%s'."), *Context, *Item.Key);
			}
		}
	}

	void ApplyJsonValue(FProperty* Property, void* Value, const TSharedPtr<FJsonValue>& JsonValue, const FString& Context)
	{
		const TSharedPtr<FJsonObject>* JsonObject = nullptr;
		FArrayProperty* ArrayProperty = CastField<FArrayProperty>(Property);
		if (ArrayProperty && JsonValue->TryGetObject(JsonObject) && (*JsonObject)->HasField(TEXT("$key")))
		{
			MergeKeyedArray(ArrayProperty, Value, (*JsonObject)->GetStringField(TEXT("$key")), *JsonObject, Context);
			return;
		}
		if (!FJsonObjectConverter::JsonValueToUProperty(JsonValue, Property, Value, 0, 0))
		{
			UE_LOG(LogSurvivorArt, Warning, TEXT("%s: failed to apply '%s'."), *Context, *Property->GetName());
		}
	}

	/** "SurvivorStatSettings", "/Script/SurvivorArena.SurvivorStatSettings", "SurvivorCharacter:CameraOcclusion" */
	UObject* FindOverrideTarget(const FString& Key)
	{
		FString ClassName = Key;
		FString SubobjectName;
		Key.Split(TEXT(":"), &ClassName, &SubobjectName);

		UClass* Class = FindObject<UClass>(GetModulePackage(), *ClassName);
		if (!Class && ClassName.StartsWith(TEXT("/")))
		{
			Class = FindObject<UClass>(nullptr, *ClassName); // "/Script/Module.Class"
		}
		UObject* DefaultObject = Class ? Class->GetDefaultObject() : nullptr;
		if (DefaultObject && !SubobjectName.IsEmpty())
		{
			return DefaultObject->GetDefaultSubobjectByName(FName(*SubobjectName));
		}
		return DefaultObject;
	}

	void ApplyObjectOverrides(const TSharedPtr<FJsonObject>& Objects)
	{
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Entry : Objects->Values)
		{
			const TSharedPtr<FJsonObject>* Fields = nullptr;
			if (Entry.Key.StartsWith(TEXT("_")) || !Entry.Value.IsValid() || !Entry.Value->TryGetObject(Fields))
			{
				continue;
			}
			UObject* Target = FindOverrideTarget(Entry.Key);
			if (!Target)
			{
				UE_LOG(LogSurvivorArt, Warning, TEXT("Art style: object '%s' not found."), *Entry.Key);
				continue;
			}

			for (const TPair<FString, TSharedPtr<FJsonValue>>& Field : (*Fields)->Values)
			{
				if (Field.Key.StartsWith(TEXT("_")) || !Field.Value.IsValid())
				{
					continue;
				}
				FProperty* Property = FindFProperty<FProperty>(Target->GetClass(), FName(*Field.Key));
				if (!Property)
				{
					UE_LOG(LogSurvivorArt, Warning, TEXT("Art style: '%s' has no property '%s'."), *Entry.Key, *Field.Key);
					continue;
				}
				TakeSnapshot(Target, Property);
				ApplyJsonValue(Property, Property->ContainerPtrToValuePtr<void>(Target), Field.Value, Entry.Key);
			}
		}
	}

	void LoadStyleFile(ESurvivorArtStyle Style)
	{
		FState& S = State();
		const FString FilePath = USurvivorArtStyleSubsystem::GetStyleFilePath(Style);

		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *FilePath))
		{
			UE_LOG(LogSurvivorArt, Log, TEXT("Art style file not found (using the base data): %s"), *FilePath);
			return;
		}

		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
		if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
		{
			UE_LOG(LogSurvivorArt, Error, TEXT("Failed to parse art style file: %s"), *FilePath);
			return;
		}
		S.StyleJson = Root;

		const TSharedPtr<FJsonObject>* Redirects = nullptr;
		if (Root->TryGetObjectField(TEXT("Redirects"), Redirects))
		{
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*Redirects)->Values)
			{
				FString To;
				const FString FromPath = NormalizeAssetPath(Pair.Key);
				if (!FromPath.IsEmpty() && Pair.Value.IsValid() && Pair.Value->TryGetString(To))
				{
					To.TrimStartAndEndInline();
					const FString ToPath = (To.IsEmpty() || To == NoneTarget) ? FString(NoneTarget) : NormalizeAssetPath(To);
					if (!ToPath.IsEmpty())
					{
						S.Redirects.Add(FromPath, ToPath);
					}
				}
			}
		}

		const TSharedPtr<FJsonObject>* PrefixRedirects = nullptr;
		if (Root->TryGetObjectField(TEXT("PrefixRedirects"), PrefixRedirects))
		{
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*PrefixRedirects)->Values)
			{
				FString To;
				if (!Pair.Key.StartsWith(TEXT("/")) || !Pair.Value.IsValid() || !Pair.Value->TryGetString(To))
				{
					continue;
				}
				To.TrimStartAndEndInline();
				if (To.IsEmpty() || To == NoneTarget)
				{
					To = NoneTarget;
				}
				else if (!To.EndsWith(TEXT("/")))
				{
					To = NormalizeAssetPath(To);
				}
				if (!To.IsEmpty())
				{
					S.PrefixRedirects.Emplace(Pair.Key.TrimStartAndEnd(), To);
				}
			}
			S.PrefixRedirects.Sort([](const TPair<FString, FString>& A, const TPair<FString, FString>& B) { return A.Key.Len() > B.Key.Len(); });
		}
	}
}

void USurvivorArtStyleSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	SurvivorArtStylePrivate::FState& S = SurvivorArtStylePrivate::State();
	if (S.RefCount++ == 0)
	{
		const USurvivorGameUserSettings* Settings = USurvivorGameUserSettings::Get();
		ApplyStyle(Settings ? Settings->GetArtStyle() : ESurvivorArtStyle::Realistic);
	}
}

void USurvivorArtStyleSubsystem::Deinitialize()
{
	SurvivorArtStylePrivate::FState& S = SurvivorArtStylePrivate::State();
	if (--S.RefCount <= 0)
	{
		S.RefCount = 0;
		RestoreDefaults();
	}

	Super::Deinitialize();
}

ESurvivorArtStyle USurvivorArtStyleSubsystem::GetAppliedStyle()
{
	const SurvivorArtStylePrivate::FState& S = SurvivorArtStylePrivate::State();
	return S.bApplied ? S.AppliedStyle : ESurvivorArtStyle::Realistic;
}

void USurvivorArtStyleSubsystem::ApplyStyle(ESurvivorArtStyle Style)
{
	using namespace SurvivorArtStylePrivate;

	// 원래 값으로 되돌린 뒤 새 스타일을 얹는다
	RestoreSnapshots();

	FState& S = State();
	S.bApplied = true;
	S.AppliedStyle = Style;
	S.StyleJson.Reset();
	S.Redirects.Reset();
	S.PrefixRedirects.Reset();
	S.PackageExists.Reset();
	S.NumRedirected = 0;
	S.NumMissing = 0;

	LoadStyleFile(Style);

	// 1) 경로 바꾸기 → 2) 값 덮어쓰기 (덮어쓰기가 이긴다)
	if (S.Redirects.Num() > 0 || S.PrefixRedirects.Num() > 0)
	{
		ForEachModuleObject([](UObject* Object) { RemapObject(Object); });
	}
	const TSharedPtr<FJsonObject>* Objects = nullptr;
	if (S.StyleJson.IsValid() && S.StyleJson->TryGetObjectField(TEXT("Objects"), Objects))
	{
		ApplyObjectOverrides(*Objects);
	}

	// 무기 데이터는 읽을 때 ApplyToSkillData 로 바뀐다
	FSurvivorSkillDatabase::Reload();

	UE_LOG(LogSurvivorArt, Log, TEXT("Art style '%s' applied: %d paths redirected, %d targets missing, %d properties changed."),
		*GetStyleDisplayName(Style).ToString(), S.NumRedirected, S.NumMissing, S.Snapshots.Num());
}

void USurvivorArtStyleSubsystem::RestoreDefaults()
{
	using namespace SurvivorArtStylePrivate;

	FState& S = State();
	const bool bWasApplied = S.bApplied;
	RestoreSnapshots();
	S.bApplied = false;
	S.StyleJson.Reset();
	S.Redirects.Reset();
	S.PrefixRedirects.Reset();

	if (bWasApplied)
	{
		FSurvivorSkillDatabase::Reload();
	}
}

void USurvivorArtStyleSubsystem::ApplyToSkillData(const UScriptStruct* FileStruct, void* FileData)
{
	using namespace SurvivorArtStylePrivate;

	FState& S = State();
	if (!S.bApplied || !FileStruct || !FileData)
	{
		return;
	}

	if (S.StyleJson.IsValid())
	{
		static const TCHAR* const ArrayNames[] = { TEXT("Weapons"), TEXT("Passives") };
		for (const TCHAR* ArrayName : ArrayNames)
		{
			const TSharedPtr<FJsonObject>* Items = nullptr;
			FArrayProperty* ArrayProperty = FindFProperty<FArrayProperty>(FileStruct, FName(ArrayName));
			if (ArrayProperty && S.StyleJson->TryGetObjectField(ArrayName, Items))
			{
				MergeKeyedArray(ArrayProperty, ArrayProperty->ContainerPtrToValuePtr<void>(FileData), TEXT("Id"), *Items, ArrayName);
			}
		}
	}

	if (S.Redirects.Num() > 0 || S.PrefixRedirects.Num() > 0)
	{
		RemapStruct(FileStruct, FileData);
	}
}

FString USurvivorArtStyleSubsystem::GetStyleFilePath(ESurvivorArtStyle Style)
{
	const UEnum* Enum = StaticEnum<ESurvivorArtStyle>();
	const FString StyleName = Enum ? Enum->GetNameStringByValue(static_cast<int64>(Style)) : TEXT("Realistic");
	return FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Data"), TEXT("ArtSets"), StyleName + TEXT(".json"));
}

FText USurvivorArtStyleSubsystem::GetStyleDisplayName(ESurvivorArtStyle Style)
{
	switch (Style)
	{
	case ESurvivorArtStyle::LowPoly:
		return LOCTEXT("LowPoly", "로우폴리");
	case ESurvivorArtStyle::Realistic:
	default:
		return LOCTEXT("Realistic", "사실적");
	}
}

int32 USurvivorArtStyleSubsystem::UseMeshProportionsForSkeleton(USkeleton* Skeleton)
{
#if WITH_EDITOR
	if (!Skeleton)
	{
		return 0;
	}

	const FReferenceSkeleton& RefSkeleton = Skeleton->GetReferenceSkeleton();
	int32 Changed = 0;
	for (int32 BoneIndex = 0; BoneIndex < RefSkeleton.GetNum(); ++BoneIndex)
	{
		const FString BoneName = RefSkeleton.GetBoneName(BoneIndex).ToString();
		EBoneTranslationRetargetingMode::Type Mode = EBoneTranslationRetargetingMode::Skeleton;
		if (BoneIndex == 0 || BoneName.Equals(TEXT("root"), ESearchCase::IgnoreCase) || BoneName.Equals(TEXT("Armature"), ESearchCase::IgnoreCase))
		{
			Mode = EBoneTranslationRetargetingMode::Animation;
		}
		else if (BoneName.Equals(TEXT("pelvis"), ESearchCase::IgnoreCase) || BoneName.Equals(TEXT("hips"), ESearchCase::IgnoreCase))
		{
			Mode = EBoneTranslationRetargetingMode::AnimationScaled;
		}

		if (Skeleton->GetBoneTranslationRetargetingMode(BoneIndex) != Mode)
		{
			if (Changed == 0)
			{
				Skeleton->Modify();
			}
			Skeleton->SetBoneTranslationRetargetingMode(BoneIndex, Mode);
			++Changed;
		}
	}
	if (Changed > 0)
	{
		Skeleton->MarkPackageDirty();
	}
	return Changed;
#else
	return -1;
#endif
}

#undef LOCTEXT_NAMESPACE
