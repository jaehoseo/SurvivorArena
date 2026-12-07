// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/TextBlock.h"
#include "Styling/SlateTypes.h"

/** 코드로 만드는 UI들이 같이 쓰는 색/스타일 (타이틀 메뉴와 같은 톤) */
namespace SurvivorUI
{
	inline FLinearColor ScreenBackground()	{ return FLinearColor(0.012f, 0.014f, 0.024f, 1.f); }
	inline FLinearColor PanelBackground()	{ return FLinearColor(0.025f, 0.025f, 0.04f, 0.94f); }
	inline FLinearColor ModalDim()			{ return FLinearColor(0.f, 0.f, 0.f, 0.55f); }
	inline FLinearColor Accent()			{ return FLinearColor(1.f, 0.78f, 0.38f, 1.f); }
	inline FLinearColor Text()				{ return FLinearColor(0.93f, 0.90f, 0.82f, 1.f); }
	inline FLinearColor SubText()			{ return FLinearColor(0.62f, 0.60f, 0.55f, 1.f); }

	inline FLinearColor ButtonNormal()		{ return FLinearColor(0.05f, 0.05f, 0.08f, 0.9f); }
	inline FLinearColor ButtonHovered()		{ return FLinearColor(0.30f, 0.19f, 0.05f, 0.95f); }
	inline FLinearColor ButtonPressed()		{ return FLinearColor(0.18f, 0.11f, 0.03f, 1.f); }
	inline FLinearColor ButtonSelected()	{ return FLinearColor(0.55f, 0.36f, 0.10f, 1.f); }

	inline FButtonStyle MakeButtonStyle(const FLinearColor& Normal, const FLinearColor& Hovered, const FLinearColor& Pressed)
	{
		FButtonStyle Style;
		Style.SetNormal(FSlateColorBrush(Normal))
			.SetHovered(FSlateColorBrush(Hovered))
			.SetPressed(FSlateColorBrush(Pressed))
			.SetDisabled(FSlateColorBrush(Normal * FLinearColor(1.f, 1.f, 1.f, 0.4f)))
			.SetNormalPadding(FMargin(12.f, 6.f))
			.SetPressedPadding(FMargin(12.f, 7.f, 12.f, 5.f));
		return Style;
	}

	inline FButtonStyle DefaultButtonStyle()
	{
		return MakeButtonStyle(ButtonNormal(), ButtonHovered(), ButtonPressed());
	}

	/** 선택된 항목(품질 단계 등) 버튼 */
	inline FButtonStyle SelectedButtonStyle()
	{
		return MakeButtonStyle(ButtonSelected(), FLinearColor(0.66f, 0.44f, 0.13f, 1.f), ButtonPressed());
	}

	inline void SetFontSize(UTextBlock* TextBlock, int32 Size)
	{
		FSlateFontInfo FontInfo = TextBlock->Font;
		FontInfo.Size = Size;
		TextBlock->SetFont(FontInfo);
	}
}
