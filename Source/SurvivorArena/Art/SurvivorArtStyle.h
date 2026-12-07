// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Art/SurvivorArtStyleTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SurvivorArtStyle.generated.h"

class USkeleton;

/**
 * 아트 스타일(사실적 / 로우폴리) 적용.
 *
 * 스타일마다 Content/Data/ArtSets/<스타일>.json 하나가 "기본 데이터(C++ 기본값 + ini + SurvivorSkills.json)" 위에 덮어쓸 것을 정한다.
 * 게임 코드는 스타일을 모른다: 스타일을 적용하면 이 모듈(SurvivorArena) 클래스들의 기본 오브젝트(CDO, 프로젝트 세팅 값 포함)와
 * 기본 하위 오브젝트(컴포넌트 템플릿), 무기 데이터의 에셋 경로/값이 바뀌고, 그 뒤에 만들어지는 액터/위젯/설정 조회가 바뀐 값을 쓴다.
 *
 * 스타일 파일 (JSON, 밑줄로 시작하는 키는 설명용으로 무시):
 *   "Redirects":       { "<원래 에셋 경로>": "<바꿀 에셋 경로>" }            경로 하나씩 (패키지 경로만 써도 된다)
 *   "PrefixRedirects": { "<원래 경로 접두사>": "<바꿀 접두사/ 또는 에셋 하나>" } 폴더째 (끝이 / 면 나머지 경로를 붙이고, 아니면 모두 그 에셋 하나로)
 *   "Objects":         { "<클래스 이름>[:<하위 오브젝트 이름>]": { "<속성>": 값, ... } }
 *                      배열 속성에 { "$key": "<키 속성>", "<키 값>": { 부분 값 } } 을 주면 그 원소만 고친다 (없으면 추가)
 *   "Weapons" / "Passives": { "<Id>": { 부분 값 } }  SurvivorSkills.json 행 덮어쓰기
 * Redirects / PrefixRedirects 의 바꿀 경로를 "None"(또는 "")으로 주면 원래 경로를 비운다 (그 FX/소리 등을 쓰지 않는다).
 * 경로 바꾸기는 소프트 참조(TSoftObjectPtr, FSoftObjectPath)와 "/" 로 시작하는 문자열에 적용된다 (하드 참조는 그대로).
 * 바꿀 대상 에셋이 프로젝트에 없으면 원래 경로를 그대로 둔다 (로그에 개수).
 *
 * - 게임 인스턴스가 만들어질 때 GameUserSettings 의 스타일을 적용하고, 없어질 때(PIE 끝) 원래 값으로 되돌린다.
 * - 타이틀 옵션에서 스타일을 바꾸면 그 자리에서 다시 적용한다 (ApplyStyle).
 * - 주의: PIE 중에는 에디터의 기본 오브젝트가 바뀌어 있다. PIE 중에 프로젝트 세팅을 저장하면 바뀐 값이 ini 에 들어갈 수 있다.
 * - 블루프린트 자식 클래스의 기본값은 따라 바뀌지 않는다 (지금은 C++ 클래스를 그대로 쓴다).
 */
UCLASS()
class SURVIVORARENA_API USurvivorArtStyleSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** 지금 적용된 스타일 (적용 전이면 Realistic) */
	static ESurvivorArtStyle GetAppliedStyle();

	/** 원래 값으로 되돌린 뒤 그 스타일 파일을 적용하고 무기 데이터를 다시 읽는다. 타이틀에서만 부른다 */
	static void ApplyStyle(ESurvivorArtStyle Style);

	/** 스타일을 걷어내고 원래 값(C++ 기본값 + ini + SurvivorSkills.json)으로 되돌린다 */
	static void RestoreDefaults();

	/** 무기 데이터 JSON 을 읽은 직후 스타일 덮어쓰기/경로 바꾸기 적용 (FSurvivorSkillDatabase::Load 가 부른다) */
	static void ApplyToSkillData(const UScriptStruct* FileStruct, void* FileData);

	/** Content/Data/ArtSets/<스타일>.json */
	static FString GetStyleFilePath(ESurvivorArtStyle Style);

	static FText GetStyleDisplayName(ESurvivorArtStyle Style);

	/**
	 * (에디터 전용, Tools/ArtImport/import_lowpoly.py 의 retarget 단계가 부른다)
	 * 비율이 다른 메시 여러 개가 같이 쓰는 뼈대의 뼈 위치를 '애니' 가 아니라 '각 메시의 기준 자세' 에서 가져오게 한다:
	 * 첫 뼈와 root/Armature = Animation, pelvis/hips = AnimationScaled (키에 맞춰 이동 크기 조절), 나머지 = Skeleton.
	 * Quaternius UAL 애니(사람 비율)를 작은 Puglin/Imp 에 틀어도 몸이 늘어나지 않는다. 바꾼 뼈 수 (에디터가 아니면 -1)
	 */
	UFUNCTION(BlueprintCallable, Category = "Survivor|Art")
	static int32 UseMeshProportionsForSkeleton(USkeleton* Skeleton);
};
