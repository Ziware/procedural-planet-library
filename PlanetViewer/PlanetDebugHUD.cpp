#include "PlanetDebugHUD.h"
#include "CubePlanet.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "EngineUtils.h"

ACubePlanet* APlanetDebugHUD::FindPlanet() const
{
	if (!GetWorld())
	{
		return nullptr;
	}

	for (TActorIterator<ACubePlanet> It(GetWorld()); It; ++It)
	{
		return *It;
	}

	return nullptr;
}

FLinearColor APlanetDebugHUD::SampleGradient(const TArray<FLinearColor>& Stops, float T) const
{
	if (Stops.Num() <= 0)
	{
		return FLinearColor::White;
	}

	if (Stops.Num() == 1)
	{
		return Stops[0];
	}

	const float ClampedT = FMath::Clamp(T, 0.f, 1.f);
	const float Scaled = ClampedT * (Stops.Num() - 1);

	const int32 I0 = FMath::Clamp(FMath::FloorToInt(Scaled), 0, Stops.Num() - 2);
	const int32 I1 = I0 + 1;
	const float LocalT = Scaled - (float)I0;

	return FMath::Lerp(Stops[I0], Stops[I1], LocalT);
}

void APlanetDebugHUD::DrawLegend(ACubePlanet* Planet)
{
	if (!Canvas || !Planet)
	{
		return;
	}

	const FPlanetDebugLegend Legend = Planet->GetDebugLegend();
	if (!Legend.bVisible)
	{
		return;
	}

	const float X = LegendPosition.X;
	const float Y = LegendPosition.Y;
	const float W = LegendSize.X;
	const float H = LegendSize.Y;

	DrawRect(LegendBackgroundColor, X - 12.f, Y - 30.f, W + 24.f, H + 56.f);

	DrawText(
		Legend.Title,
		LegendTextColor,
		X,
		Y - 24.f,
		nullptr,
		1.0f,
		false
	);

	const int32 SafeSteps = FMath::Max(GradientSteps, 2);
	for (int32 i = 0; i < SafeSteps; ++i)
	{
		const float T = (float)i / (float)(SafeSteps - 1);
		const FLinearColor C = SampleGradient(Legend.GradientStops, T);

		const float BarX = X + T * W;
		const float BarW = W / (float)SafeSteps + 1.f;

		DrawRect(C, BarX, Y, BarW, H);
	}

	DrawLine(X, Y, X + W, Y, FLinearColor::White, 1.0f);
	DrawLine(X, Y + H, X + W, Y + H, FLinearColor::White, 1.0f);
	DrawLine(X, Y, X, Y + H, FLinearColor::White, 1.0f);
	DrawLine(X + W, Y, X + W, Y + H, FLinearColor::White, 1.0f);

	DrawText(
		FString::Printf(TEXT("%.2f"), Legend.MinValue),
		LegendTextColor,
		X,
		Y + H + 6.f,
		nullptr,
		0.9f,
		false
	);

	const FString MaxText = FString::Printf(TEXT("%.2f"), Legend.MaxValue);
	DrawText(
		MaxText,
		LegendTextColor,
		X + W - 50.f,
		Y + H + 6.f,
		nullptr,
		0.9f,
		false
	);

	if (bDrawMidValue)
	{
		const float MidValue = 0.5f * (Legend.MinValue + Legend.MaxValue);
		const float MidX = X + W * 0.5f;

		DrawLine(MidX, Y - 4.f, MidX, Y + H + 4.f, FLinearColor::White, 1.0f);

		DrawText(
			FString::Printf(TEXT("%.2f"), MidValue),
			LegendTextColor,
			MidX - 18.f,
			Y + H + 6.f,
			nullptr,
			0.85f,
			false
		);
	}
}

void APlanetDebugHUD::DrawHUD()
{
	Super::DrawHUD();

	ACubePlanet* Planet = FindPlanet();
	if (!Planet)
	{
		return;
	}

	DrawLegend(Planet);
}
